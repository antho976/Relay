//! The upper: one sheet of leather over the last, in rows that go right round it, from the sole to
//! the top. Pieces sewn on it (a toe cap, a counter, the facings of its laces) are parts of the same
//! sheet that stand higher, with an edge: nothing lies hidden under them. A line to sew along is
//! found on the finished sheet.

use super::last::Last;
use crate::rig::fitted::{ease, Bits, Of};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, lerp, mul, sub, V3};
use std::collections::HashMap;

/// A point of the sheet: on the last, the way out, and how high the leather stands there.
#[derive(Clone, Copy)]
pub struct Pt {
    pub p: V3,
    pub n: V3,
    pub h: f32,
}

impl Pt {
    pub fn at(&self) -> V3 { add(self.p, mul(self.n, self.h)) }

    fn mix(&self, o: &Pt, t: f32) -> Pt {
        Pt { p: lerp(self.p, o.p, t), n: relay_mesh::math::unit(lerp(self.n, o.n, t)), h: self.h + (o.h - self.h) * t }
    }
}

#[derive(Default)]
pub struct Sheet {
    pub pts: Vec<Pt>,
    pub tris: Vec<[u32; 3]>,
    pub of: Vec<Of>,
    /// The points where it meets the sole, round from the toes by the outer side; and those of its top edge.
    pub foot: Vec<u32>,
    pub top: Vec<u32>,
    /// The points no later line may move ([`Sheet::hold`]).
    held: Vec<bool>,
}

/// Where its top edge is: how high in front, at the back, and how much lower at the sides.
#[derive(Clone, Copy)]
pub struct Top {
    pub front: f32,
    pub back: f32,
    pub dip: f32,
}

impl Top {
    /// Its height `c` of the way from the back to the front.
    pub fn at(&self, c: f32) -> f32 {
        let c = c.clamp(0., 1.);
        self.back + (self.front - self.back) * ease(c) - self.dip * (4. * c * (1. - c)).powf(1.3)
    }
}

/// The ring round the last on a sheet of heights: from the front, by the outer side, to the back and round again.
fn ring(l: &Last, front: V3, back: V3, high: &(dyn Fn(f32) -> f32 + Sync), many: usize) -> Vec<V3> {
    let mid = lerp(front, back, 0.5);
    let to = |p: V3| (p[0] - mid[0]).atan2(p[1] - mid[1]);
    let (a, b) = (to(front), to(back));
    const FINE: usize = 72;
    let side = |way: f32| -> Vec<V3> {
        // From the front round to the back by this side.
        let mut turn = (b - a) * way;
        while turn <= 0. { turn += std::f32::consts::TAU }
        let mut out = Vec::with_capacity(FINE + 1);
        out.push(front);
        for i in 1..FINE {
            // A long foot's ends are far off: more of the rays go there.
            let s = i as f32 / FINE as f32;
            let r = s + 0.105 * (s * std::f32::consts::TAU).sin() * (len(sub(front, back)) / (0.2 * l.foot.k)).min(1.);
            let q = a + turn * r.clamp(0., 1.) * way;
            let d = [q.sin(), q.cos()];
            let way = |r: f32| { let (x, y) = (mid[0] + d[0] * r, mid[1] + d[1] * r); [x, y, high(y)] };
            out.push(l.meet(mid, way, l.foot.reach(mid[2], 0.19)));
        }
        out.push(back);
        // Even along itself, closer where it turns.
        let k = l.foot.k;
        let mut far = vec![0f32];
        for i in 1..out.len() {
            let d = sub(out[i], out[i - 1]);
            let bend = if i + 1 < out.len() { let e = sub(out[i + 1], out[i]); let (x, y) = (len(d), len(e)); if x * y > 1e-12 { (dot(d, e) / (x * y)).clamp(-1., 1.).acos() } else { 0. } } else { 0. };
            far.push(far[i - 1] + len(d) + 0.016 * k * bend);
        }
        let whole = far[FINE];
        (0..=many / 2).map(|i| {
            let want = whole * i as f32 / (many / 2) as f32;
            let j = far.partition_point(|x| *x < want).clamp(1, FINE);
            lerp(out[j - 1], out[j], (want - far[j - 1]) / (far[j] - far[j - 1]).max(1e-9))
        }).collect()
    };
    let mut o = side(1.);
    let other = side(-1.);
    o.extend(other[1..many / 2].iter().rev());
    o
}

impl Sheet {
    /// The last's own surface from the sole up to `top`, its triangles about `fine` long.
    pub fn new(l: &Last, top: Top, fine: f32) -> Sheet {
        let f = &l.foot;
        let k = f.k;
        // Up to here its rows tilt with the foot; above they go level round the leg.
        let base = f.ankle[2] + 0.046 * k;
        let tall = top.front.min(top.back) > base + 0.008 * k;
        let (end_f, end_b) = if tall { (base, base) } else { (top.front, top.back) };
        let (front, back) = (l.profile(false, end_f), l.profile(true, end_b));
        let mut far = vec![0f32];
        front.windows(2).for_each(|w| far.push(far[far.len() - 1] + len(sub(w[1], w[0]))));
        let whole = far[far.len() - 1];
        let along = |s: f32| -> (V3, f32) {
            let j = far.partition_point(|x| *x < s * whole).clamp(1, far.len() - 1);
            let (a, b) = (front[j - 1], front[j]);
            // How steeply the front goes up there, on the way back.
            let (c, d) = (front[j.saturating_sub(4)], front[(j + 3).min(front.len() - 1)]);
            (lerp(a, b, (s * whole - far[j - 1]) / (far[j] - far[j - 1]).max(1e-9)), (d[2] - c[2]) / (c[1] - d[1]).abs().max(1e-4))
        };
        let behind = |z: f32| -> V3 { let j = back.partition_point(|p| p[2] < z).clamp(1, back.len() - 1); let (a, b) = (back[j - 1], back[j]); lerp(a, b, ((z - a[2]) / (b[2] - a[2]).max(1e-6)).clamp(0., 1.)) };
        let low = ((whole / (fine * 1.75)).ceil() as usize).clamp(8, 60);
        let many = ((0.62 * k / fine).round() as usize).clamp(24, 160).next_multiple_of(4);
        let mut plan: Vec<(V3, V3, f32, f32)> = Vec::new();
        let z0 = back[0][2];
        let mut was = z0;
        for i in 0..=low {
            let s = i as f32 / low as f32;
            let (p, slope) = along(s);
            // Never flatter against the toes than half their own slope, or a row would cut in and out of them.
            let want = z0 + (end_b - z0) * s.powf(0.8);
            let z = want.min(p[2] + 0.55 * slope.max(0.) * (p[1] - back[0][1])).max(was + 0.0002 * k).min(end_b);
            was = z;
            plan.push((p, behind(if i == low { end_b } else { z }), s, -1.));
        }
        if tall {
            let up = (top.front + top.back) / 2. - base;
            // Closer together over the ankle, where it bends and folds.
            let many = ((up.min(0.11 * k) / (fine * 0.85) + (up - 0.11 * k).max(0.) / (fine * 1.9)).ceil() as usize).max(2);
            let near = (up.min(0.11 * k) / (fine * 0.85)).ceil() as usize;
            for i in 1..=many {
                let q = if i <= near { i as f32 * (up.min(0.11 * k) / near as f32) / up } else { let a = 0.11 * k / up; a + (1. - a) * (i - near) as f32 / (many - near) as f32 };
                let (zf, zb) = (base + (top.at(1.) - base) * q, base + (top.at(0.) - base) * q);
                let of = |z: f32, ahead: bool| { let c = f.axis(z); let w = if ahead { 1. } else { -1. }; l.meet(c, |r| [c[0], c[1] + r * w, z], f.reach(z, 0.16)) };
                plan.push((of(zf, true), of(zb, false), 1., q));
            }
        }
        let rows: Vec<Vec<Pt>> = plan.into_par_iter().map(|(a, b, s, q)| {
            let span = (a[1] - b[1]).max(1e-4);
            let high = |y: f32| -> f32 {
                let c = (y - b[1]) / span;
                if q >= 0. { return base + (top.at(c) - base) * q }
                let flat = b[2] + (a[2] - b[2]) * c.clamp(-0.05, 1.1) - if tall { 0. } else { top.dip * (4. * c * (1. - c)).max(0.).powf(1.3) * s * s };
                // Low down it follows the sole, through its own front and back.
                let (p, q) = (l.seat(b[1]), l.seat(a[1]));
                flat + (l.seat(y) - p - (q - p) * c.clamp(0., 1.)) * (1. - ease(s / 0.16))
            };
            ring(l, a, b, &high, many).into_iter().map(|p| { let (q, n) = l.on(p); Pt { p: if s == 0. { [q[0], q[1], p[2]] } else { q }, n, h: 0. } }).collect()
        }).collect();
        let mut out = Sheet::default();
        let n = rows.len();
        for (j, r) in rows.iter().enumerate() {
            out.pts.extend(r);
            if j + 1 == n { break }
            for i in 0..many {
                let (a, b) = ((j * many + i) as u32, (j * many + (i + 1) % many) as u32);
                let (c, d) = (a + many as u32, b + many as u32);
                let at = |v: u32| { let v = v as usize; rows[v / many][v % many].p };
                let cut = len(sub(at(a), at(d))) <= len(sub(at(b), at(c)));
                // Round by the outer side from the front, up a row: seen from outside that goes to the left.
                out.tris.extend(if cut { [[a, d, b], [a, c, d]] } else { [[a, c, b], [b, c, d]] });
            }
        }
        out.of = vec![Of::Upper; out.tris.len()];
        out.foot = (0..many as u32).collect();
        out.top = (0..many as u32).map(|i| i + ((n - 1) * many) as u32).collect();
        out
    }

    fn sides(&self) -> HashMap<(u32, u32), u32> {
        let mut m = HashMap::with_capacity(self.tris.len() * 3);
        self.tris.iter().enumerate().for_each(|(t, v)| (0..3).for_each(|k| { m.insert((v[k], v[(k + 1) % 3]), t as u32); }));
        m
    }

    /// Splits it along the line where `g` is `at`, its points near that line moved onto it; how far
    /// each point is from it.
    fn split(&mut self, l: &Last, g: &dyn Fn(V3) -> f32, at: f32) -> Vec<f32> {
        let mut s: Vec<f32> = self.pts.iter().map(|p| g(p.p) - at).collect();
        // Points on an edge stay on it.
        let sides = self.sides();
        let mut fixed = vec![false; self.pts.len()];
        sides.keys().filter(|(a, b)| !sides.contains_key(&(*b, *a))).for_each(|(a, b)| { fixed[*a as usize] = true; fixed[*b as usize] = true; });
        fixed.iter_mut().zip(&self.held).for_each(|(f, h)| *f |= h);
        // Nor one that has a wall over it, or the wall would lean.
        let mut twins: HashMap<[u32; 3], u32> = HashMap::new();
        self.pts.iter().for_each(|p| *twins.entry(p.p.map(f32::to_bits)).or_default() += 1);
        let mut near: Vec<(f32, u32)> = vec![(1., 0); self.pts.len()];
        for (a, b) in sides.keys() {
            let (x, y) = (s[*a as usize], s[*b as usize]);
            if x * y >= 0. { continue }
            let t = x / (x - y);
            // Of two as near the one with the smaller number, so that the same comes of any order.
            let n = &mut near[*a as usize];
            if (t, *b) < (n.0, n.1) { *n = (t, *b) }
        }
        let was = self.pts.clone();
        for v in 0..self.pts.len() {
            let (t, b) = near[v];
            if t > 0.28 || fixed[v] || twins[&was[v].p.map(f32::to_bits)] > 1 { continue }
            let mut p = was[v].mix(&was[b as usize], t);
            (p.p, p.n) = l.on(p.p);
            p.h = was[v].h;
            (self.pts[v], s[v]) = (p, 0.);
        }
        let mut made: HashMap<(u32, u32), u32> = HashMap::new();
        let (tris, of) = (std::mem::take(&mut self.tris), std::mem::take(&mut self.of));
        for (t, of) in tris.into_iter().zip(of) {
            let mut poly: Vec<u32> = Vec::with_capacity(5);
            let mut cut = 0;
            for k in 0..3 {
                let (a, b) = (t[k], t[(k + 1) % 3]);
                poly.push(a);
                if s[a as usize] * s[b as usize] >= 0. { continue }
                let key = (a.min(b), a.max(b));
                let v = *made.entry(key).or_insert_with(|| {
                    let (x, y) = (s[key.0 as usize], s[key.1 as usize]);
                    self.pts.push(self.pts[key.0 as usize].mix(&self.pts[key.1 as usize], x / (x - y)));
                    s.push(0.);
                    self.pts.len() as u32 - 1
                });
                poly.push(v);
                cut += 1;
            }
            if cut == 0 { self.tris.push(t); self.of.push(of); continue }
            // From a point on the line, so that no triangle lies across it.
            let first = poly.iter().position(|v| s[*v as usize] == 0.).unwrap_or(0);
            poly.rotate_left(first);
            if poly.len() == 5 {
                // Two cuts: the corner between them, and the rest as two, by the shorter way.
                let other = (1..5).find(|i| s[poly[*i] as usize] == 0.).unwrap_or(2);
                if other == 2 { self.tris.push([poly[0], poly[1], poly[2]]); quad(self, [poly[0], poly[2], poly[3], poly[4]], of) } else { self.tris.push([poly[0], poly[3], poly[4]]); quad(self, [poly[0], poly[1], poly[2], poly[3]], of) }
                self.of.push(of);
            } else {
                (2..poly.len()).for_each(|i| { self.tris.push([poly[0], poly[i - 1], poly[i]]); self.of.push(of) });
            }
        }
        s
    }

    /// Points along the line where `g` is 0, that stay where they are: what is narrower than the sheet's own
    /// triangles has a middle by them, and does not close where those are wide.
    pub fn hold(&mut self, l: &Last, g: &dyn Fn(V3) -> f32) {
        self.held = Vec::new();
        self.held = self.split(l, g, 0.).iter().map(|s| *s == 0.).collect();
    }

    /// Stands the part where `g` is above 0 `thick` higher, with an edge round it.
    pub fn piece(&mut self, l: &Last, g: &dyn Fn(V3) -> f32, thick: f32, of: Option<Of>) {
        let s = self.split(l, g, 0.);
        let on: Vec<bool> = self.tris.iter().map(|t| t.iter().map(|v| s[*v as usize]).fold(0f32, |a, b| if b.abs() > a.abs() { b } else { a }) > 0.).collect();
        if !on.contains(&true) || !on.contains(&false) { if on.contains(&true) { self.pts.iter_mut().for_each(|p| p.h += thick) } return }
        // The line between the two: its points are there twice.
        let mut low = vec![false; self.pts.len()];
        self.tris.iter().zip(&on).filter(|x| !x.1).for_each(|(t, _)| t.iter().for_each(|v| low[*v as usize] = true));
        let mut up: HashMap<u32, u32> = HashMap::new();
        let whose: HashMap<(u32, u32), bool> = self.tris.iter().zip(&on).flat_map(|(t, on)| (0..3).map(move |k| ((t[k], t[(k + 1) % 3]), *on))).collect();
        let mut line: Vec<(u32, u32)> = whose.iter().filter(|(e, on)| **on && whose.get(&(e.1, e.0)) == Some(&false)).map(|x| *x.0).collect();
        line.sort_unstable();
        for (t, _) in self.tris.iter_mut().zip(&on).filter(|x| *x.1) {
            for v in t.iter_mut() {
                let w = *up.entry(*v).or_insert_with(|| {
                    let mut p = self.pts[*v as usize];
                    p.h += thick;
                    if low[*v as usize] { self.pts.push(p); self.pts.len() as u32 - 1 } else { self.pts[*v as usize] = p; *v }
                });
                *v = w;
            }
        }
        if let Some(of) = of { self.of.iter_mut().zip(&on).filter(|x| *x.1).for_each(|(o, _)| *o = of) }
        let own = of.unwrap_or(Of::Upper);
        for (a, b) in &line {
            let (c, d) = (up[a], up[b]);
            self.tris.extend([[*a, *b, c], [*b, d, c]]);
            self.of.extend([own; 2]);
        }
        for e in [&mut self.foot, &mut self.top] {
            // The edges go up the step and down it again.
            let n = e.len();
            let mut to = Vec::with_capacity(n + 4);
            for i in 0..n {
                let (a, b) = (e[i], e[(i + 1) % n]);
                // What was put in between two of its points.
                let mut way = vec![a];
                if whose.get(&(a, b)).or(whose.get(&(b, a))).is_none() {
                    if let Some(m) = (0..s.len() as u32).find(|m| s[*m as usize] == 0. && (whose.contains_key(&(a, *m)) || whose.contains_key(&(*m, a))) && (whose.contains_key(&(b, *m)) || whose.contains_key(&(*m, b)))) { way.push(m) }
                }
                way.push(b);
                for w in way.windows(2) {
                    let high = whose.get(&(w[0], w[1])).or(whose.get(&(w[1], w[0]))).copied().unwrap_or(false);
                    for v in [w[0], w[1]] { let v = if high { up[&v] } else { v }; if to.last() != Some(&v) { to.push(v) } }
                }
            }
            if to.len() > 1 && to.first() == to.last() { to.pop(); }
            *e = to;
        }
    }

    /// The lines on it where `g` is `at`, each a way of places and the way out there.
    pub fn line(&self, g: &dyn Fn(V3) -> f32, at: f32) -> Vec<Vec<(V3, V3)>> {
        let s: Vec<f32> = self.pts.iter().map(|p| { let x = g(p.p) - at; if x == 0. { 1e-9 } else { x } }).collect();
        let mut next: HashMap<(u32, u32), Vec<(u32, u32)>> = HashMap::new();
        for t in &self.tris {
            let cut: Vec<(u32, u32)> = (0..3).map(|k| (t[k], t[(k + 1) % 3])).filter(|(a, b)| s[*a as usize] * s[*b as usize] < 0.).map(|(a, b)| (a.min(b), a.max(b))).collect();
            if let [a, b] = cut[..] { next.entry(a).or_default().push(b); next.entry(b).or_default().push(a) }
        }
        let place = |(a, b): (u32, u32)| -> (V3, V3) {
            let (x, y) = (s[a as usize], s[b as usize]);
            let p = self.pts[a as usize].mix(&self.pts[b as usize], x / (x - y));
            (p.at(), p.n)
        };
        let mut keys: Vec<(u32, u32)> = next.keys().copied().collect();
        // Ends first, then rings.
        keys.sort_unstable_by_key(|k| (next[k].len(), *k));
        let mut seen: std::collections::HashSet<(u32, u32)> = Default::default();
        let mut out = Vec::new();
        for k in keys {
            if !seen.insert(k) { continue }
            let mut way = vec![place(k)];
            let mut on = k;
            while let Some(n) = next[&on].iter().find(|n| !seen.contains(*n)) { seen.insert(*n); way.push(place(*n)); on = *n }
            if next[&on].contains(&k) && way.len() > 3 { way.push(way[0]) }
            if way.len() > 2 { out.push(way) }
        }
        out
    }

    /// The whole of it onto a shoe, with a rolled top edge `thick` deep and a lining that goes `deep` down and shuts there.
    pub fn onto(&self, l: &Last, o: &mut Bits, thick: f32, deep: f32, edge: Of, lining: Of) {
        let first = o.at.len() as u32;
        self.pts.iter().for_each(|p| { o.point(p.at(), p.p, 0.); });
        self.tris.iter().zip(&self.of).for_each(|(t, of)| o.tri(t.map(|v| v + first), *of, false));
        // ---- over the edge and down inside
        let n = self.top.len();
        let step = deep / 3.;
        let mut rows: Vec<Vec<u32>> = vec![self.top.iter().map(|v| v + first).collect()];
        let up: Vec<(V3, V3, V3)> = self.top.iter().map(|v| {
            let p = &self.pts[*v as usize];
            let up = relay_mesh::math::unit(sub([0., 0., 1.], mul(p.n, p.n[2])));
            (p.p, p.n, up)
        }).collect();
        for (rise, inn) in [(0.34, 0.10), (0.5, 0.48), (0.34, 0.88), (-0.2, 1.0)] {
            rows.push(up.iter().zip(&self.top).map(|((p, n, up), v)| {
                let h = self.pts[*v as usize].h;
                o.point(add(add(*p, mul(*up, rise * thick)), mul(*n, h - (h + thick) * inn)), *p, 0.)
            }).collect());
        }
        for j in 1..=3 {
            rows.push(up.iter().map(|(p, _, up)| {
                let (q, n) = l.on(add(*p, mul(*up, -step * j as f32)));
                o.point(sub(q, mul(n, thick)), q, 0.)
            }).collect());
        }
        for (j, w) in rows.windows(2).enumerate() {
            for i in 0..n {
                let (a, b, c, d) = (w[0][i], w[0][(i + 1) % n], w[1][i], w[1][(i + 1) % n]);
                let of = if j < 3 { edge } else { lining };
                o.tri([a, d, b], of, j >= 3);
                o.tri([a, c, d], of, j >= 3);
            }
        }
        // It is shut down there: from above one sees leather and never through it.
        let last = rows.pop().unwrap_or_default();
        let mid = mul(last.iter().fold([0.; 3], |s, v| add(s, o.at[*v as usize])), 1. / n as f32);
        let c = o.point(mid, mid, 0.);
        (0..n).for_each(|i| o.tri([last[i], c, last[(i + 1) % n]], lining, true));
    }
}

fn quad(s: &mut Sheet, [a, b, c, d]: [u32; 4], of: Of) {
    let at = |v: u32| s.pts[v as usize].p;
    if len(sub(at(a), at(c))) <= len(sub(at(b), at(d))) { s.tris.extend([[a, b, c], [a, c, d]]) } else { s.tris.extend([[a, b, d], [b, c, d]]) }
    s.of.extend([of; 2]);
}
