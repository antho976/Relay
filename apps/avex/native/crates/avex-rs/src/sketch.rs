//! The Academy's drawings, as the Kotlin app makes them (`AcademySketches.kt`'s grammar): every
//! drawing is laid out in one 160 × 110 design box from a few kinds of mark (a stroked line, a
//! washed area, a band of tone, a column, a dot, a label), and drawn here as canvas paths in this
//! app's tokens. The heroes (one per lesson) are in `sketches.rs`, the figures inside the lessons in
//! `figures.rs`.
//!
//! Kotlin's drawings assemble over three seconds on a clock; here they are drawn finished, at once
//! (the house rule: motion only where it explains). The marks keep Kotlin's order, which is the
//! order they are painted in.

use crate::draw::{Align, Canvas, PathInk, Rgba, Text, Weight};
use crate::theme as t;
use zeno::{Command as C, Vector};

/// The design box.
pub const BOX_W: f32 = 160.0;
pub const BOX_H: f32 = 110.0;
/// Caption and figure sizes, in design units (Kotlin `LABEL_UNITS`, `FIGURE_UNITS`).
const LABEL_UNITS: f32 = 4.9;
const FIGURE_UNITS: f32 = 12.0;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Ink {
    Guide,
    Ink,
    Accent,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Anchor {
    Start,
    Center,
    End,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Stroked {
    Solid,
    Dashed,
    Dotted,
}

/// A path in design units.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Path(pub Vec<C>);

fn v(x: f32, y: f32) -> Vector {
    Vector::new(x, y)
}

impl Path {
    pub fn move_to(&mut self, x: f32, y: f32) -> &mut Self {
        self.0.push(C::MoveTo(v(x, y)));
        self
    }
    pub fn line_to(&mut self, x: f32, y: f32) -> &mut Self {
        self.0.push(C::LineTo(v(x, y)));
        self
    }
    pub fn quad_to(&mut self, cx: f32, cy: f32, x: f32, y: f32) -> &mut Self {
        self.0.push(C::QuadTo(v(cx, cy), v(x, y)));
        self
    }
    pub fn cubic_to(&mut self, a: (f32, f32), b: (f32, f32), x: f32, y: f32) -> &mut Self {
        self.0.push(C::CurveTo(v(a.0, a.1), v(b.0, b.1), v(x, y)));
        self
    }
    pub fn close(&mut self) -> &mut Self {
        self.0.push(C::Close);
        self
    }
    pub fn add(&mut self, other: &Path) -> &mut Self {
        self.0.extend(other.0.iter().copied());
        self
    }
    /// A rounded rectangle, clockwise, as its own contour.
    pub fn round_rect(&mut self, l: f32, t: f32, r: f32, b: f32, rad: f32) -> &mut Self {
        let k = 0.552_284_8 * rad;
        self.move_to(l + rad, t)
            .line_to(r - rad, t)
            .cubic_to((r - rad + k, t), (r, t + rad - k), r, t + rad)
            .line_to(r, b - rad)
            .cubic_to((r, b - rad + k), (r - rad + k, b), r - rad, b)
            .line_to(l + rad, b)
            .cubic_to((l + rad - k, b), (l, b - rad + k), l, b - rad)
            .line_to(l, t + rad)
            .cubic_to((l, t + rad - k), (l + rad - k, t), l + rad, t)
            .close()
    }
    /// An ellipse in this box, as its own contour.
    pub fn oval(&mut self, l: f32, t: f32, r: f32, b: f32) -> &mut Self {
        let (cx, cy, rx, ry) = ((l + r) / 2.0, (t + b) / 2.0, (r - l) / 2.0, (b - t) / 2.0);
        let (kx, ky) = (0.552_284_8 * rx, 0.552_284_8 * ry);
        self.move_to(cx + rx, cy)
            .cubic_to((cx + rx, cy + ky), (cx + kx, cy + ry), cx, cy + ry)
            .cubic_to((cx - kx, cy + ry), (cx - rx, cy + ky), cx - rx, cy)
            .cubic_to((cx - rx, cy - ky), (cx - kx, cy - ry), cx, cy - ry)
            .cubic_to((cx + kx, cy - ry), (cx + rx, cy - ky), cx + rx, cy)
            .close()
    }
    /// An arc of the ellipse in this box from `start` degrees through `sweep` (clockwise, 0 at
    /// three o'clock), as Compose's `arcTo`; joined to the path unless `move_to`.
    #[allow(clippy::too_many_arguments)]
    pub fn arc(&mut self, l: f32, t: f32, r: f32, b: f32, start: f32, sweep: f32, move_to: bool) -> &mut Self {
        let (cx, cy, rx, ry) = ((l + r) / 2.0, (t + b) / 2.0, (r - l) / 2.0, (b - t) / 2.0);
        let n = (sweep.abs() / 3.0).ceil().max(1.0) as usize;
        for i in 0..=n {
            let a = (start + sweep * i as f32 / n as f32).to_radians();
            let (x, y) = (cx + rx * a.cos(), cy + ry * a.sin());
            if i == 0 && move_to {
                self.move_to(x, y);
            } else {
                self.line_to(x, y);
            }
        }
        self
    }
    /// Every point the path names (control points too): its bounds, near enough for placing.
    fn points(&self) -> impl Iterator<Item = (f32, f32)> + '_ {
        self.0.iter().flat_map(|c| {
            let p: Vec<(f32, f32)> = match c {
                C::MoveTo(p) | C::LineTo(p) => vec![(p.x, p.y)],
                C::QuadTo(a, p) => vec![(a.x, a.y), (p.x, p.y)],
                C::CurveTo(a, b, p) => vec![(a.x, a.y), (b.x, b.y), (p.x, p.y)],
                C::Close => vec![],
            };
            p
        })
    }
    pub fn bounds(&self) -> [f32; 4] {
        let mut r = [f32::MAX, f32::MAX, f32::MIN, f32::MIN];
        for (x, y) in self.points() {
            r = [r[0].min(x), r[1].min(y), r[2].max(x), r[3].max(y)];
        }
        r
    }
}

/// A polyline through (x, y) pairs.
pub fn line(xy: &[f32]) -> Path {
    let mut p = Path::default();
    p.move_to(xy[0], xy[1]);
    for c in xy[2..].chunks(2) {
        p.line_to(c[0], c[1]);
    }
    p
}

/// Separate strokes: each four floats one segment.
pub fn segments(xy: &[f32]) -> Path {
    let mut p = Path::default();
    for c in xy.chunks(4) {
        p.move_to(c[0], c[1]).line_to(c[2], c[3]);
    }
    p
}

/// `y(x)` from `x0` to `x1` in 64 steps.
pub fn curve(x0: f32, x1: f32, y: impl Fn(f32) -> f32) -> Path {
    let mut p = Path::default();
    p.move_to(x0, y(x0));
    for s in 1..=64 {
        let x = x0 + (x1 - x0) * s as f32 / 64.0;
        p.line_to(x, y(x));
    }
    p
}

/// Catmull-Rom through the points (Kotlin `smooth`).
pub fn smooth(xy: &[f32]) -> Path {
    let pts: Vec<(f32, f32)> = xy.chunks(2).map(|c| (c[0], c[1])).collect();
    let mut p = Path::default();
    p.move_to(pts[0].0, pts[0].1);
    for i in 0..pts.len() - 1 {
        let p0 = pts[i.saturating_sub(1)];
        let p1 = pts[i];
        let p2 = pts[i + 1];
        let p3 = pts[(i + 2).min(pts.len() - 1)];
        p.cubic_to(
            (p1.0 + (p2.0 - p0.0) / 6.0, p1.1 + (p2.1 - p0.1) / 6.0),
            (p2.0 - (p3.0 - p1.0) / 6.0, p2.1 - (p3.1 - p1.1) / 6.0),
            p2.0,
            p2.1,
        );
    }
    p
}

/// The region between a line and a floor, for a wash.
pub fn under(path: &Path, x0: f32, x1: f32, floor: f32) -> Path {
    let mut p = path.clone();
    p.line_to(x1, floor).line_to(x0, floor).close();
    p
}

pub fn axis_x(y: f32, x0: f32, x1: f32, ticks: &[f32]) -> Path {
    let mut p = Path::default();
    p.move_to(x0, y).line_to(x1, y);
    for t in ticks {
        p.move_to(*t, y).line_to(*t, y + 2.2);
    }
    p
}

pub fn axis_y(x: f32, y0: f32, y1: f32, ticks: &[f32]) -> Path {
    let mut p = Path::default();
    p.move_to(x, y0).line_to(x, y1);
    for t in ticks {
        p.move_to(x - 2.2, *t).line_to(x, *t);
    }
    p
}

pub fn grid_h(ys: &[f32], x0: f32, x1: f32) -> Path {
    let mut p = Path::default();
    for y in ys {
        p.move_to(x0, *y).line_to(x1, *y);
    }
    p
}

/// A span with its ends turned down, or up with a negative `lip`.
pub fn bracket(x0: f32, x1: f32, y: f32, lip: f32) -> Path {
    line(&[x0, y + lip, x0, y, x1, y, x1, y + lip])
}

pub fn arrow_head(tx: f32, ty: f32, dx: f32, dy: f32, size: f32) -> Path {
    let len = (dx * dx + dy * dy).sqrt();
    let (ux, uy) = (dx / len, dy / len);
    let (bx, by) = (tx - ux * size, ty - uy * size);
    line(&[bx - uy * size * 0.6, by + ux * size * 0.6, tx, ty, bx + uy * size * 0.6, by - ux * size * 0.6])
}

#[derive(Clone, Debug, PartialEq)]
pub enum Mark {
    Line { path: Path, ink: Ink, weight: f32, style: Stroked },
    Area { path: Path, ink: Ink },
    Band { l: f32, t: f32, r: f32, b: f32, ink: Ink, radius: f32 },
    Column { x: f32, top: f32, base: f32, width: f32, ink: Ink, ghost: bool },
    Dot { x: f32, y: f32, r: f32, ink: Ink, filled: bool, halo: bool },
    Label { text: String, x: f32, y: f32, anchor: Anchor, ink: Ink, figure: bool },
}

pub fn stroke(path: Path, ink: Ink) -> Mark {
    Mark::Line { path, ink, weight: 1.0, style: Stroked::Solid }
}
pub fn stroke_w(path: Path, ink: Ink, weight: f32) -> Mark {
    Mark::Line { path, ink, weight, style: Stroked::Solid }
}
pub fn dashed(path: Path, ink: Ink, weight: f32) -> Mark {
    Mark::Line { path, ink, weight, style: Stroked::Dashed }
}
pub fn dotted(path: Path) -> Mark {
    Mark::Line { path, ink: Ink::Guide, weight: 1.0, style: Stroked::Dotted }
}
pub fn area(path: Path, ink: Ink) -> Mark {
    Mark::Area { path, ink }
}
pub fn band(l: f32, t: f32, r: f32, b: f32, ink: Ink) -> Mark {
    Mark::Band { l, t, r, b, ink, radius: 0.0 }
}
pub fn band_r(l: f32, t: f32, r: f32, b: f32, ink: Ink, radius: f32) -> Mark {
    Mark::Band { l, t, r, b, ink, radius }
}
pub fn column(x: f32, top: f32, base: f32, width: f32, ink: Ink) -> Mark {
    Mark::Column { x, top, base, width, ink, ghost: false }
}
pub fn ghost(x: f32, top: f32, base: f32, width: f32) -> Mark {
    Mark::Column { x, top, base, width, ink: Ink::Guide, ghost: true }
}
pub fn dot(x: f32, y: f32, r: f32, ink: Ink) -> Mark {
    Mark::Dot { x, y, r, ink, filled: true, halo: false }
}
pub fn ring(x: f32, y: f32, r: f32, ink: Ink) -> Mark {
    Mark::Dot { x, y, r, ink, filled: false, halo: false }
}
/// The answer: a dot with its halo.
pub fn halo(x: f32, y: f32, r: f32) -> Mark {
    Mark::Dot { x, y, r, ink: Ink::Accent, filled: true, halo: true }
}
pub fn label(text: &str, x: f32, y: f32, anchor: Anchor) -> Mark {
    Mark::Label { text: text.into(), x, y, anchor, ink: Ink::Guide, figure: false }
}
pub fn strong(text: &str, x: f32, y: f32, anchor: Anchor) -> Mark {
    Mark::Label { text: text.into(), x, y, anchor, ink: Ink::Ink, figure: false }
}
pub fn text(text: &str, x: f32, y: f32, anchor: Anchor, ink: Ink) -> Mark {
    Mark::Label { text: text.into(), x, y, anchor, ink, figure: false }
}
/// The drawing's one serif figure.
pub fn figure(value: f32, decimals: usize, x: f32, y: f32, anchor: Anchor) -> Mark {
    let s = if decimals == 0 { format!("{}", value.round() as i64) } else { format!("{value:.decimals$}") };
    Mark::Label { text: s, x, y, anchor, ink: Ink::Ink, figure: true }
}

/// A drawing: its marks in paint order, and what it says (for a screen reader).
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Sketch {
    pub marks: Vec<Mark>,
    pub description: String,
}

impl Sketch {
    pub fn new(description: impl Into<String>) -> Sketch {
        Sketch { marks: Vec::new(), description: description.into() }
    }
    pub fn add(&mut self, m: Mark) -> &mut Self {
        self.marks.push(m);
        self
    }
    pub fn all(&mut self, ms: impl IntoIterator<Item = Mark>) -> &mut Self {
        self.marks.extend(ms);
        self
    }

    /// The middle of what the drawing puts on the page, labels estimated from their length
    /// (Kotlin `contentBounds`), so a drawing laid out off-centre sits centred.
    fn center(&self, labels: bool) -> (f32, f32) {
        match self.bounds(labels) {
            Some(r) => ((r[0] + r[2]) / 2.0, (r[1] + r[3]) / 2.0),
            None => (BOX_W / 2.0, BOX_H / 2.0),
        }
    }

    /// What the drawing covers (left, top, right, bottom, in its own units), labels estimated from
    /// their length; `None` for an empty drawing.
    pub fn bounds(&self, labels: bool) -> Option<[f32; 4]> {
        self.bounds_by(labels, |text, figure| text.chars().count() as f32 * if figure { FIGURE_UNITS * 0.55 } else { LABEL_UNITS * 0.7 })
    }

    /// [`Self::bounds`] with each label as wide as `width` says (its words, whether it is a
    /// figure; in design units): the estimate, or the canvas's own measure.
    fn bounds_by(&self, labels: bool, mut width: impl FnMut(&str, bool) -> f32) -> Option<[f32; 4]> {
        let mut r = [f32::MAX, f32::MAX, f32::MIN, f32::MIN];
        let mut add = |b: [f32; 4]| r = [r[0].min(b[0]), r[1].min(b[1]), r[2].max(b[2]), r[3].max(b[3])];
        for m in &self.marks {
            match m {
                Mark::Line { path, .. } | Mark::Area { path, .. } => add(path.bounds()),
                Mark::Band { l, t, r, b, .. } => add([*l, *t, *r, *b]),
                Mark::Column { x, top, base, width, .. } => add([x - width / 2.0, *top, x + width / 2.0, *base]),
                Mark::Dot { x, y, r, halo, .. } => {
                    let reach = if *halo { r * 2.6 } else { *r };
                    add([x - reach, y - reach, x + reach, y + reach]);
                }
                Mark::Label { text, x, y, anchor, figure, .. } => {
                    if labels {
                        let u = if *figure { FIGURE_UNITS } else { LABEL_UNITS };
                        let w = width(text, *figure);
                        let left = match anchor {
                            Anchor::Start => *x,
                            Anchor::Center => x - w / 2.0,
                            Anchor::End => x - w,
                        };
                        add([left, y - u / 2.0, left + w, y + u / 2.0]);
                    }
                }
            }
        }
        (r[0] <= r[2]).then_some(r)
    }
}

/// A thumbnail keeps the shape: ink, accent and their washes, without axes, grid or words.
fn in_thumbnail(m: &Mark) -> bool {
    match m {
        Mark::Label { .. } => false,
        Mark::Line { ink, .. } => *ink != Ink::Guide,
        Mark::Area { .. } => true,
        Mark::Band { ink, .. } => *ink == Ink::Accent,
        Mark::Column { ghost, .. } => !ghost,
        Mark::Dot { ink, .. } => *ink != Ink::Guide,
    }
}

/// Colours of the drawing's roles (Kotlin `SketchColors`, in this app's tokens).
struct Inks {
    guide: Rgba,
    grid: Rgba,
    ink: Rgba,
    accent: Rgba,
    label: Rgba,
    strong: Rgba,
    ground: Rgba,
}

/// The roles' colours under the palette in force (the accent and the ground follow Appearance).
fn inks() -> Inks {
    Inks {
        guide: t::GLYPH,
        grid: t::outline(),
        ink: t::INK,
        accent: t::accent(),
        label: t::CAP,
        strong: t::INK,
        ground: t::ground(),
    }
}

impl Inks {
    fn of(&self, i: Ink) -> Rgba {
        match i {
            Ink::Guide => self.guide,
            Ink::Ink => self.ink,
            Ink::Accent => self.accent,
        }
    }
}

/// How a drawing is placed.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Place {
    /// With words and guides (a hero or a figure), or the shape alone (a thumbnail).
    pub labels: bool,
    /// Centred on what is drawn; off for an instrument, whose content moves under a finger.
    pub fit: bool,
}

pub const FULL: Place = Place { labels: true, fit: true };
pub const FIXED: Place = Place { labels: true, fit: false };
pub const THUMB: Place = Place { labels: false, fit: true };

/// Units of ink drawn: tests check every drawing puts something on the page.
pub fn ink_count(s: &Sketch, p: Place) -> usize {
    s.marks.iter().filter(|m| p.labels || in_thumbnail(m)).count()
}

/// Draw `s` into the box (`x`, `y`, `w`, `h`, units). `key` names the drawing, so its paths are
/// rasterised once.
#[allow(clippy::too_many_arguments)]
pub fn draw(c: &mut Canvas, key: &str, s: &Sketch, x: f32, y: f32, w: f32, h: f32, p: Place) {
    let scale = (w / BOX_W).min(h / BOX_H);
    let (mx, my) = if p.fit { s.center(p.labels) } else { (BOX_W / 2.0, BOX_H / 2.0) };
    draw_at(c, key, s, scale, x + w / 2.0 - mx * scale, y + h / 2.0 - my * scale, p);
}

/// Draw `s` with its words so that what it covers starts at the box's left edge and runs to its
/// right one (the Academy's opening drawing, in line with the title under it); a drawing too tall
/// for `h` at that size is as tall as the box and narrower, still from the left. Centred in `h`.
pub fn draw_wide(c: &mut Canvas, key: &str, s: &Sketch, x: f32, y: f32, w: f32, h: f32) {
    // Labels measured as they will be set (at ten times a design unit, for the glyphs' sake).
    let measured = s.bounds_by(true, |text, figure| {
        let (style, shown) = label_style(figure, 10.0, t::INK, text);
        c.measure(&shown, style) / 10.0
    });
    let Some(b) = measured else { return };
    let (bw, bh) = ((b[2] - b[0]).max(1.0), (b[3] - b[1]).max(1.0));
    let scale = (w / bw).min(h / bh);
    draw_at(c, key, s, scale, x - b[0] * scale, y + (h - bh * scale) / 2.0 - b[1] * scale, FULL);
}

/// A label's style at `scale`, and its words as set (a caption in capitals, a figure as written).
fn label_style(figure: bool, scale: f32, colour: Rgba, text: &str) -> (Text, String) {
    if figure {
        (Text::new(FIGURE_UNITS * scale, colour).face(Weight::Serif).line(1.0), text.to_string())
    } else {
        (Text::new(LABEL_UNITS * scale, colour).face(Weight::Mono).track(LABEL_UNITS * 0.1 * scale).line(1.0), text.to_uppercase())
    }
}

/// Draw `s` at `scale` units a design unit, its origin at (`dx`, `dy`).
fn draw_at(c: &mut Canvas, key: &str, s: &Sketch, scale: f32, dx: f32, dy: f32, p: Place) {
    let k = inks();
    let px = |v: f32| dx + v * scale;
    let py = |v: f32| dy + v * scale;
    // Line widths are set in units and stay hairlines at any size.
    let hair = if p.labels { 1.8 } else { 1.5 };
    let thumb_only = !p.labels && s.marks.iter().any(|m| matches!(m, Mark::Label { .. }));
    for (i, m) in s.marks.iter().enumerate() {
        if thumb_only && !in_thumbnail(m) {
            continue;
        }
        let id = format!("{key}:{i}");
        match m {
            Mark::Line { path, ink, weight, style } => {
                let width = match ink {
                    Ink::Guide => hair * 0.5,
                    Ink::Ink => hair,
                    Ink::Accent => hair * 1.25,
                } * weight;
                let dots = *ink == Ink::Guide && *style == Stroked::Dotted;
                let pi = PathInk::Stroke {
                    width: if dots { width * 1.6 } else { width },
                    dash: match style {
                        Stroked::Solid => None,
                        Stroked::Dashed => Some((3.0 * scale, 2.4 * scale)),
                        Stroked::Dotted => Some((0.01 * scale, 2.8 * scale)),
                    },
                    round: *style != Stroked::Dashed,
                };
                let col = k.of(*ink);
                c.path(&id, &path.0, dx, dy, scale, pi, col, col);
            }
            Mark::Area { path, ink } => {
                let top = if *ink == Ink::Accent { k.accent } else { k.ink };
                c.path(&id, &path.0, dx, dy, scale, PathInk::Fill, top.a(0.15), top.a(0.0));
            }
            Mark::Band { l, t: top, r, b, ink, radius } => {
                let (from, to) = match ink {
                    Ink::Accent => (k.accent.a(0.25), k.accent.a(0.0)),
                    _ => (k.grid, k.grid.a(0.35)),
                };
                c.rect_grad(px(*l), py(*top), (r - l) * scale, (b - top) * scale, radius * scale, from, to);
            }
            Mark::Column { x, top, base, width, ink, ghost } => {
                let w = width * scale;
                let rad = (w / 2.0).min(2.2 * scale);
                if *ghost {
                    let mut r = Path::default();
                    r.round_rect(x - width / 2.0, *top, x + width / 2.0, *base, rad / scale);
                    let pi = PathInk::Stroke { width: hair * 0.6, dash: Some((hair * 1.6, hair * 1.4)), round: false };
                    c.path(&id, &r.0, dx, dy, scale, pi, k.guide, k.guide);
                } else {
                    let col = k.of(*ink);
                    c.rect_grad(px(*x) - w / 2.0, py(*top), w, (base - top) * scale, rad, col, col.a(0.35));
                }
            }
            Mark::Dot { x, y, r, ink, filled, halo } => {
                let (cx, cy, rr) = (px(*x), py(*y), r * scale);
                let col = k.of(*ink);
                if *halo {
                    c.circle(cx, cy, rr * 2.6, col.a(0.15));
                }
                if *filled {
                    c.circle(cx, cy, rr, col);
                } else {
                    // A ring knocks the ground out behind it, so lines pass under it.
                    c.circle(cx, cy, rr, k.ground);
                    c.arc(cx, cy, rr, hair * 0.9, 0.0, std::f32::consts::TAU, col, true);
                }
            }
            Mark::Label { text, x, y, anchor, ink, figure } => {
                if !p.labels {
                    continue;
                }
                let colour = if *ink == Ink::Guide { k.label } else { k.strong };
                let (style, shown) = label_style(*figure, scale, colour, text);
                let wdt = c.measure(&shown, style);
                let left = match anchor {
                    Anchor::Start => px(*x),
                    Anchor::Center => px(*x) - wdt / 2.0,
                    Anchor::End => px(*x) - wdt,
                };
                let style = Text { align: Align::Left, ..style };
                c.text(&shown, left, py(*y) - style.lh() / 2.0, style);
            }
        }
    }
}
