//! A throwaway engine with chats in it, for looking at a window and timing it (docs/V5.md,
//! step 2). Nothing of the person's own Relay is touched and no Claude usage is spent: the agent
//! is `chat_stage_agent.py`, which writes what Claude Code writes at the pace of a real job.
//!
//! ```fish
//! cargo build -p relay-cli -p relay-core --example chat_stage
//! target/debug/examples/chat_stage              # prints the runtime folder, then serves
//! env XDG_RUNTIME_DIR=<that folder> RELAY_INSTANCE=test <the window>
//! ```
//!
//! It makes two projects and four chats: a long one (`--turns N`, 1,000 by default: 2,000
//! messages), a finished job with a failed step, one that never started, and one in the second
//! project. `--live` writes to the third a second after it is ready, so a job is under way
//! without a hand on the window. It serves until it is ended; its folders go when it starts next.
use relay_bus::envelope::Request;
use relay_bus::Actor;
use relay_chat::Event;
use relay_core::engine::{Door, Engine};
use relay_core::Instance;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::Arc;

const FOLDER: &str = "relay-chat-stage-";
const AGENT: &str = include_str!("chat_stage_agent.py");

fn main() {
    let args: Vec<String> = std::env::args().collect();
    match args.get(1).map(String::as_str) {
        Some("host") => host(Path::new(&args[2]), &args[3..]),
        _ => drive(&args[1..]),
    }
}

/// Makes the folders and starts this program again as the engine, in an environment that is
/// nobody's session.
fn drive(args: &[String]) {
    let exe = std::env::current_exe().expect("this program's path");
    let relay = exe.parent().and_then(Path::parent).map(|dir| dir.join("relay")).filter(|bin| bin.is_file())
        .expect("no `relay` beside this build; run `cargo build -p relay-cli` first");
    let runtime_base = std::env::var_os("XDG_RUNTIME_DIR").map(PathBuf::from).filter(|dir| dir.is_dir()).unwrap_or_else(std::env::temp_dir);
    for base in [std::env::temp_dir(), runtime_base.clone()] {
        for old in std::fs::read_dir(base).into_iter().flatten().flatten() {
            if old.file_name().to_string_lossy().starts_with(FOLDER) {
                let _ = std::fs::remove_dir_all(old.path());
            }
        }
    }
    let root = tempfile::Builder::new().prefix(FOLDER).tempdir().expect("a folder").keep();
    let runtime = tempfile::Builder::new().prefix(FOLDER).tempdir_in(runtime_base).expect("a runtime folder").keep();
    let root = std::fs::canonicalize(root).unwrap();
    for name in ["relay", "avex"] {
        let repo = root.join("ws").join(name);
        std::fs::create_dir_all(&repo).unwrap();
        for git in [&["init", "-q", "-b", "main"][..], &["-c", "user.email=stage@relay.test", "-c", "user.name=Stage", "commit", "-q", "--allow-empty", "-m", "init"]] {
            assert!(Command::new("git").arg("-C").arg(&repo).args(git).status().is_ok_and(|s| s.success()), "git {git:?}");
        }
    }
    println!("runtime {}", runtime.display());
    let mut cmd = Command::new(&exe);
    cmd.arg("host").arg(&root).args(args).env("XDG_RUNTIME_DIR", &runtime).env("RELAY_BIN", &relay).env("RELAY_INSTANCE", "test");
    for name in ["RELAY_SESSION", "RELAY_TOKEN", "RELAY_STORE", "RELAY_PROJECT", "RELAY_WORKTREE", "RELAY_BRIEF", "RELAY_SHARED"] {
        cmd.env_remove(name);
    }
    let code = cmd.status().ok().and_then(|status| status.code()).unwrap_or(1);
    std::process::exit(code);
}

fn ok(engine: &Arc<Engine>, op: &str, payload: Value) -> Value {
    engine.dispatch(Request::new(Actor::User, op, payload), Door::InProcess).into_result().unwrap_or_else(|e| panic!("{op}: {} {}", e.code, e.message))
}

fn event(value: Value) -> Event {
    serde_json::from_value(value).expect("an event")
}

/// A time `second` seconds into the chat's day.
fn at(second: u64) -> String {
    format!("2026-12-14T{:02}:{:02}:{:02}.000000000Z", 8 + second / 3600, second / 60 % 60, second % 60)
}

/// Stores `events` as chat `id`'s, one every few seconds from `from`.
fn keep(engine: &Arc<Engine>, id: i64, from: u64, events: &[(u64, Event)]) {
    relay_core::chat::with_db(engine, |db| {
        db.ensure(id, &at(from))?;
        for (after, event) in events {
            db.append(id, event, &at(from + after))?;
        }
        Ok(())
    }).expect("the chat is stored");
}

/// One turn of a long chat: a question, some work, an answer.
fn turn(n: u64, root: &str) -> Vec<(u64, Event)> {
    let file = |k: u64| format!("{root}/crates/relay-core/src/part{}.rs", (n * 7 + k) % 40);
    let call = |k: u64, name: &str, input: Value| {
        let (plus, minus) = relay_chat::lines(name, &input);
        event(json!({"t": "call", "id": format!("c{n}-{k}"), "name": name, "summary": relay_chat::summary(name, &input), "input": input, "plus": plus, "minus": minus}))
    };
    let out = |k: u64, text: &str| event(json!({"t": "output", "id": format!("c{n}-{k}"), "text": text}));
    let mut events = vec![(0, event(json!({"t": "user", "text": format!("Step {}: tidy part {} and tell me what you changed.", n + 1, n % 40)})))];
    let mut when = 1;
    for k in 0..(2 + n % 4) {
        events.push((when, call(k, "Read", json!({"file_path": file(k)}))));
        events.push((when + 1, out(k, "…")));
        when += 2;
    }
    events.push((when, call(8, "Edit", json!({"file_path": file(0), "old_string": "a\nb", "new_string": "a\nc\nd"}))));
    events.push((when + 1, out(8, "ok")));
    events.push((when + 2, call(9, "Bash", json!({"command": "cargo test -p relay-core"}))));
    events.push((when + 9 + n % 30, out(9, "test result: ok. 802 passed")));
    when += 10 + n % 30;
    events.push((when, event(json!({"t": "text", "text": format!(
        "Part {} is tidied. Two helpers that did the same thing are now one, `settle`, and the three call sites use it.\n\n\
         - `part{}.rs`: {} lines shorter\n- the tests pass: 802 of 802\n\nNothing else changed.", n % 40, (n * 7) % 40, 4 + n % 23)}))));
    events.push((when + 1, event(json!({"t": "done", "ok": true, "stop": "success", "ms": when * 1000, "tokens_in": 12000, "tokens_out": 600}))));
    events
}

/// The engine: the projects, the chats, then it serves until it is ended.
fn host(root: &Path, args: &[String]) {
    let turns: u64 = args.iter().position(|a| a == "--turns").and_then(|at| args.get(at + 1)).and_then(|n| n.parse().ok()).unwrap_or(1000);
    let runtime = tokio::runtime::Builder::new_multi_thread().enable_all().build().expect("a runtime");
    let served = runtime.block_on(relay_core::serve::start(Instance::Test, Some(root.join("store").join("store.db")))).expect("the engine starts");
    let engine = served.engine.clone();
    let script = root.join("claude");
    std::fs::write(&script, AGENT).unwrap();
    {
        use std::os::unix::fs::PermissionsExt;
        std::fs::set_permissions(&script, std::fs::Permissions::from_mode(0o755)).unwrap();
    }
    ok(&engine, "workspace.create", json!({"path": root.join("ws")}));
    ok(&engine, "project.add", json!({"workspace_id": 1, "path": root.join("ws").join("relay")}));
    ok(&engine, "project.add", json!({"workspace_id": 1, "path": root.join("ws").join("avex")}));
    ok(&engine, "settings.set", json!({"path": "providers.claude.path", "value": script}));
    let chat = |project: i64| {
        let session = ok(&engine, "session.create", json!({"project_id": project, "provider": "claude", "model": "fable", "effort": "high"}));
        (session["id"].as_i64().unwrap(), session["name"].as_str().unwrap().to_string(), session["worktree"].as_str().unwrap_or_default().to_string())
    };

    let (long, _, long_root) = chat(1);
    let mut when = 0;
    let mut events = Vec::new();
    for n in 0..turns {
        let turn = turn(n, &long_root);
        let last = turn.last().map_or(0, |(after, _)| *after);
        events.extend(turn.into_iter().map(|(after, event)| (when + after, event)));
        when += last + 20;
    }
    keep(&engine, long, 0, &events);

    let (done, _, done_root) = chat(1);
    let call = |id: &str, name: &str, input: Value| {
        let (plus, minus) = relay_chat::lines(name, &input);
        event(json!({"t": "call", "id": id, "name": name, "summary": relay_chat::summary(name, &input), "input": input, "plus": plus, "minus": minus}))
    };
    keep(&engine, done, 0, &[
        (0, event(json!({"t": "user", "text": "Why does the sidebar repaint when nothing changed?"}))),
        (1, call("a1", "Grep", json!({"pattern": "queue_draw"}))),
        (2, event(json!({"t": "output", "id": "a1", "text": "14 matches"}))),
        (2, call("a2", "Read", json!({"file_path": format!("{done_root}/apps/relay-native/src/sidebar.rs")}))),
        (3, event(json!({"t": "output", "id": "a2", "text": "…"}))),
        (3, call("a3", "Bash", json!({"command": "cargo test -p relay-native sidebar::"}))),
        (41, event(json!({"t": "output", "id": "a3", "error": true, "text": "error[E0425]: cannot find value `rows` in this scope\n  --> apps/relay-native/src/sidebar.rs:212:9\n\nerror: could not compile `relay-native`"}))),
        (42, event(json!({"t": "text", "text": "A timer redraws the whole sidebar once a second to move the clock in its footer. The rows have not changed; only that one label has.\n\nThe fix is to redraw the label alone. My first try did not compile, so nothing is changed yet."}))),
        (43, event(json!({"t": "done", "ok": true, "stop": "success", "ms": 43000}))),
    ]);
    let (_, live, _) = chat(1);
    let (avex, _, _) = chat(2);
    keep(&engine, avex, 0, &[
        (0, event(json!({"t": "user", "text": "Coach review fixes"}))),
        (4, event(json!({"t": "text", "text": "All seven are in and the planner's parity tests pass."}))),
        (5, event(json!({"t": "done", "ok": true, "stop": "success", "ms": 5000}))),
    ]);
    println!("ready live={live} turns={turns}");
    if args.iter().any(|a| a == "--live") {
        std::thread::sleep(std::time::Duration::from_secs(1));
        ok(&engine, "chat.write", json!({"session": live, "text": "Make the push check skip the apps it never reads."}));
    }
    loop {
        std::thread::sleep(std::time::Duration::from_secs(3600));
    }
}
