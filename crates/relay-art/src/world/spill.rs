//! A stream where it goes down: the stones about its lips, its feet and its shores, and its water from a lip to
//! where it lands. Water leaves a lip as fast as it came, falls as anything does, is met by the ground and by the
//! stones that stand in its way, and goes on over them; what was thrown lies in torn sheets before it.

use super::course::{Leap, Line};
use super::land::Map;
use super::water::Sheet;
use crate::finish::OWN;
use crate::model::Dice;
use crate::sculpt::grid::smoothstep;
use crate::tex::noise;
use relay_mesh::math::{add, dot, mul, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// A stone that lies in or by the water: its middle, half its size each way, how it is turned, and which of a few it is.
#[derive(Debug, Clone)]
pub struct Stone {
    pub at: V3,
    pub half: V3,
    pub yaw: f32,
    pub kind: u8,
    /// Under this height it is wet.
    pub wet: f32,
}

impl Stone {
    /// How high its top is over a place, where it is over it at all.
    pub fn top(&self, p: [f32; 2]) -> Option<f32> {
        let (x, y) = (p[0] - self.at[0], p[1] - self.at[1]);
        let (s, c) = self.yaw.sin_cos();
        let e = ((c * x + s * y) / self.half[0]).powi(2) + ((c * y - s * x) / self.half[1]).powi(2);
        (e < 0.9).then(|| self.at[2] + self.half[2] * 0.93 * (1. - e * e).sqrt())
    }
}

/// What nothing was said of is not in a key.
pub fn usual(x: &f64) -> bool {
    *x == 1.
}

/// Few enough that they never outweigh the land they lie on.
const MOST: usize = 2600;

/// The stones of one stream. `much`: 1 is a usual lot.
pub fn stones(line: &Line, m: &Map, much: f32, seed: u32) -> Vec<Stone> {
    let mut d = Dice::new(seed as u64, 0x5707);
    let mut out: Vec<Stone> = Vec::new();
    let w = line.width;
    let long = line.long();
    let near = |s: f32| line.leaps.iter().map(|l| (s - l.at).abs() - l.high * 0.6).fold(f32::MAX, f32::min);
    let mut lay = |s: f32, x: f32, z: f32, r: f32, tall: f32, wet: f32, d: &mut Dice| {
        let q = line.across(s, x * line.half(s));
        let half = [r * d.from(0.85, 1.25) as f32, r * d.from(0.75, 1.1) as f32, (r * d.from(0.55, 0.9) as f32).max(tall)];
        out.push(Stone { at: [q[0], q[1], z], half, yaw: d.from(0., std::f64::consts::TAU) as f32, kind: d.below(6) as u8, wet });
    };
    for (k, l) in line.leaps.iter().enumerate() {
        let (h, high) = (line.half(l.at), l.high);
        let (up, down) = (line.flat(l.at, k), line.flat(l.at + l.run, k + 1));
        let f = |d: &mut Dice, a: f32, b: f32| d.from(a as f64, b as f64) as f32;
        // Great ones on both sides, which the stream could not move: it goes between them.
        for side in [-1f32, 1.] {
            for i in 0..3 {
                let r = (0.42 * high).clamp(0.11 * w, 0.30 * w) * f(&mut d, 0.75, 1.3) * much.clamp(0.4, 1.4);
                if i == 0 {
                    // The first as high as the fall, where its end would hang in the air.
                    lay(l.at + l.run + 0.1 * high, side * f(&mut d, 1.02, 1.10), down + 0.45 * high, r.max(0.15 * w), 0.68 * high, up + 0.04 * w, &mut d);
                    continue;
                }
                let (s, x) = (l.at + l.run * 0.5 + high * f(&mut d, -0.35, 0.7) + w * (i as f32 - 1.) * 0.10, side * f(&mut d, 1.02, 1.20 + 0.10 * i as f32));
                lay(s, x, down + high * f(&mut d, 0.10, 0.80), r, 0., up, &mut d);
            }
        }
        // Some stand in its lip and part it, some are ledges it falls on, and more lie where it lands.
        let n = |per: f32| ((2. * h / (per * w)) * much).round().clamp(0., 12.) as usize;
        for (many, odds, from, to, z, sizes) in [
            (n(0.24), 0.60, 0.00, 0.10, [-0.45f32, -0.05], [0.05, 0.10]),
            (n(0.22), 0.75, 0.05, 0.30, [-0.70, -0.45], [0.08, 0.15]),
            (n(0.15), 0.85, 0.40, 1.00, [-1.05, -0.98], [0.05, 0.13]),
        ] {
            for i in 0..many {
                let (luck, x) = (d.next() as f32, ((i as f32 + f(&mut d, 0.1, 0.9)) / many as f32 * 2. - 1.) * 1.02);
                let r = (w * f(&mut d, sizes[0], sizes[1])).min(high * 0.40 + 0.06);
                let s = l.at + l.run * 0.5 + (0.5 * high + 0.22 * w) * f(&mut d, from, to);
                let at = up + z[0].max(-1.) * high + (z[1] - z[0]) * high * d.next() as f32 - r * if z[0] < -0.9 { 0.25 } else { 0.45 };
                if luck < odds { lay(s, x, at, r, 0., up + 0.05 * w, &mut d) }
            }
        }
    }
    // Along its course: most by its shores, a few in the middle of it.
    let mut s = w * 0.6;
    while s < long - w * 0.3 {
        s += w * d.from(0.18, 0.75) as f32 / much.max(0.05);
        if near(s) < w * 0.35 { continue }
        let x = if d.next() < 0.24 { d.from(-0.6, 0.6) } else { d.from(0.70, 1.22) * if d.next() < 0.5 { -1. } else { 1. } } as f32;
        let r = w * (0.022 + 0.085 * (d.next() as f32).powi(3));
        let k = line.after(s);
        let level = line.flat(s, k);
        lay(s, x, level - r * d.from(-0.15, 0.55) as f32, r, 0., level + 0.05 + r * 0.25, &mut d);
    }
    // And pebbles where it dropped them, in banks.
    let mut s = 0f32;
    while s < long && out.len() < MOST {
        s += 0.11 / much.max(0.05) * (long / 160.).max(1.);
        let side = if d.next() < 0.5 { -1f32 } else { 1. };
        let bank = noise::smooth([s / (w * 1.1), side * 3.1, 0.4], seed ^ 77, [0; 3]);
        let luck = d.next() as f32;
        let (off, r) = (d.from(-0.10, 0.24) as f32 * (1. + bank.max(0.)), 0.025 + 0.11 * (d.next() as f32).powi(4));
        let q = line.across(s, side * (line.half(s) + off * w));
        let (yaw, flat, wide) = (d.from(0., std::f64::consts::TAU) as f32, d.from(0.45, 0.8) as f32, d.from(0.7, 1.) as f32);
        let kind = 6 + d.below(4) as u8;
        if luck > 0.42 + 0.75 * bank { continue }
        let level = line.flat(s, line.after(s));
        out.push(Stone { at: [q[0], q[1], m.at(q[0] as f64, q[1] as f64) + r * 0.22], half: [r, r * wide, r * flat], yaw, kind, wet: level + 0.10 });
    }
    out
}

/// One of a few stones within one metre each way: six broken ones, and four that water rounded.
fn shape(kind: u8, fine: u32) -> Result<(Vec<V3>, Vec<[u32; 3]>), String> {
    if kind < 6 {
        let r = super::rock::Rock { size: [2., 2., 2.], kind: "boulder".into(), seed: 11 + kind as u64 * 7, rough: 0.45, fine };
        let m = super::rock::rock(&r)?.triangulate();
        return Ok((m.positions.iter().map(|p| [p[0], p[1], p[2] - 1.]).collect(), m.tris().collect()));
    }
    // Eight sides, each in four, and those in four again.
    let mut p: Vec<V3> = vec![[1., 0., 0.], [0., 1., 0.], [-1., 0., 0.], [0., -1., 0.], [0., 0., 1.], [0., 0., -1.]];
    let mut t: Vec<[u32; 3]> = (0..4).flat_map(|i| [[i, (i + 1) % 4, 4], [(i + 1) % 4, i, 5]]).collect();
    for _ in 0..if fine > 12 { 2 } else { 1 } {
        let mut mid = std::collections::HashMap::new();
        let mut half = |a: u32, b: u32| *mid.entry((a.min(b), a.max(b))).or_insert_with(|| { p.push(unit(add(p[a as usize], p[b as usize]))); p.len() as u32 - 1 });
        t = t.iter().flat_map(|[a, b, c]| { let (d, e, f) = (half(*a, *b), half(*b, *c), half(*c, *a)); [[*a, d, f], [d, *b, e], [f, e, *c], [d, e, f]] }).collect();
    }
    let p = p.iter().map(|q| mul(*q, 1. + 0.30 * noise::smooth(add(mul(*q, 0.9), [kind as f32 * 5.3, 0.4, 0.2]), 5, [0; 3]))).collect();
    Ok((p, t))
}

/// All stones of a land's streams as one mesh, coarser with `level`.
pub fn pile(all: &[Stone], level: u8) -> Result<Mesh, String> {
    let of = |s: &Stone| -> (u8, u32) {
        let r = s.half[0];
        (s.kind, if s.kind >= 6 { if r > 0.06 && level == 0 { 16 } else { 12 } } else { ((if r > 0.7 { 34 } else if r > 0.3 { 24 } else { 15 }) >> level.min(1)).max(12) })
    };
    let all: Vec<&Stone> = all.iter().filter(|s| s.half[0] > [0., 0.07, 0.18, 0.4, 0.7][level.min(4) as usize]).collect();
    // Each kind once at each fineness: its points, its triangles and how its points look.
    type Made = (Vec<V3>, Vec<[u32; 3]>, Vec<V3>);
    let mut made: std::collections::BTreeMap<(u8, u32), Made> = Default::default();
    for s in &all {
        if made.contains_key(&of(s)) { continue }
        let (p, t) = shape(of(s).0, of(s).1)?;
        let mut n = vec![[0f32; 3]; p.len()];
        for [a, b, c] in &t {
            let [a, b, c] = [*a, *b, *c].map(|i| i as usize);
            let (u, v) = (add(p[b], mul(p[a], -1.)), add(p[c], mul(p[a], -1.)));
            let k = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
            for i in [a, b, c] { n[i] = add(n[i], k) }
        }
        made.insert(of(s), (p, t, n));
    }
    let (mut p, mut t, mut n, mut wet): (Vec<V3>, Vec<[u32; 3]>, Vec<V3>, Vec<f32>) = Default::default();
    for s in &all {
        let (q, u, m) = &made[&of(s)];
        let first = p.len() as u32;
        let (sn, cs) = s.yaw.sin_cos();
        let turn = |v: V3| [cs * v[0] - sn * v[1], sn * v[0] + cs * v[1], v[2]];
        for (q, m) in q.iter().zip(m) {
            let at = add(s.at, turn(std::array::from_fn(|k| q[k] * s.half[k])));
            p.push(at);
            n.push(unit(turn(std::array::from_fn(|k| m[k] / s.half[k]))));
            wet.push(1. - smoothstep(s.wet - 0.06, s.wet + 0.16, at[2] + 0.10 * noise::smooth(mul(at, 2.3), 9, [0; 3])));
        }
        t.extend(u.iter().map(|t| t.map(|i| i + first)));
    }
    let mut o = Mesh::from_triangles(p, &t);
    let (v, c) = (o.positions.len(), o.corners());
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; c])));
    o.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; t.len()])));
    o.set_layer("soft", Domain::Face, Data::F32(Arc::new(vec![1.; t.len()])));
    o.set_layer("normal", Domain::Point, Data::V3(Arc::new(n)));
    for (k, d) in [vec![0.; v], vec![0.; v], wet].into_iter().enumerate() { o.set_layer(OWN[k], Domain::Point, Data::F32(Arc::new(d))) }
    Ok(o)
}

/// Where one thread of the water is as it falls, how long it has been under way, and how hard it was just met.
#[derive(Clone, Copy)]
struct Drop { p: V3, t: f32, hard: f32 }

/// One leap from side to side: its threads, each where it leaves the lip and where it lands along the stream, and whether water goes there at all.
pub struct Spill {
    threads: Vec<Vec<Drop>>,
    pub from: Vec<f32>,
    pub to: Vec<f32>,
    pub wet: Vec<f32>,
    seed: u32,
    way: [f32; 2],
    high: f32,
}

/// As many places down each thread, for a mesh of them.
const DOWN: usize = 48;

pub fn spill(line: &Line, m: &Map, all: &[Stone], k: usize, xs: &[f32], after: &[f32], seed: u32) -> Spill {
    let l: &Leap = &line.leaps[k];
    let w = line.width;
    let way = line.way(l.at + l.run);
    let near: Vec<&Stone> = all.iter().filter(|s| s.kind < 6 && (s.at[0] - line.place(l.at)[0]).hypot(s.at[1] - line.place(l.at)[1]) < w * 2.2 + l.high * 2.).collect();
    let ground = |p: [f32; 2]| near.iter().filter_map(|s| s.top(p)).fold(m.at(p[0] as f64, p[1] as f64), f32::max);
    let mut o = Spill { threads: Vec::new(), from: Vec::new(), to: Vec::new(), wet: Vec::new(), seed: seed ^ (k as u32 * 101), way, high: l.high };
    for (j, x) in xs.iter().enumerate() {
        // Where the lip is on its side of the stream: no lip is a straight line across.
        let at = |s: f32| line.across(s, x * line.half(s) * line.over());
        let reach = line.ragged() * 1.7 + 0.01;
        let mut s0 = l.at + reach;
        for i in 0..=40 { let s = l.at - reach + 2. * reach * i as f32 / 40.; if s + line.shift(at(s)) >= l.at { s0 = s; break } }
        let s0 = s0.max(after[j] + 0.02 * w);
        let (z0, q) = (line.flat(s0, k), at(s0));
        let here = |s: f32| line.flat(s, k + 1);
        let n = |a: f32, b: f32| noise::smooth([a, b, 0.3], o.seed, [0; 3]);
        let dry = ground(q) > z0 - 0.01 * w || x.abs() * line.over() > 1.02 + 0.10 * n(s0 * 0.7, 3.3);
        let fast = 0.75 + 0.35 * l.high.sqrt() + 0.55 * n(j as f32 * 0.23, 0.7);
        let mut v: V3 = [way[0] * fast, way[1] * fast, 0.];
        let mut p: V3 = [q[0], q[1], z0];
        let (ds, mut t, mut gone, mut blocked) = ((l.high / 60.).clamp(0.01, 0.2), 0f32, 0f32, dry);
        let mut path = vec![Drop { p, t, hard: 0. }];
        for _ in 0..600 {
            if p[2] <= here(s0 + gone) + 1e-3 { break }
            let dt = ds / dot(v, v).sqrt().max(0.5);
            t += dt;
            v[2] -= 9.81 * dt;
            let mut q = add(p, mul(v, dt));
            let mut hard = 0.;
            let g = ground([q[0], q[1]]) + 0.02;
            if !blocked && q[2] < g {
                if g > p[2] + 0.10 + 0.05 * w { blocked = true } else {
                    let e = 0.05 + 0.01 * w;
                    let slope = |a: f32, b: f32| (ground([q[0] + a, q[1] + b]) - ground([q[0] - a, q[1] - b])) / (2. * e);
                    let up = unit([-slope(e, 0.), -slope(0., e), 1.]);
                    let into = -dot(v, up);
                    if into > 0. { hard = into; v = mul(add(v, mul(up, into * 1.08)), 0.86) }
                    // It never lies still on a ledge.
                    let on = v[0] * way[0] + v[1] * way[1];
                    if on < 0.8 { v = add(v, [way[0] * (0.8 - on), way[1] * (0.8 - on), 0.]) }
                    q[2] = g;
                }
            }
            gone += ((q[0] - p[0]) * way[0] + (q[1] - p[1]) * way[1]).max(0.);
            if gone > l.high * 1.1 + w * 0.6 { v = [0., 0., v[2].min(-0.5)] }
            p = q;
            path.push(Drop { p, t, hard });
        }
        if let Some(d) = path.last_mut() { d.p[2] = here(s0 + gone) }
        // At places as far from each other down it.
        let mut run = vec![0f32];
        for d in path.windows(2) { let e = add(d[1].p, mul(d[0].p, -1.)); run.push(run[run.len() - 1] + dot(e, e).sqrt()) }
        let long = run[run.len() - 1].max(1e-6);
        let mut a = 0;
        o.threads.push((0..DOWN).map(|i| {
            let to = long * i as f32 / (DOWN - 1) as f32;
            while a + 2 < path.len() && run[a + 1] < to { a += 1 }
            let (c, d) = (path[a], path[(a + 1).min(path.len() - 1)]);
            let u = ((to - run[a]) / (run[(a + 1).min(run.len() - 1)] - run[a]).max(1e-6)).clamp(0., 1.);
            let hard = path[a.saturating_sub(4)..=a].iter().map(|d| d.hard).fold(0., f32::max);
            Drop { p: add(c.p, mul(add(d.p, mul(c.p, -1.)), u)), t: c.t + (d.t - c.t) * u, hard }
        }).collect());
        o.from.push(s0);
        o.to.push(s0 + gone);
        o.wet.push(if blocked { 0. } else { 1. });
    }
    // It is one sheet: what one thread does its neighbours do a little too.
    for _ in 0..2 {
        let (t, w) = (o.threads.clone(), o.wet.clone());
        for j in 1..xs.len() - 1 {
            for (i, d) in o.threads[j].iter_mut().enumerate() {
                let (a, b, c) = (&t[j - 1][i], &t[j][i], &t[j + 1][i]);
                d.p = std::array::from_fn(|k| (a.p[k] + 2. * b.p[k] + c.p[k]) / 4.);
                d.t = (a.t + 2. * b.t + c.t) / 4.;
            }
            o.wet[j] = (w[j - 1] + 2. * w[j] + w[j + 1]) / 4.;
        }
    }
    o
}

impl Spill {
    /// The clear water of it `u` of the way down thread `j`: where it is, and how white.
    pub fn clear(&self, j: usize, u: f32) -> (V3, f32) {
        let d = self.at(j as f32, u);
        (d.p, self.wet[j] * (0.10 + 0.55 * smoothstep(0.05, 0.6, u) + 0.4 * (d.hard / 4.).min(1.)))
    }

    fn at(&self, y: f32, u: f32) -> Drop {
        let (a, i) = ((y as usize).min(self.threads.len() - 2), u.clamp(0., 1.) * (DOWN - 1) as f32);
        let (b, k) = (y - a as f32, (i as usize).min(DOWN - 2));
        let e = i - k as f32;
        let of = |t: &Vec<Drop>| (add(mul(t[k].p, 1. - e), mul(t[k + 1].p, e)), t[k].t * (1. - e) + t[k + 1].t * e, t[k].hard.max(t[k + 1].hard));
        let (p, q) = (of(&self.threads[a]), of(&self.threads[a + 1]));
        Drop { p: add(mul(p.0, 1. - b), mul(q.0, b)), t: p.1 * (1. - b) + q.1 * b, hard: p.2.max(q.2) }
    }

    /// The white of it: sheets one before the other, torn, that run out over the water they fall into.
    pub(super) fn white(&self, s: &mut Sheet, wide: f32, less: f32) {
        let n = |a: f32, b: f32, k: u32| noise::smooth([a, b, k as f32 * 1.7 + 0.3], self.seed ^ 0xFA, [0; 3]);
        let across = (((wide / 0.16).clamp(17., 57.) / less) as usize).max(7) | 1;
        let rows = (((self.high / 0.09).clamp(12., 60.) / less) as usize).max(6);
        let over = ((rows / 4).max(2)) as f32;
        for (k, (narrow, off)) in [(1f32, 0f32), (0.97, 0.05), (0.92, 0.12)].into_iter().enumerate().take(if less > 2. { 1 } else { 3 }) {
            let first = s.p.len() as u32;
            for i in 0..rows + over as usize {
                let u = i as f32 / (rows - 1) as f32;
                let past = ((i as f32 - (rows - 1) as f32) / over).max(0.);
                for j in 0..across {
                    let x = j as f32 / (across - 1) as f32 * 2. - 1.;
                    let y = ((x * narrow + 1.) / 2. * (self.threads.len() - 1) as f32).clamp(0., (self.threads.len() - 1) as f32);
                    let d = self.at(y, u);
                    let wet = { let a = (y as usize).min(self.wet.len() - 2); self.wet[a] + (self.wet[a + 1] - self.wet[a]) * (y - a as f32) };
                    let m = x * wide / 2.;
                    let loose = smoothstep(0.02, 0.35, u);
                    let k_ = k as u32;
                    // Before the clear water, swelling as it goes; thrown up a little where it lands.
                    let swell = 0.012 + loose * self.high.sqrt() * (off + 0.05 * (n(m * 1.1, d.t * 3.1, k_ + 1) + 0.6 * n(m * 3.1, d.t * 7., k_ + 5)).max(-0.4));
                    let run = past * (0.35 + 0.22 * self.high + 0.25 * n(m * 0.9, 4.4, k_ + 9));
                    let rise = if past > 0. { 0.10 * self.high.sqrt() * (std::f32::consts::PI * past.min(1.)).sin() * (0.6 + 0.6 * n(m * 2.3, past * 2., k_ + 13)).max(0.) } else { 0. };
                    let p = [d.p[0] + self.way[0] * (swell + run), d.p[1] + self.way[1] * (swell + run), d.p[2] + swell * 0.35 + rise + 0.015];
                    // Thick in some places from the lip to the foot, thin in others; more of it below and where rock met it.
                    let thick = 0.62 + 0.48 * n(m * 0.8, d.t * 0.5, k_ + 21) + 0.22 * n(m * 2.6, d.t * 0.9, k_ + 25);
                    let there = thick * (0.04 + 0.96 * smoothstep(0.02, 0.42, u)) + 0.35 * (d.hard / 5.).min(1.) + 0.18 * u - 0.10 * k as f32;
                    let edge = 1. - smoothstep(0.90, 1., x.abs() + 0.05 * n(d.t * 4., x.signum(), 31));
                    let there = (there * edge * smoothstep(0.15, 0.85, wet)).clamp(0., 1.) * (1. - past * past * 1.05).max(0.);
                    s.put(p, [m * 1.2 + k as f32 * 1.37, d.t * 2.6 + past * 0.7 + k as f32 * 2.9], there, 0.5 + 0.5 * u);
                }
            }
            s.rows(first, rows + over as usize, across);
        }
    }
}
