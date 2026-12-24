//! What lies on the ground in beds and hangs from edges: flowers, cushions of moss, vines, dead roots.

use super::plant::Plant;
use super::tree::Leaves;
use crate::model::curve::{between, frames, minus, outer, plus, small, times, turned, upright, way};
use crate::model::{Dice, Skin};
use crate::tex::noise;
use relay_mesh::math::{D3, V3};
use relay_mesh::Mesh;
use std::f64::consts::TAU;

pub const KINDS: [&str; 4] = ["flowers", "moss", "vines", "rootfall"];

/// Its height, its width as a share of that, how many of them, and its materials.
pub fn usual(kind: &str) -> (f64, f64, u32, &'static [&'static str]) {
    match kind {
        "flowers" => (0.22, 2.6, 34, &["Leaves", "Petals"]),
        "moss" => (0.07, 5., 2600, &["Moss"]),
        "vines" => (3., 0.6, 16, &["Bark", "Leaves"]),
        _ => (4., 0.9, 14, &["Bark"]),
    }
}

/// A round stick along places, thinner to its end.
fn stick(k: &mut Skin, p: &[D3], r: impl Fn(f64) -> f64, seg: usize, wind: impl Fn(f64) -> f32) {
    let line = frames(p, false, None);
    if line.len() < 2 { return }
    let n = line.len() - 1;
    let first = k.p.len();
    let around = TAU * r(0.);
    let vs: Vec<f32> = (0..=seg).map(|j| (around * j as f64 / seg as f64) as f32).collect();
    let us: Vec<f32> = line.iter().map(|f| f.run as f32).collect();
    let rings: Vec<Vec<V3>> = line.iter().enumerate().map(|(i, f)| { let r = r(i as f64 / n as f64); (0..seg).map(|j| { let (s, c) = (TAU * j as f64 / seg as f64).sin_cos(); small(plus(f.at, plus(times(f.x, c * r), times(f.y, s * r)))) }).collect() }).collect();
    k.rings(&rings, &us, &vs, false);
    k.wind.resize(first, 0.);
    for i in 0..=n { let w = wind(i as f64 / n as f64); k.wind.extend(std::iter::repeat_n(w, seg)) }
}

const FEWER: [(f64, f64); 4] = [(1., 1.), (0.5, 1.45), (0.2, 2.3), (0.08, 3.6)];

/// Stems out of low leaves, a flower on each, turned to the light; thick here and thin there.
fn flowers(s: &Plant, part: u8, level: u8) -> Leaves {
    let mut d = Dice::new(s.seed, 0xF10);
    let mut l = Leaves::default();
    let (share, larger) = FEWER[level.min(3) as usize];
    for _ in 0..s.n {
        let (r, a) = (d.next().powf(0.6) * s.wide / 2., d.from(0., TAU));
        let b: [f64; 9] = std::array::from_fn(|_| d.next());
        if b[8] > share { continue }
        let foot = [a.cos() * r, a.sin() * r, 0.];
        let h = s.high * (0.55 + 0.45 * b[0]) * (1. - 0.35 * (2. * r / s.wide).powi(2));
        let face = a + (b[1] - 0.5) * 2.;
        let bow = [face.cos() * h * 0.35 * b[2], face.sin() * h * 0.35 * b[2], h];
        let at = |t: f64| plus(foot, [bow[0] * t * t, bow[1] * t * t, h * t]);
        let own = b[3] as f32;
        if part == 0 {
            // A stem as one narrow leaf, and the leaves about its foot and up it.
            let side = [-face.sin(), face.cos(), 0.];
            for i in 0..3 {
                let (p, q) = (at(i as f64 / 3.), at((i + 1) as f64 / 3.));
                l.leaf(p, way(minus(q, p)), side, [crate::model::curve::long(minus(q, p)) * 1.05, h * 0.022 * larger], 0., false, [0., 0., 1.], [0.2 * i as f32, 0.2 * (i + 1) as f32], own, true);
            }
            let n = if level > 1 { 2 } else { 5 };
            for i in 0..n {
                let e = face + i as f64 * 2.4 + b[4];
                let t = if i < 3 { 0.03 } else { 0.18 * i as f64 - 0.3 };
                let dir = way([e.cos(), e.sin(), 0.35 + 0.5 * b[5]]);
                let size = s.high * (0.42 - 0.05 * i as f64) * larger.sqrt();
                l.leaf(at(t), dir, way([-dir[0] * 0.4, -dir[1] * 0.4, 1.]), [size, size * 0.30], 0.35, false, [0., 0., 1.], [0.1, 0.35], (own + 0.17 * i as f32).fract(), level > 0);
            }
        } else {
            // Its head: a few small flowers on short stalks.
            let up = way(plus([0., 0., 1.], times([b[5] - 0.5, b[6] - 0.5, 0.], 1.1)));
            let heads = if level > 1 { 1 } else { 3 + (b[7] * 3.) as usize };
            for j in 0..heads {
                let e = j as f64 * 2.4 + b[4] * TAU;
                let far = if j == 0 { 0. } else { s.high * (0.07 + 0.05 * (b[6] * 7.3 + j as f64 * 0.37).fract()) };
                let up = way(plus(up, times([e.cos(), e.sin(), 0.], if j == 0 { 0. } else { 0.7 })));
                let top = plus(at(1. - 0.10 * j as f64 * b[2]), times([e.cos(), e.sin(), 0.35], far));
                let x = upright(up);
                let size = s.high * (0.055 + 0.03 * b[7]) * larger * if level > 1 { 2.2 } else { 1. };
                let n = if level > 1 { 3 } else { 5 };
                for i in 0..n {
                    let out = turned(x, up, TAU * i as f64 / n as f64 + e);
                    let dir = way(plus(out, times(up, 0.25)));
                    l.leaf(top, dir, up, [size, size * if level > 1 { 1.2 } else { 0.95 }], 0.15, false, up, [0.5, 0.6], (own + 0.07 * i as f32 + 0.31 * j as f32).fract(), level > 0);
                }
            }
        }
    }
    l
}

/// A low cushion of short shoots, each standing off it.
fn moss(s: &Plant, level: u8) -> Mesh {
    let mut d = Dice::new(s.seed, 0x3055);
    let mut l = Leaves::default();
    let (share, larger) = FEWER[level.min(3) as usize];
    let half = s.wide / 2.;
    // Several humps run into one.
    let humps: Vec<(D3, f64)> = (0..5).map(|i| { let (a, r) = (d.from(0., TAU), if i == 0 { 0. } else { half * d.from(0.3, 0.62) }); ([a.cos() * r, a.sin() * r, 0.], half * if i == 0 { 0.72 } else { d.from(0.30, 0.48) }) }).collect();
    let high = |x: f64, y: f64| humps.iter().map(|(c, r)| { let q = ((x - c[0]).powi(2) + (y - c[1]).powi(2)) / (r * r); (1. - q).max(-0.4) * r / half }).fold(-1f64, f64::max);
    // What it is all made of, under its shoots.
    let mut k = Skin { soft: true, ..Default::default() };
    let (seg, rows) = ([36, 24, 14, 8][level.min(3) as usize], [9, 6, 4, 2][level.min(3) as usize]);
    let rim: Vec<f64> = (0..seg).map(|j| { let (y, x) = (TAU * j as f64 / seg as f64).sin_cos(); (1..=60).map(|i| half * i as f64 / 60.).take_while(|r| high(x * r, y * r) > 0.).last().unwrap_or(half * 0.1) }).collect();
    let bumpy = |x: f64, y: f64| 1. + 0.10 * noise::smooth([(x / half * 9.) as f32, (y / half * 9.) as f32, 0.3], s.seed as u32, [0; 3]) as f64;
    let mut rings: Vec<Vec<V3>> = (0..rows).map(|i| { let t = 1. - i as f64 / rows as f64; (0..seg).map(|j| { let (y, x) = (TAU * j as f64 / seg as f64).sin_cos(); let r = rim[j] * t; let (x, y) = (x * r, y * r); small([x, y, if i == 0 { -s.high * 0.1 } else { s.high * high(x, y).max(0.).sqrt() * 0.82 * bumpy(x, y) }]) }).collect() }).collect();
    rings.push(vec![small([0., 0., s.high * high(0., 0.).max(0.).sqrt() * 0.82])]);
    let us: Vec<f32> = (0..=rows).map(|i| (half * i as f64 / rows as f64) as f32).collect();
    let vs: Vec<f32> = (0..=seg).map(|j| (TAU * half * j as f64 / seg as f64) as f32).collect();
    k.rings(&rings, &us, &vs, false);
    let mut left = s.n;
    for _ in 0..s.n * 4 {
        if left == 0 { break }
        let (r, a) = (d.next().sqrt() * half, d.from(0., TAU));
        let (x, y) = (a.cos() * r, a.sin() * r);
        let z = high(x, y);
        if z < 0. { continue }
        left -= 1;
        let b: [f64; 5] = std::array::from_fn(|_| d.next());
        if b[4] > share { continue }
        let e = half * 0.05;
        let n = way([(high(x - e, y) - high(x + e, y)) * s.high, (high(x, y - e) - high(x, y + e)) * s.high, 2. * e]);
        let dir = way(plus(n, times([b[0] - 0.5, b[1] - 0.5, 0.2 * b[2]], 1.5)));
        let size = s.high * (0.13 + 0.12 * b[3]) * larger;
        l.leaf([x, y, s.high * z.sqrt() * 0.82 - size * 0.25], dir, upright(dir), [size, size * 0.45], 0.2, false, n, [0., 0.05], b[2] as f32, true);
    }
    let mut out = k.mesh();
    out.append(&l.mesh());
    out
}

/// Strands that come over an edge at the origin, along x, and hang down its face, which looks to -y.
fn hangs(s: &Plant, part: u8, level: u8) -> (Skin, Leaves) {
    let mut d = Dice::new(s.seed, 0x4A6);
    let (mut k, mut l) = (Skin { soft: true, ..Default::default() }, Leaves::default());
    let (share, larger) = FEWER[level.min(3) as usize];
    let dead = s.kind == "rootfall";
    let mut todo: Vec<(D3, f64, f64, bool)> = (0..s.n).map(|i| {
        let x = ((i as f64 + 0.5) / s.n as f64 - 0.5 + d.from(-0.03, 0.03)) * s.wide;
        ([x, s.wide * d.from(0.05, 0.22), 0.], s.high * d.from(0.35, 1.) * (1. - 0.4 * (2. * x / s.wide).powi(2)), if dead { s.high * d.from(0.005, 0.016) } else { s.high * 0.0022 }, true)
    }).collect();
    while let Some((from, long, r, first)) = todo.pop() {
        let steps = if dead { 26 } else { 18 };
        let wild = d.from(0., 100.) as f32;
        let n = |t: f64, k: u32| noise::smooth([(t * if dead { 3.4 } else { 2.2 }) as f32 + wild, 0.4, 0.8], s.seed as u32 ^ k, [0; 3]) as f64;
        let mut p = vec![from];
        // To the edge and over its lip, a hand off the stone.
        let off = -(r * 2.2 + s.high * 0.012);
        if first { p.extend([0.5, 0.95].map(|t| [from[0] + 0.1 * s.wide * 0.3 * n(t, 5), from[1] * (1. - t), r * 0.9])); p.push([from[0] + 0.03 * s.wide * n(1., 5), off * 0.75, -r * 0.3]) }
        let head = p.len() - 1;
        for i in head..head + steps {
            let t = (i + 1 - head) as f64 / steps as f64;
            let q = p[i];
            let sway = if dead { 0.75 } else { 0.28 };
            let dir = way([n(t, 1) * sway, n(t, 2) * sway * 0.45 + ((off * 1.6 - q[1]) / (s.high * 0.05)).clamp(-1., 1.) * 0.5, -1.]);
            p.push(plus(q, times(dir, long / steps as f64)));
        }
        let kept = d.next() < share.max(0.3);
        if part == 0 && kept && (level < 2 || dead) {
            let knots = |t: f64| 1. + if dead { 0.22 * n(t * 3., 3) } else { 0. };
            stick(&mut k, &p, |t| r * larger.sqrt() * (1. - t * 0.92).powf(0.7) * knots(t), if dead { [9, 6, 4, 3][level.min(3) as usize] } else { 3 }, |t| if dead { 0.10 * t as f32 } else { 0.7 * t as f32 });
        }
        if dead {
            if r > s.high * 0.004 { for _ in 0..2 { let i = head + 3 + (d.next() * 14.) as usize; todo.push((p[i], long * d.from(0.2, 0.5), r * d.from(0.35, 0.6), false)) } }
            continue;
        }
        let count = (long / (s.high * 0.018).max(0.03)) as usize;
        for i in 0..count {
            let b: [f64; 6] = std::array::from_fn(|_| d.next());
            if part == 0 || b[5] > share { continue }
            let t = (i as f64 + b[0]) / count as f64;
            let x = t * steps as f64;
            let j = head + (x as usize).min(steps - 1);
            let at = between(p[j], p[j + 1], x - x.floor());
            let a = i as f64 * 2.4 + b[1];
            // Out from the face, and down.
            let dir = way([a.cos() * 0.9, -0.55 - 0.4 * a.sin().abs(), -0.55 + 0.5 * b[2]]);
            let up = way(plus(outer(dir, outer([0., -0.3, 1.], dir)), [0., 0., 0.2]));
            let size = (0.055 + 0.045 * b[3]) * (s.high / 3.).powf(0.35) * larger;
            l.leaf(at, dir, up, [size, size * 0.72], 0.3, false, way([dir[0] * 0.4, -0.8, 0.5]), [0.4 + 0.5 * t as f32, 0.6 + 0.4 * t as f32], b[4] as f32, level > 0);
        }
    }
    (k, l)
}

pub fn bed(s: &Plant, part: u8, level: u8) -> Mesh {
    match s.kind.as_str() {
        "flowers" => flowers(s, part, level).mesh(),
        "moss" => moss(s, level),
        _ => { let (k, l) = hangs(s, part, level); if part == 0 { if k.tris.is_empty() { l.mesh() } else { k.mesh() } } else { l.mesh() } }
    }
}
