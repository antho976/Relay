//! The engine's socket: JSON lines, a request answered by its id, events as they happen.
//!
//! One connection at a time. A thread reads it; [`Link::call`] blocks until its answer or the
//! time is up, so it is only ever called off the window's thread. The engine gone and back, the
//! same `Link` connects again ([`Link::reconnect`]): every view that holds it works on. What a terminal prints comes up the same
//! connection as frames of its own (`session.attach`), handed to whoever asked for that session's.
use base64::Engine as _;
use relay_chat::wire::{Heard, Line};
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
    /// An event of the chat watched when it came ([`Link::watch`]), and which that was.
    Heard(Arc<str>, Heard),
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
    pub fn local(message: &str) -> Self {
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

/// Who waits for which answer: its result comes as the engine wrote it, for them to read. A
/// page of a chat read on the link's own thread held up every event behind it.
type Waiting = Mutex<Option<HashMap<String, mpsc::Sender<Result<String, Refused>>>>>;
/// Who reads what each session's terminal prints.
type Streams = Mutex<HashMap<String, async_channel::Sender<Vec<u8>>>>;

/// One connection: where requests are written and who waits for answers on it.
struct Conn {
    out: UnixStream,
    waiting: Arc<Waiting>,
}

pub struct Link {
    /// None before the first connection.
    conn: Mutex<Option<Conn>>,
    streams: Arc<Streams>,
    /// The chat whose events the window wants.
    watched: Arc<Mutex<Arc<str>>>,
    serial: Mutex<u64>,
    /// The socket of the first connection: a reconnect dials the same engine, never another
    /// instance found running while this one restarts (its socket is gone meanwhile).
    path: Mutex<Option<PathBuf>>,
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
        let link = Arc::new(Link { conn: Mutex::new(None), streams: Arc::default(), watched: Arc::new(Mutex::new("".into())), serial: Mutex::new(0), path: Mutex::new(None) });
        let told = link.reconnect(events)?;
        Ok((link, told))
    }

    /// Connects again, in place of a connection that is gone, and asks for `events`: what is
    /// waited for on the old one is answered that the engine stopped. What a terminal prints is
    /// asked for again by its terminal (`session.attach` holds for one connection).
    pub fn reconnect(&self, events: &[&str]) -> Result<async_channel::Receiver<Incoming>, Refused> {
        let down = |why: String| Refused::local(&format!("Relay's engine is not running ({why})"));
        let path = self.path.lock().unwrap().clone().unwrap_or_else(socket);
        let stream = UnixStream::connect(&path).map_err(|e| down(e.to_string()))?;
        let read = stream.try_clone().map_err(|e| down(e.to_string()))?;
        let waiting: Arc<Waiting> = Arc::new(Mutex::new(Some(HashMap::new())));
        let (tell, told) = async_channel::unbounded();
        let (streams, watched) = (self.streams.clone(), self.watched.clone());
        let thread_waiting = waiting.clone();
        std::thread::Builder::new().name("link".into()).spawn(move || {
            let mut read = BufReader::with_capacity(64 * 1024, read);
            let mut text = String::new();
            while matches!({ text.clear(); read.read_line(&mut text) }, Ok(read) if read > 0) {
                let Some(line) = Line::read(&text) else { continue };
                if &*line.stream == "pty" {
                    let to = streams.lock().unwrap().get(&*line.session).cloned();
                    let bytes = base64::engine::general_purpose::STANDARD.decode(&*line.data).ok();
                    // A reader that fell behind holds this thread until it has room: the engine
                    // drops frames for a connection that reads too slowly, and says so.
                    if let (Some(to), Some(bytes)) = (to, bytes) {
                        let _ = to.send_blocking(bytes);
                    }
                } else if !line.ev.is_empty() {
                    let payload = line.payload.map_or("null", |payload| payload.get());
                    let told = if &*line.ev == "chat.event" {
                        // Agents write in chats nobody looks at: their words end here, and the
                        // window is not woken for them.
                        let chat = watched.lock().unwrap().clone();
                        let Some(heard) = relay_chat::wire::heard(payload, &chat) else { continue };
                        Incoming::Heard(chat, heard)
                    } else {
                        Incoming::Told(Told { ev: line.ev.to_string(), payload: serde_json::from_str(payload).unwrap_or_default() })
                    };
                    if tell.send_blocking(told).is_err() {
                        break;
                    }
                } else if !line.id.is_empty() {
                    let Some(to) = thread_waiting.lock().unwrap().as_mut().and_then(|w| w.remove(&*line.id)) else { continue };
                    let _ = to.send(if line.ok {
                        Ok(line.result.to_string())
                    } else {
                        let error: Value = line.error.and_then(|error| serde_json::from_str(error.get()).ok()).unwrap_or_default();
                        Err(Refused {
                            code: error["code"].as_str().unwrap_or_default().to_string(),
                            message: error["message"].as_str().unwrap_or("The engine refused it").to_string(),
                            hint: error["hint"].as_str().map(str::to_string),
                        })
                    });
                }
                // A page of a chat is a megabyte: its room is not kept for the next line.
                if text.capacity() > 256 * 1024 {
                    text = String::new();
                }
            }
            // Whoever waits hears that no answer comes, and nobody waits again.
            thread_waiting.lock().unwrap().take();
            let _ = tell.send_blocking(Incoming::Gone);
        }).map_err(|e| down(e.to_string()))?;
        // An old connection still open (its subscribe failed) ends: its reader says so to nobody.
        if let Some(old) = self.conn.lock().unwrap().replace(Conn { out: stream, waiting }) {
            let _ = old.out.shutdown(std::net::Shutdown::Both);
        }
        if let Err(refused) = self.call("bus.subscribe", json!({"events": events})) {
            // Nothing is told on this connection: it ends, and its reader with it, rather than
            // wait on it for good while the next try opens another.
            if let Some(conn) = self.conn.lock().unwrap().take() {
                let _ = conn.out.shutdown(std::net::Shutdown::Both);
            }
            return Err(refused);
        }
        self.path.lock().unwrap().get_or_insert(path);
        Ok(told)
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

    /// Writes one request on the connection there is, after `before` was given its id and the
    /// connection's waiting list (false: not written). The window is the person's own: the
    /// engine checks that against the process that connected.
    fn write(&self, op: &str, payload: Value, before: impl FnOnce(&str, &Arc<Waiting>) -> bool) -> std::io::Result<()> {
        let id = {
            let mut serial = self.serial.lock().unwrap();
            *serial += 1;
            // A v4 UUID's shape, unique to this process and moment: the engine keys replays by it.
            let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_nanos());
            format!("{:08x}-{:04x}-4{:03x}-8{:03x}-{:012x}", (now >> 32) as u32, (now >> 16) as u16, now as u16 & 0xfff, std::process::id() as u16 & 0xfff, *serial & 0xffff_ffff_ffff)
        };
        let line = format!("{}\n", json!({"v": 1, "id": id, "actor": "user", "op": op, "payload": payload}));
        // Held while it is written: an answer comes on the connection its waiter is listed on.
        let mut conn = self.conn.lock().unwrap();
        let Some(conn) = conn.as_mut().filter(|conn| before(&id, &conn.waiting)) else {
            return Err(std::io::ErrorKind::NotConnected.into());
        };
        conn.out.write_all(line.as_bytes())
    }

    /// Sends `op` and waits for nothing: a key typed into a terminal, whose answer says nothing.
    /// It writes to the socket, so it too stays off the window's thread.
    pub fn tell(&self, op: &str, payload: Value) {
        let _ = self.write(op, payload, |_, _| true);
    }

    /// The chat whose events come as [`Incoming::Heard`] from now on; no other's come at all.
    /// Set before the chat is read, so none falls between the page and the first event.
    pub fn watch(&self, session: &str) {
        *self.watched.lock().unwrap() = session.into();
    }

    /// Sends `op` and waits for its answer. Blocks: never on the window's thread.
    pub fn call(&self, op: &str, payload: Value) -> Result<Value, Refused> {
        self.read(op, payload)
    }

    /// [`Link::call`] for an answer of a known shape, read straight into it.
    pub fn read<T: serde::de::DeserializeOwned>(&self, op: &str, payload: Value) -> Result<T, Refused> {
        serde_json::from_str(&self.text(op, payload)?).map_err(|_| Refused::local("Relay's engine answered something that is no answer"))
    }

    /// [`Link::call`] for an answer its caller reads by itself, as the JSON the engine wrote.
    pub fn text(&self, op: &str, payload: Value) -> Result<String, Refused> {
        let from = crate::times::now();
        let got = self.ask(op, payload);
        crate::times::say(|| format!("call {op} {:.2} {}", crate::times::now() - from, got.as_ref().map_or(-1, |text| text.len() as i64)));
        got
    }

    fn ask(&self, op: &str, payload: Value) -> Result<String, Refused> {
        let (to, answer) = mpsc::channel();
        let (mut id, mut on) = (String::new(), None);
        let sent = self.write(op, payload, |new, waiting| {
            (id, on) = (new.to_string(), Some(waiting.clone()));
            waiting.lock().unwrap().as_mut().map(|waiting| waiting.insert(id.clone(), to)).is_some()
        });
        if let Err(e) = sent {
            return Err(Refused::local(&match e.kind() {
                std::io::ErrorKind::NotConnected => "Relay's engine is not running".to_string(),
                _ => format!("Relay's engine is not running ({e})"),
            }));
        }
        // Making a checkout and taking one away are what take a while; a message to a chat whose
        // checkout is gone makes it first.
        // A clone is the network's time, which the engine bounds at 29 minutes.
        let limit = Duration::from_secs(match op {
            "project.clone" => 30 * 60,
            "session.create" | "session.close" | "chat.write" => 180,
            _ => 30,
        });
        match answer.recv_timeout(limit) {
            Ok(answer) => answer,
            Err(mpsc::RecvTimeoutError::Timeout) => {
                if let Some(on) = &on
                    && let Some(waiting) = on.lock().unwrap().as_mut() {
                    waiting.remove(&id);
                }
                Err(Refused::local("The engine did not answer in time"))
            }
            Err(mpsc::RecvTimeoutError::Disconnected) => Err(Refused::local("Relay's engine stopped")),
        }
    }
}
