//! Geometry of the richer nodes: a polygon's or star's corners, rotation about a node's centre,
//! where a connector runs once its ends are attached to other nodes, the outline a line or path
//! is stroked along and its arrowheads, the shadows a node casts, a ring segment's capped ends,
//! a box's rounded corners and a shape's label box. The canvas draws with these and hit testing
//! reads them, so what you click is what you see. A connector's sides, the way round its nodes
//! and a line's label are in `lines`.
//!
//! The phone runs a port of this file
//! (`apps/relay-android/core/src/main/kotlin/com/quietsoftware/relay/core/design/Shapes.kt`):
//! `node_polygon` (a star has 5 points unless it says), `arc` and `arc_ends`, `smooth_segments`,
//! `path_segments`, `arrowheads`, `effective_shadows`, the edge points and `line_points` (routed
//! in the line's own coordinates, an elbow between two outlines whose spans as drawn overlap
//! running straight through the middle of the overlap). A change here changes it there in the
//! same piece of work, with a case in
//! `apps/relay-android/core/src/test/resources/design/layout-cases.json`, which the Rust side
//! runs too. The phone draws the plain form of what the port does not have: every head a filled
//! triangle, a line without its label, a connector towards the other end's centre, a polygon's
//! sharp corners.

use super::geom::{segment_distance, Rect};
use super::layout::{Measure, Placed};
use super::scene::Scene;
use relay_bus::design::{parse_color, takes, ArrowHead, ImageFit, Node, NodeKind, NodeOp, Route, Shadow, Side, StrokeAlign, StrokeCap, MAX_COORD, MAX_SHADOW_BLUR};
use serde_json::{json, Map, Value};

mod lines;
pub use lines::{line_label, line_runs, LineLabel};

/// A polygon's (or star's) corners inside `r`, first at the top centre, clockwise.
pub fn polygon(r: &Rect, sides: u8, star: Option<f64>) -> Vec<(f64, f64)> {
    let n = sides.clamp(3, 24) as usize;
    let (cx, cy) = (r.cx(), r.cy());
    let (rx, ry) = (r.w / 2.0, r.h / 2.0);
    let count = if star.is_some() { n * 2 } else { n };
    (0..count)
        .map(|i| {
            let angle = -std::f64::consts::FRAC_PI_2 + std::f64::consts::TAU * i as f64 / count as f64;
            let k = match star {
                Some(inner) if i % 2 == 1 => inner,
                _ => 1.0,
            };
            (cx + rx * k * angle.cos(), cy + ry * k * angle.sin())
        })
        .collect()
}

/// The corners of a polygon node in its placed box (a star has 5 points unless it says),
/// mirrored as it is flipped. With a `radius` each corner is the points of its arc, close enough
/// that no canvas needs to know it is one.
pub fn node_polygon(n: &Node, r: &Rect) -> Vec<(f64, f64)> {
    let sides = n.sides.unwrap_or(if n.star.is_some() { 5 } else { 3 });
    let pts: Vec<(f64, f64)> = polygon(r, sides, n.star).into_iter().map(|p| flipped(n, r, p)).collect();
    match n.radius.filter(|v| v.is_finite() && *v > 0.0) {
        Some(radius) => round_corners(&pts, radius),
        None => pts,
    }
}

/// The closed polygon `pts` with its corners rounded by `radius`, each by as much of it as keeps
/// its arc within half of the sides it joins.
fn round_corners(pts: &[(f64, f64)], radius: f64) -> Vec<(f64, f64)> {
    let count = pts.len();
    let mut out = Vec::with_capacity(count * 8);
    for i in 0..count {
        let (before, p, after) = (pts[(i + count - 1) % count], pts[i], pts[(i + 1) % count]);
        let way = |to: (f64, f64)| {
            let len = (to.0 - p.0).hypot(to.1 - p.1);
            (((to.0 - p.0) / len.max(1e-9), (to.1 - p.1) / len.max(1e-9)), len)
        };
        let ((u, long_u), (v, long_v)) = (way(before), way(after));
        // Half the angle between the two sides, and how far along them the arc begins.
        let half = ((u.0 * v.0 + u.1 * v.1).clamp(-1.0, 1.0)).acos() / 2.0;
        let along = (radius / half.tan().max(1e-9)).min(long_u / 2.0).min(long_v / 2.0);
        let fits = along * half.tan();
        if along < 1e-6 || half > std::f64::consts::FRAC_PI_2 - 1e-6 {
            out.push(p);
            continue;
        }
        let (from, to) = ((p.0 + u.0 * along, p.1 + u.1 * along), (p.0 + v.0 * along, p.1 + v.1 * along));
        let mid = (u.0 + v.0, u.1 + v.1);
        let len = mid.0.hypot(mid.1);
        let far = fits / half.sin();
        let c = (p.0 + mid.0 / len * far, p.1 + mid.1 / len * far);
        let start = (from.1 - c.1).atan2(from.0 - c.0);
        let sweep = {
            let turn = (to.1 - c.1).atan2(to.0 - c.0) - start;
            (turn + std::f64::consts::PI).rem_euclid(std::f64::consts::TAU) - std::f64::consts::PI
        };
        // Within a fiftieth of a pixel, so it stays round zoomed in.
        let step = 2.0 * (1.0 - 0.02 / fits.max(0.02)).acos().max(0.03);
        let steps = ((sweep.abs() / step).ceil() as usize).clamp(1, 64);
        out.extend((0..=steps).map(|k| {
            let (s, co) = (start + sweep * k as f64 / steps as f64).sin_cos();
            (c.0 + fits * co, c.1 + fits * s)
        }));
    }
    out
}

/// Where a picture `wide` by `tall` goes for `n`'s box `r`: as its `fit` says, the room to spare
/// (or the part cut off) shared as its `position` does.
pub fn picture_box(n: &Node, r: &Rect, wide: f64, tall: f64) -> Rect {
    let (across, down) = (r.w / wide.max(1e-9), r.h / tall.max(1e-9));
    let share = match n.fit.unwrap_or(ImageFit::Cover) {
        ImageFit::Stretch => return *r,
        ImageFit::Cover => across.max(down),
        ImageFit::Contain => across.min(down),
    };
    let (w, h) = (wide * share, tall * share);
    let [x, y] = n.position.unwrap_or([0.5, 0.5]);
    Rect::new(r.x + (r.w - w) * x, r.y + (r.h - h) * y, w, h)
}

/// How far past the edge it runs along a stroke `width` wide lies, as `stroke_align` has it: none
/// of it (inside, but for a text's), half, or all.
pub fn stroke_out(n: &Node, width: f64) -> f64 {
    let place = n.stroke_align.unwrap_or(if n.kind == NodeKind::Text { StrokeAlign::Outside } else { StrokeAlign::Inside });
    width.max(0.0)
        * match place {
            StrokeAlign::Inside => 0.0,
            StrokeAlign::Center => 0.5,
            StrokeAlign::Outside => 1.0,
        }
}

/// The box and corner radii a box's border is drawn inside: its own, grown by what of the border
/// `stroke_align` puts outside.
pub fn border_box(n: &Node, r: &Rect) -> (Rect, [f64; 4]) {
    let radii = corner_radii(n, r);
    if matches!(n.stroke_align, None | Some(StrokeAlign::Inside)) {
        return (*r, radii);
    }
    let sides = n.stroke_widths.unwrap_or([n.stroke_width.unwrap_or(1.0); 4]).map(|w| stroke_out(n, if w.is_finite() { w.min(1000.0) } else { 0.0 }));
    let [top, right, bottom, left] = sides;
    let grown = [top.max(left), top.max(right), bottom.max(right), bottom.max(left)];
    let radii = std::array::from_fn(|i| if radii[i] > 0.0 { radii[i] + grown[i] } else { 0.0 });
    (Rect::new(r.x - left, r.y - top, r.w + left + right, r.h + top + bottom), radii)
}

/// How far past its own edge `n`'s stroke is painted: 0 for one inside it, or for none.
pub fn border_reach(n: &Node) -> f64 {
    if n.stroke.is_none() && n.stroke_gradient.is_none() {
        return 0.0;
    }
    let width = n.stroke_widths.map_or(n.stroke_width.unwrap_or(1.0), |sides| sides.into_iter().fold(0.0, f64::max));
    stroke_out(n, if width.is_finite() { width.min(1000.0) } else { 0.0 })
}

/// `p` mirrored inside `r` as `n` is flipped (`flip_x`, `flip_y`).
pub fn flipped(n: &Node, r: &Rect, (x, y): (f64, f64)) -> (f64, f64) {
    let x = if n.flip_x == Some(true) { 2.0 * r.cx() - x } else { x };
    let y = if n.flip_y == Some(true) { 2.0 * r.cy() - y } else { y };
    (x, y)
}

/// An ellipse's arc as start and sweep in degrees (clockwise from the top, the sweep within
/// ±360) and its hole as a fraction of the radius; `None` for a whole ellipse.
pub fn arc(n: &Node) -> Option<(f64, f64, f64)> {
    let a = n.arc.as_ref().filter(|_| n.kind == NodeKind::Ellipse)?;
    let sweep = a.sweep.clamp(-360.0, 360.0);
    let inner = a.inner.clamp(0.0, 0.99);
    (sweep.abs() < 360.0 || inner > 0.0).then_some((a.start, sweep, inner))
}

/// One end of a ring segment: where it meets the outer and the inner edge, and the unit
/// tangent pointing away from the drawn part.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct ArcEnd {
    pub outer: (f64, f64),
    pub inner: (f64, f64),
    pub out: (f64, f64),
}

impl ArcEnd {
    /// The middle of the end, between its edges: a round cap's centre.
    pub fn mid(&self) -> (f64, f64) {
        ((self.outer.0 + self.inner.0) / 2.0, (self.outer.1 + self.inner.1) / 2.0)
    }

    /// Half the ring's thickness at this end: how far its cap reaches past it.
    pub fn cap_radius(&self) -> f64 {
        (self.outer.0 - self.inner.0).hypot(self.outer.1 - self.inner.1) / 2.0
    }
}

/// A ring segment's two ends, at `start` and at `start + sweep`, and how they are capped: only
/// for a ring segment (`inner` above 0, `sweep` under 360) whose `arc.cap` is round or square.
/// The point at angle `a` and fraction `k` of the radius is `(cx + rx·k·sin a, cy − ry·k·cos a)`.
pub fn arc_ends(n: &Node, r: &Rect) -> Option<(StrokeCap, [ArcEnd; 2])> {
    let cap = n.arc.as_ref()?.cap.filter(|c| *c != StrokeCap::Butt)?;
    let (start, sweep, inner) = arc(n)?;
    if inner <= 0.0 || sweep.abs() >= 360.0 {
        return None;
    }
    let (cx, cy, rx, ry) = (r.cx(), r.cy(), r.w / 2.0, r.h / 2.0);
    let end = |deg: f64, away: f64| {
        let (s, c) = deg.to_radians().sin_cos();
        let at = |k: f64| (cx + rx * k * s, cy - ry * k * c);
        // The way the ring runs at this angle, clockwise.
        let (tx, ty) = (rx * c, ry * s);
        let len = tx.hypot(ty).max(1e-9);
        ArcEnd { outer: at(1.0), inner: at(inner), out: (away * tx / len, away * ty / len) }
    };
    let way = if sweep >= 0.0 { 1.0 } else { -1.0 };
    Some((cap, [end(start, -way), end(start + sweep, way)]))
}

/// How far a ring segment's capped ends may reach past its box `r`: the larger end's cap
/// radius (half the ring's thickness there) when its `arc.cap` is round or square, else 0. A
/// round cap stays inside; a square one on a thick ring can pass the box by up to this.
pub fn cap_reach(n: &Node, r: &Rect) -> f64 {
    arc_ends(n, r).map_or(0.0, |(_, ends)| ends[0].cap_radius().max(ends[1].cap_radius()))
}

/// Whether `(x, y)` is on an ellipse's drawn part: inside its outline, outside its hole and
/// within its arc's sweep or on a capped end of it (a square cap is hit as a round one),
/// `slop` page pixels either way.
pub fn on_ellipse(n: &Node, r: &Rect, x: f64, y: f64, slop: f64) -> bool {
    let (rx, ry) = (r.w / 2.0, r.h / 2.0);
    if rx <= 0.0 || ry <= 0.0 {
        return false;
    }
    let (u, v) = ((x - r.cx()) / (rx + slop), (y - r.cy()) / (ry + slop));
    let d = (u * u + v * v).sqrt();
    if d > 1.0 {
        return false;
    }
    let Some((start, sweep, inner)) = arc(n) else {
        return true;
    };
    let (hu, hv) = ((x - r.cx()) / (rx * inner - slop).max(1e-9), (y - r.cy()) / (ry * inner - slop).max(1e-9));
    if inner > 0.0 && hu * hu + hv * hv < 1.0 {
        return false;
    }
    if sweep.abs() >= 360.0 {
        return true;
    }
    let angle = u.atan2(-v).to_degrees().rem_euclid(360.0);
    let swept = if sweep >= 0.0 { (angle - start).rem_euclid(360.0) <= sweep } else { (start - angle).rem_euclid(360.0) <= -sweep };
    swept
        || arc_ends(n, r).is_some_and(|(_, ends)| {
            ends.iter().any(|e| {
                let m = e.mid();
                (x - m.0).hypot(y - m.1) <= e.cap_radius() + slop
            })
        })
}

/// The shadow a sticky casts when it names none: soft, 3 px down, 22% black.
pub fn sticky_shadow() -> Shadow {
    Shadow { x: 0.0, y: 3.0, blur: 10.0, spread: 0.0, color: "#00000038".into(), inset: false }
}

/// The shadows `n` draws, in paint order (the last on top): its `shadows`, else its `shadow`,
/// less any whose colour is wholly clear, which is how a node says it casts none. A sticky that
/// names none casts `sticky_shadow`. Text, lines, paths and icons cast outer shadows only and
/// without spread (a glow is one with no offset), whatever is stored or laid under by a style;
/// kinds that draw no shadow (a group, a page) cast none. Paint, hit reach and bounds read it.
pub fn effective_shadows(n: &Node) -> Vec<Shadow> {
    if !takes(n.kind, "shadow") {
        return Vec::new();
    }
    let list = n.shadow_list();
    if list.is_empty() {
        return if n.kind == NodeKind::Sticky { vec![sticky_shadow()] } else { Vec::new() };
    }
    let glow = matches!(n.kind, NodeKind::Text | NodeKind::Line | NodeKind::Path | NodeKind::Icon);
    list.iter()
        .filter(|s| !parse_color(&s.color).is_some_and(|c| c[3] == 0))
        .filter(|s| !(glow && s.inset))
        .map(|s| if glow { Shadow { spread: 0.0, ..s.clone() } } else { s.clone() })
        .collect()
}

/// How far `n`'s outer shadows reach past what casts them, whatever its turn: for each outer
/// shadow, twice its blur (capped at 200, as paint draws it) plus its spread past the edge plus
/// its offset's length; the largest of these.
pub fn shadow_reach(n: &Node) -> f64 {
    effective_shadows(n)
        .iter()
        .filter(|s| !s.inset)
        .map(|s| s.blur.clamp(0.0, MAX_SHADOW_BLUR) * 2.0 + s.spread.max(0.0) + s.x.hypot(s.y))
        .fold(0.0, f64::max)
}

/// A kind's corner radius when it names none: a sticky's 6, 0 for everything else.
pub fn default_radius(kind: NodeKind) -> f64 {
    if kind == NodeKind::Sticky {
        6.0
    } else {
        0.0
    }
}

/// The one corner radius a field shows for `n`: the largest of its `radii`, else its `radius`,
/// else its kind's default (a sticky's 6).
pub fn radius(n: &Node) -> f64 {
    match n.radii {
        Some(radii) => radii.into_iter().fold(0.0, f64::max),
        None => n.radius.unwrap_or(default_radius(n.kind)),
    }
}

/// The edits that give `ids` corner radius `v` (0 or more) on every corner: `radius` null where
/// `v` is the kind's default and the node has no `style`, so an unstyled sticky at 6 keeps its
/// default and a sticky at 0 is written, and `radii` cleared. A styled node is written `v`: its
/// style lays its radius under a node that sets none, so null would hand the corners back to
/// it. Nodes whose kind has no corners are left out.
pub fn radius_ops(scene: &Scene, ids: &[String], v: f64) -> Vec<NodeOp> {
    let v = if v.is_finite() { v.clamp(0.0, MAX_COORD) } else { 0.0 };
    ids.iter()
        .filter_map(|id| scene.node(id))
        .filter(|n| takes(n.kind, "radius"))
        .map(|n| {
            let mut set = Map::new();
            let default = n.style.is_none() && v == default_radius(n.kind);
            set.insert("radius".into(), if default { Value::Null } else { json!(v) });
            set.insert("radii".into(), Value::Null);
            NodeOp::Update { id: n.id.clone(), set }
        })
        .collect()
}

/// The one border weight a field shows for `n`: the widest of its `stroke_widths`, else its
/// `stroke_width`, else `default` (1 for a border, 2 for a line).
pub fn stroke_weight(n: &Node, default: f64) -> f64 {
    match n.stroke_widths {
        Some(sides) => sides.into_iter().fold(0.0, f64::max),
        None => n.stroke_width.unwrap_or(default),
    }
}

/// The edits that give `ids` border weight `v` (0 to 1000) all round: `stroke_width` `v`, and
/// `stroke_widths` cleared where the kind has sides, as [`radius_ops`] clears `radii`. A node's
/// own weight also keeps a style's sides off it.
pub fn stroke_width_ops(scene: &Scene, ids: &[String], v: f64) -> Vec<NodeOp> {
    let v = if v.is_finite() { v.clamp(0.0, 1000.0) } else { 0.0 };
    ids.iter()
        .filter_map(|id| scene.node(id))
        .filter(|n| takes(n.kind, "stroke_width"))
        .map(|n| {
            let mut set = Map::new();
            set.insert("stroke_width".into(), json!(v));
            if takes(n.kind, "stroke_widths") {
                set.insert("stroke_widths".into(), Value::Null);
            }
            NodeOp::Update { id: n.id.clone(), set }
        })
        .collect()
}

/// A box's corner radii as painted, top-left, top-right, bottom-right, bottom-left: `radii`,
/// else `radius` (a sticky's 6 by default) on every corner, each at most half the box's shorter
/// side; all 0 for kinds whose box is not rounded.
pub fn corner_radii(n: &Node, r: &Rect) -> [f64; 4] {
    if !matches!(n.kind, NodeKind::Rect | NodeKind::Frame | NodeKind::Sticky | NodeKind::Image) {
        return [0.0; 4];
    }
    let cap = |v: f64| v.min(r.w / 2.0).min(r.h / 2.0).max(0.0);
    n.radii.unwrap_or([n.radius.unwrap_or(default_radius(n.kind)); 4]).map(cap)
}

/// A rounded corner: its radius, its circle's centre and the way out of the box there.
type Corner = (f64, (f64, f64), (f64, f64));

/// Each rounded corner of `r`, top-left first, clockwise.
fn corners(r: &Rect, [tl, tr, br, bl]: [f64; 4]) -> [Corner; 4] {
    [
        (tl, (r.x + tl, r.y + tl), (-1.0, -1.0)),
        (tr, (r.right() - tr, r.y + tr), (1.0, -1.0)),
        (br, (r.right() - br, r.bottom() - br), (1.0, 1.0)),
        (bl, (r.x + bl, r.bottom() - bl), (-1.0, 1.0)),
    ]
}

/// Whether `(x, y)` is in `r` with its corners rounded by `radii` (`corner_radii`), reaching
/// `pad_x` and `pad_y` past its sides (and the smaller of the two past a rounded corner).
pub fn in_rounded_box(r: &Rect, radii: [f64; 4], x: f64, y: f64, pad_x: f64, pad_y: f64) -> bool {
    if x < r.x - pad_x || x > r.right() + pad_x || y < r.y - pad_y || y > r.bottom() + pad_y {
        return false;
    }
    let pad = pad_x.min(pad_y);
    corners(r, radii).iter().all(|&(c, (cx, cy), (sx, sy))| c <= 0.0 || (x - cx) * sx <= 0.0 || (y - cy) * sy <= 0.0 || (x - cx).hypot(y - cy) <= c + pad)
}

/// Whether `n` is a connector: a line drawn from its ends (`from`, `to`) or along a `route`,
/// not from its own points.
pub fn routed(n: &Node) -> bool {
    n.kind == NodeKind::Line && (n.from.is_some() || n.to.is_some() || n.route.is_some())
}

/// Whether `n` is drawn as a closed shape: a free line or path of three or more points with
/// `closed` (fewer points have no inside, and a connector is never closed). It strokes inside
/// its edge as a polygon does, and draws no arrowheads.
pub fn closed_shape(n: &Node) -> bool {
    fillable_line(n) && n.closed == Some(true)
}

/// Whether a free line or path has an inside to fill: three or more points, closed or not.
pub fn fillable_line(n: &Node) -> bool {
    matches!(n.kind, NodeKind::Line | NodeKind::Path) && !routed(n) && n.points.as_ref().is_some_and(|p| p.len() > 2)
}

/// A rect's, ellipse's or polygon's label box in its box `r`: inside `Node::label_inset` at its
/// width (`padding`, else 12 px at the sides, an eighth of a narrow shape's width), as wide as
/// that leaves (the width its words wrap at), as tall as its words, centred on the inset box.
/// It may be taller than the shape. `None` without words. Paint draws the label here and
/// bounds count it.
pub fn label_box(n: &Node, r: &Rect, measure: &dyn Measure) -> Option<Rect> {
    if n.text.as_deref().is_none_or(str::is_empty) {
        return None;
    }
    let [t, rt, b, l] = n.label_inset(r.w);
    let inner = Rect::new(r.x + l, r.y + t, (r.w - l - rt).max(1.0), (r.h - t - b).max(0.0));
    let (_, h) = measure.measure(n, Some(inner.w));
    Some(Rect::new(inner.x, inner.cy() - h / 2.0, inner.w, h))
}

/// A smooth curve through `pts` (Catmull-Rom) as cubic segments: each its two control points
/// and its end, from `pts[0]`. Closed, it runs back to the first point.
pub fn smooth_segments(pts: &[(f64, f64)], closed: bool) -> Vec<[(f64, f64); 3]> {
    let n = pts.len();
    if n < 2 {
        return Vec::new();
    }
    let at = |i: isize| -> (f64, f64) {
        if closed {
            pts[i.rem_euclid(n as isize) as usize]
        } else {
            pts[i.clamp(0, n as isize - 1) as usize]
        }
    };
    let count = if closed { n } else { n - 1 };
    (0..count as isize)
        .map(|i| {
            let (p0, p1, p2, p3) = (at(i - 1), at(i), at(i + 1), at(i + 2));
            let c1 = (p1.0 + (p2.0 - p0.0) / 6.0, p1.1 + (p2.1 - p0.1) / 6.0);
            let c2 = (p2.0 - (p3.0 - p1.0) / 6.0, p2.1 - (p3.1 - p1.1) / 6.0);
            [c1, c2, p2]
        })
        .collect()
}

/// One piece of a stroke, from where the piece before it ended.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Seg {
    /// Straight to a point.
    Line((f64, f64)),
    /// A quadratic curve: its control point and its end.
    Quad((f64, f64), (f64, f64)),
    /// A cubic curve: its two control points and its end.
    Cubic((f64, f64), (f64, f64), (f64, f64)),
}

/// A free line's or path's stroke as the painter draws it, from its first point (`origin` plus
/// each of `points`): one point is a dot; a `smooth` line is a Catmull-Rom curve through its
/// points; a path of three or more points runs in quadratic curves turning at each point
/// between the midpoints, then straight to its last; anything else runs straight from point to
/// point; and a closed shape (`closed_shape`) runs back to its start. The start and the pieces,
/// `None` without points. Paint builds its path from this and hit testing flattens it, so the
/// two cannot drift apart.
pub fn path_segments(n: &Node, origin: (f64, f64)) -> Option<((f64, f64), Vec<Seg>)> {
    let points = n.points.as_deref().filter(|p| !p.is_empty())?;
    let at = |p: &[f64; 2]| (origin.0 + p[0], origin.1 + p[1]);
    let start = at(&points[0]);
    let closed = closed_shape(n);
    let mut segs = Vec::with_capacity(points.len() + 1);
    if points.len() == 1 {
        segs.push(Seg::Line((start.0 + 0.01, start.1)));
    } else if n.kind == NodeKind::Line && n.smooth == Some(true) && points.len() > 2 {
        let pts: Vec<(f64, f64)> = points.iter().map(at).collect();
        segs.extend(smooth_segments(&pts, closed).into_iter().map(|[c1, c2, to]| Seg::Cubic(c1, c2, to)));
    } else if n.kind == NodeKind::Path && points.len() > 2 {
        for w in points.windows(2).skip(1) {
            let (c, next) = (at(&w[0]), at(&w[1]));
            segs.push(Seg::Quad(c, ((c.0 + next.0) / 2.0, (c.1 + next.1) / 2.0)));
        }
        segs.push(Seg::Line(at(&points[points.len() - 1])));
    } else {
        segs.extend(points[1..].iter().map(at).map(Seg::Line));
    }
    if closed {
        segs.push(Seg::Line(start));
    }
    Some((start, segs))
}

/// A free line's or path's outline in page coordinates as a polyline: `path_segments` from its
/// box's corner, curves flattened. Connectors are `line_points`'s.
pub fn stroke_outline(n: &Node, r: &Rect) -> Vec<(f64, f64)> {
    let Some((start, segs)) = path_segments(n, (r.x, r.y)) else {
        return Vec::new();
    };
    let mut out = vec![start];
    let mut from = start;
    for seg in segs {
        let to = match seg {
            Seg::Line(to) => {
                out.push(to);
                to
            }
            Seg::Quad(c, to) => {
                // The same curve as a cubic: each control two thirds of the way to `c`.
                let third = |p: (f64, f64)| (p.0 + 2.0 / 3.0 * (c.0 - p.0), p.1 + 2.0 / 3.0 * (c.1 - p.1));
                flatten_into(&mut out, [from, third(from), third(to), to]);
                to
            }
            Seg::Cubic(c1, c2, to) => {
                flatten_into(&mut out, [from, c1, c2, to]);
                to
            }
        };
        from = to;
    }
    out
}

/// Append a cubic's points after its start, in as few steps as keep it within about a quarter
/// pixel (1 to 16), so a long pen path stays cheap to hover.
fn flatten_into(out: &mut Vec<(f64, f64)>, [a, c1, c2, b]: [(f64, f64); 4]) {
    let bend = segment_distance(c1.0, c1.1, a, b).max(segment_distance(c2.0, c2.1, a, b));
    let steps = ((bend / 0.25).sqrt().ceil() as usize).clamp(1, 16);
    out.extend((1..=steps).map(|i| cubic_at([a, c1, c2, b], i as f64 / steps as f64)));
}

fn cubic_at([a, c1, c2, b]: [(f64, f64); 4], t: f64) -> (f64, f64) {
    let u = 1.0 - t;
    let f = |a: f64, b: f64, c: f64, d: f64| u * u * u * a + 3.0 * u * u * t * b + 3.0 * u * t * t * c + t * t * t * d;
    (f(a.0, c1.0, c2.0, b.0), f(a.1, c1.1, c2.1, b.1))
}

/// How far an arrowhead's wings reach to each side of its line, as a fraction of its length.
pub const ARROW_WING: f64 = 0.55;

/// The weight paint strokes a line or path at: `stroke_width`, else 2, at least 0.5.
pub fn line_width(n: &Node) -> f64 {
    n.stroke_width.unwrap_or(2.0).max(0.5)
}

/// An arrowhead's length along its line: three and a half times the weight, at least 8 px.
pub fn arrow_size(n: &Node) -> f64 {
    (line_width(n) * 3.5).max(8.0)
}

/// An arrowhead: the point of it, on the line's end, and its outline.
#[derive(Debug, Clone, PartialEq)]
pub struct Head {
    pub tip: (f64, f64),
    pub outline: Vec<(f64, f64)>,
}

/// A head's outline, its point first, `at` a place so far back along the line and to its side.
fn head_outline(kind: Option<ArrowHead>, size: f64, width: f64, at: &dyn Fn(f64, f64) -> (f64, f64)) -> Vec<(f64, f64)> {
    let wing = size * ARROW_WING;
    match kind.unwrap_or(ArrowHead::Triangle) {
        ArrowHead::Triangle => vec![at(0.0, 0.0), at(size, wing), at(size, -wing)],
        ArrowHead::Open => {
            // Two strokes as heavy as the line, meeting at the point: so far apart along the line,
            // and squared off at their ends.
            let lean = size.hypot(wing);
            let (thick, across, along) = (width * lean / wing, width * size / lean, width * wing / lean);
            vec![at(0.0, 0.0), at(size, wing), at(size + along, wing - across), at(thick, 0.0), at(size + along, across - wing), at(size, -wing)]
        }
        ArrowHead::Circle => {
            let r = size * 0.45;
            (0..32).map(|i| (std::f64::consts::TAU * f64::from(i) / 32.0).sin_cos()).map(|(s, c)| at(r - r * c, r * s)).collect()
        }
        ArrowHead::Diamond => vec![at(0.0, 0.0), at(size * 0.65, size * 0.4), at(size * 1.3, 0.0), at(size * 0.65, -size * 0.4)],
        ArrowHead::Bar => vec![at(0.0, wing), at(width, wing), at(width, -wing), at(0.0, -wing)],
    }
}

/// How far short of its first and its last point a line stops, so that its own ends do not show
/// past its heads.
pub fn heads_back(n: &Node) -> (f64, f64) {
    let (size, width) = (arrow_size(n), line_width(n));
    let back = |wants: Option<bool>, kind: Option<ArrowHead>| {
        if wants != Some(true) {
            return 0.0;
        }
        match kind.unwrap_or(ArrowHead::Triangle) {
            ArrowHead::Triangle => size * 0.6,
            // The line's round end stays inside the strokes that meet there.
            ArrowHead::Open => width * 1.2,
            ArrowHead::Circle => size * 0.45,
            ArrowHead::Diamond => size * 0.65,
            ArrowHead::Bar => width / 2.0,
        }
    };
    (back(n.arrow_start, n.arrow_start_kind), back(n.arrow_end, n.arrow_end_kind))
}

/// The arrowheads a line or path draws, end first, each its point and the outline to fill (its
/// point first), in the coordinates its points are drawn in, with `r` its placed box: one per end
/// that asks for one (`arrow_end`, `arrow_start`) on the last or first segment, as long as it is.
/// A closed shape draws none. Paint fills these and hit testing takes them, so a click on a wing
/// selects the line.
pub fn arrowheads(scene: &Scene, placed: &Placed, n: &Node, r: &Rect) -> Vec<Head> {
    let wants = |end: Option<bool>| end == Some(true);
    if !matches!(n.kind, NodeKind::Line | NodeKind::Path) || closed_shape(n) || !(wants(n.arrow_end) || wants(n.arrow_start)) {
        return Vec::new();
    }
    let pts: Vec<(f64, f64)> = if routed(n) {
        line_points(scene, placed, n).0
    } else {
        n.points.iter().flatten().map(|p| (r.x + p[0], r.y + p[1])).collect()
    };
    if pts.len() < 2 {
        return Vec::new();
    }
    let (last, size) = (pts.len() - 1, arrow_size(n));
    [(n.arrow_end, n.arrow_end_kind, pts[last - 1], pts[last]), (n.arrow_start, n.arrow_start_kind, pts[1], pts[0])]
        .into_iter()
        .filter(|(end, ..)| wants(*end))
        .filter_map(|(_, kind, from, tip)| {
            let (dx, dy) = (tip.0 - from.0, tip.1 - from.1);
            let len = dx.hypot(dy);
            if len < 0.001 {
                return None;
            }
            let (ux, uy) = (dx / len, dy / len);
            // `back` from the point along the line, `side` of it.
            let at = |back: f64, side: f64| (tip.0 - ux * back - uy * side, tip.1 - uy * back + ux * side);
            Some(Head { tip, outline: head_outline(kind, size, line_width(n), &at) })
        })
        .collect()
}

/// Whether `(x, y)` is inside the closed polygon `points` (even-odd).
pub fn inside(points: &[(f64, f64)], x: f64, y: f64) -> bool {
    let mut odd = false;
    let mut j = points.len().wrapping_sub(1);
    for i in 0..points.len() {
        let (xi, yi) = points[i];
        let (xj, yj) = points[j];
        if (yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi {
            odd = !odd;
        }
        j = i;
    }
    odd
}

/// `(x, y)` turned by `degrees` clockwise about `(cx, cy)`.
pub fn rotate(x: f64, y: f64, cx: f64, cy: f64, degrees: f64) -> (f64, f64) {
    let (s, c) = degrees.to_radians().sin_cos();
    let (dx, dy) = (x - cx, y - cy);
    (cx + dx * c - dy * s, cy + dx * s + dy * c)
}

/// A node's turn, 0 for none.
pub fn rotation(n: &Node) -> f64 {
    n.rotation.unwrap_or(0.0)
}

/// The box a turned rectangle covers.
pub fn rotated_bounds(r: &Rect, degrees: f64) -> Rect {
    rotated_bounds_about(r, degrees, r.cx(), r.cy())
}

/// The box `r` covers once turned `degrees` clockwise about `(cx, cy)`: how a node's drawing,
/// which can reach past its box, turns about the box's centre, and how a turned frame carries
/// what is inside it.
pub fn rotated_bounds_about(r: &Rect, degrees: f64, cx: f64, cy: f64) -> Rect {
    if degrees == 0.0 {
        return *r;
    }
    Rect::around(r.corners().map(|(x, y)| rotate(x, y, cx, cy, degrees))).unwrap_or(*r)
}

/// `id`'s own turn as its centre (in its parent's coordinates) and degrees, when it has one.
fn turn_of(scene: &Scene, placed: &Placed, id: &str) -> Option<(f64, f64, f64)> {
    let turn = rotation(scene.node(id)?);
    let r = placed.rect(id)?;
    (turn != 0.0).then(|| (r.cx(), r.cy(), turn))
}

/// The turns `id` is drawn inside, outermost first: each turned ancestor's centre (where its
/// placed box puts it, in its own parent's coordinates) and its turn in degrees. Paint nests
/// them and hit testing undoes them one level at a time; layout places every node unturned.
pub fn turned_ancestors(scene: &Scene, placed: &Placed, id: &str) -> Vec<(f64, f64, f64)> {
    let mut out: Vec<(f64, f64, f64)> = scene.ancestors(id).into_iter().filter_map(|a| turn_of(scene, placed, a)).collect();
    out.reverse();
    out
}

/// The turns a point inside `id` is drawn through: its ancestors' and its own, outermost first.
fn frame_turns(scene: &Scene, placed: &Placed, id: &str) -> Vec<(f64, f64, f64)> {
    let mut turns = turned_ancestors(scene, placed, id);
    turns.extend(turn_of(scene, placed, id));
    turns
}

/// A page point as `frame` sees it, in the coordinates its children are placed in: undone
/// through each turn from the page down to `frame`'s own, outermost first, as hit testing walks
/// into a turned frame. A dragged child's pointer goes through its parent's.
pub fn to_local(scene: &Scene, placed: &Placed, frame: &str, x: f64, y: f64) -> (f64, f64) {
    frame_turns(scene, placed, frame).iter().fold((x, y), |p, &(cx, cy, d)| rotate(p.0, p.1, cx, cy, -d))
}

/// `to_local`'s inverse: a point in `frame`'s coordinates where it is drawn on the page.
pub fn to_page_pt(scene: &Scene, placed: &Placed, frame: &str, x: f64, y: f64) -> (f64, f64) {
    frame_turns(scene, placed, frame).iter().rev().fold((x, y), |p, &(cx, cy, d)| rotate(p.0, p.1, cx, cy, d))
}

/// Where `id` is drawn on the page: its placed box moved to where its ancestors' turns carry its
/// centre, and its whole turn, its own and theirs (turns about different centres add up to one
/// turn by their sum). Selection outlines, handles and the gestures on a child of a turned
/// frame read it.
pub fn visual(scene: &Scene, placed: &Placed, id: &str) -> Option<(Rect, f64)> {
    let r = placed.rect(id)?;
    let mut turn = rotation(scene.node(id)?);
    let ancestors = turned_ancestors(scene, placed, id);
    if ancestors.is_empty() {
        return Some((r, turn));
    }
    let mut c = (r.cx(), r.cy());
    for &(cx, cy, d) in ancestors.iter().rev() {
        c = rotate(c.0, c.1, cx, cy, d);
        turn += d;
    }
    Some((Rect::new(c.0 - r.w / 2.0, c.1 - r.h / 2.0, r.w, r.h), turn))
}

/// Where `id`'s centre is drawn on the page and its whole turn (`visual`'s): the frame a
/// connector meets it in.
pub fn page_frame(scene: &Scene, placed: &Placed, id: &str) -> Option<((f64, f64), f64)> {
    visual(scene, placed, id).map(|(r, turn)| ((r.cx(), r.cy()), turn))
}

/// What `n` draws before its own turn, as a box in its parent's coordinates: a line's or path's
/// drawn points, wherever its stored box is (a line an agent wrote without `w`/`h` has a 0x0 box
/// at its first point), and any other node's placed box. `None` for what is not placed.
pub fn drawn_box(scene: &Scene, placed: &Placed, n: &Node) -> Option<Rect> {
    let r = placed.rect(&n.id)?;
    let pts = match n.kind {
        NodeKind::Line if routed(n) => {
            let (pts, curved) = line_points(scene, placed, n);
            if curved {
                flatten_curve(&pts)
            } else {
                pts
            }
        }
        NodeKind::Line | NodeKind::Path => stroke_outline(n, &r),
        _ => return Some(r),
    };
    Some(Rect::around(pts).unwrap_or(r))
}

/// The box `id` covers as it is drawn among its siblings: `drawn_box` turned by its own turn
/// about its placed box's centre, as paint turns it. What snapping lines a moving box up with,
/// and what it lines up.
pub fn shown_rect(scene: &Scene, placed: &Placed, id: &str) -> Option<Rect> {
    let (n, r) = (scene.node(id)?, placed.rect(id)?);
    Some(rotated_bounds_about(&drawn_box(scene, placed, n)?, rotation(n), r.cx(), r.cy()))
}

/// Where the ray from `from` along `dir` (page coordinates) last leaves node `n`'s outline as it
/// is drawn, with `r` its placed box and `(centre, turn)` its `page_frame`: its box with its
/// rounded corners, its ellipse (an arc keeps the whole outline) or its polygon, turned. `None`
/// when the ray misses it, so a point it gives is always on the outline.
fn exit_point(n: &Node, r: &Rect, (centre, turn): ((f64, f64), f64), from: (f64, f64), dir: (f64, f64)) -> Option<(f64, f64)> {
    if dir == (0.0, 0.0) {
        return None;
    }
    // In the node's own frame: unturned, its box around its drawn centre.
    let (o, d) = if turn == 0.0 { (from, dir) } else { (rotate(from.0, from.1, centre.0, centre.1, -turn), rotate(dir.0, dir.1, 0.0, 0.0, -turn)) };
    let own = if centre == (r.cx(), r.cy()) { *r } else { Rect::new(centre.0 - r.w / 2.0, centre.1 - r.h / 2.0, r.w, r.h) };
    let rel = (o.0 - centre.0, o.1 - centre.1);
    let (hw, hh) = (r.w / 2.0, r.h / 2.0);
    let t = match n.kind {
        NodeKind::Ellipse => ellipse_exit(hw, hh, rel, d),
        NodeKind::Polygon => polygon_exit(&node_polygon(n, &own), o, d),
        _ => box_exit(hw, hh, corner_radii(n, &own), rel, d),
    }?;
    let p = (o.0 + d.0 * t, o.1 + d.1 * t);
    Some(if turn == 0.0 { p } else { rotate(p.0, p.1, centre.0, centre.1, turn) })
}

/// How far along `d` the ray from `o` (both from a box's centre) leaves the box of half sizes
/// `hw` by `hh` with corners rounded by `radii`; `None` when it misses, a ray that crosses only
/// the empty part of a rounded corner included.
fn box_exit(hw: f64, hh: f64, radii: [f64; 4], o: (f64, f64), d: (f64, f64)) -> Option<f64> {
    let (mut near, mut far) = (f64::NEG_INFINITY, f64::INFINITY);
    for (o, d, half) in [(o.0, d.0, hw), (o.1, d.1, hh)] {
        if d == 0.0 {
            if o.abs() > half {
                return None;
            }
            continue;
        }
        let (a, b) = ((-half - o) / d, (half - o) / d);
        (near, far) = (near.max(a.min(b)), far.min(a.max(b)));
    }
    if near > far || far < 0.0 {
        return None;
    }
    // Leaving through a rounded corner: where the ray crosses the corner's circle instead. One
    // that has been inside the outline crosses it; one that misses it never was.
    let p = (o.0 + d.0 * far, o.1 + d.1 * far);
    let corner = corners(&Rect::new(-hw, -hh, 2.0 * hw, 2.0 * hh), radii)
        .into_iter()
        .find(|&(c, (cx, cy), (sx, sy))| c > 0.0 && (p.0 - cx) * sx > 0.0 && (p.1 - cy) * sy > 0.0);
    match corner {
        Some((c, (cx, cy), _)) => circle_exit((o.0 - cx, o.1 - cy), d, c),
        None => Some(far),
    }
}

/// How far `n`'s outline as drawn reaches along the unit direction `u` from its centre, unturned,
/// with `r` its placed box: a polygon's farthest corner, an ellipse's edge (an arc keeps the
/// whole outline), or a box's farthest corner circle (its rounded corners, a radius of 0 being
/// the corner itself). The outline's span along `u` is `-reach(-u)` to `reach(u)`.
fn reach_along(n: &Node, r: &Rect, u: (f64, f64)) -> f64 {
    let (hw, hh) = (r.w / 2.0, r.h / 2.0);
    let own = Rect::new(-hw, -hh, r.w, r.h);
    let dot = |p: (f64, f64)| p.0 * u.0 + p.1 * u.1;
    match n.kind {
        NodeKind::Ellipse => (hw * u.0).hypot(hh * u.1),
        NodeKind::Polygon => node_polygon(n, &own).into_iter().map(dot).fold(f64::NEG_INFINITY, f64::max),
        _ => corners(&own, corner_radii(n, &own)).into_iter().map(|(c, centre, _)| dot(centre) + c).fold(f64::NEG_INFINITY, f64::max),
    }
}

/// How far along `d` the ray from `o` (relative to a circle's centre) last crosses the circle of
/// radius `c`.
fn circle_exit(o: (f64, f64), d: (f64, f64), c: f64) -> Option<f64> {
    let a = d.0 * d.0 + d.1 * d.1;
    let b = 2.0 * (o.0 * d.0 + o.1 * d.1);
    let disc = b * b - 4.0 * a * (o.0 * o.0 + o.1 * o.1 - c * c);
    let t = (-b + disc.max(-1.0).sqrt()) / (2.0 * a);
    (disc >= 0.0 && t >= 0.0).then_some(t)
}

/// How far along `d` the ray from `o` (both from the centre) leaves an ellipse of half sizes
/// `hw` by `hh`.
fn ellipse_exit(hw: f64, hh: f64, o: (f64, f64), d: (f64, f64)) -> Option<f64> {
    let (hw, hh) = (hw.max(1e-9), hh.max(1e-9));
    if o == (0.0, 0.0) {
        return Some(1.0 / ((d.0 / hw).powi(2) + (d.1 / hh).powi(2)).sqrt());
    }
    // Scaled to a unit circle.
    circle_exit((o.0 / hw, o.1 / hh), (d.0 / hw, d.1 / hh), 1.0)
}

/// How far along `d` the ray from `o` last leaves the closed polygon `pts`; a star is star-shaped
/// about its centre, so a ray from there leaves it once.
fn polygon_exit(pts: &[(f64, f64)], o: (f64, f64), d: (f64, f64)) -> Option<f64> {
    let cross = |a: (f64, f64), b: (f64, f64)| a.0 * b.1 - a.1 * b.0;
    (0..pts.len())
        .filter_map(|i| {
            let (p, q) = (pts[i], pts[(i + 1) % pts.len()]);
            let e = (q.0 - p.0, q.1 - p.1);
            let den = cross(d, e);
            if den.abs() < 1e-12 {
                return None;
            }
            let w = (p.0 - o.0, p.1 - o.1);
            let (t, s) = (cross(w, e) / den, cross(w, d) / den);
            (t >= 0.0 && (-1e-9..=1.0 + 1e-9).contains(&s)).then_some(t)
        })
        .reduce(f64::max)
}

/// The node an end of `n` (`from` or `to`) is attached to and its placed box: one that is not
/// `n` itself, still in the scene, shown and placed.
fn attached<'a>(scene: &'a Scene, placed: &Placed, n: &Node, end: &Option<String>) -> Option<(&'a Node, Rect)> {
    end.as_deref().filter(|id| *id != n.id).and_then(|id| Some((scene.node(id).filter(|m| !m.is_hidden())?, placed.rect(id)?)))
}

/// A node an end is attached to, its placed box and its `page_frame`.
type Joined<'a> = (&'a Node, Rect, ((f64, f64), f64));

/// Whether each end of a line, `from` then `to`, is attached to a shown node, so that it is
/// drawn from that node's edge rather than from the line's own box and points. A line attached
/// at both ends draws nothing of its own `x`, `y`, `w`, `h` or `points`.
pub fn attached_ends(scene: &Scene, placed: &Placed, n: &Node) -> (bool, bool) {
    (attached(scene, placed, n, &n.from).is_some(), attached(scene, placed, n, &n.to).is_some())
}

/// A line's points in the coordinates its own points are drawn in (its parent's, page
/// coordinates for a line on the page): its own, or, where an end is attached (`from`, `to`) to a
/// node still on the page, from that node's outline as it is drawn, turned or not, a polygon's
/// sides and a box's rounded corners included. Each attached end aims at the other end's
/// centre. The ends are found on the page and given back through the line's own turns, so they
/// meet the nodes wherever turned frames draw them, and the route runs in the line's own
/// coordinates, square to the frame it is drawn in. An elbow route adds its corners, except
/// between two attached nodes beside each other whose outlines as drawn overlap across the run,
/// which it joins straight through the middle of the overlap where that run meets both
/// outlines (nor does it jog by under a pixel); a curve is `[start, control, control, end]`
/// (`curved` says so). An end whose side is named (`from_side`, `to_side`) meets the middle of that
/// side, square to it, and an elbow with either named goes round both nodes (`lines::around`).
pub fn line_points(scene: &Scene, placed: &Placed, n: &Node) -> (Vec<(f64, f64)>, bool) {
    let r = placed.rect(&n.id).unwrap_or_default();
    let own: Vec<(f64, f64)> = n.points.as_deref().unwrap_or(&[]).iter().map(|p| (r.x + p[0], r.y + p[1])).collect();
    let end = |id: &Option<String>| {
        attached(scene, placed, n, id).map(|(m, mr)| (m, mr, page_frame(scene, placed, &m.id).unwrap_or(((mr.cx(), mr.cy()), rotation(m)))))
    };
    let (from, to) = (end(&n.from), end(&n.to));
    let route = n.route.unwrap_or(Route::Straight);
    if from.is_none() && to.is_none() && route == Route::Straight {
        return (own, false);
    }
    let mut a = own.first().copied().unwrap_or((r.x, r.y));
    let mut b = own.last().copied().unwrap_or((r.right(), r.bottom()));
    // The nodes it joins are met on the page; a line with no end attached needs no turn.
    let turns = if from.is_some() || to.is_some() { frame_turns(scene, placed, &n.id) } else { Vec::new() };
    let turned: f64 = turns.iter().map(|t| t.2).sum();
    let to_page = |p: (f64, f64)| turns.iter().rev().fold(p, |p, &(cx, cy, d)| rotate(p.0, p.1, cx, cy, d));
    let to_own = |p: (f64, f64)| turns.iter().fold(p, |p, &(cx, cy, d)| rotate(p.0, p.1, cx, cy, -d));
    // A side its author names is met at its middle, square to it.
    let at_side = |end: &Option<Joined>, side: Option<Side>| {
        end.as_ref().zip(side).map(|((m, mr, frame), side)| {
            let out = side.out();
            let dir = rotate(out.0, out.1, 0.0, 0.0, frame.1);
            let at = exit_point(m, mr, *frame, frame.0, dir).unwrap_or(frame.0);
            lines::End { at: to_own(at), out: rotate(dir.0, dir.1, 0.0, 0.0, -turned) }
        })
    };
    let (side_a, side_b) = (at_side(&from, n.from_side), at_side(&to, n.to_side));
    if side_a.is_some() || side_b.is_some() {
        if route == Route::Elbow {
            // Whatever an end may leave by, and the box its node covers as the line sees it.
            let ends = |end: &Option<Joined>, own: Option<lines::End>, free: (f64, f64)| match end {
                Some((_, mr, frame)) => {
                    let c = to_own(frame.0);
                    let covers = rotated_bounds(&Rect::new(c.0 - mr.w / 2.0, c.1 - mr.h / 2.0, mr.w, mr.h), frame.1 - turned);
                    let ways = own.map_or_else(|| Side::ALL.iter().filter_map(|side| at_side(end, Some(*side))).collect(), |own| vec![own]);
                    (ways, Some(covers))
                }
                None => (vec![lines::End { at: free, out: (0.0, 0.0) }], None),
            };
            return (lines::around(&ends(&from, side_a, a), &ends(&to, side_b, b), (arrow_size(n) + 8.0).max(20.0)), false);
        }
        if let Some((m, mr, frame)) = from {
            a = side_a.map_or_else(|| to_own(edge_point(m, &mr, frame, side_b.map_or(frame.0, |end| to_page(end.at)))), |end| end.at);
        }
        if let Some((m, mr, frame)) = to {
            b = side_b.map_or_else(|| to_own(edge_point(m, &mr, frame, side_a.map_or(frame.0, |end| to_page(end.at)))), |end| end.at);
        }
        if route == Route::Straight {
            return (vec![a, b], false);
        }
        // A curve leaves and arrives square to its sides, and runs along the longer way elsewhere.
        let (dx, dy) = (b.0 - a.0, b.1 - a.1);
        let k = dx.hypot(dy) / 2.0;
        let toward = |way: f64| if dx.abs() >= dy.abs() { (way * dx.signum(), 0.0) } else { (0.0, way * dy.signum()) };
        let (oa, ob) = (side_a.map_or(toward(1.0), |end| end.out), side_b.map_or(toward(-1.0), |end| end.out));
        return (vec![a, (a.0 + oa.0 * k, a.1 + oa.1 * k), (b.0 + ob.0 * k, b.1 + ob.1 * k), b], true);
    }
    // Each attached end aims at the other end's centre (or its free point).
    let aim_a = to.map_or_else(|| to_page(b), |(_, _, (c, _))| c);
    let aim_b = from.map_or_else(|| to_page(a), |(_, _, (c, _))| c);
    if let Some((m, mr, frame)) = from {
        a = to_own(edge_point(m, &mr, frame, aim_a));
    }
    if let Some((m, mr, frame)) = to {
        b = to_own(edge_point(m, &mr, frame, aim_b));
    }
    match route {
        Route::Straight => (vec![a, b], false),
        Route::Elbow => {
            let horizontal = (b.0 - a.0).abs() >= (b.1 - a.1).abs();
            let level = from.zip(to).and_then(|((fm, fr, ff), (tm, tr, tf))| {
                // The span each node's outline as drawn covers across the run, in the line's
                // coordinates: the node is turned by its turn less the line's there.
                let across = if horizontal { (0.0, 1.0) } else { (1.0, 0.0) };
                let span = |m: &Node, r: &Rect, (c, turn): ((f64, f64), f64)| {
                    let c = to_own(c);
                    let mid = c.0 * across.0 + c.1 * across.1;
                    let u = rotate(across.0, across.1, 0.0, 0.0, turned - turn);
                    (mid - reach_along(m, r, (-u.0, -u.1)), mid + reach_along(m, r, u))
                };
                let ((f0, f1), (t0, t1)) = (span(fm, &fr, ff), span(tm, &tr, tf));
                let (lo, hi) = (f0.max(t0), f1.min(t1));
                if lo > hi {
                    return None;
                }
                let m = (lo + hi) / 2.0;
                let along = if horizontal { ((b.0 - a.0).signum(), 0.0) } else { (0.0, (b.1 - a.1).signum()) };
                // Each end where the run at `m` last leaves its node, coming from behind it, so on
                // the side facing the other; a run that misses an outline is not level.
                let meet = |node: &Node, r: &Rect, frame: ((f64, f64), f64), way: f64| {
                    let c = to_own(frame.0);
                    let back = way * r.w.hypot(r.h);
                    let start = if horizontal { (c.0 - along.0 * back, m) } else { (m, c.1 - along.1 * back) };
                    let dir = rotate(way * along.0, way * along.1, 0.0, 0.0, turned);
                    exit_point(node, r, frame, to_page(start), dir).map(to_own)
                };
                Some(vec![meet(fm, &fr, ff, 1.0)?, meet(tm, &tr, tf, -1.0)?])
            });
            let pts = level.unwrap_or_else(|| {
                if (if horizontal { b.1 - a.1 } else { b.0 - a.0 }).abs() < 1.0 {
                    vec![a, b]
                } else if horizontal {
                    let mid = (a.0 + b.0) / 2.0;
                    vec![a, (mid, a.1), (mid, b.1), b]
                } else {
                    let mid = (a.1 + b.1) / 2.0;
                    vec![a, (a.0, mid), (b.0, mid), b]
                }
            });
            (pts, false)
        }
        Route::Curve => {
            let horizontal = (b.0 - a.0).abs() >= (b.1 - a.1).abs();
            let (c1, c2) = if horizontal {
                let k = (b.0 - a.0) / 2.0;
                ((a.0 + k, a.1), (b.0 - k, b.1))
            } else {
                let k = (b.1 - a.1) / 2.0;
                ((a.0, a.1 + k), (b.0, b.1 - k))
            };
            (vec![a, c1, c2, b], true)
        }
    }
}

/// Where a connector's end meets node `n` (placed at `r`, drawn at `frame`, its `page_frame`):
/// the ray from its drawn centre towards `aim` leaves its outline there, or its centre when the
/// ray has no direction.
fn edge_point(n: &Node, r: &Rect, frame: ((f64, f64), f64), aim: (f64, f64)) -> (f64, f64) {
    let centre = frame.0;
    exit_point(n, r, frame, centre, (aim.0 - centre.0, aim.1 - centre.1)).unwrap_or(centre)
}

/// Points along a cubic curve, for hit testing it as a polyline and for drawing a part of it: more
/// on a longer one, so its corners do not show.
pub fn flatten_curve(p: &[(f64, f64)]) -> Vec<(f64, f64)> {
    let q = [p[0], p[1], p[2], p[3]];
    let long: f64 = q.windows(2).map(|p| (p[1].0 - p[0].0).hypot(p[1].1 - p[0].1)).sum();
    let steps = (long / 8.0).clamp(16.0, 128.0) as usize;
    (0..=steps).map(|i| cubic_at(q, i as f64 / steps as f64)).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::design::layout::{place, tests::Mono};
    use crate::design::scene::tests::node;
    use relay_bus::design::NodeKind as K;

    #[test]
    fn polygons_start_at_the_top() {
        let r = Rect::new(0.0, 0.0, 100.0, 100.0);
        let tri = polygon(&r, 3, None);
        assert_eq!(tri.len(), 3);
        assert!((tri[0].0 - 50.0).abs() < 1e-9 && tri[0].1.abs() < 1e-9);
        let star = polygon(&r, 5, Some(0.4));
        assert_eq!(star.len(), 10);
        assert!(inside(&star, 50.0, 50.0));
        assert!(!inside(&star, 2.0, 2.0));
        assert!(inside(&tri, 50.0, 60.0) && !inside(&tri, 5.0, 5.0));
    }

    #[test]
    fn star_without_sides_has_five_points() {
        // B57: the rule the phone's port follows.
        let mut star = node("s", Some("p1"), K::Polygon, [0.0, 0.0, 100.0, 100.0]);
        star.star = Some(0.4);
        assert_eq!(node_polygon(&star, &Rect::new(0.0, 0.0, 100.0, 100.0)).len(), 10);
        assert_eq!(node_polygon(&node("t", Some("p1"), K::Polygon, [0.0; 4]), &Rect::new(0.0, 0.0, 100.0, 100.0)).len(), 3);
    }

    #[test]
    fn flips_mirror_corners_and_arcs_cut_the_ellipse() {
        let r = Rect::new(0.0, 0.0, 100.0, 100.0);
        let mut tri = node("t", Some("p1"), K::Polygon, [0.0, 0.0, 100.0, 100.0]);
        tri.flip_y = Some(true);
        let pts = node_polygon(&tri, &r);
        assert!((pts[0].1 - 100.0).abs() < 1e-9, "the apex is at the bottom: {pts:?}");
        let mut pie = node("e", Some("p1"), K::Ellipse, [0.0, 0.0, 100.0, 100.0]);
        assert!(arc(&pie).is_none());
        pie.arc = Some(relay_bus::design::Arc { start: 0.0, sweep: 90.0, inner: 0.5, cap: None });
        // The top-right quarter, less its hole.
        assert!(on_ellipse(&pie, &r, 80.0, 30.0, 0.0));
        assert!(!on_ellipse(&pie, &r, 20.0, 30.0, 0.0), "outside the sweep");
        assert!(!on_ellipse(&pie, &r, 55.0, 45.0, 0.0), "in the hole");
        pie.arc = Some(relay_bus::design::Arc { start: 0.0, sweep: -90.0, inner: 0.0, cap: None });
        assert!(on_ellipse(&pie, &r, 20.0, 30.0, 0.0), "a negative sweep runs anticlockwise");
    }

    #[test]
    fn smooth_lines_pass_through_their_points() {
        let pts = [(0.0, 0.0), (50.0, 40.0), (100.0, 0.0)];
        let segs = smooth_segments(&pts, false);
        assert_eq!(segs.len(), 2);
        assert_eq!(segs[0][2], (50.0, 40.0));
        assert_eq!(segs[1][2], (100.0, 0.0));
        assert_eq!(smooth_segments(&pts, true).len(), 3);
        let mut line = node("l", Some("p1"), K::Line, [0.0; 4]);
        line.points = Some(vec![[0.0, 0.0], [50.0, 40.0], [100.0, 0.0]]);
        line.closed = Some(true);
        let outline = stroke_outline(&line, &Rect::new(10.0, 10.0, 100.0, 40.0));
        assert_eq!((outline.first(), outline.last()), (Some(&(10.0, 10.0)), Some(&(10.0, 10.0))));
        line.smooth = Some(true);
        let curve = stroke_outline(&line, &Rect::new(0.0, 0.0, 100.0, 40.0));
        assert!(curve.len() > 12 && curve.contains(&(50.0, 40.0)), "a curve through its points: {curve:?}");
    }

    #[test]
    fn rotation_turns_clockwise_and_bounds_grow() {
        let (x, y) = rotate(10.0, 0.0, 0.0, 0.0, 90.0);
        assert!(x.abs() < 1e-9 && (y - 10.0).abs() < 1e-9);
        let b = rotated_bounds(&Rect::new(0.0, 0.0, 100.0, 20.0), 90.0);
        assert!((b.w - 20.0).abs() < 1e-9 && (b.h - 100.0).abs() < 1e-9);
        assert!((b.cx() - 50.0).abs() < 1e-9);
    }

    #[test]
    fn a_connector_runs_edge_to_edge_and_follows() {
        let mut line = node("c", Some("p1"), K::Line, [0.0; 4]);
        line.from = Some("a".into());
        line.to = Some("b".into());
        line.points = Some(vec![[0.0, 0.0], [1.0, 1.0]]);
        let mut s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            node("a", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 100.0]),
            node("b", Some("p1"), K::Ellipse, [300.0, 0.0, 100.0, 100.0]),
            line,
        ]);
        let p = place(&s, "p1", &Mono);
        let (pts, curved) = line_points(&s, &p, s.node("c").unwrap());
        assert!(!curved);
        assert_eq!(pts, vec![(100.0, 50.0), (300.0, 50.0)]);
        // The shape moves; the connector follows.
        s.node_mut("b").unwrap().y = 200.0;
        let p = place(&s, "p1", &Mono);
        let (pts, _) = line_points(&s, &p, s.node("c").unwrap());
        assert!(pts[1].1 > 200.0 && pts[1].0 < 350.0, "{pts:?}");
        s.node_mut("c").unwrap().route = Some(Route::Elbow);
        let (pts, _) = line_points(&s, &p, s.node("c").unwrap());
        assert_eq!(pts.len(), 4);
        assert!(pts.windows(2).all(|w| w[0].0 == w[1].0 || w[0].1 == w[1].1), "elbows are square: {pts:?}");
    }

    /// One page holding `nodes`, placed.
    fn page(nodes: Vec<Node>) -> (Scene, Placed) {
        let s = Scene::new(std::iter::once(node("p1", None, K::Page, [0.0; 4])).chain(nodes).collect());
        let p = place(&s, "p1", &Mono);
        (s, p)
    }

    fn ring(cap: Option<StrokeCap>) -> Node {
        let mut e = node("e", Some("p1"), K::Ellipse, [0.0, 0.0, 100.0, 100.0]);
        e.arc = Some(relay_bus::design::Arc { start: 0.0, sweep: 90.0, inner: 0.6, cap });
        e
    }

    #[test]
    fn round_caps_sit_on_the_middle_of_the_ring() {
        let r = Rect::new(0.0, 0.0, 100.0, 100.0);
        assert!(arc_ends(&ring(None), &r).is_none() && arc_ends(&ring(Some(StrokeCap::Butt)), &r).is_none(), "butt ends are the plain outline");
        let (cap, [start, end]) = arc_ends(&ring(Some(StrokeCap::Round)), &r).unwrap();
        assert_eq!(cap, StrokeCap::Round);
        // The ring runs from 30 to 50 px out from the centre: its middle is 40 out, its caps 10 round.
        for e in [start, end] {
            let m = e.mid();
            assert!(((m.0 - 50.0).hypot(m.1 - 50.0) - 40.0).abs() < 1e-9);
            assert!((e.cap_radius() - 10.0).abs() < 1e-9);
        }
        assert!(start.out.0 < -0.99 && start.out.1.abs() < 1e-9, "the start at the top looks back left: {:?}", start.out);
        assert!(end.out.1 > 0.99, "the end at 3 o'clock runs on downward: {:?}", end.out);
        assert!((cap_reach(&ring(Some(StrokeCap::Square)), &r) - 10.0).abs() < 1e-9);
        assert_eq!(cap_reach(&ring(None), &r), 0.0);
        // Just before the start at the top, on the middle of the ring.
        let (x, y) = (45.0, 10.5);
        assert!(on_ellipse(&ring(Some(StrokeCap::Round)), &r, x, y, 0.0), "inside the round cap");
        assert!(!on_ellipse(&ring(None), &r, x, y, 0.0), "past a butt end");
        let mut whole = ring(Some(StrokeCap::Round));
        whole.arc.as_mut().unwrap().inner = 0.0;
        assert!(arc_ends(&whole, &r).is_none(), "a pie has no ends to shape");
    }

    #[test]
    fn effective_shadow_sticky_default_and_explicit_none() {
        // B37: a sticky drew a built-in shadow nothing could take away.
        let sticky = node("s", Some("p1"), K::Sticky, [0.0; 4]);
        assert_eq!(effective_shadows(&sticky), vec![sticky_shadow()]);
        let clear = Shadow { x: 0.0, y: 0.0, blur: 0.0, spread: 0.0, color: "#00000000".into(), inset: false };
        let mut none = sticky.clone();
        none.shadow = Some(clear.clone());
        assert!(effective_shadows(&none).is_empty(), "a clear shadow says none");
        assert!(effective_shadows(&node("r", Some("p1"), K::Rect, [0.0; 4])).is_empty());
        let drop = Shadow { x: 2.0, y: 4.0, blur: 8.0, spread: 1.0, color: "#00000040".into(), inset: false };
        let mut rect = node("r", Some("p1"), K::Rect, [0.0; 4]);
        rect.shadow = Some(drop.clone());
        assert_eq!(effective_shadows(&rect), vec![drop.clone()]);
        // Several: the clear ones drop out, and text casts outer ones only, without spread.
        let inner = Shadow { inset: true, ..drop.clone() };
        let mut text = node("t", Some("p1"), K::Text, [0.0; 4]);
        text.shadows = Some(vec![drop.clone(), clear, inner.clone()]);
        assert_eq!(effective_shadows(&text), vec![Shadow { spread: 0.0, ..drop.clone() }]);
        rect.shadow = None;
        rect.shadows = text.shadows.clone();
        assert_eq!(effective_shadows(&rect), vec![drop.clone(), inner]);
        let mut group = node("g", Some("p1"), K::Group, [0.0; 4]);
        group.shadow = Some(drop);
        assert!(effective_shadows(&group).is_empty(), "a group draws no shadow");
    }

    #[test]
    fn shadow_reach_takes_the_largest_and_ignores_inset() {
        let s = |x: f64, y: f64, blur: f64, spread: f64, inset: bool| Shadow { x, y, blur, spread, color: "#000".into(), inset };
        let mut rect = node("r", Some("p1"), K::Rect, [0.0; 4]);
        rect.shadows = Some(vec![s(3.0, 4.0, 2.0, 1.0, false), s(0.0, 0.0, 10.0, 0.0, false), s(0.0, 0.0, 50.0, 30.0, true)]);
        // 5 (the offset's length) + 4 + 1, against a glow of 20.
        assert_eq!(shadow_reach(&rect), 20.0);
        rect.shadows = Some(vec![s(30.0, 40.0, 0.0, -4.0, false)]);
        assert_eq!(shadow_reach(&rect), 50.0, "an offset counts by its length; a negative spread adds nothing");
        assert_eq!(shadow_reach(&node("s", Some("p1"), K::Sticky, [0.0; 4])), 23.0, "a sticky's own: blur 10, 3 down");
        assert_eq!(shadow_reach(&node("t", Some("p1"), K::Text, [0.0; 4])), 0.0);
    }

    #[test]
    fn radius_and_its_default() {
        // B35: a sticky's corners are 6 unless it says.
        let mut sticky = node("s", Some("p1"), K::Sticky, [0.0; 4]);
        assert_eq!((radius(&sticky), radius(&node("r", Some("p1"), K::Rect, [0.0; 4]))), (6.0, 0.0));
        sticky.radii = Some([0.0, 12.0, 4.0, 0.0]);
        assert_eq!(radius(&sticky), 12.0, "per-corner radii show their largest");
        assert_eq!(corner_radii(&sticky, &Rect::new(0.0, 0.0, 100.0, 10.0)), [0.0, 5.0, 4.0, 0.0], "capped at half the shorter side");
        assert_eq!(corner_radii(&node("s", Some("p1"), K::Sticky, [0.0; 4]), &Rect::new(0.0, 0.0, 100.0, 100.0)), [6.0; 4]);
        assert_eq!(corner_radii(&node("e", Some("p1"), K::Ellipse, [0.0; 4]), &Rect::new(0.0, 0.0, 100.0, 100.0)), [0.0; 4]);
    }

    #[test]
    fn radius_ops_squares_a_sticky_in_a_mixed_selection() {
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            node("r", Some("p1"), K::Rect, [0.0; 4]),
            node("s", Some("p1"), K::Sticky, [0.0; 4]),
            node("e", Some("p1"), K::Ellipse, [0.0; 4]),
        ]);
        let ids = ["r", "s", "e"].map(String::from);
        let sets = |v: f64| -> Vec<(String, Value)> {
            radius_ops(&s, &ids, v)
                .into_iter()
                .map(|op| match op {
                    NodeOp::Update { id, set } => (id, Value::Object(set)),
                    other => panic!("{other:?}"),
                })
                .collect()
        };
        assert_eq!(sets(0.0), [("r".into(), json!({"radius": null, "radii": null})), ("s".into(), json!({"radius": 0.0, "radii": null}))], "an ellipse has no corners");
        assert_eq!(sets(6.0), [("r".into(), json!({"radius": 6.0, "radii": null})), ("s".into(), json!({"radius": null, "radii": null}))], "a sticky's 6 is its default");
        assert_eq!(sets(-3.0)[1].1, json!({"radius": 0.0, "radii": null}));
        // A styled node's style lays its radius under one that sets none, so null would hand
        // its corners back to the style: the value is written.
        let mut styled = s.clone();
        for id in ["r", "s"] {
            styled.node_mut(id).unwrap().style = Some("card".into());
        }
        let ops = radius_ops(&styled, &ids, 0.0).into_iter().chain(radius_ops(&styled, &ids, 6.0)).map(|op| match op {
            NodeOp::Update { set, .. } => Value::Object(set),
            other => panic!("{other:?}"),
        });
        assert_eq!(ops.collect::<Vec<_>>(), [json!({"radius": 0.0, "radii": null}), json!({"radius": 0.0, "radii": null}), json!({"radius": 6.0, "radii": null}), json!({"radius": 6.0, "radii": null})]);
    }

    /// The Weight field shows a bar's widest side, and a weight set all round clears the sides
    /// of what has them; a line has none to clear.
    #[test]
    fn a_weight_all_round_clears_the_sides() {
        let mut bar = node("bar", Some("p1"), K::Rect, [0.0; 4]);
        bar.stroke_widths = Some([1.0, 0.0, 3.0, 0.0]);
        let mut line = node("l", Some("p1"), K::Line, [0.0; 4]);
        line.points = Some(vec![[0.0, 0.0], [10.0, 0.0]]);
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), bar, line, node("g", Some("p1"), K::Group, [0.0; 4])]);
        assert_eq!((stroke_weight(s.node("bar").unwrap(), 1.0), stroke_weight(s.node("l").unwrap(), 2.0)), (3.0, 2.0));
        let sets: Vec<Value> = stroke_width_ops(&s, &["bar", "l", "g"].map(String::from), 2.0).into_iter().map(|op| match op {
            NodeOp::Update { set, .. } => Value::Object(set),
            other => panic!("{other:?}"),
        }).collect();
        assert_eq!(sets, [json!({"stroke_width": 2.0, "stroke_widths": null}), json!({"stroke_width": 2.0})], "a group has no stroke");
    }

    #[test]
    fn closed_shape_needs_three_free_points() {
        // B95 and B98: one test of "really closed" and "has an inside" for paint, hit and panels.
        let mut line = node("l", Some("p1"), K::Line, [0.0; 4]);
        line.points = Some(vec![[0.0, 0.0], [10.0, 0.0], [5.0, 8.0]]);
        line.closed = Some(true);
        assert!(closed_shape(&line) && fillable_line(&line));
        let mut two = line.clone();
        two.points = Some(vec![[0.0, 0.0], [10.0, 0.0]]);
        assert!(!closed_shape(&two) && !fillable_line(&two), "two points have no inside");
        let mut joined = line.clone();
        joined.from = Some("a".into());
        assert!(!closed_shape(&joined) && !fillable_line(&joined), "a connector is never closed");
        let mut routed_line = line.clone();
        routed_line.route = Some(Route::Elbow);
        assert!(!closed_shape(&routed_line));
        let mut path = line.clone();
        path.kind = K::Path;
        assert!(closed_shape(&path));
        path.closed = None;
        assert!(!closed_shape(&path) && fillable_line(&path), "an open path of three points still fills");
    }

    #[test]
    fn labels_sit_inside_their_inset() {
        let mut rect = node("r", Some("p1"), K::Rect, [0.0; 4]);
        let r = Rect::new(0.0, 0.0, 120.0, 40.0);
        assert!(label_box(&rect, &r, &Mono).is_none(), "no words, no label");
        rect.text = Some("Go".into());
        assert_eq!(label_box(&rect, &r, &Mono), Some(Rect::new(12.0, 10.0, 96.0, 20.0)), "12 px in, centred");
        rect.padding = Some(vec![4.0, 20.0]);
        assert_eq!(label_box(&rect, &r, &Mono), Some(Rect::new(20.0, 10.0, 80.0, 20.0)));
        // E-text-12: a small badge keeps room for its words.
        rect.padding = None;
        let badge = label_box(&rect, &Rect::new(0.0, 0.0, 40.0, 20.0), &Mono).unwrap();
        assert!(badge.w >= 30.0, "{badge:?}");
        // B32: a long label on a short box is taller than it.
        rect.text = Some("x".repeat(40));
        let tall = label_box(&rect, &r, &Mono).unwrap();
        assert!(tall.y < r.y && tall.bottom() > r.bottom(), "{tall:?}");
    }

    #[test]
    fn a_path_runs_through_its_midpoints() {
        // B118: one description of the stroke for paint and hit.
        let mut v = node("v", Some("p1"), K::Path, [0.0; 4]);
        v.points = Some(vec![[0.0, 0.0], [50.0, 100.0], [100.0, 0.0], [150.0, 100.0]]);
        let (start, segs) = path_segments(&v, (10.0, 0.0)).unwrap();
        assert_eq!(start, (10.0, 0.0));
        assert_eq!(segs, [Seg::Quad((60.0, 100.0), (85.0, 50.0)), Seg::Quad((110.0, 0.0), (135.0, 50.0)), Seg::Line((160.0, 100.0))]);
        v.points = Some(vec![[3.0, 4.0]]);
        assert_eq!(path_segments(&v, (0.0, 0.0)).unwrap().1, [Seg::Line((3.01, 4.0))], "a dot");
        let mut line = node("l", Some("p1"), K::Line, [0.0; 4]);
        line.points = Some(vec![[0.0, 0.0], [10.0, 0.0], [10.0, 10.0]]);
        line.closed = Some(true);
        assert_eq!(path_segments(&line, (0.0, 0.0)).unwrap().1, [Seg::Line((10.0, 0.0)), Seg::Line((10.0, 10.0)), Seg::Line((0.0, 0.0))]);
        line.points = None;
        assert!(path_segments(&line, (0.0, 0.0)).is_none() && stroke_outline(&line, &Rect::default()).is_empty());
        // A long pen stroke of gentle bends flattens in few points.
        let mut pen = node("pen", Some("p1"), K::Path, [0.0; 4]);
        pen.points = Some((0..200).map(|i| [i as f64 * 4.0, if i % 2 == 0 { 0.0 } else { 0.4 }]).collect());
        assert!(stroke_outline(&pen, &Rect::default()).len() < 600);
    }

    #[test]
    fn arrowheads_are_drawn_on_the_end_segments() {
        let mut line = node("l", Some("p1"), K::Line, [200.0, 200.0, 100.0, 0.0]);
        line.points = Some(vec![[0.0, 0.0], [100.0, 0.0]]);
        line.stroke_width = Some(10.0);
        let (s, p) = page(vec![line.clone()]);
        let r = p.rect("l").unwrap();
        assert!(arrowheads(&s, &p, &line, &r).is_empty());
        line.arrow_end = Some(true);
        line.arrow_start = Some(true);
        let heads = arrowheads(&s, &p, &line, &r);
        // 35 px long (10 × 3.5), its wings 0.55 × 35 to each side.
        assert_eq!(heads[0].outline, [(300.0, 200.0), (265.0, 219.25), (265.0, 180.75)]);
        assert_eq!(heads[1].tip, (200.0, 200.0), "the start's tip is the first point");
        line.points = Some(vec![[0.0, 0.0], [100.0, 0.0], [50.0, 50.0]]);
        line.closed = Some(true);
        assert!(arrowheads(&s, &p, &line, &r).is_empty(), "a closed shape has no ends");
        line.points = Some(vec![[0.0, 0.0], [0.0, 0.0]]);
        assert!(arrowheads(&s, &p, &line, &r).is_empty(), "no direction, no head");
        assert_eq!(arrow_size(&node("t", Some("p1"), K::Line, [0.0; 4])), 8.0);
    }

    #[test]
    fn attached_ends_needs_both_visible() {
        // B91: a line attached at both ends draws nothing of its own box.
        let mut c = node("c", Some("p1"), K::Line, [0.0; 4]);
        (c.from, c.to, c.points) = (Some("a".into()), Some("b".into()), Some(vec![[0.0, 0.0], [1.0, 1.0]]));
        let mut nodes = vec![node("a", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 100.0]), node("b", Some("p1"), K::Rect, [300.0, 0.0, 100.0, 100.0]), c.clone()];
        let (s, p) = page(nodes.clone());
        assert_eq!(attached_ends(&s, &p, &c), (true, true));
        let drawn = line_points(&s, &p, &c);
        let mut moved = c.clone();
        (moved.x, moved.y, moved.w, moved.h, moved.points) = (40.0, 70.0, 9.0, 9.0, Some(vec![[5.0, 5.0], [9.0, 0.0]]));
        let (s2, p2) = page(vec![nodes[0].clone(), nodes[1].clone(), moved.clone()]);
        assert_eq!(line_points(&s2, &p2, &moved), drawn, "its own box and points are not read");
        nodes[1].hidden = Some(true);
        let (s, p) = page(nodes.clone());
        assert_eq!(attached_ends(&s, &p, &c), (true, false));
        c.from = Some("c".into());
        assert!(!attached_ends(&s, &p, &c).0, "a line is not attached to itself");
    }

    fn near(a: (f64, f64), b: (f64, f64)) -> bool {
        (a.0 - b.0).abs() < 1e-6 && (a.1 - b.1).abs() < 1e-6
    }

    fn connector(id: &str, parent: &str, from: &str, to: &str) -> Node {
        let mut line = node(id, Some(parent), K::Line, [0.0; 4]);
        (line.from, line.to) = (Some(from.into()), Some(to.into()));
        line
    }

    #[test]
    fn a_connector_meets_a_turned_or_polygon_outline() {
        // B24: an end landed on the unturned box, whatever the node's shape or turn.
        let ends = |nodes: Vec<Node>| {
            let s = Scene::new(std::iter::once(node("p1", None, K::Page, [0.0; 4])).chain(nodes).collect());
            let p = place(&s, "p1", &Mono);
            line_points(&s, &p, s.node("c").unwrap()).0
        };
        let b = node("b", Some("p1"), K::Rect, [300.0, 0.0, 100.0, 100.0]);
        let tri = node("a", Some("p1"), K::Polygon, [0.0, 0.0, 100.0, 100.0]);
        let pts = ends(vec![tri, b.clone(), connector("c", "p1", "a", "b")]);
        assert!(near(pts[0], (50.0 + 43.30127018922193 * 50.0 / 75.0, 50.0)), "on the triangle's edge: {pts:?}");
        let mut diamond = node("a", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 100.0]);
        diamond.rotation = Some(45.0);
        let pts = ends(vec![diamond, b.clone(), connector("c", "p1", "a", "b")]);
        assert!(near(pts[0], (50.0 + 50.0 * 2f64.sqrt(), 50.0)), "at the diamond's corner: {pts:?}");
        // A rect in a frame turned upright: drawn at x 50..150, y -50..50.
        let mut f = node("f", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 100.0]);
        f.rotation = Some(90.0);
        let nodes = vec![node("b", Some("p1"), K::Rect, [50.0, 400.0, 100.0, 100.0]), connector("c", "p1", "k", "b"), f, node("k", Some("f"), K::Rect, [0.0, 0.0, 100.0, 100.0])];
        let s = Scene::new(std::iter::once(node("p1", None, K::Page, [0.0; 4])).chain(nodes).collect());
        let p = place(&s, "p1", &Mono);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(near(pts[0], (100.0, 50.0)) && near(pts[1], (100.0, 400.0)), "{pts:?}");
        assert_eq!(crate::design::hit::chain(&s, &p, "p1", 100.0, 49.8, 0.5).last().map(String::as_str), Some("k"));
    }

    #[test]
    fn a_connector_inside_a_turned_frame_is_drawn_in_its_coordinates() {
        // Both ends and the line in one turned frame: the points come back in the frame's own
        // coordinates, as if nothing were turned.
        let mut f = node("f", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 100.0]);
        f.rotation = Some(90.0);
        let (s, p) = page(vec![f, node("k", Some("f"), K::Rect, [0.0, 0.0, 40.0, 40.0]), node("k2", Some("f"), K::Rect, [150.0, 0.0, 40.0, 40.0]), connector("c", "f", "k", "k2")]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(near(pts[0], (40.0, 20.0)) && near(pts[1], (150.0, 20.0)), "{pts:?}");
        // A pill's rounded end: aimed past its corner, the end lands on the curve, not the corner.
        let mut pill = node("a", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 40.0]);
        pill.radius = Some(20.0);
        let (s, p) = page(vec![pill.clone(), node("b", Some("p1"), K::Rect, [330.0, 100.0, 40.0, 40.0]), connector("c", "p1", "a", "b")]);
        let a = line_points(&s, &p, s.node("c").unwrap()).0[0];
        assert!(((a.0 - 80.0).hypot(a.1 - 20.0) - 20.0).abs() < 1e-6 && a.0 < 100.0, "on the corner's circle: {a:?}");
        // Aimed through its flat bottom, it ends there.
        let (s, p) = page(vec![pill, node("b", Some("p1"), K::Rect, [300.0, 300.0, 40.0, 40.0]), connector("c", "p1", "a", "b")]);
        assert!(near(line_points(&s, &p, s.node("c").unwrap()).0[0], (68.0, 40.0)));
    }

    #[test]
    fn near_aligned_elbows_run_straight() {
        // E-board-22: two shapes side by side, their middles 4 px apart, drew a 4 px jog.
        let mut c = connector("c", "p1", "card", "goal");
        c.route = Some(Route::Elbow);
        let (s, p) = page(vec![node("card", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 60.0]), node("goal", Some("p1"), K::Rect, [300.0, 4.0, 100.0, 60.0]), c.clone()]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert_eq!(pts, [(100.0, 32.0), (300.0, 32.0)], "straight through the middle of the overlap (4 to 60)");
        // One above the other, overlapping across: straight down.
        let (s, p) = page(vec![node("card", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 60.0]), node("goal", Some("p1"), K::Ellipse, [30.0, 200.0, 100.0, 60.0]), c.clone()]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert_eq!(pts.len(), 2);
        // The ellipse's top, 15 px left of its middle.
        assert!(near(pts[0], (65.0, 60.0)) && near(pts[1], (65.0, 230.0 - 30.0 * (1.0f64 - 0.09).sqrt())), "{pts:?}");
        // Apart on both axes: the elbow keeps its corners.
        let (s, p) = page(vec![node("card", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 60.0]), node("goal", Some("p1"), K::Rect, [300.0, 200.0, 100.0, 60.0]), c.clone()]);
        assert_eq!(line_points(&s, &p, s.node("c").unwrap()).0.len(), 4);
        // Free ends under a pixel apart across: no jog either.
        let mut free = node("c", Some("p1"), K::Line, [0.0; 4]);
        (free.route, free.points) = (Some(Route::Elbow), Some(vec![[0.0, 0.0], [200.0, 0.5]]));
        let (s, p) = page(vec![free]);
        assert_eq!(line_points(&s, &p, s.node("c").unwrap()).0, [(0.0, 0.0), (200.0, 0.5)]);
    }

    #[test]
    fn a_straight_elbow_meets_a_polygon_where_it_is_drawn() {
        // The spans are the outlines', not the boxes': the triangle's base is at 75 and the box
        // starts at 80, so the elbow keeps its corners and both its ends are on the triangle.
        let mut c = connector("c", "p1", "a", "b");
        c.route = Some(Route::Elbow);
        let tri = node("a", Some("p1"), K::Polygon, [0.0, 0.0, 100.0, 100.0]);
        let on_a = |s: &Scene, p: &Placed, pt: (f64, f64)| crate::design::hit::on_shape(s, p, s.node("a").unwrap(), &p.rect("a").unwrap(), pt.0, pt.1, 1.0);
        let (s, p) = page(vec![tri.clone(), node("b", Some("p1"), K::Rect, [300.0, 80.0, 100.0, 100.0]), c.clone()]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(pts.len() == 4 && on_a(&s, &p, pts[0]), "{pts:?}");
        // Overlapping as drawn (40 to 75): straight through the middle, from the triangle's side.
        let (s, p) = page(vec![tri.clone(), node("b", Some("p1"), K::Rect, [300.0, 40.0, 100.0, 100.0]), c.clone()]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(pts.len() == 2 && near(pts[0], (50.0 + 43.30127018922193 * 57.5 / 75.0, 57.5)) && near(pts[1], (300.0, 57.5)), "{pts:?}");
        // Turned upside down it is drawn from 25 to 100: a box above 20 does not overlap it.
        let mut down = tri;
        down.rotation = Some(180.0);
        let (s, p) = page(vec![down.clone(), node("b", Some("p1"), K::Rect, [300.0, -20.0, 100.0, 40.0]), c.clone()]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(pts.len() == 4 && on_a(&s, &p, rotate(pts[0].0, pts[0].1, 50.0, 50.0, -180.0)), "{pts:?}");
        let (s, p) = page(vec![down, node("b", Some("p1"), K::Rect, [300.0, 80.0, 100.0, 100.0]), c.clone()]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(pts.len() == 2 && near(pts[0], (50.0 + 43.30127018922193 * 10.0 / 75.0, 90.0)), "near its tip: {pts:?}");
        // A star reaches 90.45 down, its points either side of its bottom notch.
        let mut star = node("a", Some("p1"), K::Polygon, [0.0, 0.0, 100.0, 100.0]);
        star.star = Some(0.4);
        let (s, p) = page(vec![star.clone(), node("b", Some("p1"), K::Rect, [300.0, 92.0, 100.0, 100.0]), c.clone()]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(pts.len() == 4 && on_a(&s, &p, pts[0]), "{pts:?}");
        let (s, p) = page(vec![star, node("b", Some("p1"), K::Rect, [300.0, 80.0, 100.0, 100.0]), c]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(pts.len() == 2 && on_a(&s, &p, pts[0]) && pts[0].0 > 50.0, "on the right point's far side: {pts:?}");
    }

    #[test]
    fn a_ray_past_a_rounded_corner_misses_the_box() {
        // Through the bottom-right corner's square, outside its circle: nothing drawn is there.
        assert_eq!(box_exit(50.0, 50.0, [20.0; 4], (35.0, 60.0), (1.0, -1.0)), None);
        assert_eq!(box_exit(50.0, 50.0, [0.0; 4], (35.0, 60.0), (1.0, -1.0)), Some(15.0), "a square corner is there");
    }

    #[test]
    fn elbows_and_curves_run_square_to_the_frame_they_are_drawn_in() {
        // A free elbow in a turned frame turns with it, as does one with a turn of its own.
        let mut f = node("f", Some("p1"), K::Frame, [0.0, 0.0, 400.0, 300.0]);
        f.rotation = Some(30.0);
        let mut free = node("c", Some("f"), K::Line, [10.0, 10.0, 0.0, 0.0]);
        (free.route, free.points) = (Some(Route::Elbow), Some(vec![[0.0, 0.0], [200.0, 100.0]]));
        let square = [(10.0, 10.0), (110.0, 10.0), (110.0, 110.0), (210.0, 110.0)];
        let same = |pts: &[(f64, f64)], want: &[(f64, f64)]| pts.len() == want.len() && pts.iter().zip(want).all(|(a, b)| near(*a, *b));
        let (s, p) = page(vec![f.clone(), free.clone()]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(same(&pts, &square), "{pts:?}");
        let mut turned = free.clone();
        (turned.parent, turned.rotation) = (Some("p1".into()), Some(30.0));
        let (s, p) = page(vec![turned.clone()]);
        assert!(same(&line_points(&s, &p, &turned).0, &square));
        free.route = Some(Route::Curve);
        let (s, p) = page(vec![f.clone(), free]);
        let (pts, curved) = line_points(&s, &p, s.node("c").unwrap());
        assert!(curved && same(&pts, &square), "{pts:?}");
        // A connector between two children of the turned frame: square in the frame.
        let mut c = connector("c", "f", "k", "k2");
        c.route = Some(Route::Elbow);
        let (s, p) = page(vec![f.clone(), node("k", Some("f"), K::Rect, [0.0, 0.0, 40.0, 40.0]), node("k2", Some("f"), K::Rect, [200.0, 150.0, 40.0, 40.0]), c.clone()]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(same(&pts, &[(40.0, 35.0), (120.0, 35.0), (120.0, 155.0), (200.0, 155.0)]), "{pts:?}");
        // Side by side in it, overlapping from 4 to 40: straight through 22.
        let (s, p) = page(vec![f, node("k", Some("f"), K::Rect, [0.0, 0.0, 40.0, 40.0]), node("k2", Some("f"), K::Ellipse, [150.0, 4.0, 40.0, 40.0]), c]);
        let pts = line_points(&s, &p, s.node("c").unwrap()).0;
        assert!(pts.len() == 2 && near(pts[0], (40.0, 22.0)) && (pts[1].1 - 22.0).abs() < 1e-6, "{pts:?}");
    }

    #[test]
    fn a_child_of_a_turned_frame_maps_through_its_turn() {
        // B12: a child of a turned frame is drawn turned with it.
        let mut f = node("f", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 100.0]);
        f.rotation = Some(90.0);
        let (s, p) = page(vec![f, node("c", Some("f"), K::Rect, [150.0, 40.0, 20.0, 20.0])]);
        let (shown, turn) = visual(&s, &p, "c").unwrap();
        assert_eq!(turn, 90.0);
        assert!(near((shown.cx(), shown.cy()), rotate(160.0, 50.0, 100.0, 50.0, 90.0)) && (shown.w, shown.h) == (20.0, 20.0), "{shown:?}");
        assert_eq!(turned_ancestors(&s, &p, "c"), [(100.0, 50.0, 90.0)]);
        for pt in [(3.0, 4.0), (100.0, 110.0), (-40.0, 7.5)] {
            let (x, y) = to_page_pt(&s, &p, "f", pt.0, pt.1);
            assert!(near(to_local(&s, &p, "f", x, y), pt));
        }
        assert!(near(to_local(&s, &p, "f", 100.0, 110.0), (160.0, 50.0)), "the page point where c is drawn is c's centre in f");
        assert_eq!(crate::design::hit::chain(&s, &p, "p1", shown.cx(), shown.cy(), 0.0), ["f", "c"]);
        assert_eq!(page_frame(&s, &p, "f"), Some(((100.0, 50.0), 90.0)));
        assert_eq!(visual(&s, &p, "f").unwrap().0, p.rect("f").unwrap(), "unturned ancestors leave the box as placed");
    }

    #[test]
    fn shown_rect_turns_with_the_node() {
        // B13: snapping read unturned boxes.
        let mut bar = node("bar", Some("p1"), K::Rect, [0.0, 0.0, 100.0, 20.0]);
        bar.rotation = Some(90.0);
        let mut line = node("ln", Some("p1"), K::Line, [100.0, 100.0, 0.0, 0.0]);
        line.points = Some(vec![[0.0, 0.0], [300.0, -50.0]]);
        let (s, p) = page(vec![bar, node("box", Some("p1"), K::Rect, [200.0, 0.0, 30.0, 30.0]), line]);
        let shown = shown_rect(&s, &p, "bar").unwrap();
        assert!(near((shown.x, shown.y), (40.0, -40.0)) && near((shown.w, shown.h), (20.0, 100.0)), "{shown:?}");
        assert_eq!(shown_rect(&s, &p, "box"), p.rect("box"));
        let (dx, _, _) = crate::design::snap::snap(&Rect::new(62.0, 0.0, 10.0, 10.0), &[shown], crate::design::snap::Edges::ALL, 4.0);
        assert!((dx + 2.0).abs() < 1e-9, "to the turned right edge at 60, not toward 100: {dx}");
        // B3: a line written without w/h shows where its points are.
        assert_eq!(shown_rect(&s, &p, "ln"), Some(Rect::new(100.0, 50.0, 300.0, 50.0)));
        assert_eq!(rotated_bounds_about(&Rect::new(0.0, 0.0, 10.0, 10.0), 180.0, 20.0, 0.0).x.round(), 30.0, "turned about another point");
    }
}
