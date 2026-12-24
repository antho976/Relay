//! An eye anywhere on a skin: a ball under it, the skin drawn over that as lids and cut open.

use super::soup::Point;
use super::{ease, Site};
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use serde::Serialize;
use std::f32::consts::TAU;

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Eye {
    /// Across the ball, in metres; 0: a man's.
    pub size: f64,
    /// How far open, 0 to 1.
    pub open: f64,
    /// How far it lies in, 0 to 1: at 0 it bulges.
    pub sunk: f64,
    pub turn: f64,
    pub ball: String,
    pub flesh: String,
}

pub fn set(site: &mut Site, e: &Eye) -> Result<Vec<String>, String> {
    let r = if e.size > 0. { e.size as f32 / 2. } else { 0.0125 * site.size };
    // The way the skin faces round it on the whole.
    let near: Vec<&Point> = site.s.p.iter().filter(|p| len(sub(p.at, site.frame.at)) < r * 2.2 && dot(p.up, site.frame.z) > 0.).collect();
    let up = near.iter().fold(site.frame.z, |s, p| add(s, p.up));
    let f = super::Frame::new(site.frame.at, unit(up), e.turn as f32);
    let sunk = e.sunk as f32;
    let ball = add(f.at, mul(f.z, -r * (0.42 + 0.75 * sunk)));
    let lid = r * 1.16;
    let cell = r * if site.fine { 0.075 } else { 0.24 };
    site.s.finer(&|p| { let d = len(sub(p, f.at)); if d > r * 7. { f32::MAX } else { cell + 0.4 * (d - r * 2.1).max(0.) } });
    site.s.flip(&|p| len(sub(p, f.at)) < r * 4.);
    let mid = f.of(ball)[2];
    // The opening: an almond, its upper edge higher, its corners a little apart in height.
    let (long, over, under) = (r * 0.98, r * (0.10 + 0.62 * e.open as f32), r * (0.06 + 0.40 * e.open as f32));
    let slit = |l: V3| -> f32 {
        let x = l[0] / long;
        let bow = (1. - x * x).max(-1.);
        let y = l[1] - 0.05 * r * x;
        if y > 0. { over * bow.signum() * bow.abs().powf(0.75) - y } else { under * bow.signum() * bow.abs().powf(0.9) + y }
    };
    // ---- the skin over the ball, in a hollow or on a rise, creased over the upper lid
    for (v, p) in site.s.p.iter_mut().enumerate() {
        let l = f.of(p.at);
        let q = l[0].hypot(l[1] * 1.05);
        if q > r * 3.4 || l[2].abs() > r * 4. || dot(p.up, f.z) < 0. { continue }
        let bowl = l[2] - r * 0.75 * sunk * (1. - ease((q - r * 1.1) / (r * 1.9)));
        let shell = if q < lid { mid + (lid * lid - q * q).sqrt() } else { mid - (q - lid) * 1.4 };
        // The larger of the two, run into each other.
        let k = r * 0.55;
        let h = (k - (bowl - shell).abs()).max(0.) / k;
        let mut z = bowl.max(shell) + h * h * k * 0.25;
        // The fold over the upper lid, the one under the lower, and the lids' own thickness at their edge.
        let s = slit(l);
        let crease = |at: f32, wide: f32| (1. - ((-s - at) / wide).powi(2)).max(0.).powi(2);
        let side = ease((1.25 - (l[0] / long).abs()) / 0.5);
        z -= side * r * if l[1] > 0. { 0.17 * crease(r * 0.40, r * 0.13) - 0.10 * crease(r * 0.72, r * 0.28) } else { 0.09 * crease(r * 0.42, r * 0.12) - 0.08 * crease(r * 0.72, r * 0.3) };
        z += r * 0.05 * crease(r * 0.08, r * 0.12);
        if (z - l[2]).abs() > 1e-7 { p.at = f.point([l[0], l[1], z]); site.s.touched[v] = true }
    }
    let mut loops = site.s.carve(&|p| { let l = f.of(p.at); if dot(p.up, f.z) < -0.2 || l[2].abs() > r * 3. { -r } else { slit(l) } });
    if loops.is_empty() { return Err("the skin could not be cut here: there is too little of it for an eye".into()) }
    let ring = loops.remove(0);
    if !loops.is_empty() { return Err("the skin here is too folded for an eye: make it smaller, or move it".into()) }
    let own: Vec<Point> = ring.iter().map(|v| site.s.p[*v as usize].clone()).collect();
    let (flesh, white) = ((site.mats)(&e.flesh), (site.mats)(&e.ball));
    let part = site.part;
    // The lids' edge goes in to the ball, then back under them out of sight.
    let arc: &[(f32, f32)] = if site.fine { &[(0.02, 1.13), (0.035, 1.09), (0.03, 1.05), (0.0, 1.012), (-0.25, 1.0), (-0.6, 1.0)] } else { &[(0.03, 1.09), (0.0, 1.012), (-0.5, 0.995)] };
    let mut before = ring.clone();
    for (j, (into, far)) in arc.iter().enumerate() {
        let ids: Vec<u32> = own.iter().map(|p| {
            let d = sub(p.at, ball);
            let l = f.of(p.at);
            let c = mul(f.way([l[0], l[1], 0.]), -1. / l[0].hypot(l[1]).max(1e-6));
            let way = unit(add(d, mul(c, *into * r)));
            site.s.push(Point { at: add(ball, mul(way, r * far)), up: [0.; 3], mark: [0.02, 0.], ..p.clone() })
        }).collect();
        site.s.band(&before, &ids, flesh, part);
        before = ids;
        let _ = j;
    }
    // ---- the ball: its front clear and standing out a little
    let hold = own[0].clone();
    let (sides, rings) = if site.fine { (48, 26) } else { (18, 9) };
    let of = |a: f32, t: f32| -> Point {
        let (s, c) = a.sin_cos();
        let (sn, cs) = (t * TAU).sin_cos();
        let r1 = r * (1. + 0.05 * (1. - (a / 0.62).min(1.)).powf(0.7));
        // Where from its front, a quarter of the way round being the edge of what is told.
        let k = (a / 3.2).min(0.5);
        Point { at: add(ball, f.way([s * cs * r1, s * sn * r1, c * r1])), up: [0.; 3], mark: [0.5 + k * cs, 0.5 + k * sn], ..hold.clone() }
    };
    let rows: Vec<Vec<Point>> = (0..rings).map(|j| { let a = 1.75 * (1. - j as f32 / rings as f32).powf(1.1); (0..sides).map(|k| of(a, -(k as f32) / sides as f32)).collect() }).collect();
    site.tube(rows, white, part + 1, Some(of(0., 0.)));
    Ok(vec![e.flesh.clone(), e.ball.clone()])
}
