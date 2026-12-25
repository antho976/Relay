//! How many threads a request may use, and the pool that runs it at that width.
//!
//! The default is every thread the machine has. Two things narrow it: `RELAY_ART_THREADS`, and
//! the CPU quota of the cgroup the process runs in. The daemon is started by an agent, so it
//! lives in that agent's scope under Relay's `relay-agents.slice`, which gaming mode caps with
//! `CPUQuota` (relay-core `gaming.rs`). Reading the quota before each request means a build
//! started while a game runs uses as many threads as the cap allows, instead of sixteen threads
//! taking turns on two threads' worth of time; when the game closes, the next request is wide
//! again. Pools are kept, so a request seldom waits for one to be made.

use std::path::{Path, PathBuf};
use std::sync::{Mutex, OnceLock};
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

/// Pools nobody works on, and how many are kept so.
static IDLE: Mutex<Vec<(usize, rayon::ThreadPool)>> = Mutex::new(Vec::new());
const KEPT: usize = 3;

/// Runs `f` on a pool of [`allowed`] threads that is its own as long as it runs; everything it starts with rayon stays inside.
/// Two requests never share one: a thread that waits for the rest of what it split takes up whatever else its pool has to do,
/// and were that another request, which waits for what the first one holds (the graphics card, a cloth that is being made), it
/// would wait for itself for ever, and so would every request after it.
pub fn run<R: Send>(f: impl FnOnce() -> R + Send) -> R { run_on(allowed(), f) }

fn run_on<R: Send>(n: usize, f: impl FnOnce() -> R + Send) -> R {
    struct Lent(Option<(usize, rayon::ThreadPool)>);
    impl Drop for Lent {
        fn drop(&mut self) {
            let Some((n, p)) = self.0.take() else { return };
            p.broadcast(|_| crate::jobs::hand(None));
            let mut idle = IDLE.lock().unwrap_or_else(|e| e.into_inner());
            idle.push((n, p));
            let old = if idle.len() > KEPT { Some(idle.remove(0)) } else { None };
            drop(idle);
            drop(old);
        }
    }
    let had = { let mut idle = IDLE.lock().unwrap_or_else(|e| e.into_inner()); let at = idle.iter().rposition(|p| p.0 == n); at.map(|i| idle.remove(i)) };
    let pool = match had {
        Some(p) => Lent(Some(p)),
        None => match rayon::ThreadPoolBuilder::new().num_threads(n).stack_size(STACK).thread_name(move |i| format!("art-{n}-{i}")).build() {
            Ok(p) => Lent(Some((n, p))),
            // No new threads to be had: run on whatever pool is there.
            Err(_) => return f(),
        },
    };
    let own = &pool.0.as_ref().expect("lent").1;
    ours(own);
    own.install(f)
}

/// The threads of `pool` work for the call this thread works for: they end with it. For a thread of no pool ([`apart`]).
fn ours(pool: &rayon::ThreadPool) {
    let job = crate::jobs::mine();
    pool.broadcast(|_| crate::jobs::hand(job.clone()));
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
    slot.get_or_init(|| apart(n, make).unwrap_or_else(|e| panic!("no thread to make it on: {e}")))
}

/// Runs `f` on `n` threads of its own, waited for by a plain join: for whoever holds what others wait for (a slot, a lock) while
/// it splits its work. All that is asked of the new pool, whose work it does too, is asked by a thread of no pool: a pool's
/// thread that waits for another pool takes up other work meanwhile, and were that one that waits for what is held here, it
/// would wait for itself for ever.
pub fn apart<R: Send>(n: usize, f: impl FnOnce() -> R + Send) -> Result<R, String> {
    let job = crate::jobs::mine();
    std::thread::scope(|s| s.spawn(|| {
        crate::jobs::hand(job);
        let pool = rayon::ThreadPoolBuilder::new().num_threads(n).stack_size(STACK).build().map_err(|e| e.to_string())?;
        ours(&pool);
        Ok(pool.install(f))
    }).join()).unwrap_or_else(|e| std::panic::resume_unwind(e))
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

    /// Twelve things of two parts each that want the same slot, on three threads: what is in it is made by a pool of its own that is
    /// told whose work it does. A pool's thread that waited for that to be told would take up the second part meanwhile.
    #[test]
    fn a_pool_is_told_whose_it_is_without_taking_up_other_work() {
        use rayon::prelude::*;
        let (tell, told) = std::sync::mpsc::channel();
        std::thread::spawn(move || {
            let pool = rayon::ThreadPoolBuilder::new().num_threads(3).build().unwrap();
            for _ in 0..100 {
                let slots: Vec<OnceLock<u32>> = (0..12).map(|_| OnceLock::new()).collect();
                pool.install(|| (0..24usize).into_par_iter().with_max_len(1).for_each(|i| {
                    slots[i / 2].get_or_init(|| apart(2, || 1).unwrap());
                }));
            }
            let _ = tell.send(());
        });
        assert_eq!(told.recv_timeout(Duration::from_secs(20)), Ok(()), "it waits for itself");
    }

    #[test]
    fn a_quota_reads_as_whole_threads() {
        assert_eq!(parse_max("max 100000\n"), None);
        assert_eq!(parse_max("200000 100000\n"), Some(2));
        assert_eq!(parse_max("150000 100000"), Some(2));
        assert_eq!(parse_max("10000 100000"), Some(1));
        assert_eq!(parse_max(""), None);
    }

    /// One call splits its work while it holds a lock, and another that wants the same lock comes meanwhile. On threads they
    /// share, the first one's thread takes up the second call while it waits for its own rest, and both wait for ever.
    #[test]
    fn a_call_that_waits_does_not_take_up_another() {
        let (tell, told) = std::sync::mpsc::channel();
        std::thread::spawn(move || {
            static CARD: Mutex<u32> = Mutex::new(0);
            let (held, holds) = std::sync::mpsc::channel();
            std::thread::scope(|s| {
                s.spawn(move || run_on(2, || {
                    let mut c = CARD.lock().unwrap();
                    held.send(()).unwrap();
                    // The other half goes to the other thread, and this one has nothing to do long before that is done.
                    rayon::join(|| std::thread::sleep(Duration::from_millis(60)), || std::thread::sleep(Duration::from_millis(600)));
                    *c += 1;
                }));
                holds.recv().unwrap();
                std::thread::sleep(Duration::from_millis(150));
                (0..3).for_each(|_| { s.spawn(|| run_on(2, || *CARD.lock().unwrap() += 1)); });
            });
            let _ = tell.send(*CARD.lock().unwrap());
        });
        assert_eq!(told.recv_timeout(Duration::from_secs(20)), Ok(4), "a call waits for itself");
    }

    #[test]
    fn work_runs_at_the_allowed_width() {
        let n = run(rayon::current_num_threads);
        assert_eq!(n, allowed());
    }
}
