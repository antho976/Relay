//! What is being made this moment, for whoever waits for it: a long build says so on stderr, or to the agent as a
//! tool's progress, and one that was ended from outside is told of by the next call.

use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::sync::mpsc::{channel, RecvTimeoutError, Sender};
use std::sync::Mutex;
use std::time::{Duration, Instant};

struct Doing {
    id: u64,
    file: String,
    what: String,
    since: Instant,
    /// The call it is made for, where that is known.
    call: Option<usize>,
}

static ALL: Mutex<(u64, Vec<Doing>)> = Mutex::new((0, Vec::new()));

/// Said until it is dropped.
pub struct Said(u64);

/// `what` is being made for the recipe `file`; for whichever is asked for, when that is not known (empty). A call that
/// nobody waits for goes no further than to where the next thing would be begun.
pub fn doing(file: &str, what: String) -> Said {
    crate::jobs::go_on();
    let call = crate::jobs::call();
    let mut all = ALL.lock().unwrap_or_else(|e| e.into_inner());
    all.0 += 1;
    let id = all.0;
    all.1.push(Doing { id, file: file.into(), what, since: Instant::now(), call });
    Said(id)
}

/// Drafts that are to be looked at while the finished picture is made: the recipe and what is said of each.
static SHOWN: Mutex<Vec<(u64, String, String)>> = Mutex::new(Vec::new());

/// Whoever waits for `file` is told of this first, until it is dropped.
pub struct Shown(u64);

pub fn shown(file: &str, what: String) -> Shown {
    let mut all = SHOWN.lock().unwrap_or_else(|e| e.into_inner());
    let id = all.last().map_or(0, |x| x.0 + 1);
    all.push((id, file.into(), what));
    Shown(id)
}

impl Drop for Shown {
    fn drop(&mut self) { SHOWN.lock().unwrap_or_else(|e| e.into_inner()).retain(|d| d.0 != self.0) }
}

/// The draft there is of a recipe that is being made.
pub fn to_see(file: &str) -> Option<String> { SHOWN.lock().unwrap_or_else(|e| e.into_inner()).iter().rev().find(|d| d.1 == file).map(|d| d.2.clone()) }

impl Drop for Said {
    fn drop(&mut self) { ALL.lock().unwrap_or_else(|e| e.into_inner()).1.retain(|d| d.id != self.0) }
}

/// What is being made for a recipe, those begun last first; of all recipes with no `file`.
pub fn said(file: Option<&str>) -> Option<String> {
    let all = ALL.lock().unwrap_or_else(|e| e.into_inner());
    let own: Vec<&Doing> = all.1.iter().rev().filter(|d| file.is_none_or(|f| d.file == f || d.file.is_empty())).collect();
    let first = own.first()?;
    let more = own.iter().skip(1).take(2).map(|d| d.what.as_str()).collect::<Vec<_>>();
    let left = own.len().saturating_sub(3);
    Some(format!("{} ({:.0} s){}{}", first.what, first.since.elapsed().as_secs_f32(), if more.is_empty() { String::new() } else { format!(", {}", more.join(", ")) }, if left > 0 { format!(" and {left} more") } else { String::new() }))
}

/// What is being made for one call, those begun last first, each with its seconds.
pub fn of_call(call: usize) -> Vec<String> {
    let all = ALL.lock().unwrap_or_else(|e| e.into_inner());
    all.1.iter().rev().filter(|d| d.call == Some(call)).map(|d| format!("{} ({} s)", d.what, d.since.elapsed().as_secs())).collect()
}

/// Where time goes, step by step: with `RELAY_ART_TIMES` set each is printed as it ends, else nothing is done.
pub struct Clock(Option<(&'static str, Instant, Instant)>);

pub fn clock(of: &'static str) -> Clock {
    static ON: std::sync::OnceLock<bool> = std::sync::OnceLock::new();
    Clock(ON.get_or_init(|| std::env::var_os("RELAY_ART_TIMES").is_some()).then(|| (of, Instant::now(), Instant::now())))
}

impl Clock {
    /// What has been done since the last one said, if it took 20 ms.
    pub fn at(&mut self, what: &str) {
        let Some((of, _, last)) = &mut self.0 else { return };
        let ms = last.elapsed().as_millis();
        if ms >= 20 { eprintln!("time {of}: {what} {ms} ms, {:.1} GB", crate::daemon::resident() as f64 / 1e9) }
        *last = Instant::now();
    }
}

impl Drop for Clock {
    fn drop(&mut self) {
        if let Some((of, from, _)) = &self.0 { eprintln!("time {of}: in all {} ms", from.elapsed().as_millis()) }
    }
}

/// Which recipe a request is of.
pub fn file_of(req: &Value) -> Option<String> { ["recipe", "path"].iter().find_map(|k| req[*k].as_str()).map(str::to_string) }

/// Between what is to be looked at and what is being done, where both are said.
pub const SEE: char = '\u{1f}';

/// Tells `each` what is being done, first after four seconds, then when it is something else or every ten.
pub struct Watch {
    stop: Option<Sender<()>>,
    thread: Option<std::thread::JoinHandle<()>>,
}

pub fn watch(ask: impl Fn() -> Option<String> + Send + 'static, each: impl Fn(&str, u64) + Send + 'static) -> Watch {
    let (stop, wait) = channel::<()>();
    let thread = std::thread::spawn(move || {
        let start = Instant::now();
        let (mut last, mut at): (String, Option<Instant>) = Default::default();
        let mut seen = String::new();
        while let Err(RecvTimeoutError::Timeout) = wait.recv_timeout(Duration::from_secs(if at.is_none() { 4 } else { 1 })) {
            let Some(now) = ask() else { continue };
            // A draft that is there to be looked at is told of at once, and once.
            let now = match now.split_once(SEE) {
                Some((see, now)) => { if see != seen { each(see, start.elapsed().as_secs()); seen = see.into() } now.to_string() }
                None => now,
            };
            let bare = now.split(" (").next().unwrap_or("").to_string();
            if bare != last || at.is_none_or(|t| t.elapsed() >= Duration::from_secs(10)) {
                each(&now, start.elapsed().as_secs());
                (last, at) = (bare, Some(Instant::now()));
            }
        }
    });
    Watch { stop: Some(stop), thread: Some(thread) }
}

impl Drop for Watch {
    fn drop(&mut self) {
        drop(self.stop.take());
        if let Some(t) = self.thread.take() { let _ = t.join(); }
    }
}

/// A call made in this process with no daemon: what it is at stands in a file, so that the next one can say how it ended.
pub struct Local {
    file: PathBuf,
    _watch: Watch,
}

impl Local {
    /// Prints what became of the one before, when that was ended from outside.
    pub fn start(root: &Path, req: &Value) -> Option<Local> {
        let op = req["op"].as_str().filter(|o| !matches!(*o, "spec" | "stats"))?.to_string();
        let file = root.join(format!(".relay-art/now.{}.json", std::process::id()));
        for f in std::fs::read_dir(file.parent()?).into_iter().flatten().flatten().map(|f| f.path()) {
            let Some(pid) = f.file_name().and_then(|n| n.to_str()).and_then(|n| n.strip_prefix("now.")).and_then(|n| n.strip_suffix(".json")).and_then(|n| n.parse::<u32>().ok()) else { continue };
            if pid == std::process::id() || Path::new(&format!("/proc/{pid}")).exists() { continue }
            if let Some(v) = std::fs::read(&f).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()) { eprintln!("relay-art: {}", ended(&v)) }
            let _ = std::fs::remove_file(&f);
        }
        let of = file_of(req).unwrap_or_default();
        let own = file.clone();
        // Told to end, it leaves word that it was.
        let (at, what) = (file.clone(), json!({"op": op, "of": of}));
        let since = Instant::now();
        crate::jobs::heed(143, move || {
            let mut v = what;
            (v["secs"], v["now"], v["told"]) = (json!(since.elapsed().as_secs()), json!(said(None).unwrap_or_else(|| "at work".into())), json!(true));
            eprintln!("relay-art: {}", ended(&v));
            let _ = std::fs::remove_file(&at);
        });
        let on = of.clone();
        let watch = watch(move || { let now = said(None).unwrap_or_else(|| "at work".into()); Some(match to_see(&on) { Some(s) => format!("{s}{SEE}{now}"), None => now }) }, move |now, secs| {
            let gb = crate::daemon::resident() as f64 / 1e9;
            eprintln!("relay-art: {secs} s, {gb:.1} GB: {now}");
            let _ = crate::service::write_atomic(&own, json!({"op": op, "of": of, "secs": secs, "gb": (gb * 10.).round() / 10., "now": now}).to_string().as_bytes());
        });
        Some(Local { file, _watch: watch })
    }
}

impl Drop for Local {
    fn drop(&mut self) {
        // The last word is written before the file goes.
        self._watch = watch(|| None, |_, _| ());
        let _ = std::fs::remove_file(&self.file);
    }
}

/// How a call that never answered is told of.
pub fn ended(v: &Value) -> String {
    let word = |k: &str| v[k].as_str().unwrap_or("").to_string();
    let held = if v["gb"].is_number() { format!(", holding {} GB", v["gb"]) } else { String::new() };
    let told = v["told"] == true;
    let why = if told { "It was told to end (SIGTERM: a kill, a time limit such as `timeout`, or the end of the session it ran in), not stopped for its memory" }
        else { "It was killed: relay-art says so itself when it fails, when `stop` ends it and when it is told to end, so this was a memory limit or a kill -9. A smaller texture size=, or fewer assets in one call, takes less" };
    format!("{} {} was {} after about {} s{held}, at: {}. {why}", word("op"), word("of"), if told { "ended" } else { "killed" }, v["secs"], word("now"))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_is_made_is_said_while_it_is_made() {
        let a = doing("now_test.star", "painting SK_A".into());
        let b = doing("now_test.star", "clip Walk".into());
        assert!(said(Some("now_test.star")).unwrap().starts_with("clip Walk (0 s), painting SK_A"), "{:?}", said(Some("now_test.star")));
        drop(b);
        assert!(said(Some("now_test.star")).unwrap().starts_with("painting SK_A"));
        drop(a);
        assert_eq!(said(Some("now_test.star")), None);
    }

    #[test]
    fn one_that_was_killed_is_told_of() {
        let d = std::env::temp_dir().join(format!("relay-art-now-{}", std::process::id()));
        std::fs::create_dir_all(d.join(".relay-art")).unwrap();
        // No process has so high a number.
        let left = d.join(".relay-art/now.4194999.json");
        std::fs::write(&left, json!({"op": "build", "of": "a.star", "secs": 33, "gb": 5.9, "now": "painting SK_A (20 s)"}).to_string()).unwrap();
        drop(Local::start(&d, &json!({"op": "build", "recipe": "b.star"})));
        assert!(!left.exists() && std::fs::read_dir(d.join(".relay-art")).unwrap().next().is_none());
        std::fs::remove_dir_all(&d).unwrap();
        let s = ended(&json!({"op": "build", "of": "a.star", "secs": 33, "gb": 5.9, "now": "painting SK_A (20 s)"}));
        assert!(s.contains("build a.star was killed after about 33 s, holding 5.9 GB, at: painting SK_A"), "{s}");
    }
}
