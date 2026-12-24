//! A chart's parts (relay_bus::design::chart): the nodes the engine writes as a chart frame's
//! children, each placed from the data inside the frame's padding. Bars are rects, lines and areas
//! are lines through their points, slices are ellipses' arcs, and every word is a text of a fixed
//! width aligned in the room it labels, so no label needs measuring to line up with its bar. Only
//! the legend's spacing estimates its words (`layout::ESTIMATE_EM`).
//!
//! Every part is `generated`, named `<frame>.<part>` (`spend.bar-0-3`), and given its parent;
//! nothing else is set that the chart does not say, so a text's colour is the canvas's own pick
//! for its ground unless the chart names one.

use super::layout::ESTIMATE_EM;
use super::shapes::smooth_segments;
use relay_bus::design::chart::{Chart, ChartKind};
use relay_bus::design::{Arc, Node, NodeKind, TextAlign};

/// The grid's colour when the chart names none: a grey that reads on light and dark grounds.
pub const GRID: &str = "#8C8C8C40";
/// A mark's, when neither it nor the chart names one.
const MARK: &str = "#8C8C8C";

/// The parts chart frame `frame` draws, in paint order (grid under bars under labels). None when
/// it holds no chart or has no room.
pub fn parts(frame: &Node) -> Vec<Node> {
    let Some(chart) = frame.chart.as_deref() else { return Vec::new() };
    let [t, r, b, l] = frame.padding_edges();
    let room = Room { x: l, y: t, w: (frame.w - l - r).max(0.0), h: (frame.height_at(frame.w).unwrap_or(frame.h) - t - b).max(0.0) };
    if room.w < 8.0 || room.h < 8.0 {
        return Vec::new();
    }
    let mut draw = Draw { frame: &frame.id, chart, out: Vec::new(), size: chart.font_size.unwrap_or(12.0), bounds: room };
    let legend = chart.legend.unwrap_or(chart.kind != ChartKind::Heatmap && (chart.series.len() > 1 || chart.kind.is_ring()));
    let room = if legend { draw.legend(room) } else { room };
    match chart.kind {
        ChartKind::Donut | ChartKind::Pie => draw.ring(room),
        ChartKind::Radar => draw.radar(room),
        ChartKind::Heatmap => draw.heatmap(room),
        ChartKind::Bar if chart.horizontal == Some(true) => draw.across(room),
        _ => draw.axes(room),
    }
    // A bar of no length (a value of 0, or one too small to show) is not drawn: a rect stored
    // 0 tall takes the 100 px a shape added without a size gets (B49), and would cover its stack.
    draw.out.retain(|n| n.kind != NodeKind::Rect || (n.w > 0.0 && n.h > 0.0));
    draw.out
}

#[derive(Clone, Copy)]
struct Room {
    x: f64,
    y: f64,
    w: f64,
    h: f64,
}

struct Draw<'a> {
    frame: &'a str,
    chart: &'a Chart,
    out: Vec<Node>,
    size: f64,
    /// Inside the frame's padding: no word is set past it.
    bounds: Room,
}

/// How a value is written: in full (`$1,240 kcal`), without the words after it (`$1,240`), or
/// short (`$1.2k`), as a dense chart needs.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum Form {
    Full,
    Bare,
    Short,
}

/// The value axis: its ends, and the steps labelled along it.
struct Axis {
    lo: f64,
    hi: f64,
    steps: Vec<f64>,
    decimals: usize,
}

impl Axis {
    /// Where value `v` falls from 0 (`lo`) to 1 (`hi`).
    fn at(&self, v: f64) -> f64 {
        (v - self.lo) / (self.hi - self.lo)
    }
}

impl Draw<'_> {
    fn node(&mut self, kind: NodeKind, part: String, [x, y, w, h]: [f64; 4]) -> &mut Node {
        let mut n = Node::new(kind);
        n.id = format!("{}.{part}", self.frame);
        n.parent = Some(self.frame.to_string());
        (n.x, n.y, n.w, n.h) = (round(x), round(y), round(w.max(0.0)), round(h.max(0.0)));
        n.generated = Some(true);
        self.out.push(n);
        self.out.last_mut().expect("just pushed")
    }

    /// A one-line text `words` in a box `w` wide at (`x`, `y`), aligned as `align` says, moved
    /// (and narrowed, past the frame's width) to stay inside the frame's padding.
    fn words(&mut self, part: String, words: &str, x: f64, y: f64, w: f64, align: TextAlign) -> &mut Node {
        let (size, color, b) = (self.size, self.chart.color.clone(), self.bounds);
        let w = w.min(b.w);
        let x = x.clamp(b.x, b.x + b.w - w);
        let n = self.node(NodeKind::Text, part, [x, y, w, 0.0]);
        n.text = Some(words.to_string());
        (n.font_size, n.align, n.max_lines, n.color) = (Some(size), Some(align), Some(1), color);
        n
    }

    fn line_h(&self) -> f64 {
        (self.size * 1.3).ceil()
    }

    /// A key along the top, wrapping onto more rows as it needs: a swatch and a name per series
    /// (per slice, for a donut or pie). The room below it.
    fn legend(&mut self, room: Room) -> Room {
        let ring = self.chart.kind.is_ring();
        let names: Vec<(String, String)> = if ring {
            self.chart.labels.iter().enumerate().map(|(i, l)| (l.clone(), self.chart.slice_color(i))).collect()
        } else {
            self.chart.series.iter().enumerate().map(|(i, s)| (s.name.clone(), self.chart.series_color(i))).collect()
        };
        let (lh, swatch) = (self.line_h(), (self.size * 0.75).round());
        let (mut x, mut y) = (room.x, room.y);
        for (i, (name, color)) in names.iter().enumerate() {
            let words = estimate(name, self.size);
            let item = swatch + 6.0 + words;
            if x > room.x && x + item > room.x + room.w {
                (x, y) = (room.x, y + lh + 4.0);
            }
            let key = self.node(NodeKind::Rect, format!("key-{i}"), [x, y + (lh - swatch) / 2.0, swatch, swatch]);
            (key.fill, key.radius) = (Some(color.clone()), Some(2.0));
            self.words(format!("name-{i}"), name, x + swatch + 6.0, y, words + 2.0, TextAlign::Left);
            x += item + 16.0;
        }
        let used = y + lh + 12.0 - room.y;
        Room { y: room.y + used, h: (room.h - used).max(0.0), ..room }
    }

    /// The series drawn as `kind`, by number.
    fn of(&self, kind: ChartKind) -> impl Iterator<Item = usize> + '_ {
        let chart = self.chart;
        (0..chart.series.len()).filter(move |j| chart.series_kind(*j) == kind)
    }

    /// The value axis over what the chart draws: its ends (round numbers past the data unless
    /// given) and its steps.
    fn axis(&self) -> Axis {
        let c = self.chart;
        let n = c.labels.len();
        let (mut lo, mut hi) = (0.0_f64, 0.0_f64);
        for i in 0..n {
            // Bars stand on bars and areas on areas; a line is where its values are.
            for kind in [ChartKind::Bar, ChartKind::Area] {
                if c.stacked == Some(true) {
                    let of = |part: fn(f64) -> f64| -> f64 { self.of(kind).filter_map(|j| c.series[j].values[i]).map(part).sum() };
                    (lo, hi) = (lo.min(of(|v| v.min(0.0))), hi.max(of(|v| v.max(0.0))));
                }
            }
            for v in c.series.iter().filter_map(|s| s.values[i]) {
                (lo, hi) = (lo.min(v), hi.max(v));
            }
        }
        for mark in c.marks.iter().flatten() {
            (lo, hi) = (lo.min(mark.value), hi.max(mark.value));
        }
        let (lo, hi) = (c.min.unwrap_or(lo), c.max.unwrap_or(hi));
        let (lo, hi) = if hi > lo { (lo, hi) } else { (lo, lo + 1.0) };
        let ticks = c.ticks.unwrap_or(4);
        if ticks == 0 {
            return Axis { lo, hi, steps: Vec::new(), decimals: c.decimals.unwrap_or(0).into() };
        }
        let step = nice((hi - lo) / f64::from(ticks));
        let lo = if c.min.is_some() { lo } else { (lo / step).floor() * step };
        let hi = if c.max.is_some() { hi } else { (hi / step).ceil() * step };
        let mut steps = Vec::new();
        let mut v = (lo / step).ceil() * step;
        while v <= hi + step * 1e-9 && steps.len() < 64 {
            steps.push(v + 0.0);
            v += step;
        }
        let decimals = c.decimals.map_or_else(|| decimals_of(step), usize::from);
        Axis { lo, hi, steps, decimals }
    }

    /// The values written by bars or points: each, and a stack's totals.
    fn shown(&self) -> Vec<f64> {
        let c = self.chart;
        let mut shown: Vec<f64> = c.series.iter().flat_map(|s| s.values.iter().flatten().copied()).collect();
        if c.stacked == Some(true) {
            shown.extend((0..c.labels.len()).map(|i| c.series.iter().filter_map(|s| s.values[i]).sum::<f64>()));
        }
        shown
    }

    /// The room a value written past a bar lying across takes: the widest of them as estimated,
    /// with room to spare, and at least 48.
    fn value_room(&self) -> f64 {
        if self.chart.values != Some(true) {
            return 48.0;
        }
        self.shown().into_iter().map(|v| estimate(&self.written(v, Form::Full), self.size)).fold(48.0, f64::max)
    }

    /// How the values written over bars or points `slot` px apart are set so the widest fits its
    /// slot: in full, then without the words after them, then short, each at the chart's size or
    /// a point at a time smaller down to three quarters of it (and not under 8); short at that
    /// smallest size when nothing fits, with how far apart the widest needs values to be (its
    /// words without their margin; 0 when every value fits its slot), so that only every so many
    /// are written ([`every`]) rather than words over words.
    fn value_fit(&self, slot: f64) -> (Form, f64, f64) {
        let shown = self.shown();
        let smallest = (self.size * 0.75).floor().max(8.0).min(self.size);
        for form in self.forms(&shown) {
            let mut size = self.size;
            while size >= smallest {
                if shown.iter().all(|v| estimate(&self.written(*v, form), size) <= slot) {
                    return (form, size, 0.0);
                }
                size -= 1.0;
            }
        }
        let form = *self.forms(&shown).last().unwrap_or(&Form::Full);
        let widest = shown.iter().map(|v| estimate(&self.written(*v, form), smallest)).fold(0.0, f64::max);
        (form, smallest, (widest - 4.0).max(0.0))
    }

    /// The forms worth trying for `values`, fullest first: without the words after them only when
    /// there are some, short only when a value is in the thousands.
    fn forms(&self, values: &[f64]) -> Vec<Form> {
        let mut forms = vec![Form::Full];
        if self.chart.suffix.as_deref().is_some_and(|s| !s.is_empty()) {
            forms.push(Form::Bare);
        }
        if values.iter().any(|v| v.abs() >= 1000.0) {
            forms.push(Form::Short);
        }
        forms
    }

    /// Value `v` written as `form`, with the chart's decimals or its own (at most 2).
    fn written(&self, v: f64, form: Form) -> String {
        let decimals = self.chart.decimals.map_or(decimals_of_value(v), usize::from);
        self.value_as(v, decimals, form)
    }

    fn value_as(&self, v: f64, decimals: usize, form: Form) -> String {
        let c = self.chart;
        let figure = if form == Form::Short { short(v, decimals) } else { grouped(v, decimals) };
        // The sign stands before what is written before the number: -$200, not $-200.
        let (sign, figure) = figure.strip_prefix('-').map_or(("", figure.as_str()), |figure| ("-", figure));
        let after = if form == Form::Full { c.suffix.as_deref().unwrap_or("") } else { "" };
        format!("{sign}{}{figure}{after}", c.prefix.as_deref().unwrap_or(""))
    }

    /// A bar, line or area chart with labels along the bottom and values up the left.
    fn axes(&mut self, room: Room) {
        let axis = self.axis();
        let lh = self.line_h();
        let room = self.titled(room, false);
        // The steps' words take at most a quarter of the width when they can: in full, else
        // without the words after them, else short.
        let width = |form: Form| axis.steps.iter().map(|v| estimate(&self.value_as(*v, axis.decimals, form), self.size)).fold(0.0, f64::max) + 8.0;
        let forms = self.forms(&axis.steps);
        let form = forms.iter().copied().find(|f| width(*f) <= room.w * 0.25).unwrap_or(*forms.last().unwrap_or(&Form::Full));
        let gutter = if axis.steps.is_empty() { 0.0 } else { width(form).min(room.w * 0.4) };
        let top = if self.chart.values == Some(true) { lh + 2.0 } else { lh / 2.0 };
        let plot = Room { x: room.x + gutter, y: room.y + top, w: room.w - gutter, h: (room.h - top - lh - 6.0).max(1.0) };
        let y_of = |v: f64| plot.y + plot.h * (1.0 - axis.at(v));
        self.grid(&axis, form, |v| (plot.x, y_of(v), plot.w, 0.0), |d, k, v, label| {
            d.words(format!("tick-{k}"), label, room.x, y_of(v) - lh / 2.0, gutter - 8.0, TextAlign::Right);
        });
        let n = self.chart.labels.len();
        let band = plot.w / n as f64;
        for i in 0..n {
            let label = self.chart.labels[i].clone();
            self.words(format!("label-{i}"), &label, plot.x + band * i as f64, plot.y + plot.h + 6.0, band, TextAlign::Center);
        }
        // Areas under bars under lines, so none hides another's.
        self.lines(&axis, plot, band, ChartKind::Area);
        self.bars(&axis, plot, band, false);
        self.lines(&axis, plot, band, ChartKind::Line);
        self.marks(&axis, plot, false);
    }

    /// The axes' titles, the values' over them and the labels' under them; the room between.
    /// In a chart lying across it is the labels that stand up the left.
    fn titled(&mut self, room: Room, across: bool) -> Room {
        let lh = self.line_h();
        let (x, y) = (self.chart.x_title.clone(), self.chart.y_title.clone());
        let (over, under) = if across { (x, y) } else { (y, x) };
        let mut room = room;
        if let Some(words) = over.filter(|words| !words.is_empty()) {
            self.words(if across { "x-title" } else { "y-title" }.into(), &words, room.x, room.y, room.w, TextAlign::Left);
            room = Room { y: room.y + lh + 4.0, h: (room.h - lh - 4.0).max(1.0), ..room };
        }
        if let Some(words) = under.filter(|words| !words.is_empty()) {
            self.words(if across { "y-title" } else { "x-title" }.into(), &words, room.x, room.y + room.h - lh, room.w, TextAlign::Center);
            room.h = (room.h - lh - 4.0).max(1.0);
        }
        room
    }

    /// A dashed line at each of the chart's marks that its axis reaches, its words over its end.
    fn marks(&mut self, axis: &Axis, plot: Room, across: bool) {
        let lh = self.line_h();
        for (k, mark) in self.chart.marks.iter().flatten().enumerate() {
            let at = axis.at(mark.value);
            if !(0.0..=1.0).contains(&at) {
                continue;
            }
            let color = mark.color.clone().or_else(|| self.chart.color.clone()).unwrap_or_else(|| MARK.into());
            let [x, y, w, h] = if across { [plot.x + plot.w * at, plot.y, 0.0, plot.h] } else { [plot.x, plot.y + plot.h * (1.0 - at), plot.w, 0.0] };
            let line = self.node(NodeKind::Line, format!("mark-{k}"), [x, y, w, h]);
            line.points = Some(vec![[0.0, 0.0], [round(w), round(h)]]);
            (line.stroke, line.stroke_width, line.dash) = (Some(color.clone()), Some(1.5), Some(vec![5.0, 4.0]));
            if let Some(words) = mark.label.as_deref().filter(|words| !words.is_empty()) {
                let wide = estimate(words, self.size);
                let (x, y) = if across { (x + 4.0, plot.y) } else { (plot.x + plot.w - wide, if y - lh - 2.0 >= self.bounds.y { y - lh - 2.0 } else { y + 2.0 }) };
                self.words(format!("mark-name-{k}"), words, x, y, wide, if across { TextAlign::Left } else { TextAlign::Right }).color = Some(color);
            }
        }
    }

    /// A bar chart lying across: labels down the left, values along the bottom.
    fn across(&mut self, room: Room) {
        let axis = self.axis();
        let lh = self.line_h();
        let room = self.titled(room, true);
        let gutter = self.chart.labels.iter().map(|l| estimate(l, self.size)).fold(0.0, f64::max);
        let gutter = (gutter + 8.0).min(room.w * 0.4);
        // Room past the longest bar for its value, 4 px from its end.
        let right = if self.chart.values == Some(true) { self.value_room() + 4.0 } else { 12.0 };
        let plot = Room { x: room.x + gutter, y: room.y, w: (room.w - gutter - right).max(1.0), h: (room.h - lh - 6.0).max(1.0) };
        let x_of = |v: f64| plot.x + plot.w * axis.at(v);
        self.grid(&axis, Form::Full, |v| (x_of(v), plot.y, 0.0, plot.h), |d, k, v, label| {
            // Centred under its step, unless that would pass an end of the room: then flush with it.
            let x = x_of(v);
            let (at, align) = if x - 40.0 < room.x {
                (room.x, TextAlign::Left)
            } else if x + 40.0 > room.x + room.w {
                ((room.x + room.w - 80.0).max(room.x), TextAlign::Right)
            } else {
                (x - 40.0, TextAlign::Center)
            };
            d.words(format!("tick-{k}"), label, at, plot.y + plot.h + 6.0, 80.0_f64.min(room.w), align);
        });
        let n = self.chart.labels.len();
        let band = plot.h / n as f64;
        for i in 0..n {
            let label = self.chart.labels[i].clone();
            self.words(format!("label-{i}"), &label, room.x, plot.y + band * (i as f64 + 0.5) - lh / 2.0, gutter - 8.0, TextAlign::Right);
        }
        self.bars(&axis, plot, band, true);
        self.marks(&axis, plot, true);
    }

    /// A line at each step of `axis` (`at` gives its start and its length across or down) and its
    /// label (`label`), unless the chart has no grid.
    fn grid(&mut self, axis: &Axis, form: Form, at: impl Fn(f64) -> (f64, f64, f64, f64), label: impl Fn(&mut Self, usize, f64, &str)) {
        let grid = self.chart.grid != Some(false);
        let color = self.chart.grid_color.clone().unwrap_or_else(|| GRID.to_string());
        for (k, v) in axis.steps.iter().enumerate() {
            let (x, y, w, h) = at(*v);
            if grid {
                let line = self.node(NodeKind::Line, format!("grid-{k}"), [x, y, w, h]);
                line.points = Some(vec![[0.0, 0.0], [round(w), round(h)]]);
                (line.stroke, line.stroke_width) = (Some(color.clone()), Some(1.0));
            }
            let words = self.value_as(*v, axis.decimals, form);
            label(self, k, *v, &words);
        }
    }

    /// The bars, side by side or stacked, up from the axis' zero (or its lowest end above zero),
    /// or across when `across`; each value written past its bar when the chart says.
    fn bars(&mut self, axis: &Axis, plot: Room, band: f64, across: bool) {
        let c = self.chart;
        let stacked = c.stacked == Some(true);
        let mine: Vec<usize> = self.of(ChartKind::Bar).collect();
        let m = mine.len();
        if m == 0 {
            return;
        }
        let group = band * (1.0 - c.gap.unwrap_or(0.3));
        let thick = if stacked { group } else { group / m as f64 };
        let zero = axis.at(0.0_f64.clamp(axis.lo, axis.hi));
        let (lh, room) = (self.line_h(), self.value_room());
        // Standing up, each value has its bar's share of the label's room.
        let slot = if stacked { band } else { band / m as f64 };
        let (form, size, need) = if across { (Form::Full, self.size, 0.0) } else { self.value_fit(slot) };
        // Side by side, a label's bars stand `thick` apart: the values are counted along them all.
        let every = every(need, if stacked || m == 1 { band } else { thick });
        for i in 0..c.labels.len() {
            let (mut up, mut down) = (0.0_f64, 0.0_f64);
            for (place, &j) in mine.iter().enumerate() {
                let Some(v) = c.series[j].values[i] else { continue };
                let (from, to) = if stacked {
                    let base = if v >= 0.0 { up } else { down };
                    if v >= 0.0 { up += v } else { down += v };
                    (axis.at(base.clamp(axis.lo, axis.hi)), axis.at((base + v).clamp(axis.lo, axis.hi)))
                } else {
                    (zero, axis.at(v.clamp(axis.lo, axis.hi)))
                };
                let (a, b) = (from.min(to), from.max(to));
                let offset = band * i as f64 + (band - group) / 2.0 + if stacked { 0.0 } else { thick * place as f64 };
                let rect = if across {
                    [plot.x + plot.w * a, plot.y + offset, plot.w * (b - a), thick]
                } else {
                    [plot.x + offset, plot.y + plot.h * (1.0 - b), thick, plot.h * (b - a)]
                };
                // A stack rounds only its outer end: the last segment its side of zero.
                let after = || mine[place + 1..].iter().filter_map(|&k| c.series[k].values[i]);
                let outer = !stacked || after().all(|other| (other >= 0.0) != (v >= 0.0) || other == 0.0);
                let corner = if outer { (thick / 4.0).min(4.0).round() } else { 0.0 };
                // The rounded end is the one away from the axis.
                let radii = match (across, v >= 0.0) {
                    (false, true) => [corner, corner, 0.0, 0.0],
                    (false, false) => [0.0, 0.0, corner, corner],
                    (true, true) => [0.0, corner, corner, 0.0],
                    (true, false) => [corner, 0.0, 0.0, corner],
                };
                let color = c.value_color(j, i);
                let bar = self.node(NodeKind::Rect, format!("bar-{j}-{i}"), rect);
                (bar.fill, bar.radii) = (Some(color), Some(radii));
                let nth = if stacked { i } else { i * m + place };
                if c.values == Some(true) && (!stacked || after().next().is_none()) && nth % every == 0 {
                    let shown = if stacked { up + down } else { v };
                    let words = self.written(shown, form);
                    let [x, y, w, h] = rect;
                    if across {
                        let end = if v >= 0.0 { x + w + 4.0 } else { x - 4.0 - room };
                        let align = if v >= 0.0 { TextAlign::Left } else { TextAlign::Right };
                        self.words(format!("value-{j}-{i}"), &words, end, y + h / 2.0 - lh / 2.0, room, align);
                    } else {
                        let wide = slot.max(estimate(&words, size));
                        let at = if v >= 0.0 { y - lh - 2.0 } else { y + h + 2.0 };
                        self.words(format!("value-{j}-{i}"), &words, x + thick / 2.0 - wide / 2.0, at, wide, TextAlign::Center).font_size = Some(size);
                    }
                }
            }
        }
    }

    /// A line through the points of each series drawn as `kind`, at the middle of each label's
    /// room and broken where it has no value, an area under it for an area (down to zero, or to
    /// the one it is stacked on), a dot at each point and each value above it as asked.
    fn lines(&mut self, axis: &Axis, plot: Room, band: f64, kind: ChartKind) {
        let c = self.chart;
        let lh = self.line_h();
        let (form, size, need) = self.value_fit(band);
        let every = every(need, band);
        let smooth = c.smooth == Some(true);
        let y_of = |v: f64| round(plot.y + plot.h * (1.0 - axis.at(v.clamp(axis.lo, axis.hi))));
        let x_of = |i: usize| round(plot.x + band * (i as f64 + 0.5));
        let stacked = kind == ChartKind::Area && c.stacked == Some(true);
        // What the areas so far reach at each label.
        let mut under = vec![0.0_f64; c.labels.len()];
        for j in self.of(kind).collect::<Vec<_>>() {
            let s = &c.series[j];
            let color = c.series_color(j);
            let tops: Vec<Option<f64>> = s.values.iter().zip(&under).map(|(v, base)| v.map(|v| if stacked { base + v } else { v })).collect();
            let points: Vec<Option<[f64; 2]>> = tops.iter().enumerate().map(|(i, v)| v.map(|v| [x_of(i), y_of(v)])).collect();
            // Each stretch of labels that have a value, one after another.
            let mut runs: Vec<Vec<usize>> = Vec::new();
            for i in (0..points.len()).filter(|&i| points[i].is_some()) {
                match runs.last_mut().filter(|run| run.last() == Some(&(i - i.min(1))) && i > 0) {
                    Some(run) => run.push(i),
                    None => runs.push(vec![i]),
                }
            }
            for (k, run) in runs.iter().filter(|run| run.len() > 1).enumerate() {
                let part = |name: &str| if k == 0 { format!("{name}-{j}") } else { format!("{name}-{j}-part-{k}") };
                let line: Vec<[f64; 2]> = run.iter().filter_map(|&i| points[i]).collect();
                if kind == ChartKind::Area {
                    let floor: Vec<[f64; 2]> = if stacked { run.iter().map(|&i| [x_of(i), y_of(under[i])]).collect() } else { vec![[line[0][0], y_of(0.0)], [line[line.len() - 1][0], y_of(0.0)]] };
                    // Under a smooth line its fill is as smooth, but not its corners.
                    let mut shape = if smooth { curved(&line) } else { line.clone() };
                    shape.extend(if smooth && stacked { curved(&floor) } else { floor }.into_iter().rev());
                    let area = self.line_through(part("area"), &shape);
                    let opacity = if stacked { 0.45 } else { 0.2 };
                    (area.fill, area.closed, area.stroke_width, area.opacity) = (Some(color.clone()), Some(true), Some(0.0), Some(opacity));
                }
                let line = self.line_through(part("line"), &line);
                (line.stroke, line.stroke_width) = (Some(color.clone()), Some(2.0));
                line.smooth = smooth.then_some(true);
            }
            for (i, point) in points.iter().enumerate() {
                let (Some([x, y]), Some(v)) = (*point, s.values[i]) else { continue };
                // A point with a colour of its own is shown, so a line can mark one; and one with
                // no neighbour, which no line runs through.
                let own = s.colors.as_ref().and_then(|cs| cs.get(i)).is_some_and(Option::is_some);
                if c.points == Some(true) || own || runs.iter().any(|run| run.as_slice() == [i]) {
                    let dot = self.node(NodeKind::Ellipse, format!("dot-{j}-{i}"), [x - 3.0, y - 3.0, 6.0, 6.0]);
                    dot.fill = Some(c.value_color(j, i));
                }
                if c.values == Some(true) && i % every == 0 {
                    let words = self.written(v, form);
                    let wide = band.max(estimate(&words, size));
                    self.words(format!("value-{j}-{i}"), &words, x - wide / 2.0, y - lh - 4.0, wide, TextAlign::Center).font_size = Some(size);
                }
            }
            if stacked {
                under = tops.iter().zip(&under).map(|(top, base)| top.unwrap_or(*base)).collect();
            }
        }
    }

    /// A radar: rings at the axis' steps, a spoke to each label, each series an outline through
    /// its values with a faint fill.
    fn radar(&mut self, room: Room) {
        let c = self.chart;
        let axis = self.axis();
        let (n, lh) = (c.labels.len(), self.line_h());
        let widest = c.labels.iter().map(|l| estimate(l, self.size)).fold(0.0, f64::max).min(room.w * 0.3);
        let r = ((room.w - 2.0 * (widest + 6.0)).min(room.h - 2.0 * (lh + 4.0)) / 2.0).max(4.0);
        let (cx, cy) = (room.x + room.w / 2.0, room.y + room.h / 2.0);
        let at = |i: usize, share: f64| {
            let turn = std::f64::consts::TAU * i as f64 / n as f64;
            [cx + r * share * turn.sin(), cy - r * share * turn.cos()]
        };
        let grid = c.grid_color.clone().unwrap_or_else(|| GRID.to_string());
        if c.grid != Some(false) {
            for (k, v) in axis.steps.iter().enumerate().filter(|(_, v)| axis.at(**v) > 0.0) {
                let ring: Vec<[f64; 2]> = (0..n).map(|i| at(i, axis.at(*v))).collect();
                let ring = self.line_through(format!("grid-{k}"), &ring);
                (ring.stroke, ring.stroke_width, ring.closed) = (Some(grid.clone()), Some(1.0), Some(true));
            }
            for i in 0..n {
                let spoke = self.line_through(format!("spoke-{i}"), &[[cx, cy], at(i, 1.0)]);
                (spoke.stroke, spoke.stroke_width) = (Some(grid.clone()), Some(1.0));
            }
        }
        for j in 0..c.series.len() {
            // A label with no value is passed over: the outline runs from its neighbours.
            let points: Vec<(usize, [f64; 2])> = c.series[j].values.iter().enumerate()
                .filter_map(|(i, v)| Some((i, at(i, axis.at((*v)?.clamp(axis.lo, axis.hi)))))).collect();
            let color = c.series_color(j);
            if points.len() > 1 {
                let outline: Vec<[f64; 2]> = points.iter().map(|(_, p)| *p).collect();
                let area = self.line_through(format!("area-{j}"), &outline);
                (area.fill, area.closed, area.stroke_width, area.opacity) = (Some(color.clone()), Some(true), Some(0.0), Some(0.2));
                let line = self.line_through(format!("line-{j}"), &outline);
                (line.stroke, line.closed, line.stroke_width) = (Some(color), Some(true), Some(2.0));
            }
            for (i, [x, y]) in points {
                if c.points == Some(true) || c.series[j].colors.as_ref().is_some_and(|colors| colors[i].is_some()) {
                    self.node(NodeKind::Ellipse, format!("dot-{j}-{i}"), [x - 3.0, y - 3.0, 6.0, 6.0]).fill = Some(c.value_color(j, i));
                }
            }
        }
        for i in 0..n {
            let [x, y] = at(i, 1.0 + 6.0 / r);
            let side = (x - cx) / r;
            let align = if side > 0.1 { TextAlign::Left } else if side < -0.1 { TextAlign::Right } else { TextAlign::Center };
            let left = match align { TextAlign::Left => x, TextAlign::Right => x - widest, TextAlign::Center => x - widest / 2.0 };
            // Above the top one, below the bottom one, beside the rest.
            let top = y - lh / 2.0 + (y - cy) / r * lh / 2.0;
            let label = c.labels[i].clone();
            self.words(format!("label-{i}"), &label, left, top, widest, align);
        }
        if c.values == Some(true) {
            for (k, v) in axis.steps.iter().enumerate().filter(|(_, v)| axis.at(**v) > 0.0) {
                let words = self.value_as(*v, axis.decimals, Form::Short);
                self.words(format!("tick-{k}"), &words, cx + 4.0, cy - r * axis.at(*v) - lh / 2.0, estimate(&words, self.size), TextAlign::Left);
            }
        }
    }

    /// A heatmap: a row per series, a square per label, its colour the series' at an opacity
    /// from the least value's to the greatest's.
    fn heatmap(&mut self, room: Room) {
        let c = self.chart;
        let room = self.titled(room, false);
        let (n, m, lh) = (c.labels.len(), c.series.len(), self.line_h());
        let named = c.series.iter().any(|s| !s.name.is_empty());
        let gutter = if named { (c.series.iter().map(|s| estimate(&s.name, self.size)).fold(0.0, f64::max) + 8.0).min(room.w * 0.4) } else { 0.0 };
        let all = || c.series.iter().flat_map(|s| s.values.iter().flatten().copied());
        let lo = c.min.unwrap_or_else(|| all().fold(f64::INFINITY, f64::min).min(0.0));
        let hi = c.max.unwrap_or_else(|| all().fold(f64::NEG_INFINITY, f64::max));
        let (wide, high) = ((room.w - gutter) / n as f64, (room.h - lh - 6.0).max(1.0) / m as f64);
        let between = (wide.min(high) * c.gap.unwrap_or(0.1).min(0.9)).min(6.0);
        let (form, size, need) = self.value_fit(wide - between);
        for j in 0..m {
            let y = room.y + high * j as f64;
            if named {
                let name = c.series[j].name.clone();
                self.words(format!("name-{j}"), &name, room.x, y + high / 2.0 - lh / 2.0, gutter - 8.0, TextAlign::Right);
            }
            for i in 0..n {
                let x = room.x + gutter + wide * i as f64;
                let value = c.series[j].values[i];
                let own = c.series[j].colors.as_ref().is_some_and(|colors| colors[i].is_some());
                // One hue for all of them, so a square's strength alone says its value.
                let color = if own { c.value_color(j, i) } else { c.series[j].color.clone().unwrap_or_else(|| c.palette_color(0)) };
                let share = value.map(|v| if hi > lo { ((v - lo) / (hi - lo)).clamp(0.0, 1.0) } else { 1.0 });
                let cell = self.node(NodeKind::Rect, format!("cell-{j}-{i}"), [x + between / 2.0, y + between / 2.0, wide - between, high - between]);
                (cell.fill, cell.radius) = (Some(if share.is_some() { color.clone() } else { GRID.into() }), Some((wide.min(high) / 6.0).min(4.0).round()));
                let cell_opacity = share.map(|share| ((0.12 + 0.88 * share) * 100.0).round() / 100.0).filter(|_| !own);
                cell.opacity = cell_opacity;
                if let Some(v) = value.filter(|_| c.values == Some(true) && need <= 0.0 && high - between >= size * 1.2) {
                    let words = self.written(v, form);
                    // Dark or light, whichever reads on the square: on its colour as strong as it
                    // is there, over a light ground.
                    let part = if own { 1.0 } else { cell_opacity.unwrap_or(1.0) };
                    let [r, g, b, _] = relay_bus::design::parse_color(&color).unwrap_or([0, 0, 0, 255]);
                    let over = |c: u8| (f64::from(c) * part + 255.0 * (1.0 - part)).round() as u8;
                    let ground = format!("#{:02X}{:02X}{:02X}", over(r), over(g), over(b));
                    let text = self.words(format!("value-{j}-{i}"), &words, x + between / 2.0, y + high / 2.0 - lh / 2.0, wide - between, TextAlign::Center);
                    text.font_size = Some(size);
                    // The faintest squares show what is under the chart, and take the colour it gives.
                    if part > 0.3 {
                        let better = |a: &'static str, b: &'static str| if super::color::contrast(a, &ground) >= super::color::contrast(b, &ground) { a } else { b };
                        text.color = Some(better("#111111", "#FFFFFF").into());
                    }
                }
            }
        }
        // Every so many labels when all of them do not fit.
        let widest = c.labels.iter().map(|l| estimate(l, self.size)).fold(0.0, f64::max);
        let each = every(if widest > wide { widest } else { 0.0 }, wide);
        for i in (0..n).filter(|i| i % each == 0) {
            let label = c.labels[i].clone();
            let room_for = wide * each as f64;
            let middle = room.x + gutter + wide * (i as f64 + 0.5);
            self.words(format!("label-{i}"), &label, middle - room_for / 2.0, room.y + high * m as f64 + 6.0, room_for, TextAlign::Center);
        }
    }

    /// A line through `points` (in the frame's coordinates), its box around them.
    fn line_through(&mut self, part: String, points: &[[f64; 2]]) -> &mut Node {
        let (x0, y0) = points.iter().fold((f64::MAX, f64::MAX), |(x, y), p| (x.min(p[0]), y.min(p[1])));
        let (x1, y1) = points.iter().fold((f64::MIN, f64::MIN), |(x, y), p| (x.max(p[0]), y.max(p[1])));
        let line = self.node(NodeKind::Line, part, [x0, y0, x1 - x0, y1 - y0]);
        line.points = Some(points.iter().map(|p| [round(p[0] - x0), round(p[1] - y0)]).collect());
        line
    }

    /// A donut or pie: a slice per label of the first series, clockwise from the top, its centre
    /// words in the hole, each slice's share written on it as asked.
    fn ring(&mut self, room: Room) {
        let c = self.chart;
        let d = room.w.min(room.h);
        let (cx, cy, r) = (room.x + room.w / 2.0, room.y + room.h / 2.0, d / 2.0);
        let inner = if c.kind == ChartKind::Pie { 0.0 } else { c.inner.unwrap_or(0.6) };
        let values = &c.series[0].values;
        let total: f64 = values.iter().flatten().sum();
        let lh = self.line_h();
        let mut start = 0.0;
        for (i, v) in values.iter().enumerate().filter_map(|(i, v)| Some((i, (*v)?))) {
            let sweep = 360.0 * v / total;
            if sweep <= 0.0 {
                continue;
            }
            let color = c.slice_color(i);
            let slice = self.node(NodeKind::Ellipse, format!("slice-{i}"), [cx - r, cy - r, d, d]);
            slice.fill = Some(color);
            slice.arc = Some(Arc { start, sweep: sweep.min(360.0), inner, cap: None });
            if c.values == Some(true) && sweep >= 12.0 {
                let mid = (start + sweep / 2.0).to_radians();
                let at = r * (1.0 + inner) / 2.0;
                let (x, y) = (cx + at * mid.sin(), cy - at * mid.cos());
                let share = format!("{}%", (v / total * 100.0).round());
                let n = self.words(format!("value-{i}"), &share, x - 24.0, y - lh / 2.0, 48.0, TextAlign::Center);
                n.color = Some(c.color.clone().unwrap_or_else(|| "#FFFFFF".into()));
            }
            start += sweep;
        }
        if let Some(center) = c.center.clone().filter(|_| inner > 0.0) {
            let size = (self.size * 1.6).round();
            let hole = 2.0 * r * inner;
            let n = self.words("center".into(), &center, cx - hole / 2.0, cy - size * 0.65, hole, TextAlign::Center);
            (n.font_size, n.font_weight) = (Some(size), Some(600));
        }
    }
}

/// The points along the smooth line through `points`, as the painter curves one.
fn curved(points: &[[f64; 2]]) -> Vec<[f64; 2]> {
    let from: Vec<(f64, f64)> = points.iter().map(|p| (p[0], p[1])).collect();
    let mut out = vec![points[0]];
    let mut a = from[0];
    for [b, c, d] in smooth_segments(&from, false) {
        for step in 1..=8 {
            let u = f64::from(step) / 8.0;
            let v = 1.0 - u;
            let (p, q, r, s) = (v * v * v, 3.0 * v * v * u, 3.0 * v * u * u, u * u * u);
            out.push([p * a.0 + q * b.0 + r * c.0 + s * d.0, p * a.1 + q * b.1 + r * c.1 + s * d.1]);
        }
        a = d;
    }
    out
}

/// A round step near `raw`: 1, 2 or 5 times a power of ten.
fn nice(raw: f64) -> f64 {
    if raw.is_nan() || raw <= 0.0 || !raw.is_finite() {
        return 1.0;
    }
    let pow = 10f64.powf(raw.log10().floor());
    let f = raw / pow;
    let n = if f <= 1.0 { 1.0 } else if f <= 2.0 { 2.0 } else if f <= 5.0 { 5.0 } else { 10.0 };
    n * pow
}

/// The decimals a step needs to be written exactly (0.25 needs 2), at most 6.
fn decimals_of(step: f64) -> usize {
    (0..=6).find(|d| ((step * 10f64.powi(*d as i32)).round() - step * 10f64.powi(*d as i32)).abs() < 1e-6).unwrap_or(6)
}

/// The decimals a value needs, at most 2.
fn decimals_of_value(v: f64) -> usize {
    decimals_of(v).min(2)
}

/// `v` with `decimals` decimals and its thousands grouped by commas (`-1,240.50`).
fn grouped(v: f64, decimals: usize) -> String {
    let text = format!("{:.*}", decimals, v.abs());
    let (whole, frac) = text.split_once('.').map_or((text.as_str(), None), |(w, f)| (w, Some(f)));
    let mut out = String::new();
    for (i, ch) in whole.chars().enumerate() {
        if i > 0 && (whole.len() - i) % 3 == 0 {
            out.push(',');
        }
        out.push(ch);
    }
    if let Some(frac) = frac {
        out.push('.');
        out.push_str(frac);
    }
    let zero = out.chars().all(|c| matches!(c, '0' | ',' | '.'));
    if v < 0.0 && !zero { format!("-{out}") } else { out }
}

/// `v` short, as a dense chart writes it: in thousands, millions or billions with a decimal when
/// it has fewer than three figures (`7.3k`, `12k`, `1.2M`), else with `decimals`.
fn short(v: f64, decimals: usize) -> String {
    let a = v.abs();
    let (n, unit) = match a {
        a if a >= 1e9 => (v / 1e9, "B"),
        a if a >= 1e6 => (v / 1e6, "M"),
        a if a >= 1e3 => (v / 1e3, "k"),
        _ => return grouped(v, decimals),
    };
    // Halves round away from zero, as people round: 7,250 is 7.3k.
    let tenths = (n * 10.0).round() / 10.0;
    let text = if tenths.abs() < 100.0 { format!("{tenths:.1}") } else { format!("{:.0}", n.round()) };
    format!("{}{unit}", text.strip_suffix(".0").unwrap_or(&text))
}

/// About how wide `words` are at `size` px, with room to spare: 4 px over the per-character
/// guess, which short words with wide capitals ("Mon" at 12 px) otherwise outgrow and are cut
/// with an ellipsis.
fn estimate(words: &str, size: f64) -> f64 {
    (words.chars().count() as f64 * size * (ESTIMATE_EM + 0.07)).ceil() + 4.0
}

/// Write every how many values, `pitch` px apart, that need `need` px between their middles: 1
/// when every one fits.
fn every(need: f64, pitch: f64) -> usize {
    if need <= 0.0 {
        1
    } else if pitch > 0.0 {
        (need / pitch).ceil().clamp(1.0, 1e6) as usize
    } else {
        usize::MAX
    }
}

fn round(v: f64) -> f64 {
    (v * 2.0).round() / 2.0
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn frame(chart: serde_json::Value, w: f64, h: f64) -> Node {
        let mut n = Node::new(NodeKind::Frame);
        (n.id, n.w, n.h) = ("spend".into(), w, h);
        n.chart = Some(Box::new(serde_json::from_value(chart).unwrap()));
        n
    }

    fn part<'a>(parts: &'a [Node], id: &str) -> &'a Node {
        parts.iter().find(|n| n.id == format!("spend.{id}")).unwrap_or_else(|| panic!("no {id} in {:?}", parts.iter().map(|n| &n.id).collect::<Vec<_>>()))
    }

    #[test]
    fn numbers_read_as_people_write_them() {
        assert_eq!((nice(23.0), nice(0.3), nice(140.0), nice(7.0)), (50.0, 0.5, 200.0, 10.0));
        assert_eq!((decimals_of(50.0), decimals_of(0.25), decimals_of(0.5)), (0, 2, 1));
        assert_eq!((grouped(1240.5, 2), grouped(-1_234_567.0, 0), grouped(-0.001, 1), grouped(999.0, 0)), ("1,240.50".into(), "-1,234,567".into(), "0.0".into(), "999".into()));
    }

    /// A label with no value breaks its line and draws no bar; a lone value is a dot; a sum below
    /// zero has its sign before its currency.
    #[test]
    fn a_gap_in_the_data_is_a_gap() {
        let f = frame(json!({"kind": "line", "labels": ["a", "b", "c", "d", "e"], "series": [{"values": [-200, 5, null, null, 9]}], "prefix": "$", "values": true}), 400.0, 240.0);
        let line = parts(&f);
        assert_eq!(part(&line, "line-0").points.as_ref().unwrap().len(), 2);
        assert_eq!(part(&line, "dot-0-4").kind, NodeKind::Ellipse);
        assert_eq!(part(&line, "value-0-0").text.as_deref(), Some("-$200"));
        assert!(line.iter().all(|n| n.id != "spend.value-0-2" && n.id != "spend.line-0-part-1"));
        let bars = parts(&frame(json!({"kind": "bar", "labels": ["a", "b"], "series": [{"values": [4, null]}]}), 400.0, 240.0));
        assert!(bars.iter().any(|n| n.id == "spend.bar-0-0") && bars.iter().all(|n| n.id != "spend.bar-0-1"));
    }

    #[test]
    fn lines_over_bars_marks_and_titles_share_one_axis() {
        let f = frame(json!({"kind": "bar", "labels": ["a", "b", "c"], "series": [{"name": "Spent", "values": [10, 20, 30]}, {"name": "Plan", "values": [15, 15, 15], "kind": "line"}],
            "marks": [{"value": 45, "label": "Limit"}], "x_title": "Month", "y_title": "Dollars"}), 400.0, 240.0);
        let parts = parts(&f);
        let (bar, line, mark) = (part(&parts, "bar-0-1"), part(&parts, "line-1"), part(&parts, "mark-0"));
        // One series of bars has each label's room to itself.
        assert!(bar.w > 60.0 && parts.iter().all(|n| !n.id.contains("bar-1-")), "{bar:?}");
        assert!(mark.y < bar.y && bar.y < line.y, "45 over 20 over 15");
        assert_eq!(part(&parts, "mark-name-0").text.as_deref(), Some("Limit"));
        assert!(part(&parts, "x-title").y > part(&parts, "label-0").y && part(&parts, "y-title").y < mark.y);
    }

    #[test]
    fn stacked_areas_stand_on_each_other_and_a_smooth_line_has_a_smooth_fill() {
        let f = frame(json!({"kind": "area", "stacked": true, "labels": ["a", "b", "c"], "series": [{"values": [1, 2, 1]}, {"values": [2, 2, 2]}]}), 400.0, 240.0);
        let both = parts(&f);
        let bottom = |n: &Node| n.y + n.h;
        assert!(bottom(part(&both, "line-1")) < part(&both, "line-0").y + part(&both, "line-0").h, "it stands on the first");
        assert_eq!(part(&both, "area-1").points.as_ref().unwrap().len(), 6);
        let smooth = parts(&frame(json!({"kind": "area", "smooth": true, "labels": ["a", "b", "c"], "series": [{"values": [1, 2, 1]}]}), 400.0, 240.0));
        assert!(part(&smooth, "area-0").points.as_ref().unwrap().len() > 12);
    }

    #[test]
    fn a_radar_and_a_heatmap_stay_inside_their_frame() {
        let series = json!([{"name": "Ann", "values": [3, 5, 4, null, 2]}, {"name": "Bo", "values": [1, 2, 5, 4, 4]}]);
        for kind in ["radar", "heatmap"] {
            let f = frame(json!({"kind": kind, "values": true, "labels": ["Speed", "Power", "Range", "Comfort", "Price"], "series": series}), 360.0, 260.0);
            f.chart.as_ref().unwrap().check().unwrap();
            let parts = parts(&f);
            for n in parts.iter().filter(|n| n.kind != NodeKind::Text) {
                assert!(n.x >= 0.0 && n.y >= 0.0 && n.x + n.w <= 360.0 && n.y + n.h <= 260.0, "{kind}: {} at {} {} {} {}", n.id, n.x, n.y, n.w, n.h);
            }
            assert_eq!((0..5).filter(|i| parts.iter().any(|n| n.id == format!("spend.label-{i}"))).count(), 5, "{kind}");
        }
        let heat = parts(&frame(json!({"kind": "heatmap", "labels": ["a", "b"], "series": [{"values": [0, 10]}]}), 200.0, 80.0));
        assert_eq!((part(&heat, "cell-0-0").opacity, part(&heat, "cell-0-1").opacity), (Some(0.12), Some(1.0)));
    }

    /// Bars stand on zero in the middle of their label's room, the tallest under a round top,
    /// each label exactly as wide as its room; the grid and its values are round steps.
    #[test]
    fn bars_line_up_with_their_labels() {
        let f = frame(json!({"kind": "bar", "labels": ["Jan", "Feb", "Mar", "Apr"], "series": [{"name": "Spent", "values": [420, 380, 515, 0]}], "prefix": "$"}), 400.0, 240.0);
        let parts = parts(&f);
        assert!(parts.iter().all(|n| n.generated == Some(true) && n.parent.as_deref() == Some("spend")));
        let ticks: Vec<&str> = (0..).map_while(|k| parts.iter().find(|n| n.id == format!("spend.tick-{k}"))).map(|n| n.text.as_deref().unwrap()).collect();
        assert_eq!(ticks, ["$0", "$200", "$400", "$600"]);
        for i in 0..3 {
            let (label, bar) = (part(&parts, &format!("label-{i}")), part(&parts, &format!("bar-0-{i}")));
            let (mid_label, mid_bar) = (label.x + label.w / 2.0, bar.x + bar.w / 2.0);
            assert!((mid_label - mid_bar).abs() <= 0.5, "label {i} at {mid_label}, its bar at {mid_bar}");
            assert_eq!(label.align, Some(TextAlign::Center));
        }
        let (mar, zero) = (part(&parts, "bar-0-2"), part(&parts, "grid-0"));
        assert!((mar.y + mar.h - zero.y).abs() <= 0.5, "it stands on the zero line");
        let top = part(&parts, "grid-3");
        assert!(mar.y > top.y, "under the round top");
        assert!(parts.iter().all(|n| n.id != "spend.bar-0-3"), "a 0 draws no bar");
        assert!(parts.iter().all(|n| !n.id.contains("key-")), "one series, no legend");
    }

    /// Seven days of "7,250 kcal" over bars in 220 to 300 px: the values are set smaller,
    /// without their unit or short until none runs into the next, and every word stays inside the
    /// frame. A line chart with no padding keeps its end values inside too.
    #[test]
    fn dense_values_fit_their_bars() {
        let kcal = json!([{"name": "Burned", "values": [7250, 6890, 7410, 5980, 7020, 8130, 6640]}]);
        for w in [220.0, 260.0, 300.0] {
            for kind in ["bar", "line"] {
                let chart = json!({"kind": kind, "values": true, "suffix": " kcal", "labels": ["M", "T", "W", "T", "F", "S", "S"], "series": kcal});
                let parts = parts(&frame(chart, w, 180.0));
                let values: Vec<&Node> = (0..7).map(|i| part(&parts, &format!("value-0-{i}"))).collect();
                for pair in values.windows(2) {
                    let (a, b) = (pair[0], pair[1]);
                    let half = |n: &Node| (estimate(n.text.as_deref().unwrap(), n.font_size.unwrap()) - 4.0) / 2.0;
                    let gap = (b.x + b.w / 2.0) - (a.x + a.w / 2.0) - half(a) - half(b);
                    assert!(gap >= 0.0, "{kind} {w}: {} {:?} and {} {:?} overlap by {}", a.id, a.text, b.id, b.text, -gap);
                }
                for n in parts.iter().filter(|n| n.kind == NodeKind::Text) {
                    assert!(n.x >= 0.0 && n.x + n.w <= w, "{kind} {w}: {} from {} to {}", n.id, n.x, n.x + n.w);
                }
            }
        }
        // A roomy chart keeps them whole.
        let roomy = parts(&frame(json!({"kind": "bar", "values": true, "suffix": " kcal", "labels": ["M", "T"], "series": [{"values": [7250, 6890]}]}), 480.0, 180.0));
        assert_eq!((part(&roomy, "value-0-0").text.as_deref(), part(&roomy, "value-0-0").font_size), (Some("7,250 kcal"), Some(12.0)));
        assert_eq!((short(7250.0, 0), short(12_000.0, 0), short(1_250_000.0, 0), short(-950.0, 0), short(150_000.0, 0)), ("7.3k".into(), "12k".into(), "1.3M".into(), "-950".into(), "150k".into()));
    }

    /// Past the smallest short form, only every so many values are written, never one over the
    /// next: 12 bars in 160 px, 24 in 200, a 12-point line in 240, two series side by side.
    #[test]
    fn values_too_dense_for_any_form_are_thinned() {
        for (w, n, kind, series) in [(160.0, 12, "bar", 1), (200.0, 24, "bar", 1), (240.0, 12, "line", 1), (200.0, 8, "bar", 2)] {
            let labels: Vec<String> = (0..n).map(|i| format!("D{i}")).collect();
            let all: Vec<serde_json::Value> = (0..series).map(|s| json!({"values": (0..n).map(|i| 7250.0 + (i + s * 3) as f64 * 10.0).collect::<Vec<_>>()})).collect();
            let chart = json!({"kind": kind, "values": true, "suffix": " kcal", "labels": labels, "series": all});
            let parts = parts(&frame(chart, w, 180.0));
            let mut values: Vec<&Node> = parts.iter().filter(|p| p.id.contains(".value-")).collect();
            values.sort_by(|a, b| (a.x + a.w / 2.0).total_cmp(&(b.x + b.w / 2.0)));
            assert!(values.len() >= 2 && values.len() < n * series, "{kind} {n} in {w}: {} values", values.len());
            for pair in values.windows(2) {
                let (a, b) = (pair[0], pair[1]);
                let half = |n: &Node| (estimate(n.text.as_deref().unwrap(), n.font_size.unwrap()) - 4.0) / 2.0;
                let gap = (b.x + b.w / 2.0) - (a.x + a.w / 2.0) - half(a) - half(b);
                assert!(gap >= -0.5, "{kind} {n} in {w}: {} and {} overlap by {}", a.id, b.id, -gap);
            }
        }
    }

    /// A bar lying across leaves room past its end for its value, however long it is written:
    /// the longest bar's "64.2 km" ends inside the frame's padding.
    #[test]
    fn a_value_past_the_longest_bar_stays_inside() {
        for w in [320.0, 220.0] {
            let f = frame(json!({"kind": "bar", "horizontal": true, "values": true, "suffix": " km", "decimals": 1,
                "labels": ["Mon", "Wed", "Sat"], "series": [{"values": [12.5, 30, 64.2]}]}), w, 140.0);
            let parts = parts(&f);
            let value = part(&parts, "value-0-2");
            assert_eq!(value.text.as_deref(), Some("64.2 km"));
            let needs = estimate("64.2 km", 12.0);
            assert!(value.w >= needs, "{w}: {} wide for words about {needs}", value.w);
            assert!(value.x + value.w <= w, "{w}: it ends at {}", value.x + value.w);
            assert!(value.x >= part(&parts, "bar-0-2").x + part(&parts, "bar-0-2").w, "{w}: past its bar");
            // The axis' words stay inside too, its first and last flush with the ends.
            for tick in parts.iter().filter(|n| n.id.contains(".tick-")) {
                assert!(tick.x >= 0.0 && tick.x + tick.w <= w, "{w}: {} from {} to {}", tick.id, tick.x, tick.x + tick.w);
            }
            assert_eq!(part(&parts, "tick-0").align, Some(TextAlign::Left));
        }
    }

    #[test]
    fn grouped_stacked_and_across() {
        let data = json!([{"name": "Food", "values": [3, 4]}, {"name": "Rent", "values": [5, 5]}]);
        let side = parts(&frame(json!({"kind": "bar", "labels": ["A", "B"], "series": data}), 300.0, 200.0));
        let (a, b) = (part(&side, "bar-0-0"), part(&side, "bar-1-0"));
        assert!((a.x + a.w - b.x).abs() <= 0.5 && a.y > b.y, "side by side, the taller higher");
        assert!(part(&side, "key-1").fill.as_deref() == part(&side, "bar-1-0").fill.as_deref(), "the legend's key is the bar's colour");
        let stack = parts(&frame(json!({"kind": "bar", "stacked": true, "values": true, "labels": ["A", "B"], "series": data}), 300.0, 200.0));
        let (food, rent) = (part(&stack, "bar-0-1"), part(&stack, "bar-1-1"));
        assert_eq!((food.radii.unwrap()[0], rent.radii.unwrap()[0] > 0.0), (0.0, true), "only the stack's top is round");
        assert!((rent.y + rent.h - food.y).abs() <= 0.5 && food.x == rent.x, "rent sits on food");
        assert_eq!(part(&stack, "value-1-1").text.as_deref(), Some("9"), "the stack's total");
        let across = parts(&frame(json!({"kind": "bar", "horizontal": true, "labels": ["Groceries", "Rent"], "series": [{"values": [212, 1400]}]}), 360.0, 160.0));
        let (g, r) = (part(&across, "bar-0-0"), part(&across, "bar-0-1"));
        assert!(r.w > g.w && g.x == r.x && r.y > g.y, "across, in label order down");
        let label = part(&across, "label-1");
        assert!((label.y + 8.0 - (r.y + r.h / 2.0)).abs() <= 1.5, "the label at its bar's middle");
    }

    /// A value with a colour of its own stands out from its series: today's bar, a marked point,
    /// a slice; the legend keeps the series' colour.
    #[test]
    fn one_value_can_be_brought_out() {
        let week = json!([{"name": "Minutes", "color": "#3A4A66", "values": [30, 45, 15, 50, 20, 60, 40], "colors": [null, null, null, null, null, null, "#7FB2FF"]}]);
        let bars = parts(&frame(json!({"kind": "bar", "legend": true, "labels": ["M", "T", "W", "T", "F", "S", "S"], "series": week}), 360.0, 200.0));
        let fills: Vec<&str> = (0..7).map(|i| part(&bars, &format!("bar-0-{i}")).fill.as_deref().unwrap()).collect();
        assert_eq!(fills, ["#3A4A66", "#3A4A66", "#3A4A66", "#3A4A66", "#3A4A66", "#3A4A66", "#7FB2FF"]);
        assert_eq!(part(&bars, "key-0").fill.as_deref(), Some("#3A4A66"), "the legend shows the series");
        let line = parts(&frame(json!({"kind": "line", "labels": ["A", "B", "C"], "series": [{"values": [1, 3, 2], "colors": [null, "$accent", null]}]}), 300.0, 200.0));
        assert_eq!(part(&line, "dot-0-1").fill.as_deref(), Some("$accent"), "a marked point is shown");
        assert!(line.iter().all(|n| n.id != "spend.dot-0-0"), "the rest are as asked: no points");
        let ring = parts(&frame(json!({"kind": "donut", "labels": ["A", "B"], "series": [{"values": [1, 2], "colors": ["#111111", null]}]}), 200.0, 200.0));
        assert_eq!((part(&ring, "slice-0").fill.as_deref(), part(&ring, "key-0").fill.as_deref()), (Some("#111111"), Some("#111111")));
        assert_eq!(part(&ring, "slice-1").fill.as_deref(), Some(relay_bus::design::chart::CHART_PALETTE[1]));
    }

    #[test]
    fn lines_areas_and_rings() {
        let lines = parts(&frame(json!({"kind": "area", "points": true, "smooth": true, "labels": ["Mo", "Tu", "We"], "series": [{"values": [1, 3, 2]}]}), 300.0, 200.0));
        let (line, area) = (part(&lines, "line-0"), part(&lines, "area-0"));
        assert_eq!((line.points.as_ref().unwrap().len(), area.points.as_ref().unwrap().len(), area.closed, line.smooth), (3, 19, Some(true), Some(true)), "a smooth line's fill follows its curve");
        let dot = part(&lines, "dot-0-1");
        let label = part(&lines, "label-1");
        assert!((dot.x + 3.0 - (label.x + label.w / 2.0)).abs() <= 0.5);
        let ring = parts(&frame(json!({"kind": "donut", "values": true, "center": "$1,240", "labels": ["Food", "Rent", "Fun"], "series": [{"values": [1, 2, 1]}]}), 240.0, 260.0));
        let sweeps: Vec<f64> = (0..3).map(|i| part(&ring, &format!("slice-{i}")).arc.as_ref().unwrap().sweep).collect();
        assert_eq!(sweeps, [90.0, 180.0, 90.0]);
        assert_eq!(part(&ring, "slice-2").arc.as_ref().unwrap().start, 270.0);
        assert_eq!(part(&ring, "value-1").text.as_deref(), Some("50%"));
        assert_eq!(part(&ring, "center").text.as_deref(), Some("$1,240"));
        assert!(part(&ring, "name-2").text.as_deref() == Some("Fun"), "a ring's legend names its slices");
        let pie = parts(&frame(json!({"kind": "pie", "labels": ["A"], "series": [{"values": [3]}], "center": "x"}), 100.0, 100.0));
        assert_eq!(part(&pie, "slice-0").arc.as_ref().unwrap().inner, 0.0);
        assert!(pie.iter().all(|n| !n.id.ends_with(".center")), "a pie has no hole for words");
    }

    #[test]
    fn every_part_is_a_node_the_rules_take() {
        for chart in [
            json!({"kind": "bar", "values": true, "labels": ["A", "B"], "series": [{"values": [-2, 5]}, {"values": [1, 1]}]}),
            json!({"kind": "bar", "horizontal": true, "values": true, "labels": ["A", "B"], "series": [{"values": [-2, 5]}]}),
            json!({"kind": "line", "points": true, "values": true, "labels": ["A"], "series": [{"values": [2]}]}),
            json!({"kind": "area", "ticks": 0, "labels": ["A", "B", "C"], "series": [{"values": [2, -1, 4]}]}),
            json!({"kind": "donut", "values": true, "labels": ["A", "B"], "series": [{"values": [0, 4]}]}),
        ] {
            let f = frame(chart.clone(), 320.0, 200.0);
            for mut n in parts(&f) {
                n.fill_default_size();
                n.contain_points();
                n.validate().unwrap_or_else(|why| panic!("{chart}: {}: {why}", n.id));
                n.check_new().unwrap_or_else(|why| panic!("{chart}: {}: {why}", n.id));
            }
        }
        assert!(parts(&frame(json!({"kind": "bar", "labels": ["A"], "series": [{"values": [1]}]}), 4.0, 4.0)).is_empty(), "no room");
    }

    /// A stack with a 0 in it: the 0 draws nothing, the segments either side of it meet, every
    /// bar stays between the axis and its top, and the total is still written over the stack.
    #[test]
    fn a_zero_in_a_stack_draws_nothing() {
        let data = json!([{"name": "Run", "values": [20, 0, 15, 0.001]}, {"name": "Ride", "values": [0, 30, 10, 25]}, {"name": "Swim", "values": [10, 5, 0, 0]}]);
        let stack = parts(&frame(json!({"kind": "bar", "stacked": true, "values": true, "decimals": 0, "labels": ["Mo", "Tu", "We", "Th"], "series": data}), 360.0, 220.0));
        for gone in ["bar-1-0", "bar-0-1", "bar-2-2", "bar-2-3", "bar-0-3"] {
            assert!(stack.iter().all(|n| n.id != format!("spend.{gone}")), "{gone} is a 0");
        }
        let zero = part(&stack, "grid-0").y;
        for n in stack.iter().filter(|n| n.kind == NodeKind::Rect && n.id.contains(".bar-")) {
            assert!(n.y + n.h <= zero + 0.5 && n.h > 0.0, "{} from {} to {} under the axis at {zero}", n.id, n.y, n.y + n.h);
        }
        let (run, swim) = (part(&stack, "bar-0-0"), part(&stack, "bar-2-0"));
        assert!((swim.y + swim.h - run.y).abs() <= 0.5, "swim sits on run, past ride's 0");
        assert!(swim.radii.unwrap()[0] > 0.0 && run.radii.unwrap()[0] == 0.0, "the top is round");
        assert!(part(&stack, "bar-1-2").radii.unwrap()[0] > 0.0, "ride tops Wednesday: swim's 0 above it draws nothing");
        assert_eq!(part(&stack, "value-2-3").text.as_deref(), Some("25"), "the total over a stack whose last is 0");
        assert!(part(&stack, "value-2-3").y < part(&stack, "bar-1-3").y, "written above the stack");
    }
}
