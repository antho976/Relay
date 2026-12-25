//! One resident relay-art per user (finding 5 of the 3D tool report): a Unix socket under
//! `$XDG_RUNTIME_DIR`, one JSON object a line in and one out, each connection on its own thread,
//! the cache shared by every call. Started by the first call that finds no socket; gone after ten
//! idle minutes. No engine handler and no store lock is involved: it is its own process.

use crate::service::{fail, Service};
use serde_json::{json, Value};
use std::io::{BufRead, BufReader, Write};
use std::os::unix::net::{UnixListener, UnixStream};
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, AtomicU64, AtomicUsize, Ordering};
use std::sync::Arc;
use std::time::{Duration, Instant};

/// `$RELAY_ART_SOCKET`, else `$XDG_RUNTIME_DIR/relay-art.sock`, else one in the temp folder. Whoever keeps what is made in
/// another folder than the usual one (`$XDG_CACHE_HOME`) has a daemon of its own, which reads and writes there.
pub fn socket_path() -> PathBuf {
    if let Some(p) = std::env::var_os("RELAY_ART_SOCKET") {
        return PathBuf::from(p);
    }
    let own = own_cache(crate::cache::Cache::default_disk(), std::env::var_os("HOME").map(PathBuf::from));
    match std::env::var_os("XDG_RUNTIME_DIR") {
        Some(d) => PathBuf::from(d).join(format!("relay-art{own}.sock")),
        None => std::env::temp_dir().join(format!("relay-art-{}{own}.sock", std::env::var("USER").unwrap_or_else(|_| "user".into()))),
    }
}

/// What the name of a socket says of a cache that is not the usual one: nothing of the usual one.
fn own_cache(disk: Option<PathBuf>, home: Option<PathBuf>) -> String {
    let real = |p: PathBuf| p.parent().and_then(|d| d.canonicalize().ok()).map_or(p.clone(), |d| d.join("relay-art"));
    let usual = home.map(|h| real(h.join(".cache/relay-art")));
    match disk.map(real) {
        Some(d) if Some(&d) != usual.as_ref() => format!("-{}", &blake3::hash(d.as_os_str().as_encoded_bytes()).to_hex()[..8]),
        _ => String::new(),
    }
}

/// Set once the program file this daemon was started from has been replaced (a new build was
/// installed over it): the daemon then stops as soon as no call is running, and the next call
/// starts the new program. Without it, agents would keep the old engine for as long as they work.
static STALE: AtomicBool = AtomicBool::new(false);

pub fn stale() -> bool {
    STALE.load(Ordering::Relaxed)
}

/// What identifies the program file on disk: its inode, size and time written.
fn program_stamp(path: &std::path::Path) -> Option<(u64, u64, Option<std::time::SystemTime>)> {
    use std::os::unix::fs::MetadataExt;
    let m = std::fs::metadata(path).ok()?;
    Some((m.ino(), m.len(), m.modified().ok()))
}

/// The daemon's command: its own process group, so that ending the chat that happened to start
/// it (Relay ends a parked or closed agent's group whole) does not end it for every other chat;
/// and none of that chat's Relay identity, so Relay's recovery, which reaps by `RELAY_SESSION`,
/// does not take it for that chat's.
fn daemon_command(exe: &std::path::Path) -> std::process::Command {
    let mut command = std::process::Command::new(exe);
    command.arg("serve").stdin(std::process::Stdio::null()).stdout(std::process::Stdio::null()).stderr(std::process::Stdio::null());
    detached(&mut command);
    command
}

fn detached(command: &mut std::process::Command) {
    use std::os::unix::process::CommandExt;
    for name in ["RELAY_SESSION", "RELAY_TOKEN", "RELAY_ACTOR", "RELAY_INSTANCE", "RELAY_STORE"] {
        command.env_remove(name);
    }
    command.process_group(0);
}

pub struct Options {
    pub socket: PathBuf,
    pub idle: Duration,
    /// The most that stays in memory between calls, all together, but for what is worked on (`keep.rs`).
    pub keep_bytes: usize,
    /// The most that parts and assets take of it: what is worked on may be large.
    pub cache_bytes: usize,
    pub disk_cache: bool,
}

impl Default for Options {
    fn default() -> Options {
        Options { socket: socket_path(), idle: Duration::from_secs(600), keep_bytes: 1 << 30, cache_bytes: crate::shelf::room(1 << 30, 8), disk_cache: true }
    }
}

/// Memory that was freed but is still this program's, to the machine. The C library keeps it, in a heap for each thread: a character
/// painted at 4096 px left 8 GB with a daemon whose caches held 120 MB.
pub fn give_back() {
    #[cfg(all(target_os = "linux", target_env = "gnu"))]
    {
        extern "C" { fn malloc_trim(pad: usize) -> i32; }
        // SAFETY: takes no pointer, and may be called at any time from any thread.
        unsafe { malloc_trim(0) };
    }
}

/// What this program has in the machine's memory, in bytes; 0 where that is not known.
pub fn resident() -> u64 {
    std::fs::read_to_string("/proc/self/statm").ok().and_then(|s| s.split(' ').nth(1)?.parse::<u64>().ok()).unwrap_or(0) * 4096
}

/// Serves until idle for `idle`, or until a `shutdown` call.
pub fn serve(opts: Options) -> std::io::Result<()> {
    if opts.socket.exists() {
        if UnixStream::connect(&opts.socket).is_ok() {
            return Err(std::io::Error::new(std::io::ErrorKind::AddrInUse, format!("relay-art is already serving at {}", opts.socket.display())));
        }
        std::fs::remove_file(&opts.socket)?;
    }
    if let Some(d) = opts.socket.parent() {
        std::fs::create_dir_all(d)?;
    }
    let listener = UnixListener::bind(&opts.socket)?;
    let socket = opts.socket.clone();
    crate::jobs::heed(0, move || {
        crate::jobs::because("the machine told the daemon to end (SIGTERM: a kill, a time limit, or the end of the session it runs in)".into());
        let _ = std::fs::remove_file(socket);
    });
    {
        use std::os::unix::fs::PermissionsExt;
        let _ = std::fs::set_permissions(&opts.socket, std::fs::Permissions::from_mode(0o600));
    }
    // In whose folder it keeps what it made: a call that keeps it elsewhere is none of its calls.
    let keeps = if opts.disk_cache { crate::cache::Cache::default_disk().map(|d| d.to_string_lossy().to_string()) } else { None };
    let disk = if opts.disk_cache { crate::cache::Cache::default_disk() } else { None };
    disk.iter().for_each(|d| { crate::cloth::keep_in(d.clone()); crate::fx::maps::keep_in(d.clone()) });
    crate::tex::shelf::keep_in(disk.clone(), crate::tex::shelf::WORTH_MS);
    // The disk folder kept under its cap: now, and every ten minutes while serving.
    if let Some(d) = disk.clone() {
        std::thread::spawn(move || loop {
            crate::cache::trim_disk(&d, crate::cache::disk_cap());
            std::thread::sleep(Duration::from_secs(600));
        });
    }
    let service = Arc::new(Service::new(crate::engine::Engine::new(crate::cache::Cache::new(opts.cache_bytes, disk))));
    let started = Instant::now();
    let last = Arc::new(AtomicU64::new(0));
    let busy = Arc::new(AtomicUsize::new(0));
    {
        let (last, busy, socket, idle) = (last.clone(), busy.clone(), opts.socket.clone(), opts.idle);
        // The program as it was when this daemon started, to see it replaced.
        let program = std::env::current_exe().ok().map(|p| p.to_string_lossy().trim_end_matches(" (deleted)").to_string()).map(PathBuf::from);
        let stamp = program.as_deref().and_then(program_stamp);
        let mut given = 0;
        let mut late = 0;
        std::thread::spawn(move || loop {
            std::thread::sleep(Duration::from_secs(2).min(idle));
            if stamp.is_some() && program.as_deref().and_then(program_stamp) != stamp {
                STALE.store(true, Ordering::Relaxed);
            }
            let quiet = started.elapsed().as_secs().saturating_sub(last.load(Ordering::Relaxed));
            // Done for now: what the last calls used goes back to the machine, once.
            let at = last.load(Ordering::Relaxed);
            // And once more after what pictures are made of went too, 90 s after the last one (`render/keep.rs`).
            if busy.load(Ordering::Relaxed) == 0 && (quiet >= 3 && at != given || quiet >= 100 && at != late) {
                give_back();
                given = at;
                if quiet >= 100 { late = at }
            }
            // Or it works for nobody, and does not come to where it would see that.
            if busy.load(Ordering::Relaxed) == 0 && (quiet >= idle.as_secs() || stale() || crate::jobs::leaving()) || crate::jobs::stuck() {
                let _ = std::fs::remove_file(&socket);
                crate::jobs::quit();
            }
        });
    }
    let calls = Arc::new(std::sync::Mutex::new(crate::keep::Calls::default()));
    // What is let go of after a call goes on a thread of its own, so that nobody waits for it. What calls are at
    // work with counts too, so while others are at work the limit is a larger one.
    let (done, after) = std::sync::mpsc::channel::<(bool, Vec<u64>)>();
    {
        // No more than two and a half times as large: what goes is on the disk, and is there again in a moment.
        let (most, all) = (opts.keep_bytes, opts.cache_bytes.clamp(opts.keep_bytes, opts.keep_bytes / 2 * 5));
        std::thread::spawn(move || while let Ok(mut last) = after.recv() {
            while let Ok(next) = after.try_recv() { last = next }
            let (others, steps) = last;
            crate::keep::within(if others { all } else { most }, &steps);
        });
    }
    for stream in listener.incoming() {
        let Ok(stream) = stream else { continue };
        let (keeps, service, last, busy, socket, calls, done) = (keeps.clone(), service.clone(), last.clone(), busy.clone(), opts.socket.clone(), calls.clone(), done.clone());
        last.store(started.elapsed().as_secs(), Ordering::Relaxed);
        std::thread::spawn(move || {
            let Ok(write) = stream.try_clone() else { return };
            crate::jobs::listen(&write);
            let mut write = std::io::BufWriter::new(write);
            for line in BufReader::new(stream).lines() {
                let Ok(line) = line else { break };
                if line.trim().is_empty() {
                    continue;
                }
                busy.fetch_add(1, Ordering::Relaxed);
                let from = crate::keep::next();
                let mut on = String::new();
                let mut work = false;
                let answer = match serde_json::from_str::<Value>(&line) {
                    Err(e) => fail(format!("not JSON: {e}")),
                    Ok(req) if req["op"] == "shutdown" && req["force"] != true && !crate::jobs::others(req["root"].as_str().unwrap_or("")).is_empty() => {
                        // It is not that folder's alone: its own calls end, and the daemon once the others have what they wait for.
                        let root = req["root"].as_str().unwrap_or("");
                        let others = crate::jobs::others(root);
                        let own = crate::jobs::end_of(root, &format!("`relay-art stop` was called in its folder, {root}"));
                        crate::jobs::leave_soon();
                        let whose = others.iter().map(|o| format!("{} for {} ({} s)", o["call"].as_str().unwrap_or("?"), o["folder"].as_str().filter(|f| !f.is_empty()).unwrap_or("a folder it does not name"), o["seconds"])).collect::<Vec<_>>().join("; ");
                        let mut v = fail(format!("not stopped: the daemon is at work for somebody else: {whose}. It ends by itself once that is done; {} `stop force=true` ends those too", if own.is_empty() { "nothing of this folder was being made." } else { "what was being made for this folder is ended." }));
                        (v["stopping"], v["when_done"], v["others"], v["left"]) = (json!(false), json!(true), json!(others), json!(own));
                        v
                    }
                    Ok(req) if req["op"] == "shutdown" => {
                        crate::jobs::because(format!("`relay-art stop{}` was called in {}", if req["force"] == true { " force=true" } else { "" }, req["root"].as_str().unwrap_or("a folder it did not name")));
                        // Nobody finds it any more, and then it ends, whatever is still being made.
                        let _ = std::fs::remove_file(&socket);
                        let left = crate::jobs::all();
                        let card = crate::jobs::wind_up();
                        let _ = writeln!(write, "{}", json!({"ok": true, "stopping": true, "left": left, "card": card, "id": req.get("id")}));
                        let _ = write.flush();
                        crate::jobs::quit();
                    }
                    Ok(req) if req["cache"].as_str().zip(keeps.as_deref()).is_some_and(|(a, b)| a != b) && crate::jobs::is_work(&req) => {
                        fail(format!("this daemon keeps what it makes in {}, and this call wants it in {}: two caches do not mix. Unset RELAY_ART_SOCKET, and each cache folder has a daemon of its own; or give each a socket of its own", keeps.as_deref().unwrap_or(""), req["cache"].as_str().unwrap_or("")))
                    }
                    Ok(mut req) => {
                        if let Some(o) = req.as_object_mut() { o.remove("cache"); }
                        // What it is about: a recipe or a file, in its worktree.
                        if let Some(of) = req["recipe"].as_str().or(req["path"].as_str()) { on = format!("{}/{of}", req["root"].as_str().unwrap_or("")) }
                        work = crate::jobs::is_work(&req);
                        service.handle(&req)
                    }
                };
                let others = busy.fetch_sub(1, Ordering::Relaxed) > 1;
                last.store(started.elapsed().as_secs(), Ordering::Relaxed);
                let gone = writeln!(write, "{answer}").and_then(|_| write.flush()).is_err();
                drop(answer);
                // Whoever waits asks every few seconds what is being done. Were those taken for calls, three of them would be the last
                // three, and all that the call they ask after used before would go while it is still at work.
                if work {
                    let mut calls = calls.lock().unwrap_or_else(|e| e.into_inner());
                    let hand = calls.after(&on, from);
                    let steps = calls.steps(hand);
                    crate::keep::steps_are(&steps);
                    let _ = done.send((others, steps));
                }
                if gone {
                    break;
                }
            }
        });
    }
    Ok(())
}

/// A connection to the daemon, starting one when none answers.
pub struct Client {
    stream: BufReader<UnixStream>,
    next: u64,
}

impl Client {
    pub fn connect() -> std::io::Result<Client> {
        let path = socket_path();
        if let Ok(s) = UnixStream::connect(&path) {
            return Ok(Client { stream: BufReader::new(s), next: 1 });
        }
        // Start one: relay-art beside this program (or this program itself), `serve`, detached.
        let me = std::env::current_exe()?;
        let beside = me.parent().map(|d| d.join("relay-art")).filter(|p| p.is_file());
        let exe = beside.unwrap_or_else(|| std::path::PathBuf::from("relay-art"));
        let mut daemon = daemon_command(&exe).spawn()?;
        // Taken in when it ends, idle or replaced by a new build: this program may be an agent's MCP
        // server, which runs for days and would keep every daemon it started as a dead entry.
        std::thread::spawn(move || {
            let _ = daemon.wait();
        });
        let start = Instant::now();
        loop {
            if let Ok(s) = UnixStream::connect(&path) {
                return Ok(Client { stream: BufReader::new(s), next: 1 });
            }
            if start.elapsed() > Duration::from_secs(5) {
                return Err(std::io::Error::new(std::io::ErrorKind::TimedOut, format!("relay-art did not start at {}", path.display())));
            }
            std::thread::sleep(Duration::from_millis(5));
        }
    }

    /// The same, with word of what is being made while it lasts; and when the daemon is ended meanwhile, of what it was at.
    pub fn call_told(&mut self, req: Value, each: impl Fn(&str, u64) + Send + 'static) -> std::io::Result<Value> {
        let file = crate::now::file_of(&req);
        let last = Arc::new(std::sync::Mutex::new(None::<(String, u64)>));
        let (said, ask) = (last.clone(), json!({"op": "now", "recipe": file}));
        let gb = Arc::new(std::sync::Mutex::new(Value::Null));
        let held = gb.clone();
        let watch = crate::now::watch(move || {
            // On a connection of its own, for this one waits for its answer; none is started for it.
            let s = UnixStream::connect(socket_path()).ok()?;
            s.set_read_timeout(Some(Duration::from_secs(5))).ok()?;
            let mut c = Client { stream: BufReader::new(s), next: 1 };
            match c.call(ask.clone()) {
                Ok(v) => { *held.lock().unwrap_or_else(|e| e.into_inner()) = v["gb"].clone(); v["now"].as_str().map(|now| match v["see"].as_str() { Some(s) => format!("{s}{}{now}", crate::now::SEE), None => now.to_string() }) }
                Err(e) if matches!(e.kind(), std::io::ErrorKind::WouldBlock | std::io::ErrorKind::TimedOut) => Some("the daemon answers nothing, not even what it is at".into()),
                Err(_) => None,
            }
        }, move |now, secs| { *said.lock().unwrap_or_else(|e| e.into_inner()) = Some((now.into(), secs)); each(now, secs) });
        let answer = self.call(req.clone());
        drop(watch);
        let last = last.lock().unwrap_or_else(|e| e.into_inner()).take();
        // One that ends because it was told to says so to all who wait. This one said nothing.
        answer.map_err(|e| match last {
            Some((now, secs)) => std::io::Error::new(std::io::ErrorKind::Interrupted, crate::now::ended(&json!({"op": req["op"], "of": file, "secs": secs, "now": now, "gb": gb.lock().unwrap_or_else(|e| e.into_inner()).clone()}))),
            None => e,
        })
    }

    pub fn call(&mut self, mut req: Value) -> std::io::Result<Value> {
        req["id"] = json!(self.next);
        if let Some(d) = crate::cache::Cache::default_disk() { req["cache"] = json!(d.to_string_lossy()) }
        self.next += 1;
        let s = self.stream.get_mut();
        writeln!(s, "{req}")?;
        s.flush()?;
        let mut line = String::new();
        if self.stream.read_line(&mut line)? == 0 {
            return Err(std::io::Error::new(std::io::ErrorKind::UnexpectedEof, "relay-art closed the connection"));
        }
        serde_json::from_str(&line).map_err(|e| std::io::Error::new(std::io::ErrorKind::InvalidData, e))
    }

    /// Waits until the daemon has ended; whether it has.
    pub fn ended(&mut self) -> bool {
        let _ = self.stream.get_mut().set_read_timeout(Some(Duration::from_secs(5)));
        matches!(self.stream.read_until(b'\n', &mut Vec::new()), Ok(0))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    #[cfg(all(target_os = "linux", target_env = "gnu"))]
    fn what_was_freed_goes_back_to_the_machine() {
        // By a program of its own: what the other tests take meanwhile would count too.
        if std::env::var_os("RELAY_ART_ALONE").is_none() {
            let me = std::process::Command::new(std::env::current_exe().unwrap()).args(["--exact", "daemon::tests::what_was_freed_goes_back_to_the_machine"]).env("RELAY_ART_ALONE", "1").output().unwrap();
            let said = String::from_utf8_lossy(&me.stdout);
            assert!(me.status.success() && said.contains("1 passed"), "{said}");
            return;
        }
        // Small enough to come from the heap, with every hundredth still in use, as after a build.
        let mut all: Vec<Option<Vec<u8>>> = (0..6000).map(|_| Some(vec![1u8; 60_000])).collect();
        let full = resident();
        all.iter_mut().enumerate().filter(|(i, _)| i % 100 != 99).for_each(|(_, v)| *v = None);
        give_back();
        let left = resident();
        assert!(full - left.min(full) > 250 << 20, "{} MB, then {} MB", full >> 20, left >> 20);
        assert_eq!(all.iter().flatten().count(), 60);
    }

    #[test]
    fn each_cache_has_a_daemon_of_its_own() {
        let of = |d: &str| own_cache(Some(PathBuf::from(d)), Some(PathBuf::from("/nowhere/me")));
        assert_eq!(of("/nowhere/me/.cache/relay-art"), "", "the usual one");
        let (a, b) = (of("/nowhere/a/relay-art"), of("/nowhere/b/relay-art"));
        assert!(a.len() == 9 && b.len() == 9 && a != b && a == of("/nowhere/a/relay-art"), "{a} {b}");
    }

    /// The daemon leads a process group of its own and carries no chat's Relay identity, so
    /// Relay ending that chat's group, or reaping by its session, leaves it serving the others.
    #[test]
    fn the_daemon_is_no_part_of_the_chat_that_started_it() {
        let mut command = std::process::Command::new("sh");
        command.args(["-c", "cut -d' ' -f5 /proc/$$/stat; echo \"$$ ${RELAY_SESSION-unset} ${RELAY_TOKEN-unset}\""]);
        command.env("RELAY_SESSION", "spry-walrus").env("RELAY_TOKEN", "t");
        detached(&mut command);
        let out = String::from_utf8(command.output().unwrap().stdout).unwrap();
        let mut lines = out.lines();
        let group = lines.next().unwrap().trim().to_string();
        let said: Vec<&str> = lines.next().unwrap().split(' ').collect();
        assert_eq!(group, said[0], "its own group: {out}");
        assert_eq!(&said[1..], ["unset", "unset"], "{out}");
    }
}
