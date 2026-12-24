//! Water in the air, as a surface that light goes through: a splash (a crown that rises, breaks into fingers and falls,
//! a jet after it, drops, rings that run out) and a ribbon of water along a path, with drops beside it.
//!
//! What was thrown flies as thrown things do, so a splash of a metre takes longer than one of a hand.

use super::ask::Kind;
use super::curve::{ends, Curve};
use super::flying::Solid;
use super::noise::{luck, step, Noise};
use super::Now;
use crate::render::material::Material;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use std::f32::consts::{PI, TAU};

const G: f32 = 9.81;

/// Faces with the ways of their corners, put together.
#[derive(Default)]
struct Skin {
    at: Vec<V3>,
    tris: Vec<[u32; 3]>,
}

impl Skin {
    /// Rows of points that go round, one after another, closed at both ends: a tube, a drop.
    fn tube(&mut self, rows: &[Vec<V3>]) {
        let (n, from) = (rows[0].len() as u32, self.at.len() as u32);
        rows.iter().for_each(|r| self.at.extend(r));
        for i in 0..rows.len() as u32 - 1 {
            for j in 0..n {
                let (a, b) = (from + i * n + j, from + i * n + (j + 1) % n);
                self.tris.extend([[a, b, b + n], [a, b + n, a + n]]);
            }
        }
        let mid = |r: &[V3]| mul(r.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / n as f32);
        let (a, b) = (self.at.len() as u32, self.at.len() as u32 + 1);
        self.at.extend([mid(&rows[0]), mid(&rows[rows.len() - 1])]);
        let last = from + (rows.len() as u32 - 1) * n;
        for j in 0..n {
            let k = (j + 1) % n;
            self.tris.extend([[a, from + k, from + j], [b, last + j, last + k]]);
        }
    }

    /// Rows that go round and come back to the first of them: a ring.
    fn ring(&mut self, rows: &[Vec<V3>]) {
        let (n, m, from) = (rows[0].len() as u32, rows.len() as u32, self.at.len() as u32);
        rows.iter().for_each(|r| self.at.extend(r));
        for i in 0..m {
            for j in 0..n {
                let (a, b) = (from + i * n + j, from + i * n + (j + 1) % n);
                let on = |x: u32| if i + 1 == m { x - i * n } else { x + n };
                self.tris.extend([[a, b, on(b)], [a, on(b), on(a)]]);
            }
        }
    }

    /// A drop, drawn out by as much as it is fast.
    fn drop(&mut self, p: V3, r: f32, v: V3, fine: bool) {
        let fast = len(v);
        let up = if fast > 1e-3 { unit(v) } else { [0., 0., 1.] };
        let u = unit(cross(up, if up[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
        let w = cross(up, u);
        let long = 1. + (fast * 0.09).min(0.5);
        let (n, m) = if fine { (16, 9) } else { (8, 5) };
        let rows: Vec<Vec<V3>> = (1..m).map(|i| {
            let th = PI * i as f32 / m as f32;
            // Fuller ahead, thinner behind.
            let (z, k) = (-th.cos() * long, th.sin() / long.sqrt() * (1. + 0.12 * -th.cos()));
            (0..n).map(|j| { let (s, c) = (TAU * j as f32 / n as f32).sin_cos(); add(p, mul(add(mul(up, z), add(mul(u, c * k), mul(w, s * k))), r)) }).collect()
        }).collect();
        self.tube(&rows);
    }

    fn mesh(self) -> Mesh {
        let mut face = vec![[0f32; 3]; self.at.len()];
        for t in &self.tris {
            let [a, b, c] = t.map(|i| self.at[i as usize]);
            let w = cross(sub(b, a), sub(c, a));
            t.iter().for_each(|i| face[*i as usize] = add(face[*i as usize], w));
        }
        let ways: Vec<V3> = self.tris.iter().flatten().map(|i| { let w = face[*i as usize]; if dot(w, w) > 0. { unit(w) } else { [0., 0., 1.] } }).collect();
        let mut m = Mesh::from_triangles(self.at, &self.tris);
        m.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(ways.into()));
        m
    }
}

/// What it is made of: clear, and as deep a colour as is asked for, a hand's breadth of it.
fn water(n: &Now, thick: f32) -> Material {
    let c = n.ask.ramp[1];
    Material { name: n.ask.name.clone(), color: [1.; 3], rough: 0.01, glass: 1., ior: 1.33, absorb: c.map(|c| -c.clamp(0.004, 0.995).ln() / thick), ..Material::default() }
}

/// How a splash as wide as `size` goes: how fast its crown is thrown up, and how long all of it takes.
struct Goes {
    up: f32,
    out: f32,
    /// How long the crown is being thrown.
    feeds: f32,
    /// When the jet starts, and how fast.
    jet: f32,
    leaps: f32,
}

impl Goes {
    fn of(size: f32) -> Goes {
        let up = (2. * G * size * 0.62).sqrt();
        let flies = 2. * up / G;
        Goes { up, out: size * 0.5 / flies * 0.72, feeds: flies * 0.62, jet: flies * 0.62, leaps: up * 0.95 }
    }
}

/// How long a splash as wide as this takes, until its last drops are down.
pub fn lasts(size: f32) -> f32 {
    let g = Goes::of(size);
    ((g.jet + 2. * g.leaps * 1.12 / G) * 1.05).clamp(0.5, 30.)
}

/// When it is at its best: what a still picture shows.
fn prime(size: f32) -> f32 {
    let g = Goes::of(size);
    g.up / G * 0.86
}

/// The fingers a crown breaks into: where round it each is, how wide and how strong.
struct Finger {
    at: f32,
    wide: f32,
    much: f32,
}

/// How a crown is thrown, all round it: nothing is thrown straight up, so it is higher on one side and torn in places.
struct Crown {
    size: f32,
    up: f32,
    out: f32,
    feeds: f32,
    fingers: Vec<Finger>,
    /// Where it is torn: where round it, how wide, how deep.
    tears: Vec<[f32; 3]>,
    noise: Noise,
}

/// How far round from one place to another, at most half of all.
fn round(a: f32, b: f32) -> f32 {
    (a - b + 0.5).rem_euclid(1.) - 0.5
}

impl Crown {
    fn new(size: f32, g: &Goes, seed: u32) -> Crown {
        let noise = Noise::new(seed ^ 0x6372, 0., 1.);
        let u = |k: u32, i: usize| luck(seed, k, i as u32);
        let many = 19 + (luck(seed, 1, 1) * 8.) as usize;
        let fingers = (0..many).map(|i| Finger { at: (i as f32 + 0.5 + (u(2, i) - 0.5) * 0.9) / many as f32, wide: (0.22 + 0.30 * u(4, i)) / many as f32, much: 0.25 + 0.85 * u(3, i).powf(1.3) }).collect();
        let tears = (0..6).map(|i| [u(6, i), 0.006 + 0.018 * u(7, i), 0.25 + 0.55 * u(8, i)]).collect();
        Crown { size, up: g.up, out: g.out, feeds: g.feeds, fingers, tears, noise }
    }

    /// Where round it goes what left the water so far (0 to 1) before `now`'s last, `age` ago: how far out, and how high.
    fn place(&self, x: f32, e: f32, age: f32, more: f32) -> [f32; 2] {
        let (sn, c) = (TAU * x).sin_cos();
        let wob = self.noise.at([c * 1.1 + 3., sn * 1.1 + 5., 7.]);
        let fine = self.noise.at([c * 4.2 + 3., sn * 4.2 + 9., 2.]);
        let k = e / self.feeds;
        let slow = (1. - k * 0.86).max(0.);
        let up = self.up * slow.powf(0.75) * (1. + 0.30 * wob + 0.10 * fine) * more;
        let out = self.out * (0.80 + 0.62 * slow) * (1. + 0.22 * wob + 0.12 * fine) * more;
        let flies = 2. * self.up / G;
        let r = self.size * 0.17 * (0.55 + 0.75 * k.sqrt()) + out * age + 0.14 * self.size * (age / flies).powi(2);
        [r, up * age - G * age * age / 2.]
    }

    /// How much of its height is a sheet there, when it is so old (0 to 1), and how much of a finger it is.
    fn sheet(&self, x: f32, aged: f32) -> (f32, f32) {
        let (sn, c) = (TAU * x).sin_cos();
        let f = self.fingers.iter().map(|f| f.much * (-(round(x, f.at) / f.wide).powi(2)).exp()).fold(0f32, f32::max);
        // Torn from its rim down, more and more; the rim draws back between its fingers, and at last they are all there is.
        let torn = self.tears.iter().map(|[at, wide, deep]| deep * (-(round(x, *at) / (wide * (0.6 + 1.6 * aged))).powi(2)).exp()).fold(0f32, f32::max) * step(0.12, 0.5, aged);
        let rough = 0.13 * self.noise.at([c * 2.3 + 1., sn * 2.3 + 2., 11.]) + 0.07 * self.noise.at([c * 9. + 1., sn * 9. + 2., 13.]);
        let whole = 0.80 + rough - 0.80 * step(0.34, 0.98, aged);
        ((whole + 0.20 * f * (1. - aged) - torn).clamp(0.03, 1.), f)
    }
}

fn crown(s: &mut Skin, foot: V3, size: f32, [t, mid]: [f32; 2], g: &Goes, seed: u32) {
    const ROUND: usize = 288;
    const HIGH: usize = 26;
    let flies = 2. * g.up / G;
    if mid <= 0.02 * flies || mid >= flies * 1.02 { return }
    let t = t.max(1e-4);
    let aged = t / flies;
    let w = Crown::new(size, g, seed);
    let last = t.min(g.feeds);
    // The k-th part of what has left the water so far, the first of it highest.
    let place = |x: f32, k: f32| -> [f32; 2] { let e = last * (1. - k); w.place(x, e, t - e, 1.) };
    let mut inner: Vec<Vec<V3>> = Vec::new();
    let mut outer: Vec<Vec<V3>> = Vec::new();
    let tops: Vec<(f32, f32)> = (0..ROUND).map(|j| w.sheet(j as f32 / ROUND as f32, aged)).collect();
    for i in 0..=HIGH {
        let k = i as f32 / HIGH as f32;
        let (mut a, mut b) = (Vec::with_capacity(ROUND), Vec::with_capacity(ROUND));
        for (j, (top, f)) in tops.iter().enumerate() {
            let x = j as f32 / ROUND as f32;
            let q = k * top;
            let (p, p1, p0) = (place(x, q), place(x, (q + 0.02).min(1.)), place(x, (q - 0.02).max(0.)));
            let along = [p1[0] - p0[0], p1[1] - p0[1]];
            let l = along[0].hypot(along[1]).max(1e-9);
            let side = [along[1] / l, -along[0] / l];
            let (sn, c) = (TAU * x).sin_cos();
            // Small waves all over it, that go up with it: light is bent another way at each, and it is no pane of glass.
            let rides = q * 3.2 - aged * 2.;
            let waves = w.noise.at([c * 5.5, sn * 5.5, rides * 2.2 + 20.]) * 0.65 + w.noise.at([c * 13., sn * 13., rides * 5. + 40.]) * 0.35;
            // Thick where it leaves the water, a film above, a bead along its rim, and more of it in the fingers.
            let rim = (-((1. - k) * HIGH as f32 / 1.6).powi(2)).exp();
            let wide = size * (0.0035 + 0.018 * (1. - q).powi(5) + rim * (0.0035 + 0.006 * f) + 0.003 * f * q) * (1. + 0.55 * waves) * (1. - 0.45 * step(0.5, 1., aged));
            let off = size * 0.020 * waves * step(0.02, 0.3, q);
            let end = if i == HIGH { 0.25 } else { 1. };
            let z = p[1].max(-0.004 * size);
            let put = |o: f32| -> V3 { let o = off + wide * o * end; let r = p[0] + side[0] * o; add(foot, [r * c, r * sn, z + side[1] * o]) };
            a.push(put(-1.));
            b.push(put(1.));
        }
        inner.push(a);
        outer.push(b);
    }
    // Up its outside and down its inside: round about it is a ring.
    let rows: Vec<Vec<V3>> = outer.into_iter().chain(inner.into_iter().rev()).collect();
    s.ring(&rows);
    threads(s, foot, &w, [t, mid], g, seed);
}

/// What the fingers draw out to: threads that lean out, knot, and break into drops one after another.
fn threads(s: &mut Skin, foot: V3, w: &Crown, [t, mid]: [f32; 2], g: &Goes, seed: u32) {
    const LONG: usize = 22;
    const THICK: usize = 9;
    let (size, flies) = (w.size, 2. * g.up / G);
    let last = t.min(g.feeds);
    for (i, f) in w.fingers.iter().enumerate() {
        let u = |k: u32| luck(seed ^ 0x7468, i as u32, k);
        // By the picture's middle, so that it has the same faces at each of its moments.
        if mid < 0.07 * flies || mid > flies * (0.55 + 0.3 * f.much) || f.much < 0.34 { continue }
        let from = (w.sheet(f.at, t / flies).0 - 0.05).max(0.);
        let turn = (u(1) - 0.5) * 0.03;
        let quick = 1. + 0.16 * f.much * u(2);
        // Past its first water it goes on as far as that was thrown harder.
        let at = |q: f32| -> V3 {
            let far = ((q - from) / (1.25 - from)).clamp(0., 1.);
            let e = last * (1. - q.min(1.));
            let more = 1. + (quick - 1.) * far + 0.24 * f.much * (q - 1.).max(0.);
            let [r, z] = w.place(f.at + turn * far, e, t - e, more);
            let (sn, c) = (TAU * (f.at + turn * far)).sin_cos();
            add(foot, [r * c, r * sn, z])
        };
        let ends = 0.92 + 0.30 * f.much;
        let r0 = size * (0.0050 + 0.0055 * f.much) * (0.75 + 0.5 * u(3));
        let q = |k: f32| from + (ends - from) * k;
        if at(q(1.))[2] < foot[2] { continue }
        let beat = 2.2 + 2.6 * u(4);
        let rows: Vec<Vec<V3>> = (0..=LONG).map(|j| {
            let k = j as f32 / LONG as f32;
            let (p, a, b) = (at(q(k)), at(q((k + 0.02).min(1.))), at(q((k - 0.02).max(0.))));
            let d = sub(a, b);
            let up = if dot(d, d) > 1e-14 { unit(d) } else { [0., 0., 1.] };
            let side = unit(cross(up, if up[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
            let other = cross(up, side);
            // Knots that grow along it, thin between, and a drop at its end.
            let knots = 1. + (0.75 * k) * (TAU * (k * beat + u(5))).sin();
            let head = (1. - ((k - 0.93) / 0.07).powi(2)).max(0.).sqrt() * 1.5;
            let r = r0 * ((1. - 0.62 * k) * knots * step(1., 0.90, k)).max(head).max(0.05);
            (0..THICK).map(|j| { let (sn, c) = (TAU * j as f32 / THICK as f32).sin_cos(); add(p, mul(add(mul(side, c), mul(other, sn)), r)) }).collect()
        }).collect();
        s.tube(&rows);
        // And those that have broken off ahead of it, smaller and farther apart.
        let mut ahead = ends + 0.05;
        for j in 0..(1. + 4.5 * f.much * u(6)) as u32 {
            let v = |k: u32| luck(seed ^ 0x6f66, i as u32 * 16 + j, k);
            let (p, b) = (at(ahead), at(ahead - 0.03));
            let r = r0 * (1.35 - 0.2 * j as f32).max(0.5) * (0.6 + 0.7 * v(1));
            let p = add(p, mul([v(2) - 0.5, v(3) - 0.5, v(4) - 0.5], size * 0.02));
            if p[2] > foot[2] { s.drop(p, r, mul(sub(p, b), 9.), true) }
            ahead += 0.05 + 0.07 * v(5);
        }
    }
}

/// Water so finely torn that it is white: spray off the rim, a mist round the foot, and foam that lies on the water.
/// Each is lit as what is there is ([`super::Glows::lit`]).
pub fn spray(n: &Now) -> Vec<Vec<super::Line>> {
    let a = n.ask;
    let size = a.size;
    let g = Goes::of(size);
    let k = a.speed.max(1e-3);
    let mid = (n.phase() * a.round + prime(size)) % a.round * k;
    let (w, flies, seed) = (Crown::new(size, &g, a.seed), 2. * g.up / G, a.seed ^ 0x7370_7279);
    (0..n.here.len()).map(|m| {
        let (t, foot) = ((mid + n.off(m) * k).max(1e-4), n.here[m].at[0]);
        let mut out = Vec::new();
        let mut put = |p: V3, r: f32, white: f32, hides: f32| {
            let there = p[2] > -r && hides > 0.;
            // What hides little gives little back.
            let white = white * hides;
            out.push(super::Line { at: [add(foot, p); 2], r: [r; 2], c: [[white, white, white * 1.01]; 2], dot: true, hides: if there { hides.min(0.95) } else { 0. } });
            if !there { if let Some(l) = out.last_mut() { l.c = [[0.; 3]; 2] } }
        };
        for i in 0..(1500. * a.sparks) as u32 {
            let u = |k: u32| luck(seed, i, k);
            // Most of it comes off the fingers.
            let f = &w.fingers[(u(1) * w.fingers.len() as f32) as usize % w.fingers.len()];
            let x = if u(2) < 0.75 { f.at + (u(3) + u(4) - 1.) * 0.05 } else { u(3) };
            let e = g.feeds * 0.55 * u(5) * u(5);
            if mid <= e { put([0., 0., -1.], size * 1e-3, 0., 0.); continue }
            let age = t - e;
            let more = 0.55 + 0.72 * u(6).sqrt() + 0.12 * f.much;
            let [r, z] = w.place(x, e, age, more);
            let (sn, c) = (TAU * x).sin_cos();
            let off = mul([u(7) - 0.5, u(8) - 0.5, u(9) - 0.5], size * 0.05 + size * 0.10 * age / flies);
            put(add([r * c, r * sn, z], off), size * (0.0010 + 0.0030 * u(10).powi(4)), 1.3, 0.8);
        }
        // Mist: large, soft and hardly there.
        for i in 0..(46. * a.sparks) as u32 {
            let u = |k: u32| luck(seed ^ 0x6d69, i, k);
            let e = flies * 0.30 * u(1);
            let age = (t - e).max(0.);
            let (sn, c) = (TAU * u(2)).sin_cos();
            let r = size * (0.16 + 0.10 * u(3)) + g.out * (0.5 + 0.6 * u(4)) * age;
            let there = step(0., 0.12, age / flies) * (1. - age / flies * 0.95).max(0.);
            put([r * c, r * sn, size * 0.03 + size * 0.26 * u(5) * (age / flies * 3.).min(1.)], size * (0.05 + 0.05 * u(6)) * (0.7 + age / flies), 1.0, if mid > e { 0.10 * there } else { 0. });
        }
        // Foam in rags round where it fell in, which runs out with the rings and dies.
        if a.rings > 0 {
            for i in 0..900u32 {
                let u = |k: u32| luck(seed ^ 0x666f, i, k);
                let x = u(1);
                let (sn, c) = (TAU * x).sin_cos();
                let rag = w.noise.at([c * 3. + 30., sn * 3. + 30., 3.]) + 0.7 * w.noise.at([c * 9. + 30., sn * 9. + 30., 5.]);
                let front = 0.19 + 0.30 * (1. - (-1.7 * t / flies).exp());
                let r = size * (front + (u(2) - 0.62) * (0.07 + 0.16 * t / flies) + 0.035 * rag);
                let there = step(-0.25, 0.35, rag + 0.5 * (u(3) - 0.5)) * step(0.02, 0.15, t / flies) * step(lasts(size), lasts(size) * 0.4, mid);
                put([r * c, r * sn, size * 0.003], size * (0.0022 + 0.0052 * u(4) * u(4)), 1.2, 0.72 * there * (0.4 + 0.6 * u(5)));
            }
        }
        out
    }).collect()
}

fn jet(s: &mut Skin, foot: V3, size: f32, [t, mid]: [f32; 2], g: &Goes, seed: u32) {
    let [t, mid] = [(t - g.jet).max(1e-4), mid - g.jet];
    let flies = 2. * g.leaps / G;
    if mid <= 0.03 * flies || mid >= flies { return }
    let high = (g.leaps * t - G * t * t / 2.).max(0.);
    let lean = [(luck(seed, 5, 1) - 0.5) * 0.14, (luck(seed, 5, 2) - 0.5) * 0.14];
    let base = size * 0.075 * (1. - 0.35 * t / flies);
    let neck = 0.32 + 0.5 * step(0.5, 0.95, t / flies);
    const M: usize = 26;
    let rows: Vec<Vec<V3>> = (0..=M).map(|i| {
        let x = i as f32 / M as f32;
        // Wide at its foot, a neck, a head that is a drop nearly.
        let head = 0.62 * (1. - ((x - 0.90) / 0.10).powi(2)).max(0.).sqrt();
        let r = base * (1.7 * (-x * 6.5).exp() + (0.55 * (1. - x * neck * 1.3)).max(0.10) * step(1.0, 0.86, x) + head * step(0.8, 0.9, x) * (0.75 + 0.25 * step(0.2, 0.6, t / flies)));
        let r = if i == M { base * 0.05 } else { r * (1. + 0.10 * (x * 19. + t * 30.).sin() * step(0.1, 0.4, x)) };
        (0..20).map(|j| { let (sn, c) = (TAU * j as f32 / 20.).sin_cos(); add(foot, [r * c + lean[0] * high * x * x, r * sn + lean[1] * high * x * x, high * x - 0.003 * size * (i == 0) as u32 as f32]) }).collect()
    }).collect();
    s.tube(&rows);
}

/// Everything of a splash `t` seconds after something fell in, of a picture whose middle is at `mid`: what there is
/// then there is at each of its moments, so that they have the same faces.
fn splash(n: &Now, t: f32, mid: f32) -> Skin {
    let a = n.ask;
    let (size, foot) = (a.size, n.mid().at[0]);
    let g = Goes::of(size);
    let mut s = Skin::default();
    crown(&mut s, foot, size, [t, mid], &g, a.seed);
    jet(&mut s, foot, size, [t, mid], &g, a.seed);
    // Drops: off the fingers' ends as they fly, a few off the jet.
    let flies = 2. * g.up / G;
    let many = (110. * a.sparks) as u32;
    for i in 0..many {
        let u = |k: u32| luck(a.seed ^ 0x6472, i, k);
        let of_jet = i % 12 == 11;
        let (from, th) = (if of_jet { g.jet + 0.1 * flies * u(1) } else { flies * (0.02 + 0.42 * u(1) * u(1)) }, TAU * u(2));
        if mid <= from { continue }
        let k = 0.72 + 0.62 * u(3);
        let (up, out) = if of_jet { (g.leaps * (1.02 + 0.10 * u(3)), g.out * 0.25 * u(4)) } else { (g.up * k * (1. - 0.5 * from / flies), g.out * (0.8 + 1.5 * u(4))) };
        let r0 = if of_jet { 0. } else { size * 0.15 + out * from };
        let z = |age: f32| (if of_jet { 0. } else { up * from * 0.6 }) + up * age - G * age * age / 2.;
        let r = size * (0.0035 + 0.0135 * u(5).powi(3)) * if of_jet { 1.6 } else { 1. };
        if z(mid - from) < -r { continue }
        let age = t - from;
        let way = [th.cos(), th.sin()];
        let far = r0 + out * age;
        s.drop(add(foot, [way[0] * far, way[1] * far, z(age)]), r, [way[0] * out, way[1] * out, up - G * age], n.pixel(foot) * 9. < r);
    }
    // Rings that run out over what it fell on.
    if a.rings > 0 {
        for i in 0..a.rings {
            let from = flies * 0.28 * i as f32;
            if mid - from <= 0.02 { continue }
            let age = (t - from).max(0.01);
            let r = size * 0.2 + (size * 1.1).sqrt() * 0.62 * age;
            let high = size * 0.020 * (-age * 1.9 / size.sqrt()).exp() * step(0., 0.1, age) * step(lasts(size), lasts(size) * 0.55, mid);
            if high < size * 2e-4 { continue }
            let wide = size * (0.045 + 0.03 * age / flies);
            let rows: Vec<Vec<V3>> = (0..14).map(|k| {
                let (o, z) = if k <= 10 { let x = k as f32 / 5. - 1.; (-x, (1. - x * x).powi(2) * high) } else { ((k as f32 - 12.) / 2.5 * 1.0, -high * 0.05) };
                (0..96).map(|j| { let (sn, c) = (TAU * j as f32 / 96.).sin_cos(); add(foot, [(r + o * wide) * c, (r + o * wide) * sn, z + 0.0006 * size]) }).collect()
            }).collect();
            s.ring(&rows);
        }
    }
    s
}

/// A ribbon of water along its path, as it is at a part `ph` of its loop; `mid` is that of the picture's middle.
fn ribbon(n: &Now, ph: f32, mid: f32, at: &[V3]) -> Skin {
    let a = n.ask;
    let way = Curve::new(at, a.bend * 0.25);
    let mut s = Skin::default();
    let (r, long) = (a.size / 2., way.long);
    let u = |k: u32| luck(a.seed ^ 0x7277, 0, k);
    // Waves that run along it a whole number of times in a loop: slow and long, quick and short.
    let runs = |per: f32| -> (f32, f32) { let k = (long / (r * per)).max(0.5); (k, (0.55 * a.speed * a.round * per / 9. / (r * per) * 0.9 * r.max(0.02) / 0.03).round().clamp(1., 60.)) };
    let waves: Vec<(f32, f32, f32, f32, f32)> = [(26., 0.30), (13., 0.20), (7.3, 0.11), (4.1, 0.05)].iter().enumerate().map(|(i, (per, k))| { let (w, t) = runs(*per); (w, t, k * a.wild, TAU * u(i as u32), (u(9 + i as u32) - 0.5) * 2.) }).collect();
    let rows = ((long / (r * 0.22)) as usize).clamp(60, 700);
    let around = 28;
    let twist = a.twist * long / (r * 34.);
    let body: Vec<Vec<V3>> = (0..=rows).map(|i| {
        let x = i as f32 / rows as f32;
        // Drawn out to a point at both ends, longer behind.
        let full = ends(x, (r * 9. / long).min(0.45), (r * 5. / long).min(0.3)).powf(0.7);
        let swell = 1. + waves.iter().map(|w| w.2 * (TAU * (w.0 * x - w.1 * ph) + w.3).sin()).sum::<f32>();
        // It sways about its path, less where it is held.
        let off = |k: f32| (TAU * (long / (r * 31.) * x - k * ph) + TAU * u(20 + k as u32)).sin() * r * 0.55 * a.wild * full;
        let (ox, oy) = (off(1.), off(2.));
        let turn = TAU * (twist * x - ph) + u(30) * TAU;
        (0..around).map(|j| {
            let th = TAU * j as f32 / around as f32;
            let (sn, c) = th.sin_cos();
            let skin = 1. + waves.iter().skip(1).map(|w| 0.55 * w.2 * (TAU * (w.0 * x - w.1 * ph) + w.3 * 1.7 + th * w.4.signum() * (1. + (w.4.abs() * 2.).floor())).sin()).sum::<f32>();
            // Flat as a ribbon is, and turning.
            let (px, py) = (c * 1.25 * skin, sn * 0.72 * skin);
            let k = r * (full * swell).max(0.012);
            let (ts, tc) = turn.sin_cos();
            way.beside(x, ox + (px * tc - py * ts) * k, oy + (px * ts + py * tc) * k)
        }).collect()
    }).collect();
    s.tube(&body);
    // Drops that go with it, thrown off and falling behind.
    let many = (long / (r * 5.) * 2.2 * a.sparks).min(400.) as u32;
    for i in 0..many {
        let u = |k: u32| luck(a.seed ^ 0x6472, i, k);
        let often = 1. + (u(1) * 3.).floor();
        let gone = (mid * often + u(2)).fract();
        if gone * (1. - gone) < 0.01 { continue }
        let gone = (gone + (ph - mid) * often).clamp(0., 1.);
        let life = (4. * gone * (1. - gone)).max(0.01);
        let x = (0.04 + 0.9 * u(3) + 0.16 * (gone - 0.5)).clamp(0., 1.);
        let (sn, c) = (TAU * (u(4) + 0.3 * gone)).sin_cos();
        let off = r * (0.7 + (1.1 + 2.6 * u(5) * u(5)) * gone.sqrt());
        let mut p = way.beside(x, c * off, sn * off);
        p[2] -= r * 1.6 * gone * gone;
        let big = r * (0.05 + 0.22 * u(6).powi(3)) * life.sqrt();
        let v = mul(way.at(x).1[0], 1.5);
        s.drop(p, big, v, n.pixel(p) * 7. < big);
    }
    s
}

/// One of them, at each of these times from the picture's middle.
pub fn solid(n: &Now, offs: &[f32]) -> Option<Solid> {
    let a = n.ask;
    let made: Vec<Skin> = if a.kind == Kind::Splash {
        // The clock begins where a still shows it best.
        let mid = (n.phase() * a.round + prime(a.size)) % a.round * a.speed.max(1e-3);
        offs.iter().map(|o| splash(n, mid + o * a.speed.max(1e-3), mid)).collect()
    } else {
        let (mid, k) = (n.phase(), n.here.len());
        offs.iter().enumerate().map(|(i, o)| ribbon(n, mid + o / a.round, mid, &n.here[if offs.len() < 2 { k / 2 } else { i * (k - 1) / (offs.len() - 1) }].at)).collect()
    };
    (!made[0].tris.is_empty()).then(|| Solid { meshes: made.into_iter().map(Skin::mesh).collect(), mats: vec![water(n, if a.kind == Kind::Splash { a.size * 0.12 } else { a.size * 1.6 })] })
}

// ------------------------------------------------------------------ for a game

/// Its film: so many pictures a side, each so many pixels a side.
pub const FILM: (usize, usize) = (8, 256);
/// What a picture of it holds, in its size: how wide it is, how high, and how much of that is under its foot.
pub const CARD: [f32; 3] = [1.8, 1.8, 0.45];
/// From how far above it is seen, in radians.
const ABOVE: f32 = 0.24;

/// The crown and the jet of a splash from its start to its end, seen from a little above: the way its surface faces
/// (right, up; half is none), how much water there is behind a pixel, and how much of the pixel it covers.
pub fn film(a: &super::FxAsk) -> Vec<u8> {
    const FINE: usize = 2;
    let (many, one) = FILM;
    let big = one * FINE;
    let g = Goes::of(a.size);
    let (sn, cs) = ABOVE.sin_cos();
    let cells: Vec<Vec<u8>> = (0..many * many).into_par_iter().map(|i| {
        let t = (i as f32 + 0.5) / (many * many) as f32 * lasts(a.size);
        let mut s = Skin::default();
        crown(&mut s, [0.; 3], a.size, [t, t], &g, a.seed);
        jet(&mut s, [0.; 3], a.size, [t, t], &g, a.seed);
        // To the right, up, and toward the eye, in its size.
        let turned = |p: V3| -> V3 { [p[0], p[2] * cs + p[1] * sn, p[2] * sn - p[1] * cs] };
        let at: Vec<V3> = s.at.iter().map(|p| mul(turned(*p), 1. / a.size)).collect();
        let mut face = vec![[0f32; 3]; at.len()];
        for t in &s.tris { let [a, b, c] = t.map(|i| at[i as usize]); let w = cross(sub(b, a), sub(c, a)); t.iter().for_each(|i| face[*i as usize] = add(face[*i as usize], w)) }
        // Of each pixel: the nearest that looks this way, the farthest that does, and how much is between front and back.
        let mut fine = vec![([0f32; 3], f32::MIN, [0f32; 3], f32::MAX, 0f32); big * big];
        let k = big as f32 / CARD[0];
        let put = |p: V3| [(p[0] + CARD[0] / 2.) * k, (CARD[1] - CARD[2] - p[1]) * k];
        for t in &s.tris {
            let [p, q, r] = t.map(|i| put(at[i as usize]));
            let turn = |a: [f32; 2], b: [f32; 2], c: [f32; 2]| (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
            let all = turn(p, q, r);
            if all.abs() < 1e-9 { continue }
            let span = |k: usize| (p[k].min(q[k]).min(r[k]).max(0.) as usize, (p[k].max(q[k]).max(r[k]).ceil().max(0.) as usize).min(big));
            for y in span(1).0..span(1).1 {
                for x in span(0).0..span(0).1 {
                    let c = [x as f32 + 0.5, y as f32 + 0.5];
                    let w = [turn(q, r, c) / all, turn(r, p, c) / all, turn(p, q, c) / all];
                    if w.iter().any(|w| *w < 0.) { continue }
                    let deep: f32 = (0..3).map(|i| w[i] * at[t[i] as usize][2]).sum();
                    let f = &mut fine[y * big + x];
                    // Down the picture is down: what turns the other way round looks this way.
                    if all < 0. {
                        let way: V3 = std::array::from_fn(|k| (0..3).map(|i| w[i] * unit(face[t[i] as usize])[k]).sum());
                        if deep > f.1 { (f.0, f.1) = (way, deep) }
                        if deep < f.3 { (f.2, f.3) = (way, deep) }
                        f.4 += deep;
                    } else { f.4 -= deep }
                }
            }
        }
        (0..one * one).flat_map(|i| {
            let mut sum = [0f32; 4];
            for j in 0..FINE * FINE {
                let f = &fine[(i / one * FINE + j / FINE) * big + i % one * FINE + j % FINE];
                if f.1 == f32::MIN { continue }
                // The far wall is seen through the near one.
                let w = add(f.0, mul(f.2, if f.3 < f.1 - 0.05 { 0.5 } else { 0. }));
                let l = len(w).max(1e-6);
                sum = [sum[0] + w[0] / l, sum[1] + w[1] / l, sum[2] + (f.4.max(0.) * 14.).min(1.), sum[3] + 1.];
            }
            let n = sum[3].max(1.);
            [0.5 + sum[0] / n * 0.5, 0.5 + sum[1] / n * 0.5, sum[2] / n, sum[3] / (FINE * FINE) as f32].map(|x| (x.clamp(0., 1.) * 255. + 0.5) as u8)
        }).collect()
    }).collect();
    let mut out = Vec::with_capacity(many * many * one * one * 4);
    for y in 0..many * one {
        for x in 0..many { out.extend_from_slice(&cells[y / one * many + x][y % one * one * 4..][..one * 4]) }
    }
    out
}

/// What a game needs to know to have a splash go alike: seconds, metres a second.
pub fn told(a: &super::FxAsk) -> serde_json::Value {
    let (g, k) = (Goes::of(a.size), a.speed.max(1e-3));
    let r = |x: f32| ((x as f64) * 1e4).round() / 1e4;
    serde_json::json!({"lasts_s": r(lasts(a.size) / k), "up_ms": r(g.up * k), "out_ms": r(g.out * k), "card": CARD.map(r), "film": [FILM.0, r(lasts(a.size) / k)], "rings": a.rings})
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::fx::{FxAsk, Here};
    use crate::render::eye::Eye;
    use serde_json::json;

    fn skin(more: serde_json::Value, t: f32) -> Skin {
        let a = FxAsk::read(&more, "").unwrap();
        let eye = Eye { at: [0., -4., 1.], right: [1., 0., 0.], up: [0., 0., 1.], back: [0., -1., 0.], half: [0.4, 0.4], off: [0.; 2], flat: false, lens: 0., focus: 4., goes: None };
        let at = if a.kind == Kind::Splash { vec![[0.; 3]] } else { vec![[-1., 0., 1.], [0., 0.2, 1.4], [1., 0., 0.8]] };
        let n = Now { ask: &a, time: 0., open: 0., here: vec![Here { at: at.clone(), past: Vec::new(), bare: false }], body: Vec::new(), eye: &eye, across: 800, exposure: 1., film: false };
        if a.kind == Kind::Splash { splash(&n, t, t) } else { ribbon(&n, t, t, &at) }
    }

    /// How much is in it: more than nothing when its faces look outward.
    fn holds(s: &Skin) -> f32 {
        s.tris.iter().map(|t| { let [a, b, c] = t.map(|i| s.at[i as usize]); dot(a, cross(b, c)) / 6. }).sum()
    }

    fn closed(s: &Skin) {
        assert!(s.at.iter().flatten().all(|x| x.is_finite()));
        let mut edges = std::collections::HashMap::new();
        for t in &s.tris {
            for (a, b) in [(t[0], t[1]), (t[1], t[2]), (t[2], t[0])] { *edges.entry((a, b)).or_insert(0) += 1 }
        }
        assert!(edges.iter().all(|((a, b), n)| *n == 1 && edges.get(&(*b, *a)) == Some(&1)), "light goes in and does not come out");
    }

    #[test]
    fn a_splash_rises_and_falls_and_is_closed() {
        let size = 0.5;
        let high = |t: f32| { let s = skin(json!({"kind": "splash", "size": size, "sparks": 0, "rings": 0}), t); closed(&s); if s.tris.is_empty() { 0. } else { assert!(holds(&s) > 0., "{t}: {}", holds(&s)); s.at.iter().map(|p| p[2]).fold(0f32, f32::max) } };
        let whole = lasts(size);
        let h: Vec<f32> = [0.05, 0.2, 0.5, 0.98].iter().map(|k| high(k * whole)).collect();
        assert!(h[0] < h[1] && h[1] > 0.4 * size && h[2] > 0.05 * size && h[3] < 0.3 * size, "{h:?}");
        closed(&skin(json!({"kind": "splash", "size": size}), prime(size)));
        // One twice as large takes longer, as it does.
        assert!((lasts(2. * size) / lasts(size) - 2f32.sqrt()).abs() < 0.01);
    }

    #[test]
    fn a_splashs_film_has_it_all_and_faces_right() {
        let a = FxAsk::read(&json!({"kind": "splash", "size": 0.4}), "").unwrap();
        let (f, (many, one)) = (film(&a), FILM);
        let side = many * one;
        assert_eq!(f.len(), side * side * 4);
        let at = |c: usize, x: usize, y: usize| -> &[u8] { let i = ((c / many * one + y) * side + c % many * one + x) * 4; &f[i..i + 4] };
        let much = |c: usize| (0..one * one).filter(|i| at(c, i % one, i / one)[3] > 127).count() as f32 / (one * one) as f32;
        assert!(much(0) < 0.05 && much(14) > 0.08 && much(63) < 0.01, "{} {} {}", much(0), much(14), much(63));
        // None is cut off at a picture's side, or runs into the next.
        for c in 0..many * many { for i in 0..one { for (x, y) in [(0, i), (one - 1, i), (i, 0), (i, one - 1)] { assert_eq!(at(c, x, y)[3], 0, "picture {c} at {x} {y}") } } }
        // Its right side looks to the right: at its foot, where it is a wall. Higher up its inside is seen, and threads are round.
        let there: Vec<[usize; 2]> = (0..one * one).map(|i| [i % one, i / one]).filter(|[x, y]| at(8, *x, *y)[3] > 127).collect();
        let [(x0, x1), (y0, y1)] = [0, 1].map(|k| (there.iter().map(|p| p[k]).min().unwrap(), there.iter().map(|p| p[k]).max().unwrap()));
        let side = |on: fn(f32) -> bool| { let s: Vec<f32> = there.iter().filter(|p| p[1] * 20 > y1 * 11 + y0 * 9 && on((p[0] - x0) as f32 / (x1 - x0) as f32)).map(|p| at(8, p[0], p[1])[0] as f32).collect(); s.iter().sum::<f32>() / s.len() as f32 };
        let (l, r) = (side(|x| x < 0.3), side(|x| x > 0.7));
        assert!(l < 100. && r > 155., "{l} {r}");
    }

    #[test]
    fn a_ribbon_keeps_to_its_path_and_meets_itself() {
        let ask = json!({"kind": "water", "at": [0, 0, 0], "to": [1, 0, 0], "size": 0.08, "sparks": 0});
        let (a, b) = (skin(ask.clone(), 0.), skin(ask.clone(), 1.));
        closed(&a);
        assert!(holds(&a) > 0.);
        assert!(a.at.iter().zip(&b.at).all(|(p, q)| len(sub(*p, *q)) < 1e-4), "it is not as it was after its loop");
        let way = Curve::new(&[[-1., 0., 1.], [0., 0.2, 1.4], [1., 0., 0.8]], 0.);
        for p in &a.at {
            let off = (0..=400).map(|i| len(sub(*p, way.at(i as f32 / 400.).0))).fold(f32::MAX, f32::min);
            assert!(off < 0.12, "{off}");
        }
    }
}
