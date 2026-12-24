//! Shapes as the points round them, in page px, for what the toolkit has no primitive for: a
//! box's rounded corners once it is turned, a ring with its capped ends, the edge a stroke kept
//! inside a shape runs along, and what is left of a shape in a frame with rounded corners (the
//! toolkit cuts to a plain box alone).

use relay_bus::design::{Node, StrokeCap};
use relay_client::design::{Rect, shapes};

pub type Points = Vec<(f64, f64)>;

/// How many straight steps go round a whole turn of `radius` screen px: close enough to the curve
/// that none is seen.
fn steps(radius: f64) -> usize {
    ((radius.max(0.).sqrt() * 10.) as usize).clamp(16, 360)
}

/// An ellipse filling `r`, drawn at `zoom`.
pub fn ellipse(r: &Rect, zoom: f64) -> Points {
    let steps = steps(r.w.max(r.h) / 2. * zoom);
    (0..steps).map(|step| {
        let (sin, cos) = (step as f64 / steps as f64 * std::f64::consts::TAU).sin_cos();
        (r.cx() + r.w / 2. * cos, r.cy() + r.h / 2. * sin)
    }).collect()
}

/// A box with rounded corners (top left, top right, bottom right, bottom left), clockwise.
pub fn rounded(r: &Rect, radii: [f64; 4], zoom: f64) -> Points {
    let corners = [((r.x, r.y), (1., 1.), 180.), ((r.right(), r.y), (-1., 1.), 270.), ((r.right(), r.bottom()), (-1., -1.), 0.), ((r.x, r.bottom()), (1., -1.), 90.)];
    let mut points = Vec::new();
    for (((x, y), (across, down), from), radius) in corners.into_iter().zip(radii) {
        if radius <= 0. {
            points.push((x, y));
            continue;
        }
        let (cx, cy, steps) = (x + across * radius, y + down * radius, steps(radius * zoom).div_ceil(4));
        points.extend((0..=steps).map(|step| {
            let (sin, cos) = (from + 90. * step as f64 / steps as f64).to_radians().sin_cos();
            (cx + radius * cos, cy + radius * sin)
        }));
    }
    points
}

/// An ellipse's arc: a slice of a pie, or a stretch of a ring with its ends as `arc.cap` says. A
/// whole ring is two outlines.
pub fn ring(n: &Node, r: &Rect, zoom: f64) -> Vec<Points> {
    let Some((start, sweep, inner)) = shapes::arc(n) else { return Vec::new() };
    let around = |share: f64, degrees: f64| {
        let (sin, cos) = degrees.to_radians().sin_cos();
        (r.cx() + r.w / 2. * share * sin, r.cy() - r.h / 2. * share * cos)
    };
    let steps = ((steps(r.w.max(r.h) / 2. * zoom) as f64 * sweep.abs() / 360.).ceil() as usize).max(2);
    let along = |step: usize| start + sweep * step as f64 / steps as f64;
    let mut outline: Points = (0..=steps).map(|step| around(1., along(step))).collect();
    if inner <= 0. {
        outline.push((r.cx(), r.cy()));
        return vec![outline];
    }
    if sweep.abs() >= 360. {
        return vec![outline, (0..=steps).rev().map(|step| around(inner, along(step))).collect()];
    }
    // From one point of an end to the other: half a circle past it, or out, across and back.
    let cap = |end: &shapes::ArcEnd, kind: StrokeCap, inward: bool, outline: &mut Points| {
        let (from, to) = if inward { (end.outer, end.inner) } else { (end.inner, end.outer) };
        let (c, (mx, my)) = (end.cap_radius(), end.mid());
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
    if let Some((kind, [_, last])) = &ends {
        cap(last, *kind, true, &mut outline);
    }
    outline.extend((0..=steps).rev().map(|step| around(inner, along(step))));
    if let Some((kind, [first, _])) = &ends {
        cap(first, *kind, false, &mut outline);
    }
    vec![outline]
}

/// Twice what an outline encloses: above 0 when it runs clockwise as the screen shows it.
fn area(points: &[(f64, f64)]) -> f64 {
    points.iter().zip(points.iter().cycle().skip(1)).map(|(a, b)| a.0 * b.1 - b.0 * a.1).sum()
}

/// The outline `by` px inside `points`: where the middle of a stroke kept inside the shape runs.
/// A sharp point is followed at most twenty strokes in.
pub fn inset(points: &[(f64, f64)], by: f64) -> Points {
    let mut kept: Points = Vec::with_capacity(points.len());
    for point in points {
        if kept.last().is_none_or(|last| (last.0 - point.0).hypot(last.1 - point.1) > 1e-6) {
            kept.push(*point);
        }
    }
    while kept.len() > 1 && (kept[0].0 - kept[kept.len() - 1].0).hypot(kept[0].1 - kept[kept.len() - 1].1) <= 1e-6 {
        kept.pop();
    }
    let count = kept.len();
    if count < 3 {
        return kept;
    }
    let way = if area(&kept) >= 0. { by } else { -by };
    // The way in from each side: a quarter turn from the way it runs.
    let inward = |from: usize| {
        let (a, b) = (kept[from % count], kept[(from + 1) % count]);
        let long = (b.0 - a.0).hypot(b.1 - a.1);
        ((a.1 - b.1) / long, (b.0 - a.0) / long)
    };
    (0..count).map(|at| {
        let (before, after) = (inward(at + count - 1), inward(at));
        let (x, y) = (before.0 + after.0, before.1 + after.1);
        // Along the middle of the two, as far as puts it `by` from both sides.
        let far = (2. / (x * x + y * y).max(1e-9)).min(10.);
        (kept[at].0 + x * far * way, kept[at].1 + y * far * way)
    }).collect()
}

/// What of `points` is inside `cut`, an outline with no hollows that runs clockwise.
pub fn clip(points: &[(f64, f64)], cut: &[(f64, f64)]) -> Points {
    let mut left = points.to_vec();
    for (a, b) in cut.iter().zip(cut.iter().cycle().skip(1)) {
        let side = |p: (f64, f64)| (b.0 - a.0) * (p.1 - a.1) - (b.1 - a.1) * (p.0 - a.0);
        let had = std::mem::take(&mut left);
        for (at, &to) in had.iter().enumerate() {
            let from = had[(at + had.len() - 1) % had.len()];
            let (was, now) = (side(from), side(to));
            if (was < 0.) != (now < 0.) {
                let along = was / (was - now);
                left.push((from.0 + (to.0 - from.0) * along, from.1 + (to.1 - from.1) * along));
            }
            if now >= 0. {
                left.push(to);
            }
        }
    }
    left
}

/// A frame that cuts what it holds to its rounded corners.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Cut {
    pub rect: Rect,
    pub radii: [f64; 4],
}

/// Nearer than this, two edges are one: half a page px, which rounding may put between a frame
/// and what fills it.
const FLUSH: f64 = 0.51;
/// The way into a box from each of its corners.
const INWARD: [(f64, f64); 4] = [(1., 1.), (-1., 1.), (-1., -1.), (1., -1.)];

/// A box as frames with rounded corners leave it.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Fitted {
    pub rect: Rect,
    pub radii: [f64; 4],
    /// The box to round so, of which `rect` is what shows: `rect`, but longer past a square side
    /// for one too thin for its frame's corners.
    pub whole: Rect,
    /// A box with rounded corners is not what is left: a corner of it lies between an arc and the
    /// corner the arc cuts off, or an edge runs through its own arc.
    pub pokes: bool,
}

/// `r`, its own corners rounded by `radii`, inside every one of `cuts`: the part of it in their
/// boxes, a corner it shares with one of them rounded as that one is.
pub fn fit(r: &Rect, radii: [f64; 4], cuts: &[Cut]) -> Fitted {
    let mut fitted = Fitted { rect: *r, radii, whole: *r, pokes: false };
    for cut in cuts {
        let was = fitted.rect.corners();
        let (x, y) = (fitted.rect.x.max(cut.rect.x), fitted.rect.y.max(cut.rect.y));
        let (right, bottom) = (fitted.rect.right().min(cut.rect.right()), fitted.rect.bottom().min(cut.rect.bottom()));
        fitted.rect = Rect::new(x, y, (right - x).max(0.), (bottom - y).max(0.));
        let (now, shared) = (fitted.rect.corners(), cut.rect.corners());
        let near = |a: (f64, f64), b: (f64, f64)| (a.0 - b.0).abs() <= FLUSH && (a.1 - b.1).abs() <= FLUSH;
        for corner in 0..4 {
            let (own, way) = (fitted.radii[corner], INWARD[corner]);
            // A corner cut off took its own rounding with it, when all of that is gone.
            if !near(was[corner], now[corner]) && own > 0. {
                let (across, down) = ((now[corner].0 - was[corner].0) * way.0, (now[corner].1 - was[corner].1) * way.1);
                fitted.pokes |= across < own && down < own && (own - across).hypot(own - down) > own + FLUSH;
                fitted.radii[corner] = 0.;
            }
            if near(now[corner], shared[corner]) {
                fitted.radii[corner] = fitted.radii[corner].max(cut.radii[corner]);
            }
        }
    }
    fitted.whole = fitted.rect;
    let ([top_left, top_right, bottom_right, bottom_left], Rect { x, y, w, h }) = (fitted.radii, fitted.rect);
    let across = 2. * fitted.radii.into_iter().fold(0., f64::max);
    if h < across && (top_left + top_right == 0. || bottom_left + bottom_right == 0.) {
        fitted.whole.h = across;
        fitted.whole.y = if top_left + top_right == 0. { y + h - across } else { y };
    }
    if w < across && (top_left + bottom_left == 0. || top_right + bottom_right == 0.) {
        fitted.whole.w = across;
        fitted.whole.x = if top_left + bottom_left == 0. { x + w - across } else { x };
    }
    let half = fitted.whole.w.min(fitted.whole.h) / 2.;
    fitted.radii = fitted.radii.map(|radius| radius.min(half));
    fitted.pokes |= fitted.rect.w > 0. && fitted.rect.h > 0. && cuts.iter().any(|cut| {
        let own = fitted.rect.corners();
        (0..4).any(|corner| {
            // The point of it farthest into that corner of the frame: its own corner, brought in
            // by its rounding.
            let (radius, own_radius, way) = (cut.radii[corner], fitted.radii[corner], INWARD[corner]);
            let inward = own_radius * (1. - std::f64::consts::FRAC_1_SQRT_2);
            let (x, y) = (own[corner].0 + way.0 * inward, own[corner].1 + way.1 * inward);
            let (across, down) = ((x - cut.rect.corners()[corner].0) * way.0, (y - cut.rect.corners()[corner].1) * way.1);
            radius > 0. && across < radius && down < radius && (radius - across).hypot(radius - down) > radius + FLUSH
        })
    });
    fitted
}

/// Whether a box with corners rounded by `radii`, inside `cut`'s own box, shows past the arc of
/// that frame's corner `k` (top left, top right, bottom right, bottom left).
pub fn past(r: &Rect, radii: [f64; 4], cut: &Cut, k: usize) -> bool {
    let (own, (across, down)) = (r.corners()[k], INWARD[k]);
    let radius = radii[k].min(r.w / 2.).min(r.h / 2.).max(0.);
    // The points of it farthest into that corner: all along its own rounding.
    (0..=if radius > 0. { 8 } else { 0 }).any(|step| {
        let (sin, cos) = (f64::from(step) / 8. * std::f64::consts::FRAC_PI_2).sin_cos();
        let by = if radius > 0. { (radius * (1. - cos), radius * (1. - sin)) } else { (0., 0.) };
        beyond((own.0 + across * by.0, own.1 + down * by.1), 0., cut, k)
    })
}

/// Whether what is drawn `reach` px round a point of `cut`'s box shows past the arc of corner `k`.
pub fn beyond((x, y): (f64, f64), reach: f64, cut: &Cut, k: usize) -> bool {
    let ((cx, cy), radius, way) = (cut.rect.corners()[k], cut.radii[k], INWARD[k]);
    let (across, down) = (radius - (x - cx) * way.0, radius - (y - cy) * way.1);
    radius > 0. && across > 0. && down > 0. && across.hypot(down) + reach > radius + FLUSH
}

/// The box round corner `k` of `cut` that its arc runs through.
pub fn square(cut: &Cut, k: usize) -> Rect {
    let ((x, y), radius, (across, down)) = (cut.rect.corners()[k], cut.radii[k], INWARD[k]);
    Rect::spanning((x, y), (x + across * radius, y + down * radius))
}

/// Whether anything in `r` may lie past a rounded corner of `cut`.
pub fn reaches(r: &Rect, cut: &Cut) -> bool {
    cut.rect.corners().iter().zip(cut.radii).zip([(0., 0.), (1., 0.), (1., 1.), (0., 1.)]).any(|((&(x, y), radius), (left, up))| {
        radius > 0. && r.intersects(&Rect::new(x - radius * left, y - radius * up, radius, radius))
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_bus::design::NodeKind;

    fn close(a: (f64, f64), b: (f64, f64)) -> bool {
        (a.0 - b.0).abs() < 1e-6 && (a.1 - b.1).abs() < 1e-6
    }

    #[test]
    fn a_stroke_kept_inside_runs_half_its_weight_in_whichever_way_the_outline_runs() {
        let square = [(0., 0.), (10., 0.), (10., 10.), (0., 10.)];
        let inside = inset(&square, 1.);
        assert!(inside.iter().zip([(1., 1.), (9., 1.), (9., 9.), (1., 9.)]).all(|(a, b)| close(*a, b)), "{inside:?}");
        let back: Points = square.iter().rev().copied().collect();
        assert!(inset(&back, 1.).iter().zip([(1., 9.), (9., 9.), (9., 1.), (1., 1.)]).all(|(a, b)| close(*a, b)));
        // An outline that says its first point again, as a closed drawing does.
        let mut said_twice = square.to_vec();
        said_twice.push((0., 0.));
        assert_eq!(inset(&said_twice, 1.).len(), 4);
        // Round a circle it is a smaller circle.
        let r = Rect::new(0., 0., 100., 100.);
        assert!(inset(&ellipse(&r, 1.), 5.).iter().all(|(x, y)| ((x - 50.).hypot(y - 50.) - 45.).abs() < 0.1));
    }

    #[test]
    fn a_shape_is_cut_to_a_frames_rounded_corner() {
        let cut = rounded(&Rect::new(0., 0., 100., 100.), [20.; 4], 1.);
        assert!(area(&cut) > 0.);
        // A blob over the corner keeps to the arc.
        let left = clip(&ellipse(&Rect::new(-30., -30., 60., 60.), 1.), &cut);
        assert!(left.len() > 8 && left.iter().all(|(x, y)| *x >= 20. || *y >= 20. || (x - 20.).hypot(y - 20.) <= 20.01));
        assert!(clip(&ellipse(&Rect::new(200., 200., 10., 10.), 1.), &cut).is_empty());
        let whole = [(40., 40.), (60., 40.), (60., 60.)];
        assert_eq!(clip(&whole, &cut).len(), 3);
    }

    #[test]
    fn what_fills_a_rounded_frame_takes_its_corners() {
        let card = Cut { rect: Rect::new(0., 0., 200., 100.), radii: [16.; 4] };
        // A header along its top: the two corners it shares.
        assert_eq!(fit(&Rect::new(0., 0., 200., 40.), [0.; 4], &[card]), Fitted { rect: Rect::new(0., 0., 200., 40.), radii: [16., 16., 0., 0.], whole: Rect::new(0., 0., 200., 40.), pokes: false });
        // A picture larger than it: the part in it, rounded all round, its own corners gone.
        assert_eq!(fit(&Rect::new(-20., -20., 300., 300.), [50.; 4], &[card]), Fitted { rect: card.rect, radii: [16.; 4], whole: card.rect, pokes: false });
        // Through a frame that fills it and is less rounded.
        let inner = Cut { rect: card.rect, radii: [4.; 4] };
        assert_eq!(fit(&card.rect, [0.; 4], &[card, inner]).radii, [16.; 4]);
        // Away from the corners nothing changes; a square one 2 px in from the corner passes the arc.
        assert_eq!(fit(&Rect::new(20., 20., 50., 50.), [3.; 4], &[card]), Fitted { rect: Rect::new(20., 20., 50., 50.), radii: [3.; 4], whole: Rect::new(20., 20., 50., 50.), pokes: false });
        assert!(fit(&Rect::new(2., 2., 50., 50.), [0.; 4], &[card]).pokes);
        assert!(!fit(&Rect::new(2., 2., 50., 50.), [14.; 4], &[card]).pokes);
        assert!(!fit(&Rect::new(2., 30., 50., 40.), [0.; 4], &[card]).pokes);
        // Thinner than the corner is round: rounded as the foot of a taller box.
        let foot = fit(&Rect::new(0., 90., 200., 10.), [0.; 4], &[card]);
        assert_eq!((foot.rect.h, foot.whole, foot.radii, foot.pokes), (10., Rect::new(0., 68., 200., 32.), [0., 0., 16., 16.], false));
        // Its own round corner half cut off by the frame's edge is no corner of a box.
        assert!(fit(&Rect::new(-10., 30., 60., 40.), [20.; 4], &[card]).pokes);
        // Out of it: nothing is left.
        assert_eq!(fit(&Rect::new(300., 0., 50., 50.), [0.; 4], &[card]).rect.w, 0.);
        assert!(reaches(&Rect::new(190., 90., 50., 50.), &card) && !reaches(&Rect::new(30., 30., 100., 40.), &card));
    }

    #[test]
    fn what_shows_past_a_corner_is_told_from_what_is_only_near_it() {
        let card = Cut { rect: Rect::new(0., 0., 200., 100.), radii: [24., 24., 0., 24.] };
        let past = |r: Rect, radius: f64| (0..4).filter(|k| past(&r, [radius; 4], &card, *k)).collect::<Vec<_>>();
        assert_eq!(past(Rect::new(0., 0., 200., 100.), 0.), [0, 1, 3], "square in all that are round");
        assert!(past(Rect::new(0., 0., 200., 100.), 24.).is_empty(), "as round as the frame");
        assert!(past(Rect::new(8., 8., 60., 20.), 0.).is_empty() && past(Rect::new(4., 4., 60., 20.), 0.) == [0]);
        assert!(past(Rect::new(4., 4., 60., 20.), 10.).is_empty());
        assert_eq!(square(&card, 1), Rect::new(176., 0., 24., 24.));
        assert!(beyond((8., 8.), 2., &card, 0) && !beyond((8., 8.), 1., &card, 0) && !beyond((30., 1.), 9., &card, 0));
    }

    #[test]
    fn a_ring_is_one_outline_with_its_ends_and_a_whole_one_two() {
        let mut n = Node::new(NodeKind::Ellipse);
        let r = Rect::new(0., 0., 100., 100.);
        n.arc = serde_json::from_value(serde_json::json!({"start": 0, "sweep": 90, "inner": 0.8, "cap": "round"})).unwrap();
        let capped = ring(&n, &r, 1.);
        assert_eq!(capped.len(), 1);
        // Its round end at 12 o'clock reaches left of the middle by half the ring's weight.
        let left = capped[0].iter().map(|p| p.0).fold(f64::MAX, f64::min);
        assert!((left - 45.).abs() < 0.2, "{left}");
        n.arc = serde_json::from_value(serde_json::json!({"start": 0, "sweep": 360, "inner": 0.8})).unwrap();
        assert_eq!(ring(&n, &r, 1.).len(), 2);
    }
}
