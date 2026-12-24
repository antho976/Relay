//! Gothic stonework of any size: portals with their orders, shafts and gable, windows with tracery,
//! clustered piers, pinnacles. All of it is lines on a wall's face with a moulding led along them, so a
//! door of three metres and one of sixty are the same drawing. Seen from in front, x is to the right, z up
//! and -y comes towards you. Its fine stone is a cover's (`tex.cover("Stone", "dark masonry")`).

use super::kit::{Cut, Works};
use crate::model::curve::{inner, minus, outer, small};
use crate::model::Skin;
use relay_mesh::math::{D3, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::f64::consts::{PI, TAU};

type D2 = [f64; 2];

/// `art_spec("buildings")`.
pub const SPEC: &str = r##"Carved stone of any size, each a kit: a.add(it, mats={"Stone": "Wall"}). Fronts look to -y, middles are on x = 0, feet on z = 0.
world.portal(height=12, width, depth, orders=5, petals=12, wall=0, gable=True, piers=True, ring=True, open=False, point=1)   Stone, Carved, Light
  steps with shafts, capitals and leaves going in; a rose over two doors; gable, crockets, piers, pinnacles. orders: how many steps.
  "Light" shines through the rose, warm; material("Light", glow="#8fdcff", power=5) says other. wall= metres of plain wall to each side: into a rock's hollow.
world.window(height=5, width, lights=4, depth, wall=0, point=1)   tracery: Stone, Carved, Glass   ring=True, lights=1: a rose fills it
world.tower(height=30, width, sides=8, roof="spire"|"crown"|"battlements"|"flat", storeys, lit=0)   Stone, Carved, Slate, Glass
world.castle(height=110, width, length, towers=28, roof=, on=rock, lit=0)   a whole one, its gate to -y. on=: built down the flanks of that rock
world.aqueduct(length=120, height, arches, tiers, point=.5)   along x; root= metres its piers go on under the ground (towers and castles too)
  lit=.3: that share of the windows is "Light". Towers and castles are 20,000 to 400,000 triangles, for Nanite.
world.house(kind="timber"|"stone"|"brick"|"plaster", width=5.6, depth=8, storeys=3, height=2.7, roof="slate"|"shingle"|"clay", front="gable"|"eaves", ridge, jetty,
  lit=0, shop=False, age=.2 (.3 at most))   a town house, every seed another: Plaster Beams Stone Mortar Brick Slate Wood (doors, shutters) Glass Lamp Iron Clay
world.pier("pier"|"pinnacle", height, width)   Carved (a pinnacle: Stone too)
world.temple(height=8, width, length, columns=3, lights=4, roof=False)   steps, arches on piers, a back wall with a door of tracery
world.paving(length=10, width, kind="rings"|"squares"|"flags", drains=1, slab=1.1, line, age=.35)   Stone, Inlay, Mortar, Drain; its top on z = 0
  Lay it on a place's level ground a hand up: p.put(floor, at=(x, y), z=.05)
world.kit({"Stone": solid, "Wood": solid}) or world.kit([kit, kit.move(at, rot, scale)])   many as one kit
world.ruin(kit or solid, gone=.35, seed, bites, tilt=0, sunk=0, rubble=1, stone=.42)   any building broken: its top off in steps of whole stones,
  bites out of its sides, fallen pieces and rubble at its foot. tilt= degrees (or (x, y)), sunk= metres in the ground. Same materials.
  Glass goes first. Ivy on it: world.ivy(on=r.solid("Stone")).
Covers: "masonry" (blocks in courses) for Stone, "carved" for Carved; "dark masonry" and "dark carved"; overgrown: "mossy masonry",
"mossy ruin". Black lines: tex.cover("Inlay", tex.like("slate", color="#17181a")).
```
tex.cover("Stone", "mossy masonry"); tex.cover("Carved", "mossy ruin")
gate = Asset("SM_Gate")
gate.add(world.ruin(world.portal(20), gone=.45, tilt=5, sunk=1.5))
gate.done(collide="mesh")
```"##;

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Gothic {
    pub what: String,
    /// Across, deep and high, all of it.
    pub size: D3,
    pub seed: u64,
    /// How many steps go into the wall round it.
    pub orders: u32,
    /// How many lights a window has, and how many petals a ring.
    pub lights: u32,
    pub petals: u32,
    /// How pointed: 1 is struck from its own feet, .5 is round.
    pub point: f64,
    pub ring: bool,
    pub gable: bool,
    pub piers: bool,
    /// The wall it stands in goes so far to each side.
    pub wall: f64,
    /// Its doors stand open, and the light is behind them too.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub open: bool,
}

pub fn mats(what: &str) -> &'static [&'static str] {
    match what { "portal" => &["Stone", "Carved", "Light"], "window" => &["Stone", "Carved", "Glass"], "temple" => &["Stone", "Carved", "Slate"], "pinnacle" => &["Stone", "Carved"], _ => &["Carved"] }
}

pub(super) const HEWN: Cut = Cut { bevel: 0.03, rough: 0., bulge: 0., grain: 0, knock: 0. };

/// An arch struck from two middles at the height of its feet.
#[derive(Clone, Copy)]
pub(super) struct Arch { pub half: f64, pub foot: f64, pub spring: f64, pub r: f64, pub x: f64 }

impl Arch {
    pub fn new(half: f64, foot: f64, spring: f64, point: f64) -> Arch {
        Arch { half, foot, spring, r: (half * 2. * point).max(half), x: 0. }
    }

    pub fn top(&self, out: f64) -> f64 {
        self.spring + ((self.r + out).powi(2) - (self.r - self.half).powi(2)).max(0.).sqrt()
    }

    /// The line `out` metres round it, from its left foot over its top to its right one: `seg` bits a side, and
    /// the heights a jamb has places at.
    pub fn line(&self, out: f64, seg: usize, jamb: &[f64]) -> Vec<D2> {
        let far = ((self.r - self.half) / (self.r + out)).clamp(-1., 1.).acos();
        let mut half: Vec<D2> = jamb.iter().map(|z| [self.half + out, *z]).collect();
        half.extend((0..=seg).map(|i| { let a = far * i as f64 / seg as f64; [self.half - self.r + (self.r + out) * a.cos(), self.spring + (self.r + out) * a.sin()] }));
        let left = half.iter().map(|p| [self.x - p[0], p[1]]);
        left.chain(half.iter().rev().skip(1).map(|p| [self.x + p[0], p[1]])).collect()
    }

    pub fn plain(&self, out: f64, seg: usize) -> Vec<D2> { self.line(out, seg, &[self.foot]) }
}

fn ring(at: D2, r: f64, seg: usize) -> Vec<D2> {
    (0..seg).map(|i| { let a = TAU * i as f64 / seg as f64; [at[0] + r * a.sin(), at[1] + r * a.cos()] }).collect()
}

/// The outline of so many round lobes about a middle, their points inward.
fn foils(at: D2, r: f64, n: u32, turn: f64, seg: usize) -> Vec<D2> {
    let n = n.max(3) as f64;
    let s = (PI / n).sin();
    let (own, far) = (r * s / (1. + s) * 1.12, r / (1. + s) * 0.985);
    let open = PI / 2. + PI / n - 0.10;
    (0..n as usize).flat_map(|k| {
        let mid = turn + TAU * k as f64 / n;
        (0..=seg).map(move |i| { let a = mid - open + 2. * open * i as f64 / seg as f64; [at[0] + far * mid.sin() + own * a.sin(), at[1] + far * mid.cos() + own * a.cos()] })
    }).collect()
}

/// Twice what an outline holds, less than nothing where it goes with the clock.
fn turns(of: &[D2]) -> f64 {
    (0..of.len()).map(|i| { let (a, b) = (of[i], of[(i + 1) % of.len()]); a[0] * b[1] - b[0] * a[1] }).sum()
}

/// Right side out, whichever way it was drawn: what the faces hold is more than nothing.
pub(super) fn right(k: &mut Skin, from: usize) {
    let Some(o) = k.tris.get(from).map(|t| k.p[t[0] as usize].map(f64::from)) else { return };
    let held: f64 = k.tris[from..].iter().map(|t| { let [a, b, c] = t.map(|i| minus(k.p[i as usize].map(f64::from), o)); inner(a, outer(b, c)) }).sum();
    if held < 0. { for i in from..k.tris.len() { k.tris[i].swap(1, 2); k.uv.swap(i * 3 + 1, i * 3 + 2) } }
}

/// What is drawn on: a builder, its material, and where the drawing lies.
pub(super) struct Draw<'a> {
    pub w: &'a mut Works,
    pub part: usize,
    /// What the mouldings, shafts and leaves are of.
    pub carve: usize,
    pub at: &'a dyn Fn(D3) -> D3,
    pub fine: usize,
}

impl Draw<'_> {
    /// A closed section led along a line of the drawing: section x across the line to its right, y towards the front.
    /// `scale` makes it larger here and there.
    pub fn led(&mut self, line: &[D2], closed: bool, y: f64, section: &[D2], scale: &dyn Fn(usize) -> f64) {
        let n = line.len();
        if n < 2 { return }
        // Its ends are closed by which way round it is drawn.
        let round: Vec<D2>;
        let section = if turns(section) < 0. { round = section.iter().rev().copied().collect(); &round[..] } else { section };
        let m = section.len();
        let get = |i: isize| if closed { line[i.rem_euclid(n as isize) as usize] } else { line[i.clamp(0, n as isize - 1) as usize] };
        let mut rings: Vec<Vec<V3>> = Vec::with_capacity(n + 1);
        let mut us = vec![0f32];
        for i in 0..n + closed as usize {
            let (a, b, c) = (get(i as isize - 1), get(i as isize), get(i as isize + 1));
            let one = |a: D2, b: D2| { let d = [b[0] - a[0], b[1] - a[1]]; let l = d[0].hypot(d[1]); (l > 1e-9).then(|| [d[0] / l, d[1] / l]) };
            let (p, q) = (one(a, b), one(b, c));
            let (p, q) = (p.or(q).unwrap_or([0., 1.]), q.or(p).unwrap_or([0., 1.]));
            // Across at a corner is the mitre of its two sides.
            let s = [p[1] + q[1], -p[0] - q[0]];
            let l = s[0].hypot(s[1]).max(1e-6);
            let s = [s[0] / l, s[1] / l];
            let mitre = (1. / (s[0] * p[1] - s[1] * p[0]).max(0.4)).min(2.);
            let k = scale(i % n);
            rings.push(section.iter().map(|[u, v]| small((self.at)([b[0] + s[0] * u * k * mitre, y - v * k, b[1] + s[1] * u * k * mitre]))).collect());
            if i > 0 { us.push(us[i - 1] + (b[0] - a[0]).hypot(b[1] - a[1]) as f32) }
        }
        let mut vs = vec![0f32];
        for i in 0..m { let (a, b) = (section[i], section[(i + 1) % m]); vs.push(vs[i] + (b[0] - a[0]).hypot(b[1] - a[1]) as f32) }
        let k = &mut self.w.parts[self.carve];
        let from = k.tris.len();
        k.rings(&rings, &us, &vs, false);
        if !closed {
            for (at, end) in [(0, false), (rings.len() - 1, true)] { k.cap(&rings[at], section, end) }
        }
        right(&mut self.w.parts[self.carve], from);
        self.w.one(self.carve);
    }

    /// A bar of tracery: thin towards both sides, `half` wide and `deep` to each.
    pub fn bar(&mut self, line: &[D2], closed: bool, y: f64, half: f64, deep: f64) {
        self.led(line, closed, y, &[[-half, 0.], [-half * 0.72, deep * 0.55], [-half * 0.30, deep * 0.72], [-half * 0.26, deep], [half * 0.26, deep], [half * 0.30, deep * 0.72], [half * 0.72, deep * 0.55], [half, 0.], [half * 0.3, -deep], [-half * 0.3, -deep]], &|_| 1.);
    }

    /// A round moulding.
    pub fn roll(&mut self, line: &[D2], closed: bool, y: f64, r: f64, scale: &dyn Fn(usize) -> f64) {
        let n = (self.fine / 2).clamp(6, 14);
        let section: Vec<D2> = (0..n).map(|i| { let a = TAU * i as f64 / n as f64; [r * a.cos(), r * a.sin()] }).collect();
        self.led(line, closed, y, &section, scale);
    }

    /// A strip that stands out: square behind, moulded in front.
    pub fn mould(&mut self, line: &[D2], closed: bool, y: f64, half: f64, out: f64) {
        // Less than a hand wide, its hollows are the breadth of a finger.
        if half < 0.07 { return self.led(line, closed, y, &[[-half, -half * 0.3], [-half, out * 0.38], [-half * 0.42, out], [half * 0.42, out], [half, out * 0.38], [half, -half * 0.3]], &|_| 1.) }
        self.led(line, closed, y, &[[-half, -half * 0.3], [-half, out * 0.35], [-half * 0.62, out * 0.42], [-half * 0.50, out * 0.86], [-half * 0.22, out], [half * 0.22, out], [half * 0.50, out * 0.86], [half * 0.62, out * 0.42], [half, out * 0.35], [half, -half * 0.3]], &|_| 1.);
    }

    /// Leaves that curl off an edge, at so many places along a line; `up` is the way they climb.
    pub fn crockets(&mut self, a: D2, b: D2, y: f64, size: f64, n: usize) {
        let d = [b[0] - a[0], b[1] - a[1]];
        let l = d[0].hypot(d[1]).max(1e-9);
        let (d, side) = ([d[0] / l, d[1] / l], if d[0] >= 0. { [-d[1] / l, d[0] / l] } else { [d[1] / l, -d[0] / l] });
        for i in 0..n {
            let s = l * (i as f64 + 0.7) / (n as f64 + 0.4);
            let curl: [(f64, f64, f64); 7] = [(-0.35, 0., 0.42), (0.05, 0.42, 0.40), (0.42, 0.80, 0.36), (0.88, 0.96, 0.40), (1.18, 0.72, 0.36), (1.12, 0.42, 0.24), (0.92, 0.40, 0.10)];
            if size < 0.3 {
                let few = [curl[0], curl[2], curl[4], curl[6]];
                let line = few.map(|(u, v, _)| [a[0] + d[0] * (s + u * size) + side[0] * v * size, a[1] + d[1] * (s + u * size) + side[1] * v * size]);
                self.led(&line, false, y, &[[-0.5 * size * 0.42, 0.], [0., size * 0.38], [0.5 * size * 0.42, 0.], [0., -size * 0.38]], &|k| few[k].2 / 0.40);
                continue;
            }
            let line: Vec<D2> = curl.iter().map(|(u, v, _)| [a[0] + d[0] * (s + u * size) + side[0] * v * size, a[1] + d[1] * (s + u * size) + side[1] * v * size]).collect();
            let thick = size * 0.42;
            self.led(&line, false, y, &[[-0.55 * thick, 0.], [-0.3 * thick, thick * 0.9], [0.3 * thick, thick * 0.9], [0.55 * thick, 0.], [0.3 * thick, -thick * 0.9], [-0.3 * thick, -thick * 0.9]], &|k| curl[k].2 / 0.40);
        }
    }

    pub fn block(&mut self, lo: D3, hi: D3) {
        let least = (0..3).map(|k| hi[k] - lo[k]).fold(f64::MAX, f64::min);
        self.w.block(self.part, lo, hi, &Cut { bevel: (least * 0.06).min(0.25), ..HEWN }, self.at);
    }

    fn bud(&mut self, lo: D3, hi: D3) {
        let was = std::mem::replace(&mut self.part, self.carve);
        self.block(lo, hi);
        self.part = was;
    }

    /// A prism on x from the points of its side: (y, z).
    pub fn wedge(&mut self, x0: f64, x1: f64, side: &[D2]) {
        let at = self.at;
        self.w.slab(self.part, &[side.to_vec()], x0, x1, &|p: D3| at([p[1], p[0], p[2]]));
    }

    /// A little roof or gable: an outline seen from in front, from y0 to y1, of another part.
    pub fn wedge_front(&mut self, of: [D2; 3], y0: f64, y1: f64, part: usize) {
        self.w.slab(part, &[of.to_vec()], y0, y1, self.at);
    }

    /// A finial: a stalk, a ring of leaves and a bud.
    pub fn finial(&mut self, x: f64, y: f64, z: f64, h: f64) {
        let at = self.at;
        let prof: Vec<D2> = [(0., -0.1), (0.10, -0.1), (0.08, 0.15), (0.17, 0.22), (0.10, 0.28), (0.09, 0.42), (0.34, 0.52), (0.40, 0.60), (0.20, 0.64), (0.10, 0.70), (0.19, 0.80), (0.16, 0.90), (0., 1.)].map(|(r, z)| [r * h, z * h]).to_vec();
        let leaf = move |a: f64, i: usize| if (6..=8).contains(&i) { 0.72 + 0.28 * (4. * a).cos() } else { 1. };
        self.w.turned(self.carve, &prof, (self.fine * 2).clamp(12, 32), &leaf, &|p: D3| at([p[0] + x, p[1] + y, p[2] + z]));
    }

    /// A square shaft that ends in a steep little spire, its foot at `z`: `half` wide, `h` high in all.
    pub fn pinnacle(&mut self, x: f64, y: f64, z: f64, half: f64, h: f64) {
        let shaft = h * 0.42;
        self.block([x - half, y - half, z], [x + half, y + half, z + shaft]);
        self.block([x - half * 1.18, y - half * 1.18, z + shaft * 0.02], [x + half * 1.18, y + half * 1.18, z + shaft * 0.12]);
        self.block([x - half * 1.15, y - half * 1.15, z + shaft * 0.60], [x + half * 1.15, y + half * 1.15, z + shaft * 0.67]);
        let old = self.at;
        for q in 0..4 {
            let (s, c) = (PI / 2. * q as f64).sin_cos();
            let turned = move |p: D3| old([x + p[0] * c - p[1] * s, y + p[0] * s + p[1] * c, p[2]]);
            let mut d = Draw { w: self.w, part: self.part, carve: self.carve, at: &turned, fine: self.fine };
            // A gable on each side with a blind arch under it.
            d.w.slab(d.part, &[vec![[-half * 1.12, z + shaft * 0.98], [half * 1.12, z + shaft * 0.98], [0., z + shaft + half * 2.1]]], -half * 1.14, 0., &turned);
            for e in [-1., 1.] { d.mould(&[[e * half * 1.2, z + shaft * 0.97], [0., z + shaft + half * 2.25]], false, -half * 1.16, half * 0.10, half * 0.14) }
            let blind = Arch::new(half * 0.52, z + shaft * 0.14, z + shaft * 0.40, 1.1);
            if d.fine > 6 { d.mould(&blind.plain(0., d.fine / 2), false, -half, half * 0.10, half * 0.12) }
            // The spire's edge with its leaves.
            let turn = move |p: D3| { let k = std::f64::consts::FRAC_1_SQRT_2; turned([(p[0] - p[1]) * k, (p[0] + p[1]) * k, p[2]]) };
            if h > 0. && d.fine > 5 {
                let mut e = Draw { w: d.w, part: d.part, carve: d.carve, at: &turn, fine: d.fine };
                e.crockets([half * 1.24, z + shaft + half * 0.55], [half * 0.16, z + h * 0.93], 0., half * 0.42, ((h * 0.5 / (half * 0.9)) as usize).clamp(3, 9));
            }
        }
        let (a, b) = (z + shaft, z + h * 0.95);
        let foot = [[-half * 0.92, -half * 0.92], [half * 0.92, -half * 0.92], [half * 0.92, half * 0.92], [-half * 0.92, half * 0.92]];
        let rows: Vec<[D3; 4]> = [(a, 1.), (b, 0.07)].map(|(z, k)| foot.map(|p| (self.at)([x + p[0] * k, y + p[1] * k, z]))).to_vec();
        self.w.strap(self.part, &rows, &[0., b - a]);
        self.finial(x, y, z + h * 0.93, half * 1.5);
    }

    /// The bars of a window: `n` lights under it, each halved again, and a ring of lobes between every two.
    pub fn tracery(&mut self, a: &Arch, n: u32, y: f64, bar: f64, deep: f64) {
        let seg = self.fine;
        if n <= 1 {
            // One light: its own edge, and lobes in its head.
            let h = a.half - bar;
            if h > bar * 1.5 && self.fine > 6 {
                let (lo, hi) = ([a.x, a.spring + h * 0.10], a.top(0.) - bar * 1.5);
                let mut line = vec![[a.x - h, a.spring - h * 0.55]];
                let up = (hi - lo[1]) * 0.52;
                for (cx, cz, r, from, to) in [(-0.46, 0.06, 0.52, -PI * 0.62, PI * 0.42), (0., 1., 0.56, -PI * 0.52, PI * 0.52), (0.46, 0.06, 0.52, -PI * 0.42, PI * 0.62)] {
                    let mid = [a.x + cx * h, lo[1] + cz * up];
                    line.extend((0..=seg / 2).map(|i| { let t = from + (to - from) * i as f64 / (seg / 2) as f64; [mid[0] + r * h * t.sin(), mid[1] + r * h * t.cos()] }));
                }
                line.push([a.x + h, a.spring - h * 0.55]);
                self.bar(&line, false, y, bar * 0.55, deep * 0.7);
            }
            return;
        }
        let (many, step) = if n.is_multiple_of(2) { (2, n / 2) } else { (n, 1) };
        let own = a.half / many as f64;
        let point = a.r / (2. * a.half);
        // The lights stop where the ring over them has room.
        let drop = if many == 2 { own * 0.35 } else { a.half * 0.25 };
        let subs: Vec<Arch> = (0..many).map(|k| Arch { x: a.x + (2 * k + 1) as f64 * own - a.half, ..Arch::new(own, a.foot, a.spring - drop, point) }).collect();
        for s in &subs {
            self.bar(&s.plain(0., seg), false, y, bar, deep);
            self.tracery(s, step, y, bar * 0.72, deep * 0.8);
        }
        // The largest ring under the arch that clears its lights.
        let tall = |r: f64| a.spring + ((a.r - r - bar * 0.4).powi(2) - (a.r - a.half).powi(2)).max(0.).sqrt();
        let clear = |r: f64| { let z = tall(r); subs.iter().map(|s| { let side = if a.x >= s.x { 1. } else { -1. }; let c = [s.x + side * (s.half - s.r), s.spring]; if s.x == a.x { z - s.top(0.) - r } else { (a.x - c[0]).hypot(z - c[1]) - s.r - r } }).fold(f64::MAX, f64::min) };
        let (mut lo, mut hi) = (0., a.half * 0.98);
        for _ in 0..40 { let m = (lo + hi) / 2.; if clear(m) > bar * 0.4 { lo = m } else { hi = m } }
        if lo > bar * 2. {
            let at = [a.x, tall(lo)];
            self.bar(&ring(at, lo, seg * 2), true, y, bar, deep);
            let n = if lo > bar * 9. { 6 } else { 4 };
            self.bar(&foils(at, lo - bar * 0.8, n, 0., seg / 2), true, y, bar * 0.6, deep * 0.75);
            if n == 6 { self.bar(&ring(at, lo * 0.30, seg), true, y, bar * 0.6, deep * 0.75) }
        }
    }

    /// A round window: a hub, spokes with a lobed head between every two, and small eyes at its rim.
    pub fn rose(&mut self, at: D2, r: f64, n: u32, y: f64, bar: f64, deep: f64) {
        let seg = self.fine;
        let n = n.clamp(4, 32);
        self.bar(&ring(at, r, seg * 4), true, y, bar * 1.5, deep * 1.3);
        self.bar(&ring(at, r * 0.86, seg * 4), true, y, bar * 0.6, deep * 0.9);
        let hub = r * 0.24;
        self.bar(&ring(at, hub, seg * 2), true, y, bar * 1.1, deep);
        self.bar(&foils(at, hub - bar, 6, 0., seg / 2), true, y, bar * 0.5, deep * 0.7);
        let half = PI / n as f64;
        // Where the round heads between the spokes sit.
        let mid = r * 0.86 / (1. + half.sin()) * 0.985;
        let own = mid * half.sin();
        for k in 0..n {
            let a = TAU * k as f64 / n as f64;
            let to = |a: f64, q: f64| [at[0] + q * a.sin(), at[1] + q * a.cos()];
            self.bar(&[to(a, hub), to(a, mid)], false, y, bar * 0.75, deep * 0.9);
            let c = to(a + half, mid);
            let head: Vec<D2> = (0..=seg).map(|i| { let t = a + half - PI / 2. + PI * i as f64 / seg as f64; [c[0] + own * t.sin(), c[1] + own * t.cos()] }).collect();
            self.bar(&head, false, y, bar * 0.7, deep * 0.85);
            self.bar(&foils(c, own * 0.86, 4, a + half, seg / 3 + 2), true, y, bar * 0.45, deep * 0.6);
            let eye = r * 0.055;
            self.bar(&ring(to(a, r * 0.93), eye, seg.min(12)), true, y, bar * 0.45, deep * 0.6);
        }
    }

    /// The steps round an opening: into the wall from `y` 0 to `deep`, `wide` across them, a shaft in every nook that
    /// has a base and a capital, a row of carved leaves on every other face.
    fn orders(&mut self, a: &Arch, n: usize, wide: f64, deep: f64) {
        let (sw, sd) = (wide / n as f64, deep / n as f64);
        let seg = self.fine * 3 / 2;
        let least = sw.min(sd);
        let bead = least * 0.13;
        // Across it from the opening to the wall's face.
        let mut across: Vec<D2> = vec![[0., deep * 1.02]];
        for i in 0..n {
            let (u, y) = (i as f64 * sw, deep - (i + 1) as f64 * sd);
            // The edge between a side and its face is a bead with a groove on either side of it.
            across.extend([[u, y + bead * 3.4], [u + bead * 0.7, y + bead * 2.9], [u + bead * 0.7, y + bead * 2.2]]);
            across.extend((0..=6).map(|k| { let t = PI * 1.25 - (PI * 1.5) * k as f64 / 6.; [u + bead - bead * 1.0 * (t - PI * 0.25).sin().mul_add(1., 0.) * 1.0, y + bead - bead * (t - PI * 0.25).cos()] }));
            across.extend([[u + bead * 2.2, y + bead * 0.7], [u + bead * 2.9, y + bead * 0.7], [u + bead * 3.4, y], [u + sw, y]]);
        }
        across.push([wide * 1.001, deep * 1.02]);
        if turns(&across) < 0. { across.reverse() }
        let jamb = [a.foot];
        let lines: Vec<Vec<D2>> = across.iter().map(|p| a.line(p[0], seg, &jamb)).collect();
        let rings: Vec<Vec<V3>> = (0..lines[0].len()).map(|i| lines.iter().zip(&across).map(|(l, p)| small((self.at)([l[i][0], p[1], l[i][1]]))).collect()).collect();
        let mut us = vec![0f32];
        for w in lines[lines.len() / 2].windows(2) { us.push(us[us.len() - 1] + (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1]) as f32) }
        let mut vs = vec![0f32];
        for i in 0..across.len() { let (p, q) = (across[i], across[(i + 1) % across.len()]); vs.push(vs[i] + (q[0] - p[0]).hypot(q[1] - p[1]) as f32) }
        self.skin(&rings, &us, &vs, &across);
        // The shafts, from their bases through their capitals and on round the arch.
        let r = least * 0.27;
        let up = a.spring - a.foot;
        let (base, cap) = (r * 3.4, r * 4.2);
        let mut jamb = vec![a.foot, a.foot + base * 0.30, a.foot + base * 0.34, a.foot + base * 0.46, a.foot + base * 0.62, a.foot + base * 0.70, a.foot + base * 0.86, a.foot + base];
        let mut size = vec![1.75, 1.75, 1.45, 1.60, 1.45, 1.18, 1.32, 1.0];
        let rings = ((up / (r * 26.)) as usize).clamp(0, 6);
        for k in 1..=rings {
            let z = a.foot + base + (up - base - cap) * k as f64 / (rings + 1) as f64;
            for (d, s) in [(-0.8, 1.), (-0.55, 1.28), (-0.2, 1.16), (0., 1.38), (0.2, 1.16), (0.55, 1.28), (0.8, 1.)] { jamb.push(z + d * r); size.push(s) }
        }
        for (d, s) in [(0., 1.), (0.05, 1.28), (0.12, 1.28), (0.16, 1.06), (0.40, 1.20), (0.62, 1.55), (0.74, 1.92), (0.80, 1.60), (0.84, 2.0), (0.985, 2.0)] { jamb.push(a.spring - cap + cap * d); size.push(s) }
        let many = jamb.len();
        for i in 0..n {
            let (u, y) = ((i + 1) as f64 * sw - r * 1.02, deep - (i + 1) as f64 * sd - r * 1.02);
            let line = a.line(u, seg, &jamb);
            let len = line.len();
            let of = |k: usize| { let k = k.min(len - 1 - k); if k < many { size[k] } else { 1. } };
            self.roll(&line, false, y, r, &of);
            // Leaves on the capital's bell.
            if self.fine > 6 {
                for e in [-1., 1.] { for q in 0..5 {
                    let t = PI * (0.5 + 0.30 * (q as f64 - 2.));
                    let (cx, cy) = (e * (a.half + u) - e * r * 1.25 * t.cos() * 1.0, y - r * 1.25 * t.sin());
                    self.bud([cx - r * 0.26, cy - r * 0.26, a.spring - cap * 0.52], [cx + r * 0.26, cy + r * 0.26, a.spring - cap * 0.18]);
                } }
            }
            // Every face carries carving round the arch: buds in one, pointed teeth in the next.
            let own = sw * 0.17;
            let along = a.line(i as f64 * sw + bead * 3.4 + (sw - bead * 3.4 - r * 2.) * 0.5, seg * 4, &[]);
            let y = deep - (i + 1) as f64 * sd;
            let gap = own * if i % 2 == 0 { 2.9 } else { 2.2 };
            let mut left = gap / 2.;
            for w in along.windows(2) {
                let l = (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1]);
                left -= l;
                if left > 0. { continue }
                left += gap;
                let (c, d) = (w[0], [(w[1][0] - w[0][0]) / l, (w[1][1] - w[0][1]) / l]);
                if own < 1e-3 { continue }
                let put = |p: D2, out: f64| small((self.at)([c[0] + d[0] * p[0] + d[1] * p[1], y - out, c[1] + d[1] * p[0] - d[0] * p[1]]));
                let ring: Vec<D2> = if i % 2 == 0 { (0..8).map(|k| { let t = TAU * k as f64 / 8.; let q = own * if k % 2 == 0 { 1.15 } else { 0.55 }; [q * t.cos(), q * t.sin()] }).collect() } else { vec![[-own, -own], [own, -own], [own, own], [-own, own]] };
                let (low, top): (Vec<V3>, V3) = (ring.iter().map(|p| put(*p, -own * 0.1)).collect(), put([0., 0.], own * if i % 2 == 0 { 0.95 } else { 1.1 }));
                let mid: Vec<V3> = ring.iter().map(|p| put(p.map(|x| x * if i % 2 == 0 { 0.72 } else { 0.62 }), own * if i % 2 == 0 { 0.62 } else { 0.36 })).collect();
                let k = &mut self.w.parts[self.carve];
                let n = ring.len();
                let ids: Vec<u32> = low.iter().chain(&mid).chain([&top]).map(|p| k.point(*p)).collect();
                let uv = |k: usize| { let p = if k < 2 * n { ring[k % n].map(|x| x * if k < n { 1. } else { 0.65 }) } else { [0., 0.] }; [(p[0] + c[0]) as f32, (p[1] + c[1]) as f32] };
                let from = k.tris.len();
                for q in 0..n {
                    let (b, c) = (q, (q + 1) % n);
                    for t in [[b, c, n + c], [b, n + c, n + b], [n + b, n + c, 2 * n]] { k.tri(t.map(|x| ids[x]), t.map(uv)) }
                    if q > 0 && q + 1 < n { let t = [0, c, b]; k.tri(t.map(|x| ids[x]), t.map(uv)) }
                }
                right(k, from);
                self.w.one(self.carve);
            }
        }
        // One course over the capitals and one under the bases ties them together.
        let step = |more: f64, z0: f64, z1: f64, d: &mut Self| {
            for e in [-1., 1.] {
                let mut out: Vec<D2> = vec![[a.half + wide + least * 0.05, deep * 1.02], [a.half - more, deep * 1.02]];
                for i in 0..n {
                    let (u, y) = (i as f64 * sw, deep - (i + 1) as f64 * sd);
                    out.push([a.half + u - more, y - more]);
                    if i + 1 < n { out.push([a.half + u + sw - more, y - more]) }
                }
                out.push([a.half + wide + least * 0.05, deep - n as f64 * sd - more]);
                let at = d.at;
                d.w.slab(d.carve, &[out.iter().map(|p| [p[0] * e, p[1]]).collect()], z0, z1, &|p: D3| at([p[0], p[2], p[1]]));
            }
        };
        step(least * 0.16, a.spring - r * 0.05, a.spring + r * 0.85, self);
        step(least * 0.07, a.spring + r * 0.85, a.spring + r * 1.3, self);
        step(least * 0.30, a.foot - r, a.foot + r * 1.5, self);
        step(least * 0.18, a.foot + r * 1.5, a.foot + r * 2.4, self);
    }

    /// Rows of one section, closed at both ends and right side out.
    fn skin(&mut self, rows: &[Vec<V3>], us: &[f32], vs: &[f32], section: &[D2]) {
        let k = &mut self.w.parts[self.carve];
        let from = k.tris.len();
        k.rings(rows, us, vs, false);
        for (at, end) in [(0, false), (rows.len() - 1, true)] { k.cap(&rows[at], section, end) }
        right(k, from);
        self.w.one(self.carve);
    }

    /// A pier against a wall: stages that step back over slopes, a blind arch on each, a pinnacle on top.
    fn buttress(&mut self, x: f64, half: f64, out: f64, top: f64, stages: usize) {
        let mut z = 0.;
        for k in 0..stages {
            let t = k as f64 / stages as f64;
            let (h, o) = (half * (1. - 0.16 * t), out * (1. - 0.45 * t));
            let next = top * (k + 1) as f64 / stages as f64;
            self.block([x - h, -o, z - 0.02 * top], [x + h, out * 0.6, next]);
            // Its slope back to the next one.
            let (o2, s) = (out * (1. - 0.45 * (t + 1. / stages as f64)), out * 0.42);
            let lip = half * 0.10;
            self.wedge(x - h - lip, x + h + lip, &[[-o - lip, next - s * 0.20], [out * 0.6, next - s * 0.20], [out * 0.6, next + s], [-o2 * 0.98, next + s], [-o - lip, next]]);
            self.block([x - h * 1.10, -o - h * 0.10, z + (next - z) * 0.035 - 0.02 * top * (k == 0) as u8 as f64], [x + h * 1.10, out * 0.6, z + (next - z) * 0.075]);
            if self.fine > 6 {
                let (a, b) = (z + (next - z) * 0.12, z + (next - z) * 0.70);
                for e in [-0.5, 0.5] {
                    let blind = Arch { x: x + e * h, ..Arch::new(h * 0.34, a, b, 1.15) };
                    self.mould(&blind.plain(0., self.fine / 2), false, -o, h * 0.055, h * 0.09);
                }
                let head = Arch { x, ..Arch::new(h * 0.88, a, b + h * 0.30, 1.0) };
                self.mould(&head.plain(0., self.fine / 2), false, -o, h * 0.07, h * 0.13);
                self.roll(&foils([x, head.top(0.) - h * 0.72], h * 0.26, 4, 0., self.fine / 3 + 2), true, -o, h * 0.045, &|_| 1.);
            }
            z = next;
        }
        self.pinnacle(x, out * 0.05, top, half * 0.72, half * 5.6);
    }
}

fn portal(w: &mut Works, g: &Gothic, fine: usize) {
    let [wide, deep, high] = g.size;
    let id = |p: D3| p;
    let mut d = Draw { w, part: 0, carve: 1, at: &id, fine };
    let pier = if g.piers { wide * 0.075 } else { 0. };
    let span = wide / 2. - pier * 2.;
    let n = g.orders.max(1) as usize;
    let all = span * 0.95;
    let across = all * (0.10 * n as f64).min(0.52);
    let half = all - across;
    let wall = high * if g.gable { 0.74 } else { 0.98 };
    // Its feet stand on the ground, and it springs so high that its last order ends under the wall's top.
    let mut a = Arch::new(half, 0., 0., g.point);
    a.spring = (high * if g.gable { 0.665 } else { 0.90 } - a.top(across)).max(high * 0.16);
    let into = deep * 0.72;
    d.orders(&a, n, across, into);
    // The wall it is in.
    let hole = a.plain(across, fine * 3 / 2);
    let out = wide / 2. + g.wall;
    let mut face = vec![[-out, 0.], [-(a.half + across), 0.]];
    face.extend(hole.iter().skip(1).take(hole.len() - 2).copied());
    face.extend([[a.half + across, 0.], [out, 0.], [out, wall], [-out, wall]]);
    d.w.slab(0, &[face], 0., deep, &id);
    // The hood over it.
    let r = across / n as f64;
    let hood: Vec<D2> = a.line(across + r * 0.16, fine * 3 / 2, &[a.spring - r * 0.8]);
    d.mould(&hood, false, 0., r * 0.17, r * 0.42);
    // What stands in it: a plate with doors under a round window.
    let (y0, y1) = (into, into + deep * 0.12);
    let bar = half * 0.030;
    if g.ring {
        let rr = half * 0.80;
        let gap = half * 0.11;
        let lift = ((a.r - rr - gap).powi(2) - (a.r - a.half).powi(2)).max(0.).sqrt();
        let c = [0., a.spring + lift];
        let sill = c[1] - rr - gap * 1.2;
        let door = |x: f64, h: f64| { let mut q = Arch { x, ..Arch::new(h, 0., 0., 1.0) }; q.spring = sill - gap - q.top(0.); q };
        let own = half * 0.40;
        let doors: Vec<Arch> = [-1., 1.].map(|e| door(e * half * 0.49, own)).into_iter().filter(|q| q.spring > own * 0.5).collect();
        // Its outline goes up round the doors on its way back.
        let mut plate = a.plain(r * 0.10, fine * 3 / 2);
        for q in doors.iter().rev() { plate.extend(q.plain(0., fine).into_iter().rev()) }
        d.w.slab(0, &[plate, ring(c, rr, fine * 4)], y0, y1, &id);
        d.rose(c, rr, g.petals, y0 + bar * 0.4, bar, bar * 1.5);
        d.roll(&ring(c, rr + bar * 2.4, fine * 4), true, y0, bar * 0.9, &|_| 1.);
        for q in &doors {
            d.mould(&q.plain(bar * 1.2, fine), false, y0, bar * 1.1, bar * 2.0);
            d.roll(&q.plain(bar * 3.4, fine), false, y0, bar * 0.7, &|_| 1.);
        }
        d.mould(&[[-half, sill], [half, sill]], false, y0, bar * 1.6, bar * 2.6);
        // The post between the doors, with a shaft before it.
        if doors.len() == 2 {
            let h = half * 0.05;
            let top = doors[0].spring;
            d.roll(&[[0., -0.01 * high], [0., top * 0.04], [0., top * 0.07], [0., top * 0.90], [0., top * 0.93], [0., top * 0.99], [0., top]], false, y0 - h * 0.6, h, &|k| [1.7, 1.7, 1., 1., 1.25, 1.8, 1.8][k]);
        }
        // Eyes and lobes in the corners the ring leaves.
        for e in [-1., 1.] {
            let q = [e * half * 0.80, sill + gap * 1.8];
            if (q[0].hypot(q[1] - c[1])) > rr + half * 0.12 { d.bar(&foils(q, half * 0.10, 3, 0., fine / 3 + 2), true, y0, bar * 0.5, bar) }
        }
        // The light behind it.
        let mut disc = ring(c, rr * 0.985, fine * 4);
        disc.reverse();
        d.w.slab(2, &[disc], y0 + deep * 0.075, y0 + deep * 0.085, &id);
        for q in doors.iter().filter(|_| g.open) { d.w.slab(2, &[q.plain(-bar * 0.2, fine)], y0 + deep * 0.095, y0 + deep * 0.105, &id) }
    }
    // Courses across the wall.
    d.mould(&[[-out, wall * 0.985], [out, wall * 0.985]], false, 0., high * 0.010, high * 0.022);
    if g.gable {
        let foot = a.spring + (a.top(across) - a.spring) * 0.42;
        let half = span * 1.02;
        let (y0, y1) = (-r * 0.45, r * 0.4);
        let edge = a.line(across + r * 0.33, fine * 3 / 2, &[foot]);
        let mut tri = vec![[-half, foot]];
        // Only the bit of the arch over the gable's feet bites into it.
        tri.extend(edge.iter().filter(|p| p[1] >= foot - 1e-9 && p[0].abs() < half * 0.985).copied());
        tri.extend([[half, foot], [0., high * 0.955]]);
        d.w.slab(0, &[tri], y0, y1, &id);
        for e in [-1., 1.] {
            let (p, q) = ([e * half * 1.03, foot - high * 0.004], [0., high * 0.962]);
            d.mould(&[p, q], false, (y0 + y1) / 2., r * 0.22, r * 0.72);
            d.crockets(p, q, (y0 + y1) / 2., r * 0.62, ((high * 0.45 / (r * 1.5)) as usize).clamp(5, 16));
        }
        d.finial(0., (y0 + y1) / 2., high * 0.945, high * 0.055);
        // A ring of lobes in the gable, and one on each side under it.
        let room = high * 0.955 - a.top(across);
        let c = [0., a.top(across) + room * 0.36];
        let own = (room * 0.20).min(half * 0.2);
        d.mould(&ring(c, own, fine * 2), true, y0, r * 0.10, r * 0.24);
        d.roll(&foils(c, own * 0.86, 6, 0., fine / 3 + 2), true, y0, r * 0.075, &|_| 1.);
        // The wall's top over it, pierced.
        let (rail, step) = (high * 0.050, high * 0.034);
        let many = (2. * out / step) as usize;
        for k in 0..many {
            let x = -out + 2. * out * (k as f64 + 0.5) / many as f64;
            let h = out / many as f64;
            let q = Arch { x, ..Arch::new(h * 0.86, wall, wall + rail * 0.48, 1.) };
            d.bar(&q.plain(0., (fine / 3).max(2)), false, deep * 0.12, h * 0.20, h * 0.34);
        }
        d.block([-out, deep * 0.12 - step * 0.35, wall + rail * 0.94], [out, deep * 0.12 + step * 0.35, wall + rail * 1.16]);
        // Tall blind lights on the wall between the gable and its piers.
        if fine > 6 {
            for e in [-1., 1.] { for k in 0..3 {
                let x = e * (span * 0.98 - k as f64 * span * 0.105);
                let foot = foot + (high * 0.955 - foot) * (1. - x.abs() / half).max(0.) + high * 0.035;
                if foot > wall * 0.90 { continue }
                let h = span * 0.045;
                let mut q = Arch { x, ..Arch::new(h, foot, 0., 1.1) };
                q.spring = wall * 0.955 - q.top(0.);
                if q.spring > foot { d.mould(&q.plain(0., fine / 2), false, 0., h * 0.16, h * 0.30) }
            } }
        }
    }
    if g.piers {
        for e in [-1., 1.] { d.buttress(e * (wide / 2. - pier), pier, deep * 0.34 + pier * 0.6, wall * 0.98, 4) }
    }
}

fn window(w: &mut Works, g: &Gothic, fine: usize, id: &dyn Fn(D3) -> D3, glass: Option<usize>) {
    let [wide, deep, high] = g.size;
    let frame = (wide * 0.075).min(deep * 0.8);
    let half = wide / 2. - frame;
    let mut a = Arch::new(half, frame * 0.9, 0., g.point);
    a.spring = high - frame - a.top(0.);
    let n = g.orders.max(1) as usize;
    let mut d = Draw { w, part: 0, carve: 1, at: id, fine };
    let bar = (wide * 0.020 / (g.lights as f64 / 4.).sqrt().max(1.)).clamp(wide * 0.012, wide * 0.024);
    // Its frame: a wall if there is one, else a strong moulding.
    if g.wall > 0. {
        let mut out = vec![[-wide / 2. - g.wall, 0.], [wide / 2. + g.wall, 0.], [wide / 2. + g.wall, high + g.wall], [-wide / 2. - g.wall, high + g.wall]];
        out.reverse();
        let hole = a.plain(frame, fine * 3 / 2);
        d.w.slab(0, &[out, hole], 0., deep, id);
    }
    for e in [0, 1] {
        // The same on both of its sides.
        let back = |p: D3| id(if e == 0 { p } else { [-p[0], deep - p[1], p[2]] });
        let mut d = Draw { w: d.w, part: 0, carve: 1, at: &back, fine };
        d.orders(&a, n, frame, deep * 0.40);
        let hood = a.line(frame * 1.06, fine * 3 / 2, &[a.spring - frame]);
        d.mould(&hood, false, 0., frame * 0.16, frame * 0.34);
        d.block([-wide / 2. - frame * 0.4, -frame * 0.35, 0.], [wide / 2. + frame * 0.4, deep * 0.5, frame * 0.8]);
    }
    let mid = deep / 2.;
    d.bar(&a.plain(-bar * 0.4, fine), false, mid, bar * 1.4, bar * 1.8);
    if g.ring && g.lights < 2 { d.rose([0., (a.foot + a.top(0.)) / 2.], half * 0.96, g.petals, mid, bar, bar * 1.6) } else { d.tracery(&a, g.lights, mid, bar, bar * 1.7) }
    // Leaded glass, one thin sheet.
    let Some(glass) = glass else { return };
    let mut pane = a.plain(0., fine);
    pane.reverse();
    d.w.slab(glass, &[pane], mid - bar * 0.12, mid + bar * 0.12, id);
}

/// A row of arches on piers from x0 to x1, `n` of them, its wall `deep` thick about y = 0 and up to `top`.
#[allow(clippy::too_many_arguments)]
fn arcade(d: &mut Draw, x0: f64, x1: f64, n: usize, floor: f64, spring: f64, top: f64, deep: f64, point: f64, ends: [bool; 2]) {
    let bay = (x1 - x0) / n as f64;
    let r = (bay * 0.105).min(deep * 0.62);
    let arches: Vec<Arch> = (0..n).map(|i| Arch { x: x0 + (i as f64 + 0.5) * bay, ..Arch::new(bay / 2. - r * 0.8, spring, spring, point) }).collect();
    let fine = d.fine;
    let mut face: Vec<D2> = vec![[x0 - deep / 2., spring]];
    for a in &arches { face.extend(a.plain(0., fine)) }
    face.extend([[x1 + deep / 2., spring], [x1 + deep / 2., top], [x0 - deep / 2., top]]);
    let at = d.at;
    d.w.slab(d.part, &[face], -deep / 2., deep / 2., at);
    for i in 0..=n {
        if (i == 0 && !ends[0]) || (i == n && !ends[1]) { continue }
        let x = x0 + i as f64 * bay;
        pier(d.w, d.carve, r * 1.5, spring - floor, fine, &|p: D3| at([p[0] + x, p[1], p[2] + floor]));
    }
    let own = |e: f64| move |p: D3| at([p[0] * e, p[1] * e, p[2]]);
    for e in [1., -1.] {
        let side = own(e);
        let mut d = Draw { w: d.w, part: d.part, carve: d.carve, at: &side, fine };
        for a in &arches {
            let a = Arch { x: a.x * e, ..*a };
            let m = r * 0.34;
            d.roll(&a.plain(-m * 0.5, fine), false, -deep * 0.30, m * 0.9, &|_| 1.);
            d.mould(&a.plain(m * 0.9, fine), false, -deep / 2., m * 0.8, m * 1.1);
            d.mould(&a.line(m * 3.2, fine, &[]), false, -deep / 2., m * 0.45, m * 1.2);
        }
        let (a, b) = if e > 0. { (x0, x1) } else { (-x1, -x0) };
        for (z, h) in [(top, 0.10), (top - bay * 0.16, 0.05)] { d.mould(&[[a - deep * 0.7, z - bay * h * 0.5], [b + deep * 0.7, z - bay * h * 0.5]], false, -deep / 2., bay * h * 0.5, bay * h * 1.1) }
        // Lobes in the corners between two arches.
        if fine > 6 { for i in 1..n {
            let x = (x0 + i as f64 * bay) * e;
            let z = arches[0].top(0.) - bay * 0.10;
            let q = (top - bay * 0.22 - z).min(bay * 0.30).max(bay * 0.05) * 0.5;
            d.roll(&ring([x, z], q, fine), true, -deep / 2., q * 0.16, &|_| 1.);
            d.roll(&foils([x, z], q * 0.84, 4, 0., fine / 3 + 2), true, -deep / 2., q * 0.12, &|_| 1.);
        } }
    }
}

fn temple(w: &mut Works, g: &Gothic, fine: usize) {
    let [wide, long, high] = g.size;
    let n = g.orders.max(1) as usize;
    let bay = wide / (n as f64 + 0.35);
    let m = ((long - 0.35 * bay) / bay).round().max(1.) as usize;
    let deep = bay * 0.26;
    let (x, y) = (bay * n as f64 / 2., (long - 0.35 * bay) / 2.);
    let step = high * 0.022;
    let floor = step * 3.;
    let id = |p: D3| p;
    {
        let mut d = Draw { w, part: 0, carve: 1, at: &id, fine };
        for k in 0..3 { let o = deep * 0.9 + (2 - k) as f64 * step * 2.1; d.block([-x - o, -y - o, if k == 0 { -high * 0.12 } else { k as f64 * step }], [x + o, y + o, (k + 1) as f64 * step]) }
    }
    let point = g.point;
    let half = bay / 2. - (bay * 0.105).min(deep * 0.62) * 0.8;
    let a = Arch::new(half, 0., 0., point);
    let eaves = if g.gable { high * 0.62 } else { high * 0.86 };
    let spring = (eaves - bay * 0.30 - a.top(0.)).max(floor + bay * 0.4);
    let turn = |k: usize, at: D2| move |p: D3| match k { 0 => [p[0] + at[0], p[1] + at[1], p[2]], 1 => [at[0] - p[1], p[0] + at[1], p[2]], 2 => [at[0] - p[0], at[1] - p[1], p[2]], _ => [at[0] + p[1], at[1] - p[0], p[2]] };
    let front = turn(0, [0., -y]);
    arcade(&mut Draw { w, part: 0, carve: 1, at: &front, fine }, -x, x, n, floor, spring, eaves, deep, point, [true, true]);
    for (k, at) in [(1, [x, 0.]), (3, [-x, 0.])] {
        let side = turn(k, at);
        arcade(&mut Draw { w, part: 0, carve: 1, at: &side, fine }, -y, y, m, floor, spring, eaves, deep, point, [false, false]);
    }
    // The back is a wall with a door in it that is all tracery.
    let door = (eaves - floor) * 0.90;
    let own = (door * 0.52).min(x * 1.5);
    let back = turn(0, [0., y - deep / 2.]);
    let in_it = Gothic { what: "window".into(), size: [own, deep, door], orders: 2, lights: g.lights, wall: 0., ring: false, gable: false, piers: false, ..g.clone() };
    window(w, &in_it, fine, &|p: D3| back([p[0], p[1], p[2] + floor]), None);
    {
        let mut d = Draw { w, part: 0, carve: 1, at: &back, fine };
        let frame = (own * 0.075).min(deep * 0.8);
        let mut hole = Arch::new(own / 2. - frame, floor, 0., point);
        hole.spring = floor + door - frame - hole.top(0.);
        let mut face = vec![[-x - deep / 2., floor]];
        face.extend(hole.plain(frame, fine * 3 / 2));
        face.extend([[x + deep / 2., floor], [x + deep / 2., eaves], [-x - deep / 2., eaves]]);
        let at = d.at;
        d.w.slab(0, &[face], 0., deep, at);
        for e in [-1., 1.] { let q = e * (own / 4. + (x + deep / 2.) / 2.); let h = (x + deep / 2. - own / 2.) * 0.30; if h > 0.05 { let mut b = Arch::new(h, floor + bay * 0.2, 0., 1.1); b.x = q; b.spring = eaves * 0.80 - b.top(0.); if b.spring > b.foot { d.mould(&b.plain(0., fine), false, 0., h * 0.12, h * 0.24) } } }
    }
    let mut d = Draw { w, part: 0, carve: 1, at: &id, fine };
    if g.piers {
        for (sx, sy) in [(-1., -1.), (1., -1.), (1., 1.), (-1., 1.)] { d.pinnacle(sx * x, sy * y, eaves - bay * 0.02, deep * 0.40, bay * 1.15) }
    }
    if g.gable {
        let up = high * 0.96;
        for (sy, front) in [(-y, true), (y, false)] {
            let at = turn(if front { 0 } else { 2 }, [0., sy]);
            let mut d = Draw { w: d.w, part: 0, carve: 1, at: &at, fine };
            let h = x + deep * 0.6;
            let c = [0., eaves + (up - eaves) * 0.36];
            let r = (up - eaves) * 0.24;
            d.w.slab(0, &[vec![[-h, eaves], [h, eaves], [0., up]], ring(c, r, fine * 3)], -deep * 0.4, deep * 0.4, &at);
            d.rose(c, r * 0.98, 8, 0., r * 0.05, r * 0.10);
            for e in [-1., 1.] { let (p, q) = ([e * h * 1.04, eaves + bay * 0.03], [0., up + bay * 0.06]); d.mould(&[p, q], false, 0., deep * 0.16, deep * 0.62); d.crockets(p, q, 0., deep * 0.46, 7) }
            d.finial(0., 0., up, bay * 0.42);
        }
        // Its roof, two slopes of slate.
        let (h, t) = (x + deep * 0.9, deep * 0.16);
        for e in [-1., 1.] {
            let rows = [-y + deep * 0.3, y - deep * 0.3].map(|yy| [[0., yy, up - t * 1.4], [e * h, yy, eaves - t * 0.4], [e * h, yy, eaves + t * 0.8], [0., yy, up + t * 0.2]]);
            d.w.strap(2, &rows, &[0., 2. * y]);
        }
    }
}

pub(super) fn pier(w: &mut Works, part: usize, half: f64, high: f64, fine: usize, at: &dyn Fn(D3) -> D3) {
    // Four strong shafts and four slender ones round a core, their bases and capitals together.
    let zs: [(f64, f64); 17] = [(-0.01, 1.42), (0.30, 1.42), (0.34, 1.24), (0.50, 1.30), (0.62, 1.12), (0.80, 1.16), (0.95, 1.), (-2.05, 1.), (-2.0, 1.12), (-1.90, 1.12), (-1.85, 1.03), (-1.20, 1.16), (-0.70, 1.42), (-0.52, 1.30), (-0.48, 1.56), (-0.10, 1.56), (-0.0, 1.50)];
    let mut prof: Vec<D2> = zs.iter().enumerate().map(|(i, (z, k))| [half * k / 1.56, if i < 7 { z * half } else { high + z * half * 0.62 }]).collect();
    prof.insert(0, [0., prof[0][1]]);
    prof.push([0., high]);
    let seg = (fine * 6).clamp(24, 96);
    w.turned(part, &prof, seg, &|a: f64, i: usize| {
        let lobe = |n: f64, turn: f64, wide: f64| { let x = ((a + turn) * n / 2.).sin().abs(); (1. - (x / wide).powi(2)).max(0.).sqrt() };
        let k = 0.70 + (0.30 * lobe(4., 0., 0.62)).max(0.17 * lobe(4., PI / 4., 0.40));
        // What ties them together is rounder than they are.
        if !(5..=14).contains(&i) { 0.55 * k + 0.42 } else { k }
    }, at);
}

/// A piece of it, each fewer sided the farther off.
pub fn gothic(g: &Gothic, part: u8, level: u8) -> Result<Mesh, String> {
    let mut w = Works::new(g.seed, 0x607C, level, mats(&g.what).len());
    w.apart = g.size[2] * 2e-5;
    let fine = [16, 9, 5, 4][level.min(3) as usize];
    let id = |p: D3| p;
    match g.what.as_str() {
        "portal" => portal(&mut w, g, fine),
        "window" => window(&mut w, g, fine, &id, Some(2)),
        "temple" => temple(&mut w, g, fine),
        "pier" => pier(&mut w, 0, g.size[0] / 2., g.size[2], fine, &id),
        _ => Draw { w: &mut w, part: 0, carve: 1, at: &id, fine }.pinnacle(0., 0., 0., g.size[0] / 2.36, g.size[2]),
    }
    Ok(w.mesh(part as usize))
}
