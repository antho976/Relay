//! The glass of a lamp and what holds it: blown, so its lips are beads and not cuts, standing in a gallery whose springs lean on it,
//! its upper end in a ring.

use super::loft::{fair, Edge, Skin};
use relay_mesh::math::{add, mul, V3};
use serde::Serialize;
use std::f32::consts::TAU;

/// How it is blown.
pub const KINDS: &[&str] = &["onion", "tube", "globe"];
pub const MATS: [&str; 2] = ["Glass", "Brass"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Chimney {
    pub kind: String,
    /// Its widest, a radius, and how high it stands.
    pub r: f64,
    pub high: f64,
    pub thick: f64,
    pub prongs: u32,
    /// The ring round its upper end.
    pub cap: bool,
}

/// Where a kind is how wide, as shares of its height and its widest.
fn swell(kind: &str) -> &'static [[f32; 2]] {
    match kind {
        "tube" => &[[0., 0.90], [0.06, 0.92], [0.16, 1.0], [0.28, 0.93], [0.42, 0.80], [0.70, 0.74], [1., 0.72]],
        "globe" => &[[0., 0.60], [0.05, 0.68], [0.18, 0.88], [0.34, 0.98], [0.50, 1.0], [0.66, 0.98], [0.82, 0.88], [0.95, 0.68], [1., 0.60]],
        _ => &[[0., 0.72], [0.05, 0.75], [0.18, 0.91], [0.36, 1.0], [0.54, 0.96], [0.74, 0.80], [0.92, 0.68], [1., 0.66]],
    }
}

impl Chimney {
    /// Its outer side from the lower lip to the upper: out, up.
    fn side(&self) -> Vec<[f32; 2]> {
        let p: Vec<V3> = swell(&self.kind).iter().map(|[z, x]| [x * self.r as f32, 0., z * self.high as f32]).collect();
        fair(&p, 6).iter().map(|p| [p[0], p[2]]).collect()
    }

    /// How wide it is at its two lips.
    pub fn lips(&self) -> [f64; 2] { let s = swell(&self.kind); [s[0][1], s[s.len() - 1][1]].map(|x| f64::from(x) * self.r) }

    pub fn parts(&self) -> [Skin; 2] {
        let (mut glass, mut brass): (Skin, Skin) = Default::default();
        let (t, high) = (self.thick as f32, self.high as f32);
        let n = ((self.r as f32 * TAU / 0.004) as usize).clamp(48, 128);
        let ring = |r: f32, z: f32| -> Vec<V3> { (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); [c * r, s * r, z] }).collect() };
        let up = [0., 0., 1.];
        let side = self.side();
        // Its wall, and at each end a bead where the fire drew the lip together.
        let (r0, r1) = (side[0][0], side[side.len() - 1][0]);
        let bead = |r: f32, z: f32, low: bool| -> Vec<[f32; 2]> {
            let b = t * 0.95;
            (0..=10).map(|i| { let a = if low { 0.7 - (TAU * 0.5 + 1.4) * i as f32 / 10. } else { -0.7 + (TAU * 0.5 + 1.4) * i as f32 / 10. }; [r - t / 2. + b * a.cos(), z + if low { b } else { -b } + b * a.sin()] }).collect()
        };
        let mut l: Vec<[f32; 2]> = Vec::new();
        // Up its outer side, over the upper lip, down inside and round the lower one.
        l.extend(side.iter().filter(|p| p[1] > t * 2.4 && p[1] < high - t * 2.4));
        l.extend(bead(r1, high, false));
        l.extend(side.iter().rev().filter(|p| p[1] > t * 2.4 && p[1] < high - t * 2.4).map(|p| [p[0] - t, p[1]]));
        l.extend(bead(r0, 0., true).into_iter().rev().map(|p| [2. * (r0 - t / 2.) - p[0], p[1]]).collect::<Vec<_>>().into_iter().rev());
        // Drawn about half its height, so that the first of it, low on its outer side, tells which way is out.
        glass.hoop(&ring(r0, high / 2.), up, &l.iter().map(|p| [p[0] - r0, p[1] - high / 2.]).collect::<Vec<_>>(), Edge::Smooth);
        // The gallery: a cup with a rolled edge, a hair wider than the lip it holds.
        let (w, h, g) = (0.0009f32.max(t * 0.45), (high * 0.05).clamp(0.005, 0.014), 0.0006);
        let cup = |r: f32, up_: f32| -> Vec<[f32; 2]> {
            let (a, b) = (r - t * 3.2, r + g);
            [[a, -w], [b, -w], [b + w * 0.7, -w * 0.7], [b + w, 0.], [b + w, h - w], [b + w * 1.9, h - w * 0.2], [b + w * 2.1, h + w * 0.7], [b + w * 1.5, h + w * 1.5], [b + w * 0.5, h + w * 1.4], [b, h + w * 0.6], [b, w * 0.3], [b - w * 0.3, 0.], [a, 0.]].iter().map(|[x, y]| [x - r, y * up_]).collect()
        };
        let mut hoop = |r: f32, z: f32, l: Vec<[f32; 2]>| brass.hoop(&ring(r, z), up, &l, Edge::Plain);
        hoop(r0, -0.0002, cup(r0, 1.));
        if self.cap { hoop(r1, high + 0.0002, cup(r1, -1.)) }
        // Leaves of spring brass, riveted outside the cup: each leans on the glass and turns out again at its tip.
        let at = |z: f32| -> f32 { let k = side.partition_point(|p| p[1] <= z).clamp(1, side.len() - 1); let (a, b) = (side[k - 1], side[k]); a[0] + (b[0] - a[0]) * ((z - a[1]) / (b[1] - a[1]).max(1e-6)).clamp(0., 1.) };
        let leaf = w * 0.7;
        let long = (high * 0.16).clamp(0.010, 0.036);
        for i in 0..self.prongs {
            let (s, c) = ((i as f32 + 0.5) / self.prongs as f32 * TAU).sin_cos();
            let foot = r0 + g + w * 2.1 + leaf;
            let line: Vec<V3> = (0..=12).map(|k| {
                let x = k as f32 / 12.;
                let z = h * 0.12 + (h * 0.88 + long) * x;
                let near = at(z) + leaf * 0.55;
                // Straight out of the cup, in to the glass at three quarters, away from it at the tip.
                let k = ((x - 0.30) / 0.45).clamp(0., 1.);
                let k = k * k * (3. - 2. * k);
                let r = (foot + (near - foot) * k).max(near) + (0.0032f32.min(long * 0.16)) * ((x - 0.80) / 0.20).max(0.).powi(2);
                [c * r, s * r, z]
            }).collect();
            let wide = (r0 * 0.16).clamp(0.003, 0.012);
            brass.band(&line, &[[c, s, 0.]; 13], |k| wide * (1. - 0.45 * k), leaf, true);
            super::join::rivet(&mut brass, add(line[2], mul([c, s, 0.], leaf / 2.)), [c, s, 0.], wide * 0.2, true);
        }
        [glass, brass]
    }
}
