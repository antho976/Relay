// Cardio in the store, end to end, over an in-memory store with the clock pinned.

use super::*;
use crate::avex::{LogSet, SCHEDULE_KEY, encode_schedule};
use crate::cardio::{mi_to_km, CardioField};
use crate::generator::{GenerationParams, Preferences};
use crate::program::{GeneratedDay, GeneratedExercise};
use crate::week::directive::Kind;

const HOUR: i64 = 3_600_000;
/// 2026-01-05, a Monday, 00:00 UTC.
const BASE: i64 = 1_767_571_200_000;

fn utc() -> TimeZone { TimeZone::UTC }
fn at(day: i64, hour: i64) -> i64 { BASE + day * DAY_MS + hour * HOUR }

/// Upper and lower, Monday, Tuesday, Thursday and Friday: lower is two leg movements, so cardio
/// keeps clear of it.
fn owner() -> Avex {
    let mut a = Avex::open_in_memory().unwrap();
    let ex = |id: &str| GeneratedExercise { lib_id: id.into(), sets: 2, reps: "8-12".into() };
    let day = |key: &str, name: &str, ids: &[&str]| GeneratedDay { key: key.into(), name: name.into(), word: name.to_uppercase(), accent_hex: "#fff".into(),
        archetype: key.into(), exercises: ids.iter().map(|i| ex(i)).collect() };
    let days = [day("upper", "Upper", &["db-bench-press", "db-row"]), day("lower", "Lower", &["goblet-squat", "db-romanian-deadlift"])];
    a.save_program(&GenerationParams::new(4), &Preferences::default(), 7, &days, 0).unwrap();
    let week: [String; 7] = ["upper", "lower", "", "upper", "lower", "", ""].map(str::to_string);
    a.set_setting(SCHEDULE_KEY, &encode_schedule(&week), 0).unwrap();
    a
}

fn workout(a: &mut Avex, day: &str, at: i64) {
    let s = a.start_workout(day, at).unwrap();
    let view = a.day_with_targets(day).unwrap().unwrap();
    let mut t = at;
    for c in &view.slots {
        t += 60_000;
        a.log_set(&LogSet { session: s, exercise_id: c.exercise_id.clone(), slot_key: c.slot_key.clone(), uid: None, load: c.targets[0].load.unwrap(), reps: 10,
            rpe: Some(8.0), to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: t }).unwrap();
    }
    a.finish_workout(s, at + HOUR).unwrap();
}

/// Three workouts the week before, and Monday and Tuesday of this one.
fn trained() -> Avex {
    let mut a = owner();
    for (d, k) in [(-7, "upper"), (-6, "lower"), (-4, "upper"), (0, "upper"), (1, "lower")] { workout(&mut a, k, at(d, 18)); }
    a
}

fn run(date: i64, min: i32, mi: f64) -> CardioInput {
    CardioInput { date, kind: "run".into(), duration_min: min, distance_km: Some(mi_to_km(mi)), effort: Some("easy".into()), ..Default::default() }
}

#[test]
fn each_type_keeps_the_fields_it_has_and_drops_the_rest() {
    let mut a = owner();
    for (i, t) in CardioType::ALL.into_iter().enumerate() {
        let input = CardioInput { date: at(0, 8 + i as i64), kind: t.code().into(), duration_min: 30, distance_km: Some(5.0), effort: Some("hard".into()),
            rest_reason: Some("sore".into()), note: Some("  felt good ".into()), interval_count: Some(8), hr_zone: Some("4".into()), incline_pct: Some(6.5),
            laps: Some(40), elevation_m: Some(120.0), conditions: Some("wind,hot".into()), planned_uid: None };
        let id = a.log_cardio(&input, 1).unwrap();
        let e = a.cardio_entry(id).unwrap();
        assert_eq!(e.kind, t.code());
        assert_eq!(e.note.as_deref(), Some("felt good"));
        assert_eq!(e.conditions.as_deref(), Some("hot,wind"));
        assert_eq!(e.incline_pct.is_some(), t.fields().contains(&CardioField::Incline), "{t:?}");
        assert_eq!(e.laps.is_some(), t.fields().contains(&CardioField::Laps), "{t:?}");
        assert_eq!(e.elevation_m.is_some(), t.fields().contains(&CardioField::Elevation), "{t:?}");
        assert_eq!(e.interval_count.is_some(), t == CardioType::Hiit, "{t:?}");
        if t.is_rest() {
            assert_eq!((e.duration_min, e.distance_km, e.effort.as_deref(), e.rest_reason.as_deref()), (0, None, None, Some("sore")));
        } else {
            assert_eq!((e.duration_min, e.effort.as_deref(), e.hr_zone.as_deref(), e.rest_reason.as_deref()), (30, Some("hard"), Some("4"), None));
            assert_eq!(e.distance_km.is_some(), t.has_distance(), "{t:?}");
        }
    }
    assert_eq!(a.cardio_between(i64::MIN, i64::MAX).unwrap().len(), 12);
}

#[test]
fn a_session_the_store_cannot_hold_is_refused_in_words() {
    let mut a = owner();
    let bad = |a: &mut Avex, c: CardioInput| match a.log_cardio(&c, 1) { Err(AvexError::Invalid(m)) => m, x => panic!("{x:?}") };
    assert_eq!(bad(&mut a, CardioInput { kind: "ruck".into(), ..run(0, 30, 2.0) }), "ruck is not a cardio type");
    assert_eq!(bad(&mut a, run(0, 0, 2.0)), "A session lasts 1 to 1,440 minutes");
    assert_eq!(bad(&mut a, CardioInput { distance_km: Some(-1.0), ..run(0, 30, 2.0) }), "A distance is 0 to 621 miles");
    assert_eq!(bad(&mut a, CardioInput { effort: Some("brutal".into()), ..run(0, 30, 2.0) }), "Effort is easy, moderate or hard");
    assert_eq!(bad(&mut a, CardioInput { hr_zone: Some("6".into()), ..run(0, 30, 2.0) }), "A heart-rate zone is 1 to 5");
    assert!(a.cardio_between(i64::MIN, i64::MAX).unwrap().is_empty());
}

#[test]
fn miles_typed_are_kilometres_stored() {
    let mut a = owner();
    let id = a.log_cardio(&CardioInput { kind: "treadmill".into(), ..run(at(0, 7), 30, 2.9) }, 1).unwrap();
    let km: f64 = a.conn.query_row("SELECT distance_km FROM cardio WHERE id = ?1", [id], |r| r.get(0)).unwrap();
    assert!((km - 2.9 * 1.609344).abs() < 1e-12);
    assert_eq!(crate::cardio::format_miles(km), "2.9 mi");
}

#[test]
fn edit_delete_and_undo() {
    let mut a = owner();
    let id = a.log_cardio(&run(at(0, 7), 30, 3.0), 1).unwrap();
    a.edit_cardio(id, &CardioInput { note: Some("hills".into()), ..run(at(0, 7), 35, 3.2) }, 2).unwrap();
    let e = a.cardio_entry(id).unwrap();
    assert_eq!((e.duration_min, e.note.as_deref()), (35, Some("hills")));
    a.delete_cardio(id, 3).unwrap();
    assert!(matches!(a.cardio_entry(id), Err(AvexError::NotFound(_))));
    assert!(a.cardio_week(at(0, 12), &utc()).unwrap().entries.is_empty());
    assert!(a.edit_cardio(id, &run(at(0, 7), 20, 1.0), 4).is_err());
    a.restore_cardio(id, 5).unwrap();
    assert_eq!(a.cardio_entry(id).unwrap().duration_min, 35);
    assert_eq!(a.cardio_week(at(0, 12), &utc()).unwrap().aggregate.minutes, 35);
    assert!(matches!(a.delete_cardio(999, 6), Err(AvexError::NotFound(_))));
}

#[test]
fn the_week_counts_minutes_against_the_goal() {
    let mut a = owner();
    let w = a.cardio_week(at(2, 12), &utc()).unwrap();
    assert_eq!((w.goal, w.target, w.personal_goal, w.aggregate.minutes), (150, 150, false, 0));
    a.log_cardio(&run(at(0, 7), 30, 3.0), 1).unwrap();
    a.log_cardio(&CardioInput { kind: "walk".into(), ..run(at(1, 7), 15, 0.9) }, 1).unwrap();
    a.log_cardio(&CardioInput { kind: "rest".into(), rest_reason: Some("sore".into()), ..run(at(2, 7), 0, 0.0) }, 1).unwrap();
    // Last week's to the same weekday, and the week before that keeps the streak.
    a.log_cardio(&run(at(-6, 7), 20, 2.0), 1).unwrap();
    a.log_cardio(&run(at(-14, 7), 20, 2.0), 1).unwrap();
    a.set_cardio_goal(Some(120), 2).unwrap();
    let w = a.cardio_week(at(2, 12), &utc()).unwrap();
    assert_eq!((w.goal, w.target, w.personal_goal), (120, 120, true));
    assert_eq!((w.aggregate.minutes, w.aggregate.days, w.aggregate.per_day_minutes[..3].to_vec()), (45, 2, vec![30, 15, 0]));
    assert!((w.aggregate.distance_km - mi_to_km(3.9)).abs() < 1e-9);
    assert!((w.last_week_km - mi_to_km(2.0)).abs() < 1e-9);
    assert_eq!(w.week_streak, 3);
    assert_eq!(w.entries.len(), 3);
    assert_eq!(w.load_line, "45 minutes this week, load 59.");
}

#[test]
fn the_coach_plans_cardio_around_the_lifting_days_and_a_session_logged_against_one_marks_it_done() {
    let mut a = trained();
    let now = at(2, 12); // Wednesday, a free day
    let w = a.cardio_week(now, &utc()).unwrap();
    // Wednesday and Sunday (the rest day falls after Friday's legs), finishers after both upper days.
    let lines: Vec<(usize, bool, i32, PlannedState)> = w.planned.iter().map(|p| (p.weekday, p.finisher, p.prescription.minutes, p.state)).collect();
    assert_eq!(lines, [(0, true, 15, PlannedState::Missed), (2, false, 44, PlannedState::Today), (3, true, 15, PlannedState::ToCome), (6, false, 37, PlannedState::ToCome)]);
    let wed = w.planned[1].uid.clone();
    assert_eq!(wed, "plan:2026-W02:2");
    let id = a.log_cardio(&CardioInput { planned_uid: Some(wed.clone()), ..run(at(2, 11), 44, 4.0) }, 1).unwrap();
    let w = a.cardio_week(now, &utc()).unwrap();
    assert_eq!((w.planned[1].state, w.planned[1].logged), (PlannedState::Done, Some(id)));
    // Undo of the log puts the plan back.
    a.delete_cardio(id, 2).unwrap();
    assert_eq!(a.cardio_week(now, &utc()).unwrap().planned[1].state, PlannedState::Today);
}

#[test]
fn todays_answer_is_the_planned_cardio_on_a_free_day_and_a_finisher_after_upper() {
    let mut a = trained();
    let d = a.today(at(2, 12), &utc()).unwrap().directive;
    assert_eq!((d.kind, d.headline.as_str(), d.secondary.as_deref()), (Kind::Cardio, "44 min easy", Some("A pace you could hold a conversation at")));
    assert_eq!(d.cardio.as_ref().map(|p| p.minutes), Some(44));
    // Once it is logged, the day is a rest day again.
    a.log_cardio(&run(at(2, 11), 44, 4.0), 1).unwrap();
    assert_eq!(a.today(at(2, 12), &utc()).unwrap().directive.kind, Kind::Rest);
    let d = a.today(at(3, 7), &utc()).unwrap().directive;
    assert_eq!((d.kind, d.headline.as_str(), d.secondary.as_deref()), (Kind::Train, "Upper", Some("Then 15 min easy cardio.")));
    // Friday is legs: no finisher after it.
    let d = a.today(at(4, 7), &utc()).unwrap().directive;
    assert_eq!((d.kind, d.secondary), (Kind::Train, None));
    // Cardio out of the plan: Wednesday rests.
    a.set_setting(CARDIO_IN_PLAN_KEY, "false", 2).unwrap();
    assert_eq!(a.today(at(9, 12), &utc()).unwrap().directive.kind, Kind::Rest);
}

#[test]
fn the_weeks_report_carries_cardio_minutes_and_the_plan() {
    let mut a = trained();
    a.log_cardio(&run(at(5, 7), 40, 4.0), 1).unwrap();
    let out = a.run_weekly_pass(at(7, 7), &utc()).unwrap();
    let c = &out.report.report["cardio"];
    assert_eq!(c["minutes_last_week"], 40);
    assert_eq!((c["goal"].as_i64(), c["target"].as_i64()), (Some(150), Some(150)));
    let plan: Vec<(i64, String, i64)> = c["plan"].as_array().unwrap().iter()
        .map(|p| (p["weekday"].as_i64().unwrap(), p["kind"].as_str().unwrap().to_string(), p["minutes"].as_i64().unwrap())).collect();
    assert_eq!(plan, [(0, "finisher".to_string(), 15), (2, "steady".into(), 37), (3, "finisher".into(), 15), (6, "steady".into(), 37)]);
    assert_eq!(c["load"], "40 minutes this week, load 52.");
    assert_eq!(c["base"]["trend"], "unknown");
}

#[test]
fn bests_update_and_the_progress_lens_reads_the_rules() {
    let mut a = owner();
    for (w, min) in [(-3, 33), (-2, 31), (-1, 30)] { a.log_cardio(&CardioInput { kind: "treadmill".into(), ..run(at(w * 7 + 2, 7), min, 3.0) }, 1).unwrap(); }
    let p = a.cardio_progress("treadmill", at(2, 12), &utc()).unwrap();
    assert_eq!(p.bests.as_ref().and_then(|b| b.fastest.as_ref()).map(|e| e.duration_min), Some(30));
    let fast = a.log_cardio(&CardioInput { kind: "treadmill".into(), ..run(at(2, 7), 28, 3.1) }, 1).unwrap();
    let p = a.cardio_progress("treadmill", at(2, 12), &utc()).unwrap();
    let b = p.bests.clone().unwrap();
    assert_eq!((b.fastest.map(|e| e.id), b.longest.map(|e| e.id)), (Some(fast), Some(fast)));
    let all = a.cardio_between(i64::MIN, i64::MAX).unwrap();
    let series = crate::cardio::pace_series(&all).into_iter().find(|s| s.kind == "treadmill").unwrap();
    assert_eq!(p.window, crate::cardio::pace_window(&series, at(2, 0), true, 12));
    assert_eq!(p.window.as_ref().unwrap().points.len(), 4);
    assert_eq!(p.weekly_minutes[8..], [33, 31, 30, 28]);
    assert_eq!((p.sessions, p.bests_this_month), (4, 1));
    assert_eq!(a.cardio_progress_kinds().unwrap(), ["treadmill"]);
}

#[test]
fn the_export_round_trips_cardio_rows() {
    let mut a = owner();
    a.log_cardio(&CardioInput { kind: "treadmill".into(), incline_pct: Some(6.0), hr_zone: Some("2".into()), conditions: Some("hot".into()), note: Some("easy".into()), ..run(at(0, 7), 30, 2.9) }, 1).unwrap();
    a.log_cardio(&CardioInput { kind: "hiit".into(), interval_count: Some(8), ..run(at(1, 7), 20, 0.0) }, 1).unwrap();
    a.log_cardio(&CardioInput { kind: "swim".into(), laps: Some(40), ..run(at(1, 9), 25, 0.6) }, 1).unwrap();
    a.log_cardio(&CardioInput { kind: "rest".into(), rest_reason: Some("sick".into()), ..run(at(2, 9), 0, 0.0) }, 1).unwrap();
    let gone = a.log_cardio(&run(at(2, 10), 10, 1.0), 1).unwrap();
    a.delete_cardio(gone, 2).unwrap();
    let json = a.export_json("2026-01-07T12:00:00Z", "test").unwrap();
    let h = crate::export::read(&json, "avex_export.json", "now").unwrap();
    let stored = a.cardio_between(i64::MIN, i64::MAX).unwrap();
    assert_eq!(h.cardio.len(), 4);
    for (x, e) in h.cardio.iter().zip(&stored) {
        assert_eq!((x.date, x.kind.as_str(), x.duration_min, x.distance_km), (e.date, e.kind.as_str(), e.duration_min as i64, e.distance_km));
        assert_eq!((x.effort.as_str(), x.rest_reason.as_str(), x.note.as_str()), (e.effort.as_deref().unwrap_or(""), e.rest_reason.as_deref().unwrap_or(""), e.note.as_deref().unwrap_or("")));
        assert_eq!((x.interval_count, x.laps, x.incline_pct, x.hr_zone.as_str(), x.conditions.as_str()),
            (e.interval_count.map(i64::from), e.laps.map(i64::from), e.incline_pct, e.hr_zone.as_deref().unwrap_or(""), e.conditions.as_deref().unwrap_or("")));
    }
}
