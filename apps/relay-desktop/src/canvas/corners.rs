//! What a frame holds, cut to its rounded corners. The toolkit cuts to plain boxes alone: a box
//! that fills a corner is painted rounded as the frame is (`outline::fit`), and most frames hold
//! nothing else there. Where something does pass the arc (words, an icon, a stroke, a shadow, a
//! photo a little way in), what is in that corner is one small picture, as large as the corner is
//! round, and the rest of the frame is painted round it; until that is made, a few frames, the
//! plain paint is cut there in steps.

use super::outline::{self, Cut, Points, fit};
use super::pictured::{Seen, Way};
use super::{Ground, Paint, Picture};
use gpui::{App, Bounds, ContentMask, Pixels, Window, point};
use relay_bus::design::{Node, NodeKind, TextAlign};
use relay_client::design::layout::sticky_inner;
use relay_client::design::{Rect, icons, shapes};

/// How far a shadow can be seen, as a share of its blur.
const SEEN: f64 = 0.75;
/// How many steps an arc is cut in until its picture is there.
const STEPS: u8 = 12;

/// What `a` and `b` share.
fn shared(a: &Rect, b: &Rect) -> Rect {
    let (x, y) = (a.x.max(b.x), a.y.max(b.y));
    Rect::new(x, y, (a.right().min(b.right()) - x).max(0.), (a.bottom().min(b.bottom()) - y).max(0.))
}

/// The corners of one frame, as they are found crossed.
struct Crossed<'a> {
    cut: &'a Cut,
    bits: u8,
}

impl Crossed<'_> {
    /// Whether any is left to be found.
    fn more(&self) -> bool {
        (0..4).any(|k| self.cut.radii[k] > 0. && self.bits & 1 << k == 0)
    }

    /// A box, of which `seen` shows, at the corners `where_` says.
    fn rect(&mut self, r: &Rect, mut radii: [f64; 4], seen: &Rect, at: impl Fn(usize) -> bool) {
        let left = shared(r, seen);
        if left.w <= 0. || left.h <= 0. {
            return;
        }
        for (radius, (was, now)) in radii.iter_mut().zip(r.corners().into_iter().zip(left.corners())) {
            if was != now {
                *radius = 0.;
            }
        }
        (0..4).filter(|k| at(*k)).for_each(|k| if outline::past(&left, radii, self.cut, k) { self.bits |= 1 << k });
    }

    /// A stroke `reach` px to each side of the way along `points`.
    fn stroke(&mut self, points: &[(f64, f64)], reach: f64, seen: &Rect) {
        let near = |p: (f64, f64)| p.0 >= seen.x - reach && p.0 <= seen.right() + reach && p.1 >= seen.y - reach && p.1 <= seen.bottom() + reach;
        for pair in points.windows(2) {
            let ((ax, ay), (bx, by)) = (pair[0], pair[1]);
            let steps = ((bx - ax).hypot(by - ay) / 4.).ceil().clamp(1., 64.);
            for step in 0..=steps as usize {
                let along = step as f64 / steps;
                let p = (ax + (bx - ax) * along, ay + (by - ay) * along);
                (0..4).filter(|_| near(p)).for_each(|k| if outline::beyond(p, reach, self.cut, k) { self.bits |= 1 << k });
            }
        }
    }
}

impl Paint<'_> {
    /// Which corners of frame `n` something it holds passes, a bit each, but for what the plain
    /// paint cuts there itself.
    pub(super) fn crosses(&self, n: &Node, r: &Rect) -> u8 {
        let cut = Cut { rect: *r, radii: Self::radii(n, r) };
        let mut found = Crossed { cut: &cut, bits: 0 };
        for child in self.scene.children(&n.id) {
            self.crossing(child, &[cut], r, &mut found);
        }
        found.bits
    }

    fn crossing(&self, id: &str, cuts: &[Cut], seen: &Rect, found: &mut Crossed) {
        let Some(n) = self.scene.node(id).filter(|n| !n.is_hidden() && n.opacity.is_none_or(|own| own > 0.)) else { return };
        let Some(r) = self.placed.rect(id).filter(|_| found.more()) else { return };
        let turn = shapes::rotation(n);
        let clips = n.kind == NodeKind::Frame && n.clip != Some(false);
        if (!n.kind.holds_children() || clips) && !shapes::routed(n) && !outline::reaches(&shapes::rotated_bounds(&r, turn).inflate(self.reach(n, &r)), found.cut) {
            return;
        }
        let radii = Self::radii(n, &r);
        let anywhere = |_: usize| true;
        // What is one picture is cut as a box is, where it fills a corner.
        if matches!(self.way(n, &r, turn, n.opacity.unwrap_or(1.).clamp(0., 1.) as f32, 1.), Some(Way::Layer | Way::Over)) {
            let soft = n.blur.unwrap_or(0.).max(0.);
            if turn != 0. && (clips || !n.kind.holds_children()) {
                let mut round: Points = outline::rounded(&r, radii, 1.).into_iter().map(|(x, y)| shapes::rotate(x, y, r.cx(), r.cy(), turn)).collect();
                round.push(round[0]);
                return found.stroke(&round, soft * SEEN + shapes::border_reach(n), seen);
            }
            if soft > 0. && !n.kind.holds_children() {
                return found.rect(&r.inflate(soft * SEEN), radii.map(|radius| radius + soft * SEEN), seen, anywhere);
            }
            let Some(paints) = relay_client::design::bounds::painted_bounds(self.scene, self.placed, self.fonts, id) else { return };
            let left = fit(&paints, [0.; 4], cuts);
            if left.pokes {
                found.rect(&left.rect, left.radii, seen, anywhere);
            }
            return;
        }
        let boxed = matches!(n.kind, NodeKind::Frame | NodeKind::Rect | NodeKind::Sticky | NodeKind::Image) || (n.kind == NodeKind::Ellipse && shapes::arc(n).is_none());
        for shadow in shapes::effective_shadows(n) {
            let grown = shadow.spread + shadow.blur * SEEN;
            if shadow.inset {
                found.rect(&r, radii, seen, anywhere);
            } else {
                found.rect(&r.translate(shadow.x, shadow.y).inflate(grown), radii.map(|radius| (radius + grown).max(0.)), seen, anywhere);
            }
        }
        if boxed {
            let photo = n.kind == NodeKind::Image && n.src.as_deref().is_some_and(|src| matches!(self.pictures.get(src), Some(Picture::Ready(..))));
            if photo || n.model.is_some() || matches!(self.ground(n, &r, turn, &r, 1.), Ground::Shade(_)) {
                let left = fit(&r, radii, cuts);
                if left.pokes {
                    found.rect(&left.rect, left.radii, seen, anywhere);
                }
            }
            if n.stroke.is_some() || n.stroke_gradient.is_some() {
                // Which sides have one: a corner between two that have none is a box's.
                let sides = n.stroke_widths.unwrap_or([n.stroke_width.unwrap_or(1.); 4]);
                let (edge, round) = shapes::border_box(n, &r);
                found.rect(&edge, round, seen, |k| sides[[0, 0, 2, 2][k]] > 0. || sides[[3, 1, 1, 3][k]] > 0.);
            }
        } else if matches!(n.kind, NodeKind::Ellipse | NodeKind::Polygon) && n.stroke.is_some() {
            let round = if n.kind == NodeKind::Polygon { vec![shapes::node_polygon(n, &r)] } else { outline::ring(n, &r, 1.) };
            for mut outline in round.into_iter().filter(|outline| !outline.is_empty()) {
                outline.push(outline[0]);
                found.stroke(&outline, shapes::border_reach(n), seen);
            }
        }
        // Where its letters are: a line is taller than they are.
        let words = |r: &Rect, wrap: Option<f64>, align: Option<TextAlign>, found: &mut Crossed| {
            let ((wide, tall), size) = (relay_client::design::layout::Measure::measure(self.fonts, n, wrap), n.font_size.unwrap_or(16.));
            let air = ((n.line_height.unwrap_or(1.3) - 1.) / 2. + 0.12).max(0.) * size;
            let room = (wrap.unwrap_or(r.w) - wide).max(0.);
            let x = r.x + match align { Some(TextAlign::Center) => room / 2., Some(TextAlign::Right) => room, _ => 0. };
            found.rect(&Rect::new(x, r.y + air, wide - 1., (tall - 2. * air).max(0.)), [0.; 4], seen, anywhere);
        };
        match n.kind {
            NodeKind::Text => {
                if n.fill.is_some() {
                    found.rect(&r, [0.; 4], seen, anywhere);
                }
                words(&r, self.placed.wrap_width(n, &r), n.align, found);
            }
            NodeKind::Sticky => words(&sticky_inner(&r), self.placed.wrap_width(n, &r), n.align, found),
            NodeKind::Rect | NodeKind::Ellipse | NodeKind::Polygon => {
                if let Some(inner) = shapes::label_box(n, &r, self.fonts) {
                    words(&inner, Some(inner.w), n.align.or(Some(TextAlign::Center)), found);
                }
            }
            NodeKind::Icon => {
                let data = n.icon_path.as_deref().or_else(|| n.icon.as_deref().and_then(icons::path)).unwrap_or_default();
                let scale = (r.w.min(r.h) / 24.).max(0.01);
                let mut points = Points::new();
                if let Ok(path) = kurbo::BezPath::from_svg(data) {
                    kurbo::flatten(path, 0.5, |piece| match piece {
                        kurbo::PathEl::MoveTo(p) | kurbo::PathEl::LineTo(p) => points.push(shapes::flipped(n, &r, (r.cx() + (p.x - 12.) * scale, r.cy() + (p.y - 12.) * scale))),
                        _ => {}
                    });
                }
                let points: Points = points.into_iter().map(|(x, y)| shapes::rotate(x, y, r.cx(), r.cy(), turn)).collect();
                found.stroke(&points, n.stroke_width.unwrap_or(2.) / 2. * scale, seen);
            }
            NodeKind::Line | NodeKind::Path => {
                let points = if shapes::routed(n) {
                    let (points, curved) = shapes::line_points(self.scene, self.placed, n);
                    if curved { shapes::flatten_curve(&points) } else { points }
                } else {
                    shapes::stroke_outline(n, &r)
                };
                let turned = |points: Points| points.into_iter().map(|(x, y)| shapes::rotate(x, y, r.cx(), r.cy(), turn)).collect::<Points>();
                let width = n.stroke_width.unwrap_or(2.);
                let mut points = turned(points);
                if shapes::closed_shape(n) && let Some(first) = points.first().copied() {
                    points.push(first);
                }
                if width > 0. && (!shapes::closed_shape(n) || n.stroke.is_some()) {
                    found.stroke(&points, width / 2., seen);
                }
                shapes::arrowheads(self.scene, self.placed, n, &r).into_iter().for_each(|head| found.stroke(&turned(head.outline), 0., seen));
                if let Some(label) = shapes::line_label(self.scene, self.placed, n, &r, self.fonts) {
                    found.rect(&label.rect, [0.; 4], seen, anywhere);
                }
            }
            _ => {}
        }
        if n.kind.holds_children() {
            let (mut all, mut left) = (cuts.to_vec(), *seen);
            if clips {
                left = shared(seen, &r);
                all.push(Cut { rect: r, radii });
            }
            for child in self.scene.children(id) {
                self.crossing(child, &all, &left, found);
            }
        }
    }

    /// Paints what frame `n` holds, under the box that shows of it; `cuts` has its own corners last.
    pub(super) fn held(&self, n: &Node, r: &Rect, alpha: f32, cuts: &[Cut], window: &mut Window, cx: &mut App) {
        let radii = Self::radii(n, r);
        let round = Cut { rect: *r, radii };
        let bits = if radii == [0.; 4] || self.scene.children(&n.id).is_empty() || !outline::reaches(&self.view, &round) { 0 } else { self.crossed(n, r) };
        // Left out of the plain paint, on the left or the right of the frame: the corners that have
        // their picture, and until one has, steps along its arc.
        let mut out: Vec<(bool, Bounds<Pixels>)> = Vec::new();
        let mut left = cuts.to_vec();
        let whole = window.content_mask().bounds;
        for k in (0..4).filter(|k| bits & 1 << k != 0) {
            let square = outline::square(&round, k);
            let corner = self.mask(&square, window);
            let shown = corner.bounds.intersect(&whole);
            if shown.size.width <= gpui::px(0.) || shown.size.height <= gpui::px(0.) {
                continue;
            }
            let outer = &cuts[..cuts.len().saturating_sub(1)];
            let first = k == 0 || k == 3;
            if window.with_content_mask(Some(corner), |window| self.pictured(Way::Corner(k as u8), n, r, alpha, outer, window)) == Seen::Painted {
                out.push((first, corner.bounds));
            } else {
                let radius = radii[k];
                out.extend((0..STEPS).map(|step| {
                    let down = radius - radius * (f64::from(step) + 0.5) / f64::from(STEPS);
                    let (wide, tall) = (radius - (radius * radius - down * down).max(0.).sqrt(), radius / f64::from(STEPS));
                    let from = f64::from(step) * tall;
                    let y = if k < 2 { square.y + from } else { square.bottom() - from - tall };
                    (first, self.mask(&Rect::new(if first { r.x } else { r.right() - wide }, y, wide, tall), window).bounds)
                }));
            }
            if let Some(own) = left.last_mut() {
                own.radii[k] = 0.;
            }
        }
        if out.is_empty() {
            return self.children(&n.id, alpha, cuts, window, cx);
        }
        // A model in here is asked for as all of it that shows, not as each strip does.
        let was = self.fonts.seen.replace(Some(self.fonts.seen.get().unwrap_or(whole)));
        for strip in strips(self.mask(r, window).bounds, &out) {
            window.with_content_mask(Some(ContentMask { bounds: strip }), |window| self.children(&n.id, alpha, &left, window, cx));
        }
        self.fonts.seen.set(was);
    }
}

/// `whole` less boxes on its left (true) and right edges, in strips from its top to its foot.
fn strips(whole: Bounds<Pixels>, out: &[(bool, Bounds<Pixels>)]) -> Vec<Bounds<Pixels>> {
    let mut edges = vec![whole.top(), whole.bottom()];
    for (_, corner) in out {
        edges.extend([corner.top(), corner.bottom()].map(|edge| edge.clamp(whole.top(), whole.bottom())));
    }
    edges.sort_by(|a, b| a.partial_cmp(b).unwrap_or(std::cmp::Ordering::Equal));
    edges.dedup();
    edges.windows(2).filter_map(|pair| {
        let (mut left, mut right) = (whole.left(), whole.right());
        for (first, corner) in out.iter().filter(|(_, corner)| corner.top() < pair[1] && corner.bottom() > pair[0]) {
            if *first { left = left.max(corner.right()) } else { right = right.min(corner.left()) }
        }
        (left < right).then(|| Bounds::from_corners(point(left, pair[0]), point(right, pair[1])))
    }).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use gpui::{px, size};

    #[test]
    fn a_frame_is_painted_round_the_corners_that_are_pictures() {
        let at = |x: f32, y: f32, w: f32, h: f32| Bounds::new(point(px(x), px(y)), size(px(w), px(h)));
        let whole = at(10., 10., 100., 60.);
        let (first, third) = (at(10., 10., 20., 20.), at(80., 40., 30., 30.));
        assert_eq!(strips(whole, &[(true, first)]), [at(30., 10., 80., 20.), at(10., 30., 100., 40.)]);
        assert_eq!(strips(whole, &[(true, first), (false, third)]), [at(30., 10., 80., 20.), at(10., 30., 100., 10.), at(10., 40., 70., 30.)]);
        // A circle is all corners.
        let half = |x: f32, y: f32| (x == 0., at(x, y, 30., 30.));
        assert!(strips(at(0., 0., 60., 60.), &[half(0., 0.), half(30., 0.), half(30., 30.), half(0., 30.)]).is_empty());
    }
}
