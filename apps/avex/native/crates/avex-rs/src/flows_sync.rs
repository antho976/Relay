//! Sync against a fake server (RS_SYNC.md section 4's tests): the fake runs relay-gym's real
//! `Avex::sync_page` in-process over a store of its own on disk, as Tally's runs relay-money, behind
//! fake [`Dial`] and [`Http`] implementations. Nothing opens a socket; the clock is pinned (the app's
//! frames move it); real stores on disk, behind the real worker thread. Screens are driven by taps.

use std::collections::{BTreeMap, VecDeque};
use std::path::{Path, PathBuf};
use std::sync::mpsc::{Receiver, channel};
use std::sync::{Arc, Mutex};
use std::time::Duration;

use jiff::civil::{Date, date};
use jiff::tz::TimeZone;
use relay_gym::avex::{Avex, AvexError};
use relay_gym::sync_wire::Change;
use serde_json::{Value, json};

use crate::app::{App, Clock, Host, Next, Page, SyncStart};
use crate::store::{Link, Shared, Source};
use crate::sync_net::{Dial, Failure, Http, Lines, Net, Requester, code, fail};
use crate::sync_store::{self as st, Asked, Choice, Exchanged, pref};
use crate::ui::{Phase, Touch};

const TUE: Date = date(2026, 12, 1);
const LIMIT: Duration = Duration::from_secs(20);
const ROUTE: &str = "wss://server.test/join/r";

/// Relay's `gym.sync` as the server runs it, over a store of its own on disk.
struct Server {
    avex: Avex,
    dir: PathBuf,
    requests: Vec<Value>,
    replaces: usize,
    down: bool,
    /// Pages at most this long, whatever the phone asks.
    page: Option<u64>,
    now: i64,
    /// The next request waits for this before it is handled.
    gate: Option<Receiver<()>>,
}

type Srv = Arc<Mutex<Server>>;

/// Noon on Tuesday 1 December 2026, the pinned clock's.
fn noon() -> i64 {
    crate::seed::at(TUE, jiff::civil::Time::constant(12, 0, 0, 0), &TimeZone::UTC)
}

impl Server {
    fn handle(&mut self, op: &str, p: &Value) -> Result<Value, Failure> {
        assert_eq!(op, st::OP);
        self.requests.push(p.clone());
        let replace = p.get("replace").and_then(Value::as_bool).unwrap_or(false);
        if replace {
            self.replaces += 1;
        }
        let changes: Vec<Change> = serde_json::from_value(p["changes"].clone()).unwrap();
        let limit = p.get("limit").and_then(Value::as_u64).map(|l| self.page.map_or(l, |m| l.min(m)) as usize);
        let out = self
            .avex
            .sync_page(p["device"].as_str().unwrap(), replace, p["since"].as_i64().unwrap(), p.get("generation").and_then(Value::as_str), &changes, limit, self.now)
            .map_err(|e| match e {
                AvexError::Stale(m) => fail(st::STALE, m),
                e => fail("gym.invalid", e.to_string()),
            })?;
        Ok(serde_json::to_value(out).unwrap())
    }

    fn snapshots(&self) -> usize {
        std::fs::read_dir(self.dir.join("avex-backups")).map_or(0, |d| d.count())
    }

    /// Every change the phone sent, all requests together.
    fn sent(&self) -> usize {
        self.requests.iter().map(|r| r["changes"].as_array().map_or(0, Vec::len)).sum()
    }
}

/// The server's store answering in-process, for the store-level tests.
struct Direct(Srv);

impl Requester for Direct {
    fn request(&mut self, op: &str, payload: &Value, _wait: Duration) -> Result<Value, Failure> {
        self.0.lock().unwrap().handle(op, payload)
    }
}

/// The door: greets, admits a pairing code or a proof, then answers each request line.
struct FakeDial(Srv);

struct FakeLines {
    srv: Srv,
    queue: VecDeque<String>,
}

impl Dial for FakeDial {
    fn open(&self, route: &str) -> Result<Box<dyn Lines>, Failure> {
        assert_eq!(route, ROUTE, "only the fake's route is ever opened");
        if self.0.lock().unwrap().down {
            return Err(fail(code::UNREACHABLE, "Your server could not be reached"));
        }
        let greet = json!({"v": 1, "relay": "remote", "host": "Cloud", "host_id": "h", "instance": "cloud", "challenge": "c1"}).to_string();
        Ok(Box::new(FakeLines { srv: self.0.clone(), queue: [greet].into() }))
    }
}

impl Lines for FakeLines {
    fn send(&mut self, line: &str) -> Result<(), Failure> {
        let v: Value = serde_json::from_str(line).unwrap();
        if v.get("pair").is_some() || v.get("proof").is_some() {
            self.queue.push_back(json!({"v": 1, "ok": true, "device": "d1", "token": "t1", "host": "Cloud"}).to_string());
            return Ok(());
        }
        let gate = self.srv.lock().unwrap().gate.take();
        if let Some(g) = gate {
            let _ = g.recv();
        }
        let id = v["id"].as_str().unwrap().to_string();
        let r = self.srv.lock().unwrap().handle(v["op"].as_str().unwrap(), &v["payload"]);
        self.queue.push_back(match r {
            Ok(result) => json!({"id": id, "ok": true, "result": result}).to_string(),
            Err(f) => json!({"id": id, "ok": false, "error": {"code": f.code, "message": f.message}}).to_string(),
        });
        Ok(())
    }

    fn next(&mut self, _wait: Duration) -> Result<String, Failure> {
        self.queue.pop_front().ok_or_else(|| fail(code::UNREACHABLE, "Your server closed the connection"))
    }
}

/// The bot's `/api/tally`: Relay is there, a request is allowed at once.
struct FakeHttp(Arc<Mutex<Vec<Value>>>);

impl Http for FakeHttp {
    fn get(&self, url: &str) -> Result<(u16, Option<Value>), Failure> {
        assert_eq!(url, "https://server.test/api/tally");
        Ok((200, Some(json!({"service": "tally-cloud", "cloud": true}))))
    }
    fn post(&self, url: &str, body: &Value) -> Result<(u16, Option<Value>), Failure> {
        self.0.lock().unwrap().push(body.clone());
        if url.ends_with("/enroll") {
            Ok((201, Some(json!({"id": "e1", "code": "7F3A", "notified": true}))))
        } else {
            let link = format!("relay://pair?v=1&code=AB12&host=Cloud&via={}", ROUTE.replace(':', "%3A").replace('/', "%2F"));
            Ok((200, Some(json!({"status": "ready", "link": link}))))
        }
    }
}

struct Quiet;
impl Host for Quiet {
    fn log(&self, _: &str) {}
    fn pick_backup(&self) -> bool {
        true
    }
}

/// A folder of its own, gone with it.
struct Temp(PathBuf);

impl Temp {
    fn new(name: &str) -> Temp {
        static N: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
        let n = N.fetch_add(1, std::sync::atomic::Ordering::SeqCst);
        let dir = std::env::temp_dir().join(format!("avex-sync-{name}-{}-{n}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        Temp(dir)
    }
}

impl Drop for Temp {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

/// A store on disk in `dir`, the demo's five weeks from `seed` in it (or nothing).
fn store(dir: &Path, seed: Option<u64>) -> Avex {
    let mut a = Avex::open(&dir.join("avex.db")).unwrap();
    if let Some(s) = seed {
        crate::seed::demo(&mut a, TUE, &TimeZone::UTC, s).unwrap();
    }
    a
}

fn server(seed: Option<u64>) -> (Srv, Temp) {
    let t = Temp::new("server");
    let avex = store(&t.0, seed);
    let s = Server { avex, dir: t.0.clone(), requests: Vec::new(), replaces: 0, down: false, page: None, now: noon() + 3_600_000, gate: None };
    (Arc::new(Mutex::new(s)), t)
}

/// The key this phone keeps once paired, as pairing writes it.
fn pair_file(dir: &Path) {
    let secret = json!({"creds": {"host": "Cloud", "routes": [ROUTE], "device": "d1", "token": "t1", "paired_at": 0}, "server": "https://server.test"});
    std::fs::write(dir.join(crate::sync::SECRET_FILE), secret.to_string()).unwrap();
}

/// Live rows of every synced table and the synced settings, by table and uid.
fn rows(a: &Avex) -> BTreeMap<(String, String), Value> {
    a.changes_since(0, None).unwrap().0.into_iter().filter(|c| !c.deleted).map(|c| ((c.table, c.uid), Value::Object(c.row))).collect()
}

fn count(a: &Avex, table: &str) -> usize {
    rows(a).keys().filter(|k| k.0 == table).count()
}

/// The app on a phone's store in `dir`, its sync on the fake.
struct T {
    a: App,
    now: u64,

    dir: PathBuf,
    http: Arc<Mutex<Vec<Value>>>,
}

impl T {
    fn on(dir: &Path, srv: &Srv) -> T {
        T::with_link(dir, srv, Link::spawn(Source::Dir(dir.to_path_buf())))
    }

    fn with_link(dir: &Path, srv: &Srv, link: Link) -> T {
        let http = Arc::new(Mutex::new(Vec::new()));
        let net = Net { dial: Arc::new(FakeDial(srv.clone())), http: Arc::new(FakeHttp(http.clone())) };
        let mut a = App::with_sync(Arc::new(Quiet), 0, link, Clock::pinned(TUE), Some(SyncStart { dir: Some(dir.to_path_buf()), net }));
        a.resize(780.0, 1736.0, 0.0, 0.0);
        let mut t = T { a, now: 16_000_000, dir: dir.to_path_buf(), http };
        t.run();
        t
    }

    /// Frames until the worker has answered everything and no sync or connect runs.
    fn run(&mut self) {
        for _ in 0..4000 {
            crate::clock::pin(self.now);
            self.a.frame(self.now);
            self.now += 16_000_000;
            assert!(self.a.settle_store(LIMIT), "the store answered");
            if !self.a.sync.busy() && self.a.store.pending() == 0 {
                crate::clock::pin(self.now);
                self.a.frame(self.now);
                self.now += 16_000_000;
                if !self.a.sync.busy() && self.a.store.pending() == 0 {
                    return;
                }
            }
            std::thread::sleep(Duration::from_millis(3));
        }
        panic!("sync did not settle");
    }

    /// Time passes (the pinned clock moves by frames), then [`T::run`].
    fn later(&mut self, ms: u64) {
        self.now += ms * 1_000_000;
        self.run();
    }

    fn tap(&mut self, name: &str) {
        if self.a.ui.marks.iter().all(|m| m.0 != name) && self.a.reveal(name) {
            self.run();
        }
        let r = self.a.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1).unwrap_or_else(|| panic!("no {name} on screen: {:?} {:?} {}", self.a.page, self.a.ui.marks.iter().map(|m| &m.0).collect::<Vec<_>>(), self.a.pdata.is_some()));
        let (x, y) = ((r[0] + r[2] / 2.0) * 2.0, (r[1] + r[3] / 2.0) * 2.0);
        crate::clock::pin(self.now);
        self.a.touch(Touch { id: 1, phase: Phase::Down, x, y, t_ns: self.now });
        self.a.touch(Touch { id: 1, phase: Phase::Up, x, y, t_ns: self.now + 50_000_000 });
        self.now += 16_000_000;
        crate::clock::pin(self.now);
        self.a.frame(self.now);
        self.now += 16_000_000;
    }

    /// Settings open and read, scrolled to its foot (the "Your server" section).
    fn settings(&mut self) {
        // From Profile, as a person opens it: its reads come first.
        self.a.tab = crate::app::Tab::Profile;
        self.a.page = Page::Tabs;
        self.run();
        self.a.open_settings();
        self.run();
        if let Some(l) = &mut self.a.settings {
            l.scroll.off = 100_000.0;
        }
        crate::clock::pin(self.now);
        self.a.frame(self.now);
        self.now += 16_000_000;
        self.a.frame(self.now);
        self.now += 16_000_000;
    }

    /// The phone's store, read beside the worker (SQLite allows a second connection).
    fn phone(&self) -> Avex {
        Avex::open(&self.dir.join("avex.db")).unwrap()
    }

    fn view(&self) -> crate::sync::View {
        self.a.sync.view(self.a.now_ms())
    }
}

fn no_replace_anywhere(s: &Server) {
    assert!(s.requests.iter().all(|r| r.get("replace").is_none()), "a payload carried replace");
}

#[test]
fn no_payload_carries_replace_but_a_replace_server_and_only_two_places_make_one() {
    // The serialised payloads are pinned in sync_store's own test; here, the source: nothing but
    // sync_store builds a ReplaceServer or writes `replace: true`, and sync_store builds it in one
    // place (`plan`), from the owner's KeepPhone or the import's mark.
    let src = Path::new(env!("CARGO_MANIFEST_DIR")).join("src");
    for e in std::fs::read_dir(&src).unwrap() {
        let p = e.unwrap().path();
        let name = p.file_name().unwrap().to_string_lossy().to_string();
        if name == "flows_sync.rs" || !name.ends_with(".rs") {
            continue;
        }
        let text = std::fs::read_to_string(&p).unwrap();
        if name == "sync_store.rs" {
            assert_eq!(text.matches("ReplaceServer { changes").count(), 1, "built once, in `plan`");
            assert_eq!(text.matches("ReplaceIn {").count(), 2, "sent by `replace`, and read in its test");
        } else {
            for bad in ["ReplaceServer {", "KeepPhone(())", "replace: true", "\"replace\""] {
                assert!(!text.contains(bad), "{name} holds {bad}");
            }
        }
    }
}

#[test]
fn a_phone_with_data_fills_an_empty_server_row_for_row_without_a_replace() {
    let (srv, _s) = server(None);
    let phone = Temp::new("push");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    let mut t = T::on(&phone.0, &srv);
    t.later(6_000);
    let s = srv.lock().unwrap();
    no_replace_anywhere(&s);
    assert_eq!(s.replaces, 0);
    let first = &s.requests[0];
    assert_eq!((first["since"].as_i64(), first["limit"].as_u64(), first.get("generation")), (Some(0), Some(1), None), "the first request is the probe");
    assert!(first["changes"].as_array().unwrap().is_empty());
    assert_eq!(rows(&t.phone()), rows(&s.avex), "the server holds this phone's rows, row for row");
    assert!(count(&s.avex, "session") > 10);
    drop(s);
    assert!(t.view().last.unwrap().starts_with("Last synced"));
    // Nothing moves: no frame is asked for.
    assert_eq!(t.a.frame(t.now), Next::OnInput);
    t.now += 16_000_000;
    assert_eq!(t.a.frame(t.now), Next::OnInput);
}

#[test]
fn an_empty_phone_takes_a_servers_store_whole_in_pages() {
    let (srv, _s) = server(Some(7));
    srv.lock().unwrap().page = Some(7);
    let phone = Temp::new("pull");
    pair_file(&phone.0);
    let mut t = T::on(&phone.0, &srv);
    let s = srv.lock().unwrap();
    assert!(s.requests.len() > 20, "paged at 7: {}", s.requests.len());
    assert_eq!(s.sent(), 0, "nothing sent");
    assert_eq!(s.replaces, 0);
    let n = count(&s.avex, "session");
    drop(s);
    assert_eq!(count(&t.phone(), "session"), n);
    assert!(matches!(t.a.state, Some(crate::today::State::Ready { .. })), "the program came with it: Train, not the first run");
    // The coach then ran on the copy taken; its week goes up a quiet five seconds later.
    t.later(6_000);
    assert_eq!(rows(&t.phone()), rows(&srv.lock().unwrap().avex));
}

#[test]
fn both_holding_asks_and_sends_nothing_until_the_owner_answers_keep() {
    let (srv, _s) = server(Some(7));
    let phone = Temp::new("both-keep");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    let mut t = T::on(&phone.0, &srv);
    let before = rows(&srv.lock().unwrap().avex);
    {
        let s = srv.lock().unwrap();
        assert_eq!((s.requests.len(), s.sent(), s.replaces), (1, 0, 0), "only the probe went");
    }
    t.later(60_000);
    t.settings();
    let v = t.view();
    let q = v.question.clone().expect("asked");
    assert_eq!(q.kind, Asked::BothHold);
    assert!(q.phone.sessions > 0 && q.server.sessions > 0);
    assert_eq!(v.status, "Waiting for your answer");
    assert_eq!(srv.lock().unwrap().sent(), 0);
    assert_eq!(rows(&srv.lock().unwrap().avex), before, "the server is as it was");
    t.tap("sync:keep");
    t.run();
    let s = srv.lock().unwrap();
    assert_eq!(s.replaces, 1, "one replace, on the owner's word");
    assert_eq!(s.snapshots(), 1, "the server kept a copy of its own first");
    assert_eq!(rows(&t.phone()), rows(&s.avex));
}

#[test]
fn both_holding_and_take_your_servers_takes_it_and_keeps_a_copy_here() {
    let (srv, _s) = server(Some(7));
    let phone = Temp::new("both-take");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    // The phone's look and when its feed was opened are the phone's own: a take keeps them.
    {
        let mut a = Avex::open(&phone.0.join("avex.db")).unwrap();
        for k in crate::appearance::KEYS.iter().chain([&crate::store::FEED_SEEN_KEY]) {
            a.set_setting(k, "kept", noon()).unwrap();
        }
    }
    let mut t = T::on(&phone.0, &srv);
    t.settings();
    t.tap("sync:take");
    t.run();
    for k in crate::appearance::KEYS.iter().chain([&crate::store::FEED_SEEN_KEY]) {
        assert_eq!(t.phone().setting(k).unwrap().as_deref(), Some("kept"), "{k} stays through a take");
    }
    let s = srv.lock().unwrap();
    assert_eq!((s.replaces, s.sent()), (0, 0));
    no_replace_anywhere(&s);
    assert_eq!(rows(&t.phone()), rows(&s.avex));
    assert_eq!(std::fs::read_dir(phone.0.join("avex-backups")).unwrap().count(), 1, "this phone's store was copied first");
    drop(s);
    assert_eq!(t.view().problem.as_deref(), Some(st::TOOK_SERVER_ASKED));
}

/// Another device replaces the server's store (the PC's accept, a restore).
fn replace_servers(srv: &Srv, seed: u64) {
    let other = Temp::new("other");
    let o = store(&other.0, Some(seed));
    let (all, _) = o.changes_since(0, None).unwrap();
    let mut s = srv.lock().unwrap();
    let now = s.now;
    s.avex.sync_page("Other", true, 0, None, &all, None, now).unwrap();
}

#[test]
fn a_stale_server_is_taken_whole_with_a_copy_here_or_asked_about_over_unsent_changes() {
    let (srv, _s) = server(None);
    let phone = Temp::new("stale");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    let mut t = T::on(&phone.0, &srv);
    t.later(6_000);
    replace_servers(&srv, 9);
    t.a.sync.sync_now(t.a.now_ms());
    t.run();
    assert_eq!(rows(&t.phone()), rows(&srv.lock().unwrap().avex), "taken whole");
    assert_eq!(t.view().problem.as_deref(), Some(st::TOOK_SERVER));
    assert_eq!(std::fs::read_dir(phone.0.join("avex-backups")).unwrap().count(), 1, "a copy of this phone's first");
    assert_eq!(srv.lock().unwrap().replaces, 0);
    // Replaced again, and this time an edit here never went: asked, nothing taken or sent.
    t.later(6_000);
    replace_servers(&srv, 11);
    let sent = srv.lock().unwrap().sent();
    t.a.send(crate::store::Cmd::LogWeight(TUE, 181.5));
    t.later(6_000);
    let q = t.view().question.expect("asked");
    assert_eq!(q.kind, Asked::Stale);
    assert_eq!(srv.lock().unwrap().sent(), sent);
    assert!(t.phone().body_weights(TUE, TUE).unwrap().iter().any(|b| b.weight_lb == 181.5), "the edit is still here");
}

#[test]
fn the_server_unreachable_leaves_everything_as_it_is_and_the_line_says_so() {
    let (srv, _s) = server(None);
    let phone = Temp::new("down");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    srv.lock().unwrap().down = true;
    let before = rows(&store(&phone.0, None));
    let mut t = T::on(&phone.0, &srv);
    assert!(!t.a.coach_waiting(), "the coach ran once the sync failed");
    t.settings();
    let v = t.view();
    assert_eq!(v.problem.as_deref(), Some(crate::sync::UNREACHABLE));
    assert_eq!(v.last.as_deref(), Some("Not synced yet"));
    let p = t.phone();
    assert!(p.setting(pref::SERVER_GENERATION).unwrap().is_none());
    assert_eq!(rows(&p).keys().filter(|k| k.0 == "session").count(), before.keys().filter(|k| k.0 == "session").count());
    assert!(rows(&srv.lock().unwrap().avex).keys().all(|k| k.0 != "session"));
    // Tried again by itself after 30 s, not before; the server back, it goes.
    let at = t.a.sync.wake_at().unwrap();
    assert!(at - t.a.now_ms() > 20_000, "not before the backoff");
    srv.lock().unwrap().down = false;
    t.later(31_000);
    assert_eq!(rows(&t.phone()).keys().filter(|k| k.0 == "session").count(), rows(&srv.lock().unwrap().avex).keys().filter(|k| k.0 == "session").count());
}

#[test]
fn the_coach_runs_only_after_the_sync_on_coming_to_the_front() {
    let (srv, _s) = server(None);
    let phone = Temp::new("coach");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    let mut t = T::on(&phone.0, &srv);
    t.later(6_000);
    let (open, gate) = channel();
    srv.lock().unwrap().gate = Some(gate);
    t.a.front();
    for _ in 0..20 {
        crate::clock::pin(t.now);
        t.a.frame(t.now);
        t.now += 16_000_000;
        std::thread::sleep(Duration::from_millis(5));
    }
    assert!(t.a.coach_waiting(), "the coach waits while the sync talks to the server");
    assert_eq!(t.a.store.pending(), 0, "Front was not sent");
    open.send(()).unwrap();
    t.run();
    assert!(!t.a.coach_waiting());
}

#[test]
fn a_watch_set_arriving_during_a_sync_lands_once_and_a_rest_is_not_disturbed() {
    let (srv, _s) = server(None);
    let phone = Temp::new("watch");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    let shared = Shared::start(Source::Dir(phone.0.clone()), None);
    let mut t = T::with_link(&phone.0, &srv, shared.attach());
    t.later(6_000);
    // A workout, a set logged on the screen, its rest running.
    let day = t.phone().program().unwrap().unwrap().days[0].day_key.clone();
    t.a.send(crate::store::Cmd::Start(day));
    t.run();
    t.a.script("log").unwrap();
    t.run();
    let rest = t.a.workout().and_then(|w| w.timer);
    assert!(rest.is_some(), "resting");
    let session = t.a.workout().unwrap().session;
    // A sync while resting: the rest is exactly as it was, the workout still open.
    t.a.sync.sync_now(t.a.now_ms());
    t.run();
    assert_eq!(t.a.workout().and_then(|w| w.timer), rest, "the rest is not disturbed");
    assert_eq!(t.phone().active_workout().unwrap().map(|w| w.session.id), Some(session));
    let sets = |a: &Avex| a.active_workout().unwrap().map_or(0, |w| w.exercises.iter().map(|e| e.sets.len()).sum::<usize>());
    let before = sets(&t.phone());
    // A sync, held at the server; meanwhile the wrist logs a set.
    let (open, gate) = channel();
    srv.lock().unwrap().gate = Some(gate);
    t.a.sync.sync_now(t.a.now_ms());
    crate::clock::pin(t.now);
    t.a.frame(t.now);
    t.now += 16_000_000;
    assert!(t.a.sync.busy());
    let cmd = relay_gym::wire::LogSetCommand { v: 1, command_id: "w1".into(), session_id: session, exercise_id: None, weight_text: None, reps: Some(8), confirmed_jump: true };
    let when = t.a.clock.when(t.now);
    let landed = shared.watch(
        crate::watch::In::Message { path: relay_gym::wire::PATH_CMD_LOG_SET.into(), data: relay_gym::wire::Wire::encode(&cmd) },
        when,
        LIMIT,
    );
    assert!(landed, "handled while the sync waits on the server");
    open.send(()).unwrap();
    t.run();
    assert_eq!(sets(&t.phone()), before + 1, "the wrist's set, once");
    assert!(t.a.workout().and_then(|w| w.timer).is_some(), "still resting");
    assert!(t.a.workout().is_some(), "the workout is still open");
    // Sent again with the same id: still once. Then the open workout is not synced per set.
    let n = srv.lock().unwrap().requests.len();
    shared.watch(crate::watch::In::Message { path: relay_gym::wire::PATH_CMD_LOG_SET.into(), data: relay_gym::wire::Wire::encode(&cmd) }, t.a.clock.when(t.now), LIMIT);
    t.later(10_000);
    assert_eq!(sets(&t.phone()), before + 1);
    assert_eq!(srv.lock().unwrap().requests.len(), n, "no sync per set");
}

#[test]
fn a_finished_workout_goes_five_seconds_later() {
    let (srv, _s) = server(None);
    let phone = Temp::new("finish");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    let mut t = T::on(&phone.0, &srv);
    t.later(6_000);
    let day = t.phone().program().unwrap().unwrap().days[0].day_key.clone();
    t.a.send(crate::store::Cmd::Start(day));
    t.run();
    t.a.script("log").unwrap();
    t.run();
    let n = srv.lock().unwrap().requests.len();
    let s = t.a.workout().unwrap().session;
    t.a.send(crate::store::Cmd::Finish(s));
    t.run();
    assert_eq!(srv.lock().unwrap().requests.len(), n, "not at once");
    t.later(5_100);
    assert!(srv.lock().unwrap().requests.len() > n);
    assert_eq!(rows(&t.phone()), rows(&srv.lock().unwrap().avex));
}

#[test]
fn a_whole_copy_waits_for_the_open_workout_to_finish_and_says_so() {
    let (srv, _s) = server(Some(7));
    let phone = Temp::new("wait");
    drop(store(&phone.0, Some(48)));
    let mut t = T::on(&phone.0, &srv);
    let day = t.phone().program().unwrap().unwrap().days[0].day_key.clone();
    t.a.send(crate::store::Cmd::Start(day));
    t.run();
    assert!(t.a.workout().is_some());
    // Paired now (as the Connect flow ends), "Take your server's" while the workout is open.
    pair_file(&phone.0);
    drop(t);
    let mut t = T::on(&phone.0, &srv);
    t.settings();
    t.tap("sync:take");
    t.run();
    assert_eq!(t.view().problem.as_deref(), Some(crate::sync::AFTER_WORKOUT));
    assert!(t.a.workout().is_some(), "the workout is untouched");
    let s = t.a.workout().unwrap().session;
    t.a.send(crate::store::Cmd::Finish(s));
    t.later(5_100);
    let _ = t.view();
}

#[test]
fn an_import_while_connected_replaces_the_server_once_with_a_copy_kept_there() {
    let (srv, _s) = server(None);
    let phone = Temp::new("import");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    let mut t = T::on(&phone.0, &srv);
    t.later(6_000);
    t.settings();
    t.tap("set:old-avex-backup");
    t.tap("Replace everything");
    let work = Temp::new("zip");
    let zip = crate::flows_import::backup_zip(&work.0);
    t.a.picked(Some(zip), None);
    t.run();
    t.later(6_000);
    let s = srv.lock().unwrap();
    assert_eq!(s.replaces, 1, "exactly one replace");
    assert_eq!(s.snapshots(), 1, "the server's copy kept first");
    assert_eq!(rows(&t.phone()), rows(&s.avex));
    drop(s);
    // And the next syncs are merges again.
    t.a.sync.sync_now(t.a.now_ms());
    t.run();
    assert_eq!(srv.lock().unwrap().replaces, 1);
}

#[test]
fn per_device_settings_never_leave_and_synced_ones_do() {
    let (srv, _s) = server(None);
    let phone = Temp::new("settings");
    {
        let mut a = store(&phone.0, Some(48));
        a.set_setting("rest_timer_alert_enabled", "false", noon()).unwrap();
        a.set_setting("rest_compound_seconds", "150", noon()).unwrap();
    }
    pair_file(&phone.0);
    let _t = T::on(&phone.0, &srv);
    let s = srv.lock().unwrap();
    assert_eq!(s.avex.setting("rest_timer_alert_enabled").unwrap(), None);
    assert_eq!(s.avex.setting("rest_compound_seconds").unwrap().as_deref(), Some("150"));
    assert!(s.requests.iter().flat_map(|r| r["changes"].as_array().unwrap()).all(|c| !c["uid"].as_str().unwrap().starts_with("sync.") && c["uid"] != "rest_timer_alert_enabled"));
}

#[test]
fn disconnect_forgets_where_sync_stood_and_leaves_both_copies() {
    let (srv, _s) = server(None);
    let phone = Temp::new("disconnect");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    let mut t = T::on(&phone.0, &srv);
    t.later(6_000);
    let (here, there) = (rows(&t.phone()), rows(&srv.lock().unwrap().avex));
    t.settings();
    t.tap("sync:disconnect");
    t.tap("Disconnect");
    t.run();
    let p = t.phone();
    // The worker forgets after its answer is no longer waited for: give it its turn.
    let forgotten = [pref::SERVER_GENERATION, pref::SERVER_CURSOR, pref::PUSHED, pref::LOCAL_GENERATION];
    for _ in 0..500 {
        if forgotten.iter().all(|k| p.setting(k).unwrap().is_none()) {
            break;
        }
        std::thread::sleep(Duration::from_millis(4));
    }
    for k in forgotten {
        assert_eq!(p.setting(k).unwrap(), None, "{k}");
    }
    assert_eq!(rows(&p), here);
    assert_eq!(rows(&srv.lock().unwrap().avex), there);
    let key = std::fs::read_to_string(phone.0.join(crate::sync::SECRET_FILE)).unwrap();
    assert!(!key.contains("t1"), "the key is gone");
    assert!(!t.view().connected);
    t.settings();
    assert!(t.a.reveal("sync:connect"));
    t.run();
    assert!(t.a.ui.marks.iter().any(|m| m.0 == "sync:connect"));
    assert_eq!(t.a.frame(t.now), Next::OnInput);
}

#[test]
fn connect_by_taps_pairs_then_the_first_sync_runs() {
    let (srv, _s) = server(None);
    let phone = Temp::new("connect");
    drop(store(&phone.0, Some(48)));
    let mut t = T::on(&phone.0, &srv);
    assert_eq!(srv.lock().unwrap().requests.len(), 0, "never asks to connect by itself");
    assert!(t.http.lock().unwrap().is_empty());
    t.a.sync.set_server("https://server.test");
    t.settings();
    assert_eq!(t.a.page, Page::Settings);
    t.tap("sync:connect");
    t.run();
    let asked = t.http.lock().unwrap().clone();
    assert_eq!(asked[0]["kind"], "avex");
    assert!(t.view().connected);
    assert_eq!(t.view().host, "Cloud · server.test");
    assert_eq!(rows(&t.phone()), rows(&srv.lock().unwrap().avex));
    let key = std::fs::read_to_string(phone.0.join(crate::sync::SECRET_FILE)).unwrap();
    assert!(key.contains("\"t1\""));
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        assert_eq!(std::fs::metadata(phone.0.join(crate::sync::SECRET_FILE)).unwrap().permissions().mode() & 0o777, 0o600);
    }
}

#[test]
fn an_edit_outside_a_workout_goes_after_a_quiet_five_seconds() {
    let (srv, _s) = server(None);
    let phone = Temp::new("edit");
    drop(store(&phone.0, Some(48)));
    pair_file(&phone.0);
    let mut t = T::on(&phone.0, &srv);
    t.later(6_000);
    let n = srv.lock().unwrap().requests.len();
    t.a.send(crate::store::Cmd::LogWeight(TUE, 180.0));
    t.later(2_000);
    t.a.send(crate::store::Cmd::LogWeight(TUE, 180.5));
    t.later(4_000);
    assert_eq!(srv.lock().unwrap().requests.len(), n, "still settling");
    t.later(2_000);
    assert!(srv.lock().unwrap().requests.len() > n);
    assert!(srv.lock().unwrap().avex.body_weights(TUE, TUE).unwrap().iter().any(|b| b.weight_lb == 180.5));
}

// The store's side between two phones, through the same fake, without screens.

fn sync_store_once(a: &mut Avex, srv: &Srv, device: &str, now: i64) -> st::Applied {
    let plan = st::plan(a, Choice::None).unwrap();
    let (ex, mark) = st::exchange(&mut Direct(srv.clone()), device, plan).unwrap();
    match ex {
        Exchanged::Answer(answer) => st::apply(a, &answer, &mark, now).unwrap(),
        Exchanged::Ask(q) => panic!("asked {q:?}"),
    }
}

#[test]
fn a_deload_undone_on_the_other_copy_and_settle_after_an_apply() {
    let (srv, _s) = server(None);
    let (d1, d2) = (Temp::new("p1"), Temp::new("p2"));
    let mut p1 = Avex::open(&d1.0.join("avex.db")).unwrap();
    crate::seed::coach_demo(&mut p1, TUE, &TimeZone::UTC, 48, 2).unwrap();
    let mut p2 = store(&d2.0, None);
    let now = noon();
    sync_store_once(&mut p1, &srv, "p1", now);
    sync_store_once(&mut p2, &srv, "p2", now);
    assert_eq!(rows(&p1), rows(&p2), "the second phone took the first's whole");
    // The deload, undone on the second copy, is undone on the first after a sync each way.
    let week = p2.coach_record(None, 4).unwrap();
    let deload = week.iter().flat_map(|w| &w.changes).find(|c| c.kind.contains("deload")).map(|c| c.id).expect("a deload change");
    assert!(p2.undo_coach_change(deload, now + 1_000).unwrap(), "undone on the other copy");
    sync_store_once(&mut p2, &srv, "p2", now + 2_000);
    sync_store_once(&mut p1, &srv, "p1", now + 3_000);
    assert_eq!(rows(&p1), rows(&p2));
    // Two open workouts, one on each phone: after the sync each way, one stays open.
    let day = p1.program().unwrap().unwrap().days[0].day_key.clone();
    p1.start_workout(&day, now + 10_000).unwrap();
    p2.start_workout(&day, now + 20_000).unwrap();
    sync_store_once(&mut p1, &srv, "p1", now + 30_000);
    let applied = sync_store_once(&mut p2, &srv, "p2", now + 40_000);
    assert_eq!(applied.settled.0, 1, "the older open workout was finished by settle");
    sync_store_once(&mut p1, &srv, "p1", now + 50_000);
    sync_store_once(&mut p2, &srv, "p2", now + 60_000);
    sync_store_once(&mut p1, &srv, "p1", now + 70_000);
    let open = |a: &Avex| rows(a).iter().filter(|(k, v)| k.0 == "session" && v["finished_at"].is_null()).count();
    assert_eq!((open(&p1), open(&p2)), (1, 1));
    assert_eq!(rows(&p1), rows(&p2));
}

#[test]
fn record_flags_are_replayed_after_an_applied_set_and_a_stamp_far_ahead_is_left_out() {
    let (srv, _s) = server(None);
    let (d1, d2) = (Temp::new("r1"), Temp::new("r2"));
    let mut p1 = store(&d1.0, Some(48));
    let mut p2 = store(&d2.0, None);
    let now = noon();
    sync_store_once(&mut p1, &srv, "p1", now);
    sync_store_once(&mut p2, &srv, "p2", now);
    // A finished workout's set made far heavier on the first phone: the second replays its lift.
    let (_, set) = rows(&p1).into_iter().find(|(k, v)| k.0 == "logged_set" && v["weight_lb"].as_f64().unwrap_or(0.0) > 0.0).unwrap();
    let id: i64 = p1.recent_sessions(1).unwrap()[0].session.id;
    let detail = p1.session(id).unwrap();
    let s = &detail.exercises[0].logged.sets[0];
    p1.edit_set(s.id, &relay_gym::avex::SetEdit { reps: Some(60), ..Default::default() }, now + 1_000).unwrap();
    let _ = set;
    sync_store_once(&mut p1, &srv, "p1", now + 2_000);
    let applied = sync_store_once(&mut p2, &srv, "p2", now + 3_000);
    assert!(applied.settled.2 > 0, "the lift's record flags replayed: {applied:?}");
    // A change on the server stamped two days past this phone's clock (another device's, on a
    // clock ahead) is not taken here, and counted.
    let later = now + 2 * 86_400_000;
    {
        let mut sv = srv.lock().unwrap();
        sv.now = later;
        let mut c = sv.avex.changes_since(0, None).unwrap().0.into_iter().find(|c| c.table == "dumbbell" && !c.deleted).unwrap();
        c.updated_at = later;
        c.row.insert("pairs".into(), json!(2));
        let g = sv.avex.generation().unwrap();
        sv.avex.sync_page("p9", false, 0, Some(&g), &[c], None, later).unwrap();
    }
    let applied = sync_store_once(&mut p2, &srv, "p2", now + 4_000);
    assert!(applied.ahead > 0, "{applied:?}");
}

#[test]
fn the_photos_page_leaves_out_a_row_whose_file_is_not_on_this_phone() {
    let phone = Temp::new("photos");
    let mut a = store(&phone.0, None);
    std::fs::create_dir_all(phone.0.join(crate::photos::DIR)).unwrap();
    std::fs::write(phone.0.join(crate::photos::DIR).join("here.jpg"), b"jpeg").unwrap();
    a.add_photo("here.jpg", noon(), "FRONT", None, noon()).unwrap();
    // As a sync brings it from another phone: the row, not the file.
    a.add_photo("elsewhere.jpg", noon(), "SIDE", None, noon()).unwrap();
    let when = crate::store::When { today: TUE, now: noon(), boot: 0, tz: TimeZone::UTC };
    let d = crate::store::profile_data(&a, Some(&phone.0), &when).unwrap();
    let names: Vec<&str> = d.rows.photos.iter().map(|p| p.file_name.as_str()).collect();
    assert_eq!(names, ["here.jpg"]);
}
