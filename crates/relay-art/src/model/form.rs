//! Bodies given another form: pushed about by a cage, bent along a line, laid over another surface,
//! melted together; and what hard surfaces want, panels set in or raised, grooves and small parts.

use super::curve::{self, small};
use relay_mesh::math::D3 as D;
use super::place::{inside, patches, Side};
use super::Dice;
use crate::recipe::Shape;
use crate::sculpt::{grid::Grid, net::Net};
use crate::shapes::shape_mesh;
use crate::solid::Shop;
use manifold_rust::cross_section::CrossSection;
use manifold_rust::linalg::Vec2;
use manifold_rust::manifold::Manifold;
use manifold_rust::types::OpType;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::sync::Arc;

type Made = Result<Mesh, String>;

/// A mesh with points enough to bend: edges halved until none is longer than `most` by `far`, which says
/// how long one is that way; so a long bar bent along itself gets no more than rings.
fn supple(m: Mesh, most: f32, far: impl Fn(V3) -> f32 + Sync) -> Made {
    let most = most.max(1e-5);
    let mut t = m.weld(1e-6).triangulate();
    let own = t.clone();
    let mut p = t.positions.to_vec();
    let mut tris: Vec<[u32; 3]> = t.tris().collect();
    let mut uv: Vec<[[f32; 2]; 3]> = t.v2s("uv").map_or_else(|| vec![[[0.; 2]; 3]; tris.len()], |u| u.as_chunks::<3>().0.to_vec());
    let mut of: Vec<u32> = (0..tris.len() as u32).collect();
    for _ in 0..24 {
        let mut mid: std::collections::HashMap<(u32, u32), u32> = Default::default();
        let mut half = |a: u32, b: u32, p: &mut Vec<V3>| -> Option<u32> {
            let k = (a.min(b), a.max(b));
            if let Some(m) = mid.get(&k) { return Some(*m) }
            let (x, y) = (p[k.0 as usize], p[k.1 as usize]);
            if far(sub(x, y)) <= most { return None }
            p.push(mul(add(x, y), 0.5));
            mid.insert(k, p.len() as u32 - 1);
            Some(p.len() as u32 - 1)
        };
        let (mut nt, mut nu, mut no) = (Vec::with_capacity(tris.len() * 2), Vec::with_capacity(tris.len() * 2), Vec::with_capacity(tris.len() * 2));
        let mut cut = false;
        for ((v, u), o) in tris.iter().zip(&uv).zip(&of) {
            let m: [Option<u32>; 3] = std::array::from_fn(|k| half(v[k], v[(k + 1) % 3], &mut p));
            let um = |k: usize| { let (a, b) = (u[k], u[(k + 1) % 3]); [(a[0] + b[0]) / 2., (a[1] + b[1]) / 2.] };
            let mut put = |t: [u32; 3], u: [[f32; 2]; 3]| { nt.push(t); nu.push(u); no.push(*o) };
            match m {
                [None, None, None] => { put(*v, *u); continue }
                [Some(x), Some(y), Some(z)] => {
                    let (a, b, c) = (um(0), um(1), um(2));
                    put([v[0], x, z], [u[0], a, c]); put([x, v[1], y], [a, u[1], b]); put([z, y, v[2]], [c, b, u[2]]); put([x, y, z], [a, b, c]);
                }
                _ if m.iter().flatten().count() == 1 => {
                    let k = m.iter().position(Option::is_some).unwrap_or(0);
                    let (x, i, j) = (m[k].unwrap_or(0), (k + 1) % 3, (k + 2) % 3);
                    put([v[k], x, v[j]], [u[k], um(k), u[j]]); put([x, v[i], v[j]], [um(k), u[i], u[j]]);
                }
                _ => {
                    // Two halved, meeting at one corner: that corner off, and what is left across its shorter way.
                    let k = m.iter().position(Option::is_none).unwrap_or(0);
                    let (i, j) = ((k + 1) % 3, (k + 2) % 3);
                    let (x, y) = (m[i].unwrap_or(0), m[j].unwrap_or(0));
                    put([x, v[j], y], [um(i), u[j], um(j)]);
                    if len(sub(p[v[k] as usize], p[x as usize])) < len(sub(p[v[i] as usize], p[y as usize])) { put([v[k], v[i], x], [u[k], u[i], um(i)]); put([v[k], x, y], [u[k], um(i), um(j)]) } else { put([v[k], v[i], y], [u[k], u[i], um(j)]); put([v[i], x, y], [u[i], um(i), um(j)]) }
                }
            }
            cut = true;
        }
        (tris, uv, of) = (nt, nu, no);
        if tris.len() > 3_000_000 { return Err("bending it takes over three million triangles; give it a simpler shape".into()) }
        if !cut { break }
    }
    t = Mesh::from_triangles(p, &tris);
    t.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv.into_iter().flatten().collect())));
    for l in ["wear", "inner"] { if let Some(d) = own.layer(l) { t.set_layer(l, Domain::Face, d.data.gather(&of)) } }
    if crate::sculpt::net::marked(&own) { crate::sculpt::net::carry(&[&own], &mut t, 1e-3) }
    Ok(t)
}

fn size_of(m: &Mesh) -> f32 {
    m.bounds().map_or(0., |(lo, hi)| len(sub(hi, lo)))
}

// ------------------------------------------------------------------ cage

/// A cage of points round it, each pulled some way.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Lattice {
    pub of: Shape,
    pub n: [u32; 3],
    /// How far each is pulled, x first, then y, then z.
    pub push: Vec<V3>,
}

pub fn lattice(s: &Lattice, m: Mesh) -> Made {
    let (lo, hi) = m.bounds().ok_or("nothing to pull")?;
    let size = size_of(&m);
    // Metres taken for shares, or shares for metres: nothing is meant to be drawn out to twice its length.
    let pulled = (0..3).map(|k| s.push.iter().fold((f32::MAX, f32::MIN), |b, p| (b.0.min(p[k]), b.1.max(p[k])))).map(|b| b.1 - b.0).fold(0., f32::max);
    let long = (0..3).map(|k| hi[k] - lo[k]).fold(0., f32::max);
    if pulled > 2. * long {
        return Err(format!("lattice() pulls its points {pulled:.3} m apart, and what it pulls is {long:.3} m long: the x, y, z that fn is given run from 0 to 1 across it, and what it gives is in metres, so ({long:.2} * x, 0, 0) draws it out to twice its length"));
    }
    let mut m = supple(m, size / 30., len)?;
    let n = s.n.map(|n| n as isize);
    let at = |i: isize, j: isize, k: isize| s.push[((k * n[1] + j) * n[0] + i) as usize];
    let line = |x: f32, n: isize| -> ([isize; 4], [f32; 4]) {
        // Through every point smoothly, and straight on past the last.
        if n < 2 { return ([0; 4], [0., 1., 0., 0.]) }
        let x = x.clamp(0., 1.) * (n - 1) as f32;
        let i = (x.floor() as isize).min(n - 2);
        let t = x - i as f32;
        let mut w = [-0.5 * t + t * t - 0.5 * t * t * t, 1. - 2.5 * t * t + 1.5 * t * t * t, 0.5 * t + 2. * t * t - 1.5 * t * t * t, -0.5 * t * t + 0.5 * t * t * t];
        let mut q = [i - 1, i, i + 1, i + 2];
        if q[0] < 0 { (w[1], w[2], w[0], q[0]) = (w[1] + 2. * w[0], w[2] - w[0], 0., 0) }
        if q[3] >= n { (w[2], w[1], w[3], q[3]) = (w[2] + 2. * w[3], w[1] - w[3], 0., n - 1) }
        (q, w)
    };
    let p: Vec<V3> = m.positions.par_iter().map(|p| {
        let u: [([isize; 4], [f32; 4]); 3] = std::array::from_fn(|k| line((p[k] - lo[k]) / (hi[k] - lo[k]).max(1e-9), n[k]));
        let mut by = [0f32; 3];
        for c in 0..4 { for b in 0..4 { for a in 0..4 {
            let w = u[0].1[a] * u[1].1[b] * u[2].1[c];
            if w != 0. { by = add(by, mul(at(u[0].0[a], u[1].0[b], u[2].0[c]), w)) }
        } } }
        add(*p, by)
    }).collect();
    m.positions = Arc::new(p);
    Ok(m)
}

// ------------------------------------------------------------------ along a line

/// Bent so that what ran along an axis runs along a path.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Follow {
    pub of: Shape,
    pub path: Vec<D>,
    pub axis: u8,
    pub closed: bool,
    pub up: Option<D>,
    /// As long as the path is, whatever length it has.
    pub fit: bool,
}

pub fn follow(s: &Follow, m: Mesh) -> Made {
    let (lo, hi) = m.bounds().ok_or("nothing to bend")?;
    let a = s.axis as usize;
    let f = curve::frames(&s.path, s.closed, s.up);
    if f.len() < 2 { return Err("follow() needs a path of two points or more that differ".into()) }
    let whole = curve::length(&s.path, s.closed);
    let own = (hi[a] - lo[a]).max(1e-6);
    // A ring for every few degrees the path turns, and no fewer than show its shape.
    let bent: f64 = f.windows(2).map(|w| curve::inner(w[0].t, w[1].t).clamp(-1., 1.).acos().to_degrees()).sum();
    let most = own / (bent / 5.).clamp(1., 400.) as f32;
    let mut m = supple(m, most, |d| d[a].abs())?;
    if s.closed && s.fit {
        // Its two ends meet: what closed them is no longer outside.
        let near = own * 1e-5;
        let end = |v: u32, x: f32| (m.positions[v as usize][a] - x).abs() < near;
        m = m.select_faces(|f| !(m.face_verts(f).iter().all(|v| end(*v, lo[a])) || m.face_verts(f).iter().all(|v| end(*v, hi[a]))));
    }
    let by = if s.fit { whole / own as f64 } else { 1. };
    let n = f.len();
    let p: Vec<V3> = m.positions.par_iter().map(|p| {
        let run = (p[a] - lo[a]) as f64 * by;
        let (right, up) = match a { 0 => (-p[1], p[2]), 1 => (p[0], p[2]), _ => (-p[0], p[1]) };
        let run = if s.closed && run > whole * (1. - 1e-9) { (run - whole).max(0.) } else { run };
        let i = f.partition_point(|f| f.run <= run).clamp(1, if s.closed { n } else { n - 1 }) - 1;
        let (g, h) = (&f[i], &f[(i + 1) % n]);
        let end = if i + 1 == n { whole } else { h.run };
        let t = (run - g.run) / (end - g.run).max(1e-12);
        let k = t.clamp(0., 1.);
        let (x, y) = (curve::way(curve::between(g.x, h.x, k)), curve::way(curve::between(g.y, h.y, k)));
        // Past an end it goes straight on.
        let on = if t > 1. { curve::times(h.t, run - end) } else { [0.; 3] };
        small(curve::plus(curve::plus(curve::between(g.at, h.at, k), on), curve::plus(curve::times(x, right as f64), curve::times(y, up as f64))))
    }).collect();
    m.positions = Arc::new(p);
    Ok(m)
}

// ------------------------------------------------------------------ over a surface

/// Laid on another surface with its own thickness kept.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Wrap {
    pub of: Shape,
    pub on: Shape,
    /// The way it is laid, or none to go to what is nearest.
    pub way: Option<V3>,
    pub off: f64,
}

pub fn wrap(s: &Wrap, m: Mesh, on: &Mesh) -> Made {
    let most = size_of(on).min(size_of(&m)) / 32.;
    let way = s.way.map(unit);
    let mut m = supple(m, most, |d| match way { Some(w) => len(sub(d, mul(w, dot(d, w)))), None => len(d) })?;
    let on = on.weld(1e-6).triangulate();
    let n = crate::rig::smooth_normals(&on);
    let tree = Bvh::of(&on);
    let (lo, hi) = on.bounds().ok_or("wrap() has nothing to lie on")?;
    let far = len(sub(hi, lo)) + { let (a, b) = m.bounds().unwrap_or_default(); len(sub(b, a)) + len(sub(a, lo)) };
    // Which way the surface faces at a place on one of its triangles: over sharp edges, as the face does.
    let faces = |q: V3, t: u32| -> V3 {
        let v = on.face_verts(t as usize);
        let c = [0, 1, 2].map(|k| on.positions[v[k] as usize]);
        let w = crate::sculpt::net::shares(q, c);
        let flat = unit(cross(sub(c[1], c[0]), sub(c[2], c[0])));
        let soft = unit((0..3).fold([0.; 3], |s, k| add(s, mul(n[v[k] as usize], w[k]))));
        if dot(flat, soft) > 0.6 { soft } else { flat }
    };
    let off = s.off as f32;
    let p: Vec<V3> = match s.way {
        Some(way) => {
            let way = unit(way);
            let back = m.positions.iter().map(|p| -dot(*p, way)).fold(f32::MAX, f32::min);
            m.positions.par_iter().map(|p| {
                let h = -dot(*p, way) - back;
                let from = sub(*p, mul(way, far));
                let (q, t) = match tree.ray(from, way, far * 3.) {
                    Some(hit) => (add(from, mul(way, hit.t)), hit.tri),
                    // Off its side: what is nearest there.
                    None => { let h = tree.nearest(*p, f32::MAX).expect("a surface"); (h.1, h.2) }
                };
                add(q, mul(faces(q, t), off + h))
            }).collect()
        }
        None => {
            let own = Bvh::of(&m);
            // The middles of the triangles round each point.
            let mut mids: Vec<Vec<V3>> = vec![Vec::new(); m.vertices()];
            for t in m.tris() { let c = t.iter().fold([0f32; 3], |s, v| add(s, mul(m.positions[*v as usize], 1. / 3.))); t.iter().for_each(|v| mids[*v as usize].push(c)) }
            m.positions.par_iter().enumerate().map(|(i, p)| {
                let (d, q, t) = tree.nearest(*p, f32::MAX).expect("a surface");
                let way = sub(q, *p);
                // How thick it is here: the last of its own faces met on the way down, from a hair
                // within each side it is of, so that none is missed at a rim.
                let mut h = 0f32;
                if d > 1e-6 {
                    let w = mul(way, 1. / d);
                    for c in &mids[i] {
                        let o = add(*p, mul(sub(*c, *p), 0.03));
                        let mut from = 1e-3 * d;
                        while let Some(hit) = own.ray(add(o, mul(w, from)), w, d - from) { h = h.max(from + hit.t); from += hit.t + 1e-3 * d; }
                    }
                }
                add(q, mul(faces(q, t), off + h))
            }).collect()
        }
    };
    m.positions = Arc::new(p);
    Ok(m)
}

// ------------------------------------------------------------------ panels

/// Flat faces set in or raised within a margin.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Panel {
    pub of: Shape,
    pub side: Side,
    pub inset: f64,
    /// How far in; less than 0 stands out.
    pub deep: f64,
    pub bev: f64,
    pub within: Option<[[f64; 3]; 2]>,
}

/// Flat outlines as slabs from `z` up, `t` thick.
fn slabs(region: &CrossSection, t: f64, bev: f64, xf: &Xf, z: f64) -> Vec<Mesh> {
    region.decompose().iter().filter_map(|c| {
        let mut loops: Vec<Vec<[f64; 2]>> = c.to_polygons().iter().map(|l| l.iter().map(|p| [p.x, p.y]).collect()).collect();
        loops.sort_by(|a, b| relay_mesh::tri::signed_area2(b).total_cmp(&relay_mesh::tri::signed_area2(a)));
        if loops.is_empty() || loops[0].len() < 3 { return None }
        let outer = loops.remove(0);
        let mut m = shape_mesh(&Shape::Sheet { outer, holes: loops, t, bev, seg: 2 }, &Default::default()).ok()?;
        m.transform(&xf.then_after(&Xf::translate([0., 0., z])));
        Some(m)
    }).collect()
}

/// A mesh worked with others: "cut" or "join".
fn worked(m: &Mesh, with: &[Mesh], how: OpType) -> Made {
    let mut shop = Shop::default();
    let first = shop.body(m, false, "the solid")?;
    let tools = with.iter().map(|w| shop.body(w, how == OpType::Subtract, "a panel")).collect::<Result<Vec<_>, _>>()?;
    let tool = Manifold::batch_boolean(&tools, OpType::Add);
    let out = first.boolean(&tool, how);
    if out.is_empty() { return Err("nothing is left of it".into()) }
    shop.mesh(&out)
}

pub fn panel(s: &Panel, m: Mesh) -> Made {
    let (lo, hi) = m.bounds().ok_or("nothing to work on")?;
    let over = (len(sub(hi, lo)) * 1e-3).max(1e-5) as f64;
    let all = patches(&m, &s.side, s.within.as_ref());
    if all.is_empty() { return Err("no flat face looks to that side; `side` is a way such as \"top\" or (1, 0, 0), or \"sides\" or \"all\"".into()) }
    let tools: Vec<Mesh> = all.iter().flat_map(|p| {
        let region = if s.inset == 0. { p.region.clone() } else { p.region.offset_with_params(-s.inset, 2, 4., 0) };
        // An outline that is the face's own is cut a hair wide, so that no skin of it stays.
        if s.deep > 0. {
            let bev = s.bev.min(s.deep * 0.9);
            slabs(&if s.inset == 0. { region.offset_with_params(over, 2, 4., 0) } else { region }, s.deep + over + bev, bev, &p.xf, -s.deep)
        } else {
            let bev = s.bev.min(-s.deep * 0.9);
            slabs(&region, -s.deep + over + bev, bev, &p.xf, -over - bev)
        }
    }).collect();
    if tools.is_empty() { return Err(format!("its flat faces on that side are too small for a margin of {} m", s.inset)) }
    worked(&m, &tools, if s.deep > 0. { OpType::Subtract } else { OpType::Add })
}

// ------------------------------------------------------------------ grooves

/// Lines cut in all round where planes across an axis go through it.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Grooves {
    pub of: Shape,
    pub axis: u8,
    pub at: Vec<f64>,
    pub every: Option<f64>,
    pub w: f64,
    pub deep: f64,
}

pub fn grooves(s: &Grooves, m: Mesh) -> Made {
    let a = s.axis as usize;
    // Turned so that the axis is z: x takes y's place and so on round.
    let turn = |k: usize| Xf(std::array::from_fn(|r| std::array::from_fn(|c| if c < 3 && c == (r + k) % 3 { 1. } else { 0. })));
    let mut t = m;
    t.transform(&turn((a + 1) % 3));
    let (lo, hi) = t.bounds().ok_or("nothing to cut")?;
    let (lo, hi) = (lo[2] as f64, hi[2] as f64);
    let mut at = s.at.clone();
    if let Some(e) = s.every {
        let n = ((hi - lo) / e).round() as usize;
        if n > 2000 { return Err("grooves() would cut over 2,000; make `every` larger".into()) }
        // Evenly, none on either end.
        at.extend((1..n.max(1)).map(|i| lo + (hi - lo) * i as f64 / n as f64));
    }
    at.retain(|z| *z > lo + s.w * 0.5 && *z < hi - s.w * 0.5);
    if at.is_empty() {
        let asked = if s.at.is_empty() { format!("every={}", s.every.unwrap_or(0.)) } else { format!("at={:?}", s.at) };
        // `t` is turned: its x is the axis after `a`, its y the one after that.
        let (name, (l, h)) = (["x", "y", "z"][a], t.bounds().unwrap_or_default());
        let most = if h[0] - l[0] > h[1] - l[1] { 0 } else { 1 };
        let other = if h[most] - l[most] > (h[2] - l[2]) * 1.5 { format!("; it is longest along {0}: axis=\"{0}\"?", ["x", "y", "z"][(a + 1 + most) % 3]) } else { String::new() };
        return Err(format!("grooves({asked}, w={}) has no place within the solid, which goes from {lo:.3} to {hi:.3} m along {name}{other}", s.w));
    }
    let mut shop = Shop::default();
    let body = shop.body(&t, false, "the solid")?;
    let tools: Vec<Mesh> = at.iter().flat_map(|z| {
        let sec = body.slice(*z);
        let wide = sec.offset_with_params(s.deep + s.w * 4., 2, 3., 0);
        let ring = wide.difference(&sec.offset_with_params(-s.deep, 2, 3., 0));
        slabs(&ring, s.w, 0., &Xf::IDENTITY, z - s.w / 2.)
    }).collect();
    let mut o = worked(&t, &tools, OpType::Subtract)?;
    o.transform(&turn(2 - a));
    Ok(o)
}

// ------------------------------------------------------------------ small parts

/// Small parts set over flat faces: plates, vents, ports and pipes that look as if they did something.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Greeble {
    pub on: Shape,
    pub side: Side,
    pub size: f64,
    pub high: f64,
    pub inset: f64,
    pub share: f64,
    pub seed: u64,
    pub within: Option<[[f64; 3]; 2]>,
}

pub fn greeble(s: &Greeble, on: &Mesh) -> Made {
    let mut dice = Dice::new(s.seed, 0x9EB);
    let mut out: Vec<Mesh> = Vec::new();
    let make = |sh: Shape| shape_mesh(&sh, &Default::default()).expect("a plain shape");
    for p in patches(on, &s.side, s.within.as_ref()) {
        let region = p.region.offset_with_params(-s.inset, 2, 4., 0);
        if region.is_empty() { continue }
        let polys = region.to_polygons();
        let b = region.bounds();
        if (b.max.x - b.min.x) * (b.max.y - b.min.y) / (s.size * s.size) > 20_000. { return Err("greeble() would set over 20,000 parts; make `size` larger".into()) }
        // The face halved again and again, not always in the middle.
        let mut todo = vec![[b.min.x, b.min.y, b.max.x, b.max.y]];
        while let Some([x0, y0, x1, y1]) = todo.pop() {
            let (w, h) = (x1 - x0, y1 - y0);
            if w.max(h) > s.size * 1.6 || (w.max(h) > s.size * 0.8 && dice.next() < 0.45) {
                let t = dice.from(0.32, 0.68);
                if w > h { todo.push([x0, y0, x0 + w * t, y1]); todo.push([x0 + w * t, y0, x1, y1]) } else { todo.push([x0, y0, x1, y0 + h * t]); todo.push([x0, y0 + h * t, x1, y1]) }
                continue;
            }
            let gap = s.size * 0.05;
            let (w, h) = (w - 2. * gap, h - 2. * gap);
            let (cx, cy) = ((x0 + x1) / 2., (y0 + y1) / 2.);
            if w < s.size * 0.12 || h < s.size * 0.12 || dice.next() > s.share { continue }
            if [(-1., -1.), (1., -1.), (1., 1.), (-1., 1.), (0., 0.)].iter().any(|(a, b)| !inside(&polys, cx + a * w / 2., cy + b * h / 2., 1e-7)) { continue }
            let high = s.high * dice.from(0.25, 1.);
            let sunk = s.high * 0.1;
            let bev = (w.min(h) * 0.06).min(high * 0.4);
            let mut put = |mut m: Mesh, x: f64, y: f64, z: f64, turn: f64| { m.transform(&p.xf.then_after(&Xf::translate([cx + x, cy + y, z])).then_after(&Xf::rotate(2, turn))); out.push(m) };
            let slab = |w: f64, h: f64, t: f64, bev: f64| make(Shape::Box { size: [w, h, t], bev: bev.min(t * 0.45).min(w.min(h) * 0.45), seg: 2 });
            // Longer than wide lies along x.
            let (l, n, turn) = if w >= h { (w, h, 0.) } else { (h, w, 90.) };
            let on = |x: f64, y: f64| if turn == 0. { (x, y) } else { (-y, x) };
            match dice.below(7) {
                0 | 1 => put(slab(l, n, high + sunk, bev), 0., 0., (high - sunk) / 2., turn),
                2 => {
                    put(slab(l, n, high * 0.55 + sunk, bev), 0., 0., (high * 0.55 - sunk) / 2., turn);
                    let (x, y) = on(l * dice.from(-0.12, 0.12), 0.);
                    put(slab(l * dice.from(0.4, 0.66), n * 0.62, high * 0.5, bev), x, y, high * 0.75, turn);
                }
                3 => {
                    // A frame with slats in it.
                    let t = n * 0.1;
                    for (x, y, a, b) in [(0., n / 2. - t / 2., l, t), (0., -n / 2. + t / 2., l, t), (l / 2. - t / 2., 0., t, n - 2. * t), (-l / 2. + t / 2., 0., t, n - 2. * t)] { let (x, y) = on(x, y); put(slab(a, b, high + sunk, bev), x, y, (high - sunk) / 2., turn) }
                    let k = ((l - 2. * t) / (n * 0.16)).round().clamp(2., 24.) as usize;
                    for i in 0..k { let (x, y) = on(-l / 2. + t + (l - 2. * t) * (i as f64 + 0.5) / k as f64, 0.); let mut m = slab(n * 0.03, n - 2. * t, high * 0.95, 0.); m.transform(&Xf::rotate(1, 24.)); put(m, x, y, high * 0.42, turn) }
                }
                4 => {
                    let r = n * 0.46;
                    let prof = vec![[0., -sunk], [r, -sunk], [r, high * 0.5], [r * 0.93, high * 0.58], [r * 0.7, high * 0.58], [r * 0.7, high * 0.34], [r * 0.5, high * 0.34], [r * 0.46, high * 0.8], [0., high * 0.86]];
                    let k = ((l / (n * 1.02)).floor() as usize).max(1);
                    for i in 0..k { let (x, y) = on((i as f64 - (k - 1) as f64 / 2.) * l / k as f64, 0.); put(make(Shape::Lathe { prof: prof.clone(), seg: 20, rim: Vec::new(), inside: false }), x, y, 0., turn) }
                }
                5 => {
                    // Pipes side by side, with a clamp across.
                    let k = ((n / (s.high * 0.8)).round() as usize).clamp(2, 5);
                    let r = (n / k as f64 * 0.36).min(high.max(s.high * 0.5) * 0.5);
                    for i in 0..k { let y = -n / 2. + n * (i as f64 + 0.5) / k as f64; let m = make(Shape::Tube { pts: [(-l / 2., -r), (-l / 2., r * 0.9), (-l / 2. + r * 0.4, r * 1.2), (l / 2. - r * 0.4, r * 1.2), (l / 2., r * 0.9), (l / 2., -r)].map(|(x, z)| [x, y, z]).to_vec(), radii: vec![r; 6], seg: 10, cap: true, closed: false }); put(m, 0., 0., 0., turn) }
                    for x in [-0.28, 0.28] { let (x, y) = on(l * x, 0.); put(slab(r * 1.1, n * 0.96, r * 2.5 + sunk, r * 0.2), x, y, (r * 2.5 - sunk) / 2., turn) }
                }
                _ => {
                    let c = n * 0.3;
                    let outer = vec![[-l / 2. + c, -n / 2.], [l / 2., -n / 2.], [l / 2., n / 2. - c], [l / 2. - c, n / 2.], [-l / 2., n / 2.], [-l / 2., -n / 2. + c]];
                    put(make(Shape::Sheet { outer, holes: Vec::new(), t: high * 0.7 + sunk, bev, seg: 2 }), 0., 0., -sunk, turn);
                }
            }
        }
    }
    if out.is_empty() { return Err("greeble() found no flat face on that side large enough for `size`".into()) }
    Ok(crate::build::join(&out.iter().map(with_uv).collect::<Vec<_>>().iter().collect::<Vec<_>>()))
}

fn with_uv(m: &Mesh) -> Mesh {
    let mut m = m.clone();
    let n = m.corners();
    m.layers.retain(|l| l.name == "wear");
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; n])));
    m
}

// ------------------------------------------------------------------ melted

/// Bodies made one skin on a grid: melted together, grown, shrunk or only made whole.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Fuse {
    pub of: Vec<Shape>,
    /// How wide the melt between two is.
    pub r: f64,
    /// How far out it grows; less than 0 it shrinks.
    pub grow: f64,
    pub cell: Option<f64>,
    pub tris: Option<u32>,
}

/// A skin found on a grid pulled back to the edges it was made of: each point goes where the planes
/// of the true faces about it meet. Where two are melted together within `r` it stays.
fn keened(net: &mut Net, of: &[Net], cell: f32, grow: f32, r: f32) {
    let trees: Vec<Bvh> = of.iter().map(|n| Bvh::new(n.tris.iter().map(|t| t.map(|v| n.p[v as usize])).collect())).collect();
    let mut ring: Vec<Vec<u32>> = vec![Vec::new(); net.p.len()];
    for t in &net.tris { for k in 0..3 { ring[t[k] as usize].push(t[(k + 1) % 3]) } }
    // What each point lies on, and which way that looks.
    let met: Vec<Option<(V3, V3)>> = net.p.par_iter().map(|p| {
        if r > 0. && trees.iter().filter(|b| b.nearest(*p, r).is_some()).count() > 1 { return None }
        let (_, q, t, tree) = trees.iter().filter_map(|b| b.nearest(*p, cell * 2. + grow.abs()).map(|h| (h.0, h.1, h.2, b))).min_by(|a, b| a.0.total_cmp(&b.0))?;
        let c = tree.triangles()[t as usize];
        let n = unit(cross(sub(c[1], c[0]), sub(c[2], c[0])));
        Some((add(q, mul(n, grow)), n))
    }).collect();
    let p: Vec<V3> = net.p.par_iter().enumerate().map(|(i, p)| {
        let near: Vec<(V3, V3)> = ring[i].iter().chain([&(i as u32)]).filter_map(|j| met[*j as usize]).collect();
        if near.len() < 3 { return *p }
        // The planes' meeting by steps, from where it is.
        let mut x = *p;
        for _ in 0..12 { for (q, n) in &near { x = sub(x, mul(*n, dot(sub(x, *q), *n) * 0.8)) } }
        if len(sub(x, *p)) < cell * 1.2 { x } else { *p }
    }).collect();
    net.p = p;
}

/// An outline's gentle turns in finer steps, its corners as they are.
fn rounded(p: &[[f64; 2]]) -> Vec<[f64; 2]> {
    let n = p.len();
    let way = |i: usize| { let d = [p[i + 1][0] - p[i][0], p[i + 1][1] - p[i][1]]; let l = d[0].hypot(d[1]).max(1e-12); [d[0] / l, d[1] / l] };
    let soft: Vec<bool> = (0..n).map(|i| i > 0 && i + 1 < n && { let (a, b) = (way(i - 1), way(i)); a[0] * b[0] + a[1] * b[1] > 0.7 }).collect();
    let mut out = Vec::new();
    for i in 0..n {
        out.push(p[i]);
        if i + 1 == n || !(soft[i] || soft[i + 1]) { continue }
        // Past an end the line goes on as it bends there.
        let on = |a: usize, b: usize, c: usize| -> [f64; 2] { std::array::from_fn(|k| p[a][k] + (p[a][k] - p[b][k]) - 0.5 * (p[a][k] - 2. * p[b][k] + p[c][k])) };
        let a = if soft[i] { p[i - 1] } else { on(i, i + 1, i + 2) };
        let d = if soft[i + 1] { p[i + 2] } else { on(i + 1, i, i - 1) };
        for s in 1..6 {
            let t = s as f64 / 6.;
            out.push(std::array::from_fn(|k| { let (b, c) = (p[i][k], p[i + 1][k]); b + 0.5 * t * (c - a[k] + t * (2. * a[k] - 5. * b + 4. * c - d[k] + t * (3. * (b - c) + d[k] - a[k]))) }));
        }
    }
    out.iter_mut().for_each(|p| p[0] = p[0].max(0.));
    out
}

/// Turned in more steps than it was: what melts should not show the sides it had.
pub fn rounder(s: &Shape) -> Shape {
    let up = |n: u32| n.max(96);
    match s {
        Shape::Lathe { prof, seg, rim, inside } if *seg >= 12 => Shape::Lathe { prof: rounded(prof), seg: up(*seg), rim: rim.clone(), inside: *inside },
        Shape::Tube { pts, radii, seg, cap, closed } if *seg >= 8 => Shape::Tube { pts: pts.clone(), radii: radii.clone(), seg: (*seg).max(32), cap: *cap, closed: *closed },
        Shape::Solid(b) => match b.as_ref() {
            crate::recipe::Solid::Moved { of, xf } => Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: rounder(of), xf: *xf })),
            _ => s.clone(),
        },
        _ => s.clone(),
    }
}

pub fn fuse(s: &Fuse, of: &[Mesh]) -> Made {
    let nets: Vec<Net> = of.iter().map(Net::of).collect();
    for n in &nets { n.closed().map_err(|p| format!("a solid is not closed (an open edge at {p:.3?}); mend() closes it, or thicken() a sheet"))?; }
    let (lo, hi) = nets.iter().map(Net::bounds).fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), (a, b)| (std::array::from_fn(|k| l[k].min(a[k])), std::array::from_fn(|k| h[k].max(b[k]))));
    let size = len(sub(hi, lo));
    let (r, grow) = (s.r as f32, s.grow as f32);
    let pad = [grow.max(0.) + r * 0.3; 3];
    let least = |x: f32| if x > 0. { x / 5. } else { f32::MAX };
    // Fine enough for the melt to be round, and no finer than its size asks.
    let cell = s.cell.map_or((size / 150.).min(least(r)).min(least(grow.abs()) * 1.6).max(size / 420.), |c| c as f32);
    let cell = crate::sculpt::grid::cell_for(lo, hi, pad, cell);
    let band = r.max(grow.abs()) + cell * 4.;
    let pad = pad.map(|p| p + cell * 3.5);
    let from: V3 = std::array::from_fn(|k| lo[k] - pad[k] - cell * [0.137, 0.211, 0.173][k]);
    let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] + pad[k] - from[k]) / cell).ceil() as usize + 1);
    let mut g = Grid::laid(&nets[0], cell, from, n, band)?;
    for m in &nets[1..] {
        let o = Grid::laid(m, cell, from, n, band)?;
        g.d.par_iter_mut().zip(&o.d).for_each(|(a, b)| *a = if r > 0. { crate::sculpt::grid::melt(*a, *b, r) } else { a.min(*b) });
    }
    if grow != 0. { g.d.par_iter_mut().for_each(|d| *d -= grow) }
    let mut net = g.net(false);
    if net.tris.is_empty() { return Err("nothing is left of it".into()) }
    let edged = r == 0. && grow <= 0.;
    if !edged {
        // Onto the skin itself, where the net only came near it.
        net.p.par_iter_mut().for_each(|p| for _ in 0..2 {
            let way: V3 = std::array::from_fn(|k| { let (mut a, mut b) = (*p, *p); a[k] -= cell * 0.5; b[k] += cell * 0.5; (g.value(b) - g.value(a)) / cell });
            let by = g.value(*p) / dot(way, way).max(0.3);
            if by.abs() < cell * 0.6 { *p = sub(*p, mul(way, by)) }
        });
    }
    if grow <= 0. { keened(&mut net, &nets, cell, grow, r) }
    let m = net.mesh();
    let most = s.tris.map_or(40_000, |t| t as usize).min(m.faces());
    let mut o = crate::solid::fewer(&m, s.tris.map_or(12, |_| most), if s.tris.is_some() { 0. } else { cell * 0.06 })?;
    if !edged {
        // Shaded as the skin it was thinned from, but at the corners it kept.
        let ways: Vec<V3> = o.positions.par_iter().map(|p| unit(std::array::from_fn(|k| { let (mut a, mut b) = (*p, *p); a[k] -= cell; b[k] += cell; g.value(b) - g.value(a) }))).collect();
        let soft = (0..o.faces()).map(|f| { let n = o.face_normal(f); if (0..3).all(|k| dot(n, ways[o.corner_verts[f * 3 + k] as usize]) > 0.88) { 1. } else { 0. } }).collect();
        o.set_layer("normal", Domain::Point, Data::V3(Arc::new(ways)));
        o.set_layer("soft", Domain::Face, Data::F32(Arc::new(soft)));
    }
    let n = o.faces();
    if o.v2s("uv").is_none() { let c = o.corners(); o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; c]))) }
    if o.f32s("wear").is_none() { o.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; n]))) }
    Ok(o)
}

/// A flat outline's teeth, for a gear: `n` of them, module `m`, by the involute of a 20 degree gear.
pub fn gear(n: u32, m: f64, inside: bool) -> Vec<[f64; 2]> {
    let n = n.max(4) as f64;
    let (pitch, a) = (n * m / 2., 20f64.to_radians());
    let base = pitch * a.cos();
    let (top, foot) = if inside { (pitch + 1.2 * m, pitch - m) } else { (pitch + m, pitch - 1.25 * m) };
    let inv = |r: f64| { let c = (base / r).clamp(-1., 1.).acos(); c.tan() - c };
    let half = std::f64::consts::FRAC_PI_2 / n + inv(pitch);
    let start = foot.max(base);
    let mut out = Vec::new();
    for t in 0..n as usize {
        let mid = std::f64::consts::TAU * t as f64 / n;
        let mut one: Vec<(f64, f64)> = Vec::new();
        if foot < base { one.push((foot, half * 1.02)) }
        for i in 0..=5 { let r = start + (top - start) * i as f64 / 5.; one.push((r, (half - inv(r)).max(0.12 / n))) }
        out.extend(one.iter().map(|(r, w)| (*r, mid - w)).chain(one.iter().rev().map(|(r, w)| (*r, mid + w))).map(|(r, a)| [r * a.cos(), r * a.sin()]));
    }
    out
}

/// Holes in rows over a rectangle: "hex", "square", "round", "diamond" or "slots".
pub fn holes(how: &str, w: f64, h: f64, cell: f64, wall: f64, rim: f64) -> Vec<Vec<[f64; 2]>> {
    let ring = |cx: f64, cy: f64, r: f64, n: usize, a0: f64| -> Vec<[f64; 2]> { (0..n).map(|i| { let a = (a0 + 360. * i as f64 / n as f64).to_radians(); [cx + r * a.cos(), cy + r * a.sin()] }).collect() };
    let mut out = Vec::new();
    let (iw, ih) = (w / 2. - rim, h / 2. - rim);
    let fits = |p: &[[f64; 2]]| p.iter().all(|q| q[0].abs() <= iw + 1e-9 && q[1].abs() <= ih + 1e-9);
    match how {
        "hex" | "round" => {
            let (dx, dy) = (cell, cell * 0.866_025_4);
            let r = if how == "hex" { (cell - wall) / 2. / 0.866_025_4 } else { (cell - wall) / 2. };
            let (nx, ny) = ((iw / dx).ceil() as i64 + 1, (ih / dy).ceil() as i64 + 1);
            for j in -ny..=ny { for i in -nx..=nx {
                let p = ring((i as f64 + if j.rem_euclid(2) == 1 { 0.5 } else { 0. }) * dx, j as f64 * dy, r, if how == "hex" { 6 } else { 16 }, if how == "hex" { 30. } else { 0. });
                if fits(&p) { out.push(p) }
            } }
        }
        "slots" => {
            let n = ((2. * ih + wall) / cell).floor().max(1.) as i64;
            let t = (cell - wall) / 2.;
            for j in 0..n {
                let y = (j as f64 - (n - 1) as f64 / 2.) * cell;
                let mut p: Vec<[f64; 2]> = (0..=6).map(|i| { let a = (-90. + 30. * i as f64).to_radians(); [iw - t + t * a.cos(), y + t * a.sin()] }).collect();
                p.extend((0..=6).map(|i| { let a = (90. + 30. * i as f64).to_radians(); [-iw + t + t * a.cos(), y + t * a.sin()] }));
                out.push(p);
            }
        }
        _ => {
            // Squares along the sides, or on their points.
            let (n, a0, r, step) = if how == "diamond" { (4, 0., (cell - wall) / 2. * std::f64::consts::SQRT_2, cell * std::f64::consts::SQRT_2) } else { (4, 45., (cell - wall) / 2. * std::f64::consts::SQRT_2, cell) };
            if how == "diamond" {
                let (nx, ny) = ((iw / step).ceil() as i64 * 2 + 2, (ih / step).ceil() as i64 * 2 + 2);
                for j in -ny..=ny { for i in -nx..=nx { if (i + j).rem_euclid(2) == 0 { let p = ring(i as f64 * step / 2., j as f64 * step / 2., r, n, a0); if fits(&p) { out.push(p) } } } }
            } else {
                let (nx, ny) = (((2. * iw + wall) / step).floor().max(1.) as i64, ((2. * ih + wall) / step).floor().max(1.) as i64);
                for j in 0..ny { for i in 0..nx { out.push(ring((i as f64 - (nx - 1) as f64 / 2.) * step, (j as f64 - (ny - 1) as f64 / 2.) * step, r, n, a0)) } }
            }
        }
    }
    out
}

/// Two outlines as one, less some others: flat shapes drawn from parts.
pub fn flat(add_: &[Vec<[f64; 2]>]) -> Vec<Vec<[f64; 2]>> {
    CrossSection::new(add_.iter().map(|l| l.iter().map(|p| Vec2::new(p[0], p[1])).collect()).collect()).to_polygons().iter().map(|l| l.iter().map(|p| [p.x, p.y]).collect()).collect()
}
