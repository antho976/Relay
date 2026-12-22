use super::*;
use crate::week::{plus_days, DAY_MS};
use jiff::civil::date;

const TUE: Date = date(2026, 12, 1);

fn tz() -> TimeZone {
    TimeZone::get("America/Toronto").unwrap()
}
fn at(d: Date, h: f64) -> i64 {
    start_of_day_ms(d, &tz()) + (h * HOUR_MS as f64) as i64
}
fn all() -> Access {
    Access { available: true, granted: Kind::ALL.to_vec() }
}

#[test]
fn the_shells_access_reads() {
    assert_eq!(Access::parse(""), Access::default());
    assert_eq!(Access::parse("none"), Access::default());
    assert_eq!(Access::parse("ok"), Access { available: true, granted: vec![] });
    assert_eq!(Access::parse("ok,steps,sleep,bogus,sleep"), Access { available: true, granted: vec![Kind::Sleep, Kind::Steps] });
}

#[test]
fn nothing_is_asked_unavailable_ungranted_in_the_background_or_within_three_hours() {
    let now = at(TUE, 9.0);
    assert!(request(&[], &Access::default(), true, now, &tz()).is_empty());
    assert!(request(&[], &Access { available: true, granted: vec![] }, true, now, &tz()).is_empty());
    assert!(request(&[], &all(), false, now, &tz()).is_empty());
    let fresh: Vec<(Kind, i64)> = Kind::ALL.iter().map(|k| (*k, now - 2 * HOUR_MS)).collect();
    assert!(request(&fresh, &all(), true, now, &tz()).is_empty());
}

#[test]
fn the_first_read_reaches_45_days_and_a_later_one_overlaps_two() {
    let now = at(TUE, 9.0);
    let r = request(&[], &Access { available: true, granted: vec![Kind::Steps, Kind::Sleep] }, true, now, &tz());
    assert_eq!(r.len(), 2);
    let first = plus_days(TUE, -FIRST_READ_DAYS);
    assert_eq!(r[0], Read { kind: Kind::Sleep, from: first, from_ms: start_of_day_ms(first, &tz()) - NIGHT_REACH_MS, to_ms: now });
    assert_eq!(r[1], Read { kind: Kind::Steps, from: first, from_ms: start_of_day_ms(first, &tz()), to_ms: now });
    // Read yesterday evening: from two days before that.
    let last = vec![(Kind::Steps, at(plus_days(TUE, -1), 20.0)), (Kind::Sleep, at(plus_days(TUE, -1), 20.0))];
    let r = request(&last, &Access { available: true, granted: vec![Kind::Steps, Kind::Sleep] }, true, now, &tz());
    assert_eq!(r[1].from, plus_days(TUE, -3));
    // A kind read 2 hours ago rides along with one that is due when it is past half the interval.
    let last = vec![(Kind::Steps, now - 4 * HOUR_MS), (Kind::Sleep, now - 2 * HOUR_MS), (Kind::Hrv, now - HOUR_MS)];
    let r = request(&last, &Access { available: true, granted: vec![Kind::Sleep, Kind::Hrv, Kind::Steps] }, true, now, &tz());
    assert_eq!(r.iter().map(|r| r.kind).collect::<Vec<_>>(), vec![Kind::Sleep, Kind::Steps]);
    // A clock that went backwards (a read "in the future") reads again from the first window.
    let r = request(&[(Kind::Steps, now + DAY_MS)], &Access { available: true, granted: vec![Kind::Steps] }, true, now, &tz());
    assert_eq!(r[0].from, first);
    assert_eq!(encode_request(&r), format!("steps\t{}\t{now}\n", r[0].from_ms));
}

fn done(k: Kind, from: Date) -> String {
    format!("done\t{}\t{}\t{}\n", k.code(), start_of_day_ms(from, &tz()) - if k == Kind::Sleep { NIGHT_REACH_MS } else { 0 }, at(TUE, 9.0))
}

fn reading(r: &Rows, k: Kind, d: Date) -> Option<f64> {
    r.readings.iter().find(|x| x.kind == k && x.date == d).map(|x| x.value)
}

#[test]
fn a_night_belongs_to_the_morning_it_ends_split_nights_add_naps_do_not_and_two_sources_count_once() {
    let mon = plus_days(TUE, -1);
    let text = [
        // Sunday night into Monday: 23:00 to 06:30, split by the watch at 03:00.
        format!("sleep\t{}\t{}\tcom.sec.android.app.shealth\n", at(plus_days(mon, -1), 23.0), at(mon, 3.0)),
        format!("sleep\t{}\t{}\tcom.sec.android.app.shealth\n", at(mon, 3.25), at(mon, 6.5)),
        // A Monday nap at 14:00 for 40 minutes: not the night.
        format!("sleep\t{}\t{}\tcom.sec.android.app.shealth\n", at(mon, 14.0), at(mon, 14.0 + 40.0 / 60.0)),
        // Monday night into Tuesday, recorded by the watch (22:30 to 06:00) and the phone (23:00 to 06:15).
        format!("sleep\t{}\t{}\tcom.sec.android.app.shealth\n", at(mon, 22.5), at(TUE, 6.0)),
        format!("sleep\t{}\t{}\tcom.google.android.apps.fitness\n", at(mon, 23.0), at(TUE, 6.25)),
        // A corrupt one (ends before it starts) and a forgotten wearable (three days).
        format!("sleep\t{}\t{}\tx\n", at(TUE, 5.0), at(TUE, 4.0)),
        format!("sleep\t{}\t{}\tx\n", at(plus_days(TUE, -5), 0.0), at(plus_days(TUE, -2), 0.0)),
        "sleep\tnot a number\t1\tx\n".to_string(),
        done(Kind::Sleep, plus_days(TUE, -10)),
    ].concat();
    let r = rows(&parse(&text), &tz());
    assert_eq!(reading(&r, Kind::Sleep, mon), Some(4.0 * 60.0 + 3.25 * 60.0), "the split night, the 15 minutes awake not counted, no nap");
    assert_eq!(reading(&r, Kind::Sleep, TUE), Some(7.75 * 60.0), "22:30 to 06:15 once, not two nights summed");
    // The three-day span is capped at 16 hours from its start and lands on the date that ends.
    assert_eq!(reading(&r, Kind::Sleep, plus_days(TUE, -5)), Some(16.0 * 60.0));
    assert_eq!(r.readings.iter().filter(|x| x.kind == Kind::Sleep).count(), 3, "a day with nothing has no row");
    assert_eq!(r.replaces, vec![(Kind::Sleep, plus_days(TUE, -10))]);
}

#[test]
fn a_night_before_the_reads_first_date_is_not_half_written() {
    let first = plus_days(TUE, -2);
    let text = [
        // Ends on the day before the first date: outside, dropped.
        format!("sleep\t{}\t{}\tx\n", at(plus_days(first, -2), 23.0), at(plus_days(first, -1), 7.0)),
        format!("sleep\t{}\t{}\tx\n", at(plus_days(first, -1), 23.0), at(first, 7.0)),
        done(Kind::Sleep, first),
    ].concat();
    let r = rows(&parse(&text), &tz());
    assert_eq!(r.readings.len(), 1);
    assert_eq!(r.readings[0].date, first);
}

#[test]
fn heart_rate_and_hrv_average_their_day_and_drop_what_cannot_be() {
    let text = [
        format!("resting_hr\t{}\t52\n", at(TUE, 6.0)),
        format!("resting_hr\t{}\t55\n", at(TUE, 7.0)),
        format!("resting_hr\t{}\t0\n", at(TUE, 8.0)),
        format!("resting_hr\t{}\t300\n", at(TUE, 8.0)),
        format!("hrv\t{}\t60\n", at(TUE, 6.0)),
        format!("hrv\t{}\t900\n", at(TUE, 6.0)),
        format!("hrv\t{}\t-3\n", at(TUE, 6.0)),
        done(Kind::RestingHr, plus_days(TUE, -3)),
        done(Kind::Hrv, plus_days(TUE, -3)),
    ].concat();
    let r = rows(&parse(&text), &tz());
    assert_eq!(reading(&r, Kind::RestingHr, TUE), Some(53.5));
    assert_eq!(r.readings.iter().find(|x| x.kind == Kind::RestingHr).unwrap().at, at(TUE, 7.0));
    assert_eq!(reading(&r, Kind::Hrv, TUE), Some(60.0));
}

#[test]
fn records_of_a_kind_that_failed_or_was_not_read_are_not_written() {
    let text = [
        format!("resting_hr\t{}\t52\n", at(TUE, 6.0)),
        format!("steps\t{}\t9000\n", start_of_day_ms(TUE, &tz())),
        "fail\tsteps\tSecurityException\n".to_string(),
    ].concat();
    let a = parse(&text);
    assert_eq!(a.failed, vec![(Kind::Steps, "SecurityException".to_string())]);
    let r = rows(&a, &tz());
    assert!(r.readings.is_empty() && r.read.is_empty() && r.replaces.is_empty());
}

#[test]
fn steps_are_the_days_aggregate_and_a_missing_day_is_absent() {
    let text = [
        format!("steps\t{}\t12000\n", start_of_day_ms(plus_days(TUE, -2), &tz())),
        format!("steps\t{}\t3000\n", start_of_day_ms(TUE, &tz())),
        done(Kind::Steps, plus_days(TUE, -2)),
    ].concat();
    let r = rows(&parse(&text), &tz());
    assert_eq!(reading(&r, Kind::Steps, plus_days(TUE, -2)), Some(12000.0));
    assert_eq!(reading(&r, Kind::Steps, plus_days(TUE, -1)), None);
    assert_eq!(r.readings.iter().find(|x| x.date == TUE).unwrap().at, start_of_day_ms(TUE, &tz()));
}

#[test]
fn a_weigh_in_is_the_dates_latest_in_pounds() {
    let text = [
        format!("weight\t{}\t78.0\tw1\n", at(TUE, 7.0)),
        format!("weight\t{}\t77.5\tw2\n", at(TUE, 8.0)),
        format!("weight\t{}\t0\tw3\n", at(TUE, 9.0)),
        format!("weight\t{}\t77.0\tw4\n", at(plus_days(TUE, -1), 7.0)),
        done(Kind::Weight, plus_days(TUE, -3)),
    ].concat();
    let r = rows(&parse(&text), &tz());
    assert_eq!(r.weights, vec![
        Weigh { date: plus_days(TUE, -1), lb: 169.8, at: at(plus_days(TUE, -1), 7.0) },
        Weigh { date: TUE, lb: 170.9, at: at(TUE, 8.0) },
    ]);
}

#[test]
fn a_recorded_walk_comes_in_once_strength_and_short_ones_do_not() {
    let text = [
        // Samsung Health's walk, and the same walk again from a second source (shorter).
        format!("exercise\t{}\t{}\t79\tsh-1\tcom.sec.android.app.shealth\tWalk\n", at(TUE, 7.0), at(TUE, 7.75)),
        format!("exercise\t{}\t{}\t79\tfit-9\tcom.google.android.apps.fitness\t\n", at(TUE, 7.05), at(TUE, 7.7)),
        // A run later the same day: its own session.
        format!("exercise\t{}\t{}\t56\tsh-2\tcom.sec.android.app.shealth\t\n", at(TUE, 18.0), at(TUE, 18.5)),
        // The gym workout the watch recorded as strength training, and a 2-minute accidental start.
        format!("exercise\t{}\t{}\t70\tsh-3\tcom.sec.android.app.shealth\t\n", at(TUE, 19.0), at(TUE, 20.0)),
        format!("exercise\t{}\t{}\t79\tsh-4\tcom.sec.android.app.shealth\t\n", at(TUE, 21.0), at(TUE, 21.0 + 2.0 / 60.0)),
        done(Kind::Exercise, plus_days(TUE, -3)),
    ].concat();
    let r = rows(&parse(&text), &tz());
    assert_eq!(r.sessions.iter().map(|s| (s.id.as_str(), s.kind, s.minutes)).collect::<Vec<_>>(), vec![("sh-1", "walk", 45), ("sh-2", "run", 30)]);
    assert_eq!(cardio_kind(9), Some("cycle"));
    assert_eq!(cardio_kind(70), None);
}

struct Lcg(u64);
impl Lcg {
    fn next_int(&mut self, n: i32) -> i32 {
        self.0 = self.0.wrapping_mul(6_364_136_223_846_793_005).wrapping_add(1_442_695_040_888_963_407);
        ((self.0 >> 33) % n as u64) as i32
    }
}

/// Generated record sets: whatever the order and duplication, the rows are the same, every sleep
/// value is at most 16 hours, and every row lies inside its read.
#[test]
fn generated_record_sets_give_the_same_rows_in_any_order() {
    let mut rng = Lcg(7);
    for round in 0..40 {
        let mut lines = Vec::new();
        for _ in 0..30 {
            let day = plus_days(TUE, -(rng.next_int(20) as i64));
            let start = at(day, rng.next_int(24) as f64 + rng.next_int(60) as f64 / 60.0);
            let len = (rng.next_int(11 * 60) as i64 + 1) * 60_000;
            match rng.next_int(4) {
                0 => lines.push(format!("sleep\t{start}\t{}\to\n", start + len)),
                1 => lines.push(format!("resting_hr\t{start}\t{}\n", 40 + rng.next_int(40))),
                2 => lines.push(format!("hrv\t{start}\t{}\n", 20 + rng.next_int(100))),
                _ => lines.push(format!("steps\t{}\t{}\n", start_of_day_ms(day, &tz()), rng.next_int(20000))),
            }
        }
        for k in [Kind::Sleep, Kind::RestingHr, Kind::Hrv, Kind::Steps] {
            lines.push(done(k, plus_days(TUE, -10)));
        }
        let a = rows(&parse(&lines.concat()), &tz());
        // Steps per day are summed whatever the order; duplicated lines double them, so shuffle only.
        let mut shuffled = lines.clone();
        for i in (1..shuffled.len()).rev() {
            shuffled.swap(i, rng.next_int(i as i32 + 1) as usize);
        }
        let mut b = rows(&parse(&shuffled.concat()), &tz());
        let mut ar = a.readings.clone();
        ar.sort_by_key(|r| (r.date, r.kind));
        b.readings.sort_by_key(|r| (r.date, r.kind));
        assert_eq!(ar.len(), b.readings.len(), "round {round}");
        for (x, y) in ar.iter().zip(&b.readings) {
            assert_eq!((x.date, x.kind, x.at), (y.date, y.kind, y.at), "round {round}");
            assert!((x.value - y.value).abs() < 0.11, "round {round}: {x:?} {y:?}");
        }
        for r in &ar {
            assert!(r.date >= plus_days(TUE, -10), "round {round}: {r:?}");
            if r.kind == Kind::Sleep { assert!(r.value > 0.0 && r.value <= 16.0 * 60.0, "{r:?}"); }
        }
    }
}

#[test]
fn the_snap_and_the_watch_week_read_the_rows() {
    let mut v = Vec::new();
    for i in 0..14 {
        let d = plus_days(TUE, -i);
        let recent = i < 7;
        v.push(DayReading { date: d, kind: Kind::Sleep, value: if recent { 420.0 } else { 400.0 }, at: at(d, 7.0) });
        v.push(DayReading { date: d, kind: Kind::Hrv, value: if recent { 52.0 } else { 50.0 }, at: at(d, 7.0) });
        if recent { v.push(DayReading { date: d, kind: Kind::RestingHr, value: 56.0, at: at(d, 7.0) }); }
    }
    let w = watch_week(&v, TUE);
    assert_eq!(w.sleep, Some((420.0, Some(20.0))));
    assert_eq!(w.resting_hr, Some((56.0, None)));
    assert!((w.hrv.unwrap().1.unwrap() - 4.0).abs() < 1e-9);
    assert_eq!((w.steps, w.nights), (None, 7));
    assert!(watch_week(&[], TUE).is_empty());
    let s = snap(&v);
    assert_eq!((s.sleep_nights.len(), s.resting_hr.len(), s.hrv.len(), s.daily_steps.len()), (14, 7, 14, 0));
    assert!(s.sleep_nights.contains(&(at(TUE, 7.0), 420)));
}
