//! What moved on the shared branch under a session's files, told with its next hook's answer.

mod common;

use common::{committed_repo, engine_with_project, git, ok_as as ok};
use relay_bus::{Actor, Request};
use relay_core::chat_pr::{look, Found};
use relay_core::engine::{Door, Engine};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::Arc;

const TEN: &str = "one\ntwo\nthree\nfour\nfive\nsix\nseven\neight\nnine\nten\n";

struct Fixture {
    _root: tempfile::TempDir,
    repo: PathBuf,
    engine: Arc<Engine>,
}

fn fixture() -> Fixture {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let repo = base.join("ws/app");
    committed_repo(&repo, &[("a.txt", TEN), ("b.txt", TEN), ("c.txt", TEN), ("gone.txt", TEN), ("rock.bin", "\0one"), ("held/x.txt", TEN)]);
    let engine = engine_with_project(&base, &base.join("ws"), &repo);
    Fixture { _root: root, repo, engine }
}

struct Session<'a> { f: &'a Fixture, name: String, at: PathBuf }

impl Fixture {
    fn session(&self) -> Session<'_> {
        let made = ok(&self.engine, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}));
        Session { f: self, name: made["name"].as_str().unwrap().into(), at: made["worktree"].as_str().unwrap().into() }
    }
    /// Somebody else's commit on the shared branch.
    fn lands(&self, title: &str, files: &[(&str, Option<&str>)]) {
        for (path, text) in files {
            match text { Some(text) => std::fs::write(self.repo.join(path), text).unwrap(), None => std::fs::remove_file(self.repo.join(path)).unwrap() }
        }
        commit(&self.repo, title);
    }
}

fn commit(at: &Path, title: &str) {
    git(at, &["add", "-A"]);
    git(at, &["-c", "user.name=T", "-c", "user.email=t@example.test", "-c", "core.hooksPath=/dev/null", "commit", "-qm", title]);
}

impl Session<'_> {
    fn hook(&self, kind: &str, event: &str) -> Option<String> {
        let data = json!({"hook_event_name": event, "prompt": "Go on", "tool_name": "Edit"});
        let answer = self.f.engine.dispatch(Request::new(Actor::agent(&self.name), "session.report", json!({"session": self.name, "kind": kind, "data": data})), Door::InProcess);
        assert!(answer.ok, "{answer:?}");
        answer.told
    }
    fn begin(&self) {
        assert_eq!(self.hook("prompt", "UserPromptSubmit"), None, "nothing is known yet as the prompt goes");
    }
    /// What the session hears within a second of its turn's beginning, with a tool's answer.
    fn hears(&self) -> Option<String> {
        (0..50).find_map(|_| { std::thread::sleep(std::time::Duration::from_millis(20)); self.hook("tool_use", "PostToolUse") })
    }
    fn gate(&self, path: &str) {
        ok(&self.f.engine, Actor::agent(&self.name), "guardrail.gate", json!({"session": self.name, "kind": "write", "path": self.at.join(path), "new_text": "x"}));
    }
    fn write(&self, path: &str, text: &str) {
        std::fs::write(self.at.join(path), text).unwrap();
    }
    fn mail(&self) -> Vec<Value> {
        ok(&self.f.engine, Actor::agent(&self.name), "mailbox.list", json!({"unread_only": true}))["messages"].as_array().unwrap().clone()
    }
}

#[test]
fn a_turn_begins_with_what_moved_under_its_files_told_once() {
    let f = fixture();
    let s = f.session();
    s.write("a.txt", &TEN.replace("two", "TWO"));
    s.write("b.txt", &TEN.replace("two", "TWO"));
    s.write("rock.bin", "\0mine");
    s.write("gone.txt", &TEN.replace("two", "TWO"));
    commit(&s.at, "Own work");
    s.write("c.txt", &TEN.replace("nine", "NINE"));
    ok(&f.engine, Actor::agent(&s.name), "session.claim", json!({"paths": ["held"]}));
    s.begin();
    assert_eq!(s.hears(), None, "nothing moved");
    s.hook("stop", "Stop");

    f.lands("Louder \u{2014} everywhere", &[("a.txt", Some(&TEN.replace("two", "too"))), ("b.txt", Some(&TEN.replace("nine", "NINE"))), ("c.txt", Some(&TEN.replace("nine", "NINE"))),
        ("gone.txt", None), ("rock.bin", Some("\0theirs")), ("held/x.txt", Some("x\n")), ("elsewhere.txt", Some("new\n"))]);
    s.begin();
    let told = s.hears().expect("it moved");
    assert_eq!(told, "Relay: main changed files you work on: rock.bin (not text: only one version can stay), a.txt (the same places as yours), gone.txt (deleted there), \
        b.txt, held/x.txt (\u{201c}Louder \u{2014} everywhere\u{201d}). Take it in before you change them further.");
    assert_eq!(s.hears(), None, "once");
    s.hook("stop", "Stop");
    s.begin();
    assert_eq!(s.hears(), None, "nor in the next turn");
    s.hook("stop", "Stop");

    // A newer version of one of them is news again, and only that one.
    f.lands("Once more", &[("b.txt", Some(&TEN.replace("nine", "nine!")))]);
    s.begin();
    let told = s.hears().unwrap();
    assert!(told.contains("b.txt (\u{201c}") && !told.contains("a.txt"), "{told}");
    // Taken in: nothing is behind any more.
    s.hook("stop", "Stop");
    f.lands("And again", &[("held/x.txt", Some("y\n"))]);
    git(&s.at, &["-c", "user.name=T", "-c", "user.email=t@example.test", "-c", "core.hooksPath=/dev/null", "merge", "-q", "-s", "ours", "main", "-m", "In"]);
    s.begin();
    assert_eq!(s.hears(), None);
}

#[test]
fn a_file_that_moved_is_told_as_it_is_first_written_and_a_move_in_the_middle_of_a_turn_at_once() {
    let f = fixture();
    let (s, other) = (f.session(), f.session());
    f.lands("First", &[("a.txt", Some("a\n"))]);
    s.begin();
    other.begin();
    assert_eq!(s.hears(), None, "it touches none of them");
    s.gate("b.txt");
    assert_eq!(s.hook("tool_use", "PostToolUse"), None);
    s.gate("a.txt");
    assert_eq!(s.hook("notification", "Notification"), None, "a hook whose answer nobody reads does not spend it");
    assert!(s.hook("tool_use", "PostToolUse").unwrap().contains("main changed files you work on: a.txt (\u{201c}First\u{201d})"));
    s.write("b.txt", &TEN.replace("two", "TWO"));

    // It moves again while the turn runs: seen as the pull requests are looked at.
    f.lands("Second", &[("b.txt", Some(&TEN.replace("two", "too")))]);
    look(&f.engine, 1, &|_, asked: &[String]| Ok(asked.iter().map(|branch| (branch.clone(), Found::default())).collect::<HashMap<_, _>>()));
    assert!(s.hook("tool_use", "PostToolUse").unwrap().contains("b.txt (the same places as yours)"));
    assert_eq!(other.hook("tool_use", "PostToolUse"), None);
}

/// It moved on GitHub and nobody here fetched: GitHub's answer says so, and it is fetched.
#[test]
fn a_move_on_github_is_fetched_when_githubs_answer_shows_it() {
    let f = fixture();
    let origin = f.repo.parent().unwrap().parent().unwrap().join("origin.git");
    git(&f.repo, &["clone", "-q", "--bare", ".", origin.to_str().unwrap()]);
    git(&f.repo, &["remote", "add", "origin", origin.to_str().unwrap()]);
    git(&f.repo, &["fetch", "-q", "origin"]);
    let s = f.session();
    s.write("a.txt", &TEN.replace("two", "TWO"));
    s.begin();
    assert_eq!(s.hears(), None);
    let elsewhere = origin.with_file_name("elsewhere");
    git(&f.repo, &["clone", "-q", origin.to_str().unwrap(), elsewhere.to_str().unwrap()]);
    std::fs::write(elsewhere.join("a.txt"), TEN.replace("nine", "NINE")).unwrap();
    commit(&elsewhere, "From another PC");
    git(&elsewhere, &["push", "-q", "origin", "HEAD:main"]);
    let tip = git(&elsewhere, &["rev-parse", "HEAD"]).trim().to_string();
    look(&f.engine, 1, &|_, asked: &[String]| Ok(asked.iter().map(|branch| (branch.clone(), Found { tip: (branch == "main").then(|| tip.clone()), ..Found::default() })).collect()));
    assert!(s.hook("tool_use", "PostToolUse").unwrap().starts_with("Relay: origin/main changed files you work on: a.txt (\u{201c}From another PC\u{201d})"));
    assert!(s.mail().is_empty());
}
