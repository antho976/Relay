//! Pens: a box's border, a shape's outline, a line with its heads.

use super::*;
use relay_bus::design::{StrokeCap, StrokeJoin};
use relay_client::design::color::STROKE;
use relay_client::design::shapes::Seg;
use tiny_skia::{LineCap, LineJoin, Stroke, StrokeDash};

/// The pen for a node's stroke, `width` page px wide. Its ends are its `stroke_cap`, else round,
/// but for dashes, which end flat so their gaps stay open at any weight, and dots (dashes of no
/// length), which need round ends to show; its corners its `stroke_join`, else round.
pub(super) fn pen(n: &Node, width: f64) -> Option<Stroke> {
    if !width.is_finite() || width <= 0. {
        return None;
    }
    let dots = n.dash.as_ref().is_some_and(|d| d.iter().step_by(2).any(|v| *v == 0.));
    let line_cap = match n.stroke_cap {
        Some(StrokeCap::Butt) => LineCap::Butt,
        Some(StrokeCap::Round) => LineCap::Round,
        Some(StrokeCap::Square) => LineCap::Square,
        None if n.dash.is_some() && !dots => LineCap::Butt,
        None => LineCap::Round,
    };
    let line_join = match n.stroke_join {
        Some(StrokeJoin::Miter) => LineJoin::Miter,
        Some(StrokeJoin::Bevel) => LineJoin::Bevel,
        Some(StrokeJoin::Round) | None => LineJoin::Round,
    };
    let dash = n.dash.as_ref().filter(|d| !d.is_empty() && d.iter().all(|p| p.is_finite() && *p >= 0.) && d.iter().sum::<f64>() > 0.).and_then(|d| {
        // A dot of no length has no way it runs: the least that does.
        let mut parts: Vec<f32> = d.iter().enumerate().map(|(i, p)| if i % 2 == 0 { p.max(0.01) } else { *p } as f32).collect();
        if parts.len() % 2 == 1 {
            parts.extend(parts.clone());
        }
        StrokeDash::new(parts, 0.)
    });
    Some(Stroke { width: width as f32, line_cap, line_join, dash, ..Stroke::default() })
}

/// How long `path` is, its curves walked in sixteen steps each.
fn length(path: &tiny_skia::Path) -> f32 {
    use tiny_skia::PathSegment as S;
    let (mut total, mut at, mut start) = (0., Point::zero(), Point::zero());
    let mut walk = |from: Point, at_t: &dyn Fn(f32) -> Point| {
        let mut last = from;
        for step in 1..=16 {
            let next = at_t(step as f32 / 16.);
            total += last.distance(next);
            last = next;
        }
        last
    };
    for segment in path.segments() {
        at = match segment {
            S::MoveTo(to) => {
                start = to;
                to
            }
            S::LineTo(to) => walk(at, &|u| Point::from_xy(at.x + (to.x - at.x) * u, at.y + (to.y - at.y) * u)),
            S::QuadTo(by, to) => walk(at, &|u| {
                let v = 1. - u;
                Point::from_xy(v * v * at.x + 2. * v * u * by.x + u * u * to.x, v * v * at.y + 2. * v * u * by.y + u * u * to.y)
            }),
            S::CubicTo(a, b, to) => walk(at, &|u| {
                let v = 1. - u;
                let (p, q, r, s) = (v * v * v, 3. * v * v * u, 3. * v * u * u, u * u * u);
                Point::from_xy(p * at.x + q * a.x + r * b.x + s * to.x, p * at.y + q * a.y + r * b.y + s * to.y)
            }),
            S::Close => walk(at, &|u| Point::from_xy(at.x + (start.x - at.x) * u, at.y + (start.y - at.y) * u)),
        };
    }
    total
}

fn rect_of(b: tiny_skia::Rect) -> Rect {
    Rect::new(f64::from(b.x()), f64::from(b.y()), f64::from(b.width()), f64::from(b.height()))
}

impl Painter<'_> {
    /// What `n`'s stroke is drawn in: its gradient over `bounds`, else its colour, else `other`.
    fn stroke_paint(&self, n: &Node, bounds: &Rect, other: Option<&str>, alpha: f32) -> Option<Paint<'static>> {
        match &n.stroke_gradient {
            Some(g) => Some(Paint { shader: shade(g, bounds, alpha)?, anti_alias: true, ..Paint::default() }),
            None => ink(n.stroke.as_deref().or(other)?, alpha).map(solid),
        }
    }

    /// A box's border, inside its edge or as `stroke_align` says: one weight all round, or each
    /// side its own.
    pub(super) fn border(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let (r, radii) = &shapes::border_box(n, r);
        let radii = *radii;
        let Some(paint) = self.stroke_paint(n, r, None, alpha) else { return };
        let least = r.w.min(r.h);
        if let Some(sides) = n.stroke_widths.filter(|s| !s.windows(2).all(|w| w[0] == w[1])) {
            return self.border_sides(n, r, radii, sides.map(|v| if v.is_finite() { v.clamp(0., least) } else { 0. }), &paint, t, clip);
        }
        let width = n.stroke_widths.map(|s| s[0]).or(n.stroke_width).unwrap_or(1.).min(least);
        let Some(mut stroke) = pen(n, width) else { return };
        if n.dash.is_none() {
            // Square corners stay square.
            stroke.line_join = LineJoin::Miter;
        }
        // Along the middle of the border, its corners following the fill's.
        let half = width / 2.;
        let inner = Rect::new(r.x + half, r.y + half, (r.w - width).max(0.01), (r.h - width).max(0.01));
        if let Some(path) = rounded(&inner, radii.map(|v| (v.min(least / 2.) - half).max(0.))) {
            self.pix.stroke_path(&path, &paint, &stroke, t, clip);
        }
    }

    /// A border of `sides` (top, right, bottom, left): the band between the outline and the
    /// outline shrunk by each side, or, dashed, each side a line along its middle kept inside.
    #[allow(clippy::too_many_arguments)]
    fn border_sides(&mut self, n: &Node, r: &Rect, radii: [f64; 4], sides: [f64; 4], paint: &Paint, t: Transform, clip: Option<&Mask>) {
        let Some(outer) = rounded(r, radii) else { return };
        let [top, right, bottom, left] = sides;
        if n.dash.is_some() {
            let Some(mask) = self.inside(&outer, t, clip) else { return };
            let lines = [
                (top, (r.x, r.y + top / 2.), (r.right(), r.y + top / 2.)),
                (right, (r.right() - right / 2., r.y), (r.right() - right / 2., r.bottom())),
                (bottom, (r.right(), r.bottom() - bottom / 2.), (r.x, r.bottom() - bottom / 2.)),
                (left, (r.x + left / 2., r.bottom()), (r.x + left / 2., r.y)),
            ];
            for (width, from, to) in lines {
                let mut pb = PathBuilder::new();
                pb.move_to(from.0 as f32, from.1 as f32);
                pb.line_to(to.0 as f32, to.1 as f32);
                if let (Some(path), Some(stroke)) = (pb.finish(), pen(n, width)) {
                    self.pix.stroke_path(&path, paint, &stroke, t, Some(&mask));
                }
            }
            return;
        }
        let inner = Rect::new(r.x + left, r.y + top, r.w - left - right, r.h - top - bottom);
        let most = r.w.min(r.h) / 2.;
        let [tl, tr, br, bl] = radii.map(|v| if v.is_finite() { v.clamp(0., most) } else { 0. });
        let shrunk = |v: f64, across: f64, down: f64| ((v - across).max(0.), (v - down).max(0.));
        let corners = [shrunk(tl, left, top), shrunk(tr, right, top), shrunk(br, right, bottom), shrunk(bl, left, bottom)];
        let mut band = PathBuilder::new();
        band.push_path(&outer);
        if let Some(hole) = cornered(&inner, corners) {
            band.push_path(&hole);
        }
        if let Some(band) = band.finish() {
            self.pix.fill_path(&band, paint, FillRule::EvenOdd, t, clip);
        }
    }

    /// `width` px of stroke along `path`, inside it, on it or outside it. All on one side is twice
    /// as wide, and cut to that side.
    #[allow(clippy::too_many_arguments)]
    pub(super) fn along(&mut self, n: &Node, path: &tiny_skia::Path, width: f64, place: StrokeAlign, paint: &Paint, t: Transform, clip: Option<&Mask>) {
        self.along_part(n, (path, path), width, place, paint, t, clip);
    }

    /// [`Painter::along`] for a stroke that covers only `drawn` of `path`'s edge.
    #[allow(clippy::too_many_arguments)]
    fn along_part(&mut self, n: &Node, (path, drawn): (&tiny_skia::Path, &tiny_skia::Path), width: f64, place: StrokeAlign, paint: &Paint, t: Transform, clip: Option<&Mask>) {
        if place == StrokeAlign::Center {
            if let Some(stroke) = pen(n, width) {
                self.pix.stroke_path(drawn, paint, &stroke, t, clip);
            }
            return;
        }
        let mask = if place == StrokeAlign::Inside {
            self.inside(path, t, clip)
        } else {
            self.inside(path, t, None).map(|mut mask| {
                mask.invert();
                if let Some(clip) = clip { effects::within(&mut mask, clip); }
                mask
            })
        };
        if let (Some(stroke), Some(mask)) = (pen(n, width * 2.), mask) {
            self.pix.stroke_path(drawn, paint, &stroke, t, Some(&mask));
        }
    }

    /// A shape's stroke, inside its edge as a box's border is unless `stroke_align` says.
    pub(super) fn outline(&mut self, n: &Node, r: &Rect, path: &tiny_skia::Path, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let width = n.stroke_width.unwrap_or(1.);
        let Some(paint) = self.stroke_paint(n, r, None, alpha) else { return };
        self.along(n, path, width, n.stroke_align.unwrap_or(StrokeAlign::Inside), &paint, t, clip);
    }

    /// An ellipse's arc: a slice of a pie, or a stretch of a ring with its ends as `arc.cap` says.
    pub(super) fn ring(&self, n: &Node, r: &Rect) -> Option<tiny_skia::Path> {
        let (start, sweep, inner) = shapes::arc(n)?;
        let around = |share: f64, degrees: f64| {
            let turn = degrees.to_radians();
            (r.cx() + r.w / 2. * share * turn.sin(), r.cy() - r.h / 2. * share * turn.cos())
        };
        let steps = ((sweep.abs() / 3.).ceil() as usize).clamp(2, 720);
        let along = |step: usize| start + sweep * step as f64 / steps as f64;
        // From one point of an end to the other: half a circle past it, or out, across and back.
        let cap = |end: &shapes::ArcEnd, kind: StrokeCap, inward: bool, outline: &mut Vec<(f64, f64)>| {
            let (from, to) = if inward { (end.outer, end.inner) } else { (end.inner, end.outer) };
            let c = end.cap_radius();
            let (mx, my) = ((from.0 + to.0) / 2., (from.1 + to.1) / 2.);
            match kind {
                StrokeCap::Round => outline.extend((1..16).map(|step| {
                    let (sin, cos) = (std::f64::consts::PI * f64::from(step) / 16.).sin_cos();
                    (mx + (from.0 - mx) * cos + end.out.0 * c * sin, my + (from.1 - my) * cos + end.out.1 * c * sin)
                })),
                StrokeCap::Square => outline.extend([(from.0 + end.out.0 * c, from.1 + end.out.1 * c), (to.0 + end.out.0 * c, to.1 + end.out.1 * c)]),
                StrokeCap::Butt => {}
            }
        };
        let ends = shapes::arc_ends(n, r);
        let mut outline: Vec<(f64, f64)> = (0..=steps).map(|step| around(1., along(step))).collect();
        if inner > 0. {
            if sweep.abs() >= 360. {
                // A whole ring is two outlines, so its own stroke runs round both and across neither.
                let mut pb = PathBuilder::new();
                pb.push_path(&polygon(&outline[..steps])?);
                pb.push_path(&polygon(&(0..steps).rev().map(|step| around(inner, along(step))).collect::<Vec<_>>())?);
                return pb.finish();
            }
            if let Some((kind, [_, last])) = &ends {
                cap(last, *kind, true, &mut outline);
            }
            outline.extend((0..=steps).rev().map(|step| around(inner, along(step))));
            if let Some((kind, [first, _])) = &ends {
                cap(first, *kind, false, &mut outline);
            }
        } else {
            outline.push((r.cx(), r.cy()));
        }
        polygon(&outline)
    }

    /// A line or a drawing: its fill when it has an inside, its stroke, its arrowheads.
    pub(super) fn line(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let shot = self.shot;
        let mut pb = PathBuilder::new();
        let f = |v: f64| v as f32;
        let end;
        if shapes::routed(n) {
            // A connector runs wherever its ends are.
            let (points, curved) = shapes::line_points(shot.scene, shot.placed, n);
            let Some(first) = points.first() else { return };
            end = points.last().copied();
            pb.move_to(f(first.0), f(first.1));
            match (curved, points.as_slice()) {
                (true, [_, a, b, end]) => pb.cubic_to(f(a.0), f(a.1), f(b.0), f(b.1), f(end.0), f(end.1)),
                _ => points[1..].iter().for_each(|to| pb.line_to(f(to.0), f(to.1))),
            }
        } else {
            let Some((start, pieces)) = shapes::path_segments(n, (r.x, r.y)) else { return };
            end = pieces.last().map(|piece| match piece {
                Seg::Line(to) | Seg::Quad(_, to) | Seg::Cubic(_, _, to) => *to,
            });
            pb.move_to(f(start.0), f(start.1));
            for piece in pieces {
                match piece {
                    Seg::Line(to) => pb.line_to(f(to.0), f(to.1)),
                    Seg::Quad(by, to) => pb.quad_to(f(by.0), f(by.1), f(to.0), f(to.1)),
                    Seg::Cubic(a, b, to) => pb.cubic_to(f(a.0), f(a.1), f(b.0), f(b.1), f(to.0), f(to.1)),
                }
            }
            if shapes::closed_shape(n) {
                pb.close();
            }
        }
        let Some(path) = pb.finish() else { return };
        // A line being drawn on: the share of its length its pose gives.
        let trim = shot.poses.and_then(|poses| poses.get(&n.id)).and_then(|pose| pose.trim).filter(|trim| *trim < 1.);
        let long = length(&path);
        let drawn = match trim.map(|trim| long * trim.max(0.) as f32) {
            Some(part) if part <= 0. => None,
            Some(part) => StrokeDash::new(vec![part, long + 1.], 0.).and_then(|dash| path.dash(&dash, 1.)),
            None => Some(path.clone()),
        };
        let closed = shapes::closed_shape(n);
        let width = n.stroke_width.unwrap_or(2.);
        let stroke = pen(n, if closed { width * 2. } else { width });
        let heads: Vec<tiny_skia::Path> = shapes::arrowheads(shot.scene, shot.placed, n, r).iter()
            .filter(|_| width > 0.)
            // The far one waits for the line to get there.
            .filter(|head| trim.is_none() || end.is_none_or(|end| (head.tip.0 - end.0).abs() > 0.01 || (head.tip.1 - end.1).abs() > 0.01))
            .filter_map(|head| polygon(&head.outline)).collect();
        // Under a head the line stops short of the tip, or its own end would show past it.
        let (first, last) = if trim.is_none() && !heads.is_empty() { shapes::heads_back(n) } else { (0., 0.) };
        let (first, last) = (first as f32, last as f32);
        let short = (first + last > 0. && long > first + last).then(|| StrokeDash::new(vec![long - first - last, long], -first)).flatten().and_then(|part| path.dash(&part, 1.));
        // Where its label is, it stops.
        let label = shapes::line_label(shot.scene, shot.placed, n, r, shot.fonts);
        let drawn = match label.and_then(|label| label.gap) {
            Some(gap) => {
                let mut pb = PathBuilder::new();
                for run in shapes::line_runs(shot.scene, shot.placed, n, r, &gap, trim) {
                    pb.move_to(f(run[0].0), f(run[0].1));
                    run[1..].iter().for_each(|to| pb.line_to(f(to.0), f(to.1)));
                }
                pb.finish()
            }
            None => short.or(drawn),
        };
        // Its fill, stroke and heads glow together.
        let shadows = shapes::effective_shadows(n);
        let own = Rect::new(r.x, r.y, r.w, r.h);
        let filled = shapes::fillable_line(n) && (n.fill.is_some() || n.gradient.is_some());
        let shown = n.stroke_gradient.is_some() || n.stroke.as_deref().is_none_or(|s| ink(s, 1.).is_some());
        if !shadows.is_empty() {
            let mut all = PathBuilder::new();
            if filled { all.push_path(&path); }
            if let Some(line) = stroke.as_ref().zip(drawn.as_ref()).filter(|_| shown && !closed).and_then(|(stroke, drawn)| match &stroke.dash {
                Some(dash) => drawn.dash(dash, 1.)?.stroke(stroke, 1.),
                None => drawn.stroke(stroke, 1.),
            }) {
                all.push_path(&line);
            } else if closed && !filled {
                all.push_path(&path);
            }
            heads.iter().filter(|_| shown).for_each(|head| all.push_path(head));
            if let Some(all) = all.finish() {
                for shadow in &shadows {
                    self.cast(&all, None, shadow, alpha, t, clip);
                }
            }
        }
        if filled {
            // Over its box, or its points where an agent left the box empty.
            let area = if r.w > 0. && r.h > 0. { own } else { rect_of(path.bounds()) };
            if let Some(paint) = self.ground(n, &area, alpha) {
                self.fill(&path, &paint, t, clip);
            }
        }
        if let Some(label) = label {
            let words = Node { align: Some(n.align.unwrap_or(TextAlign::Center)), ..n.clone() };
            self.words(&words, &label.rect, None, alpha, t, clip);
        }
        let Some(stroke) = stroke.filter(|_| shown) else { return };
        // One gradient over the line and its heads, so a head carries the colour on.
        let mut area = path.stroke(&Stroke { dash: None, ..stroke.clone() }, 1.).map_or(own, |p| rect_of(p.bounds()));
        for head in &heads {
            area = area.union(&rect_of(head.bounds()));
        }
        let Some(paint) = self.stroke_paint(n, &area, Some(STROKE), alpha) else { return };
        if closed {
            if let Some(drawn) = &drawn {
                self.along_part(n, (&path, drawn), width, n.stroke_align.unwrap_or(StrokeAlign::Inside), &paint, t, clip);
            }
            return;
        }
        if let Some(drawn) = &drawn {
            self.pix.stroke_path(drawn, &paint, &stroke, t, clip);
        }
        for head in &heads {
            self.fill(head, &paint, t, clip);
        }
    }
}
