//! Turns on the machine over the bus: who may ask, what they are told, and what gives one back.
//! The rules of the line are tested beside them (`src/turns.rs`).

mod common;

use common::{call_as as call, committed_repo, engine_with_project, ok_as as ok, refused};
use relay_bus::{Actor, BusError};
use relay_core::engine::Engine;
use serde_json::{json, Value};
use std::sync::Arc;
use std::time::{Duration, Instant};

fn fixture() -> (tempfile::TempDir, Arc<Engine>, String, String) {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let (ws, repo) = (base.join("ws"), base.join("ws/app"));
    committed_repo(&repo, &[("README.md", "hi\n")]);
    let engine = engine_with_project(&base, &ws, &repo);
    let name = |role: &str| {
        let made = ok(&engine, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": role}));
        made["name"].as_str().unwrap().to_string()
    };
    let (a, b) = (name("builder"), name("docs"));
    (root, engine, a, b)
}

fn refusal(engine: &Engine, actor: Actor, op: &str, payload: Value) -> BusError {
    refused(call(engine, actor, op, payload))
}

#[test]
fn a_session_asks_waits_its_turn_and_gives_it_back() {
    let (_root, e, a, b) = fixture();
    let mut events = e.subscribe();
    let claim = |who: &str| ok(&e, Actor::agent(who), "machine.claim", json!({"what": "the  editor", "memory_gb": 0.01, "kind": "Unreal", "at_once": 1}));
    let first = claim(&a);
    assert_eq!((&first["state"], &first["session"], &first["what"]), (&json!("waiting"), &json!(a), &json!("the editor")));
    let second = claim(&b);
    relay_core::turns::look(&e);

    let listed = ok(&e, Actor::agent(&b), "machine.turns", json!({}));
    assert_eq!(listed["turns"][0]["turn_id"], first["turn_id"], "{listed}");
    assert_eq!(listed["turns"][0]["state"], "running");
    assert_eq!((&listed["turns"][1]["state"], &listed["turns"][1]["position"]), (&json!("waiting"), &json!(1)));
    assert_eq!(listed["turns"][1]["why"], format!("1 of unreal at once; running now: {a}"));
    let mut granted = Vec::new();
    while let Ok(event) = events.try_recv() {
        if event.ev == "machine.turn.granted" { granted.push(event.payload["turn_id"].clone()); }
    }
    assert_eq!(granted, [first["turn_id"].clone()]);
    // The one that waits is told so at once, and why; once.
    let mail = || ok(&e, Actor::agent(&b), "mailbox.list", json!({"unread_only": true}))["messages"].as_array().unwrap().clone();
    let told = mail();
    assert_eq!(told.len(), 1);
    assert!(told[0]["text"].as_str().unwrap().contains(&format!("the editor (turn {}) is on hold: 1 of unreal at once; running now: {a}", second["turn_id"])), "{told:?}");
    relay_core::turns::look(&e);
    assert_eq!(mail().len(), 1);

    // Another session's turn is not theirs to end.
    let refused = refusal(&e, Actor::agent(&b), "machine.release", json!({"turn_id": first["turn_id"]}));
    assert_eq!(refused.code, "machine.not_yours");
    assert_eq!(ok(&e, Actor::agent(&a), "machine.release", json!({}))["released"], 1);
    relay_core::turns::look(&e);
    let now = ok(&e, Actor::User, "machine.turns", json!({}));
    assert_eq!((&now["turns"][0]["turn_id"], &now["turns"][0]["state"]), (&second["turn_id"], &json!("running")));
    assert_eq!(ok(&e, Actor::User, "machine.release", json!({"turn_id": second["turn_id"]}))["released"], 1, "the person may end any");
    assert_eq!(ok(&e, Actor::agent(&a), "machine.release", json!({}))["released"], 0);
}

/// What has to be started after its turn came keeps the turn while it runs, whoever asked for it.
#[test]
fn a_running_turn_is_handed_to_the_program_it_was_for() {
    let (_root, e, a, b) = fixture();
    let ask = |more: Value| {
        let mut ask = json!({"what": "the editor", "memory_gb": 0.01});
        ask.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        ask
    };
    let turn = ok(&e, Actor::agent(&a), "machine.claim", ask(json!({"pid": std::process::id()})))["turn_id"].clone();
    let mut child = std::process::Command::new("sleep").arg("60").spawn().unwrap();
    let hand = |who: &str, pid: u32| call(&e, Actor::agent(who), "machine.claim", ask(json!({"turn_id": turn, "pid": pid, "command": "sleep 60", "cwd": "/"})));
    assert_eq!(refused(hand(&a, child.id())).code, "machine.claim", "it has not come yet");
    relay_core::turns::look(&e);
    assert_eq!(refused(hand(&b, child.id())).code, "machine.not_yours");
    let handed = hand(&a, child.id()).into_result().unwrap();
    assert_eq!((&handed["turn_id"], &handed["state"], &handed["command"]), (&turn, &json!("running"), &json!("sleep 60")));
    relay_core::turns::look(&e);
    assert_eq!(ok(&e, Actor::User, "machine.turns", json!({}))["turns"].as_array().unwrap().len(), 1);
    child.kill().unwrap();
    child.wait().unwrap();
    relay_core::turns::look(&e);
    let after = ok(&e, Actor::User, "machine.turns", json!({}));
    assert_eq!((&after["turns"], &after["ended"]), (&json!([]), &json!([])), "it ends with the program, which nobody calls lost");
}

#[test]
fn a_claim_says_what_it_needs_and_ends_with_its_session() {
    let (_root, e, a, _) = fixture();
    for bad in [
        json!({"what": " ", "memory_gb": 1.0}),
        json!({"what": "x", "memory_gb": 0.0}),
        json!({"what": "x", "memory_gb": -1.0, "gpu_gb": 4.0}),
        json!({"what": "x", "memory_gb": 1.0, "at_once": 2}),
        json!({"what": "x", "memory_gb": 1.0, "kind": "unreal", "at_once": 0}),
    ] {
        assert_eq!(refusal(&e, Actor::agent(&a), "machine.claim", bad.clone()).code, "machine.claim", "{bad}");
    }
    assert_eq!(refusal(&e, Actor::agent(&a), "machine.claim", json!({"what": "x", "memory_gb": 1e6})).code, "machine.too_big");
    ok(&e, Actor::agent(&a), "machine.claim", json!({"what": "a render", "memory_gb": 0.01}));
    ok(&e, Actor::User, "session.close", json!({"session": a}));
    // Given back once the close has committed.
    let deadline = Instant::now() + Duration::from_secs(5);
    while !ok(&e, Actor::User, "machine.turns", json!({}))["turns"].as_array().unwrap().is_empty() {
        assert!(Instant::now() < deadline, "a closed session kept its turn");
        std::thread::sleep(Duration::from_millis(20));
    }
}

#[test]
fn playing_tells_whoever_runs_something_and_their_hooks_say_it_once() {
    let (_root, e, a, b) = fixture();
    ok(&e, Actor::agent(&a), "machine.claim", json!({"what": "a render", "memory_gb": 0.01}));
    relay_core::turns::look(&e);
    ok(&e, Actor::agent(&b), "machine.claim", json!({"what": "another", "memory_gb": 0.01}));
    relay_core::turns::playing(&e, true, Some("22:00"));
    relay_core::turns::look(&e);
    let turns = ok(&e, Actor::User, "machine.turns", json!({}));
    assert_eq!((&turns["playing"], &turns["turns"][1]["state"]), (&json!(true), &json!("waiting")));

    let mail = |who: &str| ok(&e, Actor::agent(who), "mailbox.list", json!({"unread_only": true}))["messages"].as_array().unwrap().clone();
    let held = mail(&b);
    assert_eq!(held.len(), 1, "nothing to finish, but told at once why it waits");
    assert!(held[0]["text"].as_str().unwrap().contains("another (turn 2) is on hold: the person is playing a game; it starts by itself afterwards"), "{held:?}");
    assert_eq!(mail(&a).len(), 1);
    assert!(mail(&a)[0]["text"].as_str().unwrap().contains("until 22:00. Please finish a render"));
    // The lifecycle hook is told of a message once; the agent's own calls every time.
    let hook = || call(&e, Actor::agent(&a), "session.report", json!({"session": a, "kind": "tool_use"})).mail;
    assert_eq!(hook().map(|mail| mail.priority), Some(1));
    assert_eq!(hook(), None);
    assert!(call(&e, Actor::agent(&a), "session.peers", json!({})).mail.is_some());

    relay_core::turns::playing(&e, false, None);
    relay_core::turns::look(&e);
    assert_eq!(ok(&e, Actor::User, "machine.turns", json!({}))["turns"][1]["state"], "running", "the line goes on by itself");
}

#[test]
fn switching_gaming_on_forgets_an_old_end_time() {
    let (_root, e, _, _) = fixture();
    let set = |path: &str, value| ok(&e, Actor::User, "settings.set", json!({"path": path, "value": value}));
    set("performance.gaming.until", json!("2026-01-01T00:00:00Z"));
    set("performance.gaming.threads", json!(4));
    set("performance.gaming.on", json!(true));
    let gaming = ok(&e, Actor::User, "settings.get", json!({"path": "performance.gaming"}));
    assert_eq!(gaming["value"], json!({"on": true, "auto": false, "threads": 4, "until": null, "memory_gb": null}));
}

/// Unread mail of `who` whose text holds `needle`, waited for: a run's end is told after it
/// commits.
fn told(e: &Engine, who: &str, needle: &str) -> String {
    let deadline = Instant::now() + Duration::from_secs(5);
    loop {
        let mail = ok(e, Actor::agent(who), "mailbox.list", json!({"unread_only": true}))["messages"].as_array().unwrap().clone();
        if let Some(text) = mail.iter().filter_map(|m| m["text"].as_str()).find(|text| text.contains(needle)) {
            return text.to_string();
        }
        assert!(Instant::now() < deadline, "{who} was not told {needle:?}: {mail:?}");
        std::thread::sleep(Duration::from_millis(20));
    }
}

/// A process of its own group, standing in for `relay turn --run`.
fn carrier() -> std::process::Child {
    use std::os::unix::process::CommandExt;
    std::process::Command::new("sleep").arg("60").process_group(0).spawn().unwrap()
}

/// A background run: its record says where its output goes, its process takes the turn with the
/// run, `machine.turns` shows it with its expected time, and its end is told to its session with
/// its exit code, where its output is and its last lines.
#[test]
fn a_background_run_is_shown_and_its_end_told() {
    let (_root, e, a, b) = fixture();
    let run = ok(&e, Actor::agent(&a), "machine.run.open", json!({"what": "the film", "command": "Tools/film.sh", "cwd": "/", "expect_minutes": 30}));
    assert_eq!(run["state"], "starting");
    let id = run["run_id"].clone();
    let output = std::path::PathBuf::from(run["output"].as_str().unwrap());
    let mut process = carrier();
    let claim = json!({"what": "the film", "memory_gb": 0.0, "run_id": id, "pid": process.id()});
    assert_eq!(refusal(&e, Actor::agent(&b), "machine.claim", claim.clone()).code, "machine.not_yours");
    ok(&e, Actor::agent(&a), "machine.claim", claim);
    relay_core::turns::look(&e);
    let listed = ok(&e, Actor::agent(&b), "machine.turns", json!({}));
    assert_eq!((&listed["turns"][0]["run_id"], &listed["turns"][0]["expect_minutes"]), (&id, &json!(30)), "{listed}");
    assert_eq!((&listed["runs"][0]["state"], &listed["runs"][0]["session"]), (&json!("running"), &json!(a)));
    assert_eq!(refusal(&e, Actor::agent(&b), "machine.run.stop", json!({"run_id": id})).code, "machine.not_yours");
    assert_eq!(ok(&e, Actor::agent(&a), "machine.release", json!({}))["released"], 0, "a run's turn is its process's");
    // Waiting answers when the time is up, still running.
    let started = Instant::now();
    assert_eq!(ok(&e, Actor::agent(&b), "machine.run.get", json!({"run_id": id, "wait_s": 1}))["state"], "running");
    assert!(started.elapsed() >= Duration::from_millis(900));

    std::fs::create_dir_all(output.parent().unwrap()).unwrap();
    std::fs::write(&output, "frame 1\nframe 2\nwrote film.mp4\n").unwrap();
    // Its process says how it ended; a turn number from before a restart is no matter.
    ok(&e, Actor::agent(&a), "machine.ended", json!({"turn_id": 999, "run_id": id, "code": 0}));
    let got = ok(&e, Actor::agent(&a), "machine.run.get", json!({"run_id": id, "wait_s": 5, "lines": 2}));
    assert_eq!((&got["state"], &got["outcome"], &got["code"], &got["tail"]), (&json!("ended"), &json!("finished"), &json!(0), &json!(["frame 2", "wrote film.mp4"])));
    let text = told(&e, &a, "background run");
    assert!(text.contains(&format!("your background run {id} (the film) finished")) && text.contains(output.to_str().unwrap()) && text.ends_with("wrote film.mp4"), "{text}");
    assert!(ok(&e, Actor::User, "machine.turns", json!({}))["turns"].as_array().unwrap().is_empty());
    process.kill().unwrap();
    process.wait().unwrap();
}

/// Stopped, a run's process is asked to end, and its end says who stopped it. One whose process
/// is gone when Relay starts again is told as lost; one still running takes its turn again.
#[test]
fn a_background_run_is_stopped_and_survives_a_restart() {
    let (root, e, a, _) = fixture();
    let open = |what: &str| ok(&e, Actor::agent(&a), "machine.run.open", json!({"what": what, "command": "x"}))["run_id"].clone();
    let (stopped, kept, lost) = (open("stopped"), open("kept"), open("lost"));
    let mut processes = Vec::new();
    for id in [&stopped, &kept, &lost] {
        let process = carrier();
        ok(&e, Actor::agent(&a), "machine.claim", json!({"what": "x", "memory_gb": 0.0, "run_id": id, "pid": process.id()}));
        processes.push(process);
    }
    relay_core::turns::look(&e);
    ok(&e, Actor::User, "machine.run.stop", json!({"run_id": stopped}));
    processes[0].wait().unwrap();
    relay_core::turns::look(&e);
    assert_eq!(ok(&e, Actor::User, "machine.run.get", json!({"run_id": stopped, "wait_s": 5}))["outcome"], "was stopped by the person");
    told(&e, &a, "(stopped) was stopped by the person");

    // Relay restarts: the records are read again beside the same store.
    processes[2].kill().unwrap();
    processes[2].wait().unwrap();
    let again = Engine::new(relay_core::Instance::Test, relay_core::store::Store::open(&std::fs::canonicalize(root.path()).unwrap().join("store/store.db"), false).unwrap());
    relay_core::runs::restore(&again);
    let turns = ok(&again, Actor::User, "machine.turns", json!({}));
    assert_eq!((turns["turns"].as_array().unwrap().len(), &turns["turns"][0]["run_id"], &turns["turns"][0]["state"]), (1, &kept, &json!("running")), "{turns}");
    let lost_now = ok(&again, Actor::User, "machine.run.get", json!({"run_id": lost}));
    assert_eq!(lost_now["outcome"], "ended while Relay was restarting, and nothing said how");
    told(&again, &a, "(lost) ended while Relay was restarting");
    processes[1].kill().unwrap();
    processes[1].wait().unwrap();
}

/// A run on hold whose process goes without a word (stopped, or ended by something else) ends as
/// one that had started does: its record does not read `waiting` for ever, and its session is told.
#[test]
fn a_run_that_goes_while_it_waits_for_its_turn_ends() {
    let (_root, e, a, _) = fixture();
    let mut holder = carrier();
    let kind = |more: Value| {
        let mut ask = json!({"what": "x", "memory_gb": 0.01, "kind": "unreal", "at_once": 1});
        ask.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        ask
    };
    ok(&e, Actor::User, "machine.claim", kind(json!({"pid": holder.id()})));
    relay_core::turns::look(&e);
    let run = |what: &str| {
        let id = ok(&e, Actor::agent(&a), "machine.run.open", json!({"what": what, "command": "x"}))["run_id"].clone();
        let process = carrier();
        ok(&e, Actor::agent(&a), "machine.claim", kind(json!({"run_id": id, "pid": process.id()})));
        relay_core::turns::look(&e);
        assert_eq!(ok(&e, Actor::User, "machine.run.get", json!({"run_id": id}))["state"], "waiting");
        (id, process)
    };
    let (stopped, mut process) = run("stopped");
    ok(&e, Actor::agent(&a), "machine.run.stop", json!({"run_id": stopped}));
    process.wait().unwrap();
    relay_core::turns::look(&e);
    let got = ok(&e, Actor::User, "machine.run.get", json!({"run_id": stopped}));
    assert_eq!((&got["state"], &got["outcome"]), (&json!("ended"), &json!("was stopped by its session")), "{got}");
    told(&e, &a, "(stopped) was stopped by its session");

    let (lost, mut process) = run("lost");
    process.kill().unwrap();
    process.wait().unwrap();
    relay_core::turns::look(&e);
    let got = ok(&e, Actor::User, "machine.run.get", json!({"run_id": lost}));
    assert_eq!((&got["state"], &got["started_at"]), (&json!("ended"), &Value::Null), "{got}");
    told(&e, &a, "(lost) never started: the process that waited for its turn is gone");
    holder.kill().unwrap();
    holder.wait().unwrap();
}

/// A background run was started by an agent, so its process and its command carry the session's
/// environment. Recovery, which ends what a crashed engine's agents left, spares them: a run goes
/// on while Relay restarts.
#[test]
fn a_restart_does_not_end_a_background_run() {
    use std::os::unix::process::CommandExt;
    let (root, e, a, _) = fixture();
    let store = std::fs::canonicalize(root.path()).unwrap().join("store/store.db");
    let agents = |script: &str| {
        let mut command = std::process::Command::new("sh");
        command.args(["-c", script]).env("RELAY_SESSION", &a).env("RELAY_INSTANCE", "test").env("RELAY_STORE", &store).process_group(0);
        command.spawn().unwrap()
    };
    let id = ok(&e, Actor::agent(&a), "machine.run.open", json!({"what": "the film", "command": "sleep 60"}))["run_id"].clone();
    // Its command in a session of its own, as an editor's launcher puts it.
    let mut run = agents("setsid sleep 61 & wait");
    ok(&e, Actor::agent(&a), "machine.claim", json!({"what": "the film", "memory_gb": 0.0, "run_id": id, "pid": run.id()}));
    relay_core::turns::look(&e);
    let mut left = agents("exec sleep 62");
    let ends = Instant::now() + Duration::from_secs(5);
    while relay_core::pty::relay_children("test", store.to_str().unwrap()).len() < 3 && Instant::now() < ends {
        std::thread::sleep(Duration::from_millis(20));
    }

    let again = Engine::new(relay_core::Instance::Test, relay_core::store::Store::open(&store, false).unwrap());
    let report = relay_core::recovery::run(&again).unwrap();
    relay_core::runs::restore(&again);
    assert!(run.try_wait().unwrap().is_none(), "the run was ended: {report:?}");
    assert_eq!(report.reaped_pids, [i64::from(left.id())], "only what the agent left goes");
    assert_eq!(ok(&again, Actor::User, "machine.run.get", json!({"run_id": id}))["state"], "running");
    left.wait().unwrap();
    // SAFETY: a signal to a group this test made.
    unsafe { libc::killpg(run.id() as i32, libc::SIGKILL) };
    run.wait().unwrap();
    for (pid, _) in relay_core::pty::relay_children("test", store.to_str().unwrap()) {
        unsafe { libc::kill(pid as i32, libc::SIGKILL) };
    }
}
