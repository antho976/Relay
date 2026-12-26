//! The lines of a skin that everyone has and age deepens: over the joints, in the palms, round the
//! neck, and on a face the brow's, the frown, the corners of the eyes, the folds beside the mouth
//! and the lips' own. Then the fine ones everywhere between, which run as the skin is drawn.

use super::ground::{along, of, Foot, Ground};
use super::marks::{chance, ease, flat, on, smooth, Line, Stroke};
use super::places::{at_joint, back_of_hand, word, Where};
use crate::rig::human::roll::lumps;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};

/// What lines a skin has, and where.
#[derive(Clone, Copy)]
pub struct Lines<'a> {
    pub g: &'a Ground<'a>,
    /// 0 for a child's, 1 at seventy or so.
    pub old: f32,
    /// How deep, 1 being usual.
    pub much: f32,
    pub seed: u32,
    /// Only here, when it is not for all of it.
    pub at: &'a [Where<'a>],
}

const MM: f32 = 1e-3;

impl Lines<'_> {
    /// An arc across a limb: `at` on its bone, `axis` along it, bowed `bow` metres along it at its ends.
    fn arc(&self, at: V3, axis: V3, front: V3, half: f32, bow: f32) -> Vec<V3> {
        let side = cross(axis, front);
        let n = 8;
        (0..=n).filter_map(|i| {
            let t = i as f32 / n as f32 * 2. - 1.;
            let (s, c) = (t * half.to_radians()).sin_cos();
            self.g.out(on(at, axis, bow * t * t), add(mul(front, c), mul(side, s)), 0.14 * self.g.s).map(|f| f.at)
        }).collect()
    }

    /// Puts a line down, with its depth and width in millimetres of a man of 1.8 m, less deep where it is not wanted.
    fn put(&self, out: &mut Vec<Stroke>, line: Line, at: Vec<V3>, wide: f32, deep: f32) {
        let deep = deep * self.much;
        // Cut deeper than it is wide a line is a slit, not a fold: what does not fit in goes into its width.
        let (wide, deep) = if matches!(line, Line::Crease | Line::Fold) && deep > 0.55 * wide { let k = (deep / (0.55 * wide)).sqrt().min(1.9); (wide * k, (deep / k).min(0.55 * wide * k)) } else { (wide, deep) };
        if at.len() < 3 || deep < 0.012 { return }
        let seed = self.seed.wrapping_mul(31).wrapping_add(out.len() as u32);
        let own = 0.75 + 0.5 * chance(seed, 77);
        let k = MM * self.g.s;
        let mut s = Stroke::new(line, smooth(&at, 3), wide * k, deep * k * own, seed);
        if !self.at.is_empty() {
            for (p, d) in s.at.iter().zip(s.deep.iter_mut()) {
                *d *= self.g.near(*p, 0.01).map_or(0., |f| { let h = self.g.hang(&f); self.at.iter().map(|w| w.on(self.g, &f, &h)).fold(0., f32::max) });
            }
            if s.deep.iter().all(|d| *d < 1e-5) { return }
        }
        out.push(s);
    }

    /// Several arcs over a joint, at places along the bone in millimetres.
    fn over(&self, out: &mut Vec<Stroke>, bone: &str, front: V3, at: &[f32], half: f32, [size, deep, bow]: [f32; 3]) {
        let Some(b) = self.g.bone(bone) else { return };
        // An ankle's lie between the ways of the shin and of the foot.
        let axis = match bone.strip_prefix("foot").and_then(|s| self.g.bone(&format!("calf{s}"))) { Some(c) => unit(add(b.axis, mul(c.axis, 1.6))), None => b.axis };
        let front = flat(front, axis);
        let mid = (at.first().unwrap_or(&0.) + at.last().unwrap_or(&0.)) / 2.;
        for (i, o) in at.iter().enumerate() {
            let j = |k: u32| chance(self.seed ^ bone.len() as u32, k + i as u32 * 7) - 0.5;
            // Those in the middle of a joint are the longest and the deepest.
            let off = ((o - mid) / (at[at.len() - 1] - at[0]).abs().max(1.)).abs();
            let half = half * (1. - 0.5 * off) * (1. + 0.3 * j(1));
            // No two of an ankle's lie under one another.
            let turn = (half * if bone.starts_with("foot") { 0.9 } else { 0.2 } * j(2)).to_radians();
            let f = add(mul(front, turn.cos()), mul(cross(axis, front), turn.sin()));
            let line = self.arc(on(b.at, axis, o * MM * self.g.s), axis, f, half, (o - mid).signum() * bow * MM * self.g.s * (0.6 + off));
            self.put(out, Line::Crease, line, size * (1. + 0.4 * j(3)), deep * (1. - 0.5 * off));
        }
    }

    /// All that bends but the face.
    pub fn joints(&self, out: &mut Vec<Stroke>) {
        let o = self.old;
        for s in ["l", "r"] {
            let n = |b: &str| format!("{b}_{s}");
            if let Some(back) = back_of_hand(self.g, s) {
                let palm = mul(back, -1.);
                for f in ["index", "middle", "ring", "pinky"] {
                    let k = if f == "pinky" { 0.85 } else { 1. };
                    self.over(out, &n(&format!("{f}_02")), back, &[-4.4 * k, -2.7 * k, -1.2 * k, 0.2, 1.6 * k, 3.2 * k], 74., [0.42 + 0.15 * o, 0.34 + 0.45 * o, 1.8]);
                    self.over(out, &n(&format!("{f}_03")), back, &[-1.7 * k, -0.4, 0.9 * k], 66., [0.34 + 0.1 * o, 0.24 + 0.3 * o, 1.]);
                    self.over(out, &n(&format!("{f}_01")), back, &[-3.5, 0., 3.5], 46., [0.7, 0.07 + 0.4 * o, 2.]);
                    self.over(out, &n(&format!("{f}_02")), palm, &[-1.4 * k, 1.4 * k], 84., [0.50, 0.70, 0.6]);
                    self.over(out, &n(&format!("{f}_03")), palm, &[0.2], 80., [0.50, 0.66, 0.4]);
                    for (j, wide) in [("02", 1.25), ("03", 1.05)] {
                        let Some(b) = self.g.bone(&n(&format!("{f}_{j}"))).copied() else { continue };
                        let l = self.arc(b.at, b.axis, flat(palm, b.axis), 72., 0.);
                        self.put(out, Line::Fold, l, wide * k, 0.55);
                    }
                    if let Some(b) = self.g.bone(&n(&format!("{f}_01"))).copied() {
                        for t in [0.46, 0.56] {
                            let l = self.arc(along(&b, t), b.axis, flat(palm, b.axis), 74., 0.);
                            self.put(out, Line::Crease, l, 0.46, 0.56);
                        }
                    }
                }
                self.over(out, &n("thumb_03"), back, &[-3.6, -2.0, -0.6, 0.8, 2.4], 64., [0.42 + 0.15 * o, 0.32 + 0.4 * o, 1.4]);
                self.over(out, &n("thumb_02"), back, &[-3., 0., 3.], 50., [0.6, 0.12 + 0.35 * o, 1.6]);
                self.over(out, &n("thumb_03"), palm, &[-0.8, 1.2], 80., [0.36, 0.4, 0.5]);
                self.over(out, &n("hand"), palm, &[-7., 0.], 78., [0.5, 0.42, 1.]);
                self.over(out, &n("hand"), back, &[-6., 0., 6.], 60., [0.8, 0.05 + 0.4 * o, 3.]);
                self.palm(out, s, back);
            }
            let front = [0., -1., 0.];
            self.over(out, &n("lowerarm"), front, &[-4., 7.], 62., [0.8, 0.30 + 0.3 * o, 4.]);
            self.over(out, &n("lowerarm"), [0., 1., 0.], &[-24., -17., -10., -4., 3., 10., 18.], 44., [1.0 + 0.3 * o, 0.34 + 0.7 * o, -9.]);
            self.over(out, &n("calf"), front, &[-44., -34., -25., 26., 36.], 52., [1.4 + 0.5 * o, 0.20 + 0.9 * o, 12.]);
            self.over(out, &n("calf"), [0., 1., 0.], &[-6., 9.], 60., [1.0, 0.38 + 0.4 * o, 3.]);
            self.over(out, &n("foot"), front, &[-13., 1.], 40., [0.9 + 0.3 * o, 0.17 + 0.55 * o, 5.]);
            self.over(out, &n("foot"), [0., 1., 0.], &[-25., -10.], 27., [0.9, 0.13 + 0.6 * o, 4.]);
        }
        // Round the neck, a little aslant, each where the last leaves off.
        if let Some(b) = self.g.bone("neck_01").copied().zip(self.g.bone("head")).map(|(n, h)| super::ground::Bone { to: h.at, axis: unit(sub(h.at, n.at)), ..n }) {
            for (i, t) in [0.12f32, 0.34, 0.58, 0.80, 0.98].into_iter().enumerate() {
                let j = chance(self.seed ^ 0x6e, i as u32) - 0.5;
                let lean = unit(add(b.axis, [0.16 * j, 0., 0.]));
                let l = self.arc(along(&b, t + 0.06 * j), lean, flat([0.5 * j, -1., 0.], lean), 96. + 40. * j, -5. * MM * self.g.s);
                let deep = if i % 2 == 1 { 0.07 + 0.55 * o * o } else { 0.02 + 0.42 * o * o };
                self.put(out, Line::Crease, l, 1.3 + 0.9 * o, deep);
            }
        }
    }

    /// Over the joints of the toes, big one first: each by its joints' places and its end.
    pub fn toes(&self, toes: &[[V3; 4]], out: &mut Vec<Stroke>) {
        let o = self.old;
        for (i, t) in toes.iter().enumerate() {
            for (j, rows) in [(1usize, if i == 0 { &[-4.2f32, -2.2, 0., 2.0, 4.4][..] } else { &[-1.6, 0., 1.5] }), (2, if i == 0 { &[] } else { &[-0.6, 0.7] })] {
                let axis = unit(sub(t[j + 1], t[j - 1]));
                for (k, r) in rows.iter().enumerate() {
                    let c = |n: u32| chance(self.seed ^ 0x70e5, (i * 32 + j * 8 + k) as u32 * 4 + n) - 0.5;
                    let front = flat([0.25 * c(0), 0., 1.], axis);
                    let line = self.arc(on(t[j], axis, r * MM * self.g.s), axis, front, (if i == 0 { 58. } else { 66. }) * (1. + 0.4 * c(1)), 0.9 * r.signum() * MM * self.g.s);
                    self.put(out, Line::Crease, line, 0.38 + 0.14 * o, (0.17 + 0.45 * o) * (1. + 0.5 * c(2)));
                }
            }
        }
    }

    /// The three lines of a palm.
    fn palm(&self, out: &mut Vec<Stroke>, s: &str, back: V3) {
        let get = |n: &str| self.g.bone(&format!("{n}_{s}")).map(|b| b.at);
        let (Some(h), Some(i), Some(p)) = (get("hand"), get("index_01"), get("pinky_01")) else { return };
        // Along the palm from the wrist, and across it from the first finger to the last.
        let (up, wide) = (sub(lerp2(i, p), h), sub(p, i));
        let at = |u: f32, v: f32| add(h, add(mul(up, u), mul(wide, v - 0.5)));
        for (line, wide, deep) in [
            (&[(0.86f32, 1.26f32), (0.80, 0.95), (0.80, 0.6), (0.90, 0.28), (1.02, 0.08)][..], 0.65, 0.78),
            (&[(0.80, -0.24), (0.72, 0.15), (0.62, 0.55), (0.48, 0.95)], 0.60, 0.70),
            (&[(0.80, -0.24), (0.66, 0.02), (0.42, 0.22), (0.18, 0.30), (0.02, 0.28)], 0.72, 0.85),
        ] {
            let l: Vec<V3> = line.iter().filter_map(|(u, v)| self.g.out(at(*u, *v), mul(back, -1.), 0.06 * self.g.s).map(|f| f.at)).collect();
            let l = self.g.lay(&smooth(&l, 4), 0.01 * self.g.s);
            // Each lies in a valley of its own, which is what is seen of it from an arm's length.
            self.put(out, Line::Fold, l.clone(), wide * 1.9, deep * 0.75);
            self.put(out, Line::Crease, l, wide, deep);
        }
    }

    /// The face's own, by its parts.
    pub fn face(&self, out: &mut Vec<Stroke>) {
        let Some(f) = &self.g.face else { return };
        let o = self.old;
        let c = |p: V3| f.cm_of(p);
        let (eye, mouth, corner, chin, nose) = (c(f.eye), c(f.mouth[1]), c(f.mouth[0]), c(f.chin), c(f.nose));
        // How far lines have come that begin at an age: 0 before, 1 for a deep one.
        let from = |a: f32| 0.62 * ease((o - a) / 0.85).powf(1.5);
        let lay = |l: &[[f32; 3]], side: f32| -> Vec<V3> { self.g.lay(&smooth(&l.iter().map(|p| f.p(p[0] * side, p[1], p[2])).collect::<Vec<_>>(), 5), 2.6 * f.cm) };
        let j = |k: u32| chance(self.seed ^ 0xface, k) - 0.5;
        // ---- the brow
        for (i, up) in [1.25f32, 2.15, 3.0, 3.8].into_iter().enumerate() {
            let i = i as u32;
            let l: Vec<[f32; 3]> = (-5..=5).map(|k| { let x = k as f32 * (0.86 - 0.05 * i as f32) + 0.5 * j(i + 10); [x, -8.8 + 0.13 * x * x, 2.0 + up + 0.35 * (x.abs() / 2.6).min(1.6).sin() - 0.02 * x * x + 0.16 * j((k + 40) as u32 + i * 13)] }).collect();
            self.put(out, Line::Crease, lay(&l, 1.), 0.8 + 0.7 * o, 0.05 + 1.0 * from(0.05 + 0.03 * i as f32));
        }
        for side in [1f32, -1.] {
            // No face is the same on both sides.
            let me = Lines { much: self.much * (0.88 + 0.35 * j(side as i32 as u32).abs()), ..*self };
            let q = |k: u32| j(k + if side > 0. { 100 } else { 200 });
            me.put(out, Line::Crease, lay(&[[0.72 + 0.2 * q(1), -9.4, 0.9], [0.80, -9.5, 1.7], [0.95 + 0.3 * q(2), -9.4, 2.7 + 0.5 * q(3)]], side), 0.8 + 0.5 * o, 0.04 + 1.1 * from(0.10));
            // ---- the corner of the eye
            let edge = eye[0] + f.open[2] * f.lid / f.cm;
            for (i, (deg, far)) in [(42f32, 1.5f32), (22., 2.1), (4., 2.4), (-14., 2.2), (-34., 1.7)].into_iter().enumerate() {
                let i = i as u32;
                let (s, k) = (deg + 14. * q(i + 10)).to_radians().sin_cos();
                let far = far * (1. + 0.4 * q(i + 20)) * (0.6 + 0.6 * o.min(1.));
                let l: Vec<[f32; 3]> = (0..5).map(|n| { let t = 0.45 + far * n as f32 / 4.; [edge + t * k, eye[1] + 1.2 * t + 0.4, eye[2] + 0.12 + t * s - 0.10 * t * t * s.signum()] }).collect();
                me.put(out, Line::Crease, lay(&l, side), 0.45 + 0.4 * o, 0.04 + 0.8 * from(0.06));
            }
            // ---- under it: the lid's own crease, the hollow, and lines between
            let low = eye[2] - f.open[1] * f.lid / f.cm;
            for (i, (down, deep, wide)) in [(0.34f32, 0.16f32 + 0.5 * from(0.05), 0.5f32), (0.72, 0.05 + 0.6 * from(0.15), 0.5), (1.1, 0.7 * from(0.3), 0.6)].into_iter().enumerate() {
                let l: Vec<[f32; 3]> = (0..6).map(|k| { let t = k as f32 / 5.; [eye[0] - 1.35 + 2.7 * t, eye[1] - 0.6, low - down * (1. - 0.5 * (2. * t - 1.).powi(2)) - 0.12 * (1. - t) + 0.1 * q(k + 30 + i as u32 * 6)] }).collect();
                me.put(out, Line::Crease, lay(&l, side), wide, deep);
            }
            me.put(out, Line::Fold, lay(&[[1.55, -8.9, -0.75], [2.1, -8.9, -1.45], [3.0, -8.7, -1.95], [4.2, -8.0, -1.85]], side), 1.6, 0.10 + 1.1 * from(0.12));
            // ---- from the nose past the mouth, and down from its corner
            let wing = 1.72 * f.nose_wide;
            let past = corner[0] + 0.72;
            let mut l = vec![[wing, -9.3, nose[2] + 0.35], [(wing + past) / 2. + 0.12, -9.2, (nose[2] + mouth[2]) / 2. + 0.2], [past, -8.7, mouth[2] + 0.3], [past + 0.12, -8.3, mouth[2] - 0.6]];
            if o > 0.5 { l.push([past + 0.05, -8.0, mouth[2] - 1.7]) }
            let l = lay(&l, side);
            me.put(out, Line::Fold, l.clone(), 1.9 + 0.6 * o, 0.18 + 1.3 * from(0.0));
            me.put(out, Line::Crease, l, 0.7 + 0.5 * o, 0.06 + 0.9 * from(0.10));
            let l = lay(&[[corner[0] + 0.12, corner[1], mouth[2] - 0.15], [corner[0] + 0.32, -8.4, mouth[2] - 1.2], [corner[0] + 0.05, -8.2, chin[2] + 0.9]], side);
            me.put(out, Line::Crease, l, 0.7 + 0.4 * o, 1.1 * from(0.22));
            // The cheek, drawn up again and again.
            for i in 0..4u32 {
                let k = 0.8 + 0.62 * i as f32;
                let l = lay(&[[past + k * 0.9, -8.2, mouth[2] + 2.0 - 0.2 * i as f32], [past + 0.35 + k, -7.6, mouth[2] + 0.4 + 0.5 * q(i + 60)], [past + 0.2 + k, -7.2, mouth[2] - 1.4], [past - 0.2 + k, -6.8, chin[2] + 0.4]], side);
                me.put(out, Line::Crease, l, 0.6 + 0.5 * o, 0.8 * from(0.36 + 0.06 * i as f32));
            }
            // Before the ear.
            let ear = c(f.ear);
            for i in 0..2u32 {
                let x = ear[0] - 0.1 - 0.35 * i as f32;
                me.put(out, Line::Crease, lay(&[[x, ear[1] - 1.9 - 0.4 * i as f32, 1.0], [x, ear[1] - 1.8 - 0.4 * i as f32, -1.5], [x - 0.2, ear[1] - 1.7, -3.6]], side), 0.6, 0.8 * from(0.3));
            }
        }
        // ---- under the lower lip
        let low = mouth[2] - f.lips[1] - 0.62;
        self.put(out, Line::Crease, lay(&[[-1.5, -8.6, low - 0.22], [-0.7, -9., low], [0., -9.2, low + 0.05], [0.7, -9., low], [1.5, -8.6, low - 0.22]], 1.), 1.1, 0.12 + 0.6 * from(0.1));
        // ---- the lips: up and down each, close together, and past their edge with age
        let half = corner[0];
        for (up, n) in [(1f32, 34u32), (-1., 38)] {
            for i in 0..n {
                let x = ((i as f32 + 0.5 + 0.7 * j(i + 300 + n)) / n as f32 * 2. - 1.) * half * 0.94;
                let high = f.lip_high(x * f.cm)[usize::from(up < 0.)] / f.cm;
                let mid = (f.lips_at(x * f.cm) - f.at[2]) / f.cm;
                let spread = 1. + 0.12 * j(i + 400);
                let (a, b) = (0.10 + 0.25 * (j(i + 500) + 0.5), 0.72 + 0.35 * (j(i + 600) + 0.5));
                let l: Vec<[f32; 3]> = (0..4).map(|k| { let t = a + (b - a) * k as f32 / 3.; [x * (1. + 0.10 * t) * spread, mouth[1] - 0.6 + 0.10 * x * x, mid + up * high * t] }).collect();
                self.put(out, Line::Crease, lay(&l, 1.), 0.26, 0.10 + 0.10 * (j(i + 700) + 0.5));
                if j(i + 850) < -0.16 {
                    let long = (0.45 + 0.6 * (j(i + 800) + 0.5)) * if up > 0. { 1. } else { 0.7 };
                    let l: Vec<[f32; 3]> = (0..4).map(|k| { let t = 0.05 + long * k as f32 / 3.; [x * (1. + 0.16 * t), mouth[1] - 0.4 + 0.10 * x * x, mid + up * (high + t)] }).collect();
                    self.put(out, Line::Crease, lay(&l, 1.), 0.42 + 0.25 * o, 0.42 * from(0.30));
                }
            }
        }
        // ---- cords under the chin
        for side in [1f32, -1.] {
            for i in 0..2u32 {
                let x = 0.9 + 1.7 * i as f32 + 0.4 * j(i + 900);
                self.put(out, Line::Cord, lay(&[[x, -5.6 + 0.5 * i as f32, chin[2] - 1.2], [x + 0.2, -4.2 + 0.4 * i as f32, chin[2] - 3.2], [x + 0.7, -3.6 + 0.5 * i as f32, chin[2] - 6.]], side), 2.6, 1.2 * from(0.45));
            }
        }
    }

    /// The fine ones between, thousands of them, each a few millimetres long; and on an old skin soft ones under them.
    pub fn fine(&self, out: &mut Vec<Stroke>, face: bool) {
        if self.g.is_empty() || face && self.g.face.is_none() { return }
        // How far apart, how long, wide and deep in millimetres, and how far aslant. On a face they are closer and shorter.
        let small = if face { [0.85, 8., 0.20, 0.075] } else { [1.35, 15., 0.32, 0.125] };
        let soft = if face { [2.6, 13., 0.75, 0.17] } else { [4.2, 32., 1.15, 0.30] };
        let known = self.g.each(([0.; 3], 0.), |f| self.drawn(f, face).unwrap_or(([0.; 3], 0.)));
        self.lattice(out, face, &known, small, 0, 1.);
        if self.old > 0.25 { self.lattice(out, face, &known, soft, 1, ((self.old - 0.25) / 0.6).min(1.)) }
    }

    fn lattice(&self, out: &mut Vec<Stroke>, face: bool, known: &[(V3, f32)], size: [f32; 4], round: u32, by: f32) {
        let g = self.g;
        let k = if face { g.face.as_ref().map_or(1., |f| f.cm / 0.0078) } else { g.s };
        let [apart, long, wide, deep] = size.map(|x| x * MM * k);
        // The back of a hand is all small lozenges: as many lines cross there the one way as the other, short and close.
        let backs: Vec<f32> = if face || round > 0 { Vec::new() } else { g.each(0., |f| word(g, "hands", f, &g.hang(f))) };
        let more = if backs.iter().any(|b| *b > 0.5) { 2.2 } else { 1. };
        let n = (more * g.area() / (apart * long)).min(600_000.) as u32;
        let seed = self.seed.wrapping_mul(97) ^ if face { 0x5eed } else { 0x0b0d } ^ (round * 0x3301);
        // A thing that crosses the skin either way has no sign: they are added up as the first of them runs.
        let drawn = |f: &Foot| -> Option<(V3, f32)> {
            let of = g.between(f).map(|(v, k)| (known[v].0, known[v].1 * k));
            let strong: f32 = of.iter().map(|x| x.1).sum();
            if strong < 1e-3 { return None }
            let first = of.iter().max_by(|a, b| a.1.total_cmp(&b.1))?.0;
            Some((flat(of.iter().fold([0.; 3], |s, (d, k)| add(s, mul(*d, if dot(*d, first) < 0. { -*k } else { *k }))), f.up), strong))
        };
        let made: Vec<Stroke> = (0..n).into_par_iter().filter_map(|i| {
            let f = g.any(seed, i);
            let own = |k: u32| chance(seed ^ 0xa5a5, i * 8 + k);
            let (way, strong) = drawn(&f)?;
            // Some patches of a skin are drawn finer than others, or it would look combed.
            let strong = strong * self.much * by * (1. + 0.75 * lumps(mul(f.at, 1. / (0.034 * k)), seed)).max(0.1);
            let back = if backs.is_empty() { 0. } else { g.between(&f).iter().map(|(v, k)| backs[*v] * k).sum::<f32>().clamp(0., 1.) };
            if own(0) > strong * 2.6 || own(7) * more > 1. + (more - 1.) * back { return None }
            // Two ways at once, so that they cross in long narrow diamonds.
            let turn = (if own(1) < 0.5 { 1. } else { -1. } * (5. + if face { 13. } else { 27. } * own(2) * own(6).max(0.35) + back * (26. + 16. * own(6)))).to_radians();
            let long = long * (0.55 + 0.9 * own(3)) * (1. - 0.55 * back);
            let steps = if round == 0 { 3 } else { 5 };
            let walk = |back: f32| -> Vec<V3> {
                let (mut at, mut last) = (f, mul(way, back));
                let mut l = Vec::new();
                for _ in 0..steps {
                    let Some((d, _)) = drawn(&at) else { break };
                    let d = if dot(d, last) < 0. { mul(d, -1.) } else { d };
                    let go = add(mul(d, turn.cos()), mul(cross(at.up, d), turn.sin()));
                    let Some(next) = g.step(&at, go, long / 2. / steps as f32) else { break };
                    (at, last) = (next, d);
                    l.push(at.at);
                }
                l
            };
            let mut l = walk(-1.);
            l.reverse();
            l.push(f.at);
            l.extend(walk(1.));
            if l.len() < 4 { return None }
            Some(Stroke::new(Line::Crease, l, wide * (0.7 + 0.6 * own(4)), deep * strong.min(1.6) * (0.45 + 0.75 * own(5)), seed ^ i))
        }).collect();
        out.extend(made);
    }

    /// Which way fine lines run at a place, and how strongly the skin shows them.
    fn drawn(&self, f: &Foot, face: bool) -> Option<(V3, f32)> {
        let g = self.g;
        let hang = g.hang(f);
        let here = if self.at.is_empty() { 1. } else { self.at.iter().map(|w| w.on(g, f, &hang)).fold(0., f32::max) };
        if here < 0.02 { return None }
        let o = self.old;
        if let Some((d, w)) = g.on_face(f.at, f.up) {
            return face.then_some((d, here * w * (0.10 + 1.0 * o)));
        }
        if face { return None }
        if of(&hang, &["head"]) > 0.6 { return None }
        let hands = word(g, "hands", f, &hang);
        let neck = of(&hang, &["neck"]);
        let bends = word(g, "joints", f, &hang).max(at_joint(g, f, "ball", 0.08) * 0.8);
        let limbs = of(&hang, &["lowerarm", "calf", "foot"]);
        let strong = (0.05 + 0.55 * o) + hands * (0.35 + 0.6 * o) + bends * (0.45 + 0.5 * o) + neck * (0.02 + 0.8 * o) + limbs * 0.45 * o;
        let bare = 1. - 0.7 * word(g, "palms", f, &hang) - 0.7 * word(g, "soles", f, &hang);
        Some((g.across(f), here * strong.min(1.7) * bare.max(0.)))
    }
}

fn lerp2(a: V3, b: V3) -> V3 {
    mul(add(a, b), 0.5)
}
