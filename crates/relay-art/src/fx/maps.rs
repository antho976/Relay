//! What an effect takes to a game (docs/ART.md, "Effects"): small pictures of what it is made of, by the same hand
//! that draws it in a render, for a material to move, bend and colour; and in numbers what it was asked for.
//! Nothing here is a film of it: the game's own shader and particles make that, at any size and from every side.

use super::ask::{Facing, FxAsk, Kind};
use super::curve::Curve;
use super::glow::Line;
use super::noise::{luck, step, Noise, Skin};
use super::{beam, blast, flame, flying, orb, ring, water, Here, Now};
use crate::render::eye::Eye;
use crate::render::mood::Spot;
use rayon::prelude::*;
use relay_mesh::math::{len, sub, V3};
use serde_json::{json, Value};
use std::f32::consts::TAU;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex, OnceLock};

/// Four channels of numbers, 0 to 1 each, a byte apiece.
#[derive(Clone)]
pub struct Map {
    /// Its file's name without the end. One that is the same for every effect is named for no one.
    pub name: String,
    /// What the material calls it.
    pub what: &'static str,
    pub size: [usize; 2],
    pub data: Arc<Vec<u8>>,
    /// Its file, when that was read back: then there are no numbers of it.
    kept: Option<Arc<Vec<u8>>>,
}

impl Map {
    pub fn png(&self) -> Vec<u8> {
        if let Some(k) = &self.kept { return k.to_vec() }
        crate::tex::paint::png(&self.data, self.size[0], png::ColorType::Rgba)
    }
}

/// How bright a channel that holds light is where it is full: it is kept by its root, for what is faint.
const FULL: f32 = 4.;

fn byte(x: f32) -> u8 {
    (x.clamp(0., 1.) * 255. + 0.5) as u8
}

fn light(x: f32) -> f32 {
    (x.max(0.) / FULL).sqrt()
}

/// Something about nothing, -1.4 to 1.4.
fn about(x: f32) -> f32 {
    0.5 + x * 0.35
}

/// A flat picture that lines are drawn into.
struct Flat {
    size: [usize; 2],
    v: Vec<[f32; 4]>,
    /// What the line being drawn has given each pixel, and which line that was: where two pieces of one meet it is
    /// no brighter.
    was: Vec<(u32, f32, [f32; 4])>,
    line: u32,
}

impl Flat {
    fn new(size: [usize; 2]) -> Flat {
        Flat { size, v: vec![[0.; 4]; size[0] * size[1]], was: vec![(0, 0., [0.; 4]); size[0] * size[1]], line: 0 }
    }

    /// Lifts the pen.
    fn next(&mut self) {
        self.line += 1;
    }

    /// From a place to a place in pixels, so wide and so bright at each. `round`: what leaves it at one side comes
    /// in at the other.
    fn draw(&mut self, p: [[f32; 2]; 2], r: [f32; 2], c: [[f32; 4]; 2], round: bool) {
        let [w, h] = self.size.map(|n| n as i32);
        let far = r[0].max(r[1]).max(0.6) * 2.6;
        let span = |k: usize| ((p[0][k].min(p[1][k]) - far).floor() as i32, (p[0][k].max(p[1][k]) + far).ceil() as i32);
        let ((x0, x1), (y0, y1)) = (span(0), span(1));
        let d = [p[1][0] - p[0][0], p[1][1] - p[0][1]];
        let long = (d[0] * d[0] + d[1] * d[1]).max(1e-9);
        for y in y0.max(0)..=y1.min(h - 1) {
            for x in if round { x0..=x1 } else { x0.max(0)..=x1.min(w - 1) } {
                let q = [x as f32 + 0.5 - p[0][0], y as f32 + 0.5 - p[0][1]];
                let t = ((q[0] * d[0] + q[1] * d[1]) / long).clamp(0., 1.);
                let off = ((q[0] - d[0] * t).powi(2) + (q[1] - d[1] * t).powi(2)).sqrt();
                let thin = r[0] + (r[1] - r[0]) * t;
                let wide = thin.max(0.6);
                let k = (-(off / wide).powi(2)).exp() * thin / wide;
                if k < 1e-3 { continue }
                let i = (y * w + x.rem_euclid(w)) as usize;
                let had = &mut self.was[i];
                if had.0 != self.line { *had = (self.line, 0., [0.; 4]) }
                if k <= had.1 { continue }
                let now: [f32; 4] = std::array::from_fn(|n| k * (c[0][n] + (c[1][n] - c[0][n]) * t));
                (0..4).for_each(|n| self.v[i][n] += now[n] - had.2[n]);
                *had = (self.line, k, now);
            }
        }
    }

    /// Lines of light in the world, each a channel's by `onto`, seen by `at`.
    fn lines(&mut self, lines: &[Line], scale: f32, at: impl Fn(V3) -> [f32; 2], onto: impl Fn(V3) -> [f32; 4]) {
        let mut end: Option<V3> = None;
        for l in lines {
            if end != Some(l.at[0]) { self.next() }
            end = Some(l.at[1]);
            self.draw(l.at.map(&at), l.r.map(|r| r * scale), l.c.map(&onto), false);
        }
        self.next();
    }

    fn lay(&self, onto: &mut [u8], stride: usize, at: [usize; 2]) {
        for (y, row) in self.v.chunks(self.size[0]).enumerate() {
            for (x, v) in row.iter().enumerate() {
                let i = ((at[1] + y) * stride + at[0] + x) * 4;
                (0..4).for_each(|k| onto[i + k] = byte(light(v[k])));
            }
        }
    }

    fn bytes(&self) -> Vec<u8> {
        let mut out = vec![0; self.v.len() * 4];
        self.lay(&mut out, self.size[0], [0, 0]);
        out
    }
}

/// Colours that say of each how much is core, main and edge: any three then colour it as a render would be.
const PURE: [V3; 3] = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];

/// An effect as it is asked for, by itself.
fn plain(kind: Kind) -> FxAsk {
    let name = super::ask::KINDS.iter().find(|k| k.1 == kind).map_or("orb", |k| k.0);
    FxAsk { ramp: PURE, ..FxAsk::read(&json!({"kind": name, "at": [0, 0, 0], "to": [1, 0, 0]}), "").unwrap_or_else(|_| FxAsk { ramp: PURE, ..FxAsk::read(&json!({"kind": name}), "").expect("a kind by itself") }) }
}

fn straight() -> Eye {
    Eye { at: [0., -4., 0.], right: [1., 0., 0.], up: [0., 0., 1.], back: [0., -1., 0.], half: [0.5; 2], off: [0.; 2], flat: true, lens: 0., focus: 4., goes: None }
}

fn now<'a>(ask: &'a FxAsk, eye: &'a Eye, at: Vec<V3>, time: f32) -> Now<'a> {
    Now { ask, time, open: 0., here: vec![Here { at, past: Vec::new(), bare: false }], body: Vec::new(), eye, across: 1024, exposure: 1., film: false }
}

/// A square folded round a ball (an octahedron laid flat), each place on it by `each`.
fn folded(n: usize, each: impl Fn(V3) -> [f32; 4] + Sync) -> Vec<u8> {
    let s = Skin::sized(n, each);
    s.values().iter().flat_map(|v| v.map(byte)).collect()
}

/// The skin of a burning ball: how thick its fire is, the gaps in it, the threads on it, and how its tongues are parted.
fn skin() -> Map {
    static MADE: OnceLock<Map> = OnceLock::new();
    crate::threads::once_wide(&MADE, || {
        let (slow, fast) = (Noise::new(7919, 0., 1.), Noise::new(7919 ^ 0x5a5a, 0., 2.));
        let data = folded(1024, |q| {
            let [cloud, gap, net, parts] = orb::boil(&slow, &fast, q, 3., 0., 1.);
            [about(cloud), gap, light(net), parts.max(0.)]
        });
        Map { name: "T_FX_Skin".into(), what: "Skin", size: [1024; 2], data: Arc::new(data), kept: None }
    }).clone()
}

/// Eight wisps, each from the middle of its foot upward: core, main, edge, and how far along it a place is.
fn wisps() -> Map {
    static MADE: OnceLock<Map> = OnceLock::new();
    crate::threads::once_wide(&MADE, || {
        const N: usize = 256;
        let a = plain(Kind::Orb);
        let noise = Noise::new(7919, 0., 1.);
        // The eight that stand highest of so many.
        let mut all: Vec<(f32, Vec<Line>)> = (0..40u32).into_par_iter().map(|i| {
            let mut lines = Vec::new();
            orb::wisp(&a, i, [0., 0., 1.], ([0.; 3], 1.), 0.25, &noise, &mut lines);
            (lines.iter().map(|l| l.at[1][2]).sum::<f32>() / lines.len() as f32, lines)
        }).collect();
        all.sort_by(|a, b| b.0.total_cmp(&a.0));
        let cells: Vec<Flat> = all[..8].par_iter().map(|(_, lines)| {
            let mut f = Flat::new([N, N]);
            // From just inside the ball to where the longest ends; brighter than in a render, where many lie over each other.
            let scale = N as f32 / 1.7;
            let at = |p: V3| [N as f32 / 2. + p[0] * scale, N as f32 - (p[2] - 0.93) * scale];
            f.lines(lines, scale, at, |c| [c[0] * 3., c[1] * 3., c[2] * 3., 0.]);
            f
        }).collect();
        let mut data = vec![0; 4 * N * 2 * N * 4];
        for (i, f) in cells.iter().enumerate() {
            f.lay(&mut data, 4 * N, [i % 4 * N, i / 4 * N]);
        }
        for (i, p) in data.as_chunks_mut::<4>().0.iter_mut().enumerate() {
            p[3] = byte(1. - (i / (4 * N) % N) as f32 / N as f32);
        }
        Map { name: "T_FX_Wisps".into(), what: "Wisps", size: [4 * N, 2 * N], data: Arc::new(data), kept: None }
    }).clone()
}

/// Threads that wind along it and meet themselves at its ends: two sheaves, the veils round them, and the strokes
/// of a brush.
fn threads() -> Map {
    static MADE: OnceLock<Map> = OnceLock::new();
    crate::threads::once_wide(&MADE, || {
        let [w, h] = [1024usize, 256usize];
        let noise = Noise::new(31, 0., 1.);
        let mut f = Flat::new([w, h]);
        let mut strand = |channel: usize, y: &dyn Fn(f32) -> f32, r: f32, k: &dyn Fn(f32) -> f32| {
            const FINE: usize = 256;
            f.next();
            let at = |i: usize| { let u = i as f32 / FINE as f32; ([u * w as f32, (0.5 + 0.5 * y(u)) * h as f32], { let mut c = [0.; 4]; c[channel] = k(u); c }) };
            for i in 0..FINE {
                let ((p, a), (q, b)) = (at(i), at(i + 1));
                f.draw([p, q], [r; 2], [a, b], true);
            }
        };
        for channel in 0..2u32 {
            for i in 0..26 {
                let u = |k: u32| luck(77 + channel, i, k);
                let wound = i % 4 != 0;
                let turns = if wound { (1. + (u(0) * 2.99).floor()) * if i % 2 == 0 { 1. } else { -1. } } else { 0. };
                let (rho, side, own) = (0.1 + 0.8 * u(1), u(2), u(3) * 16.);
                let pulses = 1. + (u(4) * 3.99).floor();
                // Round a ring of the noise, so that its end is its beginning.
                let sway = |x: f32| { let (s, c) = (TAU * x).sin_cos(); 0.18 * noise.at([c * 0.8, s * 0.8, own]) + 0.05 * noise.at([x * 16., own, 6.]) };
                strand(channel as usize, &|x| ((rho * (TAU * (turns * x + side)).cos()) + sway(x)).clamp(-0.97, 0.97), 0.7 + 1.5 * u(5) * u(5), &|x| (0.12 + 0.88 * step(0.2, 1., (TAU * (pulses * x + u(6))).sin())) * (0.35 + 0.65 * u(7)) * 1.6);
            }
        }
        for i in 0..9 {
            let u = |k: u32| luck(79, i, k);
            let (at, own) = ((i as f32 + u(0)) / 4.5 - 1., u(1) * 16.);
            strand(2, &|x| { let (s, c) = (TAU * x).sin_cos(); (at * 0.7 + 0.25 * noise.at([c, s, own])).clamp(-0.8, 0.8) }, 7. + 16. * u(2), &|x| step(-0.3, 0.7, noise.at([(TAU * x).cos() * 1.4, (TAU * x).sin() * 1.4, own + 9.])) * (0.35 + 0.65 * u(3)));
        }
        for i in 0..52 {
            let u = |k: u32| luck(80, i, k);
            let pulses = 1. + (u(0) * 2.99).floor();
            strand(3, &|_| (i as f32 + 0.5) / 26. - 1., (0.5 + 0.85 * u(1)) * h as f32 / 104., &|x| (0.12 + 0.88 * u(2).powi(3)) * (0.75 + 0.25 * (TAU * (pulses * x + u(3))).sin()) * 1.4);
        }
        Map { name: "T_FX_Threads".into(), what: "Threads", size: [w, h], data: Arc::new(f.bytes()), kept: None }
    }).clone()
}

/// Air, that meets itself on every side: two clouds, folds, and a finer grain.
fn flow() -> Map {
    static MADE: OnceLock<Map> = OnceLock::new();
    crate::threads::once_wide(&MADE, || {
        const N: usize = 512;
        let (a, b) = (Noise::new(5, 0., 1.), Noise::new(6, 0., 1.));
        let data = (0..N * N).into_par_iter().with_min_len(1024).flat_map_iter(|i| {
            let p = [(i % N) as f32 / N as f32 * 16., (i / N) as f32 / N as f32 * 16., 0.5];
            [about(a.cloudy(p, 4)), about(b.cloudy(p, 4)), a.veins([p[0], p[1], 7.5], 3), about(b.at([p[0] * 4., p[1] * 4., 2.5]))].map(byte)
        }).collect();
        Map { name: "T_FX_Flow".into(), what: "Flow", size: [N, N], data: Arc::new(data), kept: None }
    }).clone()
}

/// Four bolts, two and two, each from its left end to its right: core, main and edge, that three times as bright as it is,
/// for it is faint and would have few of the picture's steps.
fn bolts(a: &FxAsk, long: f32) -> Vec<u8> {
    let [w, h] = [1024usize, 512usize];
    let eye = straight();
    let four: Vec<Flat> = (0..4u32).into_par_iter().map(|i| {
        let own = FxAsk { ramp: PURE, seed: a.seed.wrapping_add(i * 101), source: false, strike: false, bend: 0., time: 0., ..a.clone() };
        let made = beam::lightning(&now(&own, &eye, vec![[0.; 3], [long, 0., 0.]], 1e-4));
        let mut f = Flat::new([w, h]);
        let scale = w as f32 / long;
        f.lines(&made.lines[0], scale, |p| [p[0] * scale, h as f32 / 2. + p[2] * scale], |c| [c[0], c[1], c[2] * 3., 0.]);
        f
    }).collect();
    let mut data = vec![0; 2 * w * 2 * h * 4];
    for (i, f) in four.iter().enumerate() {
        f.lay(&mut data, 2 * w, [i % 2 * w, i / 2 * h]);
    }
    data
}

/// What is written on a ring: the signs, the star, the hoops and the marks, a channel each, for they turn apart.
fn signs(a: &FxAsk) -> Vec<u8> {
    const N: usize = 1024;
    let own = FxAsk { ramp: PURE, facing: Facing::Way([0., 0., 1.]), size: 2., time: 0., ..a.clone() };
    let eye = straight();
    let (lines, [band, hoops, runes, marks, star]) = ring::signs(&now(&own, &eye, vec![[0.; 3]], 0.), 0, true);
    let mut f = Flat::new([N, N]);
    let scale = N as f32 / 2.12;
    for (channel, part) in [(2, band..hoops), (0, hoops..runes), (3, runes..marks), (1, marks..star)] {
        f.lines(&lines[part], scale, |p| [N as f32 / 2. + p[0] * scale, N as f32 / 2. - p[1] * scale], |c| { let mut out = [0.; 4]; out[channel] = c[0] + c[1] + c[2]; out });
    }
    f.bytes()
}

/// The cells of a shield: how far off its wall a place in one is, which of sixteen sorts it is (so far apart that a game's
/// compressed picture cannot mix them up), a cloud, and whether there are cells at all. So large that a wall is two or three pixels of it wide.
fn cells(a: &FxAsk) -> Vec<u8> {
    let c = ring::Cells::new(a.cells);
    let slow = Noise::new(a.seed.wrapping_mul(7919), 0., 1.);
    folded(2048, |q| {
        let (edge, who) = if c.times > 0 { c.at(q) } else { (1., 0) };
        [edge * 2., ((luck(a.seed, who, 0) * 16.).floor() + 0.5) / 16., about(slow.cloudy(q.map(|x| x * 1.7), 3)), if c.times > 0 { 1. } else { 0. }]
    })
}

/// Eight balls of folded smoke, two rows of four, as light finds them: how much gets to what is seen of each from above and
/// from below, how much of what is seen is a fold's dark side, and how much of it is there. The game sends up many of them,
/// each turned over by chance, and lights them by the sun and by the fire they come from.
fn puffs() -> Map {
    static MADE: OnceLock<Map> = OnceLock::new();
    crate::threads::once_wide(&MADE, || {
        const N: usize = 256;
        const V: usize = 96;
        let cells: Vec<Vec<[u8; 4]>> = (0..8u32).into_par_iter().map(|k| {
            let noise = Noise::new(3301 + k * 17, 0., 1.);
            let q = |i: usize| (i as f32 + 0.5) / V as f32 * 2. - 1.;
            // Lobes on lobes: a ball pushed about by slow air, and eaten into by quick.
            let thick: Vec<f32> = (0..V * V * V).into_par_iter().with_min_len(4096).map(|i| {
                let p = [q(i % V), q(i / V % V), q(i / V / V)];
                let bent = noise.push([p[0] * 1.3 + 3., p[1] * 1.3, p[2] * 1.3]);
                let b: V3 = std::array::from_fn(|k| p[k] + bent[k] * 0.22);
                let lobes = 1. - noise.cloudy([b[0] * 2.6, b[1] * 2.6, b[2] * 2.6 + 9.], 1).abs() * 1.7;
                let fine = 1. - noise.cloudy([b[0] * 6.1, b[1] * 6.1, b[2] * 6.1 + 5.], 3).abs() * 1.8;
                let r = len(b);
                let rim = (1. - len(p)).clamp(0., 0.12) / 0.12;
                step(0., 0.55, 0.52 - r + 0.24 * lobes + 0.17 * fine) * rim
            }).collect();
            // What light has come through on its way down, and on its way up.
            let per = 5.5 * 2. / V as f32;
            let through = |up: bool| -> Vec<f32> {
                let mut out = vec![1f32; V * V * V];
                for j in 1..V {
                    let (z, was) = if up { (V - 1 - j, V - j) } else { (j, j - 1) };
                    for y in 0..V { for x in 0..V {
                        // It spreads as it goes, or it draws lines down the smoke.
                        let (mut s, mut n) = (0., 0.);
                        for (a, b) in [(0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)] {
                            let (x, y) = (x as i32 + a, y as i32 + b);
                            if x < 0 || y < 0 || x >= V as i32 || y >= V as i32 { continue }
                            let i = x as usize + V * (y as usize + V * was);
                            (s, n) = (s + out[i] * (-thick[i] * per).exp(), n + 1.);
                        }
                        out[x + V * (y + V * z)] = s / n;
                    } }
                }
                out
            };
            let (above, below) = (through(true), through(false));
            (0..N * N).map(|i| {
                let (x, z) = ((i % N) as f32 / N as f32 * V as f32 - 0.5, (N - 1 - i / N) as f32 / N as f32 * V as f32 - 0.5);
                let (x0, z0) = (x.clamp(0., V as f32 - 1.001) as usize, z.clamp(0., V as f32 - 1.001) as usize);
                let (fx, fz) = ((x - x0 as f32).clamp(0., 1.), (z - z0 as f32).clamp(0., 1.));
                let at = |v: &[f32], y: usize| { let p = |a: usize, b: usize| v[(x0 + a).min(V - 1) + V * (y + V * (z0 + b).min(V - 1))]; (p(0, 0) * (1. - fx) + p(1, 0) * fx) * (1. - fz) + (p(0, 1) * (1. - fx) + p(1, 1) * fx) * fz };
                let (mut lets, mut c) = (1f32, [0f32; 3]);
                for y in 0..V {
                    let d = at(&thick, y);
                    if d <= 0. { continue }
                    let k = lets * (1. - (-d * per).exp());
                    c = [c[0] + k * at(&above, y), c[1] + k * at(&below, y), c[2] + k * y as f32 / V as f32];
                    lets *= (-d * per).exp();
                }
                let a = 1. - lets;
                let k = 1. / a.max(1e-3);
                [byte((c[0] * k).sqrt()), byte((c[1] * k).sqrt()), byte(step(0.15, 0.6, c[2] * k)), byte(a)]
            }).collect()
        }).collect();
        let mut data = vec![0u8; 4 * N * 2 * N * 4];
        for (k, c) in cells.iter().enumerate() {
            for (i, p) in c.iter().enumerate() {
                let at = ((k / 4 * N + i / N) * 4 * N + k % 4 * N + i % N) * 4;
                data[at..at + 4].copy_from_slice(p);
            }
        }
        Map { name: "T_FX_Puffs".into(), what: "Puffs", size: [4 * N, 2 * N], data: Arc::new(data), kept: None }
    }).clone()
}

/// Of the film of a fire that is torn: pictures a side and how wide each is, and how wide each is of how it goes.
const BLAZE: (usize, usize, usize) = (8, 512, 128);
/// Steps of the air from one of its pictures to the next, and how far, in a picture's width and height, what is seen may
/// have gone by then.
const PACE: usize = 3;
const GOES: f32 = 0.16;

/// How long that film is: as fast as a fire so large burns, and a little slower, for an eye that sees it on a screen.
pub(super) fn blaze_s(a: &FxAsk) -> f32 {
    (BLAZE.0 * BLAZE.0 * PACE) as f32 / crate::fluid::burn::CLIMB * flame::climbs(a.size) * 1.3
}

/// The film of a torn fire, by the air that carries it ([`crate::fluid::burn`]): how much there is of its core's colour, its
/// own and its edge's, by [`FILM_FULL`], and how much it hides; and how far what is seen goes until the next picture. It goes by its shape and not
/// by its size, its colours or how bright it is, so it is made once for all that differ in no more than those.
fn blaze(a: &FxAsk, px: usize, kept: Option<&Path>) -> [Map; 2] {
    use crate::fluid::burn::{Burn, Seen};
    let (side, _, small) = BLAZE;
    let [w, h, low] = flame::card(&a.like, a.wide);
    let like = &a.like;
    // A torch's is of one tongue: thinner, or it is a ball.
    let (one, base) = (like.base < 0.2, like.base * a.wide);
    let own = Burn { base: if one { base * 0.8 } else { base }, slim: if one { like.slim * 0.62 } else { like.slim }, side: w / 2., high: h - low, low: low + 0.04, churn: like.churn * a.wild.sqrt(), cells: 77., burns: if one { 46. } else { 27. }, seed: a.seed };
    let key = blake3::hash(format!("burn 3 {own:?} {side} {px} {small} {PACE} {GOES} {FILM_FULL:?}").as_bytes()).to_hex();
    let file = |what: &str| kept.map(|d| d.join("fx").join(format!("burn-{}-{what}.png", &key[..40])));
    let name = |what: &str| format!("T_FX_{}_{what}", crate::tex::bare(&a.name));
    let map = |what: &'static str, px: usize, data: Vec<u8>, kept: Option<Vec<u8>>| Map { name: name(what), what, size: [side * px; 2], data: Arc::new(data), kept: kept.map(Arc::new) };
    let read = |what: &str| file(what).and_then(|f| std::fs::read(f).ok());
    if let (Some(film), Some(way)) = (read("Film"), read("Way")) { return [map("Film", px, Vec::new(), Some(film)), map("Way", small, Vec::new(), Some(way))] }
    // Its last pictures give way to those before its first, so that it goes round.
    let (n, over) = (side * side, side * side * 3 / 8);
    let steps: Vec<usize> = (0..n + over).map(|i| 90 + i * PACE).collect();
    let mut frames: Vec<Vec<Seen>> = Vec::with_capacity(n);
    own.looks(&steps, [-w / 2., -low], [w, h], [px; 2], |i, now| {
        if i < n { frames.push(now); return }
        let t = (i - n + 1) as f32 / (over + 1) as f32;
        frames[i - n].par_iter_mut().zip(now).for_each(|(a, b)| {
            let (x, y) = (a.c[3] * t, b.c[3] * (1. - t));
            a.way = std::array::from_fn(|k| if x + y > 0. { (a.way[k] * x + b.way[k] * y) / (x + y) } else { 0. });
            a.c = std::array::from_fn(|k| a.c[k] * t + b.c[k] * (1. - t));
        });
    });
    type Four<'a> = &'a (dyn Fn(&[Seen], usize, usize) -> [u8; 4] + Sync);
    let sheet = |px: usize, each: Four| -> Vec<u8> {
        (0..(side * px).pow(2)).into_par_iter().with_min_len(4096).flat_map_iter(|i| {
            let (x, y) = (i % (side * px), i / (side * px));
            each(&frames[y / px * side + x / px], x % px, y % px)
        }).collect()
    };
    let film = sheet(px, &|f, x, y| { let c = f[y * px + x].c; [byte((c[0] / FILM_FULL[0]).sqrt()), byte((c[1] / FILM_FULL[1]).sqrt()), byte((c[2] / FILM_FULL[2]).sqrt()), byte(c[3])] });
    // How it goes is a smooth thing, and goes on a little past where there is any, where a game looks from the picture before.
    // With it, as smooth, how bright it is round there and how much of it there is: the light it has round it.
    let k = px / small;
    let way = sheet(small, &|f, x, y| {
        let (mut sum, mut all, mut near) = ([0f32; 2], 1e-6, [0f32; 3]);
        for dy in -2i32..=2 { for dx in -2i32..=2 {
            let (x, y) = (x as i32 + dx, y as i32 + dy);
            if x < 0 || y < 0 || x >= small as i32 || y >= small as i32 { continue }
            let s = &f[(y as usize * k + k / 2) * px + x as usize * k + k / 2];
            let much = (s.c[3] + 1e-4) * (-0.35 * (dx * dx + dy * dy) as f32).exp();
            sum = [sum[0] + s.way[0] * much, sum[1] + s.way[1] * much];
            all += much;
            let round = (-0.35 * (dx * dx + dy * dy) as f32).exp();
            near = [near[0] + round * (s.c[0] / FILM_FULL[0] + s.c[1] / FILM_FULL[1]), near[1] + round * s.c[3], near[2] + round];
        } }
        let go = |v: f32, over: f32| byte(0.5 + 0.5 * v / all * PACE as f32 / over / GOES);
        [go(sum[0], w), go(sum[1], h), byte((near[0] / near[2]).sqrt()), byte(near[1] / near[2])]
    });
    let out = [map("Film", px, film, None), map("Way", small, way, None)];
    if let Some(d) = kept {
        let _ = std::fs::create_dir_all(d.join("fx"));
        for m in &out {
            let Some(to) = file(m.what) else { continue };
            let part = d.join("fx").join(format!(".burn.{}", crate::cache::unlike()));
            let _ = std::fs::write(&part, m.png()).and_then(|_| std::fs::rename(&part, &to));
        }
    }
    out
}

/// How a fire's light goes up and down through its film, by the picture that says how bright it is round each place: as waves
/// that make that up, how many of each go into the film, how strong it is and where it begins.
fn beats(way: &[u8]) -> Vec<[f32; 3]> {
    let mut from = png::Decoder::new(std::io::Cursor::new(way));
    from.set_transformations(png::Transformations::IDENTITY);
    let Ok(mut from) = from.read_info() else { return Vec::new() };
    let mut data = vec![0; from.output_buffer_size().unwrap_or(0)];
    if from.next_frame(&mut data).is_err() { return Vec::new() }
    let (side, px) = (BLAZE.0, BLAZE.2);
    let n = side * side;
    let mut much = vec![0f32; n];
    for (i, p) in data.as_chunks::<4>().0.iter().enumerate() {
        let (x, y) = (i % (side * px) / px, i / (side * px) / px);
        much[y * side + x] += (p[2] as f32 / 255.).powi(2);
    }
    let mean = (much.iter().sum::<f32>() / n as f32).max(1e-6);
    let mut all: Vec<[f32; 3]> = (1..=20).map(|k| {
        let (s, c) = much.iter().enumerate().fold((0., 0.), |(s, c), (i, m)| { let (a, b) = (std::f32::consts::TAU * (k * i) as f32 / n as f32).sin_cos(); (s + m * a, c + m * b) });
        [k as f32, s.hypot(c) * 2. / n as f32 / mean, s.atan2(c)]
    }).collect();
    all.sort_by(|a, b| b[1].total_cmp(&a[1]));
    all.truncate(7);
    all.iter().map(|w| w.map(|x| (x * 1e3).round() / 1e3)).collect()
}

/// How long a flame's film is: as many pictures as it has, quick for one that is torn.
fn film_s(a: &FxAsk) -> f32 {
    (flame::FILM.0 * flame::FILM.0) as f32 / if a.like.churn > 0. { 30. } else { 16. }
}

/// The most a flame's film holds of its core, main and edge colours and of how blue it is. There is far less of the last
/// three than of the first: with one measure for all, the edge had 60 of the 255 steps a picture has.
const FILM_FULL: [f32; 4] = [5., 3., 0.6, 0.8];

/// A flame that goes on and on, upright in still air: the game leans it.
fn film(a: &FxAsk) -> Vec<u8> {
    let ask = FxAsk { ramp: PURE, wind: [0.; 3], round: film_s(a), speed: 1., time: 0., ..a.clone() };
    flame::film(&ask, &straight(), |k, x| byte((x.max(0.) / FILM_FULL[k]).sqrt()))
}

/// What the names of its own pictures begin with.
fn stem(a: &FxAsk) -> String {
    format!("T_FX_{}", crate::tex::bare(&a.name))
}

/// The pictures an effect needs. Those that are the same for all have the same name and bytes in every recipe.
/// Pictures that are made of no more than `of` says: read back where they were made before, whatever effect asked for them. One that is only of
/// another colour takes no time then.
fn once(kept: Option<&Path>, of: &str, named: &[(String, &'static str)], make: impl FnOnce() -> Vec<Map>) -> Vec<Map> {
    let Some(dir) = kept.map(|d| d.join("fx")) else { return make() };
    let key = blake3::hash(format!("{} {} {of}", crate::cache::ENGINE_VERSION, super::MADE_BY).as_bytes()).to_hex();
    let file = |what: &str| dir.join(format!("made-{}-{what}", &key[..40]));
    let had: Option<Vec<Vec<u8>>> = named.iter().map(|(_, what)| std::fs::read(file(what)).ok()).collect();
    if let Some(had) = had { return named.iter().zip(had).map(|((name, what), b)| Map { name: name.clone(), what, size: [0; 2], data: Arc::default(), kept: Some(Arc::new(b)) }).collect() }
    make().into_iter().map(|m| {
        let (png, part) = (m.png(), dir.join(format!(".made.{}", crate::cache::unlike())));
        let _ = std::fs::create_dir_all(&dir).and_then(|_| std::fs::write(&part, &png)).and_then(|_| std::fs::rename(&part, file(m.what)));
        Map { kept: Some(Arc::new(png)), ..m }
    }).collect()
}

fn maps(a: &FxAsk, kept: Option<&Path>) -> Vec<Map> {
    let own = |what: &'static str, size: [usize; 2], data: Vec<u8>| Map { name: format!("T_FX_{}_{what}", crate::tex::bare(&a.name)), what, size, data: Arc::new(data), kept: None };
    // Those that are the same for all.
    let of_all = |what: &'static str, make: fn() -> Map| once(kept, what, &[(format!("T_FX_{what}"), what)], || vec![make()]).remove(0);
    let (skin, wisps, threads) = (|| of_all("Skin", skin), || of_all("Wisps", wisps), || of_all("Threads", threads));
    let (flow, puffs) = (|| of_all("Flow", flow), || of_all("Puffs", puffs));
    match a.kind {
        Kind::Orb => vec![skin(), wisps(), flow()],
        Kind::Beam | Kind::Stream | Kind::Trail => vec![threads(), flow()],
        Kind::Lightning => vec![own("Bolts", [2048, 1024], bolts(a, way(a).long.max(a.size * 4.)))],
        Kind::Ring => vec![own("Signs", [1024; 2], signs(a)), flow()],
        Kind::Shield => vec![own("Cells", [2048; 2], cells(a)), flow()],
        Kind::Aura => vec![wisps(), flow()],
        Kind::Flame => {
            let mut all = if a.like.churn > 0. { blaze(a, BLAZE.1, kept).to_vec() } else { vec![own("Film", [flame::FILM.0 * flame::FILM.1; 2], film(a))] };
            all.push(flow());
            if a.smoke > 0. { all.push(puffs()) }
            all
        }
        Kind::Leaves | Kind::Petals | Kind::Feathers | Kind::Ash => vec![own("Shapes", [1024; 2], flying::shapes(a, 1024))],
        Kind::Splash => vec![own("Film", [water::FILM.0 * water::FILM.1; 2], water::film(a))],
        Kind::Explosion => {
            let wide = blast::FILM.0 * blast::FILM.1;
            let named = ["Film", "Sides", "Way"].map(|what| (own(what, [0; 2], Vec::new()).name, what));
            let mut all = once(kept, &format!("blast {:?}", blast::sheet(a)), &named, || {
                let [film, sides, way] = blast::film(a);
                vec![own("Film", [wide; 2], film), own("Sides", [wide / 2; 2], sides), own("Way", [wide / 4; 2], way)]
            });
            all.extend([flow(), puffs()]);
            if a.dust > 0. {
                // Small, and never looked at closely: at half as many pixels.
                let [mut film, mut way] = blaze(&blast::embers(a), BLAZE.1 / 2, kept);
                (film.name, film.what, way.name, way.what) = (format!("{}_Burns", stem(a)), "Burns", format!("{}_Drift", stem(a)), "Drift");
                all.extend([film, way]);
            }
            all
        }
        Kind::Water => vec![flow()],
        // A round fleck needs no picture.
        _ => Vec::new(),
    }
}

/// The way it goes from its first place to its last, as far as the recipe says them in metres.
fn way(a: &FxAsk) -> Curve {
    let at = |s: &Spot| match s { Spot::At(p) => Some(*p), Spot::Of(..) => None };
    let said: Option<Vec<V3>> = if a.path.is_empty() { a.at.iter().chain(&a.to).map(at).collect() } else { a.path.iter().map(at).collect() };
    let places = match said {
        Some(p) if p.len() > 1 => p,
        // From a hand to another thing: how far is the game's to say.
        _ if a.kind == Kind::Lightning => vec![[0., 0., 3.], [0.; 3]],
        _ => vec![[0.; 3], [0., -2., 0.]],
    };
    Curve::new(&places, a.bend * 0.25)
}

static DISK: Mutex<Option<PathBuf>> = Mutex::new(None);

/// Where what effects take to a game is kept between runs: the daemon's cache folder.
pub fn keep_in(dir: PathBuf) {
    *DISK.lock().unwrap_or_else(|e| e.into_inner()) = Some(dir);
}

/// What an effect takes to a game: the numbers, with the names of its pictures, and those pictures. A film of a fire
/// takes seconds, so what was made is kept and read back while the effect is as it was.
pub fn written(a: &FxAsk) -> (Value, Vec<(String, Vec<u8>)>) {
    let kept = DISK.lock().unwrap_or_else(|e| e.into_inner()).clone();
    written_in(a, kept.as_deref())
}

fn written_in(a: &FxAsk, kept: Option<&Path>) -> (Value, Vec<(String, Vec<u8>)>) {
    let key = blake3::hash(format!("{} {} {a:?}", crate::cache::ENGINE_VERSION, super::MADE_BY).as_bytes()).to_hex();
    let dir = kept.map(|k| k.join("fx"));
    let file = |end: &str| dir.as_ref().map(|d| d.join(format!("{}-{end}", &key[..40])));
    let read = |end: &str| file(end).and_then(|f| std::fs::read(f).ok());
    let names = |v: &Value| -> Vec<String> { v["pictures"].as_object().into_iter().flatten().filter_map(|(_, f)| f.as_str().map(String::from)).collect() };
    if let Some(v) = read("facts.json").and_then(|b| serde_json::from_slice::<Value>(&b).ok()) {
        if let Some(all) = names(&v).into_iter().map(|n| read(&n).map(|b| (n, b))).collect::<Option<Vec<_>>>() {
            return (v, all);
        }
    }
    let mut v = facts(a);
    let all: Vec<(String, Vec<u8>)> = maps(a, kept).iter().map(|m| {
        let name = format!("{}.png", m.name);
        v["pictures"][m.what] = json!(name);
        let png = m.png();
        if m.what == "Way" && a.kind == Kind::Flame { v["beats"] = json!(beats(&png)) }
        (name, png)
    }).collect();
    // The numbers last: with them there, all is. A folder that cannot be written to only costs the time again.
    let keep = |end: &str, bytes: &[u8]| -> std::io::Result<()> {
        let (Some(dir), Some(to)) = (&dir, file(end)) else { return Ok(()) };
        std::fs::create_dir_all(dir)?;
        let part = dir.join(format!(".{}-{end}.{}", &key[..40], crate::cache::unlike()));
        std::fs::write(&part, bytes)?;
        std::fs::rename(&part, to)
    };
    let _ = all.iter().try_for_each(|(n, b)| keep(n, b)).and_then(|_| keep("facts.json", v.to_string().as_bytes()));
    (v, all)
}

fn lum(c: V3) -> f32 {
    0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]
}

/// What it lights what is near with, every way, at its brightest, and in its own colour. What an aura does is not told without a body: as a
/// figure's own does, about.
fn lights(a: &FxAsk) -> V3 {
    let at = match a.kind {
        Kind::Aura => return a.ramp[1].map(|x| x * 0.5 / lum(a.ramp[1]).max(1e-3)),
        k if k.flies() || k.solid() => return [0.; 3],
        Kind::Beam | Kind::Lightning | Kind::Stream => { let c = way(a); (0..=8).map(|i| c.at(i as f32 / 8.).0).collect() }
        // A blade a metre long.
        Kind::Trail => vec![[0.3, 0., 0.], [1.3, 0., 0.]],
        _ => vec![[0.; 3]],
    };
    let ask = FxAsk { light: 1., wind: [0.; 3], bend: 0., time: 0., off: 0., ..a.clone() };
    let eye = straight();
    // An explosion by its flash, less what its own smoke keeps of that here: a game's lamp shines through smoke.
    let through = if a.kind == Kind::Explosion { 0.4 } else { 1. };
    let flash = [blast::when(&ask, 0.04) / ask.round];
    let times: &[f32] = if a.kind == Kind::Lightning { &[1e-3] } else if a.kind == Kind::Explosion { &flash } else { &[0.13, 0.41, 0.67, 0.89] };
    let all = times.iter().map(|t| {
        let mut n = now(&ask, &eye, at.clone(), t * ask.round);
        if a.kind == Kind::Trail {
            // Swung a third of the way round.
            n.here[0].past = (0..=28).map(|i| { let (s, c) = (i as f32 / 28. * 2.1).sin_cos(); at.iter().map(|p| [p[0] * c, p[0] * s, 0.]).collect() }).collect();
        }
        n.made().lights()
    }).fold([0f32; 3], |a, b| std::array::from_fn(|k| a[k] + b[k]));
    all.map(|x| x * through / times.len() as f32)
}

/// What it was asked for, for a game's own particles: metres, seconds and light, Z up.
fn facts(a: &FxAsk) -> Value {
    let r = |x: f32| ((x as f64) * 1e5).round() / 1e5;
    let v = |p: V3| json!(p.map(r));
    let kind = super::ask::KINDS.iter().find(|k| k.1 == a.kind).map_or("", |k| k.0);
    let casts = lights(a);
    let mut out = json!({
        "effect": a.name, "kind": kind, "size_m": r(a.size), "core": v(a.ramp[0]), "color": v(a.ramp[1]), "edge": v(a.ramp[2]), "glow": r(a.glow), "light": r(a.light),
        "lights_cd": r(lum(casts)), "lights_like": v(casts.map(|x| x / lum(casts).max(1e-6))), "speed": r(a.speed), "wild": r(a.wild), "sparks": r(a.sparks), "seed": a.seed,
        // The names it goes by in the recipe: a socket or a bone of what carries it in the game.
        "on": a.names().collect::<Vec<_>>(),
    });
    match a.kind {
        Kind::Orb => {
            (out["wisps"], out["rings"]) = (json!(r(a.wisps)), json!(a.rings));
            if let (Some(Spot::At(from)), Some(Spot::At(at))) = (&a.draws, &a.at) { out["draws"] = v(sub(*from, *at)) }
        }
        Kind::Beam | Kind::Lightning | Kind::Stream | Kind::Water => {
            let c = way(a);
            let from = c.at(0.).0;
            // From its first place, evenly along.
            out["way"] = json!((0..=16).map(|i| v(sub(c.at(i as f32 / 16.).0, from))).collect::<Vec<_>>());
            out["long_m"] = json!(r(c.long));
            out["straight"] = json!(a.path.is_empty() && a.bend == 0.);
            out["bend"] = json!(r(a.bend));
            for (k, x) in [("many", a.many), ("twist", a.twist)] { out[k] = json!(r(x)) }
            for (k, x) in [("strike", a.strike), ("source", a.source)] { out[k] = json!(x) }
            if a.kind == Kind::Lightning { out["rate"] = json!(r(a.rate)) }
        }
        Kind::Ring => { out["facing"] = match a.facing { Facing::Way(w) => v(w), Facing::Eye => json!("eye") }; out["rings"] = json!(a.rings) }
        Kind::Trail => {
            out["many"] = json!(r(a.many));
            out["seconds"] = json!(r(a.seconds));
            if let (Some(Spot::At(p)), Some(Spot::At(q))) = (&a.at, &a.to) { out["long_m"] = json!(r(len(sub(*p, *q)))) }
        }
        Kind::Aura => { out["wisps"] = json!(r(a.wisps)); out["rise"] = json!(r(a.rise)) }
        Kind::Shield => { out["rings"] = json!(a.rings); out["cells"] = json!(r(a.cells)) }
        Kind::Flame => {
            for (k, x) in [("wide", a.wide), ("smoke", a.smoke), ("base", a.like.base), ("slim", a.like.slim), ("churn", a.like.churn), ("blue", a.like.blue), ("flicker", a.like.flicker), ("embers", a.like.embers)] { out[k] = json!(r(x)) }
            out["like"] = json!(a.like.name);
            out["tongues"] = json!(a.like.tongues);
            out["wind"] = v(a.wind);
            out["fiery"] = json!(a.fiery);
            out["film"] = json!([flame::FILM.0, if a.like.churn > 0. { r(blaze_s(a)) } else { r(film_s(a)) }]);
            if a.like.churn > 0. { out["goes"] = json!(r(GOES)) }
            out["film_full"] = json!(FILM_FULL.map(r));
            out["card"] = json!(flame::card(&a.like, a.wide).map(r));
            out["climbs_s"] = json!(r(flame::climbs(a.size)));
            // How far out its coals and its soot go, in its height, and how far under its place they lie; 0: it has none.
            out["coals"] = json!(if a.coals > 0. && super::bed::heaped(&a.like) == Some(true) { r(super::bed::round(&a.like, a.wide)) } else { r(0.) });
            out["sunk"] = json!(r(a.like.sunk));
        }
        Kind::Splash => out.as_object_mut().into_iter().zip(water::told(a).as_object()).for_each(|(o, t)| o.extend(t.clone())),
        Kind::Explosion => {
            out.as_object_mut().into_iter().zip(blast::told(a).as_object()).for_each(|(o, t)| o.extend(t.clone()));
            if a.dust > 0. {
                let small = blast::embers(a);
                out["fires"] = json!({"film": [flame::FILM.0, r(blaze_s(&small))], "card": flame::card(&small.like, small.wide).map(r), "color": v(small.ramp[1]), "core": v(small.ramp[0]), "edge": v(small.ramp[2])});
            }
        }
        k if k.flies() => {
            out["flies"] = flying::told(a);
            if a.at.is_some() { out["wide_m"] = json!(r(a.wide)) }
        }
        _ => {}
    }
    for (k, x) in super::look::said(a).as_object().into_iter().flatten() { out[k] = x.clone() }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn ask(v: Value) -> FxAsk {
        FxAsk::read(&v, "E").unwrap()
    }

    #[test]
    fn another_colour_makes_no_picture_anew() {
        let dir = std::env::temp_dir().join(format!("relay-art-fx-once-{}", std::process::id()));
        let a = ask(json!({"kind": "beam", "at": [0, 0, 2], "to": [0, 0, 0]}));
        let made = written_in(&a, Some(&dir)).1;
        for f in std::fs::read_dir(dir.join("fx")).unwrap().map(|f| f.unwrap().path()).filter(|f| f.file_name().unwrap().to_string_lossy().starts_with("made-")) { std::fs::write(f, b"read").unwrap() }
        let other = written_in(&FxAsk { size: 0.3, ..a.clone() }, Some(&dir)).1;
        assert!(other.len() == made.len() && other.iter().all(|f| f.1 == b"read"));
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn what_was_made_once_is_read_back() {
        let dir = std::env::temp_dir().join(format!("relay-art-fx-{}", std::process::id()));
        let a = ask(json!({"kind": "beam", "at": [0, 0, 2], "to": [0, 0, 0]}));
        let made = written_in(&a, Some(&dir));
        assert_eq!(made, written_in(&a, None));
        // A picture that is another by now is read, not made: and another effect does not read it.
        let png = std::fs::read_dir(dir.join("fx")).unwrap().map(|f| f.unwrap().path()).find(|f| f.extension().is_some_and(|e| e == "png")).unwrap();
        std::fs::write(&png, b"kept").unwrap();
        assert!(written_in(&a, Some(&dir)).1.iter().any(|f| f.1 == b"kept"));
        assert!(written_in(&FxAsk { size: 0.3, ..a.clone() }, Some(&dir)).1.iter().all(|f| f.1 != b"kept"));
        // With a picture gone, all of it is made anew.
        std::fs::remove_file(&png).unwrap();
        assert_eq!(made, written_in(&a, Some(&dir)));
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn the_smoke_of_a_fire_is_no_light_of_it() {
        let of = |smoke: f32| lights(&ask(json!({"kind": "flame", "like": "campfire", "at": [0, 0, 0], "smoke": smoke})));
        let (bare, smoky) = (of(0.), of(0.5));
        assert_eq!(bare, smoky);
        assert!(bare[1] < 0.55 * bare[0] && bare[2] < 0.15 * bare[0], "a wood fire lights orange: {bare:?}");
    }

    #[test]
    fn what_is_to_go_on_and_on_meets_itself() {
        for (m, both) in [(threads(), false), (flow(), true)] {
            let [w, h] = m.size;
            let at = |x: usize, y: usize, k: usize| m.data[(y * w + x) * 4 + k] as i32;
            // From the last column to the first it goes no farther than from any to the next.
            let step = |x: usize, z: usize| (0..h).flat_map(|y| (0..4).map(move |k| (y, k))).map(|(y, k)| (at(x, y, k) - at(z, y, k)).abs() as i64).sum::<i64>();
            assert!(step(w - 1, 0) < 2 * step(w / 2, w / 2 + 1).max(step(w / 3, w / 3 + 1)), "{}: {} {}", m.name, step(w - 1, 0), step(w / 2, w / 2 + 1));
            if both {
                let step = |y: usize, z: usize| (0..w).map(|x| (at(x, y, 0) - at(x, z, 0)).abs() as i64).sum::<i64>();
                assert!(step(h - 1, 0) < 2 * step(h / 2, h / 2 + 1).max(step(h / 3, h / 3 + 1)), "{}", m.name);
            }
        }
    }

    #[test]
    fn each_kind_has_pictures_with_something_in_every_channel_it_uses() {
        for (kind, _) in super::super::ask::KINDS {
            let a = ask(match *kind { "beam" | "lightning" | "stream" | "trail" | "water" => json!({"kind": kind, "at": [0, 0, 2], "to": [0, 0, 0]}), _ => json!({"kind": kind}) });
            let made = maps(&a, None);
            assert_eq!(made.is_empty(), ["snow", "rain", "dust"].contains(kind), "{kind}");
            for m in &made {
                assert_eq!(m.data.len(), m.size[0] * m.size[1] * 4, "{}", m.name);
                // What a picture holds goes over most of its 255 steps, or they are wasted. But a leaf's colours are what
                // they are, so of those only its shape is asked; a shield's last number is not used, nor two of a wisp's.
                for k in if m.what == "Shapes" { 3..4 } else if m.what == "Bolts" || m.what == "Wisps" { 0..3 } else { 0..4 } {
                    let (lo, hi) = m.data.iter().skip(k).step_by(4).fold((255, 0), |(a, b), x| (a.min(*x), b.max(*x)));
                    assert!(hi - lo > 90 || (m.what == "Cells" && k == 3) || (m.what == "Wisps" && k != 1), "{} channel {k}: {lo} to {hi}", m.name);
                }
            }
            let f = facts(&a);
            assert_eq!(f["kind"], *kind);
            assert!(f["way"].is_null() || f["way"][16] == json!([0., 0., -2.]) , "{f}");
        }
    }
}
