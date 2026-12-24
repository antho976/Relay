//! Paving with lines of another stone let into it: a round floor of rings and rays, or squares in
//! squares, with round drains; each stone cut to its place, and none quite level any more.

use super::gothic::{right, Draw};
use super::kit::Works;
use crate::model::curve::small;
use relay_mesh::math::{D3, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::f64::consts::TAU;

type D2 = [f64; 2];

pub const KINDS: [&str; 3] = ["rings", "squares", "flags"];
pub const MATS: [&str; 4] = ["Stone", "Inlay", "Mortar", "Drain"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Paving {
    pub kind: String,
    /// Along x, along y, and how thick a slab is.
    pub size: D3,
    /// How long a slab is, and how wide a line.
    pub slab: f64,
    pub line: f64,
    pub drains: u32,
    pub age: f64,
    pub seed: u64,
}

/// A stone of any outline, its upper edge taken off; it lies `high` with a little lean of its own.
fn stone(w: &mut Works, part: usize, of: &[D2], high: f64, thick: f64, bevel: f64, lean: D2) {
    let n = of.len();
    if n < 3 { return }
    let area: f64 = (0..n).map(|i| { let (a, b) = (of[i], of[(i + 1) % n]); a[0] * b[1] - b[0] * a[1] }).sum();
    if area.abs() < bevel * bevel * 8. { return }
    let s = area.signum();
    let mid: D2 = std::array::from_fn(|k| of.iter().map(|p| p[k]).sum::<f64>() / n as f64);
    let inset: Vec<D2> = (0..n).map(|i| {
        let (a, b, c) = (of[(i + n - 1) % n], of[i], of[(i + 1) % n]);
        let one = |a: D2, b: D2| { let d = [b[0] - a[0], b[1] - a[1]]; let l = d[0].hypot(d[1]).max(1e-9); [-d[1] / l * s, d[0] / l * s] };
        let (p, q) = (one(a, b), one(b, c));
        let m = [p[0] + q[0], p[1] + q[1]];
        let l = m[0].hypot(m[1]).max(0.5);
        let k = (2. / l).min(2.) / l;
        [b[0] + m[0] * k * bevel, b[1] + m[1] * k * bevel]
    }).collect();
    let at = |p: D2, z: f64| small([p[0], p[1], z + (p[0] - mid[0]) * lean[0] + (p[1] - mid[1]) * lean[1]]);
    let rings: Vec<Vec<V3>> = if w.level == 0 && bevel > 1e-5 { vec![of.iter().map(|p| at(*p, high - thick)).collect(), of.iter().map(|p| at(*p, high - bevel * 0.8)).collect(), inset.iter().map(|p| at(*p, high)).collect()] } else { vec![of.iter().map(|p| at(*p, high - thick)).collect(), of.iter().map(|p| at(*p, high)).collect()] };
    let mut vs = vec![0f32];
    for i in 0..n { let (a, b) = (of[i], of[(i + 1) % n]); vs.push(vs[i] + (b[0] - a[0]).hypot(b[1] - a[1]) as f32) }
    let us: Vec<f32> = [0., (thick - bevel) as f32, thick as f32][..rings.len()].to_vec();
    let k = &mut w.parts[part];
    let from = k.tris.len();
    k.rings(&rings, &us, &vs, false);
    if rings.len() == 3 { let m = k.wear.len(); for i in from + 2 * n..m { k.wear[i] = 1. } }
    k.cap(&rings[0], of, false);
    k.cap(&rings[rings.len() - 1], if rings.len() == 3 { &inset } else { of }, true);
    right(k, from);
    w.one(part);
}

fn sector(r0: f64, r1: f64, a0: f64, a1: f64, fine: f64) -> Vec<D2> {
    let n = ((r1 * (a1 - a0) / fine).ceil() as usize).clamp(1, 24);
    let at = |r: f64, a: f64| [r * a.cos(), r * a.sin()];
    (0..=n).map(|i| at(r1, a0 + (a1 - a0) * i as f64 / n as f64)).chain((0..=n).rev().filter(|i| r0 > 1e-6 || *i == 0).map(|i| at(r0, a0 + (a1 - a0) * i as f64 / n as f64))).collect()
}

struct Layer<'a> { w: &'a mut Works, p: &'a Paving, fine: f64 }

impl Layer<'_> {
    /// One slab: a little up or down, a little askew, now and then gone.
    fn slab(&mut self, of: &[D2]) {
        let a = self.p.age;
        let (gone, high, lean) = (self.w.d.next(), self.w.d.from(-1., 0.4), [self.w.d.from(-1., 1.), self.w.d.from(-1., 1.)]);
        if gone < a * a * 0.22 { return }
        let k = 0.002 + 0.028 * a;
        stone(self.w, 0, of, high * k, self.p.size[2], 0.006 + 0.012 * a, lean.map(|x| x * k * 0.55 / self.p.slab.max(0.2)));
    }

    fn line(&mut self, of: &[D2]) {
        let gone = self.w.d.next();
        if gone < self.p.age * self.p.age * 0.10 { return }
        let deep = 0.002 + 0.006 * self.p.age;
        stone(self.w, 1, of, -deep, self.p.size[2], 0.002, [0., 0.]);
    }

    /// A ring of stones: so many round it, a gap between each two.
    fn ring(&mut self, r0: f64, r1: f64, n: usize, gap: f64, turn: f64) {
        let mid = (r0 + r1) / 2.;
        for i in 0..n {
            let (a, b) = (turn + TAU * i as f64 / n as f64 + gap / 2. / mid, turn + TAU * (i + 1) as f64 / n as f64 - gap / 2. / mid);
            let s = sector(r0, r1, a, b, self.fine);
            self.slab(&s);
        }
    }

    fn round(&mut self, r0: f64, r1: f64) {
        let n = ((TAU * r1 / (self.p.slab * 2.)).ceil() as usize).max(8);
        for i in 0..n { let s = sector(r0, r1, TAU * i as f64 / n as f64, TAU * (i + 1) as f64 / n as f64, self.fine); self.line(&s) }
    }

    /// A slab with a round hole and a carved grate in it, over a dark shaft.
    fn drain(&mut self, c: D2, half: f64) {
        let r = half * 0.80;
        let thick = self.p.size[2];
        let gap = 0.006;
        // Four quarters round the hole.
        let seg = 8;
        for q in 0..4 {
            let a = TAU * q as f64 / 4.;
            let corner = |k: f64| { let t = a + TAU / 8. * k; let m = (t - (t / (TAU / 4.)).round() * (TAU / 4.)).cos(); [c[0] + (half - gap) / m * t.cos(), c[1] + (half - gap) / m * t.sin()] };
            let mut of: Vec<D2> = vec![corner(0.01), corner(1.), corner(1.99)];
            of.extend((0..=seg).rev().map(|i| { let t = a + TAU / 4. * (0.005 + 0.99 * i as f64 / seg as f64); [c[0] + r * t.cos(), c[1] + r * t.sin()] }));
            stone(self.w, 0, &of, -0.002, thick, 0.008, [0., 0.]);
        }
        let at = move |p: D3| [c[0] + p[0], c[1] + p[2], -0.012 - p[1]];
        let fine = [12, 7, 4, 4][self.w.level.min(3) as usize];
        let mut d = Draw { w: self.w, part: 3, carve: 3, at: &at, fine };
        let bar = r * 0.055;
        d.rose([0., 0.], r - bar * 1.4, 8, bar * 1.2, bar, bar * 1.2);
        // The dark it drains into.
        let deep: Vec<D2> = (0..24).map(|i| { let t = TAU * i as f64 / 24.; [c[0] + r * 1.02 * t.cos(), c[1] + r * 1.02 * t.sin()] }).collect();
        stone(self.w, 1, &deep, -thick * 0.85, thick * 0.12, 0., [0., 0.]);
    }

    /// Stones in rows over a stretch, whatever `keep` leaves of each.
    fn rows(&mut self, lo: D2, hi: D2, keep: &dyn Fn(Vec<D2>) -> Option<Vec<D2>>) {
        let gap = 0.008 + 0.010 * self.p.age;
        let wide = self.p.slab * 0.62;
        let n = ((hi[1] - lo[1]) / wide).round().max(1.) as usize;
        let step = (hi[1] - lo[1]) / n as f64;
        for j in 0..n {
            let (y0, y1) = (lo[1] + j as f64 * step, lo[1] + (j + 1) as f64 * step);
            let mut x = lo[0];
            let mut first = true;
            while x < hi[0] - 1e-6 {
                let mut l = self.p.slab * self.w.d.from(0.7, 1.35);
                if first && j % 2 == 1 { l *= 0.55 }
                first = false;
                if hi[0] - x - l < self.p.slab * 0.4 { l = hi[0] - x }
                let q = [[x + gap / 2., y0 + gap / 2.], [x + l - gap / 2., y0 + gap / 2.], [x + l - gap / 2., y1 - gap / 2.], [x + gap / 2., y1 - gap / 2.]];
                if let Some(q) = keep(q.to_vec()) { self.slab(&q) }
                x += l;
            }
        }
    }
}

/// What of a stone lies outside a round floor, its edge led along it.
fn outside(q: Vec<D2>, r: f64) -> Option<Vec<D2>> {
    let far = q.iter().map(|p| p[0].hypot(p[1])).fold(0., f64::max);
    if far <= r { return None }
    let n = q.len();
    let mut out: Vec<D2> = Vec::new();
    let mut met = false;
    for i in 0..n {
        let (a, b) = (q[i], q[(i + 1) % n]);
        for k in 0..12 {
            let t = k as f64 / 12.;
            let p = [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t];
            let l = p[0].hypot(p[1]);
            let p = if l < r { met = true; let l = l.max(1e-6); [p[0] / l * r, p[1] / l * r] } else if k > 0 && !met { continue } else { p };
            if out.last().is_none_or(|o: &D2| (o[0] - p[0]).hypot(o[1] - p[1]) > 0.02) { out.push(p) }
        }
    }
    if !met { return Some(q) }
    let area: f64 = (0..out.len()).map(|i| { let (a, b) = (out[i], out[(i + 1) % out.len()]); a[0] * b[1] - b[0] * a[1] }).sum::<f64>() / 2.;
    (area > 0.05).then_some(out)
}

pub fn paving(p: &Paving, part: u8, level: u8) -> Result<Mesh, String> {
    let mut w = Works::new(p.seed, 0x9A7E, level, MATS.len());
    w.apart = 4e-4;
    let [lx, ly, thick] = p.size;
    let half = [lx / 2., ly / 2.];
    let (line, slab) = (p.line, p.slab);
    let fine = [0.16, 0.4, 0.9, 1.6][level.min(3) as usize] * slab.max(0.3);
    let mut l = Layer { w: &mut w, p, fine };
    let gap = 0.008 + 0.010 * p.age;
    match p.kind.as_str() {
        "rings" => {
            let all = half[0].min(half[1]);
            let edge = line * 1.6;
            let mut spots: Vec<(D2, f64)> = Vec::new();
            // The middle: a drain if there is one, else a star of two stones.
            let mut r = slab * 0.75;
            if p.drains > 0 { spots.push(([0., 0.], r * 0.72)); let n = 8; for i in 0..n { let (a, b) = (TAU * i as f64 / n as f64, TAU * (i + 1) as f64 / n as f64);
                // From the drain's square frame out to the first ring.
                let k = 6;
                let sq = |t: f64| { let m = (t - (t / (TAU / 4.)).round() * (TAU / 4.)).cos(); [r * 0.72 / m * t.cos(), r * 0.72 / m * t.sin()] };
                let mut q: Vec<D2> = (0..=k).map(|j| { let t = a + (b - a) * (0.01 + 0.98 * j as f64 / k as f64); [r * t.cos(), r * t.sin()] }).collect();
                q.extend((0..=k).rev().map(|j| sq(a + (b - a) * (0.01 + 0.98 * j as f64 / k as f64))));
                l.slab(&q);
            } } else {
                for i in 0..16 { let (a, b) = (TAU * i as f64 / 16., TAU * (i + 1) as f64 / 16.); let q = vec![[0., 0.], [r * a.cos(), r * a.sin()], [r * b.cos(), r * b.sin()]]; if i % 2 == 0 { l.slab(&q) } else { l.line(&q) } }
            }
            let mut k = 0;
            while r < all - 0.05 {
                l.round(r, r + edge);
                r += edge;
                if r >= all - 0.05 { break }
                // Bands of slabs with thin rings between them; rays cross every third.
                let wide = [slab, slab * 0.45, slab * 1.25][k % 3].min(all - r);
                let wide = if all - r - wide < slab * 0.4 { all - r } else { wide };
                let r1 = r + wide;
                if k % 3 == 2 {
                    let n = 16usize;
                    let half = line / 2. / r;
                    for i in 0..n {
                        let a = TAU * i as f64 / n as f64;
                        let s = sector(r, r1, a - half, a + half, 9.);
                        l.line(&s);
                        let each = ((TAU * r1 / n as f64) / (slab * 1.3)).round().max(1.) as usize;
                        for j in 0..each {
                            let t = TAU / n as f64 - 2. * half;
                            let (b, c) = (a + half + t * j as f64 / each as f64, a + half + t * (j + 1) as f64 / each as f64);
                            let s = sector(r, r1, b + gap / 2. / r, c - gap / 2. / r, fine);
                            l.slab(&s);
                        }
                    }
                } else {
                    let n = ((TAU * (r + r1) / 2. / (slab * 1.25)).round() as usize).max(8);
                    l.ring(r, r1, n, gap, k as f64 * 0.37);
                }
                r = r1;
                k += 1;
            }
            // What the round floor leaves of the square.
            if half[0].max(half[1]) > all + 0.05 || half[0].min(half[1]) >= all - 1e-6 {
                l.round(all, all + edge);
                l.rows([-half[0], -half[1]], half, &|q| outside(q, all + edge));
            }
            for (c, h) in spots { l.drain(c, h) }
        }
        "squares" => {
            // Great squares, a frame of dark lines round each and another within; every so many a drain.
            let big = slab * 3.2;
            let n: [usize; 2] = std::array::from_fn(|k| (2. * half[k] / big).round().max(1.) as usize);
            let step: D2 = std::array::from_fn(|k| 2. * half[k] / n[k] as f64);
            let mut left = p.drains;
            let every = (n[0] * n[1] / (p.drains.max(1) as usize)).max(1);
            for j in 0..n[1] { for i in 0..n[0] {
                let c = [-half[0] + (i as f64 + 0.5) * step[0], -half[1] + (j as f64 + 0.5) * step[1]];
                let h = step.map(|x| x / 2.);
                let frame = |l: &mut Layer, h: D2, wide: f64, dark: bool| {
                    let (a, b) = (h, [h[0] - wide, h[1] - wide]);
                    for (p, q) in [([-1., -1.], [1., -1.]), ([1., -1.], [1., 1.]), ([1., 1.], [-1., 1.]), ([-1., 1.], [-1., -1.])] {
                        let of = [[c[0] + p[0] * a[0], c[1] + p[1] * a[1]], [c[0] + q[0] * a[0], c[1] + q[1] * a[1]], [c[0] + q[0] * b[0], c[1] + q[1] * b[1]], [c[0] + p[0] * b[0], c[1] + p[1] * b[1]]];
                        if dark { l.line(&of) } else { l.slab(&of) }
                    }
                };
                frame(&mut l, h, line, true);
                let h1 = h.map(|x| x - line);
                frame(&mut l, h1, slab * 0.42, false);
                let h2 = h1.map(|x| x - slab * 0.42);
                frame(&mut l, h2, line * 0.6, true);
                let h3 = h2.map(|x| x - line * 0.6);
                let least = h3[0].min(h3[1]);
                let k = i + j * n[0];
                if left > 0 && k % every == every / 2 {
                    left -= 1;
                    // Four stones round a drain.
                    let d = least * 0.52;
                    l.drain(c, d);
                    for (p, q) in [([-h3[0], -h3[1]], [h3[0], -d]), ([-h3[0], d], [h3[0], h3[1]]), ([-h3[0], -d], [-d, d]), ([d, -d], [h3[0], d])] {
                        l.slab(&[[c[0] + p[0] + gap / 2., c[1] + p[1] + gap / 2.], [c[0] + q[0] - gap / 2., c[1] + p[1] + gap / 2.], [c[0] + q[0] - gap / 2., c[1] + q[1] - gap / 2.], [c[0] + p[0] + gap / 2., c[1] + q[1] - gap / 2.]]);
                    }
                } else if (i + j) % 2 == 0 {
                    // A square on its corner, dark lines round it.
                    let e = [[0., -h3[1]], [h3[0], 0.], [0., h3[1]], [-h3[0], 0.]];
                    let put = |k: f64| e.map(|p| [c[0] + p[0] * k, c[1] + p[1] * k]);
                    let (a, b) = (put(1.), put(1. - line * 1.3 / least));
                    for q in 0..4 { let r = (q + 1) % 4; l.line(&[a[q], a[r], b[r], b[q]]) }
                    l.slab(&b);
                    for q in 0..4 { let r = (q + 1) % 4; let corner = [c[0] + e[q][0] + e[r][0], c[1] + e[q][1] + e[r][1]]; l.slab(&[a[q], corner, a[r]]) }
                } else {
                    let m = [(2. * h3[0] / slab).round().max(1.) as usize, (2. * h3[1] / slab).round().max(1.) as usize];
                    for y in 0..m[1] { for x in 0..m[0] {
                        let q = |i: usize, k: usize, s: f64| c[k] - h3[k] + 2. * h3[k] * i as f64 / m[k] as f64 + s * gap / 2.;
                        l.slab(&[[q(x, 0, 1.), q(y, 1, 1.)], [q(x + 1, 0, -1.), q(y, 1, 1.)], [q(x + 1, 0, -1.), q(y + 1, 1, -1.)], [q(x, 0, 1.), q(y + 1, 1, -1.)]]);
                    } }
                }
            } }
        }
        _ => {
            let spots: Vec<(D2, f64)> = (0..p.drains).map(|i| ([-half[0] + lx * (i as f64 + 0.5) / p.drains as f64, 0.], slab * 0.45)).collect();
            let s2 = spots.clone();
            l.rows([-half[0], -half[1]], half, &move |q| (!s2.iter().any(|(c, h)| q.iter().map(|p| p[0]).fold(f64::MIN, f64::max) > c[0] - h && q.iter().map(|p| p[0]).fold(f64::MAX, f64::min) < c[0] + h && q.iter().map(|p| p[1]).fold(f64::MIN, f64::max) > c[1] - h && q.iter().map(|p| p[1]).fold(f64::MAX, f64::min) < c[1] + h)).then_some(q));
            for (c, h) in spots { l.drain(c, h) }
        }
    }
    // What it lies in shows in the joints, and where a slab is gone.
    let deep = thick * 0.72;
    stone(&mut w, 2, &[[-half[0], -half[1]], [half[0], -half[1]], [half[0], half[1]], [-half[0], half[1]]], -0.014 - 0.012 * p.age, deep, 0., [0., 0.]);
    Ok(w.mesh(part as usize))
}
