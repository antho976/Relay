//! A body's skin as triangles: each part meshed as finely as it needs, the parts sewn together,
//! and the whole made anew with even triangles, small on the face and hands and large on the
//! back. Half a body is made and mirrored, so left and right are the same to the last point.

use super::field::Field;
use crate::rig::grow;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::collections::HashMap;

#[derive(Debug, Clone, Default)]
pub struct Skin {
    pub at: Vec<V3>,
    pub tris: Vec<[u32; 3]>,
}

/// A box of space to mesh: its corner, its axes (turning right), its size and the grid's step.
pub struct Room {
    pub at: V3,
    pub axes: [V3; 3],
    pub size: V3,
    pub cell: f32,
}

pub fn edge(a: u32, b: u32) -> (u32, u32) {
    (a.min(b), a.max(b))
}

/// Whether triangles go round a point once, and close.
fn circles(v: u32, fan: &[[u32; 3]]) -> bool {
    let next: std::collections::BTreeMap<u32, u32> = fan.iter().filter_map(|t| (0..3).find(|k| t[*k] == v).map(|k| (t[(k + 1) % 3], t[(k + 2) % 3]))).collect();
    let Some(first) = next.keys().next().copied().filter(|_| next.len() == fan.len()) else { return false };
    let (mut at, mut n) = (first, 0);
    while let Some(w) = next.get(&at).filter(|_| n < fan.len()) { at = *w; n += 1; if at == first { break } }
    at == first && n == fan.len()
}

impl Skin {
    /// The field's surface in a room.
    pub fn of(f: &Field, r: &Room) -> Skin {
        const B: usize = 8;
        let n: [usize; 3] = std::array::from_fn(|k| ((r.size[k] / r.cell).ceil() as usize + 2).div_ceil(B) * B);
        let to = |q: V3| add(r.at, add(mul(r.axes[0], q[0]), add(mul(r.axes[1], q[1]), mul(r.axes[2], q[2]))));
        let place = |i: [usize; 3]| to(i.map(|x| x as f32 * r.cell));
        let grid: Vec<f32> = (0..n[2] / B).into_par_iter().flat_map_iter(|bz| {
            let mut out = vec![0f32; n[0] * n[1] * B];
            for by in 0..n[1] / B {
                for bx in 0..n[0] / B {
                    let mut some = vec![([0usize; 3], B)];
                    while let Some((c, b)) = some.pop() {
                        let half = (b as f32 - 1.) / 2. * r.cell;
                        let d = f.at(add(place([bx * B + c[0], by * B + c[1], bz * B + c[2]]), sub(to([half; 3]), r.at)));
                        // No skin can be in a block whose middle is this far from it; one nearer is looked at by its halves.
                        if b > 1 && d.abs() <= r.cell * b as f32 * 1.7 {
                            let h = b / 2;
                            some.extend((0..8).map(|k| ([c[0] + (k & 1) * h, c[1] + (k >> 1 & 1) * h, c[2] + (k >> 2) * h], h)));
                            continue;
                        }
                        for z in c[2]..c[2] + b {
                            for y in c[1]..c[1] + b {
                                let row = (z * n[1] + by * B + y) * n[0] + bx * B;
                                out[row + c[0]..row + c[0] + b].fill(d);
                            }
                        }
                    }
                }
            }
            out
        }).collect();
        let (pos, quads) = grow::net(&grid, n, [0.; 3], r.cell);
        let (pos, quads, _) = grow::whole(pos, quads);
        Skin { at: pos.into_iter().map(to).collect(), tris: quads.iter().flat_map(|q| [[q[0], q[1], q[2]], [q[0], q[2], q[3]]]).collect() }
    }

    /// Edges as (from, to), by the triangle that has them.
    fn sides(&self) -> impl Iterator<Item = (u32, u32)> + '_ {
        self.tris.iter().flat_map(|t| (0..3).map(|k| (t[k], t[(k + 1) % 3])))
    }

    /// Edges only one triangle has, the way it has them.
    pub fn rims(&self) -> Vec<(u32, u32)> {
        let mut all: Vec<((u32, u32), (u32, u32))> = self.sides().map(|(a, b)| (edge(a, b), (a, b))).collect();
        all.par_sort_unstable();
        let mut out = Vec::new();
        let mut i = 0;
        while i < all.len() {
            let mut j = i + 1;
            while j < all.len() && all[j].0 == all[i].0 { j += 1 }
            if j == i + 1 { out.push(all[i].1) }
            i = j;
        }
        out
    }

    /// Only the points its triangles use. Gives where each went.
    pub fn compact(&mut self) -> Vec<u32> {
        let mut to = vec![u32::MAX; self.at.len()];
        let mut at = Vec::new();
        for t in &mut self.tris {
            for v in t {
                let i = *v as usize;
                if to[i] == u32::MAX {
                    to[i] = at.len() as u32;
                    at.push(self.at[i]);
                }
                *v = to[i];
            }
        }
        self.at = at;
        to
    }

    /// Cut along the line where `s` (in metres) is nothing. Points within `snap` of it are moved
    /// onto it, so no sliver is left. Gives which side of it each triangle is, and the points on it.
    /// Where `s` is not a number the skin is left alone: that is where a cut ends.
    pub fn score(&mut self, s: &(dyn Fn(V3) -> f32 + Sync), snap: f32) -> (Vec<bool>, Vec<bool>) {
        let slope = |p: V3| -> V3 { std::array::from_fn(|k| { let (mut a, mut b) = (p, p); a[k] += 1e-4; b[k] -= 1e-4; (s(a) - s(b)) / 2e-4 }) };
        let put = |p: V3| -> V3 { let g = slope(p); let l = dot(g, g); if l > 1e-3 { sub(p, mul(g, s(p) / l)) } else { p } };
        let mut d: Vec<f32> = self.at.par_iter().map(|p| s(*p)).collect();
        for (p, d) in self.at.iter_mut().zip(&mut d) {
            if d.abs() < snap {
                *p = put(*p);
                *d = 0.;
            }
        }
        let mut made: HashMap<(u32, u32), u32> = HashMap::new();
        let mut part = |at: &mut Vec<V3>, a: u32, b: u32| *made.entry(edge(a, b)).or_insert_with(|| {
            let e = edge(a, b);
            let (p, q) = (d[e.0 as usize], d[e.1 as usize]);
            at.push(put(lerp(at[e.0 as usize], at[e.1 as usize], p / (p - q))));
            at.len() as u32 - 1
        });
        let (mut tris, mut over) = (Vec::with_capacity(self.tris.len()), Vec::new());
        for t in std::mem::take(&mut self.tris) {
            let v = t.map(|v| d[v as usize]);
            if v.iter().all(|x| *x >= 0.) || v.iter().all(|x| *x <= 0.) {
                over.push(v.iter().sum::<f32>() > 0.);
                tris.push(t);
                continue;
            }
            if v.iter().any(|x| x.is_nan()) {
                // The cut ends in this one: at most the edge it comes in by is parted.
                let cut = (0..3).find(|k| v[*k] * v[(k + 1) % 3] < 0.);
                let Some(k) = cut else { tris.push(t); over.push(true); continue };
                let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]);
                let m = part(&mut self.at, a, b);
                tris.extend([[a, m, c], [m, b, c]]);
                over.extend([true, true]);
                continue;
            }
            for up in [true, false] {
                let mut poly: Vec<u32> = Vec::with_capacity(4);
                for k in 0..3 {
                    let (a, b) = (t[k], t[(k + 1) % 3]);
                    let (x, y) = (d[a as usize], d[b as usize]);
                    if x == 0. || (x > 0.) == up {
                        poly.push(a);
                    }
                    if x * y < 0. {
                        poly.push(part(&mut self.at, a, b));
                    }
                }
                // Of a corner cut's four sides, the shorter way across.
                if poly.len() == 4 && len(sub(self.at[poly[1] as usize], self.at[poly[3] as usize])) < len(sub(self.at[poly[0] as usize], self.at[poly[2] as usize])) {
                    poly.rotate_left(1);
                }
                for k in 2..poly.len() {
                    tris.push([poly[0], poly[k - 1], poly[k]]);
                    over.push(up);
                }
            }
        }
        d.resize(self.at.len(), 0.);
        self.tris = tris;
        (over, d.into_iter().map(|x| x == 0.).collect())
    }

    /// Only what is above the line.
    pub fn keep(&mut self, s: &(dyn Fn(V3) -> f32 + Sync), snap: f32) {
        let (over, _) = self.score(s, snap);
        let mut k = 0;
        self.tris.retain(|_| { k += 1; over[k - 1] });
        self.compact();
    }

    /// Its rims near a plane, each in order. `s`: how far from that plane a point is; `near`: how near the rims are.
    fn loops(&self, s: &(dyn Fn(V3) -> f32 + Sync), near: f32) -> Vec<Vec<u32>> {
        // The middle of a half skin is open too, and is not of the rim.
        let mid = |v: u32| self.at[v as usize][0].abs() < 1e-7;
        let on: Vec<(u32, u32)> = self.rims().into_iter().filter(|(a, b)| !(mid(*a) && mid(*b)) && s(self.at[*a as usize]).abs() < near && s(self.at[*b as usize]).abs() < near).collect();
        let mut next: HashMap<u32, u32> = on.iter().copied().collect();
        let ends: std::collections::HashSet<u32> = on.iter().map(|e| e.1).collect();
        // Open ones start where nothing leads to; closed ones anywhere, the same each time.
        let mut from: Vec<u32> = on.iter().map(|e| e.0).filter(|a| !ends.contains(a)).collect();
        from.sort_unstable();
        let mut rest: Vec<u32> = on.iter().map(|e| e.0).collect();
        rest.sort_unstable();
        from.extend(rest);
        let mut all = Vec::new();
        for a in from {
            let mut out = vec![a];
            while let Some(v) = out.last().and_then(|v| next.remove(v)) {
                out.push(v);
                if v == a { break }
            }
            if out.len() > 2 { all.push(out) }
        }
        all
    }

    /// Closes all its rims near a plane but the longest: what a fold of flesh leaves open where the plane cuts it. On half a
    /// body the one that is kept goes from the middle to the middle, and none that closes on itself does, however long.
    pub fn cap_loose(&mut self, s: &(dyn Fn(V3) -> f32 + Sync), near: f32) {
        let mut all = self.loops(s, near);
        let long = |l: &Vec<u32>| l.windows(2).map(|w| len(sub(self.at[w[0] as usize], self.at[w[1] as usize]))).sum::<f32>();
        let shut = |l: &Vec<u32>| l[0] == l[l.len() - 1];
        let Some(most) = (0..all.len()).max_by(|a, b| (!shut(&all[*a])).cmp(&!shut(&all[*b])).then(long(&all[*a]).total_cmp(&long(&all[*b])))) else { return };
        all.swap_remove(most);
        for l in all {
            let shut = l[0] == l[l.len() - 1];
            let on = if shut { &l[1..] } else { &l[..] };
            let mut mid = mul(on.iter().fold([0.; 3], |m, v| add(m, self.at[*v as usize])), 1. / on.len() as f32);
            if !shut { mid[0] = 0. }
            self.at.push(mid);
            let m = self.at.len() as u32 - 1;
            self.tris.extend(l.windows(2).map(|w| [w[1], w[0], m]));
        }
    }

    /// Joins `o` to it: the rims that both have near a plane are sewn to each other, each to the one
    /// it lies along. `s`: how far from that plane a point is; `near`: how near the rims are.
    pub fn sew(&mut self, o: &Skin, s: &(dyn Fn(V3) -> f32 + Sync), near: f32) -> Result<(), String> {
        let (mut mine, mut theirs) = (self.loops(s, near), o.loops(s, near));
        if mine.is_empty() || theirs.is_empty() { return Err("two parts of the body do not meet".into()) }
        let ring = |l: &[Vec<u32>]| l[0][0] == l[0][l[0].len() - 1];
        let mut plain;
        let mut o = o;
        if mine.len() != theirs.len() || mine.len() == 1 && ring(&mine) != ring(&theirs) {
            // A fold that only grazes the plane has a rim in one of the two and none in the other: each is closed by itself, and
            // the long ones, which go round the whole limb, are sewn.
            plain = o.clone();
            self.cap_loose(s, near);
            plain.cap_loose(s, near);
            o = &plain;
            (mine, theirs) = (self.loops(s, near), o.loops(s, near));
            if mine.len() != 1 || theirs.len() != 1 { return Err("two parts of the body meet in rims that do not match".into()) }
        }
        let base = self.at.len() as u32;
        self.at.extend(&o.at);
        self.tris.extend(o.tris.iter().map(|t| t.map(|v| v + base)));
        for a in mine {
            // The one that lies along it, whose points are nearest.
            let far = |b: &Vec<u32>| a.iter().step_by((a.len() / 24).max(1)).map(|v| b.iter().map(|w| len(sub(self.at[*v as usize], o.at[*w as usize]))).fold(f32::MAX, f32::min)).sum::<f32>();
            let Some(i) = (0..theirs.len()).min_by(|x, y| far(&theirs[*x]).total_cmp(&far(&theirs[*y]))) else { break };
            let mut b = theirs.swap_remove(i);
            // The other's runs the other way.
            b.reverse();
            if (a[0] == a[a.len() - 1]) != (b[0] == b[b.len() - 1]) {
                return Err("two parts of the body meet in rims that do not match".into());
            }
            let first = self.at[a[0] as usize];
            if a[0] == a[a.len() - 1] {
                b.pop();
                let k = (0..b.len()).min_by(|x, y| len(sub(o.at[b[*x] as usize], first)).total_cmp(&len(sub(o.at[b[*y] as usize], first)))).unwrap_or(0);
                b.rotate_left(k);
                b.push(b[0]);
            }
            b.iter_mut().for_each(|v| *v += base);
            let p = |v: u32| self.at[v as usize];
            let (mut i, mut j) = (0, 0);
            while i + 1 < a.len() || j + 1 < b.len() {
                let step = j + 1 == b.len() || i + 1 < a.len() && len(sub(p(a[i + 1]), p(b[j]))) <= len(sub(p(a[i]), p(b[j + 1])));
                if step {
                    self.tris.push([a[i + 1], a[i], b[j]]);
                    i += 1;
                } else {
                    self.tris.push([a[i], b[j], b[j + 1]]);
                    j += 1;
                }
            }
        }
        Ok(())
    }

    /// How many triangles edges of `size` would make of it.
    pub fn count(&self, size: &(dyn Fn(V3) -> f32 + Sync)) -> f32 {
        self.tris.par_iter().map(|t| {
            let [a, b, c] = t.map(|v| self.at[v as usize]);
            let h = size(mul(add(a, add(b, c)), 1. / 3.));
            (len(cross(sub(b, a), sub(c, a))) * 0.5 / (0.433 * h * h)) as f64
        }).sum::<f64>() as f32
    }

    /// Triangles made even: long edges split, short ones closed up, turned so that six meet at a
    /// point, and slid along the skin. Points at x = 0 stay there, and those that lie at the very places of `held` where they are.
    pub fn even(&mut self, f: &Field, size: &(dyn Fn(V3) -> f32 + Sync), rounds: usize, held: &std::collections::HashSet<[u32; 3]>, quick: bool) {
        for i in 0..rounds {
            let want: Vec<f32> = self.at.par_iter().map(|p| size(*p)).collect();
            let is_held = |s: &Skin| -> Vec<bool> { s.at.iter().map(|p| !held.is_empty() && held.contains(&p.map(f32::to_bits))).collect() };
            // While it is much too fine there is nothing to split.
            let want = if i > 1 { let k = is_held(self); self.split(want, &k) } else { want };
            let mut stay = is_held(self);
            for _ in 0..if i < 2 { 6 } else { 2 } {
                if !self.close(&want, &mut stay) { break }
            }
            self.turn(i + 2 >= rounds, &stay);
            self.relax(f, size, &stay, quick.then_some((&want[..], i + 2 < rounds)));
            if i < 3 {
                self.compact();
            }
        }
        self.compact();
    }

    fn mid_line(&self, v: u32) -> bool {
        self.at[v as usize][0].abs() < 1e-7
    }

    fn split(&mut self, mut want: Vec<f32>, stay: &[bool]) -> Vec<f32> {
        let mut made: HashMap<(u32, u32), u32> = HashMap::new();
        let long: Vec<(u32, u32)> = {
            let mut l: Vec<(u32, u32)> = self.tris.par_iter().flat_map_iter(|t| (0..3).map(|k| edge(t[k], t[(k + 1) % 3]))).filter(|(a, b)| !(stay[*a as usize] && stay[*b as usize]) && len(sub(self.at[*a as usize], self.at[*b as usize])) > 1.4 * want[*a as usize].min(want[*b as usize])).collect();
            l.par_sort_unstable();
            l.dedup();
            l
        };
        for e in long {
            let m = lerp(self.at[e.0 as usize], self.at[e.1 as usize], 0.5);
            made.insert(e, self.at.len() as u32);
            self.at.push(m);
            want.push((want[e.0 as usize] + want[e.1 as usize]) / 2.);
        }
        let mut tris = Vec::with_capacity(self.tris.len() + made.len() * 2);
        for t in &self.tris {
            let m: [Option<u32>; 3] = std::array::from_fn(|k| made.get(&edge(t[k], t[(k + 1) % 3])).copied());
            match m.iter().flatten().count() {
                0 => tris.push(*t),
                1 => {
                    let k = m.iter().position(Option::is_some).unwrap_or(0);
                    let (a, b, c, x) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3], m[k].unwrap_or(0));
                    tris.extend([[a, x, c], [x, b, c]]);
                }
                2 => {
                    // The corner between the two, then the four sided rest.
                    let k = m.iter().position(Option::is_none).unwrap_or(0);
                    let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]);
                    let (x, y) = (m[(k + 1) % 3].unwrap_or(0), m[(k + 2) % 3].unwrap_or(0));
                    tris.push([x, c, y]);
                    let p = |v: u32| self.at[v as usize];
                    if len(sub(p(a), p(x))) < len(sub(p(b), p(y))) { tris.extend([[a, b, x], [a, x, y]]) } else { tris.extend([[a, b, y], [b, x, y]]) }
                }
                _ => {
                    let [x, y, z] = m.map(|v| v.unwrap_or(0));
                    tris.extend([[t[0], x, z], [x, t[1], y], [z, y, t[2]], [x, y, z]]);
                }
            }
        }
        self.tris = tris;
        want
    }

    /// The triangles at each point: where each point's start in the list, and the list.
    fn fans(&self) -> (Vec<u32>, Vec<u32>) {
        let mut from = vec![0u32; self.at.len() + 1];
        self.tris.iter().flatten().for_each(|v| from[*v as usize + 1] += 1);
        (0..self.at.len()).for_each(|i| from[i + 1] += from[i]);
        let mut next = from.clone();
        let mut of = vec![0u32; self.tris.len() * 3];
        for (t, v) in self.tris.iter().enumerate().flat_map(|(t, v)| v.iter().map(move |v| (t, *v))) {
            of[next[v as usize] as usize] = t as u32;
            next[v as usize] += 1;
        }
        (from, of)
    }

    fn normal(&self, t: [u32; 3]) -> V3 {
        let [a, b, c] = t.map(|v| self.at[v as usize]);
        cross(sub(b, a), sub(c, a))
    }

    /// Closes edges much shorter than wanted, the shortest first. Says whether it did many.
    fn close(&mut self, want: &[f32], stay: &mut [bool]) -> bool {
        let (from, of) = self.fans();
        let mut fans: Vec<Vec<u32>> = (0..self.at.len()).map(|v| of[from[v] as usize..from[v + 1] as usize].to_vec()).collect();
        let far = |s: &Skin, a: u32, b: u32| len(sub(s.at[a as usize], s.at[b as usize])) / want[a as usize].min(want[b as usize]);
        let mut short: Vec<(f32, u32, u32)> = self.tris.par_iter().flat_map_iter(|t| (0..3).map(|k| edge(t[k], t[(k + 1) % 3]))).filter_map(|(a, b)| { let l = far(self, a, b); (l < 0.72).then_some((l, a, b)) }).collect();
        short.par_sort_unstable_by(|a, b| a.0.total_cmp(&b.0).then((a.1, a.2).cmp(&(b.1, b.2))));
        short.dedup();
        let mut dead = vec![false; self.tris.len()];
        let mut done = 0;
        let ring = |s: &Skin, fan: &[u32], v: u32| -> Vec<u32> { let mut r: Vec<u32> = fan.iter().flat_map(|t| s.tris[*t as usize]).filter(|x| *x != v).collect(); r.sort_unstable(); r.dedup(); r };
        for (_, a, b) in &short {
            let (a, b) = (*a, *b);
            if fans[a as usize].is_empty() || fans[b as usize].is_empty() || far(self, a, b) >= 0.72 {
                continue;
            }
            let (sa, sb) = (self.mid_line(a), self.mid_line(b));
            let both: Vec<u32> = fans[a as usize].iter().copied().filter(|t| self.tris[*t as usize].contains(&b)).collect();
            if both.len() != if sa && sb { 1 } else { 2 } {
                continue;
            }
            let (ra, rb) = (ring(self, &fans[a as usize], a), ring(self, &fans[b as usize], b));
            // Closing it may not pinch the skin: the two share only the points across the edge.
            if ra.iter().filter(|x| rb.contains(x)).count() != both.len() {
                continue;
            }
            let (ha, hb) = (stay[a as usize], stay[b as usize]);
            if ha && hb || (ha || hb) && sa != sb && if ha { sb } else { sa } {
                continue;
            }
            let to = if ha || hb { self.at[if ha { a } else { b } as usize] } else if sa == sb { lerp(self.at[a as usize], self.at[b as usize], 0.5) } else { self.at[if sa { a } else { b } as usize] };
            let most = want[a as usize].min(want[b as usize]);
            if ra.iter().chain(&rb).any(|v| *v != a && *v != b && len(sub(self.at[*v as usize], to)) > 1.36 * most.min(want[*v as usize])) {
                continue;
            }
            let fine = fans[a as usize].iter().chain(&fans[b as usize]).filter(|t| !both.contains(t)).all(|t| {
                let v = self.tris[*t as usize];
                let was = self.normal(v);
                let [p, q, r] = v.map(|x| if x == a || x == b { to } else { self.at[x as usize] });
                dot(unit(was), unit(cross(sub(q, p), sub(r, p)))) > 0.5 || len(was) < 1e-12
            });
            if !fine {
                continue;
            }
            self.at[a as usize] = to;
            stay[a as usize] = ha || hb;
            let moved = std::mem::take(&mut fans[b as usize]);
            for t in &moved {
                self.tris[*t as usize].iter_mut().filter(|v| **v == b).for_each(|v| *v = a);
            }
            for t in &both {
                dead[*t as usize] = true;
                for v in self.tris[*t as usize] {
                    fans[v as usize].retain(|x| x != t);
                }
            }
            fans[a as usize].extend(moved.into_iter().filter(|t| !both.contains(t)));
            done += 1;
        }
        let mut k = 0;
        self.tris.retain(|_| { k += 1; !dead[k - 1] });
        done * 40 > self.at.len()
    }

    /// Turns edges so that points have six neighbours, or, at the `last`, so that corners are wide.
    fn turn(&mut self, last: bool, stay: &[bool]) {
        let mut on: Vec<((u32, u32), u32)> = self.tris.par_iter().enumerate().flat_map_iter(|(t, v)| (0..3).map(move |k| (edge(v[k], v[(k + 1) % 3]), t as u32))).collect();
        on.par_sort_unstable();
        let mut many = vec![0i32; self.at.len()];
        let mut rim = vec![false; self.at.len()];
        let mut known = std::collections::HashSet::with_capacity(on.len());
        let mut i = 0;
        let mut pairs = Vec::new();
        while i < on.len() {
            let e = on[i].0;
            let mut j = i + 1;
            while j < on.len() && on[j].0 == e { j += 1 }
            many[e.0 as usize] += 1;
            many[e.1 as usize] += 1;
            known.insert(e);
            if j == i + 2 { pairs.push((e, on[i].1, on[i + 1].1)) } else { rim[e.0 as usize] = true; rim[e.1 as usize] = true }
            i = j;
        }
        let mut hot = vec![false; self.tris.len()];
        for ((a, b), t, u) in pairs {
            if hot[t as usize] || hot[u as usize] || stay[a as usize] && stay[b as usize] {
                continue;
            }
            let other = |t: u32| self.tris[t as usize].into_iter().find(|v| *v != a && *v != b);
            let (Some(c), Some(d)) = (other(t), other(u)) else { continue };
            if c == d || known.contains(&edge(c, d)) {
                continue;
            }
            // (x, y) as the first triangle has it.
            let v = self.tris[t as usize];
            let (x, y) = if (0..3).any(|k| v[k] == a && v[(k + 1) % 3] == b) { (a, b) } else { (b, a) };
            let better = if last {
                let wide = |o: u32| { let (p, q, r) = (self.at[o as usize], self.at[a as usize], self.at[b as usize]); dot(unit(sub(q, p)), unit(sub(r, p))).clamp(-1., 1.).acos() };
                wide(c) + wide(d) > std::f32::consts::PI + 0.02
            } else {
                let off = |v: u32, by: i32| { let n = many[v as usize] + by - if rim[v as usize] { 4 } else { 6 }; n * n };
                off(a, -1) + off(b, -1) + off(c, 1) + off(d, 1) < off(a, 0) + off(b, 0) + off(c, 0) + off(d, 0)
            };
            if !better {
                continue;
            }
            let (p, q) = ([c, x, d], [d, y, c]);
            let up = unit(add(self.normal(self.tris[t as usize]), self.normal(self.tris[u as usize])));
            let (np, nq) = (self.normal(p), self.normal(q));
            if dot(unit(np), up) < 0.8 || dot(unit(nq), up) < 0.8 || dot(unit(self.normal(self.tris[t as usize])), unit(self.normal(self.tris[u as usize]))) < 0.8 {
                continue;
            }
            self.tris[t as usize] = p;
            self.tris[u as usize] = q;
            (hot[t as usize], hot[u as usize]) = (true, true);
            known.remove(&(a, b));
            known.insert(edge(c, d));
            [a, b].iter().for_each(|v| many[*v as usize] -= 1);
            [c, d].iter().for_each(|v| many[*v as usize] += 1);
        }
    }

    /// Each point slid toward the middle of its triangles, along the skin.
    /// `quick`: by the sizes its points already have, and set on the skin roughly where there is another round.
    fn relax(&mut self, f: &Field, size: &(dyn Fn(V3) -> f32 + Sync), stay: &[bool], quick: Option<(&[f32], bool)>) {
        let (from, of) = self.fans();
        let mids: Vec<(V3, f32)> = self.tris.par_iter().map(|t| {
            let c = mul(t.iter().fold([0.; 3], |s, w| add(s, self.at[*w as usize])), 1. / 3.);
            (c, match quick { Some((want, _)) => t.iter().map(|v| want[*v as usize]).sum::<f32>() / 3., None => size(c) })
        }).collect();
        self.at = self.at.par_iter().enumerate().map(|(v, p)| {
            let fan = &of[from[v] as usize..from[v + 1] as usize];
            if fan.is_empty() || stay[v] {
                return *p;
            }
            let mid = self.mid_line(v as u32);
            let (mut sum, mut all, mut up) = ([0f32; 3], 0f32, [0f32; 3]);
            for i in fan {
                let t = self.tris[*i as usize];
                let n = self.normal(t);
                up = add(up, n);
                if mid {
                    // Only its neighbours in the middle count, or it would be drawn in.
                    for w in t.into_iter().filter(|w| *w as usize != v && self.mid_line(*w)) {
                        sum = add(sum, self.at[w as usize]);
                        all += 1.;
                    }
                } else {
                    // The larger a triangle is for its place, the more it draws.
                    let (c, h) = mids[*i as usize];
                    let w = len(n) / (h * h) + 1e-6;
                    sum = add(sum, mul(c, w));
                    all += w;
                }
            }
            if all <= 0. {
                return *p;
            }
            let up = unit(up);
            let d = mul(sub(mul(sum, 1. / all), *p), if mid { 0.4 } else { 0.7 });
            let d = sub(d, mul(up, dot(d, up)));
            let h = match quick { Some((want, _)) => want[v], None => size(*p) };
            let mut q = f.steps(add(*p, d), h * 0.08, h * 0.5, if quick.is_some_and(|x| x.1) { 1 } else { 3 });
            if mid { q[0] = 0. }
            q
        }).collect();
    }

    /// Turns over what lies folded back on its neighbours: a thin triangle whose point slid past its long side is
    /// put right by the other way across the two. `fixed`: edges that stay. Those wholly in the middle go: their
    /// mirror lies on them.
    pub fn unfold(&mut self, f: &Field, e: f32, fixed: &dyn Fn(V3, V3) -> bool) {
        let up: Vec<V3> = self.at.par_iter().map(|p| unit(f.slope(*p, e))).collect();
        self.unfold_by(&up, fixed);
    }

    fn unfold_by(&mut self, up: &[V3], fixed: &dyn Fn(V3, V3) -> bool) {
        let all = std::mem::take(&mut self.tris);
        self.tris = all.into_iter().filter(|t| !t.iter().all(|v| self.mid_line(*v))).collect();
        for _ in 0..6 {
            let right = |s: &Skin, t: [u32; 3]| dot(unit(s.normal(t)), unit(t.iter().fold([0.; 3], |a, v| add(a, up[*v as usize]))));
            let bad: Vec<u32> = (0..self.tris.len() as u32).into_par_iter().filter(|t| right(self, self.tris[*t as usize]) < 0.25).collect();
            if bad.is_empty() { break }
            // Where two sheets touch, as between two toes, an edge has four faces: no two of them are turned, for they may
            // be of different sheets.
            const MANY: u32 = u32::MAX - 1;
            let mut by: HashMap<(u32, u32), [u32; 2]> = HashMap::with_capacity(self.tris.len() * 2);
            for (t, v) in self.tris.iter().enumerate() {
                for k in 0..3 { by.entry(edge(v[k], v[(k + 1) % 3])).and_modify(|x| x[1] = if x[1] == u32::MAX { t as u32 } else { MANY }).or_insert([t as u32, u32::MAX]); }
            }
            let mut hot = std::collections::HashSet::new();
            let mut did = false;
            for t in bad {
                if hot.contains(&t) { continue }
                let v = self.tris[t as usize];
                let long = |k: usize| len(sub(self.at[v[k] as usize], self.at[v[(k + 1) % 3] as usize]));
                let mut sides = [0usize, 1, 2];
                sides.sort_by(|a, b| long(*b).total_cmp(&long(*a)));
                for k in sides {
                    let (x, y, c) = (v[k], v[(k + 1) % 3], v[(k + 2) % 3]);
                    let u = match by[&edge(x, y)] { [_, u32::MAX | MANY] => continue, [p, q] => if p == t { q } else { p } };
                    let Some(d) = self.tris[u as usize].into_iter().find(|w| *w != x && *w != y) else { continue };
                    if hot.contains(&u) || c == d || by.contains_key(&edge(c, d)) || fixed(self.at[x as usize], self.at[y as usize]) { continue }
                    let (p, q) = ([c, x, d], [d, y, c]);
                    if [p, q].iter().any(|t| t.iter().all(|v| self.mid_line(*v))) { continue }
                    let (now, then) = (right(self, v).min(right(self, self.tris[u as usize])), right(self, p).min(right(self, q)));
                    if then > now + 0.05 {
                        (self.tris[t as usize], self.tris[u as usize]) = (p, q);
                        hot.extend([t, u]);
                        by.insert(edge(c, d), [t, u]);
                        did = true;
                        break;
                    }
                }
            }
            if !did { break }
        }
        // What no other way across puts right loses its shortest side.
        for _ in 0..4 {
            let right = |at: &[V3], t: [u32; 3]| { let [a, b, c] = t.map(|v| at[v as usize]); dot(unit(cross(sub(b, a), sub(c, a))), unit(t.iter().fold([0.; 3], |a, v| add(a, up[*v as usize])))) };
            let bad: Vec<u32> = (0..self.tris.len() as u32).into_par_iter().filter(|t| right(&self.at, self.tris[*t as usize]) < 0.1).collect();
            if bad.is_empty() { return }
            let (from, of) = self.fans();
            let fan = |v: u32| &of[from[v as usize] as usize..from[v as usize + 1] as usize];
            let mut hot = std::collections::HashSet::new();
            let mut gone = vec![false; self.tris.len()];
            for t in bad {
                let v = self.tris[t as usize];
                if v.iter().any(|v| hot.contains(v)) { continue }
                let mut ways: Vec<(u32, u32)> = (0..3).flat_map(|k| [(v[k], v[(k + 1) % 3]), (v[(k + 1) % 3], v[k])]).collect();
                ways.sort_by(|p, q| len(sub(self.at[p.0 as usize], self.at[p.1 as usize])).total_cmp(&len(sub(self.at[q.0 as usize], self.at[q.1 as usize]))));
                // `b` goes into `a`, which stays where it is: one in the middle, or on a line that stays, only into another such.
                let to = ways.into_iter().find(|(a, b)| {
                    if self.mid_line(*b) && !self.mid_line(*a) || fixed(self.at[*b as usize], self.at[*b as usize]) && !fixed(self.at[*a as usize], self.at[*b as usize]) { return false }
                    let round = |v: u32| -> std::collections::BTreeSet<u32> { fan(v).iter().flat_map(|t| self.tris[*t as usize]).filter(|w| *w != v).collect() };
                    let shared = fan(*b).iter().filter(|t| self.tris[**t as usize].contains(a)).count();
                    let flat = self.flat(fan(*a), fan(*b), *a, *b);
                    let turned = |t: &u32| self.tris[*t as usize].map(|v| if v == *b { *a } else { v });
                    let once = if flat.is_empty() { round(*a).intersection(&round(*b)).count() == shared } else {
                        circles(*a, &fan(*a).iter().filter(|t| !self.tris[**t as usize].contains(b)).chain(fan(*b).iter().filter(|t| !self.tris[**t as usize].contains(a))).filter(|t| !flat.contains(t)).map(turned).collect::<Vec<_>>())
                    };
                    if !once { return false }
                    let worst = fan(*b).iter().map(|t| right(&self.at, self.tris[*t as usize])).fold(1f32, f32::min);
                    fan(*b).iter().filter(|t| !self.tris[**t as usize].contains(a) && !flat.contains(t)).all(|t| { let n = turned(t); right(&self.at, n) > worst.max(0.1) && !n.iter().all(|v| self.mid_line(*v)) })
                });
                let Some((a, b)) = to else { continue };
                hot.extend(fan(a).iter().chain(fan(b)).flat_map(|t| self.tris[*t as usize]));
                self.flat(fan(a), fan(b), a, b).into_iter().for_each(|t| gone[t as usize] = true);
                for t in fan(b) {
                    let t = *t as usize;
                    if self.tris[t].contains(&a) { gone[t] = true } else { self.tris[t] = self.tris[t].map(|v| if v == b { a } else { v }) }
                }
            }
            if !gone.contains(&true) { return }
            let mut k = 0;
            self.tris.retain(|_| { k += 1; !gone[k - 1] });
        }
    }

    /// The triangles of two points' fans that would lie on each other, back to back, were `b` put into `a`: they go with it.
    fn flat(&self, fa: &[u32], fb: &[u32], a: u32, b: u32) -> Vec<u32> {
        // The other two of a triangle, in its order.
        let rest = |t: u32, v: u32| { let t = self.tris[t as usize]; (0..3).find(|k| t[*k] == v).map(|k| (t[(k + 1) % 3], t[(k + 2) % 3])) };
        let own = |f: &[u32], no: u32| -> Vec<u32> { f.iter().copied().filter(|t| !self.tris[*t as usize].contains(&no)).collect() };
        let theirs = own(fb, a);
        own(fa, b).into_iter().flat_map(|t| theirs.iter().find(|u| rest(t, a).zip(rest(**u, b)).is_some_and(|((p, q), (r, s))| p == s && q == r)).map(|u| [t, *u]).into_iter().flatten()).collect()
    }

    /// The other half added. Gives for each point the one it is the mirror of, itself in the middle.
    pub fn mirror(&mut self) -> Vec<u32> {
        let n = self.at.len() as u32;
        let mut to = vec![0u32; n as usize];
        for v in 0..n {
            if self.mid_line(v) {
                to[v as usize] = v;
            } else {
                let p = self.at[v as usize];
                to[v as usize] = self.at.len() as u32;
                self.at.push([-p[0], p[1], p[2]]);
            }
        }
        let more: Vec<[u32; 3]> = self.tris.iter().map(|t| [to[t[0] as usize], to[t[2] as usize], to[t[1] as usize]]).collect();
        self.tris.extend(more);
        let mut twin = vec![0u32; self.at.len()];
        for (v, t) in to.iter().enumerate() {
            twin[v] = *t;
            twin[*t as usize] = v as u32;
        }
        twin
    }
}

#[cfg(test)]
mod tests {
    use super::super::field::{Part, Piece, Shape, What};
    use super::*;
    use crate::rig::grow::{rows, Form};

    /// Two points in a clean five sided hole with two faces between them turned over, as evening out can leave them:
    /// no edge turned the other way puts that right, and the two are put together though faces lie on each other then.
    #[test]
    fn a_swirl_is_closed() {
        let ring = [[2.16, 2.11], [-1.27, 3.09], [-3.36, -1.32], [-0.19, -5.32], [3.74, -1.49]];
        let mut at: Vec<V3> = ring.iter().chain(&[[0.17, -1.13], [0.14, 0.16]]).map(|p| [1. + p[0] / 1000., p[1] / 1000., 0.]).collect();
        // A rim round it, so that the hole's own corners have whole fans.
        at.extend(ring.map(|p| [1. + p[0] / 500., p[1] / 500., 0.]));
        let (g, f, m, n, h, j, l) = (0, 1, 2, 3, 4, 5, 6);
        let mut tris = vec![[g, l, m], [f, j, l], [h, l, g], [l, h, j], [m, j, g], [l, m, f], [h, n, j], [m, j, n], [g, j, f]];
        for k in 0..5u32 { let w = (k + 1) % 5; tris.extend([[k, w, 7 + k], [w, 7 + w, 7 + k]]) }
        let mut s = Skin { at, tris };
        // Its good faces look down.
        s.unfold_by(&[[0., 0., -1.]; 12], &|_, _| false);
        s.compact();
        assert!(s.tris.iter().all(|t| s.normal(*t)[2] < 0.), "{:?}", s.tris.iter().map(|t| s.normal(*t)[2]).collect::<Vec<_>>());
        let mut edges = std::collections::BTreeMap::new();
        for t in &s.tris { for k in 0..3 { *edges.entry(edge(t[k], t[(k + 1) % 3])).or_insert(0) += 1 } }
        assert_eq!(edges.values().filter(|n| **n != 2).count(), 5, "only the outer rim is open");
    }

    #[test]
    fn two_rooms_make_one_even_skin() {
        let egg = Shape::Lump(Form::Egg { at: [0.; 3], r: [0.1, 0.08, 0.15], turn: rows([0.; 3]) });
        let f = Field::new(vec![Piece::new(egg, What::Join(0.01), Part::Trunk)]);
        let room = |z: f32, cell: f32| Room { at: [-0.01, -0.12, z], axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], size: [0.14, 0.24, 0.2], cell };
        let (mut low, mut high) = (Skin::of(&f, &room(-0.17, 0.01)), Skin::of(&f, &room(0., 0.005)));
        for s in [&mut low, &mut high] {
            s.keep(&|p| p[0], 0.002);
        }
        low.keep(&|p| 0.02 - p[2], 0.002);
        high.keep(&|p| p[2] - 0.028, 0.002);
        low.sew(&high, &|p| p[2] - 0.024, 0.008).unwrap();
        let size = |p: V3| if p[2] > 0.05 { 0.008 } else { 0.016 };
        low.even(&f, &size, 6, &Default::default(), false);
        low.mirror();
        let m = relay_mesh::Mesh::from_triangles(low.at.clone(), &low.tris);
        let r = m.report();
        assert!(r.closed && r.shells == 1 && r.flipped_edges == 0 && r.inside_out_shells == 0 && r.non_manifold_edges == 0, "{r:?}");
        let whole = 4. / 3. * std::f64::consts::PI * 0.1 * 0.08 * 0.15;
        assert!((r.volume - whole).abs() < whole * 0.02, "{} {whole}", r.volume);
        assert!(low.at.iter().all(|p| f.at(*p).abs() < 1e-3));
        let n = low.count(&size);
        assert!((low.tris.len() as f32 / n - 1.).abs() < 0.35, "{} for {n}", low.tris.len());
    }
}
