//! Rock that is a place of its own, ten metres to some hundreds: towers, karst pillars, walls, arches,
//! stacks of columns. It is split as rock is: upright joints part it into ribs, each with a top of its
//! own; the ribs break into tall blocks and those into chips; beds stand out over softer ones; what
//! fell lies at its foot. All of it is one skin off a grid, so it overhangs where it will.

use crate::sculpt::grid::{cell_for, melt, smoothstep, Grid};
use crate::sculpt::net::MARK;
use crate::tex::noise;
use rayon::prelude::*;
use relay_mesh::math::V3;
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::sync::Arc;

pub const KINDS: [&str; 10] = ["tower", "pillar", "spire", "wall", "butte", "arch", "columns", "splinters", "plateau", "mount"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Massif {
    /// Metres across, deep and high; what lies at its foot comes on top of that.
    pub size: [f64; 3],
    pub kind: String,
    pub seed: u64,
    /// How broken it is, 0 to 1.
    pub rough: f64,
    /// How much its beds stand out, and how thick one is; 0 metres: its own.
    pub beds: f64,
    pub bed: f64,
    /// How high the stones at its foot lie, as a share of its height.
    pub scree: f64,
    /// Rooms cut into it: which way it faces (degrees, 0 to -y), how high its floor is, how wide, high and deep.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub hollows: Vec<[f64; 5]>,
    /// Places along its longest side.
    pub fine: u32,
}

/// How a kind is built; lengths as shares of its narrower half width.
#[derive(Clone, Copy)]
struct Habit {
    /// How square its plan is: 2 round.
    square: f32,
    /// How far it wanders on its way up, and swells here and there.
    wander: f32,
    swell: f32,
    /// How wide a rib is, how far one stands out past the next, how deep the crack between them is.
    rib: f32,
    out: f32,
    crack: f32,
    /// How much lower the lowest rib ends, as a share of its height, and how steeply each top slopes.
    broken: f32,
    slant: f32,
    /// Blocks: how wide, how much taller than wide, how far out.
    block: f32,
    tall: f32,
    block_out: f32,
    chip: f32,
    beds: f32,
    /// How many beds it has.
    many: f32,
    /// Grooves rain has cut down its sides.
    flutes: f32,
    /// How round its shoulders are.
    dome: f32,
    even: bool,
}

/// How large one of a kind is that was not told: across, deep, high.
pub fn usual(kind: &str) -> [f64; 3] {
    match kind { "pillar" => [42., 38., 120.], "spire" => [55., 50., 180.], "wall" => [200., 60., 110.], "butte" => [170., 130., 120.], "arch" => [60., 20., 40.], "columns" => [60., 50., 45.], "splinters" => [80., 60., 110.], "plateau" => [120., 90., 26.], "mount" => [200., 170., 170.], _ => [80., 65., 200.] }
}

pub fn scree(kind: &str) -> f64 {
    match kind { "butte" => 0.30, "tower" | "wall" => 0.10, "plateau" => 0.18, "mount" => 0.14, "columns" | "splinters" => 0.12, "spire" => 0.08, _ => 0.05 }
}

fn habit(kind: &str) -> Habit {
    let tower = Habit { square: 2.4, wander: 0.16, swell: 0.30, rib: 0.62, out: 0.34, crack: 0.16, broken: 0.42, slant: 0.5, block: 0.22, tall: 4.5, block_out: 0.10, chip: 0.045, beds: 0.05, many: 9., flutes: 0.03, dome: 0.10, even: false };
    match kind {
        "pillar" => Habit { square: 2., wander: 0.34, swell: 0.40, rib: 0.62, out: 0.30, crack: 0.15, broken: 0.24, slant: 0.2, block: 0.30, tall: 2.6, block_out: 0.10, chip: 0.05, beds: 0.07, many: 11., flutes: 0.05, dome: 0.16, ..tower },
        "spire" => Habit { rib: 0.55, out: 0.30, broken: 0.5, slant: 1.6, block: 0.26, tall: 6., wander: 0.22, dome: 0., ..tower },
        "wall" => Habit { square: 5., wander: 0.05, swell: 0.40, rib: 0.80, out: 0.48, crack: 0.20, broken: 0.22, block: 0.30, tall: 3.2, block_out: 0.14, chip: 0.05, beds: 0.10, many: 8., dome: 0.06, ..tower },
        "butte" => Habit { square: 2.8, wander: 0.02, swell: 0.28, rib: 0.34, out: 0.16, crack: 0.10, broken: 0.05, slant: 0.05, block: 0.14, tall: 2.6, block_out: 0.05, chip: 0.02, beds: 0.10, many: 14., flutes: 0.02, dome: 0.03, ..tower },
        "arch" => Habit { square: 4., wander: 0.06, swell: 0.30, rib: 0.9, out: 0.24, crack: 0.12, broken: 0.12, slant: 0.2, block: 0.40, tall: 1.6, block_out: 0.13, chip: 0.06, beds: 0.16, many: 11., flutes: 0.02, dome: 0.4, ..tower },
        "columns" => Habit { square: 2.2, wander: 0.04, swell: 0.26, rib: 0.15, out: 0.05, crack: 0.035, broken: 0.30, slant: 0.10, block: 0.12, tall: 7., block_out: 0.012, chip: 0.012, beds: 0.012, many: 24., flutes: 0., dome: 0.35, even: true },
        "splinters" => Habit { square: 2.6, wander: 0.08, swell: 0.40, rib: 0.26, out: 0.26, crack: 0.09, broken: 0.62, slant: 2.4, block: 0.15, tall: 9., block_out: 0.06, chip: 0.03, beds: 0.02, many: 8., flutes: 0., dome: 0.12, even: true },
        "plateau" => Habit { square: 3., wander: 0.02, swell: 0.5, rib: 0.24, out: 0.16, crack: 0.08, broken: 0.05, slant: 0.05, block: 0.10, tall: 2.4, block_out: 0.05, chip: 0.02, beds: 0.07, many: 6., flutes: 0.01, dome: 0.02, ..tower },
        // What a castle stands on: buttresses with gullies between them, in steps with ledges trees can stand on.
        "mount" => Habit { square: 2.1, wander: 0.10, swell: 0.34, rib: 0.30, out: 0.17, crack: 0.12, broken: 0.10, slant: 0.5, block: 0.15, tall: 2.6, block_out: 0.10, chip: 0.055, beds: 0.05, many: 17., flutes: 0.03, dome: 0.05, ..tower },
        _ => tower,
    }
}

/// How far a mount's steps are deep, as a share of its narrower half width.
const STEP: f32 = 0.16;

/// How wide it is at a share `t` of its height, 1 being its own width.
fn waist(kind: &str, t: f32) -> f32 {
    let t = t.clamp(0., 1.);
    match kind {
        "pillar" => 0.92 + 0.08 * (std::f32::consts::PI * t).sin() + 0.16 * (1. - t).powi(4) - 0.14 * smoothstep(0.06, 0., t),
        "spire" => 0.10 + 0.90 * (1. - t).powf(1.25),
        "wall" => 0.88 + 0.12 * (1. - t),
        "mount" => 0.36 + 0.64 * (1. - t).powf(1.15),
        "butte" | "plateau" => 0.90 + 0.10 * (1. - t),
        "arch" => 0.90 + 0.10 * (1. - t),
        "columns" => 0.84 + 0.16 * (1. - t),
        "splinters" => 0.70 + 0.30 * (1. - t).powf(1.4),
        _ => 0.66 + 0.34 * (1. - t).powf(2.2),
    }
}

struct Body<'a> {
    s: &'a Massif,
    k: Habit,
    /// Half its width and depth, its height, and the lesser half.
    h: [f32; 2],
    high: f32,
    w: f32,
    seed: u32,
    wild: f32,
    beds: f32,
    bed: f32,
    scree: f32,
    cell: f32,
    rooms: Vec<Room>,
}

/// A room: which way is out of it, the middle of its mouth, half its width, its floor, height and depth.
struct Room {
    way: [f32; 2],
    at: [f32; 2],
    half: f32,
    floor: f32,
    high: f32,
    deep: f32,
}

/// The nearest of scattered upright lines, how much farther the next is, its own number and where it stands.
fn ribs(p: [f32; 2], even: bool, seed: u32) -> (f32, u32, [f32; 2]) {
    let (mut a, mut b, mut id, mut at) = (f32::MAX, f32::MAX, 0u32, [0f32; 2]);
    let (xi, yi) = (p[0].floor(), p[1].floor());
    let loose = if even { 0.42 } else { 0.86 };
    for j in -2..=2 {
        for i in -1..=1 {
            let (cx, cy) = (xi as i32 + i, yi as i32 + j);
            let h = noise::hash(cx, cy, 5, seed);
            // Every other row half a step on: near enough to six sides.
            let half = if even && cy.rem_euclid(2) == 1 { 0.5 } else { 0. };
            let c = [cx as f32 + 0.5 + half + loose * ((h & 1023) as f32 / 1023. - 0.5), cy as f32 + 0.5 + loose * ((h >> 10 & 1023) as f32 / 1023. - 0.5)];
            let d = ((c[0] - p[0]).powi(2) + (c[1] - p[1]).powi(2)).sqrt();
            if d < a { (b, a, id, at) = (a, d, h, c) } else if d < b { b = d }
        }
    }
    (b - a, noise::hash(id as i32, 3, 1, seed), at)
}

impl Body<'_> {
    fn n(&self, p: V3, k: u32) -> f32 {
        noise::smooth(p, self.seed.wrapping_add(k), [0; 3])
    }

    /// How far out of its plain shape a place is, in metres and more or less, and where that is on it.
    fn plain(&self, p: V3) -> (f32, [f32; 2]) {
        let t = p[2] / self.high;
        let k = &self.k;
        let off = |j: u32| self.n([t * 2.2 + 0.3, 0.7, 0.2], 40 + j) * k.wander * self.w * t.clamp(0., 1.).sqrt();
        let q = [p[0] + off(0), p[1] + off(1)];
        let u = [q[0] / self.h[0], q[1] / self.h[1]];
        let r = (u[0].abs().powf(k.square) + u[1].abs().powf(k.square)).powf(1. / k.square);
        let far = q[0].hypot(q[1]);
        let wide = 1.6 / (self.h[0] + self.h[1]);
        let swell = k.swell * (0.75 * self.n([q[0] * wide, q[1] * wide, p[2] * wide * 0.45], 1) + 0.35 * self.n([q[0] * wide * 2.3, q[1] * wide * 2.3, p[2] * wide], 2));
        let to = if self.s.kind == "mount" { self.steps(q, t) } else { waist(&self.s.kind, t) } * (1. + swell);
        // Metres along the way out from its middle.
        let d = if r < 0.05 { -self.w * to } else { (r - to) * (far / r).min(self.h[0].max(self.h[1])) };
        let d = if k.square > 3. { d.min((u[1].abs() - to).max(u[0].abs() - to) * self.w + self.w * 0.2) } else { d };
        (d, q)
    }

    /// How wide a mount is there: it goes up in steps, each buttress with ledges at heights of its own, gullies in between.
    fn steps(&self, q: [f32; 2], t: f32) -> f32 {
        let l = q[0].hypot(q[1]).max(1e-3);
        let (x, y) = (q[0] / l, q[1] / l);
        let n = 4.6;
        // One buttress and the next: far apart in height, and each keeps its own.
        let own = 1.5 * self.n([x * 1.7, y * 1.7, 0.4], 31) + 0.5 * self.n([x * 4.1, y * 4.1, 0.8], 32);
        let at = t * n + own;
        let (i, f) = (at.floor(), at - at.floor());
        let up = (i + 0.30 * f + 0.70 * smoothstep(0.76, 1., f) - own) / n;
        let gully = (1. - (self.n([x * 2.3, y * 2.3, t * 0.5], 33).abs() * 4.5).min(1.)).powi(2);
        waist("mount", up) * (1. + 0.16 * self.n([x * 2.3, y * 2.3, t * 0.7], 34) * (1.3 - t)) - 0.13 * gully * (1.15 - t)
    }

    /// The most the rest adds to that, either way.
    fn reach(&self) -> f32 {
        let steps = if self.s.kind == "mount" { self.w * STEP } else { 0. };
        steps + self.w * (self.k.out + self.k.crack + self.k.block_out * 1.6 + self.k.chip * 2. + self.k.flutes) * self.wild + self.beds * 1.6
    }

    /// As it is: less than 0 in the rock.
    fn at(&self, p: V3, plain: (f32, [f32; 2])) -> f32 {
        let (k, w, wild) = (&self.k, self.w, self.wild);
        let (mut d, q) = plain;
        let z = p[2];
        // Ribs. The joints between them lean and bend a little.
        let s = k.rib * w;
        let bend = |j: u32, by: f32| self.n([z / (s * 7.), q[0] / (s * 5.), q[1] / (s * 5.)], 10 + j) * by;
        let a = [q[0] / s + bend(0, 0.5), q[1] / s + bend(1, 0.5)];
        let (gap, id, at) = ribs(a, k.even, self.seed ^ 0x31);
        let own = |j: u32| noise::unit(noise::hash(id as i32, j as i32, 9, self.seed));
        // Thin and deep, and each rib's face flat with a slope of its own.
        let crack = (1. - gap / (2.2 * self.cell / s).max(0.13)).max(0.);
        let turn = [(own(8) - 0.5) * (a[0] - at[0]), (own(9) - 0.5) * (a[1] - at[1])];
        // A rib is not as far out all the way up: it has lost pieces.
        let part = (z / (s * (2.5 + 2. * own(4))) + own(5) * 7.).floor();
        let lost = noise::unit(noise::hash(id as i32, part as i32, 21, self.seed));
        d += w * wild * (k.out * ((own(1) - 0.5) * 0.75 + (lost - 0.5) * 0.45 + (turn[0] + turn[1]) * 1.3) + k.crack * crack);
        // What is finer changes nothing this far off its skin.
        let e = (at[0] * s).hypot(at[1] * s) / (self.h[0] + self.h[1]) * 2.;
        let low = k.broken * wild.min(1.2) * (0.25 + 0.75 * e.min(1.2)) * own(2).powf(0.8);
        let slope = [(own(6) - 0.5) * k.slant, (own(7) - 0.5) * k.slant];
        let u = (q[0] / self.h[0]).hypot(q[1] / self.h[1]).min(1.1);
        let top = self.high * (1. - low - k.dome * (1. - (1. - (u * 0.9).powi(2)).max(0.).sqrt())) + s * ((a[0] - at[0]) * slope[0] + (a[1] - at[1]) * slope[1]);
        let fine = w * wild * (k.block_out * 1.1 + k.chip * 2. + k.flutes) + self.beds * 1.2 + self.cell * 4.;
        if d > fine || z - top > w * 0.2 + self.cell * 4. { return d.max((z - top) * 0.8 - w * 0.09) }
        if d < -fine && z - top < -w * (0.12 + 0.25 * k.dome) - fine && self.s.kind != "arch" { return d.max((z - top) * 0.8) }
        // Tall blocks, and grooves down them.
        let b = k.block * w;
        let e = [q[0] / b + bend(2, 0.8), q[1] / b + bend(3, 0.8), z / (b * k.tall)];
        let (g1, g2, bid) = noise::cells(e, self.seed ^ 0x52, [0; 3]);
        let bcrack = (1. - (g2 - g1) / (1.8 * self.cell / b).max(0.08)).max(0.);
        d += w * wild * k.block_out * ((noise::unit(bid) - 0.5) * 1.2 + bcrack * 0.30);
        // Chips: flat faces.
        let c = b * 0.75;
        d += w * wild * k.chip * 2.6 * (0.5 - noise::facets([p[0] / c, p[1] / c, z / (c * (1. + k.tall * 0.35))], self.seed ^ 0x77, [0; 3]));
        let c = c * 0.38;
        if c > self.cell * 1.5 { d += w * wild * k.chip * 1.1 * (0.5 - noise::facets([p[0] / c, p[1] / c, z / (c * (1. + k.tall * 0.2))], self.seed ^ 0x78, [0; 3])) }
        if k.flutes > 0. {
            let f = self.w * 0.11;
            let g = self.n([q[0] / f, q[1] / f, z / (f * 14.)], 60);
            d += w * wild * k.flutes * (0.5 - g.abs() * 2.2);
        }
        // Beds of different thickness: the top of one is a ledge, its face falls back to the crack under it.
        if self.beds > 0. {
            let l = (z + self.n([q[0] / w * 0.5, q[1] / w * 0.5, z / w * 0.3], 70) * self.bed * 0.8) / self.bed;
            let l = l + 0.32 * (l * 2.1).sin() + 0.2 * (l * 0.9 + 1.).sin();
            let (i, f) = (l.floor(), l - l.floor());
            let hard = |i: f32| noise::unit(noise::hash(i as i32, 7, 7, self.seed)) - 0.5;
            // One bed is not as hard all along.
            let along = 0.35 + 0.65 * smoothstep(-0.35, 0.3, self.n([q[0] / w * 0.9, q[1] / w * 0.9, i * 3.7], 71));
            let least = (self.cell / self.bed).min(0.2);
            let step = hard(i) + (hard(i + 1.) - hard(i)) * smoothstep(1. - (4. * least).clamp(0.12, 0.6), 1., f);
            d += self.beds * along * (step * 1.3 + 0.30 * (1. - smoothstep(0., (3. * least).clamp(0.08, 0.4), f)));
        }
        // Its top: each rib ends where it broke.
        let rubble = self.n([p[0] / (w * 0.13), p[1] / (w * 0.13), 0.5], 80) * w * 0.035 + self.n([p[0] / (w * 0.4), p[1] / (w * 0.4), 0.5], 81) * w * 0.05;
        let over = (z - top - rubble) * 0.8;
        d = -melt(-d, -over, w * (0.03 + 0.25 * k.dome));
        if self.s.kind == "arch" {
            // Worn through: wider below, its roof an arch.
            let (hw, hh) = (self.h[0] * 0.50, self.high * 0.66);
            let bent = self.n([z / self.high * 2., 0.4, p[0] / self.h[0]], 90) * self.h[0] * 0.10;
            let r = ((p[0] + bent) / hw).powi(2) + (z / hh).max(-0.2).powi(2);
            d = -melt(-d, -((1. - r.sqrt()) * hw.min(hh) + (d - plain.0) * 0.6), w * 0.08);
        }
        d
    }

    /// What fell, at its foot: so far out of the rock itself there.
    fn fallen(&self, p: V3, foot: f32) -> f32 {
        if self.scree <= 0. { return f32::MAX }
        let some = 0.55 + 0.6 * self.n([p[0] / self.w * 0.9, p[1] / self.w * 0.9, 0.3], 100);
        let h = self.scree * some.max(0.1);
        // It lies at 36 degrees and runs out.
        let x = (foot / (h * 1.9)).clamp(-1., 1.);
        let lies = if x < 0. { h * (1. - x * 0.5) } else { h * ((1. - x).powf(1.35) * 1.08 - 0.08) - if x >= 1. { self.high } else { 0. } };
        if (p[2] - lies).abs() > self.w * 0.12 + self.cell * 6. { return (p[2] - lies) * 0.75 }
        let stones: f32 = [(0.16, 0.5), (0.05, 0.45)].iter().map(|(wide, by)| { let c = (self.w * wide).max(self.cell * 2.5); (noise::facets([p[0] / c, p[1] / c, p[2] / c], self.seed ^ 0x91, [0; 3]) - 0.5) * c * by }).sum();
        (p[2] - lies - stones) * 0.75
    }

    fn cut(&self, p: V3, d: f32, loose: f32) -> f32 {
        let mut d = d;
        for r in &self.rooms {
            let v = [p[0] - r.at[0], p[1] - r.at[1]];
            let out = v[0] * r.way[0] + v[1] * r.way[1];
            let side = (v[0] * r.way[1] - v[1] * r.way[0]).abs();
            // Its roof is a pointed arch, its floor is level.
            let z = p[2] - r.floor;
            let spring = r.high * 0.55;
            let roof = if z > spring { ((z - spring) / (r.high - spring)).powi(2) * r.half } else { 0. };
            let room = (side + roof - r.half).max(-z).max(z - r.high).max(-out - r.deep);
            let rough = if z < self.cell { 0. } else { loose * 0.35 };
            d = d.max(-(room + rough));
        }
        d
    }
}

pub fn massif(s: &Massif, level: u8) -> Result<Mesh, String> {
    let k = habit(&s.kind);
    let size = s.size.map(|x| x as f32);
    let (h, high) = ([size[0] / 2., size[1] / 2.], size[2]);
    // A long wall is as broken as its depth says, and one that is a slab as its height does.
    let w = h[0].min(h[1]).min(high * 0.55);
    let seed = s.seed as u32 ^ (s.seed >> 32) as u32;
    let wild = 0.25 + 1.5 * s.rough.clamp(0., 1.) as f32;
    let bed = if s.bed > 0. { s.bed as f32 } else { high / k.many };
    let mut b = Body { s, k, h, high, w, seed, wild, beds: (w * k.beds * 2. * s.beds as f32 * 0.5).min(bed * 0.8), bed, scree: s.scree as f32 * high, cell: 0., rooms: Vec::new() };
    let reach = b.reach();
    let spread = b.scree * 1.9;
    let grow = (1. + k.swell * 0.6 + k.wander * 0.3) * 1.02;
    // It goes on under the ground, so that it can be put on a slope.
    let deep = (high * 0.10).min(w * 0.8);
    let half: [f32; 2] = std::array::from_fn(|i| h[i] * grow + (w * k.out * 0.6 * wild).max(spread * 0.9));
    let (lo, hi) = ([-half[0], -half[1], -deep], [half[0], half[1], high * 1.06]);
    let most = size.iter().fold(0f32, |a, b| a.max(*b));
    let cell = cell_for(lo, hi, [0.; 3], most / (s.fine as f32 / 1.7f32.powi(level as i32)).clamp(16., 1200.));
    b.cell = cell;
    let skin_at = |b: &Body, way: [f32; 2], z: f32| -> f32 {
        // Out from the middle until the rock ends for good.
        let far = half[0].hypot(half[1]);
        let n = 400;
        (0..n).rev().map(|i| far * i as f32 / n as f32).find(|r| { let p = [way[0] * r, way[1] * r, z]; b.at(p, b.plain(p)) < 0. }).unwrap_or(0.)
    };
    for o in &s.hollows {
        let a = (o[0] as f32 - 90.).to_radians();
        let way = [a.cos(), a.sin()];
        let mid = skin_at(&b, way, (o[1] + o[3] * 0.4) as f32);
        b.rooms.push(Room { way, at: [way[0] * mid, way[1] * mid], half: o[2] as f32 / 2., floor: o[1] as f32, high: o[3] as f32, deep: o[4] as f32 });
    }
    let pad = cell * 3.5;
    let lo: V3 = std::array::from_fn(|k| lo[k] - pad - cell * [0.137, 0.211, 0.173][k]);
    let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] + pad - lo[k]) / cell).ceil() as usize + 1);
    let mut d = vec![0f32; n[0] * n[1] * n[2]];
    const B: usize = 8;
    let foot: Vec<f32> = (0..n[0] * n[1]).into_par_iter().map(|i| b.plain([lo[0] + (i % n[0]) as f32 * cell, lo[1] + (i / n[0]) as f32 * cell, b.scree * 0.3]).0).collect();
    d.par_chunks_mut(n[0] * n[1] * B).enumerate().for_each(|(kb, slab)| {
        let layers = slab.len() / (n[0] * n[1]);
        let at = |i: usize, j: usize, k: usize| -> V3 { [lo[0] + i as f32 * cell, lo[1] + j as f32 * cell, lo[2] + k as f32 * cell] };
        for j0 in (0..n[1]).step_by(B) { for i0 in (0..n[0]).step_by(B) {
            let mid = at(i0 + B / 2, j0 + B / 2, kb * B + B / 2);
            let far = b.plain(mid).0;
            let size = cell * B as f32;
            // A block well off its skin is filled with one number.
            let ground = b.scree <= 0. || mid[2] > b.scree * 1.9 + size;
            let out = far > reach + size * 1.6 && ground;
            let within = far < -reach - size * 1.6 && mid[2] < high * (1. - k.broken * wild.min(1.2) - k.dome) - size * 2. - b.w * 0.1 && b.rooms.is_empty() && s.kind != "arch";
            for k in 0..layers { for j in j0..(j0 + B).min(n[1]) { for i in i0..(i0 + B).min(n[0]) {
                let to = (k * n[1] + j) * n[0] + i;
                let p = at(i, j, kb * B + k);
                let floor = -p[2] - deep;
                if out || within { slab[to] = far.clamp(-size, size).max(floor); continue }
                let plain = b.plain(p);
                let r = if plain.0 > reach + cell * 6. || p[2] > high * 1.1 { plain.0.max(cell * 4.) } else { b.at(p, plain) };
                let r = r.min(b.fallen(p, foot[j * n[0] + i]));
                let r = b.cut(p, r, (r - plain.0).clamp(-b.w * 0.1, b.w * 0.1));
                slab[to] = r.max(floor);
            } } }
        } }
    });
    let mut g = Grid::filled(n, lo, cell, d);
    let mut net = g.net(true);
    // Hollows shut up inside it nobody sees, and a game would draw them.
    net.drop_hollows(1.);
    if net.tris.is_empty() { return Err("the rock came to nothing; make it larger or give it another seed".into()) }
    // Where it stands out and where it lies low, at the size of its blocks and of its chips.
    let bend: Vec<[f32; 2]> = net.p.par_iter().map(|p| {
        let of = |h: f32| { let mut sum = 0.; for k in 0..3 { for s in [-h, h] { let mut q = *p; q[k] += s; sum += g.value(q) / h } } sum / 6. };
        let (a, b, c) = (of(cell * 2.2), of(cell * 5.), of(cell * 11.));
        [(a * 0.5 + b * 0.5) * 5. - 0.30, -(a * 0.3 + b * 0.5 + c * 0.6) * 4. - 0.10]
    }).collect();
    let mut m = net.mesh();
    m.set_layer(&format!("{MARK}edge"), Domain::Point, Data::F32(Arc::new(bend.iter().map(|b| b[0].clamp(0., 1.)).collect())));
    m.set_layer(&format!("{MARK}low"), Domain::Point, Data::F32(Arc::new(bend.iter().map(|b| b[1].clamp(0., 1.)).collect())));
    let (f, c) = (m.faces(), m.corners());
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; c])));
    m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; f])));
    Ok(m)
}
