//! What rises from a place: points let go there and carried by the air, a million of them, so that a
//! wisp stays as thin as it was and folds over itself instead of blurring away with the air's cells.

use super::flow::{Flow, Look, Push, Stir};
use super::four::F4;
use super::walls::Walls;
use super::Cloud;
use crate::render::sample::hash;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, mul, sub, V3};
use serde::Serialize;
use std::sync::{Arc, Mutex};

/// How a kind of smoke is made. Lengths are cells of the air's box, times its steps.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Plume {
    pub n: [usize; 3],
    /// Cells its box is short of at the top: what is above a ceiling is no use to it.
    pub short: usize,
    /// Places of the picture's grid in a cell.
    pub fine: usize,
    /// How wide what it comes from is, and how flat (1 a ball, 0 a disc).
    pub from: f32,
    pub tall: f32,
    /// How much of it comes from the rim rather than from all over: thin sheets.
    pub rim: f32,
    pub heat: f32,
    pub rise: f32,
    pub curl: f32,
    pub cool: f32,
    pub drag: f32,
    /// Air of the room moving: how fast, and how wide its whirls are.
    pub gust: f32,
    pub gusts: f32,
    /// Whirls finer than the cells, on the points alone: how fast, how wide, and how high up they start.
    pub stir: f32,
    pub stirs: f32,
    pub calm: f32,
    /// How far a point strays in a step, and how it grows thin: after how many steps, by half in how many.
    pub stray: f32,
    pub thins: [f32; 2],
    pub points: usize,
    /// How long it is let go; without end when 0.
    pub burst: usize,
    /// Thrown out in all ways at first, and turned round the middle.
    pub blast: f32,
    pub swells: f32,
    /// In so many bursts of different size, one after another, thrown out from the middle this fast; one ball when 0.
    pub bursts: u32,
    pub throws: f32,
    /// How many cells over a floor it goes off, along which it spreads; in the air when 0.
    pub ground: f32,
    /// How fast the air goes aside at the top of its box: what rises leans.
    pub lean: f32,
    /// What is left of it falls apart in clumps so wide, told off after so many steps; and how much of what is thin is
    /// gone by the end.
    pub clumps: [f32; 2],
    pub frays: f32,
    pub swirl: f32,
    /// Let go in so many threads round the rim, which turn; from all of it when 0.
    pub arms: u32,
    /// How unevenly it burns: tongues, some long and some short.
    pub tongues: f32,
    pub wind: [f32; 3],
    /// Steps until it stands as it will.
    pub full: usize,
    pub burns: bool,
    /// In how many steps what burns has cooled, its rim before its middle; when 0, it is hot as long as it is there.
    pub cools: f32,
    pub open: bool,
    pub seed: u32,
    /// How many steps a picture of it takes: what moves is drawn out by so much.
    pub shutter: f32,
}

/// The kinds there are, for those who ask.
pub const KINDS: &[&str] = &["incense", "smoke", "steam", "chimney", "dust", "fire", "torch", "explosion", "magic"];

/// Triangles that are made when they are asked for.
pub type Tris<'a> = Box<dyn Fn() -> Vec<[V3; 3]> + Sync + 'a>;

/// What stands in the smoke's way from one of its steps on, until the next that is said: known by its key, and
/// only asked for when the smoke has come so far. Whole things, by where a cloud has them (its source at the
/// origin, 1 its height).
pub struct Stand<'a> {
    pub from: usize,
    pub key: [u8; 32],
    pub tris: Tris<'a>,
    /// The same triangles so many steps before, when they go about.
    pub was: Option<(f32, Tris<'a>)>,
    /// How far what the smoke comes from goes in a step, from here on.
    pub drift: V3,
}

/// How many times wider, a step of [`WIDER`] cells at a time, a box may get under a ceiling, and by how much more
/// air in all.
pub const WIDTHS: usize = 7;
const WIDER: usize = 16;
const MORE: f32 = 1.3;

impl Plume {
    /// So many steps wider.
    pub fn wider(&self, steps: usize) -> Plume {
        Plume { n: [self.n[0] + steps * WIDER, self.n[1] + steps * WIDER, self.n[2]], ..self.clone() }
    }

    /// How far its box could reach about its source, as a cloud has it: from its lowest to its highest corner.
    pub fn room(&self) -> [V3; 2] {
        let most = if self.blast > 0. { self.clone() } else { self.wider(WIDTHS - 1) };
        let (src, k) = (most.source(), 1. / most.high());
        [src.map(|x| -x * k), std::array::from_fn(|i| (most.n[i] as f32 - src[i]) * k)]
    }

    /// How high above its source, in cells, all of what goes up has met something, in its own box and in each wider
    /// one; without end where some of it meets nothing.
    pub fn roofs(&self, tris: &[[V3; 3]]) -> [f32; WIDTHS] {
        let high = self.high();
        let tree = relay_mesh::bvh::Bvh::new(tris.iter().map(|t| t.map(|p| mul(p, high))).collect());
        let (tree, tris) = (tree.wide(), tree.triangles());
        std::array::from_fn(|i| i).map(|i| {
            let p = self.wider(i);
            let src = p.source();
            // Into something, not out of what it starts in. By every other cell: a gap no wider lets little through.
            (0..p.n[0] * p.n[1] / 4).into_par_iter().map(|c| {
                let o = [(c % (p.n[0] / 2) * 2 + 1) as f32 - src[0], (c / (p.n[0] / 2) * 2 + 1) as f32 - src[1], 0.];
                tree.first(o, [0., 0., 1.], high, |m| { let [a, b, c] = tris[m.tri as usize]; cross(sub(b, a), sub(c, a))[2] < 0. }).map_or(f32::INFINITY, |m| m.t)
            }).reduce(|| 0., f32::max)
        })
    }

    /// As it is under a ceiling: its box no higher than that and as much wider, for there it spreads.
    pub fn under(self, roofs: &[f32; WIDTHS]) -> Plume {
        if self.blast > 0. {
            return self;
        }
        let all = |n: [usize; 3]| n.iter().product::<usize>() as f32;
        (0..WIDTHS).rev().filter(|i| roofs[*i].is_finite()).find_map(|i| {
            let p = self.wider(i);
            let tall = ((p.source()[2] + roofs[i] + 2.) as usize + 1).next_multiple_of(16).max(32);
            (tall <= p.n[2] && all([p.n[0], p.n[1], tall]) <= all(self.n) * MORE).then(|| Plume { short: p.n[2] - tall, n: [p.n[0], p.n[1], tall], ..p })
        }).unwrap_or(self)
    }

    /// And whether all of its box is within something, so that no side of it is there to be met.
    fn walls(&self, tris: Vec<[V3; 3]>) -> (Option<Walls>, bool) {
        let (src, high) = (self.source(), self.high());
        let tris: Vec<[V3; 3]> = tris.into_iter().map(|t| t.map(|p| add(src, mul(p, high)))).collect();
        if !tris.is_empty() && !Walls::any(self.n, &tris) {
            // Over open ground it is half of once round; within something once.
            return (None, relay_mesh::Winding::new(tris).at(src).abs() > 0.75);
        }
        (Walls::new(self.n, self.open, tris), false)
    }

    /// Where it starts when its source is in or against something: straight up from there, where air is.
    fn starts(&self, w: &Walls) -> Option<V3> {
        w.free(self.source(), 0.35).filter(|s| s[2] < self.n[2] as f32 * 0.5)
    }

    pub fn named(kind: &str) -> Option<Plume> {
        let wisp = Plume {
            n: [48, 48, 128], short: 0, fine: 3, from: 0.8, tall: 0.3, rim: 0.85, heat: 1., rise: 0.10, curl: 0.014, cool: 0.006, drag: 0.004, gust: 0.06, gusts: 30., stir: 0.10, stirs: 9., calm: 40.,
            stray: 0.012, thins: [150., 110.], points: 1_600_000, burst: 0, blast: 0., swells: 0., bursts: 0, throws: 0., ground: 0., lean: 0., clumps: [0.; 2], frays: 0., swirl: 0., arms: 0, tongues: 0., wind: [0.; 3], full: 225, burns: false, cools: 0., open: true, seed: 1, shutter: 0.,
        };
        Some(match kind {
            // A thread that stands straight, then sways, then folds.
            "incense" => wisp,
            "smoke" => Plume { n: [64, 64, 128], from: 5., tall: 0.7, rim: 0.1, rise: 0.035, curl: 0.034, stir: 0.60, stirs: 7., calm: -4., gust: 0.12, stray: 0.03, thins: [50., 70.], points: 2_200_000, full: 200, ..wisp },
            "steam" => Plume { n: [64, 64, 96], from: 6., tall: 0.5, rim: 0.1, rise: 0.024, curl: 0.030, cool: 0.02, stir: 0.32, stirs: 6., calm: -5., gust: 0.05, stray: 0.09, thins: [45., 40.], points: 1_600_000, full: 160, ..wisp },
            "chimney" => Plume { n: [80, 64, 128], from: 5.5, tall: 0.4, rim: 0.1, rise: 0.055, curl: 0.035, stir: 0.30, stirs: 6., calm: 0., gust: 0.05, stray: 0.05, thins: [200., 200.], points: 2_600_000, full: 190, ..wisp },
            "dust" => Plume { n: [96, 80, 56], from: 7., tall: 0.4, rim: 0.2, heat: 0.7, rise: 0.02, curl: 0.05, cool: 0.03, drag: 0.03, stir: 0.55, stirs: 6., calm: -8., gust: 0.10, gusts: 14., stray: 0.09, thins: [26., 26.], points: 1_800_000, burst: 10, blast: 0.95, full: 90, tongues: 0.9, open: false, ..wisp },
            "fire" => Plume { n: [64, 64, 96], from: 9.5, tall: 0.32, rim: 0.1, heat: 1., rise: 0.13, curl: 0.055, cool: 0.04, drag: 0.02, stir: 0.50, stirs: 6., calm: -2., gust: 0.16, gusts: 14., stray: 0.03, thins: [16., 6.], points: 1_600_000, full: 100, tongues: 1.1, burns: true, open: false, ..wisp },
            "torch" => Plume { n: [48, 48, 96], from: 5., tall: 0.4, rim: 0.1, heat: 1., rise: 0.17, curl: 0.045, cool: 0.045, drag: 0.02, stir: 0.42, stirs: 5., calm: 1., gust: 0.10, gusts: 12., stray: 0.02, thins: [14., 5.], points: 1_200_000, full: 90, tongues: 0.8, burns: true, ..wisp },
            "explosion" => Plume { n: [96, 96, 104], from: 8., tall: 1., rim: 0.1, heat: 1.6, rise: 0.08, curl: 0.05, cool: 0.016, drag: 0.02, stir: 0.8, stirs: 9., calm: 0., gust: 0.08, gusts: 14., stray: 0.03, thins: [130., 60.], points: 2_400_000, burst: 12, blast: 1.7, swells: 0.7, bursts: 24, throws: 6., lean: 1., clumps: [22., 110.], frays: 0.03, full: 64, tongues: 1.5, burns: true, cools: 58., open: false, ..wisp },
            // The same by the ground.
            "blast" => Plume { ground: 6.5, ..Plume::named("explosion")? },
            "magic" => Plume { n: [64, 64, 96], from: 17., tall: 0.05, rim: 1., heat: 0.1, rise: 0.02, curl: 0.01, cool: 0.05, drag: 0.02, stir: 0.75, stirs: 12., calm: -4., gust: 0.1, stray: 0.06, thins: [46., 22.], points: 1_600_000, swirl: 1.3, arms: 3, full: 130, burns: true, ..wisp },
            _ => return None,
        })
    }

    /// Where its source stands in the box.
    fn source(&self) -> [f32; 3] {
        let [w, h, d] = self.n.map(|n| n as f32);
        // What is blown aside starts by the side the wind comes from.
        let lean = |k: usize, n: f32| (n / 2. - (self.wind[k] * 8.).clamp(-0.32, 0.32) * n).clamp(self.from + 2., n - self.from - 2.);
        [lean(0, w), lean(1, h), if self.ground > 0. { self.ground } else if self.blast > 1. { (d * 0.35).max(self.from + 1.) } else if self.burns && !self.open {
            // Air comes to a fire from under it too, or it spreads along the floor.
            self.from * self.tall + 9.
        } else { self.from * self.tall + 2.5 }]
    }

    /// How many cells 1 is to a [`Cloud`].
    pub fn tall(&self) -> f32 {
        self.high()
    }

    /// How high its box is above what it comes from, in cells: what 1 is to a [`Cloud`].
    fn high(&self) -> f32 {
        self.tall_in() - self.source()[2]
    }

    /// How high its box is, as high as it would be with nothing above it.
    fn tall_in(&self) -> f32 {
        (self.n[2] + self.short) as f32
    }

    /// The smoke at each of these steps, in order, made once and kept.
    pub fn at(&self, steps: &[usize], stands: &[Stand]) -> Vec<Arc<Cloud>> {
        type Kept = Mutex<crate::cache::Lru<Cloud>>;
        static KEPT: std::sync::OnceLock<Kept> = std::sync::OnceLock::new();
        let kept = KEPT.get_or_init(|| Mutex::new(crate::cache::Lru::new(400 << 20)));
        let own = serde_json::to_string(self).unwrap_or_default();
        // It is what stood there up to its step that made it so.
        let key = |s: usize| {
            let mut h = blake3::Hasher::new();
            h.update(format!("plume 3|{own}|{s}").as_bytes());
            for w in stands.iter().filter(|w| w.from <= s) {
                h.update(&(w.from as u64).to_le_bytes());
                h.update(&w.key);
                w.drift.iter().for_each(|x| { h.update(&x.to_le_bytes()); });
                h.update(&w.was.as_ref().map_or(0., |w| w.0).to_le_bytes());
            }
            *h.finalize().as_bytes()
        };
        let found: Vec<Option<Arc<Cloud>>> = { let mut k = kept.lock().unwrap_or_else(|e| e.into_inner()); steps.iter().map(|s| k.get(&key(*s))).collect() };
        if let Some(all) = found.into_iter().collect::<Option<Vec<_>>>() {
            return all;
        }
        // A picture's one moment is on the disk too. Of a film the points are shared out over all its moments, so none is another's.
        let disk = crate::tex::shelf::disk().filter(|_| steps.len() == 1);
        if let Some(c) = disk.as_ref().and_then(|d| crate::shelf::thing::<Cloud>(d, "smoke", &key(steps[0]))) {
            let c = Arc::new(c);
            kept.lock().unwrap_or_else(|e| e.into_inner()).put(key(steps[0]), c.clone(), c.bytes());
            return vec![c];
        }
        let from = std::time::Instant::now();
        let mut out = Vec::with_capacity(steps.len());
        self.blow(steps, stands, |i, cloud, _| {
            let c = Arc::new(cloud);
            kept.lock().unwrap_or_else(|e| e.into_inner()).put(key(steps[i]), c.clone(), c.bytes());
            out.push(c);
        });
        if let (Some(d), true) = (disk, crate::shelf::long(from)) { let (k, c) = (key(steps[0]), out[0].clone()); crate::shelf::later(move || crate::shelf::put_thing(&d, "smoke", &k, &*c)) }
        out
    }

    /// The bursts it goes off in: the first and widest in the middle, the others thrown out of it, each a little later.
    fn bursts(&self) -> Vec<Burst> {
        let r = |i: u32, k: u32| hash(i ^ hash(self.seed ^ k.wrapping_mul(0x9e37_79b9))) as f32 / u32::MAX as f32;
        (0..self.bursts).map(|i| {
            if i == 0 {
                return Burst { off: [0.; 3], wide: self.from * 0.62, on: [0, self.burst / 3], way: [0.; 3] };
            }
            // Shared out round it, or two go the same way; by a floor none goes down: every third runs along it, and
            // every third straight up and faster.
            let turn = (i as f32 + 0.7 * r(i, 41)) * 2.399_963;
            let z = if self.ground > 0. { [0.62 + 0.36 * r(i, 42), 0.03 + 0.15 * r(i, 42), 0.28 + 0.34 * r(i, 42)][i as usize % 3] } else { r(i, 42) * 1.7 - 0.8 };
            let flat = (1. - z * z).max(0.).sqrt();
            let d = [flat * turn.cos(), flat * turn.sin(), z];
            let wide = self.from * (0.24 + 0.30 * r(i, 43));
            let late = (r(i, 44) * self.burst as f32 * 0.45) as usize;
            let mut off = mul(d, self.from * (0.45 + 0.75 * r(i, 45)));
            if self.ground > 0. { off[2] = off[2].max(wide * 0.5 - self.ground) }
            Burst { off, wide, on: [late, (late + self.burst * 2 / 5).min(self.burst)], way: mul(d, self.throws * (0.45 + 1.3 * r(i, 46).powi(2)) * (1.3 - 0.8 * (wide / self.from - 0.24) / 0.30) * if self.ground > 0. { [1.25, 0.95, 1.15][i as usize % 3] } else { 1. }) }
        }).collect()
    }

    /// Lets it rise, and hands over the smoke at each of `steps` (rising numbers), with how fast its points went.
    pub fn blow(&self, steps: &[usize], stands: &[Stand], mut each: impl FnMut(usize, Cloud, &Moved)) {
        let n = self.n;
        let mut src = self.source();
        let mut flow = Flow::new(n, self.open);
        let (gust, stir) = (Stir::new(self.seed), Stir::new(self.seed ^ 0x5bd1_e995));
        let last = steps.iter().copied().max().unwrap_or(0);
        // Points that are never seen are not let go: what is left of them at the last step is too thin.
        let long = ((self.thins[0] + self.thins[1] * 6.) * (1. + self.tongues * 0.7)) as usize;
        let lets = if self.burst > 0 { self.burst } else { (last + 1).max(1) };
        let alive = lets.min(long.max(1));
        let a_step = (self.points / alive.min(self.full).max(1)).max(1);
        let mut points: Vec<Point> = Vec::with_capacity(a_step * alive.min(last + 1));
        let push = Push { rise: self.rise, curl: self.curl, cool: self.cool, drag: self.drag, wind: self.wind };
        let (mut told, mut lost) = (0, false);
        let bursts = self.bursts();
        let rooms = |b: &[&Burst]| b.iter().map(|b| b.room()).sum::<f32>();
        let all_rooms = bursts.iter().map(|b| b.room() * (b.on[1] - b.on[0]) as f32).sum::<f32>().max(1e-6);
        for s in 0..=last {
            if let Some(stand) = stands.iter().find(|w| w.from == s) {
                let tris = (stand.tris)();
                let (from, k) = (self.source(), self.high());
                flow.drift = mul(stand.drift, k);
                let was = stand.was.as_ref().filter(|_| !tris.is_empty()).map(|(steps, was)| (*steps, was())).filter(|w| w.1.len() == tris.len());
                let moved = was.map(|(steps, was)| { let put = |t: &[[V3; 3]]| -> Vec<[V3; 3]> { t.iter().map(|t| t.map(|p| add(from, mul(p, k)))).collect() }; (steps, put(&was), put(&tris)) });
                let (w, within) = self.walls(tris);
                let from = w.as_ref().and_then(|w| self.starts(w));
                lost |= within || w.is_some() && from.is_none();
                src = from.unwrap_or(self.source());
                flow.walls = w.filter(|_| from.is_some()).map(Arc::new);
                // How it goes is told from the box; the air's own speed is told from the room.
                flow.dragged = match (&flow.walls, moved) {
                    (Some(w), Some((steps, was, now))) => w.dragged(&was, &now, steps).into_iter().map(|(i, v, much)| (i, add(v, flow.drift), much)).collect(),
                    _ => Vec::new(),
                };
                if let Some(w) = &flow.walls {
                    points.par_iter_mut().for_each(|p| p.at = w.out(p.at));
                }
            }
            let on = self.burst == 0 || s < self.burst;
            // The room's own air, slowly changing, so that nothing is quite even.
            let t = s as f32;
            let (k, r2) = (1. / self.gusts.max(1.), self.from.max(1.6));
            // It is as fast as said from the first, and kept so against what slows it.
            let part = if s == 0 { 1. } else { self.drag };
            let going: Vec<&Burst> = bursts.iter().filter(|b| b.on[0] <= s && s < b.on[1]).collect();
            flow.each(|p, c| {
                let g = gust.at([p[0] * k * 4. + t * 0.011, p[1] * k * 4. - t * 0.007, p[2] * k * 4. - t * 0.05]);
                for i in 0..3 {
                    c[i] += (g[i] * self.gust + if s == 0 { self.wind[i] } else { 0. }) * part;
                }
                if self.lean > 0. {
                    c[0] += self.lean * ((p[2] - src[2]) / n[2] as f32).max(0.) * part;
                }
                for b in &going {
                    let q: V3 = std::array::from_fn(|i| p[i] - src[i] - b.off[i]);
                    let l = (q[0] * q[0] + q[1] * q[1] + q[2] * q[2]).sqrt();
                    let near = (1.4 - l / b.wide).clamp(0., 1.);
                    if near > 0. {
                        c[3] += (self.heat - c[3]).max(0.) * near;
                        // A small one is thrown on, not blown apart.
                        let out = self.blast * (b.wide / self.from).sqrt() / l.max(0.5);
                        (0..3).for_each(|i| c[i] += (q[i] * out + b.way[i]) * near);
                    }
                }
                let q = [p[0] - src[0], p[1] - src[1], p[2] - src[2]];
                let near = (1.4 - ((q[0] * q[0] + q[1] * q[1]) / (r2 * r2) + (q[2] / (r2 * self.tall.max(0.25) + 0.8)).powi(2)).sqrt()).clamp(0., 1.);
                if on && near > 0. && bursts.is_empty() {
                    c[3] += (self.heat - c[3]).max(0.) * near;
                    if self.blast > 0. {
                        let l = (q[0] * q[0] + q[1] * q[1] + q[2] * q[2]).sqrt().max(0.5);
                        for i in 0..3 {
                            c[i] += q[i] / l * self.blast * near * if i == 2 && self.blast < 1. { 0.2 } else { 1. };
                        }
                    }
                }
            });
            flow.swells.clear();
            if self.swells > 0. && bursts.is_empty() && on {
                flow.swells.push((src, self.from, self.swells));
            }
            flow.swells.extend(going.iter().map(|b| (add(src, b.off), b.wide, self.swells)));
            flow.step(&push);
            let walls = flow.walls.as_deref();
            if on {
                let first = points.len();
                // As many as there is room for in what goes off now, or its last small ones would have a great part of all.
                let now = if bursts.is_empty() { a_step } else { (rooms(&going) / all_rooms * (a_step * self.burst) as f32) as usize };
                points.extend((0..now).map(|i| self.let_go(src, (first + i) as u32, s, &stir, &going)));
                if let Some(w) = walls {
                    points[first..].par_iter_mut().for_each(|p| p.at = w.along(src, p.at));
                }
            }
            let (look, high, drift) = (Look::new(&flow.v, n), src[2], flow.drift);
            points.par_chunks_mut(8192).for_each(|part| for p in part {
                let at = F4::of(&[p.at[0], p.at[1], p.at[2], 0.]);
                // One let go within this step has only the rest of it to go: or they rise in beads.
                let part = (t + 1. - p.born).min(1.);
                let cell = walls.map_or(0, |w| w.cell(p.at));
                let m = match walls {
                    Some(w) if w.beside(cell) => w.look(&flow.v, p.at),
                    _ => look.at4(at.add(look.at4(at).sub(F4::of(&[drift[0], drift[1], drift[2], 0.])).mul(F4::all(0.5 * part)))).to(),
                };
                // Finer whirls come in with height, and are as strong as the air there is fast.
                let up = ((p.at[2] - high - self.calm) / (self.calm + 12.)).clamp(0., 1.);
                let fast = (m[0] * m[0] + m[1] * m[1] + m[2] * m[2]).sqrt().min(1.5);
                let w = self.stir * up * (0.35 + 0.65 * fast);
                let mut go = [m[0], m[1], m[2]];
                if w > 0. {
                    let k = 4. / self.stirs;
                    let g = stir.at([p.at[0] * k, p.at[1] * k, p.at[2] * k - t * 0.06]);
                    let f = stir.at([p.at[0] * k * 2.3 + 7.1, p.at[1] * k * 2.3, p.at[2] * k * 2.3 - t * 0.1]);
                    for i in 0..3 {
                        go[i] += (g[i] + f[i] * 0.45) * w;
                    }
                }
                if self.swirl > 0. {
                    // Led round the middle and up whatever the air does, in a ring that draws in as it rises.
                    let q = [p.at[0] - src[0], p.at[1] - src[1]];
                    let r = q[0].hypot(q[1]).max(0.5);
                    let up = ((p.at[2] - high) / (self.tall_in() * 0.8)).clamp(0., 1.);
                    let ring = self.from * (1. - 0.6 * up * (2. - up)) * (0.8 + 0.2 * (p.off[1] * 0.3 + 1.));
                    let (round, draw) = (self.swirl / r, (ring - r) * 0.06 / r);
                    go[0] += -q[1] * round + q[0] * draw;
                    go[1] += q[0] * round + q[1] * draw;
                    go[2] += self.swirl * (0.55 + 0.3 * up);
                }
                // Told from the box, which goes with what it comes from.
                let on = sub(go, drift);
                if let Some(w) = walls.filter(|w| w.meets(cell, w.aside(cell, p.at), &[on[0], on[1], on[2], 0.])) {
                    let to = w.along(p.at, std::array::from_fn(|i| p.at[i] + on[i] * part));
                    (p.went, p.at) = (std::array::from_fn(|i| (to[i] - p.at[i]) / part.max(1e-3) + drift[i]), to);
                    continue;
                }
                p.went = go;
                for i in 0..3 {
                    p.at[i] += on[i] * part;
                }
                if self.ground > 0. {
                    p.at[2] = p.at[2].abs();
                }
            });
            // What it has thrown out by now hangs together in clumps, some of which are gone long before others.
            if self.clumps[0] > 0. && s == self.clumps[1] as usize {
                let k = 4. / self.clumps[0];
                points.par_iter_mut().for_each(|p| {
                    let (a, b) = (stir.at([p.at[0] * k + 3.1, p.at[1] * k, p.at[2] * k]), stir.at([p.at[0] * k * 2.2, p.at[1] * k * 2.2 + 5.7, p.at[2] * k * 2.2]));
                    p.lives = (1.3 + 0.8 * a[0] + 0.35 * b[1]).clamp(0.5, 2.4);
                });
            }
            // Each strays by as much as its time, always the same way, so it blurs and never flickers.
            while told < steps.len() && steps[told] == s {
                each(told, Cloud { lost, ..self.laid(&points, s, walls) }, &Moved { of: self, points: &points, step: s });
                told += 1;
            }
            // The oldest are let go of, a step's worth at a time.
            if points.len() > a_step * (alive + 64) {
                points.drain(..a_step * 64);
            }
        }
    }

    fn let_go(&self, src: [f32; 3], id: u32, step: usize, stir: &Stir, going: &[&Burst]) -> Point {
        let r = |k: u32| hash(id ^ hash(self.seed ^ (step as u32).wrapping_mul(0x85eb_ca6b) ^ k.wrapping_mul(0x9e37_79b9))) as f32 / u32::MAX as f32;
        let turn = if self.arms > 0 {
            let some = (r(1) * self.arms as f32).floor() + (r(20) + r(21) + r(22) - 1.5) * 0.09;
            (some / self.arms as f32 - (step as f32 + r(5)) * 0.004) * std::f32::consts::TAU
        } else { r(1) * std::f32::consts::TAU };
        let out = if r(2) < self.rim { 0.86 + 0.14 * r(3) } else { r(3).sqrt() } * self.from;
        let up = (r(4) * 2. - 1.) * self.from * self.tall * (1. - (out / self.from.max(1e-3)).powi(2) * 0.8).max(0.05).sqrt();
        // A fire or a cloud of smoke has no edge where it starts: most of it comes from the middle.
        let (out, up) = if self.rim < 0.15 && self.arms == 0 && self.burst == 0 {
            let far = (-2. * (1. - 0.94 * r(3)).ln()).sqrt() * 0.42;
            let b = (r(4) + r(15) + r(16)) * 2. / 3. - 1.;
            (far * self.from, (b * 1.5 + far * far * 0.8) * self.from * self.tall)
        } else { (out, up) };
        // Straying is as a bell: the sum of a few even ones.
        let bell = |k: u32| (r(k) + r(k + 1) + r(k + 2)) * 2. - 3.;
        let mut at = [src[0] + out * turn.cos(), src[1] + out * turn.sin(), src[2] + up];
        if self.bursts > 0 {
            // From one of those that go off now, a large one more often; from all of its ball alike.
            let mut lot = r(17) * going.iter().map(|b| b.room()).sum::<f32>();
            let b = going.iter().find(|b| { lot -= b.room(); lot <= 0. }).or(going.last());
            let (z, far) = (r(4) * 2. - 1., r(3).cbrt());
            let flat = (1. - z * z).max(0.).sqrt() * far;
            if let Some(b) = b {
                at = std::array::from_fn(|i| src[i] + b.off[i] + b.wide * [flat * turn.cos(), flat * turn.sin(), z * far][i]);
            }
        }
        if self.ground > 0. {
            at[2] = at[2].abs();
        }
        // Fuel comes in patches that wander: the more there is, the longer it burns.
        let long = if self.tongues > 0. {
            let k = 5.5 / self.from;
            let mut g = stir.at([at[0] * k, at[1] * k, at[2] * k + (step as f32 + r(5)) * 0.09]);
            if self.cools > 0. {
                // Large ones with small ones in them: what bursts is torn finer than what burns.
                let fine = stir.at([at[0] * k * 2.7 + 9., at[1] * k * 2.7, at[2] * k * 2.7]);
                g = std::array::from_fn(|i| g[i] * 0.8 + fine[i] * 0.55);
            }
            // And there is less of it by the rim.
            (1. + self.tongues * (g[0] * 0.75 + g[1] * 0.3)).clamp(0.18, 2.4) * if self.burst == 0 { 1. - 0.7 * (out / self.from).min(1.).powi(2) } else if self.cools > 0. { 1.35 - 0.8 * (out * out + up * up).sqrt().min(self.from) / self.from } else { 1. }
        } else { 1. };
        Point { at, born: step as f32 + r(5), went: [0.; 3], off: [bell(6), bell(9), bell(12)], long, lives: 1. }
    }

    /// How much of a point is left, and how hot it is.
    fn left(&self, p: &Point, step: usize) -> [f32; 2] {
        let been = (step as f32 + 1. - p.born).max(0.);
        let age = been / p.long;
        // A little is lost by each at its own time, so nothing goes out all at once.
        let old = (if self.clumps[0] > 0. { been / p.lives } else { age } - self.thins[0] * (0.7 + 0.15 * (p.off[0] + 2.).clamp(0., 4.))).max(0.) / self.thins[1].max(1.);
        // A flame comes up out of nothing.
        let new = if self.burns && self.burst == 0 { let a = (age / (self.thins[0] * 0.3)).min(1.); 0.1 + 0.9 * a * a } else { 1. };
        [(-old * 0.7).exp() * new, if self.cools > 0. { (1. - age / self.cools).clamp(0., 1.) } else if self.burns { (1. - age / (self.thins[0] * 1.25 + self.thins[1] * 1.6)).clamp(0., 1.) } else { 0. }]
    }

    /// Each point laid between the eight places it is near. The points are first put in heaps by height,
    /// and each heap is laid by one thread, those next to each other never at once: so the sums are the
    /// same whichever thread is first, and no two threads want one place.
    fn laid(&self, points: &[Point], step: usize, walls: Option<&Walls>) -> Cloud {
        let k = self.fine as f32;
        let n = self.n.map(|x| x * self.fine);
        let slab = n[0] * n[1];
        const DEEP: usize = 8;
        let heaps = n[2].div_ceil(DEEP);
        struct Drop { at: u32, f: [f32; 3], much: [f32; 2] }
        let sorted: Vec<Vec<Vec<Drop>>> = points.par_chunks(1 << 16).map(|part| {
            let mut out: Vec<Vec<Drop>> = (0..heaps).map(|_| Vec::new()).collect();
            for p in part {
                let [w, h] = self.left(p, step);
                if w < 0.004 {
                    continue;
                }
                let age = (step as f32 + 1. - p.born).max(0.);
                let far = self.stray * age.sqrt() + 0.12;
                let mut at: V3 = std::array::from_fn(|i| p.at[i] + p.off[i] * far);
                if let Some(w) = walls.filter(|w| { let c = w.cell(p.at); w.meets(c, w.aside(c, p.at), &[p.off[0] * far, p.off[1] * far, p.off[2] * far, 0.]) }) {
                    at = w.until(p.at, at);
                }
                // While the lens is open it goes on: laid along its way, a place of the grid at a time.
                let way = mul(p.went, self.shutter);
                let many = if self.shutter > 0. { ((way[0] * way[0] + way[1] * way[1] + way[2] * way[2]).sqrt() * k).ceil().clamp(1., 12.) } else { 1. };
                for j in 0..many as usize {
                    let on = (j as f32 + 0.5) / many - 0.5;
                    let q: [f32; 3] = std::array::from_fn(|i| (at[i] + way[i] * on) * k - 0.5);
                    if (0..3).any(|i| !(q[i] >= 0. && q[i] < n[i] as f32 - 1.)) {
                        continue;
                    }
                    let i = q.map(|x| x as usize);
                    out[i[2] / DEEP].push(Drop { at: (i[0] + n[0] * i[1] + slab * (i[2] % DEEP)) as u32, f: std::array::from_fn(|k| q[k] - i[k] as f32), much: [w / many, w * h / many] });
                }
            }
            out
        }).collect();
        let mut both = vec![[0f32; 2]; slab * n[2]];
        for odd in [0, 1] {
            // A heap's points reach one layer into the next one's.
            let mut rest = &mut both[(odd * DEEP * slab).min(slab * n[2])..];
            let mut parts = Vec::with_capacity(heaps / 2 + 1);
            let mut z = odd;
            while z < heaps && !rest.is_empty() {
                let long = (2 * DEEP * slab).min(rest.len());
                let (own, more) = std::mem::take(&mut rest).split_at_mut(long);
                parts.push((z, own));
                (rest, z) = (more, z + 2);
            }
            parts.into_par_iter().for_each(|(z, own)| for d in sorted.iter().flat_map(|s| &s[z]) {
                let ([x, y, z], a) = (d.f, d.at as usize);
                for (w, a) in [((1. - y) * (1. - z), a), (y * (1. - z), a + n[0]), ((1. - y) * z, a + slab), (y * z, a + slab + n[0])] {
                    let o = &mut own[a..a + 2];
                    for (o, w) in o.iter_mut().zip([w * (1. - x), w * x]) {
                        o[0] += w * d.much[0];
                        o[1] += w * d.much[1];
                    }
                }
            });
        }
        drop(sorted);
        let (raw, hot): (Vec<f32>, Vec<f32>) = both.into_par_iter().map(|c| (c[0], c[1])).unzip();
        // Only the part with something in it is kept, a little air round it.
        let bounds = (0..n[2]).into_par_iter().filter_map(|z| {
            let mut b: Option<([usize; 2], [usize; 2])> = None;
            for y in 0..n[1] {
                let row = &raw[z * slab + y * n[0]..][..n[0]];
                let Some(first) = row.iter().position(|x| *x > 0.05) else { continue };
                let last = row.iter().rposition(|x| *x > 0.05).unwrap_or(first);
                let b = b.get_or_insert(([first, y], [last, y]));
                *b = ([b.0[0].min(first), b.0[1].min(y)], [b.1[0].max(last), b.1[1].max(y)]);
            }
            b.map(|(lo, hi)| ([lo[0], lo[1], z], [hi[0], hi[1], z]))
        }).reduce_with(|a, b| (std::array::from_fn(|k| a.0[k].min(b.0[k])), std::array::from_fn(|k| a.1[k].max(b.1[k]))));
        let cell = 1. / (self.high() * k);
        let src = self.source();
        let Some((lo, hi)) = bounds else {
            return Cloud { n: [2; 3], lo: [0.; 3], step: cell, thick: vec![0.; 8], heat: Vec::new(), ..Default::default() }.blocked();
        };
        let lo = lo.map(|x| x.saturating_sub(3));
        let m: [usize; 3] = std::array::from_fn(|k| (hi[k] + 4).min(n[k]) - lo[k]);
        // How thick is thick: the mean of the thickest tenth of what is there, looked at across.
        let cut = |v: &[f32]| -> Vec<f32> {
            (0..m[2]).into_par_iter().flat_map_iter(|z| (0..m[1]).flat_map(move |y| { let a = (lo[2] + z) * slab + (lo[1] + y) * n[0] + lo[0]; v[a..a + m[0]].iter().copied() })).collect()
        };
        let mut thick = softened(cut(&raw), m);
        let mut heat = if self.burns { softened(cut(&hot), m) } else { Vec::new() };
        heat.par_iter_mut().zip(&thick).for_each(|(h, t)| *h = if *t > 1e-3 { (*h / t).clamp(0., 1.) } else { 0. });
        // The box's own sides are never seen: what comes near them is gone.
        let edge = |i: usize, k: usize| {
            let (a, b) = ((i + lo[k]) as f32, if k == 2 { self.tall_in() * self.fine as f32 } else { n[k] as f32 });
            let side = if k == 2 { if self.open || a > b * 0.5 { ((b - a) / (b * 0.22)).clamp(0., 1.) } else { 1. } } else { (a.min(b - a) / (b * 0.10)).clamp(0., 1.) };
            side * side * (3. - 2. * side)
        };
        let (ex, ey): (Vec<f32>, Vec<f32>) = ((0..m[0]).map(|x| edge(x, 0)).collect(), (0..m[1]).map(|y| edge(y, 1)).collect());
        // A point let go each step from a source this wide: as thick as the source's own column is 1.
        let one = self.full_thick();
        // Its thinnest threads are gone first, or it ends as a ball of hairs.
        let frays = self.frays * ((step as f32 - self.cools * 0.7) / 60.).clamp(0., 1.);
        let torn = Stir::new(self.seed ^ 0x746f_726e);
        thick.par_chunks_mut(m[0] * m[1]).enumerate().for_each(|(z, layer)| {
            let ez = edge(z, 2) / one;
            for (i, t) in layer.iter_mut().enumerate() {
                *t *= ex[i % m[0]] * ey[i / m[0]] * ez;
                // What bursts comes near all of them at once, and shows a box: it is eaten away from outside, more in some
                // places than in others, its thin places first.
                if self.cools > 0. && *t > 0. {
                    let part = |i: usize, k: usize, from: f32, to: f32| ((i + lo[k]) as f32 - from).max(0.) / (to - from).max(1.) + (from - (i + lo[k]) as f32).max(0.) / if k == 2 { f32::MAX } else { from.max(1.) };
                    let away = [part(i % m[0], 0, src[0] * k, n[0] as f32), part(i / m[0], 1, src[1] * k, n[1] as f32), part(z, 2, src[2] * k, self.tall_in() * k)];
                    let u = 0.16 / k;
                    let far = away.iter().map(|a| a * a).sum::<f32>().sqrt() * (1. + 0.42 * torn.at([(i % m[0] + lo[0]) as f32 * u, (i / m[0] + lo[1]) as f32 * u, (z + lo[2]) as f32 * u - step as f32 * 0.01])[0]);
                    let left = 1. - ((far - 0.6) / 0.36).clamp(0., 1.);
                    *t = (*t - 0.4 * (1. - left)).max(0.) * left;
                    // By how thin it is and not from some edge on, which would show as one.
                    *t *= *t / (*t + frays).max(1e-6);
                }
            }
        });
        if self.cools > 0. { self.billowed(points, step, m, lo, &mut thick, &mut heat) }
        Cloud { n: m, lo: std::array::from_fn(|i| (lo[i] as f32 - src[i] * k) * cell), step: cell, thick, heat, ..Default::default() }.blocked()
    }

    /// What bursts rolls over itself in billows on billows, finer than the air here is worked out: round heads with sharp
    /// clefts between them. The heads have met the air and are soot; in the clefts it is seen how hot it is within.
    fn billowed(&self, points: &[Point], step: usize, m: [usize; 3], lo: [usize; 3], thick: &mut [f32], heat: &mut [f32]) {
        // They go out with it: measured by how far it has come, from its middle, so that they grow and never swim.
        let k = self.fine as f32;
        let some = (points.len() / 40_000).max(1);
        let many = points.len().div_ceil(some) as f32;
        let mid: V3 = std::array::from_fn(|i| points.iter().step_by(some).map(|p| p.at[i]).sum::<f32>() / many * k);
        let wide = (points.iter().step_by(some).map(|p| (0..3).map(|i| (p.at[i] * k - mid[i]).powi(2)).sum::<f32>()).sum::<f32>() / many).sqrt().max(1.);
        let bent = Stir::new(self.seed ^ 0x6269_6c6c);
        let ease = |a: f32, b: f32, x: f32| { let t = ((x - a) / (b - a)).clamp(0., 1.); t * t * (3. - 2. * t) };
        // As it ages it frays, and is wool and no crust any more.
        let firm = 1. - ease(0.9, 2.6, step as f32 / self.cools);
        thick.par_chunks_mut(m[0] * m[1]).zip(heat.par_chunks_mut(m[0] * m[1])).enumerate().for_each(|(z, (layer, hot))| {
            for (i, (t, h)) in layer.iter_mut().zip(hot).enumerate() {
                let q: V3 = std::array::from_fn(|a| (([i % m[0], i / m[0], z][a] + lo[a]) as f32 + 0.5 - mid[a]) / wide * 2.3);
                // In its middle it is still at its hottest, and no one sees through it.
                let heart = firm * (1. - ease(0.9, 2.1, (q[0] * q[0] + q[1] * q[1] + q[2] * q[2]).sqrt() * (1. + 0.2 * bent.at([q[0] * 1.7, q[1] * 1.7 + 4.3, q[2] * 1.7])[1])));
                if heart > 0. { let own = 0.7 * heart; *h = (*h * *t + own * (1.05 - 0.9 * step as f32 / self.cools).max(0.)) / (*t + own); *t += own }
                if *t <= 1e-3 { continue }
                let b = bent.at([q[0] * 1.3 + 2.1, q[1] * 1.3, q[2] * 1.3]);
                let q: V3 = std::array::from_fn(|a| q[a] + 0.30 * b[a]);
                // 1 on a head, 0 in a cleft, by three sizes of them.
                let [large, mid_, small] = [(1., 0u32), (2.3, 7), (5.1, 13)].map(|(f, s)| 1. - balls(mul(q, f), self.seed ^ s).min(1.));
                let head = 0.5 * large + 0.32 * mid_ + 0.18 * small;
                // Eaten into where it is thin, so what is left ends at once and in heads.
                let cut = 0.62 * firm * (1. - head);
                let left = (*t - cut * (1. - ease(0.5, 1.6, *t))).max(0.);
                *t = left * (1. + firm * 1.2 * ease(0., 0.25, left));
                let open = 1. - ease(0.28, 0.66, 0.55 * large + 0.45 * mid_);
                *h = (*h * (0.40 + 0.95 * open) + 0.26 * (small - 0.5) * firm).clamp(0., 1.) * firm + *h * (1. - firm);
            }
        });
    }

    /// How many points lie in a place where this kind is thick.
    fn full_thick(&self) -> f32 {
        let lets = if self.burst > 0 { self.burst } else { self.full };
        let a_step = self.points as f32 / lets as f32;
        // As if all of a step's stood in the source's disc, going up at half a cell a step.
        let k = self.fine as f32;
        if self.burst > 0 { self.points as f32 / (4. * (self.from * 2.6 * k).powi(3)) } else { a_step / (std::f32::consts::PI * (self.from.max(0.6) + 0.5).powi(2) * k * k * 0.6 * k) }
    }
}

/// How far the nearest of points strewn about is, one to each unit of room.
pub(crate) fn balls(p: V3, seed: u32) -> f32 {
    let i = p.map(f32::floor);
    let f: V3 = std::array::from_fn(|k| p[k] - i[k]);
    let i = i.map(|x| x as i32 as u32);
    let mut near = 9f32;
    for k in 0..27u32 {
        let o = [k % 3, k / 3 % 3, k / 9];
        let c: [u32; 3] = std::array::from_fn(|a| i[a].wrapping_add(o[a]).wrapping_sub(1));
        let h = hash(c[0].wrapping_mul(0x9e37_79b1) ^ c[1].wrapping_mul(0x85eb_ca77) ^ c[2].wrapping_mul(0xc2b2_ae3d) ^ seed);
        let d: V3 = std::array::from_fn(|a| o[a] as f32 - 1. + 0.1 + 0.8 * (h >> (10 * a) & 1023) as f32 / 1023. - f[a]);
        near = near.min(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    }
    near.sqrt()
}

/// One step of a bell each way: single points no longer show.
fn softened(v: Vec<f32>, n: [usize; 3]) -> Vec<f32> {
    let [w, h, d] = n;
    let pass = |v: &[f32], step: usize, at: &(dyn Fn(usize) -> (bool, bool) + Sync)| -> Vec<f32> {
        (0..v.len()).into_par_iter().with_min_len(8192).map(|i| {
            let (low, high) = at(i);
            v[i] * 0.5 + if low { 0. } else { v[i - step] * 0.25 } + if high { 0. } else { v[i + step] * 0.25 }
        }).collect()
    };
    let v = pass(&v, 1, &|i| (i % w == 0, i % w + 1 == w));
    let v = pass(&v, w, &|i| (i / w % h == 0, i / w % h + 1 == h));
    pass(&v, w * h, &|i| (i / (w * h) == 0, i / (w * h) + 1 == d))
}

/// One of the bursts something goes off in: where from the middle, how wide, and how fast it is thrown.
struct Burst {
    off: V3,
    wide: f32,
    /// From which step on, and until which.
    on: [usize; 2],
    way: V3,
}

impl Burst {
    /// How much of all it has: a large one more, and the one in the middle less, which has nowhere to go.
    fn room(&self) -> f32 {
        self.wide.powf(2.2) * if self.way == [0.; 3] { 0.4 } else { 1. }
    }
}

/// A point of smoke: where it is, when it was let go, how it last went, and which way it strays.
#[derive(Debug, Clone, Copy)]
pub struct Point {
    pub at: [f32; 3],
    pub born: f32,
    pub went: [f32; 3],
    pub off: [f32; 3],
    /// How long it lasts, over the usual.
    pub long: f32,
    /// How long what it is in a clump with lasts, over the usual.
    pub lives: f32,
}

/// The points at one step, for what wants to know how they move.
pub struct Moved<'a> {
    of: &'a Plume,
    points: &'a [Point],
    step: usize,
}

impl Moved<'_> {
    /// Sums over all points there still are, in whole numbers so that threads do not matter: `to` is told
    /// where one is and how fast it goes in a step, by the cloud's own measure, and how much of it is
    /// left, and says which of `n` sums it adds to.
    pub fn sums(&self, n: usize, to: impl Fn([f32; 3], [f32; 3], f32) -> Option<(usize, [i64; 3])> + Sync) -> Vec<[i64; 3]> {
        let (src, k) = (self.of.source(), 1. / self.of.high());
        self.points.par_chunks(1 << 17).map(|part| {
            let mut all = vec![[0i64; 3]; n];
            for p in part {
                let [w, _] = self.of.left(p, self.step);
                if w > 0.02 {
                    if let Some((i, v)) = to(std::array::from_fn(|i| (p.at[i] - src[i]) * k), p.went.map(|x| x * k), w) {
                        (0..3).for_each(|j| all[i][j] += v[j]);
                    }
                }
            }
            all
        }).reduce(|| vec![[0i64; 3]; n], |mut a, b| { a.iter_mut().zip(b).for_each(|(a, b)| (0..3).for_each(|k| a[k] += b[k])); a })
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::fluid::walls::tests::block;

    fn small() -> Plume {
        Plume { n: [32, 32, 64], fine: 2, points: 60_000, ..Plume::named("smoke").unwrap() }
    }

    fn there(from: usize, tris: Vec<[V3; 3]>) -> Stand<'static> {
        Stand { from, key: *blake3::hash(format!("{tris:?}").as_bytes()).as_bytes(), tris: Box::new(move || tris.clone()), was: None, drift: [0.; 3] }
    }

    /// How much of it is where, by its places' middles.
    fn sum(c: &Cloud, at: impl Fn(V3) -> bool) -> f32 {
        c.thick.iter().enumerate().filter(|(i, _)| at([i % c.n[0], i / c.n[0] % c.n[1], i / (c.n[0] * c.n[1])].iter().zip(c.lo).map(|(q, lo)| lo + (*q as f32 + 0.5) * c.step).collect::<Vec<_>>().try_into().unwrap())).map(|t| t.1).sum()
    }

    #[test]
    fn smoke_spreads_under_a_ceiling_and_none_gets_through() {
        let p = small();
        // As thin as paper, so that every point of it that got through would be seen above.
        let tris = block([-3., -3., 0.3], [3., 3., 0.302]);
        let roofs = p.roofs(&tris);
        assert!(roofs.iter().all(|r| (r - 0.3 * p.high()).abs() < 0.1), "{roofs:?}");
        let low = p.clone().under(&roofs);
        assert!(low.n[0] > p.n[0] && low.n[2] < p.n[2] && (low.high() - p.high()).abs() < 1e-3, "{:?}", low.n);
        let open = p.at(&[160], &[]).remove(0);
        let shut = low.at(&[160], &[there(0, tris.clone())]).remove(0);
        // A point is spread over the places round it, two at most.
        let up = 0.302 + shut.step * 2.;
        assert_eq!(sum(&shut, |q| q[2] > up), 0.);
        assert!(sum(&open, |q| q[2] > up) > 0.2 * sum(&open, |_| true));
        let wide = |c: &Cloud| (sum(c, |q| q[2] > 0.15 && q[2] < 0.3 && q[0].hypot(q[1]) > 0.2)) / sum(c, |q| q[2] > 0.15 && q[2] < 0.3);
        assert!(wide(&shut) > 2. * wide(&open) + 0.1, "{} and {}", wide(&shut), wide(&open));
        // A hole in what is above: nothing is a ceiling.
        assert!(p.roofs(&block([0.05, -3., 0.3], [3., 3., 0.4]))[0].is_infinite());
        assert_eq!(p.clone().under(&[f32::INFINITY; WIDTHS]), p);
        // The same on one thread, and kept by what stood there.
        let alone = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| { let mut out = None; low.blow(&[160], &[there(0, tris.clone())], |_, c, _| out = Some(c)); out.unwrap() });
        assert_eq!(alone.thick, shut.thick);
        assert!(Arc::ptr_eq(&shut, &low.at(&[160], &[there(0, tris)])[0]));
    }

    #[test]
    fn what_goes_through_smoke_takes_it_along_and_smoke_stays_behind_what_it_comes_from() {
        let p = small();
        // How far aside it is, on the whole, in a band of heights.
        let aside = |c: &Cloud, k: usize, lo: f32, hi: f32| {
            let mut sum = [0f32; 2];
            for (i, t) in c.thick.iter().enumerate() {
                let q: V3 = std::array::from_fn(|k| c.lo[k] + ([i % c.n[0], i / c.n[0] % c.n[1], i / (c.n[0] * c.n[1])][k] as f32 + 0.5) * c.step);
                if q[2] > lo && q[2] < hi { sum = [sum[0] + t * q[k], sum[1] + t] }
            }
            sum[0] / sum[1].max(1e-9)
        };
        // A paddle that sweeps across, a cell or so a step.
        let at = |s: usize| block([-0.30 + 0.018 * (s as f32 - 120.), -0.12, 0.25], [-0.26 + 0.018 * (s as f32 - 120.), 0.12, 0.45]);
        let sweep = |pulls: bool| -> Vec<Stand<'static>> { (120..150).step_by(2).map(|s| Stand { was: pulls.then(|| (2., Box::new(move || at(s - 2)) as Tris<'static>)), ..there(s, at(s)) }).collect() };
        let (with, only) = (p.at(&[150], &sweep(true)).remove(0), p.at(&[150], &sweep(false)).remove(0));
        let (a, b) = (aside(&with, 0, 0.2, 0.5), aside(&only, 0, 0.2, 0.5));
        assert!(a > b + 0.01, "dragged to {a}, and only parted to {b}");
        assert!(with.thick.iter().all(|x| x.is_finite()));
        // Its source goes to one side: what it let go is on the other.
        let stood = |drift: V3| p.at(&[150], &[Stand { drift, ..there(60, Vec::new()) }]).remove(0);
        let (still, left) = (stood([0.; 3]), stood([0.002, 0., 0.]));
        assert!(still.thick == p.at(&[150], &[]).remove(0).thick);
        assert!(aside(&left, 0, 0.3, 0.8) < aside(&still, 0, 0.3, 0.8) - 0.04, "{} {}", aside(&left, 0, 0.3, 0.8), aside(&still, 0, 0.3, 0.8));
        // While the lens is open it goes up: as much of it, less sharp.
        let open = Plume { shutter: 6., ..p.clone() }.at(&[150], &[]).remove(0);
        let shut = p.at(&[150], &[]).remove(0);
        let all = |c: &Cloud| c.thick.iter().sum::<f32>();
        assert!((all(&open) / all(&shut) - 1.).abs() < 0.05, "{} {}", all(&open), all(&shut));
        let sharp = |c: &Cloud| c.thick.iter().map(|x| x * x).sum::<f32>();
        assert!(sharp(&open) < 0.97 * sharp(&shut), "{} {}", sharp(&open), sharp(&shut));
    }

    #[test]
    fn smoke_goes_round_what_comes_in_its_way() {
        let p = small();
        let bar = || block([-0.4, -0.06, 0.3], [0.4, 0.06, 0.42]);
        let c = p.at(&[150], &[there(0, bar())]).remove(0);
        let s = c.step * 2.;
        assert_eq!(sum(&c, |q| q[0].abs() < 0.4 - s && q[1].abs() < 0.06 - s && q[2] > 0.3 + s && q[2] < 0.42 - s), 0., "none in it");
        assert!(sum(&c, |q| q[2] > 0.5) > 0.05 * sum(&c, |_| true), "it goes on above");
        // Put there late, what was in its place is moved out of it; and what it is until then is as with nothing there.
        let late = p.at(&[100, 121], &[there(110, bar())]);
        assert!(Arc::ptr_eq(&late[0], &p.at(&[100], &[])[0]));
        assert_eq!(sum(&late[1], |q| q[0].abs() < 0.4 - s && q[1].abs() < 0.06 - s && q[2] > 0.3 + s && q[2] < 0.42 - s), 0.);
        // From within something that goes up out of the box, it goes as if nothing were there.
        let lost = p.at(&[60], &[there(0, block([-0.2, -0.2, -0.5], [0.2, 0.2, 3.]))]).remove(0);
        assert!(lost.lost && lost.thick == p.at(&[60], &[])[0].thick);
    }

    #[test]
    fn what_goes_off_by_the_ground_is_uneven_and_stays_over_it() {
        let p = Plume { n: [48, 48, 56], fine: 1, points: 90_000, from: 4.5, ground: 3.6, ..Plume::named("blast").unwrap() };
        let floor = -p.ground / p.tall();
        let c = p.at(&[8], &[]).remove(0);
        assert!((0..c.n[2]).all(|z| c.lo[2] + (z as f32 + 1.) * c.step > floor || c.thick[z * c.n[0] * c.n[1]..(z + 1) * c.n[0] * c.n[1]].iter().all(|t| *t == 0.)), "some of it is in the ground");
        // How far it reaches to each side in its first moment: no dome, which reaches as far everywhere.
        let mut far = [0f32; 12];
        for i in (0..c.thick.len()).filter(|i| c.thick[*i] > 0.05) {
            let q: V3 = std::array::from_fn(|k| c.lo[k] + ([i % c.n[0], i / c.n[0] % c.n[1], i / (c.n[0] * c.n[1])][k] as f32 + 0.5) * c.step);
            let a = (q[1].atan2(q[0]) / std::f32::consts::TAU + 0.5).clamp(0., 0.999);
            far[(a * 12.) as usize] = far[(a * 12.) as usize].max(q[0].hypot(q[1]));
        }
        let (least, most) = (far.iter().fold(f32::MAX, |a, b| a.min(*b)), far.iter().fold(0f32, |a, b| a.max(*b)));
        assert!(most > 0. && least < most * 0.8, "{far:?}");
        // It rises, and leans as it does.
        let mid = |p: &Plume, s: usize| { let c = p.at(&[s], &[]).remove(0); let all: f32 = c.thick.iter().sum(); [0, 2].map(|k| c.thick.iter().enumerate().map(|(i, t)| t * (c.lo[k] + [i % c.n[0], 0, i / (c.n[0] * c.n[1])][k] as f32 * c.step)).sum::<f32>() / all.max(1e-6)) };
        let (early, late, still) = (mid(&p, 8), mid(&p, 40), mid(&Plume { lean: 0., ..p.clone() }, 40));
        assert!(late[1] > early[1] + 0.04 && late[0] > still[0] + 0.01, "{early:?} {late:?} {still:?}");
    }

    #[test]
    fn what_bursts_shows_no_box() {
        let p = Plume { n: [48, 48, 56], fine: 1, points: 90_000, from: 4.5, ..Plume::named("explosion").unwrap() };
        for step in [60, 110] {
            let c = p.at(&[step], &[]).remove(0);
            let wide: Vec<usize> = (0..c.n[2]).map(|z| (0..c.n[0]).filter(|x| (0..c.n[1]).any(|y| c.thick[(z * c.n[1] + y) * c.n[0] + x] > 0.02)).count()).collect();
            let (most, top) = (*wide.iter().max().unwrap(), wide.iter().rposition(|w| *w > 0).unwrap());
            assert!(most > 8 && wide[top] * 5 < most * 3, "after {step} its top is {} wide, and it {most}", wide[top]);
        }
    }
}
