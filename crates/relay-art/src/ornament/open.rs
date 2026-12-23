//! Openwork: the lines of an ornament as metal one can see through, in one piece: a halo, a crown's
//! band, a gate, a sword's guard, a lantern's side.

use super::ink::*;
use super::{Design, Panel};
use relay_mesh::Mesh;
use std::collections::HashMap;

/// The ornament of a panel as something solid lying flat, `t` thick on its crests, of about so many
/// triangles at most. What touches nothing is joined to what is nearest it by a short bar.
pub fn made(d: &Design, panel: &Panel, t: f32, tris: usize, thin: impl Fn(&Mesh, usize) -> Result<Mesh, String>) -> Result<Mesh, String> {
    let size = sub(panel.hi, panel.lo);
    let cell = (d.line as f32 / 3.2).max(size[0].max(size[1]) / 1800.);
    if cell > d.line as f32 * 0.6 {
        return Err(format!("line={} is too fine for something {:.2} m across: {:.4} or more", d.line, size[0].max(size[1]), size[0].max(size[1]) / 1080.));
    }
    let half = d.line as f32 / 2.;
    let (mut ink, strokes) = super::lines(d, panel, cell);
    let bars = join(&mut ink, half);
    let m = match strokes {
        Some(mut s) => { s.extend(bars); wires(&s, t, half, tris) }
        None => { let m = relief(&ink, t); closed(&if m.faces() > tris / 2 { thin(&m, tris / 2)? } else { m }) }
    };
    if m.faces() == 0 { return Err("this design draws nothing on so small a panel: a finer line= and size=".into()) }
    Ok(m)
}

/// Every stroke as a wire of its own, oval, as wide as it is drawn. They go into each other where they meet.
fn wires(strokes: &[Stroke], t: f32, half: f32, most: usize) -> Mesh {
    // As fine as so many triangles allow.
    let mut best = (Vec::new(), 4);
    for (by, sides) in [(0.05, 8), (0.09, 6), (0.16, 6), (0.24, 5), (0.4, 4), (0.7, 4), (1., 3)] {
        // A long line shows its corners from afar, a bud does not.
        let fine = |s: &Stroke| { let l: f32 = s.at.windows(2).map(|w| len(sub(w[1].0, w[0].0))).sum(); by * (half * 30. / l.max(half)).clamp(0.12, 1.) };
        let kept: Vec<Stroke> = strokes.iter().map(|s| Stroke { at: straightened(&s.at, half * fine(s)), over: s.over }).collect();
        let count: usize = kept.iter().map(|s| if ball(s) { sides * 8 } else { s.at.len() * sides * 2 }).sum();
        best = (kept, sides);
        if count <= most { break }
    }
    // Still too many: the smallest buds are left out.
    let cost = |s: &Stroke| if ball(s) { best.1 * 8 } else { s.at.len() * best.1 * 2 };
    let mut all: usize = best.0.iter().map(cost).sum();
    if all > most {
        let long = |s: &Stroke| s.at.windows(2).map(|w| len(sub(w[1].0, w[0].0))).sum::<f32>().max(s.at[0].1);
        let mut order: Vec<usize> = (0..best.0.len()).collect();
        order.sort_by(|a, b| long(&best.0[*a]).total_cmp(&long(&best.0[*b])));
        let mut gone = vec![false; order.len()];
        for i in order { if all <= most { break } all -= cost(&best.0[i]); gone[i] = true }
        let mut i = 0;
        best.0.retain(|_| { i += 1; !gone[i - 1] });
    }
    let (kept, sides) = best;
    let (mut at, mut tris): (Vec<[f32; 3]>, Vec<[u32; 3]>) = (Vec::new(), Vec::new());
    // Where each point is on its own strip: along, round, and which strip.
    let mut lay: [Vec<f32>; 3] = Default::default();
    let mut strip = 0f32;
    let long = half * 160.;
    for s in &kept {
        let high = |r: f32| t / 2. * (r / half).sqrt().clamp(0.35, 1.6);
        // A bead is a wire of three rings, one point each at its ends.
        let line: Vec<(P, f32)> = if ball(s) {
            let (c, r) = s.at[0];
            [-0.94f32, -0.5, 0.5, 0.94].iter().map(|x| (add(c, [x * r, 0.]), r * (1. - x * x).sqrt())).collect()
        } else { s.at.clone() };
        let lift = if s.over { t * 0.35 } else { 0. };
        let n = line.len();
        let mut past = 0.;
        let mut last: Option<u32> = None;
        strip += 1.;
        let mut point = |p: [f32; 3], u: f32, v: f32, strip: f32| { at.push(p); for (l, x) in lay.iter_mut().zip([u, v, strip]) { l.push(x) } at.len() as u32 - 1 };
        for i in 0..n {
            let (p, r) = line[i];
            let way = unit(sub(line[(i + 1).min(n - 1)].0, line[i.saturating_sub(1)].0));
            if i > 0 { past += len(sub(p, line[i - 1].0)) }
            let over = lift * (std::f32::consts::PI * i as f32 / (n - 1).max(1) as f32).sin().max(0.);
            let side = left(way);
            let round = std::f32::consts::PI * (r + high(r)) / sides as f32;
            // One more point than it has sides: its strip is cut along its underside.
            let ring = |point: &mut dyn FnMut([f32; 3], f32, f32, f32) -> u32, u: f32, strip: f32| {
                let first = point([p[0], p[1], over - high(r)], u, 0., strip);
                for k in 1..=sides {
                    let a = k as f32 / sides as f32 * std::f32::consts::TAU;
                    let q = add(p, mul(side, a.sin() * r));
                    point([q[0], q[1], over - a.cos() * high(r)], u, k as f32 * round, strip);
                }
                first
            };
            // Its ends run out to a point.
            if i == 0 {
                let c = sub(p, mul(way, r * 0.6));
                let tips: Vec<u32> = (0..sides).map(|k| point([c[0], c[1], 0.], 0., (k as f32 + 0.5) * round, strip)).collect();
                past = r * 0.6;
                let own = ring(&mut point, past, strip);
                for (k, tip) in tips.iter().enumerate() { tris.push([*tip, own + k as u32, own + k as u32 + 1]) }
                last = Some(own);
                continue;
            }
            let own = ring(&mut point, past, strip);
            let was = last.expect("the ring before");
            for k in 0..sides as u32 {
                tris.push([was + k, own + k, own + k + 1]);
                tris.push([was + k, own + k + 1, was + k + 1]);
            }
            last = Some(own);
            if i == n - 1 {
                let c = add(p, mul(way, r * 0.6));
                for k in 0..sides { let tip = point([c[0], c[1], 0.], past + r * 0.6, (k as f32 + 0.5) * round, strip); tris.push([own + k as u32, tip, own + k as u32 + 1]) }
            } else if past > long {
                // A long one is laid out in several strips.
                strip += 1.;
                past = 0.;
                last = Some(ring(&mut point, 0., strip));
            }
        }
    }
    let strip = tris.iter().flatten().map(|v| [0, 1, 2].map(|k: usize| lay[k][*v as usize])).collect();
    let mut m = Mesh::from_triangles(at, &tris).weld(1e-6);
    m.set_layer(super::STRIP, relay_mesh::Domain::Corner, relay_mesh::Data::V3(std::sync::Arc::new(strip)));
    m
}

fn ball(s: &Stroke) -> bool {
    s.at.len() == 2 && s.at[0] == s.at[1]
}

/// The same line with no more points than it needs to stay within `by`, its width too.
fn straightened(l: &[(P, f32)], by: f32) -> Vec<(P, f32)> {
    if l.len() < 3 { return l.to_vec() }
    let mut keep = vec![false; l.len()];
    (keep[0], keep[l.len() - 1]) = (true, true);
    let mut todo = vec![(0, l.len() - 1)];
    // One that ends where it began is cut in its middle first.
    if len(sub(l[0].0, l[l.len() - 1].0)) < by { let m = l.len() / 2; keep[m] = true; todo = vec![(0, m), (m, l.len() - 1)] }
    while let Some((a, b)) = todo.pop() {
        if b < a + 2 { continue }
        let e = sub(l[b].0, l[a].0);
        let (mut worst, mut at) = (0., a);
        for i in a + 1..b {
            let d = sub(l[i].0, l[a].0);
            let t = (dot(d, e) / dot(e, e).max(1e-14)).clamp(0., 1.);
            let off = len(sub(d, mul(e, t))).max((l[i].1 - (l[a].1 + (l[b].1 - l[a].1) * t)).abs());
            if off > worst { (worst, at) = (off, i) }
        }
        if worst > by { keep[at] = true; todo.push((a, at)); todo.push((at, b)) }
    }
    l.iter().zip(keep).filter(|x| x.1).map(|x| *x.0).collect()
}

/// Bars between the pieces, the shortest that make one of them all.
fn join(d: &mut Drawn, half: f32) -> Vec<Stroke> {
    let (w, h) = (d.n[0], d.n[1]);
    let mut of = vec![u32::MAX; w * h];
    let mut pieces = 0u32;
    let round = |i: usize| -> [Option<usize>; 4] { let (x, y) = (i % w, i / w); [(x > 0).then(|| i - 1), (x + 1 < w).then(|| i + 1), (y > 0).then(|| i - w), (y + 1 < h).then(|| i + w)] };
    for i in 0..w * h {
        if d.off[i] >= 0. || of[i] != u32::MAX { continue }
        let mut todo = vec![i];
        of[i] = pieces;
        while let Some(k) = todo.pop() {
            for n in round(k).into_iter().flatten() {
                if d.off[n] < 0. && of[n] == u32::MAX { of[n] = pieces; todo.push(n) }
            }
        }
        pieces += 1;
    }
    if pieces < 2 { return Vec::new() }
    // Every empty place's nearest ink, handed on outwards.
    let mut from: Vec<u32> = (0..(w * h) as u32).map(|i| if of[i as usize] == u32::MAX { u32::MAX } else { i }).collect();
    let mut todo: std::collections::VecDeque<usize> = (0..w * h).filter(|i| from[*i] != u32::MAX).collect();
    let apart = |a: u32, b: u32| { let (a, b) = (a as usize, b as usize); ((a % w) as f32 - (b % w) as f32).hypot((a / w) as f32 - (b / w) as f32) };
    while let Some(i) = todo.pop_front() {
        for n in round(i).into_iter().flatten() {
            if from[n] == u32::MAX { from[n] = from[i]; todo.push_back(n) }
        }
    }
    let mut ways: HashMap<(u32, u32), (f32, u32, u32)> = HashMap::new();
    for i in 0..w * h {
        for n in [round(i)[1], round(i)[3]].into_iter().flatten() {
            let (a, b) = (from[i], from[n]);
            let (p, q) = (of[a as usize], of[b as usize]);
            if p == q { continue }
            let key = (p.min(q), p.max(q));
            let l = apart(a, b);
            let e = ways.entry(key).or_insert((f32::MAX, 0, 0));
            if l < e.0 { *e = (l, a, b) }
        }
    }
    let mut ways: Vec<_> = ways.into_iter().collect();
    ways.sort_by(|a, b| a.1.0.total_cmp(&b.1.0).then(a.0.cmp(&b.0)));
    let mut top: Vec<u32> = (0..pieces).collect();
    fn find(top: &mut [u32], mut i: u32) -> u32 { while top[i as usize] != i { top[i as usize] = top[top[i as usize] as usize]; i = top[i as usize]; } i }
    let place = |i: u32| add(d.lo, [(i as usize % w) as f32 * d.cell, (i as usize / w) as f32 * d.cell]);
    let mut bars = Vec::new();
    for ((p, q), (_, a, b)) in ways {
        let (p, q) = (find(&mut top, p), find(&mut top, q));
        if p == q { continue }
        top[p as usize] = q;
        let (a, b) = (place(a), place(b));
        let on = mul(unit(sub(b, a)), half);
        bars.push(Stroke::even([sub(a, on), add(b, on)], half * 0.8));
    }
    d.draw(&bars, half, 0.);
    bars
}

/// The lines as a relief: its outline where the ink ends, at 0, its crests `t` / 2 over it.
fn relief(d: &Drawn, t: f32) -> Mesh {
    let (w, h) = (d.n[0], d.n[1]);
    let place = |i: usize| add(d.lo, [(i % w) as f32 * d.cell, (i / w) as f32 * d.cell]);
    let mut at: Vec<[f32; 3]> = Vec::new();
    // Points on the ink by their place; points of the outline by the side they cut.
    let mut on: HashMap<usize, u32> = HashMap::new();
    let mut cut: HashMap<(usize, usize), u32> = HashMap::new();
    let mut tris: Vec<[u32; 3]> = Vec::new();
    for y in 0..h - 1 {
        for x in 0..w - 1 {
            let c = [y * w + x, y * w + x + 1, (y + 1) * w + x + 1, (y + 1) * w + x];
            let inked = c.map(|i| d.off[i] < 0.);
            if inked == [false; 4] { continue }
            // Round the square: its inked corners and where the outline crosses its sides.
            let mut loops: Vec<Vec<u32>> = vec![Vec::new()];
            // Two corners across from each other with nothing between them are two pieces.
            let apart = inked[0] == inked[2] && inked[1] == inked[3] && inked[0] != inked[1] && c.iter().map(|i| d.off[*i]).sum::<f32>() >= 0.;
            let first = if apart { (0..4).find(|k| !inked[*k]).unwrap_or(0) } else { 0 };
            for k in 0..4 {
                let (k, n) = ((first + k) % 4, (first + k + 1) % 4);
                let (a, b) = (c[k], c[n]);
                if inked[k] {
                    let v = *on.entry(a).or_insert_with(|| {
                        let p = place(a);
                        let z = t / 2. * (0.12 + 0.88 * d.crest[a].min(1.));
                        at.push([p[0], p[1], z]);
                        at.len() as u32 - 1
                    });
                    loops.last_mut().expect("one").push(v);
                }
                if inked[k] != inked[n] {
                    let v = *cut.entry((a.min(b), a.max(b))).or_insert_with(|| {
                        let (i, j) = (a.min(b), a.max(b));
                        let s = (d.off[i] / (d.off[i] - d.off[j])).clamp(0.02, 0.98);
                        let p = lerp(place(i), place(j), s);
                        at.push([p[0], p[1], 0.]);
                        at.len() as u32 - 1
                    });
                    loops.last_mut().expect("one").push(v);
                    if apart && inked[k] { loops.push(Vec::new()) }
                }
            }
            for l in loops.iter().filter(|l| l.len() > 2) {
                for k in 1..l.len() - 1 {
                    tris.push([l[0], l[k], l[k + 1]]);
                }
            }
        }
    }
    Mesh::from_triangles(at, &tris)
}

/// A relief and the same turned over under it, one closed skin. Its points know where on the panel
/// they are, so its pictures are laid out as it lies.
fn closed(top: &Mesh) -> Mesh {
    let mut at = top.positions.to_vec();
    let high = at.iter().map(|p| p[2]).fold(0., f32::max);
    // An edge from one side of a line to the other would be the same edge over and under: it is
    // raised in its middle.
    let rim = |p: &[f32; 3]| p[2] <= 1e-7;
    let mut edges: HashMap<(u32, u32), u32> = HashMap::new();
    for t in top.tris() { (0..3).for_each(|k| *edges.entry((t[k].min(t[(k + 1) % 3]), t[k].max(t[(k + 1) % 3]))).or_default() += 1) }
    let mut made: HashMap<(u32, u32), u32> = HashMap::new();
    let mut whole: Vec<[u32; 3]> = Vec::with_capacity(top.faces());
    for t in top.tris() {
        let mid: [Option<u32>; 3] = std::array::from_fn(|k| {
            let (a, b) = (t[k].min(t[(k + 1) % 3]), t[k].max(t[(k + 1) % 3]));
            if edges[&(a, b)] < 2 || !rim(&at[a as usize]) || !rim(&at[b as usize]) { return None }
            Some(*made.entry((a, b)).or_insert_with(|| {
                let (p, q) = (at[a as usize], at[b as usize]);
                at.push([(p[0] + q[0]) / 2., (p[1] + q[1]) / 2., high * 0.6]);
                at.len() as u32 - 1
            }))
        });
        // Round the triangle, new points in their places, cut from the first of them.
        let round: Vec<u32> = (0..3).flat_map(|k| [Some(t[k]), mid[k]]).flatten().collect();
        let first = round.iter().position(|v| mid.contains(&Some(*v))).unwrap_or(0);
        let n = round.len();
        whole.extend((1..n - 1).map(|k| [round[first], round[(first + k) % n], round[(first + k + 1) % n]]));
    }
    let under: Vec<u32> = (0..at.len()).map(|i| { let p = at[i]; if rim(&p) { i as u32 } else { at.push([p[0], p[1], -p[2]]); at.len() as u32 - 1 } }).collect();
    let mut tris = whole.clone();
    tris.extend(whole.iter().map(|t| [under[t[0] as usize], under[t[2] as usize], under[t[1] as usize]]));
    let [u, v] = [0, 1].map(|k| at.iter().map(|p| p[k]).collect::<Vec<f32>>());
    let one = vec![1f32; at.len()];
    let mut m = Mesh::from_triangles(at, &tris);
    for (name, x) in crate::ornament::LAID.into_iter().zip([u, v, one]) {
        m.set_layer(name, relay_mesh::Domain::Point, relay_mesh::Data::F32(std::sync::Arc::new(x)));
    }
    m
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::ornament::draw;

    #[test]
    fn openwork_is_one_closed_piece() {
        let d = Design { border: vec!["line".into(), "beads".into(), "line".into()], line: 0.002, size: 0.05, ..Default::default() };
        let ring = |r: f32| (0..64).map(|i| mul(way(i as f32 / 64. * std::f32::consts::TAU), r)).collect::<Vec<P>>();
        for p in [Panel::rect(0.12, 0.08), Panel::outline(&[ring(0.12), ring(0.07)]).unwrap()] {
            let mut ink = draw(&d, &p, 0.0006);
            join(&mut ink, 0.001);
            let m = closed(&relief(&ink, 0.004));
            // Every edge has two faces, and all of it hangs together.
            let mut edges: HashMap<(u32, u32), i32> = HashMap::new();
            let mut top: Vec<u32> = (0..m.vertices() as u32).collect();
            fn find(top: &mut [u32], mut i: u32) -> u32 { while top[i as usize] != i { top[i as usize] = top[top[i as usize] as usize]; i = top[i as usize]; } i }
            for t in m.tris() {
                for k in 0..3 {
                    let (a, b) = (t[k], t[(k + 1) % 3]);
                    *edges.entry((a.min(b), a.max(b))).or_default() += if a < b { 1 } else { -1 };
                    let (a, b) = (find(&mut top, a), find(&mut top, b));
                    top[a as usize] = b;
                }
            }
            assert!(edges.values().all(|n| *n == 0), "{} edges are open", edges.values().filter(|n| **n != 0).count());
            // As wires: each closed by itself once its strips are sewn, and no more of them than asked.
            let w = made(&d, &p, 0.004, 30_000, |m, _| Ok(m.clone())).unwrap().weld(1e-6);
            let mut open: HashMap<(u32, u32), i32> = HashMap::new();
            for t in w.tris() { (0..3).for_each(|k| { let (a, b) = (t[k], t[(k + 1) % 3]); *open.entry((a.min(b), a.max(b))).or_default() += if a < b { 1 } else { -1 } }) }
            let bad = open.values().filter(|n| **n != 0).count();
            assert!(w.faces() < 30_000 && bad == 0, "{} faces, {bad} edges open", w.faces());
            let roots = (0..m.vertices() as u32).map(|v| find(&mut top, v)).collect::<std::collections::HashSet<_>>().len();
            assert_eq!(roots, 1, "of {} faces", m.faces());
        }
    }
}
