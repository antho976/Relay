//! The engine's socket: JSON lines, a request answered by its id, events as they happen.
//!
//! One connection. A thread reads it; [`Link::call`] blocks until its answer or the time is up,
//! so it is only ever called off the window's thread. What a terminal prints comes up the same
//! connection as frames of its own (`session.attach`), handed to whoever asked for that session's.
use base64::Engine as _;
use serde_json::{Value, json};
use std::collections::HashMap;
use std::io::{BufRead, BufReader, Write};
use std::os::unix::net::UnixStream;
use std::path::PathBuf;
use std::sync::{Arc, Mutex, mpsc};
use std::time::Duration;

/// An event the engine sent.
#[derive(Debug, Clone)]
pub struct Told {
    pub ev: String,
    pub payload: Value,
}

/// What comes up the connection besides answers.
pub enum Incoming {
    Told(Told),
    /// The connection is over.
    Gone,
}

/// Why a request has no result.
#[derive(Debug, Clone)]
pub struct Refused {
    /// The engine's name for the refusal (`worktree.dirty`); empty for one of the window's own.
    pub code: String,
    pub message: String,
    pub hint: Option<String>,
}

impl Refused {
    fn local(message: &str) -> Self {
        Refused { code: String::new(), message: message.into(), hint: None }
    }

    /// The message, and what to do about it when the engine said.
    pub fn words(&self) -> String {
        match &self.hint {
            Some(hint) if !hint.is_empty() => format!("{} ({hint})", self.message),
            _ => self.message.clone(),
        }
    }
}

type Waiting = Mutex<Option<HashMap<String, mpsc::Sender<Result<Value, Refused>>>>>;
/// Who reads what each session's terminal prints.
type Streams = Mutex<HashMap<String, async_channel::Sender<Vec<u8>>>>;

pub struct Link {
    out: Mutex<UnixStream>,
    waiting: Arc<Waiting>,
    streams: Arc<Streams>,
    serial: Mutex<u64>,
}

/// The socket to talk to: `RELAY_SOCKET` when a test names one, else `RELAY_INSTANCE`'s, else the
/// first engine found running.
pub fn socket() -> PathBuf {
    if let Some(path) = std::env::var_os("RELAY_SOCKET").filter(|path| !path.is_empty()) {
        return PathBuf::from(path);
    }
    let run = std::env::var_os("XDG_RUNTIME_DIR").map(PathBuf::from).unwrap_or_else(|| PathBuf::from(format!("/run/user/{}", unsafe { getuid() })));
    let at = |instance: &str| run.join("relay-v4").join(format!("{instance}.sock"));
    match std::env::var("RELAY_INSTANCE") {
        Ok(instance) if !instance.is_empty() => at(&instance),
        _ => ["stable", "dev"].into_iter().map(at).find(|path| path.exists()).unwrap_or_else(|| at("stable")),
    }
}

unsafe extern "C" {
    fn getuid() -> u32;
}

impl Link {
    /// Connects and asks for the events named by `events` (`chat.*`, `session.changed`…).
    pub fn connect(events: &[&str]) -> Result<(Arc<Link>, async_channel::Receiver<Incoming>), Refused> {
        let down = |why: String| Refused::local(&format!("Relay's engine is not running ({why})"));
        let stream = UnixStream::connect(socket()).map_err(|e| down(e.to_string()))?;
        let read = stream.try_clone().map_err(|e| down(e.to_string()))?;
        let waiting: Arc<Waiting> = Arc::new(Mutex::new(Some(HashMap::new())));
        let (tell, told) = async_channel::unbounded();
        let streams: Arc<Streams> = Arc::default();
        let link = Arc::new(Link { out: Mutex::new(stream), waiting: waiting.clone(), streams: streams.clone(), serial: Mutex::new(0) });
        std::thread::Builder::new().name("link".into()).spawn(move || {
            for line in BufReader::new(read).lines() {
                let Ok(line) = line else { break };
                let Ok(mut value) = serde_json::from_str::<Value>(&line) else { continue };
                if value["stream"] == "pty" {
                    let to = value["session"].as_str().and_then(|session| streams.lock().unwrap().get(session).cloned());
                    let bytes = value["data"].as_str().and_then(|data| base64::engine::general_purpose::STANDARD.decode(data).ok());
                    // A reader that fell behind holds this thread until it has room: the engine
                    // drops frames for a connection that reads too slowly, and says so.
                    if let (Some(to), Some(bytes)) = (to, bytes) {
                        let _ = to.send_blocking(bytes);
                    }
                } else if let Some(ev) = value["ev"].as_str() {
                    let told = Told { ev: ev.to_string(), payload: value["payload"].take() };
                    if tell.send_blocking(Incoming::Told(told)).is_err() {
                        break;
                    }
                } else if let Some(id) = value["id"].as_str().map(str::to_string) {
                    let answer = if value["ok"] == true {
                        Ok(value["result"].take())
                    } else {
                        let error = &value["error"];
                        Err(Refused {
                            code: error["code"].as_str().unwrap_or_default().to_string(),
                            message: error["message"].as_str().unwrap_or("The engine refused it").to_string(),
                            hint: error["hint"].as_str().map(str::to_string),
                        })
                    };
                    if let Some(to) = waiting.lock().unwrap().as_mut().and_then(|w| w.remove(&id)) {
                        let _ = to.send(answer);
                    }
                }
            }
            // Whoever waits hears that no answer comes, and nobody waits again.
            waiting.lock().unwrap().take();
            let _ = tell.send_blocking(Incoming::Gone);
        }).map_err(|e| down(e.to_string()))?;
        link.call("bus.subscribe", json!({"events": events}))?;
        Ok((link, told))
    }

    /// What `session`'s terminal prints from now on, once `session.attach` is asked: one reader
    /// a session, the latest to ask. A few hundred frames wait for a reader that is busy.
    pub fn stream(&self, session: &str) -> async_channel::Receiver<Vec<u8>> {
        let (to, frames) = async_channel::bounded(256);
        self.streams.lock().unwrap().insert(session.to_string(), to);
        frames
    }

    /// Nobody reads `session`'s terminal any more.
    pub fn unstream(&self, session: &str) {
        self.streams.lock().unwrap().remove(session);
    }

    /// Writes one request and gives its id. The window is the person's own: the engine checks
    /// that against the process that connected.
    fn write(&self, op: &str, payload: Value, before: impl FnOnce(&str) -> bool) -> std::io::Result<()> {
        let id = {
            let mut serial = self.serial.lock().unwrap();
            *serial += 1;
            // A v4 UUID's shape, unique to this process and moment: the engine keys replays by it.
            let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_nanos());
            format!("{:08x}-{:04x}-4{:03x}-8{:03x}-{:012x}", (now >> 32) as u32, (now >> 16) as u16, now as u16 & 0xfff, std::process::id() as u16 & 0xfff, *serial & 0xffff_ffff_ffff)
        };
        if !before(&id) {
            return Err(std::io::ErrorKind::NotConnected.into());
        }
        let line = format!("{}\n", json!({"v": 1, "id": id, "actor": "user", "op": op, "payload": payload}));
        self.out.lock().unwrap().write_all(line.as_bytes())
    }

    /// Sends `op` and waits for nothing: a key typed into a terminal, whose answer says nothing.
    /// It writes to the socket, so it too stays off the window's thread.
    pub fn tell(&self, op: &str, payload: Value) {
        let _ = self.write(op, payload, |_| true);
    }

    /// Sends `op` and waits for its answer. Blocks: never on the window's thread.
    pub fn call(&self, op: &str, payload: Value) -> Result<Value, Refused> {
        let (to, answer) = mpsc::channel();
        let mut id = String::new();
        let sent = self.write(op, payload, |new| {
            id = new.to_string();
            self.waiting.lock().unwrap().as_mut().map(|waiting| waiting.insert(id.clone(), to)).is_some()
        });
        if let Err(e) = sent {
            return Err(Refused::local(&match e.kind() {
                std::io::ErrorKind::NotConnected => "Relay's engine is not running".to_string(),
                _ => format!("Relay's engine is not running ({e})"),
            }));
        }
        // Making a checkout and taking one away are the two that take a while.
        let limit = Duration::from_secs(if matches!(op, "session.create" | "session.close") { 180 } else { 30 });
        match answer.recv_timeout(limit) {
            Ok(answer) => answer,
            Err(mpsc::RecvTimeoutError::Timeout) => {
                if let Some(waiting) = self.waiting.lock().unwrap().as_mut() {
                    waiting.remove(&id);
                }
                Err(Refused::local("The engine did not answer in time"))
            }
            Err(mpsc::RecvTimeoutError::Disconnected) => Err(Refused::local("Relay's engine stopped")),
        }
    }
}
