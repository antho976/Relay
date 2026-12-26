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

/// Sees that `bytes` can be taken: of what earlier calls left goes what was used longest ago, as much as is short.
pub fn make_room(bytes: usize) {
    let short = left().map_or(0, |l| bytes.saturating_sub(l));
    if short == 0 { return }
    if let Some(n) = crate::keep::live() { if crate::keep::down_to(n.saturating_sub(short)) > 0 { crate::daemon::give_back() } }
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

/// What the largest calls take at their most, a figure painted at 4096 px and drawn; with what the daemon holds besides.
const ONE: usize = 2400 << 20;

static IN: Turns = Turns(Mutex::new(Vec::new()), Condvar::new());

/// Waits until there is room for one more whole call beside those at work, each taken for a large one: what it will come to
/// is not known before. The first always goes on, and what other figures left makes room for it. So with little room calls are answered in turn, and none is lost.
/// It holds nothing while it waits, so nobody can be waiting for it.
pub fn room() -> Turn {
    let t = room_in(&IN, crate::jobs::call().unwrap_or(0) as u64, &left, &|| crate::daemon::resident() as usize);
    make_room(ONE);
    t
}

fn room_in(at: &'static Turns, who: u64, left: &dyn Fn() -> Option<usize>, held: &dyn Fn() -> usize) -> Turn {
    static N: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
    let id = N.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
    let (mut _said, mut given) = (None, false);
    loop {
        crate::jobs::go_on();
        let mut all = at.0.lock().unwrap_or_else(|e| e.into_inner());
        let more = (all.len() * ONE).saturating_sub(held()) + ONE;
        let short = left().map_or(0, |l| more.saturating_sub(l));
        if all.is_empty() || short == 0 {
            all.push((id, who, ONE));
            return Turn(id, at);
        }
        if given { drop(at.1.wait_timeout(all, Duration::from_millis(500)).unwrap_or_else(|e| e.into_inner())); continue }
        drop(all);
        // What earlier calls left goes first, where that can make the room: letting go of a little helps nobody and is made again.
        // What is in hand stays: it is what the calls at work and the next edit start from, and there is only a wait to save.
        if crate::keep::live().is_some_and(|n| n >= short) && crate::keep::spare(short) > 0 { crate::daemon::give_back() }
        given = true;
        _said = crate::jobs::doing(|| "waits for its turn: there is not memory enough for one more call beside those at work".into());
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn calls_go_in_turn_where_there_is_room_for_one() {
        static AT: Turns = Turns(Mutex::new(Vec::new()), Condvar::new());
        let four = || Some(3 << 30);
        let a = room_in(&AT, 1, &four, &|| 1 << 30);
        let t = std::thread::spawn(move || { let from = Instant::now(); let _b = room_in(&AT, 2, &|| Some(3 << 30), &|| 1 << 30); from.elapsed() });
        std::thread::sleep(Duration::from_millis(700));
        drop(a);
        assert!(t.join().unwrap() >= Duration::from_millis(500));
        // And side by side where there is more.
        let many = || Some(12 << 30);
        let from = Instant::now();
        let _c = [1, 2, 3].map(|w| room_in(&AT, w, &many, &|| 1 << 30));
        assert!(from.elapsed() < Duration::from_millis(400));
    }

    #[test]
    fn a_call_that_waits_leaves_what_others_have_in_hand() {
        // Room for one, and one is at work: the second waits, and what the first has kept is still there when its turn comes.
        struct Kept(u64, std::sync::atomic::AtomicBool);
        impl crate::keep::Store for Kept {
            fn oldest(&self) -> Option<u64> { Some(self.0) }
            fn drop_before(&self, at: u64) -> usize { if self.0 < at { self.1.store(true, std::sync::atomic::Ordering::Relaxed); return 1 } 0 }
            fn many(&self) -> usize { 1 }
        }
        let kept = std::sync::Arc::new(Kept(crate::keep::used(), Default::default()));
        let weak = std::sync::Arc::downgrade(&kept);
        crate::keep::know(weak);
        static AT: Turns = Turns(Mutex::new(Vec::new()), Condvar::new());
        let few = || Some(ONE - 1);
        let a = room_in(&AT, 1, &few, &|| usize::MAX);
        let t = std::thread::spawn(|| drop(room_in(&AT, 2, &|| Some(ONE - 1), &|| usize::MAX)));
        std::thread::sleep(Duration::from_millis(700));
        drop(a);
        t.join().unwrap();
        assert!(!kept.1.load(std::sync::atomic::Ordering::Relaxed), "a call that only waited took what was kept");
    }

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
