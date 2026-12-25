//! The calls that are being answered, and whether anybody still waits for the answer: one whose client went away ends at the
//! next place that asks ([`go_on`]) instead of working for nobody while others wait. What each makes is said in [`crate::now`].

use serde_json::{json, Value};
use std::cell::RefCell;
use std::os::fd::{AsRawFd, OwnedFd};
use std::os::unix::net::UnixStream;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex, Once, OnceLock};
use std::time::{Duration, Instant};

/// How long a call nobody waits for may go on where nothing asks: after that a daemon with no other call ends itself.
const LEFT: Duration = Duration::from_secs(10);

pub struct Job {
    of: String,
    /// The recipe it is of.
    file: String,
    /// The folder it was asked from: whose it is.
    root: String,
    begun: Instant,
    /// Since when nobody waits for it.
    gone: OnceLock<Instant>,
    /// Why it is to end though somebody waits.
    why: OnceLock<String>,
    /// What went wrong in it first, and where.
    fault: OnceLock<String>,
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

pub fn begin(req: &Value) -> Begun {
    let job = Arc::new(Job { of: called(req), file: crate::now::file_of(req).unwrap_or_default(), root: req["root"].as_str().unwrap_or("").into(), begun: Instant::now(), gone: OnceLock::new(), why: OnceLock::new(), fault: OnceLock::new(), line: LINE.with_borrow(Clone::clone) });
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
/// Why it does.
static WHY: OnceLock<String> = OnceLock::new();
/// It ends as soon as nobody has a call here.
static LEAVING: AtomicBool = AtomicBool::new(false);

/// The program is to end once no call is at work any more.
pub fn leave_soon() { LEAVING.store(true, Ordering::Relaxed) }

pub fn leaving() -> bool { LEAVING.load(Ordering::Relaxed) }

/// Why the program ends, for those who still wait: the first who says it is heard.
pub fn because(why: String) { let _ = WHY.set(why); }

/// What a call that was ended is answered.
fn word(why: Option<&String>) -> Value {
    let why = why.map_or("nobody waited for it any more", String::as_str);
    let mut v = crate::service::fail(format!("ended: {why}. Nothing is wrong with the recipe: ask again"));
    v["ended"] = json!(why);
    v
}

/// The answer to the call this thread works for, if it did not come to its end because it was to end.
pub fn ended() -> Option<Value> {
    if !left() { return None }
    Some(word(mine().and_then(|j| j.why.get().cloned()).as_ref().or(if over() { WHY.get() } else { None })))
}

/// The calls at work for other folders than `root`, each with its folder.
pub fn others(root: &str) -> Vec<Value> {
    let all = ALL.lock().unwrap_or_else(|e| e.into_inner());
    all.iter().filter(|j| j.root != root && j.gone.get().is_none()).map(|j| json!({"call": j.of, "folder": j.root, "seconds": j.begun.elapsed().as_secs()})).collect()
}

/// Ends the calls of the folder `root`, wherever they next ask, and answers which.
pub fn end_of(root: &str, why: &str) -> Vec<Value> {
    let all = ALL.lock().unwrap_or_else(|e| e.into_inner());
    all.iter().filter(|j| j.root == root && j.gone.get().is_none()).map(|j| {
        let _ = j.why.set(why.into());
        let _ = j.gone.set(Instant::now());
        json!({"call": j.of, "seconds": j.begun.elapsed().as_secs()})
    }).collect()
}

/// Keeps what goes wrong first in a call, with its place: whoever waits for the thread it happened on hears neither.
pub fn heed_faults() {
    static ONCE: Once = Once::new();
    ONCE.call_once(|| {
        let was = std::panic::take_hook();
        std::panic::set_hook(Box::new(move |i| {
            let what = i.payload().downcast_ref::<&str>().map(|s| s.to_string()).or_else(|| i.payload().downcast_ref::<String>().cloned()).unwrap_or_else(|| "no message".into());
            // It may be asked for while the thread goes away, or while its own slot is in use.
            let job = MINE.try_with(|m| m.try_borrow().ok().and_then(|j| j.clone())).ok().flatten();
            if let Some(j) = job { let _ = j.fault.set(format!("{what}, at {}", i.location().map_or_else(|| "a place it does not know".into(), |l| format!("{}:{}", l.file(), l.line())))); }
            was(i);
        }));
    });
}

/// What went wrong first in the call this thread works for.
pub fn fault() -> Option<String> { mine().and_then(|j| j.fault.get().cloned()) }

/// Whether the calls end because the program does.
pub fn over() -> bool { OVER.load(Ordering::Relaxed) }

/// Whether nobody waits for the call this thread works for, or there will be nobody to answer it.
pub fn left() -> bool { over() || MINE.with_borrow(|m| m.as_ref().is_some_and(|j| j.gone.get().is_some())) }

/// Whether a request is work, and not only a question to the daemon.
pub fn is_work(req: &Value) -> bool { !matches!(req["op"].as_str(), Some("ping" | "spec" | "stats" | "now")) }

/// Something to know the call by that this thread works for.
pub fn call() -> Option<usize> { mine().map(|j| Arc::as_ptr(&j) as usize) }

/// [`crate::now::doing`] for the recipe of the call this thread works for; nothing is said where there is no call.
pub fn doing(what: impl FnOnce() -> String) -> Option<crate::now::Said> {
    go_on();
    mine().map(|j| crate::now::doing(&j.file, what()))
}

/// What is being made for a recipe, for a call that asks after it: if nothing says so, whether there is such a call at all.
pub fn now(file: &str) -> Option<String> {
    let said = crate::now::said(Some(file));
    if said.is_some() || file.is_empty() { return said }
    let known = ALL.lock().unwrap_or_else(|e| e.into_inner()).iter().any(|j| j.file == file);
    Some(if known { "at work" } else { "the daemon knows of no such call any more; if this goes on, stop it and ask again" }.into())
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
        let d = crate::now::of_call(Arc::as_ptr(j) as usize);
        let mut v = json!({"call": j.of, "seconds": j.begun.elapsed().as_secs()});
        // Of many things done side by side the two that took longest say most.
        if !d.is_empty() { v["doing"] = json!(d[..d.len().min(2)]) }
        if j.gone.get().is_some() { v["nobody_waits"] = json!(true) }
        v
    }).collect::<Vec<_>>())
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
    CARD.get_or_init(|| {
        let card = crate::render::gpu::rest();
        // Those that still wait are told, if their calls come to an end soon.
        for _ in 0..30 {
            if ALL.lock().unwrap_or_else(|e| e.into_inner()).iter().all(|j| j.file.is_empty()) { break }
            std::thread::sleep(Duration::from_millis(10));
        }
        std::thread::sleep(Duration::from_millis(10));
        card
    })
}

/// Tells everybody who still waits why there will be no answer. Whoever hears nothing at all had the program killed under it.
fn farewell() {
    use std::io::Write;
    let Some(why) = WHY.get() else { return };
    let all = ALL.lock().unwrap_or_else(|e| e.into_inner());
    for l in all.iter().filter(|j| j.gone.get().is_none()).filter_map(|j| j.line.as_ref()?.try_clone().ok()) {
        let mut s = UnixStream::from(l);
        let _ = s.set_write_timeout(Some(Duration::from_millis(100)));
        let _ = writeln!(s, "{}", word(Some(why)));
    }
}

/// Ends the program, whatever its other threads are in the middle of. Not the common way out, which has the card's driver take
/// itself apart while they may still call it.
pub fn quit() -> ! { quit_with(0) }

pub fn quit_with(code: i32) -> ! {
    extern "C" { fn _exit(code: i32) -> !; }
    wind_up();
    farewell();
    // SAFETY: it does not come back, and what is written is written whole and then put in its place.
    unsafe { _exit(code) }
}

/// A daemon the machine tells to end (SIGTERM) ends as one that `stop` tells to: `before` is done, then [`quit_with`] `code`. To be
/// asked before there are other threads, for they are to leave that word to the one that waits for it.
#[cfg(target_os = "linux")]
pub fn heed(code: i32, before: impl FnOnce() + Send + 'static) {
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
        if unsafe { sigwait(&set, &mut which) } == 0 { before(); quit_with(code) }
    });
}

#[cfg(not(target_os = "linux"))]
pub fn heed(_: i32, _: impl FnOnce() + Send + 'static) {}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_call_whose_client_went_away_ends() {
        let (here, there) = UnixStream::pair().unwrap();
        let t = std::thread::spawn(move || {
            listen(&here);
            let _job = begin(&json!({"op": "build", "recipe": "a.star"}));
            let _now = doing(|| "counts for ever".into());
            let begun = Instant::now();
            let ended = std::panic::catch_unwind(|| crate::threads::run(|| {
                use rayon::prelude::*;
                // In as many pieces as a very large picture has tiles: each that is left is still begun, to end at once.
                (0..1usize << 16).into_par_iter().with_max_len(1).for_each(|_| { go_on(); std::thread::sleep(Duration::from_millis(1)) });
            }));
            ended.is_err_and(|e| e.is::<Gone>()) && begun.elapsed() < Duration::from_secs(30)
        });
        // One that has no more to say still waits for its answer.
        there.shutdown(std::net::Shutdown::Write).unwrap();
        std::thread::sleep(Duration::from_millis(1200));
        assert!(!t.is_finished(), "ended though its client waits");
        let said = all().to_string();
        assert!(said.contains("build a.star") && said.contains("counts for ever (1 s)"), "{said}");
        assert!(now("a.star").unwrap().starts_with("counts for ever (1 s)") && now("other.star").unwrap().contains("knows of no such call"));
        drop(there);
        assert!(t.join().unwrap(), "ended as a fault");
        assert!(!all().to_string().contains("a.star"));
    }
}
