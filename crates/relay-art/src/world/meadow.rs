//! A piece of meadow: what grows there grows together. Low broad blades, long thin ones that fall over, leaves close to
//! the ground, and over them dry stalks with their seeds on. One tuft repeated reads as one tuft repeated; this does not.

use super::plant::{blade, Plant};
use super::tree::Leaves;
use crate::model::curve::{plus, times, way};
use crate::model::Dice;
use relay_mesh::math::D3;
use std::f64::consts::TAU;

const FEWER: [(f64, f64, usize); 4] = [(1., 1., 4), (0.5, 1.7, 3), (0.22, 2.8, 2), (0.1, 4.5, 1)];

/// `part` 0: what is green, 1: what is dry.
pub fn meadow(s: &Plant, part: u8, level: u8) -> Leaves {
    let mut l = Leaves::default();
    let (share, larger, steps) = FEWER[level.min(3) as usize];
    let mut d = Dice::new(s.seed, 0x3EAD + part as u64);
    let wide = s.wide / 2.;
    // Tussocks: it stands thicker in some places than in others.
    let mut t = Dice::new(s.seed, 0x3EAC);
    let tufts: Vec<[f64; 4]> = (0..7).map(|_| { let (a, r) = (t.from(0., TAU), t.next().sqrt() * 0.8); [a.cos() * r * wide, a.sin() * r * wide, t.from(0.12, 0.34) * wide, t.from(0.65, 1.1)] }).collect();
    let spot = |d: &mut Dice, close: f64| -> ([f64; 2], f64) {
        let (a, r, in_tuft) = (d.from(0., TAU), d.next().sqrt(), d.next() < close);
        if !in_tuft { return ([a.cos() * r * wide, a.sin() * r * wide], 0.8 * (1.1 - 0.45 * r)) }
        let k = tufts[(d.next() * tufts.len() as f64) as usize % tufts.len()];
        ([k[0] + a.cos() * r * k[2], k[1] + a.sin() * r * k[2]], k[3])
    };
    if part == 0 {
        for i in 0..s.n {
            let ([x, y], tall) = spot(&mut d, 0.84);
            let b: [f64; 6] = std::array::from_fn(|_| d.next());
            if b[5] > share { continue }
            let foot = [x, y, 0.];
            let face = b[0] * TAU;
            match i % 9 {
                // Fine ones, as high as the stalks and bent by their own weight.
                0..=2 => blade(&mut l, foot, face, 0.15 + 0.35 * b[1], s.high * tall * (0.55 + 0.35 * b[2]), s.high * 0.010 * larger, 0.45 + 0.8 * b[3], steps, b[4] as f32),
                // A leaf or two lying almost flat.
                3 => {
                    let size = s.high * (0.10 + 0.13 * b[2]) * larger.sqrt();
                    let out = [face.cos(), face.sin(), 0.10 + 0.32 * b[1]];
                    l.leaf(plus(foot, [0., 0., -0.004]), way(out), [0., 0., 1.], [size, size * 0.42], 0.35, false, [0., 0., 1.], [0., 0.25], b[4] as f32, level > 0);
                }
                _ => blade(&mut l, foot, face, 0.10 + 0.5 * b[1], s.high * tall * (0.22 + 0.34 * b[2]), s.high * 0.020 * larger, 0.25 + 0.7 * b[3], steps, b[4] as f32),
            }
        }
        return l;
    }
    // Last year's, laid flat between the living: what a tuft stands in, and why its foot is not seen.
    for i in 0..s.n / 3 {
        let ([x, y], _) = spot(&mut d, 0.92);
        let b: [f64; 5] = std::array::from_fn(|_| d.next());
        if b[4] > share && i > 1 { continue }
        blade(&mut l, [x, y, 0.], b[0] * TAU, 1.1 + 0.9 * b[1], s.high * (0.24 + 0.26 * b[2]), s.high * 0.014 * larger, 1.2 + 0.9 * b[3], steps.min(2), (i as f32 * 0.618).fract());
    }
    for i in 0..(s.n / 7).max(3) {
        let ([x, y], tall) = spot(&mut d, 0.7);
        let b: [f64; 6] = std::array::from_fn(|_| d.next());
        if b[5] > (share * 1.5).min(1.) && i > 1 { continue }
        let (face, high) = (b[0] * TAU, s.high * tall * (0.72 + 0.36 * b[2]));
        let (lean, bow) = (0.05 + 0.22 * b[1], 0.10 + 0.35 * b[3]);
        let own = b[4] as f32;
        if i % 4 == 3 { blade(&mut l, [x, y, 0.], face, lean + 0.2, high * 0.55, s.high * 0.014 * larger, bow + 0.7, steps, own); continue }
        blade(&mut l, [x, y, 0.], face, lean, high, s.high * 0.0075 * larger, bow, steps, own);
        if level > 2 { continue }
        // Its seeds: a plume, short husks round its upper part, all of them hanging one way.
        let out = [face.cos(), face.sin(), 0.];
        let on = |t: f64| -> D3 { let e = lean * t + bow * t * t; plus([x, y, 0.], plus(times(out, high * e * 0.75), [0., 0., high * t * (1. - 0.34 * (e / 1.2).powi(2)).max(0.1)])) };
        let m = [22, 12, 6][level as usize];
        for j in 0..m {
            let u = (j as f64 + 0.5) / m as f64;
            let a = j as f64 * 2.399_963 + face;
            let size = high * (0.050 + 0.020 * d.next()) * (1.15 - 0.6 * u) * [1., 1.4, 2.1][level as usize];
            let dir = way([a.cos() * 0.45 + out[0] * 0.5, a.sin() * 0.45 + out[1] * 0.5, 0.75 - 0.5 * u]);
            l.leaf(on(0.74 + 0.26 * u), dir, [0., 0., 1.], [size, size * 0.26], 0.3, false, [0., 0., 1.], [0.7, 1.], own, true);
        }
    }
    l
}
