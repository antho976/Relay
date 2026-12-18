//! A chat's agent over its turns and its life (docs/V5.md, `crate::chat`): a stop that names its
//! turn, an agent that gives its place to the next, what it is written through, what a request
//! that fails leaves of it, and what the chat's watcher and file keep. The agent is a stand-in
//! that replays what Claude Code really wrote (`relay-chat`'s recording), as `tests/chat.rs`'s.

mod common;

use common::{call, committed_repo, engine_with_project, ok, ok_as, wait_until, wait_until_within};
use relay_bus::Actor;
use relay_core::engine::Engine;
use relay_core::{Instance, Store};
use serde_json::{json, Value};
use std::path::PathBuf;
use std::sync::Arc;
use std::time::Duration;

const RECORDING: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/../relay-chat/tests/stream-2.1.348.jsonl");

/// Claude Code as far as a chat can tell. Told `job`, it replays the recording, stopping at the
/// write it asked about until it is answered; `stall`, the recording's first lines and then
/// nothing until it is interrupted. `linger` makes it take a while to leave when told to;
/// `hold`, stop reading what it is sent. Anything else gets two words.
const AGENT: &str = r#"#!/usr/bin/env python3
import json, os, signal, sys, time
here = os.path.dirname(os.path.abspath(__file__))
lines = open("RECORDING").read().splitlines()
def keep(name, what):
    with open(os.path.join(here, name), "a") as f:
        f.write(json.dumps(what) + "\n")
def say(line):
    sys.stdout.write(line + "\n")
    sys.stdout.flush()
def done(ok):
    say(json.dumps({"type": "result", "subtype": "success" if ok else "error_during_execution", "is_error": not ok, "duration_ms": 5, "num_turns": 1}))
def words():
    say(json.dumps({"type": "assistant", "message": {"role": "assistant", "content": [{"type": "text", "text": "Two words."}]}, "parent_tool_use_id": None}))
    done(True)
keep("pids.log", os.getpid())
while True:
    raw = sys.stdin.readline()
    if not raw:
        break
    heard = json.loads(raw)
    keep("heard.log", {"pid": os.getpid(), "line": heard})
    if heard.get("type") != "user":
        continue
    text = heard["message"]["content"]
    if "job" in text:
        for line in lines:
            say(line)
            if json.loads(line).get("type") == "control_request":
                keep("heard.log", {"pid": os.getpid(), "line": json.loads(sys.stdin.readline())})
    elif "stall" in text:
        for line in lines[:24]:
            say(line)
        raw = sys.stdin.readline()
        if not raw:
            sys.exit(0)
        keep("heard.log", {"pid": os.getpid(), "line": json.loads(raw)})
        done(False)
    elif "linger" in text:
        def leave(*_):
            time.sleep(1.5)
            sys.exit(0)
        signal.signal(signal.SIGTERM, leave)
        words()
    elif "hold" in text:
        words()
        time.sleep(3600)
    else:
        words()
"#;

struct Fixture {
    root: PathBuf,
    _tmp: tempfile::TempDir,
    engine: Arc<Engine>,
    name: String,
    id: i64,
}

fn fixture() -> Fixture {
    let tmp = tempfile::tempdir().unwrap();
    let root = std::fs::canonicalize(tmp.path()).unwrap();
    let (ws, agent) = (root.join("ws"), root.join("agent"));
    let repo = ws.join("app");
    committed_repo(&repo, &[("README.md", "hi\n")]);
    std::fs::create_dir_all(&agent).unwrap();
    let script = agent.join("claude");
    std::fs::write(&script, AGENT.replace("RECORDING", RECORDING)).unwrap();
    use std::os::unix::fs::PermissionsExt;
    std::fs::set_permissions(&script, std::fs::Permissions::from_mode(0o755)).unwrap();
    let engine = engine_with_project(&root, &ws, &repo);
    ok(&engine, "settings.set", json!({"path": "providers.claude.path", "value": script}));
    let (name, id) = new_chat(&engine);
    Fixture { root, _tmp: tmp, engine, name, id }
}

fn new_chat(engine: &Engine) -> (String, i64) {
    let session = ok(engine, "session.create", json!({"project_id": 1, "provider": "claude"}));
    (session["name"].as_str().unwrap().to_string(), session["id"].as_i64().unwrap())
}

impl Fixture {
    fn write(&self, name: &str, text: &str) -> Value {
        ok(&self.engine, "chat.write", json!({"session": name, "text": text}))
    }
    fn chat(&self, name: &str) -> Value {
        ok(&self.engine, "chat.list", json!({}))["chats"].as_array().unwrap().iter().find(|c| c["session"] == name).cloned().expect("listed as a chat")
    }
    fn state(&self, name: &str) -> String {
        self.chat(name)["state"].as_str().unwrap().to_string()
    }
    fn wait_state(&self, name: &str, state: &str) {
        wait_until_within(&format!("{name} to be {state}"), Duration::from_secs(20), || self.state(name) == state);
    }
    fn session(&self, name: &str) -> Value {
        ok(&self.engine, "session.get", json!({"session": name}))
    }
    /// What the stand-ins kept in `file`, a value a line.
    fn kept(&self, file: &str) -> Vec<Value> {
        std::fs::read_to_string(self.root.join("agent").join(file)).unwrap_or_default().lines().map(|l| serde_json::from_str(l).unwrap()).collect()
    }
    /// The words each stand-in was sent, with the process that read them.
    fn heard(&self) -> Vec<(i64, String)> {
        self.kept("heard.log").iter().filter_map(|kept| Some((kept["pid"].as_i64()?, kept["line"]["message"]["content"].as_str()?.to_string()))).collect()
    }
    fn kinds(&self, name: &str) -> Vec<String> {
        ok(&self.engine, "chat.get", json!({"session": name}))["events"].as_array().unwrap().iter().map(|e| e["event"]["t"].as_str().unwrap().to_string()).collect()
    }
    /// How many events `chats.db` holds of a chat, read as another process would.
    fn stored(&self, id: i64) -> i64 {
        let db = rusqlite::Connection::open(self.root.join("store/chats.db")).unwrap();
        db.query_row("SELECT COUNT(*) FROM event WHERE session_id = ?1", [id], |r| r.get(0)).unwrap()
    }
}

fn alive(pid: i64) -> bool {
    std::fs::read_to_string(format!("/proc/{pid}/stat")).is_ok_and(|stat| !stat.contains(") Z "))
}

/// A stop is watched for the turn it stopped. The turn ends by itself, the person writes again at
/// once, and the stop's watchdog, made for the first turn, leaves the second alone.
#[test]
fn a_stop_is_watched_for_its_own_turn_and_the_next_one_runs_on() {
    let f = fixture();
    f.write(&f.name, "stall here");
    f.wait_state(&f.name, "working");
    assert_eq!(ok(&f.engine, "chat.stop", json!({"session": f.name}))["stopped"], true);
    f.wait_state(&f.name, "idle");
    let pid = f.session(&f.name)["pid"].clone();
    f.write(&f.name, "stall again");
    f.wait_state(&f.name, "working");
    std::thread::sleep(Duration::from_millis(6500));
    assert_eq!((f.state(&f.name).as_str(), &f.session(&f.name)["pid"], f.session(&f.name)["state"].as_str()), ("working", &pid, Some("running")),
        "the second turn runs on: the first one's stop killed nothing");
    ok(&f.engine, "chat.stop", json!({"session": f.name}));
    f.wait_state(&f.name, "idle");
    let page = ok(&f.engine, "chat.get", json!({"session": f.name}));
    let stops = page["events"].as_array().unwrap().iter().filter(|e| e["event"]["t"] == "note" && e["event"]["kind"] == "stopped").count();
    assert_eq!(stops, 2, "each turn's stop said once: {page}");
}

/// The person parks a chat and writes again while its agent is still leaving: the new agent's
/// ask stays the person's to answer, and the old one's end is not said after the new one's words.
#[test]
fn an_agent_that_leaves_late_leaves_its_successor_alone() {
    let f = fixture();
    f.write(&f.name, "linger");
    f.wait_state(&f.name, "idle");
    let old = f.session(&f.name)["pid"].as_i64().unwrap();
    ok(&f.engine, "session.park", json!({"session": f.name}));
    f.write(&f.name, "Do the job");
    wait_until("the new agent's ask", || f.chat(&f.name)["asks"] == 1);
    wait_until_within("the old agent gone", Duration::from_secs(10), || !alive(old));
    std::thread::sleep(Duration::from_millis(300));
    assert_eq!(f.chat(&f.name)["asks"], 1, "the old agent's exit answered nothing of the new one's");
    let kinds = f.kinds(&f.name);
    let job = kinds.iter().rposition(|kind| kind == "user").unwrap();
    assert!(!kinds[job..].contains(&"ended".to_string()), "no end said after the new agent's words: {kinds:?}");
    assert_eq!(f.state(&f.name), "working");
}

/// A `chat.write` whose request fails after it started an agent leaves none running: the
/// session's row, rolled back, would never know it, and nothing would ever close it.
#[test]
fn a_write_that_fails_leaves_no_agent_running() {
    let f = fixture();
    f.engine.store.lock().execute_batch(&format!(
        "CREATE TEMP TRIGGER refuse_start BEFORE UPDATE OF state ON sessions WHEN NEW.id = {} AND NEW.state = 'running'
         BEGIN SELECT RAISE(ABORT, 'refused for the test'); END;", f.id)).unwrap();
    assert!(call(&f.engine, "chat.write", json!({"session": f.name, "text": "hello"})).error.is_some());
    assert!(!f.engine.session_pids().values().any(|name| *name == f.name), "no agent of the session is known to the engine");
    assert_eq!(f.state(&f.name), "new", "nothing runs for the chat, and nothing was said in it");
    // The one it started is gone, if it lived long enough to say who it was.
    std::thread::sleep(Duration::from_millis(500));
    for pid in f.kept("pids.log").iter().filter_map(Value::as_i64) {
        wait_until("the agent it started to be gone", || !alive(pid));
    }
    f.engine.store.lock().execute_batch("DROP TRIGGER refuse_start").unwrap();
    f.write(&f.name, "hello");
    f.wait_state(&f.name, "idle");
    assert_eq!(f.kinds(&f.name), ["user", "text", "done"]);
}

/// A closed chat is forgotten in `chats.db`, as a closed session's screen is in the store; a
/// parked one keeps all it said. One closed while no engine forgot it goes at the next start.
#[test]
fn a_closed_chat_is_forgotten_and_a_parked_one_kept() {
    let f = fixture();
    f.write(&f.name, "hello");
    f.wait_state(&f.name, "idle");
    ok(&f.engine, "session.park", json!({"session": f.name}));
    wait_until("the park said", || f.kinds(&f.name).last().map(String::as_str) == Some("ended"));
    let kept = f.stored(f.id);
    assert!(kept >= 4, "{kept}");
    let (other, other_id) = new_chat(&f.engine);
    f.write(&other, "hello");
    f.wait_state(&other, "idle");
    ok(&f.engine, "session.close", json!({"session": other}));
    wait_until("the closed chat forgotten", || f.stored(other_id) == 0);
    assert_eq!(f.stored(f.id), kept, "the parked chat keeps what it said");

    // A chat whose session closed while no engine forgot it.
    let Fixture { engine, root, _tmp, name, id } = f;
    engine.shutdown();
    drop(engine);
    {
        let db = rusqlite::Connection::open(root.join("store/chats.db")).unwrap();
        db.execute("INSERT INTO chat (session_id, created_at, updated_at, last_seq) VALUES (?1, 'x', 'x', 1)", [other_id]).unwrap();
        db.execute("INSERT INTO event (session_id, seq, at, body) VALUES (?1, 1, 'x', '{}')", [other_id]).unwrap();
    }
    let engine = Engine::new(Instance::Test, Store::open(&root.join("store/store.db"), false).unwrap());
    let f = Fixture { engine, root, _tmp, name, id };
    ok(&f.engine, "chat.list", json!({}));
    wait_until("the chat closed before the start forgotten", || f.stored(other_id) == 0);
    assert_eq!(f.stored(f.id), kept);
}

/// A chat carried on from a terminal that exited lets the dead terminal go: the engine would
/// otherwise take it for the session's own.
#[test]
fn a_chat_carried_on_from_an_exited_terminal_lets_the_terminal_go() {
    let f = fixture();
    ok(&f.engine, "session.spawn", json!({"session": f.name}));
    let pty = f.engine.pty(f.id).expect("a terminal");
    unsafe {
        libc::kill(pty.pid() as libc::pid_t, libc::SIGKILL);
    }
    wait_until("the terminal to exit", || pty.exited() && f.session(&f.name)["state"] == "exited");
    f.write(&f.name, "hello");
    f.wait_state(&f.name, "idle");
    assert!(f.engine.pty(f.id).is_none(), "the dead terminal is no longer the session's");
}

/// The chats' watcher that falls behind the bus reads back what it missed: mail for a chat is
/// handed, however many events passed while it was held up.
#[test]
fn mail_the_watcher_fell_behind_on_is_handed_all_the_same() {
    let f = fixture();
    f.write(&f.name, "hello");
    f.wait_state(&f.name, "idle");
    let now = || jiff::Timestamp::now().to_string();
    {
        // The watcher waits on the store to mark the first message read, while the bus runs on
        // far past what it keeps for it.
        let conn = f.engine.store.lock();
        for text in ["first of two", "second of two"] {
            conn.execute("INSERT INTO messages(project_id, from_session, to_spec, text, priority, sent_at) VALUES (1, 'user', ?1, ?2, 0, ?3)", rusqlite::params![f.name, text, now()]).unwrap();
            let id = conn.last_insert_rowid();
            conn.execute("INSERT INTO message_recipients(message_id, session_id, session) VALUES (?1, ?2, ?3)", rusqlite::params![id, f.id, f.name]).unwrap();
            f.engine.emit_system("mailbox.new", json!({"id": id, "project_id": 1, "from": "user", "to": f.name, "text": text}));
            std::thread::sleep(Duration::from_millis(50));
        }
        for n in 0..6000 {
            f.engine.emit_system("test.noise", json!({"n": n}));
        }
    }
    wait_until("both messages handed", || {
        let heard = f.heard();
        ["first of two", "second of two"].iter().all(|text| heard.iter().any(|(_, said)| said == &format!("The person sent you this: {text}")))
    });
    let unread = ok(&f.engine, "mailbox.list", json!({"project_id": 1, "session": f.name, "unread_only": true}));
    assert_eq!(unread["messages"].as_array().unwrap().len(), 0);
}

/// Each agent is written to by a writer of its own: one that stops reading holds up neither the
/// person's request nor another chat's mail.
#[test]
fn an_agent_that_stops_reading_holds_up_nobody_else() {
    let f = fixture();
    let (other, _) = new_chat(&f.engine);
    f.write(&f.name, "hold");
    f.wait_state(&f.name, "idle");
    f.write(&other, "hello");
    f.wait_state(&other, "idle");
    // More than its pipe holds, to an agent that reads nothing: the request answers all the same.
    let (engine, name) = (f.engine.clone(), f.name.clone());
    let (done, answered) = std::sync::mpsc::channel();
    std::thread::spawn(move || {
        let _ = done.send(call(&engine, "chat.write", json!({"session": name, "text": "x".repeat(300_000)})).error.is_none());
    });
    assert_eq!(answered.recv_timeout(Duration::from_secs(10)), Ok(true), "the write answered with its words queued");
    let peer = new_chat(&f.engine).0;
    for to in [&f.name, &other] {
        ok_as(&f.engine, Actor::agent(&peer), "mailbox.send", json!({"project_id": 1, "to": to, "text": format!("for {to}")}));
    }
    wait_until("the other chat's mail", || f.heard().iter().any(|(_, said)| *said == format!("{peer} wrote: for {other}")));
    ok(&f.engine, "session.close", json!({"session": f.name}));
}

/// A guardrail card answered while no chat was open, after a restart: the chats' watcher, which
/// starts with their file, closes it then.
#[test]
fn a_card_answered_before_the_chats_were_opened_closes_when_they_are() {
    let f = fixture();
    f.write(&f.name, "hello");
    f.wait_state(&f.name, "idle");
    let asked = ok_as(&f.engine, Actor::agent(&f.name), "guardrail.request", json!({"kind": "command", "value": "git push --force origin main", "reason": "rebased"}));
    let request = asked["request"]["id"].as_i64().unwrap();
    wait_until("the card", || f.chat(&f.name)["asks"] == 1);
    let Fixture { engine, root, _tmp, name, id } = f;
    engine.shutdown();
    drop(engine);
    let engine = Engine::new(Instance::Test, Store::open(&root.join("store/store.db"), false).unwrap());
    // Answered before anything reads a chat: nothing listens for the answer yet.
    ok(&engine, "guardrail.reject", json!({"hold_id": request, "reason": "not on main"}));
    let f = Fixture { engine, root, _tmp, name, id };
    wait_until("the card closed", || f.chat(&f.name)["asks"] == 0);
    let page = ok(&f.engine, "chat.get", json!({"session": f.name}));
    let last = page["events"].as_array().unwrap().iter().rev().find(|e| e["event"]["t"] == "answered").expect("answered in the chat");
    assert_eq!((&last["event"]["id"], &last["event"]["allow"], &last["event"]["reason"]), (&json!(format!("guardrail-{request}")), &json!(false), &json!("not on main")));
}
