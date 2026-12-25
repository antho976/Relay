//! A feather: a shaft with a vane on either side of it, thin, bent the way air bends it. Large ones
//! are closed sheets with an under side; small ones that lie on a body show only their upper.

use super::flesh::{chance, ease, Told};
use crate::rig::human::field::Field;
use crate::rig::human::skin::Skin;
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};

/// What the numbers of a point of a feather are, for `paint`.
pub mod told {
    /// From its root to its tip; from its shaft to its edge; which side it shows; a number of its own.
    pub const ALONG: usize = 0;
    pub const SIDE: usize = 1;
    pub const OVER: usize = 2;
    pub const OWN: usize = 3;
    /// Where on the bird it is, as each kind of it has it.
    pub const PLACE: usize = 4;
    pub const KIND: usize = 5;
}

#[derive(Clone, Copy, Debug)]
pub struct Quill {
    pub at: V3,
    pub dir: V3,
    pub over: V3,
    pub long: f32,
    /// How wide the vane is that leads, and the one that trails, at their widest.
    pub wide: [f32; 2],
    /// Bent toward its trailing side, and down, in shares of its length at the tip.
    pub sweep: f32,
    pub droop: f32,
    /// How far its edges lie under its shaft, in shares of how wide it is.
    pub camber: f32,
    /// How far its leading vane stands over its trailing one, in degrees: so the next slides under it.
    pub roll: f32,
    /// 0 pointed, 1 round, 2 square.
    pub tip: f32,
    /// How much of it is bare shaft, and how much of its leading vane is cut away toward the tip.
    pub bare: f32,
    pub notch: f32,
    pub rows: usize,
    pub two: bool,
}

impl Default for Quill {
    fn default() -> Quill {
        Quill { at: [0.; 3], dir: [0., 1., 0.], over: [0., 0., 1.], long: 1., wide: [0.1; 2], sweep: 0., droop: 0.04, camber: 0.18, roll: 0., tip: 1., bare: 0.06, notch: 0., rows: 5, two: true }
    }
}

impl Quill {
    /// How wide the vane is at a place along it, of its widest.
    fn vane(&self, t: f32) -> f32 {
        let x = ((t - self.bare) / (1. - self.bare)).clamp(0., 1.);
        let root = ease(x / 0.22) * (0.72 + 0.28 * ease(x / 0.6));
        // The end: a point, a half round, or cut nearly square.
        let k = match self.tip { t if t <= 0. => 1.0, t if t >= 2. => 0.14, t if t < 1. => 1. - 0.62 * t, t => 0.38 - 0.24 * (t - 1.) };
        let end = if x > 1. - k { let e = (x - (1. - k)) / k; (1. - e * e).max(0.).sqrt() } else { 1. };
        root * end
    }

    /// Its mesh, what each point of it is told, and which way out is there. `place`, `kind`: for its paint.
    pub fn mesh(&self, own: f32, place: f32, kind: f32) -> (Skin, Vec<Told>, Vec<V3>) {
        let (mut s, mut told, mut up) = (Skin::default(), Vec::new(), Vec::new());
        let d = unit(self.dir);
        let o = unit(sub(self.over, mul(d, dot(self.over, d))));
        // Toward its trailing side on the left of a bird.
        let c = cross(o, d);
        let (sr, cr) = self.roll.to_radians().sin_cos();
        let (side, o) = (sub(mul(c, cr), mul(o, sr)), add(mul(o, cr), mul(c, sr)));
        let n = self.rows;
        let mid = |t: f32| add(self.at, add(mul(d, self.long * t), add(mul(c, self.sweep * self.long * t * t), mul(o, -self.droop * self.long * t * t))));
        let thick = (self.wide[0] + self.wide[1]) * 0.022;
        let sides: &[f32] = if self.two { &[1., -1.] } else { &[1.] };
        for face in sides {
            let first = s.at.len() as u32;
            for i in 0..=n {
                // Closer rows where its end is round.
                let t = { let x = i as f32 / n as f32; 1. - (1. - x).powf(1.7) };
                let v = self.vane(t);
                let m = mid(t);
                let cut = 1. - self.notch * ease((t - 0.42) / 0.16);
                for (k, w) in [(-1f32, self.wide[0] * v * cut), (0., 0.), (1., self.wide[1] * v)] {
                    let w = w.max(if k == 0. { 0. } else { 0.012 * self.long * (1. - t) + 1e-4 });
                    let fall = -self.camber * w;
                    let out = if k == 0. { face * thick * (1. - 0.6 * t) } else { face * thick * 0.10 };
                    s.at.push(add(m, add(mul(side, k * w), mul(o, fall + out))));
                    told.push([t, k.abs(), *face, own, place, kind]);
                    up.push(unit(add(mul(o, *face), mul(side, k * *face * (0.30 + self.camber)))));
                }
            }
            for i in 0..n as u32 {
                for k in 0..2 {
                    let (a, b, c, e) = (first + i * 3 + k, first + i * 3 + k + 1, first + i * 3 + 4 + k, first + i * 3 + 3 + k);
                    if *face < 0. { s.tris.extend([[a, b, c], [a, c, e]]) } else { s.tris.extend([[a, c, b], [a, e, c]]) }
                }
            }
        }
        (s, told, up)
    }
}

/// A small one that lies on a body (the second of what it tells is which side of its shaft a point is on, from -1 to 1): a little shell of ten faces, its root under those before it.
pub fn small(at: V3, dir: V3, out: V3, long: f32, wide: f32, lift: f32, tell: [f32; 3]) -> ([V3; 10], [[u32; 3]; 10], [Told; 10], [V3; 10]) {
    let d = unit(sub(dir, mul(out, dot(dir, out))));
    let c = cross(out, d);
    let p = |x: f32, y: f32, z: f32| add(at, add(mul(c, x * wide), add(mul(d, y * long), mul(out, z * lift))));
    let at = [p(0., 0., -2.2), p(-0.80, 0.42, -0.8), p(0., 0.46, 0.45), p(0.80, 0.42, -0.8), p(-0.80, 0.79, 0.50), p(0., 0.82, 0.95), p(0.80, 0.79, 0.50), p(-0.50, 0.96, 0.75), p(0.50, 0.96, 0.75), p(0., 1.04, 0.82)];
    let tris = [[0, 1, 2], [0, 2, 3], [1, 5, 2], [1, 4, 5], [2, 6, 3], [2, 5, 6], [4, 7, 5], [5, 7, 9], [5, 9, 8], [5, 8, 6]];
    let [own, place, kind] = tell;
    let told = [[0., 0.], [0.42, -1.], [0.46, 0.], [0.42, 1.], [0.79, -0.94], [0.82, 0.], [0.79, 0.94], [0.96, -0.8], [0.96, 0.8], [1., 0.]].map(|[t, s]| [t, s, out[2], own, place, kind]);
    let lean = |x: f32| unit(add(out, add(mul(c, 0.12 * x), mul(d, -0.03))));
    let up = [out, lean(-1.), out, lean(1.), lean(-1.), out, lean(1.), unit(add(lean(-0.4), mul(d, 0.1))), unit(add(lean(0.4), mul(d, 0.1))), unit(add(out, mul(d, 0.1)))];
    (at, tris, told, up)
}

/// One that lies on a body and is bent over it, however round that is: its root in the skin, its end `over` it. What it
/// tells is how far along it a point is and how far to either side.
pub fn lap(f: &Field, at: V3, to: V3, long: f32, wide: f32, over: f32, own: f32) -> (Vec<V3>, Vec<[u32; 3]>, Vec<Told>, Vec<V3>) {
    const ROWS: [[f32; 2]; 5] = [[0., 0.45], [0.30, 0.88], [0.58, 1.0], [0.80, 0.84], [0.94, 0.48]];
    let (mut s, mut tris, mut told, mut up) = (Vec::new(), Vec::new(), Vec::new(), Vec::new());
    let out = |q: V3| unit(f.slope(q, 0.004));
    let (mut q, mut last) = (at, 0.);
    let mut d = to;
    let mut row = |t: f32, w: f32, sides: &[f32], q: V3, d: V3| {
        let n = out(q);
        let c = cross(n, d);
        for x in sides {
            let on = f.onto(add(q, mul(c, x * w * wide)), 0.003, 0.03);
            let n = out(on);
            let lift = -0.004 + (over + 0.004) * ease(t / 0.75) * (1. - 0.35 * x.abs());
            s.push(add(on, mul(n, lift)));
            told.push([t, *x, n[2], own, 0., 0.]);
            up.push(unit(add(n, mul(c, 0.22 * x))));
        }
    };
    for (t, w) in ROWS.iter().map(|r| (r[0], r[1])).chain([(1., 0.)]) {
        // Along the body step by step.
        let n = out(q);
        d = unit(sub(d, mul(n, dot(n, d))));
        q = f.onto(add(q, mul(d, long * (t - last))), 0.003, 0.03);
        last = t;
        if w > 0. { row(t, w, &[-1., 0., 1.], q, d) } else { row(t, 0., &[0.], q, d) }
    }
    for i in 0..4u32 { for k in 0..2 { let a = i * 3 + k; tris.extend([[a, a + 1, a + 4], [a, a + 4, a + 3]]) } }
    tris.extend([[12, 13, 15], [13, 14, 15]]);
    // With its face out.
    let [a, b, c] = [4, 5, 7].map(|v: usize| s[v]);
    if dot(cross(sub(b, a), sub(c, a)), up[4]) < 0. { tris.iter_mut().for_each(|t| t.swap(1, 2)) }
    (s, tris, told, up)
}

/// Places strewn evenly over triangles, so far apart as `gap` says: the same for the same seed.
pub fn strewn(at: &[V3], tris: &[[u32; 3]], gap: &dyn Fn(V3) -> f32, seed: u32) -> Vec<(V3, V3)> {
    let mut out: Vec<(V3, V3)> = Vec::new();
    let mut cells: std::collections::BTreeMap<[i32; 3], Vec<usize>> = std::collections::BTreeMap::new();
    let big = at.iter().map(|p| gap(*p)).filter(|g| g.is_finite()).fold(1e-4f32, f32::max);
    let cell = |p: V3| p.map(|x| (x / big).floor() as i32);
    let mut n = 0u32;
    // Every triangle offers some places, finest first come; one too near another is not taken.
    for round in 0..3u32 {
        for (t, v) in tris.iter().enumerate() {
            let [a, b, c] = v.map(|v| at[v as usize]);
            let area = 0.5 * relay_mesh::math::len(cross(sub(b, a), sub(c, a)));
            let g = gap(mul(add(a, add(b, c)), 1. / 3.));
            if !g.is_finite() { continue }
            let many = (area / (g * g) * 5.).ceil() as u32;
            for _ in 0..many.min(60) {
                n += 1;
                let (mut u, mut w) = (chance(seed, n * 2), chance(seed.wrapping_add(round), n * 2 + 1));
                if u + w > 1. { (u, w) = (1. - u, 1. - w) }
                let p = add(a, add(mul(sub(b, a), u), mul(sub(c, a), w)));
                let g = gap(p);
                if !g.is_finite() { continue }
                let k = cell(p);
                let free = (-1..=1).all(|x| (-1..=1).all(|y| (-1..=1).all(|z| cells.get(&[k[0] + x, k[1] + y, k[2] + z]).is_none_or(|c| c.iter().all(|i| { let d = sub(out[*i].0, p); dot(d, d) > g * g })))));
                if free {
                    cells.entry(k).or_default().push(out.len());
                    out.push((p, [t as f32, 0., 0.]));
                }
            }
        }
    }
    out
}
