//! A strap from one thing to another: over a radio, on a rifle, round a bundle. It lies the way its line goes, and it does not
//! just stop: its ends are folded round a ring and sewn, or riveted down.

use super::join::{rivet, stitches, strap, Strap};
use super::loft::Skin;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use serde::Serialize;
use std::f32::consts::PI;

pub const ENDS: &[&str] = &["loops", "rivets", "plain"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Lash {
    /// Its line: from the middle of the ring at its one end to that at the other, or along what it lies on.
    pub pts: Vec<[f64; 3]>,
    pub wide: f64,
    pub thick: f64,
    /// Which way its outer side looks; none for away from what its line goes round.
    pub out: Option<[f64; 3]>,
    pub ends: String,
    /// How thick the rings are its ends go round, their radius.
    pub ring: f64,
    /// How far along it a buckle is, 0 to 1.
    pub buckle: Option<f64>,
    pub sewn: bool,
    /// Woven of cotton, not cut from a hide.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub web: bool,
}

/// What one is of.
pub const HIDE: [&str; 3] = ["Strap", "Brass", "Thread"];
pub const WEB: [&str; 3] = ["Webbing", "Steel", "Thread"];

impl Lash {
    pub fn mats(&self) -> &'static [&'static str; 3] { if self.web { &WEB } else { &HIDE } }

    pub fn long(&self) -> f64 { self.pts.windows(2).map(|w| (0..3).map(|k| (w[1][k] - w[0][k]).powi(2)).sum::<f64>().sqrt()).sum() }

    /// The way out all along it.
    pub fn ways(&self, p: &[V3]) -> Vec<V3> {
        let n = p.len();
        let chord = sub(p[n - 1], p[0]);
        let mid = mul(add(p[n - 1], p[0]), 0.5);
        // What it turns about: the plane its line lies in, else the level.
        let area = p.windows(2).fold([0f32; 3], |s, w| add(s, cross(sub(w[0], mid), sub(w[1], mid))));
        let long: f32 = p.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
        let bows = len(area) > long * long * 0.004;
        let out = self.out.map(|o| unit(o.map(|x| x as f32))).unwrap_or_else(|| if bows { let c = mul(p.iter().fold([0.; 3], |s, q| add(s, *q)), 1. / n as f32); sub(c, mid) } else { let c = unit(chord); if c[2].abs() < 0.8 { [0., 0., 1.] } else { [0., -1., 0.] } });
        let side = if bows && self.out.is_none() { unit(area) } else { unit(cross(out, chord)) };
        let one: Vec<V3> = (0..n).map(|i| unit(cross(unit(sub(p[(i + 1).min(n - 1)], p[i.saturating_sub(1)])), side))).collect();
        let sum = one.iter().fold([0f32; 3], |s, u| add(s, *u));
        if dot(sum, out) < 0. { one.into_iter().map(|u| mul(u, -1.)).collect() } else { one }
    }

    /// Leather or webbing, metal, thread.
    pub fn parts(&self) -> Vec<Skin> {
        let (mut hide, mut metal, mut thread): (Skin, Skin, Skin) = Default::default();
        hide.woven = self.web;
        let p: Vec<V3> = self.pts.iter().map(|p| p.map(|x| x as f32)).collect();
        let (wide, t, loops) = (self.wide as f32, self.thick as f32, self.ends == "loops");
        let bar = if loops { self.ring as f32 } else { 0. };
        let up = self.ways(&p);
        let line: Vec<V3> = p.iter().zip(&up).map(|(p, u)| add(*p, mul(*u, bar))).collect();
        // Its two ends round the rings: all of it one piece.
        let mut on: [Vec<(V3, V3)>; 2] = Default::default();
        if loops {
            let long: f32 = line.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
            let back = (wide * 1.3).max(bar * 6.).min(long * 0.3);
            for (end, on) in [false, true].into_iter().zip(&mut on) {
                // From this end inward, whichever it is.
                let l: Vec<V3> = if end { line.iter().rev().copied().collect() } else { line.clone() };
                let u: Vec<V3> = if end { up.iter().rev().copied().collect() } else { up.clone() };
                let at = |x: f32| -> (V3, V3) { let mut left = x; for k in 1..l.len() { let d = len(sub(l[k], l[k - 1])); if left <= d || k + 1 == l.len() { let f = (left / d.max(1e-9)).min(1.); return (add(l[k - 1], mul(sub(l[k], l[k - 1]), f)), unit(add(mul(u[k - 1], 1. - f), mul(u[k], f)))) } left -= d } (l[0], u[0]) };
                let (o, away) = (u[0], unit(sub(l[0], l[1])));
                let heart = sub(l[0], mul(o, bar));
                let r = bar + t / 2.;
                // Round the ring, and back along the strap's own under side.
                on.extend((1..=14).map(|i| { let (s, c) = (PI * i as f32 / 14.).sin_cos(); let w = add(mul(o, c), mul(away, s)); (add(heart, mul(w, r)), w) }));
                let near = |x: f32, down: f32| { let (q, v) = at(x); (sub(q, mul(v, down)), mul(v, -1.)) };
                let lies = t * 0.5 + 0.0002;
                // Straight off the ring, then up to lie against it.
                on.extend((1..=16).map(|i| { let k = i as f32 / 16.; let up = (k / 0.62).min(1.); near(back * k, lies + (2. * bar + t * 0.5 - lies).max(0.) * (1. - up * up * (3. - 2. * up))) }));
                // Sewn through both, across: seen on its outer side and on the end that comes back.
                for k in [0.5f32, 0.88] {
                    let (q, v) = at(back * k);
                    let (q1, _) = at(back * k + 0.001);
                    let s = cross(v, unit(sub(q1, q)));
                    for (h, v) in [(t, v), (-lies - t * 0.5, mul(v, -1.))] {
                        let l: Vec<V3> = (0..=6).map(|i| add(add(q, mul(at(back * k).1, h)), mul(s, wide * (i as f32 / 6. - 0.5) * 0.84))).collect();
                        stitches(&mut thread, &l, &[v; 7], (wide * 0.12).clamp(0.0024, 0.0042), 0.0004);
                    }
                }
            }
        }
        strap(&Strap { line: &line, up: &up, wide, thick: t, buckle: self.buckle.map(|b| b as f32), rivets: self.ends == "rivets", sewn: self.sewn, on: [&on[0], &on[1]] }, &mut hide, &mut metal, &mut thread);
        if self.web && !loops {
            // Cut webbing frays: its ends are turned under and sewn down, two rows across and a cross between.
            let long: f32 = line.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
            let deep = (wide * 0.8).min(long * 0.2);
            for end in [false, true] {
                let l: Vec<V3> = if end { line.iter().rev().copied().collect() } else { line.clone() };
                let u: Vec<V3> = if end { up.iter().rev().copied().collect() } else { up.clone() };
                let at = |x: f32| -> (V3, V3) { let mut left = x; for k in 1..l.len() { let d = len(sub(l[k], l[k - 1])); if left <= d || k + 1 == l.len() { let f = (left / d.max(1e-9)).min(1.); return (add(l[k - 1], mul(sub(l[k], l[k - 1]), f)), unit(add(mul(u[k - 1], 1. - f), mul(u[k], f)))) } left -= d } (l[0], u[0]) };
                // On the side that is seen: an end that only got thicker underneath would look cut off.
                let fold: Vec<(V3, V3)> = (0..=8).map(|i| { let (q, v) = at(deep * i as f32 / 8.); (add(q, mul(v, t * if i == 8 { 1.18 } else { 1.45 })), v) }).collect();
                hide.band(&fold.iter().map(|x| x.0).collect::<Vec<_>>(), &fold.iter().map(|x| x.1).collect::<Vec<_>>(), |_| wide * 0.985, t * 0.9, true);
                let on = |x: f32, y: f32| { let (q, v) = at(deep * x); let (q1, _) = at(deep * x + 0.002); add(add(q, mul(v, t * 1.9)), mul(unit(cross(v, sub(q1, q))), wide * y)) };
                for [a, b] in [[[0.14f32, -0.42f32], [0.14, 0.42]], [[0.86, -0.42], [0.86, 0.42]], [[0.14, -0.42], [0.86, 0.42]], [[0.14, 0.42], [0.86, -0.42]], [[0.14, -0.42], [0.86, -0.42]], [[0.14, 0.42], [0.86, 0.42]]] {
                    let m: Vec<(V3, V3)> = (0..=8).map(|i| { let k = i as f32 / 8.; let x = a[0] + (b[0] - a[0]) * k; (on(x, a[1] + (b[1] - a[1]) * k), at(deep * x).1) }).collect();
                    stitches(&mut thread, &m.iter().map(|x| x.0).collect::<Vec<_>>(), &m.iter().map(|x| x.1).collect::<Vec<_>>(), (wide * 0.11).clamp(0.0022, 0.0040), 0.0004);
                }
            }
        }
        if self.ends == "rivets" && self.buckle.is_none() && wide > 0.03 {
            // A broad one is held at both its corners.
            for (i, j) in [(0, 1), (line.len() - 1, line.len() - 2)] {
                let w = unit(sub(line[j], line[i]));
                let s = cross(up[i], w);
                for k in [-1f32, 1.] { rivet(&mut metal, add(add(line[i], mul(w, wide * 0.38)), add(mul(s, k * wide * 0.3), mul(up[i], if self.web { t * 1.9 } else { t }))), up[i], (wide * 0.09).clamp(0.0014, 0.0032), true) }
            }
        }
        vec![hide, metal, thread]
    }
}
