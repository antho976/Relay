//! What the canvas draws over the page for the hand on it: the layer under the pointer outlined,
//! what is picked with its handles, the lines a drag snapped to, where it would land, the box of a
//! sweep, and with Alt held how far things are apart. An outline is dark on a light ground and light on a dark one, by what the layer
//! lies on, so it reads on any design with one thin line.
use super::gaps::{Gap, gaps};
use super::moves::{self, handles};
use super::{Design, Drawn};
use crate::theme::*;
use gpui::{App, Bounds, PathBuilder, Pixels, Point, Window, fill, outline, font, point, px, rgb, size};
use relay_bus::design::NodeKind;
use relay_client::design::{Camera, Rect, Scene, color, layout::{Placed, is_laid}, number, shapes};

/// A box on the page, how it is turned, and whether what it lies on is light.
#[derive(Clone, Copy)]
struct Mark {
    r: Rect,
    turn: f64,
    light: bool,
}

/// The boxes of these layers as they are drawn.
fn boxes(scene: &Scene, placed: &Placed, ids: &[String]) -> Vec<Mark> {
    ids.iter().filter_map(|id| {
        let (r, turn) = match scene.node(id)?.kind {
            NodeKind::Line => (moves::shown_box(scene, placed, id)?, 0.),
            _ => shapes::visual(scene, placed, id)?,
        };
        Some(Mark { r, turn, light: color::text_on(scene, scene.parent(id)?) == color::DARK_TEXT })
    }).collect()
}

/// What is drawn, in the page's own points.
#[derive(Default)]
pub(super) struct Marks {
    hover: Vec<Mark>,
    picked: Vec<Mark>,
    /// The box the handles are on: with several layers picked, the one round them all.
    around: Option<Mark>,
    ends: Vec<(f64, f64)>,
    guides: Vec<[(f64, f64); 2]>,
    onto: Option<Mark>,
    /// A layer its frame lays out, where the pointer has carried it.
    carried: Vec<Mark>,
    swept: Option<Rect>,
    /// How far what is picked is from the layer under the pointer.
    gaps: Vec<Gap>,
    /// The box being drawn, which says its size.
    drawn: Option<Rect>,
}

impl Design {
    /// What to draw over `drawn`, the page as it is now drawn.
    pub(super) fn marks(&self, (scene, placed): &Drawn) -> Marks {
        let (hand, ids) = (&self.hand, self.picked());
        // Words are typed: the field stands for the layer, with nothing over it.
        // While the page plays, nothing is where a mark would say.
        if hand.typing.is_some() || hand.motion.plays() {
            return Marks::default();
        }
        let mut marks = Marks {
            hover: hand.hover.as_ref().map(|id| boxes(scene, placed, std::slice::from_ref(id))).unwrap_or_default(),
            picked: boxes(scene, placed, ids),
            guides: hand.dragged.guides.clone(),
            onto: hand.dragged.onto.as_ref().and_then(|id| boxes(scene, placed, std::slice::from_ref(id)).pop()),
            swept: hand.swept,
            drawn: hand.draws().and_then(|id| placed.rect(id)),
            ..Marks::default()
        };
        // Nothing is measured during a drag, where Alt means something else.
        if hand.alt && !hand.drags() && let Some(theirs) = hand.hover.as_ref().and_then(|id| moves::shown_box(scene, placed, id)) {
            let mine: Vec<Rect> = ids.iter().filter_map(|id| moves::shown_box(scene, placed, id)).collect();
            marks.gaps = Rect::bounds(mine.iter()).map(|mine| gaps(&mine, &theirs)).unwrap_or_default();
        }
        if let (Some((dx, dy)), Some((scene, placed))) = (hand.dragged.carried, self.page()) {
            let laid: Vec<String> = ids.iter().filter(|id| is_laid(&scene, id)).cloned().collect();
            marks.carried = boxes(&scene, &placed, &laid).into_iter().map(|mark| Mark { r: mark.r.translate(dx, dy), ..mark }).collect();
        }
        if self.editable() && marks.carried.is_empty() && hand.swept.is_none() {
            if let [id] = ids {
                marks.ends = moves::ends(scene, placed, id);
            }
            let light = marks.picked.first().is_some_and(|mark| mark.light);
            marks.around = moves::around(scene, placed, ids).filter(|_| moves::sizes(scene, ids)).map(|(r, turn)| Mark { r, turn, light });
        }
        marks
    }
}

impl Marks {
    pub(super) fn paint(&self, camera: Camera, origin: Point<Pixels>, window: &mut Window, cx: &mut App) {
        let at = |x: f64, y: f64| { let (x, y) = camera.to_screen(x, y); point(origin.x + px(x as f32), origin.y + px(y as f32)) };
        if let Some(r) = self.swept {
            let r = Bounds::from_corners(at(r.x, r.y), at(r.right(), r.bottom()));
            window.paint_quad(fill(r, gpui::Hsla::from(rgb(INK)).opacity(0.08)));
            window.paint_quad(outline(r, rgb(INK2), gpui::BorderStyle::Solid));
        }
        // Fainter than what is picked: what a click would pick, and where a drag goes.
        for mark in self.hover.iter().chain(&self.onto).chain(&self.carried) {
            edge(mark, camera, origin, 1., 0.5, window);
        }
        for mark in &self.picked {
            edge(mark, camera, origin, 1.5, 1., window);
        }
        if let Some(mark) = &self.around {
            // Several layers: a faint box round them all, which the handles are on.
            if self.picked.len() > 1 {
                edge(mark, camera, origin, 1., 0.35, window);
            }
            let s = camera.rect_to_screen(&mark.r);
            for handle in handles(&s) {
                let (x, y) = handle.on(&s);
                let (x, y) = shapes::rotate(x, y, s.cx(), s.cy(), mark.turn);
                knob(point(origin.x + px(x as f32), origin.y + px(y as f32)), px(1.5), window);
            }
        }
        for (x, y) in &self.ends {
            knob(at(*x, *y), px(4.), window);
        }
        // A line runs over light and dark alike, in the grey that reads on both.
        for [from, to] in &self.guides {
            stroke(&[at(from.0, from.1), at(to.0, to.1)], false, 1., rgb(INK3).into(), window);
        }
        for gap in &self.gaps {
            let line = gap.line.map(|(x, y)| at(x, y));
            stroke(&line, false, 1., rgb(INK3).into(), window);
            if let Some(reach) = gap.reach {
                stroke(&reach.map(|(x, y)| at(x, y)), false, 1., gpui::Hsla::from(rgb(INK3)).opacity(0.5), window);
            }
        }
        // Over every line, so none runs through a number.
        for gap in &self.gaps {
            let [from, to] = gap.line.map(|(x, y)| at(x, y));
            label(&number::fmt((gap.long * 10.).round() / 10.), point((from.x + to.x) / 2., (from.y + to.y) / 2.), window, cx);
        }
        if let Some(r) = &self.drawn {
            label(&format!("{} × {}", number::fmt(r.w), number::fmt(r.h)), at(r.cx(), r.bottom()) + point(px(0.), px(16.)), window, cx);
        }
    }
}

/// A few letters on a card of their own, their middle at `at`.
fn label(words: &str, at: Point<Pixels>, window: &mut Window, cx: &mut App) {
    let words = gpui::SharedString::from(words.to_string());
    let run = gpui::TextRun { len: words.len(), font: font(MONO), color: rgb(INK).into(), background_color: None, underline: None, strikethrough: None };
    let line = window.text_system().shape_line(words, px(11.), &[run], None);
    let (wide, tall) = (line.width() + px(10.), px(18.));
    let from = point((at.x - wide / 2.).round(), (at.y - tall / 2.).round());
    window.paint_quad(fill(Bounds::new(from, size(wide, tall)), rgb(CARD)).corner_radii(px(5.)).border_widths(px(1.)).border_color(edge2()));
    let _ = line.paint(from + point(px(5.), px(2.)), px(14.), gpui::TextAlign::Left, None, window, cx);
}

/// A handle: a small square of ink with a dark edge, round for the end of a line.
fn knob(at: Point<Pixels>, round: Pixels, window: &mut Window) {
    let side = px(7.);
    let mut quad = fill(Bounds::new(at - point(side / 2., side / 2.), size(side, side)), rgb(INK));
    quad.border_widths = gpui::Edges::all(px(1.));
    quad.border_color = rgb(GROUND).into();
    quad.corner_radii = gpui::Corners::all(round);
    window.paint_quad(quad);
}

/// A box outlined just outside its sides.
fn edge(Mark { r, turn, light }: &Mark, camera: Camera, origin: Point<Pixels>, wide: f32, share: f32, window: &mut Window) {
    let s = camera.rect_to_screen(r);
    let ink = gpui::Hsla::from(rgb(if *light { GROUND } else { INK })).opacity(share);
    if *turn != 0. {
        let corners = s.inflate(f64::from(wide) / 2.).corners().map(|(x, y)| { let (x, y) = shapes::rotate(x, y, s.cx(), s.cy(), *turn); point(origin.x + px(x as f32), origin.y + px(y as f32)) });
        return stroke(&corners, true, wide, ink, window);
    }
    let r = Bounds::new(point(origin.x + px(s.x as f32), origin.y + px(s.y as f32)), size(px(s.w as f32), px(s.h as f32))).dilate(px(wide));
    let mut quad = outline(r, ink, gpui::BorderStyle::Solid);
    quad.border_widths = gpui::Edges::all(px(wide));
    window.paint_quad(quad);
}

fn stroke(points: &[Point<Pixels>], closed: bool, wide: f32, ink: gpui::Hsla, window: &mut Window) {
    let mut line = PathBuilder::stroke(px(wide));
    line.move_to(points[0]);
    points[1..].iter().for_each(|to| line.line_to(*to));
    if closed {
        line.close();
    }
    if let Ok(line) = line.build() {
        window.paint_path(line, ink);
    }
}
