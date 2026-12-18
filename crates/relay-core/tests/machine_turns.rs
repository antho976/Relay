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
    assert_eq!(gaming["value"], json!({"on": true, "auto": false, "threads": 4, "until": null}));
}
