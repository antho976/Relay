//! Hair long enough to have a shape: the locks of a ruff and a brush, a mane, a forelock, a horse's
//! tail. Meshes, as a person's locks are (`rig/human/hair.rs`), each going with the skin under it.
//! They are materials of their own, `Fur` and `Hair`, so that strands can take their place.

use super::bits;
use super::build::{place, Plan};
use super::coat::Hide;
use super::hang::{self, Bones};
use super::head::{ease, Head};
use super::strewn::Strewn;
use crate::rig::human::field::{Field, Part};
use crate::rig::human::skin::Skin;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, len, lerp, mul, sub, unit, V3};

/// Locks with what they hang on and how they are lit.
#[derive(Default)]
pub struct Locks {
    pub skin: Skin,
    pub hang: Vec<Vec<(u16, f32)>>,
    pub up: Vec<V3>,
}

impl Locks {
    fn join(&mut self, s: Skin, up: Vec<V3>, hang: Vec<Vec<(u16, f32)>>) {
        bits::join(&mut self.skin, s);
        self.up.extend(up);
        self.hang.extend(hang);
    }
}

fn die(i: usize, k: u32, seed: u32) -> f32 {
    let mut h = (i as u32).wrapping_mul(0x9e37_79b9) ^ k.wrapping_mul(0x85eb_ca6b) ^ seed.wrapping_mul(0xc2b2_ae35);
    h = (h ^ (h >> 16)).wrapping_mul(0x7feb_352d);
    h = (h ^ (h >> 15)).wrapping_mul(0x846c_a68b);
    ((h ^ (h >> 16)) >> 8) as f32 / (1 << 24) as f32
}

/// The skin's distance and its outward way on both sides of the middle.
fn off(f: &Field, p: V3) -> f32 {
    f.at([p[0].abs(), p[1], p[2]])
}

fn out(f: &Field, p: V3) -> V3 {
    let g = unit(f.slope([p[0].abs(), p[1], p[2]], 0.004));
    if p[0] < 0. { [-g[0], g[1], g[2]] } else { g }
}

/// Hair goes with the skin under it, however far its end stands off.
fn held(f: &Field, h: &Head, p: &Plan, bones: &Bones, at: &[V3]) -> Vec<Vec<(u16, f32)>> {
    let on: Vec<V3> = at.iter().map(|q| (0..3).fold(*q, |q, _| sub(q, mul(out(f, q), off(f, q).max(0.))))).collect();
    hang::hang(f, p, h, bones, &on)
}

/// A lock's upper side alone, which lies on what is under it: three across at its root, four in its
/// middle, and from there three points, none as long as the next. `ends`: how far each goes, of the whole.
fn blade(line: &[V3], over: &[V3], wide: f32, high: f32, ends: [f32; 3]) -> (Skin, Vec<V3>) {
    let mut s = Skin::default();
    let mut up = Vec::new();
    let n = line.len() - 1;
    let at = |t: f32| { let x = t.clamp(0., 1.) * n as f32; let i = (x as usize).min(n - 1); (lerp(line[i], line[i + 1], x - i as f32), unit(lerp(over[i], over[i + 1], x - i as f32)), unit(sub(line[i + 1], line[i]))) };
    for (t, w, across) in [(0., 0.72, [-1., 0., 1.].as_slice()), (0.42, 1., &[-1., -0.36, 0.36, 1.])] {
        let (p, o, along) = at(t);
        let side = unit(cross(o, along));
        for k in across {
            s.at.push(add(p, add(mul(side, wide * w * k), mul(o, high * (1. - k * k) * if t > 0. { 1. } else { 0.3 }))));
            up.push(unit(add(o, mul(side, 0.22 * k))));
        }
    }
    s.tris.extend([[0, 4, 1], [0, 3, 4], [1, 4, 5], [1, 5, 2], [2, 5, 6]]);
    for (i, e) in ends.iter().enumerate() {
        let (p, o, along) = at(*e);
        let side = unit(cross(o, along));
        let k = i as f32 - 1.;
        s.at.push(add(p, mul(side, wide * (0.80 - 0.25 * e) * k)));
        up.push(unit(add(o, mul(side, 0.22 * k))));
        s.tris.push([4 + i as u32, 3 + i as u32, 7 + i as u32]);
    }
    (s, up)
}

/// Triangles in a lock of fur.
const EACH: f32 = 8.;

/// A lock's skin, the way it faces, what each of its points hangs on.
type Lock = (Skin, Vec<V3>, Vec<Vec<(u16, f32)>>);

#[allow(clippy::too_many_arguments)]
/// Locks where the coat is long: on the ruff, the chest, the breeches, the tail. Of about so many triangles.
pub fn fur(f: &Field, h: &Head, hide: &Hide, p: &Plan, bones: &Bones, skin: &Skin, tris: f32, seed: u32) -> Option<Locks> {
    let thick = |q: V3| p.coat_at(q, h.of_place(q));
    // On the head only what is behind the eyes: the face is short.
    let on = |t: usize| { let c = mul(skin.tris[t].iter().fold([0.; 3], |s, v| add(s, skin.at[*v as usize])), 1. / 3.); let q = h.of_place(c); thick(c) > 0.011 && !(q[1] > 0.46 && q[0].abs() < 0.8) && h.in_ear(c) < 0.5 && f.from_part([c[0].abs(), c[1], c[2]], |x| x == Part::Ear) > 0.004 };
    let size = |q: V3| (thick(q) * 0.70).clamp(0.013, 0.046);
    // As large as so many need to be to cover it all.
    let of: Vec<(f32, f32)> = (0..skin.tris.len()).filter(|t| on(*t)).map(|t| { let c = skin.tris[t].map(|v| skin.at[v as usize]); let n = cross(sub(c[1], c[0]), sub(c[2], c[0])); (len(n) / 2., size(mul(add(add(c[0], c[1]), c[2]), 1. / 3.))) }).collect();
    let many = |k: f32| of.iter().map(|(a, s)| a / (s * k).powi(2)).sum::<f32>() * 0.95;
    let big = (many(1.) * EACH / tris.max(EACH)).sqrt().max(1.);
    let size = |q: V3| size(q) * big;
    let roots = Strewn::over(&skin.at, &skin.tris, &on, &|q, n| (size(q), hide.lie(q, n).0), 1., seed);
    if roots.spots.is_empty() { return None }
    let locks: Vec<Lock> = roots.spots.par_iter().enumerate().map(|(i, s)| {
        let r = |k: u32| die(i, k, seed);
        let k = thick(s.at);
        let long = s.size * (2.7 + 1.3 * r(0));
        let rows = 3;
        let (mut q, mut line, mut over) = (s.at, Vec::new(), Vec::new());
        let bend = (r(1) - 0.5) * 0.5;
        for j in 0..=rows {
            let t = j as f32 / rows as f32;
            let n = out(f, q);
            // Out of the coat at its root, standing off it at its end.
            let gap = k * (-0.10 + (0.30 + 0.34 * r(2)) * t * t);
            q = add(q, mul(n, gap - off(f, q)));
            line.push(q);
            over.push(n);
            let w = hide.lie(q, n).0;
            let w = unit(add(w, mul(cross(n, w), bend * t)));
            q = add(q, mul(w, long / rows as f32));
        }
        let ends = [0.70 + 0.22 * r(4), 0.88 + 0.12 * r(5), 0.70 + 0.22 * r(6)];
        let (skin, up) = blade(&line, &over, s.size * (0.52 + 0.2 * r(3)), k * 0.12, ends);
        let hang = held(f, h, p, bones, &skin.at);
        (skin, up, hang)
    }).collect();
    let mut l = Locks::default();
    locks.into_iter().for_each(|(s, up, w)| l.join(s, up, w));
    // None goes into the floor.
    l.skin.at.iter_mut().for_each(|q| q[2] = q[2].max(0.003));
    Some(l)
}

/// A lock that is seen from both sides, lit as the whole it is part of.
fn whole(line: &[V3], over: &[V3], wide: f32, thick: f32) -> (Skin, Vec<V3>) {
    let s = crate::rig::human::hair::lock(line, over, wide, thick, false);
    let n = line.len();
    let up = (0..s.at.len()).map(|v| { let i = (v / 3).min(n - 1); unit(add(over[i], mul(unit(sub(s.at[v], line[i])), 0.35))) }).collect();
    (s, up)
}

/// The line inside a neck that a mane grows along, over the poll and on to between the ears, with what is over it.
pub fn crest(p: &Plan, h: &Head) -> Vec<(V3, V3)> {
    let neck = super::body::neck_line(p);
    let normal = |i: usize| { let (a, b) = (neck[i.saturating_sub(1)], neck[(i + 1).min(neck.len() - 1)]); unit([0., b[2] - a[2], a[1] - b[1]]) };
    let mut line: Vec<(V3, V3)> = (0..neck.len()).map(|i| (neck[i], normal(i))).collect();
    if let Some(poll) = line.last_mut() { poll.1 = unit(add(poll.1, h.up)) }
    line.push((h.p(0., 0.11, 0.), h.up));
    line
}

/// Locks of a mane, a forelock and a tail, and the triangles of one.
const MANE: [usize; 3] = [120, 26, 96];
const LOCK: f32 = 50.;

/// What share of its long locks a body has within so many triangles, each the wider for it; and what they take.
pub fn of_mane(p: &Plan, tris: f32) -> (f32, f32) {
    let all = LOCK * (if p.mane > 0. { MANE[0] + MANE[1] } else { 0 } + if p.brush.is_empty() { 0 } else { MANE[2] }) as f32;
    if all <= 0. { return (1., 0.) }
    let share = (tris / all).clamp(0.3, 1.);
    (share, share * all)
}

/// A mane down one side of the neck, a forelock between the ears, and the hair of the tail; `share` of their locks.
pub fn mane(f: &Field, h: &Head, p: &Plan, bones: &Bones, share: f32, seed: u32) -> Option<Locks> {
    let (of, wider) = (|k: usize| (MANE[k] as f32 * share).round() as usize, 1. / share);
    let mut l = Locks::default();
    if p.mane > 0. {
        // Up the crest, over the poll and on to between the ears, with what is over it at each place.
        let line = crest(p, h);
        let far: Vec<f32> = line.iter().scan((0f32, line[0].0), |s, x| { s.0 += len(sub(x.0, s.1)); s.1 = x.0; Some(s.0) }).collect();
        let at = |t: f32| { let x = t.clamp(0., 1.) * far[far.len() - 1]; let i = far.windows(2).position(|w| x <= w[1]).unwrap_or(far.len() - 2); let k = (x - far[i]) / (far[i + 1] - far[i]).max(1e-6); (lerp(line[i].0, line[i + 1].0, k), unit(lerp(line[i].1, line[i + 1].1, k))) };
        let many = of(0);
        for i in 0..many {
            let r = |k: u32| die(i, k, seed + 5);
            let t = 0.07 + 0.92 * (i as f32 + 1.5 * r(0)) / (many as f32 + 1.);
            let (c, over) = at(t);
            // Out to the crest.
            let mut z = 0.;
            while z < 0.4 && off(f, add(c, mul(over, z))) < 0. { z += 0.004 }
            let mut q = add(add(c, mul(over, z - 0.017)), [(r(1) - 0.5) * 0.016, 0., 0.]);
            // A few fall to the other side; the hair is shorter at the withers and at the poll.
            let side = if r(2) < 0.06 { -1. } else { 1. };
            let long = p.mane * (0.62 + 0.55 * r(3)) * (0.45 + 0.55 * ease(t * 3.2)) * (0.72 + 0.28 * ease((1. - t) * 6.));
            let rows = 6;
            let mut way = unit(add(mul(over, 0.55), [0.75 * side, 0., 0.]));
            let (mut path, mut up) = (Vec::new(), Vec::new());
            for j in 0..=rows {
                let n = out(f, q);
                let gap = 0.003 + 0.013 * r(4) + 0.004 * j as f32 / rows as f32;
                let d = off(f, q);
                if j > 0 && d < gap { q = add(q, mul(n, gap - d)) }
                path.push(q);
                up.push(n);
                let fall = unit([0.10 * side, 0.10 + 0.45 * (r(5) - 0.5), -1.]);
                way = unit(add(mul(way, 0.42), mul(fall, 0.62)));
                q = add(q, mul(way, long / rows as f32));
            }
            let (s, n) = whole(&path, &up, 0.021 * wider * (0.8 + 0.6 * r(6)), 0.0055);
            let w = held(f, h, p, bones, &s.at);
            l.join(s, n, w);
        }
        for i in 0..of(1) {
            let r = |k: u32| die(i, k, seed + 9);
            let x = (i as f32 / (of(1) - 1) as f32 - 0.5) * 0.11;
            let mut q = h.p(x, 0.03 + 0.03 * r(0), h.outline(0.04)[0] * 0.98);
            let long = p.mane * (0.60 + 0.55 * r(1)) * (1. - 5. * x.abs());
            let mut way = unit(add(mul(h.ahead, 0.7), mul(h.up, 0.6)));
            let (mut path, mut up) = (Vec::new(), Vec::new());
            for j in 0..=6 {
                let n = out(f, q);
                let d = off(f, q);
                let gap = 0.002 + 0.010 * r(2);
                if j > 0 && d < gap { q = add(q, mul(n, gap - d)) }
                path.push(q);
                up.push(n);
                way = unit(add(mul(way, 0.4), [x * 0.9 + 0.22 * (r(4) - 0.5), -0.10, -0.6]));
                q = add(q, mul(way, long / 6.));
            }
            let (s, n) = whole(&path, &up, 0.015 * wider * (0.8 + 0.6 * r(3)), 0.0045);
            let w = held(f, h, p, bones, &s.at);
            l.join(s, n, w);
        }
    }
    if !p.brush.is_empty() {
        // Round a line down the dock and on past its end.
        let mut mid: Vec<V3> = p.tail.iter().map(|t| place(t[0], t[1], 0.)).collect();
        let dock = mid.len() - 1;
        mid.extend(&p.brush);
        let n = mid.len() - 1;
        let at = |s: f32| { let x = s.clamp(0., 1.) * n as f32; let i = (x as usize).min(n - 1); lerp(mid[i], mid[i + 1], x - i as f32) };
        let skin = |s: f32| { let x = s * n as f32; let i = (x as usize).min(dock); if i < dock { p.tail[i][2] + (p.tail[i + 1][2] - p.tail[i][2]) * (x - i as f32) } else { 0. } };
        let r_at = |s: f32| skin(s).max(0.012) + p.bushy * (ease(s * 2.2) * (1. - 0.72 * ease((s - 0.55) / 0.45)));
        // What is behind the locks.
        let rows = 14;
        let core: Vec<V3> = (0..=rows).map(|i| at(0.10 + 0.82 * i as f32 / rows as f32)).collect();
        let thick: Vec<[f32; 2]> = (0..=rows).map(|i| { let r = r_at(0.10 + 0.82 * i as f32 / rows as f32) * if i == rows { 0.25 } else { 0.72 }; [r * 0.8, r] }).collect();
        let s = bits::tube(&core, &thick, [0., 1., 0.3], 9);
        let up = vec![[0.; 3]; s.at.len()];
        let w = s.at.iter().map(|q| bones.tail(*q)).collect();
        l.join(s, up, w);
        for i in 0..of(2) {
            let r = |k: u32| die(i, k, seed + 13);
            let a = i as f32 * 2.399_963;
            let from = 0.03 + 0.45 * r(0) * r(0);
            let to = 0.72 + 0.30 * r(1);
            let ring = 0.70 + 0.42 * r(2);
            let rows = 7;
            let (path, up): (Vec<V3>, Vec<V3>) = (0..=rows).map(|j| {
                let t = j as f32 / rows as f32;
                let s = from + (to - from) * t;
                let along = unit(sub(at((s + 0.02).min(1.)), at(s - 0.02)));
                let x = [1., 0., 0.];
                let y = unit(cross(along, x));
                let a = a + 0.5 * (r(3) - 0.5) * t;
                let d = add(mul(x, a.cos() * 0.82), mul(y, a.sin()));
                (add(at(s), mul(d, r_at(s) * ring * ease(t * 3. + 0.30))), unit(d))
            }).unzip();
            let (s, n) = whole(&path, &up, p.bushy * wider.sqrt() * (0.42 + 0.3 * r(4)), 0.007);
            let w = s.at.iter().map(|q| bones.tail(*q)).collect();
            l.join(s, n, w);
        }
    }
    (!l.skin.at.is_empty()).then_some(l)
}
