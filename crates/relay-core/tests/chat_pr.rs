//! A chat's pull request (`chat_pr`): what GitHub says of its branch reaches `chat.list` and
//! `chat.changed`, learned with GitHub stood in for.

use relay_bus::{Actor, Request};
use relay_core::chat_pr::{look, Found, Pr};
use relay_core::engine::{Door, Engine};
use relay_core::{Instance, Store};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::Arc;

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
    Pr { number, state: state.into(), conflicting: false, draft: false, url: format!("https://github.com/o/r/pull/{number}"), title: "Fix the list".into(), head: head.into() }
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
            assert_eq!(asked, std::slice::from_ref(&branch), "only the chat's branch is asked about");
            Ok(HashMap::from([(branch.clone(), Found { prs: prs.clone(), on_github })]))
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
