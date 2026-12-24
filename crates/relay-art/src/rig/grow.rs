//! One skin over many shapes: muscles as bars and eggs on bones, melted into each other where
//! they meet, hollows melted out, and the surface of it all meshed. The shape that made a place
//! says what it is made of and which bones hold it.

use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Edges, Mesh};
use rayon::prelude::*;
use std::sync::Arc;

/// A shape in its place: `a` to `b` with a radius at each end, or an egg turned by `turn`.
#[derive(Debug, Clone)]
pub struct Lump {
    pub form: Form,
    pub bone: u16,
    pub mat: u32,
    /// How far round where it meets the others they melt together, in metres.
    pub melt: f32,
    pub hollow: bool,
}

#[derive(Debug, Clone)]
pub enum Form {
    Bar { a: V3, b: V3, ra: f32, rb: f32 },
    /// `turn`: the rows of the turn that takes the model's axes to the egg's.
    Egg { at: V3, r: V3, turn: [V3; 3] },
}

impl Form {
    /// How far a point is from its surface, below zero inside.
    pub fn far(&self, p: V3) -> f32 {
        match self {
            Form::Bar { a, b, ra, rb } => {
                let (d, t) = super::check::to_segment(p, *a, *b);
                d - (ra + (rb - ra) * t)
            }
            Form::Egg { at, r, turn } => {
                let d = sub(p, *at);
                let q: V3 = std::array::from_fn(|k| dot(turn[k], d) / r[k]);
                let k0 = len(q);
                let k1 = len(std::array::from_fn(|k| q[k] / r[k]));
                if k1 < 1e-9 { -r.iter().copied().fold(f32::MAX, f32::min) } else { k0 * (k0 - 1.) / k1 }
            }
        }
    }

    /// Never more than how far it is.
    fn at_least(&self, p: V3) -> f32 {
        match self {
            Form::Bar { a, b, ra, rb } => super::check::to_segment(p, *a, *b).0 - ra.max(*rb),
            Form::Egg { at, r, .. } => len(sub(p, *at)) - r.iter().copied().fold(0., f32::max),
        }
    }

    pub(crate) fn bounds(&self) -> (V3, V3) {
        match self {
            Form::Bar { a, b, ra, rb } => (std::array::from_fn(|k| (a[k] - ra).min(b[k] - rb)), std::array::from_fn(|k| (a[k] + ra).max(b[k] + rb))),
            Form::Egg { at, r, turn } => {
                let h: V3 = std::array::from_fn(|k| (0..3).map(|j| (turn[j][k] * r[j]).powi(2)).sum::<f32>().sqrt());
                (sub(*at, h), add(*at, h))
            }
        }
    }

    /// A place on its middle line, 0 to 1.
    fn along(&self, t: f32) -> V3 {
        match self {
            Form::Bar { a, b, .. } => lerp(*a, *b, t),
            Form::Egg { at, r, turn } => {
                let k = (0..3).fold(0, |m, k| if r[k] > r[m] { k } else { m });
                add(*at, mul(turn[k], (2. * t - 1.) * (r[k] - r.iter().copied().fold(f32::MAX, f32::min))))
            }
        }
    }

    /// Half as thick as it is.
    pub fn thin(&self) -> f32 {
        match self { Form::Bar { ra, rb, .. } => (ra + rb) / 2., Form::Egg { r, .. } => r.iter().copied().fold(f32::MAX, f32::min) }
    }

    fn size(&self) -> f32 {
        match self {
            Form::Bar { ra, rb, .. } => (ra + rb) / 2.,
            Form::Egg { r, .. } => (r[0] * r[1] * r[2]).cbrt(),
        }
    }
}

fn melt(a: f32, b: f32, k: f32) -> f32 {
    if k <= 0. {
        return a.min(b);
    }
    let h = (k - (a - b).abs()).max(0.) / k;
    a.min(b) - h * h * k * 0.25
}

fn field(lumps: &[Lump], near: impl Iterator<Item = usize>, p: V3) -> f32 {
    let mut d = 1e3f32;
    for i in near {
        let l = &lumps[i];
        let s = l.form.far(p);
        d = if l.hollow { -melt(-d, s, l.melt) } else { melt(d, s, l.melt) };
    }
    d
}

pub struct Grown {
    pub mesh: Mesh,
    /// Loose bits too small to be meant, left out.
    pub dropped: usize,
    /// Shapes too thin for the cell: which, and how much of each has no skin, 1 where nothing of it is there.
    pub lost: Vec<(usize, f32)>,
}

const B: usize = 8;

/// The skin of `lumps`, points `cell` apart, melted a little more by each of `soft` steps. The
/// mesh has a `mat` a face.
pub fn grow(lumps: &[Lump], cell: f32, soft: u32) -> Result<Grown, String> {
    let solid: Vec<&Lump> = lumps.iter().filter(|l| !l.hollow).collect();
    if solid.is_empty() {
        return Err("nothing to grow a skin on: add cap() or egg() first".into());
    }
    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
    for l in &solid {
        let (a, b) = l.form.bounds();
        (0..3).for_each(|k| { lo[k] = lo[k].min(a[k] - l.melt * 0.3); hi[k] = hi[k].max(b[k] + l.melt * 0.3); });
    }
    let lo = lo.map(|x| x - cell * 2.);
    let n: [usize; 3] = std::array::from_fn(|k| (((hi[k] - lo[k]) / cell).ceil() as usize + 3).div_ceil(B) * B);
    if n.iter().product::<usize>() > 80_000_000 {
        return Err(format!("a cell of {cell} m makes {}x{}x{} cells; use a larger one", n[0], n[1], n[2]));
    }
    let at = |i: [usize; 3]| -> V3 { std::array::from_fn(|k| lo[k] + i[k] as f32 * cell) };
    // Blocks no shape reaches stay empty.
    let blocks = n.map(|x| x / B);
    let reach = cell * B as f32 * 0.87;
    let slabs: Vec<Vec<f32>> = (0..blocks[2]).into_par_iter().map(|bz| {
        let mut out = vec![1e3f32; n[0] * n[1] * B];
        for by in 0..blocks[1] {
            for bx in 0..blocks[0] {
                let c = add(at([bx * B, by * B, bz * B]), [cell * (B as f32 - 1.) / 2.; 3]);
                let near: Vec<usize> = (0..lumps.len()).filter(|&i| lumps[i].form.at_least(c) < reach + lumps[i].melt).collect();
                if near.iter().all(|&i| lumps[i].hollow) {
                    continue;
                }
                for z in 0..B {
                    for y in 0..B {
                        for x in 0..B {
                            let p = at([bx * B + x, by * B + y, bz * B + z]);
                            out[(z * n[1] + by * B + y) * n[0] + bx * B + x] = field(lumps, near.iter().copied(), p);
                        }
                    }
                }
            }
        }
        out
    }).collect();
    let grid: Vec<f32> = slabs.concat();
    let (pos, quads) = net(&grid, n, lo, cell);
    if quads.is_empty() {
        return Err("the skin has no surface: the hollows take it all away, or the cell is larger than the shapes".into());
    }
    // A small piece is meant when a shape has its middle in it and in no other.
    let mids: Vec<V3> = lumps.iter().filter(|l| !l.hollow).map(|l| l.form.along(0.5)).collect();
    let (pos, quads, dropped) = whole_but(pos, quads, &mids);
    // Evened out along the surface, then put back on it.
    let mut near_of: Vec<Vec<u32>> = vec![Vec::new(); pos.len()];
    for q in &quads {
        for k in 0..4 {
            let (a, b) = (q[k], q[(k + 1) % 4]);
            near_of[a as usize].push(b);
            near_of[b as usize].push(a);
        }
    }
    near_of.par_iter_mut().for_each(|n| { n.sort_unstable(); n.dedup() });
    let even = |pos: &[V3]| -> Vec<V3> { pos.par_iter().zip(&near_of).map(|(p, n)| if n.is_empty() { *p } else { lerp(*p, mul(n.iter().fold([0.; 3], |s, i| add(s, pos[*i as usize])), 1. / n.len() as f32), 0.5) }).collect() };
    let onto = |pos: &[V3]| -> Vec<V3> {
        pos.par_iter().map(|p| {
            let near: Vec<usize> = (0..lumps.len()).filter(|&i| lumps[i].form.at_least(*p) < cell * 3. + lumps[i].melt).collect();
            let f = |q: V3| field(lumps, near.iter().copied(), q);
            let mut p = *p;
            for _ in 0..2 {
                let e = cell * 0.1;
                let d = f(p);
                let g: V3 = std::array::from_fn(|k| { let mut q = p; q[k] += e; let mut r = p; r[k] -= e; (f(q) - f(r)) / (2. * e) });
                let l = dot(g, g);
                if l > 0.05 {
                    p = sub(p, mul(g, (d / l).clamp(-cell, cell)));
                }
            }
            p
        }).collect()
    };
    let mut pos = onto(&even(&pos));
    pos = onto(&even(&pos));
    for _ in 0..soft {
        pos = even(&pos);
    }
    let lost = lost(lumps, &pos, cell);
    let (pos, faces, mats) = bordered(lumps, pos, quads, cell);
    let refs: Vec<&[u32]> = faces.iter().map(Vec::as_slice).collect();
    let mut mesh = Mesh::from_faces(pos, &refs);
    mesh.set_layer("mat", Domain::Face, Data::U32(Arc::new(mats)));
    Ok(Grown { mesh, dropped, lost })
}

/// Which shapes the skin `pos` misses: those that stand clear of all others where no point of it is by them.
fn lost(lumps: &[Lump], pos: &[V3], cell: f32) -> Vec<(usize, f32)> {
    let key = |p: V3| p.map(|x| (x / (2. * cell)).floor() as i32);
    let mut near: std::collections::HashMap<[i32; 3], Vec<u32>> = Default::default();
    for (i, p) in pos.iter().enumerate() { near.entry(key(*p)).or_default().push(i as u32) }
    (0..lumps.len()).filter(|i| !lumps[*i].hollow && lumps[*i].form.thin() < cell).filter_map(|i| {
        let others = |p: V3| field(lumps, (0..lumps.len()).filter(|k| *k != i), p);
        let (mut all, mut gone) = (0, 0);
        for k in 0..9 {
            let (p, r) = (lumps[i].form.along(k as f32 / 8.), lumps[i].form.thin());
            // What is in another shape or cut away is not missed.
            if others(p) < cell { continue }
            all += 1;
            let c = key(p);
            let by = (-1..=1).any(|x| (-1..=1).any(|y| (-1..=1).any(|z| near.get(&[c[0] + x, c[1] + y, c[2] + z]).is_some_and(|l| l.iter().any(|v| len(sub(pos[*v as usize], p)) < r + 1.2 * cell)))));
            gone += usize::from(!by);
        }
        (gone > 0).then(|| (i, gone as f32 / all as f32))
    }).collect()
}

/// The faces with what each is made of, cut in two where one stuff ends and the next begins: a line as smooth as the
/// shapes are, not the steps of the cells.
fn bordered(lumps: &[Lump], mut pos: Vec<V3>, quads: Vec<[u32; 4]>, cell: f32) -> (Vec<V3>, Vec<Vec<u32>>, Vec<u32>) {
    let far = |l: &Lump, p: V3| l.form.far(p).abs() + if l.hollow { cell } else { 0. };
    let of = |p: V3| lumps.iter().filter(|l| l.mat != u32::MAX).map(|l| (far(l, p), l.mat)).min_by(|a, b| a.0.total_cmp(&b.0)).map_or(0, |x| x.1);
    let first = lumps.iter().map(|l| l.mat).find(|m| *m != u32::MAX);
    if lumps.iter().all(|l| l.mat == u32::MAX || Some(l.mat) == first) {
        let n = quads.len();
        return (pos, quads.into_iter().map(|q| q.to_vec()).collect(), vec![first.unwrap_or(0); n]);
    }
    let own: Vec<u32> = pos.par_iter().map(|p| of(*p)).collect();
    let to = |m: u32, p: V3| lumps.iter().filter(|l| l.mat == m).map(|l| far(l, p)).fold(f32::MAX, f32::min);
    let mut cut: std::collections::HashMap<(u32, u32), u32> = Default::default();
    let (mut faces, mut mats) = (Vec::with_capacity(quads.len()), Vec::with_capacity(quads.len()));
    for q in quads {
        if q.iter().all(|v| own[*v as usize] == own[q[0] as usize]) { mats.push(own[q[0] as usize]); faces.push(q.to_vec()); continue }
        // By the shorter way across.
        let d = |a: usize, b: usize| len(sub(pos[q[a] as usize], pos[q[b] as usize]));
        let two = if d(0, 2) <= d(1, 3) { [[q[0], q[1], q[2]], [q[0], q[2], q[3]]] } else { [[q[0], q[1], q[3]], [q[1], q[2], q[3]]] };
        for t in two {
            let mut half = |a: u32, b: u32| -> Option<u32> {
                let (a, b) = (a.min(b), a.max(b));
                let (m, n) = (own[a as usize], own[b as usize]);
                if m == n { return None }
                Some(*cut.entry((a, b)).or_insert_with(|| {
                    let (p, q) = (pos[a as usize], pos[b as usize]);
                    let (mut lo, mut hi) = (0f32, 1f32);
                    for _ in 0..12 { let x = (lo + hi) / 2.; let c = lerp(p, q, x); if to(m, c) <= to(n, c) { lo = x } else { hi = x } }
                    pos.push(lerp(p, q, ((lo + hi) / 2.).clamp(0.03, 0.97)));
                    pos.len() as u32 - 1
                }))
            };
            let mid = [half(t[0], t[1]), half(t[1], t[2]), half(t[2], t[0])];
            let mut put = |f: Vec<u32>, m: u32| { faces.push(f); mats.push(m) };
            match mid.iter().flatten().count() {
                0 => put(t.to_vec(), own[t[0] as usize]),
                // The corner whose two edges are cut, and the four sided rest.
                2 => {
                    let k = (0..3).find(|k| mid[(k + 1) % 3].is_none()).unwrap_or(0);
                    let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]);
                    let (x, y) = (mid[k].unwrap_or(a), mid[(k + 2) % 3].unwrap_or(a));
                    put(vec![a, x, y], own[a as usize]);
                    put(vec![x, b, c, y], own[b as usize]);
                }
                // Three stuffs meet in the middle.
                _ => {
                    let [x, y, z] = mid.map(|m| m.unwrap_or(t[0]));
                    let c = mul(t.iter().fold([0.; 3], |s, v| add(s, pos[*v as usize])), 1. / 3.);
                    pos.push(c);
                    let c = pos.len() as u32 - 1;
                    for (v, a, b) in [(t[0], x, z), (t[1], y, x), (t[2], z, y)] { put(vec![v, a, c, b], own[v as usize]) }
                }
            }
        }
    }
    (pos, faces, mats)
}

/// The surface where a grid of `n` values, `cell` apart from `lo` on, goes from below zero to
/// above: surface nets, a point in each cell it passes and a quad across each edge it cuts.
pub fn net(grid: &[f32], n: [usize; 3], lo: V3, cell: f32) -> (Vec<V3>, Vec<[u32; 4]>) {
    let at = |i: [usize; 3]| -> V3 { std::array::from_fn(|k| lo[k] + i[k] as f32 * cell) };
    let ix = |x: usize, y: usize, z: usize| (z * n[1] + y) * n[0] + x;
    let mut point = vec![u32::MAX; grid.len()];
    let mut pos: Vec<V3> = Vec::new();
    for z in 0..n[2] - 1 {
        for y in 0..n[1] - 1 {
            for x in 0..n[0] - 1 {
                let v: [f32; 8] = std::array::from_fn(|c| grid[ix(x + (c & 1), y + (c >> 1 & 1), z + (c >> 2 & 1))]);
                let inside = v.iter().filter(|d| **d < 0.).count();
                if inside == 0 || inside == 8 {
                    continue;
                }
                let (mut s, mut k) = ([0f32; 3], 0f32);
                for a in 0..8usize {
                    for axis in 0..3 {
                        let b = a | 1 << axis;
                        if b != a && (v[a] < 0.) != (v[b] < 0.) {
                            let t = v[a] / (v[a] - v[b]);
                            let c = |c: usize| [(c & 1) as f32, (c >> 1 & 1) as f32, (c >> 2 & 1) as f32];
                            s = add(s, lerp(c(a), c(b), t));
                            k += 1.;
                        }
                    }
                }
                point[ix(x, y, z)] = pos.len() as u32;
                pos.push(add(at([x, y, z]), mul(s, cell / k)));
            }
        }
    }
    let mut quads: Vec<[u32; 4]> = Vec::new();
    for z in 1..n[2] - 1 {
        for y in 1..n[1] - 1 {
            for x in 1..n[0] - 1 {
                let a = grid[ix(x, y, z)] < 0.;
                let cells = [
                    (grid[ix(x + 1, y, z)] < 0., [(x, y - 1, z - 1), (x, y, z - 1), (x, y, z), (x, y - 1, z)]),
                    (grid[ix(x, y + 1, z)] < 0., [(x - 1, y, z - 1), (x - 1, y, z), (x, y, z), (x, y, z - 1)]),
                    (grid[ix(x, y, z + 1)] < 0., [(x - 1, y - 1, z), (x, y - 1, z), (x, y, z), (x - 1, y, z)]),
                ];
                for (b, c) in cells {
                    if a != b {
                        let q = c.map(|(x, y, z)| point[ix(x, y, z)]);
                        quads.push(if a { q } else { [q[3], q[2], q[1], q[0]] });
                    }
                }
            }
        }
    }
    (pos, quads)
}

/// The pieces worth keeping: those of a fiftieth of the largest or more.
pub fn whole(pos: Vec<V3>, quads: Vec<[u32; 4]>) -> (Vec<V3>, Vec<[u32; 4]>, usize) { whole_but(pos, quads, &[]) }

/// The same, and any however small that is round one of these places.
fn whole_but(pos: Vec<V3>, quads: Vec<[u32; 4]>, meant: &[V3]) -> (Vec<V3>, Vec<[u32; 4]>, usize) {
    let mut up: Vec<u32> = (0..pos.len() as u32).collect();
    fn root(p: &mut [u32], mut x: u32) -> u32 {
        while p[x as usize] != x {
            p[x as usize] = p[p[x as usize] as usize];
            x = p[x as usize];
        }
        x
    }
    for q in &quads {
        for k in 1..4 {
            let (a, b) = (root(&mut up, q[0]), root(&mut up, q[k]));
            up[a.max(b) as usize] = a.min(b);
        }
    }
    let mut size = vec![0usize; pos.len()];
    for q in &quads {
        size[root(&mut up, q[0]) as usize] += 1;
    }
    let most = size.iter().copied().max().unwrap_or(0);
    // Round which of them a small piece goes: they are in the box of it.
    let mut boxes: std::collections::BTreeMap<u32, (V3, V3)> = Default::default();
    if !meant.is_empty() {
        for q in &quads {
            let r = root(&mut up, q[0]);
            if size[r as usize] * 50 >= most { continue }
            let b = boxes.entry(r).or_insert(([f32::MAX; 3], [f32::MIN; 3]));
            for v in q { for k in 0..3 { b.0[k] = b.0[k].min(pos[*v as usize][k]); b.1[k] = b.1[k].max(pos[*v as usize][k]) } }
        }
    }
    for (r, (lo, hi)) in boxes { if meant.iter().any(|p| (0..3).all(|k| p[k] >= lo[k] && p[k] <= hi[k])) { size[r as usize] = most } }
    let dropped = size.iter().filter(|s| **s > 0 && **s * 50 < most).count();
    let keep: Vec<[u32; 4]> = quads.into_iter().filter(|q| size[root(&mut up, q[0]) as usize] * 50 >= most).collect();
    let mut to = vec![u32::MAX; pos.len()];
    let mut out = Vec::new();
    let quads = keep.into_iter().map(|q| q.map(|v| { if to[v as usize] == u32::MAX { to[v as usize] = out.len() as u32; out.push(pos[v as usize]); } to[v as usize] })).collect();
    (out, quads, dropped)
}

/// The bones that hold each point, by how near their shapes are.
pub fn held(lumps: &[Lump], points: &[V3]) -> Vec<Vec<(u16, f32)>> {
    points.par_iter().map(|p| {
        let mut w: Vec<(u16, f32)> = Vec::new();
        let near = lumps.iter().filter(|l| !l.hollow).map(|l| l.form.far(*p)).fold(f32::MAX, f32::min);
        for l in lumps.iter().filter(|l| !l.hollow) {
            let x = (-(l.form.far(*p) - near) / (l.form.size() * 0.3).max(1e-4)).exp();
            if x > 0.01 {
                match w.iter_mut().find(|(b, _)| *b == l.bone) {
                    Some(e) => e.1 = e.1.max(x),
                    None => w.push((l.bone, x)),
                }
            }
        }
        w
    }).collect()
}

/// Weights evened out along a mesh, so no bone lets go all at once.
pub fn soften(m: &Mesh, w: Vec<Vec<(u16, f32)>>, steps: usize) -> Vec<Vec<(u16, f32)>> {
    soften_by(m, w, &vec![steps; m.vertices()])
}

/// The same, each point as many times as it is given.
pub fn soften_by(m: &Mesh, mut w: Vec<Vec<(u16, f32)>>, steps: &[usize]) -> Vec<Vec<(u16, f32)>> {
    let e = Edges::new(m);
    let mut near: Vec<Vec<u32>> = vec![Vec::new(); m.vertices()];
    for [a, b] in &e.verts {
        near[*a as usize].push(*b);
        near[*b as usize].push(*a);
    }
    for v in &mut w {
        let s: f32 = v.iter().map(|x| x.1).sum::<f32>().max(1e-9);
        v.iter_mut().for_each(|x| x.1 /= s);
    }
    for i in 0..steps.iter().copied().max().unwrap_or(0) {
        w = w.par_iter().zip(&near).zip(steps).map(|((own, n), steps)| {
            if n.is_empty() || i >= *steps {
                return own.clone();
            }
            let mut out: Vec<(u16, f32)> = own.iter().map(|(b, x)| (*b, x * 0.5)).collect();
            let k = 0.5 / n.len() as f32;
            for i in n {
                for (b, x) in &w[*i as usize] {
                    match out.iter_mut().find(|(c, _)| c == b) {
                        Some(e) => e.1 += x * k,
                        None => out.push((*b, x * k)),
                    }
                }
            }
            out
        }).collect();
    }
    w
}

/// Weights for a skin made with no thought of bones: each point held by the bones nearest it,
/// inside the skin, more by the nearer. `bones`: each with the lines it runs along.
pub fn auto(m: &Mesh, bones: &[(u16, Vec<[V3; 2]>)]) -> Vec<Vec<(u16, f32)>> {
    let t = m.triangulate();
    let tree = relay_mesh::bvh::Bvh::of(&t);
    let normal = super::smooth_normals(m);
    let w: Vec<Vec<(u16, f32)>> = m.positions.par_iter().zip(&normal).map(|(p, n)| {
        let mut d: Vec<(u16, f32, V3)> = bones.iter().map(|(b, lines)| {
            let (d, q) = lines.iter().map(|[a, c]| { let (d, t) = super::check::to_segment(*p, *a, *c); (d, lerp(*a, *c, t)) }).min_by(|x, y| x.0.total_cmp(&y.0)).unwrap_or((f32::MAX, *p));
            (*b, d, q)
        }).collect();
        d.sort_by(|a, b| a.1.total_cmp(&b.1).then(a.0.cmp(&b.0)));
        d.truncate(8);
        // Seen from inside the skin: nothing of it between the point and the bone.
        let from = sub(*p, mul(*n, 1e-3));
        let seen: Vec<bool> = d.iter().map(|(_, _, q)| {
            let l = len(sub(*q, from));
            l < 2e-3 || tree.ray(from, mul(sub(*q, from), 1. / l), l * 0.98).is_none()
        }).collect();
        let any = seen.contains(&true);
        let first = d.iter().zip(&seen).filter(|(_, s)| **s || !any).map(|(d, _)| d.1).fold(f32::MAX, f32::min).max(1e-4);
        d.iter().zip(&seen).filter(|(_, s)| **s || !any).map(|((b, d, _), _)| (*b, (-(d / first - 1.) * 3.5).exp())).filter(|(_, x)| *x > 0.005).collect()
    }).collect();
    soften(m, w, 4)
}

/// Weights read off another skin: each point takes those of the nearest place on it. `to` gives
/// a bone here for one there.
pub fn copied(points: &[V3], from: &super::Figure, to: &[Option<u16>]) -> Vec<Vec<(u16, f32)>> { copied_of(points, from, to, &|_| true) }

/// The same off that part of the skin which hangs most on the bones that `on` tells: a leg, and not the hand beside it.
pub fn copied_of(points: &[V3], from: &super::Figure, to: &[Option<u16>], on: &dyn Fn(usize) -> bool) -> Vec<Vec<(u16, f32)>> {
    let tris: Vec<[u32; 3]> = from.mesh.tris().collect();
    let tree = |t: &[[u32; 3]]| relay_mesh::bvh::Bvh::new(t.iter().map(|t| t.map(|v| from.mesh.positions[v as usize])).collect());
    let own: Vec<bool> = tris.iter().map(|t| t.iter().all(|v| on(from.skin[*v as usize][0].0 as usize))).collect();
    let part: Vec<[u32; 3]> = if own.contains(&false) { tris.iter().zip(&own).filter(|(_, o)| **o).map(|(t, _)| *t).collect() } else { Vec::new() };
    let (all, some) = (tree(&tris), (!part.is_empty()).then(|| tree(&part)));
    points.par_iter().map(|p| {
        let Some((_, q, t)) = all.nearest(*p, 1e6) else { return Vec::new() };
        let near = some.as_ref().filter(|_| !own[t as usize]).and_then(|s| s.nearest(*p, 1e6));
        let (q, v) = near.map_or((q, tris[t as usize]), |(_, q, t)| (q, part[t as usize]));
        let [a, b, c] = v.map(|v| from.mesh.positions[v as usize]);
        let whole = len(cross(sub(b, a), sub(c, a))).max(1e-12);
        let part = [len(cross(sub(b, q), sub(c, q))), len(cross(sub(c, q), sub(a, q))), len(cross(sub(a, q), sub(b, q)))].map(|x| x / whole);
        let mut w: Vec<(u16, f32)> = Vec::new();
        for (v, k) in v.iter().zip(part) {
            for (j, x) in from.skin[*v as usize].iter().filter(|(_, x)| *x > 0.) {
                if let Some(j) = to[*j as usize] {
                    match w.iter_mut().find(|(b, _)| *b == j) {
                        Some(e) => e.1 += x * k,
                        None => w.push((j, x * k)),
                    }
                }
            }
        }
        w
    }).collect()
}

/// So many faces, and four for each there was, are the most that cutting them finer makes.
const FULL: usize = 60_000;

/// The mesh with its tall faces cut across under `top`, till none of their sides rises more than `long`: what bends with
/// a boot's edge has to have a point near it. And for each point that is new, the two it was put between. It stops
/// before it has made far more faces than there were: [`FULL`].
pub fn finer(m: &Mesh, top: f32, long: f32) -> (Mesh, Vec<[u32; 2]>) {
    let mut m = m.triangulate();
    let mut between = Vec::new();
    let most = m.faces() * 4 + FULL;
    for _ in 0..6 {
        let at = |v: u32| m.positions[v as usize];
        let tall = |a: u32, b: u32| { let (a, b) = (at(a)[2], at(b)[2]); (a - b).abs() > long && a.min(b) < top };
        let mut new: std::collections::HashMap<[u32; 2], u32> = std::collections::HashMap::new();
        // Each new face by its corners: one of the old face's, or the middle of two.
        let mut faces: Vec<(u32, [[u32; 2]; 3])> = Vec::new();
        let was = between.len();
        for (t, v) in m.tris().enumerate() {
            let c = |i: usize| (t * 3 + i % 3) as u32;
            let one = |i: usize| [c(i), c(i)];
            let mid = |i: usize| [c(i), c(i + 1)];
            let cut: Vec<usize> = (0..3).filter(|i| tall(v[*i], v[(i + 1) % 3])).collect();
            for i in &cut {
                let (a, b) = (v[*i], v[(i + 1) % 3]);
                let n = (m.positions.len() + new.len()) as u32;
                new.entry([a.min(b), a.max(b)]).or_insert_with(|| { between.push([a.min(b), a.max(b)]); n });
            }
            let mut put = |f: [[u32; 2]; 3]| faces.push((t as u32, f));
            match cut[..] {
                [] => put([one(0), one(1), one(2)]),
                [i] => { put([one(i), mid(i), one(i + 2)]); put([mid(i), one(i + 1), one(i + 2)]) }
                [_, _] => {
                    // `i` is its side that is not cut.
                    let i = (0..3).find(|i| !cut.contains(i)).unwrap_or(0);
                    put([mid(i + 2), mid(i + 1), one(i + 2)]);
                    put([one(i), one(i + 1), mid(i + 1)]);
                    put([one(i), mid(i + 1), mid(i + 2)]);
                }
                _ => { for i in 0..3 { put([one(i), mid(i), mid(i + 2)]) } put([mid(0), mid(1), mid(2)]) }
            }
        }
        if between.len() == was { break }
        if faces.len() > most { between.truncate(was); break }
        let half = |a: V3, b: V3| mul(add(a, b), 0.5);
        let mut positions = m.positions.to_vec();
        positions.extend(between[was..].iter().map(|[a, b]| half(at(*a), at(*b))));
        let vert = |c: [u32; 2]| { let [a, b] = c.map(|c| m.corner_verts[c as usize]); if a == b { a } else { new[&[a.min(b), a.max(b)]] } };
        let mut out = Mesh::from_triangles(positions, &faces.iter().map(|(_, f)| f.map(vert)).collect::<Vec<_>>());
        for l in &m.layers {
            let pairs: Vec<[u32; 2]> = match l.domain {
                Domain::Point => (0..m.positions.len() as u32).map(|v| [v, v]).chain(between[was..].iter().copied()).collect(),
                Domain::Face => faces.iter().map(|(t, _)| [*t, *t]).collect(),
                Domain::Corner => faces.iter().flat_map(|(_, f)| *f).collect(),
            };
            let of = |p: &[u32; 2]| p.map(|i| i as usize);
            let data = match &l.data {
                Data::F32(x) => Data::F32(Arc::new(pairs.iter().map(of).map(|[a, b]| (x[a] + x[b]) / 2.).collect())),
                Data::V2(x) => Data::V2(Arc::new(pairs.iter().map(of).map(|[a, b]| [(x[a][0] + x[b][0]) / 2., (x[a][1] + x[b][1]) / 2.]).collect())),
                Data::V3(x) => Data::V3(Arc::new(pairs.iter().map(of).map(|[a, b]| if a == b { x[a] } else if l.name == "normal" { unit(add(x[a], x[b])) } else { half(x[a], x[b]) }).collect())),
                Data::Rgba8(x) => Data::Rgba8(Arc::new(pairs.iter().map(of).map(|[a, b]| std::array::from_fn(|i| ((x[a][i] as u16 + x[b][i] as u16) / 2) as u8)).collect())),
                Data::U32(x) => Data::U32(Arc::new(pairs.iter().map(of).map(|[a, _]| x[a]).collect())),
            };
            out.set_layer(&l.name, l.domain, data);
        }
        m = out;
    }
    (m, between)
}

/// The rows of the turn that takes the model's axes to those turned by `rot` degrees.
pub fn rows(rot: [f64; 3]) -> [V3; 3] {
    let q = super::math::euler(rot);
    [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]].map(|a| unit(super::math::turn(q, a)))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn faces_are_cut_finer_only_so_far() {
        let bar = Lump { form: Form::Bar { a: [0.; 3], b: [0., 0., 0.5], ra: 0.1, rb: 0.08 }, bone: 0, mat: 0, melt: 0.05, hollow: false };
        let m = grow(&[bar], 0.015, 0).unwrap().mesh;
        // Asked for sides of no length at all, which there is no end to.
        let (all, between) = finer(&m, 10., 0.);
        assert!(all.faces() > m.faces() && all.faces() <= m.triangulate().faces() * 4 + FULL, "{} of {}", all.faces(), m.faces());
        assert_eq!(all.vertices(), m.vertices() + between.len());
    }

    #[test]
    fn a_skin_is_whole_and_melts() {
        let bar = |a: V3, b: V3, bone| Lump { form: Form::Bar { a, b, ra: 0.1, rb: 0.08 }, bone, mat: 0, melt: 0.05, hollow: false };
        let mut l = vec![bar([0.; 3], [0., 0., 0.5], 0), bar([0., 0., 0.5], [0.4, 0., 0.7], 1)];
        let g = grow(&l, 0.015, 0).unwrap();
        let r = g.mesh.report();
        assert!(r.closed && r.shells == 1 && r.flipped_edges == 0 && r.inside_out_shells == 0 && r.volume > 0.02, "{r:?}");
        // On the surface where the form is alone.
        let far = g.mesh.positions.iter().filter(|p| p[2] < 0.2).map(|p| l[0].form.far(*p).abs()).fold(0., f32::max);
        assert!(far < 0.002, "{far}");
        let w = held(&l, &[[0.1, 0., 0.05], [0.4, 0., 0.79], [0.1, 0., 0.5]]);
        assert!(w[0].len() == 1 && w[1].iter().any(|x| x.0 == 1 && x.1 > 0.9) && w[2].len() == 2, "{w:?}");
        // A hollow takes away, and a small shape far off is there: somebody made it.
        l.push(Lump { form: Form::Egg { at: [0.1, 0., 0.2], r: [0.05; 3], turn: rows([0.; 3]) }, bone: 0, mat: u32::MAX, melt: 0.01, hollow: true });
        l.push(Lump { form: Form::Egg { at: [2., 0., 0.], r: [0.02; 3], turn: rows([0.; 3]) }, bone: 0, mat: 0, melt: 0., hollow: false });
        let h = grow(&l, 0.015, 1).unwrap();
        let two = h.mesh.report();
        assert!(h.dropped == 0 && h.lost.is_empty() && two.closed && two.shells == 2 && two.volume < r.volume, "{} {two:?}", h.dropped);
        // A crumb that a hollow leaves of a shape's end is no shape: it is left out.
        l.push(Lump { form: Form::Bar { a: [2., 0., 0.5], b: [2.4, 0., 0.5], ra: 0.03, rb: 0.03 }, bone: 0, mat: 0, melt: 0., hollow: false });
        l.push(Lump { form: Form::Egg { at: [2.37, 0., 0.5], r: [0.025, 0.08, 0.08], turn: rows([0.; 3]) }, bone: 0, mat: u32::MAX, melt: 0., hollow: true });
        let c = grow(&l, 0.015, 0).unwrap();
        assert!(c.dropped == 1 && c.mesh.report().shells == 3, "{} {:?}", c.dropped, c.mesh.report());
    }
}
