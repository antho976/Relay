//! Panels laid on a body: a piece of cloth, leather or metal inside an outline drawn on it by its
//! bones, raised by its thickness over whatever is worn there, with a rolled edge of its own
//! material. And cords: the same along a line. A panel bends as the skin under it does, which a
//! plate ([`super::plate`]) does not. Panels lie on each other in the order they are put on, so a
//! corset is three of them, each a little smaller.
//!
//! The outline is laid on what is there; how far each point of the body is from it, inside or out,
//! is a number, and the body's own surface is cut along the lines where that number is what an edge
//! needs: its foot, its crown, where it meets the panel. So an edge is as smooth as the outline is.

use super::crease::{edges_of, finer, near, Level};
use super::wear::Under;
use crate::recipe::PanelRecipe;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::collections::HashMap;
use std::sync::Arc;

/// Clothes over each other nearer than this are met one after the other on the way out.
const LAYERS: f32 = 0.022;

pub(super) struct Seg { pub a: V3, pub b: V3, n: V3, line: usize }

/// The first thing worn is looked for so far out: a padded suit is as thick as three fingers.
const THICK: f32 = 0.055;

/// The outermost of what is worn over a place of the body, on the way out: how far.
fn over(tree: &Bvh, p: V3, d: V3) -> Option<f32> {
    let (mut from, mut far) = (-0.004f32, None::<f32>);
    loop {
        let most = far.map_or(THICK, |f| LAYERS - (from - f));
        let Some(h) = tree.ray(add(p, mul(d, from)), d, most) else { return far };
        let [x, y, z] = tree.triangles()[h.tri as usize];
        from += h.t + 2e-5;
        if dot(cross(sub(y, x), sub(z, x)), d) > 0. { far = Some(from) }
    }
}

/// A line of the recipe on what is worn, in steps of 3 mm; `corners` stay as sharp as they are drawn.
/// It closes where it was drawn to end where it began; an outline also where its ends are within a finger's width.
pub(super) fn laid(line: &[([f64; 6], bool)], tree: &Bvh, which: usize, outline: bool, out: &mut Vec<Seg>) -> Result<(), String> {
    let at = |v: &[f64; 6]| -> (V3, V3) { ([v[0] as f32, v[1] as f32, v[2] as f32], unit([v[3] as f32, v[4] as f32, v[5] as f32])) };
    let (lo, hi) = tree.bounds();
    let most = len(sub(hi, lo));
    // From inside a body out: the last of the layers there.
    let meet = |o: V3, d: V3| -> Option<V3> {
        let first = tree.ray(o, d, most).or_else(|| tree.ray(add(o, [3e-4, 2e-4, 3e-4]), d, most))?;
        let p = add(o, mul(d, first.t));
        Some(add(p, mul(d, over(tree, p, d).unwrap_or(0.))))
    };
    let mut pts: Vec<(V3, V3, bool)> = Vec::new();
    for w in line.windows(2) {
        let ((a, da), (b, db)) = (at(&w[0].0), at(&w[1].0));
        let (Some(p), Some(q)) = (meet(a, da), meet(b, db)) else { continue };
        let leap = len(sub(b, a)) > crate::star_lines::LEAP as f32 && dot(da, db) < 0.995;
        let n = (len(sub(q, p)) / 0.003).ceil().clamp(1., 200.) as usize;
        for i in 0..n {
            let t = i as f32 / n as f32;
            let d = unit(lerp(da, db, t));
            // From one bone to another it goes straight, as near as the skin lets it.
            let from = if leap { sub(lerp(p, q, t), mul(d, 0.03)) } else { lerp(a, b, t) };
            if let Some(p) = meet(from, d) { pts.push((p, d, i == 0 && w[0].1)) }
        }
        if w[1].1 || std::ptr::eq(&w[1], &line[line.len() - 1]) { pts.push((q, db, w[1].1)) }
    }
    if pts.len() < 4 { return Err("its outline finds nothing to lie on: its places should be on the body, and the degrees after @ the way out to the skin".into()) }
    let ends = |k: usize| line[0].0[k] - line[line.len() - 1].0[k];
    // The way out counts as well: places round one bone all start from the same spot on it.
    let ring = (0..6).map(|k| ends(k) * ends(k)).sum::<f64>() < 1e-8 || (outline && len(sub(pts[0].0, pts[pts.len() - 1].0)) < 0.012);
    if ring && pts.len() > 8 { pts.pop(); }
    let n = pts.len();
    // The creases under it are not its own.
    for _ in 0..14 {
        let was = pts.clone();
        for i in 0..n {
            if was[i].2 || (!ring && (i == 0 || i == n - 1)) { continue }
            let (a, b) = (was[(i + n - 1) % n].0, was[(i + 1) % n].0);
            pts[i].0 = add(mul(was[i].0, 0.5), mul(add(a, b), 0.25));
        }
    }
    let last = if ring { n } else { n - 1 };
    out.extend((0..last).filter_map(|i| {
        let (p, q) = (&pts[i], &pts[(i + 1) % n]);
        // A leap is from one limb to another.
        let long = len(sub(q.0, p.0));
        (long > 1e-6 && long < 0.05).then(|| Seg { a: p.0, b: q.0, n: unit(add(p.1, q.1)), line: which })
    }));
    Ok(())
}

/// Every place of the body by the segments near it.
struct Lines { segs: Vec<Seg>, tree: Bvh }

impl Lines {
    fn new(segs: Vec<Seg>) -> Lines {
        Lines { tree: Bvh::new(segs.iter().map(|s| [s.a, s.b, s.b]).collect()), segs }
    }

    /// The nearest of them: how far along the surface, on which side (1 the left of its way, seen from outside, -1 the right; between them past an end), the way from it, and which line.
    fn near(&self, p: V3, n: V3, most: f32) -> Option<(f32, f32, V3, usize)> {
        let (_, _, t) = self.tree.nearest(p, most)?;
        let mut best: Option<(f32, f32, V3, usize)> = None;
        let mid = t as i64;
        let count = self.segs.len() as i64;
        // Of those that share its nearest point, the one it is most straight across from says which side it is on.
        for (i, k) in (mid - 3..=mid + 3).chain(0..count).enumerate() {
            // All of them only when the nearest look the other way: a thin thing's far side.
            if i == 7 && best.is_some() { break }
            let s = &self.segs[k.rem_euclid(count) as usize];
            if dot(s.n, n) < -0.2 { continue }
            let e = sub(s.b, s.a);
            let t = (dot(sub(p, s.a), e) / dot(e, e)).clamp(0., 1.);
            let q = add(s.a, mul(e, t));
            let away = sub(p, q);
            let flat = sub(away, mul(n, dot(away, n)));
            let far = len(flat);
            let side = dot(cross(s.n, unit(e)), sub(p, s.a));
            if best.is_none_or(|b| far < b.0 - 1e-5 || far < b.0 + 1e-5 && side.abs() > b.1.abs()) { best = Some((far, side, unit(flat), s.line)) }
        }
        best.filter(|b| b.0 <= most).map(|b| (b.0, (b.1 / b.0.max(1e-7)).clamp(-1., 1.), b.2, b.3))
    }
}

/// Cuts the triangles along the line where `s` is `c`. A point a hair off it goes onto it instead, by `aside` (where it goes
/// when its number is to grow by so much), or there would be slivers. `most`: only edges both of whose ends are nearer than that.
fn split(l: &mut Level, s: &mut Vec<f32>, done: &mut Vec<bool>, c: f32, step: f32, most: Option<f32>, aside: &dyn Fn(&Level, usize, f32) -> Option<V3>) {
    for i in 0..s.len() {
        if done[i] || (s[i] - c).abs() > step * 0.16 { continue }
        let Some(by) = aside(l, i, c - s[i]) else { continue };
        (l.base[i], l.at[i]) = (add(l.base[i], by), add(l.at[i], by));
        (s[i], done[i]) = (c, true);
    }
    let mut made: HashMap<(u32, u32), u32> = HashMap::new();
    let mut tris = Vec::with_capacity(l.tris.len() * 5 / 4);
    for t in std::mem::take(&mut l.tris) {
        let v = t.map(|v| s[v as usize]);
        let (up, low) = (v.map(|x| x > c + 1e-7), v.map(|x| x < c - 1e-7));
        if !(up.contains(&true) && low.contains(&true)) || most.is_some_and(|m| v.iter().any(|x| x.abs() > m)) { tris.push(t); continue }
        let (mut hi, mut lo) = (Vec::with_capacity(4), Vec::with_capacity(4));
        for k in 0..3 {
            let j = (k + 1) % 3;
            if !low[k] { hi.push(t[k]) }
            if !up[k] { lo.push(t[k]) }
            if up[k] && low[j] || low[k] && up[j] {
                let e = (t[k].min(t[j]), t[k].max(t[j]));
                let m = *made.entry(e).or_insert_with(|| {
                    let (a, b) = (e.0 as usize, e.1 as usize);
                    let x = (c - s[a]) / (s[b] - s[a]);
                    l.base.push(lerp(l.base[a], l.base[b], x));
                    l.at.push(lerp(l.at[a], l.at[b], x));
                    l.up.push(unit(lerp(l.up[a], l.up[b], x)));
                    s.push(c);
                    done.push(true);
                    l.base.len() as u32 - 1
                });
                hi.push(m);
                lo.push(m);
            }
        }
        for poly in [hi, lo] { (2..poly.len()).for_each(|k| tris.push([poly[0], poly[k - 1], poly[k]])) }
    }
    l.tris = tris;
}

/// How high its edge is `s` metres in from its outline.
fn profile(p: &PanelRecipe, s: f32) -> f32 {
    let (thick, rim) = (p.thick as f32, p.rim as f32);
    if rim > 0. && s <= rim {
        let x = (s / rim * 2. - 1.).clamp(-1., 1.);
        // A cord half sunk: round over the top, its inner foot on the panel.
        let bead = rim * 0.5 * (1. - x * x).sqrt();
        return if x < 0. { thick * 0.35 + bead } else { thick * (0.35 + 0.65 * x) + bead };
    }
    let round = (thick * 1.1).max(1e-4);
    let x = ((s - rim) / round).clamp(0., 1.);
    if rim > 0. { thick } else { thick * (0.3 + 0.7 * (1. - (1. - x) * (1. - x)).sqrt()) }
}

pub fn make(p: &PanelRecipe, u: &Under, worn: &[&Mesh], mat: u32, trim: u32) -> Result<Mesh, String> {
    let mut tris: Vec<[V3; 3]> = u.mesh.tris().map(|t| t.map(|v| u.mesh.positions[v as usize])).collect();
    // The outline is on the skin: on the creases of a suit it would wander with them.
    let bare = Bvh::new(tris.clone());
    let mut segs = Vec::new();
    for (k, l) in p.outline.iter().enumerate() { laid(l, &bare, k, p.along.is_none(), &mut segs)? }
    for m in worn { tris.extend(m.tris().map(|t| t.map(|v| m.positions[v as usize]))) }
    let tree = Bvh::new(tris);
    if segs.is_empty() { return Err("its outline finds nothing to lie on".into()) }
    // Ways out that look all round are of a line round a limb, with no inside.
    let out = segs.iter().fold(([0f32; 3], 0f32), |(s, l), g| { let k = len(sub(g.b, g.a)); (add(s, mul(g.n, k)), l + k) });
    if p.along.is_none() && p.outline.len() == 1 && len(out.0) < out.1 * 0.35 { return Err("its outline goes all the way round a limb: give two rings, f.ring(\"lowerarm_l:.6\") + f.ring(\"lowerarm_l:.9\"), for the band between them".into()) }
    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
    for s in &segs { for k in 0..3 { (lo[k], hi[k]) = (lo[k].min(s.a[k]), hi[k].max(s.a[k])) } }
    let mid = lerp(lo, hi, 0.5);
    let far = segs.iter().map(|s| len(sub(s.a, mid))).fold(0., f32::max) * if p.along.is_some() { 1. } else { 1.12 } + 0.05;
    let count = p.outline.len();
    let lines = Lines::new(segs);
    // ---- the skin round it, fine enough for its edge
    let normal = super::smooth_normals(u.mesh);
    let mut to = vec![u32::MAX; u.mesh.vertices()];
    let mut l = Level::default();
    for t in u.mesh.tris() {
        if t.iter().any(|v| len(sub(u.mesh.positions[*v as usize], mid)) > far) { continue }
        l.tris.push(t.map(|v| {
            if to[v as usize] == u32::MAX { to[v as usize] = l.base.len() as u32; l.base.push(u.mesh.positions[v as usize]); l.up.push(normal[v as usize]) }
            to[v as usize]
        }));
    }
    if l.tris.is_empty() { return Err("there is no skin inside its outline".into()) }
    l.at = l.base.clone();
    l.pos = l.base.clone();
    l.spare = vec![[0.; 6]; l.base.len()];
    let long = |l: &Level| l.tris.iter().map(|t| len(sub(l.base[t[1] as usize], l.base[t[0] as usize]))).sum::<f32>() / l.tris.len() as f32;
    let fine = (p.fine as f32).max(0.002);
    for _ in 0..3 {
        if long(&l) <= fine * 1.3 { break }
        l = finer(&l);
        // Only what is near enough to be of it is worth cutting further.
        if p.along.is_some() {
            let wide = p.along.unwrap_or(0.) as f32 + long(&l) * 2.5;
            let hot: Vec<bool> = l.base.iter().zip(&l.up).map(|(q, n)| lines.near(*q, *n, wide).is_some()).collect();
            l.tris.retain(|t| t.iter().any(|v| hot[*v as usize]));
        }
    }
    // The ways out evened: an edge stands off them.
    let step = long(&l);
    let round = near(l.base.len(), &l.tris);
    let even = |v: &mut Vec<V3>, n: usize| for _ in 0..n { *v = (0..v.len()).map(|i| unit(round.of(i).iter().fold(v[i], |s, j| add(s, v[*j as usize])))).collect() };
    even(&mut l.up, 4 + (24. * p.stiff.clamp(0., 1.)) as usize);
    // ---- how far in each point is
    let found: Vec<Option<(f32, f32, V3, usize)>> = { use rayon::prelude::*; l.base.par_iter().zip(&l.up).map(|(q, n)| lines.near(*q, *n, 10.)).collect() };
    let mut s: Vec<f32> = match p.along {
        Some(w) => found.iter().map(|f| f.map_or(-1., |f| w as f32 / 2. - f.0)).collect(),
        None => {
            // Two neighbours with the outline between them are on two sides of it; the rest are together.
            let n = l.base.len();
            let mut root: Vec<u32> = (0..n as u32).collect();
            fn top(r: &mut [u32], mut i: u32) -> u32 { while r[i as usize] != i { r[i as usize] = r[r[i as usize] as usize]; i = r[i as usize] } i }
            for i in 0..n { for j in round.of(i).iter().filter(|j| **j as usize > i) {
                let (a, b) = (found[i], found[*j as usize]);
                let parted = a.zip(b).is_some_and(|(a, b)| (a.1 < 0.) != (b.1 < 0.) && a.3 == b.3 && a.0 + b.0 < 2.6 * step.max(len(sub(l.base[i], l.base[*j as usize]))));
                if !parted { let (x, y) = (top(&mut root, i as u32), top(&mut root, *j)); root[x.max(y) as usize] = x.min(y) }
            } }
            let of: Vec<u32> = (0..n as u32).map(|i| top(&mut root, i)).collect();
            let mut size: HashMap<u32, (f32, Vec<bool>)> = HashMap::new();
            for t in &l.tris {
                let [a, b, c] = t.map(|v| l.base[v as usize]);
                size.entry(of[t[0] as usize]).or_insert_with(|| (0., vec![false; count])).0 += len(cross(sub(b, a), sub(c, a)));
            }
            for (i, f) in found.iter().enumerate() { if let (Some(f), Some(s)) = (f.filter(|f| f.0 < step * 1.5), size.get_mut(&of[i])) { s.1[f.3] = true } }
            // Inside is what lies along every one of its lines, and the smaller where two do.
            let mut may: Vec<(u32, f32)> = size.iter().filter(|(_, s)| s.1.iter().all(|x| *x) && s.0 > step * step * 4.).map(|(k, s)| (*k, s.0)).collect();
            may.sort_by(|a, b| a.1.total_cmp(&b.1).then(a.0.cmp(&b.0)));
            if may.len() < 2 && count == 1 { return Err("its outline does not close on the body: draw it round one place, on one side of a limb, or give two rings for a band all the way round".into()) }
            let Some((own, _)) = may.first().copied() else { return Err("its outlines do not go round one piece of the body between them".into()) };
            found.iter().enumerate().map(|(i, f)| f.map_or(-1., |f| if of[i] == own { f.0 } else { -f.0 }) - p.inset as f32).collect()
        }
    };
    if !s.iter().any(|x| *x > p.rim as f32 * 0.5) { return Err(format!("nothing is left of it: its rim is {} m wide and it is {} m in from its outline", p.rim, p.inset)) }
    // ---- cut along the lines its edge needs
    let rim = p.rim as f32;
    let mut cuts = vec![0f32];
    if rim > 0. { cuts.extend([0.12, 0.32, 0.5, 0.68, 0.88, 1.].map(|x| x * rim)) } else { let r = p.thick as f32 * 1.1; cuts.extend([0.12 * r, 0.42 * r, r]) }
    let whole = p.along.map(|w| w as f32 / 2.);
    if let Some(w) = whole { cuts.retain(|c| *c < w - 2e-4) }
    let place = |l: &Level, i: usize| lines.near(l.base[i], l.up[i], 1.);
    if let Some(w) = p.along {
        // Its middle first, or a cord thinner than a triangle would fall between two points.
        let near = step * 2.2;
        let mut t: Vec<f32> = (0..s.len()).map(|i| place(&l, i).map_or(near * 2., |f| if f.0 < near && f.1.abs() > 0.5 { f.0 * f.1.signum() } else { near * 2. })).collect();
        // Only between two that are on two sides of it.
        let mut done = vec![false; t.len()];
        split(&mut l, &mut t, &mut done, 0., step, Some(near), &|l, i, by| place(l, i).map(|f| mul(f.2, if f.1 * by < 0. { -by.abs() } else { by.abs() })));
        // The line that cuts them goes on past its ends; the cord does not.
        let half = w as f32 / 2.;
        s = (0..l.base.len()).map(|i| place(&l, i).map_or(-1., |f| if t[i] == 0. && f.0 < half * 0.4 { half } else { half - f.0 })).collect();
    }
    let mut done = vec![false; s.len()];
    if let Some(w) = whole { s.iter().zip(&mut done).for_each(|(s, d)| *d = *s >= w - 1e-6) }
    for c in cuts {
        // Further in is away from the outline for a panel's inside and toward the line for a cord's.
        let inset = p.inset as f32;
        let inner = s.clone();
        split(&mut l, &mut s, &mut done, c, step, None, &|l, i, by| place(l, i).map(|f| mul(f.2, if p.along.is_some() || inner[i] + inset <= 0. { -by } else { by })));
        if c == 0. { l.tris.retain(|t| t.iter().all(|v| s[*v as usize] > -1e-6)) }
    }
    // Only what is still used.
    let mut to = vec![u32::MAX; l.base.len()];
    let mut keep: Vec<u32> = Vec::new();
    l.tris.iter_mut().flatten().for_each(|v| { if to[*v as usize] == u32::MAX { to[*v as usize] = keep.len() as u32; keep.push(*v) } *v = to[*v as usize] });
    let (base, up, s): (Vec<V3>, Vec<V3>, Vec<f32>) = (keep.iter().map(|v| l.base[*v as usize]).collect(), keep.iter().map(|v| l.up[*v as usize]).collect(), keep.iter().map(|v| s[*v as usize]).collect());
    // ---- how high what is under it stands, spanned as something stiff spans it
    let skin: Vec<f32> = { use rayon::prelude::*; base.par_iter().zip(&up).map(|(q, d)| over(&tree, *q, *d).unwrap_or(0.)).collect() };
    let round = near(base.len(), &l.tris);
    // First the body's own hollows: a navel, a collar bone. Away from its edge the points spread evenly
    // too, or those that were down in one would stay crowded there.
    let loose: Vec<f32> = s.iter().map(|s| if p.along.is_some() { 0. } else { ((s - rim) / 0.012).clamp(0., 1.) * p.stiff.clamp(0., 1.) as f32 }).collect();
    let rounds = 4 + (90. * p.stiff.clamp(0., 1.) as f32) as usize;
    let mut flat = base.clone();
    for _ in 0..rounds { flat = (0..flat.len()).map(|i| { let r = round.of(i); let m = mul(r.iter().fold([0.; 3], |s, j| add(s, flat[*j as usize])), 1. / r.len().max(1) as f32); let d = sub(m, flat[i]); let out = mul(up[i], dot(d, up[i])); add(flat[i], mul(add(out, mul(sub(d, out), loose[i])), 0.5)) }).collect() }
    let skin: Vec<f32> = (0..base.len()).map(|i| skin[i] + dot(sub(base[i], flat[i]), up[i])).collect();
    let base = flat;
    let mut high = skin.clone();
    let mean = |v: &[f32], i: usize| { let r = round.of(i); r.iter().map(|j| v[*j as usize]).sum::<f32>() / r.len().max(1) as f32 };
    for _ in 0..(6. + 60. * p.stiff.clamp(0., 1.) as f32) as usize { high = (0..high.len()).map(|i| (0.5 * high[i] + 0.5 * mean(&high, i)).max(skin[i])).collect() }
    for _ in 0..5 { high = (0..high.len()).map(|i| 0.5 * high[i] + 0.5 * mean(&high, i)).collect() }
    let out = p.out as f32;
    let mut pos: Vec<V3> = (0..base.len()).map(|i| add(base[i], mul(up[i], high[i].max(skin[i] - 0.0015) + out + profile(p, s[i])))).collect();
    // ---- its foot, down into what it lies on
    let mut tris = l.tris;
    let n = tris.len();
    let mut foot: HashMap<u32, u32> = HashMap::new();
    for (a, b) in edges_of(&tris) {
        let [c, d] = [a, b].map(|v| *foot.entry(v).or_insert_with(|| { let i = v as usize; pos.push(add(base[i], mul(up[i], skin[i] - 0.0025))); pos.len() as u32 - 1 }));
        tris.extend([[b, a, c], [b, c, d]]);
    }
    let mats: Vec<u32> = tris.iter().enumerate().map(|(t, v)| if rim > 0. && (t >= n || v.iter().all(|v| s[*v as usize] <= rim + 1e-6)) { trim } else { mat }).collect();
    let mut m = Mesh::from_triangles(pos, &tris);
    let n = m.faces();
    for (name, data) in [("mat", Data::U32(Arc::new(mats))), ("wear", Data::F32(Arc::new(vec![0.; n]))), ("rand", Data::F32(Arc::new(vec![0.; n])))] { m.set_layer(name, Domain::Face, data) }
    Ok(m)
}
