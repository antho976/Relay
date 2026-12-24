//! Veins: small trees that wander over the skin toward the body's middle, as they do on a hand.

use super::ground::{Foot, Ground};
use super::marks::{chance, ease, flat, smooth, wave, Line, Stroke};
use super::places::{back_of_hand, Where};
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};

/// One tree: where it begins, which way, and how long, wide and tall in metres.
struct Tree {
    way: V3,
    long: f32,
    wide: f32,
    deep: f32,
    seed: u32,
    /// How often it may still fork.
    forks: u32,
    /// How many strokes there were before its tree began: those it runs into.
    before: usize,
}

impl Tree {
    fn grow(&self, g: &Ground, from: Foot, out: &mut Vec<Stroke>) {
        let step = 0.0045 * g.s;
        let (mut at, mut d) = (from, flat(self.way, from.up));
        let mut line = vec![at.at];
        let n = (self.long / step) as u32;
        let mut wait = 5 + (chance(self.seed, 1) * 5.) as u32;
        let mut turn = 0f32;
        for k in 0..n {
            let own = |j: u32| chance(self.seed, 16 + k * 4 + j) - 0.5;
            // Toward where the limb goes, never straight.
            turn = turn * 0.55 + own(0) * 0.50;
            let home = self.home(g, &at, d);
            d = unit(add(mul(add(mul(d, turn.cos()), mul(cross(at.up, d), turn.sin())), 0.74), add(mul(home, 0.17), mul(flat(self.way, at.up), 0.09))));
            let Some(next) = g.step(&at, d, step) else { break };
            d = flat(d, next.up);
            at = next;
            line.push(at.at);
            // Never round into itself.
            if line.len() > 9 && line[..line.len() - 9].iter().any(|p| { let v = sub(*p, at.at); dot(v, v) < (0.006 * g.s).powi(2) }) { break }
            // Where it meets another it runs into it.
            if k > 3 && out[..self.before].iter().any(|s| s.line == Line::Vein && s.at.iter().any(|p| { let v = sub(*p, at.at); dot(v, v) < (0.0042 * g.s).powi(2) })) { break }
            if wait > 0 { wait -= 1 } else if self.forks > 0 && k + 4 < n {
                wait = 6 + (chance(self.seed, 900 + k) * 9.) as u32;
                let side = (if own(1) > 0. { 1. } else { -1. }) * (0.55 + 0.5 * (own(2) + 0.5));
                let way = add(mul(d, side.cos()), mul(cross(at.up, d), side.sin()));
                Tree { way, long: self.long * (0.30 + 0.35 * (own(3) + 0.5)), wide: self.wide * 0.72, deep: self.deep * 0.72, seed: self.seed.wrapping_mul(33).wrapping_add(k + 1), forks: self.forks - 1, before: self.before }.grow(g, at, out);
            }
        }
        if line.len() < 4 { return }
        let line = smooth(&line, 2);
        let mut s = Stroke::new(Line::Vein, line, self.wide, self.deep, self.seed);
        // It lies nearer the skin here than there, and goes under it for a while.
        let n = s.deep.len();
        for (k, d) in s.deep.iter_mut().enumerate() { *d *= ease(0.62 + 0.75 * wave(k as f32 * 24. / n.max(24) as f32 / 4.5 + 7., self.seed ^ 0x2f)) }
        out.push(s);
    }

    /// Up the limb, toward the body, if that is somewhat the way it goes already.
    fn home(&self, g: &Ground, f: &Foot, d: V3) -> V3 {
        let hang = g.hang(f);
        let Some(b) = hang.iter().max_by(|a, b| a.1.total_cmp(&b.1)).and_then(|(n, _)| g.bone(n)) else { return d };
        let up = flat(mul(b.axis, -1.), f.up);
        if dot(up, d) > -0.2 { up } else { mul(up, -1.) }
    }
}

/// Those a body has: over the backs of the hands and up the forearms, on the feet, and with much a few on the calves and arms.
pub fn usual(g: &Ground, much: f32, seed: u32, out: &mut Vec<Stroke>) {
    let mm = 1e-3 * g.s;
    for (k, s) in ["l", "r"].into_iter().enumerate() {
        let get = |n: &str| g.bone(&format!("{n}_{s}")).map(|b| b.at);
        let seed = seed.wrapping_mul(61).wrapping_add(k as u32 * 7001);
        if let (Some(back), Some(h)) = (back_of_hand(g, s), get("hand")) {
            for (i, (a, b)) in [("index_01", "middle_01"), ("middle_01", "ring_01"), ("ring_01", "pinky_01")].into_iter().enumerate() {
                let (Some(a), Some(b)) = (get(a), get(b)) else { continue };
                let from = mul(add(a, b), 0.5);
                let Some(f) = g.out(from, back, 0.05 * g.s) else { continue };
                Tree { way: sub(h, from), long: (0.13 + 0.10 * chance(seed, i as u32)) * g.s, wide: (1.7 + 0.5 * much) * mm, deep: (0.10 + 0.95 * much) * mm, seed: seed + i as u32 * 13, forks: 2, before: out.len() }.grow(g, f, out);
            }
            if let Some(b) = g.bone(&format!("lowerarm_{s}")) {
                for (i, deg) in [10f32, 75., 160.].into_iter().enumerate() {
                    let side = flat([0., -1., 0.], b.axis);
                    let (sn, c) = (deg + 30. * chance(seed, 40 + i as u32)).to_radians().sin_cos();
                    let way = add(mul(side, c), mul(cross(b.axis, side), sn));
                    let Some(f) = g.out(super::ground::along(b, 0.86), way, 0.1 * g.s) else { continue };
                    Tree { way: mul(b.axis, -1.), long: 0.30 * g.s, wide: (1.8 + 0.7 * much) * mm, deep: (0.05 + 0.9 * much) * mm, seed: seed + 100 + i as u32 * 17, forks: 3, before: out.len() }.grow(g, f, out);
                }
            }
        }
        if let (Some(ball), Some(foot)) = (get("ball"), get("foot")) {
            for i in 0..3u32 {
                let from = add(ball, [(i as f32 - 1.) * 0.02 * g.s, 0.01, 0.]);
                let Some(f) = g.out(from, [0., 0., 1.], 0.12 * g.s) else { continue };
                Tree { way: sub(foot, ball), long: 0.16 * g.s, wide: (1.3 + 0.5 * much) * mm, deep: (0.08 + 0.85 * much) * mm, seed: seed + 300 + i * 19, forks: 2, before: out.len() }.grow(g, f, out);
            }
        }
        if much > 0.45 {
            for (i, (bone, t, deg)) in [("calf", 0.75, 60f32), ("calf", 0.55, 150.), ("upperarm", 0.9, 0.)].into_iter().enumerate() {
                let Some(b) = g.bone(&format!("{bone}_{s}")) else { continue };
                let front = flat([0., -1., 0.], b.axis);
                let (sn, c) = deg.to_radians().sin_cos();
                let Some(f) = g.out(super::ground::along(b, t), add(mul(front, c), mul(cross(b.axis, front), sn)), 0.2 * g.s) else { continue };
                Tree { way: mul(b.axis, -1.), long: 0.2 * g.s, wide: 2. * mm, deep: 0.9 * (much - 0.3) * mm, seed: seed + 500 + i as u32 * 23, forks: 3, before: out.len() }.grow(g, f, out);
            }
        }
    }
}

/// Some at a place, as many as it has room for.
pub fn at(g: &Ground, at: &Where, much: f32, long: Option<f32>, wide: Option<f32>, seed: u32, out: &mut Vec<Stroke>) {
    let mm = 1e-3 * g.s;
    let long = long.unwrap_or(match at { Where::Round { r, .. } => r * 1.3, _ => 0.22 * g.s });
    let wide = wide.map_or((1.3 + 0.7 * much) * mm, |w| w / 2.);
    let mut from: Vec<Foot> = Vec::new();
    // Spread out, so that they branch over the place rather than tangle in it.
    for k in 0..60_000u32 {
        if from.len() >= 40 { break }
        let f = match at {
            Where::Round { at, up, r, .. } => {
                let a = flat(if up[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }, *up);
                let (t, o) = (chance(seed, k * 2) * std::f32::consts::TAU, chance(seed, k * 2 + 1).sqrt() * r * 0.8);
                let Some(f) = g.near(add(*at, add(mul(a, o * t.cos()), mul(cross(*up, a), o * t.sin()))), *r) else { continue };
                f
            }
            Where::Word(_) => g.any(seed, k),
        };
        if at.on(g, &f, &g.hang(&f)) < 0.5 || from.iter().any(|o| { let d = sub(o.at, f.at); dot(d, d) < (0.45 * long).powi(2) }) { if k > 6000 && from.len() > 2 { break } continue }
        from.push(f);
    }
    for (i, f) in from.into_iter().enumerate() {
        let seed = seed.wrapping_mul(17).wrapping_add(i as u32 * 31);
        let a = g.across(&f);
        let turn = (chance(seed, 3) - 0.5) * 0.8;
        let up = cross(f.up, a);
        let way = add(mul(up, turn.cos()), mul(a, turn.sin()));
        Tree { way, long: long * (0.7 + 0.6 * chance(seed, 4)), wide, deep: (0.15 + 1.1 * much) * mm * (wide / (1.6 * mm)).min(3.), seed, forks: 3, before: out.len() }.grow(g, f, out);
    }
}
