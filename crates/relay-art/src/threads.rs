//! How many threads a request may use, and the pool that runs it at that width.
//!
//! The default is every thread the machine has. Two things narrow it: `RELAY_ART_THREADS`, and
//! the CPU quota of the cgroup the process runs in. The daemon is started by an agent, so it
//! lives in that agent's scope under Relay's `relay-agents.slice`, which gaming mode caps with
//! `CPUQuota` (relay-core `gaming.rs`). Reading the quota before each request means a build
//! started while a game runs uses as many threads as the cap allows, instead of sixteen threads
//! taking turns on two threads' worth of time; when the game closes, the next request is wide
//! again. Pools are kept per width, so switching costs nothing after the first time.

use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex, OnceLock};
use std::time::{Duration, Instant};

/// How long one reading of the quota is trusted: a request costs no file reads when many come
/// close together, and a change in gaming mode is seen within this.
const FRESH: Duration = Duration::from_millis(500);

/// Room for each thread's stack: a shape is made of shapes, as deep as a recipe nests them. Only what is used of it is memory.
const STACK: usize = 64 << 20;

/// The threads a request may use now.
pub fn allowed() -> usize {
    static LAST: Mutex<Option<(Instant, usize)>> = Mutex::new(None);
    let mut last = LAST.lock().unwrap_or_else(|e| e.into_inner());
    if let Some((at, n)) = *last {
        if at.elapsed() < FRESH {
            return n;
        }
    }
    let machine = std::thread::available_parallelism().map_or(1, |n| n.get());
    let asked = std::env::var("RELAY_ART_THREADS").ok().and_then(|s| s.trim().parse::<usize>().ok()).filter(|&n| n > 0);
    let n = [Some(machine), asked, cgroup_quota()].into_iter().flatten().min().unwrap_or(1).max(1);
    *last = Some((Instant::now(), n));
    n
}

/// Runs `f` on a pool of [`allowed`] threads; everything it starts with rayon stays inside.
pub fn run<R: Send>(f: impl FnOnce() -> R + Send) -> R {
    static POOLS: OnceLock<Mutex<HashMap<usize, Arc<rayon::ThreadPool>>>> = OnceLock::new();
    let n = allowed();
    let pool = {
        let mut pools = POOLS.get_or_init(Default::default).lock().unwrap_or_else(|e| e.into_inner());
        match pools.get(&n) {
            Some(p) => p.clone(),
            None => match rayon::ThreadPoolBuilder::new().num_threads(n).stack_size(STACK).thread_name(move |i| format!("art-{n}-{i}")).build() {
                Ok(p) => pools.entry(n).or_insert(Arc::new(p)).clone(),
                // No new threads to be had: run on whatever pool is there.
                Err(_) => return f(),
            },
        }
    };
    pool.install(f)
}

/// What `slot` holds, made by the first that asks for it, for something many threads of one loop ask for at once.
/// `make` runs on one thread of its own, waited for by a plain join: were it to split its work on the loop's own pool,
/// the thread that waits for the rest of it would take up another turn of the loop meanwhile, which asks for this slot
/// and waits for itself for ever.
pub fn once<T: Send + Sync>(slot: &OnceLock<T>, make: impl FnOnce() -> T + Send) -> &T {
    made(slot, 1, make)
}

/// [`once`] for what is much work: on a few threads of its own.
pub fn once_wide<T: Send + Sync>(slot: &OnceLock<T>, make: impl FnOnce() -> T + Send) -> &T {
    made(slot, allowed().min(6), make)
}

fn made<T: Send + Sync>(slot: &OnceLock<T>, n: usize, make: impl FnOnce() -> T + Send) -> &T {
    slot.get_or_init(|| std::thread::scope(|s| s.spawn(|| match rayon::ThreadPoolBuilder::new().num_threads(n).stack_size(STACK).build() {
        Ok(p) => p.install(make),
        Err(e) => panic!("no thread to make it on: {e}"),
    }).join()).unwrap_or_else(|e| std::panic::resume_unwind(e)))
}

/// The tightest `cpu.max` from this process's cgroup up to the root, in whole threads (rounded
/// up). None where there is no cgroup v2 or no quota.
fn cgroup_quota() -> Option<usize> {
    let line = std::fs::read_to_string("/proc/self/cgroup").ok()?;
    // cgroup v2: one line "0::/path".
    let rel = line.lines().find_map(|l| l.strip_prefix("0::"))?.trim().trim_start_matches('/');
    let mut dir = PathBuf::from("/sys/fs/cgroup").join(rel);
    let mut best: Option<usize> = None;
    loop {
        if let Some(n) = read_max(&dir.join("cpu.max")) {
            best = Some(best.map_or(n, |b| b.min(n)));
        }
        if dir == Path::new("/sys/fs/cgroup") || !dir.pop() {
            break;
        }
    }
    best
}

/// `cpu.max` is "max 100000" (no quota) or "<quota> <period>" in microseconds.
fn read_max(file: &Path) -> Option<usize> {
    parse_max(&std::fs::read_to_string(file).ok()?)
}

fn parse_max(text: &str) -> Option<usize> {
    let mut it = text.split_whitespace();
    let quota: f64 = it.next()?.parse().ok()?;
    let period: f64 = it.next()?.parse().ok()?;
    (period > 0.).then(|| ((quota / period).ceil() as usize).max(1))
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Nothing that is made once is made on the threads of whoever asks for it first, which would freeze: see [`once`].
    #[test]
    fn what_is_made_once_is_made_apart() {
        fn look(d: &Path, out: &mut Vec<String>) {
            for e in std::fs::read_dir(d).unwrap().map(|e| e.unwrap().path()) {
                if e.is_dir() { look(&e, out); continue }
                if e.extension().is_none_or(|x| x != "rs") || e.ends_with("src/threads.rs") { continue }
                let text = std::fs::read_to_string(&e).unwrap();
                let lines: Vec<&str> = text.lines().collect();
                for (i, l) in lines.iter().enumerate().filter(|(_, l)| l.contains(".get_or_init(") && !l.trim_start().starts_with("//")) {
                    // To the end of what it is made by: the first line that is no deeper than this one.
                    let deep = |l: &str| l.len() - l.trim_start().len();
                    let of = lines[i + 1..].iter().take_while(|x| x.trim().is_empty() || deep(x) > deep(l));
                    if std::iter::once(l).chain(of).any(|x| ["par_", "rayon::", "Bvh::new(", "Winding::new("].iter().any(|w| x.contains(w))) {
                        out.push(format!("{}:{}", e.display(), i + 1));
                    }
                }
            }
        }
        let mut found = Vec::new();
        look(&Path::new(env!("CARGO_MANIFEST_DIR")).join("src"), &mut found);
        // One turn of a loop asks for its own there, and nobody else does.
        found.retain(|f| !["rig/poke.rs", "rig/sense.rs"].iter().any(|own| f.contains(own)));
        assert!(found.is_empty(), "made with threads::once() they cannot freeze: {found:#?}");
    }

    /// What a loop's threads all want at once, made with work that is itself shared out, does not wait for itself.
    #[test]
    fn a_thing_wanted_by_a_whole_loop_is_made_once() {
        use rayon::prelude::*;
        use std::sync::atomic::{AtomicUsize, Ordering};
        let (tell, told) = std::sync::mpsc::channel();
        std::thread::spawn(move || {
            let pool = rayon::ThreadPoolBuilder::new().num_threads(4).build().unwrap();
            let made = AtomicUsize::new(0);
            for _ in 0..50 {
                let slot = OnceLock::new();
                let all: u64 = pool.install(|| (0..64u32).into_par_iter().with_max_len(1).map(|i| u64::from(i) + *once(&slot, || {
                    made.fetch_add(1, Ordering::Relaxed);
                    (0..64u32).into_par_iter().with_max_len(1).map(|x| { std::thread::sleep(Duration::from_micros(20)); u64::from(x) }).sum::<u64>()
                })).sum());
                assert_eq!(all, 2016 + 64 * 2016);
            }
            let _ = tell.send(made.load(Ordering::Relaxed));
        });
        assert_eq!(told.recv_timeout(Duration::from_secs(60)), Ok(50), "it waits for itself");
    }

    #[test]
    fn a_quota_reads_as_whole_threads() {
        assert_eq!(parse_max("max 100000\n"), None);
        assert_eq!(parse_max("200000 100000\n"), Some(2));
        assert_eq!(parse_max("150000 100000"), Some(2));
        assert_eq!(parse_max("10000 100000"), Some(1));
        assert_eq!(parse_max(""), None);
    }

    #[test]
    fn work_runs_at_the_allowed_width() {
        let n = run(rayon::current_num_threads);
        assert_eq!(n, allowed());
    }
}
