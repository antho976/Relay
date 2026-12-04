//! Avex's training history across the bus: importing its export, the readings, what a wrong file
//! says, and what an agent may not do; Avex RS's `gym.sync` and the readings switching to the
//! store it fills (apps/avex/docs/RS_SYNC.md, slice B).

mod common;

use common::{call_as, code, engine, ok};
use relay_bus::Actor;
use relay_core::engine::Engine;
use relay_gym::avex::{Avex, CardioInput, Load, LogSet};
use serde_json::{json, Value};

const EXPORT: &str = include_str!("../../relay-gym/tests/avex_export.json");

#[test]
fn an_export_comes_in_and_reads_back() {
    let engine = engine();
    let empty = ok(&engine, "gym.summary", json!({}));
    assert!(empty["imported"].is_null(), "nothing imported yet");
    assert_eq!(empty["totals"]["sessions"], 0);

    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("avex_export.json");
    std::fs::write(&path, EXPORT).unwrap();
    let imported = ok(&engine, "gym.import", json!({"path": path}));
    assert_eq!(imported["exported_at"], "2026-10-08 21:14");
    let sessions = imported["sessions"].as_u64().unwrap();
    assert!(sessions > 40, "{imported}");

    let summary = ok(&engine, "gym.summary", json!({}));
    assert_eq!(summary["imported"]["file"], "avex_export.json");
    assert_eq!(summary["unit"], "lb");
    // One workout in the sample is untracked: listed, not counted.
    assert_eq!(summary["totals"]["sessions"].as_u64().unwrap(), sessions - 1);
    assert_eq!(summary["goals"].as_array().unwrap().len(), 1, "the met goal is not open");
    assert_eq!(summary["totals"]["untracked"], 1);
    assert_eq!(summary["goals"][0]["best"]["lift"], "Bench Press", "the goal's lift, by Avex's exercise id");
    // As of the export's day, its week has workouts in it, whatever today is.
    let then = ok(&engine, "gym.summary", json!({"today": "2026-10-08"}));
    assert_eq!(then["this_week"]["start"], "2026-10-05");
    assert!(then["this_week"]["sessions"].as_u64().unwrap() > 0, "{}", then["this_week"]);
    assert_eq!(code(call_as(&engine, Actor::User, "gym.summary", json!({"today": "Oct 8"}))), "gym.invalid");

    let page = ok(&engine, "gym.sessions", json!({"limit": 3}));
    assert_eq!(page["sessions"].as_array().unwrap().len(), 3);
    assert_eq!(page["total"].as_u64().unwrap(), sessions);
    let id = page["sessions"][0]["id"].as_i64().unwrap();
    let detail = ok(&engine, "gym.session.get", json!({"id": id}));
    assert_eq!(detail["row"]["id"], id);
    assert!(!detail["exercises"].as_array().unwrap().is_empty());
    // The newest workout has an older neighbour and none newer, and its lifts were done before.
    assert!(detail["older_id"].is_i64() && detail["newer_id"].is_null(), "{detail}");
    assert!(detail["exercises"].as_array().unwrap().iter().any(|e| e["previous"]["session_id"].is_i64()));

    let lifts = ok(&engine, "gym.lifts", json!({"query": "bench"}));
    assert_eq!(lifts["lifts"][0]["name"], "Bench Press");
    // Counted back from the export's day, the bench has both four-week spans to compare.
    let then = ok(&engine, "gym.lifts", json!({"query": "bench", "today": "2026-10-08"}));
    assert!(then["lifts"][0]["change_pct"].is_f64(), "{then}");
    assert!(ok(&engine, "gym.lift.get", json!({"name": "bench", "today": "2026-10-08"}))["row"]["change_pct"].is_f64());
    let bench = ok(&engine, "gym.lift.get", json!({"name": "bench press", "limit": 5}));
    assert_eq!(bench["history"].as_array().unwrap().len(), 5);
    assert_eq!(code(call_as(&engine, Actor::User, "gym.lift.get", json!({"name": "press"}))), "gym.not_found", "several lifts say press");

    let weekly = ok(&engine, "gym.series", json!({"measure": "sessions", "periods": 8}));
    assert_eq!(weekly["labels"].as_array().unwrap().len(), 8);
    assert_eq!(weekly["unit"], "sessions");
    let e1rm = ok(&engine, "gym.series", json!({"measure": "e1rm", "by": "session", "lift": "Back Squat", "periods": 52}));
    assert_eq!(e1rm["lift"], "Back Squat");
    assert_eq!(code(call_as(&engine, Actor::User, "gym.series", json!({"measure": "e1rm"}))), "gym.invalid");
    // As of another day, as gym.summary reads a stale copy: the weeks end at that day's week.
    let then = ok(&engine, "gym.series", json!({"measure": "sessions", "periods": 2, "today": "2026-01-07"}));
    assert_eq!(then["labels"].as_array().unwrap().len(), 2);
    assert_ne!(then["labels"], ok(&engine, "gym.series", json!({"measure": "sessions", "periods": 2}))["labels"]);
    assert_eq!(code(call_as(&engine, Actor::User, "gym.series", json!({"today": "soon"}))), "gym.invalid");
    assert!(!ok(&engine, "gym.cardio", json!({}))["entries"].as_array().unwrap().is_empty());

    // Importing again replaces, never doubles.
    ok(&engine, "gym.import", json!({"path": path}));
    assert_eq!(ok(&engine, "gym.sessions", json!({"limit": 1}))["total"].as_u64().unwrap(), sessions);

    ok(&engine, "gym.reset", json!({}));
    assert!(ok(&engine, "gym.summary", json!({}))["imported"].is_null());
}

#[test]
fn a_wrong_file_says_which_one_to_send() {
    let engine = engine();
    let dir = tempfile::tempdir().unwrap();
    let weekly = dir.path().join("avex_weekly_export.json");
    std::fs::write(&weekly, r#"{"exportedAt": "x", "periodStart": "2026-10-05", "periodDays": 7, "sessions": [], "cardio": []}"#).unwrap();
    let r = call_as(&engine, Actor::User, "gym.import", json!({"path": weekly}));
    let e = r.error.expect("refused");
    assert_eq!(e.code, "gym.import");
    assert!(e.message.contains("Training history"), "{}", e.message);
    let tally = dir.path().join("tally.json");
    std::fs::write(&tally, r#"{"accounts": [], "transactions": []}"#).unwrap();
    assert_eq!(code(call_as(&engine, Actor::User, "gym.import", json!({"path": tally}))), "gym.import");
    assert_eq!(code(call_as(&engine, Actor::User, "gym.import", json!({"path": "avex_export.json"}))), "gym.path");
    assert!(ok(&engine, "gym.summary", json!({}))["imported"].is_null(), "nothing came in");
}

#[test]
fn an_upload_comes_in_as_text_and_goes_out_for_the_pc() {
    let engine = engine();
    assert_eq!(ok(&engine, "gym.raw", json!({})), json!({"digest": null, "json": null}), "nothing uploaded yet");

    let imported = ok(&engine, "gym.upload", json!({"json": EXPORT}));
    assert_eq!(imported["exported_at"], "2026-10-08 21:14");
    let summary = ok(&engine, "gym.summary", json!({}));
    assert_eq!(summary["imported"]["file"], "avex_export.json");

    // The PC's link takes the text as it came, once.
    let raw = ok(&engine, "gym.raw", json!({}));
    assert_eq!(raw["json"], EXPORT);
    let digest = raw["digest"].as_str().unwrap().to_string();
    assert_eq!(digest.len(), 64);
    let again = ok(&engine, "gym.raw", json!({"have": digest}));
    assert!(again["json"].is_null(), "the caller already holds it");
    assert_eq!(again["digest"], digest.as_str());

    // A wrong file is refused as an import of it would be, and changes nothing.
    assert_eq!(code(call_as(&engine, Actor::User, "gym.upload", json!({"json": "{}"}))), "gym.import");
    assert_eq!(ok(&engine, "gym.raw", json!({"have": digest}))["digest"], digest.as_str());

    // Forgetting the copy forgets the upload too.
    ok(&engine, "gym.reset", json!({}));
    assert!(ok(&engine, "gym.raw", json!({}))["digest"].is_null());
}

#[test]
fn an_agent_reads_but_never_imports_or_forgets() {
    let engine = engine();
    let agent = Actor::agent("brisk-otter");
    assert!(call_as(&engine, agent.clone(), "gym.summary", json!({})).error.is_none());
    for (op, payload) in [
        ("gym.import", json!({"path": "/tmp/avex_export.json"})),
        ("gym.upload", json!({"json": EXPORT})),
        ("gym.raw", json!({})),
        ("gym.reset", json!({})),
    ] {
        assert!(call_as(&engine, agent.clone(), op, payload).error.is_some(), "{op} must refuse an agent");
    }
}

/// `/dev/zero` has a length of 0 and no end, and a FIFO never answers: an import of either is
/// refused at once instead of reading until the engine is out of memory or holding the request
/// for good, as money.import does (`a_backup_is_only_ever_a_regular_file`).
#[test]
fn an_export_is_only_ever_a_regular_file() {
    let engine = engine();
    let dir = tempfile::tempdir().unwrap();
    let fifo = dir.path().join("pipe.json");
    assert!(std::process::Command::new("mkfifo").arg(&fifo).status().unwrap().success());
    let (tx, rx) = std::sync::mpsc::channel();
    let answering = engine.clone();
    let (pipe, folder) = (fifo.clone(), dir.path().to_path_buf());
    std::thread::spawn(move || {
        let codes: Vec<String> = [json!({"path": pipe}), json!({"path": "/dev/zero"}), json!({"path": folder})]
            .into_iter()
            .map(|payload| code(call_as(&answering, Actor::User, "gym.import", payload)))
            .collect();
        let _ = tx.send(codes);
    });
    let codes = rx.recv_timeout(std::time::Duration::from_secs(20)).expect("a pipe or a device held the import open");
    assert_eq!(codes, ["gym.path"; 3]);
    let not_text = dir.path().join("avex.json");
    std::fs::write(&not_text, b"{\"x\": \"caf\xe9\"}").unwrap();
    assert_eq!(code(call_as(&engine, Actor::User, "gym.import", json!({"path": not_text}))), "gym.import");
}

// ── gym.sync (apps/avex/docs/RS_SYNC.md, slice B) ────────────────────────────────────────────

const DAY: i64 = 24 * 60 * 60 * 1000;

fn now() -> i64 {
    jiff::Timestamp::now().as_millisecond()
}

/// A phone's store: `workouts` finished dumbbell bench workouts, a day apart and ending yesterday,
/// heavier each time, and a walk.
fn phone(workouts: i64) -> Avex {
    let mut a = Avex::open_in_memory().unwrap();
    let start = now() - (workouts + 1) * DAY;
    for w in 0..workouts {
        let at = start + w * DAY;
        let s = a.start_workout("push", at).unwrap();
        for (i, reps) in [10, 9, 8].into_iter().enumerate() {
            a.log_set(&LogSet { session: s, exercise_id: "db-bench-press".into(), slot_key: None, uid: None, load: Load::Lb(if w % 2 == 0 { 10.0 } else { 20.0 }),
                reps, rpe: None, to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: at + 60_000 * (i as i64 + 1) }).unwrap();
        }
        a.finish_workout(s, at + 3_600_000).unwrap();
    }
    a.log_cardio(&CardioInput { date: start, kind: "walk".into(), duration_min: 30, ..Default::default() }, start).unwrap();
    a
}

/// Everything `a` holds, as the phone's first push sends it after a probe.
fn changes(a: &Avex) -> Value {
    serde_json::to_value(a.changes_since(0, None).unwrap().0).unwrap()
}

fn push(engine: &Engine, device: &str, a: &Avex) -> Value {
    let probe = ok(engine, "gym.sync", json!({"device": device, "since": 0, "changes": [], "limit": 1}));
    ok(engine, "gym.sync", json!({"device": device, "since": 0, "generation": probe["generation"], "changes": changes(a)}))
}

#[test]
fn a_first_push_comes_in_and_the_readings_switch_to_it() {
    let engine = engine();
    ok(&engine, "gym.upload", json!({"json": EXPORT}));
    let old = ok(&engine, "gym.sessions", json!({"limit": 1}))["total"].as_u64().unwrap();
    assert!(old > 40);

    // The probe: the PC's avex.db holds nothing. A device has synced now, but no finished
    // workout is there, so the readings stay on gym.db.
    let probe = ok(&engine, "gym.sync", json!({"device": "Avex (Pixel)", "since": 0, "changes": [], "limit": 1}));
    assert_eq!(probe["holds"], json!({"sessions": 0, "cardio": 0, "last_at": null}));
    assert_eq!(ok(&engine, "gym.summary", json!({}))["imported"]["file"], "avex_export.json");

    let a = phone(3);
    let first = ok(&engine, "gym.sync", json!({"device": "Avex (Pixel)", "since": 0, "generation": probe["generation"], "changes": changes(&a)}));
    assert!(first["applied"].as_u64().unwrap() > 10, "{first}");
    assert_eq!(first["replaced"], false);
    assert!(first.get("holds").is_none() && first.get("more").is_none());

    let summary = ok(&engine, "gym.summary", json!({}));
    assert_eq!(summary["imported"]["file"], "avex.db");
    assert_eq!(summary["imported"]["app_version"], "");
    assert!(summary["imported"]["imported_at"].as_str().unwrap().ends_with('Z'), "{}", summary["imported"]);
    assert_eq!(summary["imported"]["exported_at"], summary["imported"]["imported_at"]);
    assert_eq!(summary["unit"], "lb");
    assert_eq!(summary["goals"], json!([]));
    assert_eq!(summary["totals"]["sessions"], 3);
    assert_eq!(ok(&engine, "gym.sessions", json!({}))["total"], 3);
    assert_eq!(ok(&engine, "gym.cardio", json!({}))["entries"].as_array().unwrap().len(), 1);

    // A Kotlin upload now only replaces gym.db, which is no longer read: harmless.
    ok(&engine, "gym.upload", json!({"json": EXPORT}));
    assert_eq!(ok(&engine, "gym.sessions", json!({}))["total"], 3);
    assert!(ok(&engine, "gym.raw", json!({}))["json"].is_string());

    // The next sync from the cursor: nothing new either way, and a resend changes nothing.
    let next = ok(&engine, "gym.sync", json!({"device": "Avex (Pixel)", "since": first["cursor"], "generation": first["generation"], "changes": changes(&a)}));
    assert_eq!((next["applied"].as_u64(), next["changes"].as_array().map(Vec::len)), (Some(0), Some(0)), "{next}");

    // A generation this copy never gave is stale: the phone takes this copy whole.
    let stale = call_as(&engine, Actor::User, "gym.sync", json!({"device": "Avex (Pixel)", "since": next["cursor"], "generation": "another", "changes": []}));
    assert_eq!(code(stale), "gym.sync_stale");
}

#[test]
fn a_sync_answer_comes_in_pages_and_bad_asks_are_refused() {
    let engine = engine();
    push(&engine, "Avex (Pixel)", &phone(4));
    let whole = ok(&engine, "gym.sync", json!({"device": "PC", "since": 0, "changes": []}));
    let total = whole["changes"].as_array().unwrap().len();
    let (mut since, mut generation, mut taken, mut pages) = (0, Value::Null, 0, 0);
    loop {
        let page = ok(&engine, "gym.sync", json!({"device": "PC", "since": since, "generation": generation, "changes": [], "limit": 5}));
        let n = page["changes"].as_array().unwrap().len();
        assert!(n <= 5);
        (taken, pages) = (taken + n, pages + 1);
        since = page["cursor"].as_i64().unwrap();
        generation = page["generation"].clone();
        if page.get("more").is_none() {
            break;
        }
    }
    assert_eq!(taken, total);
    assert!(pages > 1);
    for bad in [json!({"device": "PC", "since": 0, "changes": [], "limit": 0}), json!({"device": " ", "since": 0, "changes": []})] {
        assert_eq!(code(call_as(&engine, Actor::User, "gym.sync", bad)), "gym.invalid");
    }
}

#[test]
fn a_replace_keeps_a_copy_first_and_the_readings_follow_it() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::create_dir_all(dir.path().join("store")).unwrap();
    let store = relay_core::Store::open(&dir.path().join("store/store.db"), false).unwrap();
    let engine = Engine::new(relay_core::Instance::Test, store);
    push(&engine, "Avex (Pixel)", &phone(2));
    assert_eq!(ok(&engine, "gym.summary", json!({}))["totals"]["sessions"], 2);
    assert!(!dir.path().join("store/avex-backups").exists(), "a merge into an empty store keeps no copy");

    let replaced = ok(&engine, "gym.sync", json!({"device": "Avex (Pixel)", "replace": true, "since": 0, "changes": changes(&phone(5))}));
    assert_eq!(replaced["replaced"], true);
    let copies: Vec<_> = std::fs::read_dir(dir.path().join("store/avex-backups")).unwrap().collect();
    assert_eq!(copies.len(), 1, "the store held workouts, so a copy was kept first");
    assert_eq!(ok(&engine, "gym.summary", json!({}))["totals"]["sessions"], 5);
}

#[test]
fn an_agent_never_syncs() {
    let engine = engine();
    let agent = call_as(&engine, Actor::agent("brisk-otter"), "gym.sync", json!({"device": "x", "since": 0, "changes": []}));
    assert!(agent.error.is_some());
    let entry = relay_bus::registry::Registry::global().get("gym.sync").unwrap();
    assert!(matches!(entry.meta.actors, relay_bus::registry::Actors::UserOnly));
}

/// `v` with what is allowed to differ between the two sources left out: the `Imported` block
/// (it names the file or the sync) and session ids (gym.db's are the export's, avex.db's the PC's).
fn masked(mut v: Value) -> Value {
    fn walk(v: &mut Value) {
        match v {
            Value::Object(o) => {
                o.remove("imported");
                for k in ["id", "session_id", "older_id", "newer_id"] {
                    if let Some(x) = o.get_mut(k) {
                        if x.is_i64() {
                            *x = json!("id");
                        }
                    }
                }
                o.values_mut().for_each(walk);
            }
            Value::Array(a) => a.iter_mut().for_each(walk),
            _ => {}
        }
    }
    walk(&mut v);
    v
}

#[test]
fn every_reading_reads_the_same_from_either_source() {
    let a = phone(6);
    let export = a.export_json("2026-12-01 09:00", "rs").unwrap();
    let from_file = engine();
    ok(&from_file, "gym.upload", json!({"json": export}));
    let live = engine();
    push(&live, "Avex (Pixel)", &a);
    assert_eq!(ok(&live, "gym.summary", json!({}))["imported"]["file"], "avex.db");
    assert_eq!(ok(&from_file, "gym.summary", json!({}))["imported"]["file"], "avex_export.json");

    let id = |e: &Engine| ok(e, "gym.sessions", json!({"limit": 1}))["sessions"][0]["id"].clone();
    let readings = [
        ("gym.summary", json!({})),
        ("gym.sessions", json!({})),
        ("gym.lifts", json!({})),
        ("gym.lift.get", json!({"name": "bench"})),
        ("gym.cardio", json!({})),
        ("gym.series", json!({"measure": "volume", "periods": 4})),
        ("gym.series", json!({"measure": "e1rm", "by": "session", "lift": "bench", "periods": 8})),
    ];
    for (op, p) in readings {
        assert_eq!(masked(ok(&from_file, op, p.clone())), masked(ok(&live, op, p.clone())), "{op} {p}");
    }
    let (x, y) = (ok(&from_file, "gym.session.get", json!({"id": id(&from_file)})), ok(&live, "gym.session.get", json!({"id": id(&live)})));
    assert_eq!(masked(x), masked(y));
    // The Imported block keeps its fields, only their values name the sync.
    let keys = |e: &Engine| ok(e, "gym.summary", json!({}))["imported"].as_object().unwrap().keys().cloned().collect::<Vec<_>>();
    assert_eq!(keys(&from_file), keys(&live));
}
