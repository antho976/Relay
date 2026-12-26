//! A thing that blew up from within: its lid is gone, its side is torn from the top down into strips, and these are bent
//! out, as a drum, a can or a barrel looks after it. What is closed comes out as a closed skin of sheet metal.

use crate::render::sample::hash;
use relay_mesh::math::{add, cross, len, mul, sub, V3};
use relay_mesh::Mesh;
use std::collections::HashMap;

/// How it is torn: how far its strips are bent out, in degrees, how many there are, and from what share of its height on.
#[derive(Debug, Clone, Copy, PartialEq, serde::Serialize)]
pub struct Torn {
    pub open: f64,
    pub petals: u32,
    pub start: f64,
    pub seed: u32,
    /// What of it: 0 the shell that stays, 1 the lid that flew, crumpled; from 2 on a scrap of its side, each another.
    #[serde(skip_serializing_if = "shell")]
    pub piece: u32,
}

fn shell(x: &u32) -> bool {
    *x == 0
}

/// Smooth from 0 to 1 and back, about every `x` of 1.
fn wave(x: f32, seed: u32) -> f32 {
    let i = x.floor();
    let t = x - i;
    let v = |k: i32| hash((i as i32 + k) as u32 ^ hash(seed)) as f32 / u32::MAX as f32;
    v(0) + (v(1) - v(0)) * t * t * (3. - 2. * t)
}

/// With no edge longer than so much, and split nowhere else: a drum's small ribs stay as they are.
fn finer(m: &Mesh, edge: f32) -> Mesh {
    let m = m.weld(1e-6).triangulate();
    let (mut p, mut tris) = (m.positions.to_vec(), m.tris().collect::<Vec<_>>());
    for _ in 0..12 {
        let mut mids: HashMap<(u32, u32), u32> = HashMap::new();
        for t in &tris {
            for k in 0..3 {
                let (a, b) = (t[k].min(t[(k + 1) % 3]), t[k].max(t[(k + 1) % 3]));
                if len(sub(p[a as usize], p[b as usize])) > edge { mids.entry((a, b)).or_insert_with(|| { p.push(mul(add(p[a as usize], p[b as usize]), 0.5)); p.len() as u32 - 1 }); }
            }
        }
        if mids.is_empty() { break }
        tris = tris.iter().flat_map(|t| {
            let half: [Option<u32>; 3] = std::array::from_fn(|k| mids.get(&(t[k].min(t[(k + 1) % 3]), t[k].max(t[(k + 1) % 3]))).copied());
            // Turned so that the edge that is split is its first, or the one that is not is its last.
            let turn = match half.iter().flatten().count() { 1 => half.iter().position(Option::is_some), 2 => half.iter().position(Option::is_none).map(|k| (k + 1) % 3), _ => Some(0) }.unwrap_or(0);
            let ([a, b, c], h): ([u32; 3], [Option<u32>; 3]) = (std::array::from_fn(|k| t[(k + turn) % 3]), std::array::from_fn(|k| half[(k + turn) % 3]));
            match h {
                [Some(x), None, None] => vec![[a, x, c], [x, b, c]],
                [Some(x), Some(y), None] => vec![[a, x, c], [x, y, c], [x, b, y]],
                [Some(x), Some(y), Some(z)] => vec![[a, x, z], [x, b, y], [z, y, c], [x, y, z]],
                _ => vec![[a, b, c]],
            }
        }).collect();
    }
    Mesh::from_triangles(p, &tris)
}

pub(crate) fn burst(m: Mesh, a: &Torn) -> Result<Mesh, String> {
    let (lo, hi) = m.bounds().ok_or("nothing to burst")?;
    let size: V3 = sub(hi, lo);
    let tall = size[2];
    if tall < 1e-6 || size[0].min(size[1]) < 1e-6 {
        return Err("burst() is for what is closed and stands in z, such as a drum".into());
    }
    let m = finer(&m, size[0].max(size[1]).max(tall) / 34.);
    if a.piece > 0 { return flown(&m, a, lo, size) }
    let (mid, wide) = ([(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2.], size[0].max(size[1]) / 2.);
    let n = a.petals.max(2) as usize;
    let u = |i: usize, k: u32| hash(i as u32 ^ hash(a.seed ^ k.wrapping_mul(0x9e37_79b9))) as f32 / u32::MAX as f32;
    const TAU: f32 = std::f32::consts::TAU;
    // Where each tear is at its foot, and how low that is; it goes up in zigzags.
    let tears: Vec<(f32, f32)> = (0..n).map(|i| ((i as f32 + 0.55 * u(i, 1)) / n as f32 * TAU, lo[2] + tall * (a.start as f32 + 0.22 * u(i, 2)).min(0.9))).collect();
    let at = |i: usize, z: f32| tears[i].0 + TAU / n as f32 * 0.42 * (wave((z - lo[2]) / tall * 7., a.seed ^ (i as u32 * 77 + 5)) - 0.5);
    let turn = |p: V3| (p[1] - mid[1]).atan2(p[0] - mid[0]).rem_euclid(TAU);
    let petal = |p: V3| (0..n).filter(|i| turn(p) >= at(*i, p[2])).max().unwrap_or(n - 1);
    // The foot of the tear a place is nearest to.
    let foot = |p: V3| {
        let off = |i: usize| { let d = (turn(p) - at(i, p[2])).abs() % TAU; d.min(TAU - d) };
        tears[(0..n).min_by(|x, y| off(*x).total_cmp(&off(*y))).unwrap_or(0)].1
    };
    let (mut points, mut home, mut tris) = (Vec::new(), Vec::new(), Vec::new());
    let mut made: HashMap<(u32, usize), u32> = HashMap::new();
    for t in m.tris() {
        let p = t.map(|v| m.positions[v as usize]);
        let c = mul(add(add(p[0], p[1]), p[2]), 1. / 3.);
        let way = cross(sub(p[1], p[0]), sub(p[2], p[0]));
        let up = (c[2] - lo[2]) / tall;
        let flat = way[2].abs() > 0.7 * (way[0] * way[0] + way[1] * way[1] + way[2] * way[2]).sqrt();
        // Its lid has flown off, and bites out of its rim with it.
        if up > 0.8 && flat && (c[0] - mid[0]).hypot(c[1] - mid[1]) < wide * 0.93 || up > 0.72 + 0.5 * wave(turn(c) / TAU * 19., a.seed ^ 0x51) { continue }
        let own = petal(c);
        tris.push(std::array::from_fn::<u32, 3, _>(|k| {
            let key = if p[k][2] > foot(p[k]) { own } else { usize::MAX };
            *made.entry((t[k], key)).or_insert_with(|| { points.push(p[k]); home.push(key); points.len() as u32 - 1 })
        }));
    }
    if tris.is_empty() { return Err("burst() left nothing of it".into()) }
    // It tore in long bends, and not in steps from one face to the next.
    let mut both: HashMap<(u32, u32), u32> = HashMap::new();
    tris.iter().for_each(|t| (0..3).for_each(|k| *both.entry((t[k], t[(k + 1) % 3])).or_default() += 1));
    let mut rim: Vec<(u32, u32)> = both.keys().filter(|(a, b)| !both.contains_key(&(*b, *a))).copied().collect();
    rim.sort_unstable();
    for _ in 0..3 {
        let mut sum: HashMap<u32, (V3, f32)> = HashMap::new();
        for (a, b) in &rim {
            for (x, y) in [(*a, *b), (*b, *a)] { let s = sum.entry(x).or_insert(([0.; 3], 0.)); *s = (add(s.0, points[y as usize]), s.1 + 1.) }
        }
        sum.into_iter().for_each(|(v, (s, n))| { let p: &mut V3 = &mut points[v as usize]; *p = add(mul(*p, 0.5), mul(s, 0.5 / n)) });
    }
    let open = (a.open as f32).to_radians();
    for (p, own) in points.iter_mut().zip(&home) {
        let share = ((p[2] - lo[2]) / tall).clamp(0., 1.);
        // What did not tear is blown out and dented.
        let swell = 0.13 * (share * std::f32::consts::PI).sin().max(0.) * wave(turn(*p) / TAU * 6. + share * 2., a.seed ^ 0x77);
        (0..2).for_each(|k| p[k] = mid[k] + (p[k] - mid[k]) * (1. + swell));
        if *own == usize::MAX { continue }
        let i = *own;
        let j = (i + 1) % n;
        let hinge = tears[i].1.max(tears[j].1);
        let on = p[2] - hinge;
        if on <= 0. { continue }
        let far = (at(j, hinge) - at(i, hinge)).rem_euclid(TAU);
        let (s, c) = (at(i, hinge) + far / 2.).sin_cos();
        // Round an arc, each strip by its own.
        let bent = open * (0.45 + 0.85 * u(i, 3)) / (hi[2] - hinge).max(1e-4);
        let (gs, gc) = (bent * on).sin_cos();
        let (out, side) = ((p[0] - mid[0]) * c + (p[1] - mid[1]) * s - wide, -(p[0] - mid[0]) * s + (p[1] - mid[1]) * c);
        let crease = wide * 0.16 * (wave(on / tall * 6. + side / wide * 2.5, a.seed ^ (i as u32 + 900)) - 0.5) * (on / tall * 3.).min(1.);
        let r = wide + out * gc + (1. - gc) / bent + crease * gc;
        let side = side * (1. - 0.25 * on / tall);
        *p = [mid[0] + r * c - side * s, mid[1] + r * s + side * c, hinge + gs / bent - (out + crease) * gs];
    }
    Ok(sheet(points, tris, wide * 0.012))
}

/// A piece that flew, about its own middle: bent and crumpled as what was torn off and struck the ground.
fn flown(m: &Mesh, a: &Torn, lo: V3, size: V3) -> Result<Mesh, String> {
    let (mid, wide, seed) = ([lo[0] + size[0] / 2., lo[1] + size[1] / 2.], size[0].max(size[1]) / 2., a.seed ^ (a.piece * 7919));
    let u = |k: u32| hash(seed ^ k.wrapping_mul(0x9e37_79b9)) as f32 / u32::MAX as f32;
    const TAU: f32 = std::f32::consts::TAU;
    // Where on its side a scrap was, how far round it goes and how high.
    let (at, round, low, high) = (TAU * u(1), TAU * (0.055 + 0.06 * u(2)), 0.12 + 0.35 * u(3), 0.20 + 0.22 * u(4));
    let mut made: HashMap<u32, u32> = HashMap::new();
    let (mut points, mut tris) = (Vec::new(), Vec::new());
    for t in m.tris() {
        let p = t.map(|v| m.positions[v as usize]);
        let c = mul(add(add(p[0], p[1]), p[2]), 1. / 3.);
        let way = cross(sub(p[1], p[0]), sub(p[2], p[0]));
        let (up, flat) = ((c[2] - lo[2]) / size[2], way[2] > 0.7 * len(way));
        let keep = if a.piece == 1 { up > 0.8 && flat && (c[0] - mid[0]).hypot(c[1] - mid[1]) < wide * 0.97 } else {
            let off = ((c[1] - mid[1]).atan2(c[0] - mid[0]) - at + TAU * 1.5).rem_euclid(TAU) - TAU / 2.;
            let ragged = wave(up * 9., seed ^ 3) - 0.5;
            !flat && (c[0] - mid[0]).hypot(c[1] - mid[1]) > wide * 0.8 && off.abs() < round * (0.8 + 0.7 * ragged) && ((up - low) / high - 0.5).abs() < 0.42 + 0.25 * (wave(off / round * 3. + 5., seed ^ 9) - 0.5)
        };
        if !keep { continue }
        tris.push(t.map(|v| *made.entry(v).or_insert_with(|| { points.push(m.positions[v as usize]); points.len() as u32 - 1 })));
    }
    if tris.is_empty() { return Err(format!("burst() found nothing of piece {} on it", a.piece)) }
    let (mut from, mut to) = ([f32::MAX; 3], [f32::MIN; 3]);
    points.iter().for_each(|p| (0..3).for_each(|k| { from[k] = from[k].min(p[k]); to[k] = to[k].max(p[k]) }));
    let c = mul(add(from, to), 0.5);
    let bend = if a.piece == 1 { 0.9 } else { 1.6 } * (0.6 + 0.8 * u(5)) / wide;
    let (s, k) = (TAU * u(6)).sin_cos();
    for p in &mut points {
        let mut q = sub(*p, c);
        // Creased in slow folds, then rolled up a little about a line through it.
        let fold = wide * 0.13 * ((wave(q[0] / wide * 3. + 7., seed ^ 21) - 0.5) + (wave(q[1] / wide * 3.4 + 9., seed ^ 22) - 0.5) + 0.6 * (wave((q[0] + q[2]) / wide * 6. + 11., seed ^ 23) - 0.5));
        if a.piece == 1 {
            let (x, y) = (q[0] * k + q[1] * s, q[1] * k - q[0] * s);
            let (bs, bc) = (x * bend).sin_cos();
            q = [bs / bend, y, (1. - bc) / bend + fold];
        } else {
            let out = [at.cos(), at.sin()];
            let (bs, bc) = (q[2] * bend).sin_cos();
            let lift = (1. - bc) / bend + fold;
            q = [q[0] + out[0] * lift, q[1] + out[1] * lift, bs / bend];
        }
        *p = q;
    }
    Ok(sheet(points, tris, wide * 0.012))
}

/// Of one side of a sheet both, and the edge where it tore.
fn sheet(mut points: Vec<V3>, mut tris: Vec<[u32; 3]>, thick: f32) -> Mesh {
    let sheet = Mesh::from_triangles(points.clone(), &tris);
    let thick = thick.max(1e-5);
    let normals = crate::rig::smooth_normals(&sheet);
    let many = points.len() as u32;
    points.extend(sheet.positions.iter().zip(&normals).map(|(p, n)| sub(*p, mul(*n, thick))));
    let mut edges: HashMap<(u32, u32), u32> = HashMap::new();
    tris.iter().for_each(|t| (0..3).for_each(|k| *edges.entry((t[k], t[(k + 1) % 3])).or_default() += 1));
    let mut rims: Vec<(u32, u32)> = edges.keys().filter(|(a, b)| !edges.contains_key(&(*b, *a))).copied().collect();
    rims.sort_unstable();
    let inner: Vec<[u32; 3]> = tris.iter().map(|t| [t[0] + many, t[2] + many, t[1] + many]).collect();
    tris.extend(inner);
    for (a, b) in rims { tris.extend([[b, a, a + many], [b, a + many, b + many]]) }
    Mesh::from_triangles(points, &tris)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_drum_that_blew_up_is_torn_open_and_still_one_closed_skin() {
        let ring = |r: f32, z: f32| (0..48).map(move |i| { let (s, c) = (i as f32 / 48. * std::f32::consts::TAU).sin_cos(); [r * c, r * s, z] });
        let points: Vec<V3> = ring(0.29, 0.).chain(ring(0.29, 0.88)).chain([[0.; 3], [0., 0., 0.88]]).collect();
        let faces: Vec<Vec<u32>> = (0..48u32).flat_map(|i| { let j = (i + 1) % 48; [vec![i, j, j + 48, i + 48], vec![j, i, 96], vec![i + 48, j + 48, 97]] }).collect();
        let a = Torn { open: 95., petals: 7, start: 0.35, seed: 3, piece: 0 };
        let m = burst(Mesh::from_faces(points, &faces.iter().map(Vec::as_slice).collect::<Vec<_>>()), &a).unwrap();
        // Every edge has a face on both sides.
        let mut edges: HashMap<(u32, u32), i32> = HashMap::new();
        m.tris().for_each(|t| (0..3).for_each(|k| *edges.entry((t[k], t[(k + 1) % 3])).or_default() += 1));
        assert!(edges.iter().all(|((a, b), n)| edges.get(&(*b, *a)) == Some(n)), "it is closed");
        let room: f32 = m.tris().map(|t| { let p = t.map(|v| m.positions[v as usize]); len(cross(sub(p[1], p[0]), sub(p[2], p[0]))) / 2. }).sum();
        assert!(room > 2.4, "no face of it is lost but its lid: {room} square metres on both sides");
        // It stands on the same foot, has no lid, and its strips reach out.
        let (lo, hi) = m.bounds().unwrap();
        assert!(lo[2].abs() < 0.01 && hi[0].max(hi[1]).max(-lo[0]).max(-lo[1]) > 0.45, "{lo:?} {hi:?}");
        assert!(!m.positions.iter().any(|p| p[0].hypot(p[1]) < 0.15 && p[2] > 0.3), "one looks into it from above");
    }
}
