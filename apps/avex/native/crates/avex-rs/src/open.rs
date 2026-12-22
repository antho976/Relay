//! The pieces of Kotlin's "Open panel" kit (`OpenPanel.kt`, `OpenType`, `OpenCharts.kt`) that
//! History and a workout's page are drawn with: their type rungs, the top bar's glyph, the page
//! tabs with the red underline, the PR tag, "each lift against last time" bars and the column
//! chart. Sizes are Kotlin's dp, taken as units.

use crate::draw::{Canvas, Rgba, Text, Weight};
use crate::kit::Ctx;
use crate::theme as t;

/// Kotlin `OpenType` and `HistoryType` rungs (size, line height in units, tracking).
pub mod ty {
    use super::*;

    fn at(size: f32, lh: f32, track: f32, w: Weight, c: Rgba) -> Text {
        Text::new(size, c).face(w).line(lh / size).track(track)
    }
    /// `monoXS`: 10/13, tracked 1 (labels in capitals).
    pub fn mono_xs() -> Text {
        at(10.0, 13.0, 1.0, Weight::Mono, t::MUTED)
    }
    /// `monoS`: 11/15, tracked 1.6.
    pub fn mono_s() -> Text {
        at(11.0, 15.0, 1.6, Weight::Mono, t::MUTED)
    }
    /// `monoM`: 13/17, tracked 1.2 (tabs).
    pub fn mono_m() -> Text {
        at(13.0, 17.0, 1.2, Weight::Mono, t::MUTED)
    }
    /// `title`: the page's serif title, 56/60.
    pub fn title() -> Text {
        at(56.0, 60.0, -1.5, Weight::Serif, t::INK)
    }
    /// `titleM`: a workout's name, 48/50.
    pub fn title_m() -> Text {
        at(48.0, 50.0, -2.0, Weight::Serif, t::INK)
    }
    /// `figureS`: the day in a row's date column, 22/24.
    pub fn figure_s() -> Text {
        at(22.0, 24.0, 0.0, Weight::Serif, t::INK)
    }
    /// `rowTitle`: 15/20 semibold.
    pub fn row_title() -> Text {
        at(15.0, 20.0, 0.0, Weight::Semi, t::INK)
    }
    /// `body`: 14/20.
    pub fn body() -> Text {
        at(14.0, 20.0, 0.0, Weight::Regular, t::INK)
    }
    /// `bodyS`: 13/19, muted.
    pub fn body_s() -> Text {
        at(13.0, 19.0, 0.0, Weight::Regular, t::MUTED)
    }
    /// `chartLabel`: 10/12 sans.
    pub fn chart_label() -> Text {
        at(10.0, 12.0, 0.0, Weight::Regular, t::MUTED)
    }
    /// `HistoryType.liftFigure`: 20/22 serif.
    pub fn lift_figure() -> Text {
        at(20.0, 22.0, 0.0, Weight::Serif, t::INK)
    }
    /// `HistoryType.summaryFigure`: 26/28 serif.
    pub fn summary_figure() -> Text {
        at(26.0, 28.0, 0.0, Weight::Serif, t::INK)
    }
    /// `HistoryType.dateLine`: serif italic 15/21.
    pub fn date_line() -> Text {
        at(15.0, 21.0, 0.0, Weight::SerifItalic, t::MUTED)
    }
    /// `HistoryType.journal`: serif italic 14/20.
    pub fn journal() -> Text {
        at(14.0, 20.0, 0.0, Weight::SerifItalic, t::MUTED)
    }
    /// `HistoryType.heartFigure`: 30/32 serif.
    pub fn heart_figure() -> Text {
        at(30.0, 32.0, 0.0, Weight::Serif, t::INK)
    }
}

/// The top bar's height and its glyphs' centres from the page's edges.
pub const BAR_H: f32 = 48.0;
/// A top-bar glyph's centre from its side of the page (24 gutter + half of 22).
pub const ICON_IN: f32 = 35.0;

/// A top-bar glyph (`OpenTopBarIcon`): 22 drawn, 48 to the finger. True when tapped.
pub fn bar_icon(cx: &mut Ctx, name: &'static str, mark: &str, x: f32, y: f32) -> bool {
    cx.c.icon(name, x, y, 22.0, t::MUTED);
    cx.mark(mark, x - 24.0, y - 24.0, 48.0, 48.0);
    cx.tap(x - 24.0, y - 24.0, 48.0, 48.0)
}

/// `OpenTabs`: mono words in capitals 26 apart, the chosen one in ink over a 2-unit red line as
/// wide as its word, 8 under it. Returns its height and the tab tapped.
pub fn tabs(cx: &mut Ctx, x: f32, y: f32, words: &[&str], on: usize, mark: &str) -> (f32, Option<usize>) {
    let s = ty::mono_m();
    let mut tx = x;
    let mut hit = None;
    let h = s.lh() + 8.0 + 2.0;
    for (i, w) in words.iter().enumerate() {
        let word = w.to_uppercase();
        let ww = cx.c.measure(&word, s);
        cx.c.text(&word, tx, y, s.color(if i == on { t::INK } else { t::MUTED }));
        if i == on {
            // The red line glides to the word chosen and takes its width (Kotlin's segmented
            // thumb, `snappy()`); the page under it does not slide: tabs are peers.
            let lx = cx.m.follow(crate::motion::id("tab-line-x", mark), tx, 0.22);
            let lw = cx.m.follow(crate::motion::id("tab-line-w", mark), ww, 0.22);
            cx.c.rect(lx, y + s.lh() + 8.0, lw, 2.0, 0.0, t::accent());
        }
        // Each word is a 48-unit target (padding 10 and 6, grown by the slop).
        let r = [tx - 12.0, y - 20.0, ww + 24.0, h + 40.0];
        cx.mark(format!("{mark}:{}", w.to_lowercase()), r[0], r[1], r[2], r[3]);
        if cx.tap(r[0], r[1], r[2], r[3]) {
            hit = Some(i);
        }
        tx += ww + 26.0;
    }
    (h, hit)
}

/// `OpenDeltaBars`: one bar per lift on a baseline two thirds down; a gain rises, a loss hangs, a
/// match is a 2-unit stub, the biggest gain is the one red bar; `None` keeps its place, drawn not.
pub fn delta_bars(c: &mut Canvas, x: f32, y: f32, w: f32, h: f32, deltas: &[Option<f64>]) {
    let base = (h * 0.66).round();
    c.rect(x, y + base, w, 1.0, 0.0, t::RULE);
    if deltas.is_empty() {
        return;
    }
    let max_abs = deltas.iter().map(|d| d.unwrap_or(0.0).abs()).fold(0.0, f64::max);
    let max_abs = if max_abs > 0.0 { max_abs } else { 1.0 } as f32;
    let lit = deltas
        .iter()
        .enumerate()
        .filter(|(_, d)| d.unwrap_or(0.0) > 0.0)
        .max_by(|a, b| a.1.unwrap_or(0.0).total_cmp(&b.1.unwrap_or(0.0)))
        .map(|(i, _)| i);
    let n = deltas.len() as f32;
    let min_gap = 2.0;
    let bw = 8f32.min(if n > 1.0 { (w - (n - 1.0) * min_gap) / n } else { w });
    let gap = if n > 1.0 { ((w - n * bw) / (n - 1.0)).max(min_gap) } else { 0.0 };
    let up = base - 2.0;
    let down = h - base - 1.0;
    let per = up / max_abs;
    for (i, d) in deltas.iter().enumerate() {
        let Some(v) = d else { continue };
        let v = *v as f32;
        let bx = x + i as f32 * (bw + gap);
        let col = if Some(i) == lit {
            t::accent()
        } else if v < 0.0 {
            t::BAR_DOWN
        } else {
            t::BAR
        };
        if v < 0.0 {
            let bh = (-v * per).clamp(2.0, down);
            c.rect(bx, y + base + 1.0, bw, bh, 1.0, col);
        } else {
            let bh = if v == 0.0 { 2.0 } else { (v * per).clamp(2.0, up) };
            c.rect(bx, y + base - bh, bw, bh, 1.0, col);
        }
    }
}

/// `OpenColumnChart`'s value words: "12", "8.5", "4.2k", "12k".
pub fn chart_value(v: f64) -> String {
    if v.abs() >= 10_000.0 {
        format!("{}k", (v / 1000.0).round() as i64)
    } else if v.abs() >= 1000.0 {
        format!("{:.1}k", v / 1000.0)
    } else if v == v.round() {
        format!("{}", v.round() as i64)
    } else {
        format!("{v:.1}")
    }
}

/// `OpenColumnChart` with value words over the columns and a word under each: `h` tall in all
/// (18 for the words under, 16 over), columns 55% of their slot. A slot is [`COLUMN_SLOT`] at
/// most and a column [`COLUMN_W`], from the left: two or three sets draw as bars, not as blocks
/// half the page wide.
#[allow(clippy::too_many_arguments)]
pub fn columns(c: &mut Canvas, x: f32, y: f32, w: f32, h: f32, values: &[f64], colors: &[Rgba], under: &[String], gap_fraction: f32) {
    if values.is_empty() {
        return;
    }
    let bottom = y + h - 18.0;
    let top_room = 16.0;
    let n = values.len() as f32;
    let slot = (w / n).min(COLUMN_SLOT);
    let bw = (slot * (1.0 - gap_fraction)).min(COLUMN_W);
    let max = values.iter().copied().fold(0.0, f64::max);
    let max = if max > 0.0 { max } else { 1.0 };
    let ls = ty::chart_label().center();
    for (i, v) in values.iter().enumerate() {
        let bh = ((*v / max) as f32 * (bottom - y - top_room)).max(if *v > 0.0 { 2.0 } else { 0.0 });
        let bx = x + i as f32 * slot + (slot - bw) / 2.0;
        c.rect(bx, bottom - bh, bw, bh, 2.0, colors.get(i).copied().unwrap_or(t::BAR));
        if *v > 0.0 {
            c.text(&chart_value(*v), bx + bw / 2.0, bottom - bh - ls.lh() - 3.0, ls);
        }
        if let Some(s) = under.get(i) {
            c.text(s, bx + bw / 2.0, bottom + 5.0, ls);
        }
    }
}

/// The widest a column chart's slot and its column get.
pub const COLUMN_SLOT: f32 = 52.0;
pub const COLUMN_W: f32 = 26.0;

/// SVG path data for a closed area under `pts` (units) down to `base`: a chart's fill.
pub fn area_path(pts: &[(f32, f32)], base: f32) -> String {
    let mut d = String::new();
    for (i, (px, py)) in pts.iter().enumerate() {
        d.push_str(&format!("{}{px:.2} {py:.2} ", if i == 0 { "M" } else { "L" }));
    }
    if let (Some(f), Some(l)) = (pts.first(), pts.last()) {
        d.push_str(&format!("L{:.2} {base:.2} L{:.2} {base:.2} Z", l.0, f.0));
    }
    d
}

/// A Catmull-Rom curve through `pts` (Kotlin `smoothCurve`), sampled, its y kept in `[lo, hi]`.
pub fn smooth(pts: &[(f32, f32)], lo: f32, hi: f32) -> Vec<(f32, f32)> {
    if pts.len() < 3 {
        return pts.to_vec();
    }
    let mut out = vec![pts[0]];
    for i in 0..pts.len() - 1 {
        let p0 = pts[i.saturating_sub(1)];
        let p1 = pts[i];
        let p2 = pts[i + 1];
        let p3 = pts[(i + 2).min(pts.len() - 1)];
        let c1 = (p1.0 + (p2.0 - p0.0) / 6.0, (p1.1 + (p2.1 - p0.1) / 6.0).clamp(lo, hi));
        let c2 = (p2.0 - (p3.0 - p1.0) / 6.0, (p2.1 - (p3.1 - p1.1) / 6.0).clamp(lo, hi));
        for s in 1..=12 {
            let u = s as f32 / 12.0;
            let v = 1.0 - u;
            let f = |a: f32, b: f32, c: f32, d: f32| v * v * v * a + 3.0 * v * v * u * b + 3.0 * v * u * u * c + u * u * u * d;
            out.push((f(p1.0, c1.0, c2.0, p2.0), f(p1.1, c1.1, c2.1, p2.1)));
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn chart_values_read_as_kotlin_prints_them() {
        assert_eq!(chart_value(12.0), "12");
        assert_eq!(chart_value(8.5), "8.5");
        assert_eq!(chart_value(4220.0), "4.2k");
        assert_eq!(chart_value(12_400.0), "12k");
    }

    #[test]
    fn an_area_closes_on_its_base() {
        let d = area_path(&[(0.0, 5.0), (10.0, 2.0)], 20.0);
        assert!(d.starts_with("M0.00 5.00 L10.00 2.00 L10.00 20.00 L0.00 20.00 Z"), "{d}");
    }
}
