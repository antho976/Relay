//! Cloth hung from a line of places on a body: a cape, a tabard, a veil, a sash, a banner. Its top
//! follows the line, on whatever is worn there; from it each thread is let down the body as water
//! would run, so the cloth starts outside of all it will lie on.

use super::hit::Wall;
use super::pattern::{rect, Pattern};
use super::solve::*;
use crate::recipe::Hang;
use crate::rig::{globals, Figure};

/// The line its top follows, `n` + 1 places evenly along it and off what is there, the way out from
/// the body at each, and how long it is. Cloth `w` wide takes no more of its middle than that.
fn top(h: &Hang, body: &Figure, walls: &[Wall], n: usize, gap: f64, w: f64) -> Result<(Vec<V>, Vec<V>, f64), String> {
    let g = globals(&body.joints, &body.rest());
    let at: Vec<V> = h.along.iter().map(|s| crate::rig::plate::place(body, &g, s).map(wide)).collect::<Result<_, _>>()?;
    // Through all of them without corners.
    let of = |i: i64| at[i.clamp(0, at.len() as i64 - 1) as usize];
    let mut line: Vec<V> = Vec::new();
    for i in 0..at.len() as i64 - 1 {
        for k in 0..24 {
            let t = k as f64 / 24.;
            let w = [-t.powi(3) + 2. * t * t - t, 3. * t.powi(3) - 5. * t * t + 2., -3. * t.powi(3) + 4. * t * t + t, t.powi(3) - t * t];
            line.push((0..4).fold([0.; 3], |s, k| add(s, mul(of(i - 1 + k as i64), w[k] / 2.))));
        }
    }
    line.push(at[at.len() - 1]);
    // The middle of the body at each height, by its spine.
    let mut spine: Vec<V> = body.joints.iter().zip(&g).filter(|(j, _)| ["pelvis", "spine", "neck", "head"].iter().any(|n| j.name.to_lowercase().contains(n))).map(|(_, g)| wide(g.t)).collect();
    if spine.is_empty() { spine = vec![mul(line.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / line.len() as f64)] }
    spine.sort_by(|a, b| a[2].total_cmp(&b[2]));
    let middle = |z: f64| {
        let i = spine.partition_point(|p| p[2] < z);
        if i == 0 { return spine[0] }
        if i == spine.len() { return spine[i - 1] }
        let (a, b) = (spine[i - 1], spine[i]);
        add(a, mul(sub(b, a), (z - a[2]) / (b[2] - a[2]).max(1e-6)))
    };
    let mut away: Vec<V> = (0..line.len()).map(|i| {
        let (a, b) = (line[i.saturating_sub(1)], line[(i + 1).min(line.len() - 1)]);
        let (d, from) = (sub(b, a), sub(line[i], middle(line[i][2])));
        let side = [d[1], -d[0], 0.];
        let side = if len(side) < 1e-6 { [from[0], from[1], 0.] } else { unit(side) };
        let to = h.face.unwrap_or(from);
        mul(side, if side[0] * to[0] + side[1] * to[1] < 0. { -1. } else { 1. })
    }).collect();
    // Its turns eased, that threads beside each other run down beside each other.
    for _ in 0..12 {
        let was = away.clone();
        for i in 1..away.len() - 1 { let s = add(add(was[i - 1], was[i + 1]), was[i]); if len(s) > 1e-6 { away[i] = unit(s) } }
    }
    let deep = |p: V| walls.iter().filter_map(|w| w.look(p, 0.25)).map(|l| l.0).fold(f64::MAX, f64::min);
    // Places given inside come out on top or outward, whichever is nearer, all of them the same way
    // unless that is far for one: beside each other they are to stay so. Out of the last thing there is
    // that way: between the skin and a plate is no place to hang from.
    let ways: Vec<Option<[Option<f64>; 2]>> = line.iter().zip(&away).map(|(p, out)| {
        let w = [([0., 0., 1.], 0.16), (*out, 0.3)].map(|(d, far)| {
            let last = (0..=(far / 0.0025) as usize).rev().map(|k| k as f64 * 0.0025).find(|k| deep(add(*p, mul(d, *k))) < gap);
            match last { None => Some(0.), Some(k) if k > far - 0.004 => None, Some(k) => Some(k + 0.0025) }
        });
        (w[1] != Some(0.) && w[0] != Some(0.)).then_some(w)
    }).collect();
    let sum = |k: usize| ways.iter().flatten().map(|w| w[k].unwrap_or(1.)).sum::<f64>();
    let first = usize::from(sum(1) < sum(0));
    for ((p, out), w) in line.iter_mut().zip(&away).zip(&ways) {
        let Some(w) = w else { continue };
        let (k, d) = match (w[first], w[1 - first]) {
            (Some(a), Some(b)) if a > b * 3. && a > 0.05 => (1 - first, b),
            (Some(a), _) => (first, a),
            (None, Some(b)) => (1 - first, b),
            _ => return Err(format!("the line it hangs from is deep inside the body at ({:.2}, {:.2}, {:.2}): give those places an offset, \"spine_05+0,.12,0\"", p[0], p[1], p[2])),
        };
        *p = add(*p, mul(if k == 0 { [0., 0., 1.] } else { *out }, d));
    }
    // Drawn taut over what is there, as a string would be, so that no belt or buckle makes it longer.
    for _ in 0..60 {
        let was = line.clone();
        for i in 1..line.len() - 1 { let q = mul(add(add(was[i - 1], was[i + 1]), mul(was[i], 2.)), 0.25); if deep(q) >= gap { line[i] = q } }
    }
    let mut far = vec![0f64];
    for w in line.windows(2) { far.push(far[far.len() - 1] + len(sub(w[1], w[0]))) }
    let whole = far[far.len() - 1];
    if whole < 0.02 { return Err("the line it hangs from has no length: along= is two places or more".into()) }
    let used = if w > 0. { whole.min(w / 1.02) } else { whole };
    let (mut p, mut o) = (Vec::with_capacity(n + 1), Vec::with_capacity(n + 1));
    for i in 0..=n {
        let d = (whole - used) / 2. + used * i as f64 / n as f64;
        let k = far.partition_point(|x| *x < d).clamp(1, far.len() - 1);
        let t = (d - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9);
        p.push(add(line[k - 1], mul(sub(line[k], line[k - 1]), t)));
        o.push(unit(add(away[k - 1], mul(sub(away[k], away[k - 1]), t))));
    }
    Ok((p, o, used))
}

/// The cloth cut and put where it starts.
pub fn hung(h: &Hang, body: Option<&Figure>, walls: &[Wall], step: f64, gap: f64) -> Result<Pattern, String> {
    use rayon::prelude::*;
    let body = body.ok_or("cloth.hang() finds its places by bones: on= is a Figure, or a list with the Figure first")?;
    let (_, _, line) = top(h, body, walls, 2, gap, h.w)?;
    let w = if h.w > 0. { h.w } else { line * 1.12 };
    let (mut p, [nx, ny]) = rect(w, h.h, step);
    let (mut from, mut out, _) = top(h, body, walls, nx, gap, h.w)?;
    // Its right side is out, whichever end was said first.
    let mid = nx / 2;
    if dot(cross(sub(from[mid + 1], from[mid - usize::from(mid > 0)]), [0., 0., 1.]), out[mid]) < 0. { from.reverse(); out.reverse() }
    // What is wider than its line stands in folds, wider ones lower down.
    let folds = (line / 0.085).round().max(2.);
    let deep = |wide: f64| (wide / line - 1.).max(0.).sqrt() * (line / folds) / std::f64::consts::PI;
    // How far out it has to be at each height below its top, by the outermost thing there; then no thread goes back
    // in under what it fell over, and it comes to a ledge below at a slant.
    let fine = step * 0.5;
    let rows = (h.h / fine) as usize + 2;
    const REACH: f64 = 0.4;
    let mut far: Vec<Vec<f64>> = (0..=nx).into_par_iter().map(|i| (0..rows).map(|k| {
        let q = add(from[i], [0., 0., -(k as f64) * fine]);
        walls.iter().filter_map(|w| w.ray(add(q, mul(out[i], REACH)), mul(out[i], -1.), REACH + 0.02)).map(|(t, n)| REACH - t + gap / dot(n, out[i]).abs().max(0.35)).fold(0., f64::max)
    }).collect()).collect();
    for f in &mut far {
        f[0] = 0.;
        for k in 1..rows { f[k] = f[k].max(f[k - 1]) }
        for k in (1..rows - 1).rev() { f[k] = f[k].max(f[k + 1] - fine * 1.4) }
        f[0] = 0.;
    }
    // Threads beside each other are as far out, or nearly.
    for _ in 0..4 {
        let was = far.clone();
        for i in 1..nx { for k in 1..rows { far[i][k] = was[i][k].max((was[i - 1][k] + was[i + 1][k]) / 2.) } }
    }
    let threads: Vec<Vec<V>> = (0..=nx).map(|i| {
        let q = |k: usize| add(add(from[i], mul(out[i], far[i][k])), [0., 0., -(k as f64) * fine]);
        let (mut line, mut past, mut row) = (vec![from[i]], 0., 1);
        for k in 1..rows {
            let (a, b) = (q(k - 1), q(k));
            let l = len(sub(b, a));
            while row <= ny && past + l >= h.h * row as f64 / ny as f64 { line.push(add(a, mul(sub(b, a), (h.h * row as f64 / ny as f64 - past) / l))); row += 1 }
            past += l;
        }
        while line.len() <= ny { line.push(q(rows - 1)) }
        line
    }).collect();
    let at = |i: usize, j: usize| j * (nx + 1) + i;
    for i in 0..=nx {
        let wave = 0.5 - 0.5 * (i as f64 / nx as f64 * folds * std::f64::consts::TAU).cos();
        for j in 0..=ny {
            let down = 1. - j as f64 / ny as f64;
            let wide = w * (1. + h.flare * down);
            p.at[at(i, j)] = add(threads[i][ny - j], mul(out[i], deep(wide) * wave * (0.25 + down * 3.).min(1.)));
        }
    }
    for q in p.flat.iter_mut().flatten() { q[0] = (q[0] - w / 2.) * (1. + h.flare * (1. - q[1] / h.h)) }
    let t = p.lines.iter().find(|l| l.0 == "top").map(|l| l.1.clone()).unwrap_or_default();
    p.lines.push(("ends", vec![t[0], t[t.len() - 1]], false));
    Ok(p)
}
