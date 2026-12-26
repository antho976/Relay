//! The flat piece an ornament is drawn on: which places are on it and how far in from its edge.

use super::ink::*;

/// A panel as a coarse picture of how deep inside it each place is.
#[derive(Debug, Clone)]
pub struct Panel {
    pub lo: P,
    pub hi: P,
    pub cell: f32,
    pub n: [usize; 2],
    /// Metres in from the edge; less than 0 outside.
    deep: Vec<f32>,
    /// Its left and right ends are one line: it goes all the way round something.
    pub ring: bool,
    /// Its left half is its right half turned over.
    pub even: bool,
}

/// How large a hole is that is none of a panel's edges, metres.
const HOLE: f32 = 0.014;

fn within(h: [P; 2], p: P) -> bool { (0..2).all(|k| p[k] >= h[0][k] - 1e-5 && p[k] <= h[1][k] + 1e-5) }

/// Where the small holes of a panel are, each by its two corners: edges that hang together and go no further than a hole does.
fn small_holes(rim: &[(P, P)], size: P) -> Vec<[P; 2]> {
    if size[0].min(size[1]) < HOLE * 2. { return Vec::new() }
    let key = |p: P| ((p[0] / 2e-5).round() as i64, (p[1] / 2e-5).round() as i64);
    let mut at: std::collections::HashMap<(i64, i64), usize> = Default::default();
    let mut up: Vec<usize> = Vec::new();
    fn root(up: &mut [usize], mut x: usize) -> usize { while up[x] != x { up[x] = up[up[x]]; x = up[x] } x }
    let mut ends = Vec::new();
    for (a, b) in rim {
        let [i, j] = [*a, *b].map(|p| *at.entry(key(p)).or_insert_with(|| { up.push(up.len()); up.len() - 1 }));
        let (x, y) = (root(&mut up, i), root(&mut up, j));
        up[x] = y;
        ends.push(i);
    }
    let mut all: std::collections::BTreeMap<usize, [P; 2]> = Default::default();
    for ((a, b), i) in rim.iter().zip(ends) {
        let h = all.entry(root(&mut up, i)).or_insert([[f32::MAX; 2], [f32::MIN; 2]]);
        for p in [a, b] { for k in 0..2 { h[0][k] = h[0][k].min(p[k]); h[1][k] = h[1][k].max(p[k]) } }
    }
    all.into_values().filter(|h| (0..2).all(|k| h[1][k] - h[0][k] < HOLE) && (0..2).any(|k| h[1][k] - h[0][k] > 4e-4)).collect()
}

impl Panel {
    /// From its triangles in metres.
    pub fn new(tris: &[[P; 3]], ring: bool) -> Option<Panel> {
        Panel::sewn(tris, ring, &[])
    }

    /// One whose edges at `seams` go on in another: no border follows them, and what fills it is cut there.
    pub fn sewn(tris: &[[P; 3]], ring: bool, seams: &[[P; 2]]) -> Option<Panel> {
        let (mut lo, mut hi) = ([f32::MAX; 2], [f32::MIN; 2]);
        for p in tris.iter().flatten() {
            if !p.iter().all(|x| x.is_finite()) { return None }
            (0..2).for_each(|k| (lo[k], hi[k]) = (lo[k].min(p[k]), hi[k].max(p[k])));
        }
        let size = sub(hi, lo);
        if tris.is_empty() || size[0].min(size[1]) < 1e-4 { return None }
        let cell = (size[0].max(size[1]) / 420.).max(2e-4);
        // Edges one triangle has, by where their ends are.
        let key = |p: P| ((p[0] / 2e-5).round() as i64, (p[1] / 2e-5).round() as i64);
        let mut edges: std::collections::HashMap<_, (P, P, u32)> = Default::default();
        for t in tris {
            for k in 0..3 {
                let (a, b) = (t[k], t[(k + 1) % 3]);
                let (i, j) = (key(a), key(b));
                if i == j { continue }
                edges.entry((i.min(j), i.max(j))).or_insert((a, b, 0)).2 += 1;
            }
        }
        // Up one of a ring's two ends, not across from one to the other.
        let seam = |a: P, b: P| ring && [lo[0], hi[0]].iter().any(|x| (a[0] - x).abs() < size[0] * 2e-3 && (b[0] - x).abs() < size[0] * 2e-3);
        let sewn: std::collections::HashSet<_> = seams.iter().map(|[a, b]| { let (i, j) = (key(*a), key(*b)); (i.min(j), i.max(j)) }).collect();
        let mut rim: Vec<(P, P)> = edges.iter().filter(|(k, e)| e.2 == 1 && !sewn.contains(k) && !seam(e.0, e.1)).map(|(_, e)| (e.0, e.1)).collect();
        // A breath of a visor, a rivet's hole, a lace's: no border is drawn round one so small, the drawing goes on over it and is pierced there.
        let small = small_holes(&rim, size);
        rim.retain(|(a, b)| !small.iter().any(|h| within(*h, *a) && within(*h, *b)));
        let hems = rim.len();
        // Past its seam a ring goes on with its other end.
        let more = |f: &mut dyn FnMut(f32)| if ring { f(-size[0]); f(size[0]) };
        let own = rim.clone();
        more(&mut |d| rim.extend(own.iter().map(|(a, b)| ([a[0] + d, a[1]], [b[0] + d, b[1]])).filter(|(a, b)| a[0].max(b[0]) > lo[0] - cell * 4. && a[0].min(b[0]) < hi[0] + cell * 4.)));
        rim.sort_by(|a, b| a.0[0].total_cmp(&b.0[0]).then(a.0[1].total_cmp(&b.0[1])).then(a.1[0].total_cmp(&b.1[0])).then(a.1[1].total_cmp(&b.1[1])));
        let from = sub(lo, [cell * 2.; 2]);
        let n = [0, 1].map(|k| (size[k] / cell).ceil() as usize + 5);
        let mut on = vec![false; n[0] * n[1]];
        let mut every = tris.to_vec();
        more(&mut |d| every.extend(tris.iter().map(|t| t.map(|p| [p[0] + d, p[1]])).filter(|t| t.iter().any(|p| p[0] > lo[0] - cell * 4. && p[0] < hi[0] + cell * 4.))));
        for t in &every {
            let g = t.map(|p| mul(sub(p, from), 1. / cell));
            let area = (g[1][0] - g[0][0]) * (g[2][1] - g[0][1]) - (g[1][1] - g[0][1]) * (g[2][0] - g[0][0]);
            if area.abs() < 1e-9 { continue }
            let (x0, x1) = (g.iter().map(|p| p[0]).fold(f32::MAX, f32::min).ceil().max(0.) as usize, g.iter().map(|p| p[0]).fold(0., f32::max) as usize);
            let (y0, y1) = (g.iter().map(|p| p[1]).fold(f32::MAX, f32::min).ceil().max(0.) as usize, g.iter().map(|p| p[1]).fold(0., f32::max) as usize);
            for y in y0..=y1.min(n[1] - 1) {
                for x in x0..=x1.min(n[0] - 1) {
                    let p = [x as f32, y as f32];
                    let side = |a: P, b: P| ((b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])) / area;
                    if side(g[0], g[1]) >= -1e-4 && side(g[1], g[2]) >= -1e-4 && side(g[2], g[0]) >= -1e-4 { on[y * n[0] + x] = true }
                }
            }
        }
        for h in &small {
            let c = |k: usize, x: f32, up: bool| { let v = (x - from[k]) / cell; (if up { v.ceil() } else { v.floor() }.max(0.) as usize).min(n[k] - 1) };
            for y in c(1, h[0][1], false)..=c(1, h[1][1], true) { for x in c(0, h[0][0], false)..=c(0, h[1][0], true) { on[y * n[0] + x] = true } }
        }
        if hems > 0 && !sewn.is_empty() {
            // Past a seam it goes on as far as that is the nearest of its edges.
            let mut all = rim.clone();
            all.extend(edges.iter().filter(|(k, e)| e.2 == 1 && sewn.contains(k)).map(|(_, e)| (e.0, e.1)));
            let hem = rim.len();
            let near = Panel::nearest(lo, hi, cell, n, &all);
            on.iter_mut().zip(&near).for_each(|(on, x)| *on |= x.1 != u32::MAX && x.1 as usize >= hem);
        }
        Some(Panel::edged(lo, hi, cell, n, &rim, on, ring))
    }

    /// Between outlines: one in another is a hole.
    pub fn outline(loops: &[Vec<P>]) -> Option<Panel> {
        let (lo, hi) = loops.iter().flatten().fold(([f32::MAX; 2], [f32::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
        let size = sub(hi, lo);
        if !(size[0].min(size[1]) > 1e-4 && size[0].max(size[1]).is_finite()) { return None }
        let cell = (size[0].max(size[1]) / 600.).max(2e-4);
        let rim: Vec<(P, P)> = loops.iter().flat_map(|l| (0..l.len()).map(|i| (l[i], l[(i + 1) % l.len()]))).filter(|(a, b)| a != b).collect();
        let n = [0, 1].map(|k| (size[k] / cell).ceil() as usize + 5);
        let from = sub(lo, [cell * 2.; 2]);
        let mut on = vec![false; n[0] * n[1]];
        for y in 0..n[1] {
            let v = from[1] + y as f32 * cell;
            let mut at: Vec<f32> = rim.iter().filter(|(a, b)| (a[1] > v) != (b[1] > v)).map(|(a, b)| a[0] + (b[0] - a[0]) * (v - a[1]) / (b[1] - a[1])).collect();
            at.sort_by(f32::total_cmp);
            for x in 0..n[0] {
                let u = from[0] + x as f32 * cell;
                on[y * n[0] + x] = at.partition_point(|a| *a < u) % 2 == 1;
            }
        }
        Some(Panel::edged(lo, hi, cell, n, &rim, on, false))
    }

    /// The nearest of these pieces of edge to each place, and how far it is: handed on from place to place.
    fn nearest(lo: P, hi: P, cell: f32, n: [usize; 2], rim: &[(P, P)]) -> Vec<(f32, u32)> {
        let from = sub(lo, [cell * 2.; 2]);
        let away = |p: P, s: u32| { let (a, b) = rim[s as usize]; let e = sub(b, a); let t = (dot(sub(p, a), e) / dot(e, e).max(1e-14)).clamp(0., 1.); len(sub(p, add(a, mul(e, t)))) };
        let mut near = vec![(f32::MAX, u32::MAX); n[0] * n[1]];
        let place = |x: usize, y: usize| add(from, [x as f32 * cell, y as f32 * cell]);
        for (s, (a, b)) in rim.iter().enumerate() {
            if a[0].max(b[0]) < from[0] || a[0].min(b[0]) > hi[0] + cell * 3. { continue }
            let steps = (len(sub(*b, *a)) / cell).ceil().max(1.) as usize;
            for k in 0..=steps {
                let p = mul(sub(lerp(*a, *b, k as f32 / steps as f32), from), 1. / cell);
                if p[0] < 0. || p[1] < 0. { continue }
                for (dx, dy) in [(0, 0), (1, 0), (0, 1), (1, 1)] {
                    let (x, y) = ((p[0] as usize + dx).min(n[0] - 1), (p[1] as usize + dy).min(n[1] - 1));
                    let d = away(place(x, y), s as u32);
                    if d < near[y * n[0] + x].0 { near[y * n[0] + x] = (d, s as u32) }
                }
            }
        }
        for _ in 0..2 {
            for back in [false, true] {
                for j in 0..n[1] {
                    for i in 0..n[0] {
                        let (x, y) = if back { (n[0] - 1 - i, n[1] - 1 - j) } else { (i, j) };
                        for (dx, dy) in [(-1i32, 0i32), (-1, -1), (0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1)] {
                            let (a, b) = (x as i32 + dx, y as i32 + dy);
                            if a < 0 || b < 0 || a >= n[0] as i32 || b >= n[1] as i32 { continue }
                            let s = near[b as usize * n[0] + a as usize].1;
                            let own = near[y * n[0] + x];
                            if s == u32::MAX || s == own.1 { continue }
                            let d = away(place(x, y), s);
                            if d < own.0 { near[y * n[0] + x] = (d, s) }
                        }
                    }
                }
            }
        }
        near
    }

    /// From its edge's pieces and which places are on it.
    fn edged(lo: P, hi: P, cell: f32, n: [usize; 2], rim: &[(P, P)], on: Vec<bool>, ring: bool) -> Panel {
        let size = sub(hi, lo);
        let from = sub(lo, [cell * 2.; 2]);
        let place = |x: usize, y: usize| add(from, [x as f32 * cell, y as f32 * cell]);
        let near = Panel::nearest(lo, hi, cell, n, rim);
        let deep: Vec<f32> = near.iter().zip(&on).map(|(d, on)| if *on { d.0.min(size[0] + size[1]) } else { -d.0.min(size[0] + size[1]) }).collect();
        let mut out = Panel { lo, hi, cell, n, deep, ring, even: false };
        // Turned over, does it still lie on itself?
        let mid = (lo[0] + hi[0]) / 2.;
        let step = (n[0] * n[1] / 4000).max(1) | 1;
        let (mut odd, mut all) = (0, 0);
        for i in (0..n[0] * n[1]).step_by(step) {
            let p = place(i % n[0], i / n[0]);
            if out.deep(p) > 0. {
                all += 1;
                odd += usize::from((out.deep(p) - out.deep([2. * mid - p[0], p[1]])).abs() > size[0] * 0.03);
            }
        }
        out.even = all > 0 && odd * 50 < all;
        out
    }

    pub fn rect(w: f32, h: f32) -> Panel {
        let (x, y) = (w / 2., h / 2.);
        let c = [[-x, -y], [x, -y], [x, y], [-x, y]];
        Panel::new(&[[c[0], c[1], c[2]], [c[0], c[2], c[3]]], false).expect("has a size")
    }

    pub fn round(w: f32, h: f32) -> Panel {
        let p = |i: usize| { let a = i as f32 / 96. * std::f32::consts::TAU; [a.cos() * w / 2., a.sin() * h / 2.] };
        Panel::new(&(0..96).map(|i| [[0., 0.], p(i), p(i + 1)]).collect::<Vec<_>>(), false).expect("has a size")
    }

    pub fn mid(&self) -> f32 { (self.lo[0] + self.hi[0]) / 2. }

    pub fn deep(&self, p: P) -> f32 {
        let from = sub(self.lo, [self.cell * 2.; 2]);
        let (x, y) = ((p[0] - from[0]) / self.cell, (p[1] - from[1]) / self.cell);
        if !(x >= 0. && y >= 0. && x < (self.n[0] - 1) as f32 && y < (self.n[1] - 1) as f32) { return -1e3 }
        let (i, j) = (x as usize, y as usize);
        let (fx, fy) = (x - i as f32, y - j as f32);
        let g = |i: usize, j: usize| self.deep[j * self.n[0] + i];
        (g(i, j) * (1. - fx) + g(i + 1, j) * fx) * (1. - fy) + (g(i, j + 1) * (1. - fx) + g(i + 1, j + 1) * fx) * fy
    }

    /// Its deepest place, of several as deep the one nearest its middle.
    pub fn heart(&self) -> (P, f32) {
        let from = sub(self.lo, [self.cell * 2.; 2]);
        let mid = self.mid();
        let (wide, tall) = (self.hi[0] - self.lo[0], self.hi[1] - self.lo[1]);
        let most = self.deep.iter().copied().fold(0., f32::max);
        let mut best = (f32::MIN, [mid, 0.], 0.);
        for (i, d) in self.deep.iter().enumerate() {
            let p = add(from, [(i % self.n[0]) as f32 * self.cell, (i / self.n[0]) as f32 * self.cell]);
            if *d < most * 0.96 - self.cell { continue }
            let s = -(p[0] - mid).abs() / wide * 2. - ((p[1] - self.lo[1]) / tall - 0.5).abs() + d / most * 0.1;
            if s > best.0 { best = (s, p, *d) }
        }
        let p = if self.even && (best.1[0] - mid).abs() < wide * 0.02 { [mid, best.1[1]] } else { best.1 };
        (p, self.deep(p).max(0.))
    }

    /// The lines that run `d` in from the edge, each eased, and whether it is closed. Longest first.
    pub fn along(&self, d: f32) -> Vec<(Vec<P>, bool)> {
        let from = sub(self.lo, [self.cell * 2.; 2]);
        let w = self.n[0];
        let at = |x: usize, y: usize| self.deep[y * w + x] - d;
        // Where the line crosses a side of a square: by its lower corner and whether it goes up.
        let cross = |x: usize, y: usize, up: bool| -> P {
            let (a, b) = (at(x, y), if up { at(x, y + 1) } else { at(x + 1, y) });
            let t = (a / (a - b)).clamp(0., 1.);
            add(from, mul(if up { [x as f32, y as f32 + t] } else { [x as f32 + t, y as f32] }, self.cell))
        };
        let mut next: std::collections::BTreeMap<(usize, usize, bool), (usize, usize, bool)> = Default::default();
        for y in 0..self.n[1] - 1 {
            for x in 0..w - 1 {
                let c = [at(x, y), at(x + 1, y), at(x + 1, y + 1), at(x, y + 1)].map(|v| v > 0.);
                let sides = [(x, y, false), (x + 1, y, true), (x, y + 1, false), (x, y, true)];
                // Inside is kept on the left.
                let (outs, ins): (Vec<usize>, Vec<usize>) = ((0..4).filter(|k| c[*k] && !c[(*k + 1) % 4]).collect(), (0..4).filter(|k| !c[*k] && c[(*k + 1) % 4]).collect());
                for (o, i) in outs.iter().zip(&ins) { next.insert(sides[*o], sides[*i]); }
            }
        }
        let starts: std::collections::BTreeSet<_> = next.values().copied().collect();
        let mut lines = Vec::new();
        while let Some(first) = next.keys().find(|k| !starts.contains(k)).or_else(|| next.keys().next()).copied() {
            let mut line = vec![cross(first.0, first.1, first.2)];
            let mut k = first;
            let mut shut = false;
            while let Some(n) = next.remove(&k) {
                if n == first { shut = true; break }
                line.push(cross(n.0, n.1, n.2));
                k = n;
            }
            if line.len() > 3 { lines.push((line, shut)) }
        }
        let mut out: Vec<(Vec<P>, bool)> = lines.into_iter().map(|(l, shut)| (eased(&l, shut, (d * 0.35).max(self.cell * 2.)), shut)).filter(|(l, _)| l.len() > 3).collect();
        out.sort_by(|a, b| long(&b.0, b.1).total_cmp(&long(&a.0, a.1)));
        out
    }
}

pub fn long(l: &[P], shut: bool) -> f32 {
    l.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>() + if shut && l.len() > 1 { len(sub(l[0], l[l.len() - 1])) } else { 0. }
}

/// The same line with its corners rounded by about `by`.
fn eased(l: &[P], shut: bool, by: f32) -> Vec<P> {
    let all = long(l, shut);
    let n = ((all / (by * 0.5)).round() as usize).clamp(8, 4000);
    let mut at = walk(l, shut, n);
    for _ in 0..6 {
        let had = at.clone();
        let k = had.len();
        for i in 0..k {
            if !shut && (i == 0 || i == k - 1) { continue }
            at[i] = add(mul(had[i], 0.5), mul(add(had[(i + k - 1) % k], had[(i + 1) % k]), 0.25));
        }
    }
    at
}

/// `n` places evenly along a line.
pub fn walk(l: &[P], shut: bool, n: usize) -> Vec<P> {
    let all = long(l, shut);
    let k = l.len();
    let count = if shut { n } else { n + 1 };
    let (mut out, mut i, mut past) = (Vec::with_capacity(count), 0, 0f32);
    for s in 0..count {
        let to = all * s as f32 / n as f32;
        loop {
            let (a, b) = (l[i % k], l[(i + 1) % k]);
            let d = len(sub(b, a));
            if past + d >= to || i + 2 >= k + usize::from(shut) {
                out.push(lerp(a, b, if d > 0. { ((to - past) / d).clamp(0., 1.) } else { 0. }));
                break;
            }
            past += d;
            i += 1;
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_panel_knows_its_edge() {
        let p = Panel::rect(0.4, 0.2);
        assert!((p.deep([0., 0.]) - 0.1).abs() < 1e-3 && (p.deep([0.18, 0.]) - 0.02).abs() < 1e-3 && p.deep([0.21, 0.]) < 0.);
        assert!(p.even && !p.ring);
        let l = p.along(0.02);
        assert!(l.len() == 1 && l[0].1, "{}", l.len());
        assert!((long(&l[0].0, true) - 1.04).abs() < 0.05, "{}", long(&l[0].0, true));
        // One that goes round has a line at its top and one at its foot, and none at its seam.
        let c = [[-0.2, -0.1], [0.2, -0.1], [0.2, 0.1], [-0.2, 0.1]];
        let r = Panel::new(&[[c[0], c[1], c[2]], [c[0], c[2], c[3]]], true).unwrap();
        assert!((r.deep([0.199, 0.]) - 0.1).abs() < 2e-3 && r.deep([0.1, 0.101]) < 0., "{}", r.deep([0.199, 0.]));
        let l = r.along(0.02);
        assert!(l.len() == 2 && !l[0].1 && !l[1].1, "{:?}", l.iter().map(|l| (l.0.len(), l.1)).collect::<Vec<_>>());
    }
}
