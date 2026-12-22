// Ported from the Kotlin test: domain/adapt/ReadinessAdvisorTest.kt (36 of 36 ported; one of them,
// `the_scale_carries_its_lesson`, is adapted: the Rust `ReadinessScale` has no `lesson_id`, so it pins
// the lesson constant the directive attaches instead).
// Kotlin's names in snake case. `ReadinessAdvisor.evaluate` is `assess(..).scale`; "now" is day 30,
// midnight UTC. Kotlin's `evaluate(sessions, cardio, now, zone, onVacation, moods, checkins, health,
// lifeEvents)` is `ev_with(sessions, now, &Ctx { .. })` (and `ev_vac` for a vacation calendar).

use super::super::*;
use crate::library::MuscleGroup;
use crate::progression::{AdaptThresholds, Confidence, Layoff, ReadinessScale};
use crate::week::life::LifeState;
use crate::week::readiness::{assess, Readiness, ReadinessInputs, LESSON_READINESS};
use jiff::civil::Date;
use jiff::tz::TimeZone;

const HOUR: i64 = 60 * 60 * 1000;
const DAY: i64 = 24 * HOUR;
const NOW: i64 = 30 * DAY;

fn session(started_at: i64, volume: f64) -> SessionSnap {
    SessionSnap { started_at, finished_at: Some(started_at + HOUR), total_volume_lb: Some(volume), session_type: "normal".into(), ..Default::default() }
}

/// Three sessions, the most recent `last_session_days_ago` days back.
fn sessions(last_session_days_ago: i64) -> Vec<SessionSnap> {
    let n = last_session_days_ago;
    vec![session(NOW - (n + 6) * DAY, 1000.0), session(NOW - (n + 3) * DAY, 1000.0), session(NOW - n * DAY, 1000.0)]
}

/// Everything `evaluate` takes besides the sessions and the clock.
#[derive(Default)]
struct Ctx { cardio: Vec<CardioSnap>, moods: Vec<MoodSnap>, checkins: Vec<CheckinSnap>, health: Option<HealthSnap>, life: LifeState }

fn assess_in(s: &[SessionSnap], now: i64, c: &Ctx, on_vacation: &dyn Fn(Date) -> bool) -> Readiness {
    let i = ReadinessInputs { sessions: s, cardio: &c.cardio, moods: &c.moods, checkins: &c.checkins, health: c.health.as_ref() };
    assess(&i, now, &TimeZone::UTC, on_vacation, &c.life, &AdaptThresholds::default())
}
fn ev_vac(s: &[SessionSnap], now: i64, on_vacation: &dyn Fn(Date) -> bool) -> Option<ReadinessScale> { assess_in(s, now, &Ctx::default(), on_vacation).scale }
fn ev_with(s: &[SessionSnap], now: i64, c: &Ctx) -> Option<ReadinessScale> { assess_in(s, now, c, &|_| false).scale }
fn ev(s: &[SessionSnap], now: i64) -> Option<ReadinessScale> { ev_with(s, now, &Ctx::default()) }

fn date(ms: i64) -> Date { date_of(ms, &TimeZone::UTC) }
fn plus(d: Date, n: i64) -> Date { plus_days(d, n) }
/// Kotlin `VacationCalendar.onVacation` for one period: inclusive on both ends.
fn on_vacation(start: Date, end: Date) -> impl Fn(Date) -> bool { move |d| d >= start && d <= end }

// ── Cold start gates ──

#[test]
fn too_few_sessions_neutral() { assert!(ev(&sessions(2)[..2], NOW).is_none()); }

#[test]
fn fresh_spacing_counts_only_the_rest_days_between_sessions() {
    // Last session 3 calendar days ago: two full days in between, not three.
    let r = ev(&sessions(3), NOW).expect("a read");
    assert!(r.reason.contains("fresh after 2 rest days"), "{}", r.reason);
}

#[test]
fn net_zero_signals_stay_silent_instead_of_emitting_zero() {
    // Trained yesterday at normal volume, spacing neutral → no scale, no noise.
    assert!(ev(&sessions(1), NOW).is_none());
}

// ── Happy paths ──

#[test]
fn fresh_spacing_reads_positive() {
    let r = ev(&sessions(2), NOW).expect("a read");
    assert_eq!(1, r.percent); // +1 fresh after 1 rest day (Mon to Wed: only Tuesday)
    assert!(r.reason.contains("fresh after 1 rest day"));
}

#[test]
fn comeback_and_illness_clamps_at_the_negative_bound() {
    // B1 (plan M6): illness arrives through LifeEvents, not a second cardio-flag deduction —
    // one signal, one computation. The cardio row that used to carry it is still logged; it
    // simply no longer speaks twice.
    let cardio = vec![CardioSnap { date: NOW - 12 * HOUR, kind: "rest".into(), duration_min: 0, rest_reason: Some("sick".into()), ..Default::default() }];
    let life = LifeState { sick: true, ..Default::default() };
    let r = ev_with(&sessions(6), NOW, &Ctx { cardio, life, ..Default::default() }).expect("a read");
    assert_eq!(-5, r.percent); // −5 sick, −3 comeback → clamped to −5
    assert!(r.reason.contains("unwell"));
}

#[test]
fn a_sick_cardio_row_alone_no_longer_deducts_twice() {
    // Without the life-events flag the advisor treats the row as what it is: a rest day.
    let cardio = vec![CardioSnap { date: NOW - 12 * HOUR, kind: "rest".into(), duration_min: 0, rest_reason: Some("sick".into()), ..Default::default() }];
    let r = ev_with(&sessions(1), NOW, &Ctx { cardio, ..Default::default() });
    assert!(r.is_none(), "a rest row with no life flag is not a readiness deduction of its own");
}

#[test]
fn unusually_heavy_session_yesterday_eases_today() {
    // Yesterday at 2000 lb vs a 1000 lb norm → −2; spacing neutral.
    let s = vec![session(NOW - 9 * DAY, 1000.0), session(NOW - 6 * DAY, 1000.0), session(NOW - 3 * DAY, 1000.0), session(NOW - 24 * HOUR, 2000.0)];
    let r = ev(&s, NOW).expect("a read");
    assert_eq!(-2, r.percent);
    assert!(r.reason.contains("heavy session yesterday"));
}

/// New in Avex RS (not a Kotlin test): yesterday's pounds are read against its own kind of day.
/// On an upper/lower split the upper day moves about twice the pounds of the lower one, every
/// week, and that is not a heavy day.
#[test]
fn a_day_that_always_moves_more_pounds_is_not_heavy_for_its_kind() {
    let on = |key: &str, days_ago: i64, volume: f64| SessionSnap { day_key: key.into(), ..session(NOW - days_ago * DAY, volume) };
    let weeks = |yesterday: f64| vec![on("upper", 15, 2000.0), on("lower", 14, 1000.0), on("upper", 8, 2000.0), on("lower", 7, 1000.0), on("upper", 1, yesterday)];
    assert!(ev(&weeks(2100.0), NOW).is_none_or(|r| !r.reason.contains("heavy session yesterday")), "the usual upper day");
    let r = ev(&weeks(4000.0), NOW).expect("a read");
    assert!(r.reason.contains("heavy session yesterday") && r.percent == -2, "twice its own usual: {r:?}");
}

// ── "Yesterday" is a calendar day, not a fixed span of hours ──
//
// `now` is midnight UTC on day 30, so these pin an explicit hour of the day. Both cases were
// decided by a fixed 12-36 h window, which lines up with "yesterday" from exactly one hour of
// the morning and drifts from every other one.

/// 20:00 today. Yesterday's 07:00 session is 37 h back — outside any 36 h window.
const EVENING: i64 = NOW + 20 * HOUR;

#[test]
fn a_heavy_session_yesterday_morning_is_still_seen_from_the_evening() {
    let s = vec![session(NOW - 9 * DAY, 1000.0), session(NOW - 6 * DAY, 1000.0), session(NOW - 3 * DAY, 1000.0),
        // Yesterday at 07:00 — 37 h before 20:00 today.
        session(NOW - 17 * HOUR, 2000.0)];
    let r = ev(&s, EVENING).expect("a morning session yesterday is still yesterday at 20:00");
    assert_eq!(-2, r.percent);
    assert!(r.reason.contains("heavy session yesterday"));
}

#[test]
fn a_heavy_session_earlier_today_is_not_called_yesterday() {
    let s = vec![session(NOW - 9 * DAY, 1000.0), session(NOW - 6 * DAY, 1000.0), session(NOW - 3 * DAY, 1000.0),
        // 08:00 TODAY — 12 h before 20:00, which the old window read as yesterday.
        session(NOW + 8 * HOUR, 2000.0)];
    // A check-in anchors the read so this asserts on the reason rather than on silence.
    let slept_badly = CheckinSnap { sleep_quality: Some(1), recorded_at: EVENING - 2 * HOUR, ..Default::default() };
    let r = ev_with(&s, EVENING, &Ctx { checkins: vec![slept_badly], ..Default::default() }).expect("a read");
    assert!(r.reason.contains("slept badly"), "the check-in still speaks");
    assert!(!r.reason.contains("heavy session yesterday"), "today's session must not be deducted for as yesterday's");
    assert_eq!(-2, r.percent, "only the check-in's -2, not a second -2 for today");
}

// ── Off-gym movement reads YESTERDAY's steps, not the day in progress ──

fn steps(day_start_ms: i64, count: i32) -> HealthSnap { HealthSnap { daily_steps: vec![(day_start_ms, count)], ..Default::default() } }

#[test]
fn a_long_day_on_your_feet_yesterday_counts_against_today() {
    let r = ev_with(&sessions(1), NOW, &Ctx { health: Some(steps(NOW - DAY, 20_000)), ..Default::default() }).expect("a read");
    assert_eq!(-1, r.percent);
    assert!(r.reason.contains("long day on your feet"));
}

#[test]
fn todays_steps_so_far_are_not_yesterdays_total() {
    // The bucket for the day in progress. It was admitted by the window and then always won the
    // `maxByOrNull`, because today's bucket is by definition the latest one there is — so this
    // read the day the athlete is being advised about, using it as evidence about that same day.
    let r = ev_with(&sessions(1), NOW + 20 * HOUR, &Ctx { health: Some(steps(NOW, 20_000)), ..Default::default() });
    assert!(r.is_none(), "today's step count is not yesterday's evidence");
}

// ── Vacation-aware spacing (#135) ──

#[test]
fn comeback_caution_fires_without_vacation() {
    let r = ev(&sessions(6), NOW).expect("a read");
    assert_eq!(-3, r.percent); // 6-day comeback (−3)
    assert!(r.reason.contains("ease in"));
}

#[test]
fn vacation_gap_suppresses_comeback_caution() {
    // Last session 6 days ago, but the whole gap is a logged holiday → no "ease in".
    let (last_date, today) = (date(NOW - 6 * DAY), date(NOW));
    let on_vac = on_vacation(plus(last_date, 1), today);
    assert!(ev_vac(&sessions(6), NOW, &on_vac).is_none()); // no comeback → net zero → silent
}

#[test]
fn only_non_vacation_days_count_toward_time_off() {
    // 6-day gap, but 4 of the days were holiday → effective 2 days off → "fresh" bonus, not comeback.
    let on_vac = on_vacation(date(NOW - 5 * DAY), date(NOW - 2 * DAY));
    let r = ev_vac(&sessions(6), NOW, &on_vac).expect("a read");
    assert_eq!(1, r.percent); // fresh-after-2 (+1)
    assert!(r.reason.contains("fresh"));
}

// ── Post-session mood (A1) ──

fn mood(code: &str, hours_ago: i64) -> MoodSnap { MoodSnap { recorded_at: NOW - hours_ago * HOUR, mood: code.into() } }
fn with_moods(moods: Vec<MoodSnap>) -> Ctx { Ctx { moods, ..Default::default() } }

#[test]
fn drained_last_session_eases_today() {
    // Trained yesterday (spacing neutral, normal volume) but rated it drained → −2.
    let r = ev_with(&sessions(1), NOW, &with_moods(vec![mood("drained", 20)])).expect("a read");
    assert_eq!(-2, r.percent);
    assert!(r.reason.contains("drained"));
}

#[test]
fn strong_last_session_adds_a_point() {
    let r = ev_with(&sessions(1), NOW, &with_moods(vec![mood("strong", 20)])).expect("a read");
    assert_eq!(1, r.percent);
    assert!(r.reason.contains("strong"));
}

#[test]
fn only_the_most_recent_mood_inside_the_window_speaks() {
    // Rough Monday, strong Wednesday: the fresher rating wins outright, no averaging.
    let r = ev_with(&sessions(1), NOW, &with_moods(vec![mood("drained", 40), mood("strong", 10)])).expect("a read");
    assert_eq!(1, r.percent);
}

#[test]
fn stale_moods_are_ignored() {
    // Outside the 48h window → no contribution → back to net-zero silence.
    assert!(ev_with(&sessions(1), NOW, &with_moods(vec![mood("drained", 72)])).is_none());
}

#[test]
fn neutral_mood_changes_nothing() {
    assert!(ev_with(&sessions(1), NOW, &with_moods(vec![mood("fine", 10)])).is_none());
}

#[test]
fn mood_stacks_with_other_signals_within_the_bound() {
    // 6-day comeback (−3) + drained (−2) = −5, exactly the bound.
    let r = ev_with(&sessions(6), NOW, &with_moods(vec![mood("off", 10)])).expect("a read");
    assert_eq!(-5, r.percent);
    assert!(r.reason.contains("ease in"));
    assert!(r.reason.contains("off"));
}

// ── Check-in + measured health (B1) ──

/// A check-in `hours_ago` back with no answers; the tests set the ones they mean.
fn checkin(hours_ago: i64) -> CheckinSnap { CheckinSnap { recorded_at: NOW - hours_ago * HOUR, ..Default::default() } }
fn with_checkins(checkins: Vec<CheckinSnap>) -> Ctx { Ctx { checkins, ..Default::default() } }
fn with_health(health: HealthSnap) -> Ctx { Ctx { health: Some(health), ..Default::default() } }

#[test]
fn bad_night_on_the_checkin_eases_today() {
    let r = ev_with(&sessions(1), NOW, &with_checkins(vec![CheckinSnap { sleep_quality: Some(1), ..checkin(2) }])).expect("a read");
    assert_eq!(-2, r.percent);
    assert!(r.reason.contains("slept badly"));
}

#[test]
fn checkin_answers_stack_within_the_bound() {
    // Bad sleep (−2), sore (−2), stressed (−1), low drive (−1) = −6 → clamped to −5.
    let c = CheckinSnap { sleep_quality: Some(2), soreness: Some(5), stress: Some(5), motivation: Some(1), ..checkin(2) };
    let r = ev_with(&sessions(1), NOW, &with_checkins(vec![c])).unwrap();
    assert_eq!(-5, r.percent);
}

#[test]
fn a_good_morning_reads_positive() {
    let c = CheckinSnap { sleep_quality: Some(5), motivation: Some(5), ..checkin(2) };
    let r = ev_with(&sessions(1), NOW, &with_checkins(vec![c])).unwrap();
    assert_eq!(2, r.percent);
    assert!(r.reason.contains("slept well"));
}

#[test]
fn yesterdays_checkin_is_ignored() {
    assert!(ev_with(&sessions(1), NOW, &with_checkins(vec![CheckinSnap { sleep_quality: Some(1), ..checkin(30) }])).is_none());
}

#[test]
fn skipped_checkins_say_nothing() {
    let skipped = CheckinSnap { skipped: true, ..checkin(2) };
    assert!(ev_with(&sessions(1), NOW, &with_checkins(vec![skipped])).is_none());
}

#[test]
fn measured_sleep_speaks_only_when_the_checkin_did_not() {
    let health = HealthSnap { sleep_nights: vec![(NOW - 3 * HOUR, 300)], ..Default::default() };
    let measured = ev_with(&sessions(1), NOW, &with_health(health.clone())).unwrap();
    assert_eq!(-2, measured.percent);
    assert!(measured.reason.contains("short night"));

    // The user answered for sleep, so the watch doesn't answer again (§4.3 one home).
    let both = ev_with(&sessions(1), NOW, &Ctx { checkins: vec![CheckinSnap { sleep_quality: Some(5), ..checkin(2) }], health: Some(health), ..Default::default() }).unwrap();
    assert_eq!(1, both.percent);
}

#[test]
fn elevated_resting_hr_against_own_baseline_eases_today() {
    let recent = vec![(NOW - HOUR, 63)];
    let baseline = (3..=14).map(|i| (NOW - i * DAY, 55));
    let r = ev_with(&sessions(1), NOW, &with_health(HealthSnap { resting_hr: recent.into_iter().chain(baseline).collect(), ..Default::default() })).unwrap();
    assert_eq!(-2, r.percent);
    assert!(r.reason.contains("resting HR up"));
}

#[test]
fn resting_hr_stays_silent_below_its_sample_gate() {
    let recent = vec![(NOW - HOUR, 70)];
    let baseline = (3..=4).map(|i| (NOW - i * DAY, 55));
    assert!(ev_with(&sessions(1), NOW, &with_health(HealthSnap { resting_hr: recent.into_iter().chain(baseline).collect(), ..Default::default() })).is_none());
}

#[test]
fn a_long_day_on_your_feet_counts() {
    let r = ev_with(&sessions(1), NOW, &with_health(HealthSnap { daily_steps: vec![(NOW - DAY, 22_000)], ..Default::default() })).unwrap();
    assert_eq!(-1, r.percent);
    assert!(r.reason.contains("on your feet"));
}

// ── Life events (B1) ──

fn with_layoff(layoff: Layoff) -> Ctx { Ctx { life: LifeState { layoff: Some(layoff), ..Default::default() }, ..Default::default() } }

#[test]
fn the_return_ramp_eases_and_suppresses_the_spacing_rule() {
    // One "you've been away" line, not two (§4.3): the layoff speaks, spacing stays quiet.
    let life = with_layoff(Layoff { days: 21, away: false, returning: true, returned_at_ms: Some(NOW - DAY), gap_start_ms: NOW - 22 * DAY });
    let r = ev_with(&sessions(6), NOW, &life).unwrap();
    assert_eq!(-3, r.percent);
    assert!(r.reason.contains("first week back"));
    assert!(!r.reason.contains("ease in"));
}

#[test]
fn an_expired_layoff_no_longer_silences_the_spacing_rule() {
    // The ramp is over (returning = false, away = false) but LifeEvents still reports the gap
    // for the decision watcher's sake. Readiness must read the ordinary spacing signal again.
    let expired = with_layoff(Layoff { days: 28, away: false, returning: false, returned_at_ms: Some(NOW - 10 * DAY), gap_start_ms: NOW - 38 * DAY });
    let r = ev_with(&sessions(2), NOW, &expired).unwrap();
    assert!(r.reason.contains("fresh after 1 rest day"), "{}", r.reason);
    assert!(!r.reason.contains("first week back"));
    assert_eq!(ev(&sessions(2), NOW).unwrap().percent, r.percent);
}

#[test]
fn being_away_still_keeps_the_spacing_rule_quiet() {
    let away = with_layoff(Layoff { days: 16, away: true, returning: false, returned_at_ms: None, gap_start_ms: NOW - 16 * DAY });
    let r = ev_with(&sessions(16), NOW, &away);
    assert!(r.is_none_or(|r| !r.reason.contains("ease in")));
}

#[test]
fn the_first_session_back_is_eased_while_still_away() {
    // The layoff only turns `returning` after the first session back is finished, so the one
    // being planned right now is still `away`. It used to get no comeback ease at all.
    let away = with_layoff(Layoff { days: 23, away: true, returning: false, returned_at_ms: None, gap_start_ms: NOW - 23 * DAY });
    let r = ev_with(&sessions(23), NOW, &away).unwrap();
    assert_eq!(-3, r.percent);
    assert!(r.reason.contains("first session back after 3 weeks"), "{}", r.reason);
}

#[test]
fn assess_carries_soreness_gates_and_life_state() {
    let life = LifeState { sore_muscles: [MuscleGroup::Quads].into(), ..Default::default() };
    let read = assess_in(&sessions(1), NOW, &Ctx { life: life.clone(), ..Default::default() }, &|_| false);
    assert_eq!([MuscleGroup::Quads].into_iter().collect::<std::collections::BTreeSet<_>>(), read.sore_muscles);
    assert_eq!(life, read.life);
}

#[test]
fn the_scale_carries_its_lesson() {
    // The Rust `ReadinessScale` has no `lesson_id`: the directive attaches `LESSON_READINESS` when
    // a low scale turns the day into an easy one. So this pins the scale is there and the constant
    // is Kotlin's string.
    assert_eq!(Confidence::Medium, ev(&sessions(2), NOW).unwrap().confidence);
    assert_eq!("coach.readiness_built_from", LESSON_READINESS);
}

// ── Determinism ──

#[test]
fn same_inputs_produce_the_same_scale() { assert_eq!(ev(&sessions(2), NOW), ev(&sessions(2), NOW)); }
