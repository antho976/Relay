use super::*;
use crate::avex::workout::tests::{set, with_program, DB, STACK};
use crate::avex::write::{Load, LogSet};

const DAY: i64 = 86_400_000;

fn utc() -> TimeZone { TimeZone::UTC }

/// Counts the statements SQLite runs on `a`'s connection while `f` runs (as history's tests do).
fn statements<T>(a: &Avex, f: impl FnOnce(&Avex) -> T) -> (T, u32) {
    unsafe extern "C" fn count(_: std::ffi::c_uint, ctx: *mut std::ffi::c_void, _: *mut std::ffi::c_void, _: *mut std::ffi::c_void) -> std::ffi::c_int {
        // SAFETY: `ctx` is the `u32` below, alive while the trace is set.
        unsafe { *(ctx as *mut u32) += 1 };
        0
    }
    let mut n: u32 = 0;
    // SAFETY: the handle is `a`'s open connection; the trace is cleared before `n` goes.
    unsafe {
        rusqlite::ffi::sqlite3_trace_v2(a.conn.handle(), rusqlite::ffi::SQLITE_TRACE_STMT as _, Some(count), &mut n as *mut u32 as *mut _);
    }
    let out = f(a);
    unsafe { rusqlite::ffi::sqlite3_trace_v2(a.conn.handle(), 0, None, std::ptr::null_mut()) };
    (out, n)
}

/// `n` workouts a day apart: DB at 20 lb (rpe 8) and the stack at 3 plates, a warm-up each.
fn store(n: i64) -> Avex {
    let mut a = Avex::open_in_memory().unwrap();
    with_program(&mut a);
    for d in 0..n {
        let at = d * DAY;
        let s = a.start_workout("push", at).unwrap();
        a.log_set(&LogSet { warmup: true, ..set(s, DB, Load::Lb(10.0), 12, at + 1) }).unwrap();
        a.log_set(&LogSet { rpe: Some(8.0), ..set(s, DB, Load::Lb(20.0), 10 + d as i32, at + 2) }).unwrap();
        a.log_set(&set(s, STACK, Load::Plates(3.0), 10, at + 3)).unwrap();
        a.finish_workout(s, at + 3_600_000).unwrap();
    }
    a
}

#[test]
fn profile_rows_hold_workouts_sets_and_the_body_in_a_fixed_number_of_statements() {
    let mut a = store(3);
    let open = a.start_workout("push", 10 * DAY).unwrap();
    a.log_set(&set(open, DB, Load::Lb(20.0), 9, 10 * DAY + 1)).unwrap();
    a.log_body_weight(jiff::civil::date(1970, 1, 2), 180.0, 1).unwrap();
    a.log_body_metric("waist", jiff::civil::date(1970, 1, 2), 85.0, 1).unwrap();
    a.add_photo("a.jpg", DAY, "FRONT", Some(180.0), 1).unwrap();
    let r = a.profile_rows(&utc()).unwrap();
    assert_eq!(r.workouts.len(), 3, "the open workout is left out");
    assert_eq!(r.workouts.iter().map(|w| w.sets).collect::<Vec<_>>(), [2, 2, 2], "warm-ups are not working sets");
    assert_eq!(r.sets.len(), 6);
    assert_eq!(r.sets[0].set.rpe, Some(8.0));
    assert_eq!((r.weights.len(), r.metrics.len(), r.photos.len()), (1, 1, 1));
    assert_eq!(r.heaviest_pair, Some(20.0));
    let bouts = r.bouts();
    assert_eq!(bouts.iter().map(|b| (b.0.as_str(), b.3.len())).collect::<Vec<_>>(), [(DB, 3), (STACK, 3)]);
    let (_, small) = statements(&a, |a| a.profile_rows(&utc()).unwrap());
    let big = store(30);
    let (_, large) = statements(&big, |a| a.profile_rows(&utc()).unwrap());
    // Twelve since the plan's "since" day may come from a setting (one more read, still fixed).
    assert_eq!((small, large), (12, 12), "a page costs the same however long the history");
}

#[test]
fn a_lift_page_reads_its_workouts_and_the_coach_target() {
    let a = store(4);
    let p = a.lift_page(DB, &utc(), 5 * DAY).unwrap();
    assert_eq!((p.name.as_str(), p.unit, p.bouts.len()), ("DB Bench Press", ExerciseUnit::Dumbbell, 4));
    assert_eq!(p.bouts[3].sets[0].reps, 13);
    let t = p.target.unwrap();
    assert_eq!(t.day_name, "Push");
    assert!(t.load.is_some() && t.reps.is_some());
    let (_, n1) = statements(&a, |a| a.lift_page(DB, &utc(), 5 * DAY).unwrap());
    let b = store(20);
    let (_, n2) = statements(&b, |a| a.lift_page(DB, &utc(), 21 * DAY).unwrap());
    assert_eq!(n1, n2);
    assert!(matches!(a.lift_page("nothing-like-it", &utc(), 0), Err(AvexError::NotFound(_))));
}

#[test]
fn body_metrics_replace_by_date_refuse_nonsense_and_delete_for_undo() {
    let mut a = Avex::open_in_memory().unwrap();
    let d = jiff::civil::date(2026, 11, 1);
    a.log_body_metric("body_fat", d, 17.0, 1).unwrap();
    a.log_body_metric("body_fat", d, 16.8, 2).unwrap();
    let rows = a.profile_rows(&utc()).unwrap().metrics;
    assert_eq!(rows, vec![Metric { kind: "body_fat".into(), date: d, value: 16.8 }]);
    match a.log_body_metric("body_fat", d, 90.0, 3) {
        Err(AvexError::Invalid(m)) => assert_eq!(m, "Body fat is between 2 and 70"),
        e => panic!("{e:?}"),
    }
    assert!(matches!(a.log_body_metric("shoe_size", d, 9.0, 3), Err(AvexError::Invalid(_))));
    a.delete_body_metric("body_fat", d, 4).unwrap();
    assert!(a.profile_rows(&utc()).unwrap().metrics.is_empty());
    assert!(matches!(a.delete_body_metric("body_fat", d, 5), Err(AvexError::NotFound(_))));
    a.log_body_metric("body_fat", d, 16.8, 6).unwrap();
    assert_eq!(a.profile_rows(&utc()).unwrap().metrics.len(), 1, "Undo brings the same row back");
}

#[test]
fn photos_are_added_deleted_restored_and_purged() {
    let mut a = Avex::open_in_memory().unwrap();
    let id = a.add_photo("p1.jpg", 5 * DAY, "SIDE", None, 1).unwrap();
    a.add_photo("p2.jpg", 6 * DAY, "", Some(171.0), 1).unwrap();
    assert!(matches!(a.add_photo("../x.jpg", 0, "", None, 1), Err(AvexError::Invalid(_))));
    assert!(matches!(a.add_photo("x.jpg", 0, "UPSIDE", None, 1), Err(AvexError::Invalid(_))));
    assert!(a.add_photo("p1.jpg", 0, "", None, 1).is_err(), "one row per file");
    let p = a.photos(&utc()).unwrap();
    assert_eq!(p.iter().map(|x| (x.file_name.as_str(), x.pose.as_str())).collect::<Vec<_>>(), [("p1.jpg", "SIDE"), ("p2.jpg", "")]);
    a.delete_photo(id, 10).unwrap();
    assert_eq!(a.photos(&utc()).unwrap().len(), 1);
    assert!(matches!(a.delete_photo(id, 11), Err(AvexError::NotFound(_))));
    a.restore_photo(id, 12).unwrap();
    assert_eq!(a.photos(&utc()).unwrap().len(), 2);
    a.delete_photo(id, 13).unwrap();
    assert_eq!(a.purge_photos(13).unwrap(), Vec::<String>::new(), "not before Undo's time is up");
    assert_eq!(a.purge_photos(100).unwrap(), ["p1.jpg"]);
    assert!(matches!(a.restore_photo(id, 101), Err(AvexError::NotFound(_))));
}

#[test]
fn every_setting_is_changed_read_back_and_refused_in_words() {
    let mut a = Avex::open_in_memory().unwrap();
    with_program(&mut a);
    let s = a.profile_settings(0).unwrap();
    assert_eq!((s.rest_alert, s.effort_prompt.as_str(), s.warmup_on, s.cardio_goal, s.age), (true, "last", true, (150, false), None));
    let ok = [
        SettingEdit::Name("Antho".into()),
        SettingEdit::CardioGoal(Some(200)),
        SettingEdit::Age(Some(31)),
        SettingEdit::MaxHr(Some(190)),
        SettingEdit::Rest { compound: 150, isolation: 75 },
        SettingEdit::RestAlert(false),
        SettingEdit::EffortPrompt("every".into()),
        SettingEdit::Warmup(false),
    ];
    for e in &ok {
        a.set_profile(e, 10).unwrap();
    }
    let s = a.profile_settings(20).unwrap();
    assert_eq!(s.name, "Antho");
    assert_eq!((s.cardio_goal, s.age, s.max_hr), ((200, true), Some(31), Some(190)));
    assert_eq!((s.rest_compound, s.rest_isolation, s.rest_alert), (150, 75, false));
    assert_eq!((s.effort_prompt.as_str(), s.warmup_on), ("every", false));
    a.set_profile(&SettingEdit::Warmup(true), 30).unwrap();
    a.set_profile(&SettingEdit::Age(None), 30).unwrap();
    let s = a.profile_settings(40).unwrap();
    assert_eq!((s.warmup_on, s.age), (true, None));
    let refused = [
        (SettingEdit::Name("  ".into()), "A name is 1 to 40 letters"),
        (SettingEdit::CardioGoal(Some(5)), "A cardio goal is 10 to 1,500 minutes a week"),
        (SettingEdit::Age(Some(7)), "An age is 13 to 100"),
        (SettingEdit::MaxHr(Some(300)), "A max heart rate is 120 to 230 bpm"),
        (SettingEdit::Rest { compound: 100, isolation: 90 }, "A rest is 0:30 to 10:00, in steps of 15 seconds"),
        (SettingEdit::EffortPrompt("sometimes".into()), "Effort is asked after the last set, every set, or never"),
    ];
    for (e, words) in refused {
        match a.set_profile(&e, 50) {
            Err(AvexError::Invalid(m)) => assert_eq!(m, words),
            other => panic!("{e:?}: {other:?}"),
        }
    }
    assert_eq!(a.profile_settings(60).unwrap().max_hr, Some(190), "a refusal changes nothing");
}

#[test]
fn days_move_with_the_program_kept_or_the_program_is_rebuilt() {
    let mut a = store(2);
    let before = a.program().unwrap().unwrap();
    a.move_days([false, false, true, false, false, false, false], 1).unwrap();
    assert_eq!(a.schedule().unwrap().unwrap()[2], "push");
    assert_eq!(a.program().unwrap().unwrap().id, before.id, "kept");
    match a.move_days([true, true, false, false, false, false, false], 2) {
        Err(AvexError::Invalid(m)) => assert_eq!(m, "The program has 1 days; pick 1 weekdays, or rebuild it"),
        e => panic!("{e:?}"),
    }
    let id = a.rebuild_program([true, false, true, false, true, false, false], "get_stronger", "advanced", Some(45), 7, 3).unwrap();
    let p = a.program().unwrap().unwrap();
    assert_eq!((p.id, p.days.len(), p.params.goal.as_str(), p.params.experience.as_str(), p.params.session_minutes), (id, 3, "get_stronger", "advanced", Some(45)));
    // A plan built here holds no day longer than six lifts, and the cap is stored with it (the
    // deload week and a week's variant regenerate from the stored inputs).
    assert_eq!(p.params.max_lifts, Some(MAX_LIFTS_PER_DAY));
    assert!(p.days.iter().all(|d| d.slots.len() <= 6), "{:?}", p.days.iter().map(|d| d.slots.len()).collect::<Vec<_>>());
    let s = a.schedule().unwrap().unwrap();
    assert_eq!(s.iter().filter(|k| !k.is_empty()).count(), 3);
    assert!(s[0] == p.days[0].day_key && s[1].is_empty());
    assert_eq!(a.profile_rows(&utc()).unwrap().workouts.len(), 2, "the history stays");
    assert!(matches!(a.rebuild_program([false; 7], "build_muscle", "beginner", None, 1, 4), Err(AvexError::Invalid(_))));
    assert!(matches!(a.rebuild_program([true; 7], "be_huge", "beginner", None, 1, 4), Err(AvexError::Invalid(_))));
}
