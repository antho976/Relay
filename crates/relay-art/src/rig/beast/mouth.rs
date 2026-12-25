//! A beast's skin cut open at the eye and along the lips, and what is inside the mouth: gums,
//! palate, throat, teeth and tongue. It is made of the half with x at 0 or more.

use super::bits::{join, spike, tube};
use super::head::{ease, Head};
use crate::rig::human::head::{lids, Marks};
use crate::rig::human::skin::{edge, Skin};
use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};
use std::collections::{BTreeMap, HashMap};

/// Where the teeth stand: along the upper gum and the lower, from the front to the corner.
#[derive(Debug, Clone, Default)]
pub struct Gums {
    pub up: Vec<V3>,
    pub low: Vec<V3>,
}

/// Of the faces `on`, only those in the largest piece that hangs together by its edges: where an opening runs out thin, a face
/// or two past its corner would be a hole of their own.
fn one(tris: &[[u32; 3]], on: &mut [bool]) {
    let mut beside: HashMap<(u32, u32), Vec<usize>> = HashMap::new();
    for (i, t) in tris.iter().enumerate().filter(|x| on[x.0]) { for k in 0..3 { beside.entry(edge(t[k], t[(k + 1) % 3])).or_default().push(i) } }
    let (mut seen, mut most) = (vec![false; tris.len()], Vec::new());
    for i in 0..tris.len() {
        if !on[i] || seen[i] { continue }
        let mut piece = vec![i];
        seen[i] = true;
        let mut k = 0;
        while let Some(t) = piece.get(k).map(|t| tris[*t]) {
            for e in 0..3 { for j in &beside[&edge(t[e], t[(e + 1) % 3])] { if !seen[*j] { seen[*j] = true; piece.push(*j) } } }
            k += 1;
        }
        if piece.len() > most.len() { most = piece }
    }
    on.fill(false);
    most.into_iter().for_each(|i| on[i] = true);
}

pub fn eyes(s: &mut Skin, h: &Head) -> Marks {
    let (eye, r) = (h.eye(), h.ball());
    let near = |p: V3| if len(sub(p, eye)) < r * 2.4 { h.in_eye(p) } else { -r };
    let (mut over, _) = s.score(&near, 0.07 * r);
    one(&s.tris, &mut over);
    let mut k = 0;
    s.tris.retain(|_| { k += 1; !over[k - 1] });
    s.compact();
    let rims: Vec<(u32, u32)> = s.rims().into_iter().filter(|(a, b)| [a, b].iter().all(|v| { let p = s.at[**v as usize]; p[0] > 1e-6 && len(sub(p, eye)) < r * 2.3 })).collect();
    let mut marks = Marks { lip: vec![0; s.at.len()], lid: vec![None; s.at.len()], inside: vec![None; s.at.len()], wet: Vec::new() };
    lids(s, &mut marks, &rims, eye, h.eye_axes()[2], r);
    marks
}

/// The skin parted along the lips' line, and the mouth behind it. `marks.inside` then says how much
/// each of its places goes with the jaw, `marks.lip` which lip a place on the line is of.
pub fn open(s: &mut Skin, h: &Head, marks: &mut Marks) -> Result<Gums, String> {
    let l = h.long;
    let corner = h.corner();
    let over = |p: V3| { let q = h.of_place(p); if q[1] > corner && (q[2] - h.lips_at(q[1])).abs() < 0.2 { (q[2] - h.lips_at(q[1])) * l } else { f32::NAN } };
    let (mut up, on) = s.score(&over, 0.0022 * l);
    marks.lip.resize(s.at.len(), 0);
    marks.lid.resize(s.at.len(), None);
    marks.inside.resize(s.at.len(), None);
    // Where the cut ends in a triangle, by its own middle.
    for (t, up) in s.tris.iter().zip(&mut up).filter(|(t, _)| t.iter().any(|v| over(s.at[*v as usize]).is_nan())) {
        let c = h.of_place(mul(t.iter().fold([0.; 3], |a, v| add(a, s.at[*v as usize])), 1. / 3.));
        *up = c[2] > h.lips_at(c[1]);
    }
    // A sliver that lies on the line goes with the skin round it, or the line would fork at it.
    let flat: Vec<usize> = (0..s.tris.len()).filter(|t| s.tris[*t].iter().all(|v| on[*v as usize])).collect();
    if !flat.is_empty() {
        let mut beside: HashMap<(u32, u32), Vec<usize>> = HashMap::new();
        for (i, t) in s.tris.iter().enumerate() { for k in 0..3 { if on[t[k] as usize] && on[t[(k + 1) % 3] as usize] { beside.entry(edge(t[k], t[(k + 1) % 3])).or_default().push(i) } } }
        for i in flat {
            let t = s.tris[i];
            let other = (0..3).flat_map(|k| beside[&edge(t[k], t[(k + 1) % 3])].iter()).filter(|j| **j != i).map(|j| if up[*j] { 1 } else { -1 }).sum::<i32>();
            if other != 0 { up[i] = other > 0 }
        }
    }
    // The line: edges with skin over them and under them.
    let mut met: BTreeMap<(u32, u32), u8> = BTreeMap::new();
    for (t, up) in s.tris.iter().zip(&up) {
        for k in 0..3 {
            let (a, b) = (t[k], t[(k + 1) % 3]);
            if on[a as usize] && on[b as usize] { *met.entry(edge(a, b)).or_default() |= if *up { 1 } else { 2 } }
        }
    }
    let mut next: BTreeMap<u32, Vec<u32>> = BTreeMap::new();
    for ((a, b), m) in &met {
        if *m == 3 { next.entry(*a).or_default().push(*b); next.entry(*b).or_default().push(*a) }
    }
    let first = next.keys().copied().filter(|v| s.at[*v as usize][0] < 1e-6).max_by(|a, b| h.of_place(s.at[*a as usize])[1].total_cmp(&h.of_place(s.at[*b as usize])[1])).ok_or("the lips' line does not meet the middle of the face")?;
    // The shortest way along it to the place furthest back.
    let mut from: BTreeMap<u32, u32> = BTreeMap::from([(first, first)]);
    let mut todo = std::collections::VecDeque::from([first]);
    while let Some(v) = todo.pop_front() {
        for w in &next[&v] { if !from.contains_key(w) { from.insert(*w, v); todo.push_back(*w) } }
    }
    let mut chain = vec![from.keys().copied().min_by(|a, b| h.of_place(s.at[*a as usize])[1].total_cmp(&h.of_place(s.at[*b as usize])[1])).unwrap_or(first)];
    while let Some(v) = from.get(chain.last().expect("one")).copied().filter(|v| *v != chain[chain.len() - 1]) { chain.push(v) }
    chain.reverse();
    if chain.len() < 8 || h.of_place(s.at[chain[chain.len() - 1] as usize])[1] > corner + 0.1 {
        return Err(format!("the lips could not be parted: {} places along them, the last {:.2} of the head's length from its back", chain.len(), h.of_place(s.at[chain[chain.len() - 1] as usize])[1]));
    }
    let n = chain.len() - 1;
    // Two of each place but the corner.
    let mut low: HashMap<u32, u32> = HashMap::new();
    for v in &chain[..n] {
        low.insert(*v, s.at.len() as u32);
        // By a hair apart: what is in the very same place becomes one.
        let q = s.at[*v as usize];
        s.at.push(add(q, mul(h.up, -0.0002 * l)));
        marks.lip[*v as usize] = -1;
        marks.lip.push(1);
        marks.lid.push(None);
        marks.inside.push(None);
    }
    // What is on the line and yet not on the way along it is of the lip whose skin it is in.
    for (t, up) in s.tris.iter().zip(&up) {
        for v in t { if on.get(*v as usize) == Some(&true) && marks.lip[*v as usize] == 0 && !low.contains_key(v) && *v != chain[n] { marks.lip[*v as usize] = if *up { -1 } else { 1 } } }
    }
    for (t, up) in s.tris.iter_mut().zip(&up) {
        if !up { t.iter_mut().for_each(|v| if let Some(w) = low.get(v) { *v = *w }) }
    }
    // ---- inside, in rows from each lip to the middle
    let at: Vec<V3> = chain.iter().map(|v| h.of_place(s.at[*v as usize])).collect();
    let mut far = vec![0f32; n + 1];
    for i in 1..=n { far[i] = far[i - 1] + len(sub(at[i], at[i - 1])) }
    let share: Vec<f32> = far.iter().map(|x| x / far[n]).collect();
    // How much each goes with the jaw: as the skin beside it does.
    let goes = |i: usize, low: bool| { let on = 0.5 * ease((at[i][1] - corner) / 0.14); if i == n { 0.5 } else if low { 0.5 + on } else { 0.5 - on } };
    let middle = |i: usize| -> V3 { let t = h.front() - 0.10 + (corner - 0.05 - (h.front() - 0.10)) * share[i]; [0., t, h.lips_at(t)] };
    // (how far in, in shares of the head, or of the way to the middle when over 1; how far from the line, of the room there is)
    const ROWS: [(f32, f32); 7] = [(0.012, 0.03), (0.028, 0.12), (0.034, 0.62), (0.052, 0.24), (0.070, 0.70), (1.5, 0.95), (2., 1.)];
    // A hunter's gum is swollen over each tooth's root and goes down in a point between two.
    let hunts = h.of.fang >= 0.01 && h.of.ear_size[0] > 0.;
    let rooted = |s: f32, low: bool| -> f32 {
        if !hunts { return 0. }
        let one = |t: f32, w: f32| ease(1. - ((s - t) / w).abs());
        let front = [0.025, 0.075, 0.125].iter().map(|t| 0.7 * one(*t, 0.027)).fold(0., f32::max);
        let fang = one(if low { 0.185 } else { 0.225 }, 0.048) * 1.25;
        (0..5).map(|j| one(cheek(j, low), 0.054)).fold(front.max(fang), f32::max)
    };
    let place = |i: usize, k: usize, low: bool| -> V3 {
        let (p, c) = (at[i], middle(i));
        let d = sub(c, p);
        let d = [d[0], d[1], 0.];
        let whole = len(d).max(1e-5);
        let root = rooted(share[i], low) - 0.45;
        let swell = if hunts && (2..4).contains(&k) { 0.0085 * root } else { 0. };
        let far = if ROWS[k].0 > 1. { whole * (ROWS[k].0 - 1.) } else { (ROWS[k].0 - swell).min(whole * (0.1 + 0.8 * (k as f32 + 1.) / 6.)) };
        let q = add(p, mul(d, far / whole));
        let [top, bottom, _] = h.outline(q[1]);
        let m = h.lips_at(q[1]);
        let room = if low { (m - bottom) * 0.50 } else { (top - m) * 0.46 }.min(0.085);
        // Shallow at the corner, where the cheek is.
        let room = room * (0.35 + 0.65 * ease((1. - share[i]) / 0.25));
        [q[0], q[1], m + if low { -1. } else { 1. } * room * (ROWS[k].1 + if hunts && k == 3 { 0.20 * root } else { 0. })]
    };
    let begin = s.tris.len();
    let mut put = |s: &mut Skin, q: V3, jaw: f32| -> u32 {
        s.at.push(h.p(q[0], q[1], q[2]));
        marks.lip.push(0);
        marks.lid.push(None);
        marks.inside.push(Some(jaw));
        s.at.len() as u32 - 1
    };
    let mut gums = Gums::default();
    let corner_v = chain[n];
    let mut sides: Vec<Vec<u32>> = Vec::new();
    for is_low in [false, true] {
        let mut last: Vec<u32> = chain.iter().map(|v| if is_low { *low.get(v).unwrap_or(v) } else { *v }).collect();
        let mut side = vec![corner_v];
        for k in 0..ROWS.len() {
            let row: Vec<u32> = (0..=n).map(|i| {
                let mut q = place(i, k, is_low);
                if i == 0 || k + 1 == ROWS.len() { q[0] = 0. }
                put(s, q, goes(i, is_low))
            }).collect();
            if k == 3 {
                let on: Vec<V3> = row.iter().map(|v| s.at[*v as usize]).collect();
                if is_low { gums.low = on } else { gums.up = on }
            }
            for i in 0..n {
                let (a, b, c, d) = (last[i], last[i + 1], row[i + 1], row[i]);
                // The upper is seen from under it, the lower from over it.
                if is_low { s.tris.extend([[a, b, d], [b, c, d]]) } else { s.tris.extend([[b, a, c], [c, a, d]]) }
            }
            side.push(row[n]);
            last = row;
        }
        sides.push(side);
    }
    // The throat, between the two at the corner: it goes back, and half with the jaw.
    let mut back = vec![corner_v];
    for k in 0..ROWS.len() {
        let (a, b) = (h.of_place(s.at[sides[0][k + 1] as usize]), h.of_place(s.at[sides[1][k + 1] as usize]));
        let q = lerp(a, b, 0.5);
        let t = k as f32 / (ROWS.len() - 1) as f32;
        back.push(put(s, [q[0], q[1] - 0.10 * t, q[2]], 0.5));
    }
    for k in 0..ROWS.len() {
        let (u, v) = (&sides[0], &sides[1]);
        s.tris.extend([[back[k], u[k], back[k + 1]], [back[k + 1], u[k], u[k + 1]], [back[k + 1], v[k], back[k]], [v[k + 1], v[k], back[k + 1]]]);
    }
    // Rows that meet at the middle have triangles with nothing in them.
    let thin = |s: &Skin, t: &[u32; 3]| t[0] == t[1] || t[1] == t[2] || t[0] == t[2] || { let [a, b, c] = t.map(|v| s.at[v as usize]); len(relay_mesh::math::cross(sub(b, a), sub(c, a))) < 1e-12 };
    let kept: Vec<[u32; 3]> = s.tris[begin..].iter().filter(|t| !thin(s, t)).copied().collect();
    s.tris.truncate(begin);
    s.tris.extend(kept);
    marks.wet = (0..s.tris.len()).map(|t| t >= begin).collect();
    Ok(gums)
}

/// Where along the gum the middle of a cheek tooth is.
fn cheek(i: usize, low: bool) -> f32 { 0.36 + 0.105 * i as f32 + if low { 0. } else { 0.03 } }

/// Teeth of the left side, the upper ones and the lower, and half the tongue.
pub fn teeth(h: &Head, g: &Gums) -> (Skin, Skin, Skin) {
    let l = h.long;
    let fang = h.of.fang * l;
    let at = |of: &[V3], t: f32| -> V3 {
        // By how far along the gum it is, from the front.
        let mut far = vec![0f32];
        for w in of.windows(2) { far.push(far[far.len() - 1] + len(sub(w[1], w[0]))) }
        let x = t * far[far.len() - 1];
        let k = far.windows(2).position(|w| x <= w[1]).unwrap_or(of.len() - 2);
        lerp(of[k], of[k + 1], ((x - far[k]) / (far[k + 1] - far[k]).max(1e-9)).clamp(0., 1.))
    };
    let set = |of: &[V3], low: bool| -> Skin {
        let mut s = Skin::default();
        let down = mul(h.up, if low { 1. } else { -1. });
        let root = |t: f32| sub(at(of, t), mul(down, 0.018 * l));
        if fang < 0.01 * l {
            // One who grazes: broad edges in front, a gap, then the cheek's in a row.
            for (t, w) in [(0.05, 0.014), (0.15, 0.014), (0.25, 0.013)] {
                let along = unit(sub(at(of, t + 0.05), at(of, t - 0.04)));
                let line = [root(t), add(root(t), mul(down, 0.030 * l)), add(root(t), mul(down, 0.050 * l))];
                join(&mut s, tube(&line, &[[0.008 * l, w * l], [0.008 * l, w * 1.15 * l], [0.004 * l, w * l]], along, 8));
            }
            return s;
        }
        if h.of.ear_size[0] <= 0. {
            // One with scales: a row of points that lean back, long and short by turns, the longest a quarter of the way in.
            let many = 15;
            for i in 0..many {
                let t = 0.030 + 0.840 * (i as f32 + if low { 0.5 } else { 0. }) / many as f32;
                let k = (0.42 + 0.58 * (1. - ((t - 0.21) / if t < 0.21 { 0.24 } else { 0.95 }).powi(2)).max(0.)) * [1., 0.62, 0.86][i % 3] * if low { 0.80 } else { 1. };
                let along = unit(sub(at(of, t + 0.02), at(of, t - 0.02)));
                let long = fang * k;
                join(&mut s, spike(root(t), unit(add(down, mul(along, -0.10))), mul(along, 0.30), long + 0.018 * l, [0.0050 * l + 0.055 * long, 0.0066 * l + 0.105 * long], 4, 6));
            }
            return s;
        }
        // Three small ones, the fang, then the cheek's: blades, the largest two thirds of the way back.
        for (t, k) in [(0.025, 0.24), (0.075, 0.26), (0.125, 0.34)] {
            join(&mut s, spike(root(t), down, mul(h.ahead, 0.10), fang * k + 0.018 * l, [0.0085 * l, 0.0075 * l], 3, 6));
        }
        let t = if low { 0.185 } else { 0.225 };
        // A boar's fangs are its tusks, which stand outside its lips.
        if h.of.nose[3] < 0.9 * h.of.nose[2] { join(&mut s, spike(root(t), unit(add(down, mul(h.ahead, 0.22))), mul(h.ahead, -0.30), fang * if low { 0.88 } else { 1. } + 0.018 * l, [0.0155 * l, 0.019 * l], 5, 8)) }
        for i in 0..5 {
            let t = cheek(i, low);
            // The front ones stand apart and low, the one that shears is the largest, the last is a grinder.
            let k = [0.17, 0.25, 0.36, 0.52, 0.24][i];
            let (a, b) = (at(of, t - 0.03), at(of, t + 0.03));
            let along = unit(sub(b, a));
            // Long along the jaw and thin across it, each beside the next: a high point, a low one ahead of it and one behind.
            for (off, high, wide) in [(0., 1., 0.024), (-0.020, 0.52, 0.014), (0.024, 0.62, 0.016)] {
                let foot = add(root(t), mul(along, off * l));
                let line = [foot, add(foot, mul(down, 0.018 * l + fang * k * high * 0.45)), add(foot, mul(down, 0.018 * l + fang * k * high))];
                let r = [[0.0095 * l, wide * l], [0.0075 * l, wide * 0.72 * l], [0.0012 * l, 0.0022 * l]];
                join(&mut s, tube(&line, &r, along, 6));
            }
        }
        s
    };
    let (front, corner) = (h.front(), h.corner());
    let n = 7;
    let line: Vec<V3> = (0..=n).map(|i| {
        let t = corner - 0.06 + (front - 0.115 - corner + 0.06) * i as f32 / n as f32;
        let m = h.lips_at(t);
        // Low at its root, over the teeth's feet in its middle, its tip down again.
        h.p(0., t, m - (m - h.outline(t)[1]) * (0.34 - 0.13 * (std::f32::consts::PI * (i as f32 / n as f32)).sin()))
    }).collect();
    let half = |t: f32| h.outline(t)[2];
    let r: Vec<[f32; 2]> = (0..=n).map(|i| {
        let x = i as f32 / n as f32;
        let t = corner - 0.06 + (front - 0.055 - corner) * x;
        let w = (half(t) * 0.58).min(0.060) * (1. - x.powi(6)).max(0.15) * (0.75 + 0.25 * ease(x * 4.));
        [w * l, 0.019 * l * (1. - 0.45 * x) * (1. - x.powi(8)).max(0.2)]
    }).collect();
    // A furrow down its middle.
    let mut tongue = tube(&line, &r, h.up, 12);
    for p in &mut tongue.at {
        let Some((d, _)) = line.iter().enumerate().map(|(i, c)| (sub(*p, *c), i)).min_by(|a, b| len(a.0).total_cmp(&len(b.0))) else { continue };
        if dot(d, h.up) > 0. && d[0].abs() < 0.004 * l { *p = sub(*p, mul(h.up, 0.0075 * l * ease((d[1].hypot(d[2]) / l) / 0.012))) }
    }
    (set(&g.up, false), set(&g.low, true), tongue)
}
