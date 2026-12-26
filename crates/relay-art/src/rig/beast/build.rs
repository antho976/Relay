//! What a beast is told to be: its kind, and how far each part of it is from that kind's usual.
//! `kinds.rs` has the kinds; here the sliders change one, and its bones follow.

use super::kinds::{Foot, Kind, Skull, Stands, KINDS};
use super::wing::Wing;
use crate::rig::skeleton::Bone;
use relay_mesh::math::V3;
use serde::Serialize;

/// Its sliders, with what each may be. Those from 0 to 1 have their usual at a half.
pub const BODY: [(&str, f64, f64); 13] = [
    ("bulk", 0., 1.), ("muscle", 0., 1.), ("age", 0., 1.), ("legs", 0.6, 1.5), ("neck", 0.6, 1.6), ("head", 0.6, 1.6), ("muzzle", 0.6, 1.5), ("ears", 0.4, 2.), ("tail", 0.3, 2.), ("claws", 0., 2.5), ("fur", 0., 2.), ("horns", 0., 2.5), ("wings", 0., 2.),
];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct BeastRecipe {
    pub kind: String,
    /// At the withers, in metres.
    pub height: f64,
    pub bulk: f64,
    pub muscle: f64,
    /// 0 is young, 1 old.
    pub age: f64,
    pub legs: f64,
    pub neck: f64,
    pub head: f64,
    pub muzzle: f64,
    pub ears: f64,
    pub tail: f64,
    pub claws: f64,
    pub fur: f64,
    pub horns: f64,
    pub wings: f64,
    pub tris: u32,
    pub seed: u32,
    pub shapes: Vec<String>,
    /// Its fur is grown as strands (`groom()`): it has no locks of solid mesh.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub strands: bool,
    /// Those locks were asked for, and stay when it is painted.
    #[serde(skip)]
    pub solid: bool,
}

impl BeastRecipe {
    /// Whether it has hair that hangs: a mane, a tail of long hair.
    pub fn has_mane(&self) -> bool {
        super::kinds::KINDS.iter().find(|k| k.name == self.kind).is_some_and(|k| self.fur > 0. && (k.mane > 0. || k.brush > 0.))
    }

    /// Whether hair grows on it as strands once it is painted: on all but what has scales, and what was asked to keep locks of mesh.
    pub fn furred(&self) -> bool {
        self.fur > 0. && !self.solid && super::kinds::KINDS.iter().any(|k| k.name == self.kind && k.skull.ear_size[0] > 0.)
    }

    /// Whether it has wings.
    pub fn winged(&self) -> bool {
        self.wings > 0. && super::kinds::KINDS.iter().any(|k| k.name == self.kind && k.wing.is_some())
    }

    pub fn of(kind: &str) -> Option<BeastRecipe> {
        let k = KINDS.iter().find(|k| k.name == kind)?;
        Some(BeastRecipe { kind: kind.into(), height: k.height, bulk: 0.5, muscle: 0.5, age: 0.4, legs: 1., neck: 1., head: 1., muzzle: 1., ears: 1., tail: 1., claws: 1., fur: 1., horns: 1., wings: 1., tris: 36_000, seed: 1, shapes: Vec::new(), strands: false, solid: false })
    }

    pub fn bones(&self) -> Result<Vec<Bone>, String> {
        let p = self.plan()?;
        Ok(p.bones().into_iter().map(|(n, up, at)| (n, up, at.map(|x| x * self.height as f32))).collect())
    }

    /// The kind with the sliders on it.
    pub fn plan(&self) -> Result<Plan, String> {
        let k = KINDS.iter().find(|k| k.name == self.kind).ok_or_else(|| format!("there is no beast {:?}", self.kind))?;
        Ok(Plan::new(k, self))
    }
}

/// The bones of an arm of one on two legs, each on the one before it.
pub const ARMS: [&str; 6] = ["", "clavicle_*", "upperarm_*", "lowerarm_*", "hand_*", "middle_01_*"];

/// A place in the side view: how far ahead, how high, how far out, in heights at the withers.
pub fn place(f: f32, z: f32, x: f32) -> V3 {
    [x, -f, z]
}

/// A beast's own measures, all in heights at its withers, facing -y.
#[derive(Debug, Clone)]
pub struct Plan {
    pub kind: &'static Kind,
    pub foot: Foot,
    pub back: Vec<(&'static str, [f32; 2])>,
    pub fore: Vec<[f32; 3]>,
    pub hind: Vec<[f32; 3]>,
    pub tail: Vec<[f32; 3]>,
    pub trunk: Vec<[f32; 6]>,
    pub neck: Vec<[f32; 4]>,
    pub fore_r: Vec<[f32; 5]>,
    pub hind_r: Vec<[f32; 5]>,
    pub straps: Vec<(Vec<[f32; 2]>, f32, f32)>,
    /// Fur: a middle, how far round it, how thick it stands.
    pub coat: Vec<(V3, f32, f32)>,
    /// Its hair is strands: the skin lies under a long coat, not on top of it.
    pub strands: bool,
    pub wing: Option<Wing>,
    /// How long the mane is, how far the tail's hair stands out round it, and where that goes on
    /// past the last bone of the tail.
    pub mane: f32,
    pub bushy: f32,
    pub brush: Vec<V3>,
    pub horns: f32,
    pub skull: Skull,
    /// The head's length.
    pub long: f32,
    pub muscle: f32,
    pub fat: f32,
    pub old: f32,
    pub young: f32,
    pub claws: f32,
    pub fur: f32,
    pub ears: f32,
    pub muzzle: f32,
}

/// Where a place on one kind's side is on another's: carried by the joints it is near.
fn laid(from: &Kind, on: &Kind, p: [f32; 2]) -> [f32; 2] {
    let side = |k: &Kind| -> Vec<[f32; 2]> {
        let spine = |n: &str| k.back.iter().find(|b| b.0 == n).map_or([0.; 2], |b| [b.1, b.2]);
        let mut all: Vec<[f32; 2]> = k.fore[..4].iter().chain(&k.hind[..3]).map(|j| [j[0], j[1]]).collect();
        all.extend(["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "head"].map(spine));
        all
    };
    let (mut sum, mut all) = ([0f32; 2], 0f32);
    for (a, b) in side(from).iter().zip(side(on)) {
        let w = 1. / ((p[0] - a[0]).powi(2) + (p[1] - a[1]).powi(2) + 1e-4).powf(1.5);
        (0..2).for_each(|i| sum[i] += w * (b[i] - a[i]));
        all += w;
    }
    [p[0] + sum[0] / all, p[1] + sum[1] / all]
}

impl Plan {
    fn new(k: &'static Kind, r: &BeastRecipe) -> Plan {
        let (old, young) = (((r.age as f32 - 0.6) / 0.4).clamp(0., 1.), ((0.35 - r.age as f32) / 0.35).clamp(0., 1.));
        let fat = (r.bulk as f32 - 0.5) * 2.;
        // The legs from the elbow down get longer or shorter, and all above goes up or down with them.
        let elbow = if k.stands == Stands::Four { k.fore[2][1] } else { k.hind[1][1] };
        let legs = r.legs as f32 * (1. + 0.10 * young);
        let up = |z: f32| if z < elbow { z * legs } else { z + elbow * (legs - 1.) };
        // Then the whole is as high at the withers as it was asked to be.
        let size = 1. / (1. + elbow * (legs - 1.));
        let two = |p: [f32; 2]| [p[0] * size, up(p[1]) * size];
        let three = |p: &[f32; 3]| [p[0] * size, up(p[1]) * size, p[2] * size];
        let mut back: Vec<(&'static str, [f32; 2])> = k.back.iter().map(|(n, f, z)| (*n, two([*f, *z]))).collect();
        let base = back.iter().find(|b| b.0 == "neck_01").map_or([0.; 2], |b| b.1);
        // A large head hangs clear of the chest only on a neck that is long enough.
        let neck = (r.neck as f32 * (1. - 0.12 * young)).max(0.5 * r.head as f32 * (1. + 0.14 * young));
        for b in back.iter_mut().filter(|b| b.0.starts_with("neck") || b.0 == "head") {
            b.1 = std::array::from_fn(|i| base[i] + (b.1[i] - base[i]) * neck);
        }
        let first = k.tail.first().map_or([0.; 3], |t| *t);
        let tail = k.tail.iter().map(|t| { let p = two([first[0] + (t[0] - first[0]) * r.tail as f32, first[1] + (t[1] - first[1]) * r.tail as f32]); [p[0], p[1], t[2] * size] }).collect();
        let tail: Vec<[f32; 3]> = tail;
        // A tail of hair falls from the dock's end to a little over the hocks, or to where it is asked to.
        let hair = (r.fur as f32).min(1.6) * size;
        let brush = match (tail.last(), k.brush > 0. && r.fur > 0.05) {
            (Some(t), true) => (1..=3).map(|i| place(t[0] - 0.012 * i as f32, t[1] - (k.brush * r.tail as f32 * hair).min(t[1] - 0.06) * i as f32 / 3., 0.)).collect(),
            _ => Vec::new(),
        };
        let lean = (-fat).max(0.);
        let heavy = fat.max(0.);
        let trunk = k.trunk.iter().map(|t| {
            let p = two([t[0], t[1]]);
            // A full belly hangs behind the ribs; a lean one is tucked up there.
            let belly = (1. - ((t[0] + 0.10) / 0.34).powi(2)).max(0.);
            [p[0], p[1], t[2] * size * (1. + 0.05 * fat), t[3] * size * (1. + 0.08 * fat + belly * (0.22 * heavy - 0.13 * lean)), t[4] * size * (1. + 0.17 * fat + 0.06 * belly * heavy), t[5]]
        }).collect();
        let round = 1. + 0.10 * fat + 0.06 * (r.muscle as f32 - 0.5);
        let limb = |t: &[f32; 5]| -> [f32; 5] {
            // Flesh is on the upper leg: what is below the wrist and the hock is bone.
            let flesh = ((2.1 - t[0]) / 1.6).clamp(0., 1.);
            let k = size * (1. + (round - 1.) * 1.6 * flesh + 0.05 * fat);
            [t[0], t[1] * k, t[2] * k, t[3] * k, t[4] * k]
        };
        Plan {
            kind: k, foot: k.foot, back, tail, trunk,
            fore: k.fore.iter().map(three).collect(), hind: k.hind.iter().map(three).collect(),
            neck: k.neck.iter().map(|n| [n[0], n[1] * size * round, n[2] * size * round, n[3] * size * (1. + 0.16 * fat)]).collect(),
            fore_r: k.fore_r.iter().map(limb).collect(), hind_r: k.hind_r.iter().map(limb).collect(),
            straps: k.straps.iter().map(|s| (s.line.iter().map(|p| two(*p)).collect(), s.wide * size, s.high * size)).chain(k.flesh.iter().flat_map(|o| o.straps.iter().map(|s| (s.line.iter().map(|p| two(laid(o, k, *p))).collect(), s.wide * size, s.high * size)))).collect(),
            coat: k.coat.iter().map(|c| { let p = two([c[0], c[1]]); (place(p[0], p[1], c[2] * size), c[3] * size, c[4] * size * r.fur as f32) }).collect(),
            strands: r.strands,
            wing: k.wing.filter(|_| r.wings > 0.).map(|w| {
                let g = |p: [f32; 3]| three(&p);
                Wing { root: g(w.root), elbow: g(w.elbow), wrist: g(w.wrist), tips: w.tips.map(g), flank: g(w.flank), thick: w.thick.map(|t| t * size) }.times(r.wings as f32)
            }),
            mane: k.mane * hair, bushy: k.bushy * hair.sqrt(), brush,
            horns: r.horns as f32,
            skull: k.skull, long: k.skull.long * size * r.head as f32 * (1. + 0.14 * young),
            muscle: (0.3 + 1.4 * r.muscle as f32) * (1. - 0.45 * heavy) * (1. - 0.6 * young) * (1. - 0.25 * old), fat, old, young,
            claws: r.claws as f32, fur: r.fur as f32, ears: r.ears as f32 * (1. + 0.15 * young), muzzle: r.muzzle as f32 * (1. - 0.18 * young),
        }
    }

    pub fn at(&self, n: &str) -> V3 {
        self.back.iter().find(|b| b.0 == n).map_or([0.; 3], |b| place(b.1[0], b.1[1], 0.))
    }

    /// Whether it goes on four legs.
    pub fn four(&self) -> bool { self.kind.stands == Stands::Four }

    /// Whether it has legs or arms before.
    pub fn arms(&self) -> bool { self.kind.stands != Stands::Wings }

    /// The bones, in heights: the names that every four-legged clip knows.
    pub fn bones(&self) -> Vec<Bone> {
        let mut out: Vec<Bone> = vec![("root".into(), None, [0.; 3])];
        let mut last = "root".to_string();
        for (n, p) in &self.back {
            out.push((n.to_string(), Some(last), place(p[0], p[1], 0.)));
            last = n.to_string();
        }
        let head = super::head::Head::new(self);
        out.push(("jaw".into(), Some("head".into()), head.hinge()));
        let spine = self.back.iter().rev().find(|b| b.0.starts_with("spine")).map_or("pelvis", |b| b.0);
        let mut pair = |n: &str, up: &str, p: V3| for (side, s) in [("l", 1.), ("r", -1.)] {
            out.push((n.replace('*', side), Some(up.replace('*', side)), [p[0] * s, p[1], p[2]]));
        };
        if self.skull.ear_size[0] > 0. { pair("ear_*", "head", head.ear_root()) }
        let of = |p: [f32; 3]| place(p[0], p[1], p[2]);
        // On two legs it has arms, by the names a person's go by, or wings alone.
        match self.kind.stands {
            Stands::Arms => for (i, w) in ARMS.windows(2).enumerate() { pair(w[1], if i == 0 { spine } else { w[0] }, of(self.fore[i])) },
            Stands::Wings => {}
            Stands::Four => for (n, up, i) in [("scapula_*", spine, 0), ("foreleg_upper_*", "scapula_*", 1), ("foreleg_lower_*", "foreleg_upper_*", 2), ("forefoot_*", "foreleg_lower_*", 3), ("foretoe_*", "forefoot_*", 4)] {
            pair(n, up, of(self.fore[i]));
        } }
        for (n, up, i) in [("thigh_*", "pelvis", 0), ("calf_*", "thigh_*", 1), ("foot_*", "calf_*", 2), ("ball_*", "foot_*", 3)] {
            pair(n, up, of(self.hind[i]));
        }
        for (n, up, p) in self.wing.iter().flat_map(|w| w.bones()) { pair(&n, if up.is_empty() { spine } else { &up }, p) }
        let mut up = "pelvis".to_string();
        for (i, t) in self.tail.iter().enumerate() {
            // The last is only where it ends, unless hair goes on from there.
            if i + 1 == self.tail.len() && i > 0 && self.brush.is_empty() { break }
            let n = format!("tail_{:02}", i + 1);
            out.push((n.clone(), Some(up), place(t[0], t[1], 0.)));
            up = n;
        }
        for (i, t) in self.brush.iter().enumerate().take(self.brush.len().saturating_sub(1)) {
            let n = format!("tail_{:02}", self.tail.len() + i + 1);
            out.push((n.clone(), Some(up), *t));
            up = n;
        }
        out
    }

    /// Whether it stands on its heels behind, as a bear does.
    pub fn flat(&self) -> bool {
        Foot::flat(self.kind.hind.as_slice())
    }

    /// How thick the coat stands at a place, where `q` is that place in the head's own shares.
    pub fn coat_at(&self, p: V3, q: V3) -> f32 {
        let on = |d: f32, r: f32| { let x = (1. - d / r).clamp(0., 1.); x * x * (3. - 2. * x) };
        let far = |a: V3, b: V3| ((a[0].abs() - b[0]).powi(2) + (a[1] - b[1]).powi(2) + (a[2] - b[2]).powi(2)).sqrt();
        // Before the ears the face is short haired, whatever the neck beside it has.
        let face = if self.skull.ear_size[0] > 0. { on((q[1] - 0.02).max(0.), 0.42) } else { 1. };
        let body = self.coat.iter().map(|(at, r, k)| (k * on(far(p, *at), *r)).powi(3)).sum::<f32>().cbrt() * face;
        let head = self.skull.coat.iter().map(|c| (c[4] * self.long * self.fur * on(far(q, [c[2], c[0], c[1]]), c[3])).powi(3)).sum::<f32>().cbrt();
        // Behind a ruff the neck's own coat is shorter, so that the ruff ends in an edge of its own and does not run on into a cape.
        let ruff = self.skull.coat.iter().map(|c| c[4]).fold(0f32, f32::max);
        let ruff = if self.skull.fang > 0.05 { on(0.17 - ruff, 0.12) * on(ruff - 0.17, 0.05) } else { 0. };
        let ruff = ruff * 0.45 * on((q[1] + 0.21).abs(), 0.16) * on(0.30 - q[0].abs(), 0.20);
        (body.powi(3) + head.powi(3)).cbrt() * (1. - 0.52 * self.parted(p)) * (1. - ruff)
    }

    /// Where the coat parts over a fold: 1 on its line. Behind the arm up along the shoulder, and before the thigh from the stifle up.
    pub fn parted(&self, p: V3) -> f32 {
        if !self.four() || self.coat.is_empty() || p[0].abs() < 0.02 { return 0. }
        let (f, h) = (&self.fore, &self.hind);
        let (elbow, blade, stifle, hip) = (f[2], f[0], h[1], h[0]);
        let folds = [
            [[elbow[0] - 0.050, elbow[1] - 0.01], [elbow[0] - 0.060, elbow[1] + 0.10], [blade[0] - 0.105, blade[1] - 0.20], [blade[0] - 0.110, blade[1] - 0.09]],
            [[stifle[0] + 0.060, stifle[1] - 0.01], [stifle[0] + 0.080, stifle[1] + 0.09], [hip[0] + 0.155, hip[1] - 0.04], [hip[0] + 0.120, hip[1] + 0.05]],
        ];
        let q = [-p[1], p[2]];
        folds.iter().map(|line| {
            let mut best = (f32::MAX, 0f32);
            for (i, w) in line.windows(2).enumerate() {
                let (d, e) = ([w[1][0] - w[0][0], w[1][1] - w[0][1]], [q[0] - w[0][0], q[1] - w[0][1]]);
                let t = ((e[0] * d[0] + e[1] * d[1]) / (d[0] * d[0] + d[1] * d[1]).max(1e-9)).clamp(0., 1.);
                let o = (e[0] - d[0] * t).hypot(e[1] - d[1] * t);
                if o < best.0 { best = (o, (i as f32 + t) / 3.) }
            }
            // It closes toward the back.
            super::head::ease(1. - best.0 / 0.040) * super::head::ease((1.05 - best.1) / 0.5)
        }).fold(0f32, f32::max) * super::head::ease((p[0].abs() - 0.02) / 0.05) * super::head::ease((self.coat.iter().map(|c| c.2).fold(0f32, f32::max) - 0.012) / 0.020)
    }

    /// The ruff at a head's sides, at a place in its own shares: 1 where its hair stands out from cheek and jaw.
    pub fn ruff(&self, q: V3) -> f32 {
        if self.skull.ear_size[0] <= 0. || self.skull.fang < 0.05 { return 0. }
        let ease = super::head::ease;
        let long = self.skull.coat.iter().map(|c| c[4]).fold(0f32, f32::max);
        ease((long - 0.03) / 0.05) * ease((q[1] + 0.22) / 0.16) * ease((0.46 - q[1]) / 0.20) * ease((q[0].abs() - 0.10) / 0.10) * ease((0.16 - q[2]) / 0.16)
    }

    /// How far that coat pushes the skin out. Locks of mesh lie on the coat's upper side; under strands the skin is deep in
    /// it where it is long, or its own outline would be seen through them, as hard as a doll's.
    pub fn stuffed(&self, p: V3, q: V3) -> f32 {
        let all = self.coat_at(p, q);
        let x = ((all - 0.008) / 0.022).clamp(0., 1.);
        if self.strands { all * (1. - 0.62 * x * x * (3. - 2. * x)) } else { all }
    }

    /// A place along a leg: 0 at its first joint, 1 at the next, and so on.
    pub fn along(joints: &[[f32; 3]], t: f32) -> V3 {
        let i = (t.max(0.) as usize).min(joints.len() - 2);
        let x = t - i as f32;
        let p: [f32; 3] = std::array::from_fn(|k| joints[i][k] + (joints[i + 1][k] - joints[i][k]) * x);
        place(p[0], p[1], p[2])
    }
}
