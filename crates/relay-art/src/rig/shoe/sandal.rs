//! Sandals: a bed the bare foot stands on, and straps drawn taut over the skin itself. One with a high
//! heel is made on the flat foot like any other shoe, straps and all, and bent with it.

use super::last::{Foot, Last};
use super::{post, sole, Design};
use crate::rig::fitted::trim::{strap, turn, Track};
use crate::rig::fitted::{ease, Bits};
use crate::rig::Figure;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, len, lerp, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

/// How finely the skin under a strap is felt, round it and across it.
const ROUND: usize = 72;
const ACROSS: usize = 5;

/// A strap's own surface: the skin cut by a few planes beside each other, each cut drawn taut.
struct Taut {
    /// For each plane a ring of places, by the angle from its front or top.
    rows: Vec<Vec<V3>>,
    mid: V3,
    up: V3,
    half: f32,
}

impl Taut {
    /// The planes go through `mid`, along x and `ahead`.
    fn new(skin: &Bvh, mid: V3, ahead: V3, half: f32, k: f32) -> Taut {
        let ahead = unit(ahead);
        // Across the strap: up the leg, or back along the foot.
        let up = unit([0., -ahead[2], ahead[1]]);
        let rows = (0..ACROSS).map(|j| {
            let c = add(mid, mul(up, half * (j as f32 / (ACROSS - 1) as f32 * 2. - 1.)));
            let r: Vec<f32> = (0..ROUND).map(|i| {
                let (s, a) = (i as f32 / ROUND as f32 * TAU).sin_cos();
                // From outside in, or a hollow under the ankle's bones would end the ray too soon.
                let d = add([s, 0., 0.], mul(ahead, a));
                let far = 0.10 * k;
                skin.ray(add(c, mul(d, far)), mul(d, -1.), far).map_or(0.010 * k, |h| far - h.t)
            }).collect();
            taut(&r).into_iter().enumerate().map(|(i, r)| { let (s, a) = (i as f32 / ROUND as f32 * TAU).sin_cos(); add(c, add([s * r, 0., 0.], mul(ahead, a * r))) }).collect()
        }).collect();
        Taut { rows, mid, up, half }
    }

    /// The place at an angle, `x` metres to a side, and the way out there.
    fn at(&self, a: f32, x: f32) -> (V3, V3) {
        let y = ((x / self.half + 1.) / 2. * (ACROSS - 1) as f32).clamp(0., (ACROSS - 1) as f32 - 1e-3);
        let u = (a / TAU).rem_euclid(1.) * ROUND as f32;
        let (j, i) = (y.floor() as usize, u.floor() as usize);
        let p = |i: usize, j: usize| self.rows[j][i % ROUND];
        let q = |i: usize| lerp(p(i, j), p(i, j + 1), y - j as f32);
        let here = lerp(q(i), q(i + 1), u - i as f32);
        // Its turn over three of the places, so that it has no corners.
        let along = sub(lerp(q(i + 1), q(i + 2), u - i as f32), lerp(q(i + ROUND - 1), q(i), u - i as f32));
        let n = relay_mesh::math::cross(along, sub(p(i, j + 1), p(i, j)));
        let out = sub(here, add(self.mid, mul(self.up, x)));
        (here, unit(if relay_mesh::math::dot(n, out) < 0. { mul(n, -1.) } else { n }))
    }

    /// A way along it from one angle to another, `low` its lowest place: there it goes into the sole.
    fn track(&self, part: Option<[f32; 2]>, low: f32, k: f32) -> Track<'_> {
        let (a, b) = part.map_or((0., TAU), |p| (p[0], p[1]));
        let mut e = vec![(0f32, a)];
        let mut was = self.at(a, 0.).0;
        for i in 1..=96 { let x = a + (b - a) * i as f32 / 96.; let p = self.at(x, 0.).0; e.push((e[i - 1].0 + len(sub(p, was)), x)); was = p }
        let long = e[96].0;
        let shut = e.iter().find(|x| x.1 >= 1.35).map_or(0.7, |x| x.0 / long);
        Track { on: Box::new(move |u, x| {
            let u = if part.is_none() { u.rem_euclid(1.) } else { u.clamp(0., 1.) };
            let (mut p, n) = self.at(turn(&e, u), x);
            p[2] = p[2].max(low);
            (add(p, mul(n, 0.0004 * k)), n)
        }), long, ring: part.is_none(), shut }
    }

    /// The angle to a side where it comes down to `z`.
    fn down(&self, z: f32, side: f32) -> f32 {
        (10..=90).map(|i| side * PI * i as f32 / 100.).find(|a| self.at(*a, 0.).0[2] < z).unwrap_or(side * PI * 0.8)
    }
}

/// A ring of distances with its hollows spanned, as a band drawn tight round it spans them.
fn taut(r: &[f32]) -> Vec<f32> {
    let n = r.len();
    let at: Vec<[f32; 2]> = (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); [r[i] * s, r[i] * c] }).collect();
    let mut order: Vec<usize> = (0..n).collect();
    order.sort_by(|a, b| at[*a][0].total_cmp(&at[*b][0]).then(at[*a][1].total_cmp(&at[*b][1])));
    let turn = |a: [f32; 2], b: [f32; 2], c: [f32; 2]| (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
    let mut hull: Vec<[f32; 2]> = Vec::new();
    for pass in 0..2 {
        let from = hull.len();
        let walk: Vec<usize> = if pass == 0 { order.clone() } else { order.iter().rev().copied().collect() };
        for i in walk {
            while hull.len() >= from + 2 && turn(hull[hull.len() - 2], hull[hull.len() - 1], at[i]) <= 0. { hull.pop(); }
            hull.push(at[i]);
        }
        hull.pop();
    }
    (0..n).map(|i| {
        let (s, c) = (i as f32 / n as f32 * TAU).sin_cos();
        let mut far = r[i];
        for j in 0..hull.len() {
            let (a, b) = (hull[j], hull[(j + 1) % hull.len()]);
            let d = [b[0] - a[0], b[1] - a[1]];
            let det = s * -d[1] + c * d[0];
            if det.abs() < 1e-12 { continue }
            let t = (a[0] * -d[1] + a[1] * d[0]) / det;
            let u = (s * a[1] - c * a[0]) / det;
            if t > 0. && (-1e-4..=1.0001).contains(&u) { far = far.max(t) }
        }
        far
    }).collect()
}

pub fn make(o: &mut Bits, l: &Last, d: &Design, high: f32, feet: &[Foot], skins: &[&Figure]) -> Result<(), String> {
    let f = &l.foot;
    let k = f.k;
    // ---- the bed, as wide as the foot
    let n = 72;
    let (a, b) = (l.y0, l.y1);
    let line: Vec<V3> = {
        // Round from the toes by the outer side, on the last's own outline.
        let mid = [l.middle((a + b) / 2., 0.), (a + b) / 2.];
        let z = d.sole + 0.012 * k;
        let ring: Vec<V3> = (0..360).map(|i| { let (s, c) = (i as f32 / 360. * TAU).sin_cos(); let p = l.meet([mid[0], mid[1], z], |r| [mid[0] + s * r, mid[1] + c * r, z], 0.19 * k); [p[0], p[1], d.sole] }).collect();
        let mut far = vec![0f32];
        for i in 0..360 { far.push(far[i] + len(sub(ring[(i + 1) % 360], ring[i]))) }
        (0..n).map(|i| { let w = far[360] * i as f32 / n as f32; let j = far.partition_point(|x| *x <= w).clamp(1, 360); lerp(ring[j - 1], ring[j % 360], (w - far[j - 1]) / (far[j] - far[j - 1]).max(1e-9)) }).collect()
    };
    let heeled = d.stand.as_ref();
    // A foot stood up in one ends further ahead over its heel than one that lies flat.
    let line = if heeled.is_some() { line.into_iter().map(|p| [p[0], p[1] + 0.0075 * k * ease((a + 0.050 * k - p[1]) / (0.050 * k)), p[2]]).collect() } else { line };
    sole::bed(o, l, d, line.clone());
    if let Some(s) = heeled { post::make(o, l, d, s, line) }
    // ---- straps, over the skin of this leg and of the other that wears the same: a body of few triangles is not quite the same on both sides.
    // On big feet the other one is as near as this one's own side: what is over the middle is that one's.
    let Some(body) = skins.first() else { return Err("it has no skin".into()) };
    let side = f.axis(0.)[0];
    let near = |t: &[V3; 3]| t.iter().all(|p| p[2] < f.knee[2] * 1.05 && (p[0] - side).abs() < 0.11 * k && p[1].abs() < 0.4 * k);
    let tris: Vec<[V3; 3]> = feet.iter().filter(|x| x.twin(f)).flat_map(|x| body.mesh.tris().filter(|t| { let s = x.world([0.; 3])[0]; t.iter().all(|v| body.mesh.positions[*v as usize][0] * s > 0.) }).map(|t| { let [a, b, c] = t.map(|v| x.local(body.mesh.positions[v as usize])); if x.flipped() == f.flipped() { [a, b, c] } else { [a, c, b] } }).filter(near)).collect();
    if tris.is_empty() { return Err("no skin is on its feet".into()) }
    let skin = Bvh::new(tris);
    let wide = 0.0175 * k;
    let sew = d.stitch;
    let felt = |y: f32, from: f32| skin.ray([l.middle(y, 0.), y, from], [0., 0., -1.], from).map_or(0.06 * k, |h| from - h.t);
    // Over a big foot under a short leg the calf stands out as far as the instep: that is no upper side of a foot.
    let top = |y: f32| Some(felt(y, 0.3 * k)).filter(|z| *z < f.ankle[2] + 0.034 * k).unwrap_or_else(|| felt(y, f.ankle[2] + 0.034 * k));
    let y = |s: f32| f.long * s;
    // Across the foot, from the bed on one side to the bed on the other.
    let across = |o: &mut Bits, s: f32, lean: f32, wide: f32| {
        let (y, z) = (y(s), top(y(s)));
        let mid = [l.middle(y, 0.), y, d.sole + (z - d.sole) * 0.42];
        let t = Taut::new(&skin, mid, [0., lean, 1.], wide / 2., k);
        let ends = [t.down(d.sole + 0.001 * k, -1.), t.down(d.sole + 0.001 * k, 1.)];
        strap(o, k, &t.track(Some(ends), d.sole - 0.003 * k, k), wide, 0.0024 * k, false, sew);
    };
    let many = d.straps;
    if heeled.is_some() {
        // Narrow ones: over the toes behind their tips, and over their roots, where the weight is.
        if many >= 1 { across(o, 0.800, 0.10, wide * 0.62) }
        if many >= 2 { across(o, 0.695, 0.02, wide * 0.62) }
    } else {
        if many >= 1 { across(o, 0.675, 0.06, wide * 1.25) }
        if many >= 2 { across(o, 0.545, -0.16, wide * 1.05) }
    }
    // ---- and round the leg, from the ankle up
    let rings = many.saturating_sub(2);
    let low = f.ankle[2] + 0.034 * k;
    let last = (f.ankle[2] + high * (f.knee[2] - f.ankle[2])).max(low);
    for i in 0..rings {
        let z = if rings == 1 { low } else { low + (last - low) * i as f32 / (rings - 1) as f32 };
        let c = f.axis(z);
        let t = Taut::new(&skin, c, [0., 1., -0.10], wide * 0.46, k);
        strap(o, k, &t.track(None, 0., k), wide * if heeled.is_some() { 0.56 } else { 0.86 }, 0.0026 * k, true, sew);
        // A strip up the back holds them to the bed, and one down the front the first to the strap over the instep.
        {
            let behind = |s: f32| -> (V3, V3) {
                let z = d.sole - 0.002 * k + (t.at(PI, 0.).0[2] - d.sole) * s;
                let c = if z > f.ankle[2] { f.axis(z) } else { let h = f.axis(f.ankle[2]); [h[0], h[1].min(0.03 * k), z.max(d.sole + 0.004 * k)] };
                let far = 0.18 * k;
                let y = skin.ray([c[0] + 0.0006 * k, c[1] - far, c[2]], [0., 1., 0.], far + 0.05 * k).map_or(c[1] - 0.03 * k, |h| c[1] - far + h.t);
                ([c[0], y, z], [0., -1., 0.])
            };
            let ahead = |s: f32| -> (V3, V3) {
                let (y0, y1) = (y(0.53), t.at(0., 0.).0[1]);
                let z1 = t.at(0., 0.).0[2];
                let z0 = top(y0);
                // From the middle of the foot out to its upper side, by turns of the way there.
                // Beside the middle, where a body's two halves meet and a ray may slip through.
                let c = [l.middle(y0, 0.) + 0.0006 * k, y1 - 0.034 * k, z0 * 0.35];
                let (a, b) = ([y0 - c[1], z0 - c[2]], [y1 - c[1], z1 - c[2]]);
                let (p, q) = (a[1].atan2(a[0]), b[1].atan2(b[0]));
                let w = p + (q - p) * s;
                let dir = [0., w.cos(), w.sin()];
                let far = 0.2 * k;
                let hit = skin.ray(add(c, mul(dir, far)), mul(dir, -1.), far).map_or(0.04 * k, |h| far - h.t);
                let mut at = add(c, mul(dir, hit));
                at[0] = l.middle(at[1], at[2]);
                (at, dir)
            };
            for (way, wide, here) in [(&behind as &dyn Fn(f32) -> (V3, V3), wide * if heeled.is_some() { 0.50 } else { 1.25 }, i + 1 == rings), (&ahead, wide * 0.8, i == 0 && heeled.is_none())] {
                if !here { continue }
                // Taut along itself, its edges on the skin beside it.
                let pts: Vec<(V3, V3)> = (0..=24).map(|i| way(i as f32 / 24.)).collect();
                let mut own: Vec<V3> = pts.iter().map(|p| p.0).collect();
                for _ in 0..6 { let was = own.clone(); for i in 1..24 { let m = lerp(was[i - 1], was[i + 1], 0.5); let out = relay_mesh::math::dot(sub(m, own[i]), pts[i].1); if out > 0. { own[i] = add(own[i], mul(pts[i].1, out)) } } }
                let long: f32 = own.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
                let on = |u: f32, x: f32| -> (V3, V3) {
                    let s = u.clamp(0., 1.) * 24.;
                    let i = (s.floor() as usize).min(23);
                    let (p, n) = (lerp(own[i], own[i + 1], s - i as f32), unit(lerp(pts[i].1, pts[i + 1].1, s - i as f32)));
                    let from = add(add(p, [x, 0., 0.]), mul(n, 0.02 * k));
                    // Never into the skin, nor away from it over a hollow; its edges go round with the leg a little.
                    let most = 0.02 * k + 0.45 * x.abs();
                    let q = sub(from, mul(n, skin.ray(from, mul(n, -1.), 0.04 * k).map_or(most, |h| h.t.min(most))));
                    (add(q, mul(n, 0.0003 * k)), unit(add(n, [x / (0.030 * k), 0., 0.])))
                };
                strap(o, k, &Track { on: Box::new(on), long, ring: false, shut: 0.5 }, wide, 0.0019 * k, false, sew);
            }
        }
    }
    Ok(())
}
