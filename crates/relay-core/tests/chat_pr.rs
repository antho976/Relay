//! A chat's pull request (`chat_pr`): what GitHub says of its branch reaches `chat.list` and
//! `chat.changed`, learned with GitHub stood in for; and once it merged, the chat's folder goes
//! with only what never needs saving left in it, and never with work in it.

use relay_bus::{Actor, Request};
use relay_core::chat_pr::{look, settle_after, Found, Pr};
use relay_core::engine::{Door, Engine};
use relay_core::{Instance, Store};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::Arc;
use std::time::Duration;

fn ok(e: &Engine, op: &str, payload: Value) -> Value {
    e.dispatch(Request::new(Actor::User, op, payload), Door::InProcess).into_result().unwrap_or_else(|err| panic!("{op} failed: {} {}", err.code, err.message))
}

fn git(repo: &Path, args: &[&str]) -> String {
    let out = Command::new("git").arg("-C").arg(repo).args(args).output().unwrap();
    assert!(out.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&out.stderr));
    String::from_utf8_lossy(&out.stdout).trim().to_string()
}

struct Fixture {
    _tmp: tempfile::TempDir,
    engine: Arc<Engine>,
}

/// A project whose repository has a remote, `origin`, a bare repository beside it.
fn fixture() -> Fixture {
    let tmp = tempfile::tempdir().unwrap();
    let root = std::fs::canonicalize(tmp.path()).unwrap();
    let (ws, origin) = (root.join("ws"), root.join("origin.git"));
    let repo = ws.join("app");
    std::fs::create_dir_all(&repo).unwrap();
    git(&root, &["init", "-q", "--bare", "-b", "main", origin.to_str().unwrap()]);
    git(&repo, &["init", "-q", "-b", "main"]);
    git(&repo, &["config", "user.email", "t@t"]);
    git(&repo, &["config", "user.name", "t"]);
    std::fs::write(repo.join("README.md"), "hi\n").unwrap();
    git(&repo, &["add", "."]);
    git(&repo, &["commit", "-q", "-m", "init"]);
    git(&repo, &["remote", "add", "origin", origin.to_str().unwrap()]);
    git(&repo, &["push", "-q", "-u", "origin", "main"]);
    let engine = Engine::new(Instance::Test, Store::open(&root.join("store/store.db"), false).unwrap());
    ok(&engine, "workspace.create", json!({"path": ws}));
    ok(&engine, "project.add", json!({"workspace_id": 1, "path": repo}));
    Fixture { _tmp: tmp, engine }
}

/// A chat on its own pooled checkout, a commit made and pushed there: its name, branch and checkout.
fn pushed_chat(f: &Fixture) -> (String, String, PathBuf) {
    let s = ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude"}));
    let (name, branch, wt) = (s["name"].as_str().unwrap().to_string(), s["branch"].as_str().unwrap().to_string(), PathBuf::from(s["worktree"].as_str().unwrap()));
    std::fs::write(wt.join("work.txt"), "done\n").unwrap();
    git(&wt, &["add", "work.txt"]);
    git(&wt, &["-c", "user.email=t@t", "-c", "user.name=t", "commit", "-q", "--no-verify", "-m", "work"]);
    git(&wt, &["push", "-q", "--no-verify", "-u", "origin", &branch]);
    (name, branch, wt)
}

fn pr(number: u64, state: &str, head: &str) -> Pr {
    let merged_at = if state == "MERGED" { relay_core::time::now() } else { String::new() };
    Pr { number, state: state.into(), conflicting: false, draft: false, url: format!("https://github.com/o/r/pull/{number}"), title: "Fix the list".into(), head: head.into(), merged_at }
}

/// GitHub answering that the branch's pull request merged at `head`, and the branch went with it.
fn merged(branch: &str, head: &str) -> impl Fn(&Path, &[String]) -> Result<HashMap<String, Found>, String> {
    let found = HashMap::from([(branch.to_string(), Found { prs: vec![pr(7, "MERGED", head)], on_github: false, tip: None })]);
    move |_: &Path, _: &[String]| Ok(found.clone())
}

/// The chat ran and its agent is gone: it reads `asleep`, as one does between turns long after.
fn asleep(f: &Fixture, name: &str) {
    f.engine.store.lock().execute("UPDATE sessions SET spawned_at='2026-10-01T00:00:00Z', epoch=1 WHERE name=?1", [name]).unwrap();
}

/// The session's state as the store has it: `session.get` knows none closed.
fn state(f: &Fixture, name: &str) -> String {
    f.engine.store.lock().query_row("SELECT state FROM sessions WHERE name=?1", [name], |row| row.get(0)).unwrap()
}

/// What `chat.list` says of the chat's pull request.
fn listed(f: &Fixture, name: &str) -> Value {
    let chats = ok(&f.engine, "chat.list", json!({}));
    chats["chats"].as_array().unwrap().iter().find(|chat| chat["session"] == name).unwrap()["pr"].clone()
}

#[test]
fn what_github_says_of_a_chats_branch_is_in_its_list_entry_and_told_when_it_changes() {
    let f = fixture();
    let (name, branch, wt) = pushed_chat(&f);
    let head = git(&wt, &["rev-parse", "HEAD"]);
    assert_eq!(listed(&f, &name), Value::Null, "nothing is known before GitHub is asked");

    let mut events = f.engine.subscribe();
    let answer = |prs: Vec<Pr>, on_github: bool| {
        let branch = branch.clone();
        move |_: &Path, asked: &[String]| -> Result<HashMap<String, Found>, String> {
            assert_eq!(asked, [branch.clone(), "main".into()], "the chat's branch is asked about, and the shared one");
            Ok(HashMap::from([(branch.clone(), Found { prs: prs.clone(), on_github, tip: None })]))
        }
    };
    look(&f.engine, 1, &answer(vec![pr(3, "OPEN", &head)], true));
    let pr_now = listed(&f, &name);
    assert_eq!((pr_now["state"].as_str(), pr_now["number"].as_u64()), (Some("open"), Some(3)), "{pr_now}");
    let told = std::iter::from_fn(|| events.try_recv().ok()).find(|sent| sent.ev == "chat.changed").expect("chat.changed was told");
    assert!(told.line().contains("\"state\":\"open\""), "{}", told.line());

    // The same answer again tells nothing.
    look(&f.engine, 1, &answer(vec![pr(3, "OPEN", &head)], true));
    assert!(std::iter::from_fn(|| events.try_recv().ok()).all(|sent| sent.ev != "chat.changed"));

    let mut conflicting = pr(3, "OPEN", &head);
    conflicting.conflicting = true;
    look(&f.engine, 1, &answer(vec![conflicting], true));
    assert_eq!(listed(&f, &name)["state"], "conflicts");

    // GitHub could not be asked: what was known stands.
    look(&f.engine, 1, &|_: &Path, _: &[String]| Err("gh: not logged in".to_string()));
    assert_eq!(listed(&f, &name)["state"], "conflicts");

    look(&f.engine, 1, &answer(vec![pr(3, "CLOSED", &head)], false));
    assert_eq!(listed(&f, &name)["state"], "deleted", "closed, and its branch gone from GitHub");
    look(&f.engine, 1, &answer(vec![pr(3, "CLOSED", &head)], true));
    assert_eq!(listed(&f, &name)["state"], "closed");
    look(&f.engine, 1, &answer(Vec::new(), true));
    assert_eq!(listed(&f, &name), Value::Null, "pushed with no pull request has no mark");
}

#[test]
fn a_branch_never_pushed_that_github_has_nothing_of_has_no_mark() {
    let f = fixture();
    ok(&f.engine, "session.create", json!({"project_id": 1, "provider": "claude"}));
    let asked = std::cell::Cell::new(false);
    // Asked about it, GitHub has nothing: no state either way.
    look(&f.engine, 1, &|_: &Path, branches: &[String]| {
        asked.set(true);
        Ok(branches.iter().map(|branch| (branch.clone(), Found::default())).collect())
    });
    assert!(asked.get(), "a branch of its own is asked about, pushed or not");
    let chats = ok(&f.engine, "chat.list", json!({}));
    assert!(chats["chats"].as_array().unwrap().iter().all(|chat| chat["pr"].is_null()), "{chats}");
}

#[test]
fn a_merged_chat_whose_folder_holds_only_what_never_needs_saving_is_closed_with_it() {
    let f = fixture();
    let (name, branch, wt) = pushed_chat(&f);
    let head = git(&wt, &["rev-parse", "HEAD"]);
    asleep(&f, &name);
    // Build output, a local `.env` (one untracked, one ignored), a log and a desktop's litter.
    std::fs::create_dir_all(wt.join("target/debug")).unwrap();
    std::fs::write(wt.join("target/debug/app"), "bin").unwrap();
    std::fs::write(wt.join(".env"), "TOKEN=1\n").unwrap();
    std::fs::write(wt.join(".env.local"), "TOKEN=2\n").unwrap();
    let exclude = PathBuf::from(git(&wt, &["rev-parse", "--git-common-dir"])).join("info/exclude");
    let mut excluded = std::fs::read_to_string(&exclude).unwrap_or_default();
    excluded.push_str("\n/.env.local\n");
    std::fs::write(&exclude, excluded).unwrap();
    std::fs::write(wt.join("server.log"), "started\n").unwrap();
    std::fs::write(wt.join(".DS_Store"), "").unwrap();

    // Merged and clean, but it has not rested: it stays.
    look(&f.engine, 1, &merged(&branch, &head));
    let said = listed(&f, &name);
    assert_eq!(said["state"], "merged");
    assert!(said.get("left").is_none() && said.get("commits_left").is_none(), "nothing is left: {said}");
    assert_ne!(state(&f, &name), "closed");
    assert!(wt.exists());

    settle_after(&f.engine, Duration::ZERO);
    look(&f.engine, 1, &merged(&branch, &head));
    assert_eq!(state(&f, &name), "closed");
    assert!(!wt.exists(), "its folder went with it");
    let chats = ok(&f.engine, "chat.list", json!({}));
    assert!(chats["chats"].as_array().unwrap().iter().all(|chat| chat["session"] != name.as_str()), "{chats}");
}

#[test]
fn a_merged_chats_folder_with_a_file_or_a_commit_of_its_own_is_kept_and_says_what() {
    let f = fixture();
    let (name, branch, wt) = pushed_chat(&f);
    let head = git(&wt, &["rev-parse", "HEAD"]);
    asleep(&f, &name);
    settle_after(&f.engine, Duration::ZERO);
    std::fs::write(wt.join("notes.md"), "what I found\n").unwrap();
    std::fs::write(wt.join(".env"), "TOKEN=1\n").unwrap();
    look(&f.engine, 1, &merged(&branch, &head));
    let said = listed(&f, &name);
    assert_eq!((said["state"].as_str(), said["left"].clone()), (Some("merged"), json!(["notes.md"])), "{said}");
    assert_ne!(state(&f, &name), "closed");
    assert!(wt.join("notes.md").exists() && wt.join(".env").exists());

    // Asked to, a close that spares only what never needs saving refuses it too.
    let refused = f.engine.dispatch(Request::new(Actor::User, "session.close", json!({"session": name, "discard_leftovers": true})), Door::InProcess)
        .into_result().unwrap_err();
    assert_eq!(refused.code, "worktree.dirty", "{}", refused.message);
    assert!(wt.join("notes.md").exists());

    // Committed and never pushed: a commit the pull request does not hold.
    git(&wt, &["add", "notes.md"]);
    git(&wt, &["-c", "user.email=t@t", "-c", "user.name=t", "commit", "-q", "--no-verify", "-m", "notes"]);
    look(&f.engine, 1, &merged(&branch, &head));
    let said = listed(&f, &name);
    assert_eq!(said["commits_left"], 1, "{said}");
    assert!(said.get("left").is_none(), "{said}");
    assert_ne!(state(&f, &name), "closed");
    assert!(wt.join("notes.md").exists());

    // A tracked file changed and not committed.
    git(&wt, &["reset", "-q", "--soft", "HEAD~1"]);
    git(&wt, &["restore", "--staged", "notes.md"]);
    std::fs::remove_file(wt.join("notes.md")).unwrap();
    std::fs::write(wt.join("work.txt"), "done, then more\n").unwrap();
    look(&f.engine, 1, &merged(&branch, &head));
    assert_eq!(listed(&f, &name)["left"], json!(["work.txt"]));
    assert_ne!(state(&f, &name), "closed");
}

#[test]
fn a_chat_started_after_its_branch_merged_is_not_closed_for_it() {
    let f = fixture();
    let (name, branch, wt) = pushed_chat(&f);
    let head = git(&wt, &["rev-parse", "HEAD"]);
    asleep(&f, &name);
    settle_after(&f.engine, Duration::ZERO);
    let mut early = pr(7, "MERGED", &head);
    early.merged_at = "2026-01-01T00:00:00Z".into();
    let found = HashMap::from([(branch.clone(), Found { prs: vec![early], on_github: false, tip: None })]);
    look(&f.engine, 1, &|_: &Path, _: &[String]| Ok(found.clone()));
    assert_eq!(listed(&f, &name)["state"], "merged");
    assert_ne!(state(&f, &name), "closed");
    assert!(wt.exists());
}
