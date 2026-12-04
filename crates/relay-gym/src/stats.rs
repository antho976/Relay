//! Profile's figures (RS_SPEC 6, stage 7): the lifetime totals, the streak in weeks, the month of
//! consistency against the plan, strength per lift over a window, volume per week, sets per muscle
//! against their range, how close to failure sets are taken, body weight as a seven-day average
//! and its trend, a composition reading, and how far a lift at the heaviest pair is from the gear
//! advice's line. Pure: the store hands the rows in (`avex::profile`), "today" is passed in.
//!
//! Ported from the Kotlin app where it had the rule (`ProfileRepository.currentStreakWeeks`,
//! `ProfileReadings.weightReading` and `windowReading`); the rest is new (RS_SPEC 6 says what the
//! Kotlin app worked out and never drew).

use crate::coach::GearThresholds;
use crate::e1rm::epley;
use crate::gear::LOAD_EPS_LB;
use crate::library::MuscleGroup;
use jiff::civil::Date;
use jiff::ToSpan;

/// One finished, tracked workout as the figures read it.
#[derive(Debug, Clone, PartialEq)]
pub struct Workout {
    pub id: i64,
    pub date: Date,
    pub volume_lb: f64,
    /// Working sets (warm-ups left out).
    pub sets: u32,
    pub records: u32,
    /// A deload workout (`session_type` = deload).
    pub deload: bool,
}

/// The Monday of `d`'s week (Avex RS's weeks start on Monday, as ISO weeks do).
pub fn monday(d: Date) -> Date {
    d.checked_sub((d.weekday().to_monday_zero_offset() as i64).days()).unwrap_or(d)
}

fn days(d: Date, n: i64) -> Date {
    d.checked_add(n.days()).unwrap_or(d)
}

/// The lifetime figures and what this week (Monday to today) added to them.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Lifetime {
    pub volume_lb: f64,
    /// Lifted in the 30 days up to today, today included.
    pub volume_30d: f64,
    pub workouts: u32,
    pub workouts_week: u32,
    pub sets: u32,
    pub sets_week: u32,
    pub records: u32,
    pub records_week: u32,
    /// The first workout's date.
    pub first: Option<Date>,
}

pub fn lifetime(ws: &[Workout], today: Date) -> Lifetime {
    let (week, month) = (monday(today), days(today, -29));
    let mut l = Lifetime::default();
    for w in ws.iter().filter(|w| w.date <= today) {
        l.volume_lb += w.volume_lb;
        l.workouts += 1;
        l.sets += w.sets;
        l.records += w.records;
        if w.date >= month {
            l.volume_30d += w.volume_lb;
        }
        if w.date >= week {
            l.workouts_week += 1;
            l.sets_week += w.sets;
            l.records_week += w.records;
        }
        l.first = Some(l.first.map_or(w.date, |f| f.min(w.date)));
    }
    l
}

/// The streak in weeks: the current run of weeks with a workout, ending this week or last (Kotlin
/// `currentStreakWeeks`), and the longest run ever (which Kotlin worked out in days and never drew).
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Streak {
    pub current: u32,
    pub best: u32,
}

pub fn streak_weeks(dates: &[Date], today: Date) -> Streak {
    streak_weeks_off(dates, today, &|_| false)
}

/// [`streak_weeks`] with breaks: a week `off` says was a holiday (by its Monday) and that holds no
/// workout neither counts nor breaks the run.
pub fn streak_weeks_off(dates: &[Date], today: Date, off: &dyn Fn(Date) -> bool) -> Streak {
    let mut weeks: Vec<Date> = dates.iter().filter(|d| **d <= today).map(|d| monday(*d)).collect();
    weeks.sort();
    weeks.dedup();
    // Every week strictly between `a` and `b` was off.
    let bridged = |a: Date, b: Date| {
        let mut w = days(a, 7);
        while w < b {
            if !off(w) { return false; }
            w = days(w, 7);
        }
        true
    };
    let (mut best, mut run, mut prev) = (0u32, 0u32, None::<Date>);
    for w in &weeks {
        run = if prev.is_some_and(|p| bridged(p, *w)) { run + 1 } else { 1 };
        best = best.max(run);
        prev = Some(*w);
    }
    // This week can still be trained: the run holds through last week.
    let this = monday(today);
    let current = match weeks.last() {
        Some(l) if *l == this || bridged(*l, this) => run,
        _ => 0,
    };
    Streak { current, best }
}

/// One day of the consistency month.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum DayMark {
    /// Before the month's first day, filling its first week from Monday.
    Outside,
    /// A workout that day (the first one's id), deload or not.
    Trained(i64),
    Deload(i64),
    /// A planned day gone by without a workout.
    Missed,
    /// A day of a holiday the owner set, with no workout: neither missed nor planned.
    Holiday,
    /// Not a planned day (or before the plan began).
    Rest,
    /// Today, planned and not trained yet, or a day still to come.
    Ahead,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Month {
    pub first: Date,
    /// From the Monday on or before the 1st, one per day, to the month's last day.
    pub cells: Vec<DayMark>,
    /// Planned days gone by this month (today's counts once trained), and those trained.
    pub planned: u32,
    pub hit: u32,
}

impl Month {
    /// The share of planned days trained, in whole percent; `None` with none planned yet.
    pub fn on_plan_pct(&self) -> Option<u32> {
        (self.planned > 0).then(|| ((self.hit as f64 / self.planned as f64) * 100.0).round() as u32)
    }
}

/// The month holding `first` (any day of it) against the plan's weekdays (`plan`, Monday first).
/// Days before `since` (the program's start) are never missed.
pub fn consistency(first: Date, plan: [bool; 7], ws: &[Workout], today: Date, since: Option<Date>) -> Month {
    consistency_off(first, plan, ws, today, since, &|_| false)
}

/// [`consistency`] with holidays: a day `off` says is one is [`DayMark::Holiday`] when nothing was
/// done, and is off the plan either way, so a trip never reads as missed.
pub fn consistency_off(first: Date, plan: [bool; 7], ws: &[Workout], today: Date, since: Option<Date>, off: &dyn Fn(Date) -> bool) -> Month {
    let first = first.first_of_month();
    let lead = first.weekday().to_monday_zero_offset() as usize;
    let mut cells = vec![DayMark::Outside; lead];
    let (mut planned, mut hit) = (0, 0);
    let mut d = first;
    while d.month() == first.month() && d.year() == first.year() {
        let on = ws.iter().filter(|w| w.date == d).min_by_key(|w| w.id);
        let away = off(d);
        let is_plan = plan[d.weekday().to_monday_zero_offset() as usize] && since.is_none_or(|s| d >= s) && !away;
        let mark = match on {
            Some(w) if w.deload => DayMark::Deload(w.id),
            Some(w) => DayMark::Trained(w.id),
            None if away => DayMark::Holiday,
            None if d >= today => DayMark::Ahead,
            None if is_plan => DayMark::Missed,
            None => DayMark::Rest,
        };
        if is_plan && (d < today || on.is_some()) {
            planned += 1;
            if on.is_some() {
                hit += 1;
            }
        }
        cells.push(mark);
        d = days(d, 1);
    }
    Month { first, cells, planned, hit }
}

/// The windows Progress reads over.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Window {
    W4,
    #[default]
    W12,
    M6,
    All,
}

impl Window {
    pub const ALL: [Window; 4] = [Window::W4, Window::W12, Window::M6, Window::All];
    pub fn label(self) -> &'static str {
        match self { Window::W4 => "4W", Window::W12 => "12W", Window::M6 => "6M", Window::All => "All" }
    }
    /// The words after a change: "in 12 weeks".
    pub fn words(self) -> &'static str {
        match self { Window::W4 => "in 4 weeks", Window::W12 => "in 12 weeks", Window::M6 => "in 6 months", Window::All => "all time" }
    }
    /// The Mondays of the window's weeks, oldest first, the last being this week's. "All" starts
    /// at the first workout's week (at most two years of weeks).
    pub fn weeks(self, today: Date, first: Option<Date>) -> Vec<Date> {
        let this = monday(today);
        let n = match self {
            Window::W4 => 4,
            Window::W12 => 12,
            Window::M6 => 26,
            Window::All => first.map_or(1, |f| ((this - monday(f)).get_days() / 7 + 1).clamp(1, 104) as i64),
        };
        (0..n).rev().map(|i| days(this, -7 * i)).collect()
    }
}

/// A working set as the strength and effort figures read it.
#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct WorkSet {
    /// Total pounds as stored (one dumbbell for a dumbbell lift); `None`: bodyweight.
    pub weight_lb: Option<f64>,
    pub reps: i32,
    pub rpe: Option<f64>,
    pub to_failure: bool,
}

impl WorkSet {
    /// Reps it could have done more (10 − RPE, rounded; to failure is 0); `None` without effort.
    pub fn reps_left(&self) -> Option<i32> {
        if self.to_failure {
            return Some(0);
        }
        self.rpe.map(|r| (10.0 - r).round().max(0.0) as i32)
    }
}

/// One finished workout's working sets of one lift.
#[derive(Debug, Clone, PartialEq)]
pub struct Bout {
    pub session: i64,
    pub date: Date,
    pub sets: Vec<WorkSet>,
}

/// What a lift's strength is read as.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Measure {
    /// The estimated max (Epley over the working sets).
    EstMax,
    /// Its load cannot move (a dumbbell lift at the heaviest pair owned): the reps at that load.
    RepsAt(f64),
    /// A bodyweight lift: the most reps.
    Reps,
}

/// How a lift is read: bodyweight by reps; a dumbbell lift whose heaviest set is at the heaviest
/// pair owned by the reps at that pair; everything else by its estimated max.
pub fn measure_of(bodyweight: bool, dumbbell: bool, bouts: &[Bout], heaviest_pair: Option<f64>) -> Measure {
    if bodyweight || bouts.iter().flat_map(|b| &b.sets).all(|s| s.weight_lb.is_none()) {
        return Measure::Reps;
    }
    let top = bouts.iter().flat_map(|b| &b.sets).filter_map(|s| s.weight_lb).fold(0.0, f64::max);
    match heaviest_pair {
        Some(p) if dumbbell && top >= p - LOAD_EPS_LB => Measure::RepsAt(p),
        _ => Measure::EstMax,
    }
}

/// The figure one workout gives under a measure; `None` when it holds no set that counts.
pub fn bout_figure(b: &Bout, m: Measure) -> Option<f64> {
    let it = b.sets.iter().filter(|s| s.reps > 0);
    match m {
        Measure::EstMax => it.filter_map(|s| s.weight_lb.map(|w| epley(w, s.reps))).reduce(f64::max),
        Measure::RepsAt(p) => it.filter(|s| s.weight_lb.is_some_and(|w| (w - p).abs() < LOAD_EPS_LB)).map(|s| s.reps as f64).reduce(f64::max),
        Measure::Reps => it.map(|s| s.reps as f64).reduce(f64::max),
    }
}

/// A lift over a window: its measure, the best figure each week (`None`: not trained that week),
/// the newest figure and its change over the window.
#[derive(Debug, Clone, PartialEq)]
pub struct LiftTrend {
    pub measure: Measure,
    pub weekly: Vec<Option<f64>>,
    pub now: Option<f64>,
    /// The newest week's figure minus the oldest week's in the window; `None` under two weeks.
    pub change: Option<f64>,
}

pub fn lift_trend(bouts: &[Bout], m: Measure, weeks: &[Date]) -> LiftTrend {
    let weekly: Vec<Option<f64>> = weeks
        .iter()
        .map(|w| {
            let end = days(*w, 7);
            bouts.iter().filter(|b| b.date >= *w && b.date < end).filter_map(|b| bout_figure(b, m)).reduce(f64::max)
        })
        .collect();
    let got: Vec<f64> = weekly.iter().flatten().copied().collect();
    let change = (got.len() >= 2).then(|| got[got.len() - 1] - got[0]);
    LiftTrend { measure: m, now: got.last().copied(), weekly, change }
}

/// Lifted each week over the window, with deload weeks marked.
#[derive(Debug, Clone, PartialEq)]
pub struct WeekVolume {
    pub monday: Date,
    pub volume_lb: f64,
    pub deload: bool,
}

pub fn weekly_volume(ws: &[Workout], weeks: &[Date]) -> Vec<WeekVolume> {
    weeks
        .iter()
        .map(|m| {
            let end = days(*m, 7);
            let inw = ws.iter().filter(|w| w.date >= *m && w.date < end);
            let (mut v, mut deload) = (0.0, false);
            for w in inw {
                v += w.volume_lb;
                deload |= w.deload;
            }
            WeekVolume { monday: *m, volume_lb: v, deload }
        })
        .collect()
}

/// The groups the sets-per-muscle rows show, their muscles, and the range of weekly working sets
/// the volume model keeps each in: from about half its ceiling to its ceiling (`volume::weekly_cap`,
/// the biggest member's for one-muscle groups, the two arms' together). Rear delts count with back;
/// core and calves are not shown (their work is not what the program builds round).
pub const MUSCLE_GROUPS: [(&str, &[MuscleGroup], u32, u32); 5] = [
    ("Back", &[MuscleGroup::Back, MuscleGroup::RearDelts], 10, 20),
    ("Chest", &[MuscleGroup::Chest], 10, 18),
    ("Legs", &[MuscleGroup::Quads, MuscleGroup::Hamstrings, MuscleGroup::Glutes], 10, 18),
    ("Shoulders", &[MuscleGroup::Shoulders], 5, 10),
    ("Arms", &[MuscleGroup::Biceps, MuscleGroup::Triceps], 6, 16),
];

#[derive(Debug, Clone, PartialEq)]
pub struct MuscleBand {
    pub name: &'static str,
    pub sets: u32,
    pub low: u32,
    pub high: u32,
}

impl MuscleBand {
    /// Sets under the range (0 when in or over it).
    pub fn under(&self) -> u32 { self.low.saturating_sub(self.sets) }
    pub fn over(&self) -> u32 { self.sets.saturating_sub(self.high) }
}

/// This week's working sets per muscle (`sets`), as the groups above.
pub fn muscle_bands(sets: &[(MuscleGroup, u32)]) -> Vec<MuscleBand> {
    MUSCLE_GROUPS
        .iter()
        .map(|(name, ms, low, high)| MuscleBand {
            name,
            sets: sets.iter().filter(|(m, _)| ms.contains(m)).map(|(_, n)| *n).sum(),
            low: *low,
            high: *high,
        })
        .collect()
}

/// How close to failure sets were taken: sets by reps left (0, 1, 2, 3, 4 or more), the sets with
/// no effort logged, and the average RPE (to failure read as 10).
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Effort {
    pub by_left: [u32; 5],
    pub unrated: u32,
    pub total: u32,
    pub avg_rpe: Option<f64>,
}

impl Effort {
    pub fn rated(&self) -> u32 { self.total - self.unrated }
    /// Each bucket's share of the rated sets, in whole percent.
    pub fn shares(&self) -> [u32; 5] {
        let r = self.rated().max(1) as f64;
        self.by_left.map(|n| (n as f64 / r * 100.0).round() as u32)
    }
}

pub fn effort<'a>(sets: impl IntoIterator<Item = &'a WorkSet>) -> Effort {
    let mut e = Effort::default();
    let (mut sum, mut n) = (0.0, 0u32);
    for s in sets {
        e.total += 1;
        match s.reps_left() {
            Some(l) => {
                e.by_left[(l as usize).min(4)] += 1;
                sum += if s.to_failure { 10.0 } else { s.rpe.unwrap_or(10.0) };
                n += 1;
            }
            None => e.unrated += 1,
        }
    }
    e.avg_rpe = (n > 0).then(|| sum / n as f64);
    e
}

/// Weeks, counting back from the newest, whose average effort sits within half a point of the
/// newest's: "steady for 5 weeks". Weeks with no rated set are skipped over.
pub fn steady_weeks(weekly_rpe: &[Option<f64>]) -> u32 {
    let got: Vec<f64> = weekly_rpe.iter().flatten().copied().collect();
    let Some(last) = got.last() else { return 0 };
    got.iter().rev().take_while(|v| (*v - last).abs() <= 0.5).count() as u32
}

/// Body weight as its seven-day average (Kotlin `weightReading`): every weigh-in in the week up to
/// the latest one; the change is that average against the seven-day average a month before, or
/// against the first weigh-in when the log is younger than a month; the line is each weigh-in's
/// seven-day average over the 90 days up to the latest.
#[derive(Debug, Clone, PartialEq)]
pub struct WeightReading {
    pub avg_lb: f64,
    pub change: Option<(f64, Since)>,
    pub series: Vec<(Date, f64)>,
    pub latest: Date,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Since {
    /// "in 30 days".
    Month,
    /// Since the first weigh-in, on this date.
    First(Date),
}

/// `entries`: (date, pounds), any order. `None` with none.
pub fn weight_reading(entries: &[(Date, f64)]) -> Option<WeightReading> {
    let mut e = entries.to_vec();
    e.sort_by_key(|x| x.0);
    let (last, _) = *e.last()?;
    let avg_ending = |t: Date| {
        let w: Vec<f64> = e.iter().filter(|(d, _)| *d >= days(t, -6) && *d <= t).map(|x| x.1).collect();
        w.iter().sum::<f64>() / w.len().max(1) as f64
    };
    let avg = avg_ending(last);
    let reference = e.iter().rev().find(|(d, _)| *d <= days(last, -30)).map(|x| x.0);
    let change = match reference {
        Some(r) => Some((avg - avg_ending(r), Since::Month)),
        None if e.len() >= 2 && e[0].0 < days(last, -6) => Some((avg - e[0].1, Since::First(e[0].0))),
        None => None,
    };
    let series = e.iter().filter(|(d, _)| *d >= days(last, -90)).map(|(d, _)| (*d, avg_ending(*d))).collect();
    Some(WeightReading { avg_lb: avg, change, series, latest: last })
}

/// A composition reading over the last 30 days of its log (Kotlin `windowReading`): the latest
/// value and the change since the first reading inside the window, or across the whole log when
/// the window holds only one. `None` with no reading; the change is `None` with one.
#[derive(Debug, Clone, PartialEq)]
pub struct MetricReading {
    pub latest: f64,
    pub change: Option<f64>,
    pub at: Date,
}

pub fn metric_reading(entries: &[(Date, f64)]) -> Option<MetricReading> {
    let mut e = entries.to_vec();
    e.sort_by_key(|x| x.0);
    let (at, latest) = *e.last()?;
    let cut = days(at, -30);
    let inw: Vec<&(Date, f64)> = e.iter().filter(|(d, _)| *d >= cut).collect();
    let from = if inw.len() >= 2 { inw[0].1 } else { e[0].1 };
    Some(MetricReading { latest, change: (e.len() >= 2).then_some(latest - from), at })
}

/// How far a lift at the heaviest pair is from the gear advice's line: the best reps the newest
/// workout there reached (reps done plus reps left on its best set), against `outgrown_reps`, and
/// how many workouts running have had every set reach it.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Outgrown {
    pub reached: i32,
    pub line: i32,
    pub running: usize,
    pub needed: usize,
}

impl Outgrown {
    pub fn is_outgrown(&self) -> bool { self.running >= self.needed }
}

/// `bouts` newest last, at the pair `lb`.
pub fn outgrown(bouts: &[Bout], lb: f64, t: &GearThresholds) -> Option<Outgrown> {
    let at = |b: &Bout| -> Vec<WorkSet> { b.sets.iter().filter(|s| s.weight_lb.is_some_and(|w| (w - lb).abs() < LOAD_EPS_LB)).copied().collect() };
    let could = |s: &WorkSet| s.reps + s.reps_left().unwrap_or(0);
    let last = bouts.iter().rev().map(at).find(|s| !s.is_empty())?;
    let reached = last.iter().map(could).max().unwrap_or(0);
    let running = bouts
        .iter()
        .rev()
        .map(at)
        .filter(|s| !s.is_empty())
        .take_while(|s| s.iter().all(|x| x.reps_left().is_some() && could(x) >= t.outgrown_reps))
        .count();
    Some(Outgrown { reached, line: t.outgrown_reps, running, needed: t.outgrown_workouts })
}

/// A progress photo as the gallery reads it.
#[derive(Debug, Clone, PartialEq)]
pub struct Photo {
    pub id: i64,
    pub file_name: String,
    pub taken_at: i64,
    pub date: Date,
    /// `FRONT`, `SIDE`, `BACK` (Kotlin's `PhotoPose` names), or empty.
    pub pose: String,
    pub weight_lb: Option<f64>,
}

pub const POSES: [&str; 3] = ["FRONT", "SIDE", "BACK"];

/// Then and now (Kotlin `thenAndNow`): the first and last photo of the front pose when it has two,
/// else of the pose with the most (two or more), else of all; how far apart in words, and the
/// weight between them when both carry one. `None` under two photos.
#[derive(Debug, Clone, PartialEq)]
pub struct ThenAndNow {
    pub then: Photo,
    pub now: Photo,
    pub pose: Option<&'static str>,
    pub apart: String,
    pub weight_change_lb: Option<f64>,
}

pub fn then_and_now(photos: &[Photo]) -> Option<ThenAndNow> {
    if photos.len() < 2 {
        return None;
    }
    let count = |p: &str| photos.iter().filter(|x| x.pose == p).count();
    let pose = if count("FRONT") >= 2 {
        Some("FRONT")
    } else {
        POSES.iter().copied().filter(|p| count(p) >= 2).max_by_key(|p| (count(p), std::cmp::Reverse(POSES.iter().position(|x| x == p))))
    };
    let mut set: Vec<&Photo> = photos.iter().filter(|x| pose.is_none_or(|p| x.pose == p)).collect();
    set.sort_by_key(|x| (x.taken_at, x.id));
    let (then, now) = ((*set.first()?).clone(), (*set.last()?).clone());
    if then.id == now.id {
        return None;
    }
    let span = then.date.until((jiff::Unit::Month, now.date)).map(|s| s.get_months()).unwrap_or(0);
    let d = (now.date - then.date).get_days();
    let apart = match (span, d) {
        (m, _) if m >= 1 => format!("{m} month{} apart", if m == 1 { "" } else { "s" }),
        (_, d) if d >= 1 => format!("{d} day{} apart", if d == 1 { "" } else { "s" }),
        _ => "Same day".to_string(),
    };
    let weight_change_lb = then.weight_lb.zip(now.weight_lb).map(|(a, b)| b - a);
    Some(ThenAndNow { then, now, pose, apart, weight_change_lb })
}

/// One month of the gallery (Kotlin `galleryByMonth`): its front, side and back (the latest of
/// each), topped up to three with the newest others, and how many the month holds; newest month
/// first. `all` keeps every photo of the month, posed ones first.
#[derive(Debug, Clone, PartialEq)]
pub struct GalleryMonth {
    pub year: i16,
    pub month: i8,
    pub tiles: Vec<Photo>,
    pub count: usize,
}

pub fn gallery_by_month(photos: &[Photo], all: bool) -> Vec<GalleryMonth> {
    let mut keys: Vec<(i16, i8)> = photos.iter().map(|p| (p.date.year(), p.date.month())).collect();
    keys.sort_by(|a, b| b.cmp(a));
    keys.dedup();
    keys.into_iter()
        .map(|(y, m)| {
            let mut newest: Vec<&Photo> = photos.iter().filter(|p| p.date.year() == y && p.date.month() == m).collect();
            newest.sort_by_key(|p| std::cmp::Reverse((p.taken_at, p.id)));
            let posed: Vec<&Photo> = POSES.iter().filter_map(|pose| newest.iter().copied().find(|p| p.pose == *pose)).collect();
            let rest = newest.iter().copied().filter(|p| !posed.iter().any(|q| q.id == p.id));
            let tiles: Vec<Photo> = posed.iter().copied().chain(rest).take(if all { usize::MAX } else { 3 }).cloned().collect();
            GalleryMonth { year: y, month: m, tiles, count: newest.len() }
        })
        .collect()
}

#[cfg(test)]
mod tests;
