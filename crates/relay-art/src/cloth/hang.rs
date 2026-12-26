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
    // Those beside one that is moved follow it at a slant: a line with a step in it has threads beside each other hang far apart.
    let mut moved = [vec![0f64; line.len()], vec![0f64; line.len()]];
    for (i, (p, w)) in line.iter().zip(&ways).enumerate() {
        let Some(w) = w else { continue };
        let (k, d) = match (w[first], w[1 - first]) {
            (Some(a), Some(b)) if a > b * 3. && a > 0.05 => (1 - first, b),
            (Some(a), _) => (first, a),
            (None, Some(b)) => (1 - first, b),
            _ => return Err(format!("the line it hangs from is deep inside the body at ({:.2}, {:.2}, {:.2}): give those places an offset, \"spine_05+0,.12,0\"", p[0], p[1], p[2])),
        };
        moved[k][i] = d;
    }
    let along: Vec<f64> = std::iter::once(0.).chain(line.windows(2).scan(0., |s, w| { *s += len(sub(w[1], w[0])); Some(*s) })).collect();
    let slant = |m: &[f64], k: f64| -> Vec<f64> { along.iter().map(|a| m.iter().zip(&along).map(|(m, b)| m - k * (a - b).abs()).fold(0., f64::max)).collect() };
    let [up, aside] = moved.map(|m| slant(&m, 0.7));
    for (i, p) in line.iter_mut().enumerate() { *p = add(*p, add([0., 0., up[i]], mul(away[i], aside[i]))) }
    // Drawn taut over what is there, as a string would be, so that no belt or buckle makes it longer.
    for _ in 0..60 {
        let was = line.clone();
        for i in 1..line.len() - 1 { let q = mul(add(add(was[i - 1], was[i + 1]), mul(was[i], 2.)), 0.25); if deep(q) >= gap { line[i] = q } }
    }
    // Nowhere steeper than cloth shears: threads let down from a line that drops off the edge of a plate would hang in one
    // place, one through the other. The lower side of a drop is held up, off what is there.
    let run = |a: V, b: V| (a[0] - b[0]).hypot(a[1] - b[1]);
    let round: Vec<f64> = std::iter::once(0.).chain(line.windows(2).scan(0., |s, w| { *s += run(w[1], w[0]); Some(*s) })).collect();
    let steep = 0.8 + (line[0][2] - line[line.len() - 1][2]).abs() / round[round.len() - 1].max(0.02);
    let was = line.clone();
    let mut aside = vec![0f64; line.len()];
    for i in 0..line.len() {
        let z = was.iter().zip(&round).map(|(p, r)| p[2] - steep * (r - round[i]).abs()).fold(f64::MIN, f64::max);
        if z <= line[i][2] + 1e-6 { continue }
        line[i][2] = z;
        aside[i] = (0..120).map(|k| k as f64 * 0.0025).find(|k| deep(add(line[i], mul(away[i], *k))) >= gap).unwrap_or(0.);
    }
    for (i, k) in slant(&aside, 0.7).into_iter().enumerate() { line[i] = add(line[i], mul(away[i], k)) }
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
    // Where the line bends in, ways out of it meet a little further on, and threads there would start
    // through each other: eased until all stay beside each other as far out as anything worn goes.
    for _ in 0..4 * n * n {
        let meet = (0..n).any(|i| { let e = sub(p[i + 1], p[i]); dot(add(e, mul(sub(o[i + 1], o[i]), 0.15)), e) < 0.8 * dot(e, e) });
        if !meet { break }
        let was = o.clone();
        for i in 0..=n { let s = add(add(was[i.saturating_sub(1)], was[(i + 1).min(n)]), was[i]); if len(s) > 1e-6 { o[i] = unit(s) } }
    }
    Ok((p, o, used))
}

/// The cloth cut and put where it starts.
pub fn hung(h: &Hang, body: Option<&Figure>, walls: &[Wall], step: f64, gap: f64) -> Result<Pattern, String> {
    use rayon::prelude::*;
    let body = body.ok_or("cloth.hang() finds its places by bones: on= is a Figure, or a list with the Figure first (a tent is world.prop(\"tent\"))")?;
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
    // Where one goes out past a shoulder those next to it follow at a slant: side by side, but far apart,
    // the threads between them would snap back through the folds.
    let most = line / nx as f64 * 0.5;
    let mut even = |i: usize, from: usize| { let was = far[from].clone(); far[i].iter_mut().zip(was).skip(1).for_each(|(f, w)| *f = f.max(w - most)) };
    (1..=nx).for_each(|i| even(i, i - 1));
    (0..nx).rev().for_each(|i| even(i, i + 1));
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
    let free = |p: V, way: V, far: f64| {
        let clear = |k: f64| { let q = add(p, mul(way, k)); walls.iter().filter_map(|w| w.look(q, 0.25)).all(|l| l.0 >= gap) };
        let n = (far / 0.001).ceil();
        (1..=n as usize).map(|k| far * k as f64 / n).take_while(|k| clear(*k)).last().unwrap_or(0.)
    };
    let at = |i: usize, j: usize| j * (nx + 1) + i;
    for i in 0..=nx {
        let wave = 0.5 - 0.5 * (i as f64 / nx as f64 * folds * std::f64::consts::TAU).cos();
        for j in 0..=ny {
            let down = 1. - j as f64 / ny as f64;
            let wide = w * (1. + h.flare * down);
            let fold = deep(wide) * wave * (0.25 + down * 3.).min(1.);
            // The line it is held by lies before a plate or a cape's own shoulder, not out past them as the rest does: a fold there goes out no
            // further than to what is next, or its thread is held inside of that for good.
            let fold = if j < ny { fold } else { free(threads[i][0], out[i], fold) };
            p.at[at(i, j)] = add(threads[i][ny - j], mul(out[i], fold));
        }
    }
    for q in p.flat.iter_mut().flatten() { q[0] = (q[0] - w / 2.) * (1. + h.flare * (1. - q[1] / h.h)) }
    let t = p.lines.iter().find(|l| l.0 == "top").map(|l| l.1.clone()).unwrap_or_default();
    p.lines.push(("ends", vec![t[0], t[t.len() - 1]], false));
    Ok(p)
}

/// A ring of cloth round a neck or a waist, bunched up: it starts as a stack of folds just off the
/// skin, turning as they go round, and falls from there onto the shoulders or the hips.
pub fn round(s: &crate::recipe::Scarf, body: Option<&Figure>, walls: &[Wall], step: f64, gap: f64, seed: u64) -> Result<Pattern, String> {
    use std::f64::consts::TAU;
    let body = body.ok_or("cloth.scarf() finds its place by a bone: on= is a Figure, or a list with the Figure first")?;
    let g = globals(&body.joints, &body.rest());
    let mid = wide(crate::rig::plate::place(body, &g, &s.at)?);
    // Up the body as it goes on from there: a neck leans.
    let bone = s.at.split([':', '+']).next().unwrap_or(&s.at);
    let j = crate::rig::make::bone(body, bone)?;
    let lean = body.joints.iter().zip(&g).filter(|(k, _)| k.parent == Some(j)).map(|(_, q)| sub(wide(q.t), wide(g[j].t))).max_by(|a, b| a[2].total_cmp(&b[2])).filter(|d| d[2] > 0.01).map_or([0.; 2], |d| [(d[0] / d[2]).clamp(-0.6, 0.6), (d[1] / d[2]).clamp(-0.6, 0.6)]);
    let at = |z: f64| [mid[0] + lean[0] * (z - mid[2]), mid[1] + lean[1] * (z - mid[2]), z];
    let deep = |p: V| walls.iter().filter_map(|w| w.look(p, 0.3)).map(|l| l.0).fold(f64::MAX, f64::min);
    // How far out the skin is each way round, at the height of the bone.
    let n = 64;
    let way = |i: f64| { let a = i / n as f64 * TAU; [a.sin(), -a.cos(), 0.] };
    // Past the last thing there: what is free for less than 4 cm is a gap between plates.
    let out = |z: f64, d: V| { let (mut k, mut free) = (0.02, 0); while k < 0.6 && free < 20 { if deep(add(at(z), mul(d, k))) < gap { free = 0 } else { free += 1 } k += 0.002 } k - free as f64 * 0.002 };
    // A ring drawn round it goes straight over every hollow.
    let taut = |z: f64| -> Vec<f64> {
        let p: Vec<V> = (0..n).map(|i| mul(way(i as f64), out(z, way(i as f64)))).collect();
        let flat = |a: V, b: V| a[0] * b[1] - a[1] * b[0];
        (0..n).map(|i| {
            let d = way(i as f64);
            let mut far = len(p[i]);
            for a in 1..n / 2 { for b in 1..n / 2 - a {
                let (p, q) = (p[(i + n - a) % n], p[(i + b) % n]);
                let (along, over) = (sub(q, p), flat(d, sub(q, p)));
                if over.abs() > 1e-9 { far = far.max(flat(p, along) / over) }
            } }
            far
        }).collect()
    };
    let skin = taut(mid[2]);
    // The narrowest there is a little above, where a neck is a neck.
    let neck = (1..=6).map(|k| taut(mid[2] + k as f64 * 0.01)).fold(skin, |a, b| if b.iter().sum::<f64>() < a.iter().sum() { b } else { a });
    let round = |r: &dyn Fn(usize) -> f64| (0..n).map(|i| { let (a, b) = (mul(way(i as f64), r(i)), mul(way(i as f64 + 1.), r((i + 1) % n))); len(sub(a, b)) }).sum::<f64>();
    let skin = round(&|i| neck[i]);
    // What widens under it, a neck, holds a loose ring; on a waist it has to be drawn tight.
    let loose = bone.contains("neck") || bone.contains("head");
    let w = if s.w > 0. { s.w } else if loose { skin * 1.45 + 0.08 } else { skin * 1.03 };
    if w < skin * 1.02 { return Err(format!("a ring {:.2} m round does not go round what is {skin:.2} m there: w= is how far round the cloth is", w)) }
    // So far off the skin that its middle is as long as the cloth.
    let (mut lo, mut hi) = (0., 1.);
    for _ in 0..40 { let m = (lo + hi) / 2.; if round(&|i| neck[i] + m) < w { lo = m } else { hi = m } }
    let off = lo;
    let far = |i: f64| { let k = i.rem_euclid(n as f64); let (a, t) = (k as usize % n, k.fract()); neck[a] * (1. - t) + neck[(a + 1) % n] * t + off };
    // Where it can stand each way round: on what it will lie on, under a chin.
    let bottom_top: Vec<[f64; 2]> = (0..n).map(|i| {
        let free = |z: f64| deep(add(at(z), mul(way(i as f64), far(i as f64)))) > gap + 0.004;
        let from = (0..30).map(|k| mid[2] + k as f64 * 0.005).find(|z| free(*z)).unwrap_or(mid[2]);
        let low = (0..60).map(|k| from - k as f64 * 0.004).take_while(|z| free(*z)).last().unwrap_or(from);
        let high = (0..60).map(|k| from + k as f64 * 0.004).take_while(|z| free(*z)).last().unwrap_or(from);
        // Under the chin, not over the mouth.
        [low, if loose { high.min(mid[2] + 0.1).max(low + 0.03) } else { high }]
    }).collect();
    let ease = |k: usize| { let mut v: Vec<f64> = bottom_top.iter().map(|b| b[k]).collect(); for _ in 0..10 { let was = v.clone(); for i in 0..n { let m = (was[(i + n - 1) % n] + was[i] * 2. + was[(i + 1) % n]) / 4.; v[i] = if k == 0 { m.max(bottom_top[i][0]) } else { m.min(bottom_top[i][1]) } } } v };
    let (low, high) = (ease(0), ease(1));
    // Where it stands out past the shoulders its foot does not drop down the back: cloth beside it
    // that lies on the shoulder would be torn along.
    let apart = |i: usize, j: usize| { let k = i.abs_diff(j); k.min(n - k) as f64 * w / n as f64 };
    let low: Vec<f64> = (0..n).map(|i| (0..n).map(|j| low[j] - 0.5 * apart(i, j)).fold(low[i], f64::max)).collect();
    let high: Vec<f64> = (0..n).map(|i| (0..n).map(|j| high[j] + 0.5 * apart(i, j)).fold(high[i], f64::min).max(low[i] + 0.03)).collect();
    let nx = ((w / step).round() as usize).max(12);
    let ny = ((s.h / step).round() as usize).max(4);
    let (dx, dy) = (w / nx as f64, s.h / ny as f64);
    let folds = s.folds as f64;
    let turn = seed as f64 * 1.7;
    let mut p = Pattern { woven: true, ..Default::default() };
    for i in 0..nx {
        let u = i as f64 / nx as f64 * n as f64;
        let (a, b, t) = (u as usize % n, (u as usize + 1) % n, u.fract());
        let (bottom, top) = (low[a] * (1. - t) + low[b] * t, high[a] * (1. - t) + high[b] * t);
        let a = u / n as f64 * TAU;
        // As tall as it can stand, but no more than half unfolded.
        let tall = (top - bottom).clamp(0.03, s.h * 0.4);
        let one = tall / folds;
        // How far a fold goes in and out for its cloth to fit in its height.
        let need = s.h / folds;
        let long = |d: f64| (0..32).map(|k| { let f = |k: f64| (k / 32. * TAU).cos() * d / 2.; ((f(k as f64 + 1.) - f(k as f64)).powi(2) + (one / 32.).powi(2)).sqrt() }).sum::<f64>();
        let (mut lo, mut hi) = (0., need);
        for _ in 0..30 { let m = (lo + hi) / 2.; if long(m) < need { lo = m } else { hi = m } }
        // How long the cloth is to each point of a fold: its threads start as long as they are.
        let mut upto = [0f64; 65];
        for k in 0..64 { let f = |k: usize| (k as f64 / 64. * TAU).cos() * lo / 2.; upto[k + 1] = upto[k] + ((f(k + 1) - f(k)).powi(2) + (one / 64.).powi(2)).sqrt() }
        let whole = upto[64];
        let phase = |l: f64| { let (k, l) = ((l / whole).floor(), l.rem_euclid(whole)); let i = upto.partition_point(|u| *u <= l).clamp(1, 64); (k + (i as f64 - 1. + (l - upto[i - 1]) / (upto[i] - upto[i - 1])) / 64.) * TAU };
        let length = |t: f64| { let (k, f) = ((t / TAU).floor(), (t / TAU).rem_euclid(1.) * 64.); let i = (f as usize).min(63); k * whole + upto[i] + (upto[i + 1] - upto[i]) * (f - i as f64) };
        // The folds climb as they go round, as if it were wound, and are not all as deep.
        let begin = a + 0.5 * (2. * a + turn).sin();
        for j in 0..=ny {
            let turned = phase(length(begin) + j as f64 / ny as f64 * folds * whole);
            let v = (turned - begin) / (folds * TAU);
            let deep = lo * (1. + 0.22 * (3. * a + turn + v * 5.).sin());
            let z = bottom + tall * v;
            let r = far(u) + deep / 2. * (1. - turned.cos()) - lo * 0.2;
            let mut q = add(at(z), mul([a.sin(), -a.cos(), 0.], r.max(far(u) - off * 0.8)));
            // Lower edges lie out over what slopes away under them.
            q[2] -= 0.15 * lo * (1. - turned.cos()) * (1. - v);
            p.at.push(q);
        }
    }
    let id = |i: usize, j: usize| ((i % nx) * (ny + 1) + j) as u32;
    for i in 0..nx {
        for j in 0..ny {
            let q = [id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)];
            let f = [[i as f64 * dx, j as f64 * dy], [(i + 1) as f64 * dx, j as f64 * dy], [(i + 1) as f64 * dx, (j + 1) as f64 * dy], [i as f64 * dx, (j + 1) as f64 * dy]];
            for c in if (i + j).is_multiple_of(2) { [[0, 1, 2], [0, 2, 3]] } else { [[0, 1, 3], [1, 2, 3]] } {
                p.tris.push(c.map(|k: usize| q[k]));
                p.flat.push(c.map(|k: usize| f[k]));
            }
        }
    }
    p.lines = vec![("hem", (0..nx).map(|i| id(i, 0)).collect(), true), ("top", (0..nx).map(|i| id(i, ny)).collect(), true)];
    Ok(p)
}
