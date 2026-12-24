//! Towers, a whole castle and aqueducts, of any size: walls are flat stones with real holes in them, so a
//! window is as deep as the wall, and everything stands on its own foot: on level ground, or down the flanks of
//! the rock it is given. What repeats is one tower with other numbers. Drawn with `gothic`'s mouldings.

use super::gothic::{Arch, Draw};
use super::kit::Works;
use crate::recipe::Shape;
use relay_mesh::bvh::{Bvh, Wide};
use relay_mesh::math::D3;
use relay_mesh::Mesh;
use serde::Serialize;
use std::f64::consts::{PI, TAU};

type D2 = [f64; 2];

pub const MATS: [&str; 5] = ["Stone", "Carved", "Slate", "Glass", "Light"];
pub const ROOFS: [&str; 4] = ["spire", "battlements", "flat", "crown"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Castle {
    /// castle, tower or aqueduct.
    pub what: String,
    /// Across, deep and high. A castle on a rock may leave the first two to it: 0.
    pub size: D3,
    pub seed: u64,
    /// How many towers a castle has, how many sides a tower, how many arches an aqueduct.
    pub n: u32,
    pub roof: String,
    /// How far its walls go on under z = 0.
    pub root: f64,
    /// Rows of arches over each other; storeys of a tower (0: by its size).
    pub tiers: u32,
    pub point: f64,
    /// The share of its windows with light in them.
    pub lit: f64,
    /// The rock it stands on, in its own place.
    pub on: Option<Shape>,
}

/// One tower: where, how high its foot and its wall's top are, and how it ends.
#[derive(Clone, Copy)]
struct Tower { at: D2, foot: f64, base: f64, wall: f64, r: f64, sides: usize, roof: Roof, ribs: bool, storeys: usize }

#[derive(Clone, Copy, PartialEq)]
enum Roof { Spire(f64), Battlements, Flat, Crown(f64) }

struct Builder<'a> { w: &'a mut Works, fine: usize, lit: f64, point: f64 }

/// Where a flat side of something round looks: `a` its way out, `y` metres in from `r` out of the middle.
fn side(at: D2, a: f64, r: f64) -> impl Fn(D3) -> D3 {
    let (s, c) = a.sin_cos();
    move |p: D3| [at[0] + c * (r - p[1]) - s * p[0], at[1] + s * (r - p[1]) + c * p[0], p[2]]
}

/// From one place on the plan to another: x along, y in from the side to the right of the way.
fn along(a: D2, b: D2) -> (impl Fn(D3) -> D3, f64) {
    let l = (b[0] - a[0]).hypot(b[1] - a[1]).max(1e-9);
    let d = [(b[0] - a[0]) / l, (b[1] - a[1]) / l];
    (move |p: D3| [a[0] + d[0] * p[0] - d[1] * p[1], a[1] + d[1] * p[0] + d[0] * p[1], p[2]], l)
}

impl Builder<'_> {
    fn on<'b>(&'b mut self, at: &'b dyn Fn(D3) -> D3) -> Draw<'b> { Draw { w: self.w, part: 0, carve: 1, at, fine: self.fine } }

    /// A stretch of flat wall `x0` to `x1` with pointed windows in it, each (middle, half, foot, top): their frames,
    /// and what is behind them.
    fn wall(&mut self, x: D2, z: D2, thick: f64, holes: &[[f64; 4]], at: &dyn Fn(D3) -> D3) {
        let (point, fine) = (self.point, self.fine);
        let mut loops = vec![vec![[x[0], z[1]], [x[1], z[1]], [x[1], z[0]], [x[0], z[0]]]];
        let mut frames = Vec::new();
        for [mid, half, foot, top] in holes {
            let mut a = Arch::new(*half, *foot, 0., point);
            (a.x, a.spring) = (*mid, top - a.top(0.));
            if a.spring <= foot + half * 0.2 || top + half * 0.2 > z[1] || foot - half * 0.2 < z[0] { continue }
            loops.push(a.line(0., (fine / 2).max(3), &[a.foot]));
            frames.push(a);
        }
        self.w.slab(0, &loops, 0., thick, at);
        for a in frames {
            let light = self.w.d.next() < self.lit;
            let h = a.half;
            let top = a.top(0.);
            let pane = vec![[a.x - h * 1.1, top + h * 0.1], [a.x + h * 1.1, top + h * 0.1], [a.x + h * 1.1, a.foot - h * 0.1], [a.x - h * 1.1, a.foot - h * 0.1]];
            let deep = (thick * 0.55).min(h * 1.2);
            self.w.slab(if light { 4 } else { 3 }, &[pane], deep, deep + thick * 0.12, at);
            let mut d = self.on(at);
            let few = (fine / 2).max(3);
            d.mould(&a.line(h * 0.16, few, &[a.foot]), false, 0., h * 0.17, h * 0.26);
            if fine > 5 {
                // Two lights and a lobe over them, and a sill.
                d.bar(&[[a.x, a.foot], [a.x, a.spring + h * 0.1]], false, deep * 0.6, h * 0.09, h * 0.14);
                if fine > 8 {
                    for e in [-0.5, 0.5] {
                        let own = Arch { x: a.x + e * h, ..Arch::new(h * 0.46, a.spring, a.spring - h * 0.1, point) };
                        d.bar(&own.line(0., few, &[]), false, deep * 0.6, h * 0.07, h * 0.12);
                    }
                }
                d.block([a.x - h * 1.35, -h * 0.34, a.foot - h * 0.36], [a.x + h * 1.35, thick * 0.3, a.foot - h * 0.04]);
            }
        }
    }

    /// Stones with gaps between them on the edge of a wall that is `l` long, from z up.
    fn teeth(&mut self, l: f64, z: f64, thick: f64, at: &dyn Fn(D3) -> D3) {
        let (tooth, gap, high) = (0.85f64.max(thick * 0.9), 0.65f64.max(thick * 0.7), 0.95f64.max(thick));
        let n = ((l + gap) / (tooth + gap)).floor().max(1.) as usize;
        let step = l / n as f64;
        let own = step - gap;
        let cap = own * 0.06;
        let mut d = self.on(at);
        for i in 0..n {
            let x = (i as f64 + 0.5) * step - l / 2.;
            d.block([x - own / 2., 0., z], [x + own / 2., thick, z + high]);
            if d.fine > 5 { d.wedge(x - own / 2. - cap, x + own / 2. + cap, &[[-cap, z + high], [thick + cap, z + high], [thick / 2., z + high + thick * 0.45]]) }
        }
    }

    /// A course that stands out of something with so many flat sides, `r` to its corners.
    fn course(&mut self, at: D2, r: f64, sides: usize, z: f64, high: f64, out: f64) {
        self.round(1, at, sides, &[[0., z], [r, z], [r + out, z + high * 0.45], [r + out, z + high * 0.8], [r, z + high], [0., z + high]]);
    }

    fn round(&mut self, part: usize, at: D2, sides: usize, prof: &[D2]) {
        // `turned` halves its sides for afar; these are as few as they can be. A flat side looks to -y.
        let (level, turn) = (self.w.level, PI / 2. + PI / sides as f64);
        let (s, c) = turn.sin_cos();
        self.w.turned(part, prof, sides << level, &|_, _| 1., &|p: D3| [at[0] + p[0] * c - p[1] * s, at[1] + p[0] * s + p[1] * c, p[2]]);
    }

    fn tower(&mut self, t: &Tower) {
        let n = t.sides;
        let half = PI / n as f64;
        // From the middle to a flat side, and to a corner.
        let (flat, r) = (t.r, t.r / half.cos());
        let wide = 2. * flat * half.tan();
        let ways: Vec<f64> = (0..n).map(|k| -PI / 2. + TAU * k as f64 / n as f64).collect();
        let high = t.wall - t.base;
        // Its foot goes down into what it stands on, wider the deeper.
        let down = (t.base - t.foot).max(0.01);
        let skirt = (high * 0.10).min(flat * 1.2);
        self.round(0, t.at, n, &[[0., t.foot], [r * 1.05 + (down * 0.10).min(r * 0.9), t.foot], [r * 1.16, t.base], [r * 1.02, t.base + skirt], [0., t.base + skirt]]);
        self.course(t.at, r * 1.01, n, t.base + skirt, flat * 0.10, flat * 0.07);
        if t.ribs {
            for a in ways.iter().step_by(if n > 5 { 2 } else { 1 }) {
                let to = side(t.at, a + half, flat);
                let mut d = self.on(&to);
                let (x, o) = (wide * 0.13, flat * 0.42);
                let top = t.base + high * 0.52;
                let foot = o + (t.base - t.foot) * 0.16;
                d.wedge(-x * 1.15, x * 1.15, &[[-foot, t.foot], [flat * 0.5, t.foot], [flat * 0.5, t.base + high * 0.24], [-o * 0.72, t.base + high * 0.24], [-o, t.base + high * 0.24 - o * 0.6]]);
                d.wedge(-x, x, &[[-o * 0.70, t.base], [flat * 0.4, t.base], [flat * 0.4, top + o * 1.5], [-o * 0.02, top + o * 1.5], [-o * 0.66, top]]);
            }
        }
        // Its storeys, each side a slab with its windows.
        let (z0, z1) = (t.base + skirt, t.wall - flat * 0.35);
        let floors = if t.storeys > 0 { t.storeys } else { ((z1 - z0) / (flat * 2.6).clamp(3.4, 16.)).round().max(1.) as usize };
        let step = (z1 - z0) / floors as f64;
        let thick = (flat * 0.24).clamp(0.12, 2.4);
        for f in 0..floors {
            let z = [z0 + step * f as f64, z0 + step * (f + 1) as f64];
            for (k, a) in ways.iter().enumerate() {
                // More of them the higher up, and never all.
                let there = (k + f) % 2 == 0 && self.w.d.next() < 0.45 + 0.5 * (f + 1) as f64 / floors as f64;
                let h = (wide * 0.20).min(step * 0.16).min(1.6);
                let tall = (h * 5.5).min(step * 0.66);
                let foot = z[0] + (step - tall) * 0.5;
                let holes = if there && h > 0.08 { vec![[0., h, foot, foot + tall]] } else { Vec::new() };
                self.wall([-wide / 2., wide / 2.], z, thick, &holes, &side(t.at, *a, flat));
            }
            if f > 0 { self.course(t.at, r * 1.004, n, z[0] - flat * 0.03, flat * 0.09, flat * 0.055) }
        }
        if self.fine > 5 && flat > 1.2 && n > 4 {
            // A shaft up every corner.
            for a in &ways {
                let to = side(t.at, a + half, r);
                self.on(&to).roll(&[[0., z0], [0., z1]], false, 0., flat * 0.055, &|_| 1.);
            }
        }
        self.crown(t, flat, z1, &ways, wide);
    }

    /// What a tower ends in: a gallery on corbels, and over it teeth or a roof.
    fn crown(&mut self, t: &Tower, flat: f64, z: f64, ways: &[f64], wide: f64) {
        let n = t.sides;
        let k = 1. / (PI / n as f64).cos();
        let grown = 1.20;
        let (r, out) = (flat * k, flat * grown);
        let lip = t.wall;
        self.round(0, t.at, n, &[[0., z - flat * 0.02], [r * 1.01, z - flat * 0.02], [r * 1.03, z + flat * 0.06], [out * k, lip - flat * 0.10], [out * k, lip], [0., lip]]);
        if self.fine > 5 {
            let many = ((wide / (flat * 0.24)).round() as usize).clamp(2, 7);
            for a in ways {
                let to = side(t.at, *a, flat);
                let mut d = self.on(&to);
                for i in 0..many {
                    let x = ((i as f64 + 0.5) / many as f64 - 0.5) * wide * 1.06;
                    let h = wide / many as f64 * 0.24;
                    d.wedge(x - h, x + h, &[[flat * 0.05, z - flat * 0.10], [-flat * 0.03, z - flat * 0.08], [-(grown - 0.97) * flat, lip - flat * 0.09], [flat * 0.05, lip - flat * 0.09]]);
                }
            }
        }
        let over = wide * grown;
        let thick = (flat * 0.16).clamp(0.14, 0.7);
        self.course(t.at, out * k * 1.005, n, lip - flat * 0.04, flat * 0.09, flat * 0.05);
        if t.roof == Roof::Flat { return }
        // A breast-high wall round it.
        let breast = (flat * 0.34).min(1.2);
        for a in ways {
            let to = side(t.at, *a, out);
            self.wall([-over / 2., over / 2.], [lip, lip + breast], thick, &[], &to);
            if !matches!(t.roof, Roof::Crown(_)) { self.teeth(over, lip + breast, thick, &to) }
        }
        let (z, high, r) = match t.roof {
            Roof::Spire(h) => (lip + breast * 0.3, h, flat * 0.98),
            Roof::Crown(h) => (lip + breast * 0.3, h, flat * 0.80),
            _ => return,
        };
        if let Roof::Crown(_) = t.roof {
            // A pinnacle on every corner of it, joined to the spire's foot.
            for a in ways { let to = side(t.at, a + PI / n as f64, out * k - flat * 0.10); self.on(&to).pinnacle(0., flat * 0.02, lip, flat * 0.10, flat * 1.35) }
        }
        // A drum with small windows, then the roof: flat at its eaves, then straight up to a point.
        let drum = high * 0.10;
        let w2 = 2. * r * 0.94 * (PI / n as f64).tan();
        for (i, a) in ways.iter().enumerate() {
            let h = w2 * 0.17;
            let holes = if i % 2 == 0 && h > 0.08 && drum > h * 4. { vec![[0., h, z + drum * 0.22, z + drum * 0.82]] } else { Vec::new() };
            self.wall([-w2 / 2., w2 / 2.], [z, z + drum], thick, &holes, &side(t.at, *a, r * 0.94));
        }
        let e = r * k;
        self.round(2, t.at, n, &[[0., z + drum - e * 0.02], [e * 1.13, z + drum - e * 0.10], [e * 1.15, z + drum - e * 0.05], [e * 0.94, z + drum + e * 0.20], [e * 0.74, z + drum + (high - drum) * 0.20], [e * 0.045, z + high * 0.97], [0., z + high * 0.97]]);
        let tip = (e * 0.55).min(high * 0.12);
        let id = |p: D3| p;
        self.on(&id).finial(t.at[0], t.at[1], z + high * 0.965, tip);
        // Little gables that look out of the roof.
        if self.fine > 5 && flat > 1.5 {
            for a in ways.iter().skip(1).step_by(2) {
                let up = z + drum + (high - drum) * 0.09;
                let (h, tall) = (flat * 0.15, flat * 0.62);
                let to = side(t.at, *a, r * 0.98);
                self.wall([-h, h], [up - tall * 0.3, up + tall * 0.62], flat * 0.5, &[[0., h * 0.55, up - tall * 0.02, up + tall * 0.52]], &to);
                let mut d = self.on(&to);
                d.wedge_front([[-h * 1.3, up + tall * 0.60], [h * 1.3, up + tall * 0.60], [0., up + tall * 1.25]], -flat * 0.05, flat * 0.62, 2);
                d.finial(0., -flat * 0.02, up + tall * 1.22, h * 0.9);
            }
        }
    }

    /// A great hall from a to b: windows between buttresses, a steep roof, a gable with a rose at both ends.
    #[allow(clippy::too_many_arguments)]
    fn hall(&mut self, a: D2, b: D2, wide: f64, foot: f64, base: f64, eaves: f64, ridge: f64) {
        let (to, l) = along(a, b);
        let half = wide / 2.;
        let bays = ((l / (wide * 0.42)).round().max(2.)) as usize;
        let bay = l / bays as f64;
        let thick = (wide * 0.07).max(0.4);
        for e in [0, 1] {
            // Each long side seen from outside.
            let own = |p: D3| if e == 0 { to([p[0] + l / 2., p[1] - half, p[2]]) } else { to([l / 2. - p[0], half - p[1], p[2]]) };
            let z0 = base + (eaves - base) * 0.06;
            for i in 0..bays {
                let x = [(i as f64 / bays as f64 - 0.5) * l, ((i + 1) as f64 / bays as f64 - 0.5) * l];
                let h = (bay * 0.24).min((eaves - base) * 0.12);
                self.wall(x, [z0, eaves], thick, &[[(x[0] + x[1]) / 2., h, z0 + (eaves - z0) * 0.24, z0 + (eaves - z0) * 0.90]], &own);
            }
            let mut d = self.on(&own);
            d.wedge(-l / 2., l / 2., &[[-thick * 0.8 - (base - foot) * 0.08, foot], [thick * 1.4, foot], [thick * 1.4, z0], [-thick * 0.1, z0], [-thick * 0.8, z0 - thick]]);
            for (z, h) in [(eaves, thick * 0.55), (z0 + (eaves - z0) * 0.17, thick * 0.3)] { d.mould(&[[-l / 2., z], [l / 2., z]], false, 0., h * 0.6, h) }
            for i in 0..=bays {
                let x = (i as f64 / bays as f64 - 0.5) * l;
                let (h, o) = (bay * 0.10, wide * 0.13);
                d.wedge(x - h, x + h, &[[-o * 1.5 - (base - foot) * 0.14, foot], [thick, foot], [thick, base + (eaves - base) * 0.45], [-o, base + (eaves - base) * 0.45], [-o * 1.5, base + (eaves - base) * 0.38]]);
                d.wedge(x - h * 0.86, x + h * 0.86, &[[-o, base], [thick, base], [thick, eaves - thick * 0.4], [-o * 0.30, eaves - thick * 0.4], [-o, base + (eaves - base) * 0.80]]);
                d.pinnacle(x, -o * 0.46, base + (eaves - base) * 0.82, h * 0.62, (eaves - base) * 0.46);
            }
        }
        for e in [0, 1] {
            let own = |p: D3| if e == 0 { to([p[1], -p[0], p[2]]) } else { to([l - p[1], p[0], p[2]]) };
            // The gable's whole wall, its rose, and three windows under it.
            let (z0, up) = (foot, ridge + thick * 0.8);
            let c = [0., eaves + (ridge - eaves) * 0.18];
            let q = (half * 0.42).min((ridge - eaves) * 0.42);
            let fine = self.fine;
            let ring: Vec<D2> = (0..fine * 2).map(|k| { let a = TAU * k as f64 / (fine * 2) as f64; [c[0] + a.cos() * q, c[1] + a.sin() * q] }).collect();
            let h = half * 0.17;
            let tall = [base + (eaves - base) * 0.24, base + (eaves - base) * 0.80];
            self.wall([-half, half], [z0, eaves - (ridge - eaves) * 0.28], thick, &[[-half * 0.5, h, tall[0], tall[1]], [0., h, tall[0], tall[1]], [half * 0.5, h, tall[0], tall[1]]], &own);
            self.w.slab(0, &[vec![[-half, eaves - (ridge - eaves) * 0.28], [-half, eaves], [0., up], [half, eaves], [half, eaves - (ridge - eaves) * 0.28]], ring], 0., thick, &own);
            let lit = if self.lit > 0. { 4 } else { 3 };
            self.w.slab(lit, &[vec![[-q, c[1] + q], [q, c[1] + q], [q, c[1] - q], [-q, c[1] - q]]], thick * 0.6, thick * 0.75, &own);
            let mut d = self.on(&own);
            d.rose(c, q, 8, thick * 0.35, q * 0.045, q * 0.09);
            for s in [-1., 1.] {
                let (p, t) = ([s * half * 1.04, eaves], [0., up + thick * 0.4]);
                d.mould(&[p, t], false, 0., thick * 0.35, thick * 0.5);
                if fine > 5 { d.crockets(p, t, 0., half * 0.12, 7) }
                d.pinnacle(s * half, thick * 0.3, eaves - half * 0.1, half * 0.10, half * 1.1);
            }
            d.finial(0., thick * 0.4, up, half * 0.40);
        }
        // Its roof, and a crest along the ridge.
        let t = thick * 0.6;
        for e in [-1., 1.] {
            let rows = [thick * 0.6, l - thick * 0.6].map(|x| [[0., ridge - t], [e * (half + thick * 0.5), eaves - t * 0.6], [e * (half + thick * 0.5), eaves + t * 0.2], [0., ridge + t * 0.2]].map(|q| to([x, q[0], q[1]])));
            self.w.strap(2, &rows, &[0., l]);
        }
        if self.fine > 5 {
            let own = |p: D3| to([p[0], p[1], p[2]]);
            let n = (l / (wide * 0.09)).clamp(4., 90.) as usize;
            let mut d = self.on(&own);
            for i in 0..n { let x = thick + (l - 2. * thick) * (i as f64 + 0.5) / n as f64; let s = wide * 0.018; d.block([x - s, -s, ridge - s], [x + s, s, ridge + s * if i % 4 == 0 { 6. } else { 3. }]) }
        }
    }

    /// A wall one walks on, from a to b, its foot where the ground is at both, its outside to the right.
    fn rampart(&mut self, a: D2, b: D2, foot: D2, top: f64, thick: f64) {
        let (to, l) = along(a, b);
        if l < thick * 2. { return }
        let own = |p: D3| to([p[0] + l / 2., p[1], p[2]]);
        self.w.slab(0, &[vec![[-l / 2., top], [l / 2., top], [l / 2., foot[1]], [-l / 2., foot[0]]]], 0., thick, &own);
        let mut d = self.on(&own);
        let n = (l / (thick * 5.).max(5.)).round().max(1.) as usize;
        for i in 0..n {
            let x = ((i as f64 + 0.5) / n as f64 - 0.5) * l;
            let f = foot[0] + (foot[1] - foot[0]) * (i as f64 + 0.5) / n as f64;
            let (h, o) = (thick * 0.42, thick * 0.7);
            d.wedge(x - h, x + h, &[[-o - (top - f) * 0.10, f], [thick * 0.5, f], [thick * 0.5, top - thick], [-o * 0.1, top - thick], [-o, top - thick * 2.4]]);
        }
        if d.fine > 5 {
            // Little arches carry what the walk stands out.
            let step = thick * 0.75;
            let m = (l / step).round().max(1.) as usize;
            for i in 0..=m { let x = (i as f64 / m as f64 - 0.5) * l; let h = step * 0.16; d.wedge(x - h, x + h, &[[thick * 0.1, top - thick * 0.62], [-thick * 0.05, top - thick * 0.58], [-thick * 0.28, top - thick * 0.05], [thick * 0.1, top - thick * 0.05]]) }
        }
        d.block([-l / 2., -thick * 0.30, top - thick * 0.06], [l / 2., thick * 1.1, top + thick * 0.12]);
        let edge = thick * 0.26;
        for e in [0, 1] {
            let line = |p: D3| own(if e == 0 { [p[0], p[1] - thick * 0.28, p[2]] } else { [-p[0], thick * 1.08 - p[1], p[2]] });
            self.wall([-l / 2., l / 2.], [top + thick * 0.1, top + thick * 0.1 + 0.9], edge, &[], &line);
            self.teeth(l, top + thick * 0.1 + 0.9, edge, &line);
        }
    }
}

/// The rock a castle stands on: how high it is under each place, as seen from the castle's own middle.
struct Ground { rock: Option<Wide>, high: f64, shift: D2, cells: Vec<(f64, D2)>, cell: f64 }

impl Ground {
    fn of(on: &Option<Shape>) -> Result<Ground, String> {
        let Some(s) = on else { return Ok(Ground { rock: None, high: 0., shift: [0.; 2], cells: Vec::new(), cell: 1. }) };
        let m = crate::model::thinned(s, &Default::default(), 120_000)?.weld(1e-6).triangulate();
        let (lo, hi) = m.bounds().ok_or("world.castle(on=) is of nothing")?;
        let mut g = Ground { rock: Some(Bvh::of(&m).wide()), high: hi[2] as f64, shift: [0.; 2], cells: Vec::new(), cell: 1. };
        // How high it is over its whole plan, the highest first.
        let n = 64;
        let size = [0, 1].map(|k| (hi[k] - lo[k]) as f64);
        g.cell = size[0] * size[1] / (n * n) as f64;
        g.cells = (0..n * n).map(|i| { let p = [0, 1].map(|k| lo[k] as f64 + size[k] * ((if k == 0 { i % n } else { i / n }) as f64 + 0.5) / n as f64); (g.height(p, 0.), p) }).collect();
        g.cells.sort_by(|a, b| b.0.total_cmp(&a.0));
        Ok(g)
    }

    fn height(&self, p: D2, least: f64) -> f64 {
        let o = [(p[0] + self.shift[0]) as f32, (p[1] + self.shift[1]) as f32, self.high as f32 + 1.];
        self.rock.as_ref().and_then(|t| t.ray(o, [0., 0., -1.], 1e6)).map_or(least, |h| (o[2] - h.t) as f64)
    }

    /// The lowest of what is under a ring of places round `at`, not lower than `least`.
    fn under(&self, at: D2, r: f64, least: f64) -> f64 {
        if self.rock.is_none() { return 0. }
        (0..7).map(|k| {
            let a = TAU * k as f64 / 6.;
            self.height(if k == 6 { at } else { [at[0] + a.cos() * r, at[1] + a.sin() * r] }, least)
        }).fold(f64::MAX, f64::min).max(least)
    }

    /// How high up it is still so large, in square metres.
    fn still(&self, area: f64) -> f64 {
        self.cells.get((area / self.cell) as usize).map_or(0., |c| c.0)
    }

    /// Where a castle stands on it: how wide and deep it is, and how high its yards lie. They take a third of its plan;
    /// the rest hangs over the flanks on its own walls.
    fn seat(&mut self, c: &Castle) -> Result<[f64; 3], String> {
        let [wide, deep, high] = c.size;
        let deep = |w: f64| if deep > 0. { deep } else { w * 0.85 };
        if self.rock.is_none() { return Ok([wide, deep(wide), 0.]) }
        let yard = |w: f64| self.still(w * deep(w) * 0.30);
        let (wide, z) = if wide > 0. { (wide, yard(wide)) } else {
            // As wide as it can be with its yards up in the last part of the rock.
            let all = (0..24).map(|k| high * (1. - 0.03 * k as f64));
            all.map(|w| (w, yard(w))).find(|x| x.1 >= self.high * 0.66).unwrap_or((high * 0.31, yard(high * 0.31)))
        };
        if z < self.high * 0.4 {
            let across = 2. * (self.cells.iter().filter(|c| c.0 >= self.high * 0.5).count() as f64 * self.cell / PI).sqrt();
            return Err(format!("world.castle(on=): the rock is {across:.0} metres across half way up it, and a castle {wide:.0} wide needs {:.0}: a smaller height= or width=, or a broader rock: \"mount\", \"butte\", \"plateau\", \"pillar\"", (wide * deep(wide) * 0.30 * 4. / PI).sqrt()));
        }
        let on: Vec<D2> = self.cells.iter().filter(|c| c.0 >= z).map(|c| c.1).collect();
        self.shift = [0, 1].map(|k| on.iter().map(|p| p[k]).sum::<f64>() / on.len().max(1) as f64);
        Ok([wide, deep(wide), z])
    }
}

/// Gives how far its middle is from the rock's.
fn castle(b: &mut Builder, c: &Castle) -> Result<D2, String> {
    let high = c.size[2];
    let mut ground = Ground::of(&c.on)?;
    let [wide, deep, yard] = ground.seat(c)?;
    let least = yard - high * if c.on.is_some() { 1.1 } else { 0. } - c.root;
    let root = c.root;
    let foot = |at: D2, r: f64| if c.on.is_some() { ground.under(at, r, least) - root.min(r) } else { -root };
    let mut luck = crate::model::Dice::new(c.seed, 0xCA57);
    let mut some = |lo: f64, hi: f64| luck.from(lo, hi);
    let roof = |h: f64| match c.roof.as_str() { "battlements" => Roof::Battlements, "flat" => Roof::Flat, "crown" => Roof::Crown(h), _ => Roof::Spire(h) };
    let r0 = (wide.min(deep) * 0.105).min(high * 0.075);
    let mut towers: Vec<Tower> = Vec::new();
    let put = |towers: &mut Vec<Tower>, at: D2, h: f64, r: f64, sides: usize, roof: Roof, ribs: bool, base: f64| {
        let f = foot(at, r * 1.1).min(base);
        let spire = match roof { Roof::Spire(s) | Roof::Crown(s) => s, _ => 0. };
        towers.push(Tower { at, foot: f, base, wall: base + h - spire, r, sides, roof, ribs, storeys: 0 });
    };
    // The great tower, and four slender ones that lean on it.
    let main = high * 0.40;
    put(&mut towers, [0., deep * 0.03], high, r0, 8, if c.roof == "battlements" { Roof::Battlements } else { Roof::Crown(main) }, true, yard);
    for k in 0..4 {
        let a = PI / 4. + PI / 2. * k as f64;
        let h = high * (0.72 - 0.10 * k as f64 + some(-0.03, 0.03));
        put(&mut towers, [a.cos() * r0 * 1.7, deep * 0.03 + a.sin() * r0 * 1.7], h, r0 * 0.44, 8, roof(h * 0.30), false, yard);
    }
    // Halls that cross under it, a third of its height.
    let (w1, eaves, ridge) = (wide * 0.15, yard + high * 0.20, yard + high * 0.34);
    let halls: [(D2, D2, f64, f64); 3] = [([-wide * 0.30, deep * 0.03], [wide * 0.30, deep * 0.03], w1, 1.), ([0., -deep * 0.27], [0., deep * 0.30], w1 * 0.92, 0.94), ([wide * 0.13, deep * 0.24], [wide * 0.34, deep * 0.20], w1 * 0.6, 0.62)];
    for (p, q, w, k) in halls {
        let f = foot(p, w * 0.6).min(foot(q, w * 0.6)).min(foot([(p[0] + q[0]) / 2., (p[1] + q[1]) / 2.], w * 0.6)).min(yard);
        b.hall(p, q, w, f, yard, yard + (eaves - yard) * k, yard + (ridge - yard) * k);
    }
    // Two rings of towers, the outer lower; the outer ones are joined by walls.
    let n = c.n.max(5) as usize;
    let outer = ((n as f64 * 0.42).round() as usize).clamp(5, 60);
    let inner = n.saturating_sub(outer + 5);
    for k in 0..inner {
        let a = TAU * (k as f64 + some(-0.22, 0.22)) / inner.max(1) as f64 + 0.35;
        let far = some(0.25, 0.37);
        let h = high * (0.74 - 0.95 * (far - 0.22)) * some(0.62, 1.);
        let r = r0 * some(0.34, 0.66);
        put(&mut towers, [a.cos() * wide * far, a.sin() * deep * far], h, r, if some(0., 1.) < 0.3 { 4 } else { 8 }, roof((h * some(0.26, 0.36)).min(r * 9.)), true, yard);
    }
    let from = towers.len();
    for k in 0..outer {
        let a = -PI / 2. + TAU * (k as f64 + 0.5 + some(-0.10, 0.10)) / outer as f64;
        let far = some(0.45, 0.49);
        let at = [a.cos() * wide * far, a.sin() * deep * far];
        // On the flank of a rock it stands lower than the yard.
        let base = if c.on.is_some() { (ground.under(at, 0., least) + r0 * 0.4).clamp(yard - high * 0.34, yard) } else { yard };
        let h = high * some(0.22, 0.42) + (yard - base) * 0.6;
        let r = r0 * some(0.46, 0.74);
        put(&mut towers, at, h, r, 8, if some(0., 1.) < 0.25 { Roof::Battlements } else { roof((h * some(0.30, 0.42)).min(r * 6.)) }, true, base);
    }
    for k in 0..outer {
        let (p, q) = (towers[from + k], towers[from + (k + 1) % outer]);
        let top = (p.base + q.base) / 2. + high * 0.115;
        let thick = (r0 * 0.34).clamp(0.6, 4.);
        // Seen from outside the way from one to the next is to the right.
        let f = [foot(p.at, thick), foot(q.at, thick), foot([(p.at[0] + q.at[0]) / 2., (p.at[1] + q.at[1]) / 2.], thick)];
        let low = f[2].min(f[0]).min(f[1]);
        b.rampart(p.at, q.at, [low, low], top, thick);
    }
    for t in &towers { b.tower(t) }
    // Its gate, in the wall at the front.
    let (p, q) = (towers[from + outer - 1], towers[from]);
    let mid = [(p.at[0] + q.at[0]) / 2., (p.at[1] + q.at[1]) / 2.];
    let (h, thick) = (high * 0.10, (r0 * 0.34).clamp(0.6, 4.));
    let z = (p.base + q.base) / 2.;
    let own = |x: D3| [mid[0] + x[0], mid[1] + x[1] - thick * 0.55, x[2] + z];
    let a = Arch::new(h * 0.30, 0., h * 0.42, c.point);
    let mut d = b.on(&own);
    // The door goes down to its foot, so the wall's outline goes up round it.
    let hole = a.plain(0., d.fine);
    let mut face = vec![[-h * 0.55, 0.], [-a.half, 0.]];
    face.extend(hole.iter().skip(1).take(hole.len() - 2).copied());
    face.extend([[a.half, 0.], [h * 0.55, 0.], [h * 0.55, h * 1.05], [-h * 0.55, h * 1.05]]);
    d.w.slab(0, &[face], 0., thick * 0.7, &own);
    for (o, k) in [(0.04, 0.035), (0.11, 0.03)] { d.mould(&a.line(h * o, d.fine, &[0.]), false, 0., h * k, h * k * 1.4) }
    d.w.slab(3, &[vec![[-h * 0.32, a.top(0.)], [h * 0.32, a.top(0.)], [h * 0.32, 0.], [-h * 0.32, 0.]]], thick * 0.50, thick * 0.54, &own);
    Ok(ground.shift)
}

/// Rows of arches on piers, its middle over the origin, the way on top level.
fn aqueduct(b: &mut Builder, c: &Castle) {
    let [long, deep, high] = c.size;
    let (n, rows) = (c.n.max(1) as usize, c.tiers.max(1) as usize);
    let fine = b.fine;
    let bay = long / n as f64;
    let mut z = 0.;
    // Each row lower than the one under it, and as many arches or twice as many.
    let share: Vec<f64> = (0..rows).map(|k| 0.62f64.powi(k as i32)).collect();
    let all: f64 = share.iter().sum();
    let way = high * 0.05;
    let id = |p: D3| p;
    for (k, s) in share.iter().enumerate() {
        let tall = (high - way) * s / all;
        let last = k + 1 == rows;
        let many = if last && rows > 1 { n * 2 } else { n };
        let own = long / many as f64;
        let pier = own * 0.13;
        let thick = deep * (1. - 0.16 * k as f64);
        let mut a = Arch::new(own / 2. - pier, z, 0., c.point);
        a.spring = (z + tall - own * 0.12 - a.top(0.)).max(z + tall * 0.12);
        let low = if k == 0 { z - c.root } else { z };
        // One wall whose lower edge goes up and down over the piers.
        let mut line: Vec<D2> = vec![[-long / 2. - pier, z + tall], [long / 2. + pier, z + tall], [long / 2. + pier, low]];
        for i in (0..many).rev() {
            let x = -long / 2. + (i as f64 + 0.5) * own;
            let mut arch = Arch { x, foot: low, ..a }.line(0., fine, &[low]);
            // From its right foot over to its left.
            if arch[0][0] < arch[arch.len() - 1][0] { arch.reverse() }
            line.extend(arch);
        }
        line.push([-long / 2. - pier, low]);
        b.w.slab(0, &[line], -thick / 2., thick / 2., &id);
        for e in [1., -1.] {
            let to = |p: D3| [p[0] * e, p[1] * e, p[2]];
            let mut d = b.on(&to);
            for i in 0..many {
                let x = -long / 2. + (i as f64 + 0.5) * own;
                let arch = Arch { x, ..a };
                d.mould(&arch.plain(own * 0.030, fine), false, -thick / 2., own * 0.030, own * 0.022);
                if fine > 5 { d.mould(&arch.line(own * 0.075, fine, &[]), false, -thick / 2., own * 0.012, own * 0.030) }
            }
            for i in 0..=many {
                let x = -long / 2. + i as f64 * own;
                // Where an arch begins, and a pier that leans out to its foot.
                d.block([x - pier * 1.18, -thick / 2. - pier * 0.20, a.spring - pier * 0.30], [x + pier * 1.18, 0., a.spring]);
                let lean = (a.spring - low) * 0.05;
                d.wedge(x - pier * 0.72, x + pier * 0.72, &[[-thick / 2. - pier * 0.24 - lean, low], [0., low], [0., a.spring - pier * 0.3], [-thick / 2. - pier * 0.10, a.spring - pier * 0.3]]);
            }
            d.mould(&[[-long / 2. - pier, z + tall], [long / 2. + pier, z + tall]], false, -thick / 2., own * 0.030, own * 0.045);
        }
        z += tall;
    }
    let thick = deep * (1. - 0.16 * (rows - 1) as f64);
    let end = long / 2. + bay * 0.1;
    let mut d = b.on(&id);
    d.block([-end, -thick * 0.60, z], [end, thick * 0.60, z + way * 0.32]);
    for e in [-1., 1.] { let (y0, y1) = (e * thick * 0.56, e * thick * 0.40); d.block([-end, y0.min(y1), z + way * 0.30], [end, y0.max(y1), z + way]) }
}

/// A piece of it, each fewer sided the farther off.
pub fn castle_part(c: &Castle, part: u8, level: u8) -> Result<Mesh, String> {
    type Had = Vec<(Vec<u8>, std::sync::Arc<Vec<Mesh>>)>;
    static LAST: std::sync::Mutex<Had> = std::sync::Mutex::new(Vec::new());
    let key = serde_json::to_vec(&(c, level)).map_err(|e| e.to_string())?;
    if let Some(m) = LAST.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|x| x.0 == key) { return Ok(m.1[part as usize].clone()) }
    let made = std::sync::Arc::new(whole(c, level)?);
    let out = made[part as usize].clone();
    let mut last = LAST.lock().unwrap_or_else(|e| e.into_inner());
    last.insert(0, (key, made));
    last.truncate(4);
    Ok(out)
}

fn whole(c: &Castle, level: u8) -> Result<Vec<Mesh>, String> {
    let mut w = Works::new(c.seed, 0xCA57, level, MATS.len());
    w.apart = c.size[2] * 1e-5;
    let fine = [12, 6, 4, 4][level.min(3) as usize];
    let mut shift = [0.; 2];
    let mut b = Builder { w: &mut w, fine, lit: c.lit, point: c.point };
    match c.what.as_str() {
        "tower" => {
            let [wide, _, high] = c.size;
            let r = wide / 2. / 1.2;
            let spire = match c.roof.as_str() { "battlements" | "flat" => 0., _ => (high * 0.34).min(r * 7.) };
            let roof = match c.roof.as_str() { "battlements" => Roof::Battlements, "flat" => Roof::Flat, "crown" => Roof::Crown(spire), _ => Roof::Spire(spire) };
            b.tower(&Tower { at: [0.; 2], foot: -c.root, base: 0., wall: high - spire, r, sides: c.n as usize, roof, ribs: true, storeys: c.tiers as usize });
        }
        "aqueduct" => aqueduct(&mut b, c),
        _ => shift = castle(&mut b, c)?,
    }
    Ok((0..MATS.len()).map(|k| { let mut m = w.lent(k); if shift != [0.; 2] { m.transform(&relay_mesh::math::Xf::translate([shift[0], shift[1], 0.])) } m }).collect())
}
