//! The calls that are being answered: what each does now, and whether anybody still waits for its answer. So a call that has
//! been silent for long can say what it waits for, and one whose client went away ends at the next place that asks
//! ([`go_on`]) instead of working for nobody while others wait.

use serde_json::{json, Value};
use std::cell::RefCell;
use std::os::fd::{AsRawFd, OwnedFd};
use std::os::unix::net::UnixStream;
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, Once, OnceLock};
use std::time::{Duration, Instant};

/// How long a call nobody waits for may go on where nothing asks: after that a daemon with no other call ends itself.
const LEFT: Duration = Duration::from_secs(10);

pub struct Job {
    of: String,
    begun: Instant,
    /// What it does now, the last begun last.
    doing: Mutex<Vec<(u64, String, Instant)>>,
    /// Since when nobody waits for it.
    gone: OnceLock<Instant>,
    line: Option<Arc<OwnedFd>>,
}

static ALL: Mutex<Vec<Arc<Job>>> = Mutex::new(Vec::new());

thread_local! {
    /// The call this thread works for.
    static MINE: RefCell<Option<Arc<Job>>> = const { RefCell::new(None) };
    /// The connection this thread answers.
    static LINE: RefCell<Option<Arc<OwnedFd>>> = const { RefCell::new(None) };
}

/// What a call that nobody waits for ends with: no fault, and nothing is printed for it.
pub struct Gone;

/// A call from here on, until this is let go of.
pub struct Begun(Arc<Job>);

pub fn begin(of: String) -> Begun {
    let job = Arc::new(Job { of, begun: Instant::now(), doing: Mutex::default(), gone: OnceLock::new(), line: LINE.with_borrow(Clone::clone) });
    ALL.lock().unwrap_or_else(|e| e.into_inner()).push(job.clone());
    hand(Some(job.clone()));
    Begun(job)
}

impl Drop for Begun {
    fn drop(&mut self) {
        ALL.lock().unwrap_or_else(|e| e.into_inner()).retain(|j| !Arc::ptr_eq(j, &self.0));
        hand(None);
    }
}

/// The call this thread works for, to give to the threads it starts.
pub fn mine() -> Option<Arc<Job>> { MINE.with_borrow(Clone::clone) }

/// This thread works for that call.
pub fn hand(job: Option<Arc<Job>>) { MINE.with_borrow_mut(|m| *m = job) }

/// Ends the call this thread works for when nobody waits for it any more. Asked wherever much is done bit by bit.
pub fn go_on() {
    if left() { std::panic::resume_unwind(Box::new(Gone)) }
}

/// The program ends: no call goes on.
static OVER: AtomicBool = AtomicBool::new(false);

/// Whether the calls end because the program does.
pub fn over() -> bool { OVER.load(Ordering::Relaxed) }

/// Whether nobody waits for the call this thread works for, or there will be nobody to answer it.
pub fn left() -> bool { over() || MINE.with_borrow(|m| m.as_ref().is_some_and(|j| j.gone.get().is_some())) }

/// What is said to be done while this is held.
pub struct Doing(Option<(Arc<Job>, u64)>);

pub fn doing(what: impl FnOnce() -> String) -> Doing {
    static NEXT: AtomicU64 = AtomicU64::new(0);
    go_on();
    Doing(mine().map(|j| {
        let n = NEXT.fetch_add(1, Ordering::Relaxed);
        j.doing.lock().unwrap_or_else(|e| e.into_inner()).push((n, what(), Instant::now()));
        (j, n)
    }))
}

impl Drop for Doing {
    fn drop(&mut self) {
        if let Some((j, n)) = &self.0 { j.doing.lock().unwrap_or_else(|e| e.into_inner()).retain(|d| d.0 != *n) }
    }
}

/// What a request is called: `render art/lamp.star`.
pub fn called(req: &Value) -> String {
    let of = ["recipe", "path", "a", "kind"].iter().find_map(|k| req[k].as_str());
    [req["op"].as_str().unwrap_or("?"), of.unwrap_or("")].join(" ").trim_end().to_string()
}

/// Every call that is being answered, the oldest first.
pub fn all() -> Value {
    let all = ALL.lock().unwrap_or_else(|e| e.into_inner());
    json!(all.iter().map(|j| {
        let d = j.doing.lock().unwrap_or_else(|e| e.into_inner());
        let mut v = json!({"call": j.of, "seconds": j.begun.elapsed().as_secs()});
        // Of many things done side by side the two that took longest say most.
        if !d.is_empty() { v["doing"] = json!(d.iter().rev().take(2).map(|d| format!("{} ({} s)", d.1, d.2.elapsed().as_secs())).collect::<Vec<_>>()) }
        if j.gone.get().is_some() { v["nobody_waits"] = json!(true) }
        v
    }).collect::<Vec<_>>())
}

/// What a client says of its own call that has had no answer for so many seconds, from what [`all`] told it.
pub fn silent(own: &str, seconds: u64, all: &Value) -> String {
    let empty = Vec::new();
    let all = all.as_array().unwrap_or(&empty);
    let at = |v: &Value| v["seconds"].as_u64().unwrap_or(0);
    let mine = all.iter().enumerate().filter(|(_, v)| v["call"] == own).min_by_key(|(_, v)| at(v).abs_diff(seconds)).map(|(i, _)| i);
    let does = |v: &Value| v["doing"].as_array().filter(|d| !d.is_empty()).map(|d| d.iter().filter_map(Value::as_str).collect::<Vec<_>>().join(", ")).unwrap_or_else(|| "at work".into());
    let mut said = match mine {
        Some(i) => format!("{own}: no answer yet after {seconds} s; {}", does(&all[i])),
        None => format!("{own}: no answer yet after {seconds} s, and the daemon knows of no such call: stop this one and ask again"),
    };
    let beside: Vec<String> = all.iter().enumerate().filter(|(i, _)| Some(*i) != mine).take(3).map(|(_, v)| format!("{} for {} s, {}", v["call"].as_str().unwrap_or("?"), at(v), does(v))).collect();
    if !beside.is_empty() { said += &format!(". Beside it: {}", beside.join("; ")) }
    said
}

/// The calls this thread answers from here on come over this connection: they end when it does.
pub fn listen(to: &UnixStream) {
    static WATCH: Once = Once::new();
    LINE.with_borrow_mut(|l| *l = to.try_clone().ok().map(|s| Arc::new(OwnedFd::from(s))));
    WATCH.call_once(|| {
        let _ = std::thread::Builder::new().name("who-waits".into()).spawn(|| loop {
            std::thread::sleep(Duration::from_millis(500));
            for j in ALL.lock().unwrap_or_else(|e| e.into_inner()).iter() {
                if j.gone.get().is_none() && j.line.as_ref().is_some_and(|l| hung_up(l.as_raw_fd())) { let _ = j.gone.set(Instant::now()); }
            }
        });
    });
}

/// Whether the other end of a connection is closed. One that only has no more to ask still waits.
fn hung_up(fd: i32) -> bool {
    #[repr(C)]
    struct Ask { fd: i32, events: i16, came: i16 }
    extern "C" { fn poll(all: *mut Ask, many: std::ffi::c_ulong, ms: i32) -> i32; }
    const ERR: i16 = 0x8;
    const HUP: i16 = 0x10;
    let mut a = Ask { fd, events: 0, came: 0 };
    // SAFETY: one such record, for as long as the call takes.
    unsafe { poll(&mut a, 1, 0) > 0 && a.came & (HUP | ERR) != 0 }
}

/// Whether there are calls, nobody waits for any of them, and they have not ended though they had the time.
pub fn stuck() -> bool {
    let all = ALL.lock().unwrap_or_else(|e| e.into_inner());
    !all.is_empty() && all.iter().all(|j| j.gone.get().is_some_and(|g| g.elapsed() > LEFT))
}

/// What the end of the program begins with: every call ends where it next asks, no more work goes to the graphics card, what it
/// is at is waited for (a shader whose code goes away while it runs is a fault of the whole card, the desktop's part of it
/// too), and it is let go of. How it was left, in a word or two.
pub fn wind_up() -> &'static str {
    static CARD: OnceLock<&'static str> = OnceLock::new();
    OVER.store(true, Ordering::Relaxed);
    // Whoever comes second waits for the first.
    CARD.get_or_init(crate::render::gpu::rest)
}

/// Ends the program, whatever its other threads are in the middle of. Not the common way out, which has the card's driver take
/// itself apart while they may still call it.
pub fn quit() -> ! {
    extern "C" { fn _exit(code: i32) -> !; }
    wind_up();
    // SAFETY: it does not come back, and what is written is written whole and then put in its place.
    unsafe { _exit(0) }
}

/// A daemon the machine tells to end (SIGTERM) ends as one that `stop` tells to: `before` is done, then [`quit`]. To be
/// asked before there are other threads, for they are to leave that word to the one that waits for it.
#[cfg(target_os = "linux")]
pub fn heed(before: impl FnOnce() + Send + 'static) {
    extern "C" {
        fn sigemptyset(set: *mut [u64; 16]) -> i32;
        fn sigaddset(set: *mut [u64; 16], which: i32) -> i32;
        fn pthread_sigmask(how: i32, set: *const [u64; 16], was: *mut [u64; 16]) -> i32;
        fn sigwait(set: *const [u64; 16], which: *mut i32) -> i32;
    }
    const BLOCK: i32 = 0;
    const TERM: i32 = 15;
    let mut set = [0; 16];
    // SAFETY: a set of signals is 1,024 bits here, and it lives as long as it is asked with.
    if unsafe { sigemptyset(&mut set) | sigaddset(&mut set, TERM) | pthread_sigmask(BLOCK, &set, std::ptr::null_mut()) } != 0 { return }
    let _ = std::thread::Builder::new().name("told-to-end".into()).spawn(move || {
        let mut which = 0;
        // SAFETY: as above.
        if unsafe { sigwait(&set, &mut which) } == 0 { before(); quit() }
    });
}

#[cfg(not(target_os = "linux"))]
pub fn heed(_: impl FnOnce() + Send + 'static) {}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_call_whose_client_went_away_ends() {
        let (here, there) = UnixStream::pair().unwrap();
        let t = std::thread::spawn(move || {
            listen(&here);
            let _job = begin("build a.star".into());
            let _now = doing(|| "counts for ever".into());
            let begun = Instant::now();
            let ended = std::panic::catch_unwind(|| crate::threads::run(|| {
                use rayon::prelude::*;
                (0..1usize << 40).into_par_iter().with_max_len(1).for_each(|_| { go_on(); std::thread::sleep(Duration::from_millis(1)) });
            }));
            ended.is_err_and(|e| e.is::<Gone>()) && begun.elapsed() < Duration::from_secs(30)
        });
        // One that has no more to say still waits for its answer.
        there.shutdown(std::net::Shutdown::Write).unwrap();
        std::thread::sleep(Duration::from_millis(1200));
        assert!(!t.is_finished(), "ended though its client waits");
        let said = silent("build a.star", 1, &all());
        assert!(said.contains("counts for ever (1 s)"), "{said}");
        drop(there);
        assert!(t.join().unwrap(), "ended as a fault");
        assert!(!all().to_string().contains("a.star"));
    }

    #[test]
    fn a_silent_call_says_what_it_waits_for() {
        let all = json!([{"call": "build b.star", "seconds": 300, "doing": ["makes SM_Chest (299 s)"]}, {"call": "render a.star", "seconds": 61, "doing": ["waits for the graphics card (58 s)"]}]);
        assert_eq!(silent("render a.star", 60, &all), "render a.star: no answer yet after 60 s; waits for the graphics card (58 s). Beside it: build b.star for 300 s, makes SM_Chest (299 s)");
        assert!(silent("render c.star", 60, &all).contains("knows of no such call"));
    }
}
