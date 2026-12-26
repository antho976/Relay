//! What is laid on a body and tied or thrown round it, not sewn to its shape: an apron, with a bib that a strap round the neck
//! holds up and ties that go round the waist to a bow, and a shawl round the shoulders whose ends cross on the chest.
//! Each is laid where it goes as it would be by hand, taut over what stands out, and falls from there.

use super::pattern::Pattern;
use super::solve::*;
use super::wear::{arm_bones, hull};
use crate::recipe::Wear;
use crate::rig::moved::plain;
use crate::rig::{globals, Figure};
use relay_mesh::{Data, Domain, Mesh};
use std::f64::consts::{PI, TAU};
use std::sync::Arc;

/// Kinds of [`super::wear::KINDS`] made here.
pub fn known(kind: &str) -> bool { matches!(kind, "apron" | "shawl" | "neckcloth" | "neckerchief") }

/// The body as these see it: its bones, and the points of all there is on it but the arms.
struct Seen {
    neck: V,
    hips: V,
    /// A leg: hip, knee, ankle.
    leg: [V; 3],
    trunk: Vec<V>,
    all: Vec<V>,
    /// Against a person of 1.75.
    k: f64,
}

impl Seen {
    fn new(f: &Figure) -> Result<Seen, String> {
        let g = globals(&f.joints, &f.rest());
        let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
        let bone = |n: &str| names.iter().position(|x| x == n).map(|i| wide(g[i].t));
        let need = |n: &str| bone(n).ok_or_else(|| format!("this needs the bone {n}, and the body has none by that name or a like one"));
        let (neck, _) = super::wear::throat(bone).ok_or("this goes round a neck, and the body has no bones for one")?;
        let arm = arm_bones(f, &names);
        let own = |s: &crate::rig::Hang| s.iter().filter(|(b, _)| arm[*b as usize]).map(|x| x.1).sum::<f32>();
        let leg = [need("thigh_l")?, need("calf_l")?, need("foot_l")?];
        Ok(Seen {
            neck, hips: need("pelvis")?, leg, k: ((neck[2] - leg[2][2]) / 1.4).clamp(0.2, 4.),
            trunk: f.mesh.positions.iter().zip(&f.skin).filter(|(_, s)| own(s) < 0.3).map(|(p, _)| wide(*p)).collect(),
            all: f.mesh.positions.iter().map(|p| wide(*p)).collect(),
        })
    }

    /// The way round the trunk at a height, taut over it.
    fn round(&self, z: f64, high: f64) -> Vec<[f64; 2]> { hull(self.trunk.iter().filter(|p| (p[2] - z).abs() < high).map(|p| [p[0], p[1]]).collect()) }

    fn waist(&self) -> f64 { self.hips[2] + 0.085 * self.k }

    fn middle(&self) -> f64 { (self.neck[0] + self.hips[0]) / 2. }
}

/// A loop round a body, gone along from its front: how far round, to the wearer's left, and off it by `off`.
struct Round { at: Vec<[f64; 2]>, far: Vec<f64>, long: f64 }

impl Round {
    fn new(l: &[[f64; 2]], x: f64, off: f64) -> Option<Round> {
        if l.len() < 3 { return None }
        let n = l.len();
        // As many-sided as is wanted, each corner drawn out by `off`.
        let c = l.iter().fold([0.; 2], |s, p| [s[0] + p[0] / n as f64, s[1] + p[1] / n as f64]);
        const MANY: usize = 180;
        // By the way each side of it faces: the furthest any corner goes that way, and `off`.
        let far = |a: f64| { let d = [a.cos(), a.sin()]; l.iter().map(|p| (p[0] - c[0]) * d[0] + (p[1] - c[1]) * d[1]).fold(f64::MIN, f64::max) + off };
        let step = TAU / MANY as f64;
        let at: Vec<[f64; 2]> = (0..MANY).map(|i| {
            // Where two such sides beside each other meet.
            let (a, b) = (i as f64 * step, (i + 1) as f64 * step);
            let (p, q) = (far(a), far(b));
            let s = (b - a).sin();
            [c[0] + (p * b.sin() - q * a.sin()) / s, c[1] + (q * a.cos() - p * b.cos()) / s]
        }).collect();
        // From where it passes the middle in front, on to the left.
        let i = (0..MANY).find(|i| { let (a, b) = (at[*i], at[(*i + 1) % MANY]); a[1] < c[1] && a[0] < x && b[0] >= x })?;
        let (a, b) = (at[i], at[(i + 1) % MANY]);
        let first = [x, a[1] + (b[1] - a[1]) * (x - a[0]) / (b[0] - a[0]).max(1e-9)];
        let at: Vec<[f64; 2]> = std::iter::once(first).chain((1..=MANY).map(|k| at[(i + k) % MANY])).chain([first]).collect();
        let mut run = vec![0.];
        at.windows(2).for_each(|w| run.push(run[run.len() - 1] + (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1])));
        Some(Round { long: run[run.len() - 1], at, far: run })
    }

    /// The place `s` metres round, and the way out of it there.
    fn place(&self, s: f64) -> ([f64; 2], [f64; 2]) {
        let s = s.rem_euclid(self.long);
        let k = self.far.partition_point(|f| *f < s).clamp(1, self.far.len() - 1);
        let (a, b) = (self.at[k - 1], self.at[k]);
        let l = (self.far[k] - self.far[k - 1]).max(1e-9);
        let t = ((s - self.far[k - 1]) / l).clamp(0., 1.);
        let d = [(b[0] - a[0]) / l, (b[1] - a[1]) / l];
        ([a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t], [d[1], -d[0]])
    }
}

fn ease(x: f64) -> f64 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

/// A grid of points in rows onto a pattern: `flat` where each is on the flat cloth, moved aside from what is there. Its
/// four edges by name: first row, last row, both sides. How the triangles turn, by `flip`.
fn grid(p: &mut Pattern, at: Vec<Vec<V>>, flat: &dyn Fn(usize, usize) -> [f64; 2], names: [&'static str; 3], flip: bool) -> Vec<Vec<u32>> {
    let from = p.at.len() as u32;
    let (rows, cols) = (at.len(), at[0].len());
    let id = |j: usize, i: usize| from + (j * cols + i) as u32;
    let x0 = p.flat.iter().flatten().map(|q| q[0]).fold(f64::MIN, f64::max);
    let lo = (0..rows).flat_map(|j| (0..cols).map(move |i| (j, i))).map(|(j, i)| flat(j, i)[0]).fold(f64::MAX, f64::min);
    let x0 = if x0 > f64::MIN { x0 + 0.03 - lo } else { 0. };
    p.at.extend(at.into_iter().flatten());
    for j in 0..rows - 1 { for i in 0..cols - 1 {
        let q = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)];
        for c in if (i + j) % 2 == 0 { [[0, 1, 2], [0, 2, 3]] } else { [[0, 1, 3], [1, 2, 3]] } {
            let c = if flip { [c[0], c[2], c[1]] } else { c };
            p.tris.push(c.map(|c: usize| id(q[c].0, q[c].1)));
            p.flat.push(c.map(|c| { let f = flat(q[c].0, q[c].1); [f[0] + x0, f[1]] }));
        }
    } }
    p.lines.push((names[0], (0..cols).map(|i| id(0, i)).collect(), false));
    p.lines.push((names[1], (0..cols).map(|i| id(rows - 1, i)).collect(), false));
    p.lines.push((names[2], (0..rows).map(|j| id(j, 0)).collect(), false));
    p.lines.push((names[2], (0..rows).map(|j| id(j, cols - 1)).collect(), false));
    (0..rows).map(|j| (0..cols).map(|i| id(j, i)).collect()).collect()
}

/// `gather`: how much more cloth there is in it than the way round, a share.
pub fn laid(w: &Wear, body: Option<&Figure>, wall: &super::hit::Wall, step: f64, gap: f64, seed: u32) -> Result<Pattern, String> {
    let s = Seen::new(body.ok_or_else(|| format!("{} is put on a Figure: on=f", w.kind))?)?;
    // Of a shawl's two ends the one that lies over the other stays so far over it, also where both are pushed out by what bulges under them.
    let (mut p, over) = if w.kind == "shawl" { shawl(w, &s, step, gap, seed)? } else if w.kind != "apron" { (wound(w, &s, gap)?, Vec::new()) } else { (apron(w, &s, step, gap, seed)?, Vec::new()) };
    if w.kind.starts_with("neck") { shallow(&mut p, wall, gap) }
    let gap = |v: usize| gap + over.get(v).copied().unwrap_or(0.);
    p.woven = true;
    // Said here and not left to the flat cloth: there its pieces lie side by side, and one would be tied to the other's edge.
    if p.sides.is_none() { p.sides = Some((0..p.tris.len()).map(|t| p.sides(t)).collect()) }
    // Taut from one place to the next it may still go through what is between.
    let held: std::collections::HashSet<u32> = if w.kind == "shawl" { Default::default() } else { p.held.iter().copied().collect() };
    // Each brings those beside it along, so that it stays as even as it was laid.
    let mut near: Vec<Vec<u32>> = vec![Vec::new(); p.at.len()];
    p.tris.iter().for_each(|t| (0..3).for_each(|k| near[t[k] as usize].extend([t[(k + 1) % 3], t[(k + 2) % 3]])));
    for _ in 0..8 {
        let mut push: Vec<V> = p.at.iter().enumerate().map(|(v, q)| wall.look(*q, 0.12).filter(|l| l.0 < gap(v)).map_or([0.; 3], |(d, _, n)| mul(n, (gap(v) - d).min(0.012)))).collect();
        if push.iter().all(|d| *d == [0.; 3]) { break }
        for _ in 0..3 { push = (0..push.len()).map(|v| { let m = near[v].iter().fold([0.; 3], |s, x| add(s, push[*x as usize])); let m = mul(m, 1. / near[v].len().max(1) as f64); if len(m) > len(push[v]) { m } else { mul(add(m, push[v]), 0.5) } }).collect() }
        for (v, q) in p.at.iter_mut().enumerate() { if !held.contains(&(v as u32)) { *q = add(*q, push[v]) } }
    }
    p.held.sort_unstable();
    p.held.dedup();
    Ok(p)
}

/// How long the sides are of one made of fewer points: an apron's as it was cut, a shawl's as it lies.
pub fn sides(kind: &str, p: &Pattern) -> Vec<[f64; 3]> {
    (0..p.tris.len()).map(|t| if kind == "shawl" { std::array::from_fn(|k| len(sub(p.at[p.tris[t][k] as usize], p.at[p.tris[t][(k + 1) % 3] as usize]))) } else { p.sides(t) }).collect()
}

/// How wide an apron is: over the chest, and round the waist to where its ties start.
fn widths(s: &Seen) -> Result<(f64, f64, f64), String> {
    let round = Round::new(&s.round(s.waist(), 0.02 * s.k), s.middle(), 0.).ok_or("there is no waist to tie an apron round")?.long;
    let top = s.neck[2] - 0.155 * s.k;
    Ok((0.235 * s.k, round * 0.58, top))
}

fn apron(w: &Wear, s: &Seen, step: f64, gap: f64, seed: u32) -> Result<Pattern, String> {
    let (over, about, top) = widths(s)?;
    let (waist, x) = (s.waist(), s.middle());
    let long = len(sub(s.leg[1], s.leg[0])) + len(sub(s.leg[2], s.leg[1]));
    let low = (s.leg[0][2] - long * w.leg).max(s.leg[2][2]);
    let off = gap + w.ease;
    let mut p = Pattern::default();
    // ---- the bib: from the chest to the waist, taut between what stands out furthest there
    if w.neck > -0.5 {
        let rows = (((top - waist) / step).round() as usize).max(4);
        let cols = ((over / step).round() as usize).max(6);
        let mut rings: Vec<Round> = Vec::new();
        for j in 0..=rows { rings.push(Round::new(&s.round(top + (waist - top) * j as f64 / rows as f64, 0.02 * s.k), x, off).ok_or("there is no chest for a bib")?) }
        // Under a bust it goes straight down to the waist.
        let front: Vec<f64> = rings.iter().map(|r| r.place(0.).0[1]).collect();
        let taut = |j: usize| -> f64 { (0..=j).flat_map(|a| (j..=rows).map(move |b| (a, b))).map(|(a, b)| if a == b { front[a] } else { front[a] + (front[b] - front[a]) * (j - a) as f64 / (b - a) as f64 }).fold(f64::MAX, f64::min) };
        let wide = |j: usize| { let t = j as f64 / rows as f64; over + (about * 0.78 - over) * t.powf(2.6) };
        let at: Vec<Vec<V>> = (0..=rows).map(|j| {
            let (z, out) = (top + (waist - top) * j as f64 / rows as f64, taut(j) - front[j]);
            (0..=cols).map(|i| { let (q, _) = rings[j].place((i as f64 / cols as f64 - 0.5) * wide(j)); [q[0], q[1] + out, z] }).collect()
        }).collect();
        let mut down = vec![0.];
        at.windows(2).for_each(|w| down.push(down[down.len() - 1] - len(sub(w[1][cols / 2], w[0][cols / 2]))));
        let ids = grid(&mut p, at, &|j, i| [(i as f64 / cols as f64 - 0.5) * wide(j), down[j]], ["neck", "waist", "front"], true);
        p.held.extend(ids[0].iter().chain(&ids[rows]).chain(&ids[rows - 1]));
    }
    // ---- the skirt, gathered into the band
    let more = (w.skirt.unwrap_or(0.) + w.wide - 1.).max(0.);
    let from = waist + 0.012 * s.k;
    let rows = (((from - low) / step).round() as usize).max(4);
    let wide = about * (1. + more);
    let cols = ((wide / step).round() as usize).max(8);
    // What has little to gather, as leather, lies in a few broad ones.
    let folds = (wide / ((0.062 + 0.09 * (1. - more / 0.3).clamp(0., 1.)) * s.k)).round().max(3.);
    let r = |k: u32| crate::groom::luck(seed, k, 911) as f64;
    let mut all: Vec<[f64; 2]> = Vec::new();
    let mut at: Vec<Vec<V>> = Vec::new();
    for j in 0..=rows {
        let z = from + (low - from) * j as f64 / rows as f64;
        // It hangs from the furthest out above it.
        all.extend(s.round(z, 0.02 * s.k));
        all = hull(std::mem::take(&mut all));
        let ring = Round::new(&all, x, off + 0.004).ok_or("there are no hips for an apron")?;
        let t = (from - z) / (0.30 * s.k);
        let own = about + (wide - about) * 0.45 * ease(t);
        let left = (wide / own - 1.).max(0.);
        let deep = own / folds * left.sqrt() / PI * ease((t - 0.07) * 5.);
        at.push((0..=cols).map(|i| {
            let u = i as f64 / cols as f64 - 0.5;
            // Folds are not all as wide, and lean a little.
            let turn = TAU * (folds * (u + 0.012 * (TAU * (2.3 * u + r(1))).sin() + 0.008 * t * (TAU * (1.4 * u + r(2))).sin()));
            let (q, n) = ring.place(u * own);
            let out = deep * (1. + turn.cos() * (0.8 + 0.35 * (TAU * (1.7 * u + r(3))).sin()));
            [q[0] + n[0] * out, q[1] + n[1] * out, z]
        }).collect());
    }
    let ids = grid(&mut p, at, &|j, i| [(i as f64 / cols as f64 - 0.5) * wide, -(from - low) * j as f64 / rows as f64], ["waist", "hem", "front"], true);
    p.held.extend(ids[0].iter().chain(&ids[1]));
    p.slack = Some(Arc::new(super::slack::Slack::apron(waist, s.neck[2] - 0.05 * s.k, 1.)));
    Ok(p)
}

fn shawl(w: &Wear, s: &Seen, step: f64, gap: f64, seed: u32) -> Result<(Pattern, Vec<f64>), String> {
    let (k, off) = (s.k, gap + w.ease);
    let axis = [s.neck[0], s.neck[1]];
    // How far round from the back each side goes: past the middle in front, where the two cross.
    const PAST: f64 = 38.;
    let end = 180. + PAST;
    // Taut from the neck out over the shoulders and down, at each way out from it.
    let ways = 72usize;
    let from = 0.076 * k;
    let base = s.neck[2] + 0.02 * k;
    let mut out: Vec<Vec<[f64; 2]>> = vec![Vec::new(); ways];
    for p in s.all.iter().filter(|p| p[2] < base + 0.05 * k && p[2] > s.neck[2] - 0.62 * k) {
        let (x, y) = (p[0] - axis[0], p[1] - axis[1]);
        let r = x.hypot(y);
        if r < from { continue }
        let a = x.atan2(y).to_degrees().rem_euclid(360.) / 360. * ways as f64;
        for d in -1i32..=1 { let c = (a as i32 + d).rem_euclid(ways as i32) as usize; out[c].push([r, p[2]]) }
    }
    let line = |c: usize| -> Vec<[f64; 2]> {
        let mut at = [from, out[c].iter().filter(|q| q[0] < from + 0.02 * k).map(|q| q[1]).fold(s.neck[2] - 0.02 * k, f64::max)];
        let mut l = vec![at];
        // Always to what is highest seen from there, further out; from the furthest straight down.
        while let Some(q) = out[c].iter().filter(|q| q[0] > at[0] + 0.004).max_by(|a, b| ((a[1] - at[1]) / (a[0] - at[0])).total_cmp(&((b[1] - at[1]) / (b[0] - at[0])))) { at = *q; l.push(at) }
        l.push([at[0], at[1] - 2.]);
        l
    };
    // A point so far along such a line, off it by `off`.
    let along = |l: &[[f64; 2]], d: f64| -> [f64; 2] {
        let mut left = d;
        for w in l.windows(2) {
            let (x, y) = (w[1][0] - w[0][0], w[1][1] - w[0][1]);
            let n = x.hypot(y);
            if left <= n || w[1][1] == l[l.len() - 1][1] { let t = left / n.max(1e-9); return [w[0][0] + x * t - y / n * off, w[0][1] + y * t + x / n * off] }
            left -= n;
        }
        l[l.len() - 1]
    };
    let lines: Vec<Vec<[f64; 2]>> = (0..ways).map(line).collect();
    let place = |deg: f64, d: f64, more: f64| -> V {
        // Between the lines on either side of it, and evened out with the next ones.
        let a = deg.rem_euclid(360.) / 360. * ways as f64 - 0.5;
        let (mut q, mut all) = ([0.; 2], 0.);
        for i in -2i32..=3 {
            let c = a.floor() as i32 + i;
            let h = (1. - (a - c as f64).abs() / 3.).max(0.);
            let o = along(&lines[c.rem_euclid(ways as i32) as usize], d);
            q = [q[0] + o[0] * h, q[1] + o[1] * h];
            all += h;
        }
        let (r, (x, y)) = (q[0] / all + more, deg.to_radians().sin_cos());
        [axis[0] + r * x, axis[1] + r * y, q[1] / all]
    };
    // How far down it starts and ends, by how far round from the back: a point behind, low on the breast in front, and blunt narrower ends: points of a needle would be threads too fine to work with.
    let inner = |b: f64| 0.012 * k + 0.20 * k * ((b - 92.) / 88.).max(0.).powf(1.25);
    let outer = |b: f64| {
        let back = 0.30 * k + (0.02 + 0.21 * w.leg) * k * (1. - b / 80.).max(0.).powf(1.2);
        let front = back + (0.335 * k - back) * ease((b - 90.) / 90.);
        front + (inner(end) + 0.15 * k - front) * ((b - 165.) / (end - 165.)).clamp(0., 1.).powf(1.15)
    };
    let r = |k: u32| crate::groom::luck(seed, k, 913) as f64;
    let more = (w.skirt.unwrap_or(0.) + w.wide - 1.).max(0.);
    let folds = 15.;
    // Cut as if it went round a pipe so thick, and laid from there round the neck: evenly sided, whatever its shape.
    let pipe = 0.24 * k;
    let turns = |q: [f64; 2]| (-q[0] / pipe).to_degrees();
    let edge = |of: &dyn Fn(f64) -> f64, back: bool| -> Vec<[f64; 2]> { (0..=160).map(|i| { let a = (if back { 160 - i } else { i }) as f64 / 80. - 1.; [-(a * end).to_radians() * pipe, -of((a * end).abs())] }).collect() };
    let mut rim = edge(&inner, false);
    rim.extend(edge(&outer, true));
    let (mut p, n) = super::pattern::outline(&rim, &[], step)?;
    let mut flat = vec![[0.; 2]; p.at.len()];
    p.tris.iter().zip(&p.flat).for_each(|(t, f)| (0..3).for_each(|k| flat[t[k] as usize] = f[k]));
    // How far down from its upper edge to its lower a place is.
    let down = |q: [f64; 2]| { let b = turns(q).abs(); ((-q[1] - inner(b)) / (outer(b) - inner(b)).max(1e-6)).clamp(0., 1.) };
    // Where the two ends lie over each other neither has folds yet: they would start through one another.
    let loose = |q: [f64; 2]| more * (1. - ease((turns(q).abs() - 100.) / 35.));
    // One end lies over the other where they cross.
    let over = |q: [f64; 2]| { let a = turns(q); if a > 0. { 0.011 * ease((a - 140.) / 30.) } else { 0. } };
    p.at = flat.iter().map(|q| {
        let (a, v) = (turns(*q), down(*q));
        let u = a / end;
        let fold = 0.010 * k * loose(*q).sqrt() * 2. * v.sqrt() * (1. + (TAU * (folds * u * 0.5 + 0.25 * (TAU * (1.3 * u + r(1))).sin() + 0.3 * v * (TAU * (0.8 * u + r(2))).sin())).cos());
        place(a, -q[1], over(*q) + fold)
    }).collect();
    // As long each way as it lies, and more of it round toward its lower edge.
    p.sides = Some(p.tris.iter().map(|t| std::array::from_fn(|c| {
        let (a, b) = (t[c] as usize, t[(c + 1) % 3] as usize);
        let (x, y) = (flat[a][0] - flat[b][0], flat[a][1] - flat[b][1]);
        len(sub(p.at[a], p.at[b])) * (1. + 0.5 * (loose(flat[a]) * down(flat[a]) + loose(flat[b]) * down(flat[b])) / 2. * x * x / (x * x + y * y).max(1e-12))
    })).collect());
    p.lines = vec![("hem", (0..n as u32).collect(), true)];
    // It goes with whatever it lies on, an arm or the back: it has no sleeve that says which.
    p.arms = (0..flat.len() as u32).collect();
    // It lies by its own weight but at the nape, and where it is pinned over itself.
    p.held = (0..flat.len()).filter(|v| { let (b, q) = (turns(flat[*v]).abs(), down(flat[*v])); let edge = -flat[*v][1] < inner(b) + 0.004 * k; edge && (b < 70. || (b - 180.).abs() < 9.) || q < 0.5 && (b - 180.).abs() < 5. }).map(|v| v as u32).collect();
    let over = flat.iter().map(|q| over(*q)).collect();
    Ok((p, over))
}

/// What is wound round the neck: a neckcloth in three turns up to the chin, or a kerchief rolled once.
fn wound(w: &Wear, s: &Seen, gap: f64) -> Result<Pattern, String> {
    let (k, high) = (s.k, w.kind == "neckcloth");
    let (low, tall) = if high { (s.neck[2] + 0.004 * s.k, 0.056 * s.k) } else { (s.neck[2] + 0.002 * s.k, 0.036 * s.k) };
    let (rows, cols) = (if high { 13 } else { 9 }, 56usize);
    let turns = if high { 3. } else { 1. };
    let mut p = Pattern::default();
    // A neck leans forward: it is lower in front.
    let lean = |y: f64| (y - s.neck[1]) * 0.42;
    // How far out what is under it goes at each height, by the way it faces: a collar or a shoulder is there from one row to the
    // next, and cloth wound over it goes out to that by and by, not in a step.
    const WAYS: usize = 72;
    let mut far: Vec<Vec<f64>> = (0..=rows).map(|j| {
        let z = low + tall * (1. - j as f64 / rows as f64);
        let l = hull(s.trunk.iter().filter(|p| (p[2] - lean(p[1]) - z).abs() < 0.010 * k && (p[0] - s.neck[0]).hypot(p[1] - s.neck[1]) < 0.105 * k).map(|p| [p[0] - s.neck[0], p[1] - s.neck[1]]).collect());
        (0..WAYS).map(|a| { let (y, x) = (TAU * a as f64 / WAYS as f64).sin_cos(); (0..l.len()).filter_map(|i| {
            let (p, q) = (l[i], l[(i + 1) % l.len()]);
            let d = [q[0] - p[0], q[1] - p[1]];
            let by = x * d[1] - y * d[0];
            let (r, e) = ((p[0] * d[1] - p[1] * d[0]) / by, (p[0] * y - p[1] * x) / by);
            (by.abs() > 1e-12 && r > 0. && (-1e-6..=1. + 1e-6).contains(&e)).then_some(r)
        }).fold(0., f64::max) }).collect()
    }).collect();
    let step = tall / rows as f64 * 0.7;
    for j in 1..=rows { for a in 0..WAYS { far[j][a] = far[j][a].max(far[j - 1][a] - step) } }
    for j in (0..rows).rev() { for a in 0..WAYS { far[j][a] = far[j][a].max(far[j + 1][a] - step) } }
    let at: Vec<Vec<V>> = (0..=rows).map(|j| {
        let v = j as f64 / rows as f64;
        let z = low + tall * (1. - v);
        let l = hull(far[j].iter().enumerate().filter(|(_, r)| **r > 0.).map(|(a, r)| { let (y, x) = (TAU * a as f64 / WAYS as f64).sin_cos(); [s.neck[0] + x * r, s.neck[1] + y * r] }).collect());
        let ring = Round::new(&l, s.neck[0], gap + w.ease)?;
        Some((0..=cols).map(|i| {
            let u = i as f64 / cols as f64;
            let (q, n) = ring.place(ring.long * u);
            // Each turn bulges, and they cross a little as they go round.
            let x = v * turns + 0.22 * (TAU * u + 0.6).sin() * v * (1. - v) * 4.;
            let out = k * (if high { 0.0035 } else { 0.009 } * (PI * x).sin().abs().sqrt() + 0.0012 * (TAU * (2. * u) + 5. * v).sin().max(0.));
            [q[0] + n[0] * out, q[1] + n[1] * out, z + lean(q[1])]
        }).collect())
    }).collect::<Option<_>>().ok_or("there is no neck to wind this round")?;
    let long = TAU * 0.07 * k;
    grid(&mut p, at, &|j, i| [(i as f64 / cols as f64 - 0.5) * long, -tall * 1.3 * j as f64 / rows as f64], ["neck", "hem", "front"], true);
    p.held = (0..p.at.len() as u32).collect();
    Ok(p)
}

/// What is wound round a neck ends where the shoulders or a collar come up under it, sooner at the sides than before: each line down it is drawn
/// up to where it is still outside.
fn shallow(p: &mut Pattern, wall: &super::hit::Wall, gap: f64) {
    let cols = p.lines[0].1.len();
    let rows = p.at.len() / cols;
    let at = |i: usize, v: f64, all: &[V]| { let x = v.clamp(0., 1.) * (rows - 1) as f64; let j = (x as usize).min(rows - 2); let k = x - j as f64; add(mul(all[j * cols + i], 1. - k), mul(all[(j + 1) * cols + i], k)) };
    let all = p.at.clone();
    let mut down: Vec<f64> = (0..cols).map(|i| (0..=50).map(|n| n as f64 / 50.).take_while(|v| *v < 0.3 || wall.look(at(i, *v, &all), 0.1).is_none_or(|l| l.0 > gap * 0.7)).last().unwrap_or(0.3)).collect();
    // By and by from one line to the next, and both ends of it alike.
    for _ in 0..2 { for i in 1..cols { down[i] = down[i].min(down[i - 1] + 0.05) } for i in (0..cols - 1).rev() { down[i] = down[i].min(down[i + 1] + 0.05) } let e = down[0].min(down[cols - 1]); (down[0], down[cols - 1]) = (e, e) }
    for i in 0..cols { for j in 0..rows { p.at[j * cols + i] = at(i, j as f64 / (rows - 1) as f64 * down[i], &all) } }
}

/// How a neckcloth ends: a knot under the chin and its two ends, falling in folds on the breast, or short and pointed those of a kerchief.
pub fn ends(w: &Wear, p: &Pattern, t: f64, files: &crate::solid::Files) -> Result<Mesh, String> {
    let f = super::wear::figure(&w.on, files)?.ok_or("a neckcloth is put on a Figure: on=f")?;
    let (s, body) = (Seen::new(&f)?, relay_mesh::bvh::Bvh::of(&f.mesh));
    let (k, high) = (s.k, w.kind == "neckcloth");
    let at = p.lines.iter().find(|l| l.0 == "hem").map(|l| p.at[l.1[0] as usize]).ok_or("nothing is wound here")?;
    // Off whatever is before it.
    let clear = |q: V, off: f64| -> V { match body.ray(narrow([q[0], q[1] - 0.12, q[2]]), [0., 1., 0.], 0.30) { Some(h) => [q[0], q[1].min(q[1] - 0.12 + h.t as f64 - off), q[2]], None => q } };
    let mut o = super::trim::dress::Made::from(p.flat.iter().flatten().map(|q| q[0]).fold(0., f64::max) as f32 + 0.05);
    let knot = clear(add(at, [0., -0.004 * k, 0.006 * k]), 0.010 * k);
    let falls: &[(f64, f64, f64, f64)] = if high { &[(0.004, 0.112, 0.030, 0.006), (-0.006, 0.084, 0.026, 0.015)] } else { &[(0.55, 0.085, 0.020, 0.006), (-0.62, 0.075, 0.019, 0.007)] };
    for (n, (side, long, wide, off)) in falls.iter().enumerate() {
        const ROWS: usize = 14;
        const COLS: usize = 16;
        let g: Vec<Vec<[f32; 3]>> = (0..=ROWS).map(|j| {
            let v = j as f64 / ROWS as f64;
            let half = k * wide * if high { 0.28 + 0.72 * v.powf(0.8) } else { 0.45 + 0.75 * (v * 1.5).min(1.) - 1.15 * ((v - 0.62).max(0.) / 0.38).powf(1.3) };
            let mid = add(knot, [side * long * v * k, 0., -long * v * k * if high { 1. } else { 0.8 }]);
            (0..=COLS).map(|i| {
                let x = i as f64 / COLS as f64 * 2. - 1.;
                let fold = if high { 0.009 * (0.5 + 0.5 * (x * 8.6 + n as f64 * 1.7 + 0.7 * (v * 3.).sin()).sin()) * (0.5 + 0.5 * v) } else { 0.004 * (0.5 + 0.5 * (x * 3.4 + 2. * v).sin()) };
                let q = add(mid, [x * half, 0., if high { -0.006 * k * (x * 8.6 + n as f64 * 1.7).cos() * v } else { 0.012 * x * side.signum() * k * v }]);
                narrow(add(clear([q[0], q[1] + 0.05, q[2]], (off + 0.002) * k), [0., -fold * k, 0.]))
            }).collect()
        }).collect();
        o.sheet(&g, t as f32, [0., -1., 0.]);
    }
    let r = if high { 0.017 } else { 0.0135 } * k;
    let turn: Vec<Vec<[f32; 3]>> = (0..=16).map(|i| {
        let a = (i as f64 / 16. - 0.5) * PI * 1.3;
        (0..9).map(|j| { let x = j as f64 / 4. - 1.; let b = 1. - 0.35 * x * x; narrow(add(knot, [x * r * 1.15, -(a.cos().max(-0.3) * r * 1.0 + 0.002 * (x * 7. + a * 2.).sin() * k) * b - 0.003 * k, a.sin() * r * 1.05 * b])) }).collect()
    }).collect();
    o.sheet(&turn, t as f32, [0., -1., 0.]);
    o.mesh.ok_or_else(|| "a neckcloth has no ends".into())
}

// ------------------------------------------------------------------ what an apron is tied by

/// A band along a line of places: how wide and thick, which way is out at each.
fn band(line: &[V], out: &[V], wide_: f64, t: f64, off: f64) -> Mesh {
    let n = line.len();
    let mut at: Vec<[f32; 3]> = Vec::with_capacity(n * 4);
    let mut far = vec![0f64];
    line.windows(2).for_each(|w| far.push(far[far.len() - 1] + len(sub(w[1], w[0]))));
    for i in 0..n {
        let along = unit(sub(line[(i + 1).min(n - 1)], line[i.saturating_sub(1)]));
        let o = unit(sub(out[i], mul(along, dot(out[i], along))));
        let side = cross(along, o);
        for (x, y) in [(-0.5, 0.5), (0.5, 0.5), (0.5, -0.5), (-0.5, -0.5)] { at.push(narrow(add(line[i], add(mul(side, x * wide_), mul(o, y * t))))) }
    }
    let (mut tris, mut uv, mut rim) = (Vec::new(), Vec::new(), Vec::new());
    let across = [0., wide_, wide_ + t, 2. * wide_ + t, 2. * (wide_ + t)];
    for i in 0..n - 1 { for k in 0..4 {
        let q = [(i, k), (i, (k + 1) % 4), (i + 1, (k + 1) % 4), (i + 1, k)];
        let u = [[off + across[k], far[i]], [off + across[k + 1], far[i]], [off + across[k + 1], far[i + 1]], [off + across[k], far[i + 1]]];
        for c in [[0, 1, 2], [0, 2, 3]] { tris.push(c.map(|c: usize| (q[c].0 * 4 + q[c].1) as u32)); uv.extend(c.map(|c| u[c].map(|x| x as f32))); rim.push(k % 2 == 1) }
    } }
    for (i, turn) in [(0, true), (n - 1, false)] {
        let b = (i * 4) as u32;
        for c in [[0u32, 1, 2], [0, 2, 3]] { let c = if turn { [c[0], c[2], c[1]] } else { c }; tris.push(c.map(|c| b + c)); uv.extend(c.map(|c| [(off + c as f64 * t) as f32, far[i] as f32])); rim.push(true) }
    }
    let faces = tris.len();
    let mut m = Mesh::from_triangles(at, &tris);
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    m.set_layer("wear", Domain::Face, Data::F32(Arc::new(rim.iter().map(|r| f32::from(*r)).collect())));
    m.set_layer("inner", Domain::Face, Data::F32(Arc::new(vec![0.; faces])));
    m.set_layer("soft", Domain::Face, Data::F32(Arc::new(rim.iter().map(|r| if *r { 2. } else { 1. }).collect())));
    m.set_layer(crate::tex::sewn::SEWN, Domain::Face, Data::F32(Arc::new(rim.iter().map(|r| if *r { 0. } else { crate::tex::sewn::PATCH + 0.0025 }).collect())));
    m.set_layer("worn", Domain::Face, Data::U32(Arc::new(vec![1; faces])));
    m
}

/// The line of an apron's band round the waist, over its own edge in front and on what is worn behind, and which way is out there.
fn girdle(s: &Seen, p: &Pattern, t: f64) -> Result<(Round, Vec<V>, Vec<V>), String> {
    let (k, tape, x, waist) = (s.k, t.clamp(0.0012, 0.003), s.middle(), s.waist());
    let rows: Vec<&Vec<u32>> = p.lines.iter().filter(|l| l.0 == "waist").map(|l| &l.1).collect();
    let mut all = s.round(waist, 0.02 * k);
    let front: Vec<[f64; 2]> = rows.iter().flat_map(|r| r.iter()).map(|v| { let q = p.at[*v as usize]; [q[0], q[1]] }).collect();
    all.extend(front);
    let ring = Round::new(&hull(all), x, t / 2. + tape / 2. + 0.0035).ok_or("there is no waist to tie an apron round")?;
    let n = 120;
    let (line, way): (Vec<V>, Vec<V>) = (0..=n).map(|i| {
        let a = ring.long * i as f64 / n as f64;
        let (q, o) = ring.place(a);
        // Behind it rises a little, as a thing tied there does.
        let back = 0.5 - 0.5 * (TAU * i as f64 / n as f64).cos();
        ([q[0], q[1], waist + 0.004 + 0.012 * k * back], [o[0], o[1], 0.])
    }).unzip();
    Ok((ring, line, way))
}

/// That band as a strip, for what is under it to be drawn in by.
pub fn girt(w: &Wear, p: &Pattern, t: f64, files: &crate::solid::Files) -> Option<super::Strip> {
    let s = Seen::new(super::wear::figure(&w.on, files).ok()??.as_ref()).ok()?;
    let (_, line, _) = girdle(&s, p, t).ok()?;
    let at = line.iter().flat_map(|q| [-0.015, 0.015].map(|z| narrow(add(*q, [0., 0., z * s.k])))).collect();
    // Its line goes round from the front to the left: out is on the right of that way, seen from above.
    let turn = { let (a, b) = (line[0], line[line.len() / 4]); a[0] * b[1] - a[1] * b[0] > 0. };
    let tris = (0..line.len() as u32 - 1).flat_map(|i| { let q = [2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1]; [[q[0], q[1], q[2]], [q[0], q[2], q[3]]] }).map(|t| if turn { t } else { [t[0], t[2], t[1]] }).collect();
    Some((at, tris))
}

/// An apron's waistband and the ties that go on from it round the back to a bow, and the strap of its bib round the neck.
pub fn tied(w: &Wear, p: &Pattern, t: f64, files: &crate::solid::Files) -> Result<Mesh, String> {
    let f = super::wear::figure(&w.on, files)?.ok_or("an apron is put on a Figure: on=f")?;
    let s = Seen::new(&f)?;
    let body = relay_mesh::bvh::Bvh::of(&f.mesh);
    let normal = crate::rig::smooth_normals(&f.mesh);
    let faces: Vec<[u32; 3]> = f.mesh.tris().collect();
    // The way out of what is worn at a place, and how far out of that it is.
    let look = |q: V| -> Option<(V, f64)> {
        let (_, c, k) = body.nearest(narrow(q), 0.08)?;
        let n = unit(faces[k as usize].iter().fold([0.; 3], |a, v| add(a, wide(normal[*v as usize]))));
        Some((n, dot(sub(q, wide(c)), n)))
    };
    let k = s.k;
    let mut off = p.flat.iter().flatten().map(|q| q[0]).fold(0., f64::max) + 0.05;
    let mut out: Option<Mesh> = None;
    let mut put = |line: &[V], way: &[V], wide_: f64, t: f64| { let m = band(line, way, wide_, t, off); off += 2. * (wide_ + t) + 0.02; match &mut out { Some(o) => o.append(&m), None => out = Some(m) } };
    let tape = t.clamp(0.0012, 0.003);
    let waist = s.waist();
    let (ring, line, way) = girdle(&s, p, t)?;
    put(&line, &way, 0.030 * k, tape);
    // ---- the bow behind: two loops, two ends and the knot
    let (q, o) = ring.place(ring.long / 2.);
    let (at, o) = ([q[0], q[1], waist + 0.016 * k], unit([o[0], o[1], 0.]));
    let left = cross([0., 0., 1.], o);
    let on = |x: f64, z: f64, high: f64| -> V {
        let mut c = add(add(at, mul(left, x)), add([0., 0., z], mul(o, high)));
        // On what is there, however that curves away.
        if let Some((n, d)) = look(c) { c = add(c, mul(unit([n[0], n[1], 0.]), high + t * 0.5 + 0.002 - d)) }
        c
    };
    for (side, long) in [(1f64, 1f64), (-1., 0.92)] {
        let loop_: Vec<V> = (0..=22).map(|i| {
            let a = i as f64 / 22. * TAU;
            // Out along the lower side and back over the upper, drooping by its weight.
            let r = (1. - a.cos()) / 2.;
            on(side * (0.004 + 0.075 * long * r) * k, (-0.040 * r.powf(1.3) + 0.013 * a.sin()) * k, (0.004 + 0.012 * r * (1. + 0.7 * a.sin())) * k)
        }).collect();
        let way: Vec<V> = (0..=22).map(|i| { let a = i as f64 / 22. * TAU; unit(add(mul(o, 1.), [0., 0., 1.1 * a.sin()])) }).collect();
        put(&loop_, &way, 0.024 * k, tape);
        // Short, and the lower the further off: the skirt under it stands out over the seat more than what this was laid on, pressed flat.
        let end: Vec<V> = (0..=16).map(|i| { let v = i as f64 / 16.; on(side * (0.006 + 0.032 * long * ease(v * 1.3)) * k, -0.085 * long * v * k, (0.004 + 0.016 * v + 0.004 * (v * 5. + side).sin()) * k) }).collect();
        let way: Vec<V> = (0..=16).map(|i| add(o, mul(left, 0.25 * (i as f64 * 0.45 + side).sin()))).collect();
        put(&end, &way, 0.024 * k, tape);
    }
    let knot: Vec<V> = (0..=8).map(|i| { let a = (i as f64 / 8. - 0.5) * PI * 1.1; add(at, add([0., 0., 0.017 * k * a.sin()], mul(o, (0.002 + 0.013 * a.cos()) * k))) }).collect();
    let way: Vec<V> = (0..=8).map(|i| { let a = (i as f64 / 8. - 0.5) * PI * 1.1; add([0., 0., a.sin()], mul(o, a.cos())) }).collect();
    put(&knot, &way, 0.020 * k, tape * 1.6);
    // ---- the bib's strap: from one corner of it round the neck to the other
    if let Some(top) = p.lines.iter().find(|l| l.0 == "neck").map(|l| &l.1) {
        let (a, b) = (p.at[top[0] as usize], p.at[top[top.len() - 1] as usize]);
        let (a, b) = if a[0] > b[0] { (a, b) } else { (b, a) };
        let lift = t / 2. + tape / 2. + 0.0014;
        // Thrown wide over the shoulders and round behind, then drawn tight as a string is, never into what is there.
        let far = |x: f64, y: f64, z: f64| narrow([s.neck[0] + x * k, s.neck[1] + y * k, s.neck[2] + z * k]);
        let wide_: Vec<[f32; 3]> = [narrow(a), narrow([a[0], a[1] - 0.05 * k, a[2] + 0.06 * k]), far(0.10, -0.12, 0.09), far(0.10, 0.03, 0.12), far(0.07, 0.13, 0.07), far(0., 0.16, 0.05),
            far(-0.07, 0.13, 0.07), far(-0.10, 0.03, 0.12), far(-0.10, -0.12, 0.09), narrow([b[0], b[1] - 0.05 * k, b[2] + 0.06 * k]), narrow(b)].to_vec();
        let mut line: Vec<V> = crate::groom::comb::even(&wide_, 60).into_iter().map(wide).collect();
        let n = line.len();
        for _ in 0..2500 {
            let was = line.clone();
            for i in 1..n - 1 {
                let mut q = add(was[i], mul(sub(mul(add(was[i - 1], was[i + 1]), 0.5), was[i]), 0.8));
                if let Some((m, d)) = look(q) { if d < lift { q = add(q, mul(m, (lift - d).min(0.004))) } }
                line[i] = q;
            }
        }
        {
            let mut way: Vec<V> = line.iter().map(|q| look(*q).map_or([0., -1., 0.], |l| l.0)).collect();
            for _ in 0..4 { let was = way.clone(); for i in 1..n - 1 { way[i] = unit(add(mul(was[i], 2.), add(was[i - 1], was[i + 1]))) } }
            let sink = |q: V, to: V| add(q, add(mul([0., 0., -1.], 0.022 * k), mul(unit([to[0] - q[0], 0., 0.]), 0.014 * k)));
            let (first, last) = (sink(a, b), sink(b, a));
            line.insert(0, first);
            way.insert(0, way[0]);
            line.push(last);
            way.push(way[way.len() - 1]);
            put(&line, &way, 0.024 * k, tape);
        }
    }
    out.ok_or_else(|| "nothing holds this apron".into())
}
