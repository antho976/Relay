//! Lapels: the cloth by each edge of an open front, from the collar down to where it would button, turned back over itself.
//! It goes round in a roll that is full at the neck and flat at the button, and lies on the chest from there; its upper edge
//! runs out from under the collar, so that the two make a notch.

use super::*;

const ROWS: usize = 24;
const ROLL: usize = 4;
const OUT: usize = 8;

/// `w` wide at the notch, `t` thick.
pub(super) fn lapels(s: &Sheet, w: f32, t: f32) -> Result<Vec<Mesh>, String> {
    let all = edges(s);
    if all.is_empty() {
        return Err("lapels fold back from the edges of an open front, and this garment has none".into());
    }
    let off = s.uv.iter().map(|u| u[0]).fold(f32::MIN, f32::max) + 1.;
    all.iter().enumerate().map(|(i, l)| one(s, l, w, t, off + 0.4 * i as f32).map(|m| m.0)).collect()
}

/// Where the buttons are that hold them back: down the outer edge of each, and the way out there.
pub(super) fn studs(s: &Sheet, w: f32, t: f32) -> Result<Vec<(V3, V3)>, String> {
    Ok(edges(s).iter().map(|l| one(s, l, w, t, 0.).map(|m| m.1)).collect::<Result<Vec<_>, _>>()?.concat())
}

/// How low they go on a front from `lo` to `hi`: a little above the middle of what a coat buttons over.
pub(super) fn ends(lo: f32, hi: f32) -> f32 { hi - (hi - lo).min(0.62) * 0.48 }

fn one(s: &Sheet, line: &[V3], w: f32, t: f32, off: f32) -> Result<(Mesh, Vec<(V3, V3)>), String> {
    let (lo, hi) = line.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[2]), b.max(p[2])));
    let (top, low) = (hi - 0.024, ends(lo, hi));
    // Evenly down it, without the small waves of its edge.
    let at = |z: f32| -> V3 { let k = line.partition_point(|p| p[2] > z).clamp(1, line.len() - 1); let (a, b) = (line[k - 1], line[k]); lerp(a, b, ((a[2] - z) / (a[2] - b[2]).max(1e-6)).clamp(0., 1.)) };
    let mut edge: Vec<V3> = (0..=ROWS).map(|i| at(top + (low - top) * i as f32 / ROWS as f32)).collect();
    for _ in 0..3 { edge = (0..=ROWS).map(|i| if i == 0 || i == ROWS { edge[i] } else { mul(add(add(edge[i - 1], mul(edge[i], 2.)), edge[i + 1]), 0.25) }).collect() }
    let down = |i: usize| unit(sub(edge[(i + 2).min(ROWS)], edge[i.saturating_sub(2)]));
    let out = |p: V3| -> Option<(V3, f32, f32)> { let (_, c, tri) = s.tree.nearest(p, 0.05)?; let (n, half) = s.out(&s.place(tri as usize, c)); Some((n, half, dot(sub(p, c), n))) };
    let mut n: Vec<V3> = edge.iter().map(|p| out(*p).map_or([0., -1., 0.], |o| o.0)).collect();
    for _ in 0..6 { n = (0..=ROWS).map(|i| unit(add(add(n[i.saturating_sub(1)], mul(n[i], 2.)), n[(i + 1).min(ROWS)]))).collect() }
    // Which way the cloth is from its edge.
    let side = |k: f32| (0..=ROWS).filter_map(|i| s.tree.nearest(add(edge[i], mul(unit(cross(n[i], down(i))), 0.02 * k)), 0.1).map(|x| x.0)).sum::<f32>();
    let sign = if side(1.) < side(-1.) { 1. } else { -1. };
    let grid: Vec<Vec<V3>> = (0..=ROWS).map(|i| {
        let x = i as f32 / ROWS as f32;
        let inward = mul(unit(cross(n[i], down(i))), sign);
        // The notch slants down from the neck, and the rows under it even out.
        let slant = 0.62 * (1. - x / 0.4).max(0.).powi(2);
        let way = unit(add(inward, mul(down(i), slant)));
        let wide = w * (1. - x.powf(1.6)).max(0.012);
        let half = out(edge[i]).map_or(t / 2., |o| o.1);
        // Full where it turns at the neck, flat at the button.
        let r = (half + t / 2. + 0.0006) / 2. + 0.0028 * (1. - x);
        let mut l: Vec<V3> = vec![add(edge[i], mul(inward, 0.004))];
        for k in 0..=ROLL {
            let a = PI * k as f32 / ROLL as f32;
            l.push(add(edge[i], add(mul(n[i], r * (1. - a.cos())), mul(inward, -r * a.sin()))));
        }
        let (mut q, mut way) = (l[ROLL + 1], way);
        for k in 1..=OUT {
            q = add(q, mul(way, wide / OUT as f32));
            let y = k as f32 / OUT as f32;
            if let Some((m, half, d)) = out(q) {
                // Down from the roll until it lies; a hair of belly between.
                let lies = half + t / 2. + 0.0006;
                let to = lies + (2. * r - lies).max(0.) * (1. - y).powi(2) + 0.0018 * (1. - x) * (PI * y).sin();
                q = add(q, mul(m, to - d));
                way = unit(sub(way, mul(m, dot(way, m))));
            }
            l.push(q);
        }
        l
    }).collect();
    let mut grid = grid;
    // Over the cloth's small folds, not into each.
    for _ in 0..8 {
        let was = grid.clone();
        for i in 0..=ROWS { for k in ROLL + 2..ROLL + 2 + OUT {
            let along = if i == 0 || i == ROWS { was[i][k] } else { mul(add(was[i - 1][k], was[i + 1][k]), 0.5) };
            let across = if k == ROLL + 1 + OUT { along } else { mul(add(was[i][k - 1], was[i][k + 1]), 0.5) };
            let mut q = lerp(was[i][k], mul(add(along, across), 0.5), 0.5);
            if let Some((m, half, d)) = out(q) { let deep = half + t / 2. + 0.0006 - d; if deep > 0. { q = add(q, mul(m, deep)) } }
            grid[i][k] = q;
        } }
    }
    // To its end it goes in from the edge and down into the cloth, or the front would have a step there.
    for i in 0..=ROWS {
        let x = ((i as f32 / ROWS as f32 - 0.72) / 0.28).clamp(0., 1.);
        let s = x * x * (3. - 2. * x);
        if s <= 0. { continue }
        let inward = mul(unit(cross(n[i], down(i))), sign);
        for q in &mut grid[i] { *q = add(*q, add(mul(inward, 0.0065 * s), mul(n[i], -(t * 1.6 + 0.003) * s * s))) }
    }
    let wide_of = grid[0].len();
    let studs = [3usize, 7, 11, 15, 18].iter().filter_map(|i| { let l = &grid[*i]; let q = lerp(l[wide_of - 1], l[wide_of - 4], (0.013 / len(sub(l[wide_of - 1], l[wide_of - 4])).max(1e-4)).min(1.)); out(q).map(|o| (add(q, mul(o.0, t / 2. - 0.0004)), o.0)) }).collect();
    let long: Vec<f32> = std::iter::once(0.).chain(edge.windows(2).scan(0., |s, e| { *s += len(sub(e[1], e[0])); Some(*s) })).collect();
    let far: Vec<Vec<f32>> = grid.iter().map(|l| std::iter::once(0.).chain(l.windows(2).scan(0., |s, e| { *s += len(sub(e[1], e[0])); Some(*s) })).collect()).collect();
    let (mut tris, mut uv) = (Vec::new(), Vec::new());
    for i in 0..ROWS { for k in 0..wide_of - 1 {
        let q = [(i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k)];
        // Its good side is out, on the left as on the right.
        for c in if sign > 0. { [[0, 2, 1], [0, 3, 2]] } else { [[0, 1, 2], [0, 2, 3]] } {
            tris.push(c.map(|c: usize| (q[c].0 * wide_of + q[c].1) as u32));
            uv.extend(c.map(|c| [off + if sign > 0. { -1. } else { 1. } * far[q[c].0][q[c].1], -long[q[c].0]]));
        }
    } }
    let mut m = Mesh::from_triangles(grid.into_iter().flatten().collect(), &tris);
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    let mut o = super::super::thick(&m, t, &[], false, 0.);
    let faces = o.faces();
    o.set_layer("worn", Domain::Face, Data::U32(Arc::new(vec![1; faces])));
    Ok((o, studs))
}
