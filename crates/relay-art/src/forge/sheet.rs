//! A piece of sheet metal as a smith leaves it: a patch of any surface with thickness, its edge rolled,
//! roped or filed, holes pierced clean through it, rivets where they are asked for. Armour
//! ([`crate::rig::plate`]) and helmets ([`super::helm`]) are made of these.

use crate::ornament::STRIP;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};
use std::sync::Arc;

/// Which lame each point of a plate is of, from 1.
pub const HANG: &str = "mark:lame";
/// 1 where a thing was beaten to its shape: steel shows the hammer there.
pub const BEATEN: &str = "mark:beaten";

/// How a place on a sheet is said: across from -1 to 1, down from 0 to 1.
pub type At = [f32; 2];

/// What a rivet's head is.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Head {
    Dome,
    /// Domed on a washer of six petals.
    Rose,
    Flat,
}

/// One sheet to be made. `surface` gives a place on its outer side and how far along its line that is.
pub struct Sheet<'a> {
    pub surface: &'a (dyn Fn(f32, f32) -> (V3, f32) + Sync),
    /// Where its columns and its rows of points are, both rising.
    pub across: Vec<f32>,
    pub down: Vec<f32>,
    /// Loops of places cut out of it.
    pub holes: Vec<Vec<At>>,
    /// The middle and the pole of the ball it is on; and whether it goes so far round it that its
    /// ornament is laid in two halves.
    pub ball: Option<(V3, V3)>,
    pub two: bool,
    /// Its rows run the other way round what it stands round.
    pub turn: bool,
    /// All of its first row is one point.
    pub pole: bool,
    /// Whether its upper and lower edges are the plate's own, and how much of it lies under the one above.
    pub ends: [bool; 2],
    pub lap: f32,
    pub thick: f32,
    /// The radius its edge is rolled to, and what an edge between lames has; 0 is filed round.
    pub roll: f32,
    pub inner: f32,
    /// How deep the twist of a roped edge is, a share of its radius.
    pub roped: f32,
    /// Which lame of its plate it is, from 1.
    pub number: f32,
    pub mat: u32,
    pub trim: u32,
    /// What its rolled edge is of.
    pub edge: u32,
    pub rivets: Vec<(At, f32, Head)>,
    /// For a game: its edge a plain bead, its rivets of few sides, and every point faces as the whole make of it does there ([`super::light`]).
    pub plain: bool,
    /// Its pictures are laid out by this make of it, not by a lighter one.
    pub shown: bool,
    /// How it looks at each of its points in the make it is thinned from; empty for that one.
    pub ways: Vec<V3>,
}

/// What came of one.
pub struct Worked {
    pub mesh: Mesh,
    /// The outer side alone, which later plates lie over.
    pub outer: Vec<[V3; 3]>,
}

/// Places along a length, no two farther apart than `fine`, with one at each of `marks` (metres).
pub fn steps(long: f32, fine: f32, marks: &[f32]) -> Vec<f32> {
    let mut at: Vec<f32> = marks.iter().copied().filter(|m| *m > long * 0.004 && *m < long * 0.996).chain([0., long]).collect();
    at.sort_by(f32::total_cmp);
    at.dedup_by(|a, b| (*a - *b).abs() < 0.0004);
    let mut out = Vec::new();
    for w in at.windows(2) {
        let n = ((w[1] - w[0]) / fine).ceil().max(1.) as usize;
        out.extend((0..n).map(|i| (w[0] + (w[1] - w[0]) * i as f32 / n as f32) / long));
    }
    out.push(1.);
    out
}

/// A round hole: its middle, and its radii in shares across and down.
pub fn round(at: At, a: f32, b: f32, n: usize) -> Vec<At> {
    (0..n).map(|i| { let (s, c) = ((i as f32 + 0.5) / n as f32 * std::f32::consts::TAU).sin_cos(); [at[0] + c * a, at[1] + s * b] }).collect()
}

/// A slot with round ends, from one place to another: `a` and `b` its half width in shares across and down.
pub fn slot(from: At, to: At, a: f32, b: f32, n: usize) -> Vec<At> {
    let way = { let d = [(to[0] - from[0]) / a, (to[1] - from[1]) / b]; d[1].atan2(d[0]) };
    let half = |at: At, turn: f32| (0..=n).map(move |i| { let (s, c) = (way + turn + (i as f32 / n as f32 - 0.5) * std::f32::consts::PI).sin_cos(); [at[0] + c * a, at[1] + s * b] });
    half(to, 0.).chain(half(from, std::f32::consts::PI)).collect()
}

/// Where two outlines cross, or one lies in the other.
fn met(a: &[At], b: &[At]) -> Option<At> {
    let side = |a: At, b: At, p: At| (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]);
    let edge = |l: &[At], i: usize| [l[i], l[(i + 1) % l.len()]];
    let cross = |[p, q]: [At; 2]| (0..b.len()).map(|i| edge(b, i)).any(|[r, s]| side(p, q, r) * side(p, q, s) < 0. && side(r, s, p) * side(r, s, q) < 0.);
    (0..a.len()).map(|i| edge(a, i)).find(|e| inside(b, e[0]) || cross(*e)).map(|e| e[0]).or_else(|| b.iter().copied().find(|p| inside(a, *p)))
}

fn inside(l: &[At], p: At) -> bool {
    let mut in_ = false;
    for (i, a) in l.iter().enumerate() {
        let b = l[(i + 1) % l.len()];
        if (a[1] > p[1]) != (b[1] > p[1]) && p[0] < (b[0] - a[0]) * (p[1] - a[1]) / (b[1] - a[1]) + a[0] { in_ = !in_ }
    }
    in_
}

/// The same for a light sheet: as far out as the whole one, by one point between the two sides, or two for a bead that shows.
fn plain(thick: f32, roll: f32, n: usize) -> Vec<[f32; 2]> {
    if roll <= thick * 0.75 { return match n { 2 => profile(thick, roll, n), _ => vec![[0., 0.], [thick * 0.30, -thick * 0.2], [thick * 0.30, -thick * 0.8], [0., -thick]] } }
    let up = roll - thick;
    let out = (roll * roll - up * up).max(0.).sqrt();
    match n { 2 => vec![[0., 0.], [out + roll, up], [0., -thick]], _ => vec![[0., 0.], [out + roll * 0.72, up + roll * 0.72], [out + roll * 0.72, up - roll * 0.72], [0., -thick]] }
}

/// How large a bead of a light sheet has two edges to its outline, metres.
const BEAD: f32 = 0.0022;

/// The flat outline of an edge from the outer side (0, 0) to the inner (0, -thick): out from the sheet, and up from it.
fn profile(thick: f32, roll: f32, n: usize) -> Vec<[f32; 2]> {
    if roll <= thick * 0.75 {
        // Filed: a half round.
        return (0..=n).map(|i| { let a = std::f32::consts::PI * (0.5 - i as f32 / n as f32); [a.cos() * thick * 0.38, -thick / 2. + a.sin() * thick / 2.] }).collect();
    }
    // Rolled out over a wire: its underside level with the sheet's.
    let up = roll - thick;
    let out = (roll * roll - up * up).max(0.).sqrt();
    let from = (-up).atan2(-out);
    let from = if from < 0. { from + std::f32::consts::TAU } else { from };
    let mut p: Vec<[f32; 2]> = (0..n).map(|i| { let a = from + (-std::f32::consts::FRAC_PI_2 - from) * i as f32 / (n - 1) as f32; [out + a.cos() * roll, up + a.sin() * roll] }).collect();
    p[0] = [0., 0.];
    p.push([0., -thick]);
    p
}

impl Sheet<'_> {
    /// Made. `strip`: the number of the last piece laid out for its pictures, counted on; `rim`: where its edges are is added.
    pub fn work(&self, strip: &mut f32, rim: &mut Vec<V3>) -> Result<Worked, String> {
        let (w, h) = (self.across.len(), self.down.len());
        let grid: Vec<(V3, f32)> = { use rayon::prelude::*; (0..w * h).into_par_iter().with_min_len(256).map(|k| (self.surface)(self.across[k % w], self.down[k / w])).collect() };
        if grid.iter().any(|p| p.0.iter().any(|x| !x.is_finite())) { return Err("its shape cannot be worked out: check along=, face= and reach=".into()) }
        let (mut at, t): (Vec<V3>, Vec<f32>) = grid.into_iter().unzip();
        let own = |k: usize| if self.pole && k < w { 0 } else { k };
        // ---- how far across and down each point is on the plate, as it would lie flat
        let mid = (0..w).min_by(|a, b| self.across[*a].abs().total_cmp(&self.across[*b].abs())).unwrap_or(0);
        let long = (1..h).map(|j| len(sub(at[j * w + mid], at[(j - 1) * w + mid]))).sum::<f32>();
        // How far down its middle each place of its line is: a collar runs level over the shoulders before it goes on down the chest, and
        // what is drawn there would be pulled long by as much.
        let run: Vec<(f32, f32)> = {
            let up = t[(h - 1) * w + mid] >= t[mid];
            let mut l = 0.;
            (0..h).map(|j| { let k = j * w + mid; if j > 0 { l += len(sub(at[k], at[k - w])) } (if up { t[k] } else { -t[k] }, l) }).collect()
        };
        let per = long / (t[(h - 1) * w + mid] - t[mid]).abs().max(1e-6);
        let (first, turn) = (t[mid], if t[(h - 1) * w + mid] >= t[mid] { 1. } else { -1. });
        let fallen = |t: f32| -> f32 {
            let x = t * turn;
            let k = run.partition_point(|r| r.0 <= x);
            if k == 0 { return (x - run[0].0) * per }
            if k == h { return long + (x - run[h - 1].0) * per }
            let (a, b) = (run[k - 1], run[k]);
            a.1 + (b.1 - a.1) * (x - a.0) / (b.0 - a.0).max(1e-9)
        };
        let mut lay = vec![[0f32; 2]; w * h];
        for j in 0..h {
            for (step, side) in [(1i32, 1f32), (-1, -1.)] {
                let (mut x, mut i) = (0., mid as i32);
                while (0..w as i32).contains(&i) {
                    let k = j * w + i as usize;
                    if i != mid as i32 {
                        let was = (k as i32 - step) as usize;
                        // The part of the way that is not along the line.
                        x += (len(sub(at[k], at[was])).powi(2) - (fallen(t[k]) - fallen(t[was])).powi(2)).max(0.).sqrt();
                    }
                    lay[k] = [x * if self.turn { -side } else { side }, -(first * per + turn * fallen(t[k]))];
                    i += step;
                }
            }
        }
        let wide = (0..h).map(|j| (lay[j * w + w - 1][0] - lay[j * w][0]).abs()).fold(1e-4, f32::max);
        // ---- the cells the holes take, and what is left round them
        let (gone, patches) = self.pierced(wide, long)?;
        let mut place: Vec<At> = (0..w * h).map(|k| [self.across[k % w], self.down[k / w]]).collect();
        let mut faces: Vec<[usize; 3]> = Vec::new();
        for j in 0..h - 1 {
            for i in 0..w - 1 {
                if gone[j * w + i] { continue }
                let [a, b, c, d] = [j * w + i, j * w + i + 1, (j + 1) * w + i, (j + 1) * w + i + 1].map(own);
                // Cut across the way it bends least.
                let two = if len(sub(at[a], at[d])) <= len(sub(at[b], at[c])) { [[a, c, d], [a, d, b]] } else { [[a, c, b], [b, c, d]] };
                faces.extend(two.into_iter().filter(|t| t[0] != t[1] && t[1] != t[2] && t[0] != t[2]));
            }
        }
        for p in patches {
            // Its new points on the surface, laid between the grid's.
            let first = at.len();
            for q in &p.new {
                at.push((self.surface)(q[0], q[1]).0);
                let find = |l: &[f32], x: f32| { let i = l.partition_point(|y| *y <= x).clamp(1, l.len() - 1) - 1; (i, (x - l[i]) / (l[i + 1] - l[i]).max(1e-9)) };
                let ((i, x), (j, y)) = (find(&self.across, q[0]), find(&self.down, q[1]));
                let k = j * w + i;
                lay.push(std::array::from_fn(|c| { let up = lay[k][c] + (lay[k + 1][c] - lay[k][c]) * x; let low = lay[k + w][c] + (lay[k + w + 1][c] - lay[k + w][c]) * x; up + (low - up) * y }));
                place.push(*q);
            }
            faces.extend(p.faces.iter().map(|t| t.map(|v| match v { Corner::Old(k) => own(k), Corner::New(k) => first + k })));
        }
        if self.turn { faces.iter_mut().for_each(|t| t.swap(1, 2)) }
        let mut n = vec![[0f32; 3]; at.len()];
        for t in &faces { let d = cross(sub(at[t[1]], at[t[0]]), sub(at[t[2]], at[t[0]])); t.iter().for_each(|v| n[*v] = add(n[*v], d)) }
        let mut n: Vec<V3> = n.into_iter().map(unit).collect();
        // Never the other way than the whole make of it: its inner side would come to lie outside.
        for (n, w) in n.iter_mut().zip(&self.ways) { if *w != [0.; 3] && dot(*n, *w) < 0.7 { *n = *w } }
        let lays = self.lays(&at, lay, mid, &faces, &place);
        let halves = lays.len();
        let half_of = |t: &[usize; 3]| usize::from(halves == 2 && t.iter().map(|v| place[*v][0]).sum::<f32>() > 0.);
        let mut b = Bench { pts: at.clone(), ..Default::default() };
        let m = at.len();
        b.pts.extend(at.iter().zip(&n).map(|(p, n)| sub(*p, mul(*n, self.thick))));
        if self.plain { b.ways = Some(n.iter().copied().chain(n.iter().map(|n| mul(*n, -1.))).collect()) }
        // Below nothing, a plate's number: an ornament is drawn on it.
        for t in &faces { let c = half_of(t); b.tri(t.map(|v| v as u32), t.map(|v| [lays[c][v][0], lays[c][v][1], -((self.number - 1.) * halves as f32 + c as f32 + 1.)]), self.mat, 0) }
        let outer = faces.iter().map(|t| t.map(|v| at[v])).collect();
        *strip += 1.;
        // The inner side and the edge are laid out by themselves, half as fine: hardly any of it is seen.
        for t in &faces { let c = half_of(t); b.tri([t[0], t[2], t[1]].map(|v| (v + m) as u32), [t[0], t[2], t[1]].map(|v| [lays[c][v][0] * 0.5, lays[c][v][1] * 0.5, *strip + c as f32]), self.mat, 1) }
        *strip += (halves - 1) as f32;
        // ---- its edges, in order round it
        for l in loops(&faces) {
            let pierced = l.iter().all(|v| *v >= w * h);
            // What lies under the lame above has no roll to come through it, and no edge to be seen.
            let lap = self.lap * 1.1;
            let hid = |v: usize| self.lap > 0. && place[v][1] < lap;
            let between = |v: usize| (place[v][1] > 0.999 && !self.ends[1]) || (place[v][1] < 0.001 && !self.ends[0]);
            if !pierced { rim.extend(l.iter().filter(|v| { let side = place[**v][0].abs() > 0.999; !hid(**v) && (side || !between(**v)) }).map(|v| sub(at[*v], mul(n[*v], self.thick * 0.5)))) }
            // How much of the full roll it has at each point, evened so that it runs out.
            let mut much: Vec<f32> = l.iter().map(|v| if pierced || hid(*v) { 0. } else if between(*v) || place[*v][0].abs() > 0.999 && self.ends != [true; 2] { self.inner } else { self.roll }).collect();
            let many = much.len();
            for _ in 0..2 { let was = much.clone(); (0..many).for_each(|i| much[i] = much[i].min((was[(i + 1) % many] + was[(i + many - 1) % many]) / 2.).max(was[i] * 0.5)) }
            self.edge(&mut b, &at, &n, &l, &much, m, strip);
        }
        for (p, r, head) in &self.rivets {
            let (q, e) = ((self.surface)(p[0], p[1]).0, 0.002);
            let (x, y) = ((self.surface)(p[0] + e, p[1]).0, (self.surface)(p[0], p[1] + e).0);
            let up = unit(cross(sub(x, q), sub(y, q)));
            let up = if self.turn { up } else { mul(up, -1.) };
            *strip += 1.;
            if self.plain { b.stud(q, up, unit(sub(x, q)), *r, *head, self.trim, *strip) } else { b.rivet(q, up, unit(sub(x, q)), *r, *head, self.trim, *strip) }
        }
        Ok(Worked { mesh: b.mesh(self.number), outer })
    }

    /// Which cells the holes take away, and the triangles that fill in round each hole.
    fn pierced(&self, wide: f32, long: f32) -> Result<(Vec<bool>, Vec<Patch>), String> {
        let (w, h) = (self.across.len(), self.down.len());
        let mut gone = vec![false; w * h];
        if self.holes.is_empty() { return Ok((gone, Vec::new())) }
        let cell = |l: &[f32], x: f32| l.partition_point(|y| *y <= x).clamp(1, l.len() - 1) - 1;
        for (n, a) in self.holes.iter().enumerate() {
            if let Some(p) = self.holes[..n].iter().find_map(|b| met(a, b)) { return Err(format!("two of its holes= run into each other, by ({:.2}, {:.2}): further apart, or one larger hole for both", p[0], p[1])) }
        }
        for l in &self.holes {
            if l.iter().any(|p| p[0] <= self.across[0] || p[0] >= self.across[w - 1] || p[1] <= self.down[0] || p[1] >= self.down[h - 1]) { return Err("a hole of it goes over its edge: holes are (across -1 to 1, down 0 to 1, half across, half down)".into()) }
            for (i, a) in l.iter().enumerate() {
                let b = l[(i + 1) % l.len()];
                let n = (((b[0] - a[0]) * wide / 2.).hypot((b[1] - a[1]) * long) / 0.0004).ceil().clamp(1., 2000.);
                for k in 0..n as usize {
                    let p = [a[0] + (b[0] - a[0]) * k as f32 / n, a[1] + (b[1] - a[1]) * k as f32 / n];
                    // A little round it too, so that no triangle is left without width.
                    for (dx, dy) in [(0., 0.), (1., 0.), (-1., 0.), (0., 1.), (0., -1.)] {
                        let (x, y) = (p[0] + dx * 0.0012 / wide * 2., p[1] + dy * 0.0012 / long);
                        gone[cell(&self.down, y) * w + cell(&self.across, x)] = true;
                    }
                }
            }
            for j in 0..h - 1 { for i in 0..w - 1 { if inside(l, [(self.across[i] + self.across[i + 1]) / 2., (self.down[j] + self.down[j + 1]) / 2.]) { gone[j * w + i] = true } } }
        }
        // Two that touch at a corner only are made to touch along a side.
        loop {
            let mut more = Vec::new();
            for j in 0..h - 2 { for i in 0..w - 2 {
                let [a, b, c, d] = [j * w + i, j * w + i + 1, (j + 1) * w + i, (j + 1) * w + i + 1].map(|k| gone[k]);
                if a && d && !b && !c { more.push(j * w + i + 1) }
                if b && c && !a && !d { more.push(j * w + i) }
            } }
            if more.is_empty() { break }
            more.into_iter().for_each(|k| gone[k] = true);
        }
        // Each lot of cells that hang together, its outline and the holes in it.
        let mut seen = vec![false; w * h];
        let mut out = Vec::new();
        for first in 0..w * h {
            if !gone[first] || seen[first] { continue }
            let (mut lot, mut todo) = (Vec::new(), vec![first]);
            seen[first] = true;
            while let Some(k) = todo.pop() {
                lot.push(k);
                let (i, j) = (k % w, k / w);
                for (ok, o) in [(i > 0, k.wrapping_sub(1)), (i + 1 < w, k + 1), (j > 0, k.wrapping_sub(w)), (j + 1 < h, k + w)] { if ok && gone[o] && !seen[o] { seen[o] = true; todo.push(o) } }
            }
            let mut sides: BTreeSet<(usize, usize)> = BTreeSet::new();
            for k in &lot { for (a, b) in [(*k, k + 1), (k + 1, k + w + 1), (k + w + 1, k + w), (k + w, *k)] { if !sides.remove(&(b, a)) { sides.insert((a, b)); } } }
            let next: BTreeMap<usize, usize> = sides.into_iter().collect();
            let mut left: BTreeSet<usize> = next.keys().copied().collect();
            let mut rings: Vec<Vec<usize>> = Vec::new();
            while let Some(a) = left.iter().next().copied() {
                let mut l = Vec::new();
                let mut on = a;
                while left.remove(&on) { l.push(on); on = next[&on] }
                rings.push(l);
            }
            let flat = |p: At| [(p[0] * wide / 2.) as f64, (p[1] * long) as f64];
            let of = |k: &usize| [self.across[k % w], self.down[k / w]];
            rings.sort_by(|a, b| { let s = |l: &[usize]| relay_mesh::tri::signed_area2(&l.iter().map(|k| flat(of(k))).collect::<Vec<_>>()).abs(); s(b).total_cmp(&s(a)) });
            let (mut pts, mut names, mut starts) = (Vec::new(), Vec::new(), Vec::new());
            for (i, l) in rings.iter().enumerate() {
                if i > 0 { starts.push(pts.len()) }
                // Its straight runs are bent in by a hair: points in one line would be left out, or make triangles without width.
                let at: Vec<[f64; 2]> = l.iter().map(|k| flat(of(k))).collect();
                let m = at.len();
                let bend = |i: usize| { let (a, b, c) = (at[(i + m - 1) % m], at[i], at[(i + 1) % m]); ((b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])).abs() > 1e-12 };
                let first = (0..m).find(|i| bend(*i)).unwrap_or(0);
                let mut run = vec![first];
                for i in 1..=m {
                    let i = (first + i) % m;
                    run.push(i);
                    if !bend(i) { continue }
                    let (a, b) = (at[run[0]], at[i]);
                    let (d, n) = ([b[0] - a[0], b[1] - a[1]], (run.len() - 1) as f64);
                    for (k, j) in run.iter().enumerate().take(run.len() - 1) {
                        let t = k as f64 / n;
                        let e = 4e-4 * t * (1. - t);
                        pts.push([at[*j][0] - d[1] * e, at[*j][1] + d[0] * e]);
                        names.push(Corner::Old(l[*j]));
                    }
                    run = vec![i];
                }
            }
            let mut new = Vec::new();
            for l in self.holes.iter().filter(|l| lot.contains(&(cell(&self.down, l[0][1]) * w + cell(&self.across, l[0][0])))) {
                starts.push(pts.len());
                l.iter().for_each(|p| { pts.push(flat(*p)); names.push(Corner::New(new.len())); new.push(*p) });
            }
            let faces = relay_mesh::tri::polygon(&pts, &starts).into_iter().filter_map(|t| {
                let [a, b, c] = t.map(|v| pts[v as usize]);
                let s = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
                // As the grid's are: down first, then across.
                let t = if s < 0. { t } else { [t[0], t[2], t[1]] };
                (s != 0.).then(|| t.map(|v| names[v as usize]))
            }).collect();
            out.push(Patch { new, faces });
        }
        Ok((gone, out))
    }

    /// Where each point is on its picture: one lay, or two halves of what goes far round a ball.
    fn lays(&self, at: &[V3], flat: Vec<[f32; 2]>, mid: usize, faces: &[[usize; 3]], place: &[At]) -> Vec<Vec<[f32; 2]>> {
        let (w, halves) = (self.across.len(), if self.two && self.ball.is_some() { 2 } else { 1 });
        let half_of = |t: &[usize; 3]| usize::from(halves == 2 && t.iter().map(|v| place[*v][0]).sum::<f32>() > 0.);
        (0..halves).map(|c| {
            let lay = self.ball.map_or_else(|| flat.clone(), |(o, pole)| {
                // Round a ball, about the middle of each half: nothing is far from it, so little is drawn out.
                let of = |k: usize| halves == 1 || (k % w <= mid) == (c == 0);
                let (sum, far, n) = (0..w * self.down.len()).filter(|k| of(*k)).fold(([0f32; 3], 0f32, 0f32), |(s, r, n), k| { let d = sub(at[k], o); (add(s, unit(d)), r + len(d), n + 1.) });
                let (way, far) = (unit(sum), far / n.max(1.));
                let up = unit(sub(pole, mul(way, dot(pole, way))));
                let right = cross(up, way);
                at.iter().map(|p| {
                    let d = unit(sub(*p, o));
                    let (x, y) = (dot(d, right), dot(d, up));
                    let a = x.hypot(y).atan2(dot(d, way));
                    let l = x.hypot(y).max(1e-6);
                    [x / l * a * far, y / l * a * far]
                }).collect()
            });
            if !self.shown { return lay }
            // A wing that stands off the ball, a lame bent round a shoulder: told by angles and lengths alone such a place lies over the
            // rest, and an ornament's border would run along the fold.
            let own: Vec<[u32; 3]> = faces.iter().filter(|t| half_of(t) == c).map(|t| t.map(|v| v as u32)).collect();
            // One that goes far out as it goes down, a collar over a chest, is much longer than its line.
            let area = |v: V3| len(v) / 2.;
            let (far, all) = own.iter().fold((0f32, 0f32), |(d, s), t| {
                let ([a, b, c], [p, q, r]) = (t.map(|v| at[v as usize]), t.map(|v| lay[v as usize]));
                let (x, y) = (area(cross(sub(b, a), sub(c, a))), ((q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])).abs() / 2.);
                (d + (x - y).abs(), s + x)
            });
            if far <= all * 0.2 && !crate::tex::uv::folds(&own, &lay) { return lay }
            let Some(flat) = crate::tex::uv::flattened(at, &own, &lay) else { return lay };
            // How much longer one way than another a tenth of its faces are drawn at least. What goes nearly all the way round may lie
            // flat only by being pulled out of all shape: then a fold in a corner is the lesser harm.
            let pulled = |l: &[[f32; 2]]| -> f32 {
                let mut v: Vec<f32> = own.iter().map(|t| {
                    let k = [0, 1, 2].map(|k| { let (a, b) = (t[k] as usize, t[(k + 1) % 3] as usize); (l[a][0] - l[b][0]).hypot(l[a][1] - l[b][1]) / len(sub(at[a], at[b])).max(1e-9) });
                    k[0].max(k[1]).max(k[2]) / k[0].min(k[1]).min(k[2]).max(1e-3)
                }).collect();
                v.sort_by(f32::total_cmp);
                v[v.len() * 9 / 10]
            };
            if pulled(&flat) < pulled(&lay).max(3.) { flat } else { lay }
        }).collect()
    }

    /// The edge along one loop, from the outer side round to the inner.
    #[allow(clippy::too_many_arguments)]
    fn edge(&self, b: &mut Bench, at: &[V3], n: &[V3], l: &[usize], much: &[f32], under: usize, strip: &mut f32) {
        let k = l.len();
        let most = much.iter().copied().fold(0., f32::max);
        let rolled = most > self.thick * 0.75;
        let sides = if self.plain { if rolled && most > BEAD { 3 } else { 2 } } else if !rolled { 4 } else if self.roped > 0. { 8 } else if most < 0.0012 { 5 } else if most < 0.0021 { 6 } else if most < 0.0032 { 8 } else { 10 };
        let profile = if self.plain { plain } else { profile };
        // A twist is only as good as there are rings to hold it.
        let step = if self.roped > 0. && rolled && !self.plain { most * 0.8 } else { f32::MAX };
        let way: Vec<V3> = (0..k).map(|i| unit(sub(at[l[(i + 1) % k]], at[l[(i + k - 1) % k]]))).collect();
        let far: Vec<f32> = (0..k).map(|i| len(sub(at[l[(i + 1) % k]], at[l[i]]))).collect();
        let whole: f32 = far.iter().sum();
        // Whole twists all the way round.
        let turns = if step < 1. { (whole / (most * 3.4)).round().max(3.) } else { 0. };
        let ways = std::cell::RefCell::new(Vec::new());
        let ring = |i: usize, x: f32, gone: f32| -> Vec<V3> {
            let j = (i + 1) % k;
            let (p, up, along, r) = (lerp(at[l[i]], at[l[j]], x), unit(lerp(n[l[i]], n[l[j]], x)), unit(lerp(way[i], way[j], x)), much[i] + (much[j] - much[i]) * x);
            let up = unit(sub(up, mul(along, dot(up, along))));
            let out = cross(along, up);
            let shape = profile(self.thick, r, sides);
            // The two kinds of outline run into each other.
            let shape = if rolled && r <= self.thick * 0.75 { profile(self.thick, 0., sides) } else { shape };
            let mid = [shape.iter().map(|q| q[0]).sum::<f32>() / shape.len() as f32, shape.iter().map(|q| q[1]).sum::<f32>() / shape.len() as f32];
            if self.plain { ways.borrow_mut().extend(shape[1..sides].iter().map(|q| { let d = [q[0] - mid[0] + if rolled { 0. } else { self.thick }, q[1] - mid[1]]; unit(add(mul(out, d[0]), mul(up, d[1]))) })) }
            shape.iter().enumerate().map(|(s, q)| {
                let twist = if turns > 0. && s > 0 && s < sides { let a = (q[1] - mid[1]).atan2(q[0] - mid[0]); 1. - self.roped * (0.5 - 0.5 * (a * 2. + gone / whole * std::f32::consts::TAU * turns).cos()).powf(1.6) } else { 1. };
                let q = [mid[0] + (q[0] - mid[0]) * twist, mid[1] + (q[1] - mid[1]) * twist];
                add(p, add(mul(out, q[0]), mul(up, q[1])))
            }).collect()
        };
        *strip += 1.;
        let ups: Vec<f32> = std::iter::once(0.).chain(profile(self.thick, most, sides).windows(2).scan(0., |a, w| { *a += (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1]); Some(*a) })).collect();
        // Points of a ring but its two ends, which are the sheet's own.
        let put = |b: &mut Bench, r: Vec<V3>| -> usize { let f = b.pts.len(); b.pts.extend(&r[1..sides]); f };
        let first = put(b, ring(0, 0., 0.));
        let (mut had, mut gone, mut run) = (first, 0., 0.);
        let mats = if rolled { self.edge } else { self.mat };
        for i in 0..k {
            let j = (i + 1) % k;
            let cuts = (far[i] / step).ceil().max(1.) as usize;
            for c in 0..cuts {
                let last = c + 1 == cuts;
                let next = if last && j == 0 { first } else { let r = ring(i, (c + 1) as f32 / cuts as f32, gone + far[i] * (c + 1) as f32 / cuts as f32); put(b, r) };
                let (x0, x1) = (run + far[i] * c as f32 / cuts as f32, run + far[i] * (c + 1) as f32 / cuts as f32);
                let q = |x: f32, s: usize| [x, ups[s], *strip];
                for s in 1..sides - 1 {
                    let [a0, b0, a1, b1] = [had + s - 1, next + s - 1, had + s, next + s].map(|v| v as u32);
                    b.tri([a0, a1, b1], [q(x0, s), q(x0, s + 1), q(x1, s + 1)], mats, 0);
                    b.tri([a0, b1, b0], [q(x0, s), q(x1, s + 1), q(x1, s)], mats, 0);
                }
                // To the sheet's own points: a fan from the one it is nearer to, and the side itself in the middle.
                let near = if (c as f32 + 0.5) < cuts as f32 / 2. { i } else { j };
                for (own, s, flip) in [(0usize, 1usize, false), (under, sides - 1, true)] {
                    let (o, sv) = ((l[near] + own) as u32, if own == 0 { 0 } else { sides });
                    let (a, e) = ((had + s - 1) as u32, (next + s - 1) as u32);
                    let xo = if near == i { run } else { run + far[i] };
                    let t = if flip { ([o, e, a], [q(xo, sv), q(x1, s), q(x0, s)]) } else { ([o, a, e], [q(xo, sv), q(x0, s), q(x1, s)]) };
                    b.tri(t.0, t.1, mats, 0);
                    if c == cuts / 2 {
                        let (p, r) = ((l[i] + own) as u32, (l[j] + own) as u32);
                        // Where one fan ends and the next begins.
                        let t = if flip { ([p, r, a], [q(run, sv), q(run + far[i], sv), q(x0, s)]) } else { ([p, a, r], [q(run, sv), q(x0, s), q(run + far[i], sv)]) };
                        b.tri(t.0, t.1, mats, 0);
                    }
                }
                had = next;
            }
            gone += far[i];
            run += far[i];
            // A long one is laid out in several strips.
            if run > 0.35 && i + 1 < k { *strip += 1.; run = 0. }
        }
        if let Some(w) = &mut b.ways { w.append(&mut ways.borrow_mut()) }
    }
}

#[derive(Debug, Clone, Copy)]
enum Corner { Old(usize), New(usize) }

struct Patch { new: Vec<At>, faces: Vec<[Corner; 3]> }

/// The open edges of some faces in order: each loop has the faces on its left, seen from their front.
fn loops(faces: &[[usize; 3]]) -> Vec<Vec<usize>> {
    let half: HashSet<(usize, usize)> = faces.iter().flat_map(|t| (0..3).map(|k| (t[k], t[(k + 1) % 3]))).collect();
    let mut open: Vec<(usize, usize)> = half.iter().filter(|(a, b)| !half.contains(&(*b, *a))).copied().collect();
    open.sort_unstable();
    let mut next: HashMap<usize, Vec<usize>> = HashMap::new();
    open.iter().for_each(|(a, b)| next.entry(*a).or_default().push(*b));
    let mut left: HashSet<usize> = next.keys().copied().collect();
    let mut out = Vec::new();
    for (a, _) in &open {
        if !left.remove(a) { continue }
        let mut l = vec![*a];
        let mut on = *a;
        while let Some(b) = next.get(&on).and_then(|n| n.iter().find(|b| left.contains(b))) { left.remove(b); l.push(*b); on = *b }
        if l.len() > 2 { out.push(l) }
    }
    out
}

/// Triangles being put together, each corner with where it is on its strip.
#[derive(Default)]
pub struct Bench {
    pub pts: Vec<V3>,
    tris: Vec<[u32; 3]>,
    say: Vec<V3>,
    mats: Vec<u32>,
    inner: Vec<u32>,
    /// The way out at each point, where those are told and not found.
    pub ways: Option<Vec<V3>>,
}

impl Bench {
    pub fn tri(&mut self, t: [u32; 3], say: [V3; 3], mat: u32, inner: u32) {
        if t[0] == t[1] || t[1] == t[2] || t[0] == t[2] { return }
        self.tris.push(t);
        self.say.extend(say);
        self.mats.push(mat);
        self.inner.push(inner);
    }

    /// Rings of points about a line, from the first to the last, closed at the end by a point: what is turned on a lathe.
    #[allow(clippy::too_many_arguments)]
    pub fn turned(&mut self, at: V3, up: V3, side: V3, prof: &[[f32; 2]], n: usize, mat: u32, strip: f32, petals: f32) {
        let side = unit(sub(side, mul(up, dot(side, up))));
        let fore = cross(up, side);
        let first = self.pts.len();
        let mut far = vec![0f32];
        prof.windows(2).for_each(|w| far.push(far[far.len() - 1] + (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1])));
        let all = far[far.len() - 1];
        for [r, z] in prof {
            for i in 0..n {
                let a = i as f32 / n as f32 * std::f32::consts::TAU;
                let r = r * if petals > 0. { 1. - 0.22 * (0.5 - 0.5 * (a * petals).cos()) } else { 1. };
                self.pts.push(add(at, add(mul(up, *z), add(mul(side, a.cos() * r), mul(fore, a.sin() * r)))));
            }
        }
        let q = |ring: usize, i: usize| { let (r, a) = (all - far[ring], i as f32 / n as f32 * std::f32::consts::TAU); [a.cos() * r, a.sin() * r, strip] };
        for k in 0..prof.len() - 1 {
            for i in 0..n {
                let j = (i + 1) % n;
                let [a, b, c, d] = [first + k * n + i, first + k * n + j, first + (k + 1) * n + i, first + (k + 1) * n + j].map(|v| v as u32);
                self.tri([a, b, d], [q(k, i), q(k, i + 1), q(k + 1, i + 1)], mat, 0);
                self.tri([a, d, c], [q(k, i), q(k + 1, i + 1), q(k + 1, i)], mat, 0);
            }
        }
        let last = prof.len() - 1;
        for i in 1..n - 1 { self.tri([0, i, i + 1].map(|i| (first + last * n + i) as u32), [q(last, 0), q(last, i), q(last, i + 1)], mat, 0) }
    }

    #[allow(clippy::too_many_arguments)]
    pub fn rivet(&mut self, at: V3, up: V3, side: V3, r: f32, head: Head, mat: u32, strip: f32) {
        let n = if r > 0.004 { 18 } else { 14 };
        match head {
            Head::Dome => self.turned(at, up, side, &[[1., -0.25], [1., 0.12], [0.93, 0.34], [0.74, 0.56], [0.46, 0.72], [0.16, 0.79]].map(|p| p.map(|x| x * r)), n, mat, strip, 0.),
            Head::Flat => self.turned(at, up, side, &[[1., -0.25], [1., 0.14], [0.88, 0.26], [0.5, 0.3]].map(|p| p.map(|x| x * r)), n, mat, strip, 0.),
            Head::Rose => {
                self.turned(at, up, side, &[[1.9, -0.2], [1.9, 0.06], [1.72, 0.17], [1.1, 0.1], [0.8, 0.1]].map(|p| p.map(|x| x * r)), 24, mat, strip, 6.);
                self.turned(at, up, side, &[[0.9, 0.], [0.9, 0.2], [0.8, 0.42], [0.56, 0.62], [0.25, 0.74]].map(|p| p.map(|x| x * r)), n, mat, strip, 0.);
            }
        }
    }

    /// A rivet by a few triangles, its place faced as its head is.
    #[allow(clippy::too_many_arguments)]
    fn stud(&mut self, at: V3, up: V3, side: V3, r: f32, head: Head, mat: u32, strip: f32) {
        let first = self.pts.len();
        let prof: &[[f32; 2]] = match head { Head::Dome => &[[1.04, -0.25], [0.72, 0.62]], Head::Flat => &[[1.04, -0.25], [0.86, 0.29]], Head::Rose => &[[1.9, -0.2], [0.78, 0.5]] };
        self.turned(at, up, side, &prof.iter().map(|p| p.map(|x| x * r)).collect::<Vec<_>>(), 7, mat, strip, 0.);
        let new: Vec<V3> = self.pts[first..].iter().enumerate().map(|(i, p)| { let d = sub(*p, at); let out = unit(sub(d, mul(up, dot(d, up)))); unit(add(mul(out, if i < 7 { 1. } else { 0.55 }), mul(up, if i < 7 { 0.35 } else { 0.8 }))) }).collect();
        if let Some(w) = &mut self.ways { w.extend(new) }
    }

    /// As a mesh with all the layers a worn plate has; every point of it is of lame `number`.
    pub fn mesh(self, number: f32) -> Mesh {
        let faces = self.tris.len();
        let points = self.pts.len();
        let mut o = Mesh::from_triangles(self.pts, &self.tris);
        o.set_layer(HANG, Domain::Point, Data::F32(Arc::new(vec![number; points])));
        o.set_layer(BEATEN, Domain::Point, Data::F32(Arc::new(vec![1.; points])));
        o.set_layer(STRIP, Domain::Corner, Data::V3(Arc::new(self.say)));
        o.set_layer("mat", Domain::Face, Data::U32(Arc::new(self.mats)));
        o.set_layer("worn", Domain::Face, Data::U32(Arc::new(self.inner)));
        for l in ["wear", "rand"] { o.set_layer(l, Domain::Face, Data::F32(Arc::new(vec![0.; faces]))) }
        o.set_layer(crate::tex::bake::LEAF, Domain::Face, Data::U32(Arc::new(vec![number.round() as u32; faces])));
        if let Some(w) = self.ways.filter(|w| w.len() == points) {
            o.set_layer("normal", Domain::Point, Data::V3(Arc::new(w)));
            o.set_layer("soft", Domain::Face, Data::F32(Arc::new(vec![1.; faces])));
        }
        // The first row of a pole is one point: the rest of it is used by nothing.
        o.compact()
    }
}
