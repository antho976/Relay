//! `session.transcript`: an agent's conversation read from its provider's log, as the phone
//! draws a terminal agent. It points `CLAUDE_CONFIG_DIR` at a
//! temporary directory, so it is one of `alone.rs`.

use relay_bus::{Actor, Request};
use relay_core::engine::{Door, Engine};
use relay_core::{Instance, Store};
use serde_json::{json, Value};
use std::path::Path;
use std::process::Command;

fn ok(e: &Engine, actor: Actor, op: &str, payload: Value) -> Value {
    match e.dispatch(Request::new(actor, op, payload), Door::InProcess).into_result() {
        Ok(v) => v,
        Err(err) => panic!("{op} failed: {} {}", err.code, err.message),
    }
}

fn git(repo: &Path, args: &[&str]) {
    assert!(Command::new("git").arg("-C").arg(repo).args(args).status().unwrap().success(), "git {args:?}");
}

#[test]
fn a_claude_agent_reads_as_a_conversation_from_its_cursor_on() {
    reads_as_a_conversation(None);
}

/// A reading, not a check: what the first opening of a real session's log as a chat takes.
/// `RELAY_LOG_READING=<a .jsonl of Claude Code's> cargo test -p relay-core --test alone
/// a_real_log -- --ignored --nocapture`; readings are in `docs/perf/V5-WINDOW-2026-12-15.md`.
#[test]
#[ignore = "a reading: needs RELAY_LOG_READING"]
fn a_real_log_opens_as_a_chat() {
    let log = std::env::var("RELAY_LOG_READING").expect("RELAY_LOG_READING names a log");
    reads_as_a_conversation(Some(Path::new(&log)));
}

fn reads_as_a_conversation(real: Option<&Path>) {
    let _env = crate::alone();
    let tmp = tempfile::tempdir().unwrap();
    let root = std::fs::canonicalize(tmp.path()).unwrap();
    let config = root.join("claude");
    std::env::set_var("CLAUDE_CONFIG_DIR", &config);
    let repo = root.join("ws").join("app");
    std::fs::create_dir_all(&repo).unwrap();
    git(&repo, &["init", "-q", "-b", "main"]);
    git(&repo, &["-c", "user.email=t@t", "-c", "user.name=t", "commit", "-q", "--allow-empty", "-m", "init"]);
    let e = Engine::new(Instance::Test, Store::open(&root.join("store").join("store.db"), false).unwrap());
    ok(&e, Actor::User, "workspace.create", json!({"path": root.join("ws")}));
    ok(&e, Actor::User, "project.add", json!({"workspace_id": 1, "path": repo}));
    let s = ok(&e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude"}));
    let name = s["name"].as_str().unwrap().to_string();
    let worktree = s["worktree"].as_str().unwrap().to_string();

    // Before Claude Code's first hook names its conversation there is nothing to read.
    let none = ok(&e, Actor::User, "session.transcript", json!({"session": name}));
    assert_eq!(none["found"], false);
    assert_eq!(none["messages"], json!([]));

    ok(&e, Actor::agent(&name), "session.report", json!({"session": name, "kind": "session_start", "data": {"session_id": "c0ffee-1"}}));
    let slug: String = worktree.chars().map(|c| if c.is_ascii_alphanumeric() { c } else { '-' }).collect();
    let dir = config.join("projects").join(slug);
    std::fs::create_dir_all(&dir).unwrap();
    let log = dir.join("c0ffee-1.jsonl");
    if let Some(real) = real {
        std::os::unix::fs::symlink(real, &log).unwrap();
        let held = |what: &str| std::fs::read_to_string("/proc/self/status").unwrap().lines().find_map(|l| l.strip_prefix(what).map(|kb| kb.trim().trim_end_matches(" kB").parse::<u64>().unwrap() / 1024)).unwrap();
        let (before, start) = (held("VmRSS:"), std::time::Instant::now());
        let chat = ok(&e, Actor::User, "chat.get", json!({"session": name}));
        let first = start.elapsed();
        let again = std::time::Instant::now();
        ok(&e, Actor::User, "chat.get", json!({"session": name}));
        println!("log {} MiB: first open {:.2} s, {} events kept, {} in the page; again {:.0} ms; held {} MiB before, {} after, {} at most",
            std::fs::metadata(real).unwrap().len() / (1024 * 1024), first.as_secs_f64(), chat["chat"]["last_seq"], chat["events"].as_array().unwrap().len(),
            again.elapsed().as_secs_f64() * 1000., before, held("VmRSS:"), held("VmHWM:"));
        return;
    }
    let line = |v: Value| format!("{v}\n");
    std::fs::write(&log, [
        line(json!({"type": "user", "uuid": "u1", "timestamp": "2026-10-13T10:00:00Z", "message": {"role": "user", "content": "run the tests"}})),
        line(json!({"type": "assistant", "uuid": "a1", "message": {"content": [{"type": "tool_use", "id": "t1", "name": "Bash", "input": {"command": "cargo test"}}]}})),
    ].concat()).unwrap();

    let first = ok(&e, Actor::User, "session.transcript", json!({"session": name}));
    assert_eq!(first["found"], true);
    assert_eq!(first["messages"].as_array().unwrap().len(), 2);
    assert_eq!(first["messages"][1]["body"]["blocks"][0]["summary"], "cargo test");

    use std::io::Write;
    std::fs::OpenOptions::new().append(true).open(&log).unwrap().write_all(line(json!({
        "type": "user", "uuid": "r1", "message": {"content": [{"type": "tool_result", "tool_use_id": "t1", "content": "test result: ok"}]},
    })).as_bytes()).unwrap();
    let next = ok(&e, Actor::User, "session.transcript", json!({"session": name, "after": first["cursor"]}));
    assert_eq!(next["reset"], false);
    let messages = next["messages"].as_array().unwrap();
    assert_eq!(messages.len(), 1);
    assert_eq!(messages[0]["role"], "tool");
    assert_eq!(messages[0]["body"]["text"], "test result: ok");

    // Scrolling back from the first answer: the page older than it (none here), never both ways.
    let back = ok(&e, Actor::User, "session.transcript", json!({"session": name, "before": first["before"]}));
    assert_eq!((back["messages"].as_array().unwrap().len(), back["older"].as_bool()), (0, Some(false)));
    let both = e.dispatch(Request::new(Actor::User, "session.transcript", json!({"session": name, "after": first["cursor"], "before": first["before"]})), Door::InProcess).into_result();
    assert_eq!(both.unwrap_err().code, "session.transcript_cursor");

    // Another agent may not read it.
    let other = ok(&e, Actor::User, "session.create", json!({"project_id": 1, "provider": "codex"}))["name"].as_str().unwrap().to_string();
    let refused = e.dispatch(Request::new(Actor::agent(&other), "session.transcript", json!({"session": name})), Door::InProcess).into_result();
    assert!(refused.is_err(), "{refused:?}");

    // The same log is the session's chat (docs/V5.md): a session that only ever ran in a
    // terminal is listed, and opens on what was said there.
    let listed = |e: &Engine| ok(e, Actor::User, "chat.list", json!({"project_id": 1}))["chats"].as_array().unwrap().iter().find(|c| c["session"] == name.as_str()).cloned().unwrap();
    assert_eq!(listed(&e)["last_seq"], 0);
    let kinds = |page: &Value| page["events"].as_array().unwrap().iter().map(|e| e["event"]["t"].as_str().unwrap().to_string()).collect::<Vec<_>>();
    let chat = ok(&e, Actor::User, "chat.get", json!({"session": name}));
    // No agent runs for it: what the log read ends, with no row, rather than reading as "Working" for good.
    assert_eq!(kinds(&chat), ["user", "call", "output", "ended"]);
    assert_eq!((chat["events"][0]["event"]["text"].as_str(), chat["events"][0]["at"].as_str()), (Some("run the tests"), Some("2026-10-13T10:00:00.000000000Z")));
    assert_eq!((chat["chat"]["title"].as_str(), listed(&e)["state"].as_str()), (Some("run the tests"), Some("asleep")));
    // Read once: opening it again adds nothing, and what the terminal writes next is added alone.
    assert_eq!(kinds(&ok(&e, Actor::User, "chat.get", json!({"session": name}))).len(), 4);
    let later = jiff::Timestamp::now().to_string();
    std::fs::OpenOptions::new().append(true).open(&log).unwrap().write_all(line(json!({
        "type": "assistant", "uuid": "a2", "timestamp": later, "message": {"content": [{"type": "text", "text": "All 12 pass."}]},
    })).as_bytes()).unwrap();
    let chat = ok(&e, Actor::User, "chat.get", json!({"session": name, "after": 4}));
    assert_eq!(kinds(&chat), ["text", "ended"]);
    assert_eq!(listed(&e)["preview"], "All 12 pass.");
}
