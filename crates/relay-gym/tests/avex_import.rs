//! Slice D of Avex RS's store (apps/avex/docs/RS_STORE.md section 5): the one-time import of the
//! Kotlin app's backup, against a Room version 40 database built here from `40.json`'s own
//! `createSql`, filled with a generated history from a fixed seed. The owner's real backup never
//! enters the repository: `real_backup` reads it from `AVEX_BACKUP` when run by hand.
#![cfg(feature = "avex")]

use relay_gym::avex::{
    Avex, AvexError, DumbbellLoad, ImportOptions, ImportReport, KotlinBackup, SYNCED_TABLES,
};
use rusqlite::Connection;
use std::path::{Path, PathBuf};

#[path = "support/room_fixture.rs"]
mod room_fixture;
use room_fixture::{fixture, prefs, DAY, WRONG};

const NOW: i64 = 1_790_000_000_000;

struct Temp(PathBuf);
impl Temp {
    fn new() -> Temp {
        let dir = std::env::temp_dir().join(format!("relay-gym-avex-import-{}-{}", std::process::id(), count()));
        std::fs::create_dir_all(&dir).unwrap();
        Temp(dir)
    }
}
impl Drop for Temp {
    fn drop(&mut self) { let _ = std::fs::remove_dir_all(&self.0); }
}
/// One of this process's folders: a count alone, which two tests at once never share. Mixed with
/// the clock, as it was, it could come out the same for both, and one removed the other's.
fn count() -> u64 {
    use std::sync::atomic::{AtomicU64, Ordering};
    static N: AtomicU64 = AtomicU64::new(0);
    N.fetch_add(1, Ordering::Relaxed)
}

const PHOTOS: &str = r#"[{"file": "p1.jpg", "takenAtMs": 1780300000000, "title": "week 1", "weightLb": 181.5, "album": "front"},
                         {"file": "../evil.jpg", "takenAtMs": 1}, {"file": "p2.jpg", "takenAtMs": 1785000000000}]"#;

struct Setup {
    _dir: Temp,
    room: PathBuf,
    store: PathBuf,
    prefs: Vec<u8>,
}

fn setup() -> Setup {
    let dir = Temp::new();
    let room = dir.0.join("database.db");
    fixture(&room);
    Setup { room, store: dir.0.join("avex.db"), prefs: prefs(), _dir: dir }
}

impl Setup {
    fn backup(&self) -> KotlinBackup<'_> {
        KotlinBackup { db: &self.room, prefs: Some(&self.prefs), photo_index: Some(PHOTOS.as_bytes()) }
    }
    fn import(&self, load: DumbbellLoad) -> std::result::Result<ImportReport, AvexError> {
        let mut a = Avex::open(&self.store).unwrap();
        a.import_kotlin(&self.backup(), &ImportOptions { dumbbell_load: load, now: NOW, ..Default::default() })
    }
}

/// Every synced row and setting but the sync bookkeeping (`seq`, the generation), as text.
fn dump(store: &Path) -> Vec<String> {
    let conn = Connection::open(store).unwrap();
    let mut out = Vec::new();
    for t in SYNCED_TABLES.iter().chain(&["settings"]) {
        let key = if *t == "settings" { "key" } else { "uid" };
        let mut stmt = conn.prepare(&format!("SELECT * FROM {t} ORDER BY {key}")).unwrap();
        let names: Vec<String> = stmt.column_names().iter().map(|s| s.to_string()).collect();
        let rows = stmt.query_map([], |r| {
            let mut line = format!("{t}:");
            for (i, n) in names.iter().enumerate() {
                if n == "seq" { continue; }
                line.push_str(&format!(" {n}={:?}", r.get::<_, rusqlite::types::Value>(i)?));
            }
            Ok(line)
        }).unwrap();
        out.extend(rows.map(|r| r.unwrap()).filter(|l| !l.contains("key=Text(\"sync.generation\")")));
    }
    out
}

fn query<T: rusqlite::types::FromSql>(store: &Path, sql: &str) -> Vec<T> {
    let conn = Connection::open(store).unwrap();
    let mut stmt = conn.prepare(sql).unwrap();
    stmt.query_map([], |r| r.get(0)).unwrap().map(|r| r.unwrap()).collect()
}

#[test]
fn counts_and_totals_match_the_fixture_and_the_wrong_value_is_reported() {
    let s = setup();
    let r = s.import(DumbbellLoad::PerDumbbell).unwrap();
    println!("{r}");
    assert_eq!(r.sessions, 30);
    assert_eq!(r.unfinished_dropped, [31]);
    assert_eq!(r.orphans_dropped, 1, "the rest event of a session that is not there");
    assert_eq!((r.segments, r.rest_events, r.hr_samples), (31, 30, 2));
    assert_eq!((r.bodyweights, r.checkins, r.cardio, r.body_metrics), (10, 10, 5, 5));
    assert_eq!((r.coach_passes, r.coach_changes, r.training_blocks, r.lesson_events), (3, 3, 1, 2));
    assert_eq!((r.rest_days, r.injuries, r.vacations, r.warmup_items, r.photos), (1, 1, 1, 2, 2));
    let sets: i64 = query::<i64>(&s.room, "SELECT COUNT(*) FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id WHERE le.session_id <= 30")[0];
    assert_eq!(r.sets as i64, sets);
    // Kotlin's stored figures equal the ported rules' everywhere but the one planted.
    assert_eq!(r.kotlin.sessions, 30);
    assert_eq!((r.kotlin.sets, r.kotlin.volume_lb), (r.ported.sets, r.ported.volume_lb));
    assert_eq!(r.kotlin.prs, r.ported.prs + 1);
    assert_eq!(r.mismatches.len(), 1, "{:?}", r.mismatches);
    let m = &r.mismatches[0];
    assert_eq!((m.session, m.what), (WRONG, "pr_count"));
    assert_eq!(m.kotlin, m.ported + 1.0);
    assert!(r.to_string().contains(&format!("session {WRONG} (2026-06-10) pr_count")));
    // The store agrees with its report.
    let a = Avex::open(&s.store).unwrap();
    let h = a.history().unwrap();
    assert_eq!(h.sessions.len(), 30);
    assert_eq!(h.sessions.iter().map(|x| x.set_count).sum::<i64>(), r.ported.sets);
    assert!((h.sessions.iter().map(|x| x.volume_lb).sum::<f64>() - r.ported.volume_lb).abs() < 1e-6);
    assert!(h.sessions[7].untracked, "untracked kept and flagged");
    assert!(a.active_workout().unwrap().is_none(), "the unfinished Kotlin session is not a workout in progress");
    // Timed holds and assisted sets are never records; they and the warm-ups are all there.
    assert_eq!(query::<i64>(&s.store, "SELECT COUNT(*) FROM logged_set WHERE set_type = 'warmup'"), [10]);
    let flagged: Vec<(String, bool)> = query::<String>(&s.store, "SELECT IFNULL(duration_seconds, '-') || ':' || is_assisted || ':' || is_pr FROM logged_set WHERE duration_seconds IS NOT NULL OR is_assisted = 1")
        .into_iter().map(|t| (t.clone(), t.ends_with(":1"))).collect();
    assert!(flagged.len() == 11 && flagged.iter().all(|(_, pr)| !pr), "{flagged:?}");
    // Loads the owner's gear no longer has are imported as they are.
    assert_eq!(query::<f64>(&s.store, "SELECT weight_lb FROM logged_set WHERE weight_text = '12.5'").len(), 2);
    // The export of the imported store reads back.
    let text = a.export_json("2026-12-01", "rs").unwrap();
    let back = relay_gym::export::read(&text, "avex_export.json", "now").unwrap();
    assert_eq!(back.sessions, h.sessions);
}

#[test]
fn names_units_and_settings() {
    let s = setup();
    let r = s.import(DumbbellLoad::PerDumbbell).unwrap();
    let name = |id: &str| query::<String>(&s.store, &format!("SELECT DISTINCT name || '/' || unit FROM logged_exercise WHERE exercise_id = '{id}'"));
    assert_eq!(name("ua1"), ["DB Bench Press/db"], "a seed id is named from the seed split");
    assert_eq!(name("cable-crunch-x"), ["Cable Crunch X/db"], "an id nothing names is made readable");
    assert_eq!(name("db-pullover"), ["DB Pullover/db"]);
    assert_eq!(name("mwm-seated-bench-press"), ["Seated Bench Press/plates"]);
    assert_eq!(r.unknown_ids, ["cable-crunch-x"]);
    assert_eq!(query::<String>(&s.store, "SELECT slot_key FROM logged_exercise WHERE exercise_id = 'db-pullover'"), ["pull-0"]);
    let a = Avex::open(&s.store).unwrap();
    for (k, v) in [("days_per_week", "3"), ("user_name", "Antho"), ("plate_weight_lb", "15"), ("first_day_monday", "true"),
                   ("program_generation_seed", "42"), ("priority_muscles", r#"["chest","shoulders"]"#), ("rest_compound_seconds", "150"),
                   ("dumbbell_load_basis", "per_dumbbell")] {
        assert_eq!(a.setting(k).unwrap().as_deref(), Some(v), "{k}");
    }
    for k in ["font_choice", "max_db_weight_lb", "ui_scale", "liked_exercises"] {
        assert_eq!(a.setting(k).unwrap(), None, "{k}");
    }
    assert_eq!(r.settings_dropped, ["font_choice", "max_db_weight_lb", "ui_scale"]);
    let prefs = query::<String>(&s.store, "SELECT exercise_id || ' ' || IFNULL(rest_seconds, '-') || ' ' || IFNULL(liking, '-') || ' ' || pinned || ' ' || pinned_note FROM exercise_pref ORDER BY exercise_id");
    assert_eq!(prefs, ["db-bench-press 90 - 0 Tuck elbows", "db-fly - disliked 0 ", "db-lateral-raise - - 1 ", "db-row 120 - 0 ", "goblet-squat - liked 0 "]);
    // The owner's gear is the seeded pairs, whatever history logged.
    assert_eq!(a.gear().unwrap().dumbbells_lb, [10.0, 20.0]);
    // The coach's applied change is watched for two weeks; photos keep only safe names.
    assert_eq!(query::<i64>(&s.store, "SELECT watch_until - applied_at FROM coach_change WHERE status = 'applied'"), [14 * DAY]);
    assert_eq!(query::<String>(&s.store, "SELECT uid FROM photo ORDER BY uid"), ["ph:p1.jpg", "ph:p2.jpg"]);
    assert_eq!(query::<String>(&s.store, "SELECT uid FROM body_metric ORDER BY uid")[0], "arm:2026-06-01");
}

#[test]
fn customizations_are_folded_into_the_slots() {
    let s = setup();
    let r = s.import(DumbbellLoad::PerDumbbell).unwrap();
    assert_eq!((r.program_days, r.program_slots, r.removed_slots), (3, 8, 1));
    assert_eq!(r.custom_dropped, ["legs/custom_abc"]);
    let p = Avex::open(&s.store).unwrap().program().unwrap().unwrap();
    assert_eq!(p.seed, 42);
    assert_eq!(p.params.days_per_week, 3);
    assert_eq!(p.prefs.disliked.iter().collect::<Vec<_>>(), ["db-fly"]);
    let slots = |day: usize| -> Vec<String> {
        p.days[day].slots.iter().map(|s| format!("{} {} {}x{} {}{}", s.slot_key, s.exercise_id, s.sets, s.reps, s.source, if s.locked { " locked" } else { "" })).collect()
    };
    assert_eq!(p.days.iter().map(|d| d.day_key.as_str()).collect::<Vec<_>>(), ["push", "pull", "legs"]);
    assert_eq!(slots(0), ["push-0 db-bench-press 4x6-8 user locked", "push-1 mwm-seated-bench-press 3x10-12 coach", "push-2 push-up 3x10-15 coach"]);
    assert_eq!(slots(1), ["pull-1 mwm-wide-lat-pulldown 3x8-12 coach", "pull-0 db-pullover 4x8-12 user locked", "pull-2 plank 3x30s coach"]);
    assert_eq!(slots(2).len(), 2);
}

#[test]
fn pair_halves_dumbbell_loads_only_and_plates_are_derived() {
    let s = setup();
    let per = s.import(DumbbellLoad::PerDumbbell).unwrap();
    let load = |unit: &str| query::<String>(&s.store, &format!(
        "SELECT ls.weight_text || '|' || IFNULL(ls.weight_lb, '-') || '|' || IFNULL(ls.plates, '-') FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id
         WHERE le.unit = '{unit}' ORDER BY ls.id"));
    let (db, stack, body) = (load("db"), load("plates"), load("bw"));
    assert!(stack.iter().any(|l| l == "3 plates|45.0|3.0"), "{stack:?}");
    assert_eq!(per.plates_not_whole.len(), 1);
    let (_, lb, n) = per.plates_not_whole[0];
    assert_eq!(lb, 20.0);
    assert!((n - 4.0 / 3.0).abs() < 1e-9);
    let pair = s.import(DumbbellLoad::Pair).unwrap();
    assert_eq!(pair.dumbbell_load, DumbbellLoad::Pair);
    assert_eq!(load("plates"), stack);
    assert_eq!(load("bw"), body);
    let halved = load("db");
    assert_eq!(halved.len(), db.len());
    for (before, after) in db.iter().zip(&halved) {
        let w = |s: &str| s.split('|').nth(1).unwrap().parse::<f64>().unwrap();
        assert_eq!(w(after) * 2.0, w(before), "{before} → {after}");
        assert_eq!(after.split('|').next().unwrap(), relay_gym::units::trim_decimal(w(after)));
    }
    // 12.5 lb read as a pair is 6.25 each; the text is Kotlin's one-decimal `trimDecimal`.
    assert!(halved.iter().any(|l| l.starts_with("6.3|6.25|")), "{halved:?}");
    assert!(pair.ported.volume_lb < per.ported.volume_lb);
    assert_eq!(Avex::open(&s.store).unwrap().setting("dumbbell_load_basis").unwrap().as_deref(), Some("pair"));
}

#[test]
fn importing_twice_gives_identical_rows_and_uids_and_keeps_a_copy() {
    let s = setup();
    s.import(DumbbellLoad::PerDumbbell).unwrap();
    let first = dump(&s.store);
    assert!(first.len() > 400);
    let generation = Avex::open(&s.store).unwrap().generation().unwrap();
    s.import(DumbbellLoad::PerDumbbell).unwrap();
    assert_eq!(dump(&s.store), first);
    assert_ne!(Avex::open(&s.store).unwrap().generation().unwrap(), generation, "an import renews the generation");
    let copies: Vec<_> = std::fs::read_dir(s.store.parent().unwrap().join("avex-backups")).unwrap().map(|e| e.unwrap().path()).collect();
    assert_eq!(copies.len(), 1, "the first import found nothing to keep");
    let copy = &copies[0];
    assert!(copy.file_name().unwrap().to_str().unwrap().starts_with("avex-"));
    assert_eq!(dump(copy), first, "the store held something, so a copy was kept first");
}

#[test]
fn a_failure_or_a_refusal_leaves_the_earlier_store_intact() {
    let s = setup();
    {
        // Something the owner logged in Avex RS before trying the import.
        let mut a = Avex::open(&s.store).unwrap();
        let w = a.start_workout("push", 1_000).unwrap();
        a.log_set(&relay_gym::avex::LogSet {
            session: w, exercise_id: "db-bench-press".into(), slot_key: None, uid: None, load: relay_gym::avex::Load::Lb(20.0), reps: 10,
            rpe: None, to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: 2_000,
        }).unwrap();
        a.finish_workout(w, 3_000).unwrap();
    }
    let before = dump(&s.store);
    let generation = Avex::open(&s.store).unwrap().generation().unwrap();
    let mut a = Avex::open(&s.store).unwrap();
    let failed = a.import_kotlin(&s.backup(), &ImportOptions { now: NOW, fail_before_commit: true, ..Default::default() });
    assert!(matches!(failed, Err(AvexError::Invalid(_))));
    drop(a);
    assert_eq!(dump(&s.store), before);
    assert_eq!(Avex::open(&s.store).unwrap().generation().unwrap(), generation);

    // Refused before anything is read into the store: Room version 39, a wrong identity, an
    // encrypted file, settings that are not protobuf.
    let room = Connection::open(&s.room).unwrap();
    room.pragma_update(None, "user_version", 39).unwrap();
    drop(room);
    let err = s.import(DumbbellLoad::PerDumbbell).unwrap_err().to_string();
    assert!(err.contains("version 39"), "{err}");
    let room = Connection::open(&s.room).unwrap();
    room.pragma_update(None, "user_version", 40).unwrap();
    room.execute("UPDATE room_master_table SET identity_hash = 'abc'", []).unwrap();
    drop(room);
    let err = s.import(DumbbellLoad::PerDumbbell).unwrap_err().to_string();
    assert!(err.contains("identity abc"), "{err}");
    let locked = s.room.with_file_name("locked.db");
    std::fs::write(&locked, [b"AVEXENC\0".as_slice(), &[7u8; 64]].concat()).unwrap();
    let mut a = Avex::open(&s.store).unwrap();
    let err = a.import_kotlin(&KotlinBackup { db: &locked, prefs: None, photo_index: None }, &ImportOptions::default()).unwrap_err().to_string();
    assert!(err.contains("password-protected"), "{err}");
    assert!(KotlinBackup::is_encrypted(b"AVEXENC\0rest") && !KotlinBackup::is_encrypted(b"PK\x03\x04"));
    Connection::open(&s.room).unwrap().execute(&format!("UPDATE room_master_table SET identity_hash = '{}'", relay_gym::avex::ROOM_IDENTITY_HASH), []).unwrap();
    let err = a.import_kotlin(&KotlinBackup { db: &s.room, prefs: Some(&[0x0a, 0x09, 0x0a]), photo_index: None }, &ImportOptions::default())
        .unwrap_err().to_string();
    assert!(err.contains("settings"), "{err}");
    drop(a);
    assert_eq!(dump(&s.store), before);
}

/// The owner's real backup, by hand: `AVEX_BACKUP` names a folder holding the unzipped
/// `database.db`, and optionally `settings.preferences_pb` and `index.json` (from
/// `progress_photos/`). It is imported into a temporary store, never into the repository.
#[test]
#[ignore = "reads the owner's backup from AVEX_BACKUP; run by hand"]
fn real_backup() {
    let dir = PathBuf::from(std::env::var("AVEX_BACKUP").expect("set AVEX_BACKUP to the unzipped backup folder"));
    let prefs = std::fs::read(dir.join("settings.preferences_pb")).ok();
    let index = std::fs::read(dir.join("index.json")).ok();
    let tmp = Temp::new();
    let mut a = Avex::open(&tmp.0.join("avex.db")).unwrap();
    let backup = KotlinBackup { db: &dir.join("database.db"), prefs: prefs.as_deref(), photo_index: index.as_deref() };
    let now = jiff::Timestamp::now().as_millisecond();
    let report = a.import_kotlin(&backup, &ImportOptions { now, ..Default::default() }).unwrap();
    println!("{report}");
    let h = a.history().unwrap();
    let sets: usize = h.sessions.iter().flat_map(|s| &s.exercises).map(|e| e.sets.len()).sum();
    let volume: f64 = h.sessions.iter().map(|s| s.volume_lb).sum();
    let records: i64 = h.sessions.iter().map(|s| s.pr_count).sum();
    println!("In the store: {} sessions, {sets} sets, {} lb, {records} records, {} cardio entries",
        h.sessions.len(), relay_gym::units::trim_decimal(volume), h.cardio.len());
}
