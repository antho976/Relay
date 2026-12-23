//! Pictures of a painted model as a game would light it: colour, normal, roughness, metal and
//! occlusion read from the very files that are exported, under a softly lit studio. Ray by ray on
//! the processor, so no graphics card or window is needed. And the pictures themselves, laid out.

use super::paint::{light, pixels, seen};
use super::{Kind, Maps};
use crate::finish::Finished;
use super::stuff::Stuff;
use crate::gltf::palette;
use crate::view::{PaneInfo, Sheet, Views, GROUND};
use rayon::prelude::*;
use relay_mesh::bvh::{Bvh, Wide};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// What a picture of a painted model shows.
#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Serialize, serde::Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Show {
    /// Lit, with all its maps.
    Textured,
    /// The same with one grey for its colour: what the normal map and roughness do.
    Clay,
    /// Squares of 64 pixels: stretch and how dense the picture is.
    Checker,
    /// Where each face lies in the picture; red where two do.
    Uv,
    /// All the pictures side by side.
    Maps,
    Color,
    Normal,
    Orm,
    Ao,
    Rough,
    Metal,
    Height,
    Edge,
    Glow,
}

pub const SHOWS: &str = "textured, clay, checker, uv, maps, color, normal, orm, ao, rough, metal, height, edge or glow";

/// Where a picture is taken from.
#[derive(Debug, Clone, Copy)]
pub struct Eye {
    pub turn: f32,
    pub tilt: f32,
    /// How many times larger than all of it.
    pub zoom: f32,
    /// What is in the middle, when not the model's own.
    pub at: Option<V3>,
}

impl Default for Eye {
    fn default() -> Eye {
        Eye { turn: 35., tilt: 25., zoom: 1., at: None }
    }
}

/// A picture and its smaller copies.
struct Mips(Vec<(usize, Vec<[u8; 3]>)>);

impl Mips {
    fn read(bytes: &[u8]) -> Option<Mips> {
        let (mut n, mut p) = pixels(bytes).ok()?;
        let mut all = Vec::new();
        while n > 1 && all.len() < 8 {
            let h = n / 2;
            let half: Vec<[u8; 3]> = (0..h * h).into_par_iter().map(|i| {
                let (x, y) = (i % h * 2, i / h * 2);
                std::array::from_fn(|k| ((p[y * n + x][k] as u32 + p[y * n + x + 1][k] as u32 + p[(y + 1) * n + x][k] as u32 + p[(y + 1) * n + x + 1][k] as u32 + 2) / 4) as u8)
            }).collect();
            all.push((n, std::mem::replace(&mut p, half)));
            n = h;
        }
        all.push((n, p));
        Some(Mips(all))
    }

    fn at(&self, uv: [f32; 2], level: usize) -> V3 {
        let (n, p) = &self.0[level.min(self.0.len() - 1)];
        let m = *n as i64;
        let (x, y) = (uv[0] * *n as f32 - 0.5, (1. - uv[1]) * *n as f32 - 0.5);
        let (i, j) = (x.floor(), y.floor());
        let (fx, fy) = (x - i, y - j);
        let g = |dx: i64, dy: i64| p[((j as i64 + dy).rem_euclid(m) * m + (i as i64 + dx).rem_euclid(m)) as usize];
        let (a, b, c, d) = (g(0, 0), g(1, 0), g(0, 1), g(1, 1));
        std::array::from_fn(|k| ((a[k] as f32 * (1. - fx) + b[k] as f32 * fx) * (1. - fy) + (c[k] as f32 * (1. - fx) + d[k] as f32 * fx) * fy) / 255.)
    }
}

/// The pictures one of a model's materials wears.
struct Worn {
    color: Option<Mips>,
    normal: Option<Mips>,
    orm: Option<Mips>,
    glow: Option<Mips>,
    /// How much of it is there, where its colour picture says so.
    holes: Option<(usize, Vec<u8>)>,
    size: f32,
}

struct Stage<'a> {
    f: &'a Finished,
    /// What each material is beyond its pictures.
    stuffs: Vec<Option<Stuff>>,
    tree: Wide,
    /// One a material, where it has any.
    worn: Vec<Option<Worn>>,
    /// Pixels a metre on each face.
    dense: Vec<f32>,
    show: Show,
    lift: f32,
}

const KEY: V3 = [-0.46, -0.62, 0.64];

fn smooth(t: f32) -> f32 {
    let t = t.clamp(0., 1.);
    t * t * (3. - 2. * t)
}

/// The studio's light from a direction, as a surface so rough sees it: a pale room, a large soft
/// box above on the left, a tall one behind on the right, a wide weak one behind the eye.
fn room(d: V3, rough: f32, eye: V3) -> V3 {
    let up = smooth((d[2] / (0.35 + rough) + 1.) / 2.);
    let base: V3 = std::array::from_fn(|k| [0.15, 0.145, 0.14][k] + ([0.4, 0.43, 0.48][k] - [0.15, 0.145, 0.14][k]) * up);
    let boxed = |at: V3, size: f32, power: f32| {
        let c = dot(d, unit(at)).clamp(-1., 1.).acos();
        let soft = 0.06 + rough * 1.1;
        power * smooth(1. - (c - size) / soft) * (size * size) / (size * size + rough * rough * 0.6)
    };
    let a = boxed(KEY, 0.42, 3.4) + boxed([0.85, 0.3, 0.32], 0.24, 2.6) + boxed([0.1, 0.9, 0.5], 0.3, 0.9) + boxed(add(eye, [0., 0., -0.25]), 0.55, 0.42);
    [base[0] + a, base[1] + a * 0.985, base[2] + a * 0.96]
}

impl Stage<'_> {
    fn new<'a>(f: &'a Finished, stuffs: &[Stuff], show: Show) -> Stage<'a> {
        let stuffs = f.mats.iter().map(|m| stuffs.iter().find(|s| s.name == *m).cloned()).collect();
        let worn: Vec<Option<Worn>> = f.mats.par_iter().map(|m| {
            let maps = f.maps.as_ref()?.of(m)?;
            let read = |k: Kind| maps.get(k).and_then(|b| Mips::read(b));
            let ((color, normal), (orm, glow)) = rayon::join(|| rayon::join(|| read(Kind::Color), || read(Kind::Normal)), || rayon::join(|| read(Kind::Orm), || read(Kind::Glow)));
            let holes = maps.has_holes().then(|| maps.get(Kind::Color).and_then(|b| super::paint::holes(b))).flatten();
            Some(Worn { color, normal, orm, glow, holes, size: maps.size as f32 })
        }).collect();
        let m = &f.mesh;
        let (uv, slot) = (m.v2s("uv"), m.u32s("mat"));
        let dense = (0..m.faces()).map(|t| uv.map_or(1000., |u| {
            let size = worn.get(slot.map_or(0, |s| s[t]) as usize).and_then(Option::as_ref).map_or(1024., |w| w.size);
            let (a, b, c) = (u[t * 3], u[t * 3 + 1], u[t * 3 + 2]);
            let flat = ((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])).abs() / 2.;
            (flat / m.face_area(t).max(1e-12)).sqrt() * size
        })).collect();
        let (lo, hi) = m.bounds().unwrap_or_default();
        Stage { f, stuffs, tree: Bvh::of(m).wide(), worn, dense, show, lift: len(sub(hi, lo)) * 2e-5 + 1e-5 }
    }

    /// The light a ray brings back; `px`: how many metres a pixel is there; `soft`: which part of
    /// the key's face its shadow is asked of.
    fn light(&self, from: V3, way: V3, px: f32, soft: V3) -> Option<V3> {
        self.seen(from, way, px, soft, 0)
    }

    /// `past`: how many clear or cut away faces it has come through.
    fn seen(&self, from: V3, way: V3, px: f32, soft: V3, past: u32) -> Option<V3> {
        let h = self.tree.ray(from, way, f32::MAX)?;
        let m = &self.f.mesh;
        let t = h.tri as usize;
        let v = m.face_verts(t);
        let p = add(from, mul(way, h.t));
        let [a, b, c] = [0, 1, 2].map(|k| m.positions[v[k] as usize]);
        let g = cross(sub(b, a), sub(c, a));
        let l = dot(g, g).max(1e-30);
        let (s, r) = (dot(cross(sub(p, a), sub(c, a)), g) / l, dot(cross(sub(b, a), sub(p, a)), g) / l);
        let q = [1. - s - r, s, r];
        let blend = |x: &[V3]| -> V3 { std::array::from_fn(|k| x[t * 3][k] * q[0] + x[t * 3 + 1][k] * q[1] + x[t * 3 + 2][k] * q[2]) };
        let mut n = m.v3s("normal").map_or(unit(g), blend);
        let uv = m.v2s("uv").map_or([0.; 2], |u| std::array::from_fn(|k| u[t * 3][k] * q[0] + u[t * 3 + 1][k] * q[1] + u[t * 3 + 2][k] * q[2]));
        let slot = m.u32s("mat").map_or(0, |s| s[t]) as usize;
        let worn = self.worn.get(slot).and_then(Option::as_ref);
        let (mut base, mut rough, mut metal, mut ao, mut lit) = (palette(crate::seed_of(self.f.mats.get(slot).map_or("", |s| s))).map(|x| light(x as f64 * 0.8) as f32), 0.75, 0., 1., [0.; 3]);
        let stuff = self.stuffs.get(slot).and_then(Option::as_ref).filter(|_| self.show == Show::Textured);
        let on = || self.seen(add(p, mul(way, self.lift)), way, px, soft, past + 1);
        if let Some((n, a)) = worn.and_then(|w| w.holes.as_ref()).filter(|_| past < 32) {
            let at = |x: f32| ((x.rem_euclid(1.) * *n as f32) as usize).min(n - 1);
            if (a[at(1. - uv[1]) * n + at(uv[0])] as f64) < stuff.and_then(|s| s.cut).unwrap_or(0.5) * 255. {
                return on();
            }
        }
        if let Some(s) = stuff.filter(|_| worn.is_none()) {
            let g = s.guess();
            (base, rough, metal) = (g.0.map(|x| x as f32), g.1.max(0.05) as f32, g.2 as f32);
            // No brighter than keeps its colour.
            let g = s.glow.unwrap_or_default();
            let top = g[0].max(g[1]).max(g[2]).max(1e-6);
            lit = g.map(|x| (x / top * (top * s.power.unwrap_or(1.)).min(1.1)) as f32);
        }
        if let Some(w) = worn {
            let level = (px * self.dense[t] / 1.4).max(1.).log2().round() as usize;
            if let Some(c) = &w.color {
                base = c.at(uv, level).map(|x| light(x as f64) as f32);
            }
            if let Some(o) = &w.orm {
                let o = o.at(uv, level);
                (ao, rough, metal) = (o[0], o[1].max(0.05), o[2]);
            }
            if let Some(g) = &w.glow {
                lit = g.at(uv, level).map(|x| light(x as f64) as f32 * 2.);
            }
            if let (Some(map), Some(tan), Some(side)) = (&w.normal, m.v3s("tangent"), m.f32s("tangent_w")) {
                let x = map.at(uv, level).map(|x| x * 2. - 1.);
                let tan = blend(tan);
                let bit = mul(cross(n, tan), side[t * 3]);
                n = add(add(mul(tan, x[0]), mul(bit, x[1])), mul(n, x[2]));
            }
        }
        if self.show == Show::Clay {
            (base, metal) = ([0.35; 3], 0.);
        }
        if self.show == Show::Checker {
            let k = worn.map_or(1024., |w| w.size) / 64.;
            let on = ((uv[0] * k).floor() + (uv[1] * k).floor()).rem_euclid(2.) > 0.5;
            // Colour runs across the picture, so pieces can be told from each other.
            base = if on { [0.7 * uv[0] + 0.1, 0.35, 0.7 * uv[1] + 0.1] } else { [0.62; 3] };
            (metal, rough) = (0., 0.8);
        }
        let mut n = unit(n);
        let eye = mul(way, -1.);
        let g = unit(g);
        if dot(g, eye) < 0. {
            // Seen from behind, as an engine's two-sided material shows it.
            if dot(n, eye) < 0. { n = mul(n, -1.); }
        }
        let nv = dot(n, eye).max(0.04);
        // Never a mirror that looks into the thing itself.
        let r = unit(sub(mul(n, 2. * dot(n, eye)), eye));
        let f0: V3 = std::array::from_fn(|k| 0.04 + (base[k] - 0.04) * metal);
        // How much of the room a rough thing gives back (Karis's fit).
        let k = [1. - rough, rough * -0.0275 + 0.0425, rough * -0.572 + 1.04, rough * 0.022 - 0.04];
        let a004 = (k[0] * k[0]).min((-9.28 * nv).exp2()) * k[0] + k[1];
        let (sa, sb) = (-1.04 * a004 + k[2], 1.04 * a004 + k[3]);
        let spec = room(r, rough, eye);
        let above = room(n, 1., eye);
        let seen_ao = (ao + (ao - 1.) * (1. - rough) * 0.3).clamp(0., 1.);
        let sun = unit(KEY);
        let nl = dot(n, sun);
        // From the round surface the normals tell of, not the flat face: else a face that turns
        // from the light a little before its neighbour would throw its edge on it (Hanika 2021).
        let out = if dot(g, eye) < 0. { -1. } else { 1. };
        let mut start = p;
        if let Some(ns) = m.v3s("normal") {
            for (k, v) in [a, b, c].into_iter().enumerate() {
                let n = mul(ns[t * 3 + k], out);
                start = add(start, mul(n, -dot(sub(p, v), n).min(0.) * q[k]));
            }
        }
        let shade = if nl > 0. && self.tree.ray(add(start, mul(g, out * self.lift)), soft, f32::MAX).is_none() { nl } else { 0. };
        // The key's own glint (GGX).
        let half = unit(add(sun, eye));
        let (nh, a2) = (dot(n, half).max(0.), (rough * rough).powi(2).max(2e-4));
        let d = a2 / (std::f32::consts::PI * ((nh * nh) * (a2 - 1.) + 1.).powi(2));
        let vis = 0.5 / (nl.max(0.01) * (nv * nv * (1. - a2) + a2).sqrt() + nv * (nl.max(0.) * nl.max(0.) * (1. - a2) + a2).sqrt()).max(1e-3);
        let glint = (d * vis * shade * 1.7).min(12.);
        let fr = (1. - dot(eye, half).max(0.)).powi(5);
        let own: V3 = std::array::from_fn(|k| {
            let diffuse = base[k] * (1. - metal) * (above[k] * 0.55 * ao + shade * [1.5, 1.46, 1.38][k]);
            let shine = spec[k] * (f0[k] * sa + sb) * seen_ao + glint * (f0[k] + (1. - f0[k]) * fr);
            diffuse + shine + lit[k]
        });
        // Cloth hides more from the side; glass hides its rim, and tints what is behind it.
        let clear = stuff.map_or(0., |s| if s.sheer > 0. { (s.sheer as f32).powf(1. / nv.max(0.1)) } else { s.glass as f32 * (1. - (1. - nv).powi(3)) });
        if clear <= 0. || past >= 32 {
            return Some(own);
        }
        // The grey the picture is drawn on, where nothing is behind.
        let behind = on().unwrap_or([0.028, 0.03, 0.034]);
        let glass = stuff.is_some_and(|s| s.sheer <= 0.);
        Some(std::array::from_fn(|k| if glass { own[k] * (1. - clear) + spec[k] * 0.12 + behind[k] * base[k] * clear } else { own[k] * (1. - clear) + behind[k] * clear }))
    }
}

/// Straight for what is dark and middling, bent over for what is bright.
fn film(x: f32) -> f32 {
    let x = x * 0.92;
    seen(if x < 0.6 { x } else { 0.6 + 0.4 * (1. - (-(x - 0.6) / 0.4).exp()) })
}

struct Camera {
    right: V3,
    up: V3,
    ahead: V3,
    mid: V3,
    /// Metres across half the picture, at the middle.
    half: f32,
    /// How far back the eye is; 0 for none: every ray the same way.
    back: f32,
    /// Far enough out to be clear of all of it, and no farther: a long way costs exactness.
    far: f32,
}

impl Camera {
    fn new(f: &Finished, view: Views, eye: &Eye) -> Camera {
        let (turn, tilt, deep) = match view {
            Views::Front => (0., 0., false),
            Views::Side => (90., 0., false),
            Views::Top => (0., 90., false),
            _ => (eye.turn, eye.tilt.clamp(-89., 89.), true),
        };
        let ((st, ct), (sl, cl)) = (f32::sin_cos(turn * std::f32::consts::PI / 180.), f32::sin_cos(tilt * std::f32::consts::PI / 180.));
        let ahead = [-st * cl, ct * cl, -sl];
        let right = [ct, st, 0.];
        let up = cross(right, ahead);
        let (lo, hi) = f.mesh.bounds().unwrap_or_default();
        let c = eye.at.unwrap_or(mul(add(lo, hi), 0.5));
        let (mut a, mut b) = ([f32::MAX; 2], [f32::MIN; 2]);
        for p in f.mesh.positions.iter() {
            let q = [dot(sub(*p, c), right), dot(sub(*p, c), up)];
            (0..2).for_each(|k| { a[k] = a[k].min(q[k]); b[k] = b[k].max(q[k]); });
        }
        let span = |a: [f32; 2], b: [f32; 2]| ((b[0] - a[0]).max(b[1] - a[1]) / 2.).max(1e-4);
        let far = len(sub(hi, lo)) + 1e-3;
        let mut half = span(a, b);
        let back = if deep { half.max(far * 0.35) * 5. } else { 0. };
        let middle = |c: V3, a: [f32; 2], b: [f32; 2]| add(c, add(mul(right, (a[0] + b[0]) / 2.), mul(up, (a[1] + b[1]) / 2.)));
        let mut mid = middle(c, a, b);
        if deep {
            // What is near looks larger: measured again as the eye sees it, twice, which settles it.
            for _ in 0..2 {
                (a, b) = ([f32::MAX; 2], [f32::MIN; 2]);
                for p in f.mesh.positions.iter() {
                    let d = sub(*p, mid);
                    let by = back / (back + dot(d, ahead)).max(back * 0.1);
                    let q = [dot(d, right) * by, dot(d, up) * by];
                    (0..2).for_each(|k| { a[k] = a[k].min(q[k]); b[k] = b[k].max(q[k]); });
                }
                mid = middle(mid, a, b);
                half = span(a, b);
            }
        }
        Camera { right, up, ahead, mid: eye.at.unwrap_or(mid), half: half * 1.06 / eye.zoom.max(0.05), back, far }
    }

    fn ray(&self, x: f32, y: f32) -> (V3, V3) {
        let on = add(self.mid, add(mul(self.right, x * self.half), mul(self.up, y * self.half)));
        if self.back == 0. {
            return (sub(on, mul(self.ahead, self.far)), self.ahead);
        }
        let from = sub(self.mid, mul(self.ahead, self.back));
        (from, unit(sub(on, from)))
    }
}

/// A painted model lit, one view or the sheet of four.
pub fn lit(f: &Finished, stuffs: &[Stuff], show: Show, views: Views, size: u32, eye: Eye) -> Sheet {
    let stage = Stage::new(f, stuffs, show);
    let size = size.clamp(64, 4096);
    let layout: Vec<(Views, u32, u32)> = if views == Views::Sheet { vec![(Views::Front, 0, 0), (Views::Side, 1, 0), (Views::Top, 0, 1), (Views::Solid, 1, 1)] } else { vec![(views, 0, 0)] };
    let cells = if views == Views::Sheet { 2 } else { 1 };
    let cell = size / cells;
    let side = cell * cells;
    let mut rgba: Vec<u8> = GROUND.iter().copied().cycle().take((side * side * 4) as usize).collect();
    let mut panes = Vec::new();
    for (view, cx, cy) in layout {
        let cam = Camera::new(f, view, &eye);
        let px = cam.half * 2. / cell as f32;
        let across = unit(cross(KEY, [0., 0., 1.]));
        rgba.par_chunks_mut((side * 4) as usize).enumerate().skip((cy * cell) as usize).take(cell as usize).for_each(|(y, row)| {
            let y = y as u32 - cy * cell;
            for x in 0..cell {
                let (mut sum, mut hit) = ([0f32; 3], 0.);
                let a = (52.982_918 * (0.067_110_56 * x as f32 + 0.005_837_15 * y as f32).fract()).fract() * std::f32::consts::TAU;
                for (i, (dx, dy)) in [(0.375, 0.125), (0.875, 0.375), (0.625, 0.875), (0.125, 0.625)].into_iter().enumerate() {
                    let (s, c) = (a + i as f32 * std::f32::consts::FRAC_PI_2).sin_cos();
                    let r = 0.02 + 0.012 * i as f32;
                    let soft = unit(add(unit(KEY), add(mul(across, c * r), mul(cross(unit(KEY), across), s * r))));
                    let (from, way) = cam.ray((x as f32 + dx) / cell as f32 * 2. - 1., 1. - (y as f32 + dy) / cell as f32 * 2.);
                    if let Some(c) = stage.light(from, way, px, soft) {
                        sum = add(sum, c.map(film));
                        hit += 1.;
                    }
                }
                if hit > 0. {
                    let d = ((cx * cell + x) * 4) as usize;
                    (0..3).for_each(|k| row[d + k] = ((sum[k] * 255. + GROUND[k] as f32 * (4. - hit)) / 4. + 0.5) as u8);
                }
            }
        });
        let flat = cam.back == 0.;
        let name = match view { Views::Front => "front", Views::Side => "side", Views::Top => "top", _ => "three-quarter" };
        let r = |x: f32| (x * 1e4).round() / 1e4;
        panes.push(PaneInfo { view: name.into(), across: flat.then(|| r(cam.half * 2.)), up: flat.then(|| r(cam.half * 2.)), area: [cx * cell, cy * cell, cell, cell] });
    }
    if cells == 2 {
        rule(&mut rgba, side, cell);
    }
    Sheet { width: side, height: side, rgba, panes }
}

fn rule(rgba: &mut [u8], side: u32, cell: u32) {
    for i in 0..side {
        for (x, y) in [(i, cell), (cell, i)] {
            let d = ((y.min(side - 1) * side + x.min(side - 1)) * 4) as usize;
            rgba[d..d + 4].copy_from_slice(&[90, 94, 100, 255]);
        }
    }
}

/// A square picture made `size` wide: the mean of what falls in each pixel.
fn fitted(n: usize, p: &[[u8; 3]], size: usize) -> Vec<[u8; 3]> {
    let by = n as f32 / size as f32;
    (0..size * size).into_par_iter().map(|i| {
        let (x, y) = ((i % size) as f32 * by, (i / size) as f32 * by);
        let (x0, y0) = (x as usize, y as usize);
        let (x1, y1) = (((x + by).ceil() as usize).clamp(x0 + 1, n), ((y + by).ceil() as usize).clamp(y0 + 1, n));
        let mut s = [0u32; 3];
        for j in y0..y1 { for i in x0..x1 { (0..3).for_each(|k| s[k] += p[j * n + i][k] as u32); } }
        let all = ((x1 - x0) * (y1 - y0)) as u32;
        s.map(|x| (x / all) as u8)
    }).collect()
}

fn flat(maps: &Maps, show: Show, size: usize) -> Option<Vec<[u8; 3]>> {
    let (kind, one) = match show {
        Show::Color => (Kind::Color, None),
        Show::Normal => (Kind::Normal, None),
        Show::Orm => (Kind::Orm, None),
        Show::Ao => (Kind::Orm, Some(0)),
        Show::Rough => (Kind::Orm, Some(1)),
        Show::Metal => (Kind::Orm, Some(2)),
        Show::Height => (Kind::Height, None),
        Show::Edge => (Kind::Edge, None),
        _ => (Kind::Glow, None),
    };
    let (n, p) = pixels(maps.get(kind)?).ok()?;
    let mut p = fitted(n, &p, size);
    if let Some(k) = one {
        p.iter_mut().for_each(|p| *p = [p[k]; 3]);
    }
    Some(p)
}

fn sheet(cells: &[(String, Vec<[u8; 3]>)], cell: usize, across: usize) -> Sheet {
    let rows = cells.len().div_ceil(across);
    let (w, h) = (across * cell, rows * cell);
    let mut rgba: Vec<u8> = GROUND.iter().copied().cycle().take(w * h * 4).collect();
    let mut panes = Vec::new();
    for (i, (name, p)) in cells.iter().enumerate() {
        let (cx, cy) = (i % across * cell, i / across * cell);
        for y in 0..cell {
            for x in 0..cell {
                let d = ((cy + y) * w + cx + x) * 4;
                rgba[d..d + 3].copy_from_slice(&if across > 1 && (x == 0 || y == 0) { [90, 94, 100] } else { p[y * cell + x] });
            }
        }
        panes.push(PaneInfo { view: name.clone(), across: None, up: None, area: [cx as u32, cy as u32, cell as u32, cell as u32] });
    }
    Sheet { width: w as u32, height: h as u32, rgba, panes }
}

/// Cells for some of a model's sets, side by side, as near a square as they make.
fn beside(cells: Vec<(String, Vec<[u8; 3]>)>, cell: usize) -> Sheet {
    let across = (cells.len() as f32).sqrt().ceil() as usize;
    sheet(&cells, cell, across)
}

/// How large a cell is when so many share a picture.
fn cell(n: usize, size: u32) -> usize {
    (size.clamp(128, 4096) as usize / (n as f32).sqrt().ceil() as usize).max(64)
}

/// The pictures themselves: one, or all in a sheet. Of a model with several sets each has its own,
/// named by its material.
pub fn maps(m: &Maps, show: Show, size: u32) -> Result<Sheet, String> {
    if !m.others.is_empty() {
        let shows: Vec<(&str, Show)> = if show == Show::Maps { vec![("color", Show::Color), ("normal", Show::Normal), ("orm", Show::Orm)] } else { vec![("", show)] };
        let each = if shows.len() > 1 { (size.clamp(192, 4096) / 3) as usize } else { cell(m.all().count(), size) };
        let cells: Vec<(String, Vec<[u8; 3]>)> = m.all().flat_map(|m| shows.iter().filter_map(move |(n, s)| Some((format!("{} {n}", m.material).trim().to_string(), flat(m, *s, each)?)))).collect();
        if cells.is_empty() {
            return Err(format!("no set of it has a {} picture: no layer asks for one", serde_json::to_value(show).ok().and_then(|v| v.as_str().map(str::to_string)).unwrap_or_default()));
        }
        return Ok(if shows.len() > 1 { sheet(&cells, each, 3) } else { beside(cells, each) });
    }
    if show == Show::Maps {
        let cell = (size.clamp(192, 4096) / 3) as usize;
        let cells: Vec<(String, Vec<[u8; 3]>)> = [("color", Show::Color), ("normal", Show::Normal), ("ao", Show::Ao), ("rough", Show::Rough), ("metal", Show::Metal), ("height", Show::Height), ("edge", Show::Edge), ("glow", Show::Glow)].into_iter().filter_map(|(n, s)| Some((n.to_string(), flat(m, s, cell)?))).take(6).collect();
        return Ok(sheet(&cells, cell, 3));
    }
    let size = size.clamp(64, 4096) as usize;
    let name = serde_json::to_value(show).ok().and_then(|v| v.as_str().map(str::to_string)).unwrap_or_default();
    flat(m, show, size).map(|p| sheet(&[(name.clone(), p)], size, 1)).ok_or_else(|| format!("{} has no {name} picture: no layer of it asks for one", m.material))
}

/// Where each face lies in the picture, or in each of its sets' pictures.
pub fn layout(f: &Finished, size: u32) -> Sheet {
    match &f.maps {
        Some(m) if !m.others.is_empty() => {
            let n = cell(m.all().count(), size);
            beside(m.all().map(|m| (m.material.clone(), laid(f, Some(&m.material), n))).collect(), n)
        }
        m => {
            let n = size.clamp(128, 4096) as usize;
            sheet(&[("uv".into(), laid(f, m.as_ref().map(|m| m.material.as_str()), n))], n, 1)
        }
    }
}

/// One set's layout: pieces in their own colours, their faces' edges, red
/// where two lie on one place.
fn laid(f: &Finished, of: Option<&str>, n: usize) -> Vec<[u8; 3]> {
    let m = &f.mesh;
    let mut l = super::uv::Layout { uv: m.v2s("uv").map(<[[f32; 2]]>::to_vec).unwrap_or_default(), ..Default::default() };
    let slot = m.u32s("mat");
    let on = |t: usize| of.is_none_or(|x| f.mats.get(slot.map_or(0, |s| s[t]) as usize).is_some_and(|m| m == x));
    // Faces that share a place in both the model and the picture are one piece.
    let mut root: Vec<u32> = (0..m.faces() as u32).collect();
    fn top(r: &mut [u32], mut x: u32) -> u32 { while r[x as usize] != x { r[x as usize] = r[r[x as usize] as usize]; x = r[x as usize]; } x }
    let mut seen: std::collections::HashMap<(u32, [u32; 2]), u32> = std::collections::HashMap::new();
    for t in (0..m.faces()).filter(|t| on(*t)) {
        for k in 0..3 {
            let c = t * 3 + k;
            let key = (m.corner_verts[c], l.uv[c].map(f32::to_bits));
            let o = *seen.entry(key).or_insert(t as u32);
            let (a, b) = (top(&mut root, o), top(&mut root, t as u32));
            root[a.max(b) as usize] = a.min(b);
        }
    }
    l.piece = (0..m.faces()).map(|t| if on(t) { top(&mut root, t as u32) } else { u32::MAX }).collect();
    let (faces, _) = super::bake::raster(&l, n, 0);
    let mut p: Vec<[u8; 3]> = faces.par_iter().map(|t| if *t == u32::MAX { [30, 31, 34] } else { palette(l.piece[*t as usize] as u64 + 3).map(|x| (x * 190.) as u8) }).collect();
    // Drawn again in the other order: a place two faces have shows another face then.
    let back: Vec<u32> = (0..m.faces() as u32).rev().collect();
    let turned = super::uv::Layout { uv: back.iter().flat_map(|t| l.uv[*t as usize * 3..*t as usize * 3 + 3].to_vec()).collect(), piece: back.iter().map(|t| l.piece[*t as usize]).collect(), ..Default::default() };
    let (again, _) = super::bake::raster(&turned, n, 0);
    p.par_iter_mut().zip(&faces).zip(&again).for_each(|((p, a), b)| if *a != u32::MAX && *b != u32::MAX && *a != back[*b as usize] { *p = [230, 40, 40] });
    for t in (0..m.faces()).filter(|t| on(*t)) {
        for k in 0..3 {
            let (a, b) = (l.uv[t * 3 + k], l.uv[t * 3 + (k + 1) % 3]);
            let (a, b) = ([a[0] * n as f32, (1. - a[1]) * n as f32], [b[0] * n as f32, (1. - b[1]) * n as f32]);
            let steps = (b[0] - a[0]).abs().max((b[1] - a[1]).abs()).ceil().max(1.) as usize;
            for i in 0..=steps {
                let s = i as f32 / steps as f32;
                let (x, y) = ((a[0] + (b[0] - a[0]) * s) as usize, (a[1] + (b[1] - a[1]) * s) as usize);
                if x < n && y < n && p[y * n + x] != [230, 40, 40] {
                    p[y * n + x] = p[y * n + x].map(|c| (c as f32 * 0.62) as u8);
                }
            }
        }
    }
    p
}

/// A tile on a lit slab, twice each way, so its seams show if it has any.
pub fn slab(m: &Maps, metres: f32) -> Finished {
    use relay_mesh::{Data, Domain, Mesh};
    use std::sync::Arc;
    let w = metres;
    let mut mesh = Mesh::from_triangles(vec![[-w, -w, 0.], [w, -w, 0.], [w, w, 0.], [-w, w, 0.]], &[[0, 1, 2], [0, 2, 3]]);
    mesh.set_layer("normal", Domain::Corner, Data::V3(Arc::new(vec![[0., 0., 1.]; 6])));
    mesh.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0., 0.], [2., 0.], [2., 2.], [0., 0.], [2., 2.], [0., 2.]])));
    mesh.set_layer("tangent", Domain::Corner, Data::V3(Arc::new(vec![[1., 0., 0.]; 6])));
    mesh.set_layer("tangent_w", Domain::Corner, Data::F32(Arc::new(vec![1.; 6])));
    mesh.set_layer("mat", Domain::Face, Data::U32(Arc::new(vec![0; 2])));
    Finished { name: m.material.clone(), mesh, mats: vec![m.material.clone()], collision: Vec::new(), timings: Default::default(), notes: Vec::new(), maps: Some(Arc::new(m.clone())), worn: Vec::new() }
}
