//! What an agent asks the person (D171): who may ask and answer, what the answer carries, and
//! that it reaches a session that has gone to sleep waiting for it.

mod common;

use common::{call_as as call, committed_repo, engine_with_project, ok_as as ok, refused, wait_until};
use relay_bus::{Actor, BusError};
use relay_core::engine::Engine;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::Arc;

struct Fixture {
    root: tempfile::TempDir,
    e: Arc<Engine>,
    /// The session that asks, and where it works.
    a: String,
    worktree: PathBuf,
    b: String,
}

fn fixture() -> Fixture {
    let root = tempfile::tempdir().unwrap();
    let base = std::fs::canonicalize(root.path()).unwrap();
    let (ws, repo) = (base.join("ws"), base.join("ws/app"));
    committed_repo(&repo, &[("README.md", "hi\n")]);
    let e = engine_with_project(&base, &ws, &repo);
    let made = |role: &str| ok(&e, Actor::User, "session.create", json!({"project_id": 1, "provider": "claude", "role": role}));
    let (a, b) = (made("builder"), made("docs"));
    let name = |s: &Value| s["name"].as_str().unwrap().to_string();
    let worktree = PathBuf::from(a["worktree"].as_str().unwrap());
    Fixture { root, a: name(&a), b: name(&b), worktree, e }
}

fn refusal(e: &Engine, actor: Actor, op: &str, payload: Value) -> BusError {
    refused(call(e, actor, op, payload))
}

fn mail(f: &Fixture, who: &str) -> Vec<String> {
    let got = ok(&f.e, Actor::agent(who), "mailbox.list", json!({"unread_only": true}));
    got["messages"].as_array().unwrap().iter().map(|m| m["text"].as_str().unwrap().to_string()).collect()
}

/// The middle pixel of a PNG.
fn middle(p: &Value) -> u8 {
    let mut reader = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(p["path"].as_str().unwrap()).unwrap())).read_info().unwrap();
    let mut pixels = vec![0; reader.output_buffer_size().unwrap()];
    let at = reader.next_frame(&mut pixels).unwrap();
    pixels[(at.height as usize / 2 * at.width as usize + at.width as usize / 2) * 3]
}

/// Whether this machine can make and read a clip. Without ffmpeg Relay cannot either.
fn no_ffmpeg() -> bool {
    let none = which::which("ffmpeg").is_err() || which::which("ffprobe").is_err();
    if none { eprintln!("skipped: no ffmpeg here"); }
    none
}

fn film(path: &Path, seconds: u32, colour: &str) {
    let out = Command::new("ffmpeg").args(["-v", "error", "-y", "-f", "lavfi", "-i"])
        .arg(format!("color=c={colour}:s=320x180:r=10:d={seconds}")).args(["-pix_fmt", "yuv420p"]).arg(path).output().unwrap();
    assert!(out.status.success(), "{}", String::from_utf8_lossy(&out.stderr));
}

#[test]
fn a_question_waits_for_the_person_and_only_they_answer_it() {
    let f = fixture();
    let asked = ok(&f.e, Actor::agent(&f.a), "ask.question", json!({"question": " Remove the old maps? ", "detail": "They take 4 GB."}));
    assert_eq!((&asked["title"], &asked["state"], &asked["session"]), (&json!("Remove the old maps?"), &json!("open"), &json!(f.a)));
    let id = asked["id"].clone();

    let waiting = ok(&f.e, Actor::User, "ask.waiting", json!({}));
    assert_eq!(waiting["asks"][0]["id"], id);
    let notices = ok(&f.e, Actor::User, "notify.list", json!({}));
    assert!(notices.to_string().contains("Remove the old maps? They take 4 GB."), "{notices}");

    // Its asker, a peer: neither can say yes for the person, or see everyone's list.
    for who in [&f.a, &f.b] {
        assert!(!call(&f.e, Actor::agent(who), "ask.answer", json!({"ask_id": id, "yes": true})).ok);
        assert!(!call(&f.e, Actor::agent(who), "ask.waiting", json!({})).ok);
    }
    assert_eq!(refusal(&f.e, Actor::agent(&f.b), "ask.withdraw", json!({"ask_id": id})).code, "actor.scope");
    assert_eq!(refusal(&f.e, Actor::User, "ask.answer", json!({"ask_id": id})).code, "ask.answer");

    let done = ok(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "yes": true, "note": "keep the first"}));
    assert_eq!((&done["state"], &done["answer"]["yes"], &done["answer"]["note"]), (&json!("answered"), &json!(true), &json!("keep the first")));
    wait_until("the answer reaches its session", || !mail(&f, &f.a).is_empty());
    let told = mail(&f, &f.a).remove(0);
    assert!(told.contains("\"Remove the old maps?\"") && told.contains(": yes.") && told.contains("keep the first"), "{told}");
    assert!(mail(&f, &f.b).is_empty());
    assert_eq!(refusal(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "yes": false})).code, "ask.answered");
    assert_eq!(ok(&f.e, Actor::User, "ask.waiting", json!({}))["asks"], json!([]));
    assert_eq!(ok(&f.e, Actor::User, "notify.list", json!({"unread_only": true}))["notifications"], json!([]), "its notice is read");
}

/// A closed session's questions go with it: the person is not left with one whose answer nobody
/// hears.
#[test]
fn a_closed_sessions_open_questions_are_taken_back() {
    let f = fixture();
    let id = ok(&f.e, Actor::agent(&f.a), "ask.question", json!({"question": "Ship it?"}))["id"].clone();
    ok(&f.e, Actor::User, "session.close", json!({"session": f.a}));
    assert_eq!(ok(&f.e, Actor::User, "ask.get", json!({"ask_id": id}))["state"], "withdrawn");
    assert_eq!(ok(&f.e, Actor::User, "ask.waiting", json!({}))["asks"], json!([]));
    let unread = ok(&f.e, Actor::User, "notify.list", json!({"unread_only": true}));
    assert!(!unread["notifications"].as_array().unwrap().iter().any(|n| n["body"].as_str().unwrap().contains("Ship it?")), "{unread}");
}

#[test]
fn options_are_chosen_by_number_and_a_question_can_be_taken_back() {
    let f = fixture();
    let a = || Actor::agent(&f.a);
    for bad in [json!({"question": ""}), json!({"question": "x", "options": ["one"]}), json!({"question": "x", "options": ["1", "2", "3", "4", "5", "6", "7"]})] {
        assert!(!call(&f.e, a(), "ask.question", bad.clone()).ok, "{bad}");
    }
    let asked = ok(&f.e, a(), "ask.question", json!({"question": "Which engine?", "options": ["Unreal", "Godot"]}));
    let id = asked["id"].clone();
    for bad in [json!({"choice": 0}), json!({"choice": 3}), json!({"yes": true})] {
        let mut bad = bad;
        bad["ask_id"] = id.clone();
        assert_eq!(refusal(&f.e, Actor::User, "ask.answer", bad).code, "ask.answer");
    }
    assert_eq!(ok(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "choice": 2}))["answer"]["chosen"], "Godot");

    let id = ok(&f.e, a(), "ask.question", json!({"question": "Still needed?"}))["id"].clone();
    assert_eq!(ok(&f.e, a(), "ask.withdraw", json!({"ask_id": id}))["state"], "withdrawn");
    assert_eq!(refusal(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "yes": true})).code, "ask.withdrawn");

    // Closed by the person: the session hears that it is no yes.
    let id = ok(&f.e, a(), "ask.question", json!({"question": "Ship it?"}))["id"].clone();
    ok(&f.e, Actor::User, "ask.withdraw", json!({"ask_id": id}));
    wait_until("the session hears it was closed", || mail(&f, &f.a).iter().any(|m| m.contains("closed \"Ship it?\"") && m.contains("do not take it as a yes")));

    for _ in 0..12 {
        ok(&f.e, a(), "ask.question", json!({"question": "More?"}));
    }
    assert_eq!(refusal(&f.e, a(), "ask.question", json!({"question": "More?"})).code, "ask.too_many");
}

#[test]
fn a_note_on_a_clip_comes_back_with_its_moment_and_pictures() {
    if no_ffmpeg() { return }
    let f = fixture();
    film(&f.worktree.join("take.mp4"), 4, "gray");
    let a = || Actor::agent(&f.a);
    let asked = ok(&f.e, a(), "ask.review", json!({"path": "take.mp4", "title": "Opening shot", "question": "Is the hand right?"}));
    let (id, clip) = (asked["id"].clone(), &asked["clips"][0]);
    assert_eq!((&clip["width"], &clip["height"], &clip["fps"], &clip["media"]), (&json!(320), &json!(180), &json!(10.0), &json!("video")));
    let kept = PathBuf::from(clip["path"].as_str().unwrap());
    assert!(kept.starts_with(f.e.store.asks_dir()) && Path::new(clip["poster"].as_str().unwrap()).is_file());
    // The agent renders over its file: what the person sees is what was sent.
    std::fs::write(f.worktree.join("take.mp4"), "half a render").unwrap();

    for bad in [json!([{"text": " "}]), json!([{"text": "x", "spot": [9.0, 0.0]}])] {
        assert_eq!(refusal(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "notes": bad})).code, "ask.answer");
    }
    let done = ok(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "notes": [
        {"text": "too fast", "at_ms": 3990.0},
        {"text": "wrist bends", "at_ms": 2050.0, "strokes": [[[0.25, 0.5], [0.75, 0.5]]]},
        {"text": "lovely light"},
    ]}));
    let notes = done["answer"]["notes"].as_array().unwrap();
    assert_eq!(notes.iter().map(|n| n["text"].as_str().unwrap()).collect::<Vec<_>>(), ["lovely light", "wrist bends", "too fast"], "in the clip's order");
    assert_eq!((&notes[1]["frame"], notes[0]["pictures"].as_array()), (&json!(20), None));
    let pictures = notes[1]["pictures"].as_array().unwrap();
    assert_eq!(pictures.iter().map(|p| (p["at_ms"].as_f64().unwrap(), p["drawn"].as_bool().unwrap())).collect::<Vec<_>>(), [(2050.0, true), (1550.0, false), (2550.0, false)]);
    // Their line is on the picture of the moment, and not on the others.
    assert_eq!((middle(&pictures[0]), middle(&pictures[1]) < 200), (255, true));
    // A note in the clip's last moments still gets its picture.
    assert_eq!(notes[2]["pictures"][0]["at_ms"], 3900.0);

    wait_until("the notes reach the session", || !mail(&f, &f.a).is_empty());
    let told = mail(&f, &f.a).remove(0);
    assert!(told.contains("Note 2 at 0:02.0 (frame 20): \"wrist bends\" Picture with their drawing: /"), "{told}");
    assert_eq!(ok(&f.e, a(), "ask.get", json!({"ask_id": id}))["answer"]["notes"].as_array().unwrap().len(), 3);
}

/// The person notes what is on their screen: the picture an agent gets is that frame, not the
/// one after it, wherever in the frame's time they stopped.
#[test]
fn a_note_is_pictured_on_the_very_frame_it_was_left_on() {
    if no_ffmpeg() { return }
    let f = fixture();
    // Each frame a step lighter than the last.
    let made = Command::new("ffmpeg").args(["-v", "error", "-f", "lavfi", "-i", "color=c=black:s=64x64:r=10:d=2,geq=lum='16+N*10':cb=128:cr=128", "-crf", "1", "-pix_fmt", "yuv420p"])
        .arg(f.worktree.join("steps.mp4")).output().unwrap();
    assert!(made.status.success(), "{}", String::from_utf8_lossy(&made.stderr));
    let id = ok(&f.e, Actor::agent(&f.a), "ask.review", json!({"path": "steps.mp4"}))["id"].clone();
    let at = [0.0, 500.0, 750.0, 1299.0, 1950.0];
    let notes: Vec<Value> = at.iter().map(|at| json!({"text": "x", "at_ms": at})).collect();
    let done = ok(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "notes": notes}));
    for (n, frame) in [0, 5, 7, 12, 19].into_iter().enumerate() {
        let note = &done["answer"]["notes"][n];
        let shade = (f64::from(middle(&note["pictures"][0])) * 219.0 / 255.0 / 10.0).round() as i64;
        assert_eq!((note["frame"].as_i64().unwrap(), shade), (frame, frame), "at {} ms", at[n]);
    }
}

#[test]
fn a_pick_is_of_one_kind_and_names_the_version_chosen() {
    if no_ffmpeg() { return }
    let f = fixture();
    let a = || Actor::agent(&f.a);
    film(&f.worktree.join("one.mp4"), 1, "red");
    film(&f.worktree.join("two.mp4"), 1, "blue");
    let picture = Command::new("ffmpeg").args(["-v", "error", "-f", "lavfi", "-i", "color=c=red:s=64x64:d=1", "-frames:v", "1"]).arg(f.worktree.join("p.png")).output().unwrap();
    assert!(picture.status.success());
    let mixed = json!({"question": "Which?", "versions": [{"path": "one.mp4"}, {"path": "p.png"}]});
    assert_eq!(refusal(&f.e, a(), "ask.pick", mixed).code, "ask.versions");
    assert_eq!(refusal(&f.e, a(), "ask.pick", json!({"question": "Which?", "versions": [{"path": "one.mp4"}, {"path": "gone.mp4"}]})).code, "ask.file");
    assert_eq!(refusal(&f.e, a(), "ask.review", json!({"path": "README.md"})).code, "ask.media");
    assert_eq!(std::fs::read_dir(f.e.store.asks_dir()).into_iter().flatten().count(), 0, "a refused question leaves no files");

    let id = ok(&f.e, a(), "ask.pick", json!({"question": "Which?", "versions": [{"path": "one.mp4", "label": "warm"}, {"path": "two.mp4"}]}))["id"].clone();
    let done = ok(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "choice": 1, "note": "calmer"}));
    assert_eq!((&done["answer"]["choice"], &done["answer"]["chosen"]), (&json!(1), &json!("warm")));
    let id = ok(&f.e, a(), "ask.pick", json!({"question": "Which?", "versions": [{"path": "one.mp4"}, {"path": "two.mp4"}]}))["id"].clone();
    ok(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "yes": false}));
    wait_until("both answers arrive", || mail(&f, &f.a).len() == 2);
    let told = mail(&f, &f.a).join("\n");
    assert!(told.contains("version 1, warm. They added: \"calmer\"") && told.contains("none of these"), "{told}");
}

/// The case this exists for: a session that asked, ended its turn and sleeps at its prompt. The
/// answer is typed there and starts a turn, and so is the answer to a guardrail request.
#[test]
fn an_answer_wakes_a_session_asleep_at_its_prompt() {
    let f = fixture();
    let provider = f.root.path().join("fake-claude.sh");
    std::fs::write(&provider, "#!/bin/sh\necho ready\nwhile IFS= read -r line; do echo \"echo:$line\"; done\n").unwrap();
    use std::os::unix::fs::PermissionsExt;
    std::fs::set_permissions(&provider, std::fs::Permissions::from_mode(0o755)).unwrap();
    ok(&f.e, Actor::User, "settings.set", json!({"path": "providers.claude.path", "value": provider}));
    ok(&f.e, Actor::User, "session.spawn", json!({"session": f.a}));
    let session: i64 = f.e.store.lock().query_row("SELECT id FROM sessions WHERE name=?1", [&f.a], |r| r.get(0)).unwrap();
    let state = || -> String { f.e.store.lock().query_row("SELECT state FROM sessions WHERE id=?1", [session], |r| r.get(0)).unwrap() };
    let sleep = || {
        f.e.store.lock().execute("UPDATE sessions SET state='idle' WHERE id=?1", [session]).unwrap();
        f.e.pty(session).expect("a spawned session has a terminal").set_idle(true);
    };
    let screen = || ok(&f.e, Actor::User, "session.scrollback", json!({"session": f.a}))["text"].as_str().unwrap().replace(['\r', '\n'], "");

    let id = ok(&f.e, Actor::agent(&f.a), "ask.question", json!({"question": "Go on?"}))["id"].clone();
    sleep();
    ok(&f.e, Actor::User, "ask.answer", json!({"ask_id": id, "yes": true}));
    wait_until("the answer is typed at the prompt", || screen().contains("echo:[Relay] The person answered \"Go on?\""));
    assert_eq!(state(), "running");
    assert!(mail(&f, &f.a).is_empty(), "told once");

    let request = ok(&f.e, Actor::agent(&f.a), "guardrail.request", json!({"kind": "command", "value": "git clean -fd", "reason": "a clean build"}));
    sleep();
    ok(&f.e, Actor::User, "guardrail.reject", json!({"hold_id": request["request"]["id"], "reason": "not now"}));
    wait_until("the refusal is typed too", || screen().contains("was denied: not now"));
    ok(&f.e, Actor::User, "session.close", json!({"session": f.a}));
}
