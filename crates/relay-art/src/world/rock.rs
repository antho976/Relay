//! Stones: a body of fracture planes, layers and blocks laid out on a grid, and its skin.

use crate::sculpt::grid::{cell_for, smoothstep, Grid};
use crate::sculpt::net::MARK;
use crate::tex::noise;
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::sync::Arc;

pub const KINDS: [&str; 6] = ["boulder", "crag", "layered", "cliff", "slab", "pebble"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Rock {
    pub size: [f64; 3],
    pub kind: String,
    pub seed: u64,
    /// How broken it is, 0 to 1.
    pub rough: f64,
    /// Places across its longest side.
    pub fine: u32,
}

struct Body {
    h: V3,
    planes: Vec<(V3, f32)>,
    /// How round the planes' meetings are.
    k: f32,
    /// How thick a layer is and how far one stands out past the next; none at 0.
    layers: [f32; 2],
    /// Which way up the layers lie.
    up: V3,
    /// How large a block is each way, and how far one stands out past the next.
    block: V3,
    out: f32,
    /// The wear on top: how wide and how high.
    grain: [f32; 2],
    wall: bool,
    foot: f32,
    seed: u32,
    /// How far apart the places it is asked at are: nothing on it is sharper.
    cell: f32,
}

fn body(s: &Rock) -> Body {
    let mut d = crate::model::Dice::new(s.seed, 0x0C);
    let size = s.size.map(|x| x as f32);
    let most = size.iter().fold(0f32, |a, b| a.max(*b));
    let wall = s.kind == "cliff";
    // It stands on its foot, a part of it cut away below.
    let sunk = if wall { 1. } else if s.kind == "pebble" { 0.94 } else { 0.72 };
    let h = [size[0] / 2., size[1] / 2., size[2] / (1. + sunk)];
    let r = s.rough.clamp(0., 1.) as f32 * 2.;
    let (n, k, near) = match s.kind.as_str() { "boulder" => (15, 0.055, [0.70, 0.98]), "pebble" => (5, 0.4, [0.86, 1.05]), "slab" => (12, 0.03, [0.7, 0.96]), "layered" => (12, 0.05, [0.66, 0.95]), "cliff" => (0, 0.04, [1., 1.]), _ => (20, 0.022, [0.6, 0.94]) };
    let turn = d.from(0., std::f64::consts::TAU);
    let planes = (0..n).map(|i| {
        // Evenly over the ball, each a little off its place.
        let z = 1. - 2. * (i as f64 + 0.5) / n as f64;
        let a = turn + i as f64 * 2.399_963;
        let q = (1. - z * z).sqrt();
        let w: V3 = [(q * a.cos() + d.from(-0.35, 0.35)) as f32, (q * a.sin() + d.from(-0.35, 0.35)) as f32, (z + d.from(-0.3, 0.3)) as f32];
        // Sides of what lies in layers stand steep.
        let w = unit(if matches!(s.kind.as_str(), "layered" | "slab") { [w[0], w[1], w[2] * 0.35] } else { w });
        let reach = len(std::array::from_fn(|k| w[k] * h[k]));
        (w, reach * d.from(near[0], near[1]) as f32)
    }).collect();
    let up = unit([d.from(-0.16, 0.16) as f32, d.from(-0.16, 0.16) as f32, 1.]);
    let least = size.iter().fold(f32::MAX, |a, b| a.min(*b));
    let (layers, block, out, grain) = match s.kind.as_str() {
        "layered" => ([size[2] / 7., 0.045 * most], [most * 0.34, most * 0.34, size[2] / 3.], 0.03 * most, [0.12 * most, 0.010 * most]),
        "slab" => ([least / 4., 0.02 * most], [most * 0.6; 3], 0.012 * most, [0.12 * most, 0.007 * most]),
        "cliff" => ([size[2] / 9., 0.045 * most], [size[2] * 0.19, size[2] * 0.3, size[2] * 0.42], 0.10 * most.min(size[2]), [0.10 * size[2], 0.012 * size[2]]),
        "boulder" => ([1., 0.], [most * 0.55; 3], 0.020 * most, [0.15 * most, 0.013 * most]),
        "pebble" => ([1., 0.], [most; 3], 0., [0.4 * most, 0.012 * most]),
        _ => ([1., 0.], [most * 0.27, most * 0.27, most * 0.36], 0.044 * most, [0.13 * most, 0.012 * most]),
    };
    Body { h, planes, k: k * most, layers: [layers[0], layers[1] * r], up, block, out: out * r, grain: [grain[0], grain[1] * r], wall, foot: h[2] * sunk, seed: s.seed as u32 ^ (s.seed >> 32) as u32, cell: 0. }
}

/// The larger of two, run together over `k`.
fn most_of(a: f32, b: f32, k: f32) -> f32 {
    -crate::sculpt::grid::melt(-a, -b, k.max(1e-6))
}

impl Body {
    /// How far off its rough shape a place is, and no more than this is added by the rest.
    fn rough(&self, p: V3) -> f32 {
        let big = self.h.iter().fold(0f32, |a, b| a.max(*b));
        let w = |k: u32| noise::smooth(mul(p, 0.9 / big), self.seed.wrapping_add(k), [0; 3]) * big * 0.13;
        let q = add(p, [w(1), w(2), w(3)]);
        if self.wall {
            // A face that leans back, its top broken, its back and foot flat.
            let lean = q[1] + self.h[1] * 0.35 - (q[2] / self.h[2]) * self.h[1] * 0.4;
            let bulge = noise::smooth([q[0] / self.h[2] * 0.9, 3.1, q[2] / self.h[2] * 0.6], self.seed ^ 77, [0; 3]) * self.h[1] * 0.5;
            let front = -(lean + bulge) - self.h[1] * 0.1;
            let top = q[2] - self.h[2] * (0.86 + 0.14 * noise::smooth([q[0] / self.h[2] * 1.3, 0.7, 0.3], self.seed ^ 78, [0; 3]));
            let side = p[0].abs() - self.h[0];
            return most_of(most_of(front, top, self.k * 2.), most_of(side, p[1] - self.h[1], 1e-4), 1e-4).max(-p[2] - self.h[2]);
        }
        let e = len(std::array::from_fn(|k| q[k] / self.h[k]));
        let g = len(std::array::from_fn(|k| q[k] / (self.h[k] * self.h[k])));
        let mut d = if g > 1e-9 { e * (e - 1.) / g } else { -self.h[0] };
        for (n, o) in &self.planes { d = most_of(d, dot(q, *n) - o, self.k) }
        d.max(-p[2] - self.foot)
    }

    fn reach(&self) -> f32 {
        self.layers[1] + self.out + self.grain[1] * 2.
    }

    /// What layers, blocks and grain add there: more is farther in.
    fn over(&self, p: V3) -> f32 {
        let mut d = 0.;
        let n = |f: f32, k: u32| noise::smooth(mul(p, f), self.seed.wrapping_add(k), [0; 3]);
        if self.layers[1] > 0. {
            let t = self.layers[0];
            let l = (dot(p, self.up) + n(0.6 / t / 4., 11) * t * 0.5) / t;
            // Layers of different thickness: the numbers run faster here and slower there.
            let l = l + 0.32 * (l * 2.1).sin() + 0.2 * (l * 0.9 + 1.).sin();
            let (i, f) = (l.floor(), l - l.floor());
            let own = |i: f32| noise::unit(noise::hash(i as i32, 7, 7, self.seed)) - 0.5;
            // The top of one is a ledge; its face falls back to the crack under it.
            let least = self.cell / t;
            let step = own(i) + (own(i + 1.) - own(i)) * smoothstep(1. - (5. * least).clamp(0.14, 0.6), 1., f);
            d += self.layers[1] * (step + 0.35 * (1. - smoothstep(0., (4. * least).clamp(0.10, 0.4), f)));
        }
        if self.out > 0. {
            let wild = self.block[0] * 0.18;
            let q: V3 = [p[0] + n(1.6 / self.block[0], 21) * wild, p[1] + n(1.6 / self.block[0], 22) * wild, p[2] + n(1.6 / self.block[0], 23) * wild];
            let (a, b, id) = noise::cells(std::array::from_fn(|k| q[k] / self.block[k]), self.seed ^ 0x51, [0; 3]);
            let crack = 1. - smoothstep(0., (3. * self.cell / self.block[0]).clamp(0.07, 0.3), b - a);
            d += self.out * ((noise::unit(id) - 0.5) * 0.9 + crack * 0.22);
        }
        let (w, h) = (self.grain[0], self.grain[1]);
        let mut by = 1.;
        for o in 0..5 {
            let f = (1u32 << o) as f32 / w;
            let x = n(f, 31 + o);
            // Broken rather than soft: half of it is ridges.
            d += h * by * (x * 0.6 + (0.4 - x.abs()) * 0.7);
            by *= 0.52;
        }
        d
    }
}

pub fn rock(s: &Rock) -> Result<Mesh, String> {
    let mut b = body(s);
    let half: V3 = b.h;
    let reach = b.reach();
    let most = half.iter().fold(0f32, |a, b| a.max(*b)) * 2.;
    let (lo, hi) = (half.map(|x| -x * 1.04), half.map(|x| x * 1.04));
    let cell = cell_for(lo, hi, [reach; 3], most / s.fine.clamp(12, 400) as f32);
    b.cell = cell;
    let pad = reach + cell * 3.5;
    let lo: V3 = std::array::from_fn(|k| lo[k] - pad - cell * [0.137, 0.211, 0.173][k]);
    let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] + pad - lo[k]) / cell).ceil() as usize + 1);
    let mut d = vec![0f32; n[0] * n[1] * n[2]];
    const B: usize = 8;
    d.par_chunks_mut(n[0] * n[1] * B).enumerate().for_each(|(kb, slab)| {
        let layers = slab.len() / (n[0] * n[1]);
        let at = |i: usize, j: usize, k: usize| -> V3 { [lo[0] + i as f32 * cell, lo[1] + j as f32 * cell, lo[2] + k as f32 * cell] };
        for j0 in (0..n[1]).step_by(B) { for i0 in (0..n[0]).step_by(B) {
            // A block well off its skin is filled with one number.
            let mid = add(at(i0, j0, kb * B), [cell * (B - 1) as f32 / 2.; 3]);
            let far = b.rough(mid);
            let whole = far.abs() > reach + cell * B as f32 * 1.8;
            for k in 0..layers { for j in j0..(j0 + B).min(n[1]) { for i in i0..(i0 + B).min(n[0]) {
                let to = (k * n[1] + j) * n[0] + i;
                if whole { slab[to] = far; continue }
                let p = at(i, j, kb * B + k);
                let r = b.rough(p);
                slab[to] = if r.abs() > reach + cell * 4. { r } else { let foot = if b.wall { (-p[2] - b.h[2]).max(p[0].abs() - b.h[0]).max(p[1] - b.h[1]) } else { -p[2] - b.foot }; (r + b.over(p)).max(foot) };
            } } }
        } }
    });
    let mut g = Grid::filled(n, lo, cell, d);
    let net = g.net(true);
    if net.tris.is_empty() { return Err("the rock came to nothing; make it larger or give it another seed".into()) }
    // Where it stands out and where it lies low, for the paint.
    let bend: Vec<f32> = net.p.par_iter().map(|p| {
        let mut sum = 0.;
        for (h, w) in [(cell * 2.5, 0.5), (cell * 6., 0.5)] { for k in 0..3 { for s in [-h, h] { let mut q = *p; q[k] += s; sum += w * g.value(q) / h } } }
        sum / 6.
    }).collect();
    let mut m = net.mesh();
    m.set_layer(&format!("{MARK}edge"), Domain::Point, Data::F32(Arc::new(bend.iter().map(|b| (b * 5. - 0.35).clamp(0., 1.)).collect())));
    m.set_layer(&format!("{MARK}low"), Domain::Point, Data::F32(Arc::new(bend.iter().map(|b| (-b * 5. - 0.1).clamp(0., 1.)).collect())));
    // On its foot, and as large as was asked.
    let (a, z) = m.bounds().ok_or("the rock came to nothing")?;
    let k: V3 = std::array::from_fn(|k| s.size[k] as f32 / (z[k] - a[k]).max(1e-6));
    let p: Vec<V3> = m.positions.iter().map(|p| [(p[0] - (a[0] + z[0]) / 2.) * k[0], (p[1] - (a[1] + z[1]) / 2.) * k[1], (p[2] - a[2]) * k[2]]).collect();
    m.positions = Arc::new(p);
    let (f, c) = (m.faces(), m.corners());
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; c])));
    m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; f])));
    Ok(m)
}
