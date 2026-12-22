// ── Parity with the Kotlin cardio rules ──────────────────────────────────────
//
// 2026-12-01: `cardio/parity_harness.kt` (its header lists every Kotlin file, compiled unchanged with
// kotlin-compiler-embeddable 2.4.21, and the three stubs) draws 500 generated cardio histories from
// the LCG below, draw for draw as `lines()` does here: up to 39 entries of every type (and a custom
// code), durations of 0 to 94 minutes, distances in km and in whole tenths of a mile, none or zero,
// every effort, rest reason, a stray sore flag, heart-rate zones (and "7", "x"), conditions (and
// blanks), up to two hours in the future, across 120 days, three time zones. Each prints:
//   K/C  every entry's pace (mi, km), speed, "m:ss", conditions round trip, and `compareCardioSession`
//   R    `cardioActivityRecords`
//   A    `cardioWeekAggregate` for this week and last
//   S    `cardioPaceSeries` and each `cardioPaceWindow` (12 weeks, miles)
//   T    `cardioWeekStreak`, `lastWeekToDateKm`, `recentCardioTypes`, `cardioBests` for five types
//   L    `ConditioningLoad.weekly`, `rampRate`, `describeWeek`, `interferencePenalty`, `zoneOf`
//   B    `AerobicBase.assess`, `paceTrend`, `restingHrTrend` with drawn resting heart rates
//   Z    `ConditioningProfile.maxHr`, `zoneFor`, `bandFor` 1 to 6, `refinedWith`
//   P    `ConditioningPlanner.planWeek` (every phase, sick or not), `weekTarget`, `healthFloorMinutes`
//   W    `WeekPlan.layout` over drawn schedules, lower-body days, targets and the hard switch, and
//        `minutesToday` for each weekday
//   D    `TodayDirective.withWeek` over four drawn answers each, with steady, interval and finisher
//        prescriptions and sequence mode's `DayByDay`
// The Rust lines were identical: 17,541 lines; see the counts in the test. The output is held by its
// FNV-1a hash and a few lines.

use super::base::{self, Trend};
use super::plan::{self, DayKind, PlanInputs, Prescription, Profile, Structure};
use super::*;
use crate::progression::BlockPhase;
use crate::week::directive::{with_week, DayByDay, Directive, Kind};
use crate::week::life::LifeState;
use crate::week::readiness::interference_penalty;
use crate::week::{monday_start_ms, DAY_MS, HOUR_MS};

struct R(i64);
impl R {
    fn n(&mut self, k: usize) -> usize {
        self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        ((self.0 as u64 >> 33) % k as u64) as usize
    }
}

const BASE: i64 = 1_767_571_200_000;
const TYPES: [&str; 13] = ["run", "walk", "treadmill", "cycle", "swim", "row", "hike", "elliptical", "hiit", "yoga", "rest", "other", "custom_ruck"];
const EFFORTS: [Option<&str>; 4] = [None, Some("easy"), Some("moderate"), Some("hard")];
const REASONS: [Option<&str>; 5] = [None, Some("planned"), Some("sore"), Some("sick"), Some("busy")];
const ZONES: [Option<&str>; 10] = [None, None, None, Some("1"), Some("2"), Some("3"), Some("4"), Some("5"), Some("7"), Some("x")];
const CONDS: [Option<&str>; 7] = [None, None, None, Some("hot"), Some("rain,wind"), Some(" "), Some("")];
const PHASES: [Option<BlockPhase>; 5] = [None, Some(BlockPhase::Accumulate), Some(BlockPhase::Intensify), Some(BlockPhase::Peak), Some(BlockPhase::Deload)];
const KINDS: [Kind; 4] = [Kind::Train, Kind::Rest, Kind::Cardio, Kind::Learn];

fn hx(d: f64) -> String { format!("{:x}", d.to_bits()) }
fn hxn(d: Option<f64>) -> String { d.map_or("null".into(), hx) }
fn o<T: std::fmt::Display>(x: Option<T>) -> String { x.map_or("null".into(), |v| v.to_string()) }
fn list<T: std::fmt::Display>(v: impl IntoIterator<Item = T>) -> String { format!("[{}]", v.into_iter().map(|x| x.to_string()).collect::<Vec<_>>().join(", ")) }
fn structure(s: Structure) -> &'static str { match s { Structure::Steady => "STEADY", Structure::Intervals => "INTERVALS" } }
fn rx(p: Option<&Prescription>) -> String {
    let Some(p) = p else { return "null".into() };
    format!("{}/{}/{}/{}/{}/{}/{}/{}/{}/{}/{}", p.minutes, p.zone, o(p.zone_band.map(|(a, b)| format!("{a}-{b}"))), p.effort_word, structure(p.structure),
        p.reason, p.serves, p.warm_up_minutes, p.cool_down_minutes, p.intervals, o(p.lesson_id.as_deref()))
}
fn trend(t: Trend) -> &'static str { match t { Trend::Improving => "IMPROVING", Trend::Holding => "HOLDING", Trend::Detraining => "DETRAINING", Trend::Unknown => "UNKNOWN" } }
fn kind_name(k: Kind) -> &'static str { match k { Kind::Train => "TRAIN", Kind::Rest => "REST", Kind::Cardio => "CARDIO", Kind::Learn => "LEARN" } }
fn day_kind(k: DayKind) -> &'static str { match k { DayKind::Lift => "LIFT", DayKind::Cardio => "CARDIO", DayKind::Rest => "REST" } }

pub(super) fn lines() -> Vec<String> {
    let mut out = Vec::new();
    for i in 0..500i64 {
        let mut r = R(i * 7919 + 3);
        let tz = TimeZone::fixed(jiff::tz::Offset::constant([0i8, -5, 9][r.n(3)]));
        let now = BASE + r.n(400) as i64 * DAY_MS + r.n(24) as i64 * HOUR_MS + r.n(60) as i64 * 60_000;
        let n = r.n(40);
        let entries: Vec<CardioEntry> = (0..n).map(|k| {
            let date = now - (r.n(2880) as i64 - 2) * HOUR_MS;
            let kind = TYPES[r.n(13)];
            let dur = if kind == "rest" { 0 } else if r.n(5) == 0 { r.n(3) as i32 } else { 5 + r.n(90) as i32 };
            let km = if r.n(4) == 0 { None } else if r.n(6) == 0 { Some(0.0) } else { Some((1 + r.n(200)) as f64 / 10.0 * if r.n(2) == 0 { 1.0 } else { 1.609344 }) };
            let effort = EFFORTS[r.n(4)];
            let reason = if kind == "rest" { REASONS[r.n(5)] } else if r.n(10) == 0 { Some("sore") } else { None };
            CardioEntry { id: k as i64 + 1, date, kind: kind.into(), duration_min: dur, distance_km: km, effort: effort.map(str::to_string),
                rest_reason: reason.map(str::to_string), hr_zone: ZONES[r.n(10)].map(str::to_string), conditions: CONDS[r.n(7)].map(str::to_string), ..Default::default() }
        }).collect();
        let snaps: Vec<CardioSnap> = entries.iter().map(CardioEntry::snap).collect();
        let tag = i.to_string();
        let today = date_of(now, &tz);
        let monday = monday_start_ms(now, &tz);
        for e in &entries {
            let c = compare_session(e, &entries);
            out.push(format!("K{tag} {} {} {} {} {} {}|{}", e.id, o(pace_sec_per_unit(e.duration_min, e.distance_km, true)), o(pace_sec_per_unit(e.duration_min, e.distance_km, false)),
                hxn(speed_per_hour(e.duration_min, e.distance_km, true)), o(pace_per_unit(e.duration_min, e.distance_km, true)),
                o(Condition::encode(&Condition::decode(e.conditions.as_deref()))),
                c.map_or("null".into(), |c| format!("{} {} {} {} {}", o(c.best_pace.map(|x| x.id)), c.is_pace_best, hxn(c.best_other_distance_km), c.is_distance_best, o(c.previous.map(|x| x.id))))));
        }
        out.push(format!("R{tag} {}", activity_records(&entries).iter().map(|x| format!("{},{},{},{}", x.kind, x.sessions, x.longest.id, x.fastest.id)).collect::<Vec<_>>().join(";")));
        for w in [monday, monday - 7 * DAY_MS] {
            let a = week_aggregate(&entries, w, &tz);
            out.push(format!("A{tag} {} {} {} {} {} {} {}", a.days, a.sessions, a.minutes, hx(a.distance_km), a.paced_minutes, list(a.per_day_minutes),
                a.minutes_by_type.iter().map(|(t, m)| format!("{}:{m}", t.code())).collect::<Vec<_>>().join(",")));
        }
        let today_start = start_of_day_ms(today, &tz);
        for s in pace_series(&entries) {
            let w = pace_window(&s, today_start, true, 12);
            out.push(format!("S{tag} {} {}|{}", s.kind, s.points.iter().map(|p| format!("{}/{}/{}", p.date_ms, p.duration_min, hx(p.distance_km))).collect::<Vec<_>>().join(","),
                w.map_or("null".into(), |w| format!("{} {} {} {} {}", w.all_time, w.speed, w.start_ms, w.end_ms, w.points.iter().map(|p| format!("{}/{}", p.0, hx(p.1))).collect::<Vec<_>>().join(",")))));
        }
        let mut t = format!("T{tag} {} {} {}", week_streak(&entries, &tz, today), hx(last_week_to_date_km(&entries, &tz, today)), list(recent_types(&entries, 3)));
        for code in ["run", "walk", "treadmill", "cycle", "swim"] {
            t.push_str(&format!(" {code}:{}", bests(&entries, code, &tz).map_or("null".into(), |b| format!("{},{},{},{}", o(b.fastest.map(|x| x.id)), o(b.longest.map(|x| x.id)), hx(b.best_week_km), o(b.best_week_start_ms)))));
        }
        out.push(t);
        out.push(format!("L{tag} {} {} {} {} {}", hx(plan::weekly_load(&snaps, now)), hxn(plan::ramp_rate(&snaps, now)), plan::describe_week(&snaps, now),
            interference_penalty(&snaps, now, &tz), list(snaps.iter().map(plan::zone_of))));
        let nr = r.n(30);
        let rhr: Vec<(i64, i32)> = (0..nr).map(|_| { let at = now - r.n(50) as i64 * DAY_MS; (at, 45 + r.n(20) as i32) }).collect();
        let b = base::assess(&entries, &rhr, now);
        out.push(format!("B{tag} {} {} {} {} {}", trend(b.trend), b.reading, b.confident, trend(base::pace_trend(&entries, now)), trend(base::resting_hr_trend(&rhr, now))));
        let max = [None, None, Some(180), Some(195)][r.n(4)];
        let age = [None, Some(30), Some(45), Some(62)][r.n(4)];
        let rest = [None, Some(50), Some(62)][r.n(3)];
        let profile = Profile { max_hr_override: max, age_years: age, resting_hr: rest };
        let bpm = 80 + r.n(120) as i32;
        let peak = 150 + r.n(100) as i32;
        let refined = profile.refined_with(peak, r.n(60) as i32);
        out.push(format!("Z{tag} {} {} {} {}", o(profile.max_hr()), o(profile.zone_for(bpm)), list((1..=6).map(|z| o(profile.band_for(z).map(|(a, b)| format!("{a}-{b}"))))), o(refined.max_hr())));
        let target = [0, 60, 150, 200, 300][r.n(5)];
        let ahead = r.n(6) as i32;
        let weekday = r.n(2) == 0;
        let phase = PHASES[r.n(5)];
        let life = LifeState { sick: r.n(6) == 0, ..Default::default() };
        let logged: Vec<CardioSnap> = snaps.iter().filter(|s| s.date >= monday).cloned().collect();
        let pw = plan::plan_week(&profile, target, &logged, now, ahead, weekday, phase, &life);
        let steps = r.n(200) as i32;
        out.push(format!("P{tag} {} {} {}", pw.iter().map(|p| rx(Some(p))).collect::<Vec<_>>().join(";"), plan::week_target(target, phase), plan::health_floor_minutes(&snaps, steps, now)));
        let keys = ["a", "b", "c", "d", "gone"];
        let schedule: Vec<String> = (0..7).map(|_| if r.n(3) == 0 { keys[r.n(5)].to_string() } else { String::new() }).collect();
        let bits = r.n(16);
        let lower: Vec<String> = ["a", "b", "c", "d"].iter().enumerate().filter(|(k, _)| (bits >> k) & 1 == 1).map(|(_, s)| s.to_string()).collect();
        let wt = [0, 10, 30, 60, 100, 150, 200, 300][r.n(8)];
        let hard = r.n(2) == 0;
        let week = plan::layout(&PlanInputs { schedule, valid_keys: ["a", "b", "c", "d"].map(str::to_string).to_vec(), lower_body_keys: lower, target_minutes: wt, allow_hard: hard });
        let mins: Vec<i32> = (0..7).map(|t| { let done = r.n(200) as i32; let today_done = r.n(4) == 0; plan::minutes_today(&week, t, wt, done, today_done) }).collect();
        out.push(format!("W{tag} {}|{}", week.iter().map(|d| format!("{}/{}/{}/{}/{}", d.weekday, day_kind(d.kind), o(d.day_key.as_deref()), d.cardio_minutes, d.hard)).collect::<Vec<_>>().join(","), list(mins)));
        for k in 0..4 {
            let kind = KINDS[r.n(4)];
            let day_key = (r.n(2) == 0).then(|| format!("d{k}"));
            let secondary = (r.n(3) == 0).then(|| format!("S{k}"));
            let lesson_id = (r.n(3) == 0).then(|| format!("l{k}"));
            let (rest_from_lifting, routine, lifting_done) = (r.n(2) == 0, r.n(2) == 0, r.n(4) == 0);
            let b = Directive { kind, headline: format!("H{k}"), reason: format!("R{k}"), day_key, secondary, sore_muscles: Default::default(), lesson_id,
                rest_from_lifting, routine, lifting_done, cardio: None };
            let planned = match r.n(4) {
                0 => None,
                1 => Some(plan::steady(&profile, 10 + r.n(50) as i32, phase)),
                2 => Some(plan::intervals(&profile, r.n(2) == 0)),
                _ => Some(plan::finisher(&profile, 10 + r.n(6) as i32)),
            };
            let session = r.n(2) == 0;
            let dbd = if r.n(2) == 0 { None } else {
                let (ly, room) = (r.n(2) == 0, r.n(2) == 0);
                let cardio = if r.n(2) == 0 { None } else { Some(plan::steady(&profile, 15 + r.n(40) as i32, phase)) };
                let name = if r.n(2) == 0 { None } else { Some(format!("N{k}")) };
                Some(DayByDay { lifted_yesterday: ly, week_has_room: room, cardio, next_day_name: name })
            };
            let d = with_week(b, planned.as_ref(), session, dbd.as_ref());
            out.push(format!("D{tag} {}|{}|{}|{}|{}|{}|{} {} {}|{}", kind_name(d.kind), d.headline, d.reason, o(d.day_key.as_deref()), o(d.secondary.as_deref()),
                o(d.lesson_id.as_deref()), d.rest_from_lifting, d.routine, d.lifting_done, rx(d.cardio.as_ref())));
        }
    }
    out
}

fn fnv1a(bytes: &[u8]) -> u64 { bytes.iter().fold(0xcbf2_9ce4_8422_2325, |h, b| (h ^ *b as u64).wrapping_mul(0x0100_0000_01b3)) }

#[test]
fn every_cardio_rule_matches_the_kotlin_app() {
    let lines = lines();
    if let Ok(path) = std::env::var("RELAY_GYM_CARDIO_PARITY_OUT") {
        std::fs::write(path, lines.join("\n") + "\n").unwrap();
    }
    assert_eq!(lines.len(), 17_541);
    let kotlin = [
        "W5 0/LIFT/a/0/false,1/CARDIO/null/29/true,2/LIFT/c/0/false,3/LIFT/b/0/false,4/LIFT/a/0/false,5/REST/null/0/false,6/REST/null/0/false|[0, 0, 0, 0, 0, 0, 0]",
        "D1 TRAIN|H1|R1|null|Then 34 min easy cardio.|l1|false true false|34/2/137-150/easy/STEADY/A deload week, so this stays genuinely easy./your aerobic base/0/0/0/engine.what_zone2_is",
        "B1 IMPROVING Your resting heart rate has come down. false UNKNOWN IMPROVING",
        "K0 2 393 244 402257c57c57c57b 6:33 rain,wind|null",
        "A0 1 1 65 403b5bdd76683c2a 65 [0, 65, 0, 0, 0, 0, 0] elliptical:65",
    ];
    for k in kotlin { assert!(lines.iter().any(|l| l == k), "no Rust line equals Kotlin's: {k}"); }
    // Of the 2,000 withWeek answers, 782 are cardio and 99 a lifting day with its finisher; the 500
    // weeks lay out 379 with cardio days, 160 with the hard session; the base reads 291 unknown, 109
    // holding, 50 improving, 50 slipping; 9,683 entries are compared.
    assert_eq!(fnv1a((lines.join("\n") + "\n").as_bytes()), 0x6944_dcaf_4f25_57a4);
}
