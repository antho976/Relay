//! What time does to a building, whatever it is: its top breaks off along a line that goes down in
//! steps of whole stones, bites come out of its sides, what fell lies about its foot in pieces and
//! in heaps, and it leans and sinks. The same break goes through all it is made of.

use super::kit::{Cut, Works};
use crate::model::Dice;
use crate::recipe::Shape;
use crate::solid::Shop;
use crate::tex::noise;
use manifold_rust::types::OpType;
use rayon::prelude::*;
use relay_mesh::math::{Xf, D3, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::sync::{Arc, Mutex};

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Ruin {
    /// What it was: a shape for each of its materials.
    pub of: Vec<Shape>,
    /// Those that break to splinters, glass above all.
    pub brittle: Vec<bool>,
    /// Whose material the rubble is of.
    pub heap: u8,
    pub seed: u64,
    /// How much of its height is gone, 0 to 1, and how many bites are out of its sides.
    pub gone: f64,
    pub bites: u32,
    /// Degrees it leans about x and y, and how many metres of it are in the ground.
    pub tilt: [f64; 2],
    pub sunk: f64,
    /// How much lies about it: 1 a usual lot.
    pub rubble: f64,
    /// How high one of its stones is.
    pub stone: f64,
}

/// What was broken last, all its parts at once: each of them is asked for on its own.
pub fn ruin(r: &Ruin, part: u8, level: u8) -> Result<Mesh, String> {
    type Had = Vec<(Vec<u8>, Arc<Vec<Mesh>>)>;
    static LAST: Mutex<Had> = Mutex::new(Vec::new());
    let key = serde_json::to_vec(&(r, level)).map_err(|e| e.to_string())?;
    let had = LAST.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|x| x.0 == key).map(|x| x.1.clone());
    let all = match had {
        Some(v) => v,
        None => {
            let v = Arc::new(broken(r, level)?);
            let mut last = LAST.lock().unwrap_or_else(|e| e.into_inner());
            last.insert(0, (key, v.clone()));
            last.truncate(6);
            v
        }
    };
    if all.iter().all(|m| m.faces() == 0) { return Err("nothing is left of it; let less be gone".into()) }
    Ok(all[part as usize].clone())
}

/// The top of what still stands, a height for each stone's place on the plan.
struct Break { lo: [f64; 2], step: [f64; 2], n: [usize; 2], z: Vec<f64>, lid: f64 }

impl Break {
    fn new(r: &Ruin, lo: D3, hi: D3) -> Break {
        let size: D3 = std::array::from_fn(|k| hi[k] - lo[k]);
        let step: [f64; 2] = std::array::from_fn(|k| (r.stone * 1.6).max(size[k] / 90.));
        let n: [usize; 2] = std::array::from_fn(|k| (size[k] / step[k]).ceil() as usize + 3);
        let from: [f64; 2] = std::array::from_fn(|k| (lo[k] + hi[k]) / 2. - n[k] as f64 * step[k] / 2.);
        let mut d = Dice::new(r.seed, 0x2B1);
        // One side of it has stood longer.
        let a = d.from(0., std::f64::consts::TAU);
        let (s, c) = a.sin_cos();
        let far = size[0].hypot(size[1]).max(1e-6);
        let seed = r.seed as u32 ^ 0x51;
        let big = size[0].max(size[1]).max(r.stone * 6.) * 0.36;
        let spot = |k: usize| [from[0] + ((k % n[0]) as f64 + 0.5) * step[0], from[1] + ((k / n[0]) as f64 + 0.5) * step[1]];
        let own = |k: usize, l: i32| noise::unit(noise::hash((k % n[0]) as i32, (k / n[0]) as i32, l, seed)) as f64 - 0.5;
        // Nowhere in a straight line, as shares of its height.
        let wild: Vec<f64> = (0..n[0] * n[1]).map(|k| {
            let p = spot(k);
            let lean = ((p[0] - (lo[0] + hi[0]) / 2.) * c + (p[1] - (lo[1] + hi[1]) / 2.) * s) / far;
            let n = |k: f64, l: u32| noise::smooth([(p[0] / k) as f32, (p[1] / k) as f32, 0.5], seed ^ l, [0; 3]) as f64 * 0.8;
            lean * 0.7 + n(big, 1) * 1.3 + n(big * 0.36, 2) * 0.55
        }).collect();
        let n2 = |k: usize| { let p = spot(k); noise::smooth([(p[0] / step[0] / 4.3) as f32, (p[1] / step[1] / 4.3) as f32, 0.2], seed ^ 9, [0; 3]) as f64 * 0.7 };
        let whole = |k: usize| { let p = spot(k); (0..2).all(|a| p[a] > lo[a] - step[a] * 0.6 && p[a] < hi[a] + step[a] * 0.6) };
        let made = |shift: f64| -> Vec<f64> {
            let mut z: Vec<f64> = wild.iter().map(|w| lo[2] + size[2] * (shift + w)).collect();
            // A wall breaks off in steps: a stone back for every two or three it is higher.
            let most = step.map(|x| x * 1.15);
            for _ in 0..2 {
                for k in 0..z.len() {
                    if k % n[0] > 0 { z[k] = z[k].min(z[k - 1] + most[0]) }
                    if k >= n[0] { z[k] = z[k].min(z[k - n[0]] + most[1]) }
                }
                for k in (0..z.len()).rev() {
                    if k % n[0] + 1 < n[0] { z[k] = z[k].min(z[k + 1] + most[0]) }
                    if k + n[0] < z.len() { z[k] = z[k].min(z[k + n[0]] + most[1]) }
                }
            }
            for (k, z) in z.iter_mut().enumerate() {
                let v = *z + (own(k, 7) * 0.7 + n2(k) * 3.) * r.stone;
                *z = lo[2] + ((v - lo[2]) / r.stone).round().max((own(k, 8) * 3.).round()) * r.stone;
            }
            z
        };
        let gone = |z: &[f64]| { let (mut sum, mut num) = (0., 0.); for (k, z) in z.iter().enumerate() { if whole(k) { sum += ((hi[2] - z) / size[2]).clamp(0., 1.); num += 1. } } sum / f64::max(num, 1.) };
        let z = if r.gone <= 0. { vec![hi[2] + size[2]; n[0] * n[1]] } else {
            let (mut a, mut b) = (-1.5, 4.);
            for _ in 0..22 { let m = (a + b) / 2.; if gone(&made(m)) > r.gone { a = m } else { b = m } }
            made(b)
        };
        Break { lo: from, step, n, z, lid: hi[2] + size[2].max(1.) }
    }

    fn place(&self, p: [f64; 2]) -> [usize; 2] { std::array::from_fn(|k| (((p[k] - self.lo[k]) / self.step[k]).max(0.) as usize).min(self.n[k] - 1)) }

    fn top(&self, p: [f64; 2]) -> f64 { let [i, j] = self.place(p); self.z[i + j * self.n[0]] }

    /// The lowest and the highest it is over a stretch of the plan.
    fn over(&self, lo: V3, hi: V3) -> [f64; 2] {
        let (a, b) = (self.place([lo[0] as f64, lo[1] as f64]), self.place([hi[0] as f64, hi[1] as f64]));
        let mut out = [f64::MAX, f64::MIN];
        for j in a[1].saturating_sub(1)..=(b[1] + 1).min(self.n[1] - 1) { for i in a[0].saturating_sub(1)..=(b[0] + 1).min(self.n[0] - 1) {
            let z = self.z[i + j * self.n[0]];
            out = [out[0].min(z), out[1].max(z)];
        } }
        out
    }

    /// What is gone over a stretch of the plan, as a body: a floor in steps, rough as a break is, under a flat lid.
    /// `flat`: something slender, which snaps at one height.
    fn body(&self, lo: V3, hi: V3, seed: u32, flat: Option<f64>) -> Mesh {
        let (a, b) = (self.place([lo[0] as f64, lo[1] as f64]), self.place([hi[0] as f64, hi[1] as f64]));
        let (a, b) = (a.map(|x| x.saturating_sub(1)), [(b[0] + 1).min(self.n[0] - 1), (b[1] + 1).min(self.n[1] - 1)]);
        let (nx, ny) = ((b[0] - a[0] + 1) * 3, (b[1] - a[1] + 1) * 3);
        let rough = self.step[0].min(self.step[1]) * 0.11;
        let mut p: Vec<V3> = Vec::with_capacity(nx * ny * 2);
        for j in 0..ny { for i in 0..nx {
            let (ci, cj) = (a[0] + i / 3, a[1] + j / 3);
            let at = |c: usize, k: usize, axis: usize| self.lo[axis] + (c as f64 + [0.035, 0.5, 0.965][k]) * self.step[axis];
            let h = |k: i32| (noise::unit(noise::hash((ci * 3 + i % 3) as i32, (cj * 3 + j % 3) as i32, k, seed)) as f64 - 0.5) * 2. * rough;
            let edge = |k: usize| if k == 1 { 1. } else { 0.28 };
            p.push([(at(ci, i % 3, 0) + h(1) * edge(i % 3)) as f32, (at(cj, j % 3, 1) + h(2) * edge(j % 3)) as f32, (flat.unwrap_or(self.z[ci + cj * self.n[0]]).min(self.lid - 0.1) + h(3) * if flat.is_some() { 2.4 } else { 1.2 }) as f32]);
        } }
        let low = p.len() as u32;
        for k in 0..low as usize { let q = p[k]; p.push([q[0], q[1], self.lid as f32]) }
        let id = |i: usize, j: usize| (i + j * nx) as u32;
        let mut t: Vec<[u32; 3]> = Vec::new();
        for j in 0..ny - 1 { for i in 0..nx - 1 {
            let q = [id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)];
            t.extend([[q[0], q[2], q[1]], [q[0], q[3], q[2]]]);
            t.extend([[q[0] + low, q[1] + low, q[2] + low], [q[0] + low, q[2] + low, q[3] + low]]);
        } }
        let mut side = |a: u32, b: u32| t.extend([[a, b, b + low], [a, b + low, a + low]]);
        for i in 0..nx - 1 { side(id(i, 0), id(i + 1, 0)); side(id(i + 1, ny - 1), id(i, ny - 1)) }
        for j in 0..ny - 1 { side(id(nx - 1, j), id(nx - 1, j + 1)); side(id(0, j + 1), id(0, j)) }
        Mesh::from_triangles(p, &t)
    }
}

/// A rough lump: a ball of flat faces, its places in and out; `square` 2 is round, more of it a block.
fn lump(at: D3, r: D3, seed: u32, wild: f32, square: f64) -> Mesh {
    let (rings, seg) = (7, 11);
    let mut p = vec![];
    for i in 0..=rings { for j in 0..if i == 0 || i == rings { 1 } else { seg } {
        let (a, b) = (std::f64::consts::PI * i as f64 / rings as f64, std::f64::consts::TAU * (j as f64 + 0.5 * (i % 2) as f64) / seg as f64);
        let k = 1. + (noise::unit(noise::hash(i, j, 3, seed)) - 0.5) as f64 * 2. * wild as f64;
        let n = [a.sin() * b.cos(), a.sin() * b.sin(), a.cos()];
        let k = k / n.iter().map(|x| x.abs().powf(square)).sum::<f64>().powf(1. / square);
        p.push(std::array::from_fn(|c| (at[c] + r[c] * k * n[c]) as f32));
    } }
    let id = |i: i32, j: i32| if i == 0 { 0 } else if i == rings { p.len() as u32 - 1 } else { (1 + (i - 1) * seg + j % seg) as u32 };
    let mut t = vec![];
    for i in 0..rings { for j in 0..seg {
        // Rows are turned by half a place, one after the other.
        let (a, b, c, d) = (id(i, j), id(i, j + 1), id(i + 1, j), id(i + 1, j + 1));
        if i == 0 { t.push([a, c, d]) } else if i == rings - 1 { t.push([a, c, b]) } else if i % 2 == 0 { t.extend([[a, c, b], [b, c, d]]) } else { t.extend([[a, c, d], [a, d, b]]) }
    } }
    Mesh::from_triangles(p, &t)
}

/// Its bodies one by one, each with where it is.
fn shells(m: &Mesh) -> Vec<(Mesh, V3, V3)> {
    fn root(up: &mut [u32], mut i: u32) -> u32 {
        while up[i as usize] != i { up[i as usize] = up[up[i as usize] as usize]; i = up[i as usize] }
        i
    }
    let mut up: Vec<u32> = (0..m.vertices() as u32).collect();
    for t in m.tris() { for v in [t[1], t[2]] { let (a, b) = (root(&mut up, t[0]), root(&mut up, v)); up[a.max(b) as usize] = a.min(b) } }
    let mut faces: std::collections::BTreeMap<u32, Vec<usize>> = Default::default();
    for (f, t) in m.tris().enumerate() { faces.entry(root(&mut up, t[0])).or_default().push(f) }
    faces.into_values().map(|f| {
        let set: std::collections::HashSet<usize> = f.into_iter().collect();
        let s = m.select_faces(|t| set.contains(&t)).compact();
        let (lo, hi) = s.bounds().unwrap_or_default();
        (s, lo, hi)
    }).collect()
}

/// Which of these bodies stand: on the ground, or on or against one that does.
fn reached(of: &[(V3, V3)], ground: f32, near: f32) -> Vec<bool> {
    let mut by: Vec<u32> = (0..of.len() as u32).collect();
    by.sort_by(|a, b| of[*a as usize].0[0].total_cmp(&of[*b as usize].0[0]).then(a.cmp(b)));
    let mut next: Vec<Vec<u32>> = vec![Vec::new(); of.len()];
    let mut open: Vec<u32> = Vec::new();
    for i in by {
        let (a, b) = of[i as usize];
        open.retain(|j| of[*j as usize].1[0] >= a[0] - near);
        for j in &open {
            let (c, d) = of[*j as usize];
            if (1..3).all(|k| a[k] <= d[k] + near && c[k] <= b[k] + near) { next[i as usize].push(*j); next[*j as usize].push(i) }
        }
        open.push(i);
    }
    let mut got: Vec<bool> = of.iter().map(|b| b.0[2] <= ground + near).collect();
    let mut go: Vec<u32> = (0..of.len() as u32).filter(|i| got[*i as usize]).collect();
    while let Some(i) = go.pop() {
        for j in &next[i as usize] { if !got[*j as usize] { got[*j as usize] = true; go.push(*j) } }
    }
    got
}

/// What nothing holds up any more falls too. A thing that hung there whole hangs there still.
fn held(stands: &mut [Vec<Mesh>], whole: &[Vec<(Mesh, V3, V3)>], high: f64) {
    let near = (high * 0.002).clamp(0.004, 0.05) as f32;
    let was: Vec<(V3, V3)> = whole.iter().flatten().map(|x| (x.1, x.2)).collect();
    let ground = was.iter().map(|b| b.0[2]).fold(f32::MAX, f32::min);
    let hung: Vec<(V3, V3)> = was.iter().zip(reached(&was, ground, near)).filter(|x| !x.1).map(|x| *x.0).collect();
    let bodies: Vec<Vec<(Mesh, V3, V3)>> = stands.par_iter().map(|p| p.par_iter().flat_map_iter(shells).collect()).collect();
    let all: Vec<(V3, V3)> = bodies.iter().flatten().map(|x| (x.1, x.2)).collect();
    let mut got = reached(&all, ground, near).into_iter();
    for (s, b) in stands.iter_mut().zip(bodies) { *s = b.into_iter().filter(|x| got.next() == Some(true) || hung.iter().any(|h| (0..3).all(|k| h.0[k] <= x.1[k] + near && h.1[k] >= x.2[k] - near))).map(|x| x.0).collect() }
}

/// Whether it is a line of carving and holds nothing up.
fn slender(a: &V3, b: &V3) -> bool {
    let mut e: [f32; 3] = std::array::from_fn(|k| b[k] - a[k]);
    e.sort_by(f32::total_cmp);
    e[0] < e[2] * 0.12
}

fn phase(m: &Mesh) -> f32 { m.f32s("phase").and_then(|p| p.first()).copied().unwrap_or(0.5) }

/// What a cut leaves carries on the number of the piece it was.
fn cut(m: &Mesh, with: &Mesh, how: OpType) -> Option<Mesh> {
    let mut shop = Shop::default();
    let a = shop.body(m, false, "a part").ok()?;
    let b = shop.body(with, true, "a break").ok()?;
    let out = a.boolean(&b, how);
    if out.is_empty() { return Some(Mesh::new()) }
    let mut n = shop.mesh(&out).ok()?;
    let f = n.faces();
    n.set_layer("phase", Domain::Face, Data::F32(Arc::new(vec![phase(m); f])));
    Some(n)
}

fn broken(r: &Ruin, level: u8) -> Result<Vec<Mesh>, String> {
    let none = Default::default();
    let ms: Vec<Mesh> = r.of.par_iter().map(|s| {
        let s = if level > 0 { crate::model::at_level(s, level).unwrap_or_else(|| s.clone()) } else { s.clone() };
        crate::model::thinned(&s, &none, 200_000).map(|m| m.weld(1e-6).triangulate())
    }).collect::<Result<_, _>>()?;
    let (mut lo, mut hi) = ([f64::MAX; 3], [f64::MIN; 3]);
    for m in &ms { if let Some((a, b)) = m.bounds() { for k in 0..3 { lo[k] = lo[k].min(a[k] as f64); hi[k] = hi[k].max(b[k] as f64) } } }
    if lo[0] > hi[0] { return Err("there is nothing to break".into()) }
    let size: D3 = std::array::from_fn(|k| hi[k] - lo[k]);
    let line = Break::new(r, lo, hi);
    let mut d = Dice::new(r.seed, 0x2B2);
    let parts: Vec<Vec<(Mesh, V3, V3)>> = ms.par_iter().map(shells).collect();
    // Bites out of its sides, most of them near an edge or a corner.
    let bites: Vec<Mesh> = (0..r.bites).map(|k| {
        let (side, up) = (d.next(), d.from(0.12, 0.85));
        let q = d.from(0.05, 0.95);
        let p = if side < 0.7 { [lo[0] + size[0] * if side < 0.35 { 0.02 } else { 0.98 }, lo[1] + size[1] * q] } else { [lo[0] + size[0] * q, lo[1] + size[1] * if side < 0.85 { 0. } else { 1. }] };
        let r = (size[2].min(size[0].max(size[1])) * d.from(0.06, 0.13)).max(0.05);
        lump([p[0], p[1], lo[2] + size[2] * up], [r * d.from(0.7, 1.2), r * d.from(0.7, 1.2), r * d.from(0.8, 1.6)], 0xB17E ^ (k * 77 + d.below(1 << 20) as u32), 0.22, 2.)
    }).collect();
    // What was carved on a wall went with it, though it stood out of it a little.
    let wider: Vec<Mesh> = bites.iter().map(|m| { let (a, b) = m.bounds().unwrap_or_default(); let c: D3 = std::array::from_fn(|k| (a[k] + b[k]) as f64 / 2.); let mut m = m.clone(); m.transform(&Xf::translate(c).then_after(&Xf::scale([1.16; 3])).then_after(&Xf::translate(c.map(|x| -x)))); m }).collect();
    let boxes: Vec<(V3, V3)> = wider.iter().map(|m| m.bounds().unwrap_or_default()).collect();
    let small = r.stone * 0.9;
    let mut stands: Vec<Vec<Mesh>> = parts.par_iter().enumerate().map(|(pi, own)| own.par_iter().enumerate().filter_map(|(si, (m, a, b))| {
        let mid = [0, 1].map(|k| ((a[k] + b[k]) / 2.) as f64);
        let far = (0..3).map(|k| (b[k] - a[k]) as f64).fold(0., f64::max);
        if r.brittle[pi] {
            // A pane is gone, but for a splinter or two that a cut leaves in its frame.
            if r.gone > 0.02 && line.top(mid) < b[2] as f64 { return None }
        }
        let met = |i: usize| (0..3).all(|k| boxes[i].0[k] < b[k] && boxes[i].1[k] > a[k]);
        if far < small {
            let c: V3 = std::array::from_fn(|k| (a[k] + b[k]) / 2.);
            if line.top(mid) < c[2] as f64 { return None }
            let inside = |i: usize| (0..3).map(|k| { let (l, h) = (boxes[i].0[k], boxes[i].1[k]); ((c[k] - (l + h) / 2.) / ((h - l) / 2.)).powi(2) }).sum::<f32>() < 0.95;
            return (!(0..bites.len()).any(inside)).then(|| m.clone());
        }
        // A pillar snaps across; a wall comes down in steps.
        let slim = (0..2).all(|k| ((b[k] - a[k]) as f64) < line.step[k] * 2.4);
        let [least, most] = if slim { [line.top(mid); 2] } else { line.over(*a, *b) };
        let mut now = m.clone();
        if (a[2] as f64) > most { return None }
        if (b[2] as f64) > least - small * 0.2 {
            now = match cut(&now, &line.body(*a, *b, r.seed as u32 ^ si as u32 ^ (pi as u32) << 20, slim.then_some(least)), OpType::Subtract) {
                Some(n) if n.faces() == 0 => return None,
                Some(n) => n,
                // What is no body is broken triangle by triangle.
                None => { let p = now.positions.clone(); let k = now.clone(); now.select_faces(|t| { let v = k.face_verts(t); let c: D3 = std::array::from_fn(|x| v.iter().map(|i| p[*i as usize][x] as f64).sum::<f64>() / 3.); c[2] < line.top([c[0], c[1]]) }).compact() }
            };
        }
        for i in 0..bites.len() {
            // What was only carved on a stone that is out goes with it.
            if met(i) && pi > 0 && far < (0..3).map(|k| (boxes[i].1[k] - boxes[i].0[k]) as f64).fold(0., f64::max) * 2. && slender(a, b) { return None }
            if met(i) { if let Some(n) = cut(&now, if pi == 0 { &bites[i] } else { &wider[i] }, OpType::Subtract) { if n.faces() == 0 { return None } now = n } }
        }
        // What a cut left with nothing under it fell too.
        let left = shells(&now);
        if left.len() > 1 {
            let far = |x: &(Mesh, V3, V3)| (0..3).map(|k| x.2[k] - x.1[k]).fold(0., f32::max);
            let most = left.iter().map(far).fold(0., f32::max);
            let keep: Vec<&Mesh> = left.iter().filter(|x| far(x) >= most * 0.999 || far(x) > r.stone as f32 * 3.).map(|x| &x.0).collect();
            if keep.len() < left.len() { now = crate::build::join(&keep) }
        }
        Some(now)
    }).collect()).collect();
    held(&mut stands, &parts, size[2]);
    // What fell in one piece: cut out of what is gone, and laid down.
    let mut fell: Vec<Vec<Mesh>> = vec![Vec::new(); ms.len()];
    let many = if r.gone <= 0. || level > 2 { 0. } else { (r.rubble * (2. + 9. * r.gone)).min(24.) } as usize;
    let mut had = 0;
    let lost = |p: [f64; 2]| ((hi[2] - line.top(p)) / size[2].max(1e-6)).clamp(0., 1.);
    let ground = if lo[2] <= 0. && hi[2] > 0. { 0. } else { lo[2] };
    let mut laid: Vec<([f64; 2], f64)> = Vec::new();
    for t in 0..many * 14 {
        if had >= many { break }
        let k = 1. - 0.8 * (had as f64 / many as f64);
        let far = (size[2].min(size[0].max(size[1])) * d.from(0.08, 0.20) * k).max(r.stone * 1.6);
        let c = [d.from(lo[0], hi[0]), d.from(lo[1], hi[1]), d.from(lo[2] + size[2] * 0.15, hi[2])];
        let turn = [d.from(-1., 1.), d.from(-1., 1.), d.from(0., 1.), d.next(), d.next(), d.next()];
        if c[2] < line.top([c[0], c[1]]) + far * 0.4 { continue }
        let chunk = lump(c, [far * (0.5 + 0.5 * turn[3]), far * (0.5 + 0.4 * turn[4]), far], 0xFA11 ^ t as u32, 0.12, 5.);
        let (a, b) = chunk.bounds().unwrap_or_default();
        let got: Vec<Vec<Mesh>> = parts.par_iter().enumerate().map(|(pi, s)| if r.brittle[pi] { Vec::new() } else { s.par_iter().filter(|(_, l, h)| (0..3).all(|k| l[k] < b[k] && h[k] > a[k])).filter_map(|(m, l, h)| if (0..3).all(|k| h[k] - l[k] < small as f32) { (0..3).all(|k| l[k] > a[k] && h[k] < b[k]).then(|| m.clone()) } else { cut(m, &chunk, OpType::Intersect).filter(|n| n.faces() > 0) }).collect() }).collect();
        let points: usize = got.iter().flatten().map(Mesh::vertices).sum();
        if points < 8 { continue }
        // It went over, and lies on its side beside where it was.
        let side = if c[1] < (lo[1] + hi[1]) / 2. || turn[2] < 0.6 { -1. } else { 1. };
        let away = size[2] * (0.05 + 0.32 * turn[5] * turn[5]) + far * 0.8;
        let to = [c[0] + turn[0] * far * 1.5, (if side < 0. { lo[1] } else { hi[1] }) + side * away];
        if laid.iter().any(|(p, q)| (p[0] - to[0]).hypot(p[1] - to[1]) < (q + far) * 0.85) { continue }
        let xf = Xf::at_rot([to[0], to[1], 0.], [side * -(55. + 60. * turn[3]), turn[0] * 40., turn[1] * 180.]).then_after(&Xf::translate(c.map(|x| -x)));
        let mut put: Vec<Vec<Mesh>> = got;
        let (mut low, mut up) = (f32::MAX, f32::MIN);
        for m in put.iter_mut().flatten() { m.transform(&xf); if let Some((a, b)) = m.bounds() { low = low.min(a[2]); up = up.max(b[2]) } }
        let down = ground as f32 - low - (up - low) * 0.22;
        for m in put.iter_mut().flatten() { m.transform(&Xf::translate([0., 0., down as f64])) }
        for (f, p) in fell.iter_mut().zip(put) { f.extend(p) }
        laid.push((to, far));
        had += 1;
    }
    // Single stones, each lying on what fell before it.
    let mut w = Works::new(r.seed, 0x2B3, level, 1);
    let round = 2. * (size[0] + size[1]);
    let n = (r.rubble * r.gone.max(if r.bites > 0 { 0.1 } else { 0. }) * (round / r.stone) * 11.).min(2400.) as usize / [1, 1, 3, 8][level.min(3) as usize];
    let cell = r.stone * 0.45;
    let reach = size[2].min(round * 0.3) * 0.34 + r.stone * 2.;
    let heap: [f64; 2] = std::array::from_fn(|k| lo[k] - reach * 1.6);
    let (gx, gy) = ((((size[0] + reach * 3.2) / cell) as usize + 2).min(2000), (((size[1] + reach * 3.2) / cell) as usize + 2).min(2000));
    let mut high = vec![0f32; gx * gy];
    for _ in 0..n {
        let q = d.next() * round;
        let off = reach * d.next().powf(2.3);
        let out = d.next();
        // Round its outline, some of it inside.
        let (p, along) = if q < size[0] { ([lo[0] + q, lo[1]], [0., -1.]) } else if q < 2. * size[0] { ([lo[0] + q - size[0], hi[1]], [0., 1.]) } else if q < 2. * size[0] + size[1] { ([lo[0], lo[1] + q - 2. * size[0]], [-1., 0.]) } else { ([hi[0], lo[1] + q - 2. * size[0] - size[1]], [1., 0.]) };
        let k = if out < 0.2 { -0.5 } else { 1. };
        let c = [p[0] + along[0] * off * k + d.from(-1., 1.) * r.stone, p[1] + along[1] * off * k + d.from(-1., 1.) * r.stone];
        let s = r.stone * (0.22 + 1.05 * d.next().powf(1.8));
        let e = [s * d.from(0.8, 1.7), s * d.from(0.6, 1.1), s * d.from(0.45, 0.9)];
        let (rz, rx, ry) = (d.from(0., 360.), d.from(-1., 1.), d.from(-1., 1.));
        // More fell where more is gone.
        if d.next() > 0.08 + 1.5 * lost(p).powf(1.4) { continue }
        let rad = (e[0].max(e[1]) * 0.45).max(cell * 0.5);
        let g = |v: f64, k: usize| ((v - heap[k]) / cell).max(0.) as usize;
        let (i0, i1, j0, j1) = (g(c[0] - rad, 0).min(gx - 1), g(c[0] + rad, 0).min(gx - 1), g(c[1] - rad, 1).min(gy - 1), g(c[1] + rad, 1).min(gy - 1));
        let (mut top, mut sum, mut num) = (0f32, 0f32, 0f32);
        for j in j0..=j1 { for i in i0..=i1 { let h = high[i + j * gx]; top = top.max(h); sum += h; num += 1. } }
        let rest = top as f64 * 0.62 + (sum / num) as f64 * 0.38;
        if rest > r.stone * 4. { continue }
        let steep = if rest > 0.02 { 24. } else { 9. };
        let xf = Xf::at_rot([c[0], c[1], ground + rest + e[2] * 0.30], [rx * steep, ry * steep, rz]);
        let h = e.map(|x| x / 2.);
        w.block(0, h.map(|x| -x), h, &Cut { bevel: s * 0.05, rough: s * 0.07, bulge: s * 0.02, grain: 0, knock: 0.5 }, &|p: D3| { let m = &xf.0; std::array::from_fn(|r| m[r][0] * p[0] + m[r][1] * p[1] + m[r][2] * p[2] + m[r][3]) });
        for j in j0..=j1 { for i in i0..=i1 { let h = &mut high[i + j * gx]; *h = h.max((rest + e[2] * 0.62) as f32) } }
    }
    let stones = w.mesh(0);
    // It leans about the middle of its foot.
    let foot = [(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2., lo[2]];
    let lean = Xf::at_rot([foot[0], foot[1], foot[2] - r.sunk], [r.tilt[0], r.tilt[1], 0.]).then_after(&Xf::translate(foot.map(|x| -x)));
    Ok(stands.into_iter().zip(fell).enumerate().map(|(i, (mut s, f))| {
        for m in &mut s { m.transform(&lean) }
        let mut all: Vec<&Mesh> = s.iter().chain(&f).collect();
        if i == r.heap as usize && stones.faces() > 0 { all.push(&stones) }
        if all.is_empty() { Mesh::new() } else { layered(crate::build::join(&all)) }
    }).collect())
}

/// Every layer as long as it has to be, whatever was joined.
fn layered(mut m: Mesh) -> Mesh {
    let n = m.faces();
    for l in ["wear", "phase"] { if m.f32s(l).is_none_or(|x| x.len() != n) { m.set_layer(l, Domain::Face, Data::F32(Arc::new(vec![if l == "phase" { 0.5 } else { 0. }; n]))) } }
    m.layers.retain(|l| l.name != "inner");
    m
}

#[cfg(test)]
mod tests {
    #[test]
    fn every_body_of_a_portal_is_closed() {
        let g = crate::world::gothic::Gothic { what: "portal".into(), size: [18.6, 4., 30.], seed: 1, orders: 5, lights: 2, petals: 12, point: 1., ring: true, gable: true, open: false, piers: true, wall: 0. };
        for part in 0..3 { for level in 0..3 {
            let m = crate::world::gothic::gothic(&g, part, level).unwrap();
            for (i, (s, lo, hi)) in super::shells(&m).iter().enumerate() { let r = s.report(); assert!(r.open_edges == 0, "part {part} at {level}: body {i} of {} triangles, {lo:?} to {hi:?}, has {} open edges", r.triangles, r.open_edges) }
        } }
    }

    #[test]
    fn what_nothing_holds_up_any_more_falls_and_what_hung_before_hangs() {
        let b = |lo: [f32; 3], hi: [f32; 3]| (lo, hi);
        // A shaft, its capital, a beam over to another shaft; and a lamp that always hung.
        let (foot, cap, beam, other, lamp) = (b([0.; 3], [1., 1., 5.]), b([0., 0., 5.], [1., 1., 6.]), b([0., 0., 6.], [9., 1., 7.]), b([8., 0., 0.], [9., 1., 6.]), b([4., 0., 3.], [5., 1., 4.]));
        assert_eq!(super::reached(&[foot, cap, beam, other, lamp], 0., 0.01), [true, true, true, true, false]);
        assert_eq!(super::reached(&[cap, beam, lamp], 0., 0.01), [false; 3]);
        // The beam holds on to the shaft that is left.
        assert_eq!(super::reached(&[cap, beam, other], 0., 0.01), [true; 3]);
    }
}
