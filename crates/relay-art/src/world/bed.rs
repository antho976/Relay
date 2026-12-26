//! What lies on the ground in beds and hangs from edges: flowers, cushions of moss, fallen leaves, a fallen trunk, vines, dead roots.

use super::plant::Plant;
use super::tree::Leaves;
use crate::model::curve::{between, frames, minus, outer, plus, small, times, turned, upright, way};
use crate::model::{Dice, Skin};
use crate::tex::{leafage, noise};
use relay_mesh::math::{D3, V3};
use relay_mesh::Mesh;
use std::f64::consts::TAU;

pub const KINDS: [&str; 7] = ["flowers", "moss", "litter", "log", "snag", "vines", "rootfall"];

/// Its height, its width as a share of that, how many of them, and its materials.
pub fn usual(kind: &str) -> (f64, f64, u32, &'static [&'static str]) {
    match kind {
        "flowers" => (0.22, 2.6, 34, &["Leaves", "Petals"]),
        "moss" => (0.07, 5., 2600, &["Moss"]),
        "litter" => (0.09, 11., 70, &["Leaves", "Bark"]),
        "log" => (0.55, 8., 6, &["Bark", "Wood"]),
        "snag" => (2.2, 0.36, 3, &["Bark", "Wood"]),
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
    let ragged = |x: f64, y: f64| 0.34 * noise::smooth([(x / s.wide * 5.) as f32, (y / s.wide * 5.) as f32, 0.9], s.seed as u32 ^ 5, [0; 3]) as f64 + 0.18 * noise::smooth([(x / s.wide * 13.) as f32, (y / s.wide * 13.) as f32, 0.2], s.seed as u32 ^ 6, [0; 3]) as f64;
    let mut l = Leaves::default();
    let (share, larger) = FEWER[level.min(3) as usize];
    let half = s.wide / 2.;
    // Several humps run into one.
    let humps: Vec<(D3, f64)> = (0..7).map(|i| { let (a, r) = (d.from(0., TAU), if i == 0 { 0. } else { half * d.from(0.3, 0.62) }); ([a.cos() * r, a.sin() * r, 0.], half * if i == 0 { 0.72 } else { d.from(0.30, 0.48) }) }).collect();
    let high = |x: f64, y: f64| humps.iter().map(|(c, r)| { let q = ((x - c[0]).powi(2) + (y - c[1]).powi(2)) / (r * r); (1. - q).max(-0.4) * r / half }).fold(-1f64, f64::max) + ragged(x, y) * 0.6 * ((x * x + y * y) / (half * half)).min(1.);
    // It thins out to nothing at its edge, as a skin does, and has one that goes down into what it grows on.
    let rise = |x: f64, y: f64| s.high * high(x, y).max(0.).powf(0.85) * 1.05;
    // What it is all made of, under its shoots.
    let mut k = Skin { soft: true, ..Default::default() };
    let (seg, rows) = ([72, 36, 14, 8][level.min(3) as usize], [18, 8, 4, 2][level.min(3) as usize]);
    let rim: Vec<f64> = (0..seg).map(|j| { let (y, x) = (TAU * j as f64 / seg as f64).sin_cos(); (1..=60).map(|i| half * i as f64 / 60.).take_while(|r| high(x * r, y * r) > 0.).last().unwrap_or(half * 0.1) }).collect();
    let bumpy = |x: f64, y: f64| 0.86 + 0.30 * noise::smooth([(x / half * 7.) as f32, (y / half * 7.) as f32, 0.3], s.seed as u32, [0; 3]) as f64 + 0.34 * noise::smooth([(x / half * 17.) as f32, (y / half * 17.) as f32, 0.6], s.seed as u32 ^ 9, [0; 3]) as f64;
    let mut rings: Vec<Vec<V3>> = (0..rows).map(|i| { let t = if i == 0 { 0.96 } else { 1. - (i - 1) as f64 / (rows - 1) as f64 }; (0..seg).map(|j| { let (y, x) = (TAU * j as f64 / seg as f64).sin_cos(); let r = rim[j] * t; let (x, y) = (x * r, y * r); small([x, y, if i == 0 { -s.high * 0.65 } else { rise(x, y) * bumpy(x, y) }]) }).collect() }).collect();
    rings.push(vec![small([0., 0., rise(0., 0.)])]);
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
        // Most lie nearly down: a stand of upright ones keeps the sky from itself, and is black in the shade.
        let dir = way(plus(n, times([b[0] - 0.5, b[1] - 0.5, 0.1 * b[2]], 3.6)));
        let size = s.high * (0.11 + 0.10 * b[3]) * larger;
        let size = size * (0.45 + 0.55 * z.min(0.4) / 0.4);
        l.leaf([x, y, rise(x, y) - size * 0.3], dir, upright(dir), [size, size * 0.45], 0.2, false, n, [0., 0.05], b[2] as f32, true);
    }
    let mut out = k.mesh();
    out.append(&l.mesh());
    out
}

/// One fallen leaf from its stalk's foot along `dir`: an egg's outline or an oak's lobes, `curl`ed along it, across it and twisted.
#[allow(clippy::too_many_arguments)]
fn curled(l: &mut Leaves, at: D3, dir: D3, up: D3, [long, wide]: [f64; 2], [bow, roll, twist]: [f64; 3], oak: bool, own: f32) {
    const EGG: &[[f64; 2]] = &[[0., 0.012], [0.16, 0.012], [0.22, 0.13], [0.34, 0.25], [0.50, 0.30], [0.66, 0.255], [0.82, 0.145], [0.93, 0.05], [1., 0.]];
    const OAK: &[[f64; 2]] = &[[0., 0.012], [0.13, 0.014], [0.20, 0.09], [0.28, 0.19], [0.34, 0.12], [0.45, 0.27], [0.53, 0.155], [0.65, 0.29], [0.74, 0.16], [0.85, 0.20], [0.95, 0.12], [1., 0.]];
    let (side, line) = (way(outer(dir, up)), if oak { OAK } else { EGG });
    let mut rows: Vec<[(u32, [f32; 2]); 3]> = Vec::new();
    for [t, w] in line {
        let q = t - 0.45;
        rows.push([-1., 0., 1.].map(|x| {
            // Its edges are higher than its middle, and so are its tip and its foot, as it dried.
            let e = x * w;
            let (sn, cs) = (twist * q).sin_cos();
            let z = bow * q * q + roll * e * e * 2.4 + 0.02 * (t * 23. + x * 2.).sin() * (w * 4.).min(1.);
            let (y, z) = (e * cs * (1. - 0.35 * roll * e.abs()) * wide, z * long + e * sn * wide);
            let i = l.k.blown(small(plus(at, plus(times(dir, long * q), plus(times(side, y), times(up, z))))), 0.03 * t.abs() as f32);
            l.ways.push(small(way(plus(times(up, 1.), times(side, -x * roll * w * 2.2)))));
            (i, [*t as f32, (0.5 + e) as f32])
        }));
    }
    for r in rows.windows(2) {
        let ([a, b, c], [d, e, f]) = (r[0], r[1]);
        for t in [[a, b, e], [a, e, d], [b, c, f], [b, f, e]] { l.k.tri([t[0].0, t[2].0, t[1].0], [t[0].1, t[2].1, t[1].1]); l.own.push(own) }
    }
}

/// Leaves that fell, curled as they dried, one on another; broken twigs among them. `high` is a leaf's length.
fn litter(s: &Plant, part: u8, level: u8) -> (Skin, Leaves) {
    let mut d = Dice::new(s.seed, 0x117E);
    let (mut k, mut l) = (Skin { soft: true, ..Default::default() }, Leaves::default());
    let (share, larger) = FEWER[level.min(3) as usize];
    for i in 0..s.n {
        let b: [f64; 10] = std::array::from_fn(|_| d.next());
        // Most in the middle, fewer and fewer out to its rim: a patch has no edge.
        let (r, a) = ((-(1. - 0.985 * b[0]).ln() / 4.2).sqrt() * s.wide / 2. * 1.15, TAU * b[1]);
        let at = [a.cos() * r, a.sin() * r, s.high * (0.04 + 0.16 * b[2] * (1. - 2. * r / s.wide).max(0.))];
        if part == 0 && b[3] <= share {
            let e = TAU * b[4];
            let up = way([0.34 * (b[5] - 0.5), 0.34 * (b[6] - 0.5), 1.]);
            let dir = way([e.cos(), e.sin(), 0.22 * (b[7] - 0.35)]);
            let size = s.high * (0.7 + 0.6 * b[8]) * larger;
            let was = l.k.uv.len();
            // Its two sides stand up, and its tip as often as it lies.
            if level > 0 { l.leaf(at, dir, up, [size, size * (0.42 + 0.22 * b[9])], (b[7] - 0.6) * 0.7, b[5] > 0.55, [0., 0., 1.], [0., 0.05], b[8] as f32, level > 1) }
            else { curled(&mut l, at, dir, up, [size, size * (0.8 + 0.4 * b[9])], [(b[7] - 0.35) * 1.1, 0.25 + 0.9 * b[2], (b[6] - 0.5) * 1.3], s.seed.is_multiple_of(3) || b[5] > 0.8, b[8] as f32) }
            // Which of the scanned ones is on it: two of last year's to one that is new.
            let (tile, by) = (leafage::fell_at(if b[9] < 0.34 { (b[9] * 11.7) as usize } else { 4 + (b[9] * 91.) as usize % 4 }), if level > 0 { 1.7 } else { 2.9 });
            for uv in &mut l.k.uv[was..] { *uv = leafage::on(tile, 0.04 + 0.92 * uv[0] as f64, (uv[1] as f64 - 0.5) * by) }
        }
        if part == 1 && i % 7 == 0 && (level < 2 || i % 21 == 0) {
            let (e, long) = (TAU * b[4], s.high * (1.2 + 3.2 * b[8]));
            let bend = (b[7] - 0.5) * 0.5;
            let p: Vec<D3> = (0..6).map(|j| { let t = j as f64 / 5. - 0.5; plus(at, [e.cos() * t * long - e.sin() * bend * t * t * long, e.sin() * t * long + e.cos() * bend * t * t * long, s.high * (0.10 + 0.10 * b[6] * (t * 5.).sin())]) }).collect();
            stick(&mut k, &p, |t| s.high * (0.035 + 0.05 * b[9]) * (1. - 0.6 * t), [6, 5, 4, 3][level.min(3) as usize], |_| 0.);
        }
    }
    (k, l)
}

/// A trunk that fell and lies along x, sunk a little, broken off at both its ends, what is left of its branches on it.
/// `high`: how thick it is; `wide`: how long. A snag is what still stands of one: its foot in the ground, broken off at `high`.
fn log(s: &Plant, part: u8, level: u8) -> Skin {
    let mut d = Dice::new(s.seed, 0x106);
    let mut k = Skin { soft: true, ..Default::default() };
    let l_ = level.min(3) as usize;
    let stands = s.kind == "snag";
    let (r0, long) = if stands { (s.wide / 2., s.high) } else { (s.high / 2., s.wide) };
    // Near by its bark is ribs and clefts, and it lies in plates that have come off here and there.
    let near = level == 0 && r0 > 0.12;
    let (seg, steps) = if near { (((TAU * r0 / 0.034) as usize).clamp(56, 200), ((long / 0.07) as usize).clamp(44, 220)) } else { ([56, 28, 14, 8][l_], [44, 24, 12, 6][l_]) };
    let n = |p: [f64; 3], k: u32| noise::smooth(small(p), s.seed as u32 ^ k, [0; 3]) as f64;
    let mid = |t: f64| -> D3 {
        if stands { return [(t - 0.5) * long, long * 0.05 * n([t * 1.7, 0.3, 0.], 1), long * 0.05 * n([t * 1.7, 0.7, 0.], 2)] }
        // It sags between what it lies on, and winds as it grew.
        [(t - 0.5) * long, long * 0.05 * n([t * 2.2, 0.3, 0.], 1), r0 * (0.80 + 0.24 * n([t * 3.1, 0.7, 0.], 2) - 0.22 * t)]
    };
    let thick = |t: f64, a: f64| {
        // Swollen toward its foot, ribbed along, here and there a knot.
        let foot = (-t * long / (r0 * 2.2)).exp();
        let rib = n([a.cos() * 2.1, a.sin() * 2.1, t * long / r0 * 0.10], 3);
        let foot = if stands { foot * (1.2 + 1.1 * (a * 4. + s.seed as f64).cos().max(-0.2)) } else { foot };
        // Knots, each a swelling where a branch was.
        let knot = (n([a.cos() * 1.9 + 7., a.sin() * 1.9, t * long / r0 * 0.55], 8) - 0.42).max(0.) * 0.8;
        let r = r0 * (1.06 - if stands { 0.12 } else { 0.42 } * t + foot * (0.18 + 0.30 * rib.max(0.))) * (1. + 0.10 * rib + knot + 0.035 * n([a.cos() * 5., a.sin() * 5., t * long / r0 * 0.5], 4));
        if !near { return r }
        let bare = (n([a.cos() * r0 * 2.6, a.sin() * r0 * 2.6, t * long * 1.1], 9) * 9. - 2.6).clamp(0., 1.);
        let deep = 0.012 + 0.030 * r0.min(1.);
        r - bare * deep * 1.1 + deep * (1. - bare * 0.85) * super::tree::ribs([a.cos() * r, a.sin() * r], t * long, r, s.seed as u32)
    };
    // It broke, and was not sawn: splinters along its grain, longest at one side.
    let end = |a: f64, tail: bool| { let k = if tail { 5 } else { 6 }; let q = n([a.cos() * 3.2, a.sin() * 3.2, 0.], k) + 0.7 * n([a.cos() * 9., a.sin() * 9., 0.4], k); r0 * (0.55 * q + 0.45 * (a - k as f64).cos()) / long };
    let end = |a: f64, tail: bool| if stands { if tail { 0. } else { end(a, tail) * 1.5 + 0.10 * r0 / long } } else { end(a, tail) };
    // What stands is what lies, set on its foot, a little of it in the ground.
    let up = |p: D3| -> D3 { if stands { [p[1], p[2], p[0] + long * 0.5 - r0 * 0.12] } else { p } };
    let at = |t: f64, a: f64, much: f64| -> V3 { let c = mid(t); let r = thick(t.clamp(0., 1.), a) * much; small(up([c[0], c[1] + a.cos() * r, c[2] + a.sin() * r])) };
    let round = |f: &dyn Fn(f64) -> V3| -> Vec<V3> { (0..seg).map(|j| f(-TAU * j as f64 / seg as f64)).collect() };
    let vs: Vec<f32> = (0..=seg).map(|j| (TAU * r0 * j as f64 / seg as f64) as f32).collect();
    if part == 0 {
        let rings: Vec<Vec<V3>> = (0..=steps).map(|i| { let t = i as f64 / steps as f64; round(&|a| { let near = |d: f64| (1. - d * long / (r0 * 3.)).max(0.); at(t + end(a, true) * near(t) + end(a, false) * near(1. - t), a, 1.) }) }).collect();
        let us: Vec<f32> = (0..=steps).map(|i| (long * i as f64 / steps as f64) as f32).collect();
        k.rings(&rings, &us, &vs, false);
    } else {
        // Inside, it is rotten out: a hollow behind a rim of splinters.
        for tail in [true, false] {
            if stands && tail { continue }
            let t0 = if tail { 0. } else { 1. };
            let into = if tail { 1. } else { -1. } * r0 / long;
            let mut rings: Vec<Vec<V3>> = [(0., 1.), (0.12, 0.86), (0.55, 0.66), (1.0, 0.40)].iter().map(|(deep, much)| round(&|a| at(t0 + end(a, tail) * (1. - deep) + into * deep * (0.7 + 0.5 * n([a.cos() * 4., a.sin() * 4., *deep], 7)), a, *much))).collect();
            let c = mid(t0 + into * 1.15);
            rings.push(vec![small(up(c))]);
            // The hollow of one end goes the way its loops turn, and that of the other against it.
            if tail { rings.iter_mut().for_each(|r| r.reverse()) }
            let us: Vec<f32> = [0., 0.2, 0.7, 1.2, 1.7].iter().map(|x| (x * r0) as f32).collect();
            k.rings(&rings, &us, &vs, false);
        }
    }
    // Stubs of branches that broke, crooked as they grew: most are short. The bark goes over from the trunk to each in a collar,
    // and it ends in splinters round broken wood.
    let many = [26, 12, 6, 4][l_];
    for i in 0..s.n {
        let t = (i as f64 + d.from(0.15, 0.85)) / s.n as f64 * 0.8 + 0.15;
        let a = d.from(0.1, 0.9) * if stands { TAU } else { TAU / 2. };
        let out = way([d.from(0.1, 0.7), a.cos(), a.sin()]);
        let reach = r0 * (0.30 + 1.4 * d.next().powi(3));
        let r = r0 * d.from(0.10, 0.24);
        let deep = (thick(t, a) * 0.72).min(r0 * 0.6);
        let from = plus(mid(t), times(out, deep / out[1].hypot(out[2])));
        let skin = (thick(t, a) - deep) / out[1].hypot(out[2]);
        let whole = skin + r * 0.6 + reach;
        let w = i as f64 * 3.7;
        const RINGS: usize = 14;
        let p: Vec<D3> = (0..=RINGS).map(|j| {
            // Close together where it leaves the trunk.
            let q = (skin - r * 0.5 + (whole - skin + r * 0.5) * (j as f64 / RINGS as f64).powf(1.7)) / whole;
            let bent = [0u32, 1, 2].map(|c| reach * q * 0.42 * n([q * 1.9 + w, 0.2 + c as f64, 0.6], 11));
            plus(plus(plus(from, times(out, whole * q)), [0.25 * reach * q * q, 0., 0.15 * reach * q * q]), bent)
        }).collect();
        let line = frames(&p, false, None);
        if line.len() < 2 { continue }
        let last = line.len() - 1;
        let on = { let e = plus(line[last].at, times(line[last - 1].at, -1.)); way(e) };
        let lean = d.from(0., TAU);
        // How far each side of it goes on past its end, and what is left of its bark.
        let torn = |a: f64| r * (0.9 * n([a.cos() * 2.6 + w, a.sin() * 2.6, 0.3], 14) + 0.5 * n([a.cos() * 7. + w, a.sin() * 7., 0.9], 15) + 0.55 * (a - lean).cos());
        let wide = |q: f64, a: f64| {
            let q = (skin - r * 0.5 + (whole - skin + r * 0.5) * q.powf(1.7)) / whole;
            let past = (q * whole - skin + r * 0.15).max(0.);
            r * (1.05 - 0.3 * q + 1.0 * (-past / (r * 0.5)).exp()) * (1. + 0.16 * n([a.cos() * 1.6 + w, a.sin() * 1.6, q * whole / r * 0.5], 12) + 0.07 * n([a.cos() * 4.6 + w, a.sin() * 4.6, q * whole / r * 0.4], 13))
        };
        let ring = |f: usize, much: f64, along: &dyn Fn(f64) -> f64| -> Vec<V3> {
            let l = &line[f];
            (0..many).map(|j| { let a = TAU * j as f64 / many as f64; let r = wide(f as f64 / last as f64, a) * much;
                let p = plus(plus(l.at, plus(times(l.x, a.cos() * r), times(l.y, a.sin() * r))), times(on, along(a)));
                // Its foot lies on the trunk, whichever way that bends under it.
                let t = p[0] / long + 0.5;
                let c = mid(t);
                let (y, z) = (p[1] - c[1], p[2] - c[2]);
                let (far, there) = (y.hypot(z).max(1e-9), thick(t.clamp(0., 1.), z.atan2(y)) * [0.90, 0.985, 1.01, 1.05][f.min(3)]);
                let k = 1. + (there / far - 1.) * [1., 0.92, 0.6, 0.25, 0.][f.min(4)];
                small(up([p[0], c[1] + y * k, c[2] + z * k]))
            }).collect()
        };
        let vs: Vec<f32> = (0..=many).map(|j| (TAU * r * j as f64 / many as f64) as f32).collect();
        if part == 0 {
            let rings: Vec<Vec<V3>> = (0..=last).map(|f| { let k = ((f as f64 / last as f64 - 0.55) / 0.45).max(0.).powi(2); ring(f, 1., &|a| torn(a) * k) }).collect();
            let us: Vec<f32> = line.iter().map(|f| f.run as f32).collect();
            k.rings(&rings, &us, &vs, false);
        } else {
            let mut rings = vec![ring(last, 1., &torn)];
            if l_ < 2 { rings.extend([(0.82, 0.55, 0.10), (0.5, 0.75, 0.22), (0.22, 0.3, 0.16)].map(|(much, k, into)| ring(last, much, &|a| torn(a + 0.7 * (1. - much)) * k - into * r))) }
            rings.push(vec![small(up(plus(line[last].at, times(on, -0.1 * r))))]);
            let us: Vec<f32> = (0..rings.len()).map(|x| (x as f64 * 0.3 * r) as f32).collect();
            k.rings(&rings, &us, &vs, false);
        }
    }
    k
}

/// Strands that come over an edge at the origin, along x, and hang down its face, which looks to -y.
fn hangs(s: &Plant, part: u8, level: u8) -> (Skin, Leaves) {
    let mut d = Dice::new(s.seed, 0x4A6);
    let (mut k, mut l) = (Skin { soft: true, ..Default::default() }, Leaves::default());
    let (share, larger) = FEWER[level.min(3) as usize];
    let dead = s.kind == "rootfall";
    let mut todo: Vec<(D3, f64, f64, bool)> = (0..s.n).map(|i| {
        let x = ((i as f64 + 0.5) / s.n as f64 - 0.5 + d.from(-0.03, 0.03)) * s.wide;
        // They come over an edge in bunches, with the stone between.
        let x = if dead { x } else { x + 0.10 * s.wide * noise::smooth([(x / s.wide * 5.) as f32, 0.3, 0.9], s.seed as u32 ^ 3, [0; 3]) as f64 * 1.6 };
        ([x, s.wide * d.from(0.05, 0.22), 0.], s.high * d.from(0.35, 1.) * (1. - 0.4 * (2. * x / s.wide).powi(2)), if dead { s.high * d.from(0.005, 0.016) } else { s.high * d.from(0.0016, 0.0045) }, true)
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
        // Now and then one forks.
        if first && d.next() < 0.7 { for _ in 0..1 + d.below(2) { let i = head + 2 + d.below(10); todo.push((p[i], long * d.from(0.2, 0.55), r * 0.6, false)) } }
        let count = (long / (s.high * 0.013).max(0.022)) as usize;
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
            // Large where it is old, small and light at its young end.
            let size = (0.045 + 0.085 * b[3] * b[3]) * (1.2 - 0.65 * t) * (s.high / 3.).powf(0.35) * larger;
            let (lit, wind, own) = (way([dir[0] * 0.4, -0.8, 0.5]), [0.4 + 0.5 * t as f32, 0.6 + 0.4 * t as f32], (0.15 + 0.5 * b[4] + 0.35 * t) as f32);
            // On a stalk, off the string they hang on.
            let at = plus(at, times(dir, size * 0.45));
            if level > 0 { l.leaf(at, dir, up, [size, size * 0.72], 0.3, false, lit, wind, own, true) }
            else { super::leaf::Lies { at, dir, up, size: [size, size * 0.86], curl: [0.10 + 0.5 * b[1], 0.7 * (b[2] - 0.35), 0.8 * (b[0] - 0.5)], lit, wind, own }.broad(&mut l, super::leaf::HEART) }
        }
    }
    (k, l)
}

pub fn bed(s: &Plant, part: u8, level: u8) -> Mesh {
    match s.kind.as_str() {
        "flowers" => flowers(s, part, level).mesh(),
        "moss" => moss(s, level),
        "litter" => { let (k, l) = litter(s, part, level); if part == 0 { l.mesh() } else { k.mesh() } }
        "log" | "snag" => log(s, part, level).mesh(),
        _ => { let (k, l) = hangs(s, part, level); if part == 0 { if k.tris.is_empty() { l.mesh() } else { k.mesh() } } else { l.mesh() } }
    }
}
