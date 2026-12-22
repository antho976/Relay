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
            None => match rayon::ThreadPoolBuilder::new().num_threads(n).thread_name(move |i| format!("art-{n}-{i}")).build() {
                Ok(p) => pools.entry(n).or_insert(Arc::new(p)).clone(),
                // No new threads to be had: run on whatever pool is there.
                Err(_) => return f(),
            },
        }
    };
    pool.install(f)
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
