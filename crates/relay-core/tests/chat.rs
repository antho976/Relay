//! `chat.*`: an agent session run as a stream (docs/V5.md, step 1). The agent here is a stand-in
//! that replays what Claude Code 2.1.348 really wrote (`relay-chat`'s recording), waits where
//! Claude waited for an answer, and keeps what it was started with and what it was sent.

mod common;

use common::{call, call_as, code, committed_repo, engine_with_project, ok, wait_until, wait_until_within};
use relay_bus::Actor;
use relay_chat::{CallState, Event, ItemKind, Screen};
use relay_core::engine::Engine;
use relay_core::{Instance, Store};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::time::Duration;
use tokio::sync::broadcast::Receiver;

const RECORDING: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/../relay-chat/tests/stream-2.1.348.jsonl");

/// Claude Code as far as a chat can tell. Told `job`, it replays the recording, stopping at the
/// write it asked about until it is answered. Told `stall`, it writes the recording's first lines
/// and then nothing, until it is interrupted; told `deaf` too, not even then. Anything else gets
/// two words.
const AGENT: &str = r#"#!/usr/bin/env python3
import json, os, sys, time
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
keep("args.log", sys.argv[1:])
# Its log was deleted, as Claude does after a while.
if "--resume" in sys.argv and os.path.exists(os.path.join(here, "forgot")):
    sys.stderr.write("No conversation found with session ID: " + sys.argv[sys.argv.index("--resume") + 1] + "\n")
    sys.exit(1)
# What a model's tool call would do: asked of Relay's socket as its MCP server asks, from this process.
if os.path.exists(os.path.join(here, "calls.json")):
    import socket, uuid
    door = socket.socket(socket.AF_UNIX)
    door.connect(open(os.path.join(here, "sock")).read())
    wire = door.makefile("rw")
    for op, payload in json.load(open(os.path.join(here, "calls.json"))):
        wire.write(json.dumps({"v": 1, "id": str(uuid.uuid4()), "actor": "user", "op": op, "payload": payload}) + "\n")
        wire.flush()
        keep("answers.log", json.loads(wire.readline()))
    os.remove(os.path.join(here, "calls.json"))
keep("env.log", {name: os.environ.get(name) for name in ("TMPDIR", "RELAY_MCP_STYLE", "RELAY_HOLD_WAIT", "RELAY_MCP_OPS", "RELAY_SESSION", "ANTHROPIC_BASE_URL", "ANTHROPIC_MODEL", "RELAY_SANDBOXED")})
while True:
    raw = sys.stdin.readline()
    if not raw:
        break
    heard = json.loads(raw)
    keep("heard.log", heard)
    if heard.get("type") != "user":
        continue
    # What to do is in the person's words, not in what Relay hands over with them.
    text = heard["message"]["content"].split("\n\n[Relay:")[0]
    if "job" in text:
        for line in lines:
            say(line)
            if json.loads(line).get("type") == "control_request":
                keep("heard.log", json.loads(sys.stdin.readline()))
    elif "stall" in text:
        for line in lines[:24]:
            say(line)
        while True:
            raw = sys.stdin.readline()
            if not raw:
                sys.exit(0)
            keep("heard.log", json.loads(raw))
            if "deaf" not in text:
                break
        done(False)
    elif "build.sh" in text:
        say(json.dumps({"type": "assistant", "message": {"role": "assistant", "content": [{"type": "tool_use", "id": "b1", "name": "Bash", "input": {"command": "cd /w && bash Tools/build.sh | tail -5"}}]}, "parent_tool_use_id": None}))
        say(json.dumps({"type": "user", "message": {"role": "user", "content": [{"type": "tool_result", "tool_use_id": "b1", "content": "ok", "is_error": False}]}, "parent_tool_use_id": None}))
        done(True)
    elif "compact" in text:
        say(json.dumps({"type": "system", "subtype": "compact_boundary", "compact_metadata": {"trigger": "auto", "pre_tokens": 160000}}))
        done(True)
    elif "groceries" in text:
        say(json.dumps({"type": "assistant", "message": {"role": "assistant", "content": [{"type": "text", "text": "- Vet: $412.35\n- Food: $60.86\n- Toys: $54.66\n\n**Total: $527.80**"}]}, "parent_tool_use_id": None}))
        done(True)
    else:
        say(json.dumps({"type": "assistant", "message": {"role": "assistant", "content": [{"type": "text", "text": "Two words."}]}, "parent_tool_use_id": None}))
        done(True)
"#;

/// llama-server as far as Relay can tell: it answers `/health`, late when a file named `slow`
/// lies beside it.
const MODEL_SERVER: &str = r#"#!/usr/bin/env python3
import os, sys, time, http.server
port = int(sys.argv[sys.argv.index("--port") + 1])
if os.path.exists(os.path.join(os.path.dirname(os.path.abspath(__file__)), "slow")):
    time.sleep(1.5)
class Health(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def do_GET(self):
        self.send_response(200); self.send_header("Content-Length", "2"); self.end_headers(); self.wfile.write(b"{}")
    def log_message(self, *a): pass
http.server.HTTPServer(("127.0.0.1", port), Health).serve_forever()
"#;

struct Fixture {
    root: PathBuf,
    _tmp: tempfile::TempDir,
    engine: Arc<Engine>,
    /// The chat's session.
    name: String,
    id: i64,
    events: Receiver<std::sync::Arc<relay_core::engine::Sent>>,
    /// Every `chat.event` of the session so far, as a window that listens would have them.
    seen: Vec<(i64, String, Event)>,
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
    let session = ok(&engine, "session.create", json!({"project_id": 1, "provider": "claude"}));
    let events = engine.subscribe();
    Fixture { root, _tmp: tmp, name: session["name"].as_str().unwrap().into(), id: session["id"].as_i64().unwrap(), engine, events, seen: Vec::new() }
}

impl Fixture {
    fn write(&self, text: &str) -> Value {
        ok(&self.engine, "chat.write", json!({"session": self.name, "text": text}))
    }
    fn get(&self) -> Value {
        ok(&self.engine, "chat.get", json!({"session": self.name}))
    }
    fn state(&self) -> String {
        let chats = ok(&self.engine, "chat.list", json!({}));
        chats["chats"].as_array().unwrap().iter().find(|c| c["session"] == self.name.as_str()).expect("the session is listed as a chat")["state"].as_str().unwrap().into()
    }
    fn session(&self) -> Value {
        ok(&self.engine, "session.get", json!({"session": self.name}))
    }
    /// What the stand-in kept in `file`, a value a line.
    fn kept(&self, file: &str) -> Vec<Value> {
        std::fs::read_to_string(self.root.join("agent").join(file)).unwrap_or_default().lines().map(|l| serde_json::from_str(l).unwrap()).collect()
    }
    /// Take in the chat's events sent so far.
    fn listen(&mut self) {
        while let Ok(event) = self.events.try_recv() {
            if event.ev == "chat.event" && event.payload["session_id"] == self.id {
                let p = &event.payload;
                assert_eq!(p["session"], self.name.as_str());
                self.seen.push((p["seq"].as_i64().unwrap(), p["at"].as_str().unwrap().into(), serde_json::from_value(p["event"].clone()).expect("an event a window can read")));
            }
        }
    }
    fn wait_for(&mut self, what: &str, mut found: impl FnMut(&Event) -> bool) {
        wait_until(what, || {
            self.listen();
            self.seen.iter().any(|(_, _, event)| found(event))
        });
    }
    fn wait_state(&self, state: &str) {
        wait_until(&format!("the chat to be {state}"), || self.state() == state);
    }
    /// A window that opens now shows what one that listened from the start does. The chat reads idle a
    /// moment before the last of a turn's events is stored and reaches a listener.
    fn agrees(&mut self) {
        wait_until("what was listened to and what is read to agree", || read(&self.get()) == self.shown());
    }
    /// The chat as a window that listened from the start shows it.
    fn shown(&mut self) -> Screen {
        self.listen();
        Screen::of(self.seen.iter().map(|(seq, at, event)| (*seq, at.as_str(), event)))
    }
}

/// The chat as a window that opens now reads it.
fn read(page: &Value) -> Screen {
    let events: Vec<(i64, String, Event)> = page["events"].as_array().unwrap().iter()
        .map(|e| (e["seq"].as_i64().unwrap(), e["at"].as_str().unwrap().to_string(), serde_json::from_value(e["event"].clone()).unwrap())).collect();
    Screen::of(events.iter().map(|(seq, at, event)| (*seq, at.as_str(), event)))
}

fn kinds(page: &Value) -> Vec<&str> {
    page["events"].as_array().unwrap().iter().map(|e| e["event"]["t"].as_str().unwrap()).collect()
}

#[test]
fn a_job_runs_as_a_chat_and_reads_back_as_it_was_shown() {
    let mut f = fixture();
    assert_eq!(f.state(), "new");
    assert_eq!(code(call(&f.engine, "chat.write", json!({"session": f.name, "text": "  "}))), "chat.text");
    // The person's alone: an agent neither reads another's chat nor writes into one.
    assert_eq!(code(call_as(&f.engine, Actor::agent(&f.name), "chat.get", json!({"session": f.name}))), "actor.allowlist");

    let written = f.write("Do the job\nand say when it is done");
    assert_eq!((written["seq"].as_i64(), written["chat"]["state"].as_str(), written["chat"]["title"].as_str()), (Some(1), Some("working"), Some("Do the job")));
    let session = f.session();
    assert_eq!(session["state"], "running", "the session runs, as one in a terminal would");
    let pid = session["pid"].as_i64().unwrap();

    // Claude asks before it writes the file: the turn waits on the person, in the chat.
    f.wait_for("Claude's ask", |event| matches!(event, Event::Ask { .. }));
    let page = f.get();
    assert_eq!(page["chat"]["asks"], 1);
    let waiting = read(&page);
    let ask = waiting.asks().next().expect("an ask waiting");
    let ItemKind::Ask { id: ask, tool, .. } = &ask.kind else { unreachable!() };
    assert_eq!(tool.as_deref(), Some("Write"));
    assert!(waiting.doing().is_some_and(|doing| doing.asking), "{:?}", waiting.doing());
    assert_eq!(code(call(&f.engine, "chat.answer", json!({"session": f.name, "ask": "nope", "allow": true}))), "chat.ask_unknown");
    ok(&f.engine, "chat.answer", json!({"session": f.name, "ask": ask, "allow": true}));
    assert_eq!(code(call(&f.engine, "chat.answer", json!({"session": f.name, "ask": ask, "allow": true}))), "chat.ask_unknown", "answered once");

    f.wait_state("idle");
    f.agrees();
    let shown = f.shown();
    let page = f.get();
    assert_eq!(read(&page), shown, "a window that opens now shows what one that listened did");
    assert!(!shown.working && shown.asks().next().is_none());
    assert!(shown.items.iter().all(|item| !matches!(&item.kind, ItemKind::Call { state: CallState::Writing | CallState::Running | CallState::Asking | CallState::Cut, .. })), "every call ended");
    assert!(!kinds(&page).iter().any(|kind| matches!(*kind, "open" | "delta" | "thinking")), "a finished block took its pieces' place: {:?}", kinds(&page));
    assert_eq!((page["earlier"].as_bool(), page["chat"]["asks"].as_u64()), (Some(false), Some(0)));
    assert!(page["chat"]["preview"].as_str().is_some_and(|preview| !preview.is_empty()));

    // What Claude was started with, and what it was sent.
    let args = &f.kept("args.log")[0];
    let args: Vec<&str> = args.as_array().unwrap().iter().map(|a| a.as_str().unwrap()).collect();
    assert_eq!(args[..3], ["-p", "--input-format", "stream-json"], "{args:?}");
    assert!(args.windows(2).any(|pair| pair == ["--permission-prompt-tool", "stdio"]) && args.windows(2).any(|pair| pair == ["--name", f.name.as_str()]), "{args:?}");
    assert!(args.contains(&"--mcp-config") && args.contains(&"--settings"), "the session's own launch: {args:?}");
    let heard = f.kept("heard.log");
    assert_eq!(heard[0]["message"]["content"], "Do the job\nand say when it is done");
    let answer = &heard[1]["response"];
    assert_eq!((answer["request_id"].as_str(), answer["response"]["behavior"].as_str()), (Some(ask.as_str()), Some("allow")));
    assert_eq!(answer["response"]["updatedInput"]["file_path"], "/work/note.txt", "allowed as Claude asked it");
    // Claude's own name for the conversation is the session's: what a later start resumes.
    assert_eq!(f.session()["provider_ref"], "00000000-0000-4000-8000-000000000001");

    // What it took, counted from its events: one turn that said its tokens, its calls.
    let took = ok(&f.engine, "chat.tally", json!({"session": f.name}));
    assert_eq!((took["tally"]["turns"].as_u64(), took["tally"]["measured"].as_u64(), took["chat"]["state"].as_str()), (Some(1), Some(1), Some("idle")), "{took}");
    assert!(took["tally"]["calls"].as_u64() >= Some(1) && took["tally"]["tokens_out"].as_u64() > Some(0), "{took}");

    // The next message goes to the same agent, and a later page starts where the last ended.
    let last = page["chat"]["last_seq"].as_i64().unwrap();
    f.write("And again");
    f.wait_for("its answer", |event| matches!(event, Event::Text { text, .. } if text == "Two words."));
    f.wait_state("idle");
    assert_eq!(f.session()["pid"], pid);
    // Asked again, the count goes on from where it stood.
    let again = ok(&f.engine, "chat.tally", json!({"session": f.name}));
    assert_eq!((again["tally"]["turns"].as_u64(), again["tally"]["measured"].as_u64(), &again["tally"]["calls"]), (Some(2), Some(2), &took["tally"]["calls"]), "{again}");
    let more = ok(&f.engine, "chat.get", json!({"session": f.name, "after": last}));
    assert_eq!(kinds(&more), ["user", "text", "done"]);

    // Parked, its agent is closed and the chat says so; the next message resumes the conversation.
    ok(&f.engine, "session.park", json!({"session": f.name}));
    f.wait_for("the close said", |event| matches!(event, Event::Ended { why, .. } if why == "closed"));
    assert_eq!((f.state().as_str(), f.session()["state"].as_str()), ("asleep", Some("parked")));
    f.write("One more");
    f.wait_state("idle");
    let args = f.kept("args.log");
    assert_eq!(args.len(), 2);
    assert!(args[1].as_array().unwrap().windows(2).any(|pair| pair[0] == "--resume" && pair[1] == "00000000-0000-4000-8000-000000000001"), "{}", args[1]);
    assert_ne!(f.session()["pid"], pid);
    f.agrees();
    // Closed, the agent is gone before its checkout is.
    let (pid, worktree) = (f.session()["pid"].as_i64().unwrap(), f.session()["worktree"].as_str().unwrap().to_string());
    ok(&f.engine, "session.close", json!({"session": f.name, "discard_changes": true}));
    assert!(!Path::new(&worktree).exists() && !std::fs::read_to_string(format!("/proc/{pid}/stat")).is_ok_and(|stat| !stat.contains(") Z ")), "the agent outlived its checkout");
    assert_eq!(code(call(&f.engine, "chat.get", json!({"session": f.name}))), "session.not_found");
}

/// What a chat's commands took is kept by name, so that one far past it is told (`pace`).
#[test]
fn a_chats_command_leaves_how_long_it_took() {
    let f = fixture();
    f.write("Run Tools/build.sh");
    f.wait_state("idle");
    let chats = rusqlite::Connection::open(f.root.join("store/chats.db")).unwrap();
    let kept: (i64, String, String) = chats.query_row("SELECT project_id, command, lengths FROM pace", [], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?))).unwrap();
    assert_eq!(kept, (1, "build.sh".into(), "[0]".into()));
}

/// What the person undoes of a chat's work, its agent hears with their next words, once.
#[test]
fn undone_work_is_told_with_the_next_words() {
    let f = fixture();
    let agent = || Actor::agent(&f.name);
    f.write("Hello");
    f.wait_state("idle");
    let at = PathBuf::from(f.session()["worktree"].as_str().unwrap());
    // The hooks of a turn that writes a file.
    call_as(&f.engine, agent(), "session.report", json!({"session": f.name, "kind": "prompt", "data": {"prompt": "Greet"}})).into_result().unwrap();
    call_as(&f.engine, agent(), "guardrail.gate", json!({"session": f.name, "kind": "write", "path": at.join("README.md"), "new_text": "hello\n"})).into_result().unwrap();
    std::fs::write(at.join("README.md"), "hello\n").unwrap();
    call_as(&f.engine, agent(), "session.report", json!({"session": f.name, "kind": "stop"})).into_result().unwrap();
    let point = ok(&f.engine, "undo.points", json!({"session": f.name}))["points"][0]["point"].clone();
    ok(&f.engine, "undo.back", json!({"session": f.name, "point": point}));
    assert_eq!(std::fs::read_to_string(at.join("README.md")).unwrap(), "hi\n");
    assert!(f.get()["events"].to_string().contains("1 file is as before \u{201c}Greet\u{201d}."), "{}", f.get()["events"]);
    f.write("And now?");
    f.write("Go on");
    // The first answer reads as the end of both: the chat is idle a moment before the second is read.
    wait_until("both to be heard", || f.kept("heard.log").len() == 3);
    f.wait_state("idle");
    let heard: Vec<String> = f.kept("heard.log").iter().filter_map(|line| line["message"]["content"].as_str().map(str::to_string)).collect();
    assert!(heard[1].starts_with("And now?") && heard[1].contains("[Relay: the person undid your changes to README.md. Read them again"), "{heard:?}");
    assert!(!heard[2].contains("undid"), "{heard:?}");
}

#[test]
fn a_turn_is_stopped_and_an_agent_that_will_not_stop_is_ended() {
    let mut f = fixture();
    assert_eq!(ok(&f.engine, "chat.stop", json!({"session": f.name}))["stopped"], false);
    f.write("stall here");
    f.wait_for("the reply under way", |event| event.partial());
    assert_eq!(f.state(), "working");
    assert_eq!(ok(&f.engine, "chat.stop", json!({"session": f.name}))["stopped"], true);
    f.wait_state("idle");
    assert_eq!(f.kept("heard.log")[1]["request"]["subtype"], "interrupt");
    // The chat reads idle a moment before the last of the turn's events is read or reaches a listener.
    wait_until("the turn ended, cut, both as listened to and as read", || {
        let stopped = f.shown();
        read(&f.get()) == stopped && stopped.items.iter().any(|item| matches!(item.kind, ItemKind::Done { ok: false, .. }))
    });
    assert_eq!(ok(&f.engine, "chat.stop", json!({"session": f.name}))["stopped"], false, "nothing left to stop");

    // One that never answers the stop is killed, and its session reads exited, to be resumed.
    f.write("stall, deaf");
    wait_until("the second turn", || f.state() == "working");
    ok(&f.engine, "chat.stop", json!({"session": f.name}));
    wait_until_within("the agent ended", Duration::from_secs(20), || f.session()["state"] == "exited");
    f.wait_for("the end said", |event| matches!(event, Event::Ended { why, .. } if why == "exited"));
    assert_eq!(f.state(), "asleep");
    f.agrees();
    f.write("still there?");
    f.wait_for("an answer from a new agent", |event| matches!(event, Event::Text { text, .. } if text == "Two words."));
}

#[test]
fn a_chat_that_started_goes_on_with_another_model_from_its_next_message() {
    let mut f = fixture();
    // Changed during a turn: the turn ends on the model it began with, and its agent then leaves.
    f.write("stall here");
    f.wait_for("the reply under way", |event| event.partial());
    let pid = f.session()["pid"].clone();
    let changed = ok(&f.engine, "chat.model", json!({"session": f.name, "model": "sonnet"}));
    assert_eq!((changed["after_turn"].as_bool(), changed["chat"]["model"].as_str(), changed["chat"]["state"].as_str()), (Some(true), Some("sonnet"), Some("working")), "{changed}");
    assert_eq!((f.state().as_str(), &f.session()["pid"]), ("working", &pid), "the turn goes on");
    ok(&f.engine, "chat.stop", json!({"session": f.name}));
    wait_until("the agent to leave after its turn", || f.session()["state"] == "exited");
    assert_eq!(f.state(), "asleep");
    // Asleep, it changes at once; nothing in the chat says the agent went.
    let changed = ok(&f.engine, "chat.model", json!({"session": f.name, "model": "opus", "effort": "high"}));
    assert_eq!((changed["after_turn"].as_bool(), changed["chat"]["effort"].as_str()), (Some(false), Some("high")));
    assert!(!f.shown().items.iter().any(|item| matches!(item.kind, ItemKind::Ended { .. })), "{:?}", f.shown().items);
    // The next message resumes the conversation on them.
    f.write("still there?");
    f.wait_for("an answer from the new agent", |event| matches!(event, Event::Text { text, .. } if text == "Two words."));
    f.wait_state("idle");
    let args = f.kept("args.log");
    let resumed: Vec<&str> = args[1].as_array().unwrap().iter().map(|a| a.as_str().unwrap()).collect();
    assert!(resumed.windows(2).any(|pair| pair == ["--resume", "00000000-0000-4000-8000-000000000001"]), "{resumed:?}");
    assert!(resumed.windows(2).any(|pair| pair == ["--model", "opus"]) && resumed.windows(2).any(|pair| pair == ["--effort", "high"]), "{resumed:?}");
    // Idle, its agent leaves at once; the same model again changes nothing.
    let pid = f.session()["pid"].clone();
    ok(&f.engine, "chat.model", json!({"session": f.name, "model": "opus", "effort": "high"}));
    assert_eq!((f.state().as_str(), &f.session()["pid"]), ("idle", &pid));
    ok(&f.engine, "chat.model", json!({"session": f.name, "model": null, "effort": "low"}));
    wait_until("the idle agent to leave", || f.session()["state"] == "exited");
    f.write("and now?");
    f.wait_state("idle");
    let third: Vec<String> = f.kept("args.log")[2].as_array().unwrap().iter().map(|a| a.as_str().unwrap().to_string()).collect();
    assert!(!third.contains(&"--model".to_string()) && third.windows(2).any(|pair| pair == ["--effort", "low"]), "the person's own default model: {third:?}");
    // What Claude Code has no such level of, and a model of this PC, are refused; the person's alone.
    assert_eq!(code(call(&f.engine, "chat.model", json!({"session": f.name, "effort": "huge"}))), "session.effort");
    assert_eq!(code(call(&f.engine, "chat.model", json!({"session": f.name, "model": "qwen35-4b"}))), "chat.model_local");
    assert!(code(call_as(&f.engine, Actor::agent(&f.name), "chat.model", json!({"session": f.name, "model": "haiku"}))).starts_with("actor."));
}

#[test]
fn what_was_shown_is_there_when_the_engine_comes_back() {
    let mut f = fixture();
    f.write("stall here");
    // One call finished and the next half written: the second's input is on screen in pieces.
    wait_until("half a call on screen", || {
        f.shown().items.iter().any(|item| matches!(&item.kind, ItemKind::Call { state: CallState::Writing, writing, .. } if !writing.is_empty()))
    });
    let pid = f.session()["pid"].as_i64().unwrap();
    f.engine.shutdown();
    let before = f.shown();
    assert!(before.items.iter().any(|item| matches!(&item.kind, ItemKind::Call { state: CallState::Cut, writing, .. } if !writing.is_empty())),
        "half a call was on screen, and stays: {:?}", before.items);
    wait_until("the agent gone with the engine", || !Path::new(&format!("/proc/{pid}")).exists());
    let Fixture { engine, events, root, name, .. } = f;
    drop(events);
    drop(engine);

    let engine = Engine::new(Instance::Test, Store::open(&root.join("store/store.db"), false).unwrap());
    let page = ok(&engine, "chat.get", json!({"session": name}));
    assert_eq!((page["chat"]["state"].as_str(), kinds(&page).last().copied()), (Some("asleep"), Some("ended")));
    assert_eq!(page["events"].as_array().unwrap().last().unwrap()["event"]["why"], "restart");
    assert_eq!(kinds(&page).iter().filter(|kind| **kind == "ended").count(), 1, "said once");
    assert_eq!(read(&page), before, "what the window showed when the engine stopped is what the file holds");
    assert_eq!(ok(&engine, "session.get", json!({"session": name}))["state"], "restorable");

    // And the chat carries on.
    ok(&engine, "chat.write", json!({"session": name, "text": "carry on"}));
    wait_until("the answer", || kinds(&ok(&engine, "chat.get", json!({"session": name}))).last() == Some(&"done"));
    engine.shutdown();
}

#[test]
fn an_exception_an_agent_asks_relay_for_shows_in_its_chat() {
    let mut f = fixture();
    f.write("hello");
    f.wait_state("idle");
    let asked = common::ok_as(&f.engine, Actor::agent(&f.name), "guardrail.request", json!({
        "kind": "command", "value": "git push --force origin main", "reason": "the branch was rebased",
    }));
    let request = asked["request"]["id"].as_i64().unwrap();
    f.wait_for("the guardrail's ask", |event| matches!(event, Event::Ask { source, title, .. } if source == "guardrail" && title == "git push --force origin main"));
    assert_eq!(f.get()["chat"]["asks"], 1);
    // It is the guardrail's to answer, by the person: not an ask Claude waits on.
    let ask = format!("guardrail-{request}");
    assert_eq!(code(call(&f.engine, "chat.answer", json!({"session": f.name, "ask": ask, "allow": true}))), "chat.ask_unknown");
    ok(&f.engine, "guardrail.reject", json!({"hold_id": request, "reason": "not on main"}));
    f.wait_for("the answer", |event| matches!(event, Event::Answered { id, allow: false, reason } if *id == ask && reason.as_deref() == Some("not on main")));
    let page = f.get();
    assert_eq!(page["chat"]["asks"], 0);
    f.agrees();
}

/// An ask nobody answers does not hold its agent: it is told so and its turn goes on, the card
/// stays for the person, and their yes reaches the agent as a message and lets that same call
/// through once without asking again.
#[test]
fn an_ask_nobody_answers_lets_the_agent_go_on() {
    let mut f = fixture();
    f.engine.set_ask_wait(std::time::Duration::from_millis(150));
    f.write("Do the job");
    f.wait_state("idle");
    let answers = |f: &Fixture| -> Vec<Value> {
        f.kept("heard.log").into_iter().filter(|line| line["type"] == "control_response").map(|line| line["response"]["response"].clone()).collect()
    };
    assert_eq!(answers(&f)[0]["behavior"], "deny");
    assert!(answers(&f)[0]["message"].as_str().unwrap().contains("Nobody answered yet"), "{:?}", answers(&f));
    assert_eq!(f.get()["chat"]["asks"], 1, "the card still waits, past the turn's end");
    let ask = f.shown().asks().find_map(|item| match &item.kind { ItemKind::Ask { id, .. } => Some(id.clone()), _ => None }).expect("a card");

    ok(&f.engine, "chat.answer", json!({"session": f.name, "ask": ask, "allow": true}));
    assert_eq!(f.get()["chat"]["asks"], 0);
    assert_eq!(code(call(&f.engine, "chat.answer", json!({"session": f.name, "ask": ask, "allow": true}))), "chat.ask_unknown", "answered once");
    wait_until("the answer to reach the agent", || f.kept("heard.log").iter().any(|line| line["message"]["content"].as_str().is_some_and(|text| text.starts_with("The person allowed the Write call"))));
    f.wait_state("idle");

    // The same call again: through at once, and only once.
    f.write("Do the job");
    wait_until("the call to go through", || answers(&f).len() == 2);
    f.wait_state("idle");
    assert_eq!(answers(&f)[1]["behavior"], "allow");
    f.write("Do the job");
    wait_until("the call to be asked again", || answers(&f).len() == 3);
    assert_eq!(answers(&f)[2]["behavior"], "deny");
}

/// Art's tools reach only the checkout's own files: with its plugin on, no launch asks about them
/// one call at a time, in a terminal or in a chat. Relay's own are waved through in a chat only.
#[test]
fn arts_tools_are_never_asked_about_where_its_plugin_is_on() {
    let f = fixture();
    ok(&f.engine, "plugin.enable", json!({"plugin_id": "art", "project_id": 1, "enabled": true}));
    let allowed = |args: &Value| -> Vec<Value> {
        let settings = args.as_array().unwrap().iter().skip_while(|arg| *arg != "--settings").nth(1).and_then(Value::as_str).unwrap().to_string();
        serde_json::from_str::<Value>(&settings).unwrap()["permissions"]["allow"].as_array().cloned().unwrap_or_default()
    };
    ok(&f.engine, "session.spawn", json!({"session": f.name}));
    wait_until("the terminal's agent to start", || !f.kept("args.log").is_empty());
    let terminal = allowed(f.kept("args.log").last().unwrap());
    assert!(terminal.contains(&json!("mcp__art")) && !terminal.contains(&json!("mcp__relay")), "{terminal:?}");
    ok(&f.engine, "session.park", json!({"session": f.name}));
    f.write("hello");
    f.wait_state("idle");
    assert_eq!(f.kept("args.log").len(), 2);
    let chat = allowed(f.kept("args.log").last().unwrap());
    assert!(chat.contains(&json!("mcp__art")) && chat.contains(&json!("mcp__relay")), "{chat:?}");
}

#[test]
fn a_session_in_a_terminal_is_not_also_a_chat() {
    let f = fixture();
    ok(&f.engine, "session.spawn", json!({"session": f.name}));
    assert_eq!(f.state(), "terminal");
    let refused = common::refused(call(&f.engine, "chat.write", json!({"session": f.name, "text": "hello"})));
    assert_eq!(refused.code, "chat.in_terminal");
    assert!(refused.hint.is_some_and(|hint| hint.contains("session.park")));
    ok(&f.engine, "session.park", json!({"session": f.name}));
    f.write("hello");
    f.wait_state("idle");
    assert!(f.kept("args.log").last().unwrap().as_array().unwrap().iter().any(|arg| arg == "-p"));
}

#[test]
fn a_chats_agent_is_told_the_short_text_and_keeps_a_plan_and_a_folder_for_what_is_temporary() {
    let f = fixture();
    f.write("hello");
    f.wait_state("idle");
    // What it is told: v5's few lines, with where it is, in place of the role's text and the brief.
    let session = ok(&f.engine, "session.get", json!({"session": f.name}));
    let worktree = PathBuf::from(session["session"]["worktree"].as_str().or(session["worktree"].as_str()).unwrap());
    let told = std::fs::read_to_string(worktree.join(format!(".relay/sessions/{}/role-instructions.md", f.name))).unwrap();
    assert!(told.starts_with(&format!("You work in Relay, in the chat \"{}\"; the person reads it, not a terminal.", f.name)), "{told}");
    assert!(told.contains(&format!("Here: {}, on ", worktree.display())) && told.contains("Nobody else works here now."), "{told}");
    assert!(!told.contains("session.bootstrap") && told.split_whitespace().count() < 320, "{told}");
    // Its temporary files have a folder of its own, and its Relay tools are a chat's.
    let env = f.kept("env.log").remove(0);
    let tmp = PathBuf::from(env["TMPDIR"].as_str().unwrap());
    assert!(tmp.ends_with(format!("chat-tmp/{}", f.name)) && tmp.is_dir(), "{tmp:?}");
    assert_eq!(env["RELAY_MCP_STYLE"], "chat");
    // Its hook keeps a held call waiting a little for the person, and Claude Code leaves it the time.
    assert_eq!(env["RELAY_HOLD_WAIT"], "120");
    let hooks: Value = serde_json::from_str(&std::fs::read_to_string(std::path::Path::new(f.session()["worktree"].as_str().unwrap()).join(".claude/settings.local.json")).unwrap()).unwrap();
    assert_eq!(hooks["hooks"]["PreToolUse"].as_array().unwrap().last().unwrap()["hooks"][0]["timeout"], 180, "{hooks}");
    // Relay's own tools are not asked about call by call: the engine decides each.
    let args = f.kept("args.log").remove(0);
    let settings = args.as_array().unwrap().iter().skip_while(|arg| *arg != "--settings").nth(1).and_then(Value::as_str).unwrap().to_string();
    let settings: Value = serde_json::from_str(&settings).unwrap();
    assert!(settings["permissions"]["allow"].as_array().unwrap().contains(&json!("mcp__relay")), "{settings}");
    // Its commands run in the sandbox, as a test engine's launch always has one: it is told so,
    // its hook knows, and they write in its own temporary folder, never every chat's.
    assert!(settings["sandbox"]["enabled"] == true && env["RELAY_SANDBOXED"] == "1", "{settings}");
    assert!(told.contains(relay_core::told::SANDBOX), "{told}");
    let grants: Vec<PathBuf> = settings["permissions"]["additionalDirectories"].as_array().unwrap().iter().map(|dir| PathBuf::from(dir.as_str().unwrap())).collect();
    assert!(grants.contains(&tmp) && !grants.contains(&std::env::temp_dir()) && !grants.contains(&relay_core::paths::chat_tmp_root()), "{grants:?}");

    // Its plan: the files of the steps not done are what it holds, the step under way what it does.
    let me = || Actor::agent(&f.name);
    let plan = common::ok_as(&f.engine, me(), "chat.plan", json!({"steps": [
        {"text": "Read how the sidebar draws", "files": ["src/old.rs"], "state": "done"},
        {"text": " Fix the repaint ", "files": ["src/side.rs"], "state": "doing"},
        {"text": "Test it", "files": ["src/side.rs", "tests/side.rs"]},
    ]}));
    assert_eq!(plan["held"], json!([]));
    assert_eq!(plan["steps"][1], json!({"text": "Fix the repaint", "files": ["src/side.rs"], "state": "doing"}));
    assert_eq!(ok(&f.engine, "chat.plan.get", json!({"session": f.name}))["steps"].as_array().unwrap().len(), 3);
    let peer = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude"}));
    let peer = peer["name"].as_str().unwrap().to_string();
    let seen = common::ok_as(&f.engine, Actor::agent(&peer), "session.peers", json!({}));
    let mine = seen["peers"].as_array().unwrap().iter().find(|p| p["session"] == f.name.as_str()).unwrap();
    assert_eq!((&mine["claimed"], &mine["intent"]), (&json!(["src/side.rs", "tests/side.rs"]), &json!("Fix the repaint")));
    // Another chat planning on one of those files is told who holds it, and holds it too.
    let theirs = common::ok_as(&f.engine, Actor::agent(&peer), "chat.plan", json!({"steps": [{"text": "Rename the side list", "files": ["src/side.rs", "src/new.rs"]}]}));
    assert_eq!(theirs["held"], json!([{"file": "src/side.rs", "by": f.name}]));
    // A plan written again takes the place of the one before: a finished step lets its files go.
    common::ok_as(&f.engine, me(), "chat.plan", json!({"steps": [{"text": "Fix the repaint", "files": ["src/side.rs"], "state": "done"}]}));
    let seen = common::ok_as(&f.engine, Actor::agent(&peer), "session.peers", json!({}));
    let mine = seen["peers"].as_array().unwrap().iter().find(|p| p["session"] == f.name.as_str()).unwrap();
    assert_eq!((&mine["claimed"], &mine["intent"]), (&json!([]), &Value::Null));
    for bad in [json!({"steps": [{"text": "  "}]}), json!({"steps": [{"text": "Out", "files": ["../x"]}]}), json!({"steps": vec![json!({"text": "One"}); 61]})] {
        let refused = code(call_as(&f.engine, me(), "chat.plan", bad));
        assert!(refused == "chat.plan" || refused == "session.claim_path", "{refused}");
    }
    // Only a chat writes its plan.
    assert!(call(&f.engine, "chat.plan", json!({"steps": []})).error.is_some());

    // Closed, its temporary folder goes with the next sweep; an open chat's stays.
    std::fs::write(tmp.join("scratch.bin"), vec![0u8; 4096]).unwrap();
    let other = f.engine.chat_tmp().join(&peer);
    std::fs::create_dir_all(&other).unwrap();
    ok(&f.engine, "session.close", json!({"session": f.name, "remove_worktree": false}));
    let swept = relay_core::disk_sweep::run(&f.engine).unwrap();
    assert!(!tmp.exists() && other.is_dir() && swept.scratch.contains(&tmp), "{swept:?}");
}

/// A call a guardrail holds for the person's yes is a card in the chat it was made from, and
/// the answer closes it. While the caller still waits on the hold it sends the gate again
/// itself, so the session is not also told by mail to retry.
#[test]
fn a_held_call_is_asked_in_its_chat_and_answered_without_mail_while_it_waits() {
    let mut f = fixture();
    // A project that asks before most commands, where a large rewrite is held.
    ok(&f.engine, "settings.set", json!({"path": "guardrails.asks", "value": "most"}));
    f.write("hello");
    f.wait_state("idle");
    let worktree = std::path::PathBuf::from(f.session()["worktree"].as_str().unwrap());
    std::fs::write(worktree.join("big.txt"), (0..300).map(|line| format!("line-{line}\n")).collect::<String>()).unwrap();
    let (engine, name) = (f.engine.clone(), f.name.clone());
    let agent = Actor::agent(&name);
    let gate = |waits: Option<u32>| {
        let mut payload = json!({"session": name, "kind": "write", "path": "big.txt", "new_text": "short\n"});
        if let Some(waits) = waits {
            payload["waits_s"] = json!(waits);
        }
        call_as(&engine, agent.clone(), "guardrail.gate", payload)
    };
    let mail = || ok(&engine, "mailbox.list", json!({"project_id": 1, "session": name}))["messages"].as_array().unwrap().len();

    // Held, and waited on: the card, the yes, the same gate again, and no mail.
    let held = gate(Some(3600));
    let hold = held.error.as_ref().unwrap().confirm.as_ref().expect("a rewrite this size is held").payload["hold_id"].as_i64().unwrap();
    let ask = format!("hold-{hold}");
    f.wait_for("the held call asked in the chat", |event| matches!(event, Event::Ask { id, source, tool, .. } if *id == ask && source == "guardrail" && tool.as_deref() == Some("Write")));
    assert_eq!(f.state(), "idle");
    let before = mail();
    ok(&f.engine, "guardrail.confirm", json!({"hold_id": hold}));
    f.wait_for("the answer", |event| matches!(event, Event::Answered { id, allow: true, .. } if *id == ask));
    assert_eq!(mail(), before, "the caller waits: it is not also told by mail");
    assert!(gate(Some(3600)).ok, "the person's yes lets the same gate through once");

    // A no, to a caller that waits: closed in the chat, and again no mail.
    let hold = gate(Some(3600)).error.unwrap().confirm.unwrap().payload["hold_id"].as_i64().unwrap();
    ok(&f.engine, "guardrail.reject", json!({"hold_id": hold, "reason": "keep it"}));
    let ask = format!("hold-{hold}");
    f.wait_for("the no", |event| matches!(event, Event::Answered { id, allow: false, .. } if *id == ask));
    assert_eq!(mail(), before);

    // A caller that does not wait is told by mail, as a terminal's agent always was.
    let hold = gate(None).error.unwrap().confirm.unwrap().payload["hold_id"].as_i64().unwrap();
    ok(&f.engine, "guardrail.confirm", json!({"hold_id": hold}));
    assert_eq!(mail(), before + 1);
}

/// The person's rules are rows only they change. A chat's agent is told the ones that are on
/// for its project at its start, and a chat that runs is told once, with the person's next
/// message, when they changed.
#[test]
fn the_persons_rules_are_told_to_a_chat_and_only_the_person_changes_them() {
    let f = fixture();
    let rule = ok(&f.engine, "rule.set", json!({"name": "Push to dev", "text": "Finished work goes to the dev branch, never to main."}));
    assert_eq!((rule["on"].as_bool(), rule["project_id"].as_i64()), (Some(true), None));
    ok(&f.engine, "rule.set", json!({"name": "Off for now", "text": "Write every comment in French.", "on": false}));
    f.write("hello");
    f.wait_state("idle");
    let told = || std::fs::read_to_string(PathBuf::from(f.session()["worktree"].as_str().unwrap()).join(format!(".relay/sessions/{}/role-instructions.md", f.name))).unwrap();
    let first = told();
    assert!(first.contains("The person's rules.") && first.contains("Push to dev:\nFinished work goes to the dev branch, never to main."), "{first}");
    assert!(!first.contains("French"), "a rule that is off is not told: {first}");

    // An agent reads them and changes none.
    let agent = Actor::agent(&f.name);
    assert_eq!(common::ok_as(&f.engine, agent.clone(), "rule.list", json!({"project_id": 1}))["rules"].as_array().unwrap().len(), 2);
    for (op, payload) in [
        ("rule.set", json!({"id": rule["id"], "on": false})),
        ("rule.set", json!({"name": "Mine", "text": "Agents may push to main."})),
        ("rule.delete", json!({"id": rule["id"]})),
    ] {
        let refused = call_as(&f.engine, agent.clone(), op, payload);
        assert!(!refused.ok, "{op} by an agent");
    }
    for (payload, code_) in [
        (json!({"name": "No text"}), "rule.new"),
        (json!({"name": " ", "text": "x"}), "rule.name"),
        (json!({"name": "Long", "text": "x".repeat(4001)}), "rule.text"),
        (json!({"name": "Elsewhere", "text": "x", "project_id": 99}), "project.not_found"),
        (json!({"id": 99, "on": false}), "rule.not_found"),
    ] {
        assert_eq!(code(call(&f.engine, "rule.set", payload.clone())), code_, "{payload}");
    }

    // Changed while the chat runs: it rides on the person's next message, once.
    ok(&f.engine, "rule.set", json!({"name": "Tests first", "text": "Write the test before the fix.", "project_id": 1}));
    let said = |text: &str| -> String {
        f.write(text);
        f.wait_state("idle");
        f.kept("heard.log").iter().rev().find_map(|line| line["message"]["content"].as_str().filter(|content| content.starts_with(text)).map(str::to_string)).unwrap()
    };
    let next = said("second");
    assert!(next.contains("the person's rules changed") && next.contains("Tests first:\nWrite the test before the fix.") && next.contains("Push to dev"), "{next}");
    assert_eq!(said("third"), "third", "told once");
    // What the person wrote is what the chat shows: the rules are Relay's to the agent.
    assert!(f.get()["events"].as_array().unwrap().iter().all(|event| event["event"]["t"] != "user" || !event["event"]["text"].as_str().unwrap().contains("rules")));

    // All off: said too, and a chat started afterwards is told none.
    for id in [rule["id"].as_i64().unwrap(), 3] {
        ok(&f.engine, "rule.set", json!({"id": id, "on": false}));
    }
    assert!(said("fourth").contains("None is on now."));
    ok(&f.engine, "rule.delete", json!({"id": 3}));
    assert_eq!(ok(&f.engine, "rule.list", json!({}))["rules"].as_array().unwrap().len(), 2);
}

/// Words written about something picked elsewhere (a layer of a design): the chat keeps the
/// words with a few of its own over them, and only the agent reads which layer by its ids.
#[test]
fn what_a_message_is_about_is_told_to_the_agent_and_shown_as_a_few_words() {
    let f = fixture();
    let about = json!({"label": "Shapes \u{b7} Start", "told": "The person picked this on the design canvas: design \"Shapes\" (design_id 4), layer shapes-from."});
    ok(&f.engine, "chat.write", json!({"session": f.name, "text": "make it green", "about": about}));
    f.wait_state("idle");
    let heard = f.kept("heard.log").iter().find_map(|line| line["message"]["content"].as_str().filter(|content| content.starts_with("make it green")).map(str::to_string)).unwrap();
    assert_eq!(heard, "make it green\n\n[Relay: The person picked this on the design canvas: design \"Shapes\" (design_id 4), layer shapes-from.]");
    let got = f.get();
    let said = got["events"].as_array().unwrap().iter().find(|event| event["event"]["t"] == "user").unwrap()["event"].clone();
    assert_eq!(said, json!({"t": "user", "text": "make it green", "about": "Shapes \u{b7} Start"}));
    let rows = relay_chat::rows(&read(&got), "");
    assert!(matches!(&rows[0], relay_chat::Row::User { text, about: Some(about), .. } if &**text == "make it green" && about == "Shapes \u{b7} Start"), "{rows:#?}");
    for about in [json!({"label": " ", "told": "x"}), json!({"label": "x", "told": "y".repeat(2001)})] {
        assert_eq!(code(call(&f.engine, "chat.write", json!({"session": f.name, "text": "again", "about": about}))), "chat.about");
    }
}

/// A message that asks for a drawing goes to the agent with what drawing takes: the skill once a
/// conversation, the picked layers' markup every time; and its turn runs at low effort, asked of the
/// agent as it runs and given back as the turn ends. Words about anything else go as they were.
#[test]
fn a_message_that_asks_for_a_drawing_goes_with_what_it_takes_and_runs_quick() {
    let f = fixture();
    let heard = |n: usize| -> (Vec<Value>, String) {
        // What came between the message before and this one, and this one's words.
        let all = f.kept("heard.log");
        let users: Vec<usize> = all.iter().enumerate().filter(|(_, line)| line["type"] == "user").map(|(at, _)| at).collect();
        let from = n.checked_sub(1).map_or(0, |before| users[before] + 1);
        let efforts = all[from..users[n]].iter().filter(|line| line["request"]["subtype"] == "apply_flag_settings").map(|line| line["request"]["settings"]["effortLevel"].clone()).collect();
        (efforts, all[users[n]]["message"]["content"].as_str().unwrap().to_string())
    };
    let say = |text: &str| {
        f.write(text);
        f.wait_state("idle");
    };
    // Design is off for the project: the words go alone.
    say("Draw a login screen");
    assert_eq!(heard(0), (Vec::new(), "Draw a login screen".to_string()));
    ok(&f.engine, "plugin.enable", json!({"plugin_id": "design", "project_id": 1, "enabled": true}));

    say("Draw a login screen");
    let (efforts, told) = heard(1);
    assert_eq!(efforts, [json!("low")]);
    assert!(told.starts_with("Draw a login screen\n\n[Relay: this asks for a drawing.") && told.contains("# Relay design canvas") && told.contains("The project has no design yet"), "{told}");

    // The turn over, the chat's own effort is back; words about code change nothing.
    say("Now implement it in the app");
    assert_eq!(heard(2), (vec![Value::Null], "Now implement it in the app".to_string()));

    // Picked on the canvas: the layers as design.read gives them, the skill not again.
    let markup = "<col id=login name=Login w=390 h=844><color ink=#141414/><row id=go name=Button fill=#141414><text id=words>Continue</text></row></col>";
    let drawn = ok(&f.engine, "design.draw", json!({"project_id": 1, "title": "Login", "markup": markup}));
    let design = drawn["design_id"].as_i64().unwrap();
    let about = |nodes: Value| json!({"label": "Login \u{b7} Button", "told": "The person wrote this on the design canvas.", "design": {"design_id": design, "nodes": nodes}});
    ok(&f.engine, "chat.write", json!({"session": f.name, "text": "warmer", "about": about(json!(["go"]))}));
    f.wait_state("idle");
    let (efforts, told) = heard(3);
    assert_eq!(efforts, [json!("low")]);
    assert!(told.starts_with("warmer\n\n[Relay: The person wrote this on the design canvas.]") && !told.contains("# Relay design canvas"), "{told}");
    let read = ok(&f.engine, "design.read", json!({"design_id": design, "nodes": ["go"]}));
    assert!(told.contains(read["markup"].as_str().unwrap().trim_end()) && told.contains("design.read is not needed"), "{told}");
    // A layer that is gone is the agent's to look for.
    ok(&f.engine, "chat.write", json!({"session": f.name, "text": "warmer", "about": about(json!(["gone"]))}));
    f.wait_state("idle");
    assert!(heard(4).1.contains("Read the layers with design.read first."), "{}", heard(4).1);

    // Its context summed up, the conversation no longer holds the skill.
    say("compact");
    say("Sketch the settings screen");
    let (efforts, told) = heard(6);
    assert_eq!(efforts, [json!("low")]);
    assert!(told.contains("# Relay design canvas") && told.contains(&format!("\n- {design} \"Login\"")), "{told}");

    // Asked to think, and with the setting off, it runs at the chat's own pace, with the rest.
    say("Draw the home screen, think hard about it");
    assert_eq!(heard(7).0, [Value::Null]);
    ok(&f.engine, "settings.set", json!({"path": "design.quick", "value": false}));
    say("Draw the profile screen");
    let (efforts, told) = heard(8);
    assert!(efforts.is_empty() && told.contains("The project's designs"), "{efforts:?} {told}");
}

/// The first words of a chat whose checkout is still being made ask for a drawing: its agent
/// starts with what they take, and quick.
#[test]
fn a_drawing_asked_for_before_the_checkout_is_made_runs_quick() {
    let f = fixture();
    ok(&f.engine, "plugin.enable", json!({"plugin_id": "design", "project_id": 1, "enabled": true}));
    let held = relay_core::hooks::writes();
    let session = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude", "worktree": "new", "later": true}));
    let name = session["name"].as_str().unwrap().to_string();
    ok(&f.engine, "chat.write", json!({"session": name, "text": "Draw a login screen"}));
    ok(&f.engine, "chat.write", json!({"session": name, "text": "sketch it dark too"}));
    drop(held);
    wait_until_within("the answer", Duration::from_secs(20), || state_of(&f.engine, &name) == "idle");
    let heard = f.kept("heard.log");
    assert_eq!(heard[0]["request"]["settings"], json!({"effortLevel": "low"}), "before the words: {}", heard[0]);
    let told = heard[1]["message"]["content"].as_str().unwrap();
    assert_eq!(told.matches("# Relay design canvas").count(), 1, "handed once");
    assert!(told.contains("sketch it dark too"));
}

/// Pictures sent with a message are copied into the chat's own folder, kept with the words, and
/// the agent is told where to look at them; what is no picture is refused and nothing is said.
#[test]
fn pictures_sent_with_a_message_are_kept_in_the_chats_folder_and_told_to_the_agent() {
    let f = fixture();
    let (shot, notes) = (f.root.join("Screenshot 1.png"), f.root.join("notes.txt"));
    std::fs::write(&shot, [&[0x89, b'P', b'N', b'G', 0x0D, 0x0A, 0x1A, 0x0A][..], &[7u8; 64]].concat()).unwrap();
    std::fs::write(&notes, "not a picture").unwrap();
    for (pictures, why) in [(json!([notes]), "not a PNG"), (json!([f.root.join("gone.png")]), "not a file"), (json!(vec![&shot; 9]), "at most 8")] {
        let refused = call(&f.engine, "chat.write", json!({"session": f.name, "text": "look", "pictures": pictures}));
        assert!(common::err(&refused).code == "chat.pictures" && common::err(&refused).message.contains(why), "{refused:?}");
    }
    assert_eq!(code(call(&f.engine, "chat.write", json!({"session": f.name, "text": " ", "pictures": []}))), "chat.text");
    assert!(f.get()["events"].as_array().unwrap().is_empty(), "a refused message leaves nothing");

    // Words are not needed with a picture.
    let written = ok(&f.engine, "chat.write", json!({"session": f.name, "text": "", "pictures": [shot]}));
    assert_eq!(written["chat"]["title"], "A picture");
    f.wait_state("idle");
    let said = f.get()["events"].as_array().unwrap().iter().find(|event| event["seq"] == written["seq"]).unwrap()["event"].clone();
    let kept = said["pictures"][0].as_str().unwrap().to_string();
    assert!(Path::new(&kept).parent().unwrap().ends_with(Path::new(&f.name).join("pictures")) && kept.ends_with(".png"), "{kept}");
    assert_eq!(std::fs::read(&kept).unwrap(), std::fs::read(&shot).unwrap());
    assert_eq!(said, json!({"t": "user", "text": "", "pictures": [kept]}));
    let heard: Vec<String> = f.kept("heard.log").iter().filter_map(|line| line["message"]["content"].as_str().map(str::to_string)).collect();
    assert!(heard.contains(&format!("[Relay: the person sent a picture with this. Look at it before you answer: {kept}]")), "{heard:#?}");
    let rows = relay_chat::rows(&read(&f.get()), "");
    assert!(matches!(&rows[0], relay_chat::Row::User { text, pictures, .. } if text.is_empty() && pictures == std::slice::from_ref(&kept)), "{rows:#?}");

    // One already kept goes again as it is, beside a new one.
    ok(&f.engine, "chat.write", json!({"session": f.name, "text": "and these", "pictures": [kept, shot]}));
    f.wait_state("idle");
    let heard = f.kept("heard.log").iter().find_map(|line| line["message"]["content"].as_str().filter(|content| content.starts_with("and these")).map(str::to_string)).unwrap();
    assert!(heard.starts_with(&format!("and these\n\n[Relay: the person sent 2 pictures with this. Look at each before you answer:\n{kept}\n")), "{heard}");
}

/// A model of this PC reads no pictures: a message with one is refused, in its own words.
#[test]
fn a_chat_on_a_model_of_this_pc_takes_no_picture() {
    let f = fixture();
    local_model(&f);
    let shot = f.root.join("shot.png");
    std::fs::write(&shot, [0x89, b'P', b'N', b'G', 0x0D, 0x0A, 0x1A, 0x0A]).unwrap();
    let chat = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude", "model": "qwen35-4b"}))["name"].as_str().unwrap().to_string();
    let refused = call(&f.engine, "chat.write", json!({"session": chat, "text": "what is this", "pictures": [shot]}));
    assert_eq!((common::err(&refused).code.as_str(), common::err(&refused).message.as_str()), ("chat.pictures", "A model on this PC reads no pictures"));
}

/// A chat's agent points at a file or at a file's changes, and whoever shows the chat hears it.
#[test]
fn a_chats_agent_shows_a_file_or_its_changes_beside_the_chat() {
    let mut f = fixture();
    let agent = Actor::agent(&f.name);
    // Each says what was sent and where the person sees it, so the agent knows it went.
    let change = common::ok_as(&f.engine, agent.clone(), "chat.show", json!({"change": "./src/wire.rs"}));
    let file = common::ok_as(&f.engine, agent.clone(), "chat.show", json!({"file": "README.md"}));
    assert_eq!((&change["what"], &change["path"], &file["what"], &file["path"]), (&json!("change"), &json!("src/wire.rs"), &json!("file"), &json!("README.md")));
    assert!(file["shown"].as_str().unwrap().starts_with("Sent to the panel beside this chat"), "{file}");
    // A file that is not there opens nothing: said, not sent.
    let missing = common::refused(call_as(&f.engine, agent.clone(), "chat.show", json!({"file": "src/nowhere.rs"})));
    assert_eq!(missing.code, "chat.show.not_found");
    let mut shown = Vec::new();
    while let Ok(event) = f.events.try_recv() {
        if event.ev == "chat.show" {
            shown.push(event.payload.clone());
        }
    }
    assert_eq!(shown, [
        json!({"project_id": 1, "session": f.name, "what": "change", "path": "src/wire.rs"}),
        json!({"project_id": 1, "session": f.name, "what": "file", "path": "README.md"}),
    ]);
    // A design of the chat's project, and a layer of it to go to.
    let design = common::ok(&f.engine, "design.create", json!({"project_id": 1, "title": "Login"}))["design"]["id"].as_i64().unwrap();
    let shown_design = common::ok_as(&f.engine, agent.clone(), "chat.show", json!({"design_id": design, "layer": "hero"}));
    assert_eq!((&shown_design["what"], &shown_design["design_id"], &shown_design["layer"]), (&json!("design"), &json!(design), &json!("hero")));
    let said = std::iter::from_fn(|| f.events.try_recv().ok()).find(|event| event.ev == "chat.show").unwrap().payload.clone();
    assert_eq!(said, json!({"project_id": 1, "session": f.name, "what": "design", "design_id": design, "layer": "hero"}));
    for payload in [json!({}), json!({"file": "a", "change": "b"}), json!({"file": "../outside"}), json!({"file": "/etc/passwd"}),
        json!({"design_id": design, "file": "a"}), json!({"file": "a", "layer": "hero"}), json!({"design_id": design + 40})]
    {
        assert!(!call_as(&f.engine, agent.clone(), "chat.show", payload.clone()).ok, "{payload}");
    }
    assert!(!call(&f.engine, "chat.show", json!({"file": "README.md"})).ok, "only a chat's own agent shows");
}

/// A chat has no mailbox to read: what is written to it is handed to its agent. At once when
/// the agent runs, starting a turn if it is idle, and with the person's next words when it
/// does not. Either way the message is read.
#[test]
fn mail_for_a_chat_is_handed_to_its_agent() {
    let f = fixture();
    let peer = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude"}))["name"].as_str().unwrap().to_string();
    let send = |text: &str| common::ok_as(&f.engine, Actor::agent(&peer), "mailbox.send", json!({"project_id": 1, "to": f.name, "text": text}));
    let unread = || ok(&f.engine, "mailbox.list", json!({"project_id": 1, "session": f.name, "unread_only": true}))["messages"].as_array().unwrap().len();
    let heard = |start: &str| f.kept("heard.log").iter().filter_map(|line| line["message"]["content"].as_str().map(str::to_string)).filter(|text| text.contains(start)).collect::<Vec<_>>();

    // No agent yet: it waits, and goes with the person's first words.
    send("wire.rs is mine until noon");
    assert_eq!(unread(), 1);
    f.write("hello");
    f.wait_state("idle");
    assert_eq!(heard("hello"), [format!("hello\n\n[Relay: one message came while you were away:\n- {peer} wrote: wire.rs is mine until noon]")]);
    assert_eq!(unread(), 0);

    // An idle chat: the message starts a turn, and the chat shows it as Relay's.
    send("wire.rs is yours again");
    let told = format!("{peer} wrote: wire.rs is yours again");
    wait_until("the message to start a turn that ends", || heard("yours again").len() == 1 && unread() == 0 && f.state() == "idle");
    assert_eq!(heard("yours again"), std::slice::from_ref(&told));
    let events = f.get()["events"].as_array().unwrap().clone();
    assert!(events.iter().any(|e| e["event"]["t"] == "user" && e["event"]["from"] == "relay" && e["event"]["text"] == told.as_str()), "{events:?}");
    assert!(events.iter().rev().take(4).any(|e| e["event"]["t"] == "done"), "the message started a turn that ended");

    // A chat at work: it joins the turn.
    f.write("stall");
    f.wait_state("working");
    send("stop touching wire.rs");
    wait_until("the message to join the turn", || heard("stop touching").len() == 1 && unread() == 0);
    ok(&f.engine, "chat.stop", json!({"session": f.name}));
    f.wait_state("idle");
}

/// A message a session sends itself reaches nobody, so it is refused rather than kept and handed
/// back later as news that came while it was away.
#[test]
fn a_message_to_oneself_is_refused() {
    let f = fixture();
    let me = Actor::agent(&f.name);
    let refused = common::refused(common::call_as(&f.engine, me.clone(), "mailbox.send", json!({"project_id": 1, "to": f.name, "text": "note to self"})));
    assert_eq!(refused.code, "mailbox.self", "{refused:?}");
    let unread = ok(&f.engine, "mailbox.list", json!({"project_id": 1, "session": f.name, "unread_only": true}));
    assert_eq!(unread["messages"], json!([]), "nothing was kept for it");
    // To another, it still goes.
    let peer = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude"}))["name"].as_str().unwrap().to_string();
    common::ok_as(&f.engine, me, "mailbox.send", json!({"project_id": 1, "to": peer, "text": "the map is mine"}));
}

/// What waited for a chat is handed once, and only what is news to it. A session's news (it
/// finished, it is blocked) goes to the peers at work, not to itself nor to one asleep; mail
/// from days ago, or more than twenty messages, is counted rather than handed; and none of it
/// comes again with the next words. A game project's chat was handed its own reports from a
/// week before, twenty at a time, on every message it was sent.
#[test]
fn waiting_mail_is_handed_once_without_old_news_or_its_own() {
    let f = fixture();
    let new = || ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude"}))["name"].as_str().unwrap().to_string();
    let (peer, busy) = (new(), new());
    f.engine.store.lock().execute("UPDATE sessions SET state='running' WHERE name=?1", [&busy]).unwrap();
    let unread = |name: &str| ok(&f.engine, "mailbox.list", json!({"project_id": 1, "session": name, "unread_only": true}))["messages"].as_array().unwrap().len();
    common::ok_as(&f.engine, Actor::agent(&peer), "session.done", json!({"status": "completed", "summary": "the sidebar is done"}));
    assert_eq!((unread(&busy), unread(&peer), unread(&f.name)), (1, 0, 0), "news is for the peers at work, not for itself nor one asleep");

    // What an older engine left unread for the chat: its own news, a peer's news from before it
    // last ran, and a peer's word from five days ago.
    {
        let db = f.engine.store.lock();
        let old = |from: &str, to: &str, text: String, at: &str| {
            db.execute("INSERT INTO messages(project_id, from_session, to_spec, text, priority, sent_at) VALUES (1, ?1, ?2, ?3, 0, ?4)", [from, to, &text, at]).unwrap();
            db.execute("INSERT INTO message_recipients(message_id, session_id, session) VALUES (?1, ?2, ?3)", rusqlite::params![db.last_insert_rowid(), f.id, f.name]).unwrap();
        };
        let days_ago = |days: i64| (jiff::Timestamp::now() - jiff::SignedDuration::from_hours(24 * days)).to_string();
        old("system", "*", format!("{} finished: the old report", f.name), &days_ago(1));
        old("system", "*", format!("{peer} finished: installed the engine"), "2020-01-01T00:00:00Z");
        old(&peer, &f.name, "the first map is yours".into(), &days_ago(5));
    }
    let send = |text: String| common::ok_as(&f.engine, Actor::agent(&peer), "mailbox.send", json!({"project_id": 1, "to": f.name, "text": text}));
    for n in 0..22 {
        send(format!("note {n}"));
    }
    let heard = || f.kept("heard.log").iter().filter_map(|line| line["message"]["content"].as_str().map(str::to_string)).collect::<Vec<_>>();
    f.write("hello");
    f.wait_state("idle");
    let first = heard().into_iter().find(|text| text.starts_with("hello")).unwrap();
    assert!(first.contains("20 messages came while you were away:\n"), "{first}");
    assert!(first.contains(&format!("- {peer} wrote: note 2\n")) && first.contains(&format!("- {peer} wrote: note 21\n")), "the newest twenty: {first}");
    assert!(!first.contains("note 1\n") && !first.contains("the first map"), "{first}");
    assert!(first.contains("- 3 older messages were marked read unshown: `relay q mailbox.list"), "{first}");
    assert!(!first.contains("finished:"), "neither its own news nor old news: {first}");
    assert_eq!(unread(&f.name), 0);

    f.write("again");
    f.wait_state("idle");
    let again = heard().into_iter().find(|text| text.starts_with("again")).unwrap();
    assert_eq!(again, "again", "nothing comes twice");
}

/// What a chat keeps in its temporary folder is measured when its turn ends. Over its limit,
/// its agent is told, once, with its largest files.
#[test]
fn a_chats_temporary_folder_is_measured_and_its_agent_told_when_it_holds_too_much() {
    let f = fixture();
    f.engine.chat_tmp_held.limit(4096, 1 << 20);
    f.write("hello");
    f.wait_state("idle");
    let tmp = PathBuf::from(f.kept("env.log").remove(0)["TMPDIR"].as_str().unwrap());
    std::fs::write(tmp.join("big.bin"), vec![0u8; 10_000]).unwrap();
    let told = || f.kept("heard.log").iter().filter_map(|line| line["message"]["content"].as_str().map(str::to_string)).filter(|text| text.contains("temporary folder")).collect::<Vec<_>>();
    f.write("again");
    wait_until("its agent to be told", || told().len() == 1 && f.state() == "idle");
    assert_eq!(told(), ["Your temporary folder ($TMPDIR) holds 10 KB: a chat may keep 4 KB. Its largest files: big.bin (10 KB). Delete what you are done with now. What is worth keeping goes in the repository or the project's shared folder."]);
    let tally = ok(&f.engine, "chat.tally", json!({"session": f.name}));
    assert_eq!((tally["tmp_bytes"].as_u64(), tally["tmp_all_bytes"].as_u64()), (Some(10_000), Some(10_000)), "{tally}");

    // Still over at the next turn's end: not told again.
    f.write("third");
    f.wait_state("idle");
    std::thread::sleep(std::time::Duration::from_millis(400));
    assert_eq!(told().len(), 1);
}

/// A chat with no folder works in a folder of Relay's own: a project like any other to the
/// engine, which the lists of projects and workspaces leave out, and whose agent is told only
/// what holds anywhere.
#[test]
fn a_chat_with_no_folder_has_a_folder_of_relays_own_that_no_list_shows() {
    let f = fixture();
    let listed = |payload: Value| ok(&f.engine, "project.list", payload);
    assert!(listed(json!({"home": true})).get("home").is_none(), "none before it is asked for");
    let home = ok(&f.engine, "project.home", json!({}));
    let folder = PathBuf::from(home["path"].as_str().unwrap());
    assert!(folder.join(".git").is_dir() && folder.starts_with(&f.root), "{folder:?}");
    assert_eq!(home["name"], "No folder");
    // Asked for again, it is the same one.
    assert_eq!(ok(&f.engine, "project.home", json!({}))["id"], home["id"]);
    // Only who asks for it sees it listed; everyone is told which one it is.
    let ids = |page: &Value| page["projects"].as_array().unwrap().iter().map(|project| project["id"].as_i64().unwrap()).collect::<Vec<_>>();
    assert_eq!((ids(&listed(json!({}))), listed(json!({}))["home"].clone()), (vec![1], home["id"].clone()));
    assert_eq!(ids(&listed(json!({"home": true}))), vec![1, home["id"].as_i64().unwrap()]);
    let workspaces = ok(&f.engine, "workspace.list", json!({}));
    assert_eq!(workspaces["workspaces"].as_array().unwrap().len(), 1, "{workspaces}");
    // An agent may not make it: the person's window does.
    let refused = common::call_as(&f.engine, Actor::agent(&f.name), "project.home", json!({}));
    assert!(common::err(&refused).code.starts_with("actor."), "{refused:?}");

    // A chat in it runs as any chat does, in that folder, told the few lines that hold anywhere.
    // No worktree is made for it, whatever new chats are set to start in.
    let session = ok(&f.engine, "session.create", json!({"project_id": home["id"], "provider": "claude", "worktree": "new"}));
    let name = session["name"].as_str().unwrap();
    assert_eq!(session["worktree"], home["path"]);
    ok(&f.engine, "chat.write", json!({"session": name, "text": "hello"}));
    let told = std::fs::read_to_string(folder.join(format!(".relay/sessions/{name}/role-instructions.md"))).unwrap();
    assert!(told.contains("put them in `plan`") && told.contains("do not work around it") && told.contains("Relay's own tools"), "{told}");
    assert!(told.contains("This chat has no project folder") && !told.contains("Here: ") && !told.contains("submit <branch>") && !told.contains("`ask`"), "{told}");
    // Another chat with no folder is no peer of it: they share Relay's folder and nothing else.
    let other = ok(&f.engine, "session.create", json!({"project_id": home["id"], "provider": "claude"}));
    ok(&f.engine, "chat.write", json!({"session": other["name"], "text": "hello"}));
    assert_eq!(ok(&f.engine, "session.peers", json!({"session": name}))["peers"], json!([]));
    assert_eq!(common::ok_as(&f.engine, Actor::agent(name), "session.peers", json!({}))["peers"], json!([]));
    let chats = ok(&f.engine, "chat.list", json!({}));
    assert!(chats["chats"].as_array().unwrap().iter().any(|chat| chat["session"] == name && chat["project_id"] == home["id"]), "{chats}");
}

/// A stand-in for llama-server and the model's file, set as the engine's.
fn local_model(f: &Fixture) {
    let models = f.root.join("models");
    std::fs::create_dir(&models).unwrap();
    std::fs::write(models.join("Qwen3.5-4B-Q8_0.gguf"), b"stand-in").unwrap();
    let server = f.root.join("llama-server");
    std::fs::write(&server, MODEL_SERVER).unwrap();
    use std::os::unix::fs::PermissionsExt;
    std::fs::set_permissions(&server, std::fs::Permissions::from_mode(0o755)).unwrap();
    ok(&f.engine, "settings.set", json!({"path": "threads.local.dir", "value": models}));
    ok(&f.engine, "settings.set", json!({"path": "threads.local.server", "value": server}));
}

/// Stopped while its model loads, a chat's turn ends there and no agent starts when the model
/// is up; what is written next waits for the same load and is answered.
#[test]
fn a_chat_stopped_while_its_model_loads_starts_no_agent_for_what_was_stopped() {
    let f = fixture();
    local_model(&f);
    std::fs::write(f.root.join("slow"), b"").unwrap();
    let session = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude", "model": "qwen35-4b"}));
    let name = session["name"].as_str().unwrap().to_string();
    let state = || {
        let chats = ok(&f.engine, "chat.list", json!({}));
        chats["chats"].as_array().unwrap().iter().find(|c| c["session"] == name.as_str()).unwrap()["state"].as_str().unwrap().to_string()
    };
    ok(&f.engine, "chat.write", json!({"session": name, "text": "first"}));
    assert_eq!(state(), "working");
    // The load says so on a thread of its own: stopped before it has, the chat holds no call.
    wait_until("the load to show", || kinds(&ok(&f.engine, "chat.get", json!({"session": name}))).contains(&"call"));
    ok(&f.engine, "chat.stop", json!({"session": name}));
    assert_ne!(state(), "working", "stopped at once, the model still loading");
    let page = ok(&f.engine, "chat.get", json!({"session": name}));
    assert_eq!(kinds(&page), ["user", "call", "note", "done"], "{page}");
    assert!(matches!(&relay_chat::rows(&read(&page), "")[1], relay_chat::Row::Work(work) if work.label() == "Stopped: loading Qwen3.5 4B"), "{:?}", relay_chat::rows(&read(&page), ""));

    ok(&f.engine, "chat.write", json!({"session": name, "text": "second"}));
    wait_until_within("the answer to what was written after", Duration::from_secs(20), || state() == "idle");
    assert_eq!(f.kept("args.log").len(), 1, "one agent, for the second message: {}", ok(&f.engine, "chat.get", json!({"session": name})));
    let heard = f.kept("heard.log");
    let told: Vec<&str> = heard.iter().filter(|line| line["type"] == "user").map(|line| line["message"]["content"].as_str().unwrap()).collect();
    assert!(told.len() == 1 && told[0].ends_with("My message:]\nsecond"), "{told:?}");
    ok(&f.engine, "thread.pick", json!({}));
}

/// What a local model may not change alone it proposes, as in a thread: the chat asks, the
/// person answers there, and the model hears the answer before their next words.
#[test]
fn a_local_models_proposal_is_asked_and_answered_in_its_chat() {
    let f = fixture();
    local_model(&f);
    let account = ok(&f.engine, "money.account.add", json!({"name": "Chequing", "type": "CHEQUING", "opening_balance": 100_000}));
    let lists = ok(&f.engine, "money.lists", json!({}));
    let category = lists["categories"].as_array().unwrap().iter().find(|c| c["name"] == "Groceries").unwrap().clone();
    let entry = ok(&f.engine, "money.tx.add", json!({"type": "EXPENSE", "amount": 4_250, "date": "2026-10-05", "account_id": account["id"], "category_id": category["id"], "note": "Metro"}));
    let runtime = tokio::runtime::Runtime::new().unwrap();
    let server = runtime.block_on(relay_core::socket::SocketServer::start_in(f.engine.clone(), f.root.join("run"))).unwrap();
    let agent = f.root.join("agent");
    std::fs::write(agent.join("sock"), server.path.display().to_string()).unwrap();
    std::fs::write(agent.join("calls.json"), json!([
        ["thread.propose", {"action": {"money.tx.delete": [{"id": entry["id"]}]}, "why": "Logged twice"}],
        // Its door answers a thread's ops and nothing of a session's.
        ["session.list", {}],
    ]).to_string()).unwrap();

    let session = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude", "model": "qwen35-4b"}));
    let name = session["name"].as_str().unwrap().to_string();
    let chat = || {
        let chats = ok(&f.engine, "chat.list", json!({}));
        chats["chats"].as_array().unwrap().iter().find(|c| c["session"] == name.as_str()).unwrap().clone()
    };
    ok(&f.engine, "chat.write", json!({"session": name, "text": "delete the Metro entry"}));
    wait_until("the proposal asked in the chat", || chat()["state"] == "idle" && chat()["asks"] == 1);
    let answers = f.kept("answers.log");
    assert_eq!((&answers[0]["ok"], &answers[1]["ok"]), (&json!(true), &json!(false)), "{answers:?}");
    let proposal = answers[0]["result"]["id"].as_i64().unwrap();
    let page = ok(&f.engine, "chat.get", json!({"session": name}));
    let ask = page["events"].as_array().unwrap().iter().map(|e| &e["event"]).find(|e| e["t"] == "ask").expect("an ask").clone();
    assert_eq!((&ask["id"], &ask["source"], &ask["reason"]), (&json!(format!("proposal-{proposal}")), &json!("proposal"), &json!("Logged twice")), "{ask}");
    assert!(ask["title"].as_str().unwrap().contains("Metro"), "{ask}");

    // Asked in another chat it is no ask of that chat's; in its own, a yes applies it.
    let refused = call(&f.engine, "chat.answer", json!({"session": f.name, "ask": ask["id"], "allow": true}));
    assert_eq!(code(refused), "chat.ask_unknown");
    ok(&f.engine, "chat.answer", json!({"session": name, "ask": ask["id"], "allow": true}));
    assert_eq!(ok(&f.engine, "thread.proposal.get", json!({"id": proposal}))["status"], "approved");
    wait_until("the ask answered in the chat", || chat()["asks"] == 0);
    let page = ok(&f.engine, "chat.get", json!({"session": name}));
    assert_eq!(page["events"].as_array().unwrap().last().unwrap()["event"]["t"], "answered", "{page}");
    assert!(ok(&f.engine, "money.tx.list", json!({"today": "2026-10-07"}))["transactions"].as_array().unwrap().is_empty(), "the entry is gone");

    ok(&f.engine, "chat.write", json!({"session": name, "text": "thanks"}));
    wait_until("the next answer", || chat()["state"] == "idle" && f.kept("heard.log").iter().filter(|line| line["type"] == "user").count() == 2);
    let heard = f.kept("heard.log");
    let told = heard.iter().filter(|line| line["type"] == "user").nth(1).unwrap()["message"]["content"].as_str().unwrap().to_string();
    assert!(told.starts_with(&format!("[Relay: the person approved proposal {proposal} (")) && told.ends_with("\n\nthanks"), "{told}");
    ok(&f.engine, "thread.pick", json!({}));
    drop(server);
}

/// A chat on a model of this PC: the message is kept at once and the model loads behind it, the
/// agent is Claude Code with a small model's prompt and tools at the model's own address, the
/// person's data is put before their first words, and the agent closes with the model's server.
#[test]
fn a_chat_on_a_model_of_this_pc_loads_it_first_and_runs_as_a_threads_agent_does() {
    let f = fixture();
    local_model(&f);
    // What Settings shows of it: the file's size where it is here, and where a missing one goes.
    let models = ok(&f.engine, "thread.models", json!({}));
    let sizes: Vec<(&str, Option<u64>)> = models["models"].as_array().unwrap().iter().map(|m| (m["id"].as_str().unwrap(), m["bytes"].as_u64())).collect();
    assert_eq!(sizes, [("bonsai25-27b", None), ("qwen35-9b", None), ("qwen35-4b", Some(8))]);
    assert_eq!(models["dir"], json!(f.root.join("models")));
    let home = ok(&f.engine, "project.home", json!({}));
    let session = ok(&f.engine, "session.create", json!({"project_id": home["id"], "provider": "claude", "model": "qwen35-4b"}));
    let name = session["name"].as_str().unwrap().to_string();
    let state = || {
        let chats = ok(&f.engine, "chat.list", json!({}));
        chats["chats"].as_array().unwrap().iter().find(|c| c["session"] == name.as_str()).unwrap()["state"].as_str().unwrap().to_string()
    };
    let page = || ok(&f.engine, "chat.get", json!({"session": name}));
    // Written: kept and working before any model has loaded.
    let written = ok(&f.engine, "chat.write", json!({"session": name, "text": "hello there"}));
    assert_eq!((written["chat"]["state"].as_str(), written["seq"].as_i64()), (Some("working"), Some(1)), "{written}");
    wait_until("the local chat's first answer", || state() == "idle");
    let first = page();
    assert_eq!(kinds(&first), ["user", "call", "output", "text", "note", "done"], "{first}");
    assert_eq!(first["events"][4]["event"], json!({"t": "note", "kind": "local", "text": "Answered in under a second \u{b7} Nothing left this PC"}));
    assert_eq!((&first["events"][1]["event"]["name"], &first["events"][1]["event"]["summary"]), (&json!("relay.load"), &json!("Qwen3.5 4B")), "{first}");
    let rows = relay_chat::rows(&read(&first), "");
    assert!(matches!(&rows[1], relay_chat::Row::Work(work) if work.label() == "Loaded Qwen3.5 4B on this PC"), "{rows:?}");

    // What it was started with: a small model's prompt and Relay's tools alone, nothing of a session.
    let args: Vec<String> = serde_json::from_value(f.kept("args.log").remove(0)).unwrap();
    let after = |flag: &str| args.iter().skip_while(|arg| *arg != flag).nth(1).cloned().unwrap_or_default();
    assert!(after("--system-prompt").starts_with("You are the assistant in Relay Threads") && after("--tools").is_empty() && after("--model") == "qwen35-4b", "{args:?}");
    assert!(!args.iter().any(|arg| arg == "--append-system-prompt-file" || arg == "--settings"), "{args:?}");
    let env = f.kept("env.log").remove(0);
    assert_eq!(env["RELAY_MCP_OPS"].as_str().unwrap(), relay_core::threads::local_ops().join(","));
    assert!(env["RELAY_MCP_STYLE"].as_str().unwrap().contains("lean") && env["RELAY_SESSION"].is_null(), "{env}");
    assert!(env["ANTHROPIC_BASE_URL"].as_str().unwrap().starts_with("http://127.0.0.1:") && env["ANTHROPIC_MODEL"] == "qwen35-4b", "{env}");
    // Their data first, then their words; the chat keeps the words alone.
    let heard = f.kept("heard.log");
    let told = heard[0]["message"]["content"].as_str().unwrap();
    assert!(told.starts_with("[Relay attached my data as it is now") && told.ends_with("My message:]\nhello there"), "{told}");
    assert_eq!(first["events"][0]["event"]["text"], "hello there");

    // The next message goes to the agent that runs. A figure it did not read goes back to it once.
    ok(&f.engine, "chat.write", json!({"session": name, "text": "what did I spend on groceries"}));
    wait_until("the checked answer", || state() == "idle" && kinds(&page()).iter().filter(|kind| **kind == "done").count() == 2);
    let second = page();
    assert_eq!(kinds(&second)[6..], ["user", "text", "note", "text", "note", "done"], "{second}");
    assert_eq!((&second["events"][8]["event"]["kind"], &second["events"][10]["event"]["kind"]), (&json!("check"), &json!("local")), "{second}");
    let heard = f.kept("heard.log");
    assert_eq!(heard.iter().filter(|line| line["type"] == "user").count(), 3, "its two messages and the figures handed back: {heard:?}");
    assert_eq!(f.kept("args.log").len(), 1, "one agent for both");

    // The model's server stops: its agent goes with it, and the next message loads it again.
    ok(&f.engine, "thread.pick", json!({}));
    wait_until("the agent to close with its model", || state() == "asleep");
    let closed = page();
    assert_eq!(closed["events"].as_array().unwrap().last().unwrap()["event"], json!({"t": "ended", "why": "unloaded"}), "{closed}");
    ok(&f.engine, "chat.write", json!({"session": name, "text": "still there?"}));
    wait_until("the answer after loading again", || state() == "idle");
    assert_eq!(kinds(&page())[13..], ["user", "call", "output", "text", "note", "done"]);
    assert_eq!(f.kept("args.log").len(), 2, "a second agent, on the model loaded again");
    ok(&f.engine, "thread.pick", json!({}));
}

/// A note handed to a chat: its items are the chat's plan before its agent reads a word, and
/// the note says which of them the plan has done, however the agent spaced their words.
#[test]
fn a_note_handed_to_a_chat_becomes_its_plan_and_ticks_as_the_plan_does() {
    let f = fixture();
    let note = ok(&f.engine, "notes.create", json!({"project_id": 1, "title": "Window fixes",
        "body": "1. The side list jumps when a chat ends\n![Image 1](/p/.relay/notes/images/a.png)\n\n2. Trim the popup\n\n3. Monitor says 5.0 GB\n"}));
    let id = note["id"].as_i64().unwrap();
    let handed = ok(&f.engine, "notes.hand", json!({"note_id": id, "session": f.name}));
    assert_eq!(handed["items"], 3);
    let text = handed["text"].as_str().unwrap();
    assert!(text.starts_with("Window fixes: a note of mine with 3 things to do") && text.contains("   Picture: /p/.relay/notes/images/a.png"), "{text}");
    let plan = ok(&f.engine, "chat.plan.get", json!({"session": f.name}));
    let steps: Vec<&str> = plan["steps"].as_array().unwrap().iter().map(|step| step["text"].as_str().unwrap()).collect();
    assert_eq!(steps, ["The side list jumps when a chat ends", "Trim the popup", "Monitor says 5.0 GB"]);
    let hands = || ok(&f.engine, "notes.hands", json!({"project_id": 1}))["hands"].clone();
    assert_eq!(hands(), json!([{"note_id": id, "session": f.name, "handed_at": hands()[0]["handed_at"], "items": steps, "done": [], "doing": null}]));

    // The agent works through it, with a step of its own, and writes one step a little differently.
    common::ok_as(&f.engine, Actor::agent(&f.name), "chat.plan", json!({"steps": [
        {"text": "The side list jumps when a chat ends", "state": "done"},
        {"text": "Read how the popup is sized", "state": "done"},
        {"text": "trim the  popup.", "state": "done"},
        {"text": "Monitor says 5.0 GB", "state": "doing"},
    ]}));
    assert_eq!(hands()[0]["done"], json!(["The side list jumps when a chat ends", "Trim the popup"]));
    assert_eq!(hands()[0]["doing"], "Monitor says 5.0 GB");

    // Only the person hands a note over, to a chat of its project, and not an empty one.
    let refused = common::call_as(&f.engine, Actor::agent(&f.name), "notes.hand", json!({"note_id": id, "session": f.name}));
    assert!(common::err(&refused).code.starts_with("actor."), "{refused:?}");
    let empty = ok(&f.engine, "notes.create", json!({"project_id": 1, "body": "\n"}))["id"].as_i64().unwrap();
    assert_eq!(common::err(&common::call(&f.engine, "notes.hand", json!({"note_id": empty, "session": f.name}))).code, "notes.hand");
    // A deleted note is no longer listed as handed.
    ok(&f.engine, "notes.delete", json!({"note_id": id}));
    assert_eq!(hands(), json!([]));
}

/// The person names a chat: the name holds whatever is written in it next, a chat with nothing
/// in it can be named too, and closing its session takes it off the list.
#[test]
fn a_chat_is_named_by_the_person_and_closed_with_its_session() {
    let mut f = fixture();
    ok(&f.engine, "chat.write", json!({"session": f.name, "text": "Do the job"}));
    let named = ok(&f.engine, "chat.rename", json!({"session": f.name, "title": "  Push check,\n the apps  "}));
    assert_eq!(named["chat"]["title"], "Push check, the apps");
    wait_until("the name to be told", || std::iter::from_fn(|| f.events.try_recv().ok()).any(|event| event.ev == "chat.changed" && event.payload["chat"]["title"] == "Push check, the apps"));
    ok(&f.engine, "chat.write", json!({"session": f.name, "text": "And another thing"}));
    let title_of = |name: &str| ok(&f.engine, "chat.list", json!({}))["chats"].as_array().unwrap().iter().find(|chat| chat["session"] == name).map(|chat| chat["title"].clone());
    assert_eq!(title_of(&f.name), Some(json!("Push check, the apps")));
    // One with nothing in it yet, and its first words do not rename it.
    let fresh = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude"}))["name"].as_str().unwrap().to_string();
    assert_eq!(title_of(&fresh), Some(json!("New chat")), "its session's name is no title");
    ok(&f.engine, "chat.rename", json!({"session": fresh, "title": "Later"}));
    assert_eq!(ok(&f.engine, "chat.list", json!({}))["chats"].as_array().unwrap().iter().find(|chat| chat["session"] == fresh.as_str()).map(|chat| (chat["title"].clone(), chat["state"].clone())), Some((json!("Later"), json!("new"))));
    // No name, and not an agent's to give.
    assert_eq!(common::err(&common::call(&f.engine, "chat.rename", json!({"session": f.name, "title": " \n "}))).code, "chat.title");
    let refused = common::call_as(&f.engine, Actor::agent(&f.name), "chat.rename", json!({"session": f.name, "title": "Mine"}));
    assert!(common::err(&refused).code.starts_with("actor."), "{refused:?}");
    // Closed, it is no chat any more.
    ok(&f.engine, "session.close", json!({"session": fresh}));
    assert_eq!(title_of(&fresh), None);
}

/// What a chat came to is found by the next one, once it is closed and forgotten: by its project's
/// agents and the person, and by nobody else.
#[test]
fn what_a_closed_chat_did_is_found_by_the_next_one() {
    let f = fixture();
    f.write("Say hello to the minimap and tell me in a line how the compass came out");
    f.wait_state("idle");
    ok(&f.engine, "chat.rename", json!({"session": f.name, "title": "The minimap"}));
    let past = |actor: Actor, query: &str| call_as(&f.engine, actor, "past.search", json!({"query": query}));
    wait_until("the turn to be kept", || past(Actor::User, "minimap").result.is_some_and(|found| found["kept"] == 1));
    let next = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude"}))["name"].as_str().unwrap().to_string();
    ok(&f.engine, "session.close", json!({"session": f.name, "discard_changes": true}));
    wait_until("the chat to be forgotten", || relay_core::chat::with_db(&f.engine, |db| db.kept(f.id)).unwrap().is_none());

    let found = past(Actor::agent(&next), "how did the compasses come out?").into_result().unwrap();
    assert_eq!((found["hits"][0]["said"].as_str(), found["hits"][0]["session"].as_str()), (Some("Two words."), Some(f.name.as_str())), "{found}");
    let id = &found["hits"][0]["id"];
    let whole = call_as(&f.engine, Actor::agent(&next), "past.get", json!({"id": id})).into_result().unwrap();
    assert!(whole["asked"].as_str().unwrap().starts_with("Say hello to the minimap"), "{whole}");
    assert!(relay_core::past::words("past.get", &whole).unwrap().contains("\n\nCame to: Two words."));
    // Another project's agent is told of none of it, and names no project but its own.
    let elsewhere = f.root.join("ws/other");
    committed_repo(&elsewhere, &[("README.md", "hi\n")]);
    let other = ok(&f.engine, "project.add", json!({"workspace_id": 1, "path": elsewhere}))["id"].as_i64().unwrap();
    let stranger = ok(&f.engine, "session.create", json!({"project_id": other, "provider": "claude"}))["name"].as_str().unwrap().to_string();
    assert_eq!(past(Actor::agent(&stranger), "compass").into_result().unwrap(), json!({"answers": [], "hits": [], "kept": 0}));
    assert_eq!(code(call_as(&f.engine, Actor::agent(&stranger), "past.get", json!({"id": id}))), "past.not_found");
    assert_eq!(code(call_as(&f.engine, Actor::agent(&stranger), "past.search", json!({"query": "compass", "project_id": 1}))), "actor.scope");
}

/// What the person chose in one chat is handed to the next one it bears on, after their own words and
/// not shown as theirs, whether that chat's agent runs or its checkout is still being made; and the person sees
/// what is kept and drops it.
#[test]
fn what_the_person_chose_reaches_the_next_chat_it_bears_on() {
    let f = fixture();
    let ask = call_as(&f.engine, Actor::agent(&f.name), "ask.question", json!({"question": "Which compass for the minimap?", "options": ["Round", "A strip"]})).into_result().unwrap();
    ok(&f.engine, "ask.answer", json!({"ask_id": ask["id"], "choice": 2, "note": "round hides the enemies"}));
    let kept = || ok(&f.engine, "past.answers", json!({"project_id": 1}))["answers"].clone();
    wait_until("the answer to be kept", || kept().as_array().is_some_and(|all| all.len() == 1));
    assert_eq!(kept()[0]["said"], "Chose \"A strip\" over \"Round\". \"round hides the enemies\"");

    let words = "Make the compass of the minimap smaller";
    let next = |later: bool| {
        let name = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude", "later": later}))["name"].as_str().unwrap().to_string();
        let before = f.kept("heard.log").len();
        ok(&f.engine, "chat.write", json!({"session": name, "text": words}));
        wait_until("its agent to hear it", || f.kept("heard.log").len() > before);
        let heard = f.kept("heard.log")[before]["message"]["content"].as_str().unwrap().to_string();
        let shown = ok(&f.engine, "chat.get", json!({"session": name}))["events"][0]["event"]["text"].clone();
        assert_eq!(shown, words, "the chat shows what the person wrote");
        heard
    };
    for later in [false, true] {
        let heard = next(later);
        assert!(heard.starts_with(&format!("{words}\n\n[Relay: from this project's past")) && heard.ends_with("asked \"Which compass for the minimap?\": Chose \"A strip\" over \"Round\". \"round hides the enemies\"]"), "{heard}");
    }
    // An agent reads them and drops none; the person drops one, and no chat hears of it again.
    let id = kept()[0]["id"].clone();
    assert!(common::err(&call_as(&f.engine, Actor::agent(&f.name), "past.answer.drop", json!({"id": id}))).code.starts_with("actor."));
    ok(&f.engine, "past.answer.drop", json!({"id": id}));
    assert_eq!(kept(), json!([]));
    assert_eq!(next(false), words);
}

/// A chat whose checkout is made after its `session.create` answers: what is written meanwhile is
/// shown at once and handed to the one agent that starts once the checkout is there.
#[test]
fn a_chat_takes_its_first_words_before_its_checkout_is_made() {
    let f = fixture();
    // The thread making the checkout waits here, at its hooks, as long as this is held.
    let held = relay_core::hooks::writes();
    let session = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude", "worktree": "new", "later": true}));
    let (name, worktree) = (session["name"].as_str().unwrap().to_string(), session["worktree"].as_str().unwrap().to_string());
    assert!(worktree.ends_with(&format!(".relay/worktrees/{name}")), "{session}");
    let state = || state_of(&f.engine, &name);
    assert_eq!(state(), "new");
    let written = ok(&f.engine, "chat.write", json!({"session": name, "text": "first"}));
    assert_eq!((written["seq"].as_i64(), written["chat"]["state"].as_str(), written["chat"]["title"].as_str()), (Some(1), Some("working"), Some("first")));
    ok(&f.engine, "chat.write", json!({"session": name, "text": "second"}));
    let page = ok(&f.engine, "chat.get", json!({"session": name}));
    assert_eq!(kinds(&page), ["user", "call", "user"], "{page}");
    assert!(matches!(&relay_chat::rows(&read(&page), "")[1], relay_chat::Row::Work(work) if work.label() == "Making its checkout"), "{:?}", relay_chat::rows(&read(&page), ""));
    // Closed now, a checkout would be made that nobody removes.
    assert_eq!(code(call(&f.engine, "session.close", json!({"session": name}))), "session.checkout_making");
    drop(held);

    wait_until_within("the answer", Duration::from_secs(20), || state() == "idle");
    assert!(Path::new(&worktree).join("README.md").is_file());
    let page = ok(&f.engine, "chat.get", json!({"session": name}));
    assert_eq!(kinds(&page)[..4], ["user", "call", "user", "output"], "{page}");
    assert!(kinds(&page).contains(&"text"), "{page}");
    let heard = f.kept("heard.log");
    let told: Vec<&str> = heard.iter().filter(|line| line["type"] == "user").map(|line| line["message"]["content"].as_str().unwrap()).collect();
    assert_eq!(told, ["first\n\nsecond"], "both, to the one agent");
    assert_eq!(f.kept("args.log").len(), 1);
    ok(&f.engine, "session.close", json!({"session": name, "discard_changes": true}));
    assert!(!Path::new(&worktree).exists());

    // A checkout that is not there when the first words come (the engine stopped before it was
    // made) is made then.
    let session = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude", "worktree": "new", "later": true}));
    let (name, worktree) = (session["name"].as_str().unwrap().to_string(), session["worktree"].as_str().unwrap().to_string());
    wait_until("its checkout", || Path::new(&worktree).join("README.md").is_file());
    std::thread::sleep(Duration::from_millis(200));
    let removed = std::process::Command::new("git").args(["-C", &f.root.join("ws/app").display().to_string(), "worktree", "remove", "--force", &worktree]).status().unwrap();
    assert!(removed.success() && !Path::new(&worktree).exists());
    ok(&f.engine, "chat.write", json!({"session": name, "text": "third"}));
    wait_until_within("the answer", Duration::from_secs(20), || state_of(&f.engine, &name) == "idle");
    assert!(Path::new(&worktree).join("README.md").is_file());
}

/// The checkout could not be made: what the person wrote meanwhile stands in the chat as said, so
/// the agent that starts on their next message reads it too.
#[test]
fn words_that_reached_no_agent_go_with_the_next_ones() {
    let f = fixture();
    let hooks = f.root.join("ws/app/.relay/hooks");
    let held = relay_core::hooks::writes();
    let name = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude", "worktree": "new", "later": true}))["name"].as_str().unwrap().to_string();
    ok(&f.engine, "chat.write", json!({"session": name, "text": "Fix the login page"}));
    // Its hooks cannot be written there: the checkout fails.
    let aside = f.root.join("hooks-aside");
    std::fs::rename(&hooks, &aside).unwrap();
    std::fs::write(&hooks, "").unwrap();
    drop(held);
    wait_until_within("the failure", Duration::from_secs(20), || kinds(&ok(&f.engine, "chat.get", json!({"session": name}))).contains(&"done"));
    std::fs::remove_file(&hooks).unwrap();
    std::fs::rename(&aside, &hooks).unwrap();

    ok(&f.engine, "chat.write", json!({"session": name, "text": "try again"}));
    let told = || f.kept("heard.log").iter().filter(|line| line["type"] == "user").map(|line| line["message"]["content"].as_str().unwrap().to_string()).collect::<Vec<_>>();
    wait_until_within("the words", Duration::from_secs(20), || !told().is_empty());
    let first = told().remove(0);
    assert!(first.contains("Fix the login page") && first.ends_with("try again"), "{first}");
    wait_until_within("the answer", Duration::from_secs(20), || state_of(&f.engine, &name) == "idle");
    ok(&f.engine, "chat.write", json!({"session": name, "text": "thanks"}));
    wait_until("the thanks", || told().len() == 2);
    assert_eq!(told()[1], "thanks", "once");
}

/// Claude deletes its logs after a while, and a start that resumes one of them leaves at once: the
/// chat goes on with an agent that starts anew, told how the chat ended, not one that dies on
/// every message.
#[test]
fn a_chat_whose_conversation_claude_forgot_goes_on() {
    let mut f = fixture();
    let told = |f: &Fixture| f.kept("heard.log").iter().filter(|line| line["type"] == "user").map(|line| line["message"]["content"].as_str().unwrap().to_string()).collect::<Vec<_>>();
    f.write("Fix the login page");
    f.wait_state("idle");
    assert_eq!(f.session()["provider_ref"], Value::Null, "the stand-in names none for these words");
    f.engine.store.lock().execute("UPDATE sessions SET provider_ref='00000000-0000-4000-8000-000000000001' WHERE name=?1", [&f.name]).unwrap();
    ok(&f.engine, "session.park", json!({"session": f.name}));
    f.wait_for("the close said", |event| matches!(event, Event::Ended { .. }));

    std::fs::write(f.root.join("agent/forgot"), "").unwrap();
    ok(&f.engine, "chat.write", json!({"session": f.name, "text": "go on"}));
    wait_until("the new agent's answer", || told(&f).len() == 2 && f.state() == "idle");
    let last = told(&f).pop().unwrap();
    assert!(last.contains("They: Fix the login page") && last.contains("You: Two words.") && last.ends_with("go on"), "{last}");
    assert_eq!(f.kept("args.log").iter().map(|args| args.as_array().unwrap().iter().any(|arg| arg == "--resume")).collect::<Vec<_>>(), [false, true, false]);
    let page = ok(&f.engine, "chat.get", json!({"session": f.name}));
    assert!(kinds(&page).ends_with(&["user", "note", "text", "done"]), "{:?}", kinds(&page));
}

fn state_of(engine: &Engine, name: &str) -> String {
    ok(engine, "chat.list", json!({}))["chats"].as_array().unwrap().iter().find(|c| c["session"] == name).unwrap()["state"].as_str().unwrap().to_string()
}

/// A note moves to another project: the one it leaves is told it is gone, the one it joins that
/// it is there, and the chat it was handed to still says what it did of it.
#[test]
fn a_note_moves_to_another_project_and_back() {
    let mut f = fixture();
    let other = f.root.join("ws/site");
    committed_repo(&other, &[("README.md", "hi\n")]);
    let to = ok(&f.engine, "project.add", json!({"workspace_id": 1, "path": other}))["id"].as_i64().unwrap();
    let id = ok(&f.engine, "notes.create", json!({"project_id": 1, "title": "Fixes", "body": "1. Trim the popup\n", "pinned": true}))["id"].as_i64().unwrap();
    ok(&f.engine, "notes.hand", json!({"note_id": id, "session": f.name}));
    while f.events.try_recv().is_ok() {}
    let moved = ok(&f.engine, "notes.move", json!({"note_id": id, "project_id": to}));
    assert_eq!((moved["project_id"].as_i64(), moved["pinned"].as_bool(), moved["body"].as_str()), (Some(to), Some(true), Some("1. Trim the popup\n")));
    let told: Vec<(String, Option<i64>)> = std::iter::from_fn(|| f.events.try_recv().ok()).filter(|event| event.ev.starts_with("notes.")).map(|event| (event.ev.clone(), event.project_id)).collect();
    assert_eq!(told, [("notes.deleted".to_string(), Some(1)), ("notes.changed".to_string(), Some(to))]);
    let titles = |project: i64| ok(&f.engine, "notes.list", json!({"project_id": project}))["notes"].as_array().unwrap().iter().map(|note| note["id"].as_i64().unwrap()).collect::<Vec<_>>();
    assert_eq!((titles(1), titles(to)), (vec![], vec![id]));
    assert_eq!(ok(&f.engine, "notes.hands", json!({"project_id": to}))["hands"][0]["session"], f.name.as_str());
    // Only the person moves one, never a project's standing note, and not to a project that is not there.
    let refused = common::call_as(&f.engine, Actor::agent(&f.name), "notes.move", json!({"note_id": id, "project_id": 1}));
    assert!(common::err(&refused).code.starts_with("actor."), "{refused:?}");
    ok(&f.engine, "notes.append", json!({"project_id": 1, "text": "Keep the list short."}));
    let standing = titles(1)[0];
    assert_eq!(common::err(&common::call(&f.engine, "notes.move", json!({"note_id": standing, "project_id": to}))).code, "notes.move");
    assert_eq!(common::err(&common::call(&f.engine, "notes.move", json!({"note_id": id, "project_id": 99}))).kind, relay_bus::error::ErrorKind::NotFound);
    // Moved where it is already, nothing is written.
    assert_eq!(ok(&f.engine, "notes.move", json!({"note_id": id, "project_id": to}))["updated_at"], moved["updated_at"]);
    ok(&f.engine, "notes.move", json!({"note_id": id, "project_id": 1}));
    assert_eq!((titles(1).contains(&id), titles(to)), (true, vec![]));
}

/// A job split over chats: the parts start on the person's yes, one that comes after others from
/// their work, and the chat that split it is told once, with everything joined.
#[test]
fn a_job_is_split_over_chats_and_comes_back_joined() {
    let f = fixture();
    let me = || Actor::agent(&f.name);
    f.write("hello");
    f.wait_state("idle");
    let own = PathBuf::from(f.session()["worktree"].as_str().unwrap());
    let part = |text: &str, file: &str, after: Value| json!({"text": text, "brief": format!("stall: {text}, in {file}."), "files": [file], "after": after});
    let split = |parts: Value| call_as(&f.engine, me(), "chat.split", json!({"parts": parts}));
    let open = || ok(&f.engine, "ask.list", json!({"project_id": 1}))["asks"].as_array().unwrap().clone();

    // Refused before anyone is asked: a shared file, work a part's checkout would not have.
    assert_eq!(code(split(json!([part("One", "a.txt", json!([])), part("Two", "a.txt", json!([]))]))), "chat.split_shares");
    std::fs::write(own.join("README.md"), "changed\n").unwrap();
    assert_eq!(code(split(json!([part("One", "a.txt", json!([])), part("Two", "b.txt", json!([]))]))), "chat.split_uncommitted");
    common::git(&own, &["commit", "--no-verify", "-qam", "What the parts need"]);
    assert!(open().is_empty());

    // Split again before the answer, the second question takes the place of the first. Not now: the
    // chat is told, and nothing starts.
    let first = common::ok_as(&f.engine, me(), "chat.split", json!({"parts": [part("One", "a.txt", json!([])), part("Two", "b.txt", json!([]))]}));
    let second = common::ok_as(&f.engine, me(), "chat.split", json!({"parts": [part("One", "a.txt", json!([])), part("Two", "b.txt", json!([]))]}));
    assert_eq!(open().iter().map(|ask| ask["id"].clone()).collect::<Vec<_>>(), [second["ask_id"].clone()], "{first}");
    ok(&f.engine, "ask.answer", json!({"ask_id": second["ask_id"], "choice": 2}));
    wait_until("the chat to hear the no", || f.kept("heard.log").iter().any(|heard| heard["message"]["content"].as_str().is_some_and(|text| text.contains("Not now"))));
    f.wait_state("idle");
    assert_eq!(ok(&f.engine, "chat.list", json!({}))["chats"].as_array().unwrap().len(), 1);

    let parts = json!([part("Write a", "a.txt", json!([])), part("Write b", "b.txt", json!([])), part("Use both", "c.txt", json!([1, 2]))]);
    let asked = common::ok_as(&f.engine, me(), "chat.split", json!({"parts": parts}));
    assert_eq!(asked["notes"], json!(["not there yet, so taken as new: a.txt, b.txt, c.txt"]));
    let ask = &open()[0];
    assert_eq!(ask["options"], json!(["Start the 3 chats", "Not now"]));
    assert!(ask["detail"].as_str().unwrap().starts_with("1. Write a: a.txt\n2. Write b: b.txt\n3. Use both, after 1 and 2: c.txt\n"), "{ask}");
    let before = f.kept("heard.log").len();
    ok(&f.engine, "ask.answer", json!({"ask_id": asked["ask_id"], "choice": 1, "note": "keep it short"}));

    let steps = || ok(&f.engine, "chat.plan.get", json!({"session": f.name}))["steps"].as_array().unwrap().clone();
    let chat_of = |n: usize| steps().get(n).and_then(|step| step["chat"].as_str().map(str::to_string));
    let started = |n: usize| {
        wait_until("the part's chat to work", || chat_of(n).is_some_and(|name| ok(&f.engine, "session.get", json!({"session": name}))["state"] == "running"));
        chat_of(n).unwrap()
    };
    let (a, b) = (started(0), started(1));
    wait_until("both parts to hear their brief", || f.kept("heard.log").len() >= before + 2);
    let heard = f.kept("heard.log");
    let brief = heard.iter().filter_map(|heard| heard["message"]["content"].as_str()).find(|text| text.starts_with("Write a\n\nstall")).unwrap();
    assert!(brief.contains("This is part 1 of 3 of the work ") && brief.contains("2 \"Write b\" (b.txt)") && brief.contains("keep it short"), "{brief}");
    assert!(!heard[before..].iter().any(|heard| heard["message"]["content"].as_str().is_some_and(|text| text.contains("The person answered"))), "a yes costs the asking chat no turn");
    assert_eq!(steps().iter().map(|step| step["state"].as_str().unwrap()).collect::<Vec<_>>(), ["doing", "doing", "todo"]);
    assert_eq!(chat_of(2), None, "it waits for the two");
    // They hold their files, begin at the asking chat's commit, and are no jobs of their own to split.
    let held = common::ok_as(&f.engine, me(), "chat.plan", json!({"steps": [{"text": "Touch a", "files": ["a.txt"]}]}));
    assert_eq!(held["held"], json!([{"file": "a.txt", "by": a}]));
    assert_eq!(held["steps"].as_array().unwrap().len(), 4, "a plan written again keeps the parts: {held}");
    common::ok_as(&f.engine, me(), "chat.plan", json!({"steps": []}));
    assert_eq!(code(call_as(&f.engine, Actor::agent(&a), "chat.split", json!({"parts": parts}))), "chat.split_part");
    assert_eq!(code(split(parts.clone())), "chat.split_going");

    // A part does its work, marks its plan done and ends its turn.
    let folder = |name: &str| PathBuf::from(ok(&f.engine, "session.get", json!({"session": name}))["worktree"].as_str().unwrap());
    let finish = |name: &str, file: &str| {
        let at = folder(name);
        assert_eq!(std::fs::read_to_string(at.join("README.md")).unwrap(), "changed\n");
        std::fs::write(at.join(file), "made\n").unwrap();
        common::git(&at, &["add", "-A"]);
        common::git(&at, &["commit", "--no-verify", "-qm", file]);
        common::ok_as(&f.engine, Actor::agent(name), "chat.plan", json!({"steps": [{"text": "All of it", "state": "done"}]}));
        ok(&f.engine, "chat.stop", json!({"session": name}));
        wait_until("the turn to end", || ok(&f.engine, "chat.tally", json!({"session": name}))["chat"]["state"] == "idle");
        ok(&f.engine, "chat.write", json!({"session": name, "text": "go on"}));
    };
    finish(&a, "a.txt");
    wait_until("the first part done", || steps()[0]["state"] == "done");
    assert_eq!(chat_of(2), None);
    finish(&b, "b.txt");
    let c = started(2);
    assert!(folder(&c).join("a.txt").exists() && folder(&c).join("b.txt").exists(), "it starts from the work of both");
    let quiet = f.kept("heard.log");
    assert!(!quiet.iter().any(|heard| heard["message"]["content"].as_str().is_some_and(|text| text.contains("parts are done"))));
    // Stopped before it read its brief, the stand-in would wait on for a stop that came already.
    wait_until("the last part to hear its brief", || f.kept("heard.log").iter().any(|heard| heard["message"]["content"].as_str().is_some_and(|text| text.starts_with("Use both"))));
    finish(&c, "c.txt");

    // The asking chat hears once, and one command brings it all in.
    let over = || f.kept("heard.log").iter().filter_map(|heard| heard["message"]["content"].as_str().map(str::to_string)).filter(|text| text.contains("All 3 parts are done")).collect::<Vec<_>>();
    wait_until("the asking chat to hear", || !over().is_empty());
    let told = over().remove(0);
    let commit = told.split("`git merge ").nth(1).and_then(|rest| rest.split('`').next()).expect("a commit to merge").to_string();
    common::git(&own, &["merge", "-q", &commit]);
    assert!(["a.txt", "b.txt", "c.txt"].iter().all(|file| own.join(file).exists()));
    assert!(told.contains(&format!("3. Use both ({c}): Two words.")), "{told}");
    assert!(steps().iter().all(|step| step["state"] == "done"));
    assert_eq!(relay_core::split::under_way(&f.engine, f.id), None);
}

/// A part that ends unfinished is told what is missing, then the chat that split the job is; what
/// that chat finishes itself counts, and so the job ends.
#[test]
fn a_part_that_cannot_go_on_comes_back_to_the_chat_that_split_the_job() {
    let f = fixture();
    let me = || Actor::agent(&f.name);
    f.write("hello");
    f.wait_state("idle");
    let part = |text: &str, file: &str| json!({"text": text, "brief": "In two words.", "files": [file]});
    let asked = common::ok_as(&f.engine, me(), "chat.split", json!({"parts": [part("Write a", "a.txt"), part("Write b", "b.txt")]}));
    ok(&f.engine, "ask.answer", json!({"ask_id": asked["ask_id"], "choice": 1}));
    let heard = |what: &str| f.kept("heard.log").iter().filter_map(|heard| heard["message"]["content"].as_str().map(str::to_string)).filter(|text| text.contains(what)).collect::<Vec<_>>();
    // Each agent says two words and ends: told once what is missing, it does the same.
    wait_until("both to be told what is missing", || heard("Your part reads as unfinished: 1 of the steps in your `plan` is not marked done").len() == 2);
    wait_until("the asking chat to hear of both", || heard("(\"Write a\") stopped unfinished").len() == 1 && heard("(\"Write b\") stopped unfinished").len() == 1);
    assert!(heard("Write a\") stopped")[0].contains("It said: \"Two words.\""), "{:?}", heard("stopped"));
    // It does one itself. The other's chat is closed: that is its too.
    common::ok_as(&f.engine, me(), "chat.plan", json!({"steps": [{"text": "Write a", "state": "done"}, {"text": "Write b"}]}));
    wait_until("the first counted done", || relay_core::split::under_way(&f.engine, f.id) == Some(1));
    let chats = ok(&f.engine, "chat.list", json!({}));
    let b = chats["chats"].as_array().unwrap().iter().find(|chat| chat["title"] == "Write b").unwrap()["session"].clone();
    ok(&f.engine, "session.close", json!({"session": b, "discard_changes": true}));
    wait_until("the asking chat to hear of the close", || heard("its chat was closed before it was done").len() == 1);
    common::ok_as(&f.engine, me(), "chat.plan", json!({"steps": [{"text": "Write a", "state": "done"}, {"text": "Write b", "state": "done"}]}));
    wait_until("the job to be over", || heard("All 2 parts are done and joined").len() == 1);
    assert_eq!(relay_core::split::under_way(&f.engine, f.id), None);
}

/// A chat that works in the project's own checkout has its parts work there too: nothing is joined.
#[test]
fn parts_of_a_chat_in_the_main_checkout_work_in_it() {
    let f = fixture();
    let own = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude", "worktree": "primary"}));
    let (own, folder) = (own["name"].as_str().unwrap().to_string(), own["worktree"].clone());
    ok(&f.engine, "chat.write", json!({"session": own, "text": "hello"}));
    let part = |text: &str, file: &str| json!({"text": text, "brief": "stall", "files": [file]});
    // What is not committed there is there for the parts as well.
    std::fs::write(Path::new(folder.as_str().unwrap()).join("README.md"), "changed\n").unwrap();
    let asked = common::ok_as(&f.engine, Actor::agent(&own), "chat.split", json!({"parts": [part("Write a", "a.txt"), part("Write b", "b.txt")]}));
    ok(&f.engine, "ask.answer", json!({"ask_id": asked["ask_id"], "choice": 1}));
    let chats = || ok(&f.engine, "chat.list", json!({}))["chats"].as_array().unwrap().iter().filter(|chat| chat["title"].as_str().is_some_and(|title| title.starts_with("Write"))).cloned().collect::<Vec<_>>();
    wait_until("both parts to hear their brief", || f.kept("heard.log").iter().filter(|heard| heard["message"]["content"].as_str().is_some_and(|text| text.starts_with("Write "))).count() == 2);
    assert!(chats().iter().all(|chat| chat["worktree"] == folder), "{:?}", chats());
    for chat in chats() {
        let name = chat["session"].as_str().unwrap();
        common::ok_as(&f.engine, Actor::agent(name), "chat.plan", json!({"steps": [{"text": "It", "state": "done"}]}));
        ok(&f.engine, "chat.stop", json!({"session": name}));
        wait_until("the turn to end", || ok(&f.engine, "chat.tally", json!({"session": name}))["chat"]["state"] == "idle");
        ok(&f.engine, "chat.write", json!({"session": name, "text": "go on"}));
    }
    wait_until("the asking chat to hear", || f.kept("heard.log").iter().any(|heard| heard["message"]["content"].as_str().is_some_and(|text| text.contains("All 2 parts are done, in this folder."))));
}
