// Ported from the Kotlin ProfileReadingsTest and BodyweightAuditTest (the rules they hold), with the
// figures Avex RS adds (the streak's best, the strength measures, effort, outgrown) tested here.

use super::*;
use jiff::civil::date;

fn w(id: i64, d: Date, vol: f64, deload: bool) -> Workout {
    Workout { id, date: d, volume_lb: vol, sets: 10, records: (id % 2) as u32, deload }
}

/// Kotlin's test plan: Thursday and Sunday are rest, every other day is planned.
const PLAN: [bool; 7] = [true, true, true, false, true, true, false];

#[test]
fn the_month_grid_marks_each_day() {
    let today = date(2026, 10, 21);
    let ws = [w(1, date(2026, 10, 2), 1.0, false), w(2, date(2026, 10, 12), 1.0, true)];
    let m = consistency(date(2026, 10, 9), PLAN, &ws, today, None);
    // October 2026 opens on a Thursday: three cells before it.
    assert_eq!(&m.cells[..3], &[DayMark::Outside; 3]);
    let day = |n: usize| m.cells[2 + n];
    assert_eq!(day(1), DayMark::Rest);
    assert_eq!(day(2), DayMark::Trained(1));
    assert_eq!(day(5), DayMark::Missed);
    assert_eq!(day(12), DayMark::Deload(2));
    assert_eq!(day(21), DayMark::Ahead, "today, planned, not trained yet");
    assert_eq!(day(22), DayMark::Ahead);
    assert_eq!(m.cells.len(), 3 + 31);
}

#[test]
fn the_consistency_line_counts_planned_days() {
    let today = date(2026, 10, 8);
    let ws: Vec<Workout> = [2, 3, 5, 6, 7].iter().map(|d| w(*d, date(2026, 10, *d as i8), 1.0, false)).collect();
    let m = consistency(today, PLAN, &ws, today, None);
    assert_eq!((m.hit, m.planned, m.on_plan_pct()), (5, 5, Some(100)));
    let sep = consistency(date(2026, 9, 1), PLAN, &ws, today, None);
    assert_eq!((sep.hit, sep.planned), (0, 22));
    // Before the program began nothing is missed.
    let late = consistency(date(2026, 9, 1), PLAN, &ws, today, Some(date(2026, 9, 28)));
    assert_eq!((late.hit, late.planned), (0, 3));
    assert_eq!(late.cells[1], DayMark::Rest, "Sep 1 is before the plan");
    // Today counts once trained.
    let wed = date(2026, 10, 7);
    let on = consistency(wed, PLAN, &[w(9, wed, 1.0, false)], wed, None);
    assert_eq!((on.hit, on.planned), (1, 5));
    assert_eq!(consistency(today, [false; 7], &[], today, None).on_plan_pct(), None);
}

#[test]
fn the_streak_counts_weeks_ending_this_week_or_last() {
    let today = date(2026, 11, 25); // a Wednesday
    assert_eq!(streak_weeks(&[], today), Streak { current: 0, best: 0 });
    // Three weeks running up to last week, a gap, then two before it.
    let ds = [date(2026, 10, 13), date(2026, 10, 20), date(2026, 11, 3), date(2026, 11, 4), date(2026, 11, 10), date(2026, 11, 17)];
    assert_eq!(streak_weeks(&ds, today), Streak { current: 3, best: 3 });
    let mut more = ds.to_vec();
    more.push(date(2026, 11, 23));
    assert_eq!(streak_weeks(&more, today), Streak { current: 4, best: 4 });
    // Nothing last week or this one: the run is over, the best stays.
    assert_eq!(streak_weeks(&ds, date(2026, 12, 2)), Streak { current: 0, best: 3 });
    // A workout after today (a pinned clock) does not count.
    assert_eq!(streak_weeks(&[date(2026, 12, 9)], today), Streak { current: 0, best: 0 });
}

#[test]
fn lifetime_counts_all_and_this_week() {
    let today = date(2026, 11, 25);
    let ws = [w(1, date(2026, 6, 14), 1000.0, false), w(2, date(2026, 11, 2), 500.0, false), w(3, date(2026, 11, 23), 700.0, false)];
    let l = lifetime(&ws, today);
    assert_eq!((l.volume_lb, l.volume_30d, l.workouts, l.workouts_week, l.sets, l.sets_week), (2200.0, 1200.0, 3, 1, 30, 10));
    assert_eq!((l.records, l.records_week, l.first), (2, 1, Some(date(2026, 6, 14))));
    assert_eq!(lifetime(&[], today), Lifetime::default());
}

fn s(w: f64, r: i32, rpe: Option<f64>) -> WorkSet {
    WorkSet { weight_lb: Some(w), reps: r, rpe, to_failure: false }
}

fn bout(id: i64, d: Date, sets: &[WorkSet]) -> Bout {
    Bout { session: id, date: d, sets: sets.to_vec() }
}

#[test]
fn a_lift_is_read_by_its_max_or_by_reps_at_a_load_that_cannot_move() {
    let b = [bout(1, date(2026, 11, 2), &[s(10.0, 12, None)]), bout(2, date(2026, 11, 9), &[s(20.0, 10, None), s(20.0, 9, None)])];
    assert_eq!(measure_of(false, true, &b, Some(20.0)), Measure::RepsAt(20.0));
    assert_eq!(measure_of(false, true, &b, Some(25.0)), Measure::EstMax, "a heavier pair is owned");
    assert_eq!(measure_of(false, false, &b, Some(20.0)), Measure::EstMax, "the stack moves by plates");
    assert_eq!(measure_of(true, false, &b, None), Measure::Reps);
    assert_eq!(bout_figure(&b[1], Measure::RepsAt(20.0)), Some(10.0));
    assert_eq!(bout_figure(&b[0], Measure::RepsAt(20.0)), None);
    assert!((bout_figure(&b[1], Measure::EstMax).unwrap() - 20.0 * (1.0 + 10.0 / 30.0)).abs() < 1e-9);
}

#[test]
fn a_trend_takes_the_best_each_week_and_its_change() {
    let today = date(2026, 11, 25);
    let weeks = Window::W4.weeks(today, None);
    assert_eq!(weeks, [date(2026, 11, 2), date(2026, 11, 9), date(2026, 11, 16), date(2026, 11, 23)]);
    let b = [
        bout(1, date(2026, 10, 30), &[s(20.0, 20, None)]), // before the window
        bout(2, date(2026, 11, 3), &[s(20.0, 10, None)]),
        bout(3, date(2026, 11, 5), &[s(20.0, 12, None)]),
        bout(4, date(2026, 11, 24), &[s(20.0, 14, None)]),
    ];
    let t = lift_trend(&b, Measure::RepsAt(20.0), &weeks);
    assert_eq!(t.weekly, [Some(12.0), None, None, Some(14.0)]);
    assert_eq!((t.now, t.change), (Some(14.0), Some(2.0)));
    let one = lift_trend(&b[3..], Measure::RepsAt(20.0), &weeks);
    assert_eq!((one.now, one.change), (Some(14.0), None));
    assert_eq!(Window::All.weeks(today, Some(date(2026, 11, 20))).len(), 2);
    assert_eq!(Window::All.weeks(today, None).len(), 1);
    assert_eq!(Window::M6.weeks(today, None).len(), 26);
}

#[test]
fn volume_per_week_marks_deloads() {
    let weeks = Window::W4.weeks(date(2026, 11, 25), None);
    let ws = [w(1, date(2026, 11, 3), 100.0, false), w(2, date(2026, 11, 4), 50.0, false), w(3, date(2026, 11, 10), 40.0, true)];
    let v = weekly_volume(&ws, &weeks);
    assert_eq!(v.iter().map(|x| (x.volume_lb, x.deload)).collect::<Vec<_>>(), [(150.0, false), (40.0, true), (0.0, false), (0.0, false)]);
}

#[test]
fn sets_per_muscle_group_against_their_range() {
    use MuscleGroup::*;
    let b = muscle_bands(&[(Back, 10), (RearDelts, 3), (Biceps, 2), (Triceps, 3), (Chest, 20), (Core, 9)]);
    assert_eq!(b.iter().map(|m| (m.name, m.sets)).collect::<Vec<_>>(), [("Back", 13), ("Chest", 20), ("Legs", 0), ("Shoulders", 0), ("Arms", 5)]);
    assert_eq!((b[4].under(), b[1].over(), b[0].under()), (1, 2, 0));
}

#[test]
fn effort_buckets_reps_left_and_counts_the_unrated() {
    let sets = [
        s(20.0, 10, Some(10.0)),
        s(20.0, 10, Some(9.0)),
        s(20.0, 10, Some(8.0)),
        s(20.0, 10, Some(8.5)), // 1.5 left rounds to 2
        s(20.0, 10, Some(6.0)),
        s(20.0, 10, None),
        WorkSet { to_failure: true, ..s(20.0, 10, None) },
    ];
    let e = effort(&sets);
    assert_eq!((e.by_left, e.unrated, e.total, e.rated()), ([2, 1, 2, 0, 1], 1, 7, 6));
    assert!((e.avg_rpe.unwrap() - (10.0 + 9.0 + 8.0 + 8.5 + 6.0 + 10.0) / 6.0).abs() < 1e-9);
    assert_eq!(e.shares(), [33, 17, 33, 0, 17]);
    assert_eq!(effort(&[]).avg_rpe, None);
    assert_eq!(steady_weeks(&[Some(7.0), Some(8.0), None, Some(8.2), Some(7.9)]), 3);
    assert_eq!(steady_weeks(&[None]), 0);
}

#[test]
fn weight_reads_as_its_seven_day_average_against_a_month_before() {
    let e: Vec<(Date, f64)> = (0..=40).map(|i| (date(2026, 9, 1).checked_add(jiff::Span::new().days(i)).unwrap(), 190.0 - i as f64 * 0.1)).collect();
    let r = weight_reading(&e).unwrap();
    // The last seven weigh-ins: 186.6 … 186.0, averaging 186.3, against 189.3 a month before.
    assert!((r.avg_lb - 186.3).abs() < 1e-9);
    let (d, since) = r.change.unwrap();
    assert!((d + 3.0).abs() < 1e-9);
    assert_eq!(since, Since::Month);
    assert_eq!(r.series.len(), 41);
    assert_eq!(weight_reading(&[]), None);
}

#[test]
fn a_young_log_compares_with_the_first_weigh_in() {
    let r = weight_reading(&[(date(2026, 9, 1), 182.0), (date(2026, 9, 8), 180.0)]).unwrap();
    assert_eq!(r.avg_lb, 180.0);
    assert_eq!(r.change, Some((-2.0, Since::First(date(2026, 9, 1)))));
    assert_eq!(weight_reading(&[(date(2026, 9, 1), 182.0), (date(2026, 9, 3), 180.0)]).unwrap().change, None);
}

#[test]
fn body_fat_moves_in_points() {
    let e = [(date(2026, 10, 1), 17.4), (date(2026, 10, 11), 17.0), (date(2026, 10, 21), 16.8)];
    let r = metric_reading(&e).unwrap();
    assert_eq!(r.latest, 16.8);
    assert!((r.change.unwrap() + 0.6).abs() < 1e-9);
    assert_eq!(metric_reading(&e[..1]).unwrap().change, None);
    assert_eq!(metric_reading(&[]), None);
}

#[test]
fn outgrown_reads_reps_plus_reps_left_at_the_pair() {
    let t = GearThresholds::default();
    let d = date(2026, 11, 2);
    let b = [
        bout(1, d, &[s(20.0, 13, Some(8.0)), s(20.0, 12, Some(8.0))]),
        bout(2, d, &[s(20.0, 18, Some(8.0)), s(20.0, 18, Some(8.0))]),
        bout(3, d, &[s(10.0, 30, None)]),
        bout(4, d, &[s(20.0, 15, Some(8.0)), s(20.0, 14, None)]),
    ];
    let o = outgrown(&b, 20.0, &t).unwrap();
    assert_eq!(o, Outgrown { reached: 17, line: 20, running: 0, needed: 2 });
    let o = outgrown(&b[..2], 20.0, &t).unwrap();
    assert_eq!((o.reached, o.running, o.is_outgrown()), (20, 1, false));
    let two = [b[1].clone(), b[1].clone()];
    assert!(outgrown(&two, 20.0, &t).unwrap().is_outgrown());
    assert_eq!(outgrown(&b, 25.0, &t), None);
}

fn photo(id: i64, d: Date, pose: &str, lb: Option<f64>) -> Photo {
    Photo { id, file_name: format!("{id}.jpg"), taken_at: id, date: d, pose: pose.into(), weight_lb: lb }
}

#[test]
fn then_and_now_prefers_the_front_pose() {
    let p = [
        photo(1, date(2025, 3, 12), "FRONT", Some(191.2)),
        photo(2, date(2025, 3, 12), "SIDE", None),
        photo(3, date(2026, 1, 2), "SIDE", None),
        photo(4, date(2026, 10, 19), "FRONT", Some(182.4)),
    ];
    let t = then_and_now(&p).unwrap();
    assert_eq!((t.then.id, t.now.id, t.pose, t.apart.as_str()), (1, 4, Some("FRONT"), "19 months apart"));
    assert!((t.weight_change_lb.unwrap() + 8.8).abs() < 1e-9);
    assert_eq!(then_and_now(&p[..1]), None);
    let loose = [photo(1, date(2026, 10, 1), "", None), photo(2, date(2026, 10, 4), "", None)];
    assert_eq!(then_and_now(&loose).unwrap().apart, "3 days apart");
}

#[test]
fn the_gallery_runs_by_month_front_side_back() {
    let d = date(2026, 10, 3);
    let p = [
        Photo { taken_at: 30, ..photo(1, d, "BACK", None) },
        Photo { taken_at: 20, ..photo(2, date(2026, 10, 2), "FRONT", None) },
        Photo { taken_at: 40, ..photo(3, date(2026, 10, 4), "FRONT", None) },
        Photo { taken_at: 50, ..photo(4, date(2026, 10, 5), "", None) },
        Photo { taken_at: 10, ..photo(5, date(2026, 9, 3), "", None) },
    ];
    let m = gallery_by_month(&p, false);
    assert_eq!(m.iter().map(|x| (x.year, x.month)).collect::<Vec<_>>(), [(2026, 10), (2026, 9)]);
    assert_eq!(m[0].tiles.iter().map(|x| x.id).collect::<Vec<_>>(), [3, 1, 4]);
    assert_eq!(m[0].count, 4);
    assert_eq!(gallery_by_month(&p, true)[0].tiles.len(), 4);
}

#[test]
fn a_holiday_is_its_own_day_and_breaks_no_streak() {
    let today = date(2026, 12, 2);
    let away = |d: Date| (date(2026, 11, 9)..=date(2026, 11, 22)).contains(&d);
    // Workouts in the weeks of Oct 26, Nov 2, then away two weeks, then Nov 23 and Nov 30.
    let ds = [date(2026, 10, 27), date(2026, 11, 3), date(2026, 11, 24), date(2026, 12, 1)];
    assert_eq!(streak_weeks(&ds, today), Streak { current: 2, best: 2 });
    assert_eq!(streak_weeks_off(&ds, today, &|m| away(m) && away(days(m, 6))), Streak { current: 4, best: 4 }, "the trip neither counts nor breaks it");
    // The month: the trip's planned days are holidays, off the count.
    let m = consistency_off(date(2026, 11, 1), PLAN, &[], today, None, &away);
    let plain = consistency(date(2026, 11, 1), PLAN, &[], today, None);
    let lead = date(2026, 11, 1).weekday().to_monday_zero_offset() as usize;
    assert_eq!(m.cells[lead + 9], DayMark::Holiday, "Nov 10");
    assert_eq!(m.cells[lead + 14], DayMark::Holiday, "a rest day of the trip is a holiday too");
    let trip_plan_days = (9..=22).filter(|i| PLAN[date(2026, 11, *i as i8).weekday().to_monday_zero_offset() as usize]).count() as u32;
    assert_eq!(m.planned, plain.planned - trip_plan_days);
}
