//! Each solid as triangles, in its own place: its underside on y 0, its middle on the upright axis.

use crate::{add, cross, dot, mul, sub, unit, V3};
use relay_bus::design::model::{Shape, Solid};

/// Two faces that meet at less than this are one curved surface, lit across the edge: the cosine.
const CREASE: f32 = 0.76;
/// Most points a curved outline is drawn with.
const MAX_CURVE: usize = 1024;

#[derive(Default)]
pub struct Geometry {
    pub at: Vec<V3>,
    pub facing: Vec<V3>,
    pub corners: Vec<[u32; 3]>,
    /// Seen from both sides: a surface that closes round nothing.
    pub open: bool,
}

impl Geometry {
    fn point(&mut self, at: V3, facing: V3) -> u32 {
        self.at.push(at);
        self.facing.push(facing);
        self.at.len() as u32 - 1
    }

    /// A triangle, its corners put in the order that makes its front the side its points face.
    fn face(&mut self, mut corners: [u32; 3]) {
        let [a, b, c] = corners.map(|i| self.at[i as usize]);
        let flat = cross(sub(b, a), sub(c, a));
        if dot(flat, flat) <= 0. {
            return;
        }
        let faces = corners.iter().fold([0.; 3], |sum, i| add(sum, self.facing[*i as usize]));
        if dot(flat, faces) < 0. {
            corners.swap(1, 2);
        }
        self.corners.push(corners);
    }

    fn quad(&mut self, [a, b, c, d]: [u32; 4]) {
        self.face([a, b, c]);
        self.face([a, c, d]);
    }

    /// A flat polygon facing one way, from its triangles.
    fn flat(&mut self, points: &[V3], facing: V3, faces: &[[usize; 3]]) {
        let from = self.at.len() as u32;
        for p in points {
            self.point(*p, facing);
        }
        for face in faces {
            self.face(face.map(|i| from + i as u32));
        }
    }
}

/// How far the solid reaches from its place, for how finely it is cut: half its longest side.
pub fn reach(solid: &Solid) -> f32 {
    let most = |values: &mut dyn Iterator<Item = f64>| values.fold(0f64, |most, n| most.max(n.abs())) as f32;
    match (&solid.size, &solid.points) {
        (Some(size), _) => most(&mut size.iter().copied()) / 2.,
        (None, Some(points)) => most(&mut points.iter().flatten().copied()) + solid.tube.or(solid.depth).unwrap_or(0.) as f32 / 2.,
        _ => 0.,
    }
}

/// A solid (no group) as triangles; `around` is how many sides a full turn is cut into.
pub fn solid(solid: &Solid, around: usize) -> Geometry {
    // No side under a millionth, as a model is checked now: one stored before, a side of 1e-40 was
    // 0 in 32 bits, and its depth over its width no number.
    let [w, h, d] = solid.size.unwrap_or([1.; 3]).map(|n| (n as f32).max(1e-6));
    let smooth = solid.smooth == Some(true);
    let points = || solid.points.iter().flatten();
    let pairs = || points().filter_map(|p| Some([*p.first()? as f32, *p.get(1)? as f32])).collect::<Vec<[f32; 2]>>();
    match solid.shape {
        Shape::Box => cuboid([w, h, d], solid.round.unwrap_or(0.) as f32, (around / 16).clamp(2, 4)),
        Shape::Cylinder | Shape::Cone => {
            let top = if solid.shape == Shape::Cone { 0. } else { solid.top.unwrap_or(1.) as f32 };
            let round = (solid.round.unwrap_or(0.) as f32).min(h / 2.).min(w / 2.);
            let profile = rounded(&[[0., 0.], [w / 2., 0.], [w / 2. * top, h], [0., h]], round);
            squashed(lathe(&profile, around, false), d / w)
        }
        Shape::Sphere => {
            let half = (around / 2).max(6);
            let profile: Vec<[f32; 2]> = (0..=half).map(|i| {
                let turn = i as f32 / half as f32 * std::f32::consts::PI;
                [if i == 0 || i == half { 0. } else { turn.sin() * w / 2. }, (1. - turn.cos()) * h / 2.]
            }).collect();
            squashed(lathe(&profile, around, false), d / w)
        }
        Shape::Ring => {
            let thick = (h / 2.).min(w / 4.);
            let sides = (around / 3).max(8);
            let loop_: Vec<[f32; 2]> = (0..=sides).map(|i| {
                let turn = i as f32 / sides as f32 * std::f32::consts::TAU;
                [w / 2. - thick + turn.cos() * thick, h / 2. + turn.sin() * h / 2.]
            }).collect();
            squashed(lathe(&loop_, around, true), d / w)
        }
        Shape::Lathe => {
            let profile = if smooth { curved(&pairs(), false) } else { pairs() };
            let closes = profile.first().is_some_and(|p| p[0] <= 1e-6) && profile.last().is_some_and(|p| p[0] <= 1e-6);
            let mut made = lathe(&profile, around, false);
            made.open = !closes;
            made
        }
        Shape::Extrude => {
            let outline = if smooth { curved(&pairs(), true) } else { pairs() };
            extrude(&outline, solid.depth.unwrap_or(1.) as f32)
        }
        Shape::Pipe => {
            let path: Vec<V3> = points().filter(|p| p.len() == 3).map(|p| [p[0] as f32, p[1] as f32, p[2] as f32]).collect();
            pipe(&if smooth { curved(&path, false) } else { path }, solid.tube.unwrap_or(1.) as f32 / 2., (around / 3).clamp(8, 20))
        }
        Shape::Group => Geometry::default(),
    }
}

/// A shape turned on a round footing made as deep as it is asked to be.
fn squashed(mut made: Geometry, deep: f32) -> Geometry {
    if (deep - 1.).abs() > 1e-6 {
        made.at.iter_mut().for_each(|p| p[2] *= deep);
        made.facing.iter_mut().for_each(|n| *n = unit([n[0], n[1], n[2] / deep]));
    }
    made
}

/// The curve through `points` (Catmull-Rom), a few steps between each two.
fn curved<const N: usize>(points: &[[f32; N]], closed: bool) -> Vec<[f32; N]> {
    let count = points.len();
    if count < 3 {
        return points.to_vec();
    }
    let spans = if closed { count } else { count - 1 };
    let steps = (MAX_CURVE / spans).clamp(1, 8);
    let at = |i: isize| if closed { points[i.rem_euclid(count as isize) as usize] } else { points[i.clamp(0, count as isize - 1) as usize] };
    let mut out = Vec::with_capacity(spans * steps + 1);
    for span in 0..spans as isize {
        let [a, b, c, d] = [at(span - 1), at(span), at(span + 1), at(span + 2)];
        for step in 0..steps {
            let t = step as f32 / steps as f32;
            out.push(std::array::from_fn(|k| {
                0.5 * (2. * b[k] + (c[k] - a[k]) * t + (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k]) * t * t + (3. * b[k] - a[k] - 3. * c[k] + d[k]) * t * t * t)
            }));
        }
    }
    if !closed {
        out.push(points[count - 1]);
    }
    out
}

/// A profile with each corner off the axis rounded to `radius`.
fn rounded(points: &[[f32; 2]], radius: f32) -> Vec<[f32; 2]> {
    if radius <= 0. {
        return points.to_vec();
    }
    let mut out = vec![points[0]];
    for w in points.windows(3) {
        let [a, b, c] = [w[0], w[1], w[2]];
        let toward = |p: [f32; 2]| {
            let (x, y) = (p[0] - b[0], p[1] - b[1]);
            let long = x.hypot(y).max(1e-9);
            let by = radius.min(long / 2.) / long;
            [b[0] + x * by, b[1] + y * by]
        };
        let (from, to) = (toward(a), toward(c));
        // A quadratic through the corner: as good as an arc at the size an edge is rounded to.
        out.extend((0..=4).map(|step| {
            let t = step as f32 / 4.;
            std::array::from_fn(|k| from[k] * (1. - t) * (1. - t) + 2. * b[k] * t * (1. - t) + to[k] * t * t)
        }));
    }
    out.push(points[points.len() - 1]);
    out
}

/// `profile` (radius and height) turned round the upright axis. `ring`: it ends where it starts.
fn lathe(profile: &[[f32; 2]], around: usize, ring: bool) -> Geometry {
    let mut profile = profile.to_vec();
    profile.dedup_by(|a, b| (a[0] - b[0]).abs() + (a[1] - b[1]).abs() < 1e-6);
    let mut made = Geometry::default();
    if profile.len() < 2 {
        return made;
    }
    // Outward is to the right of a profile that goes round anticlockwise, seen with the axis left.
    let area: f32 = (0..profile.len()).map(|i| { let (p, q) = (profile[i], profile[(i + 1) % profile.len()]); p[0] * q[1] - q[0] * p[1] }).sum();
    if area < 0. {
        profile.reverse();
    }
    let spans = profile.len() - 1;
    let out: Vec<[f32; 2]> = profile.windows(2).map(|p| {
        let (r, y) = (p[1][0] - p[0][0], p[1][1] - p[0][1]);
        let long = r.hypot(y).max(1e-12);
        [y / long, -r / long]
    }).collect();
    let blend = |here: usize, other: Option<usize>| match other.map(|i| out[i]).filter(|n| n[0] * out[here][0] + n[1] * out[here][1] > CREASE) {
        Some(n) => {
            let sum = [n[0] + out[here][0], n[1] + out[here][1]];
            let long = sum[0].hypot(sum[1]).max(1e-12);
            [sum[0] / long, sum[1] / long]
        }
        None => out[here],
    };
    let turns: Vec<(f32, f32)> = (0..around).map(|i| (i as f32 / around as f32 * std::f32::consts::TAU).sin_cos()).collect();
    for span in 0..spans {
        let before = if span > 0 { Some(span - 1) } else { ring.then_some(spans - 1) };
        let after = if span + 1 < spans { Some(span + 1) } else { ring.then_some(0) };
        let from = made.at.len() as u32;
        for (p, n) in [(profile[span], blend(span, before)), (profile[span + 1], blend(span, after))] {
            for (sin, cos) in &turns {
                made.point([p[0] * sin, p[1], p[0] * cos], [n[0] * sin, n[1], n[0] * cos]);
            }
        }
        let count = around as u32;
        for i in 0..count {
            let next = (i + 1) % count;
            made.quad([from + i, from + next, from + count + next, from + count + i]);
        }
    }
    made
}

/// A box, its edges rounded to `round` in `steps` steps from the middle of an edge to its flat.
fn cuboid([w, h, d]: V3, round: f32, steps: usize) -> Geometry {
    let half = [w / 2., h / 2., d / 2.];
    let round = round.min(half[0]).min(half[1]).min(half[2]).max(0.);
    let mut made = Geometry::default();
    for axis in 0..3 {
        let (u, v) = ((axis + 1) % 3, (axis + 2) % 3);
        for side in [-1f32, 1.] {
            // Where the face is cut along each of its two directions.
            let cuts = |along: usize| -> Vec<f32> {
                let inner = half[along] - round;
                if round <= 0. {
                    return vec![-half[along], half[along]];
                }
                let low = (0..=steps).map(|i| -inner - round * ((1. - i as f32 / steps as f32) * std::f32::consts::FRAC_PI_4).tan());
                low.chain((0..=steps).map(|i| inner + round * (i as f32 / steps as f32 * std::f32::consts::FRAC_PI_4).tan())).collect()
            };
            let (across, up) = (cuts(u), cuts(v));
            let from = made.at.len() as u32;
            for y in &up {
                for x in &across {
                    let mut p = [0.; 3];
                    (p[axis], p[u], p[v]) = (side * half[axis], *x, *y);
                    let inner: V3 = std::array::from_fn(|k| p[k].clamp(round - half[k], half[k] - round));
                    let mut facing = [0.; 3];
                    facing[axis] = side;
                    if round > 0. {
                        facing = unit(sub(p, inner));
                        p = add(inner, mul(facing, round));
                    }
                    made.point([p[0], p[1] + half[1], p[2]], facing);
                }
            }
            let wide = across.len() as u32;
            for y in 0..up.len() as u32 - 1 {
                for x in 0..wide - 1 {
                    let i = from + y * wide + x;
                    made.quad([i, i + 1, i + wide + 1, i + wide]);
                }
            }
        }
    }
    made
}

/// A flat outline (x to the right, y up) cut out of a sheet.
fn extrude(outline: &[[f32; 2]], depth: f32) -> Geometry {
    let mut outline = outline.to_vec();
    outline.dedup_by(|a, b| (a[0] - b[0]).abs() + (a[1] - b[1]).abs() < 1e-6);
    while outline.len() > 1 && outline[0] == outline[outline.len() - 1] {
        outline.pop();
    }
    let mut made = Geometry::default();
    if outline.len() < 3 {
        return made;
    }
    let area: f32 = (0..outline.len()).map(|i| { let (p, q) = (outline[i], outline[(i + 1) % outline.len()]); p[0] * q[1] - q[0] * p[1] }).sum();
    if area < 0. {
        outline.reverse();
    }
    let faces = triangles(&outline);
    let half = depth / 2.;
    for (z, facing) in [(half, [0., 0., 1.]), (-half, [0., 0., -1.])] {
        made.flat(&outline.iter().map(|p| [p[0], p[1], z]).collect::<Vec<_>>(), facing, &faces);
    }
    let count = outline.len();
    let out: Vec<V3> = (0..count).map(|i| { let (p, q) = (outline[i], outline[(i + 1) % count]); unit([q[1] - p[1], p[0] - q[0], 0.]) }).collect();
    let blend = |here: usize, other: usize| if dot(out[here], out[other]) > CREASE { unit(add(out[here], out[other])) } else { out[here] };
    for i in 0..count {
        let (p, q) = (outline[i], outline[(i + 1) % count]);
        let (start, end) = (blend(i, (i + count - 1) % count), blend(i, (i + 1) % count));
        let corners = [made.point([p[0], p[1], half], start), made.point([q[0], q[1], half], end), made.point([q[0], q[1], -half], end), made.point([p[0], p[1], -half], start)];
        made.quad(corners);
    }
    made
}

/// An anticlockwise outline cut into triangles, ear by ear. One that crosses itself is cut as far
/// as it goes.
fn triangles(outline: &[[f32; 2]]) -> Vec<[usize; 3]> {
    let turn = |a: [f32; 2], b: [f32; 2], c: [f32; 2]| (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
    let mut left: Vec<usize> = (0..outline.len()).collect();
    let mut out = Vec::with_capacity(outline.len());
    let mut at = 0;
    let mut passed = 0;
    while left.len() > 3 {
        let count = left.len();
        let (i, j, k) = (left[(at + count - 1) % count], left[at % count], left[(at + 1) % count]);
        let (a, b, c) = (outline[i], outline[j], outline[k]);
        let convex = turn(a, b, c);
        let ear = convex > 0. && !left.iter().any(|p| {
            let q = outline[*p];
            *p != i && *p != j && *p != k && q != a && q != b && q != c && turn(a, b, q) >= 0. && turn(b, c, q) >= 0. && turn(c, a, q) >= 0.
        });
        if ear || convex == 0. || passed > count {
            if convex != 0. {
                out.push([i, j, k]);
            }
            left.remove(at % count);
            at = if at % count == 0 { 0 } else { at % count - 1 };
            passed = 0;
        } else {
            at = (at + 1) % count;
            passed += 1;
        }
    }
    if let [a, b, c] = left[..] {
        out.push([a, b, c]);
    }
    out
}

/// A round bar along `path`, flat at its ends.
fn pipe(path: &[V3], radius: f32, sides: usize) -> Geometry {
    let mut path = path.to_vec();
    path.dedup_by(|a, b| { let by = sub(*a, *b); dot(by, by) < 1e-12 });
    let mut made = Geometry::default();
    if path.len() < 2 {
        return made;
    }
    let count = path.len();
    let ways: Vec<V3> = path.windows(2).map(|p| unit(sub(p[1], p[0]))).collect();
    // A direction across the bar, carried along it so it does not twist.
    let mut across = {
        let way = ways[0];
        let other = if way[1].abs() < 0.9 { [0., 1., 0.] } else { [1., 0., 0.] };
        unit(cross(way, other))
    };
    let turns: Vec<(f32, f32)> = (0..sides).map(|i| (i as f32 / sides as f32 * std::f32::consts::TAU).sin_cos()).collect();
    let mut ring = 0;
    for i in 0..count {
        let (before, after) = (ways[i.saturating_sub(1)], ways[i.min(count - 2)]);
        let way = unit(add(before, after));
        across = unit(sub(across, mul(way, dot(across, way))));
        let other = cross(way, across);
        // At a bend the bar is cut across the middle of the turn, and is as thick on both sides.
        let half = dot(way, after).clamp(0.35, 1.);
        let bend = unit(sub(after, before));
        let bent = { let by = sub(after, before); dot(by, by) > 1e-9 };
        let from = made.at.len() as u32;
        for (sin, cos) in &turns {
            let facing = add(mul(across, *cos), mul(other, *sin));
            let mut off = mul(facing, radius);
            if bent {
                let along = dot(off, bend);
                off = add(off, mul(bend, along * (1. / half - 1.)));
            }
            made.point(add(path[i], off), facing);
        }
        if i > 0 {
            for k in 0..sides as u32 {
                let next = (k + 1) % sides as u32;
                made.quad([ring + k, ring + next, from + next, from + k]);
            }
        }
        ring = from;
        if i == 0 || i == count - 1 {
            let facing = if i == 0 { mul(ways[0], -1.) } else { ways[count - 2] };
            let rim: Vec<V3> = (0..sides).map(|k| made.at[from as usize + k]).collect();
            let faces: Vec<[usize; 3]> = (1..sides - 1).map(|k| [0, k, k + 1]).collect();
            made.flat(&rim, facing, &faces);
        }
    }
    made
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn made(value: serde_json::Value) -> Geometry {
        solid(&serde_json::from_value(value).unwrap(), 48)
    }

    /// The room inside a closed surface: negative for one that is inside out, and wrong for one
    /// with a hole in it.
    fn volume(g: &Geometry) -> f32 {
        g.corners.iter().map(|c| { let [a, b, c] = c.map(|i| g.at[i as usize]); dot(a, cross(b, c)) / 6. }).sum()
    }

    fn near(a: f32, b: f32, by: f32) {
        assert!((a - b).abs() <= by * b.abs(), "{a} is not near {b}");
    }

    #[test]
    fn each_solid_closes_round_the_room_it_should_hold() {
        let pi = std::f32::consts::PI;
        near(volume(&made(json!({"shape": "box", "size": [2, 3, 4]}))), 24., 1e-4);
        // Rounded: less than the box, more than its inner one.
        let soft = volume(&made(json!({"shape": "box", "size": [2, 3, 4], "round": 0.5})));
        assert!(soft > 21. && soft < 24., "{soft}");
        near(volume(&made(json!({"shape": "cylinder", "size": [2, 5, 2]}))), pi * 5., 0.01);
        near(volume(&made(json!({"shape": "cylinder", "size": [2, 5, 4]}))), pi * 10., 0.01);
        near(volume(&made(json!({"shape": "cone", "size": [2, 6, 2]}))), pi * 2., 0.01);
        near(volume(&made(json!({"shape": "sphere", "size": [2, 2, 2]}))), pi * 4. / 3., 0.02);
        // A ring: its section's area round its middle's length.
        near(volume(&made(json!({"shape": "ring", "size": [10, 2, 10]}))), pi * 2. * pi * 4., 0.06);
        near(volume(&made(json!({"shape": "lathe", "points": [[0, 4], [1, 4], [1, 0], [0, 0]]}))), pi * 4., 0.01);
        near(volume(&made(json!({"shape": "pipe", "tube": 2, "points": [[0, 0, 0], [0, 10, 0]]}))), pi * 10., 0.06);
        // An L, whichever way round it is written.
        for points in [json!([[0, 0], [3, 0], [3, 1], [1, 1], [1, 3], [0, 3]]), json!([[0, 3], [1, 3], [1, 1], [3, 1], [3, 0], [0, 0]])] {
            near(volume(&made(json!({"shape": "extrude", "depth": 2, "points": points}))), 10., 1e-3);
        }
    }

    #[test]
    fn a_solid_stands_on_its_place() {
        for shape in ["box", "cylinder", "cone", "sphere", "ring"] {
            let g = made(json!({"shape": shape, "size": [4, 2, 4]}));
            let (low, high) = g.at.iter().fold((f32::MAX, f32::MIN), |(low, high), p| (low.min(p[1]), high.max(p[1])));
            assert!(low.abs() < 1e-4 && (high - 2.).abs() < 1e-4, "{shape}: {low} to {high}");
        }
    }

    #[test]
    fn an_outline_that_crosses_itself_or_says_nothing_ends() {
        assert!(!made(json!({"shape": "extrude", "depth": 1, "points": [[0, 0], [2, 2], [2, 0], [0, 2]]})).corners.is_empty());
        assert!(made(json!({"shape": "extrude", "depth": 1, "points": [[0, 0], [0, 0], [0, 0]]})).corners.is_empty());
        assert!(made(json!({"shape": "pipe", "tube": 1, "points": [[1, 1, 1], [1, 1, 1]]})).corners.is_empty());
        assert!(made(json!({"shape": "lathe", "points": [[0, 0], [0, 0]]})).corners.is_empty());
    }
}
