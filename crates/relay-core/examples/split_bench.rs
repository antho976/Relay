//! What splitting a job over chats takes the engine (docs/perf/SPLIT-2026-12-21.md), on a clone of a
//! real repository with a stand-in for Claude Code that answers at once:
//! `cargo run --release -p relay-core --example split_bench [repository]`. Spends nothing.

use relay_bus::{Actor, Request};
use relay_core::engine::{Door, Engine};
use relay_core::{Instance, Store};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::{Duration, Instant};

const PARTS: usize = 4;

/// Reads a message, says a word, ends the turn. What it heard is kept beside it.
const AGENT: &str = r#"#!/usr/bin/env python3
import json, os, sys
here = os.path.dirname(os.path.abspath(__file__))
for raw in sys.stdin:
    heard = json.loads(raw)
    if heard.get("type") != "user":
        continue
    with open(os.path.join(here, "heard.log"), "a") as f:
        f.write(json.dumps(heard["message"]["content"]) + "\n")
    if "stay" in heard["message"]["content"]:
        continue
    print(json.dumps({"type": "assistant", "message": {"role": "assistant", "content": [{"type": "text", "text": "Done."}]}, "parent_tool_use_id": None}))
    print(json.dumps({"type": "result", "subtype": "success", "is_error": False, "duration_ms": 1, "num_turns": 1}), flush=True)
"#;

fn git(dir: &Path, args: &[&str]) -> String {
    let out = Command::new("git").arg("-C").arg(dir).args(args).output().expect("git runs");
    assert!(out.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&out.stderr));
    String::from_utf8_lossy(&out.stdout).trim().to_string()
}

fn until(what: &str, mut done: impl FnMut() -> bool) {
    let end = Instant::now() + Duration::from_secs(60);
    while !done() {
        assert!(Instant::now() < end, "timed out waiting for {what}");
        std::thread::sleep(Duration::from_millis(1));
    }
}

fn ms(from: Instant) -> f64 {
    from.elapsed().as_secs_f64() * 1000.0
}

fn main() {
    let source = std::env::args().nth(1).unwrap_or_else(|| ".".into());
    let tmp = tempfile::tempdir().expect("a folder");
    let root = std::fs::canonicalize(tmp.path()).expect("its path");
    let (ws, agent) = (root.join("ws"), root.join("agent"));
    std::fs::create_dir_all(&ws).expect("a workspace");
    std::fs::create_dir_all(&agent).expect("a folder");
    let repo = ws.join("app");
    git(&ws, &["clone", "-q", "--no-local", "--depth", "1", &format!("file://{}", std::fs::canonicalize(&source).expect("a repository").display()), "app"]);
    git(&repo, &["config", "user.name", "Bench"]);
    git(&repo, &["config", "user.email", "bench@example.com"]);
    let script = agent.join("claude");
    std::fs::write(&script, AGENT).expect("the stand-in");
    use std::os::unix::fs::PermissionsExt;
    std::fs::set_permissions(&script, std::fs::Permissions::from_mode(0o755)).expect("made to run");

    let engine = Engine::new(Instance::Test, Store::open(&root.join("relay.db"), false).expect("a store"));
    let ask = |actor: Actor, op: &str, payload: Value| engine.dispatch(Request::new(actor, op, payload), Door::InProcess).into_result().unwrap_or_else(|e| panic!("{op}: {} {}", e.code, e.message));
    let me = |op: &str, payload: Value| ask(Actor::User, op, payload);
    let workspace = me("workspace.create", json!({"path": ws}));
    let project = me("project.add", json!({"workspace_id": workspace["id"], "path": repo}));
    me("settings.set", json!({"path": "providers.claude.path", "value": script}));
    let heard = |what: &str| -> Vec<String> {
        std::fs::read_to_string(agent.join("heard.log")).unwrap_or_default().lines().filter_map(|line| serde_json::from_str::<String>(line).ok()).filter(|text| text.contains(what)).collect()
    };
    // One chat opened as the window opens it, to its agent at work: what each part is compared with.
    let at = Instant::now();
    let one = me("session.create", json!({"project_id": project["id"], "provider": "claude", "later": true}));
    me("chat.write", json!({"session": one["name"], "text": "One chat: stay"}));
    until("one chat", || !heard("One chat").is_empty());
    println!("one chat opened by hand, to its agent at work: {:.0} ms", ms(at));
    me("session.close", json!({"session": one["name"], "discard_changes": true}));
    let session = me("session.create", json!({"project_id": project["id"], "provider": "claude"}));
    let own = session["name"].as_str().expect("a name").to_string();
    me("chat.write", json!({"session": own, "text": "hello"}));
    let idle = |name: &str| me("chat.tally", json!({"session": name}))["chat"]["state"] == "idle";
    until("the first turn", || idle(&own));
    // git reads every file of a checkout made in the same second (`worktree::settle_index`).
    std::thread::sleep(Duration::from_secs(3));

    let parts: Vec<Value> = (1..=PARTS).map(|n| json!({"text": format!("Part number {n}"), "brief": "stay", "files": [format!("bench/{n}.txt")]})).collect();
    let at = Instant::now();
    let asked = ask(Actor::agent(&own), "chat.split", json!({"parts": parts}));
    println!("looked at and asked: {:.0} ms", ms(at));

    let at = Instant::now();
    me("ask.answer", json!({"ask_id": asked["ask_id"], "choice": 1}));
    until("the first part", || !heard("Part number").is_empty());
    let first = ms(at);
    until("every part", || heard("Part number").len() == PARTS);
    println!("from the yes: the first of {PARTS} agents at work after {first:.0} ms, all after {:.0} ms", ms(at));
    println!("{} characters told each beside its brief", heard("Part number")[0].split("[Relay: ").nth(1).map_or(0, |told| told.chars().count()));

    std::thread::sleep(Duration::from_secs(3));

    let chats: Vec<Value> = me("chat.list", json!({}))["chats"].as_array().expect("chats").iter().filter(|chat| chat["session"] != own.as_str()).cloned().collect();
    for (n, chat) in chats.iter().enumerate() {
        let (name, folder) = (chat["session"].as_str().expect("a name"), PathBuf::from(chat["worktree"].as_str().expect("a folder")));
        std::fs::create_dir_all(folder.join("bench")).expect("a folder");
        std::fs::write(folder.join(format!("bench/{n}.txt")), "made\n").expect("its work");
        git(&folder, &["add", "-A"]);
        git(&folder, &["commit", "--no-verify", "-qm", "Its work"]);
        ask(Actor::agent(name), "chat.plan", json!({"steps": [{"text": "It", "state": "done"}]}));
    }
    let mut at = Instant::now();
    for chat in &chats {
        // Its turn is still open: the words end it, as the model would.
        at = Instant::now();
        me("chat.write", json!({"session": chat["session"], "text": "end"}));
    }
    until("the asking chat to hear", || !heard("parts are done").is_empty());
    println!("from the last part's end to the asking chat told, joined: {:.0} ms", ms(at));
    println!("{} characters told to it, once", heard("parts are done")[0].chars().count());
}
