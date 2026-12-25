//! What the bodies of [`super`] are put together with: skins of shapes melted into each other, tubes
//! and sheets, each with the bones that hold it and up to six numbers a point that its paint goes by.

use crate::rig::human::body::Make;
use crate::rig::human::field::{Field, Part, Piece};
use crate::rig::human::skin::{Room, Skin};
use crate::rig::human::{largest, mirror_apart, Group, Human};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// Which bones hold a point, and how much.
pub type Held = Vec<(u16, f32)>;
/// What a point tells its paint: which number is what each kind of thing says for itself, 0 to 1, but the third
/// is always which way it faces up, -1 to 1, and the last what it is of, up to 16.
pub type Told = [f32; 6];

pub fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

/// A number between 0 and 1 that is always the same for the same two.
pub fn chance(seed: u32, k: u32) -> f32 {
    crate::hide::marks::chance(seed ^ 0x51f3, k)
}

/// A smooth curve through some places, read at `t` from 0 to 1, evenly by its places.
pub fn curve(p: &[V3], t: f32) -> V3 {
    let n = p.len() - 1;
    let x = t.clamp(0., 1.) * n as f32;
    let i = (x as usize).min(n - 1);
    let u = x - i as f32;
    let at = |k: i64| -> V3 {
        if k < 0 { sub(mul(p[0], 2.), p[1]) } else if k as usize > n { sub(mul(p[n], 2.), p[n - 1]) } else { p[k as usize] }
    };
    let (a, b, c, d) = (at(i as i64 - 1), at(i as i64), at(i as i64 + 1), at(i as i64 + 2));
    std::array::from_fn(|k| 0.5 * (2. * b[k] + (c[k] - a[k]) * u + (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k]) * u * u + (3. * b[k] - a[k] - 3. * c[k] + d[k]) * u * u * u))
}

/// Numbers read between places the same way, straight.
pub fn between(v: &[[f32; 2]], x: f32) -> f32 {
    if x <= v[0][0] { return v[0][1] }
    v.windows(2).find(|w| x <= w[1][0]).map_or(v[v.len() - 1][1], |w| w[0][1] + (w[1][1] - w[0][1]) * ease((x - w[0][0]) / (w[1][0] - w[0][0]).max(1e-6)))
}

/// A body being put together.
pub struct Body {
    pub names: Vec<String>,
    parts: Vec<Group>,
}

impl Body {
    pub fn new(names: Vec<String>) -> Body {
        Body { names, parts: Vec::new() }
    }

    pub fn id(&self, name: &str) -> u16 {
        self.names.iter().position(|n| n == name).unwrap_or(0) as u16
    }

    /// The bone of the other side, or itself.
    fn other(&self, b: u16) -> u16 {
        let n = &self.names[b as usize];
        n.strip_suffix("_l").and_then(|x| self.names.iter().position(|m| *m == format!("{x}_r"))).map_or(b, |i| i as u16)
    }

    pub fn tris(&self) -> usize {
        self.parts.iter().map(|g| g.tris.len()).sum()
    }

    /// A mesh, a point's bones and numbers each; `both`: the same on the other side too.
    pub fn put(&mut self, s: Skin, mat: &str, both: bool, held: Vec<Held>, told: Vec<Told>, up: Option<Vec<V3>>) {
        let mats = vec![mat.to_string(); s.tris.len()];
        self.put_as(s, mats, both, held, told, up);
    }

    pub fn put_as(&mut self, s: Skin, mats: Vec<String>, both: bool, held: Vec<Held>, told: Vec<Told>, up: Option<Vec<V3>>) {
        if s.tris.is_empty() { return }
        let (mut s, mut mats, mut held, mut told) = (s, mats, held, told);
        let mut up = up.unwrap_or_else(|| vec![[0.; 3]; s.at.len()]);
        // What a mesh keeps of a mark is 0 to 1.
        told.iter_mut().for_each(|t| (t[2], t[5]) = (0.5 + 0.5 * t[2], t[5] / 16.));
        // A way out its own faces do not bear out, as on a thin rim, is the faces' own.
        let mut own = vec![[0f32; 3]; s.at.len()];
        for t in &s.tris { let [a, b, c] = t.map(|v| s.at[v as usize]); let n = cross(sub(b, a), sub(c, a)); t.iter().for_each(|v| own[*v as usize] = add(own[*v as usize], n)) }
        up.iter_mut().zip(&own).filter(|(u, n)| **u != [0.; 3] && dot(**u, unit(**n)) < 0.55).for_each(|(u, n)| *u = unit(*n));
        if both {
            mirror_apart(&mut s);
            mats.extend(mats.clone());
            held.extend(held.clone().into_iter().map(|h| h.into_iter().map(|(b, w)| (self.other(b), w)).collect()));
            told.extend(told.clone());
            up.extend(up.clone().into_iter().map(|n| [-n[0], n[1], n[2]]));
        }
        self.parts.push(Group { at: s.at, tris: s.tris, mats, hang: held, moves: Vec::new(), up, still: told });
    }

    /// A mesh that goes whole with one bone.
    pub fn stiff(&mut self, s: Skin, mat: &str, both: bool, bone: &str, told: impl Fn(V3) -> Told) {
        let b = self.id(bone);
        let (held, told) = (vec![vec![(b, 1.)]; s.at.len()], s.at.iter().map(|p| told(*p)).collect());
        self.put(s, mat, both, held, told, None);
    }

    /// All of it so much lower.
    pub fn lower(&mut self, by: f32) {
        for g in &mut self.parts { g.at.par_iter_mut().for_each(|p| p[2] -= by) }
    }

    /// All of it `k` times as large.
    pub fn done(self, k: f32) -> Human {
        let mut parts = self.parts;
        for g in &mut parts { g.at.par_iter_mut().for_each(|p| *p = mul(*p, k)) }
        Human { parts, names: self.names }
    }
}

/// The skin of some shapes, alike on both sides of x = 0 and whole: `want` triangles in all, sized by `size`
/// against each other. Gives the way out at each point too.
pub fn skin(m: Make, near: V3, cell: f32, want: f32, size: &(dyn Fn(V3) -> f32 + Sync)) -> (Skin, Vec<V3>, Field) {
    let f = Field::new(m.pieces);
    let (lo, hi) = f.bounds();
    let mut s = Skin::of(&f, &Room { at: [-2. * cell, lo[1], lo[2]], axes: STRAIGHT, size: [hi[0] + 2. * cell, hi[1] - lo[1], hi[2] - lo[2]], cell });
    s.keep(&|p| p[0], cell * 0.3);
    largest(&mut s, near);
    let by = (s.count(size) / (want / 2.).max(60.)).sqrt();
    s.even(&f, &|p| size(p) * by, 8, &Default::default(), false);
    let up: Vec<V3> = s.at.par_iter().map(|p| unit(f.slope(*p, cell * 0.2))).collect();
    let n = s.at.len();
    let twin = s.mirror();
    let up = (0..s.at.len()).map(|v| if v < n { up[v] } else { let u = up[twin[v] as usize]; [-u[0], u[1], u[2]] }).collect();
    (s, up, f)
}

/// The skin of shapes that are on one side alone.
pub fn aside(m: Make, near: V3, cell: f32, want: f32, size: &(dyn Fn(V3) -> f32 + Sync)) -> (Skin, Vec<V3>, Field) {
    let f = Field::new(m.pieces);
    let (lo, hi) = f.bounds();
    let mut s = Skin::of(&f, &Room { at: lo, axes: STRAIGHT, size: sub(hi, lo), cell });
    largest(&mut s, near);
    let by = (s.count(size) / want.max(60.)).sqrt();
    s.even(&f, &|p| size(p) * by, 8, &Default::default(), false);
    let up = s.at.par_iter().map(|p| unit(f.slope(*p, cell * 0.2))).collect();
    (s, up, f)
}

pub const STRAIGHT: [V3; 3] = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];

pub fn pieces() -> Make {
    Make { pieces: Vec::new(), part: Part::Trunk }
}

/// The surface pushed out by what a function says of each place in a box.
pub fn press(m: &mut Make, lo: V3, hi: V3, of: impl Fn(V3) -> f32 + Send + Sync + 'static) {
    use crate::rig::grow::Form;
    use crate::rig::human::field::{Press, Shape, What};
    let (mid, r) = (mul(add(lo, hi), 0.5), mul(sub(hi, lo), 0.5));
    m.pieces.push(Piece::new(Shape::Lump(Form::Egg { at: mid, r, turn: STRAIGHT }), What::Press(Press(std::sync::Arc::new(of))), m.part));
}

/// One ring of a tube: where, how wide to its side and how thick over it.
#[derive(Clone, Copy, Debug)]
pub struct Ring {
    pub at: V3,
    pub r: [f32; 2],
}

/// A tube through rings, closed at both ends, with the way round (0 to 1, 0 over it) and along (0 to 1) of each
/// point. Its two ends close to a point of their own, `ends` of a ring's width beyond it.
pub fn tube(rings: &[Ring], over: V3, sides: usize, ends: [f32; 2]) -> (Skin, Vec<[f32; 2]>) {
    let mut s = Skin::default();
    let mut uv = Vec::new();
    let last = rings.len() - 1;
    let far: Vec<f32> = rings.iter().scan((0f32, rings[0].at), |a, r| { a.0 += len(sub(r.at, a.1)); a.1 = r.at; Some(a.0) }).collect();
    let whole = far[last].max(1e-6);
    let n = sides as u32;
    // Carried along from ring to ring, so that it does not twist where the line turns.
    let mut up = over;
    let way = |i: usize| unit(sub(rings[(i + 1).min(last)].at, rings[i.saturating_sub(1)].at));
    for (i, r) in rings.iter().enumerate() {
        let along = way(i);
        up = unit(sub(up, mul(along, dot(up, along))));
        let out = cross(up, along);
        for k in 0..sides {
            let (sn, cs) = (k as f32 / sides as f32 * std::f32::consts::TAU).sin_cos();
            s.at.push(add(r.at, add(mul(out, sn * r.r[0]), mul(up, cs * r.r[1]))));
            uv.push([k as f32 / sides as f32, far[i] / whole]);
        }
    }
    for i in 0..last as u32 {
        for k in 0..n {
            let (a, b, c, d) = (i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k);
            s.tris.extend([[a, c, b], [a, d, c]]);
        }
    }
    let (a, b) = (s.at.len() as u32, s.at.len() as u32 + 1);
    let r = |i: usize| (rings[i].r[0] + rings[i].r[1]) / 2.;
    s.at.extend([sub(rings[0].at, mul(way(0), r(0) * ends[0])), add(rings[last].at, mul(way(last), r(last) * ends[1]))]);
    uv.extend([[0.5, 0.], [0.5, 1.]]);
    for k in 0..n {
        s.tris.push([a, k, (k + 1) % n]);
        s.tris.push([b, last as u32 * n + (k + 1) % n, last as u32 * n + k]);
    }
    (s, uv)
}

/// A tube told by a line and how thick it is along it, `n` rings read evenly off both.
pub fn along(line: &[V3], thick: &[[f32; 2]], flat: f32, n: usize, over: V3, sides: usize, ends: [f32; 2]) -> (Skin, Vec<[f32; 2]>) {
    let rings: Vec<Ring> = (0..n).map(|i| { let t = i as f32 / (n - 1) as f32; let r = between(thick, t); Ring { at: curve(line, t), r: [r, r * flat] } }).collect();
    tube(&rings, over, sides, ends)
}

/// A hard point: from `at` along `way`, bent toward `bend` by that share of its length, and sharp.
pub fn spike(at: V3, way: V3, bend: V3, long: f32, r: [f32; 2], rows: usize, sides: usize) -> (Skin, Vec<[f32; 2]>) {
    let rings: Vec<Ring> = (0..=rows).map(|i| {
        let t = i as f32 / rows as f32;
        let k = (1. - t.powf(1.5)).max(0.03);
        Ring { at: add(at, add(mul(way, long * t), mul(bend, long * t * t))), r: [r[0] * k, r[1] * k] }
    }).collect();
    tube(&rings, bend, sides, [0., 0.5])
}

/// A ball, or an egg, of `rows` rings.
pub fn ball(at: V3, r: V3, turn: [V3; 3], rows: usize, sides: usize) -> Skin {
    let rings: Vec<Ring> = (0..rows).map(|i| { let a = (i as f32 + 0.6) / (rows as f32 + 0.2) * std::f32::consts::PI; Ring { at: [0., 0., -a.cos()], r: [a.sin(); 2] } }).collect();
    let (mut s, _) = tube(&rings, [0., 1., 0.], sides, [0.; 2]);
    let k = s.at.len();
    s.at[k - 2] = [0., 0., -1.];
    s.at[k - 1] = [0., 0., 1.];
    s.at.iter_mut().for_each(|p| { let q = *p; *p = (0..3).fold(at, |a, k| add(a, mul(turn[k], q[k] * r[k]))) });
    // Ways given left-handed would turn it inside out.
    if dot(cross(turn[0], turn[1]), turn[2]) < 0. { s.tris.iter_mut().for_each(|t| t.swap(1, 2)) }
    s
}

/// One mesh put to another.
pub fn join(s: &mut Skin, o: Skin) {
    let n = s.at.len() as u32;
    s.at.extend(o.at);
    s.tris.extend(o.tris.into_iter().map(|t| t.map(|v| v + n)));
}

/// Three ways square to each other: along `a`, nearest to `b`, and across both.
pub fn axes(a: V3, b: V3) -> [V3; 3] {
    let a = unit(a);
    let b = unit(sub(b, mul(a, dot(a, b))));
    [a, b, cross(a, b)]
}

/// How far along a chain of places a point is, in links, from 0 to one less than there are.
pub fn on_chain(chain: &[V3], p: V3) -> f32 {
    let mut best = (f32::MAX, 0.);
    for (i, w) in chain.windows(2).enumerate() {
        let d = sub(w[1], w[0]);
        let t = (dot(sub(p, w[0]), d) / dot(d, d).max(1e-12)).clamp(0., 1.);
        let off = len(sub(p, lerp(w[0], w[1], t)));
        if off < best.0 { best = (off, i as f32 + t) }
    }
    best.1
}

/// The bones of a chain that hold a place `x` links along it: each its own link, melting into the next over `soft` of a link.
pub fn held_on(ids: &[u16], x: f32, soft: f32) -> Held {
    let last = ids.len() - 1;
    let i = (x.floor() as usize).min(last);
    let u = x - i as f32;
    // At a joint it is half of each.
    if u < soft && i > 0 { let w = 0.5 + 0.5 * ease(u / soft) ; return vec![(ids[i], w), (ids[i - 1], 1. - w)] }
    if u > 1. - soft && i < last { let w = 0.5 * ease((u - 1. + soft) / soft); return vec![(ids[i], 1. - w), (ids[i + 1], w)] }
    vec![(ids[i], 1.)]
}
