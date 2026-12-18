//! A long job that was ended is told to its session and the person, with how to start it again
//! (D174); one that finished or was stopped on purpose is not.

mod common;

use common::{committed_repo, engine_with_project, ok_as as ok};
use relay_bus::Actor;
use serde_json::{json, Value};
use std::time::{Duration, Instant};

#[test]
fn an_ended_job_is_told_with_how_to_start_it_again() {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let (ws, repo) = (base.join("ws"), base.join("ws/app"));
    committed_repo(&repo, &[("README.md", "hi\n")]);
    let e = engine_with_project(&base, &ws, &repo);
    let agent = ok(&e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}))["name"].as_str().unwrap().to_string();
    let me = || Actor::agent(&agent);

    let mut jobs: Vec<std::process::Child> = (0..3).map(|_| std::process::Command::new("sleep").arg("60").spawn().unwrap()).collect();
    let claim = |child: &std::process::Child, what: &str| {
        let turn = ok(&e, me(), "machine.claim", json!({"what": what, "memory_gb": 0.01, "pid": child.id(),
            "command": "UnrealEditor 'My Game.uproject' -game", "cwd": "/w/game"}));
        let id = turn["turn_id"].clone();
        let until = Instant::now() + Duration::from_secs(10);
        while ok(&e, me(), "machine.turns", json!({}))["turns"].as_array().unwrap().iter().any(|t| t["turn_id"] == id && t["state"] != "running") {
            assert!(Instant::now() < until, "the turn never started");
            relay_core::turns::look(&e);
        }
        id
    };
    let mail = || -> Vec<String> {
        let got = ok(&e, me(), "mailbox.list", json!({"unread_only": true}));
        got["messages"].as_array().unwrap().iter().map(|m| m["text"].as_str().unwrap().to_string()).collect()
    };

    // Stopped on purpose: nothing to say.
    let first = claim(&jobs[0], "the editor");
    assert_eq!(ok(&e, me(), "machine.ended", json!({"turn_id": first, "signal": 15})), json!({"why": null}));
    assert!(mail().is_empty());

    // Ended: the session hears why and how to start it again, the person is told, and it is kept.
    let second = claim(&jobs[1], "the editor");
    let why = ok(&e, me(), "machine.ended", json!({"turn_id": second, "signal": 9}))["why"].as_str().unwrap().to_string();
    let told = mail();
    assert_eq!(told.len(), 1, "{told:?}");
    assert!(told[0].contains(&why) && told[0].contains("from the folder /w/game: relay turn --memory 0 --for 'the editor' -- UnrealEditor 'My Game.uproject' -game"), "{}", told[0]);
    let notices = ok(&e, Actor::User, "notify.list", json!({}));
    assert!(notices.to_string().contains("the editor was ended"), "{notices}");
    let ended = &ok(&e, Actor::User, "machine.turns", json!({}))["ended"];
    assert_eq!((&ended[0]["turn_id"], &ended[0]["signal"], &ended[0]["why"]), (&second, &json!(9), &json!(why)));

    // Its watcher went with it, so nothing reported: Relay finds it gone and says so itself.
    let third = claim(&jobs[2], "the render");
    jobs[2].kill().unwrap();
    jobs[2].wait().unwrap();
    relay_core::turns::look(&e);
    let ended: Value = ok(&e, Actor::User, "machine.turns", json!({}))["ended"].clone();
    assert_eq!(ended[0]["turn_id"], third);
    assert!(ended[0]["signal"].is_null() && !mail().is_empty());
    // Another session's job is not this one's to report.
    let other = ok(&e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}))["name"].as_str().unwrap().to_string();
    let fourth = claim(&jobs[0], "again");
    assert_eq!(common::call_as(&e, Actor::agent(&other), "machine.ended", json!({"turn_id": fourth})).error.unwrap().code, "machine.not_yours");
    for job in &mut jobs { let _ = job.kill(); let _ = job.wait(); }
}
