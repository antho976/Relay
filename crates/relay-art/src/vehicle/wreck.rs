//! What becomes of a vehicle that was run into something, burnt and left: sheet pushed in and creased, glass gone but for
//! its shards, tyres flat, doors hanging, planks stove in, sails in rags.

use super::rig::{Rig, M};
use super::shell::*;
use std::collections::HashMap;

fn dice(p: [i64; 3], seed: u64) -> f64 {
    let mut h = seed.wrapping_mul(0x9E37_79B9_7F4A_7C15);
    for (v, k) in p.iter().zip([0x9E37_79B9_7F4A_7C15u64, 0xC2B2_AE3D_27D4_EB4F, 0x1656_67B1_9E37_79F9]) { h = (h ^ (*v as u64).wrapping_mul(k)).rotate_left(27).wrapping_mul(0x9FB2_1C65_1E98_DF25) }
    ((h ^ (h >> 29)) >> 11) as f64 / (1u64 << 53) as f64
}

/// -1 to 1, smooth, one hill about every `size` metres.
fn noise(p: P, size: f64, seed: u64) -> f64 {
    let q = p.map(|x| x / size);
    let i = q.map(f64::floor);
    let f = [0, 1, 2].map(|k| { let t = q[k] - i[k]; t * t * (3. - 2. * t) });
    let mut v = 0.;
    for c in 0..8 {
        let o = [c & 1, c >> 1 & 1, c >> 2 & 1];
        let w: f64 = (0..3).map(|k| if o[k] == 1 { f[k] } else { 1. - f[k] }).product();
        v += w * dice([0, 1, 2].map(|k| i[k] as i64 + o[k] as i64), seed);
    }
    v * 2. - 1.
}

fn rags(p: P, size: f64, seed: u64) -> f64 { noise(p, size, seed) + 0.55 * noise(p, size * 0.43, seed + 1) + 0.30 * noise(p, size * 0.19, seed + 2) }

/// Something that ran into it: where, how wide, which way and how far it pushed.
struct Blow(P, f64, P);

/// Edges longer than `most` halved until none is, where `there` says so of an edge's middle.
fn finer(s: &mut Shell, most: f64, there: &dyn Fn(P) -> bool) {
    for _ in 0..7 {
        let mut mids: HashMap<(u32, u32), u32> = HashMap::new();
        let (tris, soft) = (std::mem::take(&mut s.t), std::mem::take(&mut s.soft));
        let mut any = false;
        for (t, soft) in tris.iter().zip(&soft) {
            let mut m = [None; 3];
            for k in 0..3 {
                let (a, b) = (t[k], t[(k + 1) % 3]);
                let (p, q) = (s.p[a as usize], s.p[b as usize]);
                // Written so that both sides of an edge come to the same answer.
                let mid = [0, 1, 2].map(|k| (p[k] + q[k]) / 2.);
                if len(sub(p, q)) > most && there(mid) {
                    let key = (a.min(b), a.max(b));
                    m[k] = Some(*mids.entry(key).or_insert_with(|| { let n = add(s.n[a as usize], s.n[b as usize]); s.p.push(mid); s.n.push(if len(n) > 1e-9 { unit(n) } else { [0.; 3] }); s.p.len() as u32 - 1 }));
                    any = true;
                }
            }
            let [a, b, c] = *t;
            let new: Vec<[u32; 3]> = match m {
                [None, None, None] => vec![[a, b, c]],
                [Some(x), None, None] => vec![[a, x, c], [x, b, c]],
                [None, Some(y), None] => vec![[a, b, y], [a, y, c]],
                [None, None, Some(z)] => vec![[a, b, z], [z, b, c]],
                [Some(x), Some(y), None] => vec![[a, x, c], [x, y, c], [x, b, y]],
                [None, Some(y), Some(z)] => vec![[a, b, y], [a, y, z], [z, y, c]],
                [Some(x), None, Some(z)] => vec![[a, x, z], [x, b, z], [z, b, c]],
                [Some(x), Some(y), Some(z)] => vec![[a, x, z], [x, b, y], [z, y, c], [x, y, z]],
            };
            for t in new { s.t.push(t); s.soft.push(*soft) }
        }
        if !any { break }
    }
}

fn keep(s: &mut Shell, f: &dyn Fn(P) -> bool) {
    let ok: Vec<bool> = s.t.iter().map(|t| f(mul(add(add(s.p[t[0] as usize], s.p[t[1] as usize]), s.p[t[2] as usize]), 1. / 3.))).collect();
    let mut i = 0;
    s.t.retain(|_| { i += 1; ok[i - 1] });
    let mut i = 0;
    s.soft.retain(|_| { i += 1; ok[i - 1] });
}

struct Wreck<'a> { b: &'a mut Rig, seed: u64 }

impl Wreck<'_> {
    /// All of it moved by one rule: sheets, bones and points alike.
    fn moved(&mut self, only: &dyn Fn(&str, M) -> bool, f: &dyn Fn(P) -> P) {
        for (n, m, s) in &mut self.b.parts { if only(n, *m) { s.bent(f) } }
        for k in &mut self.b.bones { if only(&k.name, M::Paint) { k.at = f(k.at) } }
        for k in &mut self.b.points { if only(&k.bone, M::Paint) { k.at = f(k.at) } }
    }
    fn hit(&mut self, blows: &[Blow]) {
        let step = self.b.coarse;
        for (_, m, s) in &mut self.b.parts {
            if matches!(m, M::Rubber | M::Rope | M::Sail | M::Glow) { continue }
            for b in blows { finer(s, (b.1 * 0.11).max(0.05) * step, &|p| len(sub(p, b.0)) < b.1 * 1.05) }
        }
        let seed = self.seed;
        let f = |p: P| blows.iter().fold(p, |q, Blow(at, r, push)| {
            let d = len(sub(p, *at)) / r;
            if d >= 1. { return q }
            let w = (1. - d * d).powi(2);
            let far = len(*push);
            // Sheet folds rather than flows: sharp ridges across the push, fewer the further from the middle.
            let ridge = 1. - noise(p, r * 0.30, seed + 5).abs() * 2.;
            let small = 1. - noise(p, r * 0.13, seed + 9).abs() * 2.;
            let k = w * (1. + 0.30 * noise(p, r * 0.5, seed));
            let side = [noise(p, r * 0.35, seed + 11), noise(p, r * 0.35, seed + 12), noise(p, r * 0.35, seed + 13)];
            add(mad(q, *push, k), mul(add(mul(unit(*push), 0.22 * ridge + 0.10 * small), mul(side, 0.16)), far * w.sqrt() * (1. - 0.3 * d)))
        });
        self.moved(&|_, _| true, &f);
    }
    /// What hangs on a bone turned about its hinge, with all that hangs on that.
    fn swing(&mut self, bone: &str, deg: f64) {
        let Some(k) = self.b.bones.iter().find(|k| k.name == bone).cloned() else { return };
        self.turn(bone, k.about, deg);
    }
    fn turn(&mut self, bone: &str, about: P, deg: f64) {
        let Some(k) = self.b.bones.iter().find(|k| k.name == bone).cloned() else { return };
        let mut all = vec![bone.to_string()];
        let mut i = 0;
        while i < all.len() { let n = all[i].clone(); all.extend(self.b.bones.iter().filter(|b| b.parent == n).map(|b| b.name.clone())); i += 1 }
        let f = Frame::along(k.at, about, [0.31, 0.92, 0.23]);
        let g = f.turn(2, deg);
        let to = |p: P| { let d = sub(p, f.o); g.of([dot(d, f.x), dot(d, f.y), dot(d, f.z)]) };
        self.moved(&|n, _| all.iter().any(|a| a == n), &to);
    }
    fn gone(&mut self, bone: &str, of: Option<M>) { for (n, m, s) in &mut self.b.parts { if n == bone && of.is_none_or(|o| o == *m) { *s = Shell::default() } } }
    /// Broken through: nothing of those stuffs left within about `r` of a place.
    fn hole(&mut self, of: &[M], at: P, r: f64) {
        let seed = self.seed;
        for (_, m, s) in &mut self.b.parts { if of.contains(m) {
            finer(s, r * 0.30, &|p| len(sub(p, at)) < r * 1.4);
            keep(s, &|p| len(sub(p, at)) > r * (1. + 0.42 * rags(p, r * 0.6, seed)));
        } }
    }
    /// Glass: here a pane gone, there its corners still in the frame.
    fn glass(&mut self, share: f64) {
        let seed = self.seed;
        for (_, m, s) in &mut self.b.parts { if *m == M::Glass { finer(s, 0.11 * self.b.coarse, &|_| true); keep(s, &|p| noise(p, 0.42, seed + 31) + 0.7 * noise(p, 0.11, seed + 32) < share) } }
    }
    /// It stands lower by `f(x, y)`; tyres are pressed flat on the floor and bulge there.
    fn sink(&mut self, wheels: &str, f: &dyn Fn(f64, f64) -> f64) {
        let at: Vec<(String, P)> = self.b.bones.iter().filter(|k| k.name.starts_with(wheels)).map(|k| (k.name.clone(), k.at)).collect();
        for (n, m, s) in &mut self.b.parts {
            let w = at.iter().find(|a| a.0 == *n).map(|a| a.1);
            let drop = |p: P| match w { Some(w) => f(w[0], w[1]), None => f(p[0], p[1]) };
            let rubber = *m == M::Rubber && w.is_some();
            s.bent(&|p| {
                let z = p[2] - drop(p);
                if !rubber || z > 0.05 { return [p[0], p[1], if z < 0.004 && p[2] > -0.001 { 0.004 } else { z }] }
                let press = 0.05 - z;
                let c = w.expect("a wheel")[0];
                [p[0] + (p[0] - c) * press * 5.5, p[1] + (p[1] - w.expect("a wheel")[1]) * press * 0.6, (0.05 - press * 0.45).max(0.002)]
            });
        }
        for k in &mut self.b.bones { k.at[2] -= f(k.at[0], k.at[1]) }
        for k in &mut self.b.points { k.at[2] -= f(k.at[0], k.at[1]) }
    }
    /// Laid over by degrees about y and x, and down on the floor again.
    fn lay(&mut self, over: f64, fore: f64) {
        let f = Frame::HERE.turn(1, over).turn(0, fore);
        let to = |p: P| f.of(p);
        self.moved(&|_, _| true, &to);
        let low = self.b.parts.iter().flat_map(|p| p.2.t.iter().flatten().map(|v| p.2.p[*v as usize][2])).fold(f64::MAX, f64::min);
        self.moved(&|_, _| true, &|p| [p[0], p[1], p[2] - low]);
    }
}

/// Where fire was, for the paint: (a place, how far it reached).
pub fn burnt(kind: &str) -> &'static [(P, f64)] {
    match kind {
        "car" => &[([0.2, -1.7, 0.8], 1.25)],
        "pickup" => &[([0.1, -2.0, 1.0], 1.35), ([0., 1.9, 0.8], 0.9)],
        "truck" => &[([0.6, -3.4, 1.5], 1.7), ([0.2, 3.0, 2.0], 1.3)],
        "armoured" => &[([0., -0.2, 2.2], 1.6), ([0.9, 2.4, 1.6], 1.3)],
        "motorbike" => &[([0., 0.0, 0.55], 0.55)],
        "ship" => &[([-3.0, -5.0, 6.8], 3.6), ([2.0, 8.0, 7.5], 3.0)],
        "hovercraft" => &[([-0.5, 1.9, 1.3], 1.7), ([0.9, 3.0, 1.9], 0.9)],
        "spaceship" => &[([1.6, 2.6, 1.4], 1.9), ([-0.6, -3.8, 1.7], 1.0)],
        _ => &[],
    }
}

pub fn wreck(b: &mut Rig, kind: &str, seed: u64) {
    let mut w = Wreck { b, seed };
    match kind {
        "car" => {
            w.hit(&[Blow([0.62, -2.05, 0.62], 1.25, [-0.16, 0.40, 0.02]), Blow([-0.98, 0.35, 0.62], 0.62, [0.17, 0.03, 0.]), Blow([0.25, 0.25, 1.45], 0.75, [0., 0., -0.13]), Blow([-0.55, 2.0, 0.70], 0.55, [0.05, -0.14, 0.])]);
            w.swing("bonnet", -13.);
            w.swing("door_front_l", -47.);
            w.swing("tailgate", 9.);
            w.gone("wheel_rear_l", None);
            w.glass(-0.12);
            w.sink("wheel", &|x, y| 0.085 + 0.035 * x + if y > 0. { 0.022 * y * (1. + x) } else { 0. });
        }
        "pickup" => {
            w.hit(&[Blow([-0.5, -2.55, 0.85], 1.3, [0.12, 0.42, -0.03]), Blow([0.95, 1.6, 0.85], 0.70, [-0.17, 0., 0.03]), Blow([-0.2, 0.1, 1.78], 0.8, [0., 0., -0.14]), Blow([-0.95, -0.4, 0.8], 0.6, [0.13, 0., 0.])]);
            w.swing("bonnet", -20.);
            w.swing("door_rear_l", -55.);
            w.swing("tailgate", -96.);
            w.gone("wheel_front_r", None);
            w.glass(-0.12);
            w.sink("wheel", &|x, y| 0.085 - 0.04 * x + if y < 0. { -0.018 * y * (1. - x) } else { 0. });
        }
        "truck" => {
            w.hit(&[Blow([0.75, -3.65, 1.25], 1.35, [-0.14, 0.42, 0.04]), Blow([-1.2, 1.2, 2.3], 1.5, [0.26, 0., 0.]), Blow([1.25, 2.6, 1.7], 1.0, [-0.20, 0., 0.05]), Blow([-0.3, -2.7, 2.95], 0.9, [0., 0., -0.14])]);
            w.hole(&[M::Second, M::Paint], [-1.25, 0.9, 2.5], 0.42);
            w.swing("door_l", -38.);
            w.swing("cargo_door_l", 74.);
            w.gone("wheel_front_r", None);
            w.glass(-0.10);
            w.sink("wheel", &|x, y| 0.10 - 0.035 * x + if y < 0. { -0.016 * y * (1. - 0.6 * x) } else { 0. });
        }
        "armoured" => {
            w.hit(&[Blow([1.35, 0.6, 1.3], 0.9, [-0.18, 0., 0.02]), Blow([-0.7, -3.0, 1.25], 0.9, [0.05, 0.20, 0.03]), Blow([0.7, 0.2, 2.3], 0.6, [-0.10, 0.03, -0.03])]);
            w.hole(&[M::Paint], [1.40, 0.75, 1.40], 0.42);
            w.hole(&[M::Paint], [0.95, 0.3, 2.35], 0.17);
            w.hole(&[M::Paint, M::Steel], [1.30, 2.75, 1.25], 0.30);
            w.gone("wheel_middle_r", Some(M::Rubber));
            w.gone("wheel_rear_l", Some(M::Rubber));
            w.swing("turret", 34.);
            w.turn("turret", [0.4, 1., 0.], 7.);
            w.swing("gun", 9.);
            w.swing("hatch_commander", 105.);
            w.swing("hatch_driver", 118.);
            w.swing("ramp", -112.);
            w.gone("wheel_front_l", None);
            w.sink("wheel", &|x, y| 0.11 + if y < 0. { -0.03 * y * (1. + 0.45 * x) } else { 0. });
        }
        "motorbike" => {
            w.hit(&[Blow([0.10, -0.95, 0.45], 0.55, [-0.09, 0.16, 0.]), Blow([0.16, -0.18, 0.82], 0.24, [-0.055, 0., -0.01]), Blow([-0.12, 0.85, 0.70], 0.32, [0.06, -0.06, -0.05])]);
            w.hit(&[Blow([0., -0.78, 0.33], 0.40, [0.07, 0.10, 0.]), Blow([0.30, -0.5, 1.02], 0.30, [-0.05, 0.12, -0.06])]);
            w.swing("fork", 27.);
            w.gone("chassis", Some(M::Seat));
            w.gone("wheel_rear", Some(M::Rubber));
            w.hole(&[M::Paint], [0., 0.86, 0.72], 0.17);
            w.hole(&[M::Lamp], [0., -0.72, 0.85], 0.2);
            w.glass(-0.3);
            w.sink("wheel", &|_, _| 0.045);
        }
        "rowboat" => {
            let skin = [M::Paint, M::Second, M::Wood];
            w.hole(&skin, [0.60, -0.55, 0.30], 0.21);
            w.hole(&skin, [-0.50, 0.95, 0.22], 0.17);
            w.hole(&skin, [0.42, -1.25, 0.52], 0.13);
            w.hole(&[M::Deck], [0.16, -0.62, 0.35], 0.13);
            w.gone("oar_r", None);
            w.gone("rowlock_r", None);
            w.turn("oar_l", [0., 0., 1.], -52.);
            w.swing("rudder", 31.);
            w.lay(11., 0.);
        }
        "ship" => {
            super::ship::liner(w.b);
            let skin = [M::Paint, M::Second, M::Wood, M::Trim];
            for (y, z, r) in [(-5.4, 4.7, 1.25), (1.6, 2.6, 0.95), (6.6, 5.4, 0.80), (-1.4, 6.2, 0.65)] { let h = super::ship::hull(); let x = h.reach(y, z); w.hole(&skin, [x, y, z], r); w.hole(&skin, [-h.reach(y + 1.3, z - 0.5), y + 1.3, z - 0.5], r * 0.8) }
            // The mainmast is gone above its first yard's head, and with it all that hung there.
            let seed = w.seed;
            for (n, m, s) in &mut w.b.parts {
                let high = n == "yard_main_topgallant" || n == "yard_main_top" || n == "jib_3" || n == "yard_fore_topgallant";
                if high { *s = Shell::default(); continue }
                if n == "hull" { keep(s, &|p| !(p[2] > 20.4 + 0.5 * noise(p, 0.3, seed) && p[1] > -3. && p[1] < 4.) && !(*m == M::Rope && p[2] > 17. && p[1] > -6.5 && p[1] < 7.) && !(p[2] > 24.4 + 0.3 * noise(p, 0.3, seed) && p[1] < -5.)) }
                if *m == M::Sail {
                    finer(s, 0.34, &|_| true);
                    let (lo, hi) = s.t.iter().flatten().map(|v| s.p[*v as usize][2]).fold((f64::MAX, f64::MIN), |a, z| (a.0.min(z), a.1.max(z)));
                    keep(s, &|p| { let t = (p[2] - lo) / (hi - lo); let q = [p[0], p[1] * 0.15, p[2] * 0.42]; rags(q, 1.15, seed + 77) + 0.55 < 0.35 + 1.15 * t.powf(0.8) });
                }
            }
            w.turn("yard_main_lower", [0., 1., 0.], 17.);
            w.turn("yard_mizzen_top", [0., 1., 0.], -12.);
            w.swing("spanker", 24.);
            w.swing("rudder", 22.);
            w.lay(8., -1.5);
        }
        "hovercraft" => {
            w.hit(&[Blow([-1.0, -2.6, 1.9], 1.0, [0.12, 0.26, -0.04]), Blow([1.7, 3.0, 2.3], 0.75, [-0.20, 0.03, -0.03]), Blow([1.3, 0.2, 1.7], 0.7, [-0.14, 0., 0.])]);
            // The air is out of it: it lies on its hull with the skirt in folds about it.
            let seed = w.seed;
            let down = 0.50;
            for (n, m, s) in &mut w.b.parts {
                if n == "hull" && *m == M::Rubber {
                    s.bent(&|p| { if p[2] > 0.90 { return [p[0], p[1], p[2] - down] } let t = p[2] / 0.89; let k = (std::f64::consts::PI * t).sin(); let r = p[0].hypot(p[1]).max(1e-6); let o = 0.10 * (1. - t) + 0.05 * k * noise(p, 0.45, seed) + 0.035 * k * noise([p[0], p[1], p[2] * 2.], 0.16, seed + 3); [p[0] + p[0] / r * o, p[1] + p[1] / r * o, (p[2] - down * t.powf(1.5) - 0.10 * k * (1. + 0.5 * noise(p, 0.6, seed + 1))).max(0.004)] });
                } else { s.bent(&|p| [p[0], p[1], p[2] - down]) }
            }
            for k in &mut w.b.bones { k.at[2] -= down }
            for k in &mut w.b.points { k.at[2] -= down }
            w.hole(&[M::Rubber], [1.9, -1.2, 0.18], 0.30);
            w.hole(&[M::Rubber], [-1.95, 1.4, 0.15], 0.24);
            for (n, d) in [("vane_1_l", 28.), ("vane_2_l", -17.), ("vane_3_l", 40.), ("vane_2_r", 12.)] { w.swing(n, d) }
            w.turn("radar", [0., 1., 0.], 21.);
            w.glass(-0.10);
        }
        "spaceship" => {
            w.hit(&[Blow([-0.3, -5.6, 1.7], 0.95, [0.16, 0.20, 0.08]), Blow([1.7, 4.4, 3.6], 0.8, [-0.26, 0.05, -0.12]), Blow([4.4, 3.0, 1.65], 1.1, [-0.06, 0.05, 0.34]), Blow([1.9, 1.0, 2.2], 0.55, [-0.10, 0., -0.12])]);
            let skin = [M::Paint, M::Second];
            for (p, r) in [([0.75, -3.2, 2.0], 0.26), ([-0.8, 0.4, 2.3], 0.34), ([2.0, 1.6, 2.25], 0.30), ([3.1, 1.9, 1.85], 0.36), ([-3.4, 2.4, 1.8], 0.42), ([-1.1, 3.6, 2.9], 0.22)] { w.hole(&skin, p, r) }
            // One wing is off short of its tip.
            let seed = w.seed;
            for (n, _, s) in &mut w.b.parts { if n == "hull" || n == "flap_r" { finer(s, 0.16, &|p| (p[0] + 4.05).abs() < 0.5); keep(s, &|p| p[0] > -4.05 + 0.22 * rags(p, 0.5, seed)) } }
            w.swing("canopy", -34.);
            w.glass(-0.05);
            w.swing("flap_l", 24.);
            w.swing("nozzle_l", -9.);
            w.gone("gear_l", None);
            w.swing("gear_door_l", -30.);
            w.lay(12.5, 0.);
        }
        _ => {}
    }
}
