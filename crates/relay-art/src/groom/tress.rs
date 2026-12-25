//! Strips as a game's artists lay them: from a dense layer on the skin over locks of a few tufts each to loose hairs and the
//! short fine ones of an edge. Where a strip lies is told by the strands; what is on it is drawn for it, straight down the
//! picture: whole tufts that end in points, or curls seen from the side, none of them cut off by the edge of their strip.

use super::cards::{round_all, rough, Lock, Of};
use super::sheet::{Ink, Sheet};
use super::style::{Comb, Style};
use super::{chance, ease, luck, mix, Groom, Posed, Strands};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// How fine a small lock's hairs are from which on it is no more of the edge of what grows, and at which it is all of it.
const EDGE: [f32; 2] = [0.93, 0.70];

/// A curl seen from the side is as wide as its hairs go round, not as the middle of them does.
const ROUND: f32 = 1.2;

fn flat(v: V3, n: V3) -> V3 { sub(v, mul(n, dot(v, n))) }

/// A picture for strips of one kind: for which width and length it was drawn, metres.
pub(super) struct Drawn { pub of: Of, pub streak: bool, pub wide: f32, pub long: f32 }

/// A groom ready to be laid in strips.
pub(super) struct Laying<'a> {
    pub g: &'a Groom,
    /// The same with no curl in it but one the strips themselves follow, each hair in its lock and as long as what leads it.
    still: Groom,
    /// Hairs of each small lock, and how much it is of the edge.
    own: Vec<Vec<u32>>,
    pub edge: Vec<f32>,
    /// Its curls are on the picture, and a strip goes along the middle of them.
    coiled: bool,
    /// They go round with them.
    winds: bool,
}

impl<'a> Laying<'a> {
    /// `coiled`: its curls on the picture; else the strips themselves go round with them.
    pub fn new(g: &'a Groom, coiled: bool) -> Laying<'a> { Laying::with(g, coiled, !coiled && g.turns() > 0., g.style.wave) }

    /// What lies straight down under the curls and waves of a head, and is no more than hair between them.
    pub fn under(g: &'a Groom) -> Laying<'a> { Laying::with(g, false, false, [0., g.style.wave[1]]) }

    fn with(g: &'a Groom, coiled: bool, winds: bool, wave: [f32; 2]) -> Laying<'a> {
        let mut still = g.clone();
        still.style = Style { wave, curl: if !winds { [0., g.style.curl[1]] } else { g.style.curl }, frizz: 0., ..g.style };
        // On a chin each strip is of hairs beside each other: drawn together to locks they would leave the skin between bare.
        if !g.style.is_scalp() { still.style.clump = [0.; 2] }
        still.roots.iter_mut().for_each(|r| { r.long = 1.; r.loose = false });
        let mut own = vec![Vec::new(); g.locks[1].len()];
        g.roots.iter().enumerate().for_each(|(i, r)| own[r.lock[1] as usize].push(i as u32));
        let edge = own.iter().map(|o: &Vec<u32>| {
            let fine = o.iter().map(|i| g.roots[*i as usize].wide).sum::<f32>() / o.len().max(1) as f32;
            1. - ease((fine - EDGE[1]) / (EDGE[0] - EDGE[1]))
        }).collect();
        Laying { g, still, own, edge, coiled, winds }
    }

    /// Every so many of what is so, `most` at the utmost.
    fn picked(&self, most: usize, so: impl Fn(&super::Root) -> bool) -> Vec<u32> {
        let all: Vec<u32> = (0..self.g.roots.len() as u32).filter(|i| so(&self.g.roots[*i as usize])).collect();
        let many = most.min(all.len());
        (0..many).map(|k| all[k * all.len() / many]).collect()
    }

    /// Out of the head, and below it out from its middle line.
    fn out(&self, p: &Posed, by: usize, u: f32, at: V3) -> V3 {
        let i = ((u * (p.n - 1) as f32) as usize).min(p.n - 1);
        let g = p.ground[by * p.n + i];
        let ground = [g[0], g[1], g[2]];
        let Some(m) = self.g.cap.as_ref().map(|c| c.mid) else { return ground };
        let d = sub(at, m);
        let d = unit([d[0], d[1], d[2].max(-2. * self.g.cm) * if d[2] > 0. { 1. } else { 0.3 }]);
        unit(add(ground, d))
    }

    /// Loose hairs and those of an edge: each strip goes with one hair there is.
    pub fn few(&self, p: &Posed, many: usize, kind: Of) -> Vec<Lock> {
        let g = self.g;
        let cm = g.cm;
        let edge = kind == Of::Short;
        let (brow, scalp) = (matches!(g.style.comb, Comb::Brow), g.style.is_scalp());
        let picked = self.picked(many, |r| {
            let e = self.edge[r.lock[1] as usize];
            if kind == Of::Loose && self.wisp(r) { return true }
            if brow { return true }
            if kind == Of::Mass && !scalp { return !r.loose && r.wide * luck(g.seed, r.lock[1], 97) > 0.55 * e }
            if kind == Of::Mass { return !r.loose && e < 0.5 && !self.wisp(r) }
            if edge { e > 0.25 } else { r.loose && e < 0.5 && g.roots.len() > 100 && r.long * g.style.long > (0.3 * g.style.long).min(4.) }
        });
        if picked.is_empty() { return Vec::new() }
        // As loose and as long as they are, but for their curl: that is on their picture.
        let mut few = self.still.clone();
        few.roots = picked.iter().map(|i| g.roots[*i as usize]).collect();
        let s = few.some(p, &(0..picked.len() as u32).collect::<Vec<_>>());
        s.at.par_chunks_exact(s.n).enumerate().filter_map(|(k, hair)| {
            let i = picked[k];
            let r = &g.roots[i as usize];
            let mut line = hair.to_vec();
            let mut whole: f32 = line.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
            let all = whole;
            if edge || !scalp {
                // Hair that has the skin or a collar in its way turns back there: a strip would be folded, and ends before it.
                let gone = |q: &V3| len(sub(*q, line[0]));
                let far = (0..line.len()).max_by(|a, b| gone(&line[*a]).total_cmp(&gone(&line[*b]))).unwrap_or(0);
                if far + 1 < line.len() && far > 0 { line = super::comb::even(&line[..=far], line.len()); whole = line.windows(2).map(|w| len(sub(w[1], w[0]))).sum() }
            }
            let most = if edge { if brow { whole } else { (2.0 + 2.2 * luck(g.seed, i, 120)) * cm } } else { whole };
            let end = r.long.min(1.) * (most / all.max(1e-9)).min(1.);
            if most < whole { line = super::comb::even(&cut(&line, most), 14) }
            let long = whole.min(most);
            if long < 0.25 * cm { return None }
            // One that turns back on itself in the skin would be a hook on the forehead.
            if edge && !brow && len(sub(line[line.len() - 1], line[0])) < 0.86 * long { return None }
            super::comb::smooth(&mut line, if edge || !scalp { 8 } else { 4 });
            if !self.winds { calm(&mut line, cm) }
            let by = r.by[0] as usize;
            let roll = if edge || !scalp { 0.25 } else { 1.1 } * chance(g.seed, i, 121);
            let wide = if brow { 0.09 + 0.05 * luck(g.seed, i, 122) } else if edge { 0.3 + 0.17 * luck(g.seed, i, 122) } else if kind == Of::Mass && !scalp { ((0.17 + 0.14 * luck(g.seed, i, 122)) * cm).min(0.6 * long) / cm } else { 0.22 + 0.30 * luck(g.seed, i, 122) } * cm * if self.coiled() { 0.2 } else { 1. } + self.coil();
            let n = line.len();
            let wides = (0..n).map(|j| wide * mix(1., 0.6, ease(j as f32 / (n - 1) as f32 * 1.4 - 0.4))).collect();
            let l = self.framed(p, line, wides, end, r.lock[1], by, roll, kind);
            Some(Lock { streak: self.streaked(r.lock[1]), ..l })
        }).collect()
    }

    /// Half as wide as a strip is for one curl, beside what its hairs are apart.
    fn coil(&self) -> f32 { if self.coiled() { 1.3 * ROUND * self.g.style.curl[0] * self.g.cm } else { 0. } }

    pub fn coiled(&self) -> bool { self.coiled }

    /// It hangs in the face by itself: a few hairs, not a lock of the mass.
    fn wisp(&self, r: &super::Root) -> bool { self.g.style.is_scalp() && !matches!(self.g.style.comb, Comb::Rows) && self.g.side[r.by[0] as usize] >= super::comb::WISP }

    fn streaked(&self, lock: u32) -> bool { self.g.look.tint(self.g.seed, 0, lock).streaked() }

    /// With a way across at each place, laid round the head and rolled by so much about itself.
    #[allow(clippy::too_many_arguments)]
    fn framed(&self, p: &Posed, line: Vec<V3>, wide: Vec<f32>, end: f32, mid: u32, by: usize, roll: f32, of: Of) -> Lock {
        let n = line.len();
        let ways: Vec<V3> = (0..n).map(|j| unit(sub(line[(j + 1).min(n - 1)], line[j.max(1) - 1]))).collect();
        let outs: Vec<V3> = (0..n).map(|j| self.out(p, by, end * j as f32 / (n - 1) as f32, line[j])).collect();
        let mut side: Vec<V3> = Vec::with_capacity(n);
        let mut was = unit(cross(ways[0], outs[0]));
        if len(was) < 0.5 { was = [1., 0., 0.] }
        for j in 0..n {
            let a = unit(flat(was, ways[j]));
            let round = cross(ways[j], outs[j]);
            let round = if dot(round, a) < 0. { mul(round, -1.) } else { round };
            let now = unit(flat(add(mul(a, 0.6), mul(round, 0.4)), ways[j]));
            side.push(if len(now) < 0.5 { a } else { now });
            was = side[j];
        }
        for _ in 0..4 { for j in 1..n - 1 { let s = add(mul(side[j], 2.), add(side[j - 1], side[j + 1])); side[j] = unit(flat(s, ways[j])) } }
        // Flat on the skin where it begins, whatever it does after.
        let (mut sides, mut up) = (Vec::with_capacity(n), Vec::with_capacity(n));
        for j in 0..n {
            let a = roll * ease(j as f32 / (n - 1) as f32 * 4.);
            let u = cross(side[j], ways[j]);
            let u = if dot(u, outs[j]) < 0. { mul(u, -1.) } else { u };
            sides.push(unit(add(mul(side[j], a.cos()), mul(u, a.sin()))));
            up.push(unit(sub(mul(u, a.cos()), mul(side[j], a.sin()))));
        }
        let out = (0..n).map(|j| unit(add(flat(outs[j], ways[j]), mul(up[j], 0.35)))).collect();
        Lock { line, side: sides, up, out, wide, end, streak: false, dense: 1., edge: 0., mid, tone: [0.; 3], of, lead: 0., skip: 0., bulge: Vec::new() }
    }

    /// Strips of the mass, or of what is under it: `of` says which small locks go on which.
    pub fn many(&self, p: &Posed, of: &[u32], many: usize, kind: Of) -> Vec<Lock> {
        let g = self.g;
        let cm = g.cm;
        let mut locks: Vec<Vec<u32>> = vec![Vec::new(); many];
        of.iter().enumerate().filter(|x| *x.1 != u32::MAX && self.edge[x.0] < if kind == Of::Under { 0.25 } else { 0.5 } && !self.wisp(&g.locks[1][x.0]) && !self.own[x.0].is_empty()).for_each(|(i, k)| locks[*k as usize].push(i as u32));
        // Of each curl that is wound the first is the band itself, of all its hairs; the others are what comes loose of it.
        let mut bands = vec![false; many];
        if self.winds && g.style.curls > 0. && kind == Of::Mass {
            let mut first: std::collections::BTreeMap<u32, usize> = Default::default();
            locks.iter().enumerate().filter(|x| !x.1.is_empty()).for_each(|(k, l)| { first.entry(g.locks[1][l[0] as usize].lock[0]).or_insert(k); });
            let mut all: std::collections::BTreeMap<u32, Vec<u32>> = Default::default();
            locks.iter().flatten().for_each(|i| all.entry(g.locks[1][*i as usize].lock[0]).or_default().push(*i));
            for (l, k) in first { bands[k] = true; locks[k] = all.remove(&l).unwrap_or_default() }
        }
        const EACH: usize = 40;
        let mut from = vec![0usize];
        let mut which: Vec<u32> = Vec::new();
        for l in &locks {
            let all: Vec<u32> = l.iter().flat_map(|i| self.own[*i as usize].iter().copied()).collect();
            let some = EACH.min(all.len());
            which.extend((0..some).map(|k| all[k * all.len() / some]));
            from.push(which.len());
        }
        let hairs: Strands = self.still.some(p, &which);
        let n = hairs.n;
        let steps = (24 + (8. * g.waves() + if self.winds { 14. * g.turns() } else { 0. }) as usize).min(n * 2);
        (0..many).into_par_iter().filter(|k| from[k + 1] - from[*k] > 1).map(|k| {
            let own: Vec<usize> = (from[k]..from[k + 1]).collect();
            let mut ends: Vec<f32> = own.iter().map(|i| g.end(which[*i])).collect();
            ends.sort_by(f32::total_cmp);
            let end = ends[ends.len() * 17 / 20];
            let curls = self.winds;
            let place = |i: usize, j: usize| {
                let x = end * j as f32 / (steps - 1) as f32 * (n - 1) as f32;
                super::cards::curve(&hairs.at[i * n..(i + 1) * n], 1., x / (n - 1) as f32)
            };
            let there: Vec<Vec<V3>> = (0..steps).map(|j| own.iter().map(|i| place(*i, j)).collect()).collect();
            let edge = locks[k].iter().map(|i| self.edge[*i as usize]).sum::<f32>() / locks[k].len() as f32;
            let mut line: Vec<V3> = there.iter().map(|t| mul(t.iter().fold([0.; 3], |a, q| add(a, *q)), 1. / t.len() as f32)).collect();
            if !curls { round_all(&mut line); calm(&mut line, cm) }
            let mid = locks[k][0];
            let by = g.locks[1][mid as usize].by[0] as usize;
            let outs = self.out(p, by, 0., line[0]);
            // It begins at the first of its hairs, not at the middle of their roots; but on the edge of what grows short fine ones are before it.
            let along = unit(flat(sub(line[2.min(steps - 1)], line[0]), outs));
            let mut back: Vec<(f32, V3)> = there[0].iter().map(|q| (dot(sub(*q, line[0]), along), *q)).collect();
            back.sort_by(|a, b| a.0.total_cmp(&b.0));
            let first = back[((back.len() - 1) as f32 * mix(0.08, 0.5, (1.6 * edge).min(1.))) as usize];
            // And some reach a little farther than others: two sides of a parting that each end at a line are two boards.
            let far = first.0.clamp(-1.8 * cm, 0.) - 0.28 * cm * luck(g.seed, mid, 126) * (1. - (2. * edge).min(1.)) * if g.style.is_scalp() { 1. } else { 0. };
            if far < -0.1 * cm {
                // On the skin where a hair of it grows, but in its own middle.
                let to = add(line[0], mul(along, far));
                let to = add(to, mul(outs, dot(sub(first.1, to), outs)));
                line.insert(0, to);
                line = super::comb::even(&line, steps);
                super::comb::smooth(&mut line, 2);
            }
            // Its roots are in the skin.
            line[0] = sub(line[0], mul(outs, 0.06 * cm));
            let roll = if kind == Of::Under { 0.1 } else { 0.32 } * chance(g.seed, mid, 121) * if self.coiled() { 4. } else { 0.6 };
            let l = self.framed(p, line, vec![0.; steps], end, mid, by, roll, kind);
            let l = if curls { self.wound(l, &there, &own.iter().map(|i| g.behind(g.roots[which[*i] as usize].lock[1])).collect::<Vec<_>>()) } else { l };
            let mut wide: Vec<f32> = (0..steps).map(|j| {
                let m = there[j].iter().fold([0.; 3], |a, q| add(a, mul(*q, 1. / there[j].len() as f32)));
                (there[j].iter().map(|q| dot(sub(*q, m), l.side[j]).powi(2)).sum::<f32>() / there[j].len() as f32).sqrt() * 2.3
            }).collect();
            for _ in 0..6 { for j in 1..steps - 1 { wide[j] = 0.5 * wide[j] + 0.25 * (wide[j - 1] + wide[j + 1]) } }
            let mut sorted = wide.clone();
            sorted.sort_by(f32::total_cmp);
            let usual = sorted[steps / 2].clamp(0.12 * cm, if kind == Of::Under { 0.9 } else if self.coiled() { 1.2 } else { mix(0.30, 0.74, luck(g.seed, mid, 123).powf(1.6)) } * cm);
            let blunt = self.blunt();
            let coil = self.coil();
            for (j, w) in wide.iter_mut().enumerate() {
                let v = j as f32 / (steps - 1) as f32;
                *w = if coil > 0. { 0.5 * w.min(usual) } else { w.clamp(0.6 * usual, 1.5 * usual) } * if curls { 0.75 } else { 1. } * if blunt { 1. } else { mix(1., if self.coiled() { 1. } else { 0.72 }, ease((v - 0.55) / 0.45)) } + coil;
                // Through the few hairs on the edge one is to see the skin.
                *w *= mix(1., mix(0.55, 1., ease(v * l.long() / (2. * cm))), edge);
            }
            let mut bulge = Vec::new();
            if bands[k] {
                // As wide as leaves some room between one turn and the next.
                let own = mix(0.78, 1.12, luck(g.seed, mid, 124));
                for (j, w) in wide.iter_mut().enumerate() {
                    let u = j as f32 / (steps - 1) as f32;
                    let c = ease((end * u - g.style.curls + 0.10) / 0.22);
                    *w = mix(w.min(0.5 * cm), 0.31 * g.style.curl[1] * cm * own * mix(1., 0.45, ease((u - 0.82) / 0.18)), c);
                    bulge.push(0.42 * c);
                }
            } else if curls { wide.iter_mut().enumerate().for_each(|(j, w)| *w *= mix(1., 0.5, ease((end * j as f32 / (steps - 1) as f32 - g.style.curls + 0.10) / 0.22))) }
            let mut line = l.line.clone();
            // Curls that are on its picture hang no straighter than those that are not.
            if self.coiled() && kind == Of::Mass { sway(&mut line, &l, 0.55 * g.style.curl[0] * cm, 2.6 * g.style.curl[1] * cm, luck(g.seed, mid, 125)) }
            if kind == Of::Under {
                // As deep as there is room, and never in steps: a collar under it would fold it to and fro.
                let mut deep: Vec<f32> = (0..steps).map(|j| {
                    let i = ((end * j as f32 / (steps - 1) as f32 * (p.n - 1) as f32) as usize).min(p.n - 1);
                    (0.45 * p.ground[by * p.n + i][3]).clamp(0., 0.6 * cm) * ease(j as f32 / 4.)
                }).collect();
                for _ in 0..12 { for j in 1..steps - 1 { deep[j] = deep[j].min(0.5 * deep[j] + 0.25 * (deep[j - 1] + deep[j + 1])) } }
                for (j, q) in line.iter_mut().enumerate() { *q = sub(*q, mul(l.out[j], deep[j])) }
            }
            Lock { line, wide, edge, bulge, streak: locks[k].iter().filter(|i| self.streaked(**i)).count() * 2 > locks[k].len(), ..l }
        }).collect()
    }

    /// A strip that goes round with its curl: across it lies the band the curl is wound of, and its face is away from the
    /// middle of the curl. `behind`: how far round each of its hairs is.
    fn wound(&self, l: Lock, there: &[Vec<V3>], behind: &[f32]) -> Lock {
        let n = l.line.len();
        let turn = ((n - 1) as f32 / self.g.turns().max(0.5) * (1. - self.g.style.curls) / 2.).round().max(1.) as usize;
        let mean = behind.iter().sum::<f32>() / behind.len() as f32;
        let ways: Vec<V3> = (0..n).map(|j| unit(sub(l.line[(j + 1).min(n - 1)], l.line[j.max(1) - 1]))).collect();
        let mut side = l.side.clone();
        let mut mid: Vec<V3> = l.line.clone();
        for j in 0..n {
            let r = turn.min(j).min(n - 1 - j);
            mid[j] = mul(l.line[j - r..=j + r].iter().fold([0.; 3], |a, p| add(a, *p)), 1. / (2 * r + 1) as f32);
            let m = mul(there[j].iter().fold([0.; 3], |a, q| add(a, *q)), 1. / there[j].len() as f32);
            let d = flat(there[j].iter().zip(behind).fold([0.; 3], |a, (q, b)| add(a, mul(sub(*q, m), b - mean))), ways[j]);
            // Away from its middle, and beside that along it.
            let out = flat(sub(l.line[j], mid[j]), ways[j]);
            let far = ease(len(out) / (0.5 * self.g.style.curl[0] * self.g.cm).max(1e-6));
            let round = cross(ways[j], unit(out));
            let want = if len(out) < 1e-6 { l.side[j] } else { round };
            let want = if dot(want, d) < 0. { mul(want, -1.) } else { want };
            let was = if j > 0 { side[j - 1] } else { l.side[0] };
            let own = if dot(l.side[j], want) < 0. { mul(l.side[j], -1.) } else { l.side[j] };
            let s = unit(flat(add(mul(own, 1. - far), mul(want, far)), ways[j]));
            side[j] = if len(s) < 0.5 { was } else if dot(s, was) < 0. { mul(s, -1.) } else { s };
        }
        for _ in 0..2 { for j in 1..n - 1 { let s = add(mul(side[j], 2.), add(side[j - 1], side[j + 1])); side[j] = unit(flat(s, ways[j])) } }
        let up: Vec<V3> = (0..n).map(|j| {
            let u = cross(side[j], ways[j]);
            let to = add(mul(l.out[j], 0.15 * self.g.cm), sub(l.line[j], mid[j]));
            if dot(u, to) < 0. { mul(u, -1.) } else { u }
        }).collect();
        let out = (0..n).map(|j| unit(add(mul(l.out[j], 0.6), up[j]))).collect();
        Lock { side, up, out, ..l }
    }

    pub fn blunt(&self) -> bool { self.g.style.cut < 50. && self.g.style.layers < 0.2 }

    /// Pictures for one kind of strip: of the widths and lengths they have, `many` of them, and of each some of its streaks where it has any.
    pub fn pictures(&self, locks: &[Lock], kind: Of, many: usize, size: (usize, usize)) -> Vec<(Drawn, Sheet)> {
        let mut asked: Vec<(Drawn, u32)> = Vec::new();
        for streak in [false, true] {
            let own: Vec<&Lock> = locks.iter().filter(|l| l.of == kind && l.streak == streak).collect();
            if own.is_empty() { continue }
            let some = if own.len() * 6 < locks.len() { many.div_ceil(3) } else { many }.min(own.len());
            let (mut w, mut l): (Vec<f32>, Vec<f32>) = own.iter().map(|l| (l.mean(), l.long())).unzip();
            w.sort_by(f32::total_cmp);
            l.sort_by(f32::total_cmp);
            // Three widths, and as many lengths as there are pictures of each.
            let widths = some.min(3);
            for k in 0..some {
                let (a, b) = (k % widths, k / widths);
                let deep = some.div_ceil(widths);
                let wide = w[((a as f32 + 0.5) / widths as f32 * w.len() as f32) as usize];
                let long = l[(((b + 1) as f32 / deep as f32).min(0.98) * (l.len() - 1) as f32) as usize];
                asked.push((Drawn { of: kind, streak, wide, long }, (k + 40 * streak as usize) as u32 + 100 * kind as u32));
            }
        }
        asked.into_par_iter().map(|(d, n)| { let s = self.picture(&d, n, size); (d, s) }).collect()
    }

    fn picture(&self, d: &Drawn, n: u32, size: (usize, usize)) -> Sheet {
        let g = self.g;
        let s = &g.style;
        let seed = g.seed.wrapping_mul(31).wrapping_add(n * 977 + 13);
        let mut out = Sheet::new(size);
        let (w, h) = (size.0 as f32, size.1 as f32);
        out.long = d.long / h / (2. * d.wide / (0.94 * w));
        // One hair is finer than a pixel: as wide as it can show, and there as much as it covers.
        let real = 0.95 * s.wide * 1e-6 / d.wide * 0.47 * w * if d.of == Of::Short { 0.8 } else { 1. };
        let (half, there) = (real.max(0.55), (real / 0.55).clamp(if matches!(s.comb, Comb::Brow) { 0.8 } else if s.is_scalp() { 0.3 } else { 0.7 }, 1.));
        let across = 1. / real.max(0.35 * half); // hairs side by side over half the picture's width, in pixels
        let full = 0.47 * w * across;
        // How far out it is, from where to where, half its width, how much of it is there.
        type Bit = (f32, [f32; 2], [f32; 2], f32, f32, Ink);
        let mut parts: Vec<Bit> = Vec::new();
        // One hair: where it goes, x from -1 to 1 and how far out from 0 to 1, by the share of the picture's length.
        let mut hair = |i: u32, lock: u32, from: f32, to: f32, steps: usize, at: &dyn Fn(f32) -> [f32; 3], fade: f32| {
            let tint = g.look.tint(seed, i, seed.wrapping_add(lock)).striped(if d.streak { luck(seed, lock, 96) < 0.65 } else { g.look.streak.is_some_and(|s| luck(seed, lock, 96) < 0.5 * s.1) });
            let id = (0.5 + 0.8 * (luck(seed, lock, 93) - 0.5) + 0.6 * (luck(seed, i, 93) - 0.5)).clamp(0., 1.);
            let own = mix(if self.coiled() { 0.72 } else { 0.5 }, 1., luck(seed, i, 95));
            let mut was: Option<[f32; 2]> = None;
            for j in 0..=steps {
                let u = j as f32 / steps as f32;
                let v = mix(from, to, u);
                let [x, deep, lean] = at(v);
                let now = [(0.5 + 0.47 * x) * w, v * h];
                if let Some(a) = was {
                    let (color, glow) = g.look.at(tint, v);
                    let light = mix(if self.coiled() { 0.42 } else { 0.28 }, 1., deep) * mix(0.6, 1., ease(v * d.long / (3.5 * g.cm))) * own * if d.of == Of::Under { 0.6 } else { 1. };
                    let light = if matches!(d.of, Of::Loose | Of::Short) { mix(light, 1., 0.5) } else { light };
                    let thin = 1. - 0.55 * ease((u - 0.65) / 0.35);
                    let ink = Ink { color: mul(color, mix(1., light, if self.coiled() { 0.7 } else if s.is_scalp() { 0.6 } else { 0.4 })), glow, light, id, rough: rough(g), lean };
                    parts.push((deep, a, now, half * thin, there * fade * mix(1., 0.75, ease((u - 0.8) / 0.2)), ink));
                }
                was = (x.abs() < 1.04).then_some(now);
            }
        };
        let per = d.long / g.cm;
        if self.coiled() {
            // Curls side by side and one behind the other, each a band of hairs wound up.
            let r = ROUND * s.curl[0] * g.cm / d.wide;
            let room = (1. - 1.08 * r).max(0.);
            let many = match d.of { Of::Mass => (0.95 / r).floor().clamp(1., 9.), Of::Under => (1.8 / r).round().clamp(2., 14.), _ => 1. } as u32;
            let mut i = 0;
            for c in 0..many {
                let l = |k: u32| luck(seed, c, k);
                let own = 1. + 0.5 * chance(seed, c, 1) * s.untidy.max(0.3);
                let turns = per / (s.curl[1] * own).max(0.2);
                let hand = if l(2) < 0.5 { -1. } else { 1. };
                let (mid, front, begun) = (((c as f32 + 0.5 + 0.7 * (l(3) - 0.5)) / many as f32 * 2. - 1.) * room, if many == 1 { 1. } else { ((c * 7 + 3) % many) as f32 / (many - 1) as f32 }, l(5));
                let end = if self.blunt() { 1. } else { 1. - 0.26 * l(6).powf(1.3) };
                let round = r * own.sqrt() * (0.88 + 0.24 * l(7));
                let hairs = match d.of { Of::Mass => 64, Of::Under => 44, Of::Loose => 20, Of::Short => 9 };
                for _ in 0..hairs {
                    i += 1;
                    let f = |k: u32| luck(seed, i, k);
                    let astray = f(20) < 0.10;
                    let behind = std::f32::consts::TAU * s.band * (chance(seed, i, 21) * 0.55);
                    let wide = round * (0.86 + 0.26 * f(22)) * if astray { 0.6 + 0.8 * f(23) } else { 1. };
                    let off = 0.10 * r * chance(seed, i, 24);
                    let to = end * (1. - 0.30 * f(25).powi(2)) * if astray { 0.6 + 0.4 * f(26) } else { 1. };
                    let from = 0.35 / per * f(27);
                    let slip = if astray { 1.5 * (f(28) - 0.5) } else { 0.25 * (f(28) - 0.5) };
                    let at = |v: f32| {
                        let grown = ease(v * per / 1.2) * mix(1., 0.75, ease((v / end - 0.8) / 0.2));
                        let a = hand * std::f32::consts::TAU * (v * turns + 0.12 * (v * 9. + begun * 6.).sin() + begun) + behind + slip * std::f32::consts::TAU * v;
                        let sway = 0.35 * r * ((v * per / (3.4 * s.curl[1]) + l(8)) * std::f32::consts::TAU).sin();
                        let z = a.cos();
                        [mid + sway + off + wide * grown * a.sin(), (0.35 * front + 0.65 * ease(0.5 + 0.55 * z)).clamp(0., 1.), 0.6 * (mid + 0.8 * a.sin())]
                    };
                    hair(i, c, from, to.min(1.), ((turns * 13.) as usize).clamp(12, 420), &at, if astray { 0.7 } else { 1. });
                }
            }
        } else {
            // Tufts, wider and narrower, one before the other, each to a point of its own.
            let (tufts, cover) = match d.of { Of::Mass => if s.is_scalp() { (6 + (luck(seed, 0, 1) * 3.) as u32, 1.15) } else { (4, 0.75) }, Of::Under => (7, 2.6), Of::Loose => (2, 0.16), Of::Short => (1, if matches!(s.comb, Comb::Brow) { 0.32 } else { 0. }) };
            let (blunt, scalp) = (self.blunt(), s.is_scalp());
            let hairs = if d.of == Of::Short && cover == 0. { 5 + (n % 5) } else { (2. * full * cover * if scalp { 1. } else { 0.85 }) as u32 };
            let clump = 0.5 * (s.clump[0] + s.clump[1]);
            struct Tuft { mid: f32, half: f32, end: f32, deep: f32, ways: [f32; 6] }
            let all: Vec<Tuft> = (0..tufts).map(|t| {
                let l = |k: u32| luck(seed, t, k);
                let half = if d.of == Of::Short { 0.75 } else { (0.75 + 0.9 * l(3)) / tufts as f32 * if d.of == Of::Loose { 2.2 } else { 1.7 } };
                let mid = ((t as f32 + 0.5 + 0.6 * (l(4) - 0.5)) / tufts as f32 * 2. - 1.) * (1. - 1.25 * half).max(0.12);
                let outer = mid.abs();
                let end = if blunt { 1. - 0.02 * l(5) } else if t == tufts / 2 { 1. } else { 1. - (0.10 + 0.22 * outer) * l(5) - 0.10 * outer - 0.35 * s.spike * l(6) * outer };
                Tuft { mid, half, end, deep: ((t * 5 + 2) % tufts) as f32 / (tufts - 1).max(1) as f32, ways: std::array::from_fn(|k| l(10 + k as u32)) }
            }).collect();
            let sides: [f32; 4] = std::array::from_fn(|k| luck(seed, 77, k as u32));
            let sums: Vec<f32> = all.iter().scan(0., |a, t| { *a += t.half; Some(*a) }).collect();
            for i in 0..hairs {
                let f = |k: u32| luck(seed, i, k);
                let t = sums.partition_point(|x| *x < f(20) * sums[sums.len() - 1]).min(all.len() - 1);
                let tuft = &all[t];
                let astray = f(21) < if d.of == Of::Loose { 0.3 } else { 0.05 + 0.4 * s.fly };
                let off = if d.of == Of::Short { 2.2 * f(22) - 1.1 } else { chance(seed, i, 22) * 0.95 }.clamp(-1.2, 1.2);
                let to = if blunt { tuft.end - 0.025 * f(23).powi(2) } else { tuft.end * (1. - if matches!(s.comb, Comb::Brow) { 0.6 } else if d.of == Of::Short { 0.7 } else { if scalp { 0.24 + 0.2 * s.layers } else { 0.45 } } * f(23).powf(1.8)) } * if astray { 0.55 + 0.45 * f(24) } else { 1. };
                let begin = match d.of { Of::Short => 0.55, Of::Loose => 0.3, Of::Under => 0.4, Of::Mass => 0.9 } * f(25).powf(1.4) / per;
                // What grows on a chin has no parting to start from: its hairs begin all along.
                let begin = if matches!(s.comb, Comb::Brow) { 0.45 * f(25) } else if d.of == Of::Short { 0.6 * f(25) } else if scalp { (begin + 0.35 * (tuft.mid + 0.6 * tuft.half * off).powi(2) / per).min(0.45) } else { 0.6 * f(25) };
                let bend = [f(26), f(27), f(28), f(29)];
                let round = (1. - (off / 1.2).powi(2)).sqrt();
                let deep = (0.55 * tuft.deep + 0.45 * round * f(30).sqrt()).clamp(0., 1.);
                let at = |v: f32| {
                    let g = (v / tuft.end).min(1.);
                    // Loose in its tuft where it grows, drawn together to its end.
                    let near = if d.of == Of::Short { mix(0.75, 1.15, v) } else if blunt { mix(1.25, 0.95, ease(v * 2.)) } else { mix(1.25, mix(0.75, 0.45, clump), ease(v * 2.5)) * mix(1., if scalp { 0.16 } else { 0.6 }, ease((g - 0.55) / 0.45).powf(1.2)) };
                    let sway = 0.09 * ((v * (1. + 1.5 * tuft.ways[0]) + tuft.ways[1]) * std::f32::consts::TAU).sin() + 0.05 * ((v * (3. + 3. * tuft.ways[2]) + tuft.ways[3]) * std::f32::consts::TAU).sin();
                    let (sway, own) = (if d.of == Of::Short { 0.3 * sway } else { sway }, 0.030 * ((v * (2. + 4. * bend[0]) + bend[1]) * std::f32::consts::TAU).sin() * ease(v * 4.) + if astray { 0.45 * (bend[2] - 0.5) * ease(v * 1.3) + 0.12 * ((v * (1. + 2. * bend[3]) + bend[0]) * std::f32::consts::TAU).sin() } else { 0. });
                    let x = tuft.mid * mix(1., 0.8, ease((v - 0.4) / 0.6)) + (sway + own) * ease(v * 3.) + tuft.half * near * off;
                    // Its two sides go in and out, and some hairs go by themselves beside it: straight ones are those of a ribbon.
                    let x = if d.of == Of::Mass && scalp {
                        let k = if x < 0. { 0 } else { 2 };
                        let edge = 0.80 + 0.11 * ((v * (2.1 + 1.7 * sides[k]) + sides[k + 1]) * std::f32::consts::TAU).sin() + 0.07 * ((v * (5.3 + 2. * sides[k + 1]) + sides[k]) * std::f32::consts::TAU).sin();
                        x * if astray { 1.1 } else { edge }
                    } else { x };
                    // Never cut off by the side of its strip.
                    let x = if x.abs() > 0.86 { x.signum() * (0.86 + 0.13 * (1. - (-(x.abs() - 0.86) / 0.13).exp())) } else { x };
                    // A band that is wound is round across: its middle is lit, and its sides go back from the light.
                    let deep = if self.winds && d.of == Of::Mass { (deep * mix(1.15, 0.25, ease(x.abs() * 1.15))).min(1.) } else { deep };
                    [x, deep, 0.45 * x + 0.4 * off]
                };
                hair(i, t as u32, begin, to.clamp(begin + 0.05, 1.), 36, &at, if astray { 0.8 } else { 1. });
            }
        }
        parts.sort_by(|a, b| a.0.total_cmp(&b.0));
        parts.iter().for_each(|(_, a, b, half, there, ink)| out.line(*a, *b, *half, *there, ink));
        out.fill();
        out
    }
}

/// Where a collar or a chin pushed a line out it turns sharper than hair does: there, and only there, it is made rounder.
fn calm(line: &mut [V3], cm: f32) {
    for _ in 0..40 {
        let was = line.to_vec();
        let mut done = true;
        for j in 1..was.len() - 1 {
            let (a, b) = (sub(was[j], was[j - 1]), sub(was[j + 1], was[j]));
            let (x, y) = (len(a), len(b));
            if x + y < 1e-9 { continue }
            let bent = len(sub(unit(b), unit(a))) / (0.5 * (x + y)).max(0.4 * cm);
            if bent * cm > 0.8 { done = false; line[j] = lerp(was[j], lerp(was[j - 1], was[j + 1], 0.5), 0.6) }
        }
        if done { break }
    }
}

/// To and fro across a strip and out of it by `far`, once in every `turn` of its length.
fn sway(line: &mut [V3], l: &Lock, far: f32, turn: f32, begun: f32) {
    let mut gone = 0.;
    let was = line.to_vec();
    for j in 1..line.len() {
        gone += len(sub(was[j], was[j - 1]));
        let a = std::f32::consts::TAU * (gone / turn + begun);
        let much = far * ease(gone / turn);
        line[j] = add(was[j], add(mul(l.side[j], much * a.sin()), mul(l.up[j], 0.7 * much * (1.3 * a + 1.).cos())));
    }
}

/// So much of a line, from its beginning.
fn cut(line: &[V3], most: f32) -> Vec<V3> {
    let (mut out, mut gone) = (vec![line[0]], 0.);
    for w in line.windows(2) {
        let l = len(sub(w[1], w[0]));
        if gone + l >= most { out.push(lerp(w[0], w[1], (most - gone) / l.max(1e-9))); break }
        gone += l;
        out.push(w[1]);
    }
    out
}

/// Which of the pictures suits a strip: by luck one of the few of its kind that do best.
pub(super) fn suits(l: &Lock, of: &[Drawn], coiled: bool, luck: f32) -> Option<usize> {
    let far = |d: &Drawn| (l.mean() / d.wide).ln().abs() + if coiled { if d.long < 0.97 * l.long() { 1.5 * (l.long() / d.long).ln() } else { 0.05 * (d.long / l.long()).ln() } } else { 0.4 * (l.long() / d.long).ln().abs() } + if d.streak == l.streak { 0. } else { 9. };
    let mut d: Vec<(f32, usize)> = of.iter().enumerate().filter(|x| x.1.of == l.of).map(|(i, d)| (far(d), i)).collect();
    d.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
    let some = d.iter().take(5).filter(|x| x.0 < d[0].0 + 0.4).count();
    d.get((luck * some as f32) as usize).map(|x| x.1)
}

/// Where the combs are that this is for: what lies on a head or a chin.
pub(super) fn is_for(g: &Groom) -> bool { !g.varied && !matches!(g.style.comb, Comb::Lash) }

/// Half as large as a patch of stubble is, the head's centimetres.
const PATCH: f32 = 0.42;

/// What is shaved is too short for strips of it, and in the skin's own picture a hair of it is finer than a pixel: patches
/// that lie on the skin, some dozens of hairs on each, one a root of every so many.
pub(super) fn shaved(g: &Groom, p: &Posed, many: usize, of: Of) -> Vec<Lock> {
    let n = g.roots.len();
    let many = many.clamp(1, n);
    let mut picked: Vec<u32> = (0..many).map(|k| (k * n / many) as u32).collect();
    let size = PATCH * g.cm;
    let ats: Vec<V3> = g.roots.iter().map(|r| r.at).collect();
    let mut near = super::head::Near::new(size);
    ats.iter().enumerate().for_each(|(i, p)| near.put(*p, i as u32));
    if of == Of::Under {
        // Where a beard thins out a patch would lie alone, a dark blot: its own hairs do there.
        let round: Vec<usize> = picked.par_iter().map(|i| near.nearest::<96>(ats[*i as usize], &ats, |_| true).iter().filter(|x| len(sub(ats[x.1 as usize], ats[*i as usize])) < size).count()).collect();
        let mut usual = round.clone();
        usual.sort_unstable();
        let least = usual[usual.len() / 2] * 6 / 10;
        let mut round = round.iter();
        picked.retain(|_| round.next().is_some_and(|x| *x >= least));
    }
    let s = g.some(p, &picked);
    s.at.par_chunks_exact(s.n).enumerate().map(|(k, hair)| {
        let r = &g.roots[picked[k] as usize];
        let u = p.ground[r.by[0] as usize * p.n];
        let up = unit([u[0], u[1], u[2]]);
        let along = unit(flat(sub(hair[s.n - 1], hair[0]), up));
        let along = if len(along) < 0.5 { unit(flat([0., 0., -1.], up)) } else { along };
        let across = cross(up, along);
        // On the skin at each of its ends, wherever that bends away: as high as the roots nearest there.
        let on = |x: f32, y: f32| -> V3 {
            let q = add(r.at, add(mul(across, x * size), mul(along, y * size)));
            let few = near.nearest::<3>(q, &ats, |_| true);
            let high = if few.is_empty() { 0. } else { few.iter().map(|x| dot(sub(ats[x.1 as usize], q), up)).sum::<f32>() / few.len() as f32 };
            add(q, mul(up, high.clamp(-0.6 * size, 0.6 * size) + 0.035 * g.cm))
        };
        let line: Vec<V3> = [-1., 0., 1.].map(|y| on(0., y)).to_vec();
        let side: Vec<V3> = [-1., 0., 1.].map(|y| unit(sub(on(1., y), on(-1., y)))).to_vec();
        let ups: Vec<V3> = (0..3).map(|j| { let n = cross(side[j], unit(sub(line[(j + 1).min(2)], line[j.max(1) - 1]))); if dot(n, up) < 0. { mul(n, -1.) } else { n } }).collect();
        Lock { line, side, up: ups.clone(), wide: vec![size; 3], end: 0., streak: false, dense: 1., edge: 0., mid: r.lock[1], tone: [0.; 3], of, out: ups, lead: 0., skip: 0., bulge: Vec::new() }
    }).collect()
}

/// Its pictures, with as many hairs to each as grow there where there are so many patches.
pub(super) fn shaven(g: &Groom, many: usize, of: Of) -> Vec<(Drawn, Sheet)> {
    let size = PATCH * g.cm;
    let ats: Vec<V3> = g.roots.iter().map(|r| r.at).collect();
    let mut near = super::head::Near::new(2. * size);
    ats.iter().enumerate().for_each(|(i, p)| near.put(*p, i as u32));
    // So many patches lie over each other as there are of them for its roots.
    let some: Vec<usize> = (0..64).map(|k| { let q = ats[k * ats.len() / 64]; near.nearest::<96>(q, &ats, |_| true).iter().filter(|x| len(sub(ats[x.1 as usize], q)) < size).count() }).collect();
    let grown = some.iter().sum::<usize>() as f32 / some.len() as f32 * 4. / std::f32::consts::PI;
    let over = many as f32 * grown / g.roots.len().max(1) as f32;
    let hairs = (if of == Of::Under { 1.1 } else { 1.7 } * grown / over.max(1.)).clamp(4., 90.) as u32;
    const PX: f32 = 128.;
    (0..5u32).map(|n| {
        let mut out = Sheet::new((PX as usize, PX as usize));
        for i in 0..hairs {
            let f = |k: u32| luck(g.seed + 7 * n, i, 140 + k);
            let long = g.style.long.min(0.45) / (2. * PATCH) * mix(0.35, 0.95, f(0)) * PX;
            // Fewer toward its edges: patches lie over each other, and the last one is to have no border.
            let a = [(0.04 + 0.46 * (f(1) + f(6))) * PX, 0.5 * (f(2) + f(7)) * (PX - long - 2.) + 1.];
            let lean = 0.5 * chance(g.seed + 7 * n, i, 150);
            let (color, glow) = g.look.at(g.look.tint(g.seed, i, n), 0.5);
            let ink = Ink { color, glow, light: mix(0.7, 1., f(3)), id: f(4), rough: rough(g), lean: 0. };
            out.line(a, [a[0] + lean * long, a[1] + long], 0.75, mix(0.8, 1., f(5)), &ink);
        }
        out.fill();
        (Drawn { of, streak: false, wide: size, long: 2. * size }, out)
    }).collect()
}
