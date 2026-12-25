//! A few hundred points joined by faces of four sides, and the smooth surface they stand for
//! (Catmull and Clark's). Half of a thing with two like sides is held: points at x = 0 are in
//! its middle, and there the surface goes on as if the other half were there.
//!
//! How the faces are cut is worked out once ([`Net`]); points then go through it as often as a
//! shape needs, `N` numbers each: a place first, and what goes along with it.

use relay_mesh::math::{add, cross, mul, sub, unit, V3};
use std::collections::HashMap;

/// An edge: its ends, the first face it is of, and the second if there is one.
#[derive(Debug, Clone, Copy)]
struct Side { a: u32, b: u32, f: u32, g: Option<u32>, in_mid: bool }

#[derive(Debug, Clone, Default)]
pub struct Net {
    pub faces: Vec<Vec<u32>>,
    /// Points in the middle.
    pub mid: Vec<bool>,
    sides: Vec<Side>,
    of: HashMap<(u32, u32), u32>,
}

fn sum<const N: usize>(a: &mut [f32; N], b: &[f32; N], by: f32) {
    (0..N).for_each(|k| a[k] += b[k] * by);
}

impl Net {
    pub fn new(faces: Vec<Vec<u32>>, mid: Vec<bool>) -> Net {
        let mut sides: Vec<Side> = Vec::with_capacity(faces.len() * 2);
        let mut of: HashMap<(u32, u32), u32> = HashMap::with_capacity(faces.len() * 2);
        for (i, f) in faces.iter().enumerate() {
            for k in 0..f.len() {
                let (a, b) = (f[k], f[(k + 1) % f.len()]);
                let e = (a.min(b), a.max(b));
                match of.get(&e) {
                    Some(s) => sides[*s as usize].g = Some(i as u32),
                    None => { of.insert(e, sides.len() as u32); sides.push(Side { a: e.0, b: e.1, f: i as u32, g: None, in_mid: false }) }
                }
            }
        }
        sides.iter_mut().for_each(|s| s.in_mid = s.g.is_none() && mid[s.a as usize] && mid[s.b as usize]);
        Net { faces, mid, sides, of }
    }

    pub fn points(&self) -> usize {
        self.mid.len()
    }

    /// Its edges, each once.
    pub fn edges(&self) -> impl Iterator<Item = (u32, u32)> + '_ { self.sides.iter().map(|s| (s.a, s.b)) }

    /// The point an edge is cut at, in the finer net.
    pub fn half(&self, a: u32, b: u32) -> u32 {
        (self.points() + self.of.get(&(a.min(b), a.max(b))).copied().unwrap_or(0) as usize) as u32
    }

    /// The point in a face's middle, in the finer net.
    pub fn heart(&self, f: usize) -> u32 {
        (self.points() + self.sides.len() + f) as u32
    }

    /// Each face cut in as many as it has corners, those of face 0 first. The points it had keep their numbers.
    pub fn finer(&self) -> Net {
        let mut mid = self.mid.clone();
        mid.extend(self.sides.iter().map(|s| s.in_mid));
        mid.resize(self.points() + self.sides.len() + self.faces.len(), false);
        let mut faces = Vec::with_capacity(self.faces.iter().map(Vec::len).sum());
        for (i, f) in self.faces.iter().enumerate() {
            let e = |k: usize| self.half(f[k], f[(k + 1) % f.len()]);
            for k in 0..f.len() {
                faces.push(vec![f[k], e(k), self.heart(i), e((k + f.len() - 1) % f.len())]);
            }
        }
        Net::new(faces, mid)
    }

    /// Where the finer net's points lie.
    pub fn cut<const N: usize>(&self, at: &[[f32; N]]) -> Vec<[f32; N]> {
        let n = self.points();
        let hearts: Vec<[f32; N]> = self.faces.iter().map(|f| { let mut m = [0.; N]; f.iter().for_each(|v| sum(&mut m, &at[*v as usize], 1. / f.len() as f32)); m }).collect();
        // Round each point: its faces' middles, its edges' middles, how many of each; its open edges' other ends.
        struct Round<const N: usize> { f: [f32; N], nf: f32, e: [f32; N], ne: f32, open: [f32; N], no: u32 }
        let mut round: Vec<Round<N>> = (0..n).map(|_| Round { f: [0.; N], nf: 0., e: [0.; N], ne: 0., open: [0.; N], no: 0 }).collect();
        for (f, m) in self.faces.iter().zip(&hearts) {
            for v in f { let r = &mut round[*v as usize]; sum(&mut r.f, m, 1.); r.nf += 1.; }
        }
        let mut edge = Vec::with_capacity(self.sides.len());
        for s in &self.sides {
            let (a, b) = (&at[s.a as usize], &at[s.b as usize]);
            let mut m = [0.; N];
            sum(&mut m, a, 0.5);
            sum(&mut m, b, 0.5);
            for (v, o) in [(s.a, b), (s.b, a)] {
                let r = &mut round[v as usize];
                // Beside the middle, what is off it is there twice.
                let k = if self.mid[v as usize] && !s.in_mid { 2. } else { 1. };
                sum(&mut r.e, &m, k);
                r.ne += k;
                if s.g.is_none() && !s.in_mid { sum(&mut r.open, o, 1.); r.no += 1; }
            }
            let mut p = [0.; N];
            match s.g {
                Some(g) => { sum(&mut p, &m, 0.5); sum(&mut p, &hearts[s.f as usize], 0.25); sum(&mut p, &hearts[g as usize], 0.25) }
                None if s.in_mid => { sum(&mut p, &m, 0.5); sum(&mut p, &hearts[s.f as usize], 0.5); p[0] = 0. }
                None => p = m,
            }
            edge.push(p);
        }
        let mut out = Vec::with_capacity(n + edge.len() + hearts.len());
        for (v, r) in round.iter().enumerate() {
            let own = &at[v];
            let mut p = [0.; N];
            if r.no >= 1 {
                // On an open rim, the rim's own curve. One that ends in the middle goes on over there.
                sum(&mut p, own, 0.75);
                sum(&mut p, &r.open, 0.25 / r.no as f32);
            } else if r.nf > 0. {
                let n = r.ne;
                sum(&mut p, &r.f, 1. / (r.nf * n));
                sum(&mut p, &r.e, 2. / (r.ne * n));
                sum(&mut p, own, (n - 3.) / n);
            } else {
                p = *own;
            }
            if self.mid[v] { p[0] = 0. }
            out.push(p);
        }
        out.extend(edge);
        out.extend(hearts);
        out
    }

    /// Where each point comes to lie when the net is made finer without end. Faces have four sides here.
    pub fn limit<const N: usize>(&self, at: &[[f32; N]]) -> Vec<[f32; N]> {
        let n = self.points();
        // Neighbours along edges and across faces, how many, and an open rim's.
        let mut near = vec![([0f32; N], 0f32, [0f32; N]); n];
        let mut open = vec![([0f32; N], 0u32); n];
        for s in &self.sides {
            for (v, o) in [(s.a, s.b), (s.b, s.a)] {
                let k = if self.mid[v as usize] && !s.in_mid { 2. } else { 1. };
                sum(&mut near[v as usize].0, &at[o as usize], k);
                near[v as usize].1 += k;
                if s.g.is_none() && !s.in_mid { sum(&mut open[v as usize].0, &at[o as usize], 1.); open[v as usize].1 += 1 }
            }
        }
        for f in &self.faces {
            for k in 0..f.len() {
                let v = f[k] as usize;
                sum(&mut near[v].2, &at[f[(k + 2) % f.len()] as usize], if self.mid[v] { 2. } else { 1. });
            }
        }
        (0..n).map(|v| {
            let mut p = [0.; N];
            let (e, k, f) = &near[v];
            if open[v].1 > 0 {
                sum(&mut p, &at[v], 2. / 3.);
                sum(&mut p, &open[v].0, 1. / 3. / open[v].1 as f32);
            } else if *k > 0. {
                let all = 1. / (k * (k + 5.));
                sum(&mut p, &at[v], k * k * all);
                sum(&mut p, e, 4. * all);
                sum(&mut p, f, all);
            } else {
                p = at[v];
            }
            if self.mid[v] { p[0] = 0. }
            p
        }).collect()
    }
}

/// A net and the finer ones that follow from it, the coarsest first.
pub struct Nets(pub Vec<Net>);

impl Nets {
    pub fn new(first: Net, levels: usize) -> Nets {
        let mut all = vec![first];
        for _ in 0..levels { let n = all[all.len() - 1].finer(); all.push(n) }
        Nets(all)
    }

    /// The smooth surface at the finest net's points. Those of a coarser one are its first.
    pub fn smooth<const N: usize>(&self, at: &[[f32; N]]) -> Vec<[f32; N]> {
        let last = self.0.len() - 1;
        let mut p = self.0[0].cut(at);
        for n in &self.0[1..last] { p = n.cut(&p) }
        self.0[last].limit(&p)
    }

    /// Points for the first net that make the smooth surface go through `on`.
    pub fn through(&self, on: &[V3], rounds: usize) -> Vec<V3> {
        let mut c = on.to_vec();
        for _ in 0..rounds {
            let got = self.0[1].limit(&self.0[0].cut(&c));
            for (v, p) in c.iter_mut().enumerate() {
                (0..3).for_each(|k| p[k] += on[v][k] - got[v][k]);
            }
        }
        c
    }

    /// The points of the finest net along a line of the first one's.
    pub fn chain(&self, line: &[u32]) -> Vec<u32> {
        self.0[..self.0.len() - 1].iter().fold(line.to_vec(), |l, n| {
            let mut out: Vec<u32> = l.windows(2).flat_map(|w| [w[0], n.half(w[0], w[1])]).collect();
            out.extend(l.last());
            out
        })
    }

    /// For each net but the finest, how far flat faces of it miss the smooth surface in each face of the first.
    pub fn misses(&self, at: &[V3]) -> Vec<Vec<f32>> {
        let mut first: Vec<u32> = (0..self.0[0].faces.len() as u32).collect();
        let far = |a: V3, b: V3| { let d = sub(a, b); (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]).sqrt() };
        self.0[..self.0.len() - 1].iter().map(|n| {
            let mut most = vec![0f32; self.0[0].faces.len()];
            let mut next = Vec::with_capacity(first.len() * 4);
            for (i, f) in n.faces.iter().enumerate() {
                let o = first[i];
                let m = mul(f.iter().fold([0.; 3], |s, v| add(s, at[*v as usize])), 1. / f.len() as f32);
                let mut d = far(at[n.heart(i) as usize], m);
                for k in 0..f.len() {
                    let (a, b) = (f[k], f[(k + 1) % f.len()]);
                    d = d.max(far(at[n.half(a, b) as usize], mul(add(at[a as usize], at[b as usize]), 0.5)));
                    next.push(o);
                }
                most[o as usize] = most[o as usize].max(d);
            }
            first = next;
            most
        }).collect()
    }

    /// Triangles, a face of the first net cut as finely as `level` says (up to the finest net), and
    /// joined to coarser ones beside it without a gap. Gives each with the face of the first net it is of.
    pub fn tris(&self, at: &[V3], level: &dyn Fn(usize) -> usize) -> Vec<([u32; 3], u32)> {
        let last = self.0.len() - 1;
        // Faces still to be cut or drawn, by net, with the first net's face they are of.
        let mut now: Vec<(u32, u32)> = (0..self.0[0].faces.len() as u32).map(|f| (f, f)).collect();
        let mut leaves: Vec<(usize, u32, u32)> = Vec::new();
        // Edges cut on each net.
        let mut parted: Vec<std::collections::HashSet<(u32, u32)>> = vec![Default::default(); last + 1];
        for k in 0..=last {
            let net = &self.0[k];
            let mut from = Vec::with_capacity(net.faces.len() + 1);
            let mut n = 0u32;
            net.faces.iter().for_each(|f| { from.push(n); n += f.len() as u32 });
            let mut next = Vec::new();
            for (f, first) in now {
                if k < last && k < level(first as usize) {
                    let v = &net.faces[f as usize];
                    for i in 0..v.len() {
                        let (a, b) = (v[i], v[(i + 1) % v.len()]);
                        parted[k].insert((a.min(b), a.max(b)));
                        next.push((from[f as usize] + i as u32, first));
                    }
                } else {
                    leaves.push((k, f, first));
                }
            }
            now = next;
        }
        fn along(n: &Nets, parted: &[std::collections::HashSet<(u32, u32)>], k: usize, a: u32, b: u32, out: &mut Vec<u32>) {
            if parted[k].contains(&(a.min(b), a.max(b))) {
                let m = n.0[k].half(a, b);
                along(n, parted, k + 1, a, m, out);
                along(n, parted, k + 1, m, b, out);
            } else {
                out.push(a);
            }
        }
        let far = |a: u32, b: u32| { let d = sub(at[a as usize], at[b as usize]); d[0] * d[0] + d[1] * d[1] + d[2] * d[2] };
        let mut out = Vec::with_capacity(leaves.len() * 2);
        for (k, f, first) in leaves {
            let v = &self.0[k].faces[f as usize];
            let mut p = Vec::with_capacity(8);
            for i in 0..v.len() { along(self, &parted, k, v[i], v[(i + 1) % v.len()], &mut p) }
            match p.len() {
                3 => out.push(([p[0], p[1], p[2]], first)),
                4 if far(p[1], p[3]) < far(p[0], p[2]) * 0.98 => out.extend([([p[0], p[1], p[3]], first), ([p[1], p[2], p[3]], first)]),
                4 => out.extend([([p[0], p[1], p[2]], first), ([p[0], p[2], p[3]], first)]),
                // Round its middle, which the finer net has.
                n if k < last => { let h = self.0[k].heart(f as usize); (0..n).for_each(|i| out.push(([h, p[i], p[(i + 1) % n]], first))) }
                n => (2..n).for_each(|i| out.push(([p[0], p[i - 1], p[i]], first))),
            }
        }
        out
    }
}

/// How each point of some triangles faces, those at x = 0 straight along the middle.
pub fn normals(at: &[V3], tris: &[[u32; 3]]) -> Vec<V3> {
    let mut n = vec![[0f32; 3]; at.len()];
    for t in tris {
        let [a, b, c] = t.map(|v| at[v as usize]);
        let up = cross(sub(b, a), sub(c, a));
        t.iter().for_each(|v| n[*v as usize] = add(n[*v as usize], up));
    }
    n.iter().zip(at).map(|(n, p)| unit(if p[0].abs() < 1e-7 { [0., n[1], n[2]] } else { *n })).collect()
}

/// A cage as it is written: `v name x y z`; `g` and rows of names, each row joined to the next by faces;
/// `f a b c ..` one face; `z a b c / d e f g` two lines of points joined, whatever each has.
pub struct Written {
    pub names: Vec<String>,
    pub at: Vec<V3>,
    pub faces: Vec<Vec<u32>>,
}

pub fn read(text: &str) -> Result<Written, String> {
    let mut w = Written { names: Vec::new(), at: Vec::new(), faces: Vec::new() };
    let mut of: HashMap<&str, u32> = HashMap::new();
    let mut last: Vec<&str> = Vec::new();
    let mut grid = false;
    let mut faces: Vec<Vec<&str>> = Vec::new();
    let mut zips: Vec<(Vec<&str>, Vec<&str>)> = Vec::new();
    for (i, line) in text.lines().enumerate() {
        let line = line.split('#').next().unwrap_or("").trim();
        let mut it = line.split_whitespace();
        let Some(first) = it.next() else { grid = false; continue };
        match first {
            "v" => {
                let name = it.next().ok_or("a point has a name")?;
                let p: Vec<f32> = it.map(|x| x.parse().map_err(|_| format!("line {}: {x} is no number", i + 1))).collect::<Result<_, _>>()?;
                if p.len() != 3 || of.insert(name, w.at.len() as u32).is_some() { return Err(format!("line {}: {name} is said twice or lacks a number", i + 1)) }
                w.names.push(name.into());
                w.at.push([p[0], p[1], p[2]]);
            }
            "g" => { grid = true; last.clear() }
            "f" => faces.push(it.collect()),
            "z" => {
                let all: Vec<&str> = it.collect();
                let k = all.iter().position(|x| *x == "/").ok_or_else(|| format!("line {}: z has two lines", i + 1))?;
                zips.push((all[..k].to_vec(), all[k + 1..].to_vec()));
            }
            _ if grid => {
                let row: Vec<&str> = line.split_whitespace().collect();
                for k in 1..row.len().min(last.len()) {
                    let q = [last[k - 1], last[k], row[k], row[k - 1]];
                    if q.contains(&".") { continue }
                    let mut f: Vec<&str> = Vec::new();
                    q.iter().for_each(|n| if !f.contains(n) { f.push(n) });
                    if f.len() > 2 { faces.push(f) }
                }
                last = row;
            }
            x => return Err(format!("line {}: {x}?", i + 1)),
        }
    }
    let id = |n: &str| of.get(n).copied().ok_or_else(|| format!("no point {n}"));
    for f in faces { w.faces.push(f.into_iter().map(id).collect::<Result<_, _>>()?) }
    for (a, b) in zips {
        let (a, b) = (a.into_iter().map(id).collect::<Result<Vec<_>, _>>()?, b.into_iter().map(id).collect::<Result<Vec<_>, _>>()?);
        let (mut i, mut j) = (0, 0);
        while i + 1 < a.len() || j + 1 < b.len() {
            let (s, t) = ((i as f32 + 1.) / (a.len() - 1).max(1) as f32, (j as f32 + 1.) / (b.len() - 1).max(1) as f32);
            let near = 0.6 / a.len().max(b.len()) as f32;
            if i + 1 < a.len() && j + 1 < b.len() && (s - t).abs() < near {
                w.faces.push(vec![a[i], a[i + 1], b[j + 1], b[j]]);
                (i, j) = (i + 1, j + 1);
            } else if j + 1 == b.len() || i + 1 < a.len() && s < t {
                w.faces.push(vec![a[i], a[i + 1], b[j]]);
                i += 1;
            } else {
                w.faces.push(vec![a[i], b[j + 1], b[j]]);
                j += 1;
            }
        }
    }
    w.orient()?;
    Ok(w)
}

impl Written {
    /// All faces turned the way the first is, and that one so that the whole has its outside outside.
    fn orient(&mut self) -> Result<(), String> {
        let mut of: HashMap<(u32, u32), Vec<usize>> = HashMap::new();
        for (i, f) in self.faces.iter().enumerate() {
            for k in 0..f.len() { let (a, b) = (f[k], f[(k + 1) % f.len()]); of.entry((a.min(b), a.max(b))).or_default().push(i) }
        }
        let say = |v: &[u32]| v.iter().map(|v| self.names[*v as usize].as_str()).collect::<Vec<_>>().join(" ");
        let mut bad: Vec<String> = of.iter().filter(|x| x.1.len() > 2).map(|(e, _)| say(&[e.0, e.1])).collect();
        bad.sort();
        if !bad.is_empty() { return Err(format!("edges of more than two faces: {}", bad.join("; "))) }
        let mut done = vec![false; self.faces.len()];
        let mut todo = vec![0usize];
        done[0] = true;
        while let Some(i) = todo.pop() {
            let f = self.faces[i].clone();
            for k in 0..f.len() {
                let (a, b) = (f[k], f[(k + 1) % f.len()]);
                for j in of[&(a.min(b), a.max(b))].clone() {
                    if done[j] { continue }
                    done[j] = true;
                    let g = &self.faces[j];
                    if (0..g.len()).any(|k| g[k] == a && g[(k + 1) % g.len()] == b) { self.faces[j].reverse() }
                    todo.push(j);
                }
            }
        }
        if let Some(i) = done.iter().position(|d| !d) {
            let names = self.faces[i].iter().map(|v| self.names[*v as usize].as_str()).collect::<Vec<_>>().join(" ");
            return Err(format!("a face is joined to nothing: {names}"));
        }
        let vol: f32 = self.faces.iter().map(|f| {
            let c = mul(f.iter().fold([0.; 3], |s, v| add(s, self.at[*v as usize])), 1. / f.len() as f32);
            (0..f.len()).map(|k| relay_mesh::math::dot(c, cross(self.at[f[k] as usize], self.at[f[(k + 1) % f.len()] as usize]))).sum::<f32>()
        }).sum();
        if vol < 0. { self.faces.iter_mut().for_each(|f| f.reverse()) }
        Ok(())
    }

    /// Open edges, as lines of names: a hole nobody meant shows here.
    pub fn rims(&self) -> Vec<String> {
        let mut of: HashMap<(u32, u32), u32> = HashMap::new();
        for f in &self.faces { for k in 0..f.len() { let (a, b) = (f[k], f[(k + 1) % f.len()]); *of.entry((a.min(b), a.max(b))).or_default() += 1 } }
        let mut out: Vec<String> = of.iter().filter(|(e, n)| **n == 1 && !(self.at[e.0 as usize][0] == 0. && self.at[e.1 as usize][0] == 0.)).map(|(e, _)| format!("{}-{}", self.names[e.0 as usize], self.names[e.1 as usize])).collect();
        out.sort();
        out
    }
}
