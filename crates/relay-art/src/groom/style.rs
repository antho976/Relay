//! The ready kinds of hair, each as numbers a call may say others for. Lengths are in the head's own
//! centimetres, so that a child and a giant wear the same cut.

use super::{ease, mix};
use serde::Serialize;

/// Which way hair is combed where it lies on the head.
#[derive(Debug, Clone, Copy, PartialEq, Serialize, serde::Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Comb {
    /// Away from a parting, down both sides.
    Part,
    /// Round from the crown, forward in front, as short hair grows.
    Crown,
    /// Off the face, over the head and down behind.
    Back,
    /// It stands.
    Up,
    /// Drawn together at a place behind, or two.
    Knot(Knot),
    /// In rows along the skull, from the forehead to the nape.
    Rows,
    /// Down and along the skin: a beard, fur.
    Down,
    /// Out along the brow, and out of the lids.
    Brow,
    Lash,
}

/// What hair that is drawn together then does.
#[derive(Debug, Clone, Copy, PartialEq, Serialize, serde::Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Knot {
    Tail,
    Tails,
    Bun,
    Braid,
    Braids,
}

#[derive(Debug, Clone, Copy, PartialEq, Serialize, serde::Deserialize)]
pub struct Style {
    pub comb: Comb,
    pub long: f32,
    /// How long the sides and the nape are, a share of the top.
    pub fade: f32,
    /// The height a blunt cut ends it at, from the middle of the head; 99 where it is not cut.
    pub cut: f32,
    /// How thick the hair lies on the head.
    pub high: f32,
    /// How far from its root it still goes the way it grew; and how much that is out of the skin, 0 to 1.
    pub stiff: f32,
    pub lift: f32,
    /// How close it keeps to the head, 0 to 1.
    pub cling: f32,
    /// How far the wave goes to each side, and how long one is; the same of curls.
    pub wave: [f32; 2],
    pub curl: [f32; 2],
    /// How much strands draw together to locks, large ones and small, 0 to 1; and from where on, a share of its length.
    pub clump: [f32; 2],
    pub from: f32,
    /// How much locks end in a point, 0 to 1.
    pub spike: f32,
    /// How far locks go apart from each other, and how unlike they wave.
    pub loose: f32,
    pub untidy: f32,
    pub frizz: f32,
    /// How many strands go their own way, a share, and how far.
    pub fly: f32,
    pub stray: f32,
    /// How many small locks at the front hang in the face by themselves, a share.
    pub wisps: f32,
    /// How much the ends turn in to the neck.
    pub under: f32,
    /// How much shorter some strands are.
    pub layers: f32,
    /// The parting: from -4.5 on its right to 4.5 on its left; and how far back it is combed there.
    pub part: f32,
    pub back: f32,
    /// How far down over the forehead a fringe hangs, 0 for none.
    pub fringe: f32,
    /// How much the front stands up.
    pub stand: f32,
    /// How much higher than usual it is drawn together, and how much of it is; the rest hangs.
    pub knot: f32,
    pub tied: f32,
    /// Half as thick as the ropes it is turned to are, 0 for none; and how long one crossing of a plait is, 0 for a plain rope.
    pub rope: f32,
    pub plait: f32,
    /// From what share of its length on it curls.
    pub curls: f32,
    /// How wide the band is that a curl is wound of, a share of one turn.
    pub band: f32,
    pub strands: u32,
    /// Half as thick as a strand is, thousandths of a millimetre.
    pub wide: f32,
    /// How many large locks a head has, and small ones in each.
    pub locks: [u32; 2],
    /// Points a guide has, and how far apart guides grow.
    pub points: usize,
    pub apart: f32,
}

impl Style {
    /// How much strands are drawn to the middle of their lock, a share of the way along it.
    pub fn gathered(&self, size: usize, u: f32) -> f32 {
        let from = self.from * if size == 0 { 1. } else { 0.6 };
        let t = (u - from) / (1. - from).max(0.05);
        let c = self.clump[size] * ease(t * mix(1.5, 1.1, self.spike));
        // To a point at the end of it.
        if self.spike > 0. && size == 1 { mix(c, 0.97, self.spike * ease((t - 0.35) / 0.65)) } else { c }
    }

    /// Where across a rope of hair a strand lies, in centimetres: `x` along it, `left` to its end; `turn` and `deep` its
    /// place in it, `third` which of a plait's three it is of. `lumps`: smooth luck along the rope.
    pub fn across(&self, x: f32, left: f32, turn: f32, deep: f32, third: f32, lumps: [f32; 3]) -> (f32, f32) {
        const TAU: f32 = std::f32::consts::TAU;
        if self.plait <= 0. {
            let r = self.rope * (1. + 0.16 * lumps[0]) * (0.62 + 0.38 * ease(left / (1.6 * self.rope)));
            let a = turn + TAU * x / 5.;
            return (r * deep * a.cos() + 0.12 * self.rope * lumps[1], r * deep * a.sin() + 0.12 * self.rope * lumps[2]);
        }
        // A tuft hangs out of the band at its foot, twice as long as it is wide.
        let (tuft, r) = (3.2 * self.rope, self.rope * (0.72 + 0.28 * ease(left / 14.)));
        let a = TAU * (x / self.plait + third / 3.);
        let woven = ease((left - tuft) / (0.8 * self.rope));
        let (wide, thick) = (0.60 * r, 0.42 * r);
        // Each third is as wide as it is seen, and lies the way it goes.
        let own = turn + TAU * x / 9.;
        let slim = 0.50 * r;
        let (sx, sy) = (wide * a.sin() + slim * 1.08 * deep * own.cos(), thick * (2. * a).sin() + slim * 0.80 * deep * own.sin());
        let bunch = r * (0.30 + 0.42 * ease((tuft - left) / tuft * 1.8) - 0.30 * ease(1. - left / (0.6 * tuft)));
        let (bx, by) = (bunch * deep * turn.cos(), bunch * deep * turn.sin());
        (bx + (sx - bx) * woven, by + (sy - by) * woven)
    }

    pub fn is_scalp(&self) -> bool {
        !matches!(self.comb, Comb::Down | Comb::Brow | Comb::Lash)
    }
}

/// The names a head's hair may be asked for by, then what else grows.
pub const HAIR: [&str; 22] = ["buzz", "crop", "short", "tousled", "swept", "slick", "curly", "afro", "bob", "shoulder", "ringlets", "long", "wavy", "wet", "bun", "ponytail", "pigtails", "braid", "braids", "dreads", "cornrows", "mohawk"];
pub const OTHER: [&str; 8] = ["brows", "lashes", "beard", "moustache", "goatee", "stubble", "fur", "mane"];

/// The usual of a kind.
pub fn of(kind: &str) -> Option<Style> {
    let long = Style {
        comb: Comb::Part, long: 46., fade: 1., cut: 99., high: 1.25, stiff: 1.9, lift: 0.38, cling: 0.25, wave: [0.5, 12.], curl: [0., 3.], clump: [0.55, 0.6], from: 0.15, spike: 0.40, wisps: 0.05,
        loose: 0.7, untidy: 0.7, frizz: 0.10, fly: 0.045, stray: 1.2, under: 0., layers: 0.35, part: 0.8, back: 0.5, fringe: 0., stand: 0., knot: 0., tied: 1., rope: 0., plait: 0., curls: 0., band: 0.4, strands: 110_000, wide: 60., locks: [300, 14], points: 32, apart: 0.75,
    };
    let bob = Style { wisps: 0., long: 30., cut: -9.0, high: 1.55, wave: [0., 9.], clump: [0.22, 0.4], from: 0.3, loose: 0.12, untidy: 0.2, frizz: 0.035, fly: 0.015, stray: 0.6, under: 0.8, layers: 0.05, back: 0.3, part: 1.4, points: 28, ..long };
    let short = Style { comb: Comb::Crown, frizz: 0.06, fly: 0.05, stray: 0.7, spike: 0.5, wisps: 0., long: 5.0, fade: 0.30, high: 0.8, stiff: 3.2, lift: 0.40, cling: 0.30, stand: 0.85, wave: [0.12, 5.], clump: [0.35, 0.6], from: 0.1, loose: 0.35, layers: 0.4, strands: 85_000, locks: [700, 9], points: 14, apart: 0.8, ..long };
    let tail = Style { comb: Comb::Knot(Knot::Tail), wisps: 0.03, long: 40., high: 0.55, stiff: 1.2, lift: 0.1, cling: 0.6, wave: [0.25, 14.], clump: [0.35, 0.5], from: 0.4, loose: 0.35, layers: 0.25, fly: 0.02, stray: 0.7, points: 40, ..long };
    let fur = Style { comb: Comb::Down, spike: 0.6, wisps: 0., long: 2.2, fade: 1., high: 1., stiff: 1.6, lift: 0.4, cling: 0.1, wave: [0.05, 2.5], clump: [0.5, 0.6], from: 0.15, loose: 0.12, frizz: 0.03, fly: 0.05, stray: 0.25, layers: 0.45, strands: 0, wide: 40., locks: [0, 5], points: 8, apart: 0.9, part: 0., ..long };
    Some(match kind {
        "long" => long,
        "wavy" => Style { wisps: 0.02, wave: [1.25, 9.5], clump: [0.55, 0.7], locks: [240, 18], loose: 1., untidy: 0.9, frizz: 0.08, high: 1.25, fly: 0.05, ..long },
        "shoulder" => Style { long: 31., layers: 0.25, high: 1.4, ..long },
        "ringlets" => Style { long: 33., layers: 0.22, high: 1.8, wisps: 0.07, curl: [1.0, 3.1], curls: 0.40, band: 0.3, wave: [0.15, 9.], clump: [0.9, 0.8], from: 0.22, loose: 1.6, untidy: 0.9, frizz: 0.05, fly: 0.04, stray: 1.3, locks: [60, 36], part: 1.6, back: 0.4, ..long },
        "bob" => bob,
        "wet" => Style { comb: Comb::Back, wisps: 0., long: 24., high: 0.16, stiff: 0.8, lift: 0.05, cling: 0.95, wave: [0.12, 8.], clump: [0.86, 0.93], from: 0.03, loose: 0.1, frizz: 0.02, fly: 0.012, stray: 0.5, layers: 0.45, strands: 16_000, locks: [170, 5], wide: 45., ..long },
        "buzz" => Style { long: 0.6, fade: 0.7, lift: 0.75, stiff: 9., high: 0.1, wave: [0., 5.], clump: [0., 0.1], loose: 0., frizz: 0., fly: 0., points: 6, layers: 0.3, strands: 80_000, ..short },
        "crop" => Style { long: 2.4, fade: 0.4, lift: 0.5, stiff: 4., high: 0.5, wave: [0.03, 3.], loose: 0.12, frizz: 0.035, fly: 0.012, stray: 0.4, spike: 0.8, points: 10, strands: 80_000, locks: [900, 6], ..short },
        "short" => short,
        "tousled" => Style { long: 6.8, fade: 0.32, stand: 1., spike: 1., high: 1.3, lift: 0.55, stiff: 3.4, wave: [0.3, 6.], clump: [0.78, 0.6], from: 0.12, loose: 0.85, untidy: 1., layers: 0.45, frizz: 0.07, fly: 0.05, stray: 0.7, locks: [430, 8], points: 16, ..short },
        "swept" => Style { long: 11., fade: 0.45, part: 3.2, comb: Comb::Part, back: 0.75, stiff: 3.2, high: 1.9, lift: 0.55, layers: 0.3, points: 18, ..short },
        "slick" => Style { comb: Comb::Back, long: 15., fade: 0.6, high: 2.1, stand: 0.45, stiff: 2.2, lift: 0.55, cling: 0.3, wave: [0.16, 8.], clump: [0.68, 0.62], loose: 0.3, frizz: 0.03, fly: 0.015, stray: 0.5, points: 22, ..short },
        "curly" => Style { spike: 0., long: 9.5, fade: 0.75, high: 3.0, lift: 0.55, stiff: 2.2, cling: 0., wave: [0., 5.], curl: [0.62, 2.6], clump: [0.86, 0.78], band: 0.32, from: 0.05, loose: 0.7, untidy: 1., frizz: 0.07, fly: 0.07, stray: 0.8, strands: 70_000, locks: [340, 12], points: 16, ..short },
        "afro" => Style { spike: 0., long: 8., fade: 0.85, high: 7., lift: 1., stiff: 30., cling: 0., wave: [0., 5.], curl: [0.28, 0.95], clump: [0.45, 0.5], from: 0., loose: 0.5, untidy: 1., frizz: 0.22, fly: 0.05, stray: 0.5, layers: 0.2, strands: 90_000, locks: [2600, 3], points: 12, ..short },
        "mohawk" => Style { comb: Comb::Up, long: 11., fade: 1., high: 9., lift: 1., stiff: 40., cling: 0., wave: [0.05, 6.], clump: [0.7, 0.6], from: 0.2, loose: 0.3, strands: 26_000, locks: [90, 8], points: 14, apart: 0.5, ..short },
        "ponytail" => tail,
        "pigtails" => Style { comb: Comb::Knot(Knot::Tails), part: 0., long: 34., ..tail },
        "bun" => Style { comb: Comb::Knot(Knot::Bun), long: 34., wave: [0., 5.], loose: 0.1, from: 0.2, layers: 0.12, fly: 0.03, ..tail },
        "braid" => Style { comb: Comb::Knot(Knot::Braid), wave: [0., 5.], long: 46., loose: 0.05, clump: [0.2, 0.4], layers: 0.12, points: 72, rope: 1.55, plait: 6.2, ..tail },
        "braids" => Style { comb: Comb::Knot(Knot::Braids), wave: [0., 5.], part: 0., long: 40., loose: 0.05, clump: [0.2, 0.4], layers: 0.12, points: 72, rope: 1.15, plait: 4.8, ..tail },
        "dreads" => Style { wisps: 0., comb: Comb::Part, part: 0.4, back: 1.1, long: 24., fade: 1., high: 1.1, stiff: 2.4, lift: 0.5, cling: 0.1, rope: 0.52, apart: 2.0, wave: [0.12, 6.], loose: 0., frizz: 0.10, fly: 0.05, stray: 0.35, layers: 0.1, strands: 110_000, wide: 50., points: 30, ..long },
        "cornrows" => Style { wisps: 0., comb: Comb::Rows, long: 34., fade: 1., high: 0.3, stiff: 0.7, lift: 0.1, cling: 0.9, rope: 0.40, plait: 1.5, wave: [0., 5.], loose: 0., frizz: 0.02, fly: 0.012, stray: 0.3, layers: 0.06, strands: 110_000, wide: 50., points: 64, ..long },
        "brows" => Style { comb: Comb::Brow, long: 0.80, stiff: 0.7, lift: 0.12, high: 0.05, wave: [0., 5.], clump: [0.02, 0.06], from: 0.2, loose: 0., frizz: 0.02, fly: 0.16, stray: 0.16, layers: 0.6, strands: 2_100, wide: 29., locks: [80, 5], points: 8, apart: 0.22, ..fur },
        "lashes" => Style { comb: Comb::Lash, long: 0.85, stiff: 9., lift: 0.5, high: 9., wave: [0., 5.], clump: [0.74, 0.3], from: 0.20, loose: 0.03, frizz: 0.006, fly: 0., layers: 0.40, strands: 620, wide: 34., locks: [110, 2], points: 9, apart: 0.12, ..fur },
        "beard" => Style { long: 4., stiff: 2.0, lift: 0.34, high: 1.2, wave: [0.20, 2.2], clump: [0.5, 0.55], from: 0.15, loose: 0.28, frizz: 0.08, fly: 0.05, stray: 0.5, layers: 0.45, strands: 30_000, wide: 46., locks: [260, 6], points: 16, apart: 0.6, ..fur },
        "moustache" | "goatee" => Style { long: 2., strands: 5_000, locks: [80, 6], points: 10, apart: 0.35, wide: 50., ..fur },
        "stubble" => Style { long: 0.22, lift: 0.7, stiff: 9., high: 0.1, wave: [0., 5.], clump: [0., 0.], loose: 0., frizz: 0., fly: 0., layers: 0.5, strands: 16_000, wide: 45., locks: [60, 6], points: 4, apart: 0.8, ..fur },
        "fur" | "mane" => fur,
        _ => return None,
    })
}
