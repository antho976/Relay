//! One lift's page (Relay design 48, "profile--lift"): what it is and what it is loaded with, the
//! best set, the estimated max and the coach's next target; the last eight workouts as bars (reps
//! at the pair for a dumbbell lift at the heaviest pair, the estimated max otherwise); for a lift at
//! the heaviest pair, how far it is from the gear advice's line ("15 of 20") with the lesson; and
//! its last workouts with their reps left. Opened from Progress's rows, History's and a workout's
//! "ALL-TIME TREND"; read by the store's `lift_page`.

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

/// The page. Returns its height.
pub fn page(cx: &mut Ctx, l: &mut Local, out: &mut Out) -> f32 {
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
        let (tw, th) = crate::profile::tag_size(cx.c, "PR");
        crate::profile::tag(cx.c, "PR", lx, y + (lab.lh() - th) / 2.0);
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
    y + 40.0
}

fn number(n: usize) -> String {
    match n {
        1 => "one".into(),
        2 => "two".into(),
        3 => "three".into(),
        n => n.to_string(),
    }
}
