//! Round sides stay round where something was cut into them. A cut (a bevel, a hole, a join) leaves points in the
//! middle of a facet's edge and inside the facet: such a point touches one facet only, takes that one's own flat
//! direction, and a turned neck shows every one of its sides. A point that changes nothing of the shape changes
//! nothing of how it is lit either: it takes its normal from the two ends of the line it lies on; and one inside a
//! facet that is a piece of a curve takes it from the facet's round edges, by how near each is.

use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};
use std::collections::BTreeMap;

/// A smooth edge between two facets: the fans at its ends, where they are, and its facets.
pub struct Line {
    pub fans: [u32; 2],
    pub at: [V3; 2],
    pub facets: [u32; 2],
}

/// Mends `normal` (by fan). `by_fan` holds each fan with each facet it has, sorted; `flat` is a facet's own normal and
/// `inside` the place of a fan with one facet.
pub fn mend(normal: &mut [V3], by_fan: &[(u32, u32)], lines: Vec<Line>, flat: impl Fn(u32) -> V3, place: impl Fn(u32) -> V3) {
    let mut few: BTreeMap<u32, Vec<u32>> = BTreeMap::new();
    by_fan.chunk_by(|a, b| a.0 == b.0).filter(|c| c.len() < 3).for_each(|c| { few.insert(c[0].0, c.iter().map(|x| x.1).collect()); });
    if few.is_empty() || lines.is_empty() { return }
    // The lines at each fan of two facets: two of them, straight on, and the shape does not know the point.
    let mut at: BTreeMap<u32, Vec<usize>> = BTreeMap::new();
    for (i, l) in lines.iter().enumerate() {
        for f in l.fans { if few.get(&f).is_some_and(|x| x.len() == 2) { at.entry(f).or_default().push(i) } }
    }
    let away = |i: usize, f: u32| { let l = &lines[i]; if l.fans[0] == f { (l.fans[1], l.at[1], l.at[0]) } else { (l.fans[0], l.at[0], l.at[1]) } };
    let passed = |f: u32| at.get(&f).filter(|v| v.len() == 2 && v[0] != v[1]).is_some_and(|v| {
        let ((_, a, p), (_, b, _)) = (away(v[0], f), away(v[1], f));
        dot(unit(sub(a, p)), unit(sub(b, p))) < -0.9998
    });
    // From end to end: each run of lines through such points is one.
    let mut done = vec![false; lines.len()];
    let mut whole: Vec<(Line, Vec<(u32, V3)>)> = Vec::new();
    for i in 0..lines.len() {
        if done[i] { continue }
        done[i] = true;
        let mut run = Line { fans: lines[i].fans, at: lines[i].at, facets: lines[i].facets };
        let mut on = Vec::new();
        for k in 0..2 {
            let mut last = i;
            while passed(run.fans[k]) {
                let f = run.fans[k];
                let next = at[&f].iter().copied().find(|n| *n != last).expect("two of them");
                if done[next] { break }
                done[next] = true;
                on.push((f, run.at[k]));
                let (to, p, _) = away(next, f);
                (run.fans[k], run.at[k], last) = (to, p, next);
            }
        }
        whole.push((run, on));
    }
    for (l, on) in &whole {
        let (a, b, all) = (normal[l.fans[0] as usize], normal[l.fans[1] as usize], len(sub(l.at[1], l.at[0])));
        if all <= 0. || dot(a, a) < 0.5 || dot(b, b) < 0.5 { continue }
        for (f, p) in on { normal[*f as usize] = unit(lerp(a, b, (len(sub(*p, l.at[0])) / all).clamp(0., 1.))) }
    }
    // Inside a facet: only one that curves on to both sides, for a flat wall with one round edge is flat.
    let mut inside: BTreeMap<u32, Vec<u32>> = BTreeMap::new();
    few.iter().filter(|(_, x)| x.len() == 1).for_each(|(f, x)| inside.entry(x[0]).or_default().push(*f));
    let mut round: BTreeMap<u32, Vec<&Line>> = BTreeMap::new();
    for (l, _) in &whole { for g in l.facets { if inside.contains_key(&g) { round.entry(g).or_default().push(l) } } }
    for (g, ls) in &round {
        let n = flat(*g);
        let off: Vec<V3> = ls.iter().map(|l| sub(unit(add(normal[l.fans[0] as usize], normal[l.fans[1] as usize])), n)).collect();
        let most = off.iter().copied().fold([0.; 3], |m, o| if dot(o, o) > dot(m, m) { o } else { m });
        if !off.iter().any(|o| dot(*o, most) < -0.05 * dot(most, most)) { continue }
        let new: Vec<(u32, V3)> = inside[g].iter().map(|f| {
            let p = place(*f);
            let sum = ls.iter().fold([0.; 3], |s, l| {
                let (way, own) = (sub(l.at[1], l.at[0]), sub(p, l.at[0]));
                let t = (dot(way, own) / dot(way, way).max(1e-20)).clamp(0., 1.);
                let far = len(sub(p, lerp(l.at[0], l.at[1], t))).max(1e-7);
                add(s, mul(lerp(normal[l.fans[0] as usize], normal[l.fans[1] as usize], t), 1. / far))
            });
            (*f, unit(sum))
        }).collect();
        for (f, v) in new { if dot(v, n) > 0.5 { normal[f as usize] = v } }
    }
}
