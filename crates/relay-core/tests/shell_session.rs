//! A shell session (`Provider::Shell`): the person's own login shell in a real PTY, in the
//! project's folder, opened from the desktop or a paired phone. Only the person opens one; it has
//! no checkout, hooks, brief, task or pair; nothing it runs inherits an agent's Relay variables;
//! a thread's agent reads nothing from it; and agents neither see it as a peer nor mail it in a
//! broadcast. All through the bus.

use relay_bus::{Actor, Request, Response};
use relay_core::engine::{Door, Engine};
use relay_core::{Instance, Store};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::Arc;
use std::time::{Duration, Instant};

fn call(e: &Engine, actor: Actor, op: &str, payload: Value) -> Response {
    e.dispatch(Request::new(actor, op, payload), Door::InProcess)
}

fn user(e: &Engine, op: &str, payload: Value) -> Value {
    call(e, Actor::User, op, payload).into_result()
        .unwrap_or_else(|error| panic!("{op} failed: {} {}", error.code, error.message))
}

fn code(response: Response) -> String {
    response.into_result().expect_err("expected a refusal").code
}

fn git(repo: &Path, args: &[&str]) -> String {
    let out = Command::new("git").arg("-C").arg(repo).args(args).output().unwrap();
    String::from_utf8_lossy(&out.stdout).trim().to_string()
}

struct Fixture {
    _tmp: tempfile::TempDir,
    app: PathBuf,
    engine: Arc<Engine>,
}

/// Project 1 at `ws/app`, a git repository on `main` with one commit and an active task 1.
fn fixture() -> Fixture {
    let tmp = tempfile::tempdir().unwrap();
    let root = std::fs::canonicalize(tmp.path()).unwrap();
    let app = root.join("ws/app");
    std::fs::create_dir_all(&app).unwrap();
    for args in [&["init", "-q", "-b", "main"][..], &["config", "user.email", "t@t"], &["config", "user.name", "t"]] {
        git(&app, args);
    }
    std::fs::write(app.join("README"), "app\n").unwrap();
    git(&app, &["add", "."]);
    git(&app, &["commit", "-qm", "init"]);
    let engine = Engine::new(Instance::Test, Store::open(&root.join("store/store.db"), false).unwrap());
    user(&engine, "workspace.create", json!({"path": root.join("ws")}));
    user(&engine, "project.add", json!({"workspace_id": 1, "path": app}));
    engine.store.with_tx(|tx| {
        tx.execute(
            "INSERT INTO tasks(project_id,title,body,changelog,col,state,position,created_at,updated_at)
             VALUES (1,'Ship it','','','active','working',0,?1,?1)",
            ["2026-10-01T00:00:00Z"],
        )?;
        Ok(())
    }).unwrap();
    // A plain POSIX shell stands in for the person's login shell.
    user(&engine, "settings.set", json!({"path": "providers.shell.path", "value": "/bin/sh"}));
    Fixture { _tmp: tmp, app, engine }
}

fn name(session: &Value) -> String { session["name"].as_str().unwrap().to_string() }

fn scrollback(e: &Engine, session: &str) -> String {
    user(e, "session.scrollback", json!({"session": session}))["text"].as_str().unwrap_or_default().to_string()
}

fn wait_for(e: &Engine, session: &str, needle: &str) -> String {
    let deadline = Instant::now() + Duration::from_secs(10);
    loop {
        let text = scrollback(e, session);
        if text.contains(needle) {
            return text;
        }
        assert!(Instant::now() < deadline, "timed out waiting for {needle:?} in:\n{text}");
        std::thread::sleep(Duration::from_millis(20));
    }
}

#[test]
fn the_person_opens_a_shell_in_the_project_folder_with_no_agent_around_it() {
    let f = fixture();
    let e = &f.engine;
    let hooks_before = git(&f.app, &["config", "--get", "core.hooksPath"]);
    let shell = user(e, "session.create", json!({"project_id": 1, "provider": "shell"}));
    assert_eq!((shell["provider"].as_str(), shell["worktree"].as_str(), shell["branch"].as_str()), (Some("shell"), Some(""), Some("")), "{shell}");
    let shell = name(&shell);
    let spawned = user(e, "session.spawn", json!({"session": shell}));
    assert_eq!(spawned["state"], "running");

    // It runs where the project is, and inherits none of an agent's variables, even from an
    // engine that has them itself (a test run inside a Relay session does).
    user(e, "session.input", json!({"session": shell, "data": "pwd; echo \"tok=[$RELAY_TOKEN] ses=[$RELAY_SESSION]\"\r"}));
    let text = wait_for(e, &shell, "tok=[] ses=[]");
    assert!(text.contains(&f.app.display().to_string()), "{text}");

    // No agent, so no brief and no transcript to read, and nothing in the checkout's hooks.
    assert_eq!(code(call(e, Actor::User, "session.brief", json!({"session": shell}))), "session.shell");
    assert_eq!(user(e, "session.transcript", json!({"session": shell}))["found"], false);
    assert_eq!(git(&f.app, &["config", "--get", "core.hooksPath"]), hooks_before);

    // Parked, nothing of what it showed is kept in the store; woken, it is a fresh, blank shell.
    user(e, "session.park", json!({"session": shell}));
    assert_eq!(saved_screens(e, &shell), 0);
    user(e, "session.wake", json!({"session": shell}));
    assert!(!scrollback(e, &shell).contains("tok=[] ses=[]"));

    // Closing it leaves the project's own checkout and branch exactly as they were.
    user(e, "session.close", json!({"session": shell}));
    assert!(f.app.join("README").is_file());
    assert_eq!(git(&f.app, &["branch", "--show-current"]), "main");
    assert_eq!(git(&f.app, &["config", "--get", "core.hooksPath"]), hooks_before);
}

#[test]
fn a_shell_opened_beside_a_session_starts_in_its_folder_and_is_closed_with_it() {
    let f = fixture();
    let e = &f.engine;
    let agent = user(e, "session.create", json!({"project_id": 1, "provider": "claude"}));
    let (agent, folder) = (name(&agent), agent["worktree"].as_str().unwrap().to_string());
    assert_ne!(Path::new(&folder), f.app, "the agent has a checkout of its own");

    // Only a shell is opened beside one, and only beside an agent.
    assert_eq!(code(call(e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "beside": agent}))), "session.beside");
    assert_eq!(code(call(e, Actor::User, "session.create", json!({"project_id": 1, "provider": "shell", "beside": "nobody"}))), "session.not_found");
    let alone = name(&user(e, "session.create", json!({"project_id": 1, "provider": "shell"})));
    assert_eq!(code(call(e, Actor::User, "session.create", json!({"project_id": 1, "provider": "shell", "beside": alone}))), "session.beside");

    let shell = user(e, "session.create", json!({"project_id": 1, "provider": "shell", "beside": agent}));
    assert_eq!((shell["beside"].as_str(), shell["worktree"].as_str()), (Some(agent.as_str()), Some("")), "it has no checkout of its own: {shell}");
    let shell = name(&shell);
    // Started at the size its window has, so nothing it prints first is laid out for another.
    user(e, "session.spawn", json!({"session": shell, "cols": 84, "rows": 30}));
    user(e, "session.input", json!({"session": shell, "data": "echo \"in=[$(pwd)] size=[$(stty size)]\"\r"}));
    wait_for(e, &shell, &format!("in=[{folder}] size=[30 84]"));

    // The agent's session closed, its checkout goes, and the shell that stood in it with it.
    user(e, "session.close", json!({"session": agent, "discard_changes": true}));
    assert_eq!(code(call(e, Actor::User, "session.get", json!({"session": shell}))), "session.not_found");
    assert_eq!(user(e, "session.get", json!({"session": alone}))["state"], "created", "a shell of its own stays");
    user(e, "session.close", json!({"session": alone}));
}

#[test]
fn a_chat_message_is_typed_once_under_its_id_however_often_it_is_sent() {
    let f = fixture();
    let e = &f.engine;
    let shell = name(&user(e, "session.create", json!({"project_id": 1, "provider": "shell"})));
    user(e, "session.spawn", json!({"session": shell}));
    let send = |id: &str, text: &str| call(e, Actor::User, "chat.send", json!({"session": shell, "text": text, "client_id": id}));
    let first = send("c-1", "echo sent-$((40+2))").into_result().unwrap();
    assert_eq!((first["client_id"].as_str(), first["typed"].as_bool()), (Some("c-1"), Some(true)));
    // Its words, then Enter on their own: the shell ran it.
    wait_for(e, &shell, "sent-42");
    // The phone sends it again (its answer was lost): nothing is typed twice.
    assert_eq!(send("c-1", "echo sent-$((40+2))").into_result().unwrap()["typed"], false);
    std::thread::sleep(Duration::from_millis(400));
    assert_eq!(scrollback(e, &shell).matches("sent-42").count(), 1);
    assert_eq!(code(send("no spaces", "x")), "chat.client_id");
    assert_eq!(code(send("c-2", "  ")), "chat.text");
    user(e, "session.close", json!({"session": shell}));
}

#[test]
fn two_chat_messages_sent_close_together_stay_two_messages() {
    let f = fixture();
    let e = &f.engine;
    let shell = name(&user(e, "session.create", json!({"project_id": 1, "provider": "shell"})));
    user(e, "session.spawn", json!({"session": shell}));
    let send = |id: &str, text: &str| user(e, "chat.send", json!({"session": shell, "text": text, "client_id": id}));
    send("a", "echo one-$((0+1))");
    std::thread::sleep(Duration::from_millis(10));
    send("b", "echo two-$((1+1))");
    // Each its own command: the first's Enter before the second's words.
    let text = wait_for(e, &shell, "two-2");
    std::thread::sleep(Duration::from_millis(300));
    let text = scrollback(e, &shell).max(text);
    assert!(text.contains("one-1") && !text.contains("one-1echo"), "the two ran as one line:\n{text}");
    // The same id from two places at once (a resend racing its first answer): typed once.
    let typed: Vec<bool> = std::thread::scope(|scope| {
        let both: Vec<_> = (0..2).map(|_| scope.spawn(|| send("c", "echo three-$((1+2))")["typed"].as_bool().unwrap())).collect();
        both.into_iter().map(|t| t.join().unwrap()).collect()
    });
    assert_eq!(typed.iter().filter(|t| **t).count(), 1, "{typed:?}");
    wait_for(e, &shell, "three-3");
    std::thread::sleep(Duration::from_millis(300));
    assert_eq!(scrollback(e, &shell).matches("three-3").count(), 1);
    user(e, "session.close", json!({"session": shell}));
}

/// The rows the store keeps of `session`'s screen.
fn saved_screens(e: &Engine, session: &str) -> i64 {
    e.store.lock().query_row(
        "SELECT COUNT(*) FROM session_scrollback b JOIN sessions s ON s.id=b.session_id WHERE s.name=?1", [session], |r| r.get(0),
    ).unwrap()
}

#[test]
fn an_engine_going_down_keeps_an_agents_screen_but_never_a_shells() {
    let f = fixture();
    let e = &f.engine;
    let provider = f.app.parent().unwrap().join("fake-agent");
    std::fs::write(&provider, "#!/bin/sh\necho agent-screen\nexec sleep 30\n").unwrap();
    std::os::unix::fs::PermissionsExt::set_mode(&mut std::fs::metadata(&provider).unwrap().permissions(), 0o755);
    Command::new("chmod").arg("755").arg(&provider).status().unwrap();
    user(e, "settings.set", json!({"path": "providers.claude.path", "value": provider}));
    let agent = name(&user(e, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"})));
    user(e, "session.spawn", json!({"session": agent}));
    wait_for(e, &agent, "agent-screen");
    let shell = name(&user(e, "session.create", json!({"project_id": 1, "provider": "shell"})));
    user(e, "session.spawn", json!({"session": shell}));
    user(e, "session.input", json!({"session": shell, "data": "echo printed-secret\r"}));
    wait_for(e, &shell, "printed-secret\r\n");

    e.shutdown();
    assert_eq!(user(e, "session.get", json!({"session": shell}))["state"], "restorable");
    assert_eq!((saved_screens(e, &agent), saved_screens(e, &shell)), (1, 0));
}

#[test]
fn a_shell_that_exited_is_discarded_without_touching_the_checkout() {
    let f = fixture();
    let e = &f.engine;
    let hooks_before = git(&f.app, &["config", "--get", "core.hooksPath"]);
    let shell = name(&user(e, "session.create", json!({"project_id": 1, "provider": "shell"})));
    user(e, "session.spawn", json!({"session": shell}));
    user(e, "session.input", json!({"session": shell, "data": "exit\r"}));
    let deadline = Instant::now() + Duration::from_secs(10);
    while user(e, "session.get", json!({"session": shell}))["state"] != "exited" {
        assert!(Instant::now() < deadline, "the shell never exited");
        std::thread::sleep(Duration::from_millis(20));
    }
    user(e, "session.discard_restorable", json!({"session": shell}));
    assert!(f.app.join("README").is_file());
    assert_eq!(git(&f.app, &["status", "--porcelain"]), "");
    assert_eq!(git(&f.app, &["config", "--get", "core.hooksPath"]), hooks_before);
}

#[test]
fn only_the_person_opens_a_shell_and_it_takes_nothing_an_agent_has() {
    let f = fixture();
    let e = &f.engine;
    let agent = name(&user(e, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"})));

    // An agent, and a thread's agent acting as the person, are refused.
    assert!(call(e, Actor::agent(&agent), "session.create", json!({"project_id": 1, "provider": "shell"})).into_result().is_err());
    let from_thread = e.dispatch_from_thread(Request::new(Actor::User, "session.create", json!({"project_id": 1, "provider": "shell"})), Door::InProcess, 1);
    assert_eq!(code(from_thread), "session.shell");

    // Nothing that only means something to an agent.
    for extra in [
        json!({"role": "builder"}), json!({"model": "opus"}), json!({"effort": "high"}), json!({"task_id": 1}),
        json!({"pair_with": agent}), json!({"worktree": "new"}), json!({"branch": "x"}), json!({"prompt": "go"}),
        json!({"bus_writes": true}), json!({"allow_ui": true}), json!({"use_api_key": true}),
    ] {
        let mut payload = json!({"project_id": 1, "provider": "shell"});
        payload.as_object_mut().unwrap().extend(extra.as_object().unwrap().clone());
        assert_eq!(code(call(e, Actor::User, "session.create", payload.clone())), "session.shell", "{payload}");
    }

    // A task is never typed into one: not dispatched to a new shell, nor to an open one.
    let dispatch = json!({"task_id": 1, "start": false, "create": {"project_id": 1, "provider": "shell"}});
    assert_eq!(code(call(e, Actor::User, "task.dispatch", dispatch)), "task.dispatch_shell");
    let shell = name(&user(e, "session.create", json!({"project_id": 1, "provider": "shell"})));
    assert_eq!(code(call(e, Actor::User, "task.dispatch", json!({"task_id": 1, "session": shell, "start": false}))), "task.dispatch_shell");
    assert_eq!(code(call(e, Actor::User, "session.update", json!({"session": shell, "task_id": 1}))), "session.shell");

    // Agents do not see it as a peer, and a broadcast does not reach it.
    let peers = user(e, "session.peers", json!({"project_id": 1}))["peers"].clone();
    let names: Vec<&str> = peers.as_array().unwrap().iter().filter_map(|p| p["session"].as_str()).collect();
    assert!(names.contains(&agent.as_str()) && !names.contains(&shell.as_str()), "{peers}");
    let reached = |session: &str| -> i64 {
        e.store.lock().query_row("SELECT COUNT(*) FROM message_recipients WHERE session=?1", [session], |r| r.get(0)).unwrap()
    };
    let other = name(&user(e, "session.create", json!({"project_id": 1, "provider": "codex"})));
    call(e, Actor::agent(&agent), "mailbox.send", json!({"to": "*", "text": "hello all"})).into_result().unwrap();
    assert_eq!((reached(&other), reached(&shell)), (1, 0));
}

#[test]
fn a_threads_agent_reads_nothing_from_a_shell() {
    let f = fixture();
    let e = &f.engine;
    let shell = name(&user(e, "session.create", json!({"project_id": 1, "provider": "shell"})));
    user(e, "session.spawn", json!({"session": shell}));
    user(e, "session.input", json!({"session": shell, "data": "echo secret-output\r"}));
    wait_for(e, &shell, "secret-output\r\n");
    for op in ["session.scrollback", "session.transcript", "session.attach"] {
        let refused = e.dispatch_from_thread(Request::new(Actor::User, op, json!({"session": shell})), Door::InProcess, 1);
        assert_eq!(code(refused), "session.shell", "{op}");
    }
    // The person reads it as before.
    assert!(scrollback(e, &shell).contains("secret-output"));
    user(e, "session.close", json!({"session": shell}));
}
