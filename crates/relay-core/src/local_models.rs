//! Local models for Threads (docs/THREADS.md, "Local models").
//!
//! A thread may run on a model on this PC instead of one of Anthropic's. Its agent is still
//! Claude Code, pointed at a llama.cpp server (`llama-server`) that answers Anthropic's Messages
//! API. Relay starts the server when a local model is picked or a thread on one gets a message,
//! and stops it when another model is picked, when the last agent on it leaves (its chat closed
//! or parked, its thread closed for idling: [`released`]), or when nothing has used it for
//! `threads.local.idle_minutes`, so the model holds the graphics card only while it is wanted.
//! One runs at a time: starting another stops the first, and the agents talking to it.
//!
//! One thread watches it ([`start_watcher`]): it sleeps until the idle time is up or an agent
//! left, and while no server runs it sleeps until one starts. Nothing looks at rest.
//!
//! Loading a model takes seconds, so nothing here runs inside a handler. The server is started
//! from a thread of its own that waits on it, with the parent-death signal set, so it never
//! outlives Relay.

use crate::engine::Engine;
use rusqlite::OptionalExtension;
use serde_json::{json, Value};
use std::collections::HashMap;
use std::io::{Read, Write};
use std::net::{Ipv4Addr, SocketAddr, TcpListener, TcpStream};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{mpsc, Arc, Condvar, Mutex, MutexGuard, OnceLock, Weak};
use std::time::{Duration, Instant};

/// A model Relay can run here.
pub struct Model {
    /// The thread's model id, which Claude Code sends to the server as it is. A provider ref:
    /// letters, digits, `-` and `_`.
    pub id: &'static str,
    pub name: &'static str,
    /// Its GGUF file in the models folder.
    pub file: &'static str,
    /// A copy of its GGUF that keeps the model's multi-token-prediction head, loaded in place of
    /// [`Model::file`] when it is in the models folder: the server drafts up to [`MTP_DRAFT`]
    /// tokens ahead with it and checks them in one step. On Bonsai that wrote 118 tokens a second
    /// instead of 58, and took 21% less time over 20 of the bench's requests, for 1 GB more of the
    /// card (docs/THREADS.md).
    pub mtp: Option<&'static str>,
    /// The chat template the server renders it with, in place of the one in the file.
    template: &'static str,
    /// The llama.cpp build that loads its file.
    pub runtime: Runtime,
    /// The type of its cache's keys and values: `f16`, or `q8_0` (half the memory) where 16 bits
    /// of [`CONTEXT`] would not fit beside the weights on a 12 GB card.
    cache: &'static str,
}

/// Which `llama-server` runs a model.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Runtime {
    /// llama.cpp itself: `threads.local.server`, else `llama-server`.
    LlamaCpp,
    /// PrismML's fork of llama.cpp (github.com/PrismML-Eng/llama.cpp), the only one that loads
    /// the ternary PTQ1_0 format: `threads.local.prism_server`, else `llama-server-prism`.
    Prism,
}

impl Runtime {
    /// Its setting, the name it is found by on PATH and in `~/.local/bin`, and what to do when
    /// it is in neither.
    fn lookup(self) -> (&'static str, &'static str, &'static str) {
        match self {
            Runtime::LlamaCpp => ("threads.local.server", "llama-server", "build llama.cpp, or set threads.local.server"),
            Runtime::Prism => ("threads.local.prism_server", "llama-server-prism",
                "build PrismML's llama.cpp (github.com/PrismML-Eng/llama.cpp) as llama-server-prism, or set threads.local.prism_server"),
        }
    }
}

/// The local models a thread may pick, each offered once its file is in the models folder
/// (`threads.local.dir`, `~/models` when unset).
pub const MODELS: &[Model] = &[
    // 6 GB of ternary weights: 96.1% on the bench's v3 (one pass), the 4B 85.0% (docs/THREADS.md).
    Model { id: "bonsai25-27b", name: "Ternary Bonsai 2.5 27B", file: "Ternary-Bonsai-2.5-27B-PTQ1_0.gguf",
            mtp: Some("Ternary-Bonsai-2.5-27B-PTQ1_0-mtp.gguf"), template: BONSAI25, runtime: Runtime::Prism, cache: "q8_0" },
    Model { id: "qwen35-9b", name: "Qwen3.5 9B", file: "Qwen3.5-9B-Q5_K_M.gguf", mtp: None, template: QWEN35, runtime: Runtime::LlamaCpp, cache: "f16" },
    Model { id: "qwen35-4b", name: "Qwen3.5 4B", file: "Qwen3.5-4B-Q8_0.gguf", mtp: None, template: QWEN35, runtime: Runtime::LlamaCpp, cache: "f16" },
];

/// The most tokens a model with an MTP copy drafts ahead. 3 kept 71% of them on Bonsai and wrote
/// 8% faster than 2, which kept 77%.
const MTP_DRAFT: u32 = 3;

impl Model {
    /// The file it loads from `dir` and whether it is the MTP copy: that copy when it is there,
    /// else [`Model::file`]; `None` when neither is.
    pub fn file_in(&self, dir: &Path) -> Option<(PathBuf, bool)> {
        let mtp = self.mtp.map(|f| dir.join(f)).filter(|p| p.is_file());
        mtp.map(|p| (p, true)).or_else(|| Some(dir.join(self.file)).filter(|p| p.is_file()).map(|p| (p, false)))
    }
}

/// Qwen3.5's own template refuses a system message after the first, and Claude Code sends its
/// environment as one; this copy renders it as a system turn where it stands.
const QWEN35: &str = include_str!("local_models/qwen3.5.jinja");
/// Bonsai's own template, with the same one change. Not Qwen3.5's: Bonsai's tells the model how
/// hard to think and keeps its earlier thinking in the conversation, as it was measured with.
const BONSAI25: &str = include_str!("local_models/bonsai2.5.jinja");

/// Minutes unused before the server stops when `threads.local.idle_minutes` is unset; 0 keeps it.
pub const IDLE_MINUTES: u64 = 15;
/// The context of the server's one conversation. Claude Code's prompt, Relay's tools and the
/// summaries read ahead are about 19,500 tokens of it (bench v3, 2026-11-30); the rest is the
/// thread. At 32k one reading or two left Claude Code summarizing the thread halfway through a
/// question, which took a minute and could come back empty.
const CONTEXT: u32 = 65_536;
/// Added to [`CONTEXT`] in the window Claude Code is told. It compacts about 13,000 tokens and a
/// reply short of its window, which in the real 64k was some 48,000 tokens in: a summary a local
/// model mostly fails to write (it calls a tool, or runs out of room), after which the thread goes
/// on whole. On the hard benches that was a tenth to a sixth of the time; no thread there went
/// past 62,400 tokens. Told 8k more, it compacts at about 56,000, still in time for a thread that
/// is truly running out.
const COMPACT_SLACK: u32 = 8_192;
/// The most a local model's reply may be, in tokens, out of [`CONTEXT`].
const MAX_OUTPUT: u32 = 4_096;
/// The longest a model may take to load before its start counts as failed.
const LOAD_WITHIN: Duration = Duration::from_secs(180);
/// How long a stopped server has to exit, and let go of the graphics card, before the next one
/// starts; one still there after it is killed.
const STOP_WITHIN: Duration = Duration::from_secs(5);

pub fn find(id: &str) -> Option<&'static Model> {
    MODELS.iter().find(|m| m.id == id)
}

struct Server {
    model: &'static Model,
    pid: u32,
    port: u16,
    /// Which start this is, so the waiter of a server that was replaced cannot clear the new one.
    serial: u64,
    ready: bool,
    last_used: Instant,
}

/// A server's process, until the thread that waits on it sees it end.
struct Process {
    pid: u32,
    gone: Mutex<bool>,
    ended: Condvar,
}

/// The engine's local model server, when one runs.
#[derive(Default)]
pub struct Local {
    server: Mutex<Option<Server>>,
    /// The process of the last server started: the next one waits for it to end (`let_go`).
    last: Mutex<Option<Arc<Process>>>,
    /// Held while a server loads, so two starts cannot run two.
    starting: Mutex<()>,
    next_serial: AtomicU64,
    /// The thread that stops the server when it is unused ([`start_watcher`]).
    watcher: OnceLock<std::thread::Thread>,
    /// When to see whether any agent still uses the server: one on it just left ([`released`]).
    check: Mutex<Option<Instant>>,
}

/// How long after an agent on the server left that it is stopped when nothing else uses it: a
/// thread whose model has just loaded starts its agent in this time.
#[cfg(not(test))]
const GRACE: Duration = Duration::from_secs(10);
#[cfg(test)]
const GRACE: Duration = Duration::from_millis(300);

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|p| p.into_inner())
}

/// The API key of the server on each port, minted when it starts. The server listens on
/// 127.0.0.1, which every local account and every page a browser here opens can reach: without
/// a key any of them could use the model and read its conversation (`/slots`).
fn keys() -> &'static Mutex<HashMap<u16, String>> {
    static KEYS: OnceLock<Mutex<HashMap<u16, String>>> = OnceLock::new();
    KEYS.get_or_init(Mutex::default)
}

fn key_for(port: u16) -> Option<String> {
    lock(keys()).get(&port).cloned()
}

fn setting(engine: &Engine, path: &str) -> Option<Value> {
    let conn = engine.store.lock();
    let raw: Option<String> = conn.prepare_cached("SELECT value FROM settings WHERE path=?1").ok()?
        .query_row([path], |row| row.get(0)).optional().ok().flatten();
    raw.and_then(|raw| serde_json::from_str(&raw).ok())
}

fn home() -> PathBuf {
    std::env::var_os("HOME").map(PathBuf::from).unwrap_or_default()
}

/// The folder the models' files are read from.
pub fn dir(engine: &Engine) -> PathBuf {
    setting(engine, "threads.local.dir").and_then(|v| v.as_str().map(PathBuf::from)).unwrap_or_else(|| home().join("models"))
}

/// The `llama-server` of `runtime`: its setting, else on PATH, else in `~/.local/bin`, where a
/// desktop launch's PATH often does not reach.
pub fn server_bin(engine: &Engine, runtime: Runtime) -> Result<PathBuf, String> {
    let (key, name, how) = runtime.lookup();
    if let Some(path) = setting(engine, key).and_then(|v| v.as_str().map(PathBuf::from)) {
        return if path.is_file() { Ok(path) } else { Err(format!("{key} = {} does not exist", path.display())) };
    }
    which::which(name).ok()
        .or_else(|| Some(home().join(".local/bin").join(name)).filter(|p| p.is_file()))
        .ok_or_else(|| format!("{name} is not installed: {how}"))
}

/// Minutes a server may sit unused before it stops; 0 never. One while the person plays, whose
/// game wants the graphics memory it holds: the next message loads it again.
pub fn idle_minutes(engine: &Engine) -> u64 {
    let minutes = setting(engine, "threads.local.idle_minutes").and_then(|v| v.as_u64()).unwrap_or(IDLE_MINUTES);
    if engine.turns.is_playing() { minutes.min(1) } else { minutes }
}

/// The model the server runs, and whether it has loaded.
pub fn status(engine: &Engine) -> Option<(&'static Model, bool)> {
    lock(&engine.local.server).as_ref().map(|s| (s.model, s.ready))
}

/// A thread on a local model just got a message: the idle clock starts over.
pub fn touch(engine: &Engine) {
    if let Some(server) = lock(&engine.local.server).as_mut() {
        server.last_used = Instant::now();
    }
}

fn emit(engine: &Engine, model: &Model, state: &str, error: Option<&str>) {
    engine.emit_system("thread.local", json!({"model": model.id, "name": model.name, "state": state, "error": error}));
}

/// A model was picked in the Threads picker: a local one starts loading now, so the first
/// message does not wait for it, and any other stops the server.
pub fn pick(engine: &Arc<Engine>, model: Option<&str>) {
    match model.and_then(find) {
        Some(model) => {
            let engine = engine.clone();
            let _ = std::thread::Builder::new().name("local-model-pick".into()).spawn(move || {
                let _ = ensure(&engine, model);
            });
        }
        None => stop(engine),
    }
}

/// Stop the server, if one runs, and the agents talking to it.
pub fn stop(engine: &Engine) {
    let Some(server) = lock(&engine.local.server).take() else { return };
    kill(server.pid, false);
    crate::threads::stop_local(engine);
    emit(engine, server.model, "stopped", None);
}

/// An agent that talked to the server left (its chat closed or parked, its thread closed, or it
/// died): unless another uses it within [`GRACE`], the server stops.
pub fn released(engine: &Engine) {
    if lock(&engine.local.server).is_none() {
        return;
    }
    *lock(&engine.local.check) = Some(Instant::now() + GRACE);
    wake_watcher(engine);
}

/// The idle time may have changed (`threads.local.*` was set): the watcher reads it again.
pub fn settings_changed(engine: &Engine) {
    wake_watcher(engine);
}

fn wake_watcher(engine: &Engine) {
    if let Some(watcher) = engine.local.watcher.get() {
        watcher.unpark();
    }
}

/// The model the server runs, its process, and the minutes it is kept unused: what holds that
/// part of the machine, for a turn that waits for room (`turns`).
pub fn held(engine: &Engine) -> Option<(&'static str, u32, u64)> {
    let (name, pid) = lock(&engine.local.server).as_ref().map(|s| (s.model.name, s.pid))?;
    Some((name, pid, idle_minutes(engine)))
}

/// Whether an agent talks to the server or waits for it to load.
fn in_use(engine: &Engine) -> bool {
    crate::chat::local::uses(engine) || crate::threads::local_agents(engine)
}

/// The port of a server running `model`, started and loaded first when it is not. Blocks while
/// the model loads. A failure is announced (`thread.local`) and returned; a start cut short by
/// [`stop`] or by another model's start is only returned.
pub fn ensure(engine: &Arc<Engine>, model: &'static Model) -> Result<u16, String> {
    // Another model loading would hold `starting` until it finished: stop it first.
    if status(engine).is_some_and(|(running, _)| running.id != model.id) {
        stop(engine);
    }
    let _starting = lock(&engine.local.starting);
    if let Some(server) = lock(&engine.local.server).as_mut().filter(|s| s.model.id == model.id && s.ready) {
        server.last_used = Instant::now();
        return Ok(server.port);
    }
    stop(engine);
    let failed = |why: String| {
        emit(engine, model, "failed", Some(&why));
        Err(why)
    };
    let Some((file, mtp)) = model.file_in(&dir(engine)) else {
        return failed(format!("{} is not in {}", model.file, dir(engine).display()));
    };
    let bin = match server_bin(engine, model.runtime) {
        Ok(bin) => bin,
        Err(why) => return failed(why),
    };
    let port = match TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).and_then(|l| l.local_addr()) {
        Ok(addr) => addr.port(),
        Err(e) => return failed(format!("No free port for the model server: {e}")),
    };
    let log = log_path(engine);
    let template = log.with_file_name("local-model.jinja");
    if let Err(e) = std::fs::write(&template, model.template) {
        return failed(format!("{}: {e}", template.display()));
    }
    // The card's memory is fitted to what is free: the server just stopped must be gone first.
    let_go(engine);
    let serial = engine.local.next_serial.fetch_add(1, Ordering::Relaxed) + 1;
    emit(engine, model, "loading", None);
    let key = format!("{}{}", uuid::Uuid::new_v4().simple(), uuid::Uuid::new_v4().simple());
    lock(keys()).insert(port, key.clone());

    let mut cmd = Command::new(&bin);
    cmd.arg("-m").arg(&file)
        .args(["--alias", model.id, "--host", "127.0.0.1", "--port", &port.to_string()])
        // One conversation with the whole context; thinking off, which is most of a small
        // model's wait, unless the profile turns it on (within a budget). The layers on the card
        // are fitted to its free memory.
        .args(["-c", &CONTEXT.to_string(), "-np", "1", "--jinja", "--no-webui"])
        .args(["--cache-type-k", model.cache, "--cache-type-v", model.cache])
        .args(thinking(crate::threads::LocalStyle::from_env().think))
        .arg("--chat-template-file").arg(&template)
        // Drafts ahead with the MTP head, every one checked by the model itself: what it writes
        // is what it would have written, sooner.
        .args(if mtp { vec!["--spec-type".into(), "draft-mtp".into(), "--spec-draft-n-min".into(), "0".into(),
                            "--spec-draft-n-max".into(), MTP_DRAFT.to_string(), "--spec-draft-p-min".into(), "0".into()] }
              else { Vec::new() })
        // The key in the environment, not the command line any local user can read; and no
        // `/slots`, which would hand out the prompt being worked on.
        .env("LLAMA_API_KEY", &key)
        .arg("--no-slots")
        .stdin(Stdio::null());
    match std::fs::File::create(&log).and_then(|f| Ok((f.try_clone()?, f))) {
        Ok((out, err)) => cmd.stdout(out).stderr(err),
        Err(_) => cmd.stdout(Stdio::null()).stderr(Stdio::null()),
    };
    #[cfg(unix)]
    {
        use std::os::unix::process::CommandExt;
        cmd.process_group(0);
        // SAFETY: prctl is async-signal-safe and touches nothing of the parent's.
        unsafe {
            cmd.pre_exec(|| {
                #[cfg(target_os = "linux")]
                libc::prctl(libc::PR_SET_PDEATHSIG, libc::SIGTERM);
                Ok(())
            });
        }
    }
    // The thread that starts the server waits on it: the parent-death signal follows the thread
    // that forked, so the server dies with this one, which ends only when the server does or
    // Relay does.
    let (tx, rx) = mpsc::channel();
    let weak: Weak<Engine> = Arc::downgrade(engine);
    let waiter = std::thread::Builder::new().name("local-model".into()).spawn(move || {
        let mut child = match cmd.spawn() {
            Ok(child) => child,
            Err(e) => {
                lock(keys()).remove(&port);
                let _ = tx.send(Err(format!("Could not start llama-server: {e}")));
                return;
            }
        };
        let process = Arc::new(Process { pid: child.id(), gone: Mutex::new(false), ended: Condvar::new() });
        let _ = tx.send(Ok(process.clone()));
        let _ = child.wait();
        {
            let mut keys = lock(keys());
            if keys.get(&port) == Some(&key) {
                keys.remove(&port);
            }
        }
        *lock(&process.gone) = true;
        process.ended.notify_all();
        if let Some(engine) = weak.upgrade() {
            exited(&engine, serial);
        }
    });
    if let Err(e) = waiter {
        return failed(format!("Could not start llama-server: {e}"));
    }
    let process = match rx.recv() {
        Ok(Ok(process)) => process,
        Ok(Err(why)) => return failed(why),
        Err(_) => return failed("Could not start llama-server".into()),
    };
    let pid = process.pid;
    *lock(&engine.local.last) = Some(process);
    *lock(&engine.local.server) = Some(Server { model, pid, port, serial, ready: false, last_used: Instant::now() });
    start_watcher(engine);

    let deadline = Instant::now() + LOAD_WITHIN;
    loop {
        if healthy(port, key_for(port).as_deref()) {
            break;
        }
        if lock(&engine.local.server).as_ref().is_none_or(|s| s.serial != serial) {
            return Err(format!("{} stopped before it loaded", model.name));
        }
        if Instant::now() >= deadline {
            stop(engine);
            return failed(format!("{} did not load within {} seconds", model.name, LOAD_WITHIN.as_secs()));
        }
        std::thread::sleep(Duration::from_millis(250));
    }
    match lock(&engine.local.server).as_mut().filter(|s| s.serial == serial) {
        Some(server) => {
            server.ready = true;
            server.last_used = Instant::now();
        }
        None => return Err(format!("{} stopped before it loaded", model.name)),
    }
    emit(engine, model, "ready", None);
    wake_watcher(engine);
    Ok(port)
}

/// The environment that points a thread's Claude Code at the server on `port`, with that
/// server's key. Every model Claude Code would reach for, its background one included, is the
/// local one.
/// The longest reply Claude Code may ask for: a thinking model's thought comes out of the same
/// budget, so it gets its own on top, or room for a long one when it has no limit.
fn output_tokens(think: Option<i32>) -> u32 {
    match think {
        None => MAX_OUTPUT,
        Some(budget) if budget < 0 => MAX_OUTPUT * 3,
        Some(budget) => MAX_OUTPUT + budget as u32,
    }
}

/// llama-server's thinking arguments for a profile's `think`: off, on, or on within a budget.
fn thinking(think: Option<i32>) -> Vec<String> {
    match think {
        None => vec!["--reasoning".into(), "off".into()],
        Some(budget) if budget < 0 => vec!["--reasoning".into(), "on".into()],
        Some(budget) => vec!["--reasoning".into(), "on".into(), "--reasoning-budget".into(), budget.to_string(),
            "--reasoning-budget-message".into(), "Time to answer.".into()],
    }
}

pub fn agent_env(port: u16, model: &Model) -> Vec<(&'static str, String)> {
    // A port no server of Relay's holds gets a key nothing accepts, never a shared one.
    let key = key_for(port).unwrap_or_else(|| uuid::Uuid::new_v4().simple().to_string());
    let mut env = vec![
        ("ANTHROPIC_BASE_URL", format!("http://127.0.0.1:{port}")),
        ("ANTHROPIC_AUTH_TOKEN", key),
        ("CLAUDE_CODE_DISABLE_NONESSENTIAL_TRAFFIC", "1".to_string()),
        // Claude Code's first system block is a billing line that changes with each conversation,
        // so the server could reuse none of the prompt it had already read: every new thread read
        // the whole prompt and tools again. Without it the prefix stays the same.
        ("CLAUDE_CODE_ATTRIBUTION_HEADER", "0".to_string()),
        // Claude Code takes a model it does not know for a 200k one and would never compact
        // before the server refuses past CONTEXT; told a window, it compacts in time. The room
        // for a reply comes out of that window, and so does a summary's (`COMPACT_SLACK`).
        ("CLAUDE_CODE_MAX_CONTEXT_TOKENS", (CONTEXT + COMPACT_SLACK).to_string()),
        ("CLAUDE_CODE_MAX_OUTPUT_TOKENS", output_tokens(crate::threads::LocalStyle::from_env().think).to_string()),
    ];
    for var in ["ANTHROPIC_MODEL", "ANTHROPIC_DEFAULT_OPUS_MODEL", "ANTHROPIC_DEFAULT_SONNET_MODEL", "ANTHROPIC_DEFAULT_HAIKU_MODEL", "ANTHROPIC_SMALL_FAST_MODEL"] {
        env.push((var, model.id.to_string()));
    }
    env
}

fn log_path(engine: &Engine) -> PathBuf {
    let store = engine.store.path();
    if store == std::path::Path::new(":memory:") {
        std::env::temp_dir().join(format!("relay-local-model-{}.log", std::process::id()))
    } else {
        store.with_file_name("local-model.log")
    }
}

/// The last line of the server's log that says something, for a failure's message.
fn log_tail(engine: &Engine) -> Option<String> {
    let text = std::fs::read_to_string(log_path(engine)).ok()?;
    let line = text.lines().rev().find(|l| l.contains(" E ") || l.contains("error")).or_else(|| text.lines().rev().find(|l| !l.trim().is_empty()))?;
    Some(line.trim().chars().take(300).collect())
}

/// The server's process ended. Unless [`stop`] ended it, it died: say so.
fn exited(engine: &Engine, serial: u64) {
    let died = {
        let mut server = lock(&engine.local.server);
        if server.as_ref().is_some_and(|s| s.serial == serial) { server.take() } else { None }
    };
    let Some(server) = died else { return };
    crate::threads::stop_local(engine);
    let why = log_tail(engine).map_or_else(|| format!("{} stopped", server.model.name), |line| format!("{} stopped: {line}", server.model.name));
    emit(engine, server.model, "failed", Some(&why));
}

/// GET /health answers 200 once the model has loaded, 503 while it loads. llama-server lets it
/// through without the key; it is sent anyway, for a server that asks for it.
fn healthy(port: u16, key: Option<&str>) -> bool {
    let addr = SocketAddr::from((Ipv4Addr::LOCALHOST, port));
    let Ok(mut stream) = TcpStream::connect_timeout(&addr, Duration::from_millis(500)) else { return false };
    let _ = stream.set_read_timeout(Some(Duration::from_secs(2)));
    let auth = key.map(|key| format!("Authorization: Bearer {key}\r\n")).unwrap_or_default();
    if stream.write_all(format!("GET /health HTTP/1.1\r\nHost: 127.0.0.1\r\n{auth}Connection: close\r\n\r\n").as_bytes()).is_err() {
        return false;
    }
    let mut head = [0u8; 12];
    stream.read_exact(&mut head).is_ok() && head.starts_with(b"HTTP/1.1 200")
}

/// Wait, up to [`STOP_WITHIN`], for the last server started to end; kill one that will not.
/// Runs only where a server is started, never in a handler: it may take seconds.
fn let_go(engine: &Engine) {
    let Some(process) = lock(&engine.local.last).take() else { return };
    let gone_within = |within: Duration| {
        let gone = lock(&process.gone);
        *process.ended.wait_timeout_while(gone, within, |gone| !*gone).map_or_else(|p| p.into_inner().0, |(g, _)| g)
    };
    if !gone_within(STOP_WITHIN) {
        // Not reaped yet, so its pid is still its own.
        kill(process.pid, true);
        gone_within(Duration::from_secs(2));
    }
}

#[cfg(unix)]
fn kill(pid: u32, hard: bool) {
    // The server leads its own process group.
    if let Ok(pid) = libc::pid_t::try_from(pid) {
        unsafe {
            libc::killpg(pid, if hard { libc::SIGKILL } else { libc::SIGTERM });
        }
    }
}

#[cfg(not(unix))]
fn kill(_pid: u32, _hard: bool) {}

/// Stop a server unused for `threads.local.idle_minutes`, or that no agent uses since one left
/// ([`released`]); one watcher per engine, gone with it. It sleeps until the next of the two is
/// due, and without a server until one is ready.
fn start_watcher(engine: &Arc<Engine>) {
    if engine.local.watcher.get().is_some() {
        return;
    }
    let weak: Weak<Engine> = Arc::downgrade(engine);
    let spawned = std::thread::Builder::new().name("local-model-idle".into()).spawn(move || loop {
        let Some(engine) = weak.upgrade() else { return };
        let rest = look(&engine);
        drop(engine);
        match rest {
            Some(rest) => std::thread::park_timeout(rest),
            None => std::thread::park(),
        }
    });
    if let Ok(handle) = spawned {
        let _ = engine.local.watcher.set(handle.thread().clone());
    }
}

/// Stop the server when it is unused, and say how long until the next look: `None` while no
/// server is ready (its start wakes the watcher). A reply in progress counts as use.
fn look(engine: &Engine) -> Option<Duration> {
    let last_used = match lock(&engine.local.server).as_ref() {
        Some(server) if server.ready => server.last_used,
        Some(_) => return None,
        None => {
            *lock(&engine.local.check) = None;
            return None;
        }
    };
    let now = Instant::now();
    let check = lock(&engine.local.check).filter(|at| *at <= now);
    if check.is_some() {
        *lock(&engine.local.check) = None;
        if !in_use(engine) {
            // Used a moment ago (a thread's agent about to start on it): look again then.
            if now.saturating_duration_since(last_used) < GRACE {
                *lock(&engine.local.check) = Some(last_used + GRACE);
            } else {
                stop(engine);
                return None;
            }
        }
    }
    let mut next = *lock(&engine.local.check);
    let minutes = idle_minutes(engine);
    if minutes > 0 {
        let idle = Duration::from_secs(minutes * 60);
        let due = if now.saturating_duration_since(last_used) < idle {
            last_used + idle
        } else if crate::threads::local_busy(engine) {
            // A reply still being written: unused, at the earliest, from now.
            touch(engine);
            now + idle
        } else {
            stop(engine);
            return None;
        };
        next = Some(next.map_or(due, |at| at.min(due)));
    }
    next.map(|at| at.saturating_duration_since(now))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn local_ids_are_model_refs_a_thread_can_store() {
        for model in MODELS {
            assert!(crate::providers::is_provider_ref(model.id), "{}", model.id);
            assert!(model.file.ends_with(".gguf"), "{}", model.file);
            // Only PrismML's fork is known to load an MTP head.
            assert!(model.mtp.is_none_or(|f| f.ends_with(".gguf") && model.runtime == Runtime::Prism), "{}", model.id);
        }
    }

    #[test]
    fn the_mtp_copy_is_loaded_when_it_is_there() {
        let dir = std::env::temp_dir().join(format!("relay-mtp-{}", uuid::Uuid::new_v4().simple()));
        std::fs::create_dir_all(&dir).unwrap();
        let bonsai = find("bonsai25-27b").unwrap();
        assert_eq!(bonsai.file_in(&dir), None);
        std::fs::write(dir.join(bonsai.file), b"").unwrap();
        assert_eq!(bonsai.file_in(&dir), Some((dir.join(bonsai.file), false)));
        std::fs::write(dir.join(bonsai.mtp.unwrap()), b"").unwrap();
        assert_eq!(bonsai.file_in(&dir), Some((dir.join(bonsai.mtp.unwrap()), true)));
        // The MTP copy alone is enough.
        std::fs::remove_file(dir.join(bonsai.file)).unwrap();
        assert_eq!(bonsai.file_in(&dir).map(|(_, mtp)| mtp), Some(true));
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn the_agent_is_pointed_at_the_server_for_every_model_it_would_use() {
        let env = agent_env(4321, &MODELS[0]);
        let get = |k: &str| env.iter().find(|(var, _)| *var == k).map(|(_, v)| v.as_str());
        assert_eq!(get("ANTHROPIC_BASE_URL"), Some("http://127.0.0.1:4321"));
        assert_eq!(get("ANTHROPIC_SMALL_FAST_MODEL"), Some(MODELS[0].id));
        assert_eq!(get("ANTHROPIC_DEFAULT_HAIKU_MODEL"), Some(MODELS[0].id));
        // The window Claude Code compacts within is the server's and some slack, and the
        // prompt's prefix stays the same from one conversation to the next.
        assert_eq!(get("CLAUDE_CODE_MAX_CONTEXT_TOKENS"), Some("73728"));
        assert_eq!(get("CLAUDE_CODE_ATTRIBUTION_HEADER"), Some("0"));
        // The server's own key, minted per start; a port with no server of Relay's gets one
        // that matches nothing, never a fixed token.
        let unknown = get("ANTHROPIC_AUTH_TOKEN").unwrap().to_string();
        assert_ne!(unknown, "relay-local");
        assert_ne!(agent_env(4321, &MODELS[0]).iter().find(|(var, _)| *var == "ANTHROPIC_AUTH_TOKEN").unwrap().1, unknown);
        lock(keys()).insert(4322, "k".repeat(64));
        let env = agent_env(4322, &MODELS[0]);
        assert_eq!(env.iter().find(|(var, _)| *var == "ANTHROPIC_AUTH_TOKEN").map(|(_, v)| v.as_str()), Some("k".repeat(64).as_str()));
        lock(keys()).remove(&4322);
    }

    #[test]
    fn a_later_system_message_is_a_turn_not_an_error() {
        for model in MODELS {
            assert!(!model.template.contains("System message must be at the beginning"), "{}", model.id);
            assert!(model.template.contains("{%- if not loop.first %}\n            {{- '<|im_start|>system\\n' + content + '<|im_end|>\\n' }}"), "{}", model.id);
        }
        // Bonsai keeps what its own template tells it, which Qwen3.5's does not say.
        assert!(BONSAI25.contains("Reasoning effort is set to xhigh"));
    }

    #[test]
    fn each_runtime_is_found_by_a_name_of_its_own() {
        let (key, name, _) = Runtime::LlamaCpp.lookup();
        assert_eq!((key, name), ("threads.local.server", "llama-server"));
        let (key, name, how) = Runtime::Prism.lookup();
        assert_eq!((key, name), ("threads.local.prism_server", "llama-server-prism"));
        assert!(how.contains("PrismML-Eng/llama.cpp"));
        // Only PrismML's build loads the ternary format.
        for model in MODELS {
            assert_eq!(model.runtime == Runtime::Prism, model.file.contains("PTQ1_0"), "{}", model.id);
        }
    }

    /// With a stand-in for llama-server that answers anything: a model no agent uses is stopped
    /// moments after the last one left, and one left unused for the idle time is stopped by the
    /// watcher, which wakes for it and not before.
    #[test]
    fn a_model_nothing_uses_is_stopped() {
        use std::os::unix::fs::PermissionsExt;
        let engine = Engine::new(crate::Instance::Test, crate::Store::open_memory().unwrap());
        let dir = tempfile::tempdir().unwrap();
        let server = dir.path().join("llama-server");
        std::fs::write(&server, r#"#!/usr/bin/env python3
import sys, http.server
port = int(sys.argv[sys.argv.index('--port') + 1])
class H(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def do_GET(self):
        self.send_response(200)
        self.send_header('Content-Length', '2')
        self.end_headers()
        self.wfile.write(b'{}')
    def log_message(self, *a):
        pass
http.server.HTTPServer(('127.0.0.1', port), H).serve_forever()
"#).unwrap();
        std::fs::set_permissions(&server, std::fs::Permissions::from_mode(0o755)).unwrap();
        let model = find("qwen35-4b").unwrap();
        std::fs::write(dir.path().join(model.file), b"").unwrap();
        for (path, value) in [("threads.local.dir", json!(dir.path())), ("threads.local.server", json!(server))] {
            engine.store.lock().execute("INSERT INTO settings(path,value,updated_at) VALUES (?1,?2,'')", rusqlite::params![path, value.to_string()]).unwrap();
        }
        let gone_within = |within: Duration| {
            let until = Instant::now() + within;
            while status(&engine).is_some() && Instant::now() < until {
                std::thread::sleep(Duration::from_millis(20));
            }
            status(&engine).is_none()
        };
        ensure(&engine, model).unwrap();
        assert_eq!(look(&engine).map(|rest| rest > Duration::from_secs(14 * 60)), Some(true), "nothing to look at before the idle time is up");
        released(&engine);
        assert!(!gone_within(GRACE / 2), "another agent may still start on it");
        assert!(gone_within(Duration::from_secs(5)), "no agent uses it");

        ensure(&engine, model).unwrap();
        if let Some(server) = lock(&engine.local.server).as_mut() {
            server.last_used = Instant::now() - Duration::from_secs(16 * 60);
        }
        wake_watcher(&engine);
        assert!(gone_within(Duration::from_secs(5)), "unused for longer than the idle time");
        assert_eq!(look(&engine), None, "no server: the watcher sleeps until one starts");
    }

    #[test]
    fn nothing_answering_is_not_healthy() {
        let port = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap().local_addr().unwrap().port();
        assert!(!healthy(port, Some("key")));
    }
}
