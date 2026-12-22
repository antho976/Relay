// Ported from the Kotlin tests: domain/coach/TodayDirectiveTest.kt (20 of 22 ported) and
// domain/coach/TodayDirectiveWeekTest.kt (13 of 13 ported).
// Kotlin's names in snake case.
//
// Skipped, freestyle (removed from the Rust port, RS_SPEC 9): `freestyleStillAnswers`,
// `freestyleRestsWhenTheBodySaysSo`. `everyModeProducesAnAnswerWithAReason` is ported without its
// `compute(freestyle = true, nextUp = null)` case.
//
// TodayDirectiveWeekTest.kt: all 13, at the end (stage 5).

use super::super::*;
use crate::library::{ExerciseUnit, MuscleGroup};
use crate::progression::{AdaptThresholds, Confidence, Layoff, ReadinessScale};
use crate::week::directive::{self, Directive, DirectiveInputs, Kind, LESSON_HOW_THE_COACH_WORKS};
use crate::week::life::LifeState;
use crate::week::readiness::LESSON_READINESS;
use jiff::tz::TimeZone;

const DAY: i64 = 24 * 60 * 60 * 1000;
const NOW: i64 = 100 * DAY;

fn session(days_ago: i64) -> SessionSnap {
    SessionSnap { started_at: NOW - days_ago * DAY, finished_at: Some(NOW - days_ago * DAY + 3_600_000), total_volume_lb: Some(1000.0), session_type: "normal".into(), ..Default::default() }
}

fn slot(id: &str, muscle: MuscleGroup) -> SlotSnap {
    SlotSnap { exercise_id: id.into(), name: id.into(), muscle, unit: ExerciseUnit::Dumbbell, target_sets: 3, reps_text: "8-10".into(), swap_candidate_ids: vec![] }
}

fn snapshot(sessions: Vec<SessionSnap>) -> Snapshot {
    let mut s = Snapshot::new(NOW, TimeZone::UTC);
    s.program = vec![DaySnap { day_key: "push".into(), name: "Push day".into(), slots: vec![slot("bench", MuscleGroup::Chest)] }];
    s.sessions = sessions;
    s
}
fn default_snapshot() -> Snapshot { snapshot(vec![session(2), session(4), session(6)]) }

fn readiness(percent: i32) -> ReadinessScale { ReadinessScale { percent, reason: "slept badly".into(), confidence: Confidence::Medium } }

/// Kotlin's `compute(...)` named arguments with their defaults. `trained_today` is DERIVED from the
/// snapshot, never passed in.
///
/// It used to be a parameter defaulting to `false`, which let a case hand `compute` a session
/// started today while also swearing nothing had been trained today. `DirectiveRepository` reads
/// both from the same finished, tracked sessions, so that pairing cannot occur in production —
/// and two rules stayed green for months while being unreachable there. A test that can only
/// pass on an input the app cannot produce is not covering the branch; it is hiding that the
/// branch is dead. Want a session logged today? Add `session(0)`.
struct C { s: Snapshot, readiness: Option<ReadinessScale>, life: LifeState, next_up: Option<&'static str>, weekday_mode: bool,
    sessions_this_week: usize, weekly_target: Option<usize>, upcoming_day_key: Option<&'static str>, upcoming_in_days: i64 }

fn c() -> C {
    C { s: default_snapshot(), readiness: None, life: LifeState::default(), next_up: Some("push"), weekday_mode: true,
        sessions_this_week: 1, weekly_target: None, upcoming_day_key: None, upcoming_in_days: 0 }
}

fn compute(c: &C) -> Directive {
    let name = |k: &str| if k == "push" { "Push day".to_string() } else { k.to_string() };
    let i = DirectiveInputs {
        readiness: c.readiness.as_ref(), life: &c.life, next_up_day_key: c.next_up, day_name: &name, trained_today: directive::trained_today(&c.s),
        weekday_mode: c.weekday_mode, sessions_this_week: c.sessions_this_week, weekly_target: c.weekly_target,
        upcoming_day_key: c.upcoming_day_key, upcoming_in_days: c.upcoming_in_days,
    };
    directive::compute(&c.s, &i, &AdaptThresholds::default())
}

fn sick() -> LifeState { LifeState { sick: true, ..Default::default() } }

/// A snapshot whose most recent session was logged today.
fn trained_today_snapshot() -> Snapshot { snapshot(vec![session(0), session(3), session(5)]) }

/// A snapshot whose most recent session was logged yesterday — the recency rules' actual case.
fn trained_yesterday_snapshot() -> Snapshot { snapshot(vec![session(1), session(3), session(5)]) }

// ── The promise: never blank ──

#[test]
fn every_mode_produces_an_answer_with_a_reason() {
    // Kotlin's seventh case, `freestyle = true`, is not here: freestyle is gone from the port.
    let cases = [
        compute(&c()),
        compute(&C { s: snapshot(vec![]), ..c() }),
        compute(&C { s: trained_today_snapshot(), ..c() }),
        compute(&C { life: sick(), ..c() }),
        compute(&C { next_up: None, ..c() }),
        compute(&C { readiness: Some(readiness(-5)), ..c() }),
    ];
    for d in cases {
        assert!(!d.headline.trim().is_empty(), "headline must never be blank");
        assert!(!d.reason.trim().is_empty(), "reason must never be blank");
    }
}

// ── Life outranks the schedule ──

#[test]
fn illness_overrides_a_scheduled_day() {
    let d = compute(&C { life: sick(), ..c() });
    assert_eq!(Kind::Rest, d.kind);
    assert!(d.day_key.is_none());
    assert!(d.reason.contains("unwell"));
}

#[test]
fn coming_back_from_a_layoff_trains_but_says_why() {
    let life = LifeState { layoff: Some(Layoff { days: 21, away: true, returning: false, returned_at_ms: None, gap_start_ms: NOW - 22 * DAY }), ..Default::default() };
    let d = compute(&C { life, ..c() });
    assert_eq!(Kind::Train, d.kind);
    // Three weeks reads as weeks, and the copy states the ease the targets actually carry.
    assert!(d.reason.contains("3 weeks"), "{}", d.reason);
    assert!(d.reason.contains("10% under"), "{}", d.reason);
}

// ── Cold start ──

#[test]
fn a_fresh_install_is_told_what_to_do_not_left_silent() {
    let d = compute(&C { s: snapshot(vec![]), ..c() });
    assert_eq!(Kind::Train, d.kind);
    assert_eq!("Push day", d.headline);
    assert_eq!(Some(LESSON_HOW_THE_COACH_WORKS), d.lesson_id.as_deref());
}

#[test]
fn a_fresh_install_with_no_program_learns_instead() {
    let d = compute(&C { s: snapshot(vec![]), next_up: None, ..c() });
    assert_eq!(Kind::Learn, d.kind);
    assert!(!d.reason.trim().is_empty());
}

// ── Ordinary days ──

#[test]
fn a_scheduled_day_trains() {
    let d = compute(&c());
    assert_eq!(Kind::Train, d.kind);
    assert_eq!(Some("push"), d.day_key.as_deref());
    assert!(d.reason.contains("schedule"));
}

#[test]
fn sequence_mode_never_claims_a_weekday() {
    let d = compute(&C { weekday_mode: false, ..c() });
    assert!(d.reason.contains("rotation"));
    assert!(!d.reason.contains("schedule"));
}

#[test]
fn trained_today_closes_the_day() {
    let d = compute(&C { s: trained_today_snapshot(), ..c() });
    assert_eq!(Kind::Rest, d.kind);
    assert!(d.reason.contains("trained"));
}

/// YESTERDAY, not today. Today is already answered by "Done for today" two rules earlier, so a
/// case built on `session(0)` proves nothing about this branch — which is how it went unnoticed
/// that the branch read `< 1` and could therefore never run.
#[test]
fn low_readiness_the_day_after_training_suggests_moving_instead() {
    let d = compute(&C { s: trained_yesterday_snapshot(), readiness: Some(readiness(-4)), ..c() });
    assert_eq!(Kind::Cardio, d.kind);
    assert!(d.secondary.as_deref().unwrap().contains("walk"));
    assert_eq!(Some(LESSON_READINESS), d.lesson_id.as_deref());
}

/// Low readiness two days out is spacing the athlete has already taken; it trains.
#[test]
fn low_readiness_after_two_days_off_still_trains() {
    let d = compute(&C { s: snapshot(vec![session(2), session(4), session(6)]), readiness: Some(readiness(-4)), ..c() });
    assert_eq!(Kind::Train, d.kind);
}

#[test]
fn hitting_your_own_weekly_target_earns_a_rest_day() {
    let d = compute(&C { s: snapshot(vec![session(1), session(2), session(4)]), sessions_this_week: 4, weekly_target: Some(4), ..c() });
    assert_eq!(Kind::Rest, d.kind);
    assert!(d.reason.contains("4 sessions"));
}

/// The budget rule is about not training on back-to-back days, not a hard weekly stop.
#[test]
fn hitting_the_weekly_target_does_not_block_training_after_a_rest_day() {
    let d = compute(&C { s: snapshot(vec![session(2), session(3), session(5)]), sessions_this_week: 4, weekly_target: Some(4), ..c() });
    assert_eq!(Kind::Train, d.kind);
}

/// The guard against the class of bug finding 15 was: a rule that can never fire.
///
/// `trainedToday` and `daysSinceLast` are read from the same sessions, so `daysSinceLast == 0`
/// implies `trainedToday`, and any rule gated on `daysSinceLast < 1` below that early return is
/// unreachable. Assert the equivalence rather than the rules, so it holds for rules added later.
#[test]
fn trained_today_and_zero_days_since_last_are_the_same_state() {
    for days_ago in [0, 1, 2, 5] {
        let s = snapshot(vec![session(days_ago), session(days_ago + 2), session(days_ago + 4)]);
        assert_eq!(days_ago == 0, directive::trained_today(&s), "a session {days_ago} day(s) ago: trainedToday must agree with daysSinceLast == 0");
    }
}

#[test]
fn sore_muscles_on_deck_are_named() {
    let life = LifeState { sore_muscles: [MuscleGroup::Chest].into(), ..Default::default() };
    let d = compute(&C { life, ..c() });
    assert_eq!(Kind::Train, d.kind);
    assert!(d.reason.contains("chest"));
    assert_eq!([MuscleGroup::Chest].into_iter().collect::<std::collections::BTreeSet<_>>(), d.sore_muscles);
}

#[test]
fn soreness_elsewhere_is_not_mentioned() {
    let life = LifeState { sore_muscles: [MuscleGroup::Calves].into(), ..Default::default() };
    assert!(!compute(&C { life, ..c() }).reason.contains("calves"));
}

// ── Determinism ──

#[test]
fn deterministic() { assert_eq!(compute(&c()), compute(&c())); }

// ── A scheduled rest day is a rest day, even when a workout is next up ──

#[test]
fn weekday_rest_slot_rests_and_names_tomorrows_session() {
    let d = compute(&C { next_up: None, upcoming_day_key: Some("push"), upcoming_in_days: 1, ..c() });
    assert_eq!(Kind::Rest, d.kind);
    assert_eq!("Rest today", d.headline);
    assert_eq!("Today is a rest day in your schedule.", d.reason);
    assert_eq!(Some("Push day is next, tomorrow."), d.secondary.as_deref());
    assert!(d.day_key.is_none());
}

#[test]
fn weekday_rest_slot_names_the_weekday_when_further_out() {
    let d = compute(&C { next_up: None, upcoming_day_key: Some("push"), upcoming_in_days: 2, ..c() });
    assert_eq!(Kind::Rest, d.kind);
    // Kotlin reads the name off the calendar (`DayOfWeek.getDisplayName`); so does this.
    let expected = plus_days(date_of(NOW, &TimeZone::UTC), 2).strftime("%A").to_string();
    assert_eq!(Some(format!("Push day is next, on {expected}.")), d.secondary);
}

#[test]
fn nothing_scheduled_anywhere_keeps_the_plain_rest() {
    let d = compute(&C { next_up: None, ..c() });
    assert_eq!(Kind::Rest, d.kind);
    assert_eq!("Nothing scheduled today.", d.reason);
    assert!(d.secondary.is_none());
}

#[test]
fn an_upcoming_day_never_becomes_todays_session() {
    // The directive only ever opens `nextUpDayKey`; an upcoming key is copy, not a target.
    let d = compute(&C { next_up: None, upcoming_day_key: Some("push"), upcoming_in_days: 1, ..c() });
    assert!(d.day_key.is_none());
    assert_ne!(Kind::Train, d.kind);
}

// ── TodayDirectiveWeekTest: the week plan laid over the lifting answer (`with_week`) ──

mod week {
    use crate::cardio::plan::{self, Profile};
    use crate::week::directive::{with_week, DayByDay, Directive, Kind};
    use std::collections::BTreeSet;

    fn d(kind: Kind, headline: &str, reason: &str) -> Directive {
        Directive { kind, headline: headline.into(), reason: reason.into(), day_key: None, secondary: None, sore_muscles: BTreeSet::new(),
            lesson_id: None, rest_from_lifting: false, routine: false, lifting_done: false, cardio: None }
    }
    fn easy() -> plan::Prescription { plan::steady(&Profile::default(), 35, None) }
    fn hard() -> plan::Prescription { plan::intervals(&Profile::default(), true) }
    fn finisher() -> plan::Prescription { plan::finisher(&Profile::default(), 12) }
    fn day_off() -> Directive { Directive { rest_from_lifting: true, ..d(Kind::Rest, "Rest today", "Today is a rest day in your schedule.") } }
    fn train() -> Directive { Directive { day_key: Some("upper-a".into()), routine: true, ..d(Kind::Train, "Upper A", "It's what today's schedule calls for.") } }
    fn sick() -> Directive { d(Kind::Rest, "Rest today", "You flagged being unwell.") }
    fn done() -> Directive { Directive { lifting_done: true, ..d(Kind::Rest, "Done for today", "You've trained.") } }
    fn seq(lifted: bool, room: bool, cardio: Option<plan::Prescription>, next: Option<&str>) -> DayByDay {
        DayByDay { lifted_yesterday: lifted, week_has_room: room, cardio, next_day_name: next.map(str::to_string) }
    }

    #[test]
    fn a_day_off_the_bar_becomes_its_planned_cardio_session() {
        let x = with_week(day_off(), Some(&easy()), true, None);
        assert_eq!((x.kind, x.headline.as_str(), x.secondary.as_deref()), (Kind::Cardio, "35 min easy", Some("A pace you could hold a conversation at")));
        assert_eq!(x.cardio, Some(easy()));
        assert_eq!(x.day_key, None);
    }
    #[test]
    fn zones_turn_the_cue_into_a_bpm_band() {
        let z = plan::steady(&Profile { age_years: Some(30), resting_hr: Some(60), max_hr_override: None }, 30, None);
        let s = with_week(day_off(), Some(&z), true, None).secondary.unwrap();
        assert!(s.starts_with("Zone 2 · ") && s.ends_with(" bpm"), "{s}");
    }
    #[test]
    fn the_hard_session_reads_as_intervals_with_its_whole_recipe() {
        let x = with_week(day_off(), Some(&hard()), true, None);
        assert_eq!(x.headline, "Intervals");
        assert_eq!(x.secondary.as_deref(), Some("8 x 1 min hard, 1 min easy between · 8 min warm-up · 5 min cool-down"));
    }
    #[test]
    fn a_day_off_with_nothing_planned_stays_a_rest_day() { assert_eq!(with_week(day_off(), None, false, None), day_off()); }
    #[test]
    fn a_lifting_day_keeps_its_headline_and_picks_up_its_finisher() {
        let x = with_week(train(), Some(&finisher()), false, None);
        assert_eq!((x.kind, x.headline.as_str(), x.day_key.as_deref()), (Kind::Train, "Upper A", Some("upper-a")));
        assert_eq!(x.secondary.as_deref(), Some("Then 12 min easy cardio."));
        assert_eq!(x.cardio, Some(finisher()));
    }
    #[test]
    fn once_the_lifting_is_done_the_finisher_is_what_the_day_has_left() {
        let x = with_week(done(), Some(&finisher()), false, None);
        assert_eq!((x.kind, x.headline.as_str()), (Kind::Cardio, "12 min easy"));
    }
    #[test]
    fn a_rest_for_illness_is_never_overruled_by_the_plan() {
        assert_eq!(with_week(sick(), Some(&easy()), true, None), sick());
        assert_eq!(with_week(sick(), None, false, Some(&seq(true, true, Some(easy()), Some("Upper A")))), sick());
    }
    #[test]
    fn the_day_after_a_lift_is_cardio_while_the_week_owes_any() {
        let x = with_week(train(), None, false, Some(&seq(true, true, Some(easy()), Some("Upper A"))));
        assert_eq!((x.kind, x.headline.as_str()), (Kind::Cardio, "35 min easy"));
    }
    #[test]
    fn the_day_after_a_lift_is_rest_once_the_cardio_is_done() {
        let x = with_week(train(), None, false, Some(&seq(true, true, None, Some("Upper A"))));
        assert_eq!((x.kind, x.secondary.as_deref(), x.rest_from_lifting), (Kind::Rest, Some("Upper A is next."), true));
    }
    #[test]
    fn a_week_with_no_room_keeps_the_lifting_day() { assert_eq!(with_week(train(), None, false, Some(&seq(true, false, Some(easy()), Some("Upper A")))), train()); }
    #[test]
    fn two_days_since_the_last_lift_is_a_lifting_day() { assert_eq!(with_week(train(), None, false, Some(&seq(false, true, Some(easy()), Some("Upper A")))), train()); }
    #[test]
    fn a_comeback_or_a_first_session_is_not_traded_for_cardio() {
        let comeback = Directive { routine: false, ..train() };
        assert_eq!(with_week(comeback.clone(), None, false, Some(&seq(true, true, Some(easy()), Some("Upper A")))), comeback);
    }
    #[test]
    fn the_weekly_budget_being_met_is_a_day_off_like_any_other() {
        assert_eq!(with_week(day_off(), None, false, Some(&seq(true, true, Some(easy()), None))).kind, Kind::Cardio);
    }
}
