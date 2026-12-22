//! Undo points (`undo.*`): the files as they were before a turn, whatever happened since. Turns are
//! what the hooks say of them: a prompt, a gate before each tool, a stop.

mod common;

use common::{call_as as call, committed_repo, engine_with_project, git, ok_as as ok, refused};
use relay_bus::Actor;
use relay_core::engine::Engine;
use serde_json::{json, Value};
use std::os::unix::fs::PermissionsExt;
use std::path::{Path, PathBuf};
use std::sync::Arc;

const TEN: &str = "one\ntwo\nthree\nfour\nfive\nsix\nseven\neight\nnine\nten\n";

struct Fixture {
    _root: tempfile::TempDir,
    repo: PathBuf,
    engine: Arc<Engine>,
}

struct Session<'a> {
    f: &'a Fixture,
    name: String,
    at: PathBuf,
}

fn fixture() -> Fixture {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let repo = base.join("ws/app");
    committed_repo(&repo, &[("ten.txt", TEN), ("gone.txt", "still here\n"), ("src/run.sh", "#!/bin/sh\n"), ("other.txt", "other\n")]);
    let engine = engine_with_project(&base, &base.join("ws"), &repo);
    Fixture { _root: root, repo, engine }
}

impl Fixture {
    fn session(&self, more: Value) -> Session<'_> {
        let mut asked = json!({"project_id": 1, "provider": "claude", "role": "builder"});
        asked.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        let made = ok(&self.engine, Actor::User, "session.create", asked);
        let session = Session { f: self, name: made["name"].as_str().unwrap().into(), at: made["worktree"].as_str().unwrap().into() };
        for (key, value) in [("user.name", "T"), ("user.email", "t@example.test")] {
            git(&session.at, &["config", key, value]);
        }
        session
    }
}

impl Session<'_> {
    fn agent(&self) -> Actor {
        Actor::agent(&self.name)
    }
    fn report(&self, kind: &str, data: Value) {
        ok(&self.f.engine, self.agent(), "session.report", json!({"session": self.name, "kind": kind, "data": data}));
    }
    fn begin(&self, said: &str) {
        self.report("prompt", json!({"prompt": said}));
    }
    /// What the hook asks before a command, or before a write of `path`.
    fn gate(&self, path: Option<&str>) {
        let asked = match path {
            Some(path) => json!({"session": self.name, "kind": "write", "path": self.at.join(path), "new_text": "x"}),
            None => json!({"session": self.name, "kind": "exec", "command": "make", "cwd": self.at}),
        };
        ok(&self.f.engine, self.agent(), "guardrail.gate", asked);
    }
    fn stop(&self) {
        self.report("stop", json!({}));
    }
    fn turn(&self, said: &str, work: impl FnOnce(&Path)) {
        self.begin(said);
        self.gate(None);
        work(&self.at);
        self.stop();
        self.points();
    }
    fn points(&self) -> Vec<Value> {
        ok(&self.f.engine, Actor::User, "undo.points", json!({"session": self.name}))["points"].as_array().unwrap().clone()
    }
    fn back(&self, point: u32) -> Value {
        ok(&self.f.engine, Actor::User, "undo.back", json!({"session": self.name, "point": point}))
    }
    fn read(&self, path: &str) -> String {
        std::fs::read_to_string(self.at.join(path)).unwrap()
    }
    fn write(&self, path: &str, text: &str) {
        write(&self.at, path, text);
    }
}

fn write(at: &Path, path: &str, text: &str) {
    std::fs::create_dir_all(at.join(path).parent().unwrap()).unwrap();
    std::fs::write(at.join(path), text).unwrap();
}

fn strings(value: &Value) -> Vec<&str> {
    value.as_array().unwrap().iter().map(|one| one.as_str().unwrap()).collect()
}

#[test]
fn a_turn_is_taken_back_whole_and_that_can_be_taken_back_too() {
    let f = fixture();
    let s = f.session(json!({}));
    s.turn("What does this do?", |_| {});
    assert_eq!(s.points().len(), 0, "a turn that changed nothing leaves no point");

    s.write("mine.txt", "written by hand before\n");
    let work = |at: &Path| {
        write(at, "ten.txt", &TEN.replace("two", "TWO"));
        write(at, "new/deep/file.txt", "new\n");
        write(at, "mine.txt", "changed by the turn\n");
        std::fs::remove_file(at.join("gone.txt")).unwrap();
        std::fs::set_permissions(at.join("src/run.sh"), std::fs::Permissions::from_mode(0o755)).unwrap();
        std::os::unix::fs::symlink("ten.txt", at.join("link")).unwrap();
        git(at, &["add", "new"]);
    };
    s.turn("Change everything\nplease", work);
    s.turn("Then more", |at| write(at, "ten.txt", &TEN.replace("two", "TWO").replace("nine", "NINE")));
    let points = s.points();
    assert_eq!(points.iter().map(|point| (point["point"].as_i64().unwrap(), point["said"].as_str().unwrap(), point["files"].as_i64().unwrap())).collect::<Vec<_>>(),
        [(2, "Then more", 1), (1, "Change everything", 6)]);

    let look = ok(&f.engine, Actor::User, "undo.look", json!({"session": s.name, "point": 1}));
    assert_eq!(strings(&look["files"]), ["gone.txt", "link", "mine.txt", "new/deep/file.txt", "src/run.sh", "ten.txt"]);
    assert!(s.read("ten.txt").contains("TWO"), "only looked");

    let out = s.back(1);
    assert_eq!((strings(&out["files"]).len(), out["left"].as_array().unwrap().len(), out["undo"].as_i64()), (6, 0, Some(3)), "{out}");
    assert_eq!((s.read("ten.txt").as_str(), s.read("gone.txt").as_str(), s.read("mine.txt").as_str()), (TEN, "still here\n", "written by hand before\n"));
    assert!(!s.at.join("new").exists() && std::fs::symlink_metadata(s.at.join("link")).is_err(), "what the turn made is gone, its folders too");
    assert_eq!(std::fs::metadata(s.at.join("src/run.sh")).unwrap().permissions().mode() & 0o111, 0);
    assert_eq!(git(&s.at, &["status", "--porcelain"]).trim(), "?? mine.txt", "nothing of it is staged either");

    // Back to before going back, and to before that again.
    s.back(3);
    assert!(s.read("ten.txt").contains("TWO") && s.read("ten.txt").contains("NINE") && !s.at.join("gone.txt").exists());
    assert_eq!((s.read("mine.txt").as_str(), s.read("new/deep/file.txt").as_str()), ("changed by the turn\n", "new\n"));
    assert_eq!(std::fs::read_link(s.at.join("link")).unwrap(), Path::new("ten.txt"));
    assert_eq!(std::fs::metadata(s.at.join("src/run.sh")).unwrap().permissions().mode() & 0o111, 0o111);
    s.back(2);
    assert!(s.read("ten.txt").contains("TWO") && !s.read("ten.txt").contains("NINE"), "the first turn stays");
}

#[test]
fn what_changed_since_is_kept_and_a_file_where_the_two_meet_is_left() {
    let f = fixture();
    let s = f.session(json!({}));
    s.turn("Shout", |at| {
        write(at, "ten.txt", &TEN.replace("two", "TWO"));
        write(at, "other.txt", "OTHER\n");
        write(at, "gone.txt", "changed\n");
    });
    // The person since: another place of one file, the same place of another, a file of their own.
    s.write("ten.txt", &TEN.replace("two", "TWO").replace("nine", "nine and a half"));
    s.write("other.txt", "OTHER, really\n");
    s.write("theirs.txt", "theirs\n");
    let out = s.back(1);
    assert_eq!((strings(&out["files"]), strings(&out["merged"])), (vec!["gone.txt", "ten.txt"], vec!["ten.txt"]), "{out}");
    assert_eq!((out["left"][0]["path"].as_str(), out["left"][0]["why"].as_str()), (Some("other.txt"), Some("it changed since, in the same places")));
    assert_eq!(s.read("ten.txt"), TEN.replace("nine", "nine and a half"));
    assert_eq!((s.read("other.txt").as_str(), s.read("theirs.txt").as_str()), ("OTHER, really\n", "theirs\n"));
    // Only what is named.
    s.turn("Again", |at| { write(at, "src/a.txt", "a\n"); write(at, "b.txt", "b\n"); });
    let out = ok(&f.engine, Actor::User, "undo.back", json!({"session": s.name, "point": 3, "paths": ["src"]}));
    assert_eq!(strings(&out["files"]), ["src/a.txt"]);
    assert!(s.at.join("b.txt").exists());
    assert_eq!(refused(call(&f.engine, Actor::User, "undo.back", json!({"session": s.name, "point": 99}))).code, "undo.point_unknown");
}

/// A turn that commits, takes in what others put on the shared branch and commits again: going back
/// takes out its own work, committed or not, and leaves theirs and every commit.
#[test]
fn the_commits_of_others_taken_in_meanwhile_stay() {
    let f = fixture();
    let s = f.session(json!({}));
    s.turn("Fix it and land it", |at| {
        write(at, "ten.txt", &TEN.replace("two", "TWO"));
        write(at, "own.txt", "own\n");
        git(at, &["add", "-A"]);
        git(at, &["-c", "core.hooksPath=/dev/null", "commit", "-qm", "Own work"]);
        // Another session lands on main meanwhile, in the same file too.
        write(&f.repo, "ten.txt", &TEN.replace("nine", "NINE"));
        write(&f.repo, "landed.txt", "landed\n");
        std::fs::remove_file(f.repo.join("gone.txt")).unwrap();
        git(&f.repo, &["add", "-A"]);
        git(&f.repo, &["-c", "core.hooksPath=/dev/null", "commit", "-qm", "Theirs"]);
        git(at, &["-c", "core.hooksPath=/dev/null", "rebase", "-q", "main"]);
        write(at, "other.txt", "OTHER\n");
        git(at, &["-c", "core.hooksPath=/dev/null", "commit", "-qam", "More own work"]);
        write(at, "own.txt", "own, not committed\n");
    });
    let points = s.points();
    assert_eq!(strings(&points[0]["paths"]), ["other.txt", "own.txt", "ten.txt"], "theirs is not the turn's");
    let head = git(&s.at, &["rev-parse", "HEAD"]);
    let out = s.back(1);
    assert_eq!((strings(&out["files"]).len(), out["left"].as_array().unwrap().len()), (3, 0), "{out}");
    assert_eq!(s.read("ten.txt"), TEN.replace("nine", "NINE"));
    assert_eq!((s.read("other.txt").as_str(), s.read("landed.txt").as_str()), ("other\n", "landed\n"));
    assert!(!s.at.join("own.txt").exists() && !s.at.join("gone.txt").exists());
    assert_eq!(git(&s.at, &["rev-parse", "HEAD"]), head, "the commits stay");
}

#[test]
fn another_sessions_work_in_the_same_folder_is_not_touched() {
    let f = fixture();
    let (a, b) = (f.session(json!({"worktree": "primary"})), f.session(json!({"worktree": "primary"})));
    assert_eq!(a.at, b.at);
    a.begin("A's work");
    a.gate(Some("a.txt"));
    a.write("a.txt", "a\n");
    b.begin("B's work");
    b.gate(Some("b.txt"));
    b.write("b.txt", "b\n");
    a.gate(Some("b.txt"));
    a.gate(None);
    a.write("made-by-a-command.txt", "whose?\n");
    a.stop();
    let points = a.points();
    assert_eq!((strings(&points[0]["paths"]), points[0]["shared"].as_i64()), (vec!["a.txt"], Some(2)), "{points:?}");
    b.stop();
    let out = a.back(1);
    assert_eq!(strings(&out["files"]), ["a.txt"]);
    assert_eq!(out["left"].as_array().unwrap().iter().map(|left| left["path"].as_str().unwrap()).collect::<Vec<_>>(), ["b.txt", "made-by-a-command.txt"]);
    assert_eq!(a.read("b.txt"), "b\n");
    // Alone in the folder again, a session's commands are its own.
    a.turn("On its own", |at| write(at, "alone.txt", "a\n"));
    assert_eq!(strings(&a.points()[0]["paths"]), ["alone.txt"]);
}

#[test]
fn the_person_waits_for_the_turn_and_the_agent_undoes_its_own_within_it() {
    let f = fixture();
    let (s, other) = (f.session(json!({})), f.session(json!({})));
    f.engine.store.with_tx(|tx| { tx.execute("UPDATE sessions SET state='running' WHERE name=?1", [&s.name])?; Ok(()) }).unwrap();
    s.turn("First", |at| write(at, "ten.txt", "first\n"));
    s.begin("Second");
    s.gate(None);
    s.write("ten.txt", "second\n");
    let undo = |actor, point| call(&f.engine, actor, "undo.back", json!({"session": s.name, "point": point}));
    assert_eq!(refused(undo(Actor::User, 1)).code, "undo.running");
    assert_eq!(refused(undo(other.agent(), 1)).code, "actor.scope");
    // Its own, in the turn it is in: back to the first turn's end, and on from there.
    ok(&f.engine, s.agent(), "undo.back", json!({"session": s.name, "point": 2}));
    assert_eq!(s.read("ten.txt"), "first\n");
    s.write("after.txt", "after\n");
    s.stop();
    let points = s.points();
    assert_eq!(points.iter().map(|point| (point["kind"].as_str().unwrap(), strings(&point["paths"]))).collect::<Vec<_>>(),
        [("turn", vec!["after.txt"]), ("undo", vec!["ten.txt"]), ("turn", vec!["ten.txt"]), ("turn", vec!["ten.txt"])]);
    // The points go with their session.
    let id = ok(&f.engine, Actor::User, "session.get", json!({"session": s.name}))["id"].as_i64().unwrap();
    let kept = f.engine.store.path().with_file_name("undo").join(id.to_string());
    assert!(kept.join("files").is_dir());
    ok(&f.engine, Actor::User, "session.close", json!({"session": s.name, "discard_changes": true}));
    for _ in 0..200 {
        if !kept.exists() { return; }
        std::thread::sleep(std::time::Duration::from_millis(20));
    }
    panic!("the points outlived their session");
}

/// Relay stopped in the middle of a turn: what the turn did until then can still be taken back.
#[test]
fn a_turn_cut_off_by_a_restart_has_a_point_too() {
    let f = fixture();
    let s = f.session(json!({}));
    s.begin("Half done");
    s.gate(None);
    s.write("ten.txt", "half\n");
    let store = f.engine.store.path().to_path_buf();
    let again = Engine::new(relay_core::Instance::Test, relay_core::Store::open(&store, false).unwrap());
    relay_core::undo::sweep(&again);
    // As recovery leaves a session whose agent went with the engine.
    again.store.with_tx(|tx| { tx.execute("UPDATE sessions SET state='restorable'", [])?; Ok(()) }).unwrap();
    let points = ok(&again, Actor::User, "undo.points", json!({"session": s.name}));
    assert_eq!((points["points"][0]["said"].as_str(), strings(&points["points"][0]["paths"])), (Some("Half done"), vec!["ten.txt"]));
    ok(&again, Actor::User, "undo.back", json!({"session": s.name, "point": 1}));
    assert_eq!(s.read("ten.txt"), TEN);
}

/// Copies made before a call in the project's own folder took files away: listed, put back by the
/// person or the agent, and not of another checkout.
#[test]
fn kept_copies_are_listed_and_put_back() {
    use relay_core::undo::aside;
    let f = fixture();
    let s = f.session(json!({"worktree": "primary"}));
    assert_eq!(std::fs::canonicalize(&s.at).unwrap(), std::fs::canonicalize(&f.repo).unwrap());
    std::fs::create_dir_all(f.repo.join("Saved")).unwrap();
    std::fs::write(f.repo.join("Saved/a.txt"), "mine\n").unwrap();
    std::fs::write(f.repo.join("notes.md"), "notes\n").unwrap();
    let dir = aside::dir(f.engine.store.path());
    let losses = ["Saved", "notes.md"].map(|path| aside::Loss { path: f.repo.join(path), over: false, of: aside::Of::All });
    aside::keep(&f.repo, &dir, &s.name, &losses, &[]).unwrap();
    std::fs::remove_dir_all(f.repo.join("Saved")).unwrap();
    std::fs::write(f.repo.join("notes.md"), "gone\n").unwrap();
    let listed = ok(&f.engine, s.agent(), "undo.copies", json!({"session": s.name}));
    assert_eq!(listed["copies"][0]["paths"], json!(["Saved/a.txt", "notes.md"]));
    assert_eq!((&listed["copies"][0]["by"], &listed["copies"][0]["bytes"]), (&json!(s.name), &json!(11)));
    assert_eq!(ok(&f.engine, Actor::User, "undo.copies", json!({"session": s.name, "path": "src"}))["copies"], json!([]));
    let back = ok(&f.engine, s.agent(), "undo.restore", json!({"session": s.name, "copy": 1, "paths": ["Saved"]}));
    assert_eq!(back["files"], json!(["Saved/a.txt"]));
    let back = ok(&f.engine, Actor::User, "undo.restore", json!({"session": s.name, "copy": 1}));
    assert_eq!((std::fs::read_to_string(f.repo.join("Saved/a.txt")).unwrap(), std::fs::read_to_string(f.repo.join("notes.md")).unwrap()), ("mine\n".into(), "notes\n".into()));
    ok(&f.engine, Actor::User, "undo.restore", json!({"session": s.name, "copy": back["undo"], "paths": ["notes.md"]}));
    assert_eq!(std::fs::read_to_string(f.repo.join("notes.md")).unwrap(), "gone\n");
    let other = f.session(json!({}));
    assert_eq!(ok(&f.engine, Actor::User, "undo.copies", json!({"session": other.name}))["copies"], json!([]));
    assert_eq!(refused(call(&f.engine, Actor::User, "undo.restore", json!({"session": other.name, "copy": 1}))).code, "undo.copy_unknown");
}
