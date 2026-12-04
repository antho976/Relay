//! The lift's chart sheet (Kotlin `ExerciseChartSheet`), opened by a tap on the card's strip: the
//! name, VOLUME ACROSS SESSIONS · LB, the personal bests, the logged volume as a line with dots and
//! a dashed two-session projection in the accent over three dashed grid lines, "solid = logged" /
//! "┈ projected", and RECENT SESSIONS as one group of up to five rows. Kotlin's draw-in sweep is
//! left out (the chart is drawn whole).

use relay_gym::avex::LiftPoint;
use relay_gym::units::{format_volume, format_weight};

use crate::draw::{Text, WIDTH, Weight};
use crate::kit::Ctx;
use crate::theme as t;

/// Kotlin `VolumeProjectionChart`: two more points continuing the last segment's slope, never
/// under zero. `volumes` oldest first, at least two.
pub fn projection(volumes: &[f64]) -> [f64; 2] {
    let n = volumes.len();
    if n < 2 {
        return [0.0; 2];
    }
    let last = volumes[n - 1];
    let slope = last - volumes[n - 2];
    [(last + slope).max(0.0), (last + 2.0 * slope).max(0.0)]
}

/// "best 3.0k lb  ·  heaviest 75 lb  ·  8 sessions" (Kotlin's personal bests), from the history.
pub fn bests(h: &[LiftPoint]) -> Option<String> {
    if h.is_empty() {
        return None;
    }
    let mut parts = Vec::new();
    if let Some(b) = h.iter().map(|p| p.volume_lb).reduce(f64::max) {
        parts.push(format!("best {}", format_volume(b)));
    }
    if let Some(top) = h.iter().filter_map(|p| p.top_weight_lb).reduce(f64::max) {
        parts.push(format!("heaviest {}", format_weight(top)));
    }
    parts.push(format!("{} session{}", h.len(), if h.len() == 1 { "" } else { "s" }));
    Some(parts.join("  ·  "))
}

/// "52 min · top 75 lb", either part left out when unknown.
pub fn meta(p: &LiftPoint) -> String {
    let mut s = String::new();
    if let Some(m) = p.duration_min {
        s.push_str(&format!("{m} min"));
    }
    if let Some(w) = p.top_weight_lb {
        if !s.is_empty() {
            s.push_str(" · ");
        }
        s.push_str(&format!("top {}", format_weight(w)));
    }
    s
}

fn mono(size: f32, lh: f32, track: f32, c: crate::draw::Rgba) -> Text {
    Text::new(size, c).face(Weight::Mono).line(lh / size).track(track)
}

/// The sheet's content from `top` (the sheet's frame is drawn by the caller). `h` is the lift's
/// history newest first, each with its date ("Nov 28"). Returns the content's height.
pub fn content(cx: &mut Ctx, name: &str, h: &[(LiftPoint, String)], top: f32) -> f32 {
    let x = 24.0;
    let w = WIDTH - 48.0;
    let mut y = top + 22.0 + 8.0;
    let gap = 12.0;
    let hs = Text::new(24.0, t::INK).face(Weight::Serif).line(32.0 / 24.0);
    y += cx.c.para(name, x, y, w, hs, 2) + gap;
    let lab = mono(9.0, 12.0, 1.0, t::MUTED);
    cx.c.text("VOLUME ACROSS SESSIONS · LB", x, y, lab);
    y += lab.lh() + gap;
    let pts: Vec<&LiftPoint> = h.iter().map(|x| &x.0).collect();
    let owned: Vec<LiftPoint> = pts.iter().map(|p| (*p).clone()).collect();
    if let Some(b) = bests(&owned) {
        cx.c.text("PERSONAL BESTS", x, y, lab);
        y += lab.lh() + 2.0;
        let bs = Text::new(12.0, t::INK).line(16.0 / 12.0);
        cx.c.text_fit(&b, x, y, w, bs);
        cx.mark("bests", x, y, w, bs.lh());
        y += bs.lh() + gap;
    }
    let small = mono(9.0, 12.0, 0.5, t::MUTED);
    let italic = Text::new(12.0, t::MUTED).face(Weight::Aside).line(16.0 / 12.0);
    let volumes: Vec<f64> = pts.iter().rev().map(|p| p.volume_lb).collect();
    if volumes.len() >= 2 {
        let ch = 150.0;
        chart(cx, &volumes, x, y, w, ch);
        cx.mark("chart", x, y, w, ch);
        y += ch + gap;
        cx.c.text("solid = logged", x, y, small);
        // "┈ projected": the mono face has no ┈, so the dashes are drawn, a space before the word.
        let ps = small.color(t::accent());
        let pw = cx.c.measure("projected", ps);
        let sp = cx.c.measure(" ", ps);
        cx.c.text("projected", x + w, y, ps.right());
        let dw = cx.c.measure("m", ps);
        let dy = y + ps.lh() / 2.0;
        cx.c.dashed(x + w - pw - sp - dw, dy, x + w - pw - sp, dy, 1.0, 1.2, 1.0, t::accent());
        y += small.lh() + gap;
    } else {
        y += cx.c.para("Log a couple of sessions to see the trend.", x, y, w, italic, 2) + gap;
    }
    y += 4.0;
    cx.c.text("RECENT SESSIONS", x, y, lab);
    y += lab.lh() + gap;
    if h.is_empty() {
        y += cx.c.para(
            "No past sessions yet. Finish a workout and it shows up here.",
            x,
            y,
            w,
            italic,
            2,
        ) + gap;
    }
    let recent = &h[..h.len().min(5)];
    let ds = Text::new(14.0, t::INK).semi().line(20.0 / 14.0);
    let ms = mono(10.0, 13.0, 0.5, t::MUTED);
    let vs = Text::new(14.0, t::accent()).semi().line(20.0 / 14.0).right();
    for (i, (p, date)) in recent.iter().enumerate() {
        if i > 0 {
            y += 2.0;
        }
        let m = meta(p);
        let rh = 12.0 + ds.lh() + if m.is_empty() { 0.0 } else { ms.lh() } + 12.0;
        crate::workout::member(cx, x, y, w, rh, i == 0, i + 1 == recent.len());
        cx.c.text(date, x + 18.0, y + 12.0, ds);
        if !m.is_empty() {
            cx.c.text(&m, x + 18.0, y + 12.0 + ds.lh(), ms);
        }
        cx.c.text(&format_volume(p.volume_lb), x + w - 18.0, y + (rh - vs.lh()) / 2.0, vs);
        cx.mark(format!("session:{i}"), x, y, w, rh);
        y += rh;
    }
    y + 32.0 - top
}

/// [`content`]'s height, measured without drawing.
pub fn height(c: &mut crate::draw::Canvas, name: &str, h: &[(LiftPoint, String)]) -> f32 {
    let w = WIDTH - 48.0;
    let gap = 12.0;
    let hs = Text::new(24.0, t::INK).face(Weight::Serif).line(32.0 / 24.0);
    let lab = mono(9.0, 12.0, 1.0, t::MUTED);
    let small = mono(9.0, 12.0, 0.5, t::MUTED);
    let italic = Text::new(12.0, t::MUTED).face(Weight::Aside).line(16.0 / 12.0);
    let bs = Text::new(12.0, t::INK).line(16.0 / 12.0);
    let ds = Text::new(14.0, t::INK).semi().line(20.0 / 14.0);
    let ms = mono(10.0, 13.0, 0.5, t::MUTED);
    let mut y = 22.0 + 8.0 + c.para_h(name, w, hs, 2) + gap + lab.lh() + gap;
    if !h.is_empty() {
        y += lab.lh() + 2.0 + bs.lh() + gap;
    }
    if h.len() >= 2 {
        y += 150.0 + gap + small.lh() + gap;
    } else {
        y += c.para_h("Log a couple of sessions to see the trend.", w, italic, 2) + gap;
    }
    y += 4.0 + lab.lh() + gap;
    if h.is_empty() {
        y += c.para_h("No past sessions yet. Finish a workout and it shows up here.", w, italic, 2) + gap;
    }
    for (i, (p, _)) in h.iter().take(5).enumerate() {
        if i > 0 {
            y += 2.0;
        }
        y += 24.0 + ds.lh() + if meta(p).is_empty() { 0.0 } else { ms.lh() };
    }
    y + 32.0
}

/// The line, its dots, the projection and the grid in the box.
fn chart(cx: &mut Ctx, volumes: &[f64], x: f32, y: f32, w: f32, h: f32) {
    let proj = projection(volumes);
    let all: Vec<f64> = volumes.iter().chain(proj.iter()).copied().collect();
    let lo = all.iter().copied().fold(f64::MAX, f64::min);
    let hi = all.iter().copied().fold(f64::MIN, f64::max);
    let range = (hi - lo).max(1.0);
    let n = all.len();
    let step = w / (n - 1).max(1) as f32;
    let yf = |v: f64| h - ((v - lo) / range) as f32 * h;
    let grid = t::outline().a(0.25);
    for f in [0.25, 0.5, 0.75] {
        cx.c.dashed(x, y + h * f, x + w, y + h * f, 4.0, 4.0, 1.0, grid);
    }
    let line: Vec<(f32, f32)> = volumes
        .iter()
        .enumerate()
        .map(|(i, v)| ((i as f32 * step) / w, yf(*v) / h))
        .collect();
    cx.c.stroke_path(&format!("chart:{volumes:?}"), &line, x, y, w, h, 3.0, t::INK);
    for (i, v) in volumes.iter().enumerate() {
        cx.c.circle(x + i as f32 * step, y + yf(*v), 3.0, t::INK);
    }
    // Compose's 8 px on, 8 px off at ~2.75 px a unit.
    let mut px = x + (volumes.len() - 1) as f32 * step;
    let mut py = y + yf(volumes[volumes.len() - 1]);
    for (i, v) in proj.iter().enumerate() {
        let nx = x + (volumes.len() + i) as f32 * step;
        let ny = y + yf(*v);
        cx.c.dashed(px, py, nx, ny, 2.9, 2.9, 2.5, t::accent());
        (px, py) = (nx, ny);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn p(v: f64, top: Option<f64>, min: Option<i64>) -> LiftPoint {
        LiftPoint { session: 1, started_at: 0, duration_min: min, volume_lb: v, top_weight_lb: top }
    }

    #[test]
    fn the_projection_continues_the_last_slope_and_never_goes_under_zero() {
        assert_eq!(projection(&[100.0, 200.0, 260.0]), [320.0, 380.0]);
        assert_eq!(projection(&[900.0, 500.0]), [100.0, 0.0]);
        assert_eq!(projection(&[300.0, 100.0]), [0.0, 0.0]);
    }

    #[test]
    fn bests_and_meta_read_as_kotlin() {
        let h = [p(3000.0, Some(75.0), Some(52)), p(2900.0, None, None)];
        assert_eq!(bests(&h).unwrap(), "best 3.0k lb  ·  heaviest 75 lb  ·  2 sessions");
        assert_eq!(bests(&[]), None);
        assert_eq!(meta(&h[0]), "52 min · top 75 lb");
        assert_eq!(meta(&h[1]), "");
        assert_eq!(bests(&[p(0.0, None, None)]).unwrap(), "best 0 lb  ·  1 session");
    }
}
