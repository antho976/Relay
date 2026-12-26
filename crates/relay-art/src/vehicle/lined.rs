//! The inner side of what can be looked into: where a sheet is torn open, or ends in the air, a game draws nothing at
//! all of it from behind. What is seen so from round a vehicle gets a side of its own, turned the other way.

use super::rig::M;
use super::shell::{add, cross, dot, len, mul, sub, unit, Shell, P};
use std::collections::{HashMap, HashSet};

/// From where it is looked at: degrees round it and down on it. The first ten are enough for a second look; the last six,
/// from under it and over it, are for what opens, which turns its inside any way.
const VIEWS: [[f32; 2]; 22] = [
    [0., 8.], [45., 25.], [90., 8.], [135., 25.], [180., 8.], [225., 25.], [270., 8.], [315., 25.], [20., 62.], [200., -20.], [65., 45.], [115., 12.], [155., 45.], [245., 12.], [295., 45.], [335., 12.],
    [0., -45.], [90., -45.], [180., -45.], [270., -45.], [0., 85.], [0., -80.],
];

/// Which way one looks from a seat: ahead, down, to the sides and round.
const LOOKS: [[f32; 2]; 6] = [[180., 10.], [180., 50.], [90., 25.], [270., 25.], [0., 15.], [0., 80.]];

type T = ([[f32; 3]; 3], bool);
/// Which way it is looked at, and from where when not from outside: nothing nearer than that is seen.
type View = ([f32; 2], Option<[f32; 3]>);

/// Of each triangle, on how many pixels of a picture it is what is seen, of the glass and of what is behind it: its back, or
/// with `front` either side.
fn backs(all: &[T], ([turn, tilt], from): View, px: f32, front: bool) -> Vec<u32> {
    let ((ts, tc), (us, uc)) = (turn.to_radians().sin_cos(), tilt.to_radians().sin_cos());
    let (eye, right) = ([ts * uc, -tc * uc, us], [tc, ts, 0.]);
    let up = [eye[1] * right[2] - eye[2] * right[1], eye[2] * right[0] - eye[0] * right[2], eye[0] * right[1] - eye[1] * right[0]];
    let on = |a: [f32; 3], b: [f32; 3]| a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    let flat: Vec<[[f32; 3]; 3]> = all.iter().map(|t| t.0.map(|p| [on(p, right) / px, on(p, up) / px, on(p, eye)])).collect();
    let near = from.map_or(f32::MAX, |p| on(p, eye));
    let (mut lo, mut hi) = ([f32::MAX; 2], [f32::MIN; 2]);
    for t in &flat { for p in t { for k in 0..2 { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]) } } }
    let [w, h] = [0, 1].map(|k| (hi[k] - lo[k]).ceil().clamp(1., 3000.) as usize + 2);
    // What is nearest, and what is nearest of all that is no glass.
    let mut seen = [vec![(f32::MIN, 0u32); w * h], vec![(f32::MIN, 0u32); w * h]];
    for (n, (t, f)) in all.iter().zip(&flat).enumerate() {
        let [a, b, c] = f.map(|p| [p[0] - lo[0], p[1] - lo[1], p[2]]);
        let area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        if area.abs() < 1e-9 || a[2].max(b[2]).max(c[2]) > near { continue }
        // Where a back and a front lie in one place either may be seen, so the back counts.
        let near = if area < 0. { px * 0.02 } else { 0. };
        let span = |k: usize, m: usize| (((a[k].min(b[k]).min(c[k]) - 0.5).ceil().max(0.) as usize).min(m), (((a[k].max(b[k]).max(c[k]) - 0.5).floor() + 1.).max(0.) as usize).min(m));
        let ((x0, x1), (y0, y1)) = (span(0, w), span(1, h));
        for y in y0..y1 {
            for x in x0..x1 {
                let (qx, qy) = (x as f32 + 0.5 - a[0], y as f32 + 0.5 - a[1]);
                let u = (qx * (c[1] - a[1]) - qy * (c[0] - a[0])) / area;
                let v = ((b[0] - a[0]) * qy - (b[1] - a[1]) * qx) / area;
                if u < 0. || v < 0. || u + v > 1. { continue }
                let z = a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * v + near;
                let s = &mut seen[usize::from(!t.1)][y * w + x];
                if z > s.0 { *s = (z, (n as u32 + 1) * 2 + u32::from(area < 0.)) }
            }
        }
    }
    let mut out = vec![0; all.len()];
    for (glass, rest) in seen[0].iter().zip(&seen[1]) {
        let counts = |n: u32| n % 2 == 1 || front && n > 0;
        if glass.0 > rest.0 && counts(glass.1) { out[(glass.1 / 2) as usize - 1] += 1 }
        if counts(rest.1) { out[(rest.1 / 2) as usize - 1] += 1 }
    }
    out
}

/// The other side of the faces `open` names, a little behind them, and nearer where they end, so that nobody sees in between.
pub fn turned(s: &Shell, open: &[u32], by: f64) -> Shell {
    let mut on = vec![false; s.t.len()];
    open.iter().for_each(|t| on[*t as usize] = true);
    let place = |v: u32| s.p[v as usize].map(|x| (x * 1e5).round() as i64);
    let mut sides: HashMap<[[i64; 3]; 2], u32> = HashMap::new();
    let side = |t: &[u32; 3], i: usize| { let (a, b) = (place(t[i]), place(t[(i + 1) % 3])); if a < b { [a, b] } else { [b, a] } };
    s.t.iter().for_each(|t| (0..3).for_each(|i| *sides.entry(side(t, i)).or_default() += 1));
    let ends: HashSet<[i64; 3]> = sides.into_iter().filter(|x| x.1 == 1).flat_map(|x| x.0).collect();
    let mut way = vec![[0.; 3]; s.p.len()];
    for (t, _) in s.t.iter().zip(&on).filter(|x| *x.1) {
        let [a, b, c] = t.map(|v| s.p[v as usize]);
        let n = cross(sub(b, a), sub(c, a));
        if len(n) > 1e-12 { let n = unit(n); t.iter().for_each(|v| way[*v as usize] = add(way[*v as usize], n)) }
    }
    // Where more than two sheets meet, two of those turned here could run the same way along one edge: as if one lay wrong.
    let mut runs: HashMap<[[i64; 3]; 2], u32> = HashMap::new();
    let run = |t: &[u32; 3], i: usize| [place(t[i]), place(t[(i + 1) % 3])];
    s.t.iter().zip(&on).filter(|x| *x.1).for_each(|(t, _)| (0..3).for_each(|i| *runs.entry(run(t, i)).or_default() += 1));
    let mut out = Shell::default();
    let mut at = vec![u32::MAX; s.p.len()];
    for (i, ((t, soft), _)) in s.t.iter().zip(&s.soft).zip(&on).enumerate().filter(|x| *x.1.1) {
        let [a, b, c] = t.map(|v| s.p[v as usize]);
        let n = cross(sub(b, a), sub(c, a));
        // What has no area has no other side.
        if len(n) <= 1e-12 { continue }
        let n = unit(n);
        let alone = (0..3).any(|i| runs[&run(t, i)] > 1);
        let k = t.map(|v| {
            let far = if ends.contains(&place(v)) { 0.25 * by } else { by } + if alone { (i % 7) as f64 * 5e-6 } else { 0. };
            let v = v as usize;
            // Where a thin sheet's two sides share a point there is no way out for both: each face goes its own.
            if alone || len(way[v]) < 0.2 || dot(unit(way[v]), n) < 0.3 { return out.own(sub(s.p[v], mul(n, far)), mul(s.n[v], -1.)) }
            if at[v] == u32::MAX { at[v] = out.own(sub(s.p[v], mul(unit(way[v]), far)), mul(s.n[v], -1.)) }
            at[v]
        });
        out.t.push([k[0], k[2], k[1]]);
        out.soft.push(*soft);
    }
    out
}

type Part = (String, M, Shell);

/// Of each part's triangles, how much of each is seen, in square metres, where most of it is: from outside with all shut and
/// with what opens gone, and by who sits at `eyes`; and how wide the dots of a picture of it are.
pub fn shown(b: &[Part], eyes: &[P]) -> (Vec<Vec<f64>>, f64) {
    let (dots, px) = seen(b, 4, Some(eyes));
    let mut first = 0;
    let each = b.iter().map(|p| { first += p.2.t.len(); dots[first - p.2.t.len()..first].iter().map(|d| f64::from(*d) * f64::from(px * px)).collect() }).collect();
    (each, f64::from(px) / 2.)
}

/// What moves out of the way of what is behind it.
fn opens(bone: &str) -> bool { ["door", "hatch", "ramp", "bonnet", "tailgate", "canopy", "flap", "gun", "port"].iter().any(|n| bone.contains(n)) }

/// Of each triangle of all its parts, on how many pixels its back is seen where most of it is, and how wide a pixel is. The
/// first of `ways`: all of it, its body by itself, all but what opens, and that alone. With `eyes` it is either side that
/// counts, on dots twice as wide, and what is seen from there as well.
fn seen(b: &[Part], ways: usize, eyes: Option<&[P]>) -> (Vec<u32>, f32) {
    let small = |p: P| p.map(|x| x as f32);
    let px = (long(b) as f32 / 1900.).max(0.0020) * if eyes.is_some() { 2. } else { 1. };
    let body = b.first().map_or("", |p| p.0.as_str());
    let all: usize = b.iter().map(|p| p.2.t.len()).sum();
    let scenes: [&(dyn Fn(&str) -> bool + Sync); 4] = [&|_| true, &|n| n == body, &|n| !opens(n), &|n| opens(n)];
    let mut most = vec![0u32; all];
    for (k, way) in scenes.iter().take(ways).enumerate() {
        let mut of = Vec::new();
        let mut shown: Vec<T> = Vec::new();
        let mut first = 0u32;
        for (n, m, s) in b {
            if way(n) {
                of.extend(first..first + s.t.len() as u32);
                shown.extend(s.t.iter().map(|t| (t.map(|v| small(s.p[v as usize])), matches!(m, M::Glass | M::Clear))));
            }
            first += s.t.len() as u32;
        }
        if shown.is_empty() { continue }
        // On threads of its own, as rayon's are waiting for this vehicle.
        let shown = &shown;
        let views = if ways == 1 { 10 } else { [16, 10, 10, 22][k] };
        let mut views: Vec<View> = VIEWS[..views].iter().map(|v| (*v, None)).collect();
        if k == 0 { for p in eyes.unwrap_or_default() { views.extend(LOOKS.map(|v| (v, Some(small(*p))))) } }
        let views = &views;
        let look = move |i: usize| views.iter().skip(i).step_by(4).map(|v| backs(shown, *v, px, eyes.is_some())).collect::<Vec<_>>();
        let found: Vec<Vec<u32>> = std::thread::scope(|s| (0..4).map(|i| s.spawn(move || look(i))).collect::<Vec<_>>().into_iter().flat_map(|t| t.join().unwrap_or_default()).collect());
        for d in &found { for (n, d) in of.iter().zip(d) { let m = &mut most[*n as usize]; *m = (*m).max(*d) } }
    }
    (most, px)
}

fn long(b: &[Part]) -> f64 {
    let (mut lo, mut hi) = ([f64::MAX; 3], [f64::MIN; 3]);
    for p in b.iter().flat_map(|(_, _, s)| s.t.iter().flatten().map(|v| s.p[*v as usize])) { for k in 0..3 { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]) } }
    (0..3).map(|k| hi[k] - lo[k]).fold(0., f64::max)
}

/// Of each part, the faces that need another side.
fn open(b: &[Part], ways: usize) -> Vec<Vec<u32>> {
    let (dots, px) = seen(b, ways, None);
    let mut first = 0;
    b.iter().map(|(n, m, s)| {
        let dots = &dots[first..first + s.t.len()];
        first += s.t.len();
        // A second pane would make a window twice as dark. Only what lifts up whole is looked at from under it.
        if matches!(m, M::Glass | M::Clear) && !n.contains("canopy") { return Vec::new() }
        // A dot by itself is where two edges meet; of a little face its neighbours are seen too, of a large one a good part or a patch.
        let mut round = vec![0; s.p.len()];
        s.t.iter().zip(dots).for_each(|(t, d)| t.iter().for_each(|v| round[*v as usize] += *d));
        // And of what is round those the little faces, which are seen from beside these places.
        let mut near = vec![false; s.p.len()];
        let size = |t: &[u32; 3]| { let [a, b, c] = t.map(|v| s.p[v as usize]); len(cross(sub(b, a), sub(c, a))) / 2. / f64::from(px * px) };
        for (t, d) in s.t.iter().zip(dots).filter(|x| *x.1 > 0) {
            let all = size(t);
            let most = t.iter().map(|v| round[*v as usize]).max().unwrap_or(0);
            if most > 16 || most > 4 && f64::from(*d) > 0.04 * all { t.iter().for_each(|v| near[*v as usize] = true) }
        }
        (0..s.t.len()).filter(|t| s.t[*t].iter().any(|v| near[*v as usize]) && (dots[*t] > 0 || *m == M::Sail || size(&s.t[*t]) < 40.)).map(|t| t as u32).collect()
    }).collect()
}

/// Gives all that can be looked into its other side. Twice, the second time nearer: a side put behind one sheet can come out of the next.
pub fn lined(b: &mut [Part]) -> Vec<(f64, Vec<Vec<u32>>)> {
    let by = long(b) * 1.5e-4 + 0.0006;
    [(by, 4), (by * 0.3, 1)].map(|(by, ways)| {
        let open = open(b, ways);
        for (p, o) in b.iter_mut().zip(&open) { let back = turned(&p.2, o, by); p.2.add(&back) }
        (by, open)
    }).to_vec()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn nobody_looks_into_a_torn_sheet() {
        // One of each sort: thin sheets, great tears, and what flies.
        for (kind, wrecked) in [("car", false), ("truck", true), ("spaceship", true)] {
            let mut b = super::super::drawn(kind, 1.6);
            if wrecked { super::super::wreck::wreck(&mut b, kind, 1) }
            let before = seen(&b.parts, 1, None).0.iter().sum::<u32>();
            lined(&mut b.parts);
            let after = seen(&b.parts, 1, None).0.iter().sum::<u32>();
            assert!(after < 5000.max(before / 5), "{kind}, wrecked {wrecked}: {before} pixels of backs, and still {after}");
        }
    }
}
