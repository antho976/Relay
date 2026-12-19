//! What a session made in its own checkout, git ignores, is its own to replace and remove
//! (D173); nothing else changes.

mod common;

use common::{call_as as call, committed_repo, engine_with_project, ok_as as ok, refused};
use relay_bus::Actor;
use serde_json::{json, Value};
use std::path::Path;

#[test]
fn a_session_removes_and_replaces_what_it_made_and_nothing_else() {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let (ws, repo) = (base.join("ws"), base.join("ws/app"));
    committed_repo(&repo, &[(".gitignore", "Saved/\n"), ("src/main.rs", "fn main() {}\n"), ("Saved/kept.txt", "")]);
    // Tracked although the rule ignores it, so never the session's.
    for args in [&["add", "-f", "Saved/kept.txt"][..], &["-c", "user.name=T", "-c", "user.email=t@example.test", "commit", "-qm", "kept"]] {
        assert!(std::process::Command::new("git").args(args).current_dir(&repo).status().unwrap().success());
    }
    // Born before any session began, to be moved into a new folder later.
    std::fs::write(base.join("old.bin"), [9u8]).unwrap();
    let e = engine_with_project(&base, &ws, &repo);
    // A project that asks before most commands: the rules this test is about.
    ok(&e, Actor::User, "guardrail.config.set", json!({"project_id": 1, "patch": {"asks": "most"}}));
    let made = |role| ok(&e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": role}));
    let (a, b) = (made("builder"), made("builder"));
    let (name, other) = (a["name"].as_str().unwrap().to_string(), b["name"].as_str().unwrap().to_string());
    let at = Path::new(a["worktree"].as_str().unwrap()).to_path_buf();

    std::fs::create_dir_all(at.join("Saved/run1/frames")).unwrap();
    std::fs::write(at.join("Saved/run1/frames/1.png"), [0u8, 159, 146, 150]).unwrap();
    std::fs::write(at.join("Saved/clip.mp4"), [0u8, 1, 2, 3, 255]).unwrap();
    std::fs::write(at.join("notes.md"), "mine, and nowhere else\n".repeat(80)).unwrap();
    std::os::unix::fs::symlink(at.join("src"), at.join("Saved/src")).unwrap();
    std::fs::create_dir_all(at.join(".claude")).unwrap();
    std::fs::write(at.join(".claude/settings.local.json"), "{}\n".repeat(80)).unwrap();

    let gate = |who: &str, payload: Value| {
        let mut payload = payload;
        payload["session"] = json!(who);
        call(&e, Actor::agent(who), "guardrail.gate", payload)
    };
    let run = |command: &str, cwd: Option<&Path>| {
        let mut payload = json!({"kind": "exec", "command": command});
        if let Some(cwd) = cwd { payload["cwd"] = json!(cwd); }
        gate(&name, payload)
    };
    let allowed = |command: &str, cwd: Option<&Path>| {
        let answer = run(command, cwd);
        assert!(answer.ok, "{command:?} should be allowed: {:?}", answer.error);
    };
    let denied = |command: &str, cwd: Option<&Path>| {
        let answer = run(command, cwd);
        assert!(!answer.ok, "{command:?} should be refused");
        assert_eq!(refused(answer).code, "guardrail.command", "{command:?}");
    };

    assert!(at.starts_with(repo.join(".relay/worktrees")), "a checkout of its own");
    allowed("rm -rf Saved/run1", Some(&at));
    allowed("rm -rf run1 clip.mp4", Some(&at.join("Saved")));
    allowed(&format!("rm -rf {}", at.join("Saved/run1").display()), None);
    allowed("rm -rf -- 'Saved/run1'", Some(&at));
    // Not known where the shell is; a command first could move it; the shell would change the words.
    denied("rm -rf Saved/run1", None);
    denied("cd Saved && rm -rf run1", Some(&at));
    for command in ["rm -rf Saved/*", "rm -rf Saved/run$N", "rm -rf ~/Saved", "rm -rf Saved/{run1,clip.mp4}"] {
        denied(command, Some(&at));
    }
    // zsh's own expansions: `=x` is the program x's path, `<->` every numbered file.
    std::fs::write(at.join("Saved/=claude"), "").unwrap();
    std::fs::write(at.join("Saved/<->"), "").unwrap();
    denied("rm -rf =claude", Some(&at.join("Saved")));
    denied("rm -rf Saved/<->", Some(&at));
    // A new folder holding something older, a dot folder deeper down.
    std::fs::create_dir_all(at.join("Saved/new")).unwrap();
    std::fs::rename(base.join("old.bin"), at.join("Saved/new/old.bin")).unwrap();
    std::fs::create_dir_all(at.join("Saved/.dev")).unwrap();
    std::fs::write(at.join("Saved/.dev/alt-base"), "x\n".repeat(80)).unwrap();
    denied("rm -rf Saved/new", Some(&at));
    denied("rm -rf Saved/.dev", Some(&at));
    assert_eq!(refused(gate(&name, json!({"kind": "write", "path": "Saved/.dev/alt-base", "new_text": ""}))).code, "guardrail.destructive_write");
    // Tracked, untracked and not ignored, through a link, Relay's own, the checkout itself, outside it.
    for command in ["rm -rf Saved", "rm -rf src", "rm -rf notes.md", "rm -rf Saved/src", "rm -rf Saved/src/", "rm -rf .claude",
        "rm -rf Saved/run1 src", "rm -rf .", "rm -rf Saved/..", "rm -rf ../app"] {
        denied(command, Some(&at));
    }
    denied(&format!("rm -rf {}", base.join("ws/app/Saved").display()), None);
    // Another session's own is not this one's.
    let theirs = Path::new(b["worktree"].as_str().unwrap());
    std::fs::create_dir_all(theirs.join("Saved/x")).unwrap();
    denied(&format!("rm -rf {}", theirs.join("Saved/x").display()), None);
    assert!(gate(&other, json!({"kind": "exec", "command": "rm -rf Saved/x", "cwd": theirs})).ok, "and that one's is its own");

    // Replacing its own render; not a file it wrote by hand, nor Relay's settings.
    assert!(gate(&name, json!({"kind": "write", "path": "Saved/clip.mp4", "new_text": "x"})).ok);
    assert_eq!(refused(gate(&name, json!({"kind": "write", "path": "notes.md", "new_text": "x"}))).code, "guardrail.destructive_write");
    assert_eq!(refused(gate(&name, json!({"kind": "write", "path": ".claude/settings.local.json", "new_text": "x"}))).code, "guardrail.destructive_write");
}

/// What was born after the session began is only its own where nobody else works: a partner, another
/// session or the person (in their own checkout) may have made it just as well.
#[test]
fn nothing_is_a_sessions_own_in_a_checkout_others_work_in() {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let (ws, repo) = (base.join("ws"), base.join("ws/app"));
    committed_repo(&repo, &[(".gitignore", "Saved/\n"), ("src/main.rs", "fn main() {}\n")]);
    let e = engine_with_project(&base, &ws, &repo);
    // A project that asks before most commands: the rules this test is about.
    ok(&e, Actor::User, "guardrail.config.set", json!({"project_id": 1, "patch": {"asks": "most"}}));
    let made = || ok(&e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}));
    let (a, b) = (made(), made());
    let (name, other) = (a["name"].as_str().unwrap(), b["name"].as_str().unwrap());
    let at = Path::new(a["worktree"].as_str().unwrap());
    for dir in [at, repo.as_path()] {
        std::fs::create_dir_all(dir.join("Saved/run1")).unwrap();
    }
    let removes = |cwd: &Path| call(&e, Actor::agent(name), "guardrail.gate", json!({"session": name, "kind": "exec", "command": "rm -rf Saved/run1", "cwd": cwd})).ok;
    let set = |sql: &str, who: &str, value: Option<&str>| assert_eq!(e.store.lock().execute(sql, rusqlite::params![value, who]).unwrap(), 1);
    let worktree = "UPDATE sessions SET worktree=?1 WHERE name=?2";
    let pair = "UPDATE sessions SET pair_with=?1 WHERE name=?2";
    assert!(removes(at), "its own, alone");

    set(pair, name, Some(other));
    assert!(!removes(at), "a partner's as much as its own");
    set(pair, name, None);

    set(worktree, other, Some(a["worktree"].as_str().unwrap()));
    assert!(!removes(at), "another session works here");
    set(worktree, other, Some(b["worktree"].as_str().unwrap()));
    assert!(removes(at), "alone again");

    set(worktree, name, Some(repo.to_str().unwrap()));
    assert!(!removes(&repo), "the person's own checkout");
}
