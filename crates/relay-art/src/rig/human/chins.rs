//! A heavy head: chins that hang, rolls at the nape, jowls and a brow over the eyes, made of the head's own net.
//! Its rows run from the jaw's edge under the chin and down the neck. They are laid along another line, one that goes
//! round lobes hanging one over the other, so that each crease is a row of the net and nothing is cut or sewn.
//! Said in the head's centimetres, round an upright line through the neck: `turn` 0 in front, pi at the nape.

use super::bust::{ease, Base};
use super::fat::Fat;
use super::field::Field;
use relay_mesh::math::{add, len, lerp, mul, sub, V3};
use std::f32::consts::PI;

/// The line it all goes round, how far behind the middle between the ears.
const AXIS: f32 = 1.2;
/// So many ways round, and places on a line down.
const ROUND: usize = 73;
const DOWN: usize = 161;

/// What of a head is heavy.
#[derive(Debug, Clone, Default)]
pub struct Heavy {
    pub chins: Option<Fat>,
    pub neck: Option<Fat>,
    pub jowls: Option<Fat>,
    pub brow: Option<Fat>,
    /// Its head hangs before its shoulders and is cut off along them: at the sides the seam is over the jaw's edge, and a lobe laid
    /// between the two, or one that hangs lower than the seam, would have to come up again as a collar one sees into.
    pub short: bool,
}

impl Heavy {
    pub fn any(&self) -> bool { self.chins.is_some() || self.neck.is_some() || self.jowls.is_some() || self.brow.is_some() }
}

/// Out from the line, and up.
type P2 = [f32; 2];

/// A lobe cut across: its middle, how far it goes out from there, and how far down.
#[derive(Clone, Copy)]
struct Lobe { at: P2, r: P2 }

impl Lobe {
    fn on(&self, a: f32) -> P2 { [self.at[0] + self.r[0] * a.cos(), self.at[1] + self.r[1] * a.sin()] }
    fn has(&self, p: P2) -> bool { ((p[0] - self.at[0]) / self.r[0]).powi(2) + ((p[1] - self.at[1]) / self.r[1]).powi(2) < 1. }
    fn toward(&self, p: P2) -> f32 { ((p[1] - self.at[1]) / self.r[1]).atan2((p[0] - self.at[0]) / self.r[0]) }
}

/// How far down each point of the cage is: 0 on the jaw's edge and under the skull, 1 on the last row; less than 0 above.
/// Beside a nought: the first number of a point in the middle is held there.
pub fn rows(names: &[String], on: &[V3]) -> Vec<[f32; 2]> {
    let mut down: Vec<[f32; 2]> = names.iter().map(|n| [0., if n.starts_with("Ja") || n.starts_with("S14") || n.starts_with('A') { -0.25 } else { -0.6 }]).collect();
    let mut line = |of: Vec<String>| {
        let v: Vec<usize> = of.iter().filter_map(|n| names.iter().position(|m| m == n)).collect();
        let far: Vec<f32> = v.windows(2).scan(0., |s, w| { *s += len(sub(on[w[0]], on[w[1]])); Some(*s) }).collect();
        let Some(all) = far.last() else { return };
        down[v[0]] = [0.; 2];
        v[1..].iter().zip(&far).for_each(|(v, f)| down[*v] = [0., f / all]);
    };
    for k in 0..10 { line("bcdefg".chars().map(|r| format!("J{r}{k}")).collect()) }
    for k in ["m", "a", "2", "3", "4", "5", "6", "7"] { line((15..19).map(|r| format!("S{r}{k}")).collect()) }
    down
}

fn round(p: V3) -> (f32, f32) {
    let (x, y) = (p[0].abs(), AXIS - p[1]);
    (x.atan2(y), x.hypot(y))
}

/// Where the skin is so far down, for each way round.
fn level(at: &[V3], down: &[f32], tris: &[[u32; 3]], to: f32) -> Vec<P2> {
    let mut sum = vec![[0f32; 3]; ROUND];
    for t in tris {
        for k in 0..3 {
            let (a, b) = (t[k] as usize, t[(k + 1) % 3] as usize);
            let (p, q) = (down[a] - to, down[b] - to);
            if (p < 0.) == (q < 0.) { continue }
            let m = lerp(at[a], at[b], p / (p - q));
            let (turn, out) = round(m);
            let i = turn / PI * (ROUND - 1) as f32;
            for j in [i.floor(), i.floor() + 1.] {
                let w = 1. - (i - j).abs();
                if let Some(s) = sum.get_mut(j as usize) { *s = [s[0] + out * w, s[1] + m[2] * w, s[2] + w] }
            }
        }
    }
    let there: Vec<usize> = (0..ROUND).filter(|i| sum[*i][2] > 1e-3).collect();
    (0..ROUND).map(|i| {
        let own = |i: usize| [sum[i][0] / sum[i][2], sum[i][1] / sum[i][2]];
        let k = there.partition_point(|j| *j < i);
        match (k.checked_sub(1).and_then(|k| there.get(k)), there.get(k)) {
            (_, Some(j)) if *j == i => own(i),
            (Some(a), Some(b)) => { let (p, q, t) = (own(*a), own(*b), (i - a) as f32 / (b - a) as f32); [p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t] }
            (Some(a), None) | (None, Some(a)) => own(*a),
            _ => [0.; 2],
        }
    }).collect()
}

/// A line from `a` round the outside of lobes one under the other and back in to `b`, its places closest in the creases.
/// `soft`: 0 it goes straight in to the first, with a crease, 1 it runs over onto it. `lies`: 0 the last hangs free, 1 it lies on a neck.
fn over(a: P2, lobes: &[Lobe], b: P2, soft: f32, lies: f32) -> Vec<P2> {
    let mut line = vec![(a, 0f32)];
    const STEP: f32 = PI / 60.;
    for (i, l) in lobes.iter().enumerate() {
        let from = match i.checked_sub(1).map(|i| lobes[i]) {
            // Where it comes out from under the one above it.
            Some(up) => (0..52).map(|k| 0.85 * PI - k as f32 * STEP).rfind(|t| up.has(l.on(*t))).unwrap_or(0.40 * PI),
            None => {
                let far = ((a[0] - l.at[0]) / l.r[0]).hypot((a[1] - l.at[1]) / l.r[1]);
                (l.toward(a) - soft * (1. / far.max(1.)).acos()).clamp(-0.1 * PI, 0.75 * PI)
            }
        };
        let next = lobes.get(i + 1);
        // Round under one that hangs and up its inside; one that lies on a neck is left where the way to the end is clear of it.
        let clear = |t: f32| (b[0] - l.at[0]) / l.r[0] * t.cos() + (b[1] - l.at[1]) / l.r[1] * t.sin() >= 1.;
        let far = (0..).map(|k| from - k as f32 * STEP).take_while(|t| *t > -0.80 * PI).find(|t| clear(*t)).unwrap_or(-0.80 * PI);
        let end = -0.80 * PI + (far + 0.80 * PI) * lies;
        let mut t = from;
        loop {
            line.push((l.on(t), if t == from && (i > 0 || soft < 0.6) { 1. } else { 0. }));
            t -= STEP;
            if match next { Some(n) => n.has(l.on(t)) || t < -0.45 * PI, None => t < end } { break }
        }
    }
    line.push((b, 1.));
    // Told out evenly, but for twice as many places by a crease.
    let far = |p: P2, q: P2| (p[0] - q[0]).hypot(p[1] - q[1]);
    let mut at = vec![0f32];
    for w in line.windows(2) { at.push(at[at.len() - 1] + far(w[0].0, w[1].0)) }
    let creases: Vec<f32> = line.iter().zip(&at).filter(|(l, _)| l.1 > 0.).map(|x| *x.1).collect();
    let all = at[at.len() - 1].max(1e-6);
    const FINE: usize = 640;
    let weigh: Vec<f32> = std::iter::once(0.).chain((0..FINE).map(|i| { let s = (i as f32 + 0.5) / FINE as f32 * all; 1. + 1.6 * creases.iter().map(|c| (-((s - c) / 0.45).powi(2)).exp()).fold(0f32, f32::max) })).scan(0., |s, w| { *s += w; Some(*s) }).collect();
    let whole = weigh[FINE];
    (0..DOWN).map(|i| {
        let w = i as f32 / (DOWN - 1) as f32 * whole;
        let k = weigh.partition_point(|x| *x < w).clamp(1, FINE);
        let s = (k as f32 - 1. + (w - weigh[k - 1]) / (weigh[k] - weigh[k - 1])) / FINE as f32 * all;
        let j = at.partition_point(|x| *x < s).clamp(1, at.len() - 1);
        let t = ((s - at[j - 1]) / (at[j] - at[j - 1]).max(1e-9)).clamp(0., 1.);
        [0, 1].map(|k| line[j - 1].0[k] + (line[j].0[k] - line[j - 1].0[k]) * t)
    }).collect()
}

/// A region of the usual head drawn along: whole in its middle, nothing at its rim.
fn pull(q: V3, at: V3, r: V3, by: V3) -> V3 {
    let d: f32 = (0..3).map(|k| ((q[k] - at[k]) / r[k]).powi(2)).sum();
    if d >= 1. { return [0.; 3] }
    mul(by, (1. - d) * (1. - d))
}

/// A head's finest points with its flesh laid on. `body`: what it is on, in the model; `from`: where the middle between its ears is, and a centimetre.
pub fn fatten(b: &Base, at: &[V3], body: &Field, (from, cm): (V3, f32), heavy: &Heavy) -> Vec<V3> {
    let mut at: Vec<V3> = at.iter().map(|p| mul(sub(*p, from), 1. / cm)).collect();
    let lean = at.clone();
    let gs = |f: &Option<Fat>| f.as_ref().map_or((0., 0.), |f| (f.much as f32, f.sag as f32));
    // ---- what sags of the face: the jaw's edge beside the chin, the cheek before the ear, the brow over the lids
    let ((jowl, low), (brow, hung), (thick, _)) = (gs(&heavy.jowls), gs(&heavy.brow), gs(&heavy.neck));
    for ((p, q), o) in at.iter_mut().zip(&b.still).zip(&b.over) {
        let lid = if o[1] >= 5. { o[1] - 10. } else { o[1] };
        let free = ease((lid - 1.0) / 1.4) * ease((o[0] - 1.1) / 1.7) * (1. - o[2]);
        if free <= 0. { continue }
        let side = [q[0].abs(), q[1], q[2]];
        let mut by = pull(side, [4.9, -5.4, -8.3], [3.2, 4.4, 3.5], [0.60 * jowl, -0.30 * jowl, -(0.30 + 0.80 * low) * jowl]);
        by = add(by, pull(side, [5.6, -3.0, -6.4], [2.6, 4.0, 3.8], [1.10 * jowl, -0.1 * jowl, -0.4 * low * jowl]));
        by = add(by, pull(side, [5.0, -6.0, -4.6], [3.0, 3.8, 3.4], [0.45 * jowl, -0.35 * jowl, -0.2 * low * jowl]));
        // Under the ear and the skull it swells out to meet the neck.
        by = add(by, pull(side, [5.4, 2.6, -7.0], [2.8, 4.2, 4.2], [1.35 * thick, 0.25 * thick, 0.]));
        by = add(by, pull(side, [2.4, 6.6, -6.8], [4.6, 3.4, 4.4], [0.45 * thick, 1.25 * thick, 0.]));
        by = add(by, pull(side, [2.7, -9.0, 2.5], [4.4, 3.0, 1.5], [0., -0.36 * brow, -(0.30 + 0.45 * hung) * brow]));
        by = add(by, pull(side, [0., -9.4, 2.4], [1.7, 2.4, 1.5], [0., -0.30 * brow, -0.25 * brow]));
        *p = add(*p, [if q[0] == 0. { 0. } else { by[0] * free }, by[1] * free, by[2] * free]);
    }
    // ---- the lobes, and the lines round them
    let down: Vec<f32> = b.nets.smooth(&b.down).into_iter().map(|x| x[1]).collect();
    let tris: Vec<[u32; 3]> = b.nets.tris(&at, &|_| super::bust::LEVELS).iter().map(|t| t.0).filter(|t| t.iter().all(|v| down[*v as usize] > -0.3)).collect();
    let off = |p: V3| body.at(add(from, mul(p, cm))) / cm;
    let place = |turn: f32, p: P2| -> V3 { [p[0] * turn.sin(), AXIS - p[0] * turn.cos(), p[1]] };
    let last = level(&at, &down, &tris, 0.985);
    // What hangs goes by the jaw at large, not by each lump of it.
    let edge = (0..24).fold(level(&at, &down, &tris, 0.), |l, _| (0..ROUND).map(|i| [0, 1].map(|k| 0.25 * l[i.saturating_sub(1)][k] + 0.5 * l[i][k] + 0.25 * l[(i + 1).min(ROUND - 1)][k])).collect());
    let deg = |i: usize| i as f32 / (ROUND - 1) as f32 * 180.;
    // How far out the body goes at a height, no farther than is asked.
    let chest = |i: usize, z: f32, most: f32| { let turn = deg(i).to_radians(); let mut x = 0.; while x < most && off(place(turn, [x, z])) < 0. { x += 0.25 } x };
    // They run all round: what hangs under the chin goes on up behind the jaw and into the rolls at the nape.
    let ((chin, loose), (nape, slack)) = (gs(&heavy.chins), gs(&heavy.neck));
    if chin <= 0. && nape <= 0. { return at.into_iter().map(|q| add(from, mul(q, cm))).collect() }
    let folds = |f: &Option<Fat>| f.as_ref().map_or(0, |f| f.folds.unwrap_or(2).clamp(1, 4) as usize);
    let n = if heavy.short { 1 } else { folds(&heavy.chins).max(folds(&heavy.neck)) };
    // Under a jaw that hangs before its shoulders there is no throat for a lobe to hang down: they lie between jaw and seam all round.
    let back = |i: usize| if heavy.short { 1. } else { ease((deg(i) - 40.) / 62.) };
    // A roll at the nape needs a nape: one whose skull lies on its shoulders has no room for any, and what hangs there folds back over the seam.
    let room = |i: usize| ease((edge[i][1] - last[i][1] - 1.8) / 2.2);
    let share: Vec<f32> = (0..ROUND).map(|i| { let b = ease((deg(i) - 62.) / 50.); (if chin > 0. { (1. - b) * if heavy.short { room(i) } else { 1. } } else { 0. }) + if nape > 0. && !heavy.short { b * room(i) } else { 0. } }).collect();
    // A scanned head has the full cheeks and throat of heavy people already: half as much is laid on it.
    let share: Vec<f32> = share.iter().map(|x| if b.chains.is_some() { 0.5 * x } else { *x }).collect();
    let first: Vec<f32> = (0..ROUND).map(|i| 0.17 - 0.15 * ease((deg(i) - 18.) / 40.)).collect();
    let rows: Vec<Vec<P2>> = [0.02, 0.07, 0.12, 0.17].iter().map(|f| level(&at, &down, &tris, *f)).collect();
    let under: Vec<P2> = (0..ROUND).map(|i| { let x = (first[i] - 0.02) / 0.05; let a = (x as usize).min(2); [0, 1].map(|k| rows[a][i][k] + (rows[a + 1][i][k] - rows[a][i][k]) * (x - a as f32)) }).collect();
    let under = (0..6).fold(under, |l, _| (0..ROUND).map(|i| [0, 1].map(|k| 0.25 * l[i.saturating_sub(1)][k] + 0.5 * l[i][k] + 0.25 * l[(i + 1).min(ROUND - 1)][k])).collect());
    let step = (2.1 + (1.0 + 1.1 * loose) * chin) * 0.9;
    let mut lobes: Vec<Vec<Lobe>> = (0..ROUND).map(|i| (0..n).map(|j| {
        let (a, b, m) = (edge[i], last[i], (j + 1) as f32);
        let r = 1.25 + 0.50 * chin + 0.35 * j as f32;
        let (tip, out) = (a[1] - 0.7 - step * m, a[0] - 1.6 + 1.5 * ease((deg(i) - 12.) / 40.) + (m - 1.) * (0.5 + 0.9 * chin));
        let z = tip + r * 1.2;
        // On the chest where it reaches that far down, with all of its thickness.
        let on = if z - 0.5 * r < b[1] { chest(i, z - 0.5 * r, out + 3.5) + 1.1 * r } else { 0. };
        let front = Lobe { at: [out.max(on) - r, z], r: [r, r * 1.2] };
        let (t, high) = (m / n as f32, (a[1] - b[1]).max(1.));
        let g = if nape > 0. { nape } else { 0.4 * chin };
        // Down a neck that widens most by the shoulders: the first is no farther out than it is down.
        let r = [0.9 * high / n as f32, 0.60 * high / n as f32];
        let out = a[0] + (b[0] - a[0]) * (t - 0.5 / n as f32).powf(1.5) + 0.15 + 0.45 * g;
        // It ends over the seam: from under it the rows would have to come up again, and show their backs.
        let side = Lobe { at: [out - r[0], (a[1] - high * (t - 0.5 / n as f32) - 0.35 * slack * g).max(b[1] + r[1] + 0.35)], r };
        let k = back(i);
        let mix = |p: P2, q: P2| [0, 1].map(|x| p[x] + (q[x] - p[x]) * k);
        Lobe { at: mix(front.at, side.at), r: mix(front.r, side.r) }
    }).collect()).collect();
    for _ in 0..8 {
        let was = lobes.clone();
        for i in 0..ROUND { for j in 0..n {
            let (a, b, c) = (was[i.saturating_sub(1)][j], was[i][j], was[(i + 1).min(ROUND - 1)][j]);
            let even = |p: P2, q: P2, r: P2| [0, 1].map(|k| 0.25 * p[k] + 0.5 * q[k] + 0.25 * r[k]);
            lobes[i][j] = Lobe { at: even(a.at, b.at, c.at), r: even(a.r, b.r, c.r) };
        } }
    }
    use rayon::prelude::*;
    let lines: Vec<Vec<P2>> = (0..ROUND).into_par_iter().map(|i| {
        let (a, turn) = (under[i], deg(i).to_radians());
        let mut own = lobes[i].clone();
        // It starts over the first of them, never in it.
        // With a throat it goes down for that; without one it grows smaller, or it would be under the seam.
        for _ in 0..40 {
            if !own[0].has(a) { break }
            let l = &mut own[0];
            if heavy.short { let r = [l.r[0] * 0.95, l.r[1] * 0.95]; l.at = [l.at[0] + l.r[0] - r[0], l.at[1] - l.r[1] + r[1]]; l.r = r } else { l.at[1] -= 0.1 }
        }
        let mut l = over(a, &own, last[i], 0.35 + 0.65 * ease((deg(i) - 18.) / 40.), back(i));
        // Clear of the body it hangs before.
        for p in &mut l {
            let need = 0.10 * (((p[0] - last[i][0]).hypot(p[1] - last[i][1]) - 0.3) / 0.8).clamp(0., 1.);
            for _ in 0..12 { let d = off(place(turn, *p)); if need <= 0. || d >= need { break } p[0] += (need - d).max(0.05) }
        }
        l
    }).collect();
    let mut lines: Vec<P2> = lines.into_iter().flatten().collect();
    for _ in 0..6 {
        let was = lines.clone();
        for i in 0..ROUND { for j in 1..DOWN - 1 {
            let near = |i: usize| was[i * DOWN + j];
            let (a, b, c) = (near(i.saturating_sub(1)), near(i), near((i + 1).min(ROUND - 1)));
            lines[i * DOWN + j] = [0, 1].map(|k| 0.25 * a[k] + 0.5 * b[k] + 0.25 * c[k]);
        } }
    }
    // Each point keeps its way round from before the jowls hung over it, and goes over to its line within the first tenth.
    for ((p, down), lean) in at.iter_mut().zip(&down).zip(&lean) {
        if *down <= 0. { continue }
        let (turn, _) = round(*lean);
        let i = turn / PI * (ROUND - 1) as f32;
        let a = (i as usize).min(ROUND - 2);
        let s = i - a as f32;
        let from = first[a] * (1. - s) + first[a + 1] * s;
        let v = (down - from) / (0.985 - from);
        if v <= 0. || v >= 1. { continue }
        let j = v * (DOWN - 1) as f32;
        let b = (j as usize).min(DOWN - 2);
        let t = j - b as f32;
        let on = |k: usize| { let q = |a: usize, b: usize| lines[a * DOWN + b][k]; (q(a, b) * (1. - t) + q(a, b + 1) * t) * (1. - s) + (q(a + 1, b) * (1. - t) + q(a + 1, b + 1) * t) * s };
        let q = lerp(*p, place(turn, [on(0), on(1)]), (share[a] * (1. - s) + share[a + 1] * s) * ease(v / 0.1));
        *p = [if p[0] == 0. { 0. } else { q[0].max(1e-4) }, q[1], q[2]];
    }
    at.into_iter().map(|q| add(from, mul(q, cm))).collect()
}
