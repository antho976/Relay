//! The bench a gun is put together on. Everything here is in millimetres with the muzzle along +X, the left side at
//! +Y and up at +Z; [`Bench::done`] takes it to metres and turns it to look along -Y, as all this tool makes does.

use crate::recipe::{Shape, Solid};
use relay_mesh::math::Xf;
use std::f64::consts::{PI, TAU};

pub type P = [f64; 2];
pub type Q = [f64; 3];
pub const MM: f64 = 0.001;

/// From the bench to the model: the muzzle to -Y, the left side to +X.
const OUT: Xf = Xf([[0., 1., 0., 0.], [-1., 0., 0., 0.], [0., 0., 1., 0.]]);

/// How finely it is made: how far a round may stand off its circle, steps in a rounded edge, points round a loft, the most a
/// corner of an outline turns in one step (degrees), and how far that may stand off.
#[derive(Clone, Copy)]
pub struct Fine { pub off: f64, pub seg: u32, pub loft: usize, pub turn: f64, pub arc: f64 }

impl Fine {
    pub fn of(detail: &str) -> Fine {
        match detail {
            "low" => Fine { off: 0.22, seg: 1, loft: 14, turn: 34., arc: 0.22 },
            "high" => Fine { off: 0.022, seg: 3, loft: 48, turn: 8., arc: 0.022 },
            _ => Fine { off: 0.09, seg: 1, loft: 28, turn: 12., arc: 0.075 },
        }
    }
}

/// A solid of one stuff that goes with one moving part; `used`: how much hands and holsters rub it, 0 to 1.
/// `of`: which part of a gun that comes apart it is of (`gun_mix.rs`).
pub struct Piece { pub bone: &'static str, pub mat: &'static str, pub shape: Shape, pub used: f32, pub of: &'static str }
/// Something that moves for itself, about `at`.
pub struct Joint { pub name: &'static str, pub parent: &'static str, pub at: Q, pub of: &'static str }
/// A place with a name: where a hand goes, or something is fixed. `rot`: degrees as the tool's own.
pub struct Point { pub name: &'static str, pub bone: &'static str, pub at: Q, pub rot: Q, pub of: &'static str }

pub struct Bench {
    pub fine: Fine,
    pub pieces: Vec<Piece>,
    pub joints: Vec<Joint>,
    pub points: Vec<Point>,
    /// Boxes for what a game bumps into: middle, size, lean about Y in degrees.
    pub boxes: Vec<(Q, Q, f64)>,
    /// How far what the hand closes on leans back from upright, in degrees.
    pub lean: f64,
    /// Whether it is laid out to come apart: what one gun has grown together is then parts that meet at a joint.
    pub apart: bool,
    /// Which part what is put on it now is of, and which each box is of.
    pub of: &'static str,
    pub boxed: Vec<&'static str>,
}

/// A side one looks along: what a turned or a flat thing's own z becomes.
#[derive(Clone, Copy, PartialEq)]
pub enum To { Ahead, Back, Left, Right, Up, Down }

impl To {
    fn turn(self) -> Xf {
        let m = |r: [[f64; 3]; 3]| Xf(r.map(|r| [r[0], r[1], r[2], 0.]));
        match self {
            To::Ahead => m([[0., 0., 1.], [1., 0., 0.], [0., 1., 0.]]),
            To::Back => m([[0., 0., -1.], [-1., 0., 0.], [0., 1., 0.]]),
            To::Left => m([[-1., 0., 0.], [0., 0., 1.], [0., 1., 0.]]),
            To::Right => m([[1., 0., 0.], [0., 0., -1.], [0., 1., 0.]]),
            To::Up => Xf::IDENTITY,
            To::Down => m([[1., 0., 0.], [0., -1., 0.], [0., 0., -1.]]),
        }
    }
}

pub fn moved(of: Shape, xf: Xf) -> Shape { Shape::Solid(Box::new(Solid::Moved { of, xf })) }
/// Moved by so many millimetres.
pub fn shift(of: Shape, at: Q) -> Shape { moved(of, Xf::translate(at.map(|x| x * MM))) }
/// Turned about a place: degrees about `axis` (0 the barrel's, 1 across, 2 up).
pub fn swung(of: Shape, about: Q, axis: usize, by: f64) -> Shape {
    let c = about.map(|x| x * MM);
    moved(of, Xf::translate(c).then_after(&Xf::rotate(axis, by)).then_after(&Xf::translate(c.map(|x| -x))))
}
/// The same on the other side.
pub fn other(of: Shape) -> Shape { moved(of, Xf::scale([1., -1., 1.])) }
fn mix(of: Shape, how: &str, with: Vec<Shape>) -> Shape { if with.is_empty() { of } else { Shape::Solid(Box::new(Solid::Mix { of, how: how.into(), with })) } }
pub fn cut(of: Shape, with: Vec<Shape>) -> Shape { mix(of, "cut", with) }
pub fn join(of: Shape, with: Vec<Shape>) -> Shape { mix(of, "join", with) }
pub fn keep(of: Shape, with: Shape) -> Shape { mix(of, "keep", vec![with]) }
/// Its outward edges eased by `r`, those inside `within` alone when it is said.
pub fn eased(of: Shape, r: f64, seg: u32, within: Option<[Q; 2]>) -> Shape {
    Shape::Solid(Box::new(Solid::Bevel { of, r: r * MM, seg, sharp: 40., within: within.map(|w| w.map(|p| p.map(|x| x * MM))) }))
}

/// One ring of a loft: its middle, half its length along a way in the side view leaned by `lean` degrees from ahead
/// (90: up), half its breadth, how square it is (2 is round, 6 nearly a box), and how much broader its far end is.
#[derive(Clone, Copy)]
pub struct Ring { pub at: Q, pub long: f64, pub wide: f64, pub square: f64, pub lean: f64, pub egg: f64 }

pub fn ring(at: P, long: f64, wide: f64, square: f64, lean: f64) -> Ring { Ring { at: [at[0], 0., at[1]], long, wide, square, lean, egg: 0. } }

impl Ring {
    pub fn egg(self, egg: f64) -> Ring { Ring { egg, ..self } }
    /// The same stood out by so much all round.
    pub fn out(self, by: f64) -> Ring { Ring { long: self.long + by, wide: self.wide + by, ..self } }
    fn points(&self, n: usize) -> Vec<Q> {
        let (s, c) = self.lean.to_radians().sin_cos();
        (0..n).map(|i| {
            let (b, a) = (i as f64 / n as f64 * TAU).sin_cos();
            let r = (a.abs().powf(self.square) + b.abs().powf(self.square)).powf(-1. / self.square);
            let (u, v) = (a * r * self.long, b * r * self.wide * (1. + self.egg * a * r));
            [(self.at[0] + u * c) * MM, (self.at[1] + v) * MM, (self.at[2] + u * s) * MM]
        }).collect()
    }
}

/// Rings between those said, drawn smoothly through them: `per` from one to the next.
pub fn through(r: &[Ring], per: usize) -> Vec<Ring> {
    let v = |r: &Ring| [r.at[0], r.at[1], r.at[2], r.long, r.wide, r.square, r.lean, r.egg];
    let n = r.len();
    let mut out = Vec::new();
    for i in 0..n - 1 {
        let (a, b, c, d) = (v(&r[i.saturating_sub(1)]), v(&r[i]), v(&r[i + 1]), v(&r[(i + 2).min(n - 1)]));
        for k in 0..per {
            let t = k as f64 / per as f64;
            let o: [f64; 8] = std::array::from_fn(|x| b[x] + 0.5 * t * (c[x] - a[x] + t * (2. * a[x] - 5. * b[x] + 4. * c[x] - d[x] + t * (3. * (b[x] - c[x]) + d[x] - a[x]))));
            out.push(Ring { at: [o[0], o[1], o[2]], long: o[3], wide: o[4], square: o[5].max(1.6), lean: o[6], egg: o[7] });
        }
    }
    out.push(r[n - 1]);
    out
}

pub fn dot(a: P, b: P) -> f64 { a[0] * b[0] + a[1] * b[1] }

/// Boxes about a middle, as an outline.
pub fn rect(x0: f64, z0: f64, x1: f64, z1: f64, r: f64) -> Vec<Q> { vec![[x0, z0, r], [x1, z0, r], [x1, z1, r], [x0, z1, r]] }

impl Bench {
    pub fn new(detail: &str) -> Bench { Bench { fine: Fine::of(detail), pieces: Vec::new(), joints: Vec::new(), points: Vec::new(), boxes: Vec::new(), lean: 17., apart: false, of: "body", boxed: Vec::new() } }

    /// A bench for what is small or half hidden: its corners turn in fewer steps.
    pub fn plain(&self) -> Bench { Bench { fine: Fine { turn: self.fine.turn.max(if self.fine.seg > 1 { 12. } else { 22. }), arc: self.fine.arc.max(if self.fine.seg > 1 { 0.03 } else { 0.14 }), ..self.fine }, ..Bench::new("game") } }

    /// How many sides something round has.
    pub fn sides(&self, r: f64) -> u32 {
        let n = PI / (1. - (self.fine.off / r.max(0.4)).min(0.5)).acos();
        ((n / 4.).ceil() as u32 * 4).clamp(if self.fine.seg > 1 { 12 } else { 8 }, 128)
    }

    /// An outline through corners (x, z, r), each turned with a radius `r`.
    pub fn trace(&self, l: &[Q]) -> Vec<P> { self.traced(l, 0., false) }

    /// The same for a rim that is then eased by `bev`: a corner that easing would turn inside out is made rounder, or stays
    /// one where there is no room for that. `hole`: the solid is outside.
    fn traced(&self, l: &[Q], bev: f64, hole: bool) -> Vec<P> {
        let n = l.len();
        let area: f64 = (0..n).map(|i| { let (a, b) = (l[i], l[(i + 1) % n]); a[0] * b[1] - b[0] * a[1] }).sum();
        let mut out: Vec<P> = Vec::new();
        for i in 0..n {
            let (a, b, c) = (l[(i + n - 1) % n], l[i], l[(i + 1) % n]);
            let to = |p: Q| { let d = [p[0] - b[0], p[1] - b[1]]; let k = d[0].hypot(d[1]).max(1e-9); ([d[0] / k, d[1] / k], k) };
            let ((u, lu), (v, lv)) = (to(a), to(c));
            let open = dot(u, v).clamp(-1., 1.).acos();
            if b[2] <= 0. || !(0.02..PI - 0.02).contains(&open) { out.push([b[0], b[1]]); continue }
            let stands = ((b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]) > 0.) == (area > 0.);
            let least = if stands != hole { bev * 1.3 } else { 0. };
            let back = (b[2].max(least * 1.02) / (open / 2.).tan()).min(lu * 0.47).min(lv * 0.47);
            let r = back * (open / 2.).tan();
            if r < least { out.push([b[0], b[1]]); continue }
            let m = { let m = [u[0] + v[0], u[1] + v[1]]; let k = m[0].hypot(m[1]); [m[0] / k, m[1] / k] };
            let far = r / (open / 2.).sin();
            let o = [b[0] + m[0] * far, b[1] + m[1] * far];
            let (p, q) = ([b[0] + u[0] * back - o[0], b[1] + u[1] * back - o[1]], [b[0] + v[0] * back - o[0], b[1] + v[1] * back - o[1]]);
            let turn = PI - open;
            // No finer than a round of that size needs, nor than its own turn does.
            let most = (turn / (2. * (1. - (self.fine.arc / r).min(0.5)).acos())).ceil().max(1.);
            let k = most.min((turn.to_degrees() / self.fine.turn).ceil()).max(1.) as usize;
            let way = if p[0] * q[1] - p[1] * q[0] > 0. { 1. } else { -1. };
            for j in 0..=k {
                let (s, c) = (way * turn * j as f64 / k as f64).sin_cos();
                out.push([o[0] + p[0] * c - p[1] * s, o[1] + p[0] * s + p[1] * c]);
            }
        }
        out
    }

    fn sheet(&self, l: &[Q], holes: &[Vec<Q>], t: f64, bev: f64) -> Shape {
        let m = |l: &[Q], hole: bool| -> Vec<P> { self.traced(l, bev, hole).iter().map(|p| p.map(|x| x * MM)).collect() };
        Shape::Sheet { outer: m(l, false), holes: holes.iter().map(|h| m(h, true)).collect(), t: t * MM, bev: bev * MM, seg: if bev >= 1.8 { self.fine.seg + 1 } else { self.fine.seg } }
    }

    /// Milled from the side: an outline of corners (x, z, r) with holes, from `y[0]` to `y[1]`, its rims eased.
    pub fn mill(&self, l: &[Q], holes: &[Vec<Q>], y: P, bev: f64) -> Shape {
        moved(self.sheet(l, holes, y[1] - y[0], bev), Xf([[1., 0., 0., 0.], [0., 0., -1., y[1] * MM], [0., 1., 0., 0.]]))
    }

    /// An outline seen from the side, from `y[0]` out to `y[1]`, drawn in by `slant` for each millimetre it comes out.
    pub fn drafted(&self, l: &[P], y: P, slant: f64) -> Shape {
        let area: f64 = (0..l.len()).map(|i| { let (a, b) = (l[i], l[(i + 1) % l.len()]); a[0] * b[1] - b[0] * a[1] }).sum();
        let by = (y[1] - y[0]).abs() * slant * area.signum();
        let n = l.len();
        let left = |a: P, b: P| { let d = [b[0] - a[0], b[1] - a[1]]; let k = d[0].hypot(d[1]).max(1e-9); [-d[1] / k, d[0] / k] };
        let small: Vec<P> = (0..n).map(|i| { let (u, v) = (left(l[(i + n - 1) % n], l[i]), left(l[i], l[(i + 1) % n])); let k = (1. + dot(u, v)).max(0.3); [l[i][0] + (u[0] + v[0]) * by / k, l[i][1] + (u[1] + v[1]) * by / k] }).collect();
        let at = |l: &[P], y: f64| -> Vec<Q> { l.iter().map(|p| [p[0] * MM, y * MM, p[1] * MM]).collect() };
        Shape::Loft { loops: vec![at(l, y[0]), at(&small, y[1])], cap: [true, true], wear: Vec::new() }
    }

    /// Drawn along the barrel: a section of corners (y, z, r) from `x[0]` to `x[1]`, its two ends eased.
    pub fn drawn(&self, l: &[Q], holes: &[Vec<Q>], x: P, bev: f64) -> Shape {
        moved(self.sheet(l, holes, x[1] - x[0], bev), Xf([[0., 0., 1., x[0] * MM], [1., 0., 0., 0.], [0., 1., 0., 0.]]))
    }

    /// Cut from above: an outline of corners (x, y, r) from `z[0]` to `z[1]`.
    pub fn flat(&self, l: &[Q], holes: &[Vec<Q>], z: P, bev: f64) -> Shape { moved(self.sheet(l, holes, z[1] - z[0], bev), Xf::translate([0., 0., z[0] * MM])) }

    /// A box by two corners.
    pub fn block(&self, a: Q, b: Q, bev: f64) -> Shape {
        let size: Q = std::array::from_fn(|k| (b[k] - a[k]).abs() * MM);
        let r = (bev * MM).min(size.iter().fold(f64::MAX, |m, s| m.min(*s)) * 0.45);
        shift(Shape::Box { size, bev: r, seg: if self.fine.seg > 1 || bev >= 1.8 { 4 } else { 2 } }, std::array::from_fn(|k| (a[k] + b[k]) / 2.))
    }

    /// Turned on a lathe: outline (r, how far along) from a place, looking `to` a side.
    pub fn turned(&self, prof: &[P], at: Q, to: To) -> Shape {
        let r = prof.iter().fold(0f64, |m, p| m.max(p[0]));
        self.turned_by(prof, at, to, self.sides(r))
    }

    pub fn turned_by(&self, prof: &[P], at: Q, to: To, seg: u32) -> Shape {
        moved(Shape::Lathe { prof: prof.iter().map(|p| p.map(|x| x * MM)).collect(), seg, rim: Vec::new(), inside: false }, Xf::translate(at.map(|x| x * MM)).then_after(&to.turn()))
    }

    /// A round bar, its ends eased.
    pub fn rod(&self, at: Q, to: To, r: f64, long: f64, ease: f64) -> Shape { self.turned(&[[0., 0.], [r - ease, 0.], [r, ease], [r, long - ease], [r - ease, long], [0., long]], at, to) }

    /// A round thing with teeth for the fingers: `n` of them, `deep`.
    pub fn knurl(&self, at: Q, to: To, r: f64, long: f64, n: usize, deep: f64) -> Shape {
        let l: Vec<P> = (0..n * 4).map(|i| { let (s, c) = ((i / 4) as f64 * TAU / n as f64 + [0., 0.18, 0.5, 0.68][i % 4] * TAU / n as f64).sin_cos(); let r = (if i % 4 < 2 { r } else { r - deep }) * MM; [r * c, r * s] }).collect();
        moved(Shape::Sheet { outer: l, holes: Vec::new(), t: long * MM, bev: 0., seg: 1 }, Xf::translate(at.map(|x| x * MM)).then_after(&to.turn()))
    }

    /// The same with sides: a key, a nut, a ground bar.
    pub fn prism(&self, at: Q, to: To, r: f64, long: f64, sides: u32) -> Shape { self.turned_by(&[[0., 0.], [r, 0.], [r, long], [0., long]], at, to, sides) }

    /// A bar bent through places.
    pub fn wire(&self, pts: &[Q], r: f64, closed: bool) -> Shape {
        Shape::Tube { pts: pts.iter().map(|p| p.map(|x| x * MM)).collect(), radii: vec![r * MM; pts.len()], seg: self.sides(r).min(if self.fine.seg > 1 { 24 } else { 10 }), cap: true, closed }
    }

    /// Skinned over rings, its two ends rounded over by `ends`.
    pub fn loft(&self, rings: &[Ring], ends: P) -> Shape {
        let n = self.fine.loft;
        let mut all: Vec<Ring> = Vec::new();
        let k = rings.len();
        let steps = if self.fine.seg > 1 { 4 } else { 2 };
        let past = |a: &Ring, b: &Ring, by: f64| -> Ring { let d: Q = std::array::from_fn(|i| b.at[i] - a.at[i]); let l = (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]).sqrt().max(1e-9); Ring { at: std::array::from_fn(|i| b.at[i] + d[i] / l * by), ..*b } };
        if ends[0] > 0. { for j in 0..steps { let (s, c) = (j as f64 / steps as f64 * PI / 2.).sin_cos(); all.push(past(&rings[1], &rings[0], ends[0] * c).out(-ends[0] * (1. - s))) } }
        all.extend(rings);
        if ends[1] > 0. { for j in (0..steps).rev() { let (s, c) = (j as f64 / steps as f64 * PI / 2.).sin_cos(); all.push(past(&rings[k - 2], &rings[k - 1], ends[1] * c).out(-ends[1] * (1. - s))) } }
        Shape::Loft { loops: all.iter().map(|r| r.points(n)).collect(), cap: [true, true], wear: Vec::new() }
    }

    pub fn add(&mut self, bone: &'static str, mat: &'static str, shape: Shape) { self.rubbed(bone, mat, 0., shape) }

    /// The same where hands or a holster are at it.
    pub fn rubbed(&mut self, bone: &'static str, mat: &'static str, used: f32, shape: Shape) { self.pieces.push(Piece { bone, mat, shape, used, of: self.of }) }

    pub fn joint(&mut self, name: &'static str, parent: &'static str, at: Q) { self.joints.push(Joint { name, parent, at, of: self.of }) }
    pub fn point(&mut self, name: &'static str, bone: &'static str, at: Q) { self.points.push(Point { name, bone, at, rot: [0.; 3], of: self.of }) }
    pub fn turned_point(&mut self, name: &'static str, bone: &'static str, at: Q, rot: Q) { self.points.push(Point { name, bone, at, rot, of: self.of }) }
    pub fn bump(&mut self, a: Q, b: Q, lean: f64) { self.boxes.push((std::array::from_fn(|k| (a[k] + b[k]) / 2.), std::array::from_fn(|k| (b[k] - a[k]).abs()), lean)); self.boxed.push(self.of) }
}

/// About where a shape's middle is, on the bench.
pub fn middle(of: &Shape) -> Option<Q> {
    let mean = |p: &mut dyn Iterator<Item = Q>| -> Option<Q> { let (mut lo, mut hi) = ([f64::MAX; 3], [f64::MIN; 3]); p.for_each(|p| for k in 0..3 { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]) }); (lo[0] <= hi[0]).then(|| std::array::from_fn(|k| (lo[k] + hi[k]) / 2. / MM)) };
    match of {
        Shape::Box { .. } => Some([0.; 3]),
        Shape::Sheet { outer, t, .. } => mean(&mut outer.iter().flat_map(|p| [[p[0], p[1], 0.], [p[0], p[1], *t]])),
        Shape::Lathe { prof, .. } => mean(&mut prof.iter().map(|p| [0., 0., p[1]])),
        Shape::Tube { pts, .. } => mean(&mut pts.iter().copied()),
        Shape::Loft { loops, .. } => mean(&mut loops.iter().flatten().copied()),
        Shape::Solid(s) => match &**s {
            Solid::Moved { of, xf } => middle(of).map(|p| xf.point(p.map(|x| (x * MM) as f32)).map(|x| f64::from(x) / MM)),
            Solid::Mix { of, .. } | Solid::Bevel { of, .. } => middle(of),
            _ => None,
        },
        _ => None,
    }
}

/// A place of the bench in the model, metres; `from` is what stands at the model's origin.
pub fn place(p: Q, from: Q) -> Q { [(p[1] - from[1]) * MM, -(p[0] - from[0]) * MM, (p[2] - from[2]) * MM] }

/// How a shape of the bench gets into the model.
pub fn into_model(from: Q) -> Xf { OUT.then_after(&Xf::translate(from.map(|x| -x * MM))) }
