// Ported from the Kotlin tests, names in snake case:
//   domain/cardio/{CardioRecordsTest (5 of 5), CardioWeekAggregateTest (6 of 6), CardioPaceTrendTest
//   (5 of 5), CardioCompareTest (9 of 9), CardioConditionTest (6 of 6), CardioOptionalFieldsTest
//   (6 of 8), CardioReadingsTest (6 of 9)}, domain/engine/ConditioningTest (25 of 31),
//   domain/schedule/WeekPlanTest (17 of 17).
// Skipped: CardioOptionalFieldsTest `builtinActivity_delegatesToTypeMapping` and
// `customActivity_surfacesNoPerTypeField` (custom types are out, RS_SPEC 9; the built-in mapping is
// the test above them); CardioReadingsTest `usualStepsNeedsThreeDaysAndSumsToTheHour` (steps wait for
// Health Connect, plan stage 9), `standingsRankWithinTheActivity` and `longestInWeeksNamesHowLongItStood`
// (Kotlin's session page's standings, not ported: a session opens to its edit sheet); ConditioningTest's six ZoneCoach
// tests (the zone coach needs live heart rate during cardio, RS_SPEC 4: a later addition).

use super::base::{self, Trend};
use super::plan::{self, DayKind, PlanInputs, Profile, Structure};
use super::*;
use crate::progression::BlockPhase;
use crate::week::life::LifeState;
use crate::week::readiness::{cardio_load, interference_penalty};

const DAY: i64 = 24 * 60 * 60 * 1000;
const HOUR: i64 = 60 * 60 * 1000;

fn utc() -> TimeZone { TimeZone::UTC }
fn d(y: i16, m: i8, day: i8) -> Date { Date::new(y, m, day).unwrap() }
fn ms(date: Date, hour: i64) -> i64 { start_of_day_ms(date, &utc()) + hour * HOUR }
fn e(id: i64, date: i64, kind: &str, min: i32, km: Option<f64>) -> CardioEntry {
    CardioEntry { id, date, kind: kind.into(), duration_min: min, distance_km: km, ..Default::default() }
}
fn ids(v: &[Option<CardioEntry>]) -> Vec<Option<i64>> { v.iter().map(|x| x.as_ref().map(|e| e.id)).collect() }

// ── CardioRecordsTest ──

#[test]
fn picks_longest_distance_and_fastest_pace_per_type_possibly_different_sessions() {
    let r = activity_records(&[e(1, 100, "run", 30, Some(5.0)), e(2, 200, "run", 25, Some(5.0)), e(3, 300, "run", 60, Some(10.0))]);
    assert_eq!(r.len(), 1);
    assert_eq!((r[0].kind.as_str(), r[0].sessions, r[0].longest.id, r[0].fastest.id), ("run", 3, 3, 2));
}

#[test]
fn rest_and_distance_less_sessions_never_produce_or_inflate_a_record() {
    let r = activity_records(&[e(1, 100, "run", 30, Some(5.0)), e(2, 200, "run", 30, None), e(3, 300, "run", 30, Some(0.0)), e(4, 400, "rest", 0, None)]);
    assert_eq!(r.len(), 1);
    assert_eq!(r[0].sessions, 1);
}

#[test]
fn most_logged_type_sorts_first_ties_break_by_type_code() {
    let r = activity_records(&[e(1, 100, "run", 30, Some(5.0)), e(2, 110, "run", 30, Some(6.0)), e(3, 120, "swim", 30, Some(1.0)), e(4, 130, "cycle", 30, Some(20.0))]);
    assert_eq!(r.iter().map(|x| x.kind.as_str()).collect::<Vec<_>>(), ["run", "cycle", "swim"]);
}

#[test]
fn a_custom_activity_code_produces_its_own_record_unresolved() {
    assert_eq!(activity_records(&[e(1, 100, "custom_ruck", 30, Some(8.0))])[0].kind, "custom_ruck");
}

#[test]
fn no_entries_yields_no_records() { assert!(activity_records(&[]).is_empty()); }

// ── CardioWeekAggregateTest ──

fn ws() -> Date { d(2026, 6, 22) }
fn ag(entries: &[CardioEntry]) -> WeekAggregate { week_aggregate(entries, start_of_day_ms(ws(), &utc()), &utc()) }
fn on(off: i64, kind: &str, dur: i32, dist: Option<f64>) -> CardioEntry { e(0, ms(crate::week::plus_days(ws(), off), 12), kind, dur, dist) }

#[test]
fn empty_week_is_all_zeros() {
    let a = ag(&[]);
    assert_eq!((a.days, a.sessions, a.minutes, a.per_day_minutes), (0, 0, 0, [0; 7]));
}

#[test]
fn per_day_minutes_land_in_the_right_mon_sun_slots() {
    let a = ag(&[on(0, "run", 40, None), on(2, "run", 25, None), on(6, "run", 15, None)]);
    assert_eq!(a.per_day_minutes, [40, 0, 25, 0, 0, 0, 15]);
    assert_eq!((a.sessions, a.days, a.minutes), (3, 3, 80));
}

#[test]
fn paced_minutes_count_only_sessions_that_logged_a_distance() {
    let a = ag(&[on(0, "hiit", 45, None), on(1, "run", 30, Some(5.0))]);
    assert_eq!((a.minutes, a.paced_minutes), (75, 30));
    assert_eq!(pace_per_unit(a.paced_minutes, Some(a.distance_km), false).as_deref(), Some("6:00"));
}

#[test]
fn two_sessions_same_day_count_one_day_but_two_sessions() {
    let a = ag(&[on(0, "run", 30, None), on(0, "run", 20, None)]);
    assert_eq!((a.days, a.sessions, a.minutes, a.per_day_minutes[0]), (1, 2, 50, 50));
}

#[test]
fn entries_outside_the_week_are_ignored() {
    let a = ag(&[on(-1, "run", 30, None), on(7, "run", 30, None), on(1, "run", 33, None)]);
    assert_eq!((a.sessions, a.minutes), (1, 33));
}

#[test]
fn rest_entries_excluded_distance_and_type_breakdown_sum_correctly() {
    let a = ag(&[on(0, "run", 30, Some(5.0)), on(1, "run", 20, Some(3.0)), on(2, "walk", 40, Some(4.0)), on(3, "rest", 0, None)]);
    assert_eq!(a.sessions, 3);
    assert!((a.distance_km - 12.0).abs() < 1e-9);
    assert_eq!(a.minutes_by_type, [(CardioType::Run, 50), (CardioType::Walk, 40)]);
}

// ── CardioPaceTrendTest ──

#[test]
fn a_type_needs_at_least_two_paced_sessions_to_form_a_series() { assert!(pace_series(&[e(1, 100, "run", 30, Some(5.0))]).is_empty()); }

#[test]
fn points_run_oldest_to_newest_regardless_of_input_order() {
    let s = pace_series(&[e(1, 300, "run", 30, Some(5.0)), e(2, 100, "run", 30, Some(5.0)), e(3, 200, "run", 30, Some(5.0))]);
    assert_eq!(s[0].points.iter().map(|p| p.date_ms).collect::<Vec<_>>(), [100, 200, 300]);
}

#[test]
fn rest_and_distance_less_sessions_are_excluded_from_the_series() {
    let s = pace_series(&[e(1, 100, "run", 30, Some(5.0)), e(2, 200, "run", 30, Some(5.0)), e(3, 150, "run", 30, None), e(4, 175, "rest", 0, None)]);
    assert_eq!(s.len(), 1);
    assert_eq!(s[0].points.len(), 2);
}

#[test]
fn series_are_ordered_by_session_count_then_type_code() {
    let s = pace_series(&[e(1, 100, "run", 30, Some(5.0)), e(2, 110, "run", 30, Some(5.0)), e(3, 120, "run", 30, Some(5.0)),
        e(4, 130, "cycle", 30, Some(20.0)), e(5, 140, "cycle", 30, Some(22.0)), e(6, 150, "swim", 30, Some(1.0)), e(7, 160, "swim", 30, Some(1.2))]);
    assert_eq!(s.iter().map(|x| x.kind.as_str()).collect::<Vec<_>>(), ["run", "cycle", "swim"]);
}

#[test]
fn each_point_carries_the_raw_duration_and_distance_for_a_single_rounding_pace_read() {
    let s = pace_series(&[e(1, 100, "run", 30, Some(5.0)), e(2, 200, "run", 25, Some(5.0))]);
    assert_eq!((s[0].points[0].duration_min, s[0].points[1].duration_min), (30, 25));
}

// ── CardioCompareTest ──

#[test]
fn rest_entries_never_compare() {
    let rest = e(1, 100, "rest", 0, None);
    assert!(compare_session(&rest, &[rest.clone(), e(2, 50, "run", 30, Some(5.0))]).is_none());
}

#[test]
fn first_session_of_its_type_has_nothing_to_compare() {
    let run = e(1, 100, "run", 30, Some(5.0));
    assert!(compare_session(&run, &[run.clone(), e(2, 50, "walk", 30, Some(2.0))]).is_none());
}

#[test]
fn compares_only_within_the_same_type() {
    let run = e(1, 300, "run", 30, Some(5.0));
    let c = compare_session(&run, &[run.clone(), e(2, 200, "walk", 10, Some(5.0)), e(3, 100, "run", 40, Some(5.0))]).unwrap();
    assert!(c.is_pace_best);
    assert_eq!(ids(&[c.best_pace, c.previous]), [Some(3), Some(3)]);
}

#[test]
fn slower_than_the_best_is_not_a_pace_best() {
    let run = e(1, 300, "run", 40, Some(5.0));
    let c = compare_session(&run, &[run.clone(), e(2, 100, "run", 25, Some(5.0))]).unwrap();
    assert!(!c.is_pace_best);
    assert_eq!(c.best_pace.map(|x| x.id), Some(2));
}

#[test]
fn distance_best_tracks_the_longest_same_type_session() {
    let run = e(1, 300, "run", 30, Some(10.0));
    let c = compare_session(&run, &[run.clone(), e(2, 100, "run", 30, Some(8.0))]).unwrap();
    assert!(c.is_distance_best);
    assert_eq!(c.best_other_distance_km, Some(8.0));
}

#[test]
fn session_without_pace_cannot_be_a_pace_best() {
    let none = e(1, 300, "run", 30, None);
    let c = compare_session(&none, &[none.clone(), e(2, 100, "run", 30, Some(5.0))]).unwrap();
    assert!(!c.is_pace_best && !c.is_distance_best);
}

#[test]
fn previous_is_the_most_recent_earlier_session_not_a_later_one() {
    let mid = e(1, 200, "run", 30, Some(5.0));
    let c = compare_session(&mid, &[mid.clone(), e(2, 100, "run", 30, Some(5.0)), e(3, 300, "run", 30, Some(5.0))]).unwrap();
    assert_eq!(c.previous.map(|x| x.id), Some(2));
}

#[test]
fn pace_helpers_convert_and_format() {
    assert_eq!(pace_sec_per_km(30, Some(5.0)), Some(360));
    assert_eq!(pace_sec_per_km(0, Some(5.0)), None);
    assert_eq!(pace_sec_per_km(30, None), None);
    assert_eq!(format_pace_sec(360), "6:00");
    assert_eq!(pace_sec_per_unit(30, Some(5.0), true), Some(579));
    assert_eq!(pace_sec_per_unit(30, Some(5.0), false), Some(360));
}

#[test]
fn mile_pace_rounds_once_from_the_raw_session_not_twice_through_sec_per_km() {
    assert_eq!(pace_sec_per_unit(31, Some(8.3), true), Some(361));
}

// ── CardioConditionTest ──

#[test]
fn encode_then_decode_round_trips() {
    let sel = [Condition::Hot, Condition::Wind];
    assert_eq!(Condition::decode(Condition::encode(&sel).as_deref()), sel);
}
#[test]
fn encode_empty_is_null() { assert_eq!(Condition::encode(&[]), None); }
#[test]
fn decode_null_or_blank_is_empty() {
    assert!(Condition::decode(None).is_empty() && Condition::decode(Some("")).is_empty() && Condition::decode(Some("   ")).is_empty());
}
#[test]
fn encode_normalises_to_declaration_order() {
    assert_eq!(Condition::encode(&[Condition::Wind, Condition::Hot, Condition::Rain]).as_deref(), Some("hot,rain,wind"));
}
#[test]
fn decode_drops_unknown_and_blank_codes() { assert_eq!(Condition::decode(Some("hot, ,bogus,rain")), [Condition::Hot, Condition::Rain]); }
#[test]
fn from_code_maps_known_and_rejects_unknown() {
    assert_eq!(Condition::from_code(Some("cold")), Some(Condition::Cold));
    assert_eq!(Condition::from_code(Some("snow")), None);
    assert_eq!(Condition::from_code(None), None);
}

// ── CardioOptionalFieldsTest ──

#[test]
fn belt_machines_surface_incline() {
    assert_eq!(CardioType::Treadmill.fields(), [CardioField::Incline]);
    assert_eq!(CardioType::Elliptical.fields(), [CardioField::Incline]);
}
#[test]
fn swim_surfaces_laps() { assert_eq!(CardioType::Swim.fields(), [CardioField::Laps]); }
#[test]
fn outdoor_distance_work_surfaces_elevation() {
    for t in [CardioType::Run, CardioType::Walk, CardioType::Hike, CardioType::Cycle] { assert_eq!(t.fields(), [CardioField::Elevation], "{t:?}"); }
}
#[test]
fn rest_and_steady_types_surface_nothing() {
    for t in [CardioType::Rest, CardioType::Hiit, CardioType::Yoga, CardioType::Row, CardioType::Other] { assert!(t.fields().is_empty(), "{t:?}"); }
}
#[test]
fn every_builtin_type_has_a_defined_set() {
    for t in CardioType::ALL { let _ = t.fields(); assert_eq!(CardioType::from_code(t.code()), t); }
    assert_eq!(CardioType::from_code("custom_7"), CardioType::Other);
}
#[test]
fn format_incline_pct_drops_trailing_zero() {
    assert_eq!([format_incline_pct(6.0), format_incline_pct(6.5), format_incline_pct(0.0), format_incline_pct(12.0)], ["6%", "6.5%", "0%", "12%"]);
}

// ── CardioReadingsTest ──

fn today() -> Date { d(2026, 10, 21) }

#[test]
fn week_streak_counts_back_from_this_week_or_last() {
    let monday = d(2026, 10, 19);
    let w = |n: i64| e(n, ms(crate::week::plus_days(monday, -7 * n), 12), "run", 30, Some(5.0));
    let entries = [w(0), w(1), w(2), w(4)];
    assert_eq!(week_streak(&entries, &utc(), today()), 3);
    assert_eq!(week_streak(&entries[1..], &utc(), today()), 2);
    assert_eq!(week_streak(&[e(1, ms(monday, 12), "rest", 0, None)], &utc(), today()), 0);
}

#[test]
fn last_week_to_date_stops_at_the_same_weekday() {
    let m = d(2026, 10, 12);
    let entries = [e(1, ms(m, 12), "run", 30, Some(3.0)), e(2, ms(crate::week::plus_days(m, 2), 12), "run", 30, Some(2.0)), e(3, ms(crate::week::plus_days(m, 3), 12), "run", 30, Some(9.0))];
    assert!((last_week_to_date_km(&entries, &utc(), today()) - 5.0).abs() < 1e-9);
}

#[test]
fn recent_types_are_distinct_newest_first() {
    let t = |n: i64, k: &str| e(n, ms(crate::week::plus_days(today(), -n), 12), k, 30, Some(5.0));
    assert_eq!(recent_types(&[t(0, "walk"), t(1, "run"), t(2, "walk"), t(3, "rest"), t(4, "cycle")], 3), ["walk", "run", "cycle"]);
}

#[test]
fn bests_pick_the_fastest_the_longest_and_the_biggest_week() {
    let m = d(2026, 10, 12);
    let a = e(1, ms(m, 12), "run", 25, Some(5.0));
    let b = e(2, ms(crate::week::plus_days(m, 2), 12), "run", 40, Some(6.0));
    let c = e(3, ms(crate::week::plus_days(m, -14), 12), "run", 70, Some(10.0));
    let r = bests(&[a, b, c], "run", &utc()).unwrap();
    assert_eq!((r.fastest.map(|x| x.id), r.longest.map(|x| x.id)), (Some(1), Some(3)));
    assert!((r.best_week_km - 11.0).abs() < 1e-9);
    assert_eq!(r.best_week_start_ms, Some(ms(m, 0)));
}

#[test]
fn pace_window_falls_back_to_all_time_when_the_window_is_thin() {
    let p = |date: Date, min| PacePoint { date_ms: ms(date, 12), duration_min: min, distance_km: 5.0 };
    let s = PaceSeries { kind: "run".into(), points: vec![p(crate::week::plus_days(today(), -210), 30), p(crate::week::plus_days(today(), -140), 28), p(crate::week::plus_days(today(), -2), 27)] };
    let w = pace_window(&s, ms(today(), 0), false, 12).unwrap();
    assert!(w.all_time);
    assert_eq!(w.points.len(), 3);
    assert!((w.points[2].1 - 324.0).abs() < 1e-9);
}

#[test]
fn rides_read_as_speed() {
    assert!(reads_as_speed("cycle"));
    assert!((speed_per_hour(30, Some(10.0), false).unwrap() - 20.0).abs() < 1e-9);
}

// ── Miles shown, kilometres stored (new: the one place it converts) ──

#[test]
fn miles_are_shown_and_kilometres_stored() {
    assert!((mi_to_km(2.9) - 4.6670976).abs() < 1e-9);
    assert!((km_to_mi(mi_to_km(2.9)) - 2.9).abs() < 1e-12);
    assert_eq!(format_miles(4.6670976), "2.9 mi");
    assert_eq!(parse_miles("2.9").map(|k| (k * 1e6).round()), Some((2.9 * KM_PER_MILE * 1e6_f64).round()));
    assert_eq!(parse_miles("5 km"), Some(5.0));
    assert_eq!(parse_miles("3mi"), Some(mi_to_km(3.0)));
    assert_eq!([parse_miles("x"), parse_miles("-1"), parse_miles("")], [None, None, None]);
    assert_eq!(distance_input(mi_to_km(3.0)), "3");
    assert_eq!(miles_number(mi_to_km(0.25)), "0.3");
    assert_eq!(format_pace_sec(pace_sec_per_unit(30, Some(mi_to_km(2.9)), true).unwrap()), "10:21");
}

// ── ConditioningTest ──

const NOW: i64 = 100 * DAY;
fn c(days_ago: i64, min: i32, effort: Option<&str>) -> CardioSnap {
    CardioSnap { date: NOW - days_ago * DAY, kind: "run".into(), duration_min: min, effort: effort.map(str::to_string), rest_reason: None, hr_zone: None }
}
fn ce(id: i64, days_ago: i64, min: i32, km: f64, cond: Option<&str>) -> CardioEntry {
    CardioEntry { conditions: cond.map(str::to_string), effort: Some("easy".into()), ..e(id, NOW - days_ago * DAY, "run", min, Some(km)) }
}

#[test]
fn with_no_age_and_no_override_there_are_no_zone_claims() {
    let p = Profile::default();
    assert!(!p.has_zones());
    assert_eq!((p.max_hr(), p.zone_for(140), p.band_for(2)), (None, None, None));
}
#[test]
fn an_age_gives_tanaka_zones() {
    let p = Profile { age_years: Some(30), resting_hr: Some(60), ..Default::default() };
    assert_eq!(p.max_hr(), Some(187));
    assert!((110..=145).contains(&p.band_for(2).unwrap().0));
}
#[test]
fn an_explicit_max_wins_over_the_estimate() { assert_eq!(Profile { max_hr_override: Some(200), age_years: Some(30), resting_hr: None }.max_hr(), Some(200)); }
#[test]
fn zones_rise_with_heart_rate() {
    let p = Profile { max_hr_override: Some(190), resting_hr: Some(50), age_years: None };
    assert!(p.zone_for(110).unwrap() < p.zone_for(175).unwrap());
    assert_eq!(p.zone_for(189), Some(5));
}
#[test]
fn one_hr_spike_never_shifts_every_zone() {
    let p = Profile { max_hr_override: Some(185), ..Default::default() };
    assert_eq!(p.refined_with(210, 3).max_hr(), Some(185));
    assert_eq!(p.refined_with(192, 45).max_hr(), Some(192));
}
#[test]
fn implausible_readings_are_rejected() { assert_eq!(Profile { max_hr_override: Some(185), ..Default::default() }.refined_with(400, 60).max_hr(), Some(185)); }
#[test]
fn effort_words_are_the_rung_one_proxy() {
    assert_eq!((plan::zone_for_effort(Some("easy")), plan::zone_for_effort(Some("hard")), plan::zone_for_effort(None)), (Some(2), Some(4), None));
    assert!(plan::talk_test_for(2).contains("full sentences"));
}
#[test]
fn load_uses_the_best_evidence_available() {
    assert_eq!(plan::zone_of(&CardioSnap { hr_zone: Some("3".into()), ..c(1, 30, Some("easy")) }), 3);
    assert_eq!(plan::zone_of(&c(1, 30, Some("hard"))), 4);
    assert_eq!(plan::zone_of(&c(1, 30, None)), 2);
}
#[test]
fn harder_work_costs_more_per_minute() { assert!(cardio_load(&c(1, 30, Some("hard"))) > cardio_load(&c(1, 30, Some("easy")))); }
#[test]
fn a_rest_day_costs_nothing() { assert_eq!(cardio_load(&CardioSnap { rest_reason: Some("sore".into()), ..c(1, 0, None) }), 0.0); }
#[test]
fn interference_is_bounded_and_only_fires_on_real_load() {
    assert_eq!(interference_penalty(&[c(1, 20, Some("easy"))], NOW, &utc()), 0);
    assert!((1..=2).contains(&interference_penalty(&[c(1, 60, Some("hard"))], NOW, &utc())));
}
#[test]
fn interference_reads_yesterday_and_today_by_calendar_day_not_a_rolling_24_hours() {
    let evening = NOW + 18 * HOUR;
    let at = |date| CardioSnap { date, ..c(0, 60, Some("hard")) };
    assert!((1..=2).contains(&interference_penalty(&[at(NOW - DAY + 7 * HOUR)], evening, &utc())));
    assert!((1..=2).contains(&interference_penalty(&[at(NOW + 7 * HOUR)], evening, &utc())));
    assert_eq!(interference_penalty(&[at(NOW - 2 * DAY + 20 * HOUR)], evening, &utc()), 0);
    assert_eq!(interference_penalty(&[at(NOW + 20 * HOUR)], evening, &utc()), 0);
}
#[test]
fn ramp_rate_compares_this_week_to_the_last_three() {
    let steady: Vec<CardioSnap> = (1..=21).map(|i| c(i, 30, Some("easy"))).collect();
    assert!((plan::ramp_rate(&steady, NOW).unwrap() - 1.0).abs() <= 0.35);
}
#[test]
fn an_athlete_who_does_nothing_gets_a_starting_week() {
    let p = plan::plan_week(&Profile::default(), 150, &[], NOW, 4, true, None, &LifeState::default());
    assert!(!p.is_empty());
    assert!(p.iter().all(|x| !x.effort_word.is_empty() && x.zone_band.is_none()));
}
#[test]
fn with_zones_the_prescription_carries_the_band() {
    let p = plan::plan_week(&Profile { age_years: Some(35), resting_hr: Some(55), max_hr_override: None }, 150, &[], NOW, 4, true, None, &LifeState::default());
    assert!(p.iter().all(|x| x.zone_band.is_some()));
}
#[test]
fn a_finished_week_is_not_padded_with_more_work() {
    let done: Vec<CardioSnap> = (1..=5).map(|i| c(i, 40, Some("easy"))).collect();
    assert!(plan::plan_week(&Profile::default(), 150, &done, NOW, 2, true, None, &LifeState::default()).is_empty());
}
#[test]
fn a_deload_week_halves_conditioning_too() {
    let sum = |ph| plan::plan_week(&Profile::default(), 150, &[], NOW, 4, true, ph, &LifeState::default()).iter().map(|x| x.minutes).sum::<i32>();
    assert!(sum(Some(BlockPhase::Deload)) < sum(None));
}
#[test]
fn illness_and_layoffs_suspend_conditioning_entirely() {
    assert!(plan::plan_week(&Profile::default(), 150, &[], NOW, 4, true, None, &LifeState { sick: true, ..Default::default() }).is_empty());
}
#[test]
fn intervals_always_carry_a_warm_up_and_cool_down() {
    let base: Vec<CardioSnap> = (1..=3).map(|i| c(i, 40, Some("easy"))).collect();
    for p in plan::plan_week(&Profile { age_years: Some(30), ..Default::default() }, 250, &base, NOW, 2, true, None, &LifeState::default()).iter().filter(|x| x.structure == Structure::Intervals) {
        assert!(p.warm_up_minutes > 0 && p.cool_down_minutes > 0 && p.total_minutes() > p.minutes);
    }
}
#[test]
fn sequence_mode_never_claims_to_know_your_leg_day() {
    assert!(plan::plan_week(&Profile::default(), 150, &[], NOW, 4, false, None, &LifeState::default()).iter().all(|x| !x.reason.contains("your next lower-body day")));
}
#[test]
fn step_minutes_never_double_count_a_logged_walk() {
    let walk = [CardioSnap { kind: "walk".into(), ..c(1, 30, Some("easy")) }];
    assert_eq!(plan::health_floor_minutes(&walk, 30, NOW), 30);
}
#[test]
fn without_comparable_sessions_the_base_is_unknown() {
    let r = base::assess(&[], &[], NOW);
    assert_eq!((r.trend, r.confident), (Trend::Unknown, false));
}
#[test]
fn getting_faster_at_the_same_effort_reads_as_improving() {
    let mut v: Vec<CardioEntry> = (1..=5).map(|i| ce(i, 60 - i, 30, 5.0, None)).collect();
    v.extend((1..=5).map(|i| ce(50 + i, 10 - i, 27, 5.0, None)));
    let r = base::assess(&v, &[], NOW);
    assert_eq!((r.trend, r.confident), (Trend::Improving, true));
}
#[test]
fn weather_confounded_sessions_are_excluded() {
    let mut v: Vec<CardioEntry> = (1..=5).map(|i| ce(i, 60 - i, 30, 5.0, None)).collect();
    v.extend((1..=5).map(|i| ce(50 + i, 10 - i, 36, 5.0, Some("hot"))));
    assert_eq!(base::assess(&v, &[], NOW).trend, Trend::Unknown);
}
#[test]
fn resting_hr_alone_is_a_weaker_read() {
    let mut rhr: Vec<(i64, i32)> = (1..=8).map(|i| (NOW - i * DAY, 52)).collect();
    rhr.extend((15..=30).map(|i| (NOW - i * DAY, 58)));
    let r = base::assess(&[], &rhr, NOW);
    assert_eq!((r.trend, r.confident), (Trend::Improving, false));
}
#[test]
fn every_trend_carries_advice() {
    for t in [Trend::Improving, Trend::Holding, Trend::Detraining, Trend::Unknown] {
        assert!(!base::volume_advice(&base::BaseRead { trend: t, reading: "r".into(), confident: true }).is_empty());
    }
}

// ── WeekPlanTest ──

fn upper_lower() -> Vec<String> { ["upper-a", "lower-a", "", "upper-b", "lower-b", "", ""].map(str::to_string).to_vec() }
fn keys(v: &[&str]) -> Vec<String> { v.iter().map(|s| s.to_string()).collect() }
fn wp(schedule: Vec<String>, valid: Vec<String>, lower: Vec<String>, target: i32, hard: bool) -> Vec<plan::PlanDay> {
    plan::layout(&PlanInputs { schedule, valid_keys: valid, lower_body_keys: lower, target_minutes: target, allow_hard: hard })
}
fn std_plan(target: i32, hard: bool) -> Vec<plan::PlanDay> {
    wp(upper_lower(), keys(&["upper-a", "lower-a", "upper-b", "lower-b"]), keys(&["lower-a", "lower-b"]), target, hard)
}
fn count(w: &[plan::PlanDay], k: DayKind) -> usize { w.iter().filter(|d| d.kind == k).count() }

#[test]
fn lifting_days_stay_on_their_weekdays() {
    let w = std_plan(150, true);
    assert_eq!(w.iter().map(|d| d.day_key.as_deref()).collect::<Vec<_>>(), [Some("upper-a"), Some("lower-a"), None, Some("upper-b"), Some("lower-b"), None, None]);
    assert_eq!(w.iter().filter(|d| d.kind == DayKind::Lift).map(|d| d.weekday).collect::<Vec<_>>(), [0, 1, 3, 4]);
}
#[test]
fn one_free_day_always_stays_a_rest_day() {
    let w = std_plan(150, true);
    assert_eq!((count(&w, DayKind::Cardio), count(&w, DayKind::Rest)), (2, 1));
}
#[test]
fn a_single_free_day_is_rest_never_cardio() {
    let six = keys(&["a", "b", "c", "d", "e", "f", ""]);
    let w = wp(six, keys(&["a", "b", "c", "d", "e", "f"]), keys(&["c", "f"]), 150, true);
    assert_eq!(w[6].kind, DayKind::Rest);
    assert_eq!(count(&w, DayKind::Cardio), 0);
}
#[test]
fn no_target_plans_no_cardio_and_leaves_the_free_days_as_rest() {
    let w = std_plan(0, true);
    assert_eq!((count(&w, DayKind::Cardio), count(&w, DayKind::Rest)), (0, 3));
    assert!(w.iter().all(|d| d.cardio_minutes == 0));
}
#[test]
fn the_hard_session_never_sits_the_day_before_a_lower_body_day() {
    let w = std_plan(150, true);
    let h: Vec<_> = w.iter().filter(|d| d.hard).collect();
    assert_eq!(h.len(), 1);
    assert!(![1, 4].contains(&((h[0].weekday + 1) % 7)));
    assert_eq!(h[0].cardio_minutes, plan::HARD_SESSION);
}
#[test]
fn with_no_base_there_is_no_hard_session() { assert!(std_plan(150, false).iter().all(|d| !d.hard)); }
#[test]
fn no_hard_session_when_every_cardio_day_is_followed_by_legs() {
    let all = keys(&["fb-a", "fb-b", "fb-c"]);
    let w = wp(keys(&["fb-a", "", "fb-b", "", "fb-c", "", ""]), all.clone(), all, 60, true);
    assert_eq!(w.iter().filter(|d| d.kind == DayKind::Cardio).map(|d| d.weekday).collect::<Vec<_>>(), [3, 6]);
    assert!(w.iter().all(|d| !d.hard));
}
#[test]
fn cardio_days_are_spread_apart_rather_than_bunched() {
    let w = wp(keys(&["a", "", "", "b", "", "", ""]), keys(&["a", "b"]), Vec::new(), 100, true);
    let c: Vec<usize> = w.iter().filter(|d| d.kind == DayKind::Cardio).map(|d| d.weekday).collect();
    assert_eq!(c.len(), 3);
    assert!(c.windows(2).all(|p| p[1] - p[0] >= 2));
}
#[test]
fn what_does_not_fit_becomes_an_easy_finisher_on_an_upper_day_never_after_legs() {
    let w = std_plan(150, true);
    let lower = ["lower-a", "lower-b"];
    let f: Vec<_> = w.iter().filter(|d| d.kind == DayKind::Lift && d.cardio_minutes > 0).collect();
    assert!(!f.is_empty());
    assert!(f.iter().all(|d| !lower.contains(&d.day_key.as_deref().unwrap()) && (plan::MIN_FINISHER..=plan::MAX_FINISHER).contains(&d.cardio_minutes)));
    assert!(w.iter().filter(|d| d.day_key.as_deref().is_some_and(|k| lower.contains(&k))).all(|d| d.cardio_minutes == 0));
}
#[test]
fn the_week_never_plans_more_than_the_target() {
    for t in [30, 60, 90, 150, 200, 300] { assert!(std_plan(t, true).iter().map(|d| d.cardio_minutes).sum::<i32>() <= t, "target {t}"); }
}
#[test]
fn a_slot_naming_a_day_the_program_no_longer_has_is_not_a_lifting_day() {
    let w = wp(keys(&["gone", "lower-a", "", "upper-b", "lower-b", "", ""]), keys(&["upper-a", "lower-a", "upper-b", "lower-b"]), keys(&["lower-a", "lower-b"]), 150, true);
    assert_ne!(w[0].kind, DayKind::Lift);
}
#[test]
fn the_same_inputs_always_give_the_same_week() { assert_eq!(std_plan(150, true), std_plan(150, true)); }
#[test]
fn a_missed_cardio_day_rolls_into_the_ones_left() {
    let w = std_plan(150, false);
    let days: Vec<usize> = w.iter().filter(|d| d.kind == DayKind::Cardio).map(|d| d.weekday).collect();
    let planned = w.iter().find(|d| d.kind == DayKind::Cardio).unwrap().cardio_minutes;
    let last = *days.last().unwrap();
    let before: i32 = w.iter().filter(|d| d.weekday < last).map(|d| d.cardio_minutes).sum();
    assert_eq!(plan::minutes_today(&w, last, 150, before, false), planned);
    assert_eq!(plan::minutes_today(&w, last, 150, 0, false), plan::MAX_SESSION);
}
#[test]
fn a_rolled_session_never_asks_for_more_than_the_week_still_owes() {
    let w = std_plan(150, false);
    let last = w.iter().rev().find(|d| d.kind == DayKind::Cardio).unwrap().weekday;
    assert_eq!(plan::minutes_today(&w, last, 150, 130, false), 20);
}
#[test]
fn a_week_at_its_target_asks_for_nothing_more() {
    let w = std_plan(150, true);
    let day = w.iter().find(|d| d.kind == DayKind::Cardio).unwrap().weekday;
    assert_eq!(plan::minutes_today(&w, day, 150, 150, false), 0);
}
#[test]
fn cardio_already_done_today_is_not_asked_for_twice() {
    let w = std_plan(150, true);
    let day = w.iter().find(|d| d.kind == DayKind::Cardio).unwrap().weekday;
    assert_eq!(plan::minutes_today(&w, day, 150, 20, true), 0);
}
#[test]
fn a_rest_day_asks_for_nothing() {
    let w = std_plan(150, true);
    let rest = w.iter().find(|d| d.kind == DayKind::Rest).unwrap().weekday;
    assert_eq!(plan::minutes_today(&w, rest, 150, 0, false), 0);
}
