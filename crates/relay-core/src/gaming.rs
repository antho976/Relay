//! Gaming mode: while it is on, every agent and everything an agent runs (builds, tests, its
//! own tools) shares a few CPU threads at the lowest CPU and disk priority, so a game keeps the
//! machine. The engine and the window are outside the cap, so typing in Relay stays immediate.
//!
//! Each agent process is moved, right after it starts, into a systemd scope of its own under
//! [`SLICE`] in the user's service manager; what it starts later is born inside it. Gaming mode
//! is then two properties on that slice (`CPUQuota`, `CPUWeight`/`IOWeight`), set and cleared
//! with `systemctl --user set-property --runtime`, which applies at once to processes already
//! running, a build halfway through included. Nothing is written to disk: a reboot clears it,
//! and the engine applies the setting again when it starts.
//!
//! Memory goes back to the game too. What the agents hold past a ceiling (`memory_gb`) is pushed
//! out by Relay's own low-priority worker, a piece at a time (the slice's `memory.reclaim`: file
//! cache first, then what nobody has touched, to swap), and the slice's `MemoryHigh` then keeps it
//! there. A program over the ceiling is slowed and never ended, and everything it had comes back
//! when it is next read. Without swap there is nowhere to push a program's own memory: then only
//! the file cache goes, and no ceiling is set, which would stall every agent for nothing. A model
//! of this PC that nobody uses is unloaded after a minute (`local_models::idle_minutes`).
//!
//! Nothing large starts meanwhile either: turns on the machine (`turns`) wait until it is off.
//!
//! Settings (`performance.gaming`): `on` (the switch), `until` (when the switch turns itself off),
//! `auto` (also on while a game runs), `threads` (the cap, default 2) and `memory_gb` (the ceiling:
//! none for a quarter of the machine's, 0 for no ceiling). One worker thread owns the state: it sleeps until a setting
//! changes, and while `auto` is set it looks for a running game every few seconds.
//!
//! Linux with a systemd user manager only; elsewhere [`Status::supported`] is false and every
//! call here does nothing.

use serde::Serialize;
use std::path::PathBuf;
use std::process::Command;
use std::sync::{Arc, Mutex, OnceLock};
use std::time::Duration;

/// Where agent scopes live. The dash nests it under `relay.slice` in the user's manager.
pub const SLICE: &str = "relay-agents.slice";
pub const DEFAULT_THREADS: u32 = 2;
/// How often `auto` looks for a game. Only while `auto` is set; otherwise the worker sleeps.
const POLL: Duration = Duration::from_secs(5);
const CALL_TIMEOUT: Duration = Duration::from_secs(3);
/// The least ceiling there is without a setting: a few agents and their tools at rest.
const LEAST_CEILING: u64 = 4 << 30;
/// Pushed out at a time: about a tenth of a second's work, between which the worker looks whether
/// the game is still on.
const PIECE: u64 = 256 << 20;

/// What `app.status` reports and `gaming.changed` carries.
#[derive(Clone, Debug, Default, PartialEq, Eq, Serialize)]
pub struct Status {
    /// A systemd user manager is there to cap agents with.
    pub supported: bool,
    pub on: bool,
    /// When `on` turns itself off (RFC 3339).
    pub until: Option<String>,
    pub auto: bool,
    pub threads: u32,
    /// The cap is in force: `on`, or `auto` with a game running.
    pub active: bool,
    /// The game `auto` found, when it found one.
    pub game: Option<String>,
}

static STATUS: Mutex<Option<Status>> = Mutex::new(None);
static WORKER: OnceLock<std::thread::Thread> = OnceLock::new();

/// The current state, for `app.status`.
pub fn status() -> Status {
    STATUS.lock().unwrap_or_else(|p| p.into_inner()).clone().unwrap_or(Status {
        supported: supported(),
        threads: DEFAULT_THREADS,
        ..Status::default()
    })
}

/// The runtime directory of the user's systemd manager: `XDG_RUNTIME_DIR` when the manager is
/// there, else `/run/user/<uid>` — an engine started with a private runtime directory (a test
/// harness, a sandbox) still reaches the manager it runs under. Decided once.
fn manager_dir() -> Option<&'static PathBuf> {
    static DIR: OnceLock<Option<PathBuf>> = OnceLock::new();
    DIR.get_or_init(|| {
        if !cfg!(target_os = "linux") {
            return None;
        }
        use std::os::unix::fs::MetadataExt;
        let from_env = std::env::var_os("XDG_RUNTIME_DIR").map(PathBuf::from);
        let from_uid = std::fs::metadata("/proc/self").ok().map(|m| PathBuf::from(format!("/run/user/{}", m.uid())));
        [from_env, from_uid].into_iter().flatten().find(|dir| dir.join("systemd/private").exists())
    }).as_ref()
}

/// Whether agents can be capped here: Linux, a running systemd user manager, and the two tools
/// that talk to it.
pub fn supported() -> bool {
    manager_dir().is_some() && on_path("busctl") && on_path("systemctl")
}

/// `busctl` or `systemctl` pointed at the user's manager, whatever runtime directory the engine
/// itself was given.
fn manager_command(tool: &str) -> Command {
    let mut cmd = Command::new(tool);
    if let Some(dir) = manager_dir() {
        cmd.env("XDG_RUNTIME_DIR", dir).env_remove("DBUS_SESSION_BUS_ADDRESS");
    }
    cmd
}

fn on_path(tool: &str) -> bool {
    std::env::var_os("PATH")
        .map(|path| std::env::split_paths(&path).any(|dir| dir.join(tool).is_file()))
        .unwrap_or(false)
}

/// Move a just-started agent process into a scope of its own under [`SLICE`], on a thread of
/// its own so the spawn never waits for the service manager. The agent's later children are born
/// in the scope; one it forked in the few milliseconds before the move stays outside, which an
/// agent's CLI, still loading, does not do. Failure is logged and changes nothing else.
///
/// Only in an engine whose worker runs ([`spawn_worker`], from `relay serve`): an engine built
/// in process, as tests build them, never touches the user's service manager.
pub fn adopt(pid: u32, session: &str) {
    if WORKER.get().is_none() || !supported() {
        return;
    }
    let safe: String = session.chars().map(|c| if c.is_ascii_alphanumeric() || c == '-' || c == '_' { c } else { '_' }).collect();
    let unit = format!("relay-agent-{safe}-{pid}.scope");
    let spawned = std::thread::Builder::new().name("gaming-adopt".into()).spawn(move || {
        let mut cmd = manager_command("busctl");
        cmd.args(["--user", "call", "org.freedesktop.systemd1", "/org/freedesktop/systemd1",
            "org.freedesktop.systemd1.Manager", "StartTransientUnit", "ssa(sv)a(sa(sv))", &unit, "fail", "3",
            "PIDs", "au", "1", &pid.to_string(), "Slice", "s", SLICE, "CollectMode", "s", "inactive-or-failed", "0"]);
        match crate::proc::output_with_timeout(&mut cmd, CALL_TIMEOUT) {
            // A process that exited before the manager took it leaves the scope empty, and an
            // empty scope that never had a process is never stopped: stop it here.
            Ok(Some(out)) if out.status.success() => {
                if !crate::pty::pid_alive(pid) {
                    let mut stop = manager_command("systemctl");
                    stop.args(["--user", "stop", &unit]);
                    let _ = crate::proc::output_with_timeout(&mut stop, CALL_TIMEOUT);
                }
            }
            Ok(Some(out)) => tracing::warn!(pid, unit, stderr = %String::from_utf8_lossy(&out.stderr).trim(), "could not move the agent into its scope; gaming mode will not cap it"),
            Ok(None) => tracing::warn!(pid, unit, "the service manager did not answer; gaming mode will not cap this agent"),
            Err(error) => tracing::warn!(pid, unit, error = %error, "could not run busctl; gaming mode will not cap this agent"),
        }
    });
    if let Err(error) = spawned {
        tracing::warn!(error = %error, "could not start the thread that scopes an agent");
    }
}

/// The cap's properties on [`SLICE`] (`Some(threads)`), or what clears it, the memory ceiling with
/// it (`None`).
fn processor(cap: Option<u32>) -> Vec<String> {
    match cap {
        Some(threads) => vec![format!("CPUQuota={}%", threads.max(1) * 100), "CPUWeight=1".into(), "IOWeight=1".into()],
        None => ["CPUQuota=", "CPUWeight=", "IOWeight=", "MemoryHigh=infinity"].map(String::from).to_vec(),
    }
}

/// The most memory the agents may hold while a game runs, in bytes: what the person set
/// (`memory_gb`), else a quarter of the machine's; `None` for no ceiling.
fn ceiling(set_gb: Option<f64>, total: u64) -> Option<u64> {
    match set_gb {
        Some(gb) if gb <= 0.0 => None,
        // Under a gigabyte the agents themselves no longer fit.
        Some(gb) => Some((gb.max(1.0) * 1024.0 * 1024.0 * 1024.0) as u64),
        None => Some((total / 4).max(LEAST_CEILING)),
    }
}

/// Push out what is held over `ceiling`, at most [`PIECE`] at a time, while `on`. `holds` says how
/// much is held now, and `push` asks for that much of it to go. Returns how much went. Ends when a
/// piece moves nothing: what is left is in use, or has nowhere to go.
fn push_out(ceiling: u64, holds: impl Fn() -> Option<u64>, push: impl Fn(u64), on: impl Fn() -> bool) -> u64 {
    let Some(before) = holds() else { return 0 };
    let mut now = before;
    // Agents that take memory as fast as it goes are the ceiling's to hold, not this loop's.
    for _ in 0..2 * (before.saturating_sub(ceiling) / PIECE + 1) {
        if now <= ceiling || !on() {
            break;
        }
        push((now - ceiling).min(PIECE));
        match holds() {
            Some(left) if left < now => now = left,
            _ => break,
        }
    }
    before.saturating_sub(now)
}

/// The game's part of the machine's memory, once the processor cap is on: off the worker, at its
/// priority.
fn give_memory(engine: &Arc<crate::engine::Engine>, set_gb: Option<f64>) {
    let Some(memory) = crate::machine::Memory::read() else { return };
    let Some(ceiling) = ceiling(set_gb, (memory.total * 1024.0 * 1024.0) as u64) else { return };
    if let Some(slice) = crate::machine::agents_slice(&engine.agent_pids()) {
        let went = push_out(
            ceiling,
            || std::fs::read_to_string(slice.join("memory.current")).ok()?.trim().parse().ok(),
            // Less than asked is an error here (`EAGAIN`): what is held afterwards says how much went.
            |bytes| {
                let _ = std::fs::OpenOptions::new().write(true).open(slice.join("memory.reclaim")).and_then(|mut file| std::io::Write::write_all(&mut file, bytes.to_string().as_bytes()));
            },
            || !engine.is_quitting() && still_on(engine),
        );
        if went > 0 {
            tracing::info!(went_mb = went >> 20, ceiling_mb = ceiling >> 20, "gaming mode gave the agents' unused memory back");
        }
    }
    if memory.swap_total > 0.0 && still_on(engine) {
        set(vec![format!("MemoryHigh={ceiling}")]);
    }
}

/// Whether the switch is on, or a game runs with `auto` set, as the settings say now.
fn still_on(engine: &crate::engine::Engine) -> bool {
    let set = read_settings(engine);
    set.on || set.auto && detect().is_some()
}

/// Set properties of [`SLICE`], until the next boot at most.
fn set(properties: Vec<String>) -> bool {
    let mut cmd = manager_command("systemctl");
    cmd.args(["--user", "set-property", "--runtime", SLICE]).args(properties);
    match crate::proc::output_with_timeout(&mut cmd, CALL_TIMEOUT) {
        Ok(Some(out)) if out.status.success() => true,
        Ok(Some(out)) => {
            tracing::warn!(stderr = %String::from_utf8_lossy(&out.stderr).trim(), "could not set the agents' cap");
            false
        }
        Ok(None) => {
            tracing::warn!("the service manager did not answer the cap's change");
            false
        }
        Err(error) => {
            tracing::warn!(error = %error, "could not run systemctl for the cap");
            false
        }
    }
}

/// Wake the worker to read the settings again (a `performance.*` setting changed).
pub fn nudge() {
    if let Some(worker) = WORKER.get() {
        worker.unpark();
    }
}

/// `performance.gaming`.
#[derive(Debug, Default)]
struct Settings {
    on: bool,
    auto: bool,
    threads: u32,
    until: Option<String>,
    memory_gb: Option<f64>,
}

fn read_settings(engine: &crate::engine::Engine) -> Settings {
    let conn = engine.store.lock();
    let leaf = |path: &str| -> Option<serde_json::Value> {
        conn.prepare_cached("SELECT value FROM settings WHERE path=?1").ok()?
            .query_row([path], |r| r.get::<_, String>(0)).ok()
            .and_then(|value| serde_json::from_str(&value).ok())
    };
    let on = leaf("performance.gaming.on").and_then(|v| v.as_bool()).unwrap_or(false);
    let auto = leaf("performance.gaming.auto").and_then(|v| v.as_bool()).unwrap_or(false);
    let threads = leaf("performance.gaming.threads").and_then(|v| v.as_u64()).map(|n| n.clamp(1, 64) as u32).unwrap_or(DEFAULT_THREADS);
    let until = leaf("performance.gaming.until").and_then(|v| v.as_str().map(str::to_string)).filter(|_| on);
    let memory_gb = leaf("performance.gaming.memory_gb").and_then(|v| v.as_f64()).filter(|gb| gb.is_finite());
    Settings { on, auto, threads, until, memory_gb }
}

/// How long until `until`; `None` when it has passed. A moment that cannot be read never ends it.
fn remaining(until: &str, now: jiff::Timestamp) -> Option<Duration> {
    let Ok(at) = until.parse::<jiff::Timestamp>() else { return Some(Duration::MAX) };
    Duration::try_from(at.duration_since(now)).ok().filter(|left| !left.is_zero())
}

/// The time the person chose has come: the switch goes off as if they had turned it off.
fn turn_off(engine: &crate::engine::Engine) {
    let off = engine.system_write("settings.set", None, None, None, serde_json::json!({"path": "performance.gaming.on", "value": false, "reason": "until"}), |tx, now| {
        crate::handlers::settings::set(tx, "performance.gaming.on", &serde_json::json!(false), now)?;
        crate::handlers::settings::set(tx, "performance.gaming.until", &serde_json::Value::Null, now)?;
        Ok(((), vec![("settings.changed".to_string(), serde_json::json!({"path": "performance.gaming.on", "value": false}))]))
    });
    if let Err(error) = off {
        tracing::warn!(%error, "could not turn gaming mode off at its time");
    }
}

/// A game running now, by a process only games have: Steam's launch reaper (named with the
/// app id), gamescope, or Lutris's wrapper. One directory listing and a short read per process.
pub fn detect() -> Option<String> {
    let entries = std::fs::read_dir("/proc").ok()?;
    for entry in entries.flatten() {
        let name = entry.file_name();
        let Some(pid) = name.to_str().filter(|n| n.bytes().all(|b| b.is_ascii_digit())) else { continue };
        let Ok(comm) = std::fs::read_to_string(format!("/proc/{pid}/comm")) else { continue };
        match comm.trim() {
            "reaper" => {
                let Ok(cmdline) = std::fs::read(format!("/proc/{pid}/cmdline")) else { continue };
                let cmdline = String::from_utf8_lossy(&cmdline).replace('\0', " ");
                if cmdline.contains("SteamLaunch") {
                    let app = cmdline.split_whitespace().find_map(|arg| arg.strip_prefix("AppId="));
                    return Some(app.map(|id| format!("Steam app {id}")).unwrap_or_else(|| "a Steam game".into()));
                }
            }
            "gamescope" | "gamescope-wl" => return Some("gamescope".into()),
            "lutris-wrapper" => return Some("a Lutris game".into()),
            _ => {
                // The person's own game: a playtest in the editor or a packaged build. Read only
                // for a process that could be one, so the walk stays a listing and a short read.
                let exe = std::fs::read_link(format!("/proc/{pid}/exe")).map(|p| p.to_string_lossy().into_owned()).unwrap_or_default();
                if !comm.starts_with("UnrealEditor") && !exe.contains("/Binaries/Linux/") {
                    continue;
                }
                let Ok(cmdline) = std::fs::read(format!("/proc/{pid}/cmdline")) else { continue };
                let cmdline = String::from_utf8_lossy(&cmdline).replace('\0', " ");
                let agents = std::fs::read(format!("/proc/{pid}/environ")).is_ok_and(|env| agents_started(&env));
                if let Some(game) = unreal_game(comm.trim(), &cmdline, &exe, agents) {
                    return Some(game);
                }
            }
        }
    }
    None
}

/// Marks a process Relay starts for an agent with its identity taken off (an Unreal editor or game
/// the Unreal tools open, which must outlive the agent and not be reaped as its orphan): it was
/// still the agent's doing, so it is never the person's game. Its value is the session's name.
pub const STARTED_BY: &str = "RELAY_STARTED_BY";

/// Whether an `/proc/<pid>/environ` is an agent's: it names a Relay session, or carries
/// [`STARTED_BY`]. What the process starts, and what it leaves running after it is gone, carries
/// the same, however it was reparented.
fn agents_started(environ: &[u8]) -> bool {
    environ.split(|b| *b == 0).any(|var| var.starts_with(b"RELAY_SESSION=") || var.strip_prefix(STARTED_BY.as_bytes()).is_some_and(|rest| rest.starts_with(b"=")))
}

/// Unreal's own programs, which run beside the editor or a game and are never one: in an engine
/// install they live in `Engine/Binaries`, and a packaged build may carry some in its own folder.
const UNREAL_HELPERS: &[&str] = &[
    "UnrealEditor", "UnrealTraceServer", "UnrealInsights", "UnrealPak", "UnrealLightmass", "UnrealMultiUserServer",
    "UnrealFrontend", "UnrealBuildTool", "CrashReport", "ShaderCompileWorker", "zenserver", "EpicWebHelper",
    "LiveCodingConsole", "SwitchboardListener", "InterchangeWorker", "DatasmithCADWorker", "BootstrapPackagedGame",
];

/// Whether a process is the person playing their own Unreal game: the editor started with
/// `-game` on screen, or a packaged build (a program under a project's `Binaries/Linux`). Not one
/// an agent started (its environment says so, [`agents_started`]), not one drawn off screen or
/// with no renderer, which is a test, not play, and not the editor's command-line twin or one of
/// Unreal's helper programs (a trace or cache server, a shader compiler), which outlive the editor
/// that started them: anything under an engine install's `Engine/Binaries` is the engine's.
fn unreal_game(comm: &str, cmdline: &str, exe: &str, agents: bool) -> Option<String> {
    if agents {
        return None;
    }
    let has = |flag: &str| cmdline.split_whitespace().any(|arg| arg.eq_ignore_ascii_case(flag));
    if has("-RenderOffscreen") || has("-nullrhi") || has("-unattended") {
        return None;
    }
    let name = exe.rsplit('/').next().unwrap_or_default();
    if comm.starts_with("UnrealEditor") {
        // `UnrealEditor-Cmd`, whose name the kernel cuts to `UnrealEditor-Cm`, runs commandlets.
        let command_line = comm.starts_with("UnrealEditor-Cm") || name.starts_with("UnrealEditor-Cmd");
        return (has("-game") && !command_line).then(|| "your game in the Unreal editor".into());
    }
    let helper = UNREAL_HELPERS.iter().any(|helper| name.starts_with(helper)) || name.contains("ShaderCompile");
    (exe.contains("/Binaries/Linux/") && !exe.contains("/Engine/Binaries/") && !helper).then(|| format!("your game ({name})"))
}

/// Start the worker. It applies the saved setting at once — clearing a cap a previous engine
/// left on the slice — then waits for [`nudge`], polling for games only while `auto` is set.
pub fn spawn_worker(engine: &Arc<crate::engine::Engine>) {
    if !supported() || WORKER.get().is_some() {
        return;
    }
    let weak = Arc::downgrade(engine);
    let spawned = std::thread::Builder::new().name("gaming".into()).spawn(move || {
        crate::background_priority();
        // What is in force: the threads, and the ceiling asked for.
        let mut applied: Option<Option<(u32, Option<f64>)>> = None;
        let mut played = false;
        loop {
            let Some(engine) = weak.upgrade() else { return };
            if engine.is_quitting() {
                return;
            }
            let Settings { mut on, auto, threads, mut until, memory_gb } = read_settings(&engine);
            let left = until.as_deref().map(|at| remaining(at, jiff::Timestamp::now()));
            if left == Some(None) {
                turn_off(&engine);
                (on, until) = (false, None);
            }
            let left = left.flatten().filter(|left| *left < Duration::MAX);
            let game = if auto { detect() } else { None };
            let active = on || game.is_some();
            let cap = active.then_some((threads, memory_gb));
            let newly = applied != Some(cap) && set(processor(cap.map(|(threads, _)| threads)));
            if newly {
                if cap.is_some() || applied.is_some() {
                    tracing::info!(active, threads, game = game.as_deref().unwrap_or(""), "gaming mode");
                }
                applied = Some(cap);
            }
            let now = Status { supported: true, on, until, auto, threads, active, game };
            let changed = {
                let mut status = STATUS.lock().unwrap_or_else(|p| p.into_inner());
                let changed = status.as_ref() != Some(&now);
                *status = Some(now.clone());
                changed
            };
            if changed {
                engine.emit_system("gaming.changed", serde_json::to_value(&now).unwrap_or_default());
            }
            if played != now.active {
                played = now.active;
                crate::turns::playing(&engine, now.active, now.until.as_deref());
            }
            // Last, since it takes seconds: everybody has heard that the game is on.
            if newly && active {
                if applied.flatten().is_some() && memory_gb.is_some_and(|gb| gb <= 0.0) {
                    set(vec!["MemoryHigh=infinity".into()]);
                }
                give_memory(&engine, memory_gb);
            }
            drop(engine);
            match (auto, left) {
                (true, left) => std::thread::park_timeout(left.map_or(POLL, |left| left.min(POLL))),
                // A long sleep is a clock that may be changed under it: look again every minute.
                (false, Some(left)) => std::thread::park_timeout(left.min(Duration::from_secs(60))),
                (false, None) => std::thread::park(),
            }
        }
    });
    match spawned {
        Ok(handle) => {
            let _ = WORKER.set(handle.thread().clone());
        }
        Err(error) => tracing::warn!(error = %error, "could not start the gaming mode worker"),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_persons_own_unreal_game_counts_and_an_agents_test_does_not() {
        let editor = "/opt/UE/Engine/Binaries/Linux/UnrealEditor";
        assert_eq!(unreal_game("UnrealEditor", "UnrealEditor /g/Game.uproject -game -windowed", editor, false).as_deref(), Some("your game in the Unreal editor"));
        assert_eq!(unreal_game("UnrealEditor", "UnrealEditor /g/Game.uproject", editor, false), None, "the editor alone is work");
        assert_eq!(unreal_game("UnrealEditor", "UnrealEditor /g/Game.uproject -game", editor, true), None, "an agent's playtest");
        assert_eq!(unreal_game("UnrealEditor", "UnrealEditor /g/Game.uproject -game -RenderOffscreen", editor, false), None);
        let packaged = "/g/Packaged/Linux/Game/Binaries/Linux/Game-Linux-Shipping";
        assert_eq!(unreal_game("Game-Linux-Shi", packaged, packaged, false).as_deref(), Some("your game (Game-Linux-Shipping)"));
        assert_eq!(unreal_game("ShaderCompileW", "x", "/opt/UE/Engine/Binaries/Linux/ShaderCompileWorker", false), None);
    }

    #[test]
    fn unreals_own_helper_programs_are_never_a_game() {
        // What an editor leaves running, seen on the owner's machine: the trace server outlives
        // the editor, reparented, with no Relay identity, and read as "your game".
        let trace = "/home/a/Applications/UE_5.9.0/Engine/Binaries/Linux/UnrealTraceServer";
        assert_eq!(unreal_game("UnrealTraceServ", "../../../Engine/Binaries/Linux/UnrealTraceServer fork --sponsor=2754139", trace, false), None);
        for helper in ["zenserver", "CrashReportClient", "EpicWebHelper", "UnrealInsights", "ShaderCompileWorker", "SomeToolNobodyListed"] {
            let exe = format!("/opt/UE/Engine/Binaries/Linux/{helper}");
            assert_eq!(unreal_game(&helper[..helper.len().min(15)], &exe, &exe, false), None, "{helper}");
        }
        // A packaged build carries a few of the engine's programs in its own folder too.
        for helper in ["CrashReportClient", "zenserver", "UnrealTraceServer", "EpicWebHelper"] {
            let exe = format!("/g/Packaged/Linux/Game/Binaries/Linux/{helper}");
            assert_eq!(unreal_game(&helper[..helper.len().min(15)], &exe, &exe, false), None, "{helper}");
        }
        // The editor's command-line twin runs commandlets, whatever its switches say.
        let cmd = "/opt/UE/Engine/Binaries/Linux/UnrealEditor-Cmd";
        assert_eq!(unreal_game("UnrealEditor-Cm", "UnrealEditor-Cmd /g/Game.uproject -game", cmd, false), None);
        // The person's own play still counts: the editor with -game, and a packaged build.
        assert_eq!(unreal_game("UnrealEditor", "UnrealEditor /g/GameTest.uproject /Game/Maps/Lvl_Home -game -windowed", "/opt/UE/Engine/Binaries/Linux/UnrealEditor", false).as_deref(), Some("your game in the Unreal editor"));
        let packaged = "/home/a/Games/Penitent/Penitent/Binaries/Linux/Penitent";
        assert_eq!(unreal_game("Penitent", packaged, packaged, false).as_deref(), Some("your game (Penitent)"));
    }

    #[test]
    fn what_an_agent_started_is_its_own_however_it_was_started() {
        let env = |vars: &[&str]| vars.iter().flat_map(|v| v.bytes().chain([0])).collect::<Vec<u8>>();
        // In its own shell, through `relay turn` (whose run inherits the shell), or left running.
        assert!(agents_started(&env(&["HOME=/h", "RELAY_SESSION=spry-kestrel", "PATH=/bin"])));
        // Opened by the Unreal tools, which take the agent's identity off and mark it instead.
        assert!(agents_started(&env(&["HOME=/h", "RELAY_STARTED_BY=spry-kestrel"])));
        assert!(agents_started(b"HOME=/h\0RELAY_STARTED_BY=x"), "no NUL after the last");
        assert!(!agents_started(&env(&["HOME=/h", "PATH=/bin"])), "the person's own");
        assert!(!agents_started(&env(&["XRELAY_SESSION=a", "RELAY_STARTED_BYX=a", "MY_RELAY_STARTED_BY=a"])));
        let editor = "/opt/UE/Engine/Binaries/Linux/UnrealEditor";
        let agents = agents_started(&env(&["RELAY_STARTED_BY=spry-kestrel"]));
        assert_eq!(unreal_game("UnrealEditor", "UnrealEditor /g/GameTest.uproject /Engine/Maps/Entry?game=/Script/GameTest.GTBossMode -game -windowed", editor, agents), None, "an agent's boss test on screen");
    }

    #[test]
    fn nothing_on_this_machine_reads_as_a_game_in_tests() {
        // The detector must not mistake ordinary processes for games: in a test run none of
        // the names it looks for is running unless a game really is.
        let found = detect();
        if let Some(game) = &found {
            assert!(game.contains("Steam") || game == "gamescope" || game.contains("Lutris"), "{game}");
        }
    }

    #[test]
    fn the_time_chosen_ends_it_and_an_unreadable_one_does_not() {
        let now: jiff::Timestamp = "2026-12-14T20:00:00Z".parse().unwrap();
        assert_eq!(remaining("2026-12-14T15:00:30-05:00", now), Some(Duration::from_secs(30)));
        assert_eq!(remaining("2026-12-14T20:00:00Z", now), None);
        assert_eq!(remaining("2026-12-14T19:00:00Z", now), None);
        assert_eq!(remaining("tonight", now), Some(Duration::MAX));
    }

    #[test]
    fn memory_goes_back_a_piece_at_a_time_and_only_while_the_game_is_on() {
        const GB: u64 = 1 << 30;
        assert_eq!((ceiling(None, 32 * GB), ceiling(None, 8 * GB)), (Some(8 * GB), Some(4 * GB)), "never so little that the agents do not fit");
        assert_eq!((ceiling(Some(6.0), 32 * GB), ceiling(Some(0.0), 32 * GB)), (Some(6 * GB), None));
        assert_eq!(processor(Some(2))[0], "CPUQuota=200%");
        assert!(processor(None).contains(&"MemoryHigh=infinity".to_string()), "the ceiling goes with the cap");

        // A group that holds `held` and cannot go under `least`: what is in use.
        let run = |held: u64, least: u64, ceiling: u64, pieces: usize| {
            let (held, asked) = (std::cell::Cell::new(held), std::cell::RefCell::new(Vec::new()));
            let went = push_out(ceiling, || Some(held.get()), |bytes| {
                asked.borrow_mut().push(bytes);
                held.set(held.get().saturating_sub(bytes).max(least));
            }, || asked.borrow().len() < pieces);
            assert!(asked.borrow().iter().all(|bytes| *bytes <= PIECE));
            (went, held.get())
        };
        assert_eq!(run(12 * GB, 0, 8 * GB, 100), (4 * GB, 8 * GB));
        assert_eq!(run(12 * GB, 11 * GB, 8 * GB, 100), (GB, 11 * GB), "what is in use stays");
        assert_eq!(run(6 * GB, 0, 8 * GB, 100), (0, 6 * GB), "under the ceiling nothing goes");
        assert_eq!(run(12 * GB, 0, 8 * GB, 2), (2 * PIECE, 12 * GB - 2 * PIECE), "the game ended after two");
        assert_eq!(push_out(0, || None, |_| panic!("no such group"), || true), 0);
    }

    #[test]
    fn status_before_the_worker_starts_is_off_with_the_default_cap() {
        let status = status();
        assert!(!status.active || status.on || status.game.is_some());
        assert!(status.threads >= 1);
    }
}
