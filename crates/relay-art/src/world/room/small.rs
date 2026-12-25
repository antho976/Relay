//! What stands about in a room: a supper, papers, glass of a laboratory, bottles, barrels, a plant, a picture, chains.

use super::light::candle;
use super::shop::{at, disc, rr, turned, Shop};
use super::Piece;
use crate::world::kit::Cut;
use relay_mesh::math::D3;
use std::f64::consts::{PI, TAU};

pub const KINDS: [&str; 14] = ["banner", "curtain", "supper", "papers", "glassware", "bottles", "barrel", "bucket", "plant", "picture", "chains", "tank", "monitor", "straw"];

pub fn usual(kind: &str) -> D3 {
    match kind {
        "curtain" => [2.30, 0.16, 2.50],
        "banner" => [0.80, 0.08, 1.70],
        "supper" => [0.80, 0.50, 0.30],
        "papers" => [0.70, 0.45, 0.12],
        "glassware" => [0.80, 0.40, 0.34],
        "bottles" => [0.90, 0.20, 0.32],
        "barrel" => [0.62, 0.62, 0.86],
        "bucket" => [0.31, 0.31, 0.30],
        "plant" => [0.50, 0.50, 0.95],
        "picture" => [0.90, 0.04, 0.65],
        "chains" => [0.90, 0.10, 1.00],
        "tank" => [0.90, 0.90, 2.30],
        "monitor" => [0.80, 0.50, 0.50],
        _ => [1.60, 1.60, 0.05],
    }
}

/// Writing between two margins, a dark stroke for each word, larger over the first line where a page begins.
fn written(s: &mut Shop, [x0, x1]: [f64; 2], [y0, y1]: [f64; 2], step: f64, head: bool, z: &dyn Fn(f64) -> f64) {
    if s.level() > 0 { return }
    let rows = ((y1 - y0) / step) as usize;
    for r in 0..rows {
        let y = y1 - r as f64 * step;
        // A gap under the heading and between paragraphs, whose last line stops short.
        if (head && r == 1) || r % 8 == 7 { continue }
        let end = if head && r == 0 { x0 + (x1 - x0) * 0.55 } else if r % 8 == 6 { x0 + (x1 - x0) * s.w.d.from(0.3, 0.7) } else { x1 - s.w.d.from(0., 0.010) };
        let tall = if head && r == 0 { 0.0044 } else { 0.0021 };
        let mut x = x0;
        while x < end - 0.004 {
            let to = (x + s.w.d.from(0.006, 0.021)).min(end);
            let n = 1 + ((to - x) / 0.012) as usize;
            let line = |v: f64| -> Vec<D3> { (0..=n).map(|i| { let q = x + (to - x) * i as f64 / n as f64; [q, v, z(q)] }).collect() };
            s.sheet_of("Ink", &[line(y), line(y + tall)]);
            x = to + 0.0032;
        }
    }
}

/// A vessel of clay, wood or metal that can be looked into: how wide it is from its foot up, and its wall.
pub fn pot(s: &mut Shop, mat: &'static str, p: D3, out: &[[f64; 2]], wall: f64, seg: usize) {
    // What has a belly is round between the places told; its foot stays sharp.
    let mut prof = if out.len() > 5 && s.level() < 2 {
        let line: Vec<D3> = out[1..].iter().map(|q| [q[0], 0., q[1]]).collect();
        std::iter::once(out[0]).chain(crate::model::curve::spline(&line, false, 4).into_iter().map(|q| [q[0].max(0.001), q[2]])).collect()
    } else { out.to_vec() };
    let top = out[out.len() - 1];
    prof.push([top[0] - wall * 0.5, top[1] + wall * 0.3]);
    for q in out.iter().rev() { if q[0] > wall * 1.5 { prof.push([q[0] - wall, q[1].max(out[0][1] + wall)]) } }
    prof.push([0., out[0][1] + wall]);
    s.on(at(p), |s| s.turned(mat, &prof, seg));
}

fn mug(s: &mut Shop, mat: &'static str, p: D3, r: f64, h: f64, yaw: f64) {
    pot(s, mat, p, &[[r * 0.92, 0.], [r, h * 0.05], [r * 0.97, h * 0.4], [r * 0.95, h * 0.85], [r, h]], 0.0045, 26);
    s.on(turned(p, [0., 0., yaw]), |s| s.limb(mat, &[[r * 0.95, 0., h * 0.80], [r * 1.35, 0., h * 0.80], [r * 1.60, 0., h * 0.55], [r * 1.38, 0., h * 0.26], [r * 0.95, 0., h * 0.20]], &[[0.013, 0.007]; 3], 0.9, [0., 1., 0.]));
}

/// A loaf that lies with its middle at `p`: `a` half its length, `r` how high its back is, cut across before it was baked.
pub fn loaf(s: &mut Shop, p: D3, a: f64, r: f64, yaw: f64) {
    s.on(turned(p, [0., 0., yaw]), |s| {
        let line: Vec<D3> = (0..=14).map(|i| { let t = 2. * i as f64 / 14. - 1.; [a * (t * 1.3).sin() / 1.3f64.sin(), 0., r * 0.62] }).collect();
        let seg = s.seg(28);
        let lines: Vec<Vec<D3>> = line.iter().enumerate().map(|(i, q)| {
            let u = (q[0] / a).clamp(-0.999, 0.999);
            let w = r * (1. - u.abs().powf(2.6)).powf(0.5).max(0.05);
            let lump = 1. + 0.035 * (i as f64 * 1.7 + yaw).sin();
            (0..seg).map(|k| { let g = TAU * k as f64 / seg as f64; let z = w * g.sin(); [q[0], w * 1.18 * lump * g.cos(), r * 0.55 + if z < 0. { z * 0.55 } else { z * lump }] }).collect()
        }).collect();
        s.shell("Crust", &lines);
        if s.level() == 0 { for u in [-0.42, 0., 0.42] { let c: Vec<D3> = (0..=8).map(|i| { let v = 2. * i as f64 / 8. - 1.; let g = PI / 2. + v * 0.75; let x = a * (u + 0.10 * v); let w = r * (1. - (x / a).abs().powf(2.6)).powf(0.5); [x, w * 1.18 * g.cos(), r * 0.55 + w * g.sin()] }).collect(); s.taper("Paper", &c, &|t| 0.0042 * (1. - (2. * t - 1.).powi(2)).max(0.05).sqrt(), 8) } }
    });
}

/// What stands on the worktop of a kitchen: over a unit `w` wide, its top at `z`; `k` says which of them it is.
pub fn dress(s: &mut Shop, style: &str, k: usize, w: f64, z: f64) {
    let x = w / 2.;
    match (style, k % 2) {
        ("medieval", 0) => {
            s.on(turned([-x * 0.28, -0.06, z], [0., 0., 9.]), |s| { s.soft_box("Trim", [-0.17, -0.115, 0.], [0.17, 0.115, 0.020], 0.012, 0.004); s.limb("Steel", &[[0.02, -0.075, 0.0225], [0.13, -0.080, 0.0225]], &[[0.026, 0.0018], [0.010, 0.0012]], 0.1, [0., 0., 1.]); s.limb("Wood", &[[-0.075, -0.070, 0.029], [0.022, -0.075, 0.029]], &[[0.019, 0.014]; 2], 0.8, [0., 0., 1.]) });
            loaf(s, [-x * 0.28, -0.03, z + 0.020], 0.115, 0.055, 24.);
            pot(s, "Clay", [x * 0.62, 0.12, z], &[[0.050, 0.], [0.056, 0.006], [0.082, 0.060], [0.088, 0.110], [0.070, 0.175], [0.052, 0.200], [0.056, 0.222]], 0.006, 32);
            pot(s, "Pewter", [x * 0.18, 0.17, z], &[[0.040, 0.], [0.042, 0.004], [0.038, 0.050], [0.036, 0.100], [0.040, 0.106]], 0.0035, 28);
        }
        ("medieval", _) => {
            for (i, r) in [0.115, 0.108, 0.098].into_iter().enumerate() { pot(s, "Clay", [-x * 0.35, 0.05, z + 0.020 * i as f64], &[[r * 0.4, 0.], [r * 0.45, 0.005], [r * 0.85, r * 0.42], [r, r * 0.66]], 0.0055, 32) }
            pot(s, "Clay", [x * 0.45, 0.10, z], &[[0.048, 0.], [0.052, 0.005], [0.070, 0.090], [0.060, 0.170], [0.040, 0.215], [0.046, 0.240]], 0.0055, 32);
        }
        ("modern", 0) => {
            s.on(turned([-x * 0.35, 0.255, z + 0.003], [-9., 0., 0.]), |s| { s.soft_box("Trim", [-0.14, -0.009, 0.], [0.14, 0.009, 0.40], 0.006, 0.003) });
            pot(s, "Ceramic", [x * 0.30, 0.08, z], &[[0.050, 0.], [0.058, 0.004], [0.110, 0.045], [0.128, 0.082]], 0.005, 40);
        }
        ("modern", _) => {
            pot(s, "Ceramic", [x * 0.45, 0.13, z], &[[0.040, 0.], [0.046, 0.004], [0.066, 0.080], [0.050, 0.170], [0.026, 0.215], [0.030, 0.235]], 0.0045, 36);
            mug(s, "Ceramic", [-x * 0.20, -0.02, z], 0.040, 0.092, 30.);
        }
        ("worn", 0) => for (i, (r, h)) in [(0.062, 0.175), (0.054, 0.145), (0.046, 0.115)].into_iter().enumerate() {
            let u = -x * 0.45 + 0.135 * i as f64;
            s.on(at([u, 0.17, z]), |s| { s.turned("Enamel", &[[0., 0.], [r - 0.002, 0.], [r, 0.003], [r, h], [0., h]], 32); s.turned("Tin", &[[r + 0.0022, h - 0.016], [r + 0.0022, h + 0.003], [r - 0.004, h + 0.008], [0.012, h + 0.012], [0.008, h + 0.020], [0.012, h + 0.028], [0., h + 0.031]], 32) });
        },
        ("worn", _) => { mug(s, "Enamel", [-x * 0.3, 0.02, z], 0.041, 0.080, 200.); loaf(s, [x * 0.35, 0.06, z], 0.10, 0.050, -20.) }
        _ => {
            s.on(at([-x * 0.35 + 0.3 * x * (k % 2) as f64, 0.14, z]), |s| { s.turned("Panel", &[[0., 0.], [0.058, 0.], [0.060, 0.004], [0.060, 0.030]], 32); s.turned("Glow", &[[0.056, 0.030], [0.056, 0.036]], 32); s.turned("Dark", &[[0.060, 0.036], [0.060, 0.150], [0.052, 0.166], [0.030, 0.172], [0., 0.172]], 32) });
            mug(s, "Panel", [x * 0.42, 0.0, z], 0.036, 0.085, 20.);
        }
    }
}

/// A barrel or a tub of staves, `r` at its ends and `mid` where it is widest.
fn staves(s: &mut Shop, r: f64, mid: f64, h: f64, n: usize, t: f64) {
    for k in 0..n {
        let a = TAU * k as f64 / n as f64;
        let (c, q) = (a.cos(), a.sin());
        let line: Vec<D3> = (0..5).map(|i| { let u = i as f64 / 4.; let b = if mid > r { r + (mid - r) * (1. - (2. * u - 1.).powi(2)) } else { mid + (r - mid) * u } - t / 2.; [b * c, b * q, h * u] }).collect();
        let w = |b: f64| TAU * b / n as f64 * 0.992;
        let sizes: Vec<[f64; 2]> = (0..5).map(|i| { let u = i as f64 / 4.; let b = if mid > r { r + (mid - r) * (1. - (2. * u - 1.).powi(2)) } else { mid + (r - mid) * u }; [w(b), t] }).collect();
        s.limb("Wood", &line, &sizes, 0.18, [c, q, 0.]);
    }
}

fn band(s: &mut Shop, r0: f64, r1: f64, z: f64, w: f64, n: usize) {
    // Round the corners of the staves.
    let over = 1. / (std::f64::consts::PI / n as f64).cos();
    let (r0, r1) = (r0 * over, r1 * over);
    let seg = s.seg(40);
    let line = |r: f64, z: f64| -> Vec<D3> { disc(r, seg).into_iter().map(|p| [p[0], p[1], z]).collect() };
    s.tube_of("Iron", &[line(r0 + 0.0025, z), line(r1 + 0.0025, z + w), line(r1 - 0.004, z + w), line(r0 - 0.004, z)]);
    s.stud("Iron", [0.4 * (r0 + r1) / 2., -(1f64 - 0.16).sqrt() * (r0 + r1) / 2. - 0.002, z + w / 2.], [0.4, -0.916, 0.], 0.007, 0.004);
}

pub fn things(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let old = p.style == "medieval";
    let st = p.style.as_str();
    match p.kind.as_str() {
        "banner" => {
            // A cloth on a pole before a wall at y = 0, its foot at z = 0 cut to two tails.
            let x = w / 2.;
            let sci = st == "modern" || st == "scifi";
            let top = h - 0.045;
            let y = -d * 0.55;
            s.bar(if sci { "Steel" } else { "Wood" }, &[[-x - 0.06, y, h - 0.03], [0., y, h - 0.03], [x + 0.06, y, h - 0.03]], 0.014, 14);
            for e in [-1., 1.] {
                s.on(turned([e * (x + 0.06), y, h - 0.03], [0., 90. * e, 0.]), |s| s.turned("Brass", &[[0.014, -0.012], [0.020, -0.008], [0.020, 0.], [0.013, 0.004], [0.026, 0.022], [0.022, 0.040], [0.006, 0.052], [0., 0.053]], 18));
                s.taper("Iron", &[[e * x * 0.86, -0.004, h - 0.02], [e * x * 0.86, y * 0.6, h - 0.028], [e * x * 0.86, y - 0.004, h - 0.046], [e * x * 0.86, y - 0.022, h - 0.028]], &|_| 0.006, 8);
            }
            let (nx, nz) = (s.seg(40), s.seg(34));
            let q = s.w.d.from(0., 9.);
            let place = |i: usize, j: usize, back: f64| -> D3 {
                let (u, v) = (i as f64 / nx as f64 * 2. - 1., j as f64 / nz as f64);
                let foot = 0.24 * (1. - u.abs());
                let z = foot + (top - foot) * v;
                let deep = (1. - v).powf(0.7);
                let fold = 0.018 * deep * ((u * 7.2 + q).sin() + 0.45 * (u * 15. + q * 2. + v * 1.5).sin()) + 0.006 * (v * 5. + u * 2.).sin();
                [u * x * (1. - 0.035 * deep * (1. - u * u * 0.3)), (y - 0.016 + fold + back).min(-0.004), z]
            };
            let line = |j: usize| -> Vec<D3> { (0..=nx).map(|i| place(i, j, 0.)).collect() };
            let other = |j: usize| -> Vec<D3> { (0..=nx).rev().map(|i| place(i, j, 0.0025)).collect() };
            let rows: Vec<Vec<D3>> = (0..=nz).map(line).collect();
            s.sheet_of("Banner", &rows);
            let rows: Vec<Vec<D3>> = (0..=nz).map(other).collect();
            s.sheet_of("Banner", &rows);
            // The sleeve its pole goes through.
            s.bar("Banner", &[[-x, y, h - 0.03], [0., y, h - 0.03], [x, y, h - 0.03]], 0.019, 16);
        }
        "curtain" => {
            // Two lengths of cloth drawn aside on a pole before a window; the wall is y = 0, the floor z = 0.
            let (x, y) = (w / 2., -d * 0.60);
            let rod = if old || st == "worn" { "Iron" } else if st == "modern" { "Brass" } else { "Steel" };
            let up = h - 0.04;
            s.bar(rod, &[[-x - 0.05, y, up], [0., y, up], [x + 0.05, y, up]], 0.011, 14);
            for e in [-1., 1.] {
                s.on(turned([e * (x + 0.05), y, up], [0., 90. * e, 0.]), |s| s.turned(rod, &[[0.011, 0.], [0.016, 0.003], [0.024, 0.016], [0.022, 0.032], [0.010, 0.042], [0., 0.043]], 18));
                s.limb(rod, &[[e * (x - 0.02), -0.002, up], [e * (x - 0.02), y, up]], &[[0.012, 0.012]; 2], 0.9, [0., 0., 1.]);
                s.on(turned([e * (x - 0.02), 0., up], [90., 0., 0.]), |s| s.turned(rod, &[[0.024, 0.], [0.023, 0.005], [0.010, 0.007], [0., 0.008]], 18));
            }
            for (k, e) in [-1f64, 1.].into_iter().enumerate() {
                let wide = w * (0.235 + s.w.d.from(-0.02, 0.02));
                let (nx, nz) = (s.seg(84), s.seg(22));
                let q = s.w.d.from(0., 9.);
                let m = 6.5 + s.w.d.from(-0.4, 0.4);
                let torn = st == "worn" && k == 1;
                let place = |i: usize, j: usize, back: f64| -> D3 {
                    let (u, v) = (i as f64 / nx as f64, j as f64 / nz as f64);
                    let foot = 0.014 + if torn { 0.10 * (0.5 + 0.5 * (u * 17. + q).sin()) * (0.5 + 0.5 * (u * 7.3).cos()) } else { 0. };
                    let z = foot + (up - 0.022 - foot) * v;
                    let a = u * m * TAU + q * 0.2 + 0.5 * (v * 2.1 + q).sin() * (1. - v);
                    let deep = 0.040 * (0.62 + 0.38 * (1. - v)) * (1. + 0.25 * (u * 5. + q).sin());
                    // The top is pinched where rings hold it.
                    let open = 1. + 0.10 * (1. - v).powi(2) - 0.05 * (std::f64::consts::PI * v).sin();
                    let inner = (u - 0.5) * wide * open + 0.012 * (2. * a).sin() * (1. - v * 0.4);
                    [e * (x - wide / 2. - 0.03) + inner, (y + deep * a.sin() + back).min(-0.006), z]
                };
                let rows: Vec<Vec<D3>> = (0..=nz).map(|j| (0..=nx).map(|i| place(i, j, 0.)).collect()).collect();
                s.sheet_of("Drape", &rows);
                let rows: Vec<Vec<D3>> = (0..=nz).map(|j| (0..=nx).rev().map(|i| place(i, j, 0.002)).collect()).collect();
                s.sheet_of("Drape", &rows);
                for i in 0..7 { let cx = e * (x - wide / 2. - 0.03) + ((i as f64 + 0.5) / 7. - 0.5) * wide; let ring: Vec<D3> = (0..14).map(|t| { let a = TAU * t as f64 / 14.; [cx, y + 0.019 * a.sin(), up - 0.006 + 0.019 * a.cos()] }).collect(); s.hoop(rod, &ring, 0.0022, 6) }
            }
        }
        "supper" => {
            let n = if p.n == 0 { 2 } else { p.n as usize };
            let dish = if old { "Pewter" } else { "Ceramic" };
            for k in 0..n {
                let x = -w / 2. + w * (k as f64 + 0.5) / n as f64 + s.w.d.from(-0.03, 0.03);
                let y = if k % 2 == 0 { -d * 0.24 } else { d * 0.24 };
                let r = 0.115;
                s.on(at([x, y, 0.]), |s| s.turned(dish, &[[r * 0.55, 0.], [r * 0.60, 0.004], [r * 0.95, 0.017], [r, 0.020], [r * 0.985, 0.0225], [r * 0.90, 0.0195], [r * 0.62, 0.0085], [0., 0.007]], 36));
                let turn = s.w.d.from(0., 360.);
                // Bread, broken, and a bowl on every second plate.
                if k % 2 == 0 { let t = s.w.d.from(-60., 60.); loaf(s, [x - 0.01, y, 0.014], 0.075, 0.040, t) } else { pot(s, if old { "Clay" } else { "Ceramic" }, [x, y, 0.009], &[[0.035, 0.], [0.038, 0.006], [0.062, 0.026], [0.074, 0.050]], 0.005, 28); s.on(at([x, y, 0.045]), |s| s.plate("Broth", &disc(0.066, 24), 0., 0.002, 0., 0.)) }
                let side = if k % 2 == 0 { 1. } else { -1. };
                mug(s, if old { "Clay" } else { "Ceramic" }, [x + side * 0.165, y + side * 0.05, 0.], 0.040, 0.105, turn);
                // A spoon.
                let q = [x - side * 0.150, y - 0.06];
                s.limb(if old { "Trim" } else { "Steel" }, &[[q[0], q[1], 0.004], [q[0] + 0.004, q[1] + 0.06, 0.007], [q[0] + 0.006, q[1] + 0.11, 0.005], [q[0] + 0.010, q[1] + 0.145, 0.004]], &[[0.010, 0.005], [0.007, 0.004], [0.012, 0.004], [0.030, 0.005]], 0.9, [0., 0., 1.]);
            }
            let c = if n < 3 { [0., 0.] } else { [w * 0.02, 0.] };
            pot(s, if old { "Clay" } else { "Ceramic" }, [c[0] + 0.09, c[1] + 0.03, 0.], &[[0.050, 0.], [0.054, 0.006], [0.082, 0.070], [0.084, 0.110], [0.062, 0.165], [0.044, 0.195], [0.047, 0.225]], 0.006, 30);
            s.limb(if old { "Clay" } else { "Ceramic" }, &[[c[0] + 0.050, c[1] + 0.03, 0.212], [c[0] + 0.005, c[1] + 0.03, 0.215], [c[0] - 0.018, c[1] + 0.03, 0.165], [c[0] + 0.012, c[1] + 0.03, 0.105]], &[[0.018, 0.010]; 3], 0.9, [0., 1., 0.]);
            if old {
                s.on(at([c[0] - 0.12, c[1] - 0.02, 0.]), |s| s.turned("Iron", &[[0.050, 0.], [0.052, 0.003], [0.050, 0.010], [0.030, 0.007], [0.022, 0.010], [0.021, 0.030], [0.017, 0.030], [0.017, 0.012], [0., 0.011]], 26));
                candle(s, c[0] - 0.12, c[1] - 0.02, 0.012, 0.0155, 0.15);
            }
        }
        "papers" => {
            let sheet = rr(0.21, 0.297, 0.0008, 0);
            let n = if p.n == 0 { 9 } else { p.n as usize * 3 };
            for k in 0..n {
                let (x, y, a) = if k < n / 2 { (-w * 0.26 + s.w.d.from(-0.008, 0.008), 0.02 + s.w.d.from(-0.008, 0.008), s.w.d.from(-4., 4.)) } else { (s.w.d.from(-w * 0.30, w * 0.34), s.w.d.from(-d * 0.18, d * 0.18), s.w.d.from(-38., 38.)) };
                let z = 0.0004 + 0.0011 * k as f64;
                s.on(turned([x, y, z], [0., 0., a]), |s| {
                    s.plate("Print", &sheet, 0., 0.0007, 0., 0.);
                    // Only what lies on top is read.
                    if k + 3 >= n || k + 1 == n / 2 { written(s, [-0.085, 0.085], [-0.118, 0.122], 0.0098, k % 2 == 0, &|_| 0.0009) }
                });
            }
            let z = 0.0012 * n as f64 + 0.001;
            // A book left open, its pages rising to the middle.
            s.on(turned([w * 0.20, -0.01, z], [0., 0., -14.]), |s| {
                s.block("Books", [-0.165, -0.115, 0.], [0.165, 0.115, 0.004], &Cut { bevel: 0.001, rough: 0., bulge: 0., grain: 1, knock: 0. });
                for e in [-1., 1.] {
                    let line = |y: f64| -> Vec<D3> { (0..=8).map(|i| { let u = i as f64 / 8.; [e * (0.004 + 0.150 * u), y, 0.0045 + 0.020 * (1. - (1. - u * 1.6).clamp(-0.6, 1.).powi(2) * 0.9) * (1. - u * 0.45)] }).collect() };
                    let shut = |y: f64| -> Vec<D3> { let mut v = line(y); v.extend((0..=8).rev().map(|i| [e * (0.004 + 0.150 * i as f64 / 8.), y, 0.0042])); v };
                    s.shell("Print", &[shut(-0.105), shut(0.105)]);
                    let rise = |x: f64| { let u = ((x.abs() - 0.004) / 0.150).clamp(0., 1.); 0.0049 + 0.020 * (1. - (1. - u * 1.6).clamp(-0.6, 1.).powi(2) * 0.9) * (1. - u * 0.45) };
                    let (a, b) = (e * 0.018, e * 0.138);
                    written(s, [a.min(b), a.max(b)], [-0.088, 0.088], 0.0080, e < 0., &rise);
                }
            });
            s.bar("Dark", &[[0.02, -0.10, z + 0.004], [0.055, -0.045, z + 0.004], [0.09, 0.01, z + 0.004]], 0.0042, 10);
            mug(s, "Ceramic", [-w * 0.05, d * 0.32, 0.001], 0.040, 0.092, 30.);
            s.on(at([-w * 0.05, d * 0.32, 0.075]), |s| s.plate("Broth", &disc(0.036, 20), 0., 0.001, 0., 0.));
        }
        "glassware" => {
            let g = 0.0022;
            let flask = |s: &mut Shop, x: f64, y: f64, k: f64| {
                pot(s, "Glass", [x, y, 0.], &[[0.036 * k, 0.], [0.043 * k, 0.004], [0.044 * k, 0.010], [0.017 * k, 0.088 * k], [0.015 * k, 0.125 * k], [0.018 * k, 0.130 * k]], g, 32);
                s.on(at([x, y, 0.]), |s| s.turned("Liquid", &[[0.040 * k, 0.0035], [0.0415 * k, 0.010], [0.0290 * k, 0.046 * k], [0., 0.046 * k]], 28));
            };
            let beaker = |s: &mut Shop, x: f64, y: f64, r: f64, h: f64, full: f64| {
                pot(s, "Glass", [x, y, 0.], &[[r * 0.94, 0.], [r, 0.004], [r, h * 0.97], [r * 1.05, h]], g, 32);
                if full > 0. { s.on(at([x, y, 0.]), |s| s.turned("Liquid", &[[r - g * 1.4, 0.0035], [r - g * 1.4, h * full], [0., h * full]], 28)) }
            };
            flask(s, -w * 0.42, -0.05, 1.25);
            beaker(s, -w * 0.25, 0.06, 0.042, 0.115, 0.55);
            beaker(s, -w * 0.13, -0.09, 0.030, 0.075, 0.);
            flask(s, w * 0.40, 0.07, 0.95);
            // Tubes in a rack.
            s.on(at([w * 0.09, 0.03, 0.]), |s| {
                for z in [0.004, 0.060, 0.105] { s.soft_box("Steel", [-0.115, -0.028, z], [0.115, 0.028, z + 0.004], 0.004, 0.0012) }
                for x in [-0.113, 0.113] { s.board("Steel", [x - 0.003, -0.026, 0.], [x + 0.003, 0.026, 0.112]) }
                for k in 0..6 { let x = -0.088 + 0.035 * k as f64; pot(s, "Glass", [x, 0., 0.009], &[[0.004, 0.], [0.009, 0.004], [0.0105, 0.012], [0.0105, 0.135], [0.012, 0.137]], 0.0013, 18); if k != 2 { let f = 0.05 + 0.012 * ((k * 5) % 4) as f64; s.on(at([x, 0., 0.0105]), |s| s.turned("Liquid", &[[0.006, 0.002], [0.0088, 0.012], [0.0088, f], [0., f]], 16)) } }
            });
            // A round flask on a stand over a burner.
            s.on(at([w * 0.27, -0.04, 0.]), |s| {
                s.soft_box("Dark", [-0.07, -0.05, 0.], [0.07, 0.05, 0.012], 0.01, 0.003);
                s.bar("Steel", &[[-0.055, 0.03, 0.01], [-0.055, 0.03, h * 0.5], [-0.055, 0.03, h]], 0.0045, 12);
                let ring: Vec<D3> = disc(0.030, 20).into_iter().map(|p| [p[0], p[1], 0.128]).collect();
                s.hoop("Steel", &ring, 0.0028, 8);
                s.bar("Steel", &[[-0.055, 0.03, 0.128], [-0.040, 0.020, 0.128], [-0.024, 0.017, 0.128]], 0.003, 8);
                s.on(at([-0.055, 0.03, 0.120]), |s| s.turned("Brass", &[[0.009, 0.], [0.010, 0.003], [0.010, 0.015], [0.009, 0.018]], 14));
                pot(s, "Glass", [0., 0., 0.112], &[[0.012, 0.], [0.034, 0.012], [0.046, 0.040], [0.034, 0.072], [0.015, 0.086], [0.014, 0.140], [0.017, 0.143]], 0.002, 32);
                s.on(at([0., 0., 0.112]), |s| s.turned("Liquid", &[[0.010, 0.0025], [0.0315, 0.0135], [0.0435, 0.040], [0., 0.040]], 28));
                s.on(at([0., 0., 0.012]), |s| s.turned("Brass", &[[0.024, 0.], [0.024, 0.006], [0.009, 0.012], [0.008, 0.052], [0.010, 0.055], [0.006, 0.055], [0., 0.050]], 20));
            });
        }
        "bottles" => {
            let n = if p.n == 0 { (w / 0.105).floor().max(1.) as usize } else { p.n as usize };
            for k in 0..n {
                let x = -w / 2. + w * (k as f64 + 0.5) / n as f64 + s.w.d.from(-0.010, 0.010);
                let y = s.w.d.from(-0.03, 0.03);
                let (r, q) = (s.w.d.from(0.034, 0.043), s.w.d.from(0.80, 1.));
                if s.w.d.next() < 0.62 {
                    let b = h * q;
                    s.on(at([x, y, 0.]), |s| s.turned("Bottle", &[[r * 0.86, 0.], [r, 0.006], [r, b * 0.55], [r * 0.90, b * 0.63], [r * 0.42, b * 0.74], [r * 0.34, b * 0.80], [r * 0.34, b * 0.93], [r * 0.43, b * 0.935], [r * 0.43, b * 0.965], [r * 0.33, b * 0.97]], 26));
                    s.on(at([x, y, b * 0.97]), |s| s.turned("Trim", &[[r * 0.30, 0.], [r * 0.30, 0.018], [0., 0.019]], 12));
                    if k % 3 != 1 { let e = r + 0.0006; let z = b * 0.18; let line = |z: f64| -> Vec<D3> { (0..=8).map(|i| { let a = -2.4 + 1.6 * i as f64 / 8.; [x + e * a.cos(), y + e * a.sin(), z] }).collect() }; s.sheet_of("Paper", &[line(z), line(b * 0.46)]) }
                } else {
                    let b = h * q * 0.72;
                    let r = r * 1.15;
                    pot(s, "Clay", [x, y, 0.], &[[r * 0.7, 0.], [r * 0.78, 0.006], [r * 1.05, b * 0.34], [r * 0.98, b * 0.60], [r * 0.48, b * 0.82], [r * 0.46, b * 0.93], [r * 0.56, b]], 0.004, 26);
                }
            }
        }
        "barrel" | "bucket" => {
            let r = w / 2.;
            if p.kind == "barrel" {
                staves(s, r * 0.82, r, h, 18, 0.022);
                for (z, wide) in [(0.03, 0.034), (0.19, 0.030), (0.77, 0.030), (0.93, 0.034)] { let f = |u: f64| r * 0.82 + r * 0.18 * (1. - (2. * u - 1.).powi(2)); let z0 = h * z; band(s, f(z), f(z + wide / h), z0.min(h - wide - 0.004), wide, 18) }
                for z in [0.030, h - 0.048] { let q = r * 0.82 - 0.010; for k in 0..5 { let (a, b) = (-q + 2. * q * k as f64 / 5. + 0.001, -q + 2. * q * (k + 1) as f64 / 5. - 0.001); let cut = |x: f64| (q * q - x * x).max(0.).sqrt(); let mut o: Vec<[f64; 2]> = (0..=5).map(|i| { let x = a + (b - a) * i as f64 / 5.; [x, -cut(x).max(0.004)] }).collect(); o.extend((0..=5).rev().map(|i| { let x = a + (b - a) * i as f64 / 5.; [x, cut(x).max(0.004)] })); s.plate("Wood", &o, z, z + 0.018, 0.002, 0.) } }
                s.on(turned([0., -r + 0.004, h * 0.5], [90., 0., 0.]), |s| s.turned("Trim", &[[0.022, 0.], [0.020, 0.012], [0., 0.013]], 16));
            } else {
                staves(s, r, r * 0.80, h * 0.92, 14, 0.015);
                let f = |u: f64| r * (0.80 + 0.20 * u);
                for z in [0.10, 0.74] { band(s, f(z), f(z + 0.09), h * 0.92 * z, h * 0.083, 14) }
                s.plate("Wood", &disc(r * 0.79, 24), 0.018, 0.034, 0.001, 0.);
                s.plate("Water", &disc(r * 0.90, 28), h * 0.50, h * 0.502, 0., 0.);
                for e in [-1., 1.] { s.board("Iron", [e * (r - 0.001) - 0.003, -0.014, h * 0.70], [e * (r - 0.001) + 0.003, 0.014, h * 0.965]) }
                // Its handle has fallen to one side.
                let line: Vec<D3> = (0..=14).map(|i| { let a = std::f64::consts::PI * i as f64 / 14.; let q = r * 1.02; [q * a.cos(), -q * a.sin() * 0.95, h * 0.935 + q * a.sin() * 0.10] }).collect();
                s.bar("Iron", &line, 0.0045, 10);
            }
        }
        "plant" => {
            let ph = h * 0.30;
            let r = w * 0.30;
            pot(s, "Ceramic", [0.; 3], &[[r * 0.74, 0.], [r * 0.80, 0.008], [r * 0.98, ph * 0.92], [r, ph * 0.98], [r * 0.99, ph]], 0.012, 40);
            s.on(at([0., 0., ph * 0.86]), |s| s.plate("Soil", &disc(r * 0.93, 26), 0., 0.008, 0.004, 0.));
            let n = if p.n == 0 { 17 } else { p.n as usize * 3 };
            for k in 0..n {
                let a = k as f64 * 2.399 + s.w.d.from(-0.3, 0.3);
                let far = r * 0.62 * (k as f64 / n as f64).sqrt();
                let long = (h - ph) * (1.05 - 0.48 * (k as f64 / n as f64)) * s.w.d.from(0.86, 1.);
                let lean = 0.06 + 0.42 * (k as f64 / n as f64);
                let twist = s.w.d.from(-0.9, 0.9);
                let line: Vec<D3> = (0..4).map(|i| { let u = i as f64 / 3.; let out = far + long * lean * u * u.sqrt(); [out * a.cos(), out * a.sin(), ph * 0.84 + long * u * (1. - 0.10 * lean * u)] }).collect();
                let wide = s.w.d.from(0.040, 0.058);
                let b = a + twist;
                s.limb("Leaf", &line, &[[wide * 0.45, 0.006], [wide * 0.85, 0.005], [wide, 0.004], [wide * 0.95, 0.0035], [wide * 0.6, 0.003], [0.003, 0.002]], 0.9, [b.cos(), b.sin(), 0.3]);
            }
        }
        "picture" => {
            // It hangs on a wall at y = 0, its foot at z = 0.
            let f = if old || st == "worn" { 0.055 } else { 0.022 };
            let (x, y) = (w / 2., -0.028);
            let m = if old || st == "worn" { "Brassleaf" } else { "Wood" };
            let c = Cut { bevel: if f > 0.03 { 0.008 } else { 0.0015 }, rough: 0., bulge: 0., grain: 0, knock: 0. };
            for (lo, hi) in [([-x, 0.], [x, f]), ([-x, h - f], [x, h]), ([-x, f], [-x + f, h - f]), ([x - f, f], [x, h - f])] { s.block(m, [lo[0], y, lo[1]], [hi[0], -0.002, hi[1]], &c) }
            if f > 0.03 { let i = f * 0.62; for (lo, hi) in [([-x + i, i], [x - i, i + 0.014]), ([-x + i, h - i - 0.014], [x - i, h - i]), ([-x + i, i + 0.014], [-x + i + 0.014, h - i - 0.014]), ([x - i - 0.014, i + 0.014], [x - i, h - i - 0.014])] { s.block(m, [lo[0], y - 0.010, lo[1]], [hi[0], y + 0.004, hi[1]], &Cut { bevel: 0.004, ..c }) } } else { s.board("Paper", [-x + f, y + 0.008, f], [x - f, y + 0.010, h - f]) }
            let i = if f > 0.03 { f } else { f + 0.075 };
            s.board("Canvas", [-x + i, y + 0.006, i], [x - i, y + 0.012, h - i]);
        }
        "chains" => {
            for e in [-1., 1.] {
                let x = e * w * 0.36;
                s.cut_front("Iron", [x - 0.055, h - 0.055], [x + 0.055, h + 0.055], -0.004, 0.012, 0.018, 0.003);
                for (a, b) in [(-0.038, -0.038), (0.038, -0.038), (-0.038, 0.038), (0.038, 0.038)] { s.stud("Iron", [x + a, -0.004, h + b], [0., -1., 0.], 0.009, 0.006) }
                let ring: Vec<D3> = (0..20).map(|k| { let a = TAU * k as f64 / 20.; [x + 0.032 * a.sin(), -0.022 - 0.006 * (1. - a.cos()), h - 0.028 + 0.032 * a.cos()] }).collect();
                s.hoop("Iron", &ring, 0.0060, 10);
                let low = h * if e < 0. { 0.42 } else { 0.30 };
                s.chain("Iron", [x, -0.030, h - 0.050], [x + e * 0.01, -0.045, low], 0.0046, 0.046);
                // The cuff, open on one side.
                s.on(turned([x + e * 0.01, -0.050, low - 0.048], [0., 90. - e * 14., 0.]), |s| {
                    let seg = s.seg(26);
                    let arc = |r: f64, z: f64| -> Vec<D3> { disc(r, seg).into_iter().map(|p| [p[0], p[1], z]).collect() };
                    s.tube_of("Iron", &[arc(0.043, -0.017), arc(0.0445, 0.), arc(0.043, 0.017), arc(0.037, 0.017), arc(0.0365, 0.), arc(0.037, -0.017)]);
                    s.block("Iron", [0.036, -0.012, -0.017], [0.060, 0.012, 0.017], &Cut { bevel: 0.002, rough: 0., bulge: 0., grain: 2, knock: 0. });
                    s.on(at([0.050, 0., -0.021]), |s| s.turned("Steel", &[[0.005, 0.], [0.005, 0.042], [0., 0.043]], 10));
                });
            }
        }
        "tank" => {
            let r = w / 2.;
            let o = |r: f64| -> Vec<[f64; 2]> { (0..8).map(|k| { let a = TAU * (k as f64 + 0.5) / 8.; [r / (TAU / 16.).cos() * a.cos(), r / (TAU / 16.).cos() * a.sin()] }).collect() };
            let foot = 0.52;
            s.plate("Dark", &o(r), 0., 0.09, 0.006, 0.);
            s.plate("Panel", &o(r * 0.93), 0.09, foot - 0.05, 0.004, 0.004);
            s.plate("Lacquer", &o(r), foot - 0.05, foot, 0.010, 0.010);
            for k in 0..8 {
                let a = 360. * (k as f64 + 0.5) / 8. + 22.5;
                s.on(turned([0.; 3], [0., 0., a]), |s| {
                    let y = -r * 0.93;
                    let half = r * 0.93 * (TAU / 16.).tan();
                    s.cut_front(if k % 2 == 0 { "Panel" } else { "Dark" }, [-half + 0.025, 0.13], [half - 0.025, foot - 0.09], y - 0.008, 0.012, 0.02, 0.002);
                    if k % 2 == 1 { for z in 0..5 { let z = 0.17 + 0.05 * z as f64; s.board("Steel", [-half + 0.05, y - 0.014, z], [half - 0.05, y - 0.006, z + 0.014]) } }
                    if k == 7 { s.front("Screen", [-half + 0.045, 0.20], [half - 0.045, foot - 0.12], y - 0.0095, 0.002, 0.006, 0.) }
                    s.cut_front("Panel", [-half * 0.5, h - 0.30], [half * 0.5, h - 0.10], -r * 0.93 - 0.006, 0.02, 0.02, 0.002);
                });
            }
            let g = r * 0.76;
            let (z0, z1) = (foot, h - 0.38);
            s.on(at([0., 0., z0]), |s| s.turned("Steel", &[[g + 0.035, 0.], [g + 0.035, 0.030], [g + 0.020, 0.045], [0., 0.045]], 44));
            s.on(at([0., 0., z1 - 0.045]), |s| s.turned("Steel", &[[0., 0.], [g + 0.020, 0.], [g + 0.035, 0.015], [g + 0.035, 0.045], [0., 0.045]], 44));
            { let line = |r: f64, z: f64| -> Vec<D3> { disc(r, 44).into_iter().map(|q| [q[0], q[1], z]).collect() }; let (a, b) = (z0 + 0.044, z1 - 0.044); s.tube_of("Glass", &[line(g, a), line(g, b), line(g - 0.012, b), line(g - 0.012, a)]) }
            s.on(at([0., 0., z0]), |s| s.turned("Liquid", &[[g - 0.014, 0.047], [g - 0.014, (z1 - z0) * 0.88], [0., (z1 - z0) * 0.88]], 44));
            // What is in it: a crystal grown on a stem, and what bubbles up.
            for k in 0..7 { let a = k as f64 * 2.399; let l = if k == 0 { 0.62 } else { s.w.d.from(0.22, 0.44) }; let lean = if k == 0 { 0.04 } else { 0.42 }; let t = if k == 0 { 0.10 } else { s.w.d.from(0.040, 0.062) }; let b = [a.cos() * 0.04, a.sin() * 0.04, z0 + 0.05]; let e = [b[0] + l * lean * a.cos(), b[1] + l * lean * a.sin(), b[2] + l]; let m = |u: f64| -> D3 { std::array::from_fn(|q| b[q] + (e[q] - b[q]) * u) }; s.taper("Crystal", &[b, m(0.4), m(0.78), e], &|u| t * if u < 0.78 { 0.72 + 0.36 * u } else { (1. - (u - 0.78) / 0.22).max(0.03) }, 6) }
            for _ in 0..26 { let (a, q) = (s.w.d.from(0., TAU), g * 0.86 * s.w.d.next().sqrt()); let z = s.w.d.from(z0 + 0.10, z0 + (z1 - z0) * 0.86); let r = s.w.d.from(0.003, 0.010); s.on(at([q * a.cos(), q * a.sin(), z]), |s| s.turned("Bubble", &[[0., -r], [r * 0.7, -r * 0.7], [r, 0.], [r * 0.7, r * 0.7], [0., r]], 10)) }
            s.plate("Lacquer", &o(r), z1, z1 + 0.05, 0.010, 0.010);
            s.plate("Panel", &o(r * 0.93), z1 + 0.05, h - 0.05, 0.004, 0.004);
            s.plate("Dark", &o(r * 0.80), h - 0.05, h, 0.006, 0.);
            for a in [35f64, 145., 250.] { let (c, q) = (a.to_radians().cos(), a.to_radians().sin()); let e = r * 0.90; s.bar("Rubber", &[[e * c, e * q, 0.40], [e * 1.16 * c, e * 1.16 * q, 0.62], [e * 1.12 * c, e * 1.12 * q, h * 0.5], [e * 1.16 * c, e * 1.16 * q, h - 0.46], [e * c, e * q, h - 0.24]], 0.021, 14); for z in [0.40, h - 0.24] { s.on(turned([e * 0.98 * c, e * 0.98 * q, z], [0., 90., a]), |s| s.turned("Steel", &[[0.034, -0.03], [0.034, 0.012], [0.028, 0.020], [0., 0.020]], 16)) } }
            s.shines([0., 0., (z0 + z1) / 2.], 40., false);
        }
        "monitor" => {
            let (mw, mh) = (w * 0.76, h * 0.72);
            let z = h - mh;
            if st == "worn" {
                // A deep box of a tube, its glass bulging.
                let (mw, mh) = (mw * 0.72, mh * 0.88);
                s.soft_box("Dark", [-0.16, -0.10, 0.], [0.16, 0.14, 0.055], 0.03, 0.006);
                s.on(turned([0., 0., 0.05], [-4., 0., 0.]), |s| {
                    s.front("Beige", [-mw / 2., 0.], [mw / 2., mh], -0.14, 0.10, 0.018, 0.010);
                    s.front("Beige", [-mw * 0.42, mh * 0.07], [mw * 0.42, mh * 0.92], -0.05, 0.24, 0.04, 0.03);
                    // It breathes through slots in its back and its top.
                    for i in 0..9 { let z = mh * 0.22 + 0.021 * i as f64; s.board("Dark", [-mw * 0.27, 0.186, z], [mw * 0.27, 0.1912, z + 0.008]) }
                    s.board("Dark", [mw * 0.30, 0.186, mh * 0.22], [mw * 0.34, 0.1915, mh * 0.34]);
                    s.front("Screen", [-mw / 2. + 0.045, 0.065], [mw / 2. - 0.045, mh - 0.040], -0.143, 0.01, 0.03, 0.003);
                    s.front("Dark", [mw / 2. - 0.085, 0.022], [mw / 2. - 0.045, 0.036], -0.143, 0.01, 0.003, 0.001);
                });
            } else {
                s.soft_box(if st == "scifi" { "Dark" } else { "Steel" }, [-0.12, -0.02, 0.], [0.12, 0.16, 0.012], 0.02, 0.003);
                s.limb(if st == "scifi" { "Dark" } else { "Steel" }, &[[0., 0.10, 0.01], [0., 0.095, h * 0.35], [0., 0.045, h * 0.62]], &[[0.05, 0.014]; 3], 0.6, [0., 1., 0.]);
                s.front("Dark", [-mw / 2., z], [mw / 2., h], 0., 0.022, 0.008, 0.003);
                s.front("Dark", [-mw * 0.25, z + mh * 0.2], [mw * 0.25, z + mh * 0.75], 0.018, 0.026, 0.03, 0.008);
                s.front("Screen", [-mw / 2. + 0.009, z + 0.014], [mw / 2. - 0.009, h - 0.009], -0.0006, 0.002, 0.003, 0.);
            }
            let k0 = if st == "worn" { "Beige" } else { "Dark" };
            let y = -d / 2. + 0.02;
            s.soft_box(k0, [-0.215, y - 0.05, 0.], [0.215, y + 0.09, 0.014], 0.008, 0.003);
            if s.level() == 0 { for j in 0..5 { for i in 0..14 { if j == 0 && (4..=9).contains(&i) { if i == 4 { s.soft_box("Keys", [-0.075, y - 0.040, 0.013], [0.095, y - 0.018, 0.019], 0.002, 0.001) } continue } let x = -0.202 + 0.0290 * i as f64; let q = y - 0.040 + 0.0250 * j as f64; s.soft_box("Keys", [x, q, 0.013], [x + 0.0255, q + 0.0215, 0.019], 0.002, 0.001) } } }
            s.on(turned([0.30, y + 0.01, 0.], [0., 0., -8.]), |s| s.pad(k0, [-0.030, -0.052, 0.], [0.030, 0.052, 0.030], &super::shop::Pad { r: 0.014, crown: 0.006, bulge: 0.002, folds: 0., ..Default::default() }));
        }
        _ => {
            // Straw thrown down, thicker in its middle.
            let n = ((w * d * 240.) as usize).min(900) >> s.level().min(3);
            for _ in 0..n {
                let (a, q) = (s.w.d.from(0., TAU), s.w.d.next().powf(0.62));
                let c = [w / 2. * q * a.cos(), d / 2. * q * a.sin(), 0.003 + (1. - q) * s.w.d.from(0., h)];
                let (b, l, up) = (s.w.d.from(0., TAU), s.w.d.from(0.05, 0.14), s.w.d.from(-0.12, 0.12));
                let e = [l * b.cos(), l * b.sin()];
                s.bar("Straw", &[[c[0] - e[0], c[1] - e[1], (c[2] - up * l).max(0.002)], [c[0] + e[1] * 0.12, c[1] - e[0] * 0.12, c[2] + 0.004], [c[0] + e[0], c[1] + e[1], (c[2] + up * l).max(0.002)]], 0.0017, 4);
            }
        }
    }
}
