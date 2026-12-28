//! One lift's page (Relay design 48, "profile--lift"): what it is and what it is loaded with, the
//! best set, the estimated max and the coach's next target; the last eight workouts as bars (reps
//! at the pair for a dumbbell lift at the heaviest pair, the estimated max otherwise); for a lift at
//! the heaviest pair, how far it is from the gear advice's line ("15 of 20") with the lesson; and
//! its last workouts with their reps left; its records with the day each was first reached (NEW
//! on one from the last 30 days); and what the coach has changed on it, with how each call ended.
//! Opened from Progress's rows, History's and a workout's "ALL-TIME TREND"; read by the store's
//! `lift_page`.

use crate::draw::WIDTH;
use crate::kit::Ctx;
use crate::open;
use crate::theme::{self as t, ty, upper};
use crate::today::{MONTHS, SHORT, weekday};
use relay_gym::avex::{LiftPage, Load};
use relay_gym::coach::GearThresholds;
use relay_gym::library::ExerciseUnit;
use relay_gym::stats::{self, Measure};
use relay_gym::units::trim_decimal;

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

#[derive(Default, Debug)]
pub struct Local {
    pub scroll: crate::ui::Scroll,
    pub id: String,
    /// The worker's answer (`None` until it lands; `Some(None)`: no such lift).
    pub page: Option<Option<Box<LiftPage>>>,
}

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    pub lesson: Option<String>,
}

/// How the page reads the lift.
pub fn measure(p: &LiftPage) -> Measure {
    stats::measure_of(p.unit == ExerciseUnit::Bodyweight, p.unit == ExerciseUnit::Dumbbell, &p.bouts, p.heaviest_pair)
}

/// A load in the lift's own words: pounds a dumbbell, plates on the stack.
pub fn load_words(p: &LiftPage, lb: Option<f64>) -> String {
    match (p.unit, lb) {
        (_, None) | (ExerciseUnit::Bodyweight, _) => "bodyweight".into(),
        (ExerciseUnit::Plates, Some(w)) => {
            let n = w / p.plate_lb;
            format!("{} plate{}", trim_decimal((n * 2.0).round() / 2.0), if (n - 1.0).abs() < 0.01 { "" } else { "s" })
        }
        (_, Some(w)) => format!("{} lb", trim_decimal(w)),
    }
}

/// The coach's next target's two lines: "15–20" with "reps", and "Same weight" / "Try 25 lb".
pub fn next_words(p: &LiftPage) -> Option<(String, String)> {
    let t = p.target.as_ref()?;
    let reps = t.range.clone().map(|r| r.replace('-', "–")).or(t.reps.map(|r| r.to_string()))?;
    let last = p.bouts.last().and_then(|b| b.sets.iter().filter_map(|s| s.weight_lb).reduce(f64::max));
    let load = match t.load {
        Some(Load::Lb(w)) => Some(w),
        Some(Load::Plates(n)) => Some(n * p.plate_lb),
        _ => None,
    };
    let under = match (load, last) {
        (Some(a), Some(b)) if (a - b).abs() < 0.01 => "Same weight".to_string(),
        (Some(a), _) => format!("Try {}", load_words(p, Some(a))),
        (None, _) => "Bodyweight".to_string(),
    };
    Some((reps, under))
}

/// "Sat 28 Nov".
fn day_words(d: jiff::civil::Date) -> String {
    format!("{} {} {}", SHORT[weekday(d)], d.day(), MONTHS[d.month() as usize - 1])
}

/// A workout's sets in one line: "20 lb × 15, 15, 14", or each load with its reps when they differ.
pub fn sets_line(p: &LiftPage, b: &stats::Bout) -> String {
    let loads: Vec<Option<f64>> = b.sets.iter().map(|s| s.weight_lb).collect();
    let reps: Vec<String> = b.sets.iter().map(|s| s.reps.to_string()).collect();
    if loads.windows(2).all(|w| w[0] == w[1]) {
        match loads.first().copied().flatten() {
            Some(lb) => format!("{} × {}", load_words(p, Some(lb)), reps.join(", ")),
            None => format!("{} reps", reps.join(", ")),
        }
    } else {
        b.sets.iter().map(|s| format!("{} × {}", load_words(p, s.weight_lb), s.reps)).collect::<Vec<_>>().join(", ")
    }
}

/// One of the lift's records: what it is, the set, and the day it was first reached.
#[derive(Clone, Debug, PartialEq)]
pub struct Record {
    pub label: &'static str,
    pub figure: String,
    pub date: jiff::civil::Date,
}

/// The lift's records over everything logged, each on the day it was first reached (a set that
/// only matches it later is not a new record): the heaviest set and the best estimated max for a
/// loaded lift, and the most reps in a set for any.
pub fn records(p: &LiftPage) -> Vec<Record> {
    let first_best = |f: &dyn Fn(&stats::WorkSet) -> Option<f64>| {
        let mut best: Option<(f64, jiff::civil::Date, &stats::WorkSet)> = None;
        for b in &p.bouts {
            for s in b.sets.iter().filter(|s| s.reps > 0) {
                if let Some(v) = f(s)
                    && best.is_none_or(|x| v > x.0 + 1e-9)
                {
                    best = Some((v, b.date, s));
                }
            }
        }
        best
    };
    let mut out = Vec::new();
    if let Some((_, date, s)) = first_best(&|s| s.weight_lb.filter(|w| *w > 0.0)) {
        out.push(Record { label: "Heaviest", figure: format!("{} × {}", load_words(p, s.weight_lb), s.reps), date });
    }
    if let Some((_, date, s)) = first_best(&|s| Some(s.reps as f64)) {
        let at = if s.weight_lb.is_some_and(|w| w > 0.0) { format!(" at {}", load_words(p, s.weight_lb)) } else { String::new() };
        out.push(Record { label: "Most reps", figure: format!("{} reps{at}", s.reps), date });
    }
    if let Some((v, date, _)) = first_best(&|s| s.weight_lb.filter(|w| *w > 0.0).map(|w| relay_gym::e1rm::epley(w, s.reps))) {
        out.push(Record { label: "Est. max", figure: format!("{} lb", v.round() as i64), date });
    }
    out
}

/// The coach's changes to this lift, newest first (the gear advice is the Gear page's).
pub fn calls<'a>(p: &LiftPage, coach: Option<&'a crate::today::CoachData>) -> Vec<&'a relay_gym::avex::CoachChange> {
    let Some(d) = coach else { return Vec::new() };
    let mut v: Vec<&relay_gym::avex::CoachChange> = Vec::new();
    for c in d.week.iter().flat_map(|w| &w.changes).chain(d.record.iter().flat_map(|w| &w.changes)) {
        if c.target_key == p.exercise_id && c.kind != "gear_advice" && !v.iter().any(|x| x.id == c.id) {
            v.push(c);
        }
    }
    v.sort_by_key(|c| std::cmp::Reverse(c.applied_at.unwrap_or(0)));
    v
}

/// The page. Returns its height. `coach`: what the coach has on record, for its calls on this lift.
pub fn page(cx: &mut Ctx, l: &mut Local, today: jiff::civil::Date, tz: &jiff::tz::TimeZone, coach: Option<&crate::today::CoachData>, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 30.0;
    let p = match &l.page {
        None => {
            cx.c.text("Reading the lift…", X, y, ty::b_m().color(t::MUTED));
            return y + 40.0;
        }
        Some(None) => {
            cx.c.text("This lift is gone from the history.", X, y, ty::b_m().color(t::MUTED));
            return y + 40.0;
        }
        Some(Some(p)) => p.clone(),
    };
    let m = measure(&p);
    let lab = ty::lab_m();
    let muscle = relay_gym::library::by_id(&p.exercise_id).map(|d| d.muscle.display_name()).unwrap_or("");
    let kind = match p.unit {
        ExerciseUnit::Dumbbell => "Dumbbell",
        ExerciseUnit::Plates => "Machine",
        ExerciseUnit::Weight => "Weight",
        ExerciseUnit::Bodyweight => "Bodyweight",
    };
    let top_lb = p.bouts.last().and_then(|b| b.sets.iter().filter_map(|s| s.weight_lb).reduce(f64::max));
    let mut parts = vec![muscle.to_string(), kind.to_string()];
    match (m, p.unit) {
        (Measure::RepsAt(pair), _) => parts.push(format!("{} lb pair", trim_decimal(pair))),
        (_, ExerciseUnit::Plates) => parts.push(load_words(&p, top_lb)),
        (_, ExerciseUnit::Dumbbell) => parts.push(format!("{} lb", top_lb.map(trim_decimal).unwrap_or_default())),
        _ => {}
    }
    parts.retain(|s| !s.is_empty() && s != " lb");
    cx.c.text(&upper(&parts.join(" · ")), X, y, lab);
    y += lab.lh() + 14.0;
    let title = open::ty::title().size_to(46.0);
    y += cx.c.para(&p.name, X, y, W, title, 2) + 26.0;

    // Best set, estimated max, the coach's next.
    let all: Vec<&stats::WorkSet> = p.bouts.iter().flat_map(|b| &b.sets).collect();
    let best = all.iter().copied().filter(|s| s.reps > 0).max_by(|a, b| {
        let f = |s: &stats::WorkSet| match m {
            Measure::RepsAt(pair) => if s.weight_lb.is_some_and(|w| (w - pair).abs() < 0.01) { s.reps as f64 } else { -1.0 },
            Measure::Reps => s.reps as f64,
            Measure::EstMax => relay_gym::e1rm::epley(s.weight_lb.unwrap_or(0.0), s.reps),
        };
        f(a).total_cmp(&f(b))
    });
    let fig = ty::display().size_to(40.0);
    let xs = [X, X + 91.0, X + 182.0];
    let b0 = match best {
        Some(s) => crate::profile::stat(cx.c, xs[0], y, "Best set", &s.reps.to_string(), "reps", Some((&format!("at {}", load_words(&p, s.weight_lb)), false, t::CAP)), fig),
        None => crate::profile::stat(cx.c, xs[0], y, "Best set", "0", "reps", None, fig.color(t::DIM)),
    };
    // A PR tag beside "Best set" when the last workout beat every one before it.
    if crate::profile::is_record(&p.bouts, m, jiff::civil::Date::MIN) {
        let lx = xs[0] + cx.c.measure(&upper("Best set"), lab) + 7.0;
        let (tw, th) = crate::kit::tag_size(cx.c, "PR");
        crate::kit::tag(cx.c, lx, y + (lab.lh() - th) / 2.0, "PR");
        cx.mark("tag:best-set", lx, y, tw, th);
    }
    let max = all.iter().filter_map(|s| s.weight_lb.map(|w| relay_gym::e1rm::epley(w, s.reps))).reduce(f64::max);
    let b1 = match max {
        Some(v) => crate::profile::stat(cx.c, xs[1], y, "Est. max", &format!("{}", v.round() as i64), "lb", None, fig),
        None => crate::profile::stat(cx.c, xs[1], y, "Est. max", "0", "lb", Some(("Bodyweight", false, t::CAP)), fig.color(t::DIM)),
    };
    let b2 = match next_words(&p) {
        Some((reps, under)) => crate::profile::stat(cx.c, xs[2], y, "Next · coach", &reps, "reps", Some((&under, false, t::CAP)), fig),
        None => crate::profile::stat(cx.c, xs[2], y, "Next · coach", "None", "", Some(("Not in the program", false, t::CAP)), fig.color(t::DIM)),
    };
    y = b0.max(b1).max(b2) + 40.0;

    // The last eight workouts as bars.
    let last: Vec<&stats::Bout> = p.bouts.iter().rev().take(8).collect::<Vec<_>>().into_iter().rev().collect();
    let hs = ty::lab_l().color(t::INK);
    let head = match m {
        Measure::RepsAt(pair) => format!("Reps at {} lb", trim_decimal(pair)),
        Measure::Reps => "Reps, best set".into(),
        Measure::EstMax => "Est. max, lb".into(),
    };
    cx.c.text(&upper(&head), X, y, hs);
    cx.c.text(&upper(&format!("Last {} workout{}", last.len(), if last.len() == 1 { "" } else { "s" })), X + W, y + 1.0, lab.right());
    y += hs.lh() + 40.0;
    let vals: Vec<f64> = last.iter().map(|b| stats::bout_figure(b, m).unwrap_or(0.0)).collect();
    let maxv = vals.iter().copied().fold(1.0, f64::max);
    let lo = if m == Measure::EstMax { vals.iter().copied().fold(f64::MAX, f64::min) * 0.8 } else { 0.0 };
    let bh = 60.0;
    let n = vals.len().max(1) as f32;
    let cw = (W - 16.0) / n;
    for (k, v) in vals.iter().enumerate() {
        let h = (bh * ((v - lo) / (maxv - lo).max(1e-6)) as f32).max(4.0);
        let x = X + 8.0 + cw * k as f32 + cw * 0.17;
        let bw = cw * 0.66;
        let lastb = k + 1 == vals.len();
        cx.c.rect(x, y + bh - h, bw, h, 3.0, if lastb { t::accent() } else { crate::profile::red_quiet() });
        cx.c.text(&format!("{}", v.round() as i64), x + bw / 2.0, y + bh - h - 18.0, ty::b_s().size_to(11.0).color(t::MUTED).center());
        if lastb {
            let d = last[k].date;
            cx.c.text(&format!("{} {}", d.day(), MONTHS[d.month() as usize - 1]), x + bw / 2.0, y + bh + 8.0, ty::b_s().size_to(11.0).color(t::MUTED).center());
        }
    }
    y += bh + 40.0;

    // At the heaviest pair: how far from the advice's line.
    if let Measure::RepsAt(pair) = m
        && let Some(o) = stats::outgrown(&p.bouts, pair, &GearThresholds::default())
    {
        cx.c.text(&upper("At your heaviest pair"), X, y, hs);
        cx.c.text(&upper(&format!("{} of {}", o.reached.min(o.line), o.line)), X + W, y + 1.0, lab.right());
        y += hs.lh() + 14.0;
        cx.c.rect(X, y, W, 4.0, 2.0, t::track());
        cx.c.rect(X, y, W * (o.reached as f32 / o.line as f32).min(1.0), 4.0, 2.0, t::accent());
        y += 4.0 + 14.0;
        let words = if o.is_outgrown() {
            format!("Outgrown: {} reps with room on every set, {} workouts running. The gear advice reads it next.", o.line, number(o.running))
        } else {
            format!(
                "Outgrown at {} reps with room on every set, {} workouts running. Until then the range widens.",
                o.line,
                number(o.needed)
            )
        };
        y += cx.c.para(&words, X, y, W, ty::b_l().size_to(16.0).color(t::MUTED), 3) + 12.0;
        if let Some(lsn) = relay_gym::academy::lesson(relay_gym::academy::GEAR_BUY) {
            let ls = ty::lab_m().color(t::accent());
            let w = crate::academy::link(cx.c, lsn.title, X, y, W, ls, false);
            cx.mark("lesson:buy-heavier", X, y - 12.0, w, ls.lh() + 24.0);
            if cx.tap(X, y - 12.0, w, ls.lh() + 24.0) {
                out.lesson = Some(lsn.id.to_string());
            }
            y += ls.lh();
        }
        y += 40.0;
    }

    // The last workouts, with the reps left on their last set.
    cx.c.text(&upper("Workouts"), X, y, hs);
    y += hs.lh() + 12.0;
    let rs = ty::h_s().size_to(20.0);
    for b in p.bouts.iter().rev().take(3) {
        let rh = 35.0;
        cx.c.text(&upper(&day_words(b.date)), X, y + (rh - lab.lh()) / 2.0, lab);
        cx.c.text_fit(&sets_line(&p, b), X + 96.0, y + (rh - rs.lh()) / 2.0, W - 96.0 - 64.0, rs);
        let left = b.sets.last().and_then(|s| s.reps_left()).map_or("No effort".to_string(), |n| format!("{n} left"));
        cx.c.text(&upper(&left), X + W, y + (rh - lab.lh()) / 2.0, lab.right());
        y += rh;
    }

    // Its records, each on the day it was first reached.
    let recs = records(&p);
    if !recs.is_empty() {
        y += 28.0;
        cx.c.text(&upper("Records"), X, y, hs);
        cx.c.text(&upper("All time"), X + W, y + 1.0, lab.right());
        y += hs.lh() + 12.0;
        let month_ago = today.checked_sub(jiff::Span::new().days(30)).unwrap_or(today);
        for r in &recs {
            let rh = 35.0;
            cx.c.text(&upper(r.label), X, y + (rh - lab.lh()) / 2.0, lab);
            let new = r.date > month_ago;
            let tag_w = if new { crate::kit::tag_size(cx.c, "New").0 + 8.0 } else { 0.0 };
            let fw = cx.c.text_fit(&r.figure, X + 96.0, y + (rh - rs.lh()) / 2.0, W - 96.0 - 78.0 - tag_w, rs);
            if new {
                crate::kit::tag(cx.c, X + 96.0 + fw + 8.0, y + (rh - crate::kit::tag_h()) / 2.0, "New");
            }
            let year = if r.date.year() == today.year() { String::new() } else { format!(" {}", r.date.year()) };
            cx.c.text(&upper(&format!("{} {}{year}", r.date.day(), MONTHS[r.date.month() as usize - 1])), X + W, y + (rh - lab.lh()) / 2.0, lab.right());
            cx.mark(format!("record:{}", r.label.to_lowercase()), X, y, W, rh);
            y += rh;
        }
    }

    // What the coach changed on it, with how each call ended.
    let calls = calls(&p, coach);
    if !calls.is_empty() {
        y += 28.0;
        cx.c.text(&upper("The coach on this lift"), X, y, hs);
        cx.c.text(&upper(&format!("{} call{}", calls.len(), if calls.len() == 1 { "" } else { "s" })), X + W, y + 1.0, lab.right());
        y += hs.lh() + 14.0;
        let (ts, ls) = (ty::t_m().size_to(15.5), ty::b_m().size_to(13.0).color(t::MUTED));
        for c in calls.iter().take(4) {
            let word = crate::coach::outcome_word(c);
            let ws = lab.right().color(if word == "Worked" { t::accent() } else { t::CAP });
            let ww = cx.c.text(&upper(word), X + W, y + (ts.lh() - lab.lh()) / 2.0, ws);
            let tw = W - ww - 12.0;
            // The lift's own page does not repeat its name: "Slower reps", not "DB Curl, slower reps".
            let title = crate::coach::row_title(c);
            let title = title.strip_prefix(&format!("{}, ", p.name)).map(capital).unwrap_or(title);
            y += cx.c.para(&title, X, y, tw, ts, 2) + 2.0;
            let when = c.applied_at.map(|a| {
                let d = crate::today::date_of(a, tz);
                format!("{} {} · ", d.day(), MONTHS[d.month() as usize - 1])
            });
            y += cx.c.para(&format!("{}{}", when.unwrap_or_default(), crate::coach::short_reading(c)), X, y, tw, ls, 2);
            cx.mark(format!("call:{}", c.id), X, y, W, 1.0);
            y += 16.0;
        }
    }
    y + 40.0
}

fn capital(s: &str) -> String {
    let mut c = s.chars();
    c.next().map(|f| f.to_uppercase().collect::<String>() + c.as_str()).unwrap_or_default()
}

fn number(n: usize) -> String {
    match n {
        1 => "one".into(),
        2 => "two".into(),
        3 => "three".into(),
        n => n.to_string(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use jiff::civil::date;

    fn set(lb: Option<f64>, reps: i32) -> stats::WorkSet {
        stats::WorkSet { weight_lb: lb, reps, rpe: None, to_failure: false }
    }

    fn lift(unit: ExerciseUnit, bouts: Vec<(jiff::civil::Date, Vec<stats::WorkSet>)>) -> LiftPage {
        LiftPage {
            exercise_id: "x".into(),
            name: "Lift".into(),
            unit,
            bouts: bouts.into_iter().enumerate().map(|(i, (date, sets))| stats::Bout { session: i as i64, date, sets }).collect(),
            heaviest_pair: None,
            plate_lb: 15.0,
            target: None,
        }
    }

    #[test]
    fn a_record_is_dated_the_day_it_was_first_reached() {
        let p = lift(ExerciseUnit::Dumbbell, vec![
            (date(2026, 10, 5), vec![set(Some(10.0), 12), set(Some(10.0), 15)]),
            (date(2026, 10, 12), vec![set(Some(20.0), 8), set(Some(10.0), 15)]),
            (date(2026, 11, 2), vec![set(Some(20.0), 8), set(Some(20.0), 10)]),
        ]);
        let r = records(&p);
        assert_eq!(r.iter().map(|x| x.label).collect::<Vec<_>>(), ["Heaviest", "Most reps", "Est. max"]);
        // 20 lb was first lifted on the 12th; matching it later is not a new record.
        assert_eq!((r[0].figure.as_str(), r[0].date), ("20 lb × 8", date(2026, 10, 12)));
        // 15 reps first on the 5th, again on the 12th.
        assert_eq!((r[1].figure.as_str(), r[1].date), ("15 reps at 10 lb", date(2026, 10, 5)));
        // 20 × 10 is the best estimated max: 20 × (1 + 10 / 30).
        assert_eq!((r[2].figure.as_str(), r[2].date), ("27 lb", date(2026, 11, 2)));
    }

    #[test]
    fn a_bodyweight_lift_has_only_its_reps_and_none_logged_has_none() {
        let p = lift(ExerciseUnit::Bodyweight, vec![(date(2026, 11, 2), vec![set(None, 12), set(None, 14)])]);
        let r = records(&p);
        assert_eq!(r.len(), 1);
        assert_eq!((r[0].label, r[0].figure.as_str()), ("Most reps", "14 reps"));
        assert!(records(&lift(ExerciseUnit::Dumbbell, Vec::new())).is_empty());
        assert!(calls(&p, None).is_empty());
    }
}
