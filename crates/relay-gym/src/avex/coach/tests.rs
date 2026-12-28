// The weekly pass in the store, end to end, over a seeded history in memory.

use super::*;
use crate::avex::{LogSet, Load};
use crate::generator::{GenerationParams, Preferences};
use crate::program::{GeneratedDay, GeneratedExercise};

const DAY: i64 = DAY_MS;
pub(crate) const HOUR: i64 = 3_600_000;
/// 2026-01-05, a Monday, 00:00 UTC.
const BASE: i64 = 1_767_571_200_000;
const BENCH: &str = "db-bench-press";
const STACK: &str = "mwm-seated-bench-press";
const ROW: &str = "db-row";
pub(crate) const RAISE: &str = "db-lateral-raise";
const PULL: &str = "mwm-wide-lat-pulldown";

pub(crate) fn utc() -> TimeZone { TimeZone::UTC }
pub(crate) fn monday(w: i64) -> i64 { BASE + w * 7 * DAY }

/// One day "full", trained three times a week: bench 3 × 8-12 (dumbbell), the stack's bench 3 × 10-12,
/// row 3 × 8-12, lateral raise 3 × 12-15, pulldown 3 × 10-12 (stack). Stack of 10 plates.
pub(crate) fn owner() -> Avex {
    let mut a = Avex::open_in_memory().unwrap();
    let ex = |id: &str, sets, reps: &str| GeneratedExercise { lib_id: id.into(), sets, reps: reps.into() };
    let day = GeneratedDay {
        key: "full".into(), name: "Full Body".into(), word: "FULL".into(), accent_hex: "#fff".into(), archetype: "full".into(),
        exercises: vec![ex(BENCH, 3, "8-12"), ex(STACK, 3, "10-12"), ex(ROW, 3, "8-12"), ex(RAISE, 3, "12-15"), ex(PULL, 3, "10-12")],
    };
    let mut p = GenerationParams::new(3);
    p.experience = "intermediate".into();
    a.save_program(&p, &Preferences::default(), 7, &[day], 0).unwrap();
    a.set_stack_plates(Some(10), 0).unwrap();
    a
}

/// How the simulated owner trains: the coach's targets, except the bench, which stays at 10, 10, 9
/// reps at RPE 9 (a stall), the lateral raise at 15 reps at RPE 9 (a stall), and the two stack
/// lifts, which are gaining: two reps more than asked, with two in hand. `skip` names lifts
/// skipped in this workout.
pub(crate) fn workout(a: &mut Avex, at: i64, skip: &[&str]) {
    let s = a.start_workout("full", at).unwrap();
    let view = a.day_with_targets("full").unwrap().unwrap();
    let mut t = at + 60_000;
    for c in &view.slots {
        if skip.contains(&c.exercise_id.as_str()) {
            a.skip_exercise(s, &c.exercise_id, c.slot_key.as_deref(), true, t).unwrap();
            continue;
        }
        for (i, target) in c.targets.iter().enumerate() {
            let load = target.load.unwrap();
            let (reps, rpe) = match c.planned_exercise_id.as_str() {
                BENCH => ([10, 10, 9][i.min(2)], 9.0),
                RAISE => (15, 9.0),
                STACK | PULL => (target.reps.unwrap_or(10) + 2, 8.0),
                _ => (target.reps.unwrap_or(10), 8.0),
            };
            t += 1_000;
            a.log_set(&LogSet { session: s, exercise_id: c.exercise_id.clone(), slot_key: c.slot_key.clone(), uid: None, load, reps, rpe: Some(rpe),
                to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: t }).unwrap();
        }
    }
    a.finish_workout(s, at + HOUR).unwrap();
}

pub(crate) fn week_of_training(a: &mut Avex, w: i64, skip: &[&str]) {
    for d in [0, 2, 4] { workout(a, monday(w) + d * DAY + 18 * HOUR, skip); }
}

/// The program's slots as rows, content columns only (`updated_at` and `seq` move with any write).
#[allow(clippy::type_complexity)]
fn slots(a: &Avex) -> Vec<(String, String, Option<String>, i64, String, String, String, bool)> {
    a.conn.prepare("SELECT ps.uid, ps.exercise_id, ps.original_exercise_id, ps.sets, ps.reps, ps.cue, ps.source, ps.locked FROM program_slot ps
                    JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id WHERE p.active = 1 ORDER BY ps.position").unwrap()
        .query_map([], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?, r.get(5)?, r.get(6)?, r.get(7)?))).unwrap()
        .collect::<rusqlite::Result<_>>().unwrap()
}

fn line(c: &CoachChange) -> String { format!("{} [{}] {}: {}", c.kind, c.status, c.summary, c.reason) }

/// Six Mondays of a seeded history (two weeks of training first), with what the pass decided and
/// why. Run with `--nocapture` to read it.
#[test]
fn six_weeks_of_passes_on_the_owners_gear() {
    let mut a = owner();
    let tz = utc();
    for w in 0..2 { week_of_training(&mut a, w, &[]); }
    let mut log = Vec::new();
    let mut saw = BTreeSet::new();
    for w in 2..8 {
        let now = monday(w) + 8 * HOUR;
        let out = a.run_weekly_pass(now, &tz).unwrap();
        block_of_five(&a);
        assert!(!out.already_ran);
        let r = &out.report;
        let b = a.block().unwrap().unwrap();
        log.push(format!("── {} (Monday {}), block: {}", r.week_id, wk::date_of(now, &tz), block::describe(&b)));
        if let Some(h) = &r.hold_reason { log.push(format!("   hold: {h}")); }
        for v in &out.verdicts { log.push(format!("   verdict on change {}: {} {}", v.change_id, v.outcome, v.reason.clone().unwrap_or_default())); }
        for c in &r.changes { log.push(format!("   {}", line(c))); saw.insert(c.kind.clone()); }
        let day = a.day_with_targets_at("full", Some(now)).unwrap().unwrap();
        for c in &day.slots {
            log.push(format!("   {:<24} {} × {:<6} {:?} {} {}", c.name, c.sets, c.reps, c.targets[0].load, c.targets[0].reps.unwrap_or(0),
                c.target_cue.clone().unwrap_or_default()));
        }
        // The second run in the week writes nothing.
        let cursor = a.cursor().unwrap();
        assert!(a.run_weekly_pass(now + 3 * HOUR, &tz).unwrap().already_ran);
        assert_eq!(a.cursor().unwrap(), cursor, "a second pass in the week is a no-op");
        // The week's training; the lateral raise is skipped twice the week after its first change.
        let raise_changed = r.changes.iter().any(|c| c.target_key == RAISE && c.status == "applied");
        if raise_changed { workout(&mut a, monday(w) + 18 * HOUR, &[RAISE]); workout(&mut a, monday(w) + 2 * DAY + 18 * HOUR, &[RAISE]); workout(&mut a, monday(w) + 4 * DAY + 18 * HOUR, &[]); }
        else { week_of_training(&mut a, w, &[]); }
    }
    println!("{}", log.join("\n"));
    assert!(saw.contains("band_up"), "a stalled dumbbell lift widened its range: {saw:?}");
    assert!(saw.contains("deload"), "the block's deload week was served: {saw:?}");
    assert!(saw.contains("revert"), "a failed change was put back: {saw:?}");
    assert!(log.iter().all(|l| !l.contains("Peak week")), "the Peak week of the block took no set");
    // The stack lift moved up, one whole plate at a time.
    let pts = a.lift_sets(STACK).unwrap();
    let plates: BTreeSet<i64> = pts.iter().filter_map(|(_, s)| s.weight_lb).map(|w| (w / 15.0).round() as i64).collect();
    assert!(plates.len() >= 3, "{plates:?}");
    assert!(pts.iter().all(|(_, s)| s.weight_lb.is_some_and(|w| (w / 15.0).fract() == 0.0 && w <= 150.0)));
}

/// What a stalled lift may be rotated to: its own muscle, nothing above the owner's level, and
/// never a lift the plan already holds (two stalled lifts are offered the same first candidate).
#[test]
fn a_swap_stays_on_the_muscle_and_is_not_made_twice() {
    let mut a = owner();
    let tz = utc();
    let advanced = |c: &CoachRead| c.snap.program.iter().flat_map(|d| &d.slots).flat_map(|s| &s.swap_candidate_ids)
        .filter(|id| library::by_id(id).unwrap().difficulty == library::Difficulty::Advanced).count();
    let c = a.coach_read(monday(1), &tz).unwrap();
    for s in c.snap.program.iter().flat_map(|d| &d.slots) {
        assert!(!s.swap_candidate_ids.is_empty(), "{} has somewhere to go", s.name);
        for id in &s.swap_candidate_ids {
            assert_eq!(library::by_id(id).unwrap().muscle, s.muscle, "{} → {id}", s.name);
        }
    }
    // The two pulldowns of a day share their first candidate; the second swap to it is dropped.
    // A goblet squat can go to the Bulgarian split squat (advanced), unless the owner is a beginner.
    let (first, second) = (PULL, "mwm-close-grip-pulldown");
    let mut params = a.program().unwrap().unwrap().params.clone();
    let ex = |id: &str| GeneratedExercise { lib_id: id.into(), sets: 3, reps: "8-12".into() };
    let day = GeneratedDay { key: "full".into(), name: "Full Body".into(), word: "FULL".into(), accent_hex: "#fff".into(), archetype: "full".into(),
        exercises: vec![ex(first), ex(second), ex("goblet-squat")] };
    a.save_program(&params, &Preferences::default(), 7, std::slice::from_ref(&day), 0).unwrap();
    assert!(advanced(&a.coach_read(monday(1), &tz).unwrap()) > 0, "an intermediate may be handed an advanced lift");
    params.experience = "beginner".into();
    a.save_program(&params, &Preferences::default(), 7, &[day], 0).unwrap();
    let c = a.coach_read(monday(1), &tz).unwrap();
    assert_eq!(advanced(&c), 0, "a beginner is not");
    let slots = &c.snap.program[0].slots;
    let to = slots[0].swap_candidate_ids[0].clone();
    assert_eq!(slots[1].swap_candidate_ids[0], to);
    let swap = |from: &str| Decision { kind: "swap".into(), target_key: from.into(), target_name: from.into(), summary: "s".into(), reason: "r".into(),
        day_key: "full".into(), payload: Some(to.clone()) };
    let tx = a.conn.unchecked_transaction().unwrap();
    assert!(a.apply_decision(&tx, "2026-W02", &swap(first), &c, None, monday(1), &tz).unwrap().is_some());
    assert!(a.apply_decision(&tx, "2026-W02", &swap(second), &c, None, monday(1), &tz).unwrap().is_none(), "already in the plan");
    tx.commit().unwrap();
    let ids: Vec<String> = a.program().unwrap().unwrap().days[0].slots.iter().map(|s| s.exercise_id.clone()).collect();
    assert_eq!(ids, [to.as_str(), second, "goblet-squat"]);
}

#[test]
fn undo_restores_the_slots_byte_for_byte_and_refuses_out_of_order() {
    let mut a = owner();
    let tz = utc();
    for w in 0..3 { week_of_training(&mut a, w, &[]); }
    let before = slots(&a);
    let out = a.run_weekly_pass(monday(3) + 8 * HOUR, &tz).unwrap();
    let slot_changes: Vec<&CoachChange> = out.report.changes.iter().filter(|c| SLOT_KINDS.contains(&c.kind.as_str())).collect();
    assert!(!slot_changes.is_empty(), "{:?}", out.report);
    assert_ne!(slots(&a), before);
    // A change on the same slot made later holds it: undoing the earlier one is refused until it goes.
    let first = slot_changes[0].clone();
    let later = Decision { kind: "tempo".into(), target_key: first.target_key.clone(), target_name: first.target_name.clone(), summary: "s".into(),
        reason: "r".into(), day_key: "full".into(), payload: Some("2 second pause".into()) };
    let c = a.coach_read(monday(3) + 9 * HOUR, &tz).unwrap();
    let tx = a.conn.unchecked_transaction().unwrap();
    let newer = a.apply_decision(&tx, "2026-W04", &later, &c, None, monday(3) + 9 * HOUR, &tz).unwrap().unwrap();
    tx.commit().unwrap();
    assert!(!a.undo_coach_change(first.id, monday(3) + 10 * HOUR).unwrap(), "LIFO: the newer change owns the slot");
    assert!(a.undo_coach_change(newer, monday(3) + 11 * HOUR).unwrap());
    for c in slot_changes.iter().rev() { assert!(a.undo_coach_change(c.id, monday(3) + 12 * HOUR).unwrap()); }
    assert_eq!(slots(&a), before, "every slot as it was");
    let undone = a.coach_change(first.id).unwrap().unwrap();
    assert_eq!((undone.status.as_str(), undone.outcome.as_str()), ("reverted", "failed"));
    assert!(!a.undo_coach_change(first.id, monday(3) + 13 * HOUR).unwrap(), "once");
}

#[test]
fn a_change_skipped_twice_is_put_back_and_one_that_lands_is_judged_at_day_14() {
    let mut a = owner();
    let tz = utc();
    for w in 0..3 { week_of_training(&mut a, w, &[]); }
    let out = a.run_weekly_pass(monday(3) + 8 * HOUR, &tz).unwrap();
    let raise = out.report.changes.iter().find(|c| c.target_key == RAISE).cloned();
    let other = out.report.changes.iter().find(|c| c.target_key != RAISE && SLOT_KINDS.contains(&c.kind.as_str())).cloned();
    let raise = raise.expect("the stalled raise was changed");
    let before = slots(&a);
    workout(&mut a, monday(3) + 18 * HOUR, &[RAISE]);
    workout(&mut a, monday(3) + 2 * DAY + 18 * HOUR, &[RAISE]);
    // Mid-week: the watch puts it back at once.
    let v = a.watch_outcomes(monday(3) + 3 * DAY, &tz).unwrap();
    assert!(v.iter().any(|v| v.change_id == raise.id && v.outcome == watch::FAILED), "{v:?}");
    assert_eq!(a.coach_change(raise.id).unwrap().unwrap().status, "reverted");
    let reps_now = slots(&a).into_iter().find(|s| s.1 == RAISE).unwrap().4;
    assert_eq!(reps_now, "12-15", "the raise's range is back");
    assert_ne!(slots(&a), before);
    let week = a.coach_week(monday(3) + 3 * DAY, &tz).unwrap().unwrap();
    // The put-back names the change by its uid (migration 8), so the reference reads the same on every copy.
    let raise_uid: String = a.conn.query_row("SELECT uid FROM coach_change WHERE id = ?1", [raise.id], |r| r.get(0)).unwrap();
    assert!(raise_uid.starts_with("chg:"), "a derived uid: {raise_uid}");
    assert!(week.changes.iter().any(|c| c.kind == "revert" && c.payload.as_deref() == Some(raise_uid.as_str()) && c.status == "applied"));
    // The other change, trained through, is settled the day its 14 days are up, not before.
    if let Some(o) = other {
        workout(&mut a, monday(3) + 4 * DAY + 18 * HOUR, &[]);
        week_of_training(&mut a, 4, &[]);
        let day13 = o.applied_at.unwrap() + 13 * DAY;
        assert!(a.watch_outcomes(day13, &tz).unwrap().iter().all(|v| v.change_id != o.id || v.outcome == watch::FAILED));
        let v = a.watch_outcomes(o.applied_at.unwrap() + 14 * DAY, &tz).unwrap();
        assert!(v.iter().any(|v| v.change_id == o.id), "{v:?}");
    }
}

/// The running block made Kotlin's five weeks, so these stories stay short.
pub(in crate::avex) fn block_of_five(a: &Avex) { a.conn.execute("UPDATE training_block SET planned_weeks = 5 WHERE planned_weeks <> 5", []).unwrap(); }

#[test]
fn the_blocks_deload_week_regenerates_at_the_stored_seed_and_restores() {
    let mut a = owner();
    let tz = utc();
    let original = slots(&a);
    let program0 = a.program().unwrap().unwrap().id;
    // Five Mondays: weeks 1 to 4 of the block, then its deload week.
    for w in 0..4 {
        a.run_weekly_pass(monday(w) + 8 * HOUR, &tz).unwrap();
        block_of_five(&a);
        week_of_training(&mut a, w, &[]);
    }
    let pre_deload = slots(&a);
    let out = a.run_weekly_pass(monday(4) + 8 * HOUR, &tz).unwrap();
    assert_eq!(a.block().unwrap().unwrap().phase, BlockPhase::Deload);
    let d = out.report.changes.iter().find(|c| c.kind == "deload").expect("the deload is this week's change");
    assert_eq!(d.status, "applied");
    let p = a.program().unwrap().unwrap();
    assert_ne!(p.id, program0);
    assert!(p.params.deload);
    // A hand-made day the generator does not make: 55% of each slot's sets, rounded, at least one.
    assert_eq!(p.days[0].slots.iter().map(|s| s.sets).collect::<Vec<_>>(), pre_deload.iter().map(|o| ((o.3 as f64 * 0.55).round() as u32).max(1)).collect::<Vec<_>>());
    assert_eq!(p.days[0].day_key, "full", "the days keep their keys");
    assert_eq!(a.day_phase(monday(4) + 9 * HOUR, &tz).unwrap(), Some(BlockPhase::Deload));
    // Easing is reps: same pair, a rep or two short.
    let v = a.day_with_targets_at("full", Some(monday(4) + 9 * HOUR)).unwrap().unwrap();
    assert!(v.slots.iter().all(|s| s.target_reason.contains("deload phase")), "{:?}", v.slots.iter().map(|s| &s.target_reason).collect::<Vec<_>>());
    let today = a.today(monday(4) + 9 * HOUR, &tz).unwrap();
    assert!(today.deload_note.is_some() || today.directive.kind != directive::Kind::Train);
    week_of_training(&mut a, 4, &[]);
    // Next Monday the deload week is over: the program comes back as it was.
    a.run_weekly_pass(monday(5) + 8 * HOUR, &tz).unwrap();
    assert_eq!(a.program().unwrap().unwrap().id, program0);
    assert_eq!(slots(&a).iter().map(|s| (&s.0, &s.1, s.3)).collect::<Vec<_>>(), pre_deload.iter().map(|s| (&s.0, &s.1, s.3)).collect::<Vec<_>>());
    assert_eq!(original.len(), pre_deload.len());
    let b = a.block().unwrap().unwrap();
    assert_eq!((b.phase, b.week_index), (BlockPhase::Accumulate, 1), "the next block starts");
}

#[test]
fn checkin_one_per_date_and_rest_day_flags_feed_today() {
    let mut a = owner();
    let tz = utc();
    for w in 0..2 { week_of_training(&mut a, w, &[]); }
    let now = monday(2) + 7 * HOUR;
    let date = wk::date_of(now, &tz);
    a.log_checkin(date, &CheckinInput { sleep_quality: Some(1), soreness: Some(5), ..Default::default() }, now).unwrap();
    a.log_checkin(date, &CheckinInput { sleep_quality: Some(5), motivation: Some(5), sore_muscles: vec![MuscleGroup::Chest], ..Default::default() }, now + 1).unwrap();
    let (c, at) = a.checkin(date).unwrap().unwrap();
    assert_eq!((c.sleep_quality, c.soreness, at), (Some(5), None, now + 1), "the second replaces the first");
    assert_eq!(a.conn.query_row("SELECT COUNT(*) FROM checkin", [], |r| r.get::<_, i64>(0)).unwrap(), 1);
    assert!(a.log_checkin(date, &CheckinInput { stress: Some(9), ..Default::default() }, now).is_err());
    let (scale, life) = a.readiness(now + 2, &tz).unwrap();
    let scale = scale.unwrap();
    assert!(scale.reason.contains("slept well") && scale.reason.contains("ready to go"), "{scale:?}");
    assert!(life.sore_muscles.contains(&MuscleGroup::Chest));
    let t = a.today(now + 2, &tz).unwrap();
    assert!(t.directive.reason.contains("You flagged chest as sore"), "{:?}", t.directive);
    // Sick on a rest day: today is rest, and the fatigue table shows the flag.
    a.set_rest_day(date, "sick", now + 3).unwrap();
    let t = a.today(now + 4, &tz).unwrap();
    assert_eq!((t.directive.kind, t.directive.headline.as_str()), (directive::Kind::Rest, "Rest today"));
    let f = a.fatigue_reading(now + 4, &tz).unwrap();
    assert_eq!(f.checks.iter().find(|c| c.name == "Rest-day flags").unwrap().reading, "sick day logged");
    a.clear_rest_day(date, now + 5).unwrap();
    assert_ne!(a.today(now + 6, &tz).unwrap().directive.headline, "Rest today");
    assert!(a.set_rest_day(date, "lazy", now).is_err());
}

#[test]
fn a_locked_slot_is_never_touched() {
    let mut a = owner();
    let tz = utc();
    a.conn.execute("UPDATE program_slot SET locked = 1 WHERE exercise_id IN (?1, ?2)", [BENCH, RAISE]).unwrap();
    let program0 = a.program().unwrap().unwrap().id;
    let keep = |a: &Avex| a.conn.prepare("SELECT ps.uid, ps.exercise_id, ps.sets, ps.reps, ps.cue FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id
        WHERE pd.program_id = ?1 AND ps.locked = 1 ORDER BY ps.id").unwrap()
        .query_map([program0], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, i64>(2)?, r.get::<_, String>(3)?, r.get::<_, String>(4)?)))
        .unwrap().collect::<rusqlite::Result<Vec<_>>>().unwrap();
    let before = keep(&a);
    assert_eq!(before.len(), 2);
    for w in 0..8 {
        a.run_weekly_pass(monday(w) + 8 * HOUR, &tz).unwrap();
        block_of_five(&a);
        week_of_training(&mut a, w, &[]);
        assert_eq!(keep(&a), before, "week {w}");
    }
    let changes = a.changes().unwrap();
    assert!(changes.iter().all(|c| c.target_key != BENCH && c.target_key != RAISE || c.kind == "deload"), "{changes:?}");
}

#[test]
fn gear_advice_is_its_own_change_and_bought_or_not_now() {
    let mut a = owner();
    let tz = utc();
    // Three dumbbell lifts past 20 reps-it-could-do at 20 lb, twice.
    a.conn.execute("UPDATE program_slot SET exercise_id = 'db-overhead-press' WHERE exercise_id = ?1", [STACK]).unwrap();
    for (k, at) in [monday(0) + 18 * HOUR, monday(0) + 2 * DAY + 18 * HOUR].into_iter().enumerate() {
        let s = a.start_workout("full", at).unwrap();
        for ex in [BENCH, ROW, "db-overhead-press"] {
            for i in 0..3 {
                a.log_set(&LogSet { session: s, exercise_id: ex.into(), slot_key: None, uid: None, load: Load::Lb(20.0), reps: 24, rpe: Some(8.0), to_failure: false,
                    duration_seconds: None, assisted: false, warmup: false, completed_at: at + (k * 10 + i) as i64 * 1000 + 1 }).unwrap();
            }
        }
        a.finish_workout(s, at + HOUR).unwrap();
    }
    let (adv, quiet) = a.standing_gear_advice(monday(1), &tz).unwrap();
    let adv = adv.expect("three lifts outgrown at the heaviest pair");
    assert_eq!(quiet, None);
    let out = a.run_weekly_pass(monday(1) + 8 * HOUR, &tz).unwrap();
    let g = out.report.changes.iter().find(|c| c.kind == "gear_advice").unwrap().clone();
    assert_eq!((g.status.as_str(), g.payload.as_deref()), ("proposed", Some(crate::units::trim_decimal(adv.size_lb.unwrap()).as_str())));
    assert!(g.evidence["advice"]["lifts"].as_array().unwrap().iter().all(|l| l["at_lb"] == 20.0));
    a.gear_not_now(g.id, monday(1) + 9 * HOUR).unwrap();
    assert_eq!(a.standing_gear_advice(monday(1) + 10 * HOUR, &tz).unwrap().1, Some(monday(1) + 9 * HOUR + 8 * 7 * DAY));
    let next = a.run_weekly_pass(monday(2) + 8 * HOUR, &tz).unwrap();
    assert!(next.report.changes.iter().all(|c| c.kind != "gear_advice"), "quiet for eight weeks");
    let later = a.run_weekly_pass(monday(10) + 8 * HOUR, &tz).unwrap();
    let g2 = later.report.changes.iter().find(|c| c.kind == "gear_advice").expect("back after eight weeks").clone();
    a.gear_bought(g2.id, monday(10) + 9 * HOUR).unwrap();
    assert!(a.gear().unwrap().is_available(ExerciseUnit::Dumbbell, adv.size_lb.unwrap()));
    assert!(a.gear_bought(g2.id, monday(10) + 9 * HOUR).is_err(), "once");
}

/// The hard property, through the store: over generated programs and owners, week after week, no
/// change, target or advice names a dumbbell load the owner does not have or a stack load that is
/// not a whole plate count inside the stack, and a locked slot never changes.
#[test]
fn no_pass_names_a_load_the_owner_does_not_have() {
    let pool: Vec<&library::ExerciseDef> = library::POOL.iter().filter(|d| d.unit != ExerciseUnit::Bodyweight && !d.timed).collect();
    for seed in 0..60u64 {
        let mut r = seed.wrapping_mul(0x9e37_79b9_7f4a_7c15) | 1;
        let mut n = |k: usize| { r ^= r << 13; r ^= r >> 7; r ^= r << 17; (r % k as u64) as usize };
        let mut a = Avex::open_in_memory().unwrap();
        let picks: Vec<&library::ExerciseDef> = (0..5).map(|_| pool[n(pool.len())]).collect();
        let reps = ["8-12", "10-12", "12-15", "6-10"];
        let day = GeneratedDay { key: "x".into(), name: "X".into(), word: "X".into(), accent_hex: "#fff".into(), archetype: "full".into(),
            exercises: picks.iter().map(|d| GeneratedExercise { lib_id: d.id.into(), sets: 2 + n(3) as u32, reps: reps[n(4)].into() }).collect() };
        a.save_program(&GenerationParams::new(3), &Preferences::default(), seed as i64, &[day], 0).unwrap();
        let stack = 3 + n(8) as u32;
        a.set_stack_plates(Some(stack), 0).unwrap();
        if n(2) == 0 { a.add_dumbbells(15.0, 0).unwrap(); }
        a.conn.execute("UPDATE program_slot SET locked = 1 WHERE position = ?1", [n(5) as i64]).unwrap();
        let tz = utc();
        // The locked rows themselves (a deload week is a separate program, made from them).
        let locked = |a: &Avex| a.conn.prepare("SELECT uid, exercise_id, original_exercise_id, sets, reps, cue, source FROM program_slot WHERE locked = 1 AND program_slot.day_id IN
            (SELECT pd.id FROM program_day pd JOIN program p ON p.id = pd.program_id WHERE p.deload = 0) ORDER BY id").unwrap()
            .query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?, r.get::<_, Option<String>>(2)?, r.get::<_, i64>(3)?, r.get::<_, String>(4)?,
                r.get::<_, String>(5)?, r.get::<_, String>(6)?))).unwrap().collect::<rusqlite::Result<Vec<_>>>().unwrap();
        let lock0 = locked(&a);
        for w in 0..7 {
            let now = monday(w) + 8 * HOUR;
            let out = a.run_weekly_pass(now, &tz).unwrap();
            let gear = a.gear().unwrap();
            for c in &out.report.changes {
                if c.kind == "gear_advice" {
                    for l in c.evidence["advice"]["lifts"].as_array().unwrap() {
                        let at = l["at_lb"].as_f64().unwrap();
                        assert!(gear.is_available(ExerciseUnit::Dumbbell, at) || gear.is_available(ExerciseUnit::Plates, at), "{c:?}");
                    }
                }
                if matches!(c.kind.as_str(), "swap" | "harder_variant") {
                    assert!(library::by_id(c.payload.as_deref().unwrap()).is_some(), "{c:?}");
                }
            }
            assert_eq!(locked(&a), lock0, "seed {seed} week {w}");
            for d in a.program().unwrap().unwrap().days {
                let v = a.day_with_targets_at(&d.day_key, Some(now)).unwrap().unwrap();
                for c in &v.slots {
                    for t in &c.targets {
                        match (c.unit, t.load) {
                            (ExerciseUnit::Dumbbell, Some(Load::Lb(lb))) => assert!(gear.is_available(c.unit, lb), "{lb} {c:?}"),
                            (ExerciseUnit::Plates, Some(Load::Plates(p))) => assert!(p.fract() == 0.0 && p >= 1.0 && p <= stack as f64, "{p}"),
                            (ExerciseUnit::Bodyweight, _) | (_, None) => {}
                            (u, l) => panic!("{u:?} {l:?}"),
                        }
                    }
                }
            }
            // The owner trains as asked, with some skips and some hard sets.
            for dday in [0, 2, 4] {
                let at = monday(w) + dday * DAY + 18 * HOUR;
                let s = a.start_workout("x", at).unwrap();
                let v = a.day_with_targets("x").unwrap().unwrap();
                let mut t = at + 1;
                for c in &v.slots {
                    if n(8) == 0 { a.skip_exercise(s, &c.exercise_id, c.slot_key.as_deref(), true, t).unwrap(); continue; }
                    for tg in &c.targets {
                        t += 1;
                        a.log_set(&LogSet { session: s, exercise_id: c.exercise_id.clone(), slot_key: c.slot_key.clone(), uid: None,
                            load: tg.load.unwrap_or(Load::Bodyweight), reps: tg.reps.unwrap_or(10) + n(3) as i32 - 1, rpe: Some([7.0, 8.0, 9.0, 10.0][n(4)]),
                            to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: t }).unwrap();
                    }
                }
                a.finish_workout(s, at + HOUR).unwrap();
            }
        }
    }
}

#[test]
fn an_undone_change_can_be_put_back_until_its_slot_moves() {
    let mut a = owner();
    let tz = utc();
    for w in 0..3 { week_of_training(&mut a, w, &[]); }
    let out = a.run_weekly_pass(monday(3) + 8 * HOUR, &tz).unwrap();
    let after = slots(&a);
    let changes: Vec<CoachChange> = out.report.changes.iter().filter(|c| SLOT_KINDS.contains(&c.kind.as_str())).cloned().collect();
    assert!(!changes.is_empty());
    let first = changes.last().unwrap().clone();
    assert!(!a.can_redo_coach_change(first.id, monday(3) + 9 * HOUR, &tz).unwrap(), "nothing to put back while applied");
    assert!(a.undo_coach_change(first.id, monday(3) + 9 * HOUR).unwrap());
    assert_ne!(slots(&a), after);
    assert!(a.can_redo_coach_change(first.id, monday(3) + 9 * HOUR, &tz).unwrap());
    assert!(a.redo_coach_change(first.id, monday(3) + 10 * HOUR, &tz).unwrap());
    assert_eq!(slots(&a), after, "every slot as the change left it");
    let back = a.coach_change(first.id).unwrap().unwrap();
    assert_eq!((back.status.as_str(), back.outcome.as_str(), back.outcome_at), ("applied", "pending", None), "watched again as before");
    assert_eq!(back.days_left(monday(3) + 10 * HOUR), first.days_left(monday(3) + 10 * HOUR));
    assert!(!a.redo_coach_change(first.id, monday(3) + 11 * HOUR, &tz).unwrap(), "once");
    // Undone again, then the slot changed by hand: refused.
    assert!(a.undo_coach_change(first.id, monday(3) + 12 * HOUR).unwrap());
    a.conn.execute("UPDATE program_slot SET sets = sets + 1 WHERE exercise_id = ?1", [&first.target_key]).unwrap();
    assert!(!a.redo_coach_change(first.id, monday(3) + 13 * HOUR, &tz).unwrap());
}

#[test]
fn a_deload_undone_is_put_back_inside_its_week_only() {
    let mut a = owner();
    let tz = utc();
    for w in 0..4 {
        a.run_weekly_pass(monday(w) + 8 * HOUR, &tz).unwrap();
        block_of_five(&a);
        week_of_training(&mut a, w, &[]);
    }
    let out = a.run_weekly_pass(monday(4) + 8 * HOUR, &tz).unwrap();
    let d = out.report.changes.iter().find(|c| c.kind == "deload").unwrap().clone();
    let deload_program = a.program().unwrap().unwrap().id;
    assert!(a.undo_coach_change(d.id, monday(4) + 9 * HOUR).unwrap());
    assert_ne!(a.program().unwrap().unwrap().id, deload_program);
    assert!(a.redo_coach_change(d.id, monday(4) + 10 * HOUR, &tz).unwrap());
    assert_eq!(a.program().unwrap().unwrap().id, deload_program);
    assert!(a.deload_running(monday(4) + 10 * HOUR, &tz).unwrap().is_some());
    assert!(a.undo_coach_change(d.id, monday(4) + 11 * HOUR).unwrap());
    assert!(!a.can_redo_coach_change(d.id, monday(5) + 8 * HOUR, &tz).unwrap(), "the week is over");
}

#[test]
fn the_checkin_preview_follows_the_answers_and_saves_nothing() {
    let mut a = owner();
    let tz = utc();
    for w in 0..2 { week_of_training(&mut a, w, &[]); }
    let now = monday(2) + 7 * HOUR;
    let date = wk::date_of(now, &tz);
    let cursor = a.cursor().unwrap();
    let calm = a.checkin_preview(date, &CheckinInput::default(), now, &tz).unwrap();
    let rough = a.checkin_preview(date, &CheckinInput { sleep_quality: Some(1), soreness: Some(5), ..Default::default() }, now, &tz).unwrap();
    assert_eq!(rough.percent, calm.percent - 4, "{rough:?} {calm:?}");
    assert!(rough.line.starts_with("Today: targets ease"), "{}", rough.line);
    let sick = a.checkin_preview(date, &CheckinInput { sick: true, ..Default::default() }, now, &tz).unwrap();
    assert!(sick.line.starts_with("Today: nothing pushed"), "{}", sick.line);
    assert_eq!(a.cursor().unwrap(), cursor, "nothing written");
    // An earlier check-in of the same day is replaced in the preview, not added to.
    a.log_checkin(date, &CheckinInput { sleep_quality: Some(1), ..Default::default() }, now - HOUR).unwrap();
    assert_eq!(a.checkin_preview(date, &CheckinInput::default(), now, &tz).unwrap().percent, calm.percent);
    assert_eq!(checkin_line(0, false), "Today: targets as planned");
    assert_eq!(checkin_line(2, false), "Today: targets up 2%");
}

#[test]
fn not_now_on_the_standing_advice_quiets_it_and_puts_off_the_open_change() {
    let mut a = owner();
    let tz = utc();
    for w in 0..2 { week_of_training(&mut a, w, &[]); }
    a.conn.execute("INSERT INTO coach_change (uid, week_id, scope, scope_key, type, target_key, target_name, day_key, summary, reason, evidence, payload, status, outcome, updated_at)
        VALUES ('g', '2026-W03', 'week', '2026-W03', 'gear_advice', 'gear', 'Gear', '', 'Buy 25 lb dumbbells', 'r', '{}', '25', 'proposed', 'pending', 0)", []).unwrap();
    let now = monday(2) + 8 * HOUR;
    a.quiet_gear_advice(now).unwrap();
    let (_, quiet) = a.standing_gear_advice(now + 1, &tz).unwrap();
    assert_eq!(quiet, Some(now + 8 * 7 * DAY));
    let st: String = a.conn.query_row("SELECT status FROM coach_change WHERE uid = 'g'", [], |r| r.get(0)).unwrap();
    assert_eq!(st, "skipped");
}

// ── The Academy (stage 6) ────────────────────────────────────────────────────

#[test]
fn every_change_the_pass_writes_carries_its_lesson() {
    let mut a = owner();
    let tz = utc();
    for w in 0..2 { week_of_training(&mut a, w, &[]); }
    for w in 2..6 {
        a.run_weekly_pass(monday(w) + 8 * HOUR, &tz).unwrap();
        block_of_five(&a);
        week_of_training(&mut a, w, &[]);
    }
    let all = a.changes().unwrap();
    assert!(!all.is_empty());
    for c in &all {
        assert_eq!(c.lesson_id.as_deref(), crate::academy::lesson_for_change(&c.kind), "{}", line(c));
        assert!(c.lesson_id.as_deref().and_then(crate::academy::lesson).is_some(), "{}", line(c));
    }
}

#[test]
fn a_lesson_is_opened_and_finished_once_and_old_ids_count() {
    use crate::academy::{state_of, EventKind};
    let mut a = owner();
    assert!(a.lesson_events().unwrap().is_empty());
    assert!(a.record_lesson("training.effort", EventKind::Opened, 10).unwrap());
    assert!(!a.record_lesson("training.effort", EventKind::Opened, 20).unwrap(), "opened once");
    // Finishing writes only the finish: opened is there.
    assert!(a.record_lesson("training.effort", EventKind::Completed, 30).unwrap());
    assert!(!a.record_lesson("training.effort", EventKind::Completed, 40).unwrap());
    // A finish with no open writes both.
    assert!(a.record_lesson("gear.buy_heavier", EventKind::Completed, 50).unwrap());
    // A retired id records against the lesson that absorbed it; an unknown one records nothing.
    assert!(a.record_lesson("fundamentals.sets_reps_rpe", EventKind::Opened, 60).is_ok());
    assert!(!a.record_lesson("no.such", EventKind::Opened, 70).unwrap());
    let e = a.lesson_events().unwrap();
    assert_eq!(e.len(), 4, "{e:?}");
    assert!(e.iter().all(|x| x.lesson_id != "fundamentals.sets_reps_rpe"));
    assert!(state_of("training.effort", &e).finished);
    assert!(state_of("gear.buy_heavier", &e).opened && state_of("gear.buy_heavier", &e).finished);
    // An imported Kotlin row under a retired id: opened already, nothing more is written.
    a.conn.execute("INSERT INTO lesson_event (uid, lesson_id, kind, at_ms, updated_at) VALUES ('k1', 'coach.readiness_built_from', 'opened', 5, 5)", []).unwrap();
    assert!(!a.record_lesson("coach.readiness", EventKind::Opened, 80).unwrap());
    assert!(state_of("coach.readiness", &a.lesson_events().unwrap()).opened);
}

#[test]
fn the_academy_reads_the_last_dumbbell_workout_and_the_weeks_sets() {
    let mut a = owner();
    let tz = utc();
    let empty = a.academy_reads(monday(0), &tz).unwrap();
    assert!(empty.last_workout.is_none() && empty.last_dumbbell.is_none() && empty.week_sets.is_empty());
    week_of_training(&mut a, 0, &[]);
    let r = a.academy_reads(monday(0) + 6 * DAY, &tz).unwrap();
    let last = r.last_dumbbell.expect("a dumbbell workout");
    assert!(last.exercises.iter().any(|e| e.logged.exercise_id == BENCH));
    assert_eq!(r.last_workout.map(|w| w.session.id), Some(last.session.id));
    // Three workouts of 15 working sets: chest has the two benches (18 sets).
    let chest = r.week_sets.iter().find(|(m, _)| m == "Chest").map(|x| x.1);
    assert_eq!(chest, Some(18), "{:?}", r.week_sets);
    assert_eq!(r.week_sets.iter().map(|x| x.1).sum::<i64>(), 45);
    // Next Monday the week starts again.
    let next = a.academy_reads(monday(1) + HOUR, &tz).unwrap();
    assert!(next.week_sets.is_empty());
}

/// Stage 9: readiness and the fatigue table read Health Connect's rows through the store; without
/// them every answer is the one it was.
#[test]
fn stored_sleep_moves_readiness_and_the_fatigue_table_and_none_changes_nothing() {
    use crate::health::{parse, rows, Kind};
    let tz = utc();
    let mut a = owner();
    for w in 0..3 { week_of_training(&mut a, w, &[]); }
    let now = monday(3) + 9 * HOUR;
    let before = (a.readiness(now, &tz).unwrap().0, a.fatigue_reading(now, &tz).unwrap(), a.today(now, &tz).unwrap().directive);
    // An empty read changes nothing.
    let empty = format!("done\tsleep\t{}\t{now}\n", now - 20 * DAY);
    a.apply_health(&rows(&parse(&empty), &tz), now).unwrap();
    assert_eq!((a.readiness(now, &tz).unwrap().0, a.fatigue_reading(now, &tz).unwrap(), a.today(now, &tz).unwrap().directive), before);
    // Six short nights (5 h, ending 06:00), last night the shortest; 15,000 steps a day for a week.
    let mut text = format!("done\tsleep\t{}\t{now}\ndone\tsteps\t{}\t{now}\n", now - 20 * DAY, now - 20 * DAY);
    for i in 0..6 {
        let end = monday(3) + 6 * HOUR - i * DAY;
        text += &format!("sleep\t{}\t{end}\to\n", end - 5 * HOUR);
    }
    for i in 1..=7 { text += &format!("steps\t{}\t15000\n", monday(3) - i * DAY); }
    a.apply_health(&rows(&parse(&text), &tz), now).unwrap();
    let (scale, _) = a.readiness(now, &tz).unwrap();
    let scale = scale.unwrap();
    assert!(scale.reason.contains("short night (5h)"), "{scale:?}");
    assert!(scale.percent < before.0.as_ref().map_or(0, |s| s.percent), "{scale:?}");
    let f = a.fatigue_reading(now, &tz).unwrap();
    let check = |n: &str| f.checks.iter().find(|c| c.name == n).unwrap().clone();
    assert!(check("Sleep debt").fired && check("Sleep debt").reading == "5.0h avg", "{:?}", check("Sleep debt"));
    let steps = check("Daily movement");
    assert!(steps.fired, "{steps:?}");
    assert_eq!(check("Resting heart rate").reading, "no data");
    // A check-in's own sleep answer speaks instead of the watch (Kotlin's rule).
    let p = a.checkin_preview(wk::date_of(now, &tz), &CheckinInput { sleep_quality: Some(3), ..Default::default() }, now, &tz).unwrap();
    assert!(!p.reason.contains("short night"), "{p:?}");
    let p = a.checkin_preview(wk::date_of(now, &tz), &CheckinInput { soreness: Some(3), ..Default::default() }, now, &tz).unwrap();
    assert!(p.reason.contains("short night (5h)"), "{p:?}");
    let _ = Kind::Sleep;
}
