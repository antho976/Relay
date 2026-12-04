//! Connecting this phone to the owner's server and syncing the store through it (RS_SYNC.md,
//! section 4). Ported from Tally RS's `sync.rs`: the request to connect (the owner taps Allow on
//! Discord), pairing, the key kept in a file of its own, the hand-off of a key paired after the
//! activity went away, and the connect thread are copied with the names changed. What differs:
//!
//! - **Where the store is touched.** Tally applies on the UI thread; Avex's store belongs to the
//!   worker ([`crate::store`]). A sync runs on a thread of its own that asks the worker for what to
//!   send ([`crate::store::SyncJob::Plan`]), talks to the server ([`crate::sync_store::exchange`]),
//!   and hands the answer back to the worker to apply ([`crate::store::SyncJob::Apply`]). Watch
//!   commands queue on the same worker, between the read and the apply.
//! - **When it syncs**: on launch and on coming to the front (then the coach's weekly pass, once the
//!   sync finished or failed: [`State::front`] and [`State::take_finished`]), 5 s after a workout is
//!   finished, 5 s after the last edit outside a workout, and from "Sync now". Never per set, never
//!   on a timer while nothing changed. A failure is tried again after 30 s, doubling to 5 min.
//! - **The first sync** may push (`sync_store`'s table); both copies holding workouts asks the
//!   owner, and nothing is sent until they answer ([`State::answer`]).
//! - **The clock** is the app's ([`crate::app::Clock`]), passed in, so tests pin it.
//! - **Sync's prefs** (where it stands, the last error) are kept in the key's file, not the store.
//!
//! Avex RS never asks to connect by itself: only "Connect" in Settings does. A request already in
//! flight when the app closed is resumed, which sends nothing new.

use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::mpsc::{Receiver, Sender, channel};
use std::sync::Arc;
use std::time::Duration;

use crate::store::{Job, SyncJob, SyncReply, When};
use crate::sync_net::{self as net, Creds, Enrollment, Failure, Net, code};
use crate::sync_store::{self as st, Applied, Choice, Exchanged, Question};
use crate::sync_wire as wire;

/// After a workout is finished, and after the last edit outside one.
pub const SETTLE_MS: i64 = 5_000;
/// A sync that failed is tried again after this, doubling up to [`RETRY_MAX_MS`].
pub const RETRY_MS: i64 = 30_000;
pub const RETRY_MAX_MS: i64 = 5 * 60_000;

/// What the clock says now (ms): the app's, so tests pin it.
pub type Now = Arc<dyn Fn() -> i64 + Send + Sync>;

/// Where connecting this phone to the owner's server stands (Tally's `Connect`).
#[derive(Clone, Debug, PartialEq)]
pub enum Connect {
    Idle,
    Reaching,
    /// Asked; waiting for the owner's Allow on Discord (or the dashboard when not `notified`).
    Waiting { code: String, notified: bool, expires_at: i64, server: String },
    Pairing,
    Connected,
    Denied,
    Expired,
    Trouble { reason: String, cloud_off: bool },
}

/// What the threads hand back, each with the attempt or sync it belongs to.
enum Event {
    Connect(u64, Connect),
    Pending(u64, Option<Enrollment>),
    Paired(u64, Creds, String),
    Synced(u64, Result<Outcome, Failure>),
}

/// How one sync ended.
#[derive(Debug)]
enum Outcome {
    Ask(Question),
    Applied { note: Option<String>, applied: Applied, whole: bool },
}

/// This phone's key to the server and sync's own record, in a file readable by this app only.
#[derive(Default, serde::Serialize, serde::Deserialize)]
struct Secret {
    creds: Option<Creds>,
    pending: Option<Enrollment>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    handed_on: Option<(Creds, String)>,
    #[serde(default)]
    server: Option<String>,
    #[serde(default)]
    last_success: Option<i64>,
    #[serde(default)]
    last_attempt: Option<i64>,
    #[serde(default)]
    last_error: Option<(String, String)>,
    #[serde(default)]
    note: Option<String>,
}

pub const SECRET_FILE: &str = "sync-secret.json";

// The hand-off of a key paired after its App went away (Tally's, unchanged).

struct Handoff {
    pairing: Vec<Option<PathBuf>>,
    paired: Vec<(Option<PathBuf>, Creds, String)>,
}

static HANDOFF: std::sync::Mutex<Handoff> = std::sync::Mutex::new(Handoff { pairing: Vec::new(), paired: Vec::new() });

fn handoff() -> std::sync::MutexGuard<'static, Handoff> {
    HANDOFF.lock().unwrap_or_else(|e| e.into_inner())
}

fn hand_on(h: &mut Handoff, dir: &Option<PathBuf>, creds: Creds, server: String) {
    h.paired.retain(|(d, ..)| d != dir);
    h.paired.push((dir.clone(), creds.clone(), server.clone()));
    let Some(dir) = dir else { return };
    let path = dir.join(SECRET_FILE);
    let mut secret: Secret = std::fs::read_to_string(&path).ok().and_then(|t| serde_json::from_str(&t).ok()).unwrap_or_default();
    secret.pending = None;
    secret.handed_on = Some((creds, server));
    let _ = write_private(&path, &serde_json::to_string(&secret).unwrap_or_default());
}

struct Pairing(Option<PathBuf>);

impl Pairing {
    fn begin(dir: &Option<PathBuf>) -> Option<Pairing> {
        let mut h = handoff();
        if h.pairing.contains(dir) || h.paired.iter().any(|(d, ..)| d == dir) {
            return None;
        }
        h.pairing.push(dir.clone());
        Some(Pairing(dir.clone()))
    }
}

impl Drop for Pairing {
    fn drop(&mut self) {
        let mut h = handoff();
        if let Some(i) = h.pairing.iter().position(|d| *d == self.0) {
            h.pairing.remove(i);
        }
    }
}

#[derive(Default)]
struct Stop {
    cancel: AtomicBool,
    gone: AtomicBool,
}

fn take_handed_on(dir: &Option<PathBuf>) -> Option<(Creds, String)> {
    let mut h = handoff();
    let i = h.paired.iter().position(|(d, ..)| d == dir)?;
    let (_, creds, server) = h.paired.remove(i);
    Some((creds, server))
}

/// What the Settings section shows ([`State::view`]).
#[derive(Clone, Debug, PartialEq)]
pub struct View {
    /// Paired with the owner's server.
    pub connected: bool,
    /// Connected to which host, or the server asked.
    pub host: String,
    /// The section's first line: where it stands.
    pub status: String,
    /// "Last synced 3 min ago", once connected.
    pub last: Option<String>,
    /// One line for a problem, in plain words, or a note on what the last sync did.
    pub problem: Option<String>,
    /// A question for the owner: nothing is sent until they answer.
    pub question: Option<Question>,
    /// A connect is running (Reaching, Waiting, Pairing): Connect is not offered.
    pub connecting: bool,
    /// A sync is running.
    pub syncing: bool,
}

/// The line when the server cannot be reached.
pub const UNREACHABLE: &str = "Your server can't be reached; your workouts are safe on this phone and go when it's back.";
/// The line while a whole copy waits for the workout open to finish.
pub const AFTER_WORKOUT: &str = "Your server's copy comes in when this workout is finished.";
/// The Photos line.
pub const PHOTOS: &str = "Photo files stay on this phone and are not part of the copy.";

pub struct State {
    net: Net,
    now: Now,
    tx: Sender<Event>,
    rx: Receiver<Event>,
    /// The store's worker: `None` until [`State::start`] (no sync at all: shots, most tests).
    jobs: Option<Sender<Job>>,
    when: Option<Arc<dyn Fn() -> When + Send + Sync>>,
    dir: Option<PathBuf>,
    secret: Secret,
    pub connect: Connect,
    cancel: Option<Arc<Stop>>,
    attempt: u64,
    in_flight: Option<u64>,
    syncs: u64,
    /// The next sync is due at this time (ms), from a trigger.
    due: Option<i64>,
    /// The last edit outside a workout (ms): a sync [`SETTLE_MS`] after it.
    dirty_at: Option<i64>,
    /// Failures in a row (the retry's backoff).
    failures: u32,
    retry_at: Option<i64>,
    question: Option<Question>,
    /// The owner's answer, for the next sync.
    choice: Option<Choice>,
    /// A whole copy waits for the workout open to finish.
    after_workout: bool,
    /// A sync that the coach waits for ended (finished or failed) since the last ask.
    finished: bool,
    /// The coach waits for the sync running or due.
    coach_waits: bool,
    device: String,
}

impl Default for State {
    fn default() -> State {
        State::with_net(Net::real(), Arc::new(|| 0))
    }
}

impl Drop for State {
    fn drop(&mut self) {
        let Some(c) = &self.cancel else { return };
        let mut h = handoff();
        c.gone.store(true, Ordering::SeqCst);
        c.cancel.store(true, Ordering::SeqCst);
        for e in self.rx.try_iter() {
            if let Event::Paired(a, creds, server) = e
                && a == self.attempt
            {
                hand_on(&mut h, &self.dir, creds, server);
            }
        }
    }
}

impl State {
    pub fn with_net(net: Net, now: Now) -> State {
        let (tx, rx) = channel();
        State {
            net,
            now,
            tx,
            rx,
            jobs: None,
            when: None,
            dir: None,
            secret: Secret::default(),
            connect: Connect::Idle,
            cancel: None,
            attempt: 0,
            in_flight: None,
            syncs: 0,
            due: None,
            dirty_at: None,
            failures: 0,
            retry_at: None,
            question: None,
            choice: None,
            after_workout: false,
            finished: false,
            coach_waits: false,
            device: device_name(),
        }
    }

    /// Sync starts: the key read from `dir` (none in memory), the worker's queue, the app's clock.
    pub fn start(&mut self, dir: Option<PathBuf>, jobs: Sender<Job>, when: Arc<dyn Fn() -> When + Send + Sync>) {
        let secret: Secret = dir.as_ref().and_then(|d| std::fs::read_to_string(d.join(SECRET_FILE)).ok()).and_then(|t| serde_json::from_str(&t).ok()).unwrap_or_default();
        let handed_on = take_handed_on(&dir).or_else(|| secret.handed_on.clone());
        self.dir = dir;
        self.jobs = Some(jobs);
        self.when = Some(when);
        self.secret = secret;
        if handed_on.is_some() {
            self.secret.pending = None;
            self.secret.handed_on = None;
        }
        if let Some((creds, server)) = handed_on {
            let _ = self.tx.send(Event::Paired(self.attempt, creds, server));
        }
        if self.secret.creds.is_some() {
            self.connect = Connect::Connected;
        }
        let now = (self.now)();
        if self.secret.creds.is_none()
            && let Some(e) = self.secret.pending.clone().filter(|e| e.expires_at > now)
        {
            self.start_connect(e.server.clone(), Some(e));
        }
    }

    /// [`State::start`] ran: the Settings section shows.
    pub fn started(&self) -> bool {
        self.jobs.is_some()
    }

    /// Paired with the owner's server.
    pub fn on(&self) -> bool {
        self.jobs.is_some() && self.secret.creds.is_some()
    }

    /// Another server to connect to (tests; a build for another server sets `AVEX_SERVER`).
    pub fn set_server(&mut self, address: &str) {
        self.secret.server = Some(wire::normalize(address));
    }

    /// The server this phone talks to: the one it paired with, or the one this build was made for.
    pub fn server(&self) -> String {
        wire::normalize(self.secret.server.as_deref().unwrap_or(wire::DEFAULT_SERVER))
    }

    /// The app opened or came to the front: a sync now, and true when the coach is to wait for it
    /// ([`State::take_finished`]). Not connected, or a question waiting: false, the coach runs now.
    pub fn front(&mut self, now: i64) -> bool {
        if !self.on() || self.question.is_some() {
            return false;
        }
        self.trigger(now);
        self.coach_waits = true;
        true
    }

    /// A sync at `at` at the latest.
    pub fn trigger(&mut self, at: i64) {
        self.due = Some(self.due.map_or(at, |d| d.min(at)));
    }

    /// "Sync now".
    pub fn sync_now(&mut self, now: i64) {
        self.retry_at = None;
        self.trigger(now);
    }

    /// A workout was finished: a sync [`SETTLE_MS`] after.
    pub fn finished_workout(&mut self, now: i64) {
        self.trigger(now + SETTLE_MS);
    }

    /// An edit outside a workout: a sync [`SETTLE_MS`] after the last one.
    pub fn edited(&mut self, now: i64) {
        if self.on() {
            self.dirty_at = Some(now);
        }
    }

    /// The sync the coach waited for ended (finished or failed): once.
    pub fn take_finished(&mut self) -> bool {
        std::mem::take(&mut self.finished)
    }

    /// When the next frame is needed for sync's sake (ms): when the next due sync starts. `None`
    /// while nothing is due, a sync runs (its thread wakes the loop) or nothing can start.
    pub fn wake_at(&self) -> Option<i64> {
        if !self.on() || self.in_flight.is_some() || self.question.is_some() {
            return None;
        }
        // While failing, an edit waits for the retry (it carries the edit); a trigger does not.
        let debounce = self.dirty_at.filter(|_| self.retry_at.is_none()).map(|d| d + SETTLE_MS);
        [self.due, debounce, self.retry_at].into_iter().flatten().min()
    }

    /// A connect or a sync is running.
    pub fn busy(&self) -> bool {
        self.in_flight.is_some() || matches!(self.connect, Connect::Reaching | Connect::Pairing | Connect::Waiting { .. })
    }

    /// "Connect": ask the owner's server to let this phone in. Only ever from a tap.
    pub fn connect_now(&mut self) {
        if self.jobs.is_none() || (self.cancel.is_some() && matches!(self.connect, Connect::Reaching | Connect::Waiting { .. } | Connect::Pairing)) {
            return;
        }
        let server = self.server();
        let now = (self.now)();
        let pending = self.secret.pending.clone().filter(|e| wire::normalize(&e.server) == server && e.expires_at > now);
        self.start_connect(server, pending);
    }

    fn start_connect(&mut self, server: String, pending: Option<Enrollment>) {
        self.stop_connect();
        let stop = Arc::new(Stop::default());
        self.cancel = Some(stop.clone());
        self.connect = Connect::Reaching;
        let (net, tx, attempt, dir, now, device) = (self.net.clone(), self.tx.clone(), self.attempt, self.dir.clone(), self.now.clone(), self.device.clone());
        std::thread::spawn(move || {
            let ran = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| run_connect(&net, &tx, &stop, &dir, attempt, &server, pending, &device, &now)));
            if ran.is_err() && !stop.cancel.load(Ordering::Relaxed) {
                let _ = tx.send(Event::Connect(attempt, Connect::Trouble { reason: "Connecting stopped on a fault. Ask again.".into(), cloud_off: false }));
            }
        });
    }

    fn stop_connect(&mut self) {
        if let Some(c) = self.cancel.take() {
            c.cancel.store(true, Ordering::SeqCst);
        }
        self.attempt += 1;
    }

    /// Disconnect: the key and where sync stood are forgotten (the cursor and the generations);
    /// both copies stay as they are. A connect or a sync running is dropped.
    pub fn disconnect(&mut self) {
        self.stop_connect();
        self.in_flight = None;
        self.question = None;
        self.choice = None;
        self.after_workout = false;
        self.due = None;
        self.dirty_at = None;
        self.retry_at = None;
        self.failures = 0;
        if self.coach_waits {
            self.coach_waits = false;
            self.finished = true;
        }
        self.secret = Secret { server: self.secret.server.clone(), ..Secret::default() };
        self.connect = Connect::Idle;
        self.save();
        if let (Some(jobs), Some(when)) = (&self.jobs, &self.when) {
            let (back, _) = channel();
            let _ = jobs.send(Job::Sync(SyncJob::Forget, when(), back));
        }
    }

    /// The owner's answer to the question: keep this phone's copy (`keep`: the server's is
    /// replaced, a copy kept there) or take the server's. The next sync carries it.
    pub fn answer(&mut self, keep: bool, now: i64) {
        let Some(q) = self.question.take() else { return };
        self.choice = Some(if keep { Choice::KeepPhone(q.keep_phone()) } else { Choice::TakeServer });
        self.retry_at = None;
        self.trigger(now);
    }

    /// The import's confirm was given while connected: once the import is in, the next sync
    /// replaces the server's copy with this phone's ([`crate::sync_store::mark_import`]). Sent after
    /// the import on the worker's queue, so it runs after it.
    pub fn import_confirmed(&mut self) {
        if let (true, Some(jobs), Some(when)) = (self.on(), &self.jobs, &self.when) {
            let (back, _) = channel();
            let _ = jobs.send(Job::Sync(SyncJob::MarkImport, when(), back));
        }
    }

    fn save(&self) {
        let Some(dir) = &self.dir else { return };
        let h = handoff();
        let handed_on = h.paired.iter().find(|(d, ..)| d.as_ref() == Some(dir)).map(|(_, c, s)| (c.clone(), s.clone()));
        let s = Secret {
            creds: self.secret.creds.clone(),
            pending: self.secret.pending.clone(),
            handed_on,
            server: self.secret.server.clone(),
            last_success: self.secret.last_success,
            last_attempt: self.secret.last_attempt,
            last_error: self.secret.last_error.clone(),
            note: self.secret.note.clone(),
        };
        drop(h);
        if let Err(e) = write_private(&dir.join(SECRET_FILE), &serde_json::to_string(&s).unwrap_or_default()) {
            eprintln!("avex-rs: keeping the sync key: {e}");
        }
    }

    /// Once a frame and in the background: what the threads sent, and a sync started when due.
    /// `workout` says a workout is open (a whole copy waits for it). True when something changed
    /// that the screen shows.
    pub fn tick(&mut self, now: i64, workout: bool) -> bool {
        if self.jobs.is_none() {
            return false;
        }
        let mut changed = false;
        let events: Vec<Event> = self.rx.try_iter().collect();
        for e in events {
            changed = true;
            match e {
                Event::Connect(a, _) | Event::Pending(a, _) | Event::Paired(a, ..) if a != self.attempt => {}
                Event::Synced(id, _) if self.in_flight != Some(id) => {}
                Event::Connect(_, c) => {
                    if self.secret.creds.is_none() {
                        self.connect = c;
                    }
                }
                Event::Pending(_, p) => {
                    self.secret.pending = p;
                    self.save();
                }
                Event::Paired(_, creds, server) => {
                    // Pairing with another server, or again after a disconnect, starts from
                    // nothing: the next sync probes.
                    self.secret.creds = Some(creds);
                    self.secret.server = Some(wire::normalize(&server));
                    self.secret.last_error = None;
                    self.secret.note = None;
                    self.cancel = None;
                    self.connect = Connect::Connected;
                    self.save();
                    self.trigger(now);
                }
                Event::Synced(_, result) => {
                    self.in_flight = None;
                    if self.coach_waits {
                        self.coach_waits = false;
                        self.finished = true;
                    }
                    self.secret.last_attempt = Some(now);
                    match result {
                        Ok(Outcome::Ask(q)) => {
                            self.question = Some(q);
                            self.failures = 0;
                            self.secret.last_error = None;
                        }
                        Ok(Outcome::Applied { note, applied, whole }) => {
                            self.failures = 0;
                            self.retry_at = None;
                            if let Some(q) = applied.ask {
                                self.question = Some(q);
                            } else if applied.after_workout {
                                self.after_workout = true;
                            } else {
                                self.after_workout = false;
                                self.secret.last_success = Some(now);
                                self.secret.last_error = None;
                                if applied.ahead > 0 {
                                    self.secret.note = Some(format!("{} changes from your server are dated more than a day ahead of this phone's clock and were not taken. Check this phone's date and time.", applied.ahead));
                                } else if let Some(n) = note {
                                    self.secret.note = Some(n);
                                } else if whole {
                                    self.secret.note = Some(st::TOOK_SERVER_ASKED.into());
                                } else if applied.received > 0 {
                                    self.secret.note = None;
                                }
                                // Again soon, but never during a workout: what changed in it goes
                                // when it is finished (or on the next front).
                                if applied.again && !workout {
                                    self.trigger(now + SETTLE_MS);
                                }
                            }
                        }
                        Err(f) => {
                            if f.code == code::UNPAIRED {
                                self.secret.creds = None;
                                self.connect = Connect::Idle;
                            }
                            self.secret.last_error = Some((f.code.clone(), f.message.clone()));
                            self.failures += 1;
                            let wait = (RETRY_MS << (self.failures - 1).min(4)).min(RETRY_MAX_MS);
                            self.retry_at = Some(now + wait);
                        }
                    }
                    self.save();
                }
            }
        }
        if self.on() && self.in_flight.is_none() && self.question.is_none() {
            let due = self.due.is_some_and(|d| d <= now)
                || (self.retry_at.is_none() && self.dirty_at.is_some_and(|d| now - d >= SETTLE_MS))
                || self.retry_at.is_some_and(|r| r <= now);
            // A whole copy waiting for the workout: not again until it is finished.
            if due && !(self.after_workout && workout) {
                self.start_sync(now);
                changed = true;
            }
        } else if !self.on() && self.coach_waits {
            self.coach_waits = false;
            self.finished = true;
        }
        changed
    }

    fn start_sync(&mut self, now: i64) {
        let (Some(creds), Some(jobs), Some(when)) = (self.secret.creds.clone(), self.jobs.clone(), self.when.clone()) else { return };
        self.due = None;
        self.dirty_at = None;
        self.retry_at = None;
        self.syncs += 1;
        let id = self.syncs;
        self.in_flight = Some(id);
        self.secret.last_attempt = Some(now);
        let choice = self.choice.take().unwrap_or(Choice::None);
        let (dial, tx, device) = (self.net.dial.clone(), self.tx.clone(), self.device.clone());
        std::thread::Builder::new()
            .name("avex-sync".into())
            .spawn(move || {
                let result = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| run_sync(dial.as_ref(), &creds, &device, &jobs, when.as_ref(), choice)))
                    .unwrap_or_else(|_| Err(net::fail(code::ANSWER, "The sync stopped on a fault. It goes again by itself.")));
                let _ = tx.send(Event::Synced(id, result));
                crate::wake::wake();
            })
            .expect("sync's thread starts");
    }

    /// What the Settings section shows at `now`.
    pub fn view(&self, now: i64) -> View {
        let connected = self.secret.creds.is_some();
        let host = match &self.secret.creds {
            Some(c) if !c.host.trim().is_empty() => format!("{} · {}", c.host, host_of(&self.server())),
            _ => host_of(&self.server()),
        };
        let connecting = matches!(self.connect, Connect::Reaching | Connect::Waiting { .. } | Connect::Pairing);
        if !connected {
            let (status, problem) = match &self.connect {
                Connect::Waiting { code, notified: true, .. } => (format!("Allow on Discord · {code}"), Some(format!("Your bot sent you a message. Tap Allow if it shows {code}."))),
                Connect::Waiting { code, .. } => (format!("Allow on your dashboard · {code}"), Some(format!("Open your bot's dashboard and allow the request that shows {code}."))),
                Connect::Reaching => ("Reaching your server".into(), None),
                Connect::Pairing => ("Connecting".into(), None),
                Connect::Denied => ("Your server declined this phone".into(), Some("Ask again with Connect.".into())),
                Connect::Expired => ("The request ran out".into(), Some("Nobody answered in 15 minutes. Ask again with Connect.".into())),
                Connect::Trouble { reason, .. } => ("Not connected".into(), Some(reason.clone())),
                Connect::Connected | Connect::Idle => match &self.secret.last_error {
                    Some((c, m)) if c == code::UNPAIRED => ("Your server no longer knows this phone".into(), Some(m.clone())),
                    _ => ("Not connected".into(), None),
                },
            };
            return View { connected, host, status, last: None, problem, question: None, connecting, syncing: false };
        }
        let syncing = self.in_flight.is_some();
        let status = if syncing {
            "Syncing".to_string()
        } else if self.question.is_some() {
            "Waiting for your answer".to_string()
        } else {
            format!("Connected to {}", host_of(&self.server()))
        };
        let last = Some(match self.secret.last_success {
            Some(t) => format!("Last synced {}", ago(t, now)),
            None => "Not synced yet".into(),
        });
        let failing = self.secret.last_error.as_ref().filter(|_| self.secret.last_attempt.unwrap_or(0) >= self.secret.last_success.unwrap_or(0));
        let problem = if self.after_workout {
            Some(AFTER_WORKOUT.to_string())
        } else if let Some((c, m)) = failing {
            Some(if c == code::UNREACHABLE { UNREACHABLE.to_string() } else { m.clone() })
        } else {
            self.secret.note.clone()
        };
        View { connected, host, status, last, problem, question: self.question.clone(), connecting, syncing }
    }

    /// Tests and shots: the question as if a sync had asked it.
    #[doc(hidden)]
    pub fn pretend(&mut self, creds: Option<Creds>, question: Option<Question>, last_success: Option<i64>, error: Option<(&str, &str)>, after_workout: bool) {
        self.secret.creds = creds;
        if self.secret.creds.is_some() {
            self.connect = Connect::Connected;
        }
        self.question = question;
        self.secret.last_success = last_success;
        self.secret.last_attempt = last_success.map(|t| t + 1).or(Some(1));
        self.secret.last_error = error.map(|(c, m)| (c.to_string(), m.to_string()));
        self.after_workout = after_workout;
    }

    /// Tests and shots: a connect waiting on the owner's Allow.
    #[doc(hidden)]
    pub fn pretend_waiting(&mut self, code: &str, expires_at: i64) {
        self.connect = Connect::Waiting { code: code.into(), notified: true, expires_at, server: self.server() };
    }
}

/// "anthobot.bid" from "https://anthobot.bid".
fn host_of(server: &str) -> String {
    server.split_once("://").map_or(server, |(_, r)| r).trim_end_matches('/').to_string()
}

/// One sync on sync's own thread: the plan from the worker, the exchange, the apply on the worker.
fn run_sync(dial: &dyn net::Dial, creds: &Creds, device: &str, jobs: &Sender<Job>, when: &(dyn Fn() -> When + Send + Sync), choice: Choice) -> Result<Outcome, Failure> {
    let gone = || net::fail("avex.store", "The store's thread stopped. Close the app and open it again.");
    let (back, replies) = channel();
    jobs.send(Job::Sync(SyncJob::Plan(choice), when(), back.clone())).map_err(|_| gone())?;
    let plan = match replies.recv().map_err(|_| gone())? {
        SyncReply::Plan(p) => p?,
        _ => return Err(gone()),
    };
    let mut session = net::open(dial, creds)?;
    let (exchanged, mark) = st::exchange(&mut session, device, plan)?;
    drop(session);
    let answer = match exchanged {
        Exchanged::Ask(q) => return Ok(Outcome::Ask(q)),
        Exchanged::Answer(a) => a,
    };
    let (note, whole) = (answer.note.clone(), answer.whole && answer.asked);
    jobs.send(Job::Sync(SyncJob::Apply(Box::new(answer), mark), when(), back)).map_err(|_| gone())?;
    match replies.recv().map_err(|_| gone())? {
        SyncReply::Applied(a) => Ok(Outcome::Applied { note, applied: a?, whole }),
        _ => Err(gone()),
    }
}

/// "just now", "4 min ago", "2 h ago", "3 days ago".
pub fn ago(at_ms: i64, now: i64) -> String {
    let s = (now - at_ms) / 1000;
    match s {
        s if s < 45 => "just now".into(),
        s if s < 3600 => format!("{} min ago", (s / 60).max(1)),
        s if s < 86400 => format!("{} h ago", s / 3600),
        s if s < 2 * 86400 => "yesterday".into(),
        s => format!("{} days ago", s / 86400),
    }
}

/// The name the server lists this phone under, and records its syncs for (1 to 64 characters).
pub fn device_name() -> String {
    #[cfg(target_os = "android")]
    let place = "a phone".to_string();
    #[cfg(not(target_os = "android"))]
    let place = std::fs::read_to_string("/etc/hostname").ok().map(|h| h.trim().to_string()).filter(|h| !h.is_empty()).unwrap_or_else(|| "this computer".into());
    let name = format!("Avex RS on {place}");
    name.chars().filter(|c| !c.is_control()).take(64).collect()
}

/// Writes `text` to `path` readable by this app only (0600), whole or not at all (Tally's).
fn write_private(path: &Path, text: &str) -> std::io::Result<()> {
    let tmp = path.with_extension("tmp");
    {
        let mut o = std::fs::OpenOptions::new();
        o.write(true).create(true).truncate(true);
        #[cfg(unix)]
        std::os::unix::fs::OpenOptionsExt::mode(&mut o, 0o600);
        let mut f = o.open(&tmp)?;
        #[cfg(unix)]
        std::fs::set_permissions(&tmp, std::os::unix::fs::PermissionsExt::from_mode(0o600))?;
        std::io::Write::write_all(&mut f, text.as_bytes())?;
        f.sync_all()?;
    }
    std::fs::rename(&tmp, path)
}

/// Asks the server to let this phone in and waits for the owner's answer (Tally's `run_connect`,
/// on the app's clock): every two seconds for the first minute, then every six; once allowed,
/// pairs, collecting a fresh link up to three times.
#[allow(clippy::too_many_arguments)]
fn run_connect(net: &Net, tx: &Sender<Event>, stop: &Stop, dir: &Option<PathBuf>, attempt: u64, server: &str, pending: Option<Enrollment>, device: &str, now: &Now) {
    let cancel = &stop.cancel;
    let send = |e: Event| {
        if !cancel.load(Ordering::Relaxed) {
            let _ = tx.send(e);
        }
    };
    let say = |c: Connect| {
        send(Event::Connect(attempt, c));
        crate::wake::wake();
    };
    let pending_is = |e: Option<Enrollment>| {
        send(Event::Pending(attempt, e));
        crate::wake::wake();
    };
    let trouble = |f: Failure| say(Connect::Trouble { cloud_off: f.code == code::CLOUD_OFF, reason: f.message });
    let e = match pending {
        Some(e) => e,
        None => {
            say(Connect::Reaching);
            match net::hello(net.http.as_ref(), server) {
                Ok(true) => {}
                Ok(false) => return say(Connect::Trouble { reason: "Relay is not running on your server yet".into(), cloud_off: true }),
                Err(f) => return trouble(f),
            }
            if cancel.load(Ordering::Relaxed) {
                return;
            }
            match net::enroll(net.http.as_ref(), server, device, now()) {
                Ok(e) => {
                    pending_is(Some(e.clone()));
                    e
                }
                Err(f) => return trouble(f),
            }
        }
    };
    let started = std::time::Instant::now();
    let (mut failures, mut pairings) = (0, 0);
    while now() < e.expires_at {
        if cancel.load(Ordering::Relaxed) {
            return;
        }
        say(Connect::Waiting { code: e.code.clone(), notified: e.notified, expires_at: e.expires_at, server: e.server.clone() });
        match net::claim(net.http.as_ref(), &e) {
            net::Claim::Waiting => failures = 0,
            net::Claim::Ready(link) => {
                if cancel.load(Ordering::Relaxed) {
                    return;
                }
                let Some(_pairing) = Pairing::begin(dir) else {
                    sleep_unless(cancel, Duration::from_secs(2));
                    continue;
                };
                say(Connect::Pairing);
                match net::pair(net.dial.as_ref(), &link, device, now()) {
                    Ok(creds) => {
                        {
                            let mut h = handoff();
                            if stop.gone.load(Ordering::SeqCst) {
                                hand_on(&mut h, dir, creds, e.server.clone());
                            } else {
                                send(Event::Pending(attempt, None));
                                send(Event::Paired(attempt, creds, e.server.clone()));
                            }
                        }
                        crate::wake::wake();
                        return;
                    }
                    Err(f) => {
                        pairings += 1;
                        if pairings >= 3 {
                            pending_is(None);
                            return trouble(f);
                        }
                    }
                }
            }
            net::Claim::Denied => {
                pending_is(None);
                return say(Connect::Denied);
            }
            net::Claim::Expired | net::Claim::Spent => {
                pending_is(None);
                return say(Connect::Expired);
            }
            net::Claim::Trouble(reason) => {
                failures += 1;
                if failures >= 10 {
                    return say(Connect::Trouble { reason, cloud_off: false });
                }
            }
        }
        let wait = if started.elapsed() < Duration::from_secs(60) { 2_000 } else { 6_000 };
        if !sleep_unless(cancel, Duration::from_millis(wait)) {
            return;
        }
    }
    pending_is(None);
    say(Connect::Expired);
}

fn sleep_unless(cancel: &AtomicBool, wait: Duration) -> bool {
    for _ in 0..wait.as_millis() / 100 {
        if cancel.load(Ordering::Relaxed) {
            return false;
        }
        std::thread::sleep(Duration::from_millis(100));
    }
    !cancel.load(Ordering::Relaxed)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ago_reads_in_plain_words() {
        assert_eq!(ago(0, 10_000), "just now");
        assert_eq!(ago(0, 180_000), "3 min ago");
        assert_eq!(ago(0, 7_200_000), "2 h ago");
        assert_eq!(ago(0, 3 * 86_400_000), "3 days ago");
    }

    #[test]
    fn the_name_is_short_and_printable() {
        let n = device_name();
        assert!(!n.is_empty() && n.chars().count() <= 64 && n.chars().all(|c| !c.is_control()));
    }
}
