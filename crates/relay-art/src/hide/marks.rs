//! What is worked into a skin one thing at a time, at any number of pixels: lines (creases, veins,
//! scars, cuts, thread, runs) and spots (moles, warts, pits, sores, drops). Each is a small shape
//! of its own, so it is as sharp as the picture can show and costs nothing where it is not.

use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use serde::Serialize;

/// What a skin's marks say at a place.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Is {
    /// Metres it stands out.
    Tall,
    /// Blood near the skin, shade in a crease, scar white, vein blue, mole brown: 0 to 1.
    Red,
    Dark,
    Pale,
    Blue,
    Brown,
    /// Open and wet.
    Raw,
    /// Thread, or ink.
    Ink,
    /// A nail's plate, and what of it is pale: past the bed, and the half moon at its root.
    Nail,
    Quick,
    /// How coarse its pores are at each point of the mesh, and how much the small fields between its furrows show.
    Pore,
    Grain,
    /// Its zones: thick and dark where it is worn, fair where nothing touches it, red where blood is near, wet.
    Worn,
    Fair,
    Flush,
    Wet,
    /// The net of folds that a thick hide lies in, and the fine one within it: they run as the skin is drawn. 0 to 1, by how much is there.
    Folded,
    Netted,
    /// How deep both of those are, in metres.
    Sunk,
    /// Metres within the lines of a drawing (`ink()`).
    Drawn,
}

/// How many numbers a place has: one for each of [`Is`] up to `Quick`.
pub const SAYS: usize = 10;

/// What the skin is at a point of the mesh: [`Is::Pore`] and those after it, up to `Netted`.
#[derive(Debug, Clone, Copy, Default)]
pub struct Here {
    pub is: [f32; 8],
    /// Which way its creases run.
    pub way: V3,
}

impl Is {
    /// Which of [`Here`]'s it is.
    pub fn here(self) -> Option<usize> {
        [Is::Pore, Is::Grain, Is::Worn, Is::Fair, Is::Flush, Is::Wet, Is::Folded, Is::Netted].iter().position(|x| *x == self)
    }

    /// For a net: how far apart its lines are in metres on a body of 1.8 m, how many times as long, how much of the skin they take.
    pub fn net(self) -> Option<[f32; 3]> {
        match self { Is::Folded => Some([0.0105, 3.0, 0.34]), Is::Netted => Some([0.0038, 2.2, 0.36]), _ => None }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Line {
    /// Cut in, with the skin puffed up on both sides.
    Crease,
    /// Cut in softly, wider than deep.
    Fold,
    Vein,
    /// Healed: a band that shines, drawn together across.
    Scar,
    /// Open, its edges red and raised.
    Cut,
    Thread,
    /// Raised along its whole length, like a cord under the skin.
    Cord,
    /// Something wet or dry that ran down it, and that was wiped over it.
    Run,
    Streak,
    /// Drawn on it, with nothing to feel.
    Ink,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Spot {
    Mole,
    Wart,
    Pit,
    Boil,
    Sore,
    Bump,
    Freckle,
    /// Large, soft, of blood or the want of it.
    Blotch,
    Pale,
    Bruise,
    /// A drop that lies on it.
    Drop,
    /// A nail, `long` along the finger, in its fold.
    Nail,
}

/// A line over the surface: where it passes, and how wide (to one side) and tall it is there.
#[derive(Debug, Clone, PartialEq)]
pub struct Stroke {
    pub line: Line,
    pub at: Vec<V3>,
    pub wide: Vec<f32>,
    pub deep: Vec<f32>,
    pub seed: u32,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Dot {
    pub spot: Spot,
    pub at: V3,
    pub up: V3,
    /// Its longer way, and how many times as long as wide.
    pub way: V3,
    pub long: f32,
    pub r: f32,
    pub tall: f32,
    pub seed: u32,
}

#[derive(Debug, Clone, Copy)]
struct Bit {
    line: Line,
    whole: u32,
    a: V3,
    b: V3,
    wide: [f32; 2],
    deep: [f32; 2],
    /// Metres along the whole at `a`, how long the whole is, and what seed it has.
    from: f32,
    long: f32,
    seed: u32,
}

/// All marks of a skin, found by place.
#[derive(Debug, Default)]
pub struct Marks {
    /// What it was made from: two with one key are one.
    pub key: [u8; 32],
    bits: Vec<Bit>,
    dots: Vec<Dot>,
    side: f32,
    /// Boxes with something in them, in order: where their list begins in `held`.
    boxes: Vec<(u64, u32, u32)>,
    held: Vec<u32>,
    /// What it is at each point of the mesh, and how large the body is beside a man of 1.8 m.
    pub skin: Vec<Here>,
    pub s: f32,
    /// Drawings laid on it, each side's its own.
    pub charts: Vec<super::ink::Chart>,
}

impl PartialEq for Marks {
    fn eq(&self, o: &Marks) -> bool {
        self.key == o.key
    }
}

impl Serialize for Marks {
    fn serialize<S: serde::Serializer>(&self, s: S) -> Result<S::Ok, S::Error> {
        s.collect_str(&blake3::Hash::from(self.key).to_hex())
    }
}

fn boxed(p: V3, side: f32) -> [i32; 3] {
    p.map(|x| (x / side).floor() as i32)
}

fn number(b: [i32; 3]) -> u64 {
    b.iter().fold(0, |n, x| (n << 21) | ((*x + (1 << 20)) as u64 & 0x1f_ffff))
}

pub fn ease(t: f32) -> f32 {
    let t = t.clamp(0., 1.);
    t * t * (3. - 2. * t)
}

/// A number from 0 to 1 for a seed and a turn.
pub fn chance(seed: u32, k: u32) -> f32 {
    let mut h = seed.wrapping_mul(0x9e37_79b1) ^ k.wrapping_mul(0x85eb_ca77);
    h ^= h >> 15;
    h = h.wrapping_mul(0x2c1b_3c6d);
    h ^= h >> 12;
    h = h.wrapping_mul(0x297a_2d39);
    h ^= h >> 15;
    (h >> 8) as f32 / 16_777_216.
}

/// Smooth noise along a line, -1 to 1.
pub fn wave(x: f32, seed: u32) -> f32 {
    let i = x.floor();
    let t = ease(x - i);
    let g = |k: i32| chance(seed, k as u32) * 2. - 1.;
    g(i as i32) + (g(i as i32 + 1) - g(i as i32)) * t
}

/// How far round a spot its edge is at a turn, 1 for a disc; `wild` of it moves.
fn edge(turn: f32, seed: u32, wild: f32) -> f32 {
    let c = |k: u32| chance(seed, k) * std::f32::consts::TAU;
    1. + wild * (0.5 * (2. * turn + c(1)).sin() + 0.35 * (3. * turn + c(2)).sin() + 0.25 * (5. * turn + c(3)).sin() + 0.18 * (9. * turn + c(4)).sin())
}

impl Marks {
    /// Those of `key`, not made: a picture that has them is known by it.
    pub fn named(key: [u8; 32]) -> Marks { Marks { key, ..Default::default() } }

    pub fn new(key: [u8; 32], strokes: &[Stroke], dots: Vec<Dot>) -> Marks {
        let mut bits = Vec::new();
        for (k, s) in strokes.iter().enumerate() {
            let far: Vec<f32> = s.at.windows(2).map(|w| len(sub(w[1], w[0]))).collect();
            let long = far.iter().sum();
            let mut from = 0.;
            for (i, d) in far.iter().enumerate() {
                if *d > 1e-7 {
                    bits.push(Bit { line: s.line, whole: k as u32, a: s.at[i], b: s.at[i + 1], wide: [s.wide[i], s.wide[i + 1]], deep: [s.deep[i], s.deep[i + 1]], from, long, seed: s.seed });
                }
                from += d;
            }
        }
        // Boxes about as large as the usual mark reaches.
        let mut reach: Vec<f32> = bits.iter().map(Bit::reach).chain(dots.iter().map(Dot::reach)).collect();
        let mid = reach.len() * 3 / 4;
        let side = if reach.is_empty() { 1. } else { (*reach.select_nth_unstable_by(mid, f32::total_cmp).1 * 1.6).clamp(0.002, 0.03) };
        let hold = |lo: V3, hi: V3, i: usize| {
            let (a, b) = (boxed(lo, side), boxed(hi, side));
            (a[0]..=b[0]).flat_map(move |x| (a[1]..=b[1]).flat_map(move |y| (a[2]..=b[2]).map(move |z| (number([x, y, z]), i as u32))))
        };
        let mut all: Vec<(u64, u32)> = bits.par_iter().enumerate().flat_map_iter(|(i, b)| {
            let r = b.reach();
            hold(std::array::from_fn(|k| b.a[k].min(b.b[k]) - r), std::array::from_fn(|k| b.a[k].max(b.b[k]) + r), i)
        }).collect();
        for (i, d) in dots.iter().enumerate() {
            let r = d.reach();
            all.extend(hold(d.at.map(|x| x - r), d.at.map(|x| x + r), bits.len() + i));
        }
        all.par_sort_unstable();
        let mut boxes: Vec<(u64, u32, u32)> = Vec::new();
        for (i, (b, _)) in all.iter().enumerate() {
            match boxes.last_mut() { Some(l) if l.0 == *b => l.2 = i as u32 + 1, _ => boxes.push((*b, i as u32, i as u32 + 1)) }
        }
        Marks { key, bits, dots, side, boxes, held: all.into_iter().map(|x| x.1).collect(), skin: Vec::new(), s: 1., charts: Vec::new() }
    }

    pub fn is_empty(&self) -> bool {
        self.held.is_empty()
    }

    /// How many lines' pieces and spots there are.
    pub fn count(&self) -> [usize; 2] {
        [self.bits.len(), self.dots.len()]
    }

    /// What they say at each place of a run: `p` where, `n` the way out, `px` metres a pixel.
    pub fn run(&self, p: &[V3], n: &[V3], px: f32, out: &mut [[f32; SAYS]]) {
        let mut last = (u64::MAX, 0usize, 0usize);
        for ((p, n), out) in p.iter().zip(n).zip(out) {
            *out = [0.; SAYS];
            let b = number(boxed(*p, self.side));
            if b != last.0 {
                last = match self.boxes.binary_search_by_key(&b, |x| x.0) { Ok(i) => (b, self.boxes[i].1 as usize, self.boxes[i].2 as usize), Err(_) => (b, 0, 0) };
            }
            if last.2 > last.1 { self.at(&self.held[last.1..last.2], *p, *n, px, out) }
        }
    }

    fn at(&self, held: &[u32], p: V3, n: V3, px: f32, out: &mut [f32; SAYS]) {
        // The nearest piece of each line, by its own width; pieces of one line are next to each other.
        let mut best: Option<(f32, f32, &Bit, f32)> = None;
        let mut whole = u32::MAX;
        for i in held {
            let Some(b) = self.bits.get(*i as usize) else {
                if let Some(k) = best.take() { draw(k, out) }
                self.dots[*i as usize - self.bits.len()].draw(p, n, px, out);
                continue;
            };
            if b.whole != whole {
                if let Some(k) = best.take() { draw(k, out) }
                whole = b.whole;
            }
            let (e, v) = (sub(b.b, b.a), sub(p, b.a));
            let t = (dot(v, e) / dot(e, e)).clamp(0., 1.);
            let d = sub(v, mul(e, t));
            let up = dot(d, n);
            let wide = (b.wide[0] + (b.wide[1] - b.wide[0]) * t).max(1e-6);
            // Under or over it by more than it is wide is another fold of the skin.
            if up.abs() > 0.004 + wide * 2. { continue }
            let off = (dot(d, d) - up * up).max(0.).sqrt();
            // Finer than a pixel it is drawn a pixel wide, and as much fainter.
            let shown = wide.max(0.7 * px);
            let x = off / shown;
            if best.is_none_or(|k| x < k.0) { best = Some((x, wide / shown, b, t)) }
        }
        if let Some(k) = best { draw(k, out) }
    }
}

impl Bit {
    /// How far from its middle line it changes anything.
    fn reach(&self) -> f32 {
        let w = self.wide[0].max(self.wide[1]).max(1.5e-4);
        w * match self.line { Line::Crease => 4.2, Line::Fold => 3.4, Line::Vein => 2.8, Line::Cord => 1.7, Line::Scar => 2.2, Line::Cut => 5., Line::Thread | Line::Run | Line::Streak | Line::Ink => 1.3 }
    }
}

/// One line's say at a place: `x` its widths off, `faint` for one finer than a pixel.
fn draw((x, faint, b, t): (f32, f32, &Bit, f32), out: &mut [f32; SAYS]) {
    let deep = (b.deep[0] + (b.deep[1] - b.deep[0]) * t) * faint;
    let along = b.from + len(sub(b.b, b.a)) * t;
    let wide = b.wide[0] + (b.wide[1] - b.wide[0]) * t;
    let mut say = |i: Is, v: f32| { let o = &mut out[i as usize]; *o = if i == Is::Tall { *o + v } else { *o + (1. - *o) * v.clamp(0., 1.) } };
    match b.line {
        Line::Crease => {
            let cut = 1. / (1. + 1.6 * x * x).powi(2);
            let puff = (1. - ((x - 2.2) / 1.9).powi(2)).max(0.);
            say(Is::Tall, deep * (0.32 * puff * puff - cut));
            // Fine ones are seen by how they catch the light, deep ones are dark besides.
            let k = (deep / 9e-4).min(1.);
            say(Is::Dark, 0.42 * cut * k);
            say(Is::Red, 0.18 * k * (1. - x / 3.).max(0.));
        }
        Line::Fold => {
            let cut = (1. - (x / 1.7).powi(2)).max(0.).powi(2);
            let puff = (1. - ((x - 2.3) / 1.1).powi(2)).max(0.);
            say(Is::Tall, deep * (0.25 * puff * puff - cut));
            say(Is::Dark, 0.35 * cut * (deep / 6e-4).min(1.));
        }
        Line::Cord => say(Is::Tall, deep * (1. - (x / 1.7).powi(2)).max(0.).powf(1.6)),
        Line::Vein => {
            // Skin drawn over it: no edge where it begins, and it does not lie equally high all along. Its colour shows wider than it stands, and where it does not stand at all.
            say(Is::Tall, deep * (1. - (x / 2.4).powi(2)).max(0.).powf(2.4) * (0.78 + 0.34 * wave(along / wide / 7., b.seed)));
            let ends = ease(along.min(b.long - along) / (b.long * 0.22).max(1e-6));
            say(Is::Blue, (1. - (x / 2.8).powi(2)).max(0.).powi(2) * ends * (0.22 + 0.78 * (deep / 8e-4).min(1.)));
        }
        Line::Scar => {
            let x = x + 0.22 * wave(along / wide / 1.4, b.seed) + 0.10 * wave(along / wide / 0.45, b.seed + 1);
            let on = ease((1.15 - x) / 0.35);
            // Drawn together: small bars across it, and a lip on its edge.
            let bars = 0.5 + 0.5 * wave(along / wide / 0.55, b.seed + 2);
            say(Is::Tall, deep * (on * (0.55 + 0.45 * bars) - 0.35 * (1. - ((x - 1.35) / 0.4).powi(2)).max(0.)));
            say(Is::Pale, on * (0.75 + 0.2 * bars) * faint);
            say(Is::Red, 0.5 * (1. - ((x - 1.2) / 0.7).powi(2)).max(0.) * faint);
        }
        Line::Cut => {
            let x = x + 0.25 * wave(along / wide / 0.9, b.seed) * (x / 0.6).min(1.);
            let open = ease((1. - x) / 0.35);
            let lip = (1. - ((x - 1.7) / 1.1).powi(2)).max(0.);
            say(Is::Tall, deep * (0.45 * lip * lip - open));
            say(Is::Raw, open * faint);
            say(Is::Red, 0.85 * (1. - (x / 4.6)).max(0.).powf(1.5) * faint);
        }
        Line::Thread => {
            let up = (1. - x * x).max(0.).sqrt();
            // Two strands laid round each other.
            let ply = 0.8 + 0.2 * (along / wide * 2.2 + x).sin();
            say(Is::Tall, deep * up * ply);
            say(Is::Ink, ease((1.1 - x) / 0.25) * faint);
        }
        Line::Run => {
            let x = x + 0.14 * wave(along / wide / 2.2, b.seed);
            let t = along / b.long.max(1e-6);
            say(Is::Tall, deep * (1. - x * x).max(0.).sqrt());
            // Thin where most of it has gone by.
            say(Is::Ink, ease((1.05 - x) / 0.3) * faint * (0.72 + 0.28 * wave(along / wide / 5., b.seed + 3).abs().max(t)));
            say(Is::Red, (1. - x * x).max(0.) * (0.35 + 0.5 * t) * faint);
            say(Is::Dark, (1. - ((x - 0.86) / 0.2).powi(2)).max(0.) * faint);
        }
        Line::Streak => {
            // It breaks up as it runs out: `deep` says how much of it is left.
            let left = deep.clamp(0., 1.) + 0.42 * wave(along / wide / 3., b.seed) + 0.25 * wave(along / wide / 0.9, b.seed + 1);
            let on = ease((1.05 - x) / 0.6) * ease((left - 0.16) / 0.45) * faint;
            say(Is::Tall, 4e-5 * on);
            say(Is::Ink, on * (0.35 + 0.6 * deep.clamp(0., 1.)));
            say(Is::Red, on * deep.clamp(0., 1.) * 0.5);
        }
        Line::Ink => say(Is::Ink, ease((1.05 - x) / 0.3) * faint),
    }
}

impl Dot {
    fn reach(&self) -> f32 {
        self.r * self.long.max(1.) * match self.spot { Spot::Wart | Spot::Pit => 1.7, Spot::Boil | Spot::Sore => 2.7, Spot::Nail => 1.75, Spot::Blotch | Spot::Bruise | Spot::Pale => 1.6, _ => 1.4 }
    }

    fn draw(&self, p: V3, n: V3, px: f32, out: &mut [f32; SAYS]) {
        let v = sub(p, self.at);
        let up = dot(v, self.up);
        if up.abs() > 0.003 + self.r * 1.3 || dot(n, self.up) < -0.2 { return }
        let across = cross(self.up, self.way);
        let (a, b) = (dot(v, self.way) / self.long, dot(v, across));
        let shown = self.r.max(0.8 * px);
        let faint = (self.r / shown).powi(2);
        let q = (a * a + b * b).sqrt() / shown;
        if q > 3. { return }
        let turn = b.atan2(a);
        let mut say = |i: Is, v: f32| { let o = &mut out[i as usize]; *o = if i == Is::Tall { *o + v * faint } else { *o + (1. - *o) * (v * faint).clamp(0., 1.) } };
        let dome = |q: f32| (1. - q * q).max(0.);
        match self.spot {
            Spot::Mole => {
                let q = q / edge(turn, self.seed, 0.12);
                say(Is::Tall, self.tall * dome(q).sqrt());
                say(Is::Brown, ease((1.08 - q) / 0.3) * (0.75 + 0.25 * chance(self.seed, 9)));
            }
            Spot::Wart => {
                let e = edge(turn, self.seed, 0.16);
                let q = q / e;
                // Grown of many small heads, parted by clefts.
                let head = lobes([a / shown, b / shown], self.seed);
                let d = dome(q / 1.05).powf(0.6);
                say(Is::Tall, self.tall * (d * (0.72 + 0.28 * head) - 0.10 * (1. - ((q - 1.25) / 0.3).powi(2)).max(0.)));
                let on = ease((1.15 - q) / 0.3);
                say(Is::Dark, on * (0.55 * (1. - head) + 0.10) + 0.35 * (1. - ((q - 1.1) / 0.22).powi(2)).max(0.));
                say(Is::Brown, on * 0.30);
                say(Is::Red, 0.3 * (1. - ((q - 1.25) / 0.4).powi(2)).max(0.));
            }
            Spot::Pit => {
                let q = q / edge(turn, self.seed, 0.2);
                let rim = (1. - ((q - 1.2) / 0.4).powi(2)).max(0.);
                say(Is::Tall, self.tall * (0.16 * rim - dome(q).powf(1.3)));
                say(Is::Dark, 0.65 * dome(q));
                say(Is::Red, 0.25 * rim);
            }
            Spot::Boil => {
                let q = q / edge(turn, self.seed, 0.08);
                say(Is::Tall, self.tall * dome(q / 1.1).powf(1.2));
                say(Is::Red, 0.9 * (1. - q / 2.6).max(0.).powf(1.3));
                say(Is::Pale, ease((0.42 - q) / 0.18));
            }
            Spot::Sore => {
                let e = edge(turn, self.seed, 0.26);
                let q = q / e;
                let rough = lobes([a / shown * 1.7, b / shown * 1.7], self.seed + 5);
                let rim = (1. - ((q - 1.02) / 0.24).powi(2)).max(0.);
                say(Is::Tall, self.tall * (0.7 * rim * (0.6 + 0.4 * rough) - dome(q).sqrt() * (0.7 + 0.3 * rough)));
                say(Is::Raw, ease((0.96 - q) / 0.18) * (0.7 + 0.3 * rough));
                say(Is::Brown, rim * 0.8);
                say(Is::Red, 0.9 * (1. - q / 2.5).max(0.));
            }
            Spot::Bump => {
                say(Is::Tall, self.tall * dome(q / edge(turn, self.seed, 0.1)).powf(1.4));
                say(Is::Red, 0.12 * dome(q));
            }
            Spot::Freckle => say(Is::Brown, ease((1.1 - q / edge(turn, self.seed, 0.3)) / 0.6) * (0.35 + 0.5 * chance(self.seed, 8))),
            Spot::Blotch | Spot::Bruise | Spot::Pale => {
                let on = ease((1.35 - q / edge(turn, self.seed, 0.22)) / 0.9) * self.tall.clamp(0., 1.);
                match self.spot {
                    Spot::Blotch => say(Is::Red, on),
                    Spot::Pale => say(Is::Pale, on),
                    // Old blood in the middle, yellow brown where it goes.
                    _ => { say(Is::Blue, on * ease((1.0 - q) / 0.7)); say(Is::Red, on * 0.5); say(Is::Brown, 0.45 * on * ease(q / 0.8)) }
                }
            }
            Spot::Nail => {
                // Round at its root, nearly straight at its edge.
                let (u, w) = (a / shown, (b / shown).abs());
                let q = if u < 0. { (u.abs().powf(2.2) + w.powf(2.6)).powf(1. / 2.4) } else { (u.powf(3.6) + w.powf(2.9)).powf(1. / 3.2) };
                let plate = ease((1. - q) / 0.09);
                // The fold round its root and sides, none at its edge, and the groove between.
                let face = ease((dot(n, self.up) - 0.30) / 0.30);
                // Of what the skin under it has of lines, veins and hollows nothing is seen on it.
                let bare = 1. - plate * face * faint;
                for i in [Is::Tall, Is::Dark, Is::Red, Is::Blue, Is::Brown] { out[i as usize] *= bare }
                let mut say = |i: Is, v: f32| { let o = &mut out[i as usize]; let v = v * face * faint; *o = if i == Is::Tall { *o + v } else { *o + (1. - *o) * v.clamp(0., 1.) } };
                let round = ease((0.92 - u) / 0.35);
                let fold = (1. - ((q - 1.17) / 0.24).powi(2)).max(0.) * round;
                let groove = (1. - ((q - 1.0) / 0.07).powi(2)).max(0.);
                let ribs = 0.5 + 0.5 * wave(b / shown * 9., self.seed);
                // The plate is bent over the finger's end and dives under the fold at its root; past its free edge it stands off the skin.
                let bent = (1. - w * w) * ease((u + 1.05) / 0.9);
                say(Is::Tall, self.tall * (1.25 * fold - 1.1 * groove * round + plate * (0.20 + 1.35 * bent + 0.03 * ribs)));
                say(Is::Dark, 0.75 * groove * (0.55 + 0.45 * round));
                say(Is::Red, 0.35 * fold);
                say(Is::Nail, plate);
                let moon = ease((0.42 - ((u + 1.02).powi(2) + (w * 0.62).powi(2)).sqrt()) / 0.10) * 0.45 * ease((self.r - 0.0050) / 0.0024);
                // Its free edge is a thin one that follows its end, and nothing of it runs back along the sides.
                let edge = ease((u - 0.86 + 0.16 * w * w) / 0.05) * ease((0.86 - w) / 0.12) * 0.8;
                say(Is::Quick, plate * edge.max(moon));
            }
            Spot::Drop => {
                let q = q / edge(turn, self.seed, 0.1 + 0.25 * chance(self.seed, 7));
                say(Is::Tall, self.tall * dome(q).sqrt());
                say(Is::Ink, ease((1.06 - q) / 0.2));
                // Large ones stand thick in the middle, and what dries gathers at the rim.
                say(Is::Red, dome(q) * (0.25 + 0.75 * ease(self.r / 0.0045)));
                say(Is::Dark, (1. - ((q - 0.88) / 0.16).powi(2)).max(0.) * ease(self.r / 0.0012));
            }
        }
    }
}

/// Small round heads close together: 1 on the middle of one, 0 in the clefts.
fn lobes(p: [f32; 2], seed: u32) -> f32 {
    let g = [p[0] * 2.6, p[1] * 2.6];
    let c = g.map(f32::floor);
    let mut best = 9f32;
    for i in -1..=1 {
        for j in -1..=1 {
            let k = [c[0] + i as f32, c[1] + j as f32];
            let s = seed ^ ((k[0] as i32 as u32).wrapping_mul(7919)) ^ ((k[1] as i32 as u32).wrapping_mul(104_729));
            let o = [k[0] + 0.15 + 0.7 * chance(s, 1) - g[0], k[1] + 0.15 + 0.7 * chance(s, 2) - g[1]];
            best = best.min(o[0] * o[0] + o[1] * o[1]);
        }
    }
    (1. - best / 0.55).clamp(0., 1.)
}

/// A line made smooth: points between the points, on a curve through them.
pub fn smooth(p: &[V3], times: usize) -> Vec<V3> {
    if p.len() < 3 || times < 2 { return p.to_vec() }
    let g = |k: isize| p[k.clamp(0, p.len() as isize - 1) as usize];
    let mut out = Vec::with_capacity((p.len() - 1) * times + 1);
    for i in 0..p.len() as isize - 1 {
        let (a, b, c, d) = (g(i - 1), g(i), g(i + 1), g(i + 2));
        for k in 0..times {
            let t = k as f32 / times as f32;
            out.push(std::array::from_fn(|j| 0.5 * (2. * b[j] + (c[j] - a[j]) * t + (2. * a[j] - 5. * b[j] + 4. * c[j] - d[j]) * t * t + (3. * b[j] - a[j] - 3. * c[j] + d[j]) * t * t * t)));
        }
    }
    out.push(p[p.len() - 1]);
    out
}

impl Stroke {
    /// A line of one width and depth that thins out at both ends.
    pub fn new(line: Line, at: Vec<V3>, wide: f32, deep: f32, seed: u32) -> Stroke {
        let n = at.len().max(2) as f32 - 1.;
        let thin = |i: usize| { let t = i as f32 / n; ease((t.min(1. - t) * 3.4).min(1.)) };
        let k: Vec<f32> = (0..at.len()).map(thin).collect();
        // Uneven, as nothing in skin is ruled.
        let own = |i: usize| 1. + 0.28 * wave(i as f32 * 0.9, seed ^ 0x51);
        Stroke { line, wide: k.iter().enumerate().map(|(i, k)| wide * (0.55 + 0.45 * k) * own(i)).collect(), deep: k.iter().enumerate().map(|(i, k)| deep * k * own(i)).collect(), at, seed }
    }

    pub fn even(line: Line, at: Vec<V3>, wide: f32, deep: f32, seed: u32) -> Stroke {
        Stroke { line, wide: vec![wide; at.len()], deep: vec![deep; at.len()], at, seed }
    }
}

/// A way along the surface nearest to `d`.
pub fn flat(d: V3, n: V3) -> V3 {
    unit(sub(d, mul(n, dot(d, n))))
}

/// Between two places, by share.
pub fn mix(a: V3, b: V3, t: f32) -> V3 {
    lerp(a, b, t)
}

/// `at` moved `by` along `way`.
pub fn on(at: V3, way: V3, by: f32) -> V3 {
    add(at, mul(way, by))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_crease_is_cut_where_it_runs_and_nowhere_else() {
        let line = Stroke::even(Line::Crease, vec![[0., 0., 0.], [0.02, 0., 0.]], 4e-4, 3e-4, 1);
        let wart = Dot { spot: Spot::Wart, at: [0.1, 0., 0.], up: [0., 0., 1.], way: [1., 0., 0.], long: 1., r: 0.003, tall: 0.001, seed: 2 };
        let m = Marks::new([0; 32], &[line], vec![wart]);
        let at = |x: f32, y: f32, z: f32| { let mut o = [[0.; SAYS]]; m.run(&[[x, y, z]], &[[0., 0., 1.]], 1e-4, &mut o); o[0] };
        assert!(at(0.01, 0., 0.)[Is::Tall as usize] < -2.8e-4);
        assert!(at(0.01, 0.0009, 0.)[Is::Tall as usize] > 2e-5, "the skin puffs up beside it");
        assert_eq!(at(0.01, 0.01, 0.), [0.; SAYS]);
        assert_eq!(at(0.01, 0., 0.02), [0.; SAYS], "nor through to the other side");
        assert!(at(0.1, 0., 0.)[Is::Tall as usize] > 5e-4);
        // On a picture too coarse for it a line fades and does not break up.
        let mut o = [[0.; SAYS]];
        m.run(&[[0.01, 0., 0.]], &[[0., 0., 1.]], 4e-3, &mut o);
        assert!((-1.2e-4..-1e-5).contains(&o[0][0]), "{}", o[0][0]);
    }
}
