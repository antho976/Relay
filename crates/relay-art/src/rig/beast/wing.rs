//! Wings of skin: an arm, long fingers from its wrist, and a membrane between them, before the arm
//! and back to the flank. Each place of the membrane hangs on the fingers it is between, so that it
//! folds as they do.

use super::bits::tube;
use super::head::ease;
use crate::rig::human::skin::Skin;
use relay_mesh::math::{add, cross, len, lerp, mul, sub, unit, V3};

/// (ahead, up, out) in heights at the withers.
#[derive(Debug, Clone, Copy)]
pub struct Wing {
    pub root: [f32; 3],
    pub elbow: [f32; 3],
    pub wrist: [f32; 3],
    /// Where each finger ends, the first the one that leads.
    pub tips: [[f32; 3]; 4],
    /// Where the membrane leaves the body behind.
    pub flank: [f32; 3],
    /// Half as thick at the root, the elbow and the wrist, and a finger at its root.
    pub thick: [f32; 4],
}

/// How far along a finger its second bone starts.
const BEND: f32 = 0.42;
const LETTERS: [&str; 4] = ["a", "b", "c", "d"];

/// A sheet or its fingers, and the bones of each point by name, for the left side.
pub struct Sheet {
    pub skin: Skin,
    pub hang: Vec<Vec<(String, f32)>>,
}

fn at(p: [f32; 3]) -> V3 {
    super::build::place(p[0], p[1], p[2])
}

impl Wing {
    /// `size` times as large, about its root.
    pub fn times(&self, size: f32) -> Wing {
        let g = |p: [f32; 3]| std::array::from_fn(|k| self.root[k] + (p[k] - self.root[k]) * size);
        Wing { elbow: g(self.elbow), wrist: g(self.wrist), tips: self.tips.map(g), thick: self.thick.map(|t| t * size.sqrt()), ..*self }
    }

    fn finger(&self, k: usize, s: f32) -> V3 {
        let (w, t) = (at(self.wrist), at(self.tips[k]));
        let d = sub(t, w);
        // Bowed a little toward the leading edge, and up.
        let bow = [0., -0.055 * len(d), 0.035 * len(d)];
        add(add(w, mul(d, s)), mul(bow, 4. * s * (1. - s)))
    }

    /// (name with `*` for its side, the one above, where)
    pub fn bones(&self) -> Vec<(String, String, V3)> {
        let mut out = vec![("wing_01_*".into(), String::new(), at(self.root)), ("wing_02_*".into(), "wing_01_*".into(), at(self.elbow))];
        for (k, l) in LETTERS.iter().enumerate() {
            // The leading one goes on from the arm: the others are beside it.
            out.push((format!("wing_{l}1_*"), "wing_02_*".into(), at(self.wrist)));
            out.push((format!("wing_{l}2_*"), format!("wing_{l}1_*"), self.finger(k, BEND)));
        }
        out
    }

    pub fn arm(&self) -> [V3; 3] {
        [at(self.root), at(self.elbow), at(self.wrist)]
    }

    fn on_finger(k: usize, s: f32, by: f32, out: &mut Vec<(String, f32)>) {
        let b = ease(0.5 + (s - BEND) / 0.16);
        out.push((format!("wing_{}1_l", LETTERS[k]), by * (1. - b)));
        out.push((format!("wing_{}2_l", LETTERS[k]), by * b));
    }

    /// Along the arm from the wrist (0) by the elbow to the root (1), and its bones there.
    fn on_arm(&self, v: f32) -> (V3, Vec<(String, f32)>) {
        let [r, e, w] = self.arm();
        let (a, b) = (len(sub(w, e)), len(sub(e, r)));
        let x = v * (a + b);
        let p = if x < a { lerp(w, e, x / a) } else { lerp(e, r, (x - a) / b) };
        let up = ease(0.5 + (x - a) / (0.30 * a));
        (p, vec![("wing_02_l".into(), 1. - up), ("wing_01_l".into(), up)])
    }

    /// The membrane. `side`: the places on the body's flank it is held at, from the root back, and their bones.
    /// `fine`: how many rows it is of, beside the usual.
    pub fn sheet(&self, side: &[(V3, Vec<(String, f32)>)], fine: f32) -> Sheet {
        let some = |n: f32| ((n * fine).round() as usize).max(3);
        let mut out = Sheet { skin: Skin::default(), hang: Vec::new() };
        let thick = self.thick[3] * 0.16;
        type Spot = (V3, Vec<(String, f32)>);
        // ---- between the fingers
        for k in 0..3 {
            let (n, m) = (some(14.), some(7.));
            let grid: Vec<Vec<Spot>> = (0..=n).map(|i| (0..=m).map(|j| {
                let (s, t) = (0.02 + 0.98 * i as f32 / n as f32, j as f32 / m as f32);
                let arch = 4. * t * (1. - t);
                let e = s * (1. - 0.24 * arch.powf(0.8) * s * s);
                let (a, b) = (self.finger(k, e), self.finger(k + 1, e));
                // It bellies up between them.
                let sag = mul([0., 0.25, 1.], 0.055 * len(sub(a, b)) * arch * e);
                let mut w = Vec::new();
                Wing::on_finger(k, e, 1. - t, &mut w);
                Wing::on_finger(k + 1, e, t, &mut w);
                (add(lerp(a, b, t), sag), w)
            }).collect()).collect();
            shell(&mut out, &grid, thick);
        }
        // ---- from the last finger and the arm to the flank
        let (n, m) = (some(14.), some(12.));
        let flank = |u: f32| -> Spot {
            let x = u * (side.len() - 1) as f32;
            let i = (x as usize).min(side.len() - 2);
            let t = x - i as f32;
            let mut w: Vec<(String, f32)> = side[i].1.iter().map(|(b, x)| (b.clone(), x * (1. - t))).collect();
            w.extend(side[i + 1].1.iter().map(|(b, x)| (b.clone(), x * t)));
            (lerp(side[i].0, side[i + 1].0, t), w)
        };
        let (tip, end) = (self.finger(3, 1.), flank(1.).0);
        let (wrist, root) = (self.finger(3, 0.), flank(0.).0);
        let grid: Vec<Vec<Spot>> = (0..=n).map(|i| (0..=m).map(|j| {
            let (u, v) = (i as f32 / n as f32, j as f32 / m as f32);
            let arch = 4. * v * (1. - v);
            let e = u * (1. - 0.20 * arch * u * u);
            let (d, b, (a, on_arm)) = (self.finger(3, e), flank(e), self.on_arm(v));
            // A patch with those four sides; the last one is the free edge.
            let free = lerp(tip, end, v);
            let sides = add(lerp(d, b.0, v), lerp(a, free, e));
            let corners = lerp(lerp(wrist, tip, e), lerp(root, end, e), v);
            let sag = mul([0., 0.2, 1.], 0.05 * len(sub(d, b.0)) * arch * e * (1. - 0.5 * e));
            let near = (1. - e).powf(2.2) * (1. - 0.6 * v * e);
            let mut w: Vec<(String, f32)> = on_arm.into_iter().map(|(b, x)| (b, x * near)).collect();
            Wing::on_finger(3, e, (1. - v) * (1. - near), &mut w);
            w.extend(b.1.into_iter().map(|(b, x)| (b, x * v * (1. - near))));
            // At the flank itself it goes with the body alone.
            if j == m { w = flank(e).1 }
            (add(sub(sides, corners), sag), w)
        }).collect()).collect();
        shell(&mut out, &grid, thick);
        // ---- before the elbow
        let (n, m) = (some(4.), some(12.));
        let [r, _, w] = self.arm();
        let grid: Vec<Vec<Spot>> = (0..=n).map(|i| (0..=m).map(|j| {
            let (u, v) = (i as f32 / n as f32, j as f32 / m as f32);
            let (a, on) = self.on_arm(v);
            let front = add(lerp(w, r, v), mul([0., -0.10, 0.02], 4. * v * (1. - v) * len(sub(w, r)) * 0.4));
            (lerp(front, a, u), on)
        }).collect()).collect();
        shell(&mut out, &grid, thick);
        out
    }

    /// The fingers' bones under the skin, with a claw at the wrist.
    pub fn fingers(&self, fine: f32) -> Sheet {
        let mut out = Sheet { skin: Skin::default(), hang: Vec::new() };
        for k in 0..4 {
            let (n, sides) = (((16. * fine).round() as usize).max(7), ((8. * fine).round() as usize).clamp(5, 10));
            let line: Vec<V3> = (0..=n).map(|i| self.finger(k, i as f32 / n as f32)).collect();
            let r: Vec<[f32; 2]> = (0..=n).map(|i| {
                let s = i as f32 / n as f32;
                // Thick at its root and a little at its joint.
                let t = self.thick[3] * (1.05 - 0.86 * s.powf(0.7) + 0.16 * (-((s - BEND) / 0.05).powi(2)).exp());
                [t, t]
            }).collect();
            let s = tube(&line, &r, [0., -1., 0.2], sides);
            for v in 0..s.at.len() {
                let i = if v < (n + 1) * sides { v / sides } else if v == (n + 1) * sides { 0 } else { n };
                let mut w = Vec::new();
                Wing::on_finger(k, i as f32 / n as f32, 1., &mut w);
                out.hang.push(w);
            }
            super::bits::join(&mut out.skin, s);
        }
        out
    }

    /// The claw at the wrist: where it starts, which way it goes and bends.
    pub fn claw(&self) -> (V3, V3, V3) {
        let [_, e, w] = self.arm();
        (w, unit(add(unit(sub(w, e)), [0., -1.1, 0.3])), [0., 0.1, -0.5])
    }

    /// Places on the body's side from the wing's root to where its membrane leaves the body.
    pub fn side(&self, on: &dyn Fn(V3) -> V3) -> Vec<V3> {
        let (a, b) = (at(self.root), at(self.flank));
        (0..=6).map(|i| on(lerp(a, b, i as f32 / 6.))).collect()
    }
}

/// A place of a sheet and what it hangs on.
type Hung = (V3, Vec<(String, f32)>);

/// A grid of places made a thin body: both its faces and its rim.
fn shell(out: &mut Sheet, grid: &[Vec<Hung>], thick: f32) {
    let (n, m) = (grid.len() - 1, grid[0].len() - 1);
    let p = |i: usize, j: usize| grid[i][j].0;
    let first = out.skin.at.len() as u32;
    for side in [1f32, -1.] {
        for (i, row) in grid.iter().enumerate() {
            for (j, own) in row.iter().enumerate() {
                let d = sub(p((i + 1).min(n), j), p(i.saturating_sub(1), j));
                let e = sub(p(i, (j + 1).min(m)), p(i, j.saturating_sub(1)));
                let up = unit(cross(d, e));
                out.skin.at.push(add(p(i, j), mul(up, side * thick)));
                out.hang.push(own.1.clone());
            }
        }
    }
    let w = m as u32 + 1;
    let back = (n as u32 + 1) * w;
    let v = |i: usize, j: usize| first + i as u32 * w + j as u32;
    for i in 0..n {
        for j in 0..m {
            let (a, b, c, d) = (v(i, j), v(i + 1, j), v(i + 1, j + 1), v(i, j + 1));
            out.skin.tris.extend([[a, b, c], [a, c, d], [a + back, c + back, b + back], [a + back, d + back, c + back]]);
        }
    }
    let mut rim = |a: u32, b: u32| out.skin.tris.extend([[b, a, a + back], [b, a + back, b + back]]);
    for i in 0..n { rim(v(i, 0), v(i + 1, 0)); rim(v(i + 1, m), v(i, m)) }
    for j in 0..m { rim(v(n, j), v(n, j + 1)); rim(v(0, j + 1), v(0, j)) }
}
