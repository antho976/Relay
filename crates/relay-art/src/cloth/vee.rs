//! The front of a coat cut away to a V, from beside the neck down to its first button: its lapels turn back from there. It is
//! cut once the coat has fallen, so that it hangs as whole cloth does and keeps its neckline.

use super::pattern::Pattern;
use super::solve::*;
use std::collections::HashMap;

/// How much of half the neckline's width the V has at its top.
const WIDE: f64 = 0.8;

/// Cut in place; what has no open front, or no neckline, stays as it is.
pub fn vee(p: &mut Pattern) {
    let at = |v: &u32| p.at[*v as usize];
    let of = |n: &str| p.lines.iter().filter(|l| l.0 == n).flat_map(|l| l.1.iter().map(at)).collect::<Vec<V>>();
    let (front, neck) = (of("front"), of("neck"));
    if front.len() < 6 || neck.len() < 6 { return }
    let span = |l: &[V], k: usize| l.iter().fold((f64::MAX, f64::MIN), |(a, b), q| (a.min(q[k]), b.max(q[k])));
    let ((left, right), (near, far)) = (span(&neck, 0), span(&neck, 1));
    let (middle, half) = ((left + right) / 2., (right - left) / 2.);
    let (lo, top) = span(&front, 2);
    let low = super::trim::lapel_ends(lo, top);
    // How wide it is at a height: a hair hollow, as a lapel's roll is.
    let wide = |z: f64| { let x = ((z - low) / (top - low)).max(0.); half * WIDE * x.powf(1.12) };
    // Before the shoulders: the back of a neckline is as near the middle.
    let deep = (near + far) / 2.;
    let mut past: Vec<f64> = p.at.iter().map(|q| (q[0] - middle).abs() - wide(q[2])).collect();
    let fore: Vec<bool> = p.tris.iter().map(|t| t.iter().all(|v| at(v)[2] > low - 0.02) && t.iter().map(|v| at(v)[1]).sum::<f64>() / 3. < deep).collect();
    // ---- points near the line go onto it, but for those on an edge or a seam: they keep their places
    let mut flat: HashMap<u32, Option<[f64; 2]>> = HashMap::new();
    for (t, f) in p.tris.iter().zip(&p.flat) { for k in 0..3 { flat.entry(t[k]).and_modify(|o| if *o != Some(f[k]) { *o = None }).or_insert(Some(f[k])); } }
    let mut edge = vec![false; p.at.len()];
    p.lines.iter().flat_map(|l| &l.1).for_each(|v| edge[*v as usize] = true);
    let mut to: HashMap<u32, (f64, u32)> = HashMap::new();
    for t in p.tris.iter().zip(&fore).filter(|x| *x.1).map(|x| x.0) { for k in 0..3 {
        let (v, w) = (t[k], t[(k + 1) % 3]);
        let (a, b) = (past[v as usize], past[w as usize]);
        if a * b >= 0. { continue }
        let s = a / (a - b);
        for (v, w, s) in [(v, w, s), (w, v, 1. - s)] {
            if s < 0.36 && !edge[v as usize] && flat[&v].is_some() && flat[&w].is_some() && to.get(&v).is_none_or(|o| (s, w) < *o) { to.insert(v, (s, w)); }
        }
    } }
    let was = p.at.clone();
    for (v, (s, w)) in &to {
        p.at[*v as usize] = add(mul(was[*v as usize], 1. - s), mul(was[*w as usize], *s));
        past[*v as usize] = 0.;
    }
    let mix = |a: [f64; 2], b: [f64; 2], s: f64| [a[0] + (b[0] - a[0]) * s, a[1] + (b[1] - a[1]) * s];
    for (t, f) in p.tris.iter().zip(&mut p.flat) { for k in 0..3 { if let Some((s, w)) = to.get(&t[k]) { f[k] = mix(flat[&t[k]].unwrap_or(f[k]), flat[w].unwrap_or(f[k]), *s) } } }
    // ---- the rest cut in two along it, and what is inside of it gone
    let mut mid: HashMap<[u32; 2], u32> = HashMap::new();
    let (tris, old, sides) = (std::mem::take(&mut p.tris), std::mem::take(&mut p.flat), p.sides.take());
    let (mut new, mut cut) = (Vec::new(), vec![false; p.at.len()]);
    let out = |s: f64| s >= 0.;
    for (i, t) in tris.iter().enumerate() {
        let s = t.map(|v| past[v as usize]);
        let k = sides.as_ref().map(|s| s[i]);
        if !fore[i] || s.iter().all(|s| out(*s)) { p.tris.push(*t); p.flat.push(old[i]); new.extend(k); continue }
        t.iter().zip(&s).filter(|x| *x.1 == 0.).for_each(|(v, _)| cut[*v as usize] = true);
        if s.iter().all(|s| *s <= 0.) { continue }
        // Round it, with where the line crosses its sides.
        let mut ring: Vec<(u32, [f64; 2])> = Vec::with_capacity(5);
        for k in 0..3 {
            let j = (k + 1) % 3;
            if out(s[k]) { ring.push((t[k], old[i][k])) }
            if s[k] * s[j] < 0. {
                let x = s[k] / (s[k] - s[j]);
                let v = *mid.entry([t[k].min(t[j]), t[k].max(t[j])]).or_insert_with(|| { p.at.push(add(mul(p.at[t[k] as usize], 1. - x), mul(p.at[t[j] as usize], x))); past.push(0.); cut.push(true); p.at.len() as u32 - 1 });
                ring.push((v, mix(old[i][k], old[i][j], x)));
            }
        }
        // How much longer it is cut than it is on the flat stays.
        let much = k.map(|k| { let l: f64 = (0..3).map(|a| { let (p, q) = (old[i][a], old[i][(a + 1) % 3]); (p[0] - q[0]).hypot(p[1] - q[1]) }).sum(); k.iter().sum::<f64>() / l.max(1e-9) });
        for a in 1..ring.len().max(1) - 1 {
            let c = [ring[0], ring[a], ring[a + 1]];
            p.tris.push(c.map(|c| c.0));
            p.flat.push(c.map(|c| c.1));
            new.extend(much.map(|m| std::array::from_fn(|k| { let (p, q) = (c[k].1, c[(k + 1) % 3].1); ((p[0] - q[0]).hypot(p[1] - q[1]) * m).max(1e-5) })));
        }
    }
    if sides.is_some() { p.sides = Some(new) }
    // ---- only the points still in it, and its edges anew: the V is the front's
    let mut rim: Vec<Option<&'static str>> = vec![None; p.at.len()];
    // The ends of the others are the front's own.
    for l in p.lines.iter().filter(|l| l.0 != "front").chain(p.lines.iter().filter(|l| l.0 == "front")) { l.1.iter().for_each(|v| rim[*v as usize] = Some(l.0)) }
    cut.iter().zip(&mut rim).filter(|x| *x.0).for_each(|(_, r)| *r = Some("front"));
    let mut name = vec![u32::MAX; p.at.len()];
    let mut kept: Vec<u32> = Vec::new();
    for v in p.tris.iter_mut().flatten() { if name[*v as usize] == u32::MAX { name[*v as usize] = kept.len() as u32; kept.push(*v) } *v = name[*v as usize] }
    p.at = kept.iter().map(|v| p.at[*v as usize]).collect();
    let rim: Vec<_> = kept.iter().map(|v| rim[*v as usize]).collect();
    for l in [&mut p.held, &mut p.arms] { *l = l.iter().map(|v| name[*v as usize]).filter(|v| *v != u32::MAX).collect() }
    p.lines = super::wear::borders(&p.tris, &rim);
}
