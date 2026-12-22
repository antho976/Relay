//! The Kotlin app's backup, made in a test: a Room version 40 `database.db` built from `40.json`'s
//! own `createSql` and filled with a generated history from a fixed seed, and the DataStore file
//! (`settings.preferences_pb`) from a tiny protobuf encoder. Shared by relay-gym's
//! `tests/avex_import.rs` and Avex RS's import tests (`apps/avex/native`), which include this file
//! by path (`#[path]`); it needs `rusqlite`, `serde_json`, `jiff` and `relay_gym` in the crate that
//! includes it. Not a test target of its own (a folder under `tests/`).
#![allow(dead_code)]

use relay_gym::e1rm::LiftSet;
use relay_gym::rng::KotlinRandom;
use rusqlite::{params, Connection};
use std::collections::BTreeMap;
use std::path::Path;

pub const SCHEMA: &str = include_str!("../../../../apps/avex/forge-android/app/schemas/com.forge.app.data.db.ForgeDatabase/40.json");
pub const DAY: i64 = 24 * 60 * 60 * 1000;
/// 2026-06-01 00:00 UTC, a Monday.
pub const BASE: i64 = 1_780_272_000_000;
/// The session whose stored `pr_count` is deliberately wrong.
pub const WRONG: i64 = 5;

/// A Room file exactly as Room makes version 40: every entity's `createSql`, every index's, the
/// setup queries (`room_master_table` and the identity hash), `user_version`.
pub fn empty_room(path: &Path) -> Connection {
    let schema: serde_json::Value = serde_json::from_str(SCHEMA).unwrap();
    let db = &schema["database"];
    let conn = Connection::open(path).unwrap();
    for e in db["entities"].as_array().unwrap() {
        let table = e["tableName"].as_str().unwrap();
        conn.execute_batch(&e["createSql"].as_str().unwrap().replace("${TABLE_NAME}", table)).unwrap();
        for i in e["indices"].as_array().into_iter().flatten() {
            conn.execute_batch(&i["createSql"].as_str().unwrap().replace("${TABLE_NAME}", table)).unwrap();
        }
    }
    for q in db["setupQueries"].as_array().unwrap() {
        conn.execute_batch(q.as_str().unwrap()).unwrap();
    }
    conn.pragma_update(None, "user_version", db["version"].as_i64().unwrap()).unwrap();
    // Off so the fixture can hold an orphan, as a backup made before Room enforced its keys can.
    conn.pragma_update(None, "foreign_keys", false).unwrap();
    conn
}

struct Rng(KotlinRandom);
impl Rng {
    fn below(&mut self, n: i64) -> i64 { (self.0.next_double() * n as f64) as i64 }
}

/// (exercise id, slot id, swapped name, swapped unit, sets as (weight lb, weight text, reps, set type, assisted, duration))
pub type GenSet = (Option<f64>, String, i64, Option<&'static str>, bool, Option<i64>);
pub type GenExercise = (String, Option<String>, Option<String>, Option<&'static str>, Vec<GenSet>);

fn lb(w: f64, reps: i64) -> GenSet { (Some(w), relay_gym::units::trim_decimal(w), reps, None, false, None) }
fn plates(n: f64, reps: i64) -> GenSet { (Some(n * 15.0), format!("{} plates", relay_gym::units::trim_decimal(n)), reps, None, false, None) }
fn bw(reps: i64) -> GenSet { (None, "BW".into(), reps, None, false, None) }

/// Thirty finished sessions over ten weeks (push, pull, legs), one left unfinished, with
/// everything around them. Kotlin's stored totals and record flags are filled in with the ported
/// rules, except session [`WRONG`]'s `pr_count`, which is one too many.
pub fn fixture(path: &Path) {
    let conn = empty_room(path);
    let mut rng = Rng(KotlinRandom::new(20261201));
    let mut prior: BTreeMap<String, Vec<LiftSet>> = BTreeMap::new();
    for i in 0..31i64 {
        let (w, d) = (i / 3, i % 3);
        let started = BASE + (w * 7 + d * 2) * DAY + 18 * 60 * 60 * 1000;
        let finished = (i < 30).then_some(started + 50 * 60 * 1000);
        let day = ["push", "pull", "legs"][d as usize];
        let heavy = if w < 4 { 15.0 } else { 20.0 };
        let mut ex: Vec<GenExercise> = Vec::new();
        match d {
            0 => {
                let id = if w < 2 { "ua1" } else { "db-bench-press" };
                let mut sets = vec![(Some(10.0), "10".into(), 12, Some("warmup"), false, None)];
                for _ in 0..2 + rng.below(2) { sets.push(lb(heavy, 8 + rng.below(4))); }
                ex.push((id.into(), None, None, None, sets));
                let n = 3.0 + (w / 3) as f64;
                let mut stack = vec![plates(n, 10), plates(n, 10 + rng.below(2))];
                // Twenty pounds on the stack: not a whole number of plates.
                if w == 6 { stack.push((Some(20.0), "20".into(), 8, None, false, None)); }
                ex.push(("mwm-seated-bench-press".into(), None, None, None, stack));
                ex.push(("push-up".into(), None, None, None, vec![bw(12 + rng.below(6)), bw(10)]));
            }
            1 => {
                if w == 4 {
                    // A swap: the slot's db-row done as a pullover.
                    ex.push(("db-pullover".into(), Some("pull-0".into()), Some("DB Pullover".into()), Some("db"), vec![lb(20.0, 12), lb(20.0, 10)]));
                } else {
                    ex.push(("db-row".into(), None, None, None, vec![lb(heavy, 10 + rng.below(3)), lb(heavy, 10)]));
                }
                let mut pull = vec![plates(4.0 + (w / 4) as f64, 10), plates(4.0, 12)];
                if w == 2 { pull[1].4 = true; } // an assisted set
                ex.push(("mwm-wide-lat-pulldown".into(), None, None, None, pull));
                let secs = 30 + 5 * w;
                ex.push(("plank".into(), None, None, None, vec![(None, "BW".into(), secs, None, false, Some(secs))]));
            }
            _ => {
                // A 15 lb dumbbell the owner no longer has, and a 12.5: imported as they are.
                let squat = if w == 1 { 12.5 } else { heavy };
                ex.push(("goblet-squat".into(), None, None, None, vec![lb(squat, 12), lb(squat, 10 + rng.below(3))]));
                let id = if w < 2 { "cable-crunch-x" } else { "db-romanian-deadlift" };
                ex.push((id.into(), None, None, None, vec![lb(heavy, 10)]));
            }
        }
        // Kotlin's stored figures, by the ported rules (none for the unfinished session).
        let mut volume = 0.0;
        let mut set_count = 0;
        let mut pr_count = 0;
        let mut flags = Vec::new();
        for (id, _, _, _, sets) in &ex {
            let current: Vec<LiftSet> = sets.iter().map(|s| LiftSet {
                weight_lb: s.0, reps: s.2 as i32, assisted: s.4, duration_seconds: s.5.map(|d| d as i32),
            }).collect();
            let p = prior.entry(id.clone()).or_default();
            let (_, any) = relay_gym::records::pr_flags(p, !p.is_empty(), &current);
            p.extend(current.iter().copied());
            volume += relay_gym::units::session_volume_lb(current.iter().map(|s| (s.weight_lb, s.reps, s.duration_seconds)));
            set_count += sets.len() as i64;
            pr_count += i64::from(any);
            flags.push(any);
        }
        if i + 1 == WRONG { pr_count += 1; }
        conn.execute(
            "INSERT INTO session (id, day_key, started_at, finished_at, total_volume_lb, pr_count, set_count, deload_marked_here, tags,
                                  session_type, is_untracked, journal, intensity, active_seconds)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, 0, ?8, 'normal', ?9, ?10, 'normal', ?11)",
            params![i + 1, day, started, finished, finished.map(|_| volume), finished.map_or(0, |_| pr_count), finished.map_or(0, |_| set_count),
                    if i == 7 { "hotel" } else { "" }, i == 7, if i == 3 { "Felt strong" } else { "" }, finished.map_or(0, |_| 3000)],
        ).unwrap();
        for (order, ((id, slot, swapped, unit, sets), flag)) in ex.iter().zip(flags).enumerate() {
            conn.execute(
                "INSERT INTO logged_exercise (session_id, exercise_id, order_index, swapped_name, swapped_unit, difficulty, hit_full_target, was_pr,
                                              note, skipped, superset_group, slot_id)
                 VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, NULL, 0, NULL, ?9)",
                params![i + 1, id, order as i64, swapped, unit, (order == 0).then_some("just-right"), order == 0, flag, slot],
            ).unwrap();
            let le = conn.last_insert_rowid();
            for (k, s) in sets.iter().enumerate() {
                conn.execute(
                    "INSERT INTO logged_set (logged_exercise_id, set_index, weight_text, weight_lb, reps, completed_at, difficulty_tag, is_amrap,
                                             is_assisted, to_failure, set_type, drop_annotation, rpe, duration_seconds)
                     VALUES (?1, ?2, ?3, ?4, ?5, ?6, NULL, 0, ?7, 0, ?8, NULL, ?9, ?10)",
                    params![le, k as i64, s.1, s.0, s.2, started + (k as i64 + 1) * 60_000, s.4, s.3, (k == 1).then_some(8.0), s.5],
                ).unwrap();
            }
        }
        conn.execute("INSERT INTO session_segment (session_id, started_at, ended_at, last_seen_at) VALUES (?1, ?2, ?3, ?3)",
            params![i + 1, started, finished]).unwrap();
        conn.execute("INSERT INTO rest_event (session_id, exercise_id, set_index, planned_seconds, realized_seconds, ended_by, seconds_added, logged_at)
                      VALUES (?1, 'push-up', 0, 90, 95, 'timer', 0, ?2)", params![i + 1, started + 120_000]).unwrap();
    }
    // A second sitting, heart rate, an orphan rest event.
    conn.execute_batch(&format!(
        "INSERT INTO session_segment (session_id, started_at, ended_at, last_seen_at) VALUES (28, {a}, {b}, {b});
         INSERT INTO session_hr_sample (session_id, at_ms, bpm) VALUES (1, {c}, 120), (1, {d}, 135), (31, {d}, 99);
         INSERT INTO rest_event (session_id, exercise_id, set_index, planned_seconds, realized_seconds, ended_by, seconds_added, logged_at)
             VALUES (999, 'push-up', 0, 90, 90, 'timer', 0, 1);",
        a = BASE + 70 * DAY, b = BASE + 70 * DAY + 600_000, c = BASE + 18 * 3_600_000 + 60_000, d = BASE + 18 * 3_600_000 + 120_000,
    )).unwrap();
    // The program, its customizations and the per-movement rows.
    conn.execute_batch(
        "INSERT INTO program_day (id, position, name, word, accent_hex, archetype) VALUES
             ('push', 0, 'Push', 'PUSH', '#E85D4A', 'push'), ('pull', 1, 'Pull', 'PULL', '#5B9279', 'pull'), ('legs', 2, 'Legs', 'LEGS', '#D4A017', 'legs');
         INSERT INTO program_slot (id, day_id, position, exercise_lib_id, sets, reps) VALUES
             ('push-0', 'push', 0, 'db-bench-press', 3, '8-10'), ('push-1', 'push', 1, 'mwm-seated-bench-press', 3, '10-12'),
             ('push-2', 'push', 2, 'push-up', 3, '10-15'), ('push-3', 'push', 3, 'db-fly', 3, '10-12'),
             ('pull-0', 'pull', 0, 'db-row', 4, '8-12'), ('pull-1', 'pull', 1, 'mwm-wide-lat-pulldown', 3, '8-12'),
             ('pull-2', 'pull', 2, 'plank', 3, '30s'),
             ('legs-0', 'legs', 0, 'goblet-squat', 4, '10-12'), ('legs-1', 'legs', 1, 'db-romanian-deadlift', 3, '8-10');
         INSERT INTO program_customization (day_key, exercise_id, custom_name, custom_muscle, rep_range_override, sets_override, order_override, removed, source) VALUES
             ('push', 'db-bench-press', NULL, NULL, '6-8', 4, 999, 0, 'user'),
             ('push', 'db-fly', NULL, NULL, NULL, 0, 999, 1, 'user'),
             ('pull', 'mwm-wide-lat-pulldown', NULL, NULL, NULL, 0, -1, 0, 'coach'),
             ('legs', 'custom_abc', 'Sled push', 'quads', '10', 3, 999, 0, 'user');
         INSERT INTO exercise_customization (exercise_id, swapped_name, swapped_unit, rest_timer_override_seconds, pinned_note, source, swapped_exercise_id) VALUES
             ('db-row', 'DB Pullover', 'db', 120, '', 'user', 'db-pullover'),
             ('db-bench-press', '', '', 90, 'Tuck elbows', 'user', NULL);
         INSERT INTO warmup_routine_item (day_key, label, order_index, duration_hint) VALUES ('push', 'Arm circles', 0, '30s'), ('legs', 'Leg swings', 0, NULL);",
    ).unwrap();
    // The body, cardio, the coach, the rest.
    for w in 0..10i64 {
        let date = jiff::Timestamp::from_millisecond(BASE + w * 7 * DAY).unwrap().strftime("%Y-%m-%d").to_string();
        conn.execute("INSERT INTO bodyweight_entry (date_key, weight_lb, recorded_at, note) VALUES (?1, ?2, ?3, NULL)",
            params![date, 182.0 - w as f64 * 0.4, BASE + w * 7 * DAY]).unwrap();
        conn.execute("INSERT INTO checkin_entry (date_key, sleep_quality, soreness, stress, motivation, sick, sore_muscles, skipped, recorded_at)
                      VALUES (?1, 4, 2, ?2, 5, ?3, 'chest', 0, ?4)", params![date, rng.below(5) + 1, w == 5, BASE + w * 7 * DAY]).unwrap();
        if w % 2 == 0 {
            conn.execute("INSERT INTO cardio_entry (date, type, duration_min, distance_km, effort, rest_reason, note, interval_count, hr_zone,
                                                    incline_pct, laps, elevation_m, conditions)
                          VALUES (?1, ?2, 30, ?3, 'easy', NULL, NULL, NULL, 'z2', NULL, NULL, NULL, NULL)",
                params![BASE + (w * 7 + 6) * DAY, if w % 4 == 0 { "run" } else { "bike" }, (w % 4 == 0).then_some(5.2)]).unwrap();
        }
    }
    conn.execute_batch(
        "INSERT INTO body_fat (date_key, percent, recorded_at) VALUES ('2026-06-01', 18.5, 1), ('2026-08-01', 17.9, 2);
         INSERT INTO lean_mass (date_key, weight_lb, recorded_at) VALUES ('2026-06-01', 148.0, 1);
         INSERT INTO body_measurement (type, date_key, value_cm, recorded_at) VALUES ('waist', '2026-06-01', 84.0, 1), ('arm', '2026-06-01', 35.5, 1);
         INSERT INTO rest_day_entry (date_key, type, note) VALUES ('2026-06-20', 'sick', 'cold');
         INSERT INTO injury_restriction (scope, target_key, note, started_at, cleared_at) VALUES ('area', 'wrists', '', 1, NULL);
         INSERT INTO vacation_period (start_date, end_date, label) VALUES ('2026-07-10', '2026-07-14', 'Lake');
         INSERT INTO coach_pass (week_id, ran_at, status, hold_reason) VALUES ('2026-W23', 1, 'ran', NULL), ('2026-W24', 2, 'held', 'sick'), ('2026-W25', 3, 'ran', NULL);
         INSERT INTO coach_decision (week_id, type, target_key, target_name, summary, reason, status, day_key, payload, applied_at, outcome, undo_data, lesson_id, scope, scope_key, undo_expires_at) VALUES
             ('2026-W23', 'rep_shift', 'db-bench-press', 'DB Bench Press', 'Bench to 6-8', 'stalled', 'applied', 'push', '{}', 1781000000000, 'pending', '{}', NULL, 'week', '', 1781600000000),
             ('2026-W24', 'deload', 'all', 'Everything', 'Deload', 'tired', 'proposed', '', NULL, NULL, 'pending', NULL, NULL, 'week', '', NULL),
             ('2026-W25', 'swap', 'db-row', 'DB Row', 'Row to pullover', 'boredom', 'skipped', 'pull', NULL, NULL, 'not_followed', NULL, 'l3', 'week', '', NULL);
         INSERT INTO training_block (phase, week_index, planned_weeks, focus_goal_id, intent, started_at, last_advanced_week, ended_at) VALUES ('ACCUMULATE', 2, 4, 0, 'size', 1, '2026-W24', NULL);
         INSERT INTO lesson_event (lesson_id, kind, at_ms) VALUES ('l1', 'opened', 1), ('l1', 'finished', 2);
         INSERT INTO mood_entry (session_id, day_key, mood, recorded_at) VALUES (1, 'push', 'good', 1);
         INSERT INTO session_break (session_id, type, logged_at) VALUES (1, 'water', 1);
         INSERT INTO coach_goal (kind, target_key, target_value, priority, created_at, completed_at, archived_at, source, note) VALUES ('lift', 'db-bench-press', 25, 1, 1, NULL, NULL, 'coach', '');",
    ).unwrap();
}

// ── A tiny protobuf encoder for the DataStore file (PreferencesProto, see prefs_pb.rs) ──

fn varint(mut v: u64, out: &mut Vec<u8>) {
    loop {
        let b = (v & 0x7f) as u8;
        v >>= 7;
        if v == 0 { out.push(b); return; }
        out.push(b | 0x80);
    }
}
fn field_len(field: u64, body: &[u8], out: &mut Vec<u8>) {
    varint(field << 3 | 2, out);
    varint(body.len() as u64, out);
    out.extend(body);
}
pub enum P { B(bool), F(f32), I(i32), L(i64), S(&'static str), Set(&'static [&'static str]), D(f64) }
pub fn prefs_file(entries: &[(&str, P)]) -> Vec<u8> {
    let mut file = Vec::new();
    for (k, p) in entries {
        let mut value = Vec::new();
        match p {
            P::B(b) => { varint(1 << 3, &mut value); varint(u64::from(*b), &mut value); }
            P::F(f) => { varint(2 << 3 | 5, &mut value); value.extend(f.to_le_bytes()); }
            P::I(i) => { varint(3 << 3, &mut value); varint(*i as i64 as u64, &mut value); }
            P::L(l) => { varint(4 << 3, &mut value); varint(*l as u64, &mut value); }
            P::S(s) => field_len(5, s.as_bytes(), &mut value),
            P::Set(v) => {
                let mut set = Vec::new();
                for s in v.iter() { field_len(1, s.as_bytes(), &mut set); }
                field_len(6, &set, &mut value);
            }
            P::D(d) => { varint(7 << 3 | 1, &mut value); value.extend(d.to_le_bytes()); }
        }
        let mut entry = Vec::new();
        field_len(1, k.as_bytes(), &mut entry);
        field_len(2, &value, &mut entry);
        field_len(1, &entry, &mut file);
    }
    file
}

pub fn prefs() -> Vec<u8> {
    prefs_file(&[
        ("days_per_week", P::I(3)), ("user_name", P::S("Antho")), ("user_goal", P::S("build_muscle")), ("plate_weight_lb", P::D(15.0)),
        ("first_day_monday", P::B(true)), ("program_generation_seed", P::L(42)), ("priority_muscles", P::Set(&["chest", "shoulders"])),
        ("liked_exercises", P::Set(&["goblet-squat"])), ("disliked_exercises", P::Set(&["db-fly"])), ("pinned_exercises", P::Set(&["db-lateral-raise"])),
        ("rest_compound_seconds", P::I(150)), ("font_choice", P::S("inter")), ("max_db_weight_lb", P::D(20.0)), ("ui_scale", P::F(1.25)),
    ])
}

