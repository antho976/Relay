//! A beast's head: its own axes, what it is made of, where its eyes, lips and ears are, and how a
//! shape of its face moves each place.

use super::build::Plan;
use super::kinds::{Horn, Skull};
use crate::rig::grow::Form;
use crate::rig::human::body::Make;
use crate::rig::human::field::{smooth, Node, Part, Path, Press, Shape, What};
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};

pub const SHAPES: [&str; 7] = ["blink", "blink_l", "blink_r", "jaw_open", "snarl", "ears_back", "sniff"];

pub fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

#[derive(Debug, Clone)]
pub struct Head {
    pub of: Skull,
    pub at: V3,
    /// To the nose, and up from it; to its left is +x.
    pub ahead: V3,
    pub up: V3,
    pub long: f32,
    ears: f32,
    young: f32,
    muscle: f32,
    /// What is before its eyes is so many times as long as the kind's.
    muzzle: f32,
}

/// The value of a smooth line of (at, value) at `t`.
fn line(of: &[[f32; 2]], t: f32) -> f32 {
    if t <= of[0][0] { return of[0][1] }
    let n = of.len();
    if t >= of[n - 1][0] { return of[n - 1][1] }
    let k = of.windows(2).position(|w| t <= w[1][0]).unwrap_or(n - 2);
    smooth(n, &|i| of[i][0], &|i| of[i][1], k, t)
}

impl Head {
    pub fn new(p: &Plan) -> Head {
        let (s, c) = p.skull.down.to_radians().sin_cos();
        Head { of: p.skull, at: p.at("head"), ahead: [0., -c, -s], up: [0., -s, c], long: p.long, ears: p.ears, young: p.young, muscle: p.muscle, muzzle: p.muzzle }
    }

    /// A place of the kind's own head on this one, whose muzzle may be longer or shorter.
    fn far(&self, t: f32) -> f32 {
        let from = self.of.eye[0] + 0.03;
        t + (t - from).max(0.) * (self.muzzle - 1.)
    }

    fn near(&self, t: f32) -> f32 {
        let from = self.of.eye[0] + 0.03;
        if t > from { from + (t - from) / self.muzzle } else { t }
    }

    pub fn p(&self, x: f32, t: f32, u: f32) -> V3 {
        add(self.at, add([x * self.long, 0., 0.], add(mul(self.ahead, self.far(t) * self.long), mul(self.up, u * self.long))))
    }

    /// The same way that a place in the head goes, not turned by where it is.
    pub fn way(&self, x: f32, t: f32, u: f32) -> V3 {
        add([x, 0., 0.], add(mul(self.ahead, t), mul(self.up, u)))
    }

    /// (x, t, u) of a place, as the kind's own table has them.
    pub fn of_place(&self, p: V3) -> V3 {
        let d = sub(p, self.at);
        [d[0] / self.long, self.near(dot(d, self.ahead) / self.long), dot(d, self.up) / self.long]
    }

    pub fn hinge(&self) -> V3 {
        self.p(0., self.of.hinge[0], self.of.hinge[1])
    }

    /// How far out the skull's side is at a place along it and over its line.
    pub fn side(&self, t: f32, u: f32) -> f32 {
        let [top, bottom, half] = self.outline(t);
        let n = line(&self.of.rings.iter().map(|r| [r[0], r[4]]).collect::<Vec<_>>(), t);
        half * (1. - (u.abs() / if u > 0. { top } else { -bottom }).min(0.98).powf(n)).powf(1. / n)
    }

    /// In the skull as deep as its kind has it, however wide that is.
    pub fn eye(&self) -> V3 {
        let [t, u, deep] = self.of.eye;
        self.p(self.side(t, u) - deep * self.of.ball, t, u)
    }

    pub fn ball(&self) -> f32 {
        self.of.ball * self.long * (1. + 0.12 * self.young)
    }

    /// The eye's own axes: along its lids to the outer corner, over it, and the way it looks.
    pub fn eye_axes(&self) -> [V3; 3] {
        let [out, up, tilt] = self.of.looks.map(f32::to_radians);
        let look = unit(self.way(out.sin() * up.cos(), out.cos() * up.cos(), up.sin()));
        let side = unit(self.way(out.cos(), -out.sin(), 0.));
        let over = cross(side, look);
        let over = if dot(over, self.up) < 0. { mul(over, -1.) } else { over };
        let (s, c) = tilt.sin_cos();
        [add(mul(side, c), mul(over, s)), sub(mul(over, c), mul(side, s)), look]
    }

    /// A place seen from the eye: along the lids, over them, before the ball's middle; in metres.
    pub fn at_eye(&self, p: V3) -> V3 {
        let [a, b, c] = self.eye_axes();
        let d = sub([p[0].abs(), p[1], p[2]], self.eye());
        [dot(d, a), dot(d, b), dot(d, c)]
    }

    /// How far inside the opening between the lids a place is; below zero outside.
    pub fn in_eye(&self, p: V3) -> f32 {
        let q = self.at_eye(p);
        let r = self.ball();
        if q[2] < 0. { return -r }
        let [w, over, under] = self.of.lids.map(|x| x * r);
        // Two arcs that meet at the corners.
        let arc = |h: f32| { let big = (w * w + h * h) / (2. * h); (big, h - big) };
        let ((ra, ca), (rb, cb)) = (arc(over), arc(under));
        let d = |r: f32, c: f32, v: f32| r - (q[0] * q[0] + (v - c).powi(2)).sqrt();
        d(ra, ca, q[1]).min(d(rb, cb, -q[1]))
    }

    pub fn lips_at(&self, t: f32) -> f32 {
        line(self.of.lips, t)
    }

    pub fn corner(&self) -> f32 {
        self.of.lips[0][0]
    }

    pub fn front(&self) -> f32 {
        self.of.lips[self.of.lips.len() - 1][0]
    }

    /// The head's top, bottom and half its width at a place along it, in its own shares.
    pub fn outline(&self, t: f32) -> [f32; 3] {
        [1, 2, 3].map(|k| line(&self.of.rings.iter().map(|r| [r[0], r[k]]).collect::<Vec<_>>(), t))
    }

    pub fn ear_root(&self) -> V3 {
        let e = self.of.ear;
        self.p(e[2], e[0], e[1])
    }

    /// Along the ear, across it, and the way it opens.
    pub fn ear_axes(&self) -> [V3; 3] {
        let [out, back, open] = self.of.ear_way.map(f32::to_radians);
        // An ear stands up from the head as it is held, whichever way the nose points.
        let along = unit([out.sin(), back.sin(), out.cos() * back.cos()]);
        let face = [open.sin(), -open.cos(), 0.];
        let face = unit(sub(face, mul(along, dot(face, along))));
        [along, cross(along, face), face]
    }

    /// How far into its ear's hollow a place is: 1 inside, 0 on its back and off it.
    pub fn in_ear(&self, p: V3) -> f32 {
        if self.ear_long() <= 0. { return 0. }
        let [along, across, face] = self.ear_axes();
        let d = sub([p[0].abs(), p[1], p[2]], self.ear_root());
        let (a, x) = (dot(d, along) / self.ear_long(), dot(d, across) / (self.of.ear_size[1] * self.long * self.ears.sqrt()));
        ease((a + 0.02) / 0.32) * ease((1.15 - a) / 0.1) * ease((1.3 - x.abs()) / 0.3) * ease((dot(d, face) / self.long + 0.10) / 0.06)
    }

    /// How far in from the ear's edge a place in it is: 0 on the edge, 1 half way to its middle and deeper. At its bottom, where it
    /// goes over into the head, it has no edge.
    pub fn ear_deep(&self, p: V3) -> f32 {
        if self.ear_long() <= 0. { return 0. }
        let [along, across, _] = self.ear_axes();
        let d = sub([p[0].abs(), p[1], p[2]], self.ear_root());
        let a = (dot(d, along) / self.ear_long().max(1e-6)).clamp(0., 1.);
        let k = self.of.ear_shape.windows(2).find(|w| a <= w[1][0]).unwrap_or(&self.of.ear_shape[self.of.ear_shape.len() - 2..]);
        let r = k[0][1] + (k[1][1] - k[0][1]) * ((a - k[0][0]) / (k[1][0] - k[0][0]).max(1e-6)).clamp(0., 1.);
        let x = dot(d, across).abs() / (self.of.ear_size[1] * self.long * self.ears.sqrt());
        ((r - x) / 0.5).min((1. - a) / 0.30).min(((a - 0.08) / 0.20).max(0.62)).clamp(0., 1.)
    }

    /// Where the long pale hair stands that fills an ear: inside it, along both edges, most on the one toward the brow, and none by its tip.
    pub fn ear_tuft(&self, p: V3) -> f32 {
        let inside = self.in_ear(p);
        if inside <= 0. { return 0. }
        let [along, across, _] = self.ear_axes();
        let d = sub([p[0].abs(), p[1], p[2]], self.ear_root());
        let (a, x) = (dot(d, along) / self.ear_long(), dot(d, across));
        let inner = if x * across[0] < 0. { 1. } else { 0.70 };
        inside * inner * ease((0.56 - self.ear_deep(p)) / 0.24) * ease((0.86 - a) / 0.25) * ease((a - 0.10) / 0.10) * (1. - self.ear_rim(p).0)
    }

    /// How near the edge of an ear a place is, 1 on it, and the way out over that edge, a little ahead.
    pub fn ear_rim(&self, p: V3) -> (f32, V3) {
        if self.ear_long() <= 0. { return (0., [0.; 3]) }
        let [along, across, face] = self.ear_axes();
        let wide = self.of.ear_size[1] * self.long * self.ears.sqrt();
        let d = sub([p[0].abs(), p[1], p[2]], self.ear_root());
        let (a, x, f) = (dot(d, along) / self.ear_long(), dot(d, across) / wide, dot(d, face) / wide);
        if !(0.08..1.3).contains(&a) || x.abs() > 1.5 || f.abs() > 0.8 { return (0., [0.; 3]) }
        let k = self.of.ear_shape.windows(2).find(|w| a <= w[1][0]).unwrap_or(&self.of.ear_shape[self.of.ear_shape.len() - 2..]);
        let r = k[0][1] + (k[1][1] - k[0][1]) * ((a.min(1.) - k[0][0]) / (k[1][0] - k[0][0]).max(1e-6)).clamp(0., 1.);
        let edge = ((r - x.abs()) / 0.5).min((1. - a) / 0.30);
        let out = unit(add(add(mul(across, x / r.max(0.2)), mul(along, 0.30 + a)), mul(face, 0.35)));
        (ease(1.2 - edge.abs() / 0.20) * ease((a - 0.10) / 0.18) * ease((0.8 - f.abs()) / 0.3), [if p[0] < 0. { -out[0] } else { out[0] }, out[1], out[2]])
    }

    pub fn ear_long(&self) -> f32 {
        self.of.ear_size[0] * self.long * self.ears
    }

    /// How much a place goes with the jaw: all of the chin, none of the nose, half at the lips' corner.
    pub fn of_jaw(&self, p: V3) -> f32 {
        let q = self.of_place(p);
        let (corner, hinge) = (self.corner(), self.of.hinge[0]);
        let m = self.lips_at(q[1].max(corner));
        // Behind the corner the line goes on to the hinge.
        let m = if q[1] < corner { m + (self.of.hinge[1] - 0.02 - m) * ((corner - q[1]) / (corner - hinge)).clamp(0., 1.) } else { m };
        let under = m - q[2];
        let share = if q[1] > corner {
            let on = ease((q[1] - corner) / 0.14);
            // The cheek over the corner is drawn down with it, and less and less further on.
            if under > 0. { 0.5 + 0.5 * on.max(ease(under / 0.07)) } else { (0.5 - 0.5 * on) * ease(1. + under / 0.10) }
        } else { ease(0.5 + under / 0.16) };
        // The throat stays with the neck, and so does what hangs under the jaw but at the chin.
        let hangs = self.outline(q[1])[1] - q[2];
        let hangs = ease(1.2 - hangs / 0.22);
        share * ease((q[1] - hinge + 0.14) / 0.24) * (hangs + (1. - hangs) * ease((q[1] - 0.45) / 0.25))
    }

    /// Turned about the jaw's hinge, `a` more open.
    pub fn opened(&self, p: V3, a: f32) -> V3 {
        let h = self.hinge();
        let (s, c) = a.sin_cos();
        let d = sub(p, h);
        add(h, [d[0], d[1] * c - d[2] * s, d[1] * s + d[2] * c])
    }
}

/// The skull and the flesh on it.
pub fn skull(h: &Head, m: &mut Make) {
    let (k, l) = (h.of, h.long);
    m.part = Part::Head;
    let mut nodes: Vec<Node> = k.rings.iter().map(|r| {
        let brow = if r[0] < k.eye[0] { 1. + 0.10 * h.young } else { 1. };
        Node { at: h.p(0., r[0], 0.), r: [r[3] * l * brow, r[3] * l * brow, r[1] * l * brow, -r[2] * l], square: r[4] }
    }).collect();
    // Its back runs out thin inside the neck: a skull that ends blunt there is a collar behind the ears.
    let first = nodes[0];
    if k.fang > 0.01 && k.ear_size[0] > 0. { nodes.splice(0..0, [(-0.30, 0.42), (-0.14, 0.80)].map(|(t, k)| Node { at: h.p(0., t, -0.02), r: first.r.map(|r| r * k), square: first.square })); }
    m.put(Shape::Path(Box::new(Path::new(&nodes, h.up, [0.05 * l, 0.028 * l]))), What::Join(0.16 * l), false);
    let turn = [[1., 0., 0.], h.ahead, h.up];
    for q in k.lumps {
        let how = q[6] * l * if q[6] > 0. { 0.7 + 0.3 * h.muscle } else { 1. };
        m.put(Shape::Lump(Form::Egg { at: h.p(q[2], q[0], q[1]), r: [q[5] * l, q[3] * l, q[4] * l], turn }), What::Raise(how), true);
    }
}

/// What its fur does not lie over: its eyes' hollows, nose, lips and ears.
pub fn pieces(h: &Head, horns: &[Horn], much: f32, m: &mut Make) {
    let (k, l) = (h.of, h.long);
    let turn = [[1., 0., 0.], h.ahead, h.up];
    m.part = Part::Head;
    // ---- the eye in its hollow, under its brow
    let (eye, r) = (h.eye(), h.ball());
    let axes = h.eye_axes();
    // One that hunts looks from under its brow.
    let fierce = if k.fang > 0.09 { 0.55 } else { (k.fang / 0.075).min(1.) };
    m.put(Shape::Lump(Form::Egg { at: add(eye, mul(axes[2], r * 0.6)), r: [r * 2.3, r * 1.7, r * 1.6], turn: axes }), What::Raise(-(0.18 + 0.12 * fierce) * r), true);
    m.put(Shape::Lump(Form::Egg { at: eye, r: [r * 1.14; 3], turn: axes }), What::Join(0.8 * r), true);
    m.put(Shape::Lump(Form::Egg { at: add(eye, add(mul(axes[1], r * 1.15), mul(axes[2], r * 0.5))), r: [r * 2.7, r * 1.15, r * 1.6], turn: axes }), What::Raise(if k.ear_size[0] > 0. { 0.10 + 0.16 * fierce } else { 0.08 + 0.09 * fierce } * r), true);
    // Its lids are thick: a rim round the opening, the crease of the upper one over it, and the fold of skin that hangs above that.
    let of = h.clone();
    let lids = Press(std::sync::Arc::new(move |p| {
        let (q, r) = (of.at_eye(p), of.ball());
        if q[2] < 0. { return 0. }
        let d = -of.in_eye(p) / r;
        let bell = |at: f32, w: f32| (-((d - at) / w).powi(2)).exp();
        let over = ease(q[1] / (0.5 * r) + 0.5);
        // Small eyes have thin lids, and what grazes has smooth ones.
        r * if of.of.ball < 0.045 { 0.6 } else if of.of.fang <= 0.01 { 0.35 } else { 1. } * (0.055 * bell(0.12, 0.17) - (0.030 + 0.050 * over) * bell(0.50, 0.15) + 0.08 * over * bell(0.88, 0.24))
    }));
    // A scaled one's lids are drawn tight, and have none of it.
    if k.ear_size[0] > 0. {
        m.put(Shape::Lump(Form::Egg { at: add(eye, mul(axes[2], r * 0.7)), r: [r * 2.3, r * 2.1, r * 1.6], turn: axes }), What::Press(lids), true);
        // The skin runs in to the inner corner in a furrow, toward the nose.
        let [w, ..] = k.lids.map(|x| x * r);
        let at = |along: f32, up: f32| add(eye, add(mul(axes[0], -w * along), add(mul(axes[1], up * r), mul(axes[2], r * 0.75))));
        m.put(Shape::Lump(Form::Bar { a: at(0.95, -0.02), b: at(1.55, -0.30), ra: 0.20 * r, rb: 0.10 * r }), What::Raise(-0.085 * r), true);
    }
    // Between the brows of a dog's kind the skull is filled: seen aslant the far eye is no knob beside a hollow.
    if k.fang > 0.01 && k.fang <= 0.09 { m.put(Shape::Lump(Form::Egg { at: add([0., eye[1], eye[2]], mul(h.up, 0.75 * r)), r: [eye[0].abs() * 1.05, r * 2.6, r * 1.5], turn }), What::Raise(0.38 * r), false) }
    // ---- the nose
    let [nt, nu, nw, nh] = k.nose;
    if nh > 0.9 * nw && k.fang > 0. {
        // A pig's is a disc of gristle, flat before, that stands out all round.
        let node = |t: f32, r: f32, u: f32| Node { at: h.p(0., t, u), r: [nw * r * l, nw * r * l, nh * r * l, nh * r * l], square: 2.2 };
        m.put(Shape::Path(Box::new(Path::new(&[node(nt - 0.055, 0.86, nu - 0.01), node(nt - 0.010, 1.10, nu), node(nt + 0.012, 1.08, nu)], h.up, [0.03 * l, 0.012 * l]))), What::Join(0.014 * l), false);
    } else if k.ear_size[0] <= 0. {
        m.put(Shape::Lump(Form::Egg { at: h.p(0., nt, nu), r: [nw * l, 0.040 * l, nh * l], turn }), What::Join(0.012 * l), false);
    } else {
        // It grows out of the muzzle: as wide and as high where it leaves the skin as the skin is there, blunt before, and narrower toward the lip.
        let node = |t: f32, w: f32, over: f32, under: f32, u: f32| Node { at: h.p(0., t, u), r: [nw * w * l, nw * w * l, nh * over * l, nh * under * l], square: 2.5 };
        m.put(Shape::Path(Box::new(Path::new(&[node(nt - 0.085, 0.86, 0.70, 0.7, nu), node(nt - 0.030, 0.98, 0.96, 0.95, nu), node(nt + 0.006, 1.00, 0.98, 1.0, nu), node(nt + 0.032, 0.95, 0.76, 0.96, nu - 0.10 * nh)], h.up, [0.02 * l, 0.020 * l]))), What::Join(0.020 * l), false);
    }
    let [t, u, x, s] = k.nostril;
    if s > 0. {
        // A comma: the wing of the nose over it, a hole ahead, and its tail out, down and back round the side.
        m.put(Shape::Lump(Form::Egg { at: h.p(x + s * 0.9, t - s * 0.9, u + s * 0.9), r: [s * 2.1 * l, s * 2.0 * l, s * 1.3 * l], turn }), What::Raise(s * 0.26 * l), true);
        m.put(Shape::Lump(Form::Egg { at: h.p(x, t, u), r: [s * 0.86 * l, s * 1.7 * l, s * 1.02 * l], turn }), What::Take(0.004 * l), true);
        let turns = [(h.p(x + s * 0.35, t - s * 0.2, u - s * 0.45), s * 0.62), (h.p(x + s * 1.45, t - s * 1.0, u - s * 0.75), s * 0.54), (h.p(nw * 1.04, t - s * 3.0, u - s * 0.20), s * 0.36)];
        for w in turns.windows(2) { m.put(Shape::Lump(Form::Bar { a: w[0].0, b: w[1].0, ra: w[0].1 * l, rb: w[1].1 * l }), What::Take(0.002 * l), true) }
        // The groove from between them down to the lip.
        m.put(Shape::Lump(Form::Bar { a: h.p(0., nt + 0.046, nu + 0.2 * nh), b: h.p(0., h.front() + 0.016, h.lips_at(1.)), ra: 0.0062 * l, rb: 0.0068 * l }), What::Take(0.004 * l), false);
    }
    // ---- a crease along the lips, and the lips' edges beside it
    let of = h.clone();
    let mid = h.p(0., (h.corner() + h.front()) / 2., h.lips_at(0.7));
    let press = Press(std::sync::Arc::new(move |p| {
        let q = of.of_place(p);
        let on = ease((q[1] - of.corner() + 0.05) / 0.06);
        let d = (q[2] - of.lips_at(q[1])) / 0.020;
        // The lower lip lies a little inside the upper.
        on * of.long * (0.0035 * (-(d.abs() - 1.).powi(2) * 3.).exp() - 0.0060 * (-d * d * 2.5).exp() - 0.008 * ease(-d / 1.5) * ease(1.3 + d / 4.5))
    }));
    // The lower jaw ends a little behind the upper, its chin round.
    let of = h.clone();
    // A great cat's chin is as far ahead as its lip, a wolf's is not.
    let back = if k.fang > 0.09 { 0.020 } else if k.fang > 0.077 { 0.026 } else if k.fang > 0.01 { 0.050 } else { 0.018 };
    let chin = Press(std::sync::Arc::new(move |p| {
        let q = of.of_place(p);
        let under = of.lips_at(q[1].min(1.)) - q[2];
        -back * of.long * ease((q[1] - of.front() + 0.14) / 0.16) * ease(under / 0.13)
    }));
    m.put(Shape::Lump(Form::Egg { at: h.p(0., h.front() - 0.03, h.lips_at(1.) - 0.10), r: [0.25 * l, 0.16 * l, 0.16 * l], turn }), What::Press(chin), false);
    let half = (h.front() - h.corner()) * h.muzzle * 0.5 + 0.10;
    m.put(Shape::Lump(Form::Egg { at: mid, r: [0.25 * l, half * l, 0.12 * l], turn }), What::Press(press), false);
    // ---- the bone a horn grows from, under the skin: it swells round the root
    for x in horns.iter().filter(|_| much > 0.) {
        let (at, r) = (h.p(x.root[2], x.root[0], x.root[1]), x.thick * l * much.sqrt());
        let way = unit(h.way(x.way[0], x.way[1], x.way[2]));
        m.put(Shape::Lump(Form::Bar { a: sub(at, mul(way, 0.8 * r)), b: add(at, mul(way, 0.75 * r)), ra: 1.42 * r, rb: 1.08 * r }), What::Join(0.8 * r), x.root[2] > 1e-4);
    }
    if k.ear_size[0] <= 0. { return }
    // ---- ears: a leaf, hollow toward where it opens
    m.part = Part::Ear;
    let (root, long, wide) = (h.ear_root(), h.ear_long(), k.ear_size[1] * l * h.ears.sqrt());
    let [along, _, face] = h.ear_axes();
    let leaf = |from: f32, to: f32, w: f32, before: f32, behind: f32, square: f32| -> Vec<Node> {
        k.ear_shape.iter().map(|e| {
            let t = from + e[0] * (to - from);
            // It bends a little back, then ahead at its tip.
            let bow = -(t * std::f32::consts::PI).sin() * 0.05 * long;
            let r = e[1] * wide * w;
            Node { at: add(root, add(mul(along, long * t), mul(face, bow))), r: [r, r, r * before, r * behind], square }
        }).collect()
    };
    m.put(Shape::Path(Box::new(Path::new(&leaf(-0.10, 0.985, 1., 0.30, 0.55, 3.), face, [0.02 * l, 0.012 * l]))), What::Join(0.03 * l), true);
    // A slender tip is whole.
    let top = 0.93 - 0.55 * (0.35 - k.ear_shape.last().map_or(0.35, |e| e[1])).max(0.);
    // It begins as softly as the ear is long: further down it would cut a short one off at its root.
    // Its two edges run together toward the root, where the hollow comes out to the skin: no bowl with a lip.
    let mut hollow = leaf(0.14, top, 0.82, 0.9, 0.36, 2.4);
    for (n, e) in hollow.iter_mut().zip(k.ear_shape) {
        let low = 1. - ease(e[0] / 0.42);
        n.at = add(n.at, mul(face, 0.42 * wide * low));
        n.r = n.r.map(|r| r * (1. - 0.42 * low));
    }
    m.put(Shape::Path(Box::new(Path::new(&hollow, face, [(0.27 * h.ear_long()).clamp(0.02 * l, 0.075 * l), 0.004 * l]))), What::Take(0.020 * l), true);
}

/// How a shape of the face moves a place. `lid`: for a point on a lid's edge, the place it goes with.
/// `jaw`: how much it goes with the jaw; `side`: whether a shape of one side alone moves it.
pub fn moved(h: &Head, name: &str, p: V3, lid: Option<V3>, jaw: f32, ear: f32) -> V3 {
    let none = [0.; 3];
    let q = [p[0].abs(), p[1], p[2]];
    let back = |d: V3| if p[0] < 0. { [-d[0], d[1], d[2]] } else { d };
    let l = h.long;
    match name {
        "jaw_open" => sub(h.opened(p, 0.52 * jaw), p),
        "blink" | "blink_l" | "blink_r" => {
            if name == "blink_l" && p[0] < 0. || name == "blink_r" && p[0] > 0. { return none }
            let r = h.ball();
            let at = lid.map_or(q, |v| [v[0].abs(), v[1], v[2]]);
            let e = h.at_eye(at);
            let [w, over, under] = h.of.lids.map(|x| x * r);
            let across = (1. - (e[0] / (w * 1.25)).powi(2)).max(0.);
            if across <= 0. || e[2] < -0.3 * r { return none }
            // Its lids meet a little under the middle; the upper does most of it, round the ball.
            let meet = -under * 0.55 * across;
            let edge = if e[1] > meet { over * across.powf(0.8) } else { -under * across.powf(0.8) };
            let past = if e[1] > meet { e[1] - edge } else { edge - e[1] }.max(0.);
            let share = ease(1. - past / (0.85 * r)) * ease(across * 3.);
            let to = (meet - edge) * share;
            let [_, up, look] = h.eye_axes();
            // Over the ball, not through it.
            let (was, now) = (e[1], e[1] + to);
            let deep = |v: f32| ((1.10 * r).powi(2) - v * v - (e[0] * 0.8).powi(2)).max(0.).sqrt();
            back(add(mul(up, to), mul(look, ((deep(now) - deep(was)) * share).max(-0.1 * r))))
        }
        "ears_back" => {
            if ear <= 0. { return none }
            // Turned back and down about its root.
            let root = h.ear_root();
            let [along, side, face] = h.ear_axes();
            let d = sub(q, root);
            let turn = |d: V3, axis: V3, a: f32| { let (s, c) = a.sin_cos(); add(add(mul(d, c), mul(cross(axis, d), s)), mul(axis, dot(axis, d) * (1. - c))) };
            let way = if cross(side, along)[1] > 0. { 1. } else { -1. };
            let _ = face;
            let e = turn(turn(d, along, 0.72 * ear), side, 0.78 * way * ear);
            // Drawn out of the head a little as it folds, or its back edge sinks into the skull.
            back(add(sub(e, d), mul(along, 0.018 * l * ear)))
        }
        "snarl" | "sniff" => {
            let s = h.of_place(q);
            let (t, u) = (s[1], s[2]);
            let m = h.lips_at(t.max(h.corner()));
            let lift = if name == "snarl" { 1. } else { 0.25 };
            // The upper lip drawn up off the teeth, most over the fang; the nose drawn up and wrinkled.
            let over = u - m;
            let lip = if over > -0.006 && jaw < 0.45 { ease((t - h.corner()) / 0.15) * ease(1. - over / 0.075) * ease(s[0] / 0.035) } else { 0. };
            let nose = ease((t - 0.60) / 0.25) * ease((u + 0.03) / 0.05);
            // A few folds, no two alike, that run down from the bridge of the nose and ahead.
            let w = 64. * (t + 0.55 * s[0].abs() - 0.20 * u);
            let fold = (0.75 * w.sin() + 0.35 * (1.7 * w + 1.).sin()) * ease((t - 0.52) / 0.08) * ease((0.86 - t) / 0.08) * ease((u - 0.0) / 0.04) * if name == "snarl" { 0.006 } else { 0.002 };
            let d = h.way(0.010 * lip * lift, -0.012 * nose * lift, 0.052 * lip * lift + 0.010 * nose * lift + fold);
            // The brows come down over the eye.
            let e = h.at_eye(q);
            let r = h.ball();
            let brow = if name == "snarl" { ease(1. - ((e[0] / (2.2 * r)).powi(2) + ((e[1] - 1.1 * r) / (1.1 * r)).powi(2)).sqrt()) } else { 0. };
            back(mul(add(d, h.way(-0.006 * brow, 0.004 * brow, -0.016 * brow)), l))
        }
        _ => none,
    }
}

/// How far a place is up the ear, from its root to its tip.
pub fn up_ear(h: &Head, p: V3) -> f32 {
    dot(sub([p[0].abs(), p[1], p[2]], h.ear_root()), h.ear_axes()[0]) / h.ear_long()
}

