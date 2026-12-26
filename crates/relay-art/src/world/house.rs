//! A town house as one call: its walls, floors that stand out over the street, its roof and chimney are the pieces of
//! [`super::kit`], put together here; what those have not is made here: sashes with small panes, doors, shutters,
//! joists under each floor, a lantern, a sign.

use super::kit::{Cut, Kit, Works, BOARD};
use crate::model::Dice;
use relay_mesh::math::{Xf, D3};
use relay_mesh::Mesh;
use serde::Serialize;

pub const KINDS: [&str; 4] = ["timber", "stone", "brick", "plaster"];
pub const FRONTS: [&str; 2] = ["gable", "eaves"];
/// What is made here, in the order of its parts.
pub const MATS: [&str; 8] = ["Beams", "Glass", "Lamp", "Iron", "Clay", "Stone", "Room", "Curtain"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct House {
    pub kind: String,
    pub roof: String,
    /// The gable or the eaves to the street.
    pub front: String,
    /// Across, deep, and from floor to floor.
    pub size: D3,
    pub storeys: u32,
    /// How far each floor stands out over the one below it.
    pub jetty: f64,
    /// How high the roof is.
    pub ridge: f64,
    /// The share of its windows somebody is awake behind.
    pub lit: f64,
    /// A wide window below, and a sign.
    pub shop: bool,
    pub age: f64,
    pub seed: u64,
}

/// A hole in a front: the middle along it, how wide, how high, how far over its floor; what stands in it.
#[derive(Clone, Copy)]
struct Hole { at: [f64; 4], door: bool, lit: bool, open: f64 }

/// A front: which floor, whether it is the back, how far out it stands, and what is in it.
struct Front { floor: usize, back: bool, y: f64, z: f64, high: f64, thick: f64, holes: Vec<Hole> }

impl House {
    /// Of each storey, how high it is: the ground is the highest.
    fn high(&self, i: usize) -> f64 { self.size[2] * if i == 0 { 1.12 } else { 1. } }

    fn foot(&self, i: usize) -> f64 { (0..i).map(|j| self.high(j)).sum() }

    pub fn eaves(&self) -> f64 { self.foot(self.storeys as usize) }

    fn stone(&self, floor: usize) -> bool { floor == 0 || self.kind != "timber" }

    fn thick(&self, floor: usize) -> f64 { if !self.stone(floor) { 0.18 } else { match self.kind.as_str() { "brick" => 0.24, "plaster" => 0.30, _ => 0.36 } } }

    /// Its front and its back, floor by floor.
    fn fronts(&self) -> Vec<Front> {
        let mut d = Dice::new(self.seed, 0x4005);
        let [w, deep, _] = self.size;
        let mut out = Vec::new();
        for floor in 0..self.storeys as usize {
            for back in [false, true] {
                let (high, thick) = (self.high(floor), self.thick(floor));
                let mut holes = Vec::new();
                let lit = |d: &mut Dice| d.next() < self.lit;
                let room = w - 0.7;
                if floor == 0 && !back {
                    // A door to one side, and beside it a window, wide where something is sold.
                    let side = if d.next() < 0.5 { -1. } else { 1. };
                    let dw = 1.02;
                    let dx = side * (w / 2. - 0.55 - dw / 2.);
                    holes.push(Hole { at: [dx + w / 2., dw, 2.15f64.min(high - 0.55), 0.], door: true, lit: false, open: 0. });
                    let (a, b) = if side < 0. { (dx + dw / 2. + 0.55, w / 2. - 0.5) } else { (-w / 2. + 0.5, dx - dw / 2. - 0.55) };
                    let free = b - a;
                    let n = if self.shop { 1 } else { ((free + 0.7) / 1.75).floor().max(1.) as usize };
                    let ow = if self.shop { free.min(2.8) } else { (free / n as f64 - 0.5).min(1.15) };
                    let (oh, z) = if self.shop { (1.55f64.min(high - 1.3), 0.72) } else { (1.25f64.min(high - 1.5), 0.98) };
                    if ow > 0.4 { for i in 0..n { let x = a + free * (i as f64 + 0.5) / n as f64; holes.push(Hole { at: [x + w / 2., ow, oh, z], door: false, lit: lit(&mut d) || self.shop && self.lit > 0., open: if self.shop { 0. } else { d.next() } }) } }
                } else {
                    let n = ((room + 0.5) / 1.75).round().max(1.) as usize;
                    let ow = (room / n as f64 - 0.62).clamp(0.5, 1.15);
                    let (oh, z) = ((high * 0.50).clamp(0.6, 1.45), high * 0.32);
                    for i in 0..n { let x = room * ((i as f64 + 0.5) / n as f64 - 0.5); if !back || d.next() < 0.6 { holes.push(Hole { at: [x + w / 2., ow, oh, z], door: false, lit: lit(&mut d), open: d.next() }) } }
                }
                let y = if back { deep / 2. } else { -deep / 2. - self.jetty * floor as f64 };
                out.push(Front { floor, back, y, z: self.foot(floor), high, thick, holes });
            }
        }
        out
    }

    /// The pieces it is put together of, what their materials are called in a house, and where each stands.
    pub fn pieces(&self) -> Vec<(Kit, Vec<&'static str>, Xf)> {
        let [w, deep, _] = self.size;
        let n = self.storeys as usize;
        let gabled = self.front == "gable";
        let mut out = Vec::new();
        let piece = |what: &str, kind: &str, size: D3, seed: u64, open: Vec<[f64; 4]>, gable: f64| Kit { what: what.into(), kind: kind.into(), size, seed: self.seed.wrapping_mul(31).wrapping_add(seed), age: self.age, n: 0, open, round: false, gable, end: true, grime: if what == "wall" { (0.80 + 0.5 * self.age).min(1.) } else { 0. }, foot: what == "wall" && (seed < 100 && seed / 7 < 2 || seed == 100 || seed == 101) };
        let kind = |floor: usize| if self.kind == "timber" && floor == 0 { "rubble" } else if self.kind == "stone" { "ashlar" } else { &self.kind };
        // Brick by brick only to the street: round the sides bricks are what the wall is covered with.
        let plain = |floor: usize| if kind(floor) == "brick" { "plaster" } else { kind(floor) };
        for (i, f) in self.fronts().iter().enumerate() {
            let gable = if gabled && f.floor + 1 == n { self.ridge } else { 0. };
            let k = piece("wall", if f.back { plain(f.floor) } else { kind(f.floor) }, [w, f.thick, f.high + gable], i as u64 * 7 + 1, f.holes.iter().map(|h| h.at).collect(), gable);
            let at = [-w / 2., f.y + if f.back { -f.thick / 2. } else { f.thick / 2. }, f.z];
            out.push((k, if f.back { Xf::at_rot([w / 2., at[1], at[2]], [0., 0., 180.]) } else { Xf::translate(at) }));
        }
        for floor in 0..n {
            let (y0, y1, t) = (-deep / 2. - self.jetty * floor as f64, deep / 2., self.thick(floor));
            let gable = if !gabled && floor + 1 == n { self.ridge } else { 0. };
            for (s, side) in [(-1., 0u64), (1., 1)] {
                let k = piece("wall", plain(floor), [y1 - y0 - 0.04, t, self.high(floor) + gable], 100 + floor as u64 * 2 + side, Vec::new(), gable);
                // A hair in from the fronts' ends, that no face lies in another's.
                // Its outside out: a wall's is at its -Y.
                out.push((k, Xf::at_rot([s * (w / 2. - t / 2. - 0.004), if s > 0. { y0 + 0.02 } else { y1 - 0.02 }, self.foot(floor)], [0., 0., 90. * s])));
            }
        }
        let y0 = -deep / 2. - self.jetty * (n - 1) as f64;
        let (over, mid) = (0.38, (y0 + deep / 2.) / 2.);
        let long = if gabled { deep / 2. - y0 } else { w } + 2. * over;
        let k = piece("roof", &self.roof, [long, if gabled { w } else { deep / 2. - y0 }, self.ridge + 0.10], 200, Vec::new(), 0.);
        let z = self.eaves() + 0.06;
        out.push((k, if gabled { Xf::at_rot([0., y0 - over, z], [0., 0., 90.]) } else { Xf::translate([-long / 2., mid, z]) }));
        // Its chimney, out of the slope near the ridge.
        let side = if self.seed & 1 == 0 { -1. } else { 1. };
        let (cx, cy) = if gabled { (side * w * 0.26, deep * 0.16) } else { (side * w * 0.33, mid + (deep / 2. - y0) * 0.16) };
        let stack = piece("wall", "brick", [0.95, 0.5, self.ridge * 0.75 + 1.1], 201, Vec::new(), 0.);
        out.push((stack, Xf::at_rot([cx - 0.25, cy - 0.475, self.eaves() + self.ridge * 0.35], [0., 0., 90.])));
        // Doors and shutters are boards side by side.
        for (i, f) in self.fronts().iter().enumerate().filter(|f| !f.1.back) {
            for (j, h) in f.holes.iter().enumerate() {
                let [x, ow, oh, z] = h.at;
                let x = x - w / 2.;
                let seed = 300 + i as u64 * 16 + j as u64;
                if h.door { out.push((piece("wall", "planks", [ow - 0.04, 0.08, oh - 0.03], seed, Vec::new(), 0.), Xf::translate([x - ow / 2. + 0.02, f.y + f.thick * 0.42, 0.02]))) }
                // Folded back against the wall, or half to; not all have them.
                else if self.shutters(h) { for s in [-1., 1.] {
                    let turn = 4. + 24. * (h.open * 7.3 + s * 0.31).fract().abs();
                    let sw = ow / 2. - 0.01;
                    let (c, d) = (sw * turn.to_radians().cos(), sw * turn.to_radians().sin());
                    let at = if s < 0. { [x - ow / 2. - 0.04 - c, f.y - 0.05 - d, f.z + z - 0.02] } else { [x + ow / 2. + 0.04, f.y - 0.05, f.z + z - 0.02] };
                    out.push((piece("wall", "planks", [sw, 0.05, oh + 0.04], seed + if s > 0. { 8 } else { 0 }, Vec::new(), 0.), Xf::at_rot(at, [0., 0., -turn * s])));
                } }
            }
        }
        out.into_iter().map(|(k, xf): (Kit, Xf)| {
            // Boards are doors and shutters, painted as somebody liked; all other wood is the house's own.
            let names = super::kit::mats(&k.what, &k.kind).iter().map(|n| match *n { "Wood" if k.kind != "planks" => if k.kind == "shingle" { "Shingle" } else { "Beams" }, "Plaster" if self.kind == "brick" => "Brick", n => n }).collect();
            (k, names, xf)
        }).collect()
    }

    fn shutters(&self, h: &Hole) -> bool { h.open > 0.45 && h.at[1] < 1.3 && !self.shop }

    /// One of the parts made here ([`MATS`]).
    pub fn part(&self, part: usize, level: u8) -> Mesh {
        let mut w = Works::new(self.seed, 0x4006, level, MATS.len());
        const WOOD: usize = 0;
        const GLASS: usize = 1;
        const LIGHT: usize = 2;
        const IRON: usize = 3;
        const CLAY: usize = 4;
        const STONE: usize = 5;
        const ROOM: usize = 6;
        const CURTAIN: usize = 7;
        let [wide, deep, _] = self.size;
        let flat = |p: D3| p;
        let old = Cut { knock: 0.04 + 0.12 * self.age, ..BOARD };
        let up = Cut { grain: 2, ..old };
        let bar = Cut { bevel: 0.004, rough: 0.001, bulge: 0., grain: 0, knock: 0. };
        let fronts = self.fronts();
        for f in &fronts {
            let s = if f.back { -1. } else { 1. };
            for h in &f.holes {
                let [x, ow, oh, z] = h.at;
                let (x, z) = ((x - wide / 2.) * s, f.z + z);
                let (a, b, y) = (x - ow / 2., x + ow / 2., f.y + s * f.thick * 0.45);
                // A frame a hand's breadth behind the face of the wall.
                let t = 0.065;
                let e = if h.door { 0. } else { t };
                for (lo, hi, c) in [([a, y - 0.05, z], [a + t, y + 0.05, z + oh], &up), ([b - t, y - 0.05, z], [b, y + 0.05, z + oh], &up), ([a + t, y - 0.05, z + oh - t], [b - t, y + 0.05, z + oh], &old), ([a + t, y - 0.06, z], [b - t, y + 0.06, z + e], &old)] { w.block(WOOD, lo, hi, c, &flat) }
                if h.door {
                    // Hinges across it, a ring to pull it by.
                    for q in [0.22, 0.78] { w.block(IRON, [a + t, f.y + f.thick * 0.42 - 0.055, z + oh * q - 0.022], [a + ow * 0.80, f.y + f.thick * 0.42 - 0.038, z + oh * q + 0.022], &bar, &flat) }
                    // Battens and boards the other way behind it: between boards alone the lamps inside shine out.
                    w.block(WOOD, [a + 0.01, f.y + f.thick * 0.42 + 0.082, z], [b - 0.01, f.y + f.thick * 0.42 + 0.112, z + oh], &old, &flat);
                    w.block(STONE, [a - 0.12, f.y - 0.38, 0.], [b + 0.12, f.y + f.thick, 0.05], &Cut { bevel: 0.012, rough: 0.006, bulge: 0.003, grain: 0, knock: 0.2 }, &flat);
                    continue;
                }
                let (cols, rows) = (((ow - 2. * t) / 0.24).round().max(2.) as usize, ((oh - 2. * t) / 0.30).round().max(2.) as usize);
                let (gx, gz) = ((ow - 2. * t) / cols as f64, (oh - 2. * t) / rows as f64);
                let post = |i: usize| cols > 2 && i > 0 && i < cols && (i * 2 == cols || cols % 2 == 1 && cols > 4 && (i == cols / 3 || i == cols - cols / 3));
                for i in 1..cols { let (xx, r) = (a + t + gx * i as f64, if post(i) { 0.026 } else { 0.010 }); if level < 2 || post(i) { w.block(WOOD, [xx - r, y - if post(i) { 0.042 } else { 0.020 }, z + t], [xx + r, y + 0.028, z + oh - t], &Cut { bevel: 0.003, ..up }, &flat) } }
                if level < 2 { for j in 1..rows { let zz = z + t + gz * j as f64; w.block(WOOD, [a + t, y - 0.018, zz - 0.010], [b - t, y + 0.026, zz + 0.010], &Cut { bevel: 0.003, ..old }, &flat) } }
                // Each pane sits a little otherwise in its lead: so a row of them glints here and there.
                for i in 0..cols { for j in 0..rows {
                    let (cx, cz) = (a + t + gx * (i as f64 + 0.5), z + t + gz * (j as f64 + 0.5));
                    let (p, q) = (w.d.from(-0.022, 0.022), w.d.from(-0.022, 0.022));
                    let map = move |v: D3| [cx + v[0], y + 0.006 + v[1] + v[0] * p + v[2] * q, cz + v[2]];
                    w.pane(GLASS, [-gx / 2., -gz / 2.], [gx / 2., gz / 2.], 0., &map);
                } }
                if h.lit {
                    // The room behind: its walls faintly lit, a lamp in it, and cloth that hangs before them or is drawn aside.
                    let none = Cut { bevel: 0., rough: 0., bulge: 0., grain: 0, knock: 0. };
                    let (x0, x1, z0, z1, far) = (a - 0.22, b + 0.22, z - 0.16, z + oh + 0.16, (deep / 2. - 0.4).clamp(1.15, 2.5));
                    let (n, m) = (f.thick * 0.55 + 0.01, far + 0.012);
                    let mut wall = |lo: D3, hi: D3| { let (p, q) = (y + s * lo[1], y + s * hi[1]); w.block(ROOM, [lo[0], p.min(q), lo[2]], [hi[0], p.max(q), hi[2]], &none, &flat) };
                    wall([x0, far, z0], [x1, m, z1]);
                    for (lo, hi) in [([x0 - 0.012, n, z0], [x0, m, z1]), ([x1, n, z0], [x1 + 0.012, m, z1]), ([x0, n, z0 - 0.012], [x1, m, z0]), ([x0, n, z1], [x1, m, z1 + 0.012])] { wall(lo, hi) }
                    // Shelves on its far wall with what somebody keeps on them, and a table before those: a room has a depth by what stands in it.
                    if level < 2 {
                        let mut k = Dice::new(self.seed ^ ((x * 97.) as i64 as u64) ^ ((z * 31.) as u64) << 9, 0x5E1F);
                        let back = |w: &mut Works, m: usize, lo: D3, hi: D3| { let (p, q) = (y + s * lo[1], y + s * hi[1]); w.block(m, [lo[0], p.min(q), lo[2]], [hi[0], p.max(q), hi[2]], &Cut { bevel: 0.004, ..none }, &flat) };
                        let n = ((oh - 0.35) / 0.40).floor().max(1.) as usize;
                        let (p, q) = (x0 + 0.06 + k.from(0., 0.25) * ow, x1 - 0.06 - k.from(0., 0.25) * ow);
                        for i in 0..n {
                            let h = z + 0.24 + 0.40 * i as f64;
                            back(&mut w, WOOD, [p, far - 0.24, h - 0.025], [q, far - 0.005, h]);
                            let mut at = p + 0.08;
                            while at < q - 0.08 {
                                let (r, high) = (k.from(0.028, 0.068), k.from(0.10, 0.30));
                                if k.next() < 0.45 {
                                    // Books, or boxes: upright, side by side.
                                    for _ in 0..3 { let t = k.from(0.022, 0.05); if at + t < q { back(&mut w, if k.next() < 0.5 { CURTAIN } else { WOOD }, [at, far - 0.20, h], [at + t, far - 0.05, h + high.max(0.17)]) } at += t + 0.002 }
                                } else {
                                    let c = at + r;
                                    let map = move |v: D3| [c + v[0], y + s * (far - 0.13) + v[1], h + v[2]];
                                    w.turned(CLAY, &[[0., 0.], [r * 0.7, 0.], [r, high * 0.4], [r * 0.75, high * 0.75], [r * 0.42, high * 0.86], [r * 0.5, high], [0., high]], 10, &|_, _| 1., &map);
                                    at += r * 2.;
                                }
                                at += k.from(0.02, 0.12);
                            }
                        }
                        let (tx, tw) = (x + k.from(-0.2, 0.2) * ow, (ow * 0.35).clamp(0.28, 0.7));
                        back(&mut w, WOOD, [tx - tw, far * 0.52, z + 0.02], [tx + tw, far * 0.52 + 0.5, z + 0.06]);
                        if far > 1.8 { for e in [-1., 1.] { back(&mut w, WOOD, [tx + e * tw * 0.7 - 0.02, far * 0.50, z0], [tx + e * tw * 0.7 + 0.02, far * 0.50 + 0.03, z + 0.42]) } }
                    }
                    let (lx, lz) = (w.d.from(a + ow * 0.2, b - ow * 0.2), z + oh * w.d.from(0.50, 0.85));
                    let map = move |p: D3| [lx + p[0], y + s * 0.56 + p[1], lz + p[2]];
                    w.turned(LIGHT, &[[0., 0.], [0.040, 0.018], [0.056, 0.06], [0.040, 0.10], [0., 0.12]], [12, 8, 6, 4][level.min(3) as usize], &|_, _| 1., &map);
                    let how = w.d.next();
                    let (l, r) = if how < 0.50 { (w.d.from(0.16, 0.40), w.d.from(0.16, 0.40)) } else if how < 0.78 { let l = w.d.from(0.35, 0.6); (l, 0.97 - l) } else { (0., 0.) };
                    for (from, to) in [(a - 0.05, a + ow * l), (b - ow * r, b + 0.05)] {
                        if to - from < 0.08 { continue }
                        // In folds: narrow strips, each turned against the next.
                        let n = if level > 1 { 1. } else { ((to - from) / 0.045).round().max(2.) };
                        let (step, tilt) = ((to - from) / n, if level > 1 { 0. } else { 0.72f64 });
                        for i in 0..n as usize {
                            let (at, t) = (from + step * (i as f64 + 0.5), if i % 2 == 0 { tilt } else { -tilt } * w.d.from(0.7, 1.25));
                            let (sn, cs) = t.sin_cos();
                            let half = step / 2. / cs.max(0.3) + 0.001;
                            let map = move |p: D3| [at + p[0] * cs - p[1] * sn, y + s * 0.17 + p[0] * sn + p[1] * cs, p[2]];
                            w.block(CURTAIN, [-half, -0.0012, z - 0.12], [half, 0.0012, z + oh + 0.1], &none, &map);
                        }
                    }
                    if l + r <= 0. {
                        // Nothing hangs there, so what stands on the sill is seen against the light.
                        for _ in 0..1 + (w.d.next() * 3.) as usize {
                            let (px, r, h) = (w.d.from(a + 0.16, b - 0.16), w.d.from(0.035, 0.07), w.d.from(0.12, 0.26));
                            let map = move |p: D3| [px + p[0], y + s * 0.13 + p[1], z + t + p[2]];
                            w.turned(CLAY, &[[0., 0.], [r * 0.7, 0.], [r, h * 0.35], [r * 0.75, h * 0.7], [r * 0.4, h * 0.82], [r * 0.5, h], [0., h]], 10, &|_, _| 1., &map);
                        }
                    }
                }
            }
        }
        // Under each floor that stands out, the ends of its joists and the boards that lie on them.
        for i in 1..self.storeys as usize {
            let (y, z) = (-deep / 2. - self.jetty * i as f64, self.foot(i));
            if self.jetty < 0.05 { continue }
            let n = (wide / 0.46).round().max(2.) as usize;
            for j in 0..=n { let x = (wide - 0.15) * (j as f64 / n as f64 - 0.5); w.block(WOOD, [x - 0.065, y - 0.05, z - 0.17], [x + 0.065, y + self.jetty + 0.5, z - 0.02], &Cut { grain: 1, bevel: 0.012, ..old }, &flat) }
            w.block(WOOD, [-wide / 2., y - 0.02, z - 0.02], [wide / 2., y + self.jetty + 0.45, z + 0.02], &old, &flat);
            // Braces from the wall below out to them.
            for x in [-wide / 2. + 0.14, wide / 2. - 0.14] {
                let (dy, dz) = (self.jetty + 0.02, self.jetty * 1.5 + 0.15);
                let l = f64::hypot(dy, dz);
                let map = move |p: D3| [x + p[0], y + self.jetty - dy * p[2] / l + p[1] * dz / l, z - 0.17 - dz + dz * p[2] / l + p[1] * dy / l];
                w.block(WOOD, [-0.06, -0.05, 0.], [0.06, 0.05, l], &up, &map);
            }
        }
        // A window under the gable, its frame before the beams.
        let y0 = -deep / 2. - self.jetty * (self.storeys - 1) as f64;
        if self.front == "gable" && self.ridge > 1.9 {
            let (z, hw, h) = (self.eaves() + self.ridge * 0.20, 0.36, (self.ridge * 0.30).min(1.1));
            for (lo, hi) in [([-hw - 0.08, y0 - 0.07, z - 0.09], [hw + 0.08, y0 + 0.02, z]), ([-hw - 0.08, y0 - 0.06, z + h], [hw + 0.08, y0 + 0.02, z + h + 0.09]), ([-hw - 0.08, y0 - 0.05, z], [-hw, y0 + 0.02, z + h]), ([hw, y0 - 0.05, z], [hw + 0.08, y0 + 0.02, z + h]), ([-0.02, y0 - 0.045, z], [0.02, y0 - 0.02, z + h])] { w.block(WOOD, lo, hi, &old, &flat) }
            for q in 1..4 { let zz = z + h * q as f64 / 4.; w.block(WOOD, [-hw, y0 - 0.04, zz - 0.01], [hw, y0 - 0.022, zz + 0.01], &bar, &flat) }
            w.pane(GLASS, [-hw, z], [hw, z + h], y0 - 0.024, &flat);
            w.block(IRON, [-hw, y0 - 0.016, z], [hw, y0 - 0.012, z + h], &bar, &flat);
        }
        // Pots on the chimney.
        let gabled = self.front == "gable";
        let side = if self.seed & 1 == 0 { -1. } else { 1. };
        let mid = (y0 + deep / 2.) / 2.;
        let (cx, cy) = if gabled { (side * wide * 0.26, deep * 0.16) } else { (side * wide * 0.33, mid + (deep / 2. - y0) * 0.16) };
        let top = self.eaves() + self.ridge * 1.10 + 1.1;
        w.block(STONE, [cx - 0.33, cy - 0.55, top - 0.02], [cx + 0.33, cy + 0.55, top + 0.09], &Cut { bevel: 0.012, rough: 0.006, bulge: 0., grain: 1, knock: 0.2 }, &flat);
        for q in [-0.24, 0.24] {
            let h = w.d.from(0.32, 0.5);
            let map = move |p: D3| [cx + p[0], cy + q + p[1], top + 0.08 + p[2]];
            w.turned(CLAY, &[[0., 0.], [0.13, 0.], [0.105, h * 0.8], [0.135, h * 0.86], [0.135, h], [0.09, h], [0.085, h * 0.5], [0., h * 0.5]], 14, &|_, _| 1., &map);
        }
        // Where its eaves are to the street, a gutter along them and a pipe down to the ground at one end.
        if !gabled && level < 3 {
            let (z, r) = (self.eaves() - 0.02, 0.065);
            let gy = y0 - 0.38 - r;
            let n = if level == 0 { 8 } else { 4 };
            for k in 0..n {
                let (a, b) = (std::f64::consts::PI * k as f64 / n as f64, std::f64::consts::PI * (k + 1) as f64 / n as f64);
                let (p, q) = ([-r * a.cos(), -r * a.sin()], [-r * b.cos(), -r * b.sin()]);
                let l = f64::hypot(q[0] - p[0], q[1] - p[1]);
                let map = move |v: D3| [v[0], gy + p[0] + (q[0] - p[0]) * v[1] / l, z + p[1] + (q[1] - p[1]) * v[1] / l + v[2]];
                w.block(IRON, [-wide / 2. - 0.3, 0., -0.003], [wide / 2. + 0.3, l, 0.003], &bar, &map);
            }
            let px = side * (wide / 2. - 0.12);
            let wall = -deep / 2.;
            let line = [[gy, z - r], [gy, z - r - 0.10], [y0 - 0.075, z - r - 0.42], [y0 - 0.075, self.foot(self.storeys as usize - 1) + 0.1], [wall - 0.075, (self.foot(self.storeys as usize - 1) - 0.35).max(0.5)], [wall - 0.075, 0.16], [wall - 0.20, 0.06]];
            for v in line.windows(2) {
                let (p, q) = (v[0], v[1]);
                let l = f64::hypot(q[0] - p[0], q[1] - p[1]);
                if l < 0.02 { continue }
                let (dy, dz) = ((q[0] - p[0]) / l, (q[1] - p[1]) / l);
                let map = move |v: D3| [px + v[0], p[0] + dy * v[2] - dz * v[1], p[1] + dz * v[2] + dy * v[1]];
                w.turned(IRON, &[[0.042, -0.015], [0.042, l + 0.015]], if level == 0 { 10 } else { 6 }, &|_, _| 1., &map);
                let m = (l / 1.6).floor() as usize;
                for i in 1..=m { let h = l * i as f64 / (m + 1) as f64; w.turned(IRON, &[[0.042, h - 0.03], [0.054, h - 0.028], [0.054, h + 0.028], [0.042, h + 0.03]], if level == 0 { 10 } else { 6 }, &|_, _| 1., &map) }
            }
        }
        // A lantern beside the door, and what is sold there on a board over the street.
        if let Some(h) = fronts[0].holes.iter().find(|h| h.door) {
            let y = fronts[0].y;
            let x = h.at[0] - wide / 2.;
            let s = if x < 0. { 1. } else { -1. };
            let lamp = |w: &mut Works, x: f64, z: f64| {
                let r = 0.085;
                w.block(IRON, [x - 0.011, y - 0.30, z + 0.30], [x + 0.011, y + 0.02, z + 0.322], &bar, &flat);
                w.block(IRON, [x - 0.007, y - 0.257, z + 0.22], [x + 0.007, y - 0.243, z + 0.31], &bar, &flat);
                let map = move |p: D3| [x + p[0], y - 0.25 + p[1], z + p[2]];
                w.turned(IRON, &[[0., 0.235], [0.02, 0.225], [r * 1.35, 0.15], [r * 1.35, 0.14], [0., 0.14]], 8, &|_, _| 1., &map);
                w.turned(IRON, &[[0., -0.02], [r, -0.02], [r * 1.1, 0.], [r, 0.008], [0., 0.008]], 8, &|_, _| 1., &map);
                for i in 0..4 { let q = (i as f64 + 0.5) * std::f64::consts::FRAC_PI_2; let (c, d) = (q.cos() * r, q.sin() * r); w.block(IRON, [c - 0.005, d - 0.005, 0.], [c + 0.005, d + 0.005, 0.145], &bar, &map) }
                w.turned(LIGHT, &[[0., 0.02], [0.018, 0.022], [0.026, 0.05], [0.012, 0.09], [0., 0.115]], 10, &|_, _| 1., &map);
            };
            if self.lit > 0. { lamp(&mut w, x + s * (h.at[1] / 2. + 0.30), 1.95) }
            // Cloth over what is laid out to be sold, on two arms.
            if let Some(g) = fronts[0].holes.iter().find(|g| !g.door).filter(|_| self.shop && self.lit > 0.) {
                let (mid, half) = (g.at[0] - wide / 2., g.at[1] / 2. + 0.18);
                let top = (g.at[3] + g.at[2] + 0.34).min(self.high(0) - 0.12);
                let (out, drop) = (0.98, 0.42);
                let none = Cut { bevel: 0., rough: 0., bulge: 0., grain: 0, knock: 0. };
                let n = ((half * 2.) / 0.26).round().max(3.) as usize;
                let step = half * 2. / n as f64;
                for i in 0..n {
                    let x0 = mid - half + step * i as f64;
                    let m = if level > 1 { 1 } else { 5 };
                    for j in 0..m {
                        // It hangs a little between wall and rail, and each breadth of it for itself.
                        let at = move |u: f64| [y - out * u, top - drop * u - 0.07 * (u * (1. - u) * 4.) * (0.75 + 0.25 * ((i * 7 % 5) as f64 / 4.))];
                        let (p, q) = (at(j as f64 / m as f64), at((j + 1) as f64 / m as f64));
                        let l = f64::hypot(q[0] - p[0], q[1] - p[1]);
                        let map = move |v: D3| [x0 + v[0], p[0] + (q[0] - p[0]) * v[1] / l, p[1] + (q[1] - p[1]) * v[1] / l + v[2]];
                        w.block(CURTAIN, [0.002, 0., -0.002], [step - 0.002, l, 0.002], &none, &map);
                    }
                    let low = w.d.from(0.13, 0.17);
                    w.block(CURTAIN, [x0 + 0.004, y - out - 0.004, top - drop - low], [x0 + step - 0.004, y - out + 0.001, top - drop + 0.004], &none, &flat);
                }
                w.block(WOOD, [mid - half, y - out - 0.002, top - drop - 0.034], [mid + half, y - out + 0.034, top - drop - 0.004], &old, &flat);
                for e in [mid - half + 0.05, mid + half - 0.05] {
                    let (dy, dz) = (out, 0.55 - drop + 0.42);
                    let l = f64::hypot(dy, dz);
                    let map = move |p: D3| [e + p[0], y - dy * p[2] / l, top - drop - dz + dz * p[2] / l + p[1]];
                    w.block(IRON, [-0.010, -0.010, 0.], [0.010, 0.010, l - 0.03], &bar, &map);
                }
            }
            if self.shop {
                let (sx, z) = (x + s * (h.at[1] / 2. + 0.42), 2.75f64.min(self.high(0) - 0.3));
                w.block(IRON, [sx - 0.013, y - 1.0, z], [sx + 0.013, y + 0.02, z + 0.026], &bar, &flat);
                let l = 0.62f64;
                let map = move |p: D3| [sx + p[0], y + 0.01 - p[2] * 0.80, z - 0.42 + p[2] * 0.60 + p[1]];
                w.block(IRON, [-0.009, -0.009, 0.], [0.009, 0.009, l * 1.12], &bar, &map);
                for q in [-0.90, -0.36] { w.block(IRON, [sx - 0.005, y + q - 0.005, z - 0.07], [sx + 0.005, y + q + 0.005, z + 0.01], &bar, &flat) }
                w.block(WOOD, [sx - 0.02, y - 0.98, z - 0.52], [sx + 0.02, y - 0.28, z - 0.06], &Cut { grain: 1, bevel: 0.008, ..old }, &flat);
                for zz in [z - 0.53, z - 0.07] { w.block(WOOD, [sx - 0.032, y - 1.0, zz - 0.012], [sx + 0.032, y - 0.26, zz + 0.022], &Cut { grain: 1, ..old }, &flat) }
            }
        }
        w.lent(part)
    }
}
