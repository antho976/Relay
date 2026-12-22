//! One finished workout's page (RS_SPEC 3.2), ported from the Kotlin `SessionDetailScreen`
//! (2026-10-21 "Open panel" design): the markers, the name with its PR tag and the body map, the
//! date and duration, the note, the figures with their arrows against the last workout of the same
//! day, heart rate (or the line that says the watch fills it), the four lenses with Bars / Line,
//! and each lift as a row that opens in place: its readings, note, per-set chart, sets, the late
//! effort keys and ALL-TIME TREND (the lift's page, `lift.rs`).
//!
//! Read-only apart from effort, as Kotlin: an opened lift's last working set takes or changes its
//! RPE ("Add effort" / "Change effort", the five reps-left keys), and the page is read again. The
//! share key is left out (share cards are out, RS_SPEC 9). Every read goes through the worker.

use std::collections::HashMap;

use jiff::civil::Date;
use jiff::tz::TimeZone;
use relay_gym::avex::{ExerciseDetail, LoggedSet, SessionDetail};
use relay_gym::library::ExerciseUnit;

use crate::draw::WIDTH;
use crate::kit::Ctx;
use crate::open::{self, ty};
use crate::store::{Cmd, SessionPage};
use crate::theme as t;
use crate::today;
use crate::ui::Scroll;

/// The four lenses (Kotlin `SessionMetric`; RPE reads "Effort").
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum Metric {
    #[default]
    Weight,
    Volume,
    Reps,
    Effort,
}

impl Metric {
    pub const ALL: [Metric; 4] = [Metric::Weight, Metric::Volume, Metric::Reps, Metric::Effort];
    pub fn word(self) -> &'static str {
        match self {
            Metric::Weight => "Weight",
            Metric::Volume => "Volume",
            Metric::Reps => "Reps",
            Metric::Effort => "Effort",
        }
    }
    /// Kotlin `metricHeading`.
    pub fn heading(self) -> &'static str {
        match self {
            Metric::Weight => "Top weight per exercise",
            Metric::Volume => "Volume per exercise · lb",
            Metric::Reps => "Reps per exercise",
            Metric::Effort => "Effort per exercise · avg RPE",
        }
    }
}

/// Where Back goes from the page.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum From {
    Train,
    History,
}

/// The page's own state.
#[derive(Debug)]
pub struct Local {
    pub id: i64,
    pub from: From,
    /// The worker's answer; `None` until it comes (nothing is drawn under the bar till then).
    pub page: Option<SessionPage>,
    pub metric: Metric,
    /// Line (true) or Bars, per lens.
    pub line: [bool; 4],
    /// Lifts opened or closed by a tap, by name (the first is open until it is closed).
    pub open: HashMap<String, bool>,
    /// The late effort keys shown, by set id.
    pub effort_open: Vec<i64>,
    /// The chart sheet of this lift (library id) is open.
    pub sheet: Option<String>,
    pub scroll: Scroll,
}

impl Local {
    pub fn new(id: i64, from: From) -> Local {
        Local {
            id,
            from,
            page: None,
            metric: Metric::Weight,
            line: [false; 4],
            open: HashMap::new(),
            effort_open: Vec::new(),
            sheet: None,
            scroll: Scroll::default(),
        }
    }

    pub fn detail(&self) -> Option<&SessionDetail> {
        self.page.as_ref().and_then(|p| p.detail.as_deref())
    }

    /// Is the `i`th lift open? The first opens by default.
    pub fn is_open(&self, i: usize, name: &str) -> bool {
        self.open.get(name).copied().unwrap_or(i == 0)
    }
}

#[derive(Default, Debug)]
pub struct Out {
    pub cmds: Vec<Cmd>,
    pub back: bool,
    /// ALL-TIME TREND: the lift's own page (`lift.rs`, stage 7).
    pub lift: Option<String>,
}

// Words

/// Kotlin `rpeLabel`: "8", "7.5", "8.2".
pub fn rpe_label(r: f64) -> String {
    if r % 1.0 == 0.0 { format!("{}", r as i64) } else { format!("{r:.1}") }
}

/// "4,220": thousands grouped.
pub fn grouped(n: i64) -> String {
    let s = n.abs().to_string();
    let mut out = String::new();
    for (i, ch) in s.chars().enumerate() {
        if i > 0 && (s.len() - i).is_multiple_of(3) {
            out.push(',');
        }
        out.push(ch);
    }
    if n < 0 { format!("-{out}") } else { out }
}

const LONG_DAYS: [&str; 7] = ["Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"];
const LONG_MONTHS: [&str; 12] = [
    "January", "February", "March", "April", "May", "June", "July", "August", "September", "October",
    "November", "December",
];

/// "Monday, 19 October · 48 min"; the year when it is not this one.
pub fn date_line(d: &SessionDetail, today: Date, tz: &TimeZone) -> String {
    let day = today::date_of(d.session.started_at, tz);
    let mut s = format!("{}, {} {}", LONG_DAYS[today::weekday(day)], day.day(), LONG_MONTHS[day.month() as usize - 1]);
    if day.year() != today.year() {
        s.push_str(&format!(" {}", day.year()));
    }
    if let Some(m) = d.duration_minutes.filter(|m| *m > 0) {
        s.push_str(&format!(" · {m} min"));
    }
    s
}

/// "HEAVY · FOCUS" (Kotlin `sessionTags`): the type's marker and an intensity other than normal.
/// The owner's own tags are out (RS_SPEC 9).
pub fn tags(d: &SessionDetail) -> String {
    let mut v: Vec<String> = Vec::new();
    if let Some(m) = crate::history::marker(&d.session.session_type) {
        v.push(m.to_string());
    }
    if !d.session.intensity.is_empty() && d.session.intensity != "normal" {
        v.push(d.session.intensity.clone());
    }
    v.join(" · ")
}

/// The figures' arrow (Kotlin `trendOf`): up, down or none against the last same-day workout.
pub fn trend(cur: f64, prev: Option<f64>) -> Option<std::cmp::Ordering> {
    let p = prev?;
    let eps = p * 0.001;
    Some(if cur > p + eps {
        std::cmp::Ordering::Greater
    } else if cur < p - eps {
        std::cmp::Ordering::Less
    } else {
        std::cmp::Ordering::Equal
    })
}

/// The figures: (value, label, arrow).
pub fn figures(d: &SessionDetail) -> Vec<(String, String, Option<std::cmp::Ordering>)> {
    let s = &d.session;
    let mut v = vec![
        (
            relay_gym::units::format_volume_compact(s.total_volume_lb, false),
            "Volume · lb".to_string(),
            trend(s.total_volume_lb, d.previous.as_ref().map(|p| p.total_volume_lb)),
        ),
        (
            s.set_count.to_string(),
            if s.set_count == 1 { "Set" } else { "Sets" }.to_string(),
            trend(s.set_count as f64, d.previous.as_ref().map(|p| p.set_count as f64)),
        ),
    ];
    if let Some(r) = d.avg_rpe {
        v.push((rpe_label(r), "Avg RPE".into(), None));
    }
    v.push((s.pr_count.to_string(), if s.pr_count == 1 { "PR" } else { "PRs" }.into(), None));
    v
}

fn unit(x: &ExerciseDetail) -> Option<ExerciseUnit> {
    ExerciseUnit::from_code(&x.logged.unit)
}

fn stack(x: &ExerciseDetail) -> bool {
    unit(x) == Some(ExerciseUnit::Plates)
}

fn total_reps(x: &ExerciseDetail) -> i64 {
    x.logged.sets.iter().map(|s| s.reps as i64).sum()
}

fn avg_rpe(x: &ExerciseDetail) -> Option<f64> {
    let r: Vec<f64> = x.logged.sets.iter().filter_map(|s| s.rpe).collect();
    (!r.is_empty()).then(|| r.iter().sum::<f64>() / r.len() as f64)
}

/// A hold's length: "0:45".
fn hold(secs: i64) -> String {
    format!("{}:{:02}", secs / 60, secs % 60)
}

/// The lift row's value for a lens (Kotlin `liftValue`): "5 plates", "20 lb", "4,220", "22", "8.0".
pub fn lift_value(x: &ExerciseDetail, m: Metric, plate_lb: f64) -> String {
    match m {
        Metric::Weight => match x.top_weight_lb.filter(|w| *w > 0.0) {
            Some(w) => crate::history::load_words(w, &x.logged.unit, plate_lb),
            None if !x.logged.sets.is_empty() && x.logged.sets.iter().all(|s| s.duration_seconds.is_some()) => {
                hold(x.logged.sets.iter().filter_map(|s| s.duration_seconds).max().unwrap_or(0) as i64)
            }
            None => "BW".into(),
        },
        Metric::Volume => grouped(x.volume_lb as i64),
        Metric::Reps => total_reps(x).to_string(),
        Metric::Effort => avg_rpe(x).map_or("0".into(), |r| format!("{r:.1}")),
    }
}

/// The lift's share of the session's largest, for its bar.
pub fn lift_metric(x: &ExerciseDetail, m: Metric) -> f64 {
    match m {
        Metric::Weight => x.top_weight_lb.unwrap_or(0.0),
        Metric::Volume => x.volume_lb,
        Metric::Reps => total_reps(x) as f64,
        Metric::Effort => avg_rpe(x).unwrap_or(0.0),
    }
}

/// A set's weight as its line prints it: "5 plates" on the stack, "195" in pounds, else as typed
/// ("BW").
pub fn set_weight(s: &LoggedSet, x: &ExerciseDetail, plate_lb: f64) -> String {
    match s.weight_lb.filter(|w| *w > 0.0) {
        Some(w) if stack(x) => relay_gym::units::format_plates(w, plate_lb),
        Some(w) => relay_gym::units::weight_input_value(w),
        None if s.weight_text.trim().is_empty() => "BW".into(),
        None => s.weight_text.clone(),
    }
}

/// A set's marks: "Warm", "Fail", "Assist", "Drop", "RPE 8".
pub fn set_marks(s: &LoggedSet) -> String {
    let mut v: Vec<String> = Vec::new();
    if s.set_type.as_deref() == Some("warmup") {
        v.push("Warm".into());
    }
    if s.to_failure {
        v.push("Fail".into());
    }
    if s.assisted {
        v.push("Assist".into());
    }
    if s.set_type.as_deref() == Some("drop") {
        v.push("Drop".into());
    }
    if let Some(r) = s.rpe {
        v.push(format!("RPE {}", rpe_label(r)));
    }
    v.join(" · ")
}

/// "Top set +5 lb" / "Top set −1 plate" against the lift's last time; "Top set same" (quiet).
pub fn top_set_change(x: &ExerciseDetail, plate_lb: f64) -> Option<(String, bool)> {
    let now = x.top_weight_lb.filter(|w| *w > 0.0)?;
    let prev = x.prev_top_weight_lb.filter(|w| *w > 0.0)?;
    let diff = now - prev;
    if diff.abs() < 0.01 {
        return Some(("Top set same".into(), false));
    }
    let sign = if diff > 0.0 { "+" } else { "−" };
    let amount = if stack(x) {
        relay_gym::units::format_plates(diff.abs(), plate_lb)
    } else {
        relay_gym::units::format_weight(diff.abs())
    };
    Some((format!("Top set {sign}{amount}"), true))
}

/// The opened lift's readings, each with whether it is in ink (else muted) or the accent.
pub fn readings(x: &ExerciseDetail, m: Metric, plate_lb: f64) -> Vec<(String, crate::draw::Rgba)> {
    let mut v = Vec::new();
    if let Some(e) = x.e1rm_lb {
        v.push((
            format!("e1RM {}{}", relay_gym::units::weight_input_value(e.round()), if x.e1rm_is_best { " · best" } else { "" }),
            t::INK,
        ));
    }
    if x.logged.was_pr {
        v.push(("↑ PR".into(), t::accent()));
    }
    if let Some((s, moved)) = top_set_change(x, plate_lb) {
        v.push((s, if moved { t::INK } else { t::MUTED }));
    }
    if let Some(r) = avg_rpe(x) {
        v.push((format!("Effort {}", rpe_label((r * 10.0).round() / 10.0)), if m == Metric::Effort { t::INK } else { t::MUTED }));
    }
    if let Some(d) = &x.logged.difficulty {
        v.push((format!("Felt {}", d.to_lowercase().replace('_', " ")), t::MUTED));
    }
    v
}

/// The per-set chart's values and the sets they are of (Kotlin `SetChart`): an effort chart has
/// only the rated sets. A stack's weights are its plate counts.
pub fn set_values(x: &ExerciseDetail, m: Metric, plate_lb: f64) -> Vec<(usize, f64)> {
    x.logged
        .sets
        .iter()
        .enumerate()
        .filter_map(|(i, s)| {
            let v = match m {
                Metric::Effort => s.rpe?,
                Metric::Weight if stack(x) => s.weight_lb.unwrap_or(0.0) / plate_lb,
                Metric::Weight => s.weight_lb.unwrap_or(0.0),
                Metric::Volume => relay_gym::units::set_volume_lb(s.weight_lb, s.reps, s.duration_seconds),
                Metric::Reps => s.reps as f64,
            };
            Some((i + 1, v))
        })
        .collect()
}

/// The set a late effort goes on: the last working set (Kotlin `lastOrNull { isWorking }`).
pub fn effort_set(x: &ExerciseDetail) -> Option<&LoggedSet> {
    x.logged.sets.iter().rev().find(|s| s.set_type.as_deref() != Some("warmup") && s.id > 0)
}

/// Kotlin `minuteTicks`: every 10 minutes (15, 30 on a long workout), ending on the last.
pub fn minute_ticks(total: i64) -> Vec<i64> {
    if total <= 0 {
        return vec![0];
    }
    let step = if total <= 70 { 10 } else if total <= 120 { 15 } else { 30 };
    let mut v: Vec<i64> = (0..total).step_by(step as usize).collect();
    if v.last().is_some_and(|l| total - l < step / 2) {
        v.pop();
    }
    v.push(total);
    v
}

// Drawing

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

/// Draw the page. Returns the content's height.
pub fn page(cx: &mut Ctx, l: &mut Local, today: Date, tz: &TimeZone, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H;
    let Some(p) = l.page.clone() else { return y };
    let ms = ty::mono_xs();
    let Some(d) = p.detail.as_deref() else {
        y += 20.0;
        cx.c.text(&"Session not found. It may have been deleted.".to_uppercase(), X, y, ms);
        return y + ms.lh() + 56.0;
    };
    y += 12.0;
    y = header(cx, d, &p.muscles, today, tz, y);
    y += 24.0;
    y = figure_row(cx, d, y);
    y += 36.0;
    y = heart(cx, d, y);
    if d.exercises.is_empty() {
        y += 44.0;
        cx.c.text(&"No lifts logged in this session".to_uppercase(), X, y, ms);
        return y + ms.lh() + 56.0;
    }
    // The lenses.
    y += 32.0;
    let words: Vec<&str> = Metric::ALL.iter().map(|m| m.word()).collect();
    let on = Metric::ALL.iter().position(|m| *m == l.metric).unwrap_or(0);
    let (th, hit) = open::tabs(cx, X, y, &words, on, "metric");
    if let Some(i) = hit {
        l.metric = Metric::ALL[i];
    }
    y += th + 14.0;
    // "TOP WEIGHT PER EXERCISE" and BARS · LINE.
    let ls = ty::mono_s();
    let mi = on;
    let line = l.line[mi];
    let (bars_w, dot_w, line_w) = (cx.c.measure("BARS", ls), cx.c.measure(" · ", ls), cx.c.measure("LINE", ls));
    let sw = bars_w + dot_w + line_w;
    let row_h = ls.lh() + 24.0;
    cx.c.text_fit(&l.metric.heading().to_uppercase(), X, y + 12.0, W - sw - 12.0, ls);
    let sx = X + W - sw;
    cx.c.text("BARS", sx, y + 12.0, ls.color(if line { t::MUTED } else { t::INK }));
    cx.c.text(" · ", sx + bars_w, y + 12.0, ls);
    cx.c.text("LINE", sx + bars_w + dot_w, y + 12.0, ls.color(if line { t::INK } else { t::MUTED }));
    cx.mark("style:bars", sx - 2.0, y, bars_w + 4.0, row_h);
    cx.mark("style:line", sx + bars_w + dot_w - 2.0, y, line_w + 4.0, row_h);
    if cx.tap(sx - 2.0, y, bars_w + 4.0, row_h) {
        l.line[mi] = false;
    }
    if cx.tap(sx + bars_w + dot_w - 2.0, y, line_w + 4.0, row_h) {
        l.line[mi] = true;
    }
    y += row_h + 8.0;
    let max = d.exercises.iter().map(|x| lift_metric(x, l.metric)).fold(0.0, f64::max);
    for (i, x) in d.exercises.iter().enumerate() {
        y = lift(cx, l, &p, x, i, max, y, out);
    }
    y + 56.0
}

fn header(cx: &mut Ctx, d: &SessionDetail, muscles: &[(relay_gym::library::MuscleGroup, u32)], today: Date, tz: &TimeZone, top: f32) -> f32 {
    let map_w = if muscles.is_empty() { 0.0 } else { 96.0 };
    let lw = W - if map_w > 0.0 { map_w + 16.0 } else { 0.0 };
    let tags = tags(d);
    let (ms, ts, ds) = (ty::mono_xs(), ty::title_m(), ty::date_line());
    let pr = d.session.pr_count > 0;
    let tag_w = if pr { crate::kit::tag_size(cx.c, "PR").0 + 10.0 } else { 0.0 };
    let title_lines = cx.c.wrap(&d.name, lw - tag_w, ts, 2);
    let date = date_line(d, today, tz);
    let left_h = if tags.is_empty() { 0.0 } else { ms.lh() + 6.0 } + title_lines.len() as f32 * ts.lh() + 6.0 + ds.lh();
    let h = left_h.max(map_w);
    // The left column sits on the row's bottom, as the map does.
    let mut y = top + h - left_h;
    if !tags.is_empty() {
        cx.c.text_fit(&tags.to_uppercase(), X, y, lw, ms);
        y += ms.lh() + 6.0;
    }
    for (k, line) in title_lines.iter().enumerate() {
        let w = cx.c.text(line, X, y, ts);
        if pr && k + 1 == title_lines.len() {
            crate::kit::tag(cx.c, X + w + 10.0, y + (ts.lh() - crate::kit::tag_h()) / 2.0, "PR");
        }
        y += ts.lh();
    }
    y += 6.0;
    cx.c.text_fit(&date, X, y, lw, ds);
    if map_w > 0.0 {
        crate::body::compact(cx, X + W - map_w, top + h - map_w, map_w, map_w, muscles);
    }
    let mut y = top + h;
    if !d.session.journal.trim().is_empty() {
        y += 14.0;
        y += cx.c.para(&format!("“{}”", d.session.journal.trim()), X, y, W, ty::journal(), 8);
    }
    y
}

fn figure_row(cx: &mut Ctx, d: &SessionDetail, y: f32) -> f32 {
    let figs = figures(d);
    let weights: Vec<f32> = (0..figs.len()).map(|i| if i == 0 { 1.35 } else { 1.0 }).collect();
    let total: f32 = weights.iter().sum();
    let gap = 12.0;
    let avail = W - gap * (figs.len() as f32 - 1.0);
    let (vs, ls) = (ty::summary_figure(), ty::mono_xs());
    let arrow = ty::mono_s().size_to(12.0).track(0.0);
    let mut x = X;
    for ((v, label, tr), wt) in figs.iter().zip(&weights) {
        let cw = avail * wt / total;
        let vw = cx.c.text(v, x, y, vs);
        match tr {
            Some(std::cmp::Ordering::Greater) => {
                cx.c.text("↑", x + vw + 4.0, y, arrow.color(t::accent()));
            }
            Some(std::cmp::Ordering::Less) => {
                cx.c.text("↓", x + vw + 4.0, y, arrow.color(t::MUTED));
            }
            _ => {}
        }
        cx.c.text_fit(&label.to_uppercase(), x, y + vs.lh() + 4.0, cw, ls);
        x += cw + gap;
    }
    y + vs.lh() + 4.0 + ls.lh()
}

/// HEART RATE: from the watch's samples, or "None" over a bare rule and what fills it (Kotlin
/// printed "0 bpm" there, a reading nobody has).
fn heart(cx: &mut Ctx, d: &SessionDetail, mut y: f32) -> f32 {
    let (ls, xs) = (ty::mono_s(), ty::mono_xs());
    cx.c.text("HEART RATE", X, y, ls);
    cx.c.text("FROM YOUR WATCH", X + W, y, ls.right());
    y += ls.lh() + 10.0;
    let fs = ty::heart_figure();
    let us = ty::heart_figure().size_to(15.0).color(t::MUTED);
    let hr = d.hr.as_ref();
    match hr {
        Some(h) => {
            let fw = cx.c.text(&h.avg_bpm.to_string(), X, y, fs);
            let drop = cx.c.baseline(fs) - cx.c.baseline(us);
            cx.c.text(" bpm", X + fw, y + drop, us);
        }
        None => {
            cx.c.text("None", X, y, fs.color(t::DIM));
        }
    }
    y += fs.lh() + 6.0;
    let words = match hr {
        None => "Wear your watch while you train and it fills this".to_string(),
        Some(h) => format!("Average · peak {}", h.max_bpm),
    };
    cx.c.text_fit(&words.to_uppercase(), X, y, W, xs);
    y += xs.lh() + 12.0;
    let Some(h) = hr else {
        cx.c.rect(X, y, W, 1.0, 0.0, t::RULE);
        cx.mark("no-watch", X, y - 40.0, W, 41.0);
        return y + 1.0;
    };
    y = trace(cx, &d.hr_samples, y);
    if !h.per_exercise.is_empty() {
        y += 14.0;
        let bs = ty::body_s();
        for (k, (name, avg)) in h.per_exercise.iter().enumerate() {
            if k > 0 {
                y += 6.0;
            }
            cx.c.text_fit(name, X, y, W - 80.0, bs);
            cx.c.text(&format!("AVG {avg}"), X + W, y + (bs.lh() - xs.lh()) / 2.0, xs.color(t::INK).right());
            y += bs.lh();
        }
    }
    if let Some(drop) = h.avg_hrr60 {
        y += 10.0;
        cx.c.text_fit(&format!("Recovery · {drop} bpm down in the first minute").to_uppercase(), X, y, W, xs);
        y += xs.lh();
    }
    y
}

/// The trace: a red line over a faint red area, the minutes under it (84 + 18 tall).
fn trace(cx: &mut Ctx, pts: &[(i64, i64)], y: f32) -> f32 {
    let plot_h = 84.0;
    if pts.len() >= 2 {
        let t0 = pts[0].0;
        let span = (pts[pts.len() - 1].0 - t0).max(1) as f32;
        let lo = pts.iter().map(|p| p.1).min().unwrap_or(0) as f32;
        let hi = pts.iter().map(|p| p.1).max().unwrap_or(0) as f32;
        let range = (hi - lo).max(1.0);
        let inset = 6.0;
        let px = |ms: i64| inset + ((ms - t0) as f32 / span) * (W - 2.0 * inset);
        let py = |b: i64| plot_h - ((b as f32 - lo) / range) * (plot_h * 0.85) - 2.0;
        let line: Vec<(f32, f32)> = pts.iter().map(|p| (px(p.0), py(p.1))).collect();
        let key = format!("hr:{}:{}:{}", pts.len(), t0, pts[pts.len() - 1].1);
        cx.c.fill_paths(&key, &[&open::area_path(&line, plot_h)], 0.0, 1.0, X, y, None, t::accent().a(0.15));
        let norm: Vec<(f32, f32)> = line.iter().map(|(a, b)| (a / W, b / plot_h)).collect();
        cx.c.stroke_path(&key, &norm, X, y, W, plot_h, 2.0, t::accent());
        let minutes = (pts[pts.len() - 1].0 - t0) / 60_000;
        let cs = ty::chart_label().color(t::GLYPH);
        for m in minute_ticks(minutes) {
            let s = m.to_string();
            let tw = cx.c.measure(&s, cs);
            let tx = (inset + (m as f32 * 60_000.0 / span) * (W - 2.0 * inset) - tw / 2.0).clamp(0.0, W - tw);
            cx.c.text(&s, X + tx, y + plot_h + 6.0, cs);
        }
    }
    y + plot_h + 18.0
}

#[allow(clippy::too_many_arguments)]
fn lift(cx: &mut Ctx, l: &mut Local, p: &SessionPage, x: &ExerciseDetail, i: usize, max: f64, y0: f32, out: &mut Out) -> f32 {
    let name = &x.logged.name;
    let open = l.is_open(i, name);
    let mut y = y0 + 3.0;
    // The head: name, value, chevron, then the 4-unit bar.
    let ns = if open { ty::row_title() } else { ty::row_title().face(crate::draw::Weight::Regular).color(t::NAME_QUIET) };
    let vs = ty::lift_figure().color(if open { t::INK } else { t::MUTED });
    let head_h = 8.0 + vs.lh().max(ns.lh()) + 8.0 + 4.0 + 8.0;
    let pressed = cx.pressed(X, y, W, head_h);
    if pressed {
        cx.c.rect(X - 8.0, y, W + 16.0, head_h, t::TILE_R, t::WASH);
    }
    let ly = y + 8.0;
    let lh = vs.lh().max(ns.lh());
    let value = lift_value(x, l.metric, p.plate_lb);
    let vw = cx.c.measure(&value, vs);
    cx.c.icon(if open { "chevron-up" } else { "chevron-down" }, X + W - 8.0, ly + lh / 2.0, 16.0, t::MUTED);
    cx.c.text(&value, X + W - 16.0 - 10.0 - vw, ly + (lh - vs.lh()) / 2.0, vs);
    cx.c.text_fit(name, X, ly + (lh - ns.lh()) / 2.0, W - 16.0 - 20.0 - vw, ns);
    let by = ly + lh + 8.0;
    cx.c.rect(X, by, W, 4.0, 2.0, t::UNREACHED);
    let share = if max > 0.0 { (lift_metric(x, l.metric) / max).clamp(0.0, 1.0) as f32 } else { 0.0 };
    if share > 0.0 {
        cx.c.rect(X, by, W * share, 4.0, 2.0, if open { t::accent() } else { t::BAR });
    }
    cx.mark(format!("lift:{i}"), X, y, W, head_h);
    if cx.tap(X, y, W, head_h) {
        l.open.insert(name.clone(), !open);
    }
    y += head_h;
    if let Some(rv) = crate::kit::reveal(cx, &format!("lift-open:{i}"), open, y) {
        let end = body(cx, l, p, x, i, y + 8.0, out) + 14.0;
        y = crate::kit::reveal_end(cx, rv, end);
    }
    y + 3.0
}

/// An opened lift: readings, note, the per-set chart, the sets, the late effort, ALL-TIME TREND.
fn body(cx: &mut Ctx, l: &mut Local, p: &SessionPage, x: &ExerciseDetail, i: usize, mut y: f32, out: &mut Out) -> f32 {
    let xs = ty::mono_xs();
    // The readings, wrapping as a flow row (18 across, 6 down).
    let mut rx = X;
    let mut first = true;
    for (words, col) in readings(x, l.metric, p.plate_lb) {
        let words = words.to_uppercase();
        let ww = cx.c.measure(&words, xs);
        if !first && rx + ww > X + W {
            rx = X;
            y += xs.lh() + 6.0;
        }
        cx.c.text(&words, rx, y, xs.color(col));
        rx += ww + 18.0;
        first = false;
    }
    if !first {
        y += xs.lh() + 10.0;
    }
    if !x.logged.note.trim().is_empty() {
        y += cx.c.para(&format!("“{}”", x.logged.note.trim()), X, y, W, ty::journal(), 6) + 10.0;
    }
    // The per-set chart.
    let rows = set_values(x, l.metric, p.plate_lb);
    if rows.len() >= 2 && rows.iter().any(|r| r.1 > 0.0) {
        if l.line[Metric::ALL.iter().position(|m| *m == l.metric).unwrap_or(0)] {
            y = per_set_line(cx, x, &rows, l.metric, y) + 10.0;
        } else {
            let top = rows.iter().map(|r| r.1).fold(0.0, f64::max);
            let values: Vec<f64> = rows.iter().map(|r| r.1).collect();
            let colors: Vec<_> = values
                .iter()
                .map(|v| if l.metric != Metric::Weight || *v >= top - 1e-6 { t::accent() } else { t::BAR })
                .collect();
            let under: Vec<String> = rows.iter().map(|r| format!("Set {}", r.0)).collect();
            open::columns(cx.c, X + 12.0, y, W - 24.0, 114.0, &values, &colors, &under, 0.45);
            cx.mark(format!("chart:{i}"), X, y, W, 114.0);
            y += 114.0 + 10.0;
        }
    }
    // The sets.
    let (ns, fs) = (ty::mono_s(), ty::lift_figure());
    let times = ty::lift_figure().size_to(14.0).color(t::MUTED);
    for (k, s) in x.logged.sets.iter().enumerate() {
        if k > 0 {
            y += 10.0;
        }
        cx.c.text(&(k + 1).to_string(), X, y + (fs.lh() - ns.lh()) / 2.0, ns);
        let fx = X + 10.0f32.max(cx.c.measure(&(k + 1).to_string(), ns)) + 14.0;
        let w1 = match s.duration_seconds {
            Some(d) => cx.c.text(&hold(d as i64), fx, y, fs),
            None => {
                let a = cx.c.text(&set_weight(s, x, p.plate_lb), fx, y, fs);
                let drop = cx.c.baseline(fs) - cx.c.baseline(times);
                let b = cx.c.text(" × ", fx + a, y + drop, times);
                a + b + cx.c.text(&s.reps.to_string(), fx + a + b, y, fs)
            }
        };
        let _ = w1;
        let marks = set_marks(s).to_uppercase();
        if !marks.is_empty() {
            cx.c.text(&marks, X + W, y + (fs.lh() - xs.lh()) / 2.0, xs.right());
        }
        cx.mark(format!("set:{i}:{k}"), X, y, W, fs.lh());
        y += fs.lh();
    }
    y += 10.0;
    // Effort, added after the fact, on the last working set.
    if let Some(s) = effort_set(x) {
        let shown = l.effort_open.contains(&s.id);
        let ls = ty::mono_s();
        let words = if s.rpe.is_some() { "CHANGE EFFORT" } else { "ADD EFFORT" };
        let ww = cx.c.measure(words, ls);
        let ry = y + 12.0;
        cx.c.text(words, X, ry, ls);
        cx.c.icon(if shown { "chevron-up" } else { "chevron-down" }, X + ww + 2.0 + 7.0, ry + ls.lh() / 2.0, 14.0, t::MUTED);
        cx.mark(format!("effort-link:{i}"), X, y, ww + 24.0, ls.lh() + 24.0);
        if cx.tap(X, y, ww + 24.0, ls.lh() + 24.0) {
            if shown {
                l.effort_open.retain(|e| *e != s.id);
            } else {
                l.effort_open.push(s.id);
            }
        }
        y += ls.lh().max(24.0) + 24.0;
        if let Some(rv) = crate::kit::reveal(cx, &format!("effort-open:{}", s.id), shown, y) {
            y += 8.0;
            let n = x.logged.sets.iter().position(|z| z.id == s.id).map_or(0, |k| k + 1);
            let bs = ty::body_s();
            y += cx.c.para(&format!("Set {n}: how many more could you have done?"), X, y, W, bs, 2) + 8.0;
            let picked = s.rpe.map(|r| ((10.0 - r).round() as i64).clamp(0, 4));
            let cw = (W - 2.0 * 4.0) / 5.0;
            for k in 0..5i64 {
                let bx = X + k as f32 * (cw + 2.0);
                let on = picked == Some(k);
                let r = if k == 0 || k == 4 { t::TILE_R } else { 0.0 };
                if on {
                    cx.c.rect(bx, y, cw, 48.0, t::TILE_R, t::accent().mix(t::tile(), 0.82));
                    cx.c.outline(bx, y, cw, 48.0, t::TILE_R, 1.0, t::accent());
                } else {
                    cx.c.rect(bx, y, cw, 48.0, r, t::tile());
                }
                let words = if k == 4 { "4+".to_string() } else { k.to_string() };
                let ts = crate::draw::Text::new(16.0, if on { t::INK } else { t::MUTED }).medium().line(22.0 / 16.0).center();
                cx.c.text(&words, bx + cw / 2.0, y + (48.0 - ts.lh()) / 2.0, ts);
                cx.mark(format!("effort:{k}"), bx, y, cw, 48.0);
                if cx.tap(bx, y, cw, 48.0) {
                    out.cmds.push(Cmd::Rpe(s.id, Some((10 - k) as f64)));
                    out.cmds.push(Cmd::Session(l.id));
                }
            }
            y += 48.0 + 10.0;
            y = crate::kit::reveal_end(cx, rv, y);
        }
    }
    // ALL-TIME TREND ›: the lift's page (stage 7; the chart sheet before it).
    y += 2.0;
    let ls = ty::mono_s();
    let ww = cx.c.measure("ALL-TIME TREND", ls);
    cx.c.text("ALL-TIME TREND", X, y + 12.0, ls);
    cx.c.icon("chevron-right", X + ww + 2.0 + 7.0, y + 12.0 + ls.lh() / 2.0, 14.0, t::MUTED);
    cx.mark(format!("trend:{i}"), X, y, ww + 24.0, ls.lh() + 24.0);
    if cx.tap(X, y, ww + 24.0, ls.lh() + 24.0) {
        out.lift = Some(x.logged.exercise_id.clone());
    }
    y + ls.lh() + 24.0
}

/// The per-set chart as a line (Kotlin `PerSetLine`): 96 tall, inset 10 and 9, a smooth red line
/// over a faint red area, a ringed dot on every set, the last hollow. Kotlin's fade to nothing at
/// the foot and its draw-in sweep are left out: the area is one flat wash.
fn per_set_line(cx: &mut Ctx, x: &ExerciseDetail, rows: &[(usize, f64)], m: Metric, y: f32) -> f32 {
    let h = 96.0;
    let (hi_in, vi) = (10.0, 9.0);
    let lo = rows.iter().map(|r| r.1).fold(f64::MAX, f64::min);
    let hi = rows.iter().map(|r| r.1).fold(f64::MIN, f64::max);
    let pad = if hi - lo < 1e-6 { 1.0 } else { 0.0 };
    let min_v = lo - pad;
    let range = ((hi + pad) - min_v).max(1e-6);
    let pw = W - 2.0 * hi_in;
    let ph = h - 2.0 * vi;
    let step = if rows.len() > 1 { pw / (rows.len() - 1) as f32 } else { 0.0 };
    let pts: Vec<(f32, f32)> = rows
        .iter()
        .enumerate()
        .map(|(i, r)| (hi_in + step * i as f32, vi + (1.0 - ((r.1 - min_v) / range).clamp(0.0, 1.0) as f32) * ph))
        .collect();
    let base = h - vi;
    let curve = open::smooth(&pts, vi, base);
    let key = format!("set-line:{}:{:?}:{}", x.logged.id, m, rows.len());
    cx.c.fill_paths(&key, &[&open::area_path(&curve, base)], 0.0, 1.0, X, y, None, t::accent().a(0.08));
    let norm: Vec<(f32, f32)> = curve.iter().map(|(a, b)| (a / W, b / h)).collect();
    cx.c.stroke_path(&key, &norm, X, y, W, h, 2.0, t::accent());
    for (i, (px, py)) in pts.iter().enumerate() {
        let last = i + 1 == pts.len();
        let r = if last { 4.0 } else { 3.0 };
        cx.c.circle(X + px, y + py, r + 2.0, t::ground());
        cx.c.circle(X + px, y + py, r, t::accent());
        if last {
            cx.c.circle(X + px, y + py, 1.5, t::ground());
        }
    }
    y + h
}

/// The lift's chart sheet over the page; a tap outside closes it.
pub fn overlay(cx: &mut Ctx, l: &mut Local, bottom: f32) {
    let Some(ex) = l.sheet.clone() else { return };
    let Some(p) = &l.page else { return };
    let name = p
        .detail
        .as_deref()
        .and_then(|d| d.exercises.iter().find(|x| x.logged.exercise_id == ex))
        .map(|x| x.logged.name.clone())
        .unwrap_or_default();
    let h = p.history.get(&ex).map_or(&[][..], |v| v.as_slice());
    let height = crate::chart::height(cx.c, &name, h);
    let top = crate::workout::sheet_frame(cx, height, bottom, 1.0);
    crate::chart::content(cx, &name, h, top);
    cx.c.rect(WIDTH / 2.0 - 16.0, top + 11.0, 32.0, 4.0, 2.0, t::MUTED.a(0.4));
    if crate::workout::sheet_out(cx, top) {
        l.sheet = None;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn words_read_as_kotlin_prints_them() {
        assert_eq!((rpe_label(8.0).as_str(), rpe_label(7.5).as_str(), rpe_label(8.1666).as_str()), ("8", "7.5", "8.2"));
        assert_eq!((grouped(4220).as_str(), grouped(999).as_str(), grouped(1_234_567).as_str()), ("4,220", "999", "1,234,567"));
        assert_eq!(minute_ticks(48), [0, 10, 20, 30, 40, 48]);
        assert_eq!(minute_ticks(52), [0, 10, 20, 30, 40, 52]);
        assert_eq!(minute_ticks(0), [0]);
        assert_eq!(trend(110.0, Some(100.0)), Some(std::cmp::Ordering::Greater));
        assert_eq!(trend(100.05, Some(100.0)), Some(std::cmp::Ordering::Equal));
        assert_eq!(trend(1.0, None), None);
    }
}
