//! What the machine has left, and which session uses it: memory, swap, files kept in memory
//! (`/tmp` is a tmpfs on many Linux systems) and graphics memory.
//!
//! An agent's own process is the small part of what it uses: a game engine it started, a build,
//! or ten gigabytes of rendered frames in `/tmp` are what end a session. Each agent lives in a
//! systemd scope of its own (`gaming::adopt`), and the kernel keeps the sums per scope, whatever
//! process did it: `memory.stat`, `memory.swap.current`, `cpu.stat`. Reading all of it takes
//! about a millisecond for ten sessions. Files in a tmpfs are charged to the scope that wrote
//! them and stay charged after the writer has exited, which is how they are told apart here.
//!
//! Graphics memory comes from `nvidia-smi`, a subprocess of about 30 ms: only [`refresh_gpu`]
//! runs it, off every lock, and everything else reads the last answer. Without an NVIDIA card
//! there is none.
//!
//! A worker ([`spawn_watch`]) reads `/proc/meminfo` while agents run and says so once when memory
//! runs short, naming the session that uses most.

use crate::engine::Engine;
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::{Arc, Mutex, OnceLock};
use std::time::{Duration, Instant};

const MB: f64 = 1024.0 * 1024.0;
const CGROUPS: &str = "/sys/fs/cgroup";
const GPU_TIMEOUT: Duration = Duration::from_secs(3);
/// An answer this fresh is not asked for again.
const GPU_FRESH: Duration = Duration::from_millis(1500);
/// How old a graphics reading may be and still be shown.
const GPU_STALE: Duration = Duration::from_secs(30);

/// The machine as a whole, in MB.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Memory {
    pub total: f64,
    /// What a new program could take without swapping (`MemAvailable`).
    pub available: f64,
    pub swap_total: f64,
    pub swap_free: f64,
}

impl Memory {
    pub fn read() -> Option<Memory> {
        Self::parse(&std::fs::read_to_string("/proc/meminfo").ok()?)
    }

    fn parse(text: &str) -> Option<Memory> {
        let kb = |key: &str| -> Option<f64> {
            text.lines().find_map(|line| line.strip_prefix(key)?.strip_prefix(':')?.split_whitespace().next()?.parse().ok())
        };
        Some(Memory {
            total: kb("MemTotal")? / 1024.0,
            available: kb("MemAvailable")? / 1024.0,
            swap_total: kb("SwapTotal").unwrap_or(0.0) / 1024.0,
            swap_free: kb("SwapFree").unwrap_or(0.0) / 1024.0,
        })
    }

    /// Little enough left that the kernel may soon end something: under 8% of memory, or under
    /// 20% with the swap that would have taken the rest nearly full.
    pub fn short(&self) -> bool {
        self.available < self.total * 0.08
            || self.swap_total > 0.0 && self.swap_free < self.swap_total * 0.1 && self.available < self.total * 0.2
    }

    /// Clearly past it again, so a machine hovering at the line is warned about once.
    pub fn roomy(&self) -> bool {
        self.available > self.total * 0.25
    }
}

/// `/tmp` when it is kept in memory: (size, used) in MB.
pub fn tmp_in_memory() -> Option<(f64, f64)> {
    let mut stat: libc::statfs = unsafe { std::mem::zeroed() };
    if unsafe { libc::statfs(c"/tmp".as_ptr(), &mut stat) } != 0 || stat.f_type as i64 != 0x0102_1994 {
        return None;
    }
    let block = stat.f_bsize as f64;
    Some((stat.f_blocks as f64 * block / MB, (stat.f_blocks - stat.f_bfree) as f64 * block / MB))
}

/// What one scope uses, in MB.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Usage {
    /// Programs' memory and files kept in memory, swapped out or not. The kernel's cache of
    /// files on disk is not in it: that is given back when anyone asks.
    pub memory: f64,
    /// The part of `memory` that is swapped out.
    pub swap: f64,
    /// The part of `memory` that is files in a tmpfs and shared memory. It stays until the files
    /// are deleted, whoever has exited.
    pub files: f64,
    pub gpu: f64,
    /// CPU time used so far, in microseconds.
    pub cpu_usec: u64,
    /// Programs the kernel ended here because memory ran out.
    pub killed: u64,
}

/// The scope a process lives in, when it is an agent's (`relay-agent-….scope`).
pub fn scope_of(pid: i64) -> Option<PathBuf> {
    scope_in(&std::fs::read_to_string(format!("/proc/{pid}/cgroup")).ok()?)
}

fn scope_in(cgroup: &str) -> Option<PathBuf> {
    let path = cgroup.lines().find_map(|line| line.strip_prefix("0::/"))?;
    // A program may have made groups of its own inside the scope; the scope holds them all.
    let mut scope = PathBuf::from(CGROUPS);
    for part in path.split('/') {
        scope.push(part);
        if part.starts_with("relay-agent-") && part.ends_with(".scope") {
            return Some(scope);
        }
    }
    None
}

/// Every process in `scope`, its nested groups included.
pub fn pids_in(scope: &Path) -> Vec<i64> {
    let mut pids: Vec<i64> = std::fs::read_to_string(scope.join("cgroup.procs")).unwrap_or_default()
        .lines().filter_map(|line| line.parse().ok()).collect();
    for entry in std::fs::read_dir(scope).into_iter().flatten().flatten() {
        if entry.file_type().is_ok_and(|kind| kind.is_dir()) {
            pids.extend(pids_in(&entry.path()));
        }
    }
    pids
}

fn field(text: &str, key: &str) -> u64 {
    text.lines().find_map(|line| line.strip_prefix(key)?.strip_prefix(' ')?.trim().parse().ok()).unwrap_or(0)
}

/// What `scope` uses now. `None` when it is gone.
pub fn usage(scope: &Path, gpu: Option<&Gpu>) -> Option<Usage> {
    let stat = std::fs::read_to_string(scope.join("memory.stat")).ok()?;
    let read = |name: &str| std::fs::read_to_string(scope.join(name)).unwrap_or_default();
    let swap = read("memory.swap.current").trim().parse::<f64>().unwrap_or(0.0) / MB;
    let pids = pids_in(scope);
    let programs_swap: f64 = pids.iter().map(|pid| status_mb(*pid, &["VmSwap"])).sum();
    Some(figures(&stat, swap, programs_swap, field(&read("cpu.stat"), "usage_usec"), field(&read("memory.events"), "oom_kill"),
        gpu.map_or(0.0, |gpu| pids.iter().filter_map(|pid| gpu.by_pid.get(pid)).sum())))
}

/// The kernel does not say what the swapped part of a scope is. `VmSwap` is the programs' own
/// part, without shared memory, so what is left is files: 3.7 GB of them, for a session whose
/// two small processes had swapped 111 MB.
fn figures(stat: &str, swap: f64, programs_swap: f64, cpu_usec: u64, killed: u64, gpu: f64) -> Usage {
    let anon = field(stat, "anon") as f64 / MB;
    let shmem = field(stat, "shmem") as f64 / MB;
    let files_swap = swap - programs_swap;
    // The two are read a moment apart and counted in different places: a small rest is noise.
    let files = shmem + if files_swap > 64.0 { files_swap } else { 0.0 };
    Usage { memory: anon + shmem + swap, swap, files, gpu, cpu_usec, killed }
}

/// The named `/proc/<pid>/status` sizes of one process, added up, in MB.
fn status_mb(pid: i64, keys: &[&str]) -> f64 {
    let text = std::fs::read_to_string(format!("/proc/{pid}/status")).unwrap_or_default();
    keys.iter().map(|key| {
        text.lines().find_map(|line| line.strip_prefix(key)?.strip_prefix(':')?.split_whitespace().next()?.parse::<f64>().ok()).unwrap_or(0.0)
    }).sum::<f64>() / 1024.0
}

/// Memory and graphics memory (MB) of `root` and everything it started that is still under it.
pub fn tree_usage(root: i64, gpu: Option<&Gpu>) -> (f64, f64) {
    let mut children: HashMap<i64, Vec<i64>> = HashMap::new();
    for entry in std::fs::read_dir("/proc").into_iter().flatten().flatten() {
        let Some(pid) = entry.file_name().to_str().and_then(|name| name.parse::<i64>().ok()) else { continue };
        let Ok(stat) = std::fs::read_to_string(format!("/proc/{pid}/stat")) else { continue };
        let Some(parent) = stat.rsplit_once(") ").and_then(|(_, rest)| rest.split_whitespace().nth(1)?.parse().ok()) else { continue };
        children.entry(parent).or_default().push(pid);
    }
    let (mut memory, mut graphics) = (0.0, 0.0);
    let mut next = vec![root];
    while let Some(pid) = next.pop() {
        memory += status_mb(pid, &["RssAnon", "RssShmem", "VmSwap"]);
        graphics += gpu.and_then(|gpu| gpu.by_pid.get(&pid)).copied().unwrap_or(0.0);
        next.extend(children.remove(&pid).into_iter().flatten());
    }
    (memory, graphics)
}

/// What sessions that have ended left behind in memory: the agents' slice holds the sum, and the
/// scopes still there hold their part.
pub fn left_behind() -> f64 {
    let Some(slice) = slice() else { return 0.0 };
    let Ok(stat) = std::fs::read_to_string(slice.join("memory.stat")) else { return 0.0 };
    let swap = |dir: &Path| std::fs::read_to_string(dir.join("memory.swap.current")).ok().and_then(|text| text.trim().parse::<f64>().ok()).unwrap_or(0.0) / MB;
    let mut rest = field(&stat, "shmem") as f64 / MB + swap(slice);
    for entry in std::fs::read_dir(slice).into_iter().flatten().flatten() {
        if entry.file_type().is_ok_and(|kind| kind.is_dir()) {
            let dir = entry.path();
            let stat = std::fs::read_to_string(dir.join("memory.stat")).unwrap_or_default();
            rest -= field(&stat, "shmem") as f64 / MB + swap(&dir);
        }
    }
    if rest > 64.0 { rest } else { 0.0 }
}

/// The agents' slice, from the first agent's scope seen. Its place under the user's manager does
/// not change while the engine runs.
fn slice() -> Option<&'static PathBuf> {
    SLICE.get()
}
static SLICE: OnceLock<PathBuf> = OnceLock::new();

/// The agents' slice, looked for in the scopes of `agents` when none was seen yet. `None` where no
/// agent has a scope.
pub(crate) fn agents_slice(agents: &[(relay_bus::types::Id, u32)]) -> Option<PathBuf> {
    for (_, pid) in agents.iter().take_while(|_| slice().is_none()) {
        if let Some(scope) = scope_of(i64::from(*pid)) {
            note_slice(&scope);
        }
    }
    slice().cloned()
}

/// Remember where the agents' scopes are.
fn note_slice(scope: &Path) {
    if SLICE.get().is_none() {
        if let Some(slice) = scope.parent().filter(|dir| dir.ends_with(crate::gaming::SLICE)) {
            let _ = SLICE.set(slice.to_path_buf());
        }
    }
}

/// [`usage`] of the session whose agent is `pid`, when it has a scope.
pub fn session_usage(pid: i64, gpu: Option<&Gpu>) -> Option<Usage> {
    let scope = scope_of(pid)?;
    note_slice(&scope);
    usage(&scope, gpu)
}

// ------------------------------------------------------------------ graphics memory

/// The first graphics card, in MB.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Gpu {
    pub name: String,
    pub total: f64,
    pub used: f64,
    pub free: f64,
    /// Each process's part, games and computing alike.
    pub by_pid: HashMap<i64, f64>,
}

impl Gpu {
    fn parse(card: &str, processes: &str) -> Option<Gpu> {
        let fields: Vec<&str> = card.lines().next()?.split(',').map(str::trim).collect();
        let [name, total, used, free] = fields[..] else { return None };
        let mut by_pid = HashMap::new();
        // `gpu pid type fb ccpm command`; a card with nothing on it lists one row of dashes.
        for line in processes.lines().filter(|line| !line.trim_start().starts_with('#')) {
            let words: Vec<&str> = line.split_whitespace().collect();
            let (Some(Ok(0)), Some(Ok(pid)), Some(Ok(mb))) = (
                words.first().map(|word| word.parse::<i64>()),
                words.get(1).map(|word| word.parse::<i64>()),
                words.get(3).map(|word| word.parse::<f64>()),
            ) else { continue };
            *by_pid.entry(pid).or_insert(0.0) += mb;
        }
        Some(Gpu { name: name.into(), total: total.parse().ok()?, used: used.parse().ok()?, free: free.parse().ok()?, by_pid })
    }

    fn read() -> Option<Gpu> {
        let run = |args: &[&str]| {
            let out = crate::proc::output_with_timeout(Command::new("nvidia-smi").args(args), GPU_TIMEOUT).ok()??;
            out.status.success().then(|| String::from_utf8_lossy(&out.stdout).into_owned())
        };
        let card = run(&["--query-gpu=name,memory.total,memory.used,memory.free", "--format=csv,noheader,nounits"])?;
        Gpu::parse(&card, &run(&["pmon", "-c", "1", "-s", "m"]).unwrap_or_default())
    }
}

static GPU: Mutex<Option<(Instant, Arc<Gpu>)>> = Mutex::new(None);
/// Held while `nvidia-smi` runs, so callers that arrive together share one answer.
static GPU_ASKING: Mutex<()> = Mutex::new(());

fn no_card() -> bool {
    static NONE: OnceLock<bool> = OnceLock::new();
    *NONE.get_or_init(|| {
        !std::env::var_os("PATH").is_some_and(|path| std::env::split_paths(&path).any(|dir| dir.join("nvidia-smi").is_file()))
    })
}

/// The last graphics reading, if it is recent. Never runs anything.
pub fn gpu() -> Option<Arc<Gpu>> {
    gpu_within(GPU_STALE)
}

fn gpu_within(age: Duration) -> Option<Arc<Gpu>> {
    GPU.lock().unwrap_or_else(|p| p.into_inner()).as_ref().filter(|(at, _)| at.elapsed() < age).map(|(_, gpu)| gpu.clone())
}

/// Ask the card now, unless that was done a moment ago. A subprocess: never with the store held.
pub fn refresh_gpu() -> Option<Arc<Gpu>> {
    if no_card() {
        return None;
    }
    let _asking = GPU_ASKING.lock().unwrap_or_else(|p| p.into_inner());
    if let Some(gpu) = gpu_within(GPU_FRESH) {
        return Some(gpu);
    }
    let gpu = Arc::new(Gpu::read()?);
    *GPU.lock().unwrap_or_else(|p| p.into_inner()) = Some((Instant::now(), gpu.clone()));
    Some(gpu)
}

// ------------------------------------------------------------------ the warning

/// How often memory is looked at while agents run: one read of `/proc/meminfo`.
const WATCH: Duration = Duration::from_secs(10);

/// What the person is told when memory runs short.
fn warning(memory: &Memory, biggest: Option<(&str, &Usage)>) -> String {
    let size = |mb: f64| if mb >= 1024.0 { format!("{:.1} GB", mb / 1024.0) } else { format!("{mb:.0} MB") };
    let mut text = format!("{} of {} is left.", size(memory.available), size(memory.total));
    if let Some((name, usage)) = biggest {
        text.push_str(&format!(" {name} uses the most: {}", size(usage.memory)));
        if usage.files > 512.0 {
            text.push_str(&format!(", {} of it files in /tmp", size(usage.files)));
        }
        text.push('.');
    }
    text
}

/// The worker that warns. It sleeps between looks and does nothing at all while no agent runs.
pub fn spawn_watch(engine: &Arc<Engine>) {
    let weak = Arc::downgrade(engine);
    let spawned = std::thread::Builder::new().name("memory-watch".into()).spawn(move || {
        crate::background_priority();
        let mut warned = false;
        loop {
            std::thread::sleep(WATCH);
            let Some(engine) = weak.upgrade() else { return };
            if engine.is_quitting() {
                return;
            }
            let agents = engine.agent_pids();
            if agents.is_empty() {
                continue;
            }
            let Some(memory) = Memory::read() else { return };
            if warned && memory.roomy() {
                warned = false;
            }
            if warned || !memory.short() {
                continue;
            }
            warned = true;
            let gpu = gpu();
            let biggest = agents.into_iter()
                .filter_map(|(id, pid)| Some((id, session_usage(i64::from(pid), gpu.as_deref())?)))
                .max_by(|a, b| a.1.memory.total_cmp(&b.1.memory));
            if let Err(error) = warn(&engine, &memory, biggest) {
                tracing::warn!(error = %error, "could not say that memory is running out");
            }
        }
    });
    if let Err(error) = spawned {
        tracing::warn!(error = %error, "could not start the memory watch");
    }
}

/// Tell the person, and the session that uses most: it knows which of its files and programs it
/// no longer needs.
fn warn(engine: &Engine, memory: &Memory, biggest: Option<(relay_bus::types::Id, Usage)>) -> Result<(), relay_bus::error::BusError> {
    use crate::engine::IntoBus;
    engine.system_write("machine.memory_short", None, None, biggest.as_ref().map(|(id, _)| *id),
        serde_json::json!({"available_mb": memory.available.round(), "total_mb": memory.total.round()}), |tx, now| {
        let session = match &biggest {
            Some((id, usage)) => crate::sessions::by_id(tx, *id)?.map(|row| (row.session, usage)),
            None => None,
        };
        let text = warning(memory, session.as_ref().map(|(session, usage)| (session.name.as_str(), *usage)));
        tx.execute(
            "INSERT INTO notifications(project_id,category,title,body,link,read,created_at) VALUES (?1,'system','Memory is running out',?2,NULL,0,?3)",
            rusqlite::params![session.as_ref().map(|(session, _)| session.project_id), text, now],
        ).bus()?;
        let mut events = vec![("notify.new".to_string(), serde_json::json!({"category": "system", "title": "Memory is running out"}))];
        if let Some((session, _)) = &session {
            let told = format!("The machine is running out of memory. {text} Delete files in /tmp you no longer need and stop programs you are done with; when memory runs out, the system ends sessions.");
            if let Some(message) = crate::handlers::notes::send_system_priority(tx, session.project_id, &session.name, &told, None, now)? {
                events.push(("mailbox.new".into(), serde_json::to_value(message).bus()?));
            }
        }
        Ok(((), events))
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn memory_is_short_before_it_is_gone_and_said_once() {
        let memory = |available: f64, swap_free: f64| Memory { total: 30_000.0, available, swap_total: 30_000.0, swap_free };
        assert!(!memory(6_000.0, 15_000.0).short());
        assert!(memory(2_000.0, 15_000.0).short(), "under 8% left");
        assert!(memory(5_000.0, 1_000.0).short(), "the swap that would have helped is full");
        assert!(!memory(5_000.0, 1_000.0).roomy() && memory(9_000.0, 1_000.0).roomy());
        let none = Memory { swap_total: 0.0, swap_free: 0.0, ..memory(5_000.0, 0.0) };
        assert!(!none.short(), "no swap at all is not a full one");
        let read = Memory::parse("MemTotal:       31982592 kB\nMemFree: 1 kB\nMemAvailable:   16680960 kB\nSwapTotal: 2048 kB\nSwapFree: 1024 kB\n").unwrap();
        assert_eq!((read.total, read.available, read.swap_total, read.swap_free), (31233.0, 16290.0, 2.0, 1.0));
    }

    #[test]
    fn swapped_files_are_told_from_swapped_programs() {
        let mb = |n: u64| n * 1024 * 1024;
        let stat = format!("anon {}\nfile {}\nshmem {}\nanon_thp 7\n", mb(33), mb(900), mb(0));
        let usage = figures(&stat, 3709.0, 111.0, 5, 1, 0.0);
        assert_eq!((usage.memory, usage.files, usage.swap), (3742.0, 3598.0, 3709.0));
        // The kernel's cache of disk files is not the session's, and a few MB apart is noise.
        assert_eq!(figures(&stat, 60.0, 58.0, 0, 0, 0.0).files, 0.0);
    }

    #[test]
    fn a_session_is_found_by_its_scope_whatever_groups_are_inside_it() {
        let base = "0::/user.slice/user@1000.service/relay.slice/relay-agents.slice/relay-agent-a-b-12.scope";
        let want = PathBuf::from("/sys/fs/cgroup/user.slice/user@1000.service/relay.slice/relay-agents.slice/relay-agent-a-b-12.scope");
        assert_eq!(scope_in(&format!("{base}\n")), Some(want.clone()));
        assert_eq!(scope_in(&format!("{base}/inner/deeper\n")), Some(want));
        assert_eq!(scope_in("0::/user.slice/session-2.scope\n"), None);
    }

    #[test]
    fn the_card_and_what_each_program_holds_are_read_as_nvidia_smi_writes_them() {
        let pmon = "# gpu         pid   type     fb   ccpm    command \n# Idx           #    C/G     MB     MB    name \n    0       5117   C+G    107      0    kwin_wayland   \n    0    3053108   C+G   4586      0    UnrealEditor   \n    0          -     -      -      -    -              \n    1         77     G     50      0    other          \n";
        let gpu = Gpu::parse("NVIDIA GeForce RTX 4070, 12282, 7175, 4727\n", pmon).unwrap();
        assert_eq!((gpu.name.as_str(), gpu.total, gpu.used, gpu.free), ("NVIDIA GeForce RTX 4070", 12282.0, 7175.0, 4727.0));
        assert_eq!(gpu.by_pid, HashMap::from([(5117, 107.0), (3053108, 4586.0)]));
        assert!(Gpu::parse("", pmon).is_none());
    }

    #[test]
    fn the_warning_names_who_and_why() {
        let memory = Memory { total: 30.5 * 1024.0, available: 1.9 * 1024.0, ..Memory::default() };
        let usage = Usage { memory: 6246.4, files: 4096.0, ..Usage::default() };
        assert_eq!(warning(&memory, Some(("tidy-llama", &usage))), "1.9 GB of 30.5 GB is left. tidy-llama uses the most: 6.1 GB, 4.0 GB of it files in /tmp.");
        assert_eq!(warning(&memory, None), "1.9 GB of 30.5 GB is left.");
    }

    /// How long one snapshot's reads take for the agents running here: run by hand, with
    /// `--ignored --nocapture`.
    #[test]
    #[ignore = "a measurement of this machine, not a check"]
    fn how_long_a_reading_takes() {
        let pid = i64::from(std::process::id());
        let Some(scope) = scope_of(pid) else { return println!("not in an agent's scope") };
        note_slice(&scope);
        let scopes: Vec<PathBuf> = std::fs::read_dir(scope.parent().unwrap()).unwrap().flatten()
            .map(|entry| entry.path()).filter(|path| path.is_dir()).collect();
        let mut times: Vec<f64> = (0..200).map(|_| {
            let at = Instant::now();
            for scope in &scopes {
                std::hint::black_box(usage(scope, None));
            }
            std::hint::black_box((Memory::read(), tmp_in_memory(), left_behind()));
            at.elapsed().as_secs_f64() * 1000.0
        }).collect();
        times.sort_by(f64::total_cmp);
        println!("{} scopes: p50 {:.2} ms, p95 {:.2} ms, max {:.2} ms; left behind {:.0} MB", scopes.len(), times[100], times[190], times[199], left_behind());
    }

    #[test]
    fn a_process_tree_counts_what_it_started() {
        let child = std::process::Command::new("sleep").arg("5").spawn().unwrap();
        let mut child = child;
        let me = i64::from(std::process::id());
        let gpu = Gpu { by_pid: HashMap::from([(i64::from(child.id()), 40.0), (1, 999.0)]), ..Gpu::default() };
        let (memory, graphics) = tree_usage(me, Some(&gpu));
        child.kill().ok();
        child.wait().ok();
        assert!(memory > 1.0, "{memory}");
        assert_eq!(graphics, 40.0);
    }
}
