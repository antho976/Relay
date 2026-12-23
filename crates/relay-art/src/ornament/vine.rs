//! Filigree: a stem that grows over a panel in curls. Each curl is a circle that touches the one it
//! grew from and turns the other way, so the stem goes from one into the next without a corner; the
//! largest that still fits is grown first, until nothing the line could draw fits any more.

use super::ink::*;
use super::Panel;
use std::f32::consts::{PI, TAU};

pub struct Grow {
    /// Half the width of the main stem.
    pub half: f32,
    pub gap: f32,
    /// The radius of the largest curl.
    pub most: f32,
    /// How far in from the edge it stays.
    pub rim: f32,
    /// Leaves in the places the curls leave.
    pub leaves: bool,
    /// A place kept free: a medallion.
    pub free: Option<(P, f32)>,
    pub seed: u32,
}

struct Curl {
    c: P,
    r: f32,
    /// Which one it grew from, and at which angle of that.
    from: Option<(usize, f32)>,
    /// 1 turns left.
    turn: f32,
    kids: Vec<(usize, f32)>,
}

struct Room<'a> {
    panel: &'a Panel,
    g: &'a Grow,
    half: bool,
    mid: f32,
    side: f32,
    cells: std::collections::HashMap<(i32, i32), Vec<usize>>,
}

impl Room<'_> {
    /// How large a circle here may be for the panel's edges alone.
    fn edge(&self, p: P) -> f32 {
        let mut d = self.panel.deep(p) - self.g.rim;
        if self.half { d = d.min(p[0] - self.mid) }
        if self.panel.ring { d = d.min(self.panel.hi[0] - p[0]).min(p[0] - self.panel.lo[0]) }
        if let Some((c, r)) = self.g.free { d = d.min(len(sub(p, c)) - r) }
        d
    }

    fn fits(&self, p: P, r: f32, curls: &[Curl], but: usize) -> bool {
        if self.edge(p) < r { return false }
        let k = |x: f32| (x / self.side).floor() as i32;
        let far = r + self.g.most;
        for i in k(p[0] - far)..=k(p[0] + far) {
            for j in k(p[1] - far)..=k(p[1] + far) {
                if self.cells.get(&(i, j)).is_some_and(|c| c.iter().any(|o| *o != but && len(sub(curls[*o].c, p)) < curls[*o].r + r)) { return false }
            }
        }
        true
    }

    fn put(&mut self, i: usize, c: P) {
        self.cells.entry(((c[0] / self.side).floor() as i32, (c[1] / self.side).floor() as i32)).or_default().push(i);
    }
}

/// The strokes of a panel's filigree.
pub fn vines(panel: &Panel, g: &Grow) -> Vec<Stroke> {
    let mut dice = Dice::new(g.seed);
    let least = (g.half * 2.6 + g.gap).max(g.most * 0.12);
    let half = panel.even;
    let mut room = Room { panel, g, half, mid: panel.mid(), side: g.most * 2., cells: Default::default() };
    let mut curls: Vec<Curl> = Vec::new();
    // Where it starts: the roomiest places first, those by the middle line and low down before others.
    let size = sub(panel.hi, panel.lo);
    let step = (g.most * 0.4).max(size[0].max(size[1]) / 120.);
    let mut seeds: Vec<(f32, P, f32)> = Vec::new();
    let n = [0, 1].map(|k| (size[k] / step) as usize + 1);
    for j in 0..=n[1] {
        for i in 0..=n[0] {
            let p = [panel.lo[0] + i as f32 * step, panel.lo[1] + j as f32 * step];
            let r = room.edge(p).min(g.most);
            if r < least { continue }
            // One that touches the middle line meets its twin there.
            let (p, r) = if half && p[0] - room.mid < g.most * 1.4 { let q = [room.mid + r, p[1]]; (q, room.edge(q).min(r)) } else { (p, r) };
            if r < least { continue }
            seeds.push((r / g.most - (p[1] - panel.lo[1]) / size[1] * 0.25 - (p[0] - room.mid).abs() / size[0] * 0.5, p, r));
        }
    }
    seeds.sort_by(|a, b| b.0.total_cmp(&a.0));
    /// A curl that could be: by its size with a little chance in it.
    #[derive(PartialEq)]
    struct Could { rank: f32, of: usize, a: f32, r: f32 }
    impl Eq for Could {}
    impl PartialOrd for Could { fn partial_cmp(&self, o: &Self) -> Option<std::cmp::Ordering> { Some(self.cmp(o)) } }
    impl Ord for Could { fn cmp(&self, o: &Self) -> std::cmp::Ordering { self.rank.total_cmp(&o.rank).then(o.of.cmp(&self.of)).then(o.a.total_cmp(&self.a)) } }
    let mut heap = std::collections::BinaryHeap::new();
    const ROUND: usize = 28;
    let fit = |room: &Room, curls: &[Curl], of: usize, a: f32, from: f32| -> Option<f32> {
        let c = &curls[of];
        let mut r = from;
        while r >= least {
            if room.fits(add(c.c, mul(way(a), c.r + r)), r * 0.999, curls, of) { return Some(r) }
            r *= 0.88;
        }
        None
    };
    for (_, p, r) in seeds {
        if curls.len() > 2500 { break }
        if !room.fits(p, r * 0.999, &curls, usize::MAX) { continue }
        let turn = if half || dice.roll() > 0.5 { 1. } else { -1. };
        let mut grow = |room: &mut Room, curls: &mut Vec<Curl>, heap: &mut std::collections::BinaryHeap<Could>, one: Curl| {
            let i = curls.len();
            room.put(i, one.c);
            if let Some((k, a)) = one.from { curls[k].kids.push((i, a)) }
            curls.push(one);
            for k in 0..ROUND {
                let a = (k as f32 + dice.roll() * 0.8) / ROUND as f32 * TAU;
                if let Some(r) = fit(room, curls, i, a, g.most * dice.from(0.75, 1.)) { heap.push(Could { rank: r * dice.from(0.8, 1.), of: i, a, r }) }
            }
        };
        grow(&mut room, &mut curls, &mut heap, Curl { c: p, r, from: None, turn, kids: Vec::new() });
        while let Some(c) = heap.pop() {
            if curls.len() > 2500 { break }
            // Something may stand there by now.
            let Some(r) = fit(&room, &curls, c.of, c.a, c.r) else { continue };
            if r < c.r * 0.97 { heap.push(Could { rank: r * 0.9, r, ..c }); continue }
            let up = &curls[c.of];
            let one = Curl { c: add(up.c, mul(way(c.a), up.r + r)), r, from: Some((c.of, c.a)), turn: -up.turn, kids: Vec::new() };
            grow(&mut room, &mut curls, &mut heap, one);
        }
    }
    // ---- drawn
    let mut out: Vec<Stroke> = Vec::new();
    let turned = |a: f32, t: f32| (a * t).rem_euclid(TAU);
    for c in &curls {
        let w = g.half * (c.r / g.most).sqrt().clamp(0.5, 1.);
        let ring = c.r - g.gap / 2. - w;
        if ring <= w * 0.6 {
            out.push(Stroke::dot(c.c, (c.r - g.gap / 2.).max(g.half * 0.5)));
            continue;
        }
        // Where the stem comes in, and round from there.
        let start = match c.from { Some((_, a)) => a + PI, None if half => PI, None => dice.from(0., TAU) };
        let at = |a: f32, r: f32| add(c.c, mul(way(start + a * c.turn), r));
        // From the curl it grew from, over the gap between them, in one bend.
        if let Some((k, a)) = c.from {
            let up = &curls[k];
            let uw = g.half * (up.r / g.most).sqrt().clamp(0.5, 1.);
            let ur = up.r - g.gap / 2. - uw;
            let (d, e) = ((c.r / up.r * 0.7).clamp(0.12, 0.6), 0.65f32);
            let (p, q) = (add(up.c, mul(way(a - d * up.turn), ur)), at(e, ring));
            let (dp, dq) = (mul(left(way(a - d * up.turn)), up.turn), mul(left(way(start + e * c.turn)), c.turn));
            let l = len(sub(q, p)) * 1.1;
            let pts = (0..=10).map(|i| {
                let t = i as f32 / 10.;
                let (t2, t3) = (t * t, t * t * t);
                add(add(mul(p, 2. * t3 - 3. * t2 + 1.), mul(dp, l * (t3 - 2. * t2 + t))), add(mul(q, 3. * t2 - 2. * t3), mul(dq, l * (t3 - t2))))
            }).collect();
            out.push(Stroke::taper(pts, w.min(uw), w));
        } else if half {
            // The first two grow from one stem on the middle line.
            out.push(Stroke::taper((0..=6).map(|i| at(i as f32 / 6. * 0.7 - 0.05, ring + (1. - i as f32 / 6.) * (g.gap / 2. + w))).collect(), w, w));
        }
        // As far round as its last branch, at its full size.
        let last = c.kids.iter().map(|(_, a)| turned(a - start, c.turn)).filter(|a| *a < TAU * 0.92).fold(0f32, f32::max);
        if last > 0.8 {
            let n = (last * 7.) as usize + 2;
            out.push(Stroke::taper((0..=n).map(|i| at(0.6 + (last - 0.7f32).max(0.) * i as f32 / n as f32, ring)).collect(), w, w * 0.6));
        }
        // And in to its middle, with room between its turns.
        let turns = (ring / (2. * w + g.gap) * 0.62).clamp(0.55, 2.1);
        let sweep = turns * TAU;
        let bud = (w * 1.55).min(ring * 0.5);
        let n = (sweep * 6.) as usize + 6;
        let end = bud * 1.05;
        out.push(Stroke { at: (0..=n).map(|i| {
            let t = i as f32 / n as f32;
            (at(0.6 + sweep * t, ring + (end - ring) * t.powf(0.85)), w * (1. - 0.4 * t))
        }).collect(), over: false });
        let middle = c.c;
        // In the middle a bud, and in a large one a flower.
        if ring > g.half * 13. {
            let petal = (ring * 0.17).max(bud * 1.3);
            for k in 0..6 {
                let a = start + k as f32 / 6. * TAU;
                out.push(Stroke::leaf(add(middle, mul(way(a), petal * 0.35)), add(middle, mul(way(a), petal * 1.5)), petal * 0.36, 0.06));
            }
            out.push(Stroke::dot(middle, petal * 0.36));
        } else {
            out.push(Stroke::dot(middle, bud));
        }
        // Leaves on the outside of the turn, where it has the room of its own circle.
        if g.leaves && ring > g.half * 9. {
            let n = 3 + (ring / g.half / 9.) as usize;
            for k in 0..n {
                let a = 1.1 + (sweep.min(TAU) - 1.6) * k as f32 / n as f32;
                let t = (a - 0.6) / sweep;
                let r = ring + (end - ring) * t.powf(0.85);
                let l = (ring * 0.36).min(r * 0.6);
                out.push(Stroke::leaf(at(a, r), at(a + l / r * 1.1, r - l * 0.62), w * 1.05, 0.16 * -c.turn));
            }
        }
    }
    if half {
        let mid = room.mid;
        let twin: Vec<Stroke> = out.iter().map(|s| s.mapped(|p| [2. * mid - p[0], p[1]], 1.)).collect();
        out.extend(twin);
    }
    out
}

/// Leaves and buds in what room is left between the lines: the largest first.
pub fn filled(d: &mut Drawn, panel: &Panel, g: &Grow) -> Vec<Stroke> {
    let (w, h) = (d.n[0], d.n[1]);
    let least = g.half * 1.1 + g.gap;
    let place = |i: usize| add(d.lo, [(i % w) as f32 * d.cell, (i / w) as f32 * d.cell]);
    let mid = panel.mid();
    let mut spots: Vec<(f32, P)> = Vec::new();
    for y in 1..h.saturating_sub(1) {
        for x in 1..w - 1 {
            let i = y * w + x;
            let v = d.off[i];
            // Where it is nowhere farther from a line than here.
            if v < least || d.off[i - 1] > v || d.off[i + 1] >= v || d.off[i - w] > v || d.off[i + w] >= v { continue }
            let p = place(i);
            // Its left half is its right half turned over.
            if panel.even && p[0] < mid - d.cell { continue }
            if panel.deep(p) - g.rim > g.half * 0.6 && g.free.is_none_or(|(c, r)| len(sub(p, c)) > r) { spots.push((v, p)) }
        }
    }
    spots.sort_by(|a, b| b.0.total_cmp(&a.0).then(a.1[0].total_cmp(&b.1[0])).then(a.1[1].total_cmp(&b.1[1])));
    let mut had: Vec<(P, f32)> = Vec::new();
    let mut out = Vec::new();
    for (v, p) in spots {
        // On the middle line it stands on it.
        let p = if panel.even && p[0] - mid < v * 0.8 { [mid, p[1]] } else { p };
        if had.iter().any(|(q, r)| len(sub(*q, p)) < r + v * 0.6) { continue }
        had.push((p, v));
        let r = (v - g.gap).min(panel.deep(p) - g.rim).min(g.half * 2.4);
        if v < g.half * 3. + g.gap || panel.even && p[0] == mid {
            out.push(Stroke::dot(p, r));
            continue;
        }
        // From the nearest line away into the room.
        let e = d.cell * 2.;
        let up = unit([d.off([p[0] + e, p[1]]) - d.off([p[0] - e, p[1]]) + 1e-6, d.off([p[0], p[1] + e]) - d.off([p[0], p[1] - e])]);
        let mut q = p;
        for _ in 0..24 {
            let s = d.off(q);
            if s <= 0. { break }
            let f = [d.off([q[0] + e, q[1]]) - d.off([q[0] - e, q[1]]), d.off([q[0], q[1] + e]) - d.off([q[0], q[1] - e])];
            q = sub(q, mul(if len(f) > 1e-7 { unit(f) } else { up }, s.max(d.cell)));
        }
        let to = add(p, mul(unit(sub(p, q)), r * 0.7));
        out.push(Stroke::leaf(q, to, r.max(g.half * 0.8), 0.12));
    }
    if panel.even {
        let twin: Vec<Stroke> = out.iter().map(|s| s.mapped(|p| [2. * mid - p[0], p[1]], 1.)).collect();
        out.extend(twin);
    }
    d.draw(&out, g.half, 0.);
    out
}
