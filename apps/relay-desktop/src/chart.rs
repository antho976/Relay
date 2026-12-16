//! A chart in a chat (design 55, sheet 6): drawn from the numbers `relay_chat::chart` reads. A
//! chart of the person's data asks the engine when it is first drawn, and again the next time it
//! is drawn after that data changed; one that is not on screen asks nothing. The colours are the
//! data's own, not the accent: the newest series first in the palette, a category in Tally's hue.
use std::cell::Cell;
use std::rc::Rc;
use std::sync::Arc;

use gpui::{Bounds, Context, Corners, Div, ElementId, FontWeight, Hsla, MouseMoveEvent, PathBuilder, Pixels, SharedString, Window, canvas, div, fill, point, prelude::*, px, rgb, size};
use relay_chat::chart::{Chart, Kind, Spec};
use serde_json::Value;

use crate::link::Link;
use crate::theme::*;

/// Series colours, the newest first.
const SERIES: [u32; 6] = [0xD97757, 0x6A9FD8, 0xA3A3A3, 0xC27BC0, 0x4FA9A0, 0xD9A441];
/// Tally's category colours, by its palette index.
const HUES: [u32; 12] = [0x7FB27A, 0x4FA9A0, 0x6A9FD8, 0x8C87D9, 0xC27BC0, 0xD9768E, 0xE08A5F, 0xD9A441, 0xA3A84E, 0xC2A585, 0x8D99A6, 0xB8664F];
/// How tall bars and lines are drawn, and how wide a ring.
const PLOT: f32 = 168.;
const RING: f32 = 128.;
/// How strongly a projected series is drawn beside a known one.
const FADED: f32 = 0.42;
/// The most slices a ring names before the rest are one line.
const NAMED: usize = 8;

pub struct Card {
    link: Arc<Link>,
    pub spec: Spec,
    chart: Option<Chart>,
    error: Option<String>,
    reading: bool,
    stale: bool,
    /// The label under the pointer.
    at: Option<usize>,
    /// Where the plot was last drawn, to tell which label the pointer is over.
    plot: Rc<Cell<Option<Bounds<Pixels>>>>,
}

fn ink(hex: u32, alpha: f32) -> Hsla {
    let mut color: Hsla = rgb(hex).into();
    color.a = alpha;
    color
}

/// A series' colour: the last one, the newest, takes the first of the palette.
pub fn series_color(at: usize, count: usize) -> u32 {
    SERIES[(count.max(1) - 1 - at.min(count.max(1) - 1)) % SERIES.len()]
}

/// A label's colour where each label has its own: a category's hue, else the palette in turn.
pub fn label_color(hue: Option<i64>, at: usize) -> u32 {
    hue.map_or(SERIES[at % SERIES.len()], |hue| HUES[hue.rem_euclid(HUES.len() as i64) as usize])
}

/// Which of `count` labels to write under a plot: all of a few, every nth of many.
pub fn written_labels(count: usize) -> usize {
    count.div_ceil(8).max(1)
}

fn dot(color: Hsla) -> Div {
    div().flex_none().size(px(8.)).rounded_full().bg(color)
}

impl Card {
    pub fn new(link: Arc<Link>, spec: Spec) -> Self {
        Card { link, spec, chart: None, error: None, reading: false, stale: true, at: None, plot: Rc::default() }
    }

    /// The engine said something changed: a chart of that is read again when next drawn.
    pub fn told(&mut self, event: &str, cx: &mut Context<Self>) {
        if self.spec.changes_on() == Some(event) {
            self.stale = true;
            cx.notify();
        }
    }

    fn read(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let Some((op, payload)) = self.spec.asks() else {
            (self.chart, self.stale) = (Some(Chart::of(&self.spec, &Value::Null)), false);
            return;
        };
        if self.reading {
            return;
        }
        (self.reading, self.stale) = (true, false);
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call(op, payload) }).await;
            this.update(cx, |card, cx| {
                card.reading = false;
                match got {
                    Ok(answer) => (card.chart, card.error) = (Some(Chart::of(&card.spec, &answer)), None),
                    Err(refused) => card.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Bars or lines over a value axis, the labels under them, and one label's values in words.
    fn plotted(&self, chart: &Chart, cx: &mut Context<Self>) -> Div {
        let (kind, count, lines) = (self.spec.kind, chart.labels.len(), chart.lines.len());
        let (lo, hi, step) = chart.range();
        let marks: Vec<f64> = (0..).map(|n| lo + step * f64::from(n)).take_while(|mark| *mark <= hi + step * 0.01).take(12).collect();
        let down = move |value: f64| PLOT - ((value - lo) / (hi - lo)) as f32 * PLOT;
        let axis = marks.iter().map(|mark| chart.short(*mark).chars().count()).max().unwrap_or(1) as f32 * 6.8 + 10.;
        // Each label's own colour only where one series is drawn by category.
        let by_label = lines == 1 && chart.hues.iter().any(Option::is_some);
        let colour = move |line: usize, label: usize, hues: &[Option<i64>]| if by_label { label_color(hues[label], label) } else { series_color(line, lines) };
        // What is said of one label: the one under the pointer, else the last the newest series
        // has reached (a month still running stops at today), else the last with any value.
        let reached = |lines: &[relay_chat::chart::Line]| (0..count).rev().find(|at| lines.iter().any(|line| line.values[*at].is_some()));
        let shown = self.at.filter(|at| *at < count).or_else(|| reached(&chart.lines[lines.saturating_sub(1)..])).or_else(|| reached(&chart.lines));

        let (painted, hovered, place, ruled) = (chart.clone(), self.at, self.plot.clone(), marks.clone());
        let plot = canvas(
            move |bounds, _, _| place.set(Some(bounds)),
            move |bounds, _, window, _| {
                let (width, cell) = (f32::from(bounds.size.width), f32::from(bounds.size.width) / count.max(1) as f32);
                let at = |x: f32, y: f32| point(bounds.origin.x + px(x), bounds.origin.y + px(y));
                for mark in &ruled {
                    window.paint_quad(fill(Bounds::new(at(0., down(*mark).floor()), size(px(width), px(1.))), edge()));
                }
                if let Some(label) = hovered.filter(|label| *label < count) {
                    window.paint_quad(fill(Bounds::new(at(cell * label as f32, 0.), size(px(cell), px(PLOT))), ink(INK, 0.04)));
                }
                let zero = down(0_f64.clamp(lo, hi));
                match kind {
                    Kind::Bar | Kind::Donut => {
                        let bar = (cell * 0.72 / lines.max(1) as f32).min(28.);
                        for (n, line) in painted.lines.iter().enumerate() {
                            for (label, value) in line.values.iter().enumerate() {
                                let Some(value) = value else { continue };
                                let (top, left) = (down(*value).min(zero), cell * (label as f32 + 0.5) - bar * lines as f32 / 2. + bar * n as f32);
                                let tall = (down(*value) - zero).abs().max(1.);
                                let shape = Bounds::new(at(left + if lines > 1 { 1. } else { 0. }, top), size(px(bar - if lines > 1 { 2. } else { 0. }), px(tall)));
                                window.paint_quad(fill(shape, ink(colour(n, label, &painted.hues), if line.projected { FADED } else { 1. })).corner_radii(Corners::all(px(2.))));
                            }
                        }
                    }
                    Kind::Line => {
                        for (n, line) in painted.lines.iter().enumerate() {
                            let color = ink(series_color(n, lines), 1.);
                            let points: Vec<Option<gpui::Point<Pixels>>> = line.values.iter().enumerate().map(|(label, value)| value.map(|value| at(cell * (label as f32 + 0.5), down(value)))).collect();
                            // A gap in the values is a gap in the line.
                            for run in points.split(Option::is_none).filter(|run| run.len() > 1) {
                                let mut path = PathBuilder::stroke(px(1.75));
                                if line.projected {
                                    path = path.dash_array(&[px(5.), px(4.)]);
                                }
                                path.move_to(run[0].unwrap());
                                run[1..].iter().flatten().for_each(|to| path.line_to(*to));
                                if let Ok(path) = path.build() {
                                    window.paint_path(path, color);
                                }
                            }
                            // Few points are each marked; many read as the line alone.
                            for (label, here) in points.iter().enumerate() {
                                let Some(here) = here else { continue };
                                if count <= 24 || hovered == Some(label) {
                                    window.paint_quad(fill(Bounds::new(point(here.x - px(2.5), here.y - px(2.5)), size(px(5.), px(5.))), color).corner_radii(Corners::all(px(2.5))));
                                }
                            }
                        }
                    }
                }
            },
        ).w_full().h(px(PLOT));

        let every = written_labels(count);
        let under = chart.labels.iter().enumerate().map(|(label, name)| div().flex_1().min_w_0().text_center().truncate()
            .child(if label % every == 0 { SharedString::from(name.clone()) } else { SharedString::default() }));
        let said = shown.map(|label| {
            let values = chart.lines.iter().enumerate().filter_map(|(n, line)| line.values[label].map(|value| (n, line, value)));
            div().min_h(px(18.)).flex().flex_wrap().items_center().gap_x(px(14.)).gap_y(px(2.)).text_size(px(12.)).text_color(rgb(INK2))
                .child(div().text_color(rgb(INK)).child(SharedString::from(chart.labels[label].clone())))
                .children(values.map(|(n, line, value)| div().flex().items_center().gap(px(6.))
                    .child(dot(ink(colour(n, label, &chart.hues), if line.projected { FADED } else { 1. })))
                    .children((lines > 1 || !line.name.trim().is_empty()).then(|| SharedString::from(Chart::name_of(line))))
                    .child(div().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK)).child(SharedString::from(chart.said(value))))))
        });
        let place = self.plot.clone();
        div().w_full().flex().flex_col().gap(px(6.))
            .child(div().w_full().flex()
                .child(div().relative().flex_none().w(px(axis)).h(px(PLOT)).font_family(MONO).text_size(px(11.)).text_color(rgb(INK3))
                    .children(marks.iter().map(|mark| div().absolute().right(px(8.)).top(px(down(*mark) - 7.)).child(SharedString::from(chart.short(*mark))))))
                .child(div().id(ElementId::NamedInteger("plot".into(), cx.entity_id().as_u64())).flex_1().min_w_0().h(px(PLOT)).child(plot)
                    .on_mouse_move(cx.listener(move |card, event: &MouseMoveEvent, _, cx| {
                        let Some(bounds) = place.get() else { return };
                        let across = f32::from(event.position.x - bounds.origin.x) / f32::from(bounds.size.width).max(1.);
                        let at = (0. ..1.).contains(&across).then(|| ((across * count as f32) as usize).min(count.saturating_sub(1)));
                        if card.at != at {
                            card.at = at;
                            cx.notify();
                        }
                    }))
                    .on_hover(cx.listener(|card, over: &bool, _, cx| {
                        if !over && card.at.take().is_some() {
                            cx.notify();
                        }
                    }))))
            .child(div().w_full().pl(px(axis)).flex().text_size(px(11.)).text_color(rgb(INK3)).children(under))
            .children(said)
    }

    /// A ring of the first series, each label a slice, with the labels and their shares beside it.
    fn ring(&self, chart: &Chart) -> Div {
        let slices: Vec<(usize, f64)> = chart.lines.first().into_iter().flat_map(|line| line.values.iter().enumerate())
            .filter_map(|(label, value)| value.filter(|value| *value > 0.).map(|value| (label, value))).collect();
        let total: f64 = slices.iter().map(|(_, value)| value).sum();
        let colour = |label: usize| ink(label_color(chart.hues.get(label).copied().flatten(), label), 1.);
        let parts: Vec<(Hsla, f64)> = slices.iter().map(|(label, value)| (colour(*label), value / total)).collect();
        let ring = canvas(|_, _, _| (), move |bounds, _, window, _| {
            let (middle, outer, inner) = (bounds.center(), RING / 2., RING / 2. * 0.62);
            let around = |radius: f32, turn: f64| {
                let angle = (turn * std::f64::consts::TAU - std::f64::consts::FRAC_PI_2) as f32;
                point(middle.x + px(radius * angle.cos()), middle.y + px(radius * angle.sin()))
            };
            // A sliver of ground between slices, when there is more than one.
            let (gap, mut from) = (if parts.len() > 1 { 0.004 } else { 0. }, 0.);
            for (color, share) in &parts {
                let (start, end) = (from + gap, (from + share - gap).max(from + gap));
                let steps = ((end - start) * 120.).ceil().max(2.) as usize;
                let turn = |step: usize| start + (end - start) * step as f64 / steps as f64;
                let mut path = PathBuilder::fill();
                path.move_to(around(outer, start));
                (1..=steps).for_each(|step| path.line_to(around(outer, turn(step))));
                (0..=steps).rev().for_each(|step| path.line_to(around(inner, turn(step))));
                path.close();
                if let Ok(path) = path.build() {
                    window.paint_path(path, *color);
                }
                from += share;
            }
        }).flex_none().size(px(RING));
        let named = slices.iter().take(NAMED).map(|(label, value)| div().flex().items_center().gap(px(8.)).text_size(px(12.5))
            .child(dot(colour(*label)))
            .child(div().flex_1().min_w_0().truncate().text_color(rgb(INK2)).child(SharedString::from(chart.labels[*label].clone())))
            .child(div().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK)).child(SharedString::from(chart.said(*value))))
            .child(div().w(px(36.)).text_right().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(format!("{:.0}%", value / total * 100.)))));
        let rest = slices.len().saturating_sub(NAMED);
        div().w_full().flex().items_center().gap(px(24.))
            .child(ring)
            .child(div().flex_1().min_w_0().max_w(px(320.)).flex().flex_col().gap(px(5.))
                .children(named)
                .children((rest > 0).then(|| div().pl(px(16.)).text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(format!("and {rest} smaller")))))
                .child(div().pt(px(4.)).pl(px(16.)).flex().gap(px(8.)).text_size(px(12.5)).text_color(rgb(INK2))
                    .child(div().flex_1().child("Total"))
                    .child(div().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK)).child(SharedString::from(chart.said(total))))
                    .child(div().w(px(36.)))))
    }
}

impl Render for Card {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if self.stale {
            self.read(window, cx);
        }
        let body = match (&self.chart, &self.error) {
            // What the engine said instead of numbers ("No lift called …"): there is nothing to
            // draw, which is no alarm.
            (_, Some(error)) => div().text_size(px(12.5)).text_color(rgb(INK3)).child(SharedString::from(error.clone())),
            // Read in a moment from this PC: the room it will take, and no spinner.
            (None, None) => div().h(px(if self.spec.kind == Kind::Donut { RING } else { PLOT })),
            (Some(chart), None) if chart.is_empty() || (self.spec.kind == Kind::Donut && !chart.lines.first().is_some_and(|line| line.values.iter().flatten().any(|value| *value > 0.))) =>
                div().text_size(px(12.5)).text_color(rgb(INK3)).child(chart.empty),
            (Some(chart), None) if self.spec.kind == Kind::Donut => self.ring(chart),
            (Some(chart), None) => self.plotted(chart, cx),
        };
        let written = self.chart.as_ref().is_some_and(|chart| chart.written && !chart.is_empty());
        div().w_full().max_w(px(620.)).py(px(6.)).flex().flex_col().gap(px(10.))
            .children((!self.spec.title.is_empty()).then(|| div().text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK)).child(SharedString::from(self.spec.title.clone()))))
            .child(body)
            .children(written.then(|| div().text_size(px(11.5)).text_color(rgb(INK3)).child("The reply's own numbers, not your data: they do not change with it.")))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_newest_series_takes_the_first_colour_and_a_category_its_own() {
        assert_eq!([series_color(0, 1), series_color(1, 2), series_color(0, 2)], [SERIES[0], SERIES[0], SERIES[1]]);
        assert_eq!([label_color(Some(2), 0), label_color(Some(14), 0), label_color(None, 7)], [HUES[2], HUES[2], SERIES[1]]);
        // A week of days is written whole; a year of weeks every seventh.
        assert_eq!([written_labels(0), written_labels(7), written_labels(8), written_labels(31), written_labels(52)], [1, 1, 1, 4, 7]);
    }
}
