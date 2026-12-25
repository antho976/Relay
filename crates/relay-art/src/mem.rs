//! How much memory there is for a call, and turns at what takes much of it. A picture painted at 4096 px holds over a
//! gigabyte while it is painted, and a daemon paints for whoever asks: three at once were one too many, and all three were lost.

use std::sync::{Condvar, Mutex};
use std::time::{Duration, Instant};

/// The C library puts what is larger than this in a place of its own, which goes back to the machine the moment it is
/// freed. Left to itself it raises that to 32 MB as soon as something so large was freed once, and then keeps every
/// picture and list of points in a heap for each thread: a hand painted at 4096 px took 2.6 GB so, and takes 1.8.
pub fn tidy() {
    #[cfg(all(target_os = "linux", target_env = "gnu"))]
    {
        extern "C" { fn mallopt(what: i32, to: i32) -> i32; }
        const MMAP_THRESHOLD: i32 = -3;
        // SAFETY: takes no pointer, and is called before any thread is started.
        unsafe { mallopt(MMAP_THRESHOLD, 1 << 20) };
    }
}

/// Bytes this program may still take: what the machine has left, or what the tightest limit it runs under leaves; `None` where neither is said.
pub fn left() -> Option<usize> {
    let of = std::fs::read_to_string("/proc/meminfo").ok()?;
    let mut least = of.lines().find_map(|l| l.strip_prefix("MemAvailable:")?.trim().strip_suffix("kB")?.trim().parse::<usize>().ok())? << 10;
    let group = std::fs::read_to_string("/proc/self/cgroup").unwrap_or_default();
    let mut at = std::path::PathBuf::from("/sys/fs/cgroup").join(group.lines().find_map(|l| l.strip_prefix("0::/")).unwrap_or(""));
    let read = |p: std::path::PathBuf| std::fs::read_to_string(p).ok()?.trim().parse::<usize>().ok();
    while at.starts_with("/sys/fs/cgroup") {
        if let (Some(most), Some(now)) = (read(at.join("memory.max")), read(at.join("memory.current"))) {
            // What it read of files counts for it, and goes when something else needs the room.
            let files = std::fs::read_to_string(at.join("memory.stat")).ok().and_then(|s| s.lines().find_map(|l| l.strip_prefix("file ")?.parse::<usize>().ok())).unwrap_or(0);
            least = least.min(most.saturating_sub(now.saturating_sub(files)));
        }
        if !at.pop() { break }
    }
    Some(least)
}

/// What calls are at that takes much, each with how much it takes.
struct Turns(Mutex<Vec<(u64, u64, usize)>>, Condvar);

static AT: Turns = Turns(Mutex::new(Vec::new()), Condvar::new());

/// So many bytes are taken for as long as this lives.
pub struct Turn(u64, &'static Turns);

impl Drop for Turn {
    fn drop(&mut self) {
        self.1.0.lock().unwrap_or_else(|e| e.into_inner()).retain(|t| t.0 != self.0);
        self.1.1.notify_all();
    }
}

/// Longer than this nobody waits: whoever is before them may wait for something of theirs.
const MOST: Duration = Duration::from_secs(90);

/// Waits until there is room for `bytes` more beside what other calls are at. A call never waits for itself, nor anyone
/// when nobody else is at work: what does not fit then would not fit later.
pub fn turn(bytes: usize) -> Turn { turn_in(&AT, crate::jobs::call().unwrap_or(0) as u64, bytes, &left, MOST) }

fn turn_in(at: &'static Turns, who: u64, bytes: usize, left: &dyn Fn() -> Option<usize>, most: Duration) -> Turn {
    static N: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
    let id = N.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
    let from = Instant::now();
    let mut all = at.0.lock().unwrap_or_else(|e| e.into_inner());
    let mut _said = None;
    while all.iter().any(|t| t.1 != who) && from.elapsed() < most {
        // What the others took a moment ago is not all in use yet: as if none of it were.
        let theirs: usize = all.iter().map(|t| t.2).sum();
        if left().is_none_or(|l| theirs + bytes <= l / 4 * 3) { break }
        if _said.is_none() { _said = crate::jobs::doing(|| "waits for memory another call is using".into()) }
        all = at.1.wait_timeout(all, Duration::from_millis(500)).unwrap_or_else(|e| e.into_inner()).0;
        // One that was told to end does so here.
        drop(all);
        crate::jobs::go_on();
        all = at.0.lock().unwrap_or_else(|e| e.into_inner());
    }
    all.push((id, who, bytes));
    Turn(id, at)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn one_waits_for_what_another_holds_and_never_for_itself() {
        // Turns of its own: other tests paint meanwhile.
        static AT: Turns = Turns(Mutex::new(Vec::new()), Condvar::new());
        let few = || Some(1000usize);
        let a = turn_in(&AT, 1, 700, &few, MOST);
        let from = Instant::now();
        // More of its own goes at once.
        let b = turn_in(&AT, 1, 700, &few, MOST);
        assert!(from.elapsed() < Duration::from_millis(400));
        let t = std::thread::spawn(move || { let from = Instant::now(); let _c = turn_in(&AT, 2, 700, &|| Some(1000), MOST); from.elapsed() });
        std::thread::sleep(Duration::from_millis(700));
        drop((a, b));
        let waited = t.join().unwrap();
        assert!(waited >= Duration::from_millis(500) && waited < Duration::from_secs(20), "{waited:?}");
        // And not for ever.
        let _a = turn_in(&AT, 1, 700, &few, MOST);
        let from = Instant::now();
        let _c = turn_in(&AT, 2, 700, &few, Duration::from_millis(600));
        assert!(from.elapsed() < Duration::from_secs(20));
    }

    #[test]
    fn there_is_some_left() { assert!(left().is_none_or(|l| l > 1 << 20)) }
}
