//! Something wet let go on a thing: blood, wine, oil, wax. It fills the hollow it falls in up to the brim, leaves that where the
//! brim is lowest, runs down whatever is under it as its weight takes it, over edges and down ledges, and stands in pools
//! where it can go no further. What comes out is a closed skin of it, a little thicker than nothing, that lies on the thing;
//! its paint reads how deep it is where (`mark:wet`): it dries at its edges first.

use crate::render::sample::hash;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::cmp::Reverse;
use std::collections::BinaryHeap;
use std::sync::Arc;

/// Where it is let go, how many runs of it leave there, how wide one is, how long the longest, and how wide its pools are.
#[derive(Debug, Clone, Copy, PartialEq, serde::Serialize)]
pub struct Spill {
    pub at: [f64; 3],
    pub runs: u32,
    pub wide: f64,
    pub long: f64,
    pub pool: f64,
    pub seed: u32,
}

/// Cells a side of the ground it looks for its way out of a hollow in.
const N: usize = 144;

/// Shallower than this a hollow is a rough face's, not a bowl.
const HOLLOW: f32 = 0.012;

struct On<'a> {
    of: &'a Bvh,
    far: f32,
}

impl On<'_> {
    /// What is there, and which way it faces: towards where it was looked at from.
    fn hit(&self, o: V3, d: V3, far: f32) -> Option<(V3, V3)> {
        // Where two faces meet a look may slip between them: a second one goes by it, a hair aside.
        let by = add(o, [1.3e-5, -0.9e-5, 0.7e-5]);
        let h = match (self.of.ray(o, d, far), self.of.ray(by, d, far)) { (Some(a), Some(b)) => if b.t < a.t - 1e-3 { b } else { a }, (a, b) => a.or(b)? };
        let [a, b, c] = self.of.triangles()[h.tri as usize];
        let n = unit(cross(sub(b, a), sub(c, a)));
        Some((add(o, mul(d, h.t)), if dot(n, d) > 0. { mul(n, -1.) } else { n }))
    }

    fn under(&self, p: V3) -> Option<(V3, V3)> {
        self.hit(p, [0., 0., -1.], self.far)
    }
}

#[derive(Default)]
struct Skin {
    p: Vec<V3>,
    t: Vec<[u32; 3]>,
    wet: Vec<f32>,
}

impl Skin {
    fn put(&mut self, p: V3, wet: f32) -> u32 {
        self.p.push(p);
        self.wet.push(wet);
        self.p.len() as u32 - 1
    }
}

/// A round body: from its top out over its rings, and shut from below.
fn round(skin: &mut Skin, top: u32, rings: &[Vec<u32>], foot: u32) {
    let (n, last) = (rings[0].len(), rings.len() - 1);
    for k in 0..n {
        let l = (k + 1) % n;
        skin.t.push([top, rings[0][k], rings[0][l]]);
        for r in rings.windows(2) { skin.t.extend([[r[0][k], r[1][k], r[1][l]], [r[0][k], r[1][l], r[0][l]]]) }
        skin.t.push([foot, rings[last][l], rings[last][k]]);
    }
}

/// A body whose faces are those from `begins` on faces outward.
fn outward(skin: &mut Skin, begins: usize) {
    let Some(first) = skin.t.get(begins) else { return };
    let o = skin.p[first[0] as usize];
    let room: f32 = skin.t[begins..].iter().map(|t| { let [a, b, c] = t.map(|v| sub(skin.p[v as usize], o)); dot(a, cross(b, c)) }).sum();
    if room < 0. { skin.t[begins..].iter_mut().for_each(|t| t.swap(1, 2)) }
}

pub(crate) fn spill(on: &Mesh, a: &Spill) -> Result<Mesh, String> {
    // Whatever its faces are, it is looked at in triangles.
    let on = &on.triangulate();
    let of = Bvh::of(on);
    let (lo, hi) = on.bounds().ok_or("spill() needs something to lie on")?;
    let on = On { of: &of, far: hi[2] - lo[2] + 10. };
    let (at, wide) = (a.at.map(|x| x as f32), a.wide as f32);
    let u = |i: u32, k: u32| hash(i ^ hash(a.seed ^ k.wrapping_mul(0x9e37_79b9))) as f32 / u32::MAX as f32;
    let (bed, _) = on.under(add(at, [0., 0., 1e-3])).ok_or("spill() is let go over nothing: say `at`, a place over what it falls on")?;
    let mut skin = Skin::default();
    let leaves = fill(&on, bed, (hi[0] - lo[0]).max(hi[1] - lo[1]), &mut skin);
    let n = a.runs;
    for i in 0..n {
        // Out where the brim is lowest; all round when it stands in nothing.
        let (from, way) = if leaves.is_empty() {
            let (s, c) = (std::f32::consts::TAU * (i as f32 + 0.7 * u(i, 1)) / n as f32).sin_cos();
            (add(bed, [c * wide, s * wide, 0.]), [c, s, 0.])
        } else {
            leaves[((i as f32 + u(i, 1)) / n as f32 * leaves.len() as f32) as usize % leaves.len()]
        };
        let main = i == 0;
        let (w, long) = (wide * if main { 1. } else { 0.35 + 0.5 * u(i, 2) }, a.long as f32 * if main { 1. } else { 0.25 + 0.7 * u(i, 3) });
        run(&on, from, way, w, long, a.pool as f32 * (w / wide), a.seed ^ hash(i + 77), &mut skin);
    }
    if a.runs == 0 && skin.t.is_empty() || a.runs > 0 && leaves.is_empty() && a.pool > 0. {
        pool(&on, bed, a.pool as f32 * wide * 2.6, a.seed, &mut skin);
    }
    if skin.t.is_empty() { return Err("spill() found nothing to lie on".into()) }
    let mut m = Mesh::from_triangles(skin.p, &skin.t);
    m.set_layer("mark:wet", Domain::Point, Data::F32(Arc::new(skin.wet)));
    Ok(m)
}

/// Fills the hollow a place is in up to its brim, and says where it leaves that, and which way. Nothing on what is flat.
fn fill(on: &On, bed: V3, size: f32, skin: &mut Skin) -> Vec<(V3, V3)> {
    let mut room = 0.10f32;
    // As wide as it has to be to hold the hollow, and no wider: its cells are to be fine.
    let found = loop {
        let cell = 2. * room / N as f32;
        let xy = |i: usize| [bed[0] + ((i % N) as f32 - N as f32 / 2. + 0.5) * cell, bed[1] + ((i / N) as f32 - N as f32 / 2. + 0.5) * cell];
        let high: Vec<f32> = (0..N * N).map(|i| { let [x, y] = xy(i); on.hit([x, y, bed[2] + 1.0], [0., 0., -1.], 2.).map_or(f32::MIN, |h| h.0[2]) }).collect();
        // The way out whose highest place is lowest.
        let start = N / 2 * N + N / 2;
        let key = |z: f32| (z.max(bed[2] - 1.) * 1e6) as i64;
        let (mut heap, mut seen, mut level, mut inside) = (BinaryHeap::from([Reverse((key(high[start]), start))]), vec![false; N * N], high[start], Vec::new());
        seen[start] = true;
        let (mut out, mut low) = (None, high[start]);
        while let Some(Reverse((_, i))) = heap.pop() {
            // Lower than what it had to go over: it is out of this hollow. One that is only the face's roughness fills, and it goes on from there.
            if high[i] < level - 0.004 && level > low + 0.004 {
                if level - low >= HOLLOW { out = Some(true); break }
                if high[i] == f32::MIN { out = Some(false); break }
                (level, low) = (high[i], high[i]);
                inside.clear();
            }
            low = low.min(high[i]);
            level = level.max(high[i]);
            inside.push(i);
            let (x, y) = (i % N, i / N);
            if x == 0 || y == 0 || x + 1 == N || y + 1 == N { out = Some(false); break }
            for j in [i - 1, i + 1, i - N, i + N] { if !seen[j] { seen[j] = true; heap.push(Reverse((key(high[j]), j))) } }
        }
        match out {
            Some(true) => break Some((cell, high, level, inside)),
            _ if room < size => room *= 1.6,
            _ => break None,
        }
    };
    let Some((cell, high, level, inside)) = found else { return Vec::new() };
    let deep = level - inside.iter().map(|i| high[*i]).fold(f32::MAX, f32::min);
    if deep < HOLLOW { return Vec::new() }
    // As far as it stands under the brim, and into the wall by a cell, so that no gap is seen.
    let top = level - (deep * 0.05).clamp(0.0006, 0.004);
    let mut wet = vec![false; N * N];
    for i in &inside { if high[*i] < top { wet[*i] = true } }
    let at = |x: usize, y: usize| [bed[0] + (x as f32 - N as f32 / 2.) * cell, bed[1] + (y as f32 - N as f32 / 2.) * cell];
    // Its brim, where that is lowest: a place on it and which way is out.
    let mid = { let n = wet.iter().filter(|w| **w).count() as f32; (0..N * N).filter(|i| wet[*i]).fold([0f32; 2], |s, i| { let p = at(i % N, i / N); [s[0] + p[0] / n, s[1] + p[1] / n] }) };
    let mut brim: Vec<(f32, V3, V3)> = (0..180).filter_map(|k| {
        let (s, c) = (k as f32 / 180. * std::f32::consts::TAU).sin_cos();
        // Outward from its middle: the last of it that is under the brim, and the highest just past that.
        let place = |r: f32| [mid[0] + c * r, mid[1] + s * r];
        let cell_of = |p: [f32; 2]| { let (x, y) = ((p[0] - bed[0]) / cell + N as f32 / 2., (p[1] - bed[1]) / cell + N as f32 / 2.); (x >= 0. && y >= 0. && (x as usize) < N && (y as usize) < N).then(|| y as usize * N + x as usize) };
        let far = (0..N).rev().map(|j| j as f32 * cell).find(|r| cell_of(place(*r)).is_some_and(|i| wet[i]))?;
        let r = far + cell * 1.5;
        let p = place(r);
        let (q, _) = on.hit([p[0], p[1], level + 0.5], [0., 0., -1.], 0.6)?;
        Some((q[2], q, [c, s, 0.]))
    }).collect();
    // Its face: from its middle out to where it goes into the wall.
    const RINGS: usize = 5;
    let begins = skin.t.len();
    let outer: Vec<[f32; 2]> = brim.iter().map(|b| [b.1[0] - mid[0], b.1[1] - mid[1]]).collect();
    if outer.len() > 24 {
        let middle = skin.put([mid[0], mid[1], top], 1.);
        let under = skin.put([mid[0], mid[1], top - 0.002], 0.);
        let rings: Vec<Vec<u32>> = (1..=RINGS + 1).map(|j| outer.iter().map(|o| {
            let (k, up) = (if j > RINGS { 1. } else { (j as f32 / RINGS as f32).powf(0.6) }, j <= RINGS);
            skin.put([mid[0] + o[0] * k, mid[1] + o[1] * k, if up { top } else { top - 0.002 }], if j >= RINGS { 0.12 } else { 1. })
        }).collect()).collect();
        round(skin, middle, &rings, under);
        outward(skin, begins);
    }
    let least = brim.iter().map(|b| b.0).fold(f32::MAX, f32::min);
    // By the lowest places first, and by others nearly as low, for it stands a little over its brim.
    brim.retain(|b| b.0 < least + 0.010);
    brim.into_iter().map(|b| (b.1, b.2)).collect()
}

/// Which way what stands on a level place gets off it soonest, not far from the way it leaves: it fills what small hollows there are and goes on.
fn soonest(on: &On, from: V3, out: V3, far: f32) -> V3 {
    let turned = |k: i32| { let (s, c) = (k as f32 * 0.2).sin_cos(); [out[0] * c - out[1] * s, out[0] * s + out[1] * c, 0.] };
    let ends = |w: V3| (1..=48).map(|j| j as f32 / 48. * far).find(|d| on.hit(add(from, add(mul(w, *d), [0., 0., 0.05])), [0., 0., -1.], 0.09).is_none());
    (-7..=7).filter_map(|k| ends(turned(k)).map(|d| (d * (1. + 0.05 * k.abs() as f32), k))).min_by(|a, b| a.0.total_cmp(&b.0)).map_or(out, |(_, k)| turned(k))
}

/// One run: down, by the steepest way there is, wandering a little; and on from where it falls, as far as there is of it.
#[allow(clippy::too_many_arguments)]
fn run(on: &On, from: V3, out: V3, wide: f32, long: f32, pools: f32, seed: u32, skin: &mut Skin) {
    let u = |i: u32| hash(seed ^ i.wrapping_mul(0x9e37_79b9)) as f32 / u32::MAX as f32;
    let step = (wide * 0.34).clamp(0.0025, 0.014);
    let Some((mut p, mut n)) = on.hit(add(from, [0., 0., 0.01]), [0., 0., -1.], 0.05) else { return };
    let goal = soonest(on, p, out, long.min(3.));
    let (mut way, mut gone) = (out, 0.);
    let mut line = vec![(p, n)];
    let mut ends = None;
    while gone < long && line.len() < 6000 {
        let k = gone / wide;
        let down = sub([0., 0., -1.], mul(n, -n[2]));
        let steep = len(down);
        let side = cross(n, way);
        let sway = 0.30 * ((k * 0.55 + u(1) * 9.).sin() + 0.6 * (k * 1.27 + u(2) * 9.).sin());
        // On what is level it goes where it gets off it, whatever small hollows lie there: they fill.
        let level = ((n[2] - 0.80) / 0.12).clamp(0., 1.);
        let pull = add(mul(down, (1. - level) / steep.max(1e-3)), mul(goal, level));
        let mut d = add(add(mul(way, 0.75), mul(pull, 0.25 + 0.5 * steep * (1. - level))), mul(side, sway * 0.35 * (0.3 + steep)));
        d = unit(sub(d, mul(n, dot(d, n))));
        let lift = step * 1.5;
        let above = add(p, mul(n, lift));
        let next = if let Some(h) = on.hit(above, d, step * 1.2) { Some(h) } else {
            let ahead = add(above, mul(d, step));
            // On along it; round an edge, back at what is under it; or off it, and down.
            on.hit(ahead, mul(n, -1.), lift + step * 1.2).or_else(|| on.hit(add(ahead, mul(n, -lift - step * 1.5)), mul(d, -1.), step * 2.5))
        };
        let Some((q, m)) = next else { ends = on.under(add(p, add(mul(d, step * 1.5), [0., 0., -step]))); break };
        // What turns up again has run into a corner.
        if q[2] > p[2] + step * if level > 0. { 1.1 } else { 0.7 } || len(sub(q, p)) < step * 0.05 { ends = Some((p, n)); break }
        if m[2] < -0.35 { ends = on.under(add(q, [0., 0., -step])); break }
        way = unit(sub(d, mul(m, dot(d, m))));
        gone += len(sub(q, p)) * if n[2] > 0.95 && gone > wide * 4. { 1.4 } else { 1. };
        (p, n) = (q, m);
        line.push((p, n));
    }
    if line.len() < 6 { return }
    // Its ways are smoothed, for it is one body, and its faces too.
    for _ in 0..4 {
        let was = line.clone();
        for i in 1..line.len() - 1 {
            line[i] = (add(mul(was[i].0, 0.5), mul(add(was[i - 1].0, was[i + 1].0), 0.25)), unit(add(was[i].1, mul(add(was[i - 1].1, was[i + 1].1), 0.75))));
        }
    }
    let last = line.len() - 1;
    let flat_end = line[last].1[2] > 0.9 || ends.is_some();
    const ACROSS: usize = 6;
    let mut rings: Vec<Vec<u32>> = Vec::new();
    for (i, (p, n)) in line.iter().enumerate() {
        let k = i as f32 / last as f32;
        let t = unit(sub(line[(i + 1).min(last)].0, line[i.saturating_sub(1)].0));
        let b = unit(cross(*n, t));
        let on_way = i as f32 * step / wide;
        // Wider here and there, thin in its middle where it ran off, and a heavy drop at its end where it dried on its way.
        let mut w = wide * 0.5 * (0.72 - 0.30 * k + 0.16 * (on_way * 0.9 + u(3) * 9.).sin() + 0.10 * (on_way * 2.3 + u(4) * 9.).sin());
        let tail = (last - i) as f32 * step;
        let drop = if flat_end { 0. } else { (-((tail - wide * 0.55) / (wide * 0.5)).powi(2)).exp() };
        w += wide * 0.30 * drop;
        let ends_in = |x: f32| (1. - (1. - x.clamp(0., 1.)).powi(2)).sqrt();
        w *= ends_in(i as f32 * step / (wide * 0.6)) * if flat_end { 1. } else { ends_in(tail / (wide * 0.55)) };
        let w = w.max(wide * 0.01);
        let h = (wide * 0.075).clamp(0.0004, 0.003) * (0.8 + 1.4 * drop) * (w / (wide * 0.4)).min(1.2);
        let mut ring = Vec::with_capacity(ACROSS + 1);
        for j in 0..ACROSS {
            let x = j as f32 / (ACROSS - 1) as f32 * 2. - 1.;
            let o = add(add(*p, mul(b, x * w)), mul(*n, wide));
            let foot = on.hit(o, mul(*n, -1.), wide * 2.).map_or(add(*p, mul(b, x * w)), |q| q.0);
            let over = h * (1. - x * x).max(0.).powf(0.6);
            ring.push(skin.put(add(foot, mul(*n, over - 0.0002)), (1. - x.abs()).powf(0.6) * (0.55 + 0.45 * (1. - k).max(drop))));
        }
        ring.push(skin.put(add(*p, mul(*n, -0.0012)), 0.));
        rings.push(ring);
    }
    let (m, begins) = (ACROSS + 1, skin.t.len());
    for r in rings.windows(2) {
        for j in 0..m { let l = (j + 1) % m; skin.t.extend([[r[0][j], r[0][l], r[1][l]], [r[0][j], r[1][l], r[1][j]]]) }
    }
    let (a, b) = (&rings[0], &rings[last]);
    for j in 1..m - 1 { skin.t.push([a[0], a[j + 1], a[j]]); skin.t.push([b[0], b[j], b[j + 1]]) }
    outward(skin, begins);
    if pools > 0. {
        let at = ends.or_else(|| (line[last].1[2] > 0.9).then_some(line[last]));
        if let Some((q, n)) = at.filter(|e| e.1[2] > 0.6) {
            let _ = n;
            pool(on, q, wide * pools * (1.1 + 1.3 * u(9)), seed, skin);
            let (left, ahead) = (long - gone, [way[0], way[1], 0.]);
            if ends.is_some() && left > wide * 8. && q[2] < line[last].0[2] - wide { run(on, q, if len(ahead) > 0.05 { unit(ahead) } else { goal }, wide * 0.85, left * 0.8, pools, hash(seed), skin) }
            // And drops round where it falls.
            for i in 0..(3. + 5. * u(8)) as u32 {
                let (s, c) = (std::f32::consts::TAU * u(20 + i)).sin_cos();
                let r = wide * pools * (2.2 + 3.5 * u(40 + i));
                if let Some((p, n)) = on.hit(add(q, [c * r, s * r, 0.02]), [0., 0., -1.], 0.04).filter(|h| h.1[2] > 0.9) { let _ = n; pool(on, p, wide * (0.10 + 0.22 * u(60 + i).powi(2)), seed ^ i, skin) }
            }
        }
    }
}

/// What stands on a level place: round, but nowhere quite, and no further than the place goes.
fn pool(on: &On, mid: V3, r: f32, seed: u32, skin: &mut Skin) {
    // A drop is seen to be round with fewer.
    let (around, deep) = if r > 0.03 { (40, 6) } else { (12, 3) };
    let u = |i: u32| hash(seed ^ hash(i + 991)) as f32 / u32::MAX as f32 * std::f32::consts::TAU;
    let high = (r * 0.05).clamp(0.0004, 0.0022);
    let tops = skin.put(add(mid, [0., 0., high]), 1.);
    let foot = skin.put(add(mid, [0., 0., -0.001]), 0.);
    let mut rings = vec![Vec::with_capacity(around); deep + 1];
    for k in 0..around {
        let t = k as f32 / around as f32 * std::f32::consts::TAU;
        let (s, c) = t.sin_cos();
        let want = r * (1. + 0.20 * (2. * t + u(1)).sin() + 0.15 * (3. * t + u(2)).sin() + 0.09 * (5. * t + u(3)).sin() + 0.05 * (9. * t + u(4)).sin());
        // Up to where the ground is no more, or stands up.
        let ok = |d: f32| on.hit([mid[0] + c * d, mid[1] + s * d, mid[2] + 0.02], [0., 0., -1.], 0.04).filter(|h| (h.0[2] - mid[2]).abs() < 0.006 + d * 0.05).map(|h| h.0[2]);
        let mut reach = 0.;
        for j in 1..=16 { let d = want * j as f32 / 16.; if ok(d).is_none() { break } reach = d }
        let reach = f32::max(reach, r * 0.02);
        for (j, ring) in rings.iter_mut().take(deep).enumerate() {
            let x = ((j + 1) as f32 / deep as f32).powf(0.7);
            let z = ok(reach * x).unwrap_or(mid[2]);
            // A skin that stands up at its edge as water does, and is dry there first.
            ring.push(skin.put([mid[0] + c * reach * x, mid[1] + s * reach * x, z + high * (1. - x.powi(6)).max(0.).sqrt() - 0.0001], if x > 0.999 { 0. } else { (1.25 * (1. - x.powi(4))).min(1.) }));
        }
        let z = ok(reach).unwrap_or(mid[2]);
        rings[deep].push(skin.put([mid[0] + c * reach, mid[1] + s * reach, z - 0.001], 0.));
    }
    let begins = skin.t.len();
    round(skin, tops, &rings, foot);
    outward(skin, begins);
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashMap;

    /// A block with a square bowl in its top.
    fn bowl() -> Mesh {
        let r = |x0: f32, y0: f32, x1: f32, y1: f32, z: f32| [[x0, y0, z], [x1, y0, z], [x1, y1, z], [x0, y1, z]];
        let (o0, o1, i1, i0) = (r(-0.5, -0.4, 0.5, 0.4, 0.), r(-0.5, -0.4, 0.5, 0.4, 0.8), r(-0.2, -0.2, 0.2, 0.2, 0.8), r(-0.2, -0.2, 0.2, 0.2, 0.7));
        let p: Vec<V3> = [o0, o1, i1, i0].concat();
        let mut f: Vec<Vec<u32>> = vec![vec![3, 2, 1, 0], vec![12, 13, 14, 15]];
        for k in 0..4u32 { let l = (k + 1) % 4; f.extend([vec![k, l, 4 + l, 4 + k], vec![4 + k, 4 + l, 8 + l, 8 + k], vec![8 + k, 8 + l, 12 + l, 12 + k]]) }
        Mesh::from_faces(p, &f.iter().map(Vec::as_slice).collect::<Vec<_>>())
    }

    /// What it stands on is never quite level: small hollows and humps do not hold it.
    #[test]
    fn it_gets_off_a_rough_top_and_on_down_a_step() {
        let n = 60u32;
        let mut p: Vec<V3> = Vec::new();
        for y in 0..=n { for x in 0..=n { let (x, y) = (x as f32 / n as f32 - 0.5, y as f32 / n as f32 - 0.5); p.push([x, y, 1. + 0.004 * (x * 70.).sin() * (y * 60.).cos()]) } }
        let mut f: Vec<Vec<u32>> = (0..n * n).map(|i| { let a = i / n * (n + 1) + i % n; vec![a, a + 1, a + n + 2, a + n + 1] }).collect();
        let b = p.len() as u32;
        p.extend([[-1., -1., 0.], [1., -1., 0.], [1., 1., 0.], [-1., 1., 0.]]);
        f.push(vec![b, b + 1, b + 2, b + 3]);
        let on = Mesh::from_faces(p, &f.iter().map(Vec::as_slice).collect::<Vec<_>>());
        let m = spill(&on, &Spill { at: [0.2, 0., 1.2], runs: 3, wide: 0.03, long: 1.5, pool: 1., seed: 4 }).unwrap();
        assert!(m.positions.iter().any(|p| p[2] > 0.9 && p[0].abs().max(p[1].abs()) > 0.47), "it comes to the edge");
        assert!(m.positions.iter().filter(|p| p[2] < 0.1).count() > 100, "and lies on what is under it");
    }

    #[test]
    fn it_fills_the_bowl_runs_down_the_side_and_is_one_closed_skin() {
        let m = spill(&bowl(), &Spill { at: [0., 0., 1.], runs: 4, wide: 0.03, long: 1.6, pool: 1., seed: 2 }).unwrap();
        let mut edges: HashMap<(u32, u32), i32> = HashMap::new();
        m.tris().for_each(|t| (0..3).for_each(|k| *edges.entry((t[k], t[(k + 1) % 3])).or_default() += 1));
        assert!(edges.iter().all(|((a, b), n)| edges.get(&(*b, *a)) == Some(n)), "it is closed");
        assert!(m.faces() < 24_000, "and not more than it takes: {}", m.faces());
        let near = |z: f32| m.positions.iter().filter(|p| (p[2] - z).abs() < 0.05).count();
        assert!(m.positions.iter().any(|p| p[0].abs() < 0.1 && p[1].abs() < 0.1 && p[2] > 0.79 && p[2] < 0.80), "the bowl is full to its brim");
        assert!(near(0.4) > 20, "and it runs down the side: {}", near(0.4));
        assert!(m.positions.iter().all(|p| p[2] < 0.81 && p[0].abs() < 0.52 && p[1].abs() < 0.42), "on the block and nowhere else");
    }
}
