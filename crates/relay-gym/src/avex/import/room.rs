//! Reading the Kotlin app's Room database (version 40) into the rows the store will hold, all in
//! memory, before anything in the store is touched. Every Room table the import carries is read
//! here with explicit columns; a value of the wrong type refuses the whole backup.

use super::prefs_pb::PrefValue;
use super::{DumbbellLoad, ImportOptions, ImportReport, Mismatch};
use crate::avex::{AvexError, Result, SessionId};
use crate::generator::{GenerationParams, Preferences};
use crate::library::{self, ExerciseUnit, MuscleGroup, ProblemArea};
use crate::units::{trim_decimal, PLATE_LB};
use rusqlite::types::Value;
use rusqlite::{Connection, Row};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};

/// One row to insert: the table, its columns (without `updated_at`, which the insert stamps) and
/// the values in that order.
pub(crate) struct Ins {
    pub table: &'static str,
    pub cols: &'static str,
    pub vals: Vec<Value>,
}

/// What Kotlin stored about a session, kept to compare with what the ported rules give.
pub(crate) struct KotlinSession {
    pub id: SessionId,
    pub started_at: i64,
    pub volume_lb: f64,
    pub set_count: i64,
    pub pr_count: i64,
}

/// Everything the import writes, read and checked.
pub(crate) struct Plan {
    pub rows: Vec<Ins>,
    pub settings: Vec<(String, String)>,
    pub kotlin_sessions: Vec<KotlinSession>,
    /// (logged exercise, session, exercise id, Kotlin's `was_pr`)
    pub kotlin_was_pr: Vec<(i64, SessionId, String, bool)>,
    pub lifts: BTreeSet<String>,
    pub report: ImportReport,
}

/// The DataStore keys that become `settings` rows (RS_STORE.md section 2). Everything else is
/// dropped and named in the report; `liked_exercises`, `disliked_exercises` and
/// `pinned_exercises` go to `exercise_pref`, `max_db_weight_lb` is replaced by the dumbbell table.
pub const KEPT_SETTINGS: &[&str] = &[
    "days_per_week", "user_goal", "program_experience", "program_emphasis", "program_generation_intent", "session_minutes",
    "program_generation_seed", "priority_muscles", "muscle_skip", "muscle_light", "problem_areas",
    "plate_weight_lb",
    "rest_compound_seconds", "rest_isolation_seconds", "effort_prompt",
    "deload_week_start_ms", "block_deload_owed", "schedule_weekly", "schedule_mode", "first_day_monday",
    "cardio_weekly_target_min", "cardio_in_plan",
    "training_reminder_enabled", "training_reminder_hour", "quiet_hours_enabled", "quiet_hours_start", "quiet_hours_end",
    "quiet_hours_schedule",
    "user_name", "user_age_years", "max_hr_override", "member_since_ms", "warmup_disabled_until_ms", "haptic_strength",
    "keep_screen_on", "rest_timer_alert_enabled",
    // The look (Avex RS's Appearance keeps it under the same keys; never synced): the accent, the
    // theme and the launcher icon come over with the rest.
    "accent_color_hex", "accent_enabled", "amoled_mode", "app_icon", "accent_from_icon",
];

const DAY_MS: i64 = 24 * 60 * 60 * 1000;

fn bad(table: &str, e: rusqlite::Error) -> AvexError {
    AvexError::Invalid(format!("The backup's {table} table does not read: {e}"))
}

/// Every row of `sql`, each mapped by `f`; a failure names the table.
fn all<T>(conn: &Connection, table: &str, sql: &str, f: impl FnMut(&Row) -> rusqlite::Result<T>) -> Result<Vec<T>> {
    let mut stmt = conn.prepare(sql).map_err(|e| bad(table, e))?;
    let rows = stmt.query_map([], f).map_err(|e| bad(table, e))?;
    rows.collect::<rusqlite::Result<Vec<T>>>().map_err(|e| bad(table, e))
}

fn v<T: Into<Value>>(x: T) -> Value { x.into() }

fn opt_text(x: Option<String>) -> Value {
    x.filter(|s| !s.is_empty()).map_or(Value::Null, Value::Text)
}

fn unit_from(raw: &str) -> Option<ExerciseUnit> {
    ExerciseUnit::from_code(raw).or_else(|| ExerciseUnit::ALL.into_iter().find(|u| format!("{u:?}").eq_ignore_ascii_case(raw)))
}

fn muscle_from(raw: &str) -> Option<MuscleGroup> {
    MuscleGroup::from_code(raw).or_else(|| serde_json::from_value(serde_json::Value::String(raw.to_string())).ok())
}

fn problem_from(raw: &str) -> Option<ProblemArea> {
    use ProblemArea::*;
    [Neck, Shoulders, Elbows, Wrists, LowerBack, Hips, Knees, Ankles].into_iter()
        .find(|p| p.code() == raw).or_else(|| serde_json::from_value(serde_json::Value::String(raw.to_string())).ok())
}

pub(crate) fn read(room: &Connection, prefs: &BTreeMap<String, PrefValue>, photo_index: Option<&[u8]>, opts: &ImportOptions) -> Result<Plan> {
    let mut report = ImportReport { dumbbell_load: opts.dumbbell_load, ..ImportReport::default() };
    let mut rows: Vec<Ins> = Vec::new();

    // ── Settings ──
    let mut settings: Vec<(String, String)> = Vec::new();
    for (k, val) in prefs {
        if KEPT_SETTINGS.contains(&k.as_str()) {
            settings.push((k.clone(), val.as_setting()));
        } else if !["liked_exercises", "disliked_exercises", "pinned_exercises"].contains(&k.as_str()) {
            report.settings_dropped.push(k.clone());
        }
    }
    let basis = match opts.dumbbell_load { DumbbellLoad::PerDumbbell => "per_dumbbell", DumbbellLoad::Pair => "pair" };
    settings.push(("dumbbell_load_basis".into(), basis.into()));
    report.settings = settings.len();
    let pref = |k: &str| prefs.get(k);
    let num = |k: &str| -> Option<f64> {
        match pref(k)? {
            PrefValue::Int(i) => Some(*i as f64), PrefValue::Long(l) => Some(*l as f64), PrefValue::Float(f) => Some(*f as f64),
            PrefValue::Double(d) => Some(*d), PrefValue::Str(s) => s.parse().ok(), _ => None,
        }
    };
    let string = |k: &str| match pref(k) { Some(PrefValue::Str(s)) if !s.is_empty() => Some(s.clone()), _ => None };
    let set_of = |k: &str| -> BTreeSet<String> {
        match pref(k) { Some(PrefValue::StringSet(v)) => v.iter().cloned().collect(), _ => BTreeSet::new() }
    };
    let plate_lb = num("plate_weight_lb").filter(|p| p.is_finite() && *p > 0.0).unwrap_or(PLATE_LB);
    report.plate_lb = plate_lb;

    // ── Sessions ──
    // (id, day_key, started_at, finished_at, volume, pr_count, set_count, deload_marked_here, tags, type, untracked, journal, intensity, active)
    type RoomSession = (i64, String, i64, Option<i64>, Option<f64>, i64, i64, bool, String, String, bool, String, String, i64);
    let sessions: Vec<RoomSession> = all(room, "session",
        "SELECT id, day_key, started_at, finished_at, total_volume_lb, pr_count, set_count, deload_marked_here, tags, session_type,
                is_untracked, journal, intensity, active_seconds FROM session ORDER BY id",
        |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?, r.get(6)?, r.get(7)?, r.get(8)?, r.get(9)?,
                r.get(10)?, r.get(11)?, r.get(12)?, r.get(13)?)))?;
    let mut kept: HashMap<i64, String> = HashMap::new();
    let mut unfinished: HashSet<i64> = HashSet::new();
    let mut kotlin_sessions = Vec::new();
    for s in sessions {
        let Some(finished_at) = s.3 else {
            unfinished.insert(s.0);
            report.unfinished_dropped.push(s.0);
            continue;
        };
        let uid = format!("imp:session:{}", s.0);
        kotlin_sessions.push(KotlinSession { id: s.0, started_at: s.2, volume_lb: s.4.unwrap_or(0.0), set_count: s.6, pr_count: s.5 });
        rows.push(Ins {
            table: "session",
            cols: "id, uid, day_key, started_at, finished_at, active_seconds, session_type, intensity, is_untracked, journal, tags, deload_marked_here",
            vals: vec![v(s.0), v(uid.clone()), v(s.1), v(s.2), v(finished_at), v(s.13), v(s.9), v(s.12), v(s.10), v(s.11), v(s.8), v(s.7)],
        });
        kept.insert(s.0, uid);
    }
    report.sessions = kept.len();
    // A child of a kept session is carried; of an unfinished one, dropped with it; of none, an orphan.
    let keep_child = |session: i64, report: &mut ImportReport| -> bool {
        if kept.contains_key(&session) { return true; }
        if !unfinished.contains(&session) { report.orphans_dropped += 1; }
        false
    };

    // ── Logged exercises ──
    type RoomExercise = (i64, i64, String, i64, Option<String>, Option<String>, Option<String>, bool, bool, Option<String>, bool, Option<String>, Option<String>);
    let exercises: Vec<RoomExercise> = all(room, "logged_exercise",
        "SELECT id, session_id, exercise_id, order_index, swapped_name, swapped_unit, difficulty, hit_full_target, was_pr, note, skipped,
                superset_group, slot_id FROM logged_exercise ORDER BY id",
        |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?, r.get(6)?, r.get(7)?, r.get(8)?, r.get(9)?,
                r.get(10)?, r.get(11)?, r.get(12)?)))?;
    let mut unit_of: HashMap<i64, ExerciseUnit> = HashMap::new();
    let mut kotlin_was_pr = Vec::new();
    let mut lifts = BTreeSet::new();
    let mut unknown = BTreeSet::new();
    for e in exercises {
        if !keep_child(e.1, &mut report) { continue; }
        let swapped = e.4.filter(|n| !n.trim().is_empty());
        // Kotlin's `Program.exerciseDisplayName`: the swap's name, the library (here the pool and
        // the whole Kotlin library), the seed split, then the id made readable.
        let name = swapped.clone()
            .or_else(|| library::display_name(&e.2).map(str::to_string))
            .unwrap_or_else(|| { unknown.insert(e.2.clone()); library::humanize_id(&e.2) });
        // Kotlin's placeholder for an unknown id is a dumbbell lift.
        let unit = e.5.as_deref().filter(|u| !u.is_empty()).and_then(unit_from)
            .or_else(|| library::unit_of(&e.2)).unwrap_or(ExerciseUnit::Dumbbell);
        unit_of.insert(e.0, unit);
        kotlin_was_pr.push((e.0, e.1, e.2.clone(), e.8));
        lifts.insert(e.2.clone());
        rows.push(Ins {
            table: "logged_exercise",
            cols: "id, uid, session_id, exercise_id, slot_key, name, unit, order_index, difficulty, hit_full_target, skipped, note, superset_group",
            vals: vec![v(e.0), v(format!("imp:logged_exercise:{}", e.0)), v(e.1), v(e.2), opt_text(e.12), v(name), v(unit.code().to_string()), v(e.3),
                       opt_text(e.6), v(e.7), v(e.10), v(e.9.unwrap_or_default()), opt_text(e.11)],
        });
        report.exercises += 1;
    }
    report.unknown_ids = unknown.into_iter().collect();

    // ── Logged sets ──
    type RoomSet = (i64, i64, i64, String, Option<f64>, i64, i64, Option<String>, bool, bool, bool, Option<String>, Option<String>, Option<f64>, Option<i64>);
    let sets: Vec<RoomSet> = all(room, "logged_set",
        "SELECT id, logged_exercise_id, set_index, weight_text, weight_lb, reps, completed_at, difficulty_tag, is_amrap, is_assisted,
                to_failure, set_type, drop_annotation, rpe, duration_seconds FROM logged_set ORDER BY id",
        |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?, r.get(6)?, r.get(7)?, r.get(8)?, r.get(9)?,
                r.get(10)?, r.get(11)?, r.get(12)?, r.get(13)?, r.get(14)?)))?;
    let exercise_ids: HashSet<i64> = unit_of.keys().copied().collect();
    let all_exercises: HashSet<i64> = all(room, "logged_exercise", "SELECT id FROM logged_exercise", |r| r.get(0))?.into_iter().collect();
    for s in sets {
        if !exercise_ids.contains(&s.1) {
            // Under an unfinished session's exercise it went with it; anywhere else it is an orphan.
            if !all_exercises.contains(&s.1) { report.orphans_dropped += 1; }
            continue;
        }
        let unit = unit_of[&s.1];
        let (mut weight_text, mut weight_lb, mut plates) = (s.3, s.4.filter(|w| w.is_finite()), None);
        if unit == ExerciseUnit::Dumbbell && opts.dumbbell_load == DumbbellLoad::Pair {
            if let Some(w) = weight_lb {
                weight_lb = Some(w / 2.0);
                weight_text = trim_decimal(w / 2.0);
            }
        }
        if unit == ExerciseUnit::Plates {
            if let Some(w) = weight_lb {
                let n = w / plate_lb;
                if (n - n.round()).abs() * plate_lb > crate::gear::LOAD_EPS_LB {
                    report.plates_not_whole.push((s.0, w, n));
                }
                plates = Some(n);
            }
        }
        rows.push(Ins {
            table: "logged_set",
            cols: "id, uid, logged_exercise_id, set_index, weight_text, weight_lb, plates, reps, rpe, to_failure, difficulty_tag, set_type,
                   duration_seconds, is_assisted, is_amrap, drop_annotation, completed_at",
            vals: vec![v(s.0), v(format!("imp:logged_set:{}", s.0)), v(s.1), v(s.2), v(weight_text), v(weight_lb), v(plates), v(s.5),
                       v(s.13), v(s.10), opt_text(s.7), opt_text(s.11), v(s.14), v(s.9), v(s.8), opt_text(s.12), v(s.6)],
        });
        report.sets += 1;
    }

    // ── A session's other children ──
    for (id, session, started, ended, seen) in all(room, "session_segment",
        "SELECT id, session_id, started_at, ended_at, last_seen_at FROM session_segment ORDER BY id",
        |r| Ok((r.get::<_, i64>(0)?, r.get::<_, i64>(1)?, r.get::<_, i64>(2)?, r.get::<_, Option<i64>>(3)?, r.get::<_, Option<i64>>(4)?)))? {
        if !keep_child(session, &mut report) { continue; }
        rows.push(Ins { table: "session_segment", cols: "id, uid, session_id, started_at, ended_at, last_seen_at",
            vals: vec![v(id), v(format!("imp:session_segment:{id}")), v(session), v(started), v(ended), v(seen)] });
        report.segments += 1;
    }
    type RoomRest = (i64, i64, String, i64, i64, i64, String, i64, i64);
    let rests: Vec<RoomRest> = all(room, "rest_event",
        "SELECT id, session_id, exercise_id, set_index, planned_seconds, realized_seconds, ended_by, seconds_added, logged_at FROM rest_event ORDER BY id",
        |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?, r.get(6)?, r.get(7)?, r.get(8)?)))?;
    for e in rests {
        if !keep_child(e.1, &mut report) { continue; }
        rows.push(Ins { table: "rest_event",
            cols: "id, uid, session_id, exercise_id, set_index, planned_seconds, realized_seconds, ended_by, seconds_added, logged_at",
            vals: vec![v(e.0), v(format!("imp:rest_event:{}", e.0)), v(e.1), v(e.2), v(e.3), v(e.4), v(e.5), v(e.6), v(e.7), v(e.8)] });
        report.rest_events += 1;
    }
    for (session, at, bpm) in all(room, "session_hr_sample", "SELECT session_id, at_ms, bpm FROM session_hr_sample ORDER BY session_id, at_ms",
        |r| Ok((r.get::<_, i64>(0)?, r.get::<_, i64>(1)?, r.get::<_, i64>(2)?)))? {
        if !keep_child(session, &mut report) { continue; }
        rows.push(Ins { table: "hr_sample", cols: "uid, session_id, at_ms, bpm",
            vals: vec![v(format!("hr:{}:{at}", kept[&session])), v(session), v(at), v(bpm)] });
        report.hr_samples += 1;
    }

    // ── The program: Room's days and slots with every customization folded in ──
    let days: Vec<(String, i64, String, String, String, String)> = all(room, "program_day",
        "SELECT id, position, name, word, accent_hex, archetype FROM program_day ORDER BY position, id",
        |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?)))?;
    // (id, day id, position, library id, sets, reps)
    type RoomSlot = (String, String, i64, String, i64, String);
    let slots: Vec<RoomSlot> = all(room, "program_slot",
        "SELECT id, day_id, position, exercise_lib_id, sets, reps FROM program_slot ORDER BY day_id, position, id",
        |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?)))?;
    // (day_key, exercise_id) → (rep_range_override, sets_override, order_override, removed, source)
    type Custom = (Option<String>, i64, i64, bool, String);
    let mut custom: HashMap<(String, String), Custom> = HashMap::new();
    for (day, ex, reps, sets, order, removed, source) in all(room, "program_customization",
        "SELECT day_key, exercise_id, rep_range_override, sets_override, order_override, removed, source FROM program_customization",
        |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, Option<String>>(2)?, r.get::<_, i64>(3)?, r.get::<_, i64>(4)?,
                r.get::<_, bool>(5)?, r.get::<_, String>(6)?)))? {
        if ex.starts_with("custom_") {
            report.custom_dropped.push(format!("{day}/{ex}"));
            continue;
        }
        custom.insert((day, ex), (reps, sets, order, removed, source));
    }
    // exercise_id → (swapped_name, rest seconds, pinned note, source, swapped_exercise_id)
    type ExCustom = (String, Option<i64>, String, String, Option<String>);
    let ex_custom: BTreeMap<String, ExCustom> = all(room, "exercise_customization",
        "SELECT exercise_id, swapped_name, rest_timer_override_seconds, pinned_note, source, swapped_exercise_id FROM exercise_customization",
        |r| Ok((r.get::<_, String>(0)?, (r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?))))?.into_iter().collect();
    if !days.is_empty() {
        let mut params = GenerationParams::new(num("days_per_week").map_or(days.len() as i32, |d| d as i32));
        if let Some(g) = string("user_goal") { params.goal = g; }
        if let Some(x) = string("program_experience") { params.experience = x; }
        if let Some(x) = string("program_emphasis") { params.emphasis = x; }
        params.session_minutes = num("session_minutes").map(|m| m as i32).filter(|m| *m > 0);
        params.priority_muscles = set_of("priority_muscles").iter().filter_map(|m| muscle_from(m)).collect();
        params.skip_muscles = set_of("muscle_skip").iter().filter_map(|m| muscle_from(m)).collect();
        params.light_muscles = set_of("muscle_light").iter().filter_map(|m| muscle_from(m)).collect();
        params.problem_areas = set_of("problem_areas").iter().filter_map(|p| problem_from(p)).collect();
        params.pinned = set_of("pinned_exercises");
        let prefs = Preferences { liked: set_of("liked_exercises"), disliked: set_of("disliked_exercises"), recent: BTreeSet::new() };
        let seed = num("program_generation_seed").map_or(0, |s| s as i64);
        rows.push(Ins {
            table: "program",
            cols: "id, uid, created_at, seed, days_per_week, goal, experience, emphasis, session_minutes, deload, params, active",
            vals: vec![v(1), v("imp:program:1".to_string()), v(opts.now), v(seed), v(params.days_per_week), v(params.goal.clone()),
                       v(params.experience.clone()), v(params.emphasis.clone()), v(params.session_minutes), v(false),
                       v(crate::avex::read::params_json(&params, &prefs).to_string()), v(true)],
        });
        for (di, d) in days.iter().enumerate() {
            let day_id = di as i64 + 1;
            rows.push(Ins { table: "program_day", cols: "id, uid, program_id, day_key, position, name, word, accent_hex, archetype",
                vals: vec![v(day_id), v(format!("imp:program_day:{}", d.0)), v(1), v(d.0.clone()), v(di as i64), v(d.2.clone()),
                           v(d.3.clone()), v(d.4.clone()), v(d.5.clone())] });
            report.program_days += 1;
            // Kotlin's `editablePlanForDay`: an explicit order override first, else the plan's place.
            let mut mine: Vec<(i64, &RoomSlot)> = slots.iter().filter(|s| s.1 == d.0).enumerate()
                .map(|(i, s)| {
                    let order = custom.get(&(d.0.clone(), s.3.clone())).map(|c| c.2).filter(|o| *o != 999).unwrap_or(i as i64 * 10);
                    (order, s)
                }).collect();
            mine.sort_by_key(|(o, _)| *o);
            let mut position = 0i64;
            for (_, s) in mine {
                let c = custom.get(&(d.0.clone(), s.3.clone()));
                if c.is_some_and(|c| c.3) { report.removed_slots += 1; continue; }
                let reps = c.and_then(|c| c.0.clone()).filter(|r| !r.is_empty()).unwrap_or_else(|| s.5.clone());
                let sets = c.map(|c| c.1).filter(|n| *n > 0).unwrap_or(s.4);
                let mut source = c.map(|c| c.4.clone());
                let mut exercise = s.3.clone();
                if let Some(x) = ex_custom.get(&s.3) {
                    let to = x.4.clone().filter(|t| !t.is_empty()).or_else(|| {
                        Some(x.0.as_str()).filter(|n| !n.is_empty()).and_then(library::by_name).map(|d| d.id.to_string())
                    });
                    if let Some(to) = to {
                        exercise = to;
                        source = Some(x.3.clone());
                    }
                }
                let source = source.unwrap_or_else(|| "coach".into());
                let locked = c.is_some() || exercise != s.3;
                let original = (exercise != s.3).then(|| s.3.clone());
                rows.push(Ins { table: "program_slot", cols: "uid, day_id, slot_key, position, exercise_id, sets, reps, source, locked, original_exercise_id",
                    vals: vec![v(format!("imp:program_slot:{}", s.0)), v(day_id), v(s.0.clone()), v(position), v(exercise), v(sets), v(reps),
                               v(source.clone()), v(locked && source == "user"), v(original)] });
                position += 1;
                report.program_slots += 1;
            }
        }
    }
    for (id, day, label, order, hint) in all(room, "warmup_routine_item",
        "SELECT id, day_key, label, order_index, duration_hint FROM warmup_routine_item ORDER BY id",
        |r| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?, r.get::<_, String>(2)?, r.get::<_, i64>(3)?, r.get::<_, Option<String>>(4)?)))? {
        rows.push(Ins { table: "warmup_item", cols: "id, uid, day_key, label, position, duration_hint",
            vals: vec![v(id), v(format!("imp:warmup_routine_item:{id}")), v(day), v(label), v(order), v(hint.unwrap_or_default())] });
        report.warmup_items += 1;
    }

    // ── Per movement: rest, pinned cue, liking, pinned ──
    let (liked, disliked, pinned) = (set_of("liked_exercises"), set_of("disliked_exercises"), set_of("pinned_exercises"));
    let ids: BTreeSet<&String> = ex_custom.keys().chain(&liked).chain(&disliked).chain(&pinned).collect();
    for id in ids {
        let x = ex_custom.get(id);
        let rest = x.and_then(|x| x.1);
        let note = x.map(|x| x.2.clone()).unwrap_or_default();
        let liking = if disliked.contains(id) { Some("disliked") } else if liked.contains(id) { Some("liked") } else { None };
        if rest.is_none() && note.is_empty() && liking.is_none() && !pinned.contains(id) { continue; }
        rows.push(Ins { table: "exercise_pref", cols: "uid, exercise_id, rest_seconds, liking, pinned, pinned_note",
            vals: vec![v(format!("ex:{id}")), v(id.clone()), v(rest), v(liking.map(str::to_string)), v(pinned.contains(id)), v(note)] });
        report.exercise_prefs += 1;
    }

    // ── The body ──
    for (id, date, lb, at, note) in all(room, "bodyweight_entry", "SELECT id, date_key, weight_lb, recorded_at, note FROM bodyweight_entry ORDER BY id",
        |r| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?, r.get::<_, f64>(2)?, r.get::<_, i64>(3)?, r.get::<_, Option<String>>(4)?)))? {
        rows.push(Ins { table: "bodyweight", cols: "id, uid, date, weight_lb, recorded_at, note",
            vals: vec![v(id), v(format!("bw:{date}")), v(date), v(lb), v(at), v(note.unwrap_or_default())] });
        report.bodyweights += 1;
    }
    let metrics = [
        ("body_fat", "SELECT 'body_fat', date_key, percent, recorded_at FROM body_fat ORDER BY id"),
        ("lean_mass", "SELECT 'lean_mass', date_key, weight_lb, recorded_at FROM lean_mass ORDER BY id"),
        ("body_measurement", "SELECT type, date_key, value_cm, recorded_at FROM body_measurement ORDER BY id"),
    ];
    for (table, sql) in metrics {
        for (kind, date, value, at) in all(room, table, sql,
            |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, f64>(2)?, r.get::<_, i64>(3)?)))? {
            rows.push(Ins { table: "body_metric", cols: "uid, kind, date, value, recorded_at",
                vals: vec![v(format!("{kind}:{date}")), v(kind), v(date), v(value), v(at)] });
            report.body_metrics += 1;
        }
    }
    type Checkin = (i64, String, Option<i64>, Option<i64>, Option<i64>, Option<i64>, bool, String, bool, i64);
    let checkins: Vec<Checkin> = all(room, "checkin_entry",
        "SELECT id, date_key, sleep_quality, soreness, stress, motivation, sick, sore_muscles, skipped, recorded_at FROM checkin_entry ORDER BY id",
        |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?, r.get(6)?, r.get(7)?, r.get(8)?, r.get(9)?)))?;
    for c in checkins {
        rows.push(Ins { table: "checkin", cols: "id, uid, date, sleep_quality, soreness, stress, motivation, sick, sore_muscles, skipped, recorded_at",
            vals: vec![v(c.0), v(format!("ci:{}", c.1)), v(c.1), v(c.2), v(c.3), v(c.4), v(c.5), v(c.6), v(c.7), v(c.8), v(c.9)] });
        report.checkins += 1;
    }
    for (date, kind, note) in all(room, "rest_day_entry", "SELECT date_key, type, note FROM rest_day_entry ORDER BY date_key",
        |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, String>(2)?)))? {
        rows.push(Ins { table: "rest_day", cols: "uid, date, type, note", vals: vec![v(format!("rd:{date}")), v(date), v(kind), v(note)] });
        report.rest_days += 1;
    }
    for (id, scope, target, note, started, cleared) in all(room, "injury_restriction",
        "SELECT id, scope, target_key, note, started_at, cleared_at FROM injury_restriction ORDER BY id",
        |r| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?, r.get::<_, String>(2)?, r.get::<_, String>(3)?, r.get::<_, i64>(4)?, r.get::<_, Option<i64>>(5)?)))? {
        rows.push(Ins { table: "injury", cols: "id, uid, scope, target_key, note, started_at, cleared_at",
            vals: vec![v(id), v(format!("imp:injury_restriction:{id}")), v(scope), v(target), v(note), v(started), v(cleared)] });
        report.injuries += 1;
    }
    for (id, start, end, label) in all(room, "vacation_period", "SELECT id, start_date, end_date, label FROM vacation_period ORDER BY id",
        |r| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?, r.get::<_, String>(2)?, r.get::<_, String>(3)?)))? {
        rows.push(Ins { table: "vacation", cols: "id, uid, start_date, end_date, label",
            vals: vec![v(id), v(format!("imp:vacation_period:{id}")), v(start), v(end), v(label)] });
        report.vacations += 1;
    }

    // ── Cardio ──
    type RoomCardio = (i64, i64, String, i64, Option<f64>, Option<String>, Option<String>, Option<String>, Option<i64>, Option<String>,
                       Option<f64>, Option<i64>, Option<f64>, Option<String>);
    let cardio: Vec<RoomCardio> = all(room, "cardio_entry",
        "SELECT id, date, type, duration_min, distance_km, effort, rest_reason, note, interval_count, hr_zone, incline_pct, laps, elevation_m,
                conditions FROM cardio_entry ORDER BY id",
        |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?, r.get(6)?, r.get(7)?, r.get(8)?, r.get(9)?, r.get(10)?,
                r.get(11)?, r.get(12)?, r.get(13)?)))?;
    for c in cardio {
        rows.push(Ins { table: "cardio",
            cols: "id, uid, date, type, duration_min, distance_km, effort, rest_reason, note, interval_count, hr_zone, incline_pct, laps, elevation_m, conditions",
            vals: vec![v(c.0), v(format!("imp:cardio_entry:{}", c.0)), v(c.1), v(c.2), v(c.3), v(c.4), v(c.5), v(c.6), v(c.7), v(c.8), v(c.9),
                       v(c.10), v(c.11), v(c.12), v(c.13)] });
        report.cardio += 1;
    }

    // ── The coach ──
    for (week, ran, status, hold) in all(room, "coach_pass", "SELECT week_id, ran_at, status, hold_reason FROM coach_pass ORDER BY week_id",
        |r| Ok((r.get::<_, String>(0)?, r.get::<_, i64>(1)?, r.get::<_, String>(2)?, r.get::<_, Option<String>>(3)?)))? {
        rows.push(Ins { table: "coach_pass", cols: "uid, week_id, ran_at, status, hold_reason",
            vals: vec![v(format!("pass:{week}")), v(week), v(ran), v(status), v(hold)] });
        report.coach_passes += 1;
    }
    let decisions: Vec<Vec<Value>> = all(room, "coach_decision",
        "SELECT id, week_id, scope, scope_key, type, target_key, target_name, day_key, summary, reason, payload, status, applied_at, outcome,
                undo_data, undo_expires_at, lesson_id FROM coach_decision ORDER BY id",
        |r| {
            let id: i64 = r.get(0)?;
            let applied: Option<i64> = r.get(12)?;
            Ok(vec![
                v(id), v(format!("imp:coach_decision:{id}")), v(r.get::<_, String>(1)?), v(r.get::<_, String>(2)?), v(r.get::<_, String>(3)?),
                v(r.get::<_, String>(4)?), v(r.get::<_, String>(5)?), v(r.get::<_, String>(6)?), v(r.get::<_, String>(7)?),
                v(r.get::<_, String>(8)?), v(r.get::<_, String>(9)?), v(r.get::<_, Option<String>>(10)?), v(r.get::<_, String>(11)?),
                v(applied), v(applied.map(|a| a + 14 * DAY_MS)), v(r.get::<_, String>(13)?), v(r.get::<_, Option<String>>(14)?),
                v(r.get::<_, Option<i64>>(15)?), v(r.get::<_, Option<String>>(16)?),
            ])
        })?;
    for vals in decisions {
        rows.push(Ins { table: "coach_change",
            cols: "id, uid, week_id, scope, scope_key, type, target_key, target_name, day_key, summary, reason, payload, status, applied_at,
                   watch_until, outcome, undo_data, undo_expires_at, lesson_id",
            vals });
        report.coach_changes += 1;
    }
    type Block = (i64, String, i64, i64, String, i64, String, Option<i64>);
    let blocks: Vec<Block> = all(room, "training_block",
        "SELECT id, phase, week_index, planned_weeks, intent, started_at, last_advanced_week, ended_at FROM training_block ORDER BY id",
        |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?, r.get(6)?, r.get(7)?)))?;
    for b in blocks {
        rows.push(Ins { table: "training_block", cols: "id, uid, phase, week_index, planned_weeks, intent, started_at, last_advanced_week, ended_at",
            vals: vec![v(b.0), v(format!("imp:training_block:{}", b.0)), v(b.1), v(b.2), v(b.3), v(b.4), v(b.5), v(b.6), v(b.7)] });
        report.training_blocks += 1;
    }
    for (id, lesson, kind, at) in all(room, "lesson_event", "SELECT id, lesson_id, kind, at_ms FROM lesson_event ORDER BY id",
        |r| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?, r.get::<_, String>(2)?, r.get::<_, i64>(3)?)))? {
        rows.push(Ins { table: "lesson_event", cols: "id, uid, lesson_id, kind, at_ms",
            vals: vec![v(id), v(format!("imp:lesson_event:{id}")), v(lesson), v(kind), v(at)] });
        report.lesson_events += 1;
    }

    // ── Progress photos: the index only; the app copies the files ──
    if let Some(bytes) = photo_index {
        let arr: Vec<serde_json::Value> = serde_json::from_slice(bytes)
            .map_err(|e| AvexError::Invalid(format!("The backup's progress_photos/index.json does not read: {e}")))?;
        let mut seen = HashSet::new();
        for p in arr {
            let file = p.get("file").and_then(|f| f.as_str()).map(str::trim).unwrap_or_default().to_string();
            let Some(taken) = p.get("takenAtMs").and_then(|t| t.as_i64()) else { continue };
            // Kotlin's `safeFile`: a bare file name, nothing that climbs out of the folder.
            if file.is_empty() || file.contains('/') || file.contains('\\') || file.starts_with('.') || !seen.insert(file.clone()) { continue; }
            let s = |k: &str| p.get(k).and_then(|x| x.as_str()).unwrap_or_default().to_string();
            rows.push(Ins { table: "photo", cols: "uid, file_name, taken_at, title, note, pose, weight_lb",
                vals: vec![v(format!("ph:{file}")), v(file), v(taken), v(s("title")), v(s("note")), v(s("pose")),
                           v(p.get("weightLb").and_then(|w| w.as_f64()))] });
            report.photos += 1;
        }
    }

    Ok(Plan { rows, settings, kotlin_sessions, kotlin_was_pr, lifts, report })
}

/// Compares Kotlin's stored totals and flags with the ported ones now in the store.
pub(crate) fn compare(tx: &Connection, plan: &mut Plan) -> Result<()> {
    let report = &mut plan.report;
    let mut stmt = tx.prepare("SELECT total_volume_lb, set_count, pr_count FROM session WHERE id = ?1")?;
    for k in &plan.kotlin_sessions {
        let (volume, sets, prs): (f64, i64, i64) = stmt.query_row([k.id], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)))?;
        report.kotlin.sessions += 1;
        report.kotlin.sets += k.set_count;
        report.kotlin.volume_lb += k.volume_lb;
        report.kotlin.prs += k.pr_count;
        report.ported.sessions += 1;
        report.ported.sets += sets;
        report.ported.volume_lb += volume;
        report.ported.prs += prs;
        let mut miss = |what: &'static str, kotlin: f64, ported: f64| {
            report.mismatches.push(Mismatch { session: k.id, started_at: k.started_at, what, exercise: String::new(), kotlin, ported });
        };
        if (k.volume_lb - volume).abs() > 0.01 { miss("volume_lb", k.volume_lb, volume); }
        if k.set_count != sets { miss("set_count", k.set_count as f64, sets as f64); }
        if k.pr_count != prs { miss("pr_count", k.pr_count as f64, prs as f64); }
    }
    let started: HashMap<SessionId, i64> = plan.kotlin_sessions.iter().map(|k| (k.id, k.started_at)).collect();
    let mut stmt = tx.prepare("SELECT was_pr FROM logged_exercise WHERE id = ?1")?;
    for (le, session, exercise, kotlin) in &plan.kotlin_was_pr {
        let ported: bool = stmt.query_row([le], |r| r.get(0))?;
        if ported != *kotlin {
            report.mismatches.push(Mismatch {
                session: *session, started_at: started[session], what: "was_pr", exercise: exercise.clone(),
                kotlin: f64::from(u8::from(*kotlin)), ported: f64::from(u8::from(ported)),
            });
        }
    }
    report.mismatches.sort_by(|a, b| (a.started_at, a.session, a.what, &a.exercise).cmp(&(b.started_at, b.session, b.what, &b.exercise)));
    Ok(())
}
