//! A beast's hair as strands. Its own field says where it grows, how long it is, how far it stands off
//! and which way it lies ([`Hide::hair`]); its mane, its forelock and its tail's hair hang ([`Hide::hangs`]).
//! Nothing here knows one kind of beast from another.

use super::comb::{even, Combing, Guide};
use super::head::Seed;
use super::style::{Comb, Style};
use super::{chance, drift, ease, luck, GroomRecipe};
use crate::rig::beast::build::BeastRecipe;
use crate::rig::beast::coat::Hide;
use crate::rig::{hang_on, Figure, Hang};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};

pub struct Coat {
    pub hide: Hide,
    /// The hair that hangs, not what lies.
    pub long: bool,
    /// How long it was asked to be, times its own.
    times: f32,
    /// The bones of its tail, from its root on, each with where it is.
    tail: Vec<(u16, V3)>,
}

impl Coat {
    /// The hair of a beast, where a call asks for that: `groom("fur")` or `groom("mane")` on nothing else.
    pub fn of(r: &GroomRecipe, beast: Option<&BeastRecipe>, f: &Figure) -> Result<Option<Coat>, String> {
        let long = r.kind == "mane";
        if r.on.is_some() || !r.lines.is_empty() || !(long || r.kind == "fur") { return Ok(None) }
        let Some(b) = beast else { return if long { Err("a mane grows on a beast(); on anything else draw it: lines=[[..]]".into()) } else { Ok(None) } };
        let hide = Hide::new(b)?;
        if hide.plan.skull.ear_size[0] <= 0. { return Err(format!("a {} has scales, no fur", b.kind)) }
        if long && hide.plan.mane <= 0. && hide.plan.brush.is_empty() { return Err(format!("a {} has no mane, nor a tail of long hair: its fur is groom(\"fur\")", b.kind)) }
        let own = if long { hide.plan.mane.max(0.2) } else { hide.plan.coat.iter().map(|c| c.2).fold(0.01, f32::max) * 1.9 } * hide.size;
        let times = r.metres[0].map_or(1., |m| (m as f32 / own).clamp(0.05, 8.));
        let g = crate::rig::globals(&f.joints, &f.rest());
        let tail = (0..f.joints.len()).filter(|j| f.joints[*j].name.starts_with("tail_")).map(|j| (j as u16, g[j].t)).collect();
        Ok(Some(Coat { hide, long, times, tail }))
    }

    /// The length of its centimetre: a horse's hair is no thicker than a wolf's, but all else goes by its size.
    pub fn cm(&self) -> f32 { 0.0125 * self.hide.size }

    pub fn style(&self, s: Style) -> Style {
        let s = Style { comb: Comb::Down, apart: 0.86, wave: [0., 5.], cut: 99., ..s };
        if self.long {
            return Style { long: 24., points: 22, clump: [0.40, 0.62], from: 0.12, loose: 0.55, wave: [0.25, 11.], untidy: 0.8, frizz: 0.10, fly: 0.05, stray: 0.9, layers: 0.45, strands: if s.strands > 0 { s.strands } else { 60_000 }, wide: s.wide.max(56.), locks: [340, 8], ..s };
        }
        // As many on a bear as on a wolf, so thicker: they are to cover it.
        Style { long: 2.6, points: 9, clump: [0.16, 0.50], from: 0.26, spike: 0.40, loose: 0.24, frizz: 0.05, fly: 0.05, stray: 0.26, layers: 0.50, strands: if s.strands > 0 { s.strands } else { 360_000 }, wide: s.wide * 1.55 * (self.hide.size / 0.8).clamp(0.6, 1.8), locks: [7000, 5], ..s }
    }

    /// How much grows at a place, 0 to 1: nothing on the nose, the lips, the rims of the eyes and the soles.
    pub fn much(&self, p: V3) -> f32 {
        if self.long { return self.hide.hangs(p).map_or(0., |l| l.much) }
        let bare = self.hide.bare(p);
        // Short hair stands closer, to cover what is under it; and a ruff is no thinner than a flank, or its skin is seen as a second outline.
        let long = self.hide.long(p) / self.hide.size;
        (1. - bare) * self.close(p) * (1. + 0.9 * self.hide.tuft(mul(p, 1. / self.hide.size))) * (0.030 / long.max(0.006)).clamp(0.85, 1.6).powf(0.7) / 1.4
    }

    /// The same, wherever a corner of the skin's triangles is bare: those are wider than the rim of an eye, and hair is to go right up to it.
    pub fn about(&self, p: V3) -> f32 { if self.long { self.much(p) } else { self.close(p) / 1.4 } }

    /// Whether a root may stand there, for a number of its own from 0 to 1.
    pub fn stands(&self, p: V3, own: f32) -> bool { self.long || own * self.about(p) < self.much(p) * 0.63 }

    pub fn close(&self, p: V3) -> f32 { if self.long { 1. } else { self.hide.close(mul(p, 1. / self.hide.size)) } }

    pub fn guide(&self, c: &Combing, seed: &Seed, i: u32) -> Guide {
        let path = if self.long { self.hung(c, seed, i) } else { self.laid(c, seed, i) };
        let mut g = Guide::default();
        c.stand(&mut g, even(&path, c.s.points));
        g
    }

    pub fn all(&self, c: &Combing, seeds: &[Seed]) -> Vec<Guide> {
        seeds.par_iter().enumerate().map(|(i, s)| self.guide(c, s, i as u32)).collect()
    }

    /// A hair of the coat: out of the skin, over it and along it, its tip as high as the coat is thick.
    fn laid(&self, c: &Combing, seed: &Seed, i: u32) -> Vec<V3> {
        const N: usize = 9;
        let own = self.hide.hair(seed.at, seed.up);
        // A coat hangs in locks: large ones where it is long, small on the flank, none on a face. All the hair of one goes its way,
        // toward its middle line and to one point, and it lies over or under the next one.
        let much = ease((own.thick / self.hide.size - 0.012) / 0.022);
        let lock = if much > 0. { Some(Lock::of(seed.at, self.hide.size * if own.thick > 0.026 * self.hide.size { 0.058 } else { 0.030 }, c.r.seed)) } else { None };
        let (over, side) = lock.as_ref().map_or((1., [0.; 3]), |l| (1. + much * (0.22 * l.turn[0] - 0.28 * l.edge * l.edge), mul(l.turn, 0.16 * much)));
        let (long, high) = (own.long * self.times * (1. + 0.18 * chance(c.r.seed, i, 7)), own.thick * self.times.sqrt() * over * (0.85 + (0.45 - 0.20 * much) * chance(c.r.seed, i, 8)).max(0.3));
        // Neighbours part from each other as the coat does where it is long.
        let stray = mul(drift(mul(seed.at, 1. / (4.5 * c.cm)), c.r.seed + 3), 0.12 + 0.40 * ease(own.thick / (0.05 * self.hide.size)));
        let stray = add(mul(stray, 1. - 0.4 * much), side);
        // A coat as long as a lion's about its neck is too heavy to lie: it stands out from the skin, then falls.
        let heavy = ease((own.thick / self.hide.size - 0.074) / 0.034);
        let long = long * (1. + 0.45 * heavy);
        let step = long / N as f32;
        let mut p = seed.at;
        let mut path = vec![p];
        // What fills an ear leaves its edge and stands across the hollow, whose skin falls away under it.
        let tuft = self.hide.tuft(mul(seed.at, 1. / self.hide.size));
        if tuft > 0.12 {
            let face = self.hide.head.ear_axes()[2];
            let face = [if p[0] < 0. { -face[0] } else { face[0] }, face[1], face[2]];
            let to = unit(add(self.hide.way(mul(p, 1. / self.hide.size), seed.up), mul(stray, 1.4)));
            for k in 1..=N {
                let t = k as f32 / N as f32;
                p = add(p, mul(unit(add(to, mul(face, 0.85 - 0.95 * t))), step));
                path.push(p);
            }
            return path;
        }
        for k in 1..=N {
            let u = c.land.under(p);
            let way = if self.r_way(c) != [0.; 3] { self.r_way(c) } else { self.hide.way(mul(p, 1. / self.hide.size), u.up) };
            let t = k as f32 / N as f32;
            let way = add(add(way, stray), [0., 0., -1.25 * heavy * t]);
            // Drawn in from the lock's two sides, the more the nearer the tip.
            let way = lock.as_ref().map_or(way, |l| {
                let along = unit(way);
                let off = sub(l.at, p);
                let off = sub(off, mul(along, dot(off, along)));
                add(way, mul(off, much * 0.8 * t.sqrt() / l.wide))
            });
            let way = unit(sub(way, mul(u.up, dot(way, u.up))));
            p = add(p, mul(way, step));
            let u = c.land.under(p);
            let t = k as f32 / N as f32;
            let to = high * lerp([t.powf(0.75), 0., 0.], [1.30 * t.powf(0.45) * (1. - 0.30 * t), 0., 0.], heavy)[0];
            p = add(p, mul(u.up, (to - u.d).clamp(-step, step * 1.4)));
            // What grows by the edge of a sole lies on the floor.
            p[2] = p[2].max(0.08 * c.cm);
            path.push(p);
        }
        path
    }

    fn r_way(&self, c: &Combing) -> V3 { c.r.way.map(|x| x as f32) }

    /// A hair of a mane or a tail: it leaves the skin and falls, over what is under it.
    fn hung(&self, c: &Combing, seed: &Seed, i: u32) -> Vec<V3> {
        const N: usize = 44;
        let Some(own) = self.hide.hangs(seed.at) else { return vec![seed.at; 2] };
        let r = |k: u32| luck(c.r.seed, i, k);
        let long = own.long * self.times * (0.72 + 0.42 * r(3));
        let step = long / N as f32;
        let near = drift(mul(seed.at, 1. / (5. * c.cm)), c.r.seed + 4);
        let wind = mul(c.r.wind.map(|x| x as f32), 0.09);
        let (mut p, mut d) = (seed.at, unit(add(own.first, mul(near, 0.25))));
        let mut path = vec![p];
        for k in 1..=N {
            let t = k as f32 / N as f32;
            let to = unit(add(add(self.hide.falls(p, &own), wind), mul(near, 0.16)));
            // It bends as far as it is stiff: hardly at its root.
            d = unit(lerp(d, to, 1. - (-step / (own.stiff * (0.8 + 0.5 * r(5)))).exp()));
            p = add(p, mul(d, step));
            let u = c.land.under(p);
            let gap = own.gap * (0.15 + 0.85 * r(4)) * ease(t * 5.);
            if u.d < gap {
                p = add(p, mul(u.up, gap - u.d));
                d = unit(sub(d, mul(u.up, dot(d, u.up).min(0.))));
            }
            path.push(p);
        }
        path
    }

    /// What a point of its hair hangs on: long hair of a tail on that, each place on the bones beside it.
    pub fn hang(&self, p: V3, root: V3, own: Hang) -> Hang {
        if !self.long || self.tail.len() < 2 || !self.hide.hangs(root).is_some_and(|l| l.tail) { return own }
        let mut best = (f32::MAX, 0, 0.);
        for (i, w) in self.tail.windows(2).enumerate() {
            let (d, e) = (sub(w[1].1, w[0].1), sub(p, w[0].1));
            let t = (dot(e, d) / dot(d, d).max(1e-9)).clamp(0., 1.);
            let far = len(sub(e, mul(d, t)));
            if far < best.0 { best = (far, i, t) }
        }
        let (_, i, t) = best;
        // A bone holds what is on from it, and shares it with the one before round its own joint.
        let k = ease(0.5 - t) ;
        if i == 0 { return hang_on(vec![(self.tail[0].0, 1.)], 4) }
        hang_on(vec![(self.tail[i].0, 1. - 0.5 * k), (self.tail[i - 1].0, 0.5 * k)], 4)
    }
}

/// How much the hairs of a kind are banded, a pale root and a dark tip: a wolf's wholly, a bear's a little, a horse's not at all.
pub fn banded(kind: &str) -> f32 {
    match kind { "wolf" | "boar" => 0.8, "rat" | "deer" => 0.5, "bear" | "dog" | "cat" => 0.35, "lion" => 0.25, _ => 0. }
}

/// The lock of a coat a hair is of: where its middle is, how wide it is, how far from that toward its edge the hair stands, and how
/// the whole of it is turned.
struct Lock { at: V3, wide: f32, edge: f32, turn: V3 }

impl Lock {
    fn of(p: V3, wide: f32, seed: u32) -> Lock {
        let q = mul(p, 1. / wide);
        let base = q.map(|x| x.floor() as i32);
        let mut best = (f32::MAX, f32::MAX, q, 0u32);
        for i in 0..27i32 {
            let c: [i32; 3] = [base[0] + i % 3 - 1, base[1] + i / 3 % 3 - 1, base[2] + i / 9 - 1];
            let id = (c[0].wrapping_mul(73_856_093) ^ c[1].wrapping_mul(19_349_663) ^ c[2].wrapping_mul(83_492_791)) as u32;
            let at: V3 = std::array::from_fn(|k| c[k] as f32 + luck(seed, id, k as u32));
            let d = len(sub(at, q));
            if d < best.0 { best = (d, best.0, at, id) } else if d < best.1 { best.1 = d }
        }
        let (a, b, at, id) = best;
        Lock { at: mul(at, wide), wide, edge: (2. * a / (a + b).max(1e-4)).clamp(0., 1.), turn: std::array::from_fn(|k| 2. * luck(seed, id, 7 + k as u32) - 1.) }
    }
}
