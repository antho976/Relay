//! Where hair grows on a face and which way it lies, on the usual head ([`super::bust`]) in its
//! centimetres, so that it holds for every head made from it: brows, beard, scalp. And the lashes,
//! which are real. Paint draws single hairs by this; what grows strands may ask the same.

use super::bust::{base, ease, Of};
use super::skin::Skin;
use crate::tex::noise::{hash, unit as share};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::sync::OnceLock;

/// The usual head's skin to draw on: triangles in centimetres with how each corner faces, and what is over them.
pub struct Ground { tris: Vec<([V3; 3], V3)>, over: Vec<[V3; 3]>, tree: relay_mesh::bvh::Bvh }

pub fn ground() -> &'static Ground {
    static GROUND: OnceLock<Ground> = OnceLock::new();
    crate::threads::once(&GROUND, || {
        let b = base();
        let own: Vec<[u32; 3]> = b.nets.tris(&b.still, &|_| 2).into_iter().filter(|(_, f)| !b.nets.0[0].faces[*f as usize].iter().any(|v| matches!(b.of[*v as usize], Of::Bag(..)))).map(|t| t.0).collect();
        let at = |t: &[u32; 3]| t.map(|v| b.still[v as usize]);
        let tris: Vec<([V3; 3], V3)> = own.iter().map(|t| { let [p, q, r] = at(t); ([p, q, r], unit(cross(sub(q, p), sub(r, p)))) }).collect();
        let over = own.iter().map(|t| t.map(|v| b.over[v as usize])).collect();
        let tree = relay_mesh::bvh::Bvh::new(tris.iter().map(|t| t.0).collect());
        Ground { tris, over, tree }
    })
}

impl Ground {
    /// The nearest place on the skin, on either side.
    pub fn onto(&self, q: V3) -> V3 {
        let side = if q[0] < 0. { -1. } else { 1. };
        self.tree.nearest([q[0].abs(), q[1], q[2]], 3.).map_or(q, |(_, p, _)| [p[0] * side, p[1], p[2]])
    }

    /// The way out at the skin nearest a place.
    pub fn out(&self, q: V3) -> V3 {
        let side = if q[0] < 0. { -1. } else { 1. };
        self.tree.nearest([q[0].abs(), q[1], q[2]], 3.).map_or([0., -1., 0.], |(_, _, t)| { let n = self.tris[t as usize].1; [n[0] * side, n[1], n[2]] })
    }

    /// The skin right behind a place as seen from ahead, where it bulges and falls back.
    pub fn front(&self, q: V3) -> V3 {
        let mut p = q;
        for _ in 0..14 { p = [q[0], self.onto(p)[1], q[2]] }
        p
    }

    /// Places strewn `many` a square centimetre where `thick` lets them, on both sides: the place, the way out, a number to go on with.
    pub fn strewn(&self, many: f32, seed: u32, thick: &(dyn Fn(V3, V3) -> f32 + Sync)) -> Vec<(V3, V3, i32)> {
        self.tris.par_iter().zip(&self.over).enumerate().flat_map_iter(|(i, ((t, n), over))| {
            let area = len(cross(sub(t[1], t[0]), sub(t[2], t[0]))) / 2.;
            let mut out = Vec::new();
            for side in [1f32, -1.] {
                let s = seed.wrapping_add(if side < 0. { 77 } else { 0 });
                let die = |k: i32, c: i32| share(hash(i as i32, k, c, s));
                for k in 0..(area * many + die(-1, 0)) as i32 {
                    let (mut u, mut v) = (die(k, 1), die(k, 2));
                    if u + v > 1. { (u, v) = (1. - u, 1. - v) }
                    let mix = |t: &[V3; 3]| add(mul(t[0], 1. - u - v), add(mul(t[1], u), mul(t[2], v)));
                    let q = mix(t);
                    if die(k, 3) < thick(q, mix(over)) { out.push(([q[0] * side, q[1], q[2]], [n[0] * side, n[1], n[2]], (i as i32).wrapping_mul(64).wrapping_add(k))) }
                }
            }
            out
        }).collect()
    }
}

/// The brow's line, from beside the nose outward: which loops round the socket it lies between, and how far from the lower
/// to the upper. A man's lies on the bone's edge, level; a woman's a finger over it, arched, highest past the pupil.
pub fn brow_lies(masc: f32) -> [(usize, f32); 5] {
    [(1, 0.28, 0.12), (2, 0.60, 0.26), (4, 0.98, 0.42), (6, 1.60, 0.96), (7, 1.92, 1.50)].map(|(k, her, his)| (k, her + (his - her) * masc.clamp(0., 1.)))
}

/// It on the usual head, hers and his.
fn brow_line(his: bool) -> &'static [V3] {
    static LINE: [OnceLock<Vec<V3>>; 2] = [const { OnceLock::new() }; 2];
    crate::threads::once(&LINE[usize::from(his)], || {
        let b = base();
        let g = ground();
        let p: Vec<V3> = brow_lies(f32::from(u8::from(his))).iter().map(|(k, t)| lerp(b.on[b.point(&format!("Ef{k}"))], b.on[b.point(&format!("Eg{k}"))], *t)).collect();
        // Smooth through its five places.
        (0..=32).map(|i| {
            let x = i as f32 / 8.;
            let k = (x as usize).min(p.len() - 2);
            let at = |j: i64| p[(k as i64 + j).clamp(0, p.len() as i64 - 1) as usize];
            let (a, b, c, d, u) = (at(-1), at(0), at(1), at(2), x - k as f32);
            // On the skin itself: the bone bulges between them.
            g.onto(std::array::from_fn(|k| b[k] + 0.5 * u * (c[k] - a[k] + u * (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k] + u * (3. * (b[k] - c[k]) + d[k] - a[k])))))
        }).collect()
    })
}

/// A place along the brow, 0 at the nose to 1.
pub fn brow_at(t: f32, masc: f32) -> V3 {
    let [her, his] = [false, true].map(|h| {
        let l = brow_line(h);
        let x = t.clamp(0., 1.) * (l.len() - 1) as f32;
        let k = (x as usize).min(l.len() - 2);
        lerp(l[k], l[k + 1], x - k as f32)
    });
    lerp(her, his, masc.clamp(0., 1.))
}

/// Half as wide as the brow is there: narrow at the nose, full a third along it, thin at its end.
pub fn brow_wide(t: f32, masc: f32) -> f32 {
    (0.13 + 0.19 * ease(t / 0.28)) * (1. - (0.72 - 0.08 * masc) * ease((t - 0.36) / 0.60)) * (0.92 + 0.40 * masc)
}

/// How full somebody's brows are beside another's of their kind, 1 being usual.
pub fn brow_full(h: &super::build::HumanRecipe) -> f32 {
    let die = share(hash(11, 9, 53, h.own())) * 2. - 1.;
    (if h.own() == 0 { 1. } else { 1. + 0.32 * die }) * (1. - 0.30 * h.old().min(1.))
}

/// Whose brows somebody has, 0 a woman's thin arch and 1 a man's: people differ in it by a good deal within either.
pub fn brow_of(h: &super::build::HumanRecipe) -> f32 {
    let die = crate::tex::noise::unit(crate::tex::noise::hash(7, 9, 53, h.own())) * 2. - 1.;
    let own = if h.own() == 0 { 0. } else { 0.26 * die };
    (h.masc as f32 * 0.86 + 0.07 + own).clamp(0., 1.) * (1. - 0.7 * h.young())
}

/// How thick the brow grows at a place, 0 to 1.
pub fn brow(q: V3, masc: f32) -> f32 {
    if q[1] > -5. || q[2] < 0.4 || q[2] > 4. { return 0. }
    let (off, at) = off_brow(q, masc);
    // Closest along its middle, thinning out to its edges and more so at the nose: no edge is drawn.
    ease((1.25 - off / brow_wide(at, masc)) / 0.85) * (0.14 + 0.86 * ease(at / 0.30)) * (1. - 0.45 * ease((at - 0.72) / 0.28))
}

/// How far a place is from the brow's line, and where along it that is.
pub fn off_brow(q: V3, masc: f32) -> (f32, f32) {
    let (her, his, m) = (brow_line(false), brow_line(true), masc.clamp(0., 1.));
    let l = |i: usize| lerp(her[i], his[i], m);
    // A long triangle cuts under the round of the temple by more than a brow is wide there: asked for at the skin over the place.
    let q = ground().onto([q[0].abs(), q[1], q[2]]);
    let (mut best, mut at) = (f32::MAX, 0.);
    let mut from = l(0);
    for i in 0..her.len() - 1 {
        let w = [from, l(i + 1)];
        from = w[1];
        let (d, v) = (sub(w[1], w[0]), sub(q, w[0]));
        let t = (dot(v, d) / dot(d, d)).clamp(0., 1.);
        let off = len(sub(v, mul(d, t)));
        if off < best { best = off; at = (i as f32 + t) / (her.len() - 1) as f32 }
    }
    (best, at)
}

/// How far above where the scalp's hair begins a place is; less than 0 on the face and neck.
pub fn hairline(q: V3) -> f32 {
    // Round the head from the forehead: high in front, in at the temples, down before the ear, over it, and to the nape.
    let round = q[0].abs().atan2(1. - q[1]);
    const LINE: [(f32, f32); 10] = [(0., 6.9), (0.35, 7.0), (0.62, 5.8), (0.85, 3.8), (1.12, 2.4), (1.30, -1.2), (1.55, 1.8), (1.95, -0.6), (2.4, -4.4), (3.2, -5.6)];
    let k = LINE.windows(2).find(|w| round < w[1].0).unwrap_or(&LINE[8..]);
    let t = ((round - k[0].0) / (k[1].0 - k[0].0)).clamp(0., 1.);
    q[2] - (k[0].1 + (k[1].1 - k[0].1) * ease(t))
}

/// How thick the scalp's hair grows, `ear` being how much of the place is the ear's.
pub fn scalp(q: V3, ear: f32) -> f32 {
    ease(hairline(q) / 2.4 + 0.30) * (1. - ease(ear / 0.25))
}

/// How thick a beard grows. `lip` is 1 where the red of the lips ends and more beyond.
pub fn beard(q: V3, lip: f32, ear: f32) -> f32 {
    let x = q[0].abs();
    const TOP: [(f32, f32); 8] = [(0., -5.15), (1.2, -5.1), (2.1, -5.3), (3.2, -5.7), (4.3, -4.7), (5.3, -3.2), (6.2, -1.2), (6.8, 0.6)];
    let k = TOP.windows(2).find(|w| x < w[1].0).unwrap_or(&TOP[6..]);
    let top = k[0].1 + (k[1].1 - k[0].1) * ((x - k[0].0) / (k[1].0 - k[0].0)).clamp(0., 1.);
    let low = -15.4 + (q[1] + 6.).max(0.) * 0.42;
    let up = ease((top - q[2]) / 1.9 + 0.10);
    // Bare beside the tuft under the lower lip, thin beside the mouth's corners.
    let bare = |at: V3, r: f32, much: f32| 1. - much * ease(1.2 - len(sub([x, q[1], q[2]], at)) / r);
    up * ease((q[2] - low) / 3.4) * ease((-0.4 - q[1]) / 0.9) * ease((lip - 1.12) / 0.3) * (1. - ease(ear / 0.2)) * bare([1.15, -9.6, -8.6], 0.8, 0.75) * bare([3.4, -8.8, -7.3], 0.7, 0.5) * bare([0., -10., -5.6], 0.3, 0.5)
}

/// Which way a hair at a place lies, about: to be laid flat on the skin there.
pub fn way(q: V3, scalp: bool) -> V3 {
    let side = if q[0] < 0. { -1. } else { 1. };
    if scalp {
        // Out from the crown.
        let d = sub(q, [0.8, 6.2, 10.2]);
        return unit([d[0], d[1], d[2] - 0.6 * (6. - q[2]).max(0.)]);
    }
    let x = q[0].abs();
    // Down and outward beside the nose, down and back on the cheek, forward and up under the jaw.
    let under = ease((-11.1 - q[2]) / 1.4);
    let down = unit([0.45 * side * ease((2.4 - x) / 2.), 0.5 * ease((x - 3.) / 2.), -1.]);
    unit(lerp(down, [0.25 * side, -0.8, 0.35], under * 0.8))
}

/// Lashes along the rims of a left eye's lids, tapering and drawn together in twos and threes:
/// `up` and `low` go from the inner corner to the outer, `mid` is the ball's middle. Gives also
/// the place on the lid each point goes with.
pub fn lashes(up: &[V3], low: &[V3], mid: V3, cm: f32, masc: f32, seed: u32, fine: f32) -> (Skin, Vec<V3>) {
    let die = |i: usize, k: i32| share(hash(i as i32, k, 11, seed)) * 2. - 1.;
    let (mut s, mut with) = (Skin::default(), Vec::new());
    // Fewer are thicker, so that the line they make is as dark.
    let stout = 1.9 - 0.9 * fine;
    for (rim, many, long, below) in [(up, 14 + ((38. - 10. * masc) * fine) as usize, 0.66 - 0.29 * masc, false), (low, (26. * fine) as usize, 0.29 - 0.10 * masc, true)] {
        let on = |t: f32| { let x = t.clamp(0., 1.) * (rim.len() - 1) as f32; let k = (x as usize).min(rim.len() - 2); lerp(rim[k], rim[k + 1], x - k as f32) };
        let salt = if below { 500 } else { 0 };
        for i in 0..many {
            let i0 = i + salt;
            let t = 0.10 + 0.87 * (i as f32 + 0.35 * die(i0, 0)) / (many.max(2) - 1) as f32;
            let root = on(t);
            // Neighbours' tips lean to each other.
            let bunch = (i / 3) as f32 * 3. + 1.;
            let lean = (bunch - i as f32) * 0.045 + 0.03 * die(i0, 1);
            let o = unit(sub(root, mid));
            let along = unit(sub(on(t + 0.03), on(t - 0.03)));
            let fan = (t - 0.42) * 0.95;
            let rise = if below { -1. } else { 1. };
            let l = cm * long * (0.45 + 0.75 * ease(t / 0.55)) * (1. - 0.35 * ease((t - 0.88) / 0.12)) * (1. + 0.16 * die(i0, 2));
            let dir = unit(add(add(o, mul(along, fan)), [0., 0., rise * if below { 0.35 } else { -0.10 }]));
            let bend = |x: f32| -> V3 {
                let p = add(root, add(mul(dir, l * x * (1. - 0.12 * x)), mul(along, lean * cm * x)));
                [p[0], p[1], p[2] + rise * l * x * x * if below { 0.18 } else { 0.70 }]
            };
            let at = [add(root, mul(o, -0.02 * cm)), bend(0.45), bend(1.)];
            let thick = cm * stout * if below { 0.0050 } else { 0.0082 };
            let first = s.at.len() as u32;
            for (k, r) in [(0usize, 1.), (1, 0.75)] {
                let d = unit(sub(at[k + 1], at[k]));
                let a = unit(cross(d, [0., 0., 1.]));
                let b = cross(a, d);
                for j in 0..3 {
                    let (sn, cs) = (j as f32 * std::f32::consts::TAU / 3.).sin_cos();
                    s.at.push(add(at[k], add(mul(a, cs * r * thick), mul(b, sn * r * thick))));
                }
            }
            s.at.push(at[2]);
            with.extend([root; 7]);
            for j in 0..3u32 {
                let k = (j + 1) % 3;
                s.tris.extend([[first + j, first + k, first + 3 + k], [first + j, first + 3 + k, first + 3 + j], [first + 3 + j, first + 3 + k, first + 6]]);
            }
        }
    }
    // Their outsides outside.
    if let Some(t) = s.tris.first() {
        let c = mul(add(add(s.at[0], s.at[1]), s.at[2]), 1. / 3.);
        let [a, b, d] = t.map(|v| s.at[v as usize]);
        if dot(cross(sub(b, a), sub(d, a)), sub(a, c)) < 0. { s.tris.iter_mut().for_each(|t| t.swap(1, 2)) }
    }
    (s, with)
}

/// The small pink flesh in the inner corner of the left eye.
pub fn caruncle(corner: V3, mid: V3, cm: f32, fine: f32) -> Skin {
    let mut s = Skin::default();
    let o = unit(sub(corner, mid));
    let at = add(corner, add(mul(o, -0.07 * cm), [0.09 * cm, 0., -0.01 * cm]));
    let (n, m) = if fine < 0.5 { (3u32, 5u32) } else { (5, 8) };
    for i in 0..=n {
        let a = i as f32 / n as f32 * std::f32::consts::PI;
        for j in 0..m {
            let b = j as f32 / m as f32 * std::f32::consts::TAU;
            s.at.push(add(at, [-a.cos() * 0.15 * cm, a.sin() * b.cos() * 0.08 * cm, a.sin() * b.sin() * 0.08 * cm]));
        }
    }
    for i in 0..n {
        for j in 0..m {
            let (a, b, c, d) = (i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j);
            if i > 0 { s.tris.push([a, b, c]) }
            if i < n - 1 { s.tris.push([a, c, d]) }
        }
    }
    s.compact();
    let vol: f32 = s.tris.iter().map(|t| { let [a, b, c] = t.map(|v| sub(s.at[v as usize], at)); dot(a, cross(b, c)) }).sum();
    if vol < 0. { s.tris.iter_mut().for_each(|t| t.swap(1, 2)) }
    s
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn hair_grows_where_it_does() {
        // On the brow, not under it; on a jaw, not on a cheek bone, a lip or an ear; on the crown, not the forehead.
        // Hers lies higher, most of all past the pupil.
        let up = [0.1, 0.5, 0.75].map(|t| brow_at(t, 0.)[2] - brow_at(t, 1.)[2]);
        assert!(up[0] > 0. && up[1] > 0.25 && up[2] > up[0] + 0.2, "{up:?}");
        for m in [0., 0.5, 1.] { assert!(brow(brow_at(0.4, m), m) > 0.9, "{m}") }
        assert!(brow([3.2, -8.5, 0.4], 1.) == 0. && brow([0., -9., 6.], 1.) == 0.);
        assert!(beard([4., -6.5, -8.5], 3., 0.) > 0.8 && beard([4.5, -7.6, -2.5], 3., 0.) < 0.02 && beard([0.5, -10.3, -7.], 0.6, 0.) == 0. && beard([4., -6.5, -8.5], 3., 1.) == 0.);
        assert!(scalp([0., 2., 11.], 0.) > 0.95 && scalp([0., -9., 5.], 0.) == 0. && scalp([7., 1., 3.], 1.) == 0.);
        // The brow is one line with no leap in it, on the bone and round its end.
        for m in [0., 0.5, 1.] {
            let l: Vec<V3> = (0..=100).map(|i| brow_at(i as f32 / 100., m)).collect();
            let each: Vec<f32> = l.windows(2).map(|w| len(sub(w[1], w[0]))).collect();
            assert!(each.iter().all(|e| *e < 0.16), "{m}: {each:?}");
            // And none of it is lost where a long triangle lies under the skin.
            for i in [30, 50, 60, 70, 80] { let (p, o) = (l[i], ground().out(l[i])); assert!(brow(sub(p, mul(o, 0.2)), m) > 0.9, "{m} {i}") }
        }
        // Alike on both sides.
        assert_eq!(beard([-4., -6.5, -8.5], 3., 0.), beard([4., -6.5, -8.5], 3., 0.));
    }
}
