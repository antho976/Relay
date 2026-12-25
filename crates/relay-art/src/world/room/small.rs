//! What stands about in a room: a supper, papers, glass of a laboratory, bottles, barrels, a plant, a picture, chains.

use super::light::candle;
use super::shop::{at, disc, rr, turned, Shop};
use super::Piece;
use crate::world::kit::Cut;
use relay_mesh::math::D3;
use std::f64::consts::{PI, TAU};

pub const KINDS: [&str; 19] = ["banner", "curtain", "supper", "papers", "glassware", "bottles", "barrel", "bucket", "plant", "picture", "chains", "tank", "monitor", "straw", "casks", "menu", "view", "slippers", "bedside"];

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
        "slippers" => [0.27, 0.29, 0.070],
        "bedside" => [0.30, 0.22, 0.14],
        "casks" => [1.16, 0.72, 1.06],
        "menu" => [0.66, 0.07, 0.92],
        "view" => [12., 0.02, 5.],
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
pub fn loaf(s: &mut Shop, cut: &'static str, p: D3, a: f64, r: f64, yaw: f64) {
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
        if s.level() == 0 { for u in [-0.42, 0., 0.42] { let c: Vec<D3> = (0..=8).map(|i| { let v = 2. * i as f64 / 8. - 1.; let g = PI / 2. + v * 0.75; let x = a * (u + 0.10 * v); let w = r * (1. - (x / a).abs().powf(2.6)).powf(0.5); [x, w * 1.18 * g.cos(), r * 0.55 + w * g.sin()] }).collect(); let c: Vec<D3> = c.into_iter().map(|q| { let k = 0.965; [q[0], q[1] * k, r * 0.55 + (q[2] - r * 0.55) * k] }).collect(); s.limb(cut, &c, &[[0.002, 0.003], [0.0095, 0.0045], [0.0120, 0.0050], [0.0095, 0.0045], [0.002, 0.003]], 0.9, [0., 1., 0.4]) } }
    });
}

/// What stands on the worktop of a kitchen: over a unit `w` wide, its top at `z`; `k` says which of them it is.
pub fn dress(s: &mut Shop, style: &str, k: usize, w: f64, z: f64) {
    let x = w / 2.;
    match (style, k % 2) {
        ("medieval", 0) => {
            s.on(turned([-x * 0.28, -0.06, z], [0., 0., 9.]), |s| { s.soft_box("Wood", [-0.17, -0.115, 0.], [0.17, 0.115, 0.020], 0.012, 0.004); s.limb("Iron", &[[0.02, -0.075, 0.0225], [0.13, -0.080, 0.0225]], &[[0.026, 0.0018], [0.010, 0.0012]], 0.1, [0., 0., 1.]); s.limb("Wood", &[[-0.075, -0.070, 0.029], [0.022, -0.075, 0.029]], &[[0.019, 0.014]; 2], 0.8, [0., 0., 1.]) });
            loaf(s, "Plaster", [-x * 0.28, -0.03, z + 0.020], 0.115, 0.055, 24.);
            pot(s, "Clay", [x * 0.62, 0.12, z], &[[0.050, 0.], [0.056, 0.006], [0.082, 0.060], [0.088, 0.110], [0.070, 0.175], [0.052, 0.200], [0.056, 0.222]], 0.006, 32);
            pot(s, "Iron", [x * 0.18, 0.17, z], &[[0.040, 0.], [0.042, 0.004], [0.038, 0.050], [0.036, 0.100], [0.040, 0.106]], 0.0035, 28);
        }
        ("medieval", _) => {
            for (i, r) in [0.115, 0.108, 0.098].into_iter().enumerate() { pot(s, "Clay", [-x * 0.35, 0.05, z + 0.020 * i as f64], &[[r * 0.4, 0.], [r * 0.45, 0.005], [r * 0.85, r * 0.42], [r, r * 0.66]], 0.0055, 32) }
            pot(s, "Clay", [x * 0.45, 0.10, z], &[[0.048, 0.], [0.052, 0.005], [0.070, 0.090], [0.060, 0.170], [0.040, 0.215], [0.046, 0.240]], 0.0055, 32);
        }
        ("modern", 0) => {
            s.on(turned([-x * 0.46, 0.205, z + 0.003], [-14., 0., 0.]), |s| { s.soft_box("Trim", [-0.13, -0.009, 0.], [0.13, 0.009, 0.37], 0.006, 0.003) });
            s.on(turned([-x * 0.12, 0.168, z + 0.003], [-15., 0., 0.]), |s| s.on(turned([0., 0., 0.125], [90., 0., 0.]), |s| { let hole: Vec<[f64; 2]> = disc(0.010, 14).into_iter().rev().map(|q| [q[0], q[1] + 0.103]).collect(); s.holed("Wood", &disc(0.125, 48), &[hole], -0.008, 0.008) }));
            pot(s, "Ceramic", [x * 0.30, 0.08, z], &[[0.050, 0.], [0.058, 0.004], [0.110, 0.045], [0.128, 0.082]], 0.005, 40);
        }
        ("modern", _) => {
            pot(s, "Ceramic", [x * 0.45, 0.13, z], &[[0.040, 0.], [0.046, 0.004], [0.066, 0.080], [0.050, 0.170], [0.026, 0.215], [0.030, 0.235]], 0.0045, 36);
            mug(s, "Ceramic", [-x * 0.20, -0.02, z], 0.040, 0.092, 30.);
        }
        ("worn", 0) => for (i, (r, h)) in [(0.062, 0.175), (0.054, 0.145), (0.046, 0.115)].into_iter().enumerate() {
            let u = -x * 0.45 + 0.135 * i as f64;
            s.on(at([u, 0.17, z]), |s| { s.turned("Enamel", &[[0., 0.], [r - 0.002, 0.], [r, 0.003], [r, h], [0., h]], 32); s.turned("Steel", &[[r + 0.0022, h - 0.016], [r + 0.0022, h + 0.003], [r - 0.004, h + 0.008], [0.012, h + 0.012], [0.008, h + 0.020], [0.012, h + 0.028], [0., h + 0.031]], 32) });
        },
        ("worn", _) => { mug(s, "Enamel", [-x * 0.3, 0.02, z], 0.041, 0.080, 200.); loaf(s, "Paper", [x * 0.35, 0.06, z], 0.10, 0.050, -20.) }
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
        "view" => super::scene::view(s, p),
        "casks" => super::scene::casks(s, p),
        "menu" => super::scene::menu(s, p),
        "slippers" => super::scene::slippers(s, p),
        "bedside" => super::scene::bedside(s, p),
        "banner" => {
            // A cloth on a pole before a wall at y = 0, its foot at z = 0 cut to two tails.
            let x = w / 2.;
            let sci = st == "modern" || st == "scifi";
            let top = h - 0.045;
            let y = -d * 0.55;
            s.bar(if sci { "Steel" } else { "Wood" }, &[[-x - 0.06, y, h - 0.03], [0., y, h - 0.03], [x + 0.06, y, h - 0.03]], 0.014, 14);
            let knob = s.runs(&[&[[0.0140, -0.0120], [0.0190, -0.0110], [0.0205, -0.0055], [0.0190, 0.], [0.0140, 0.0010]], &[[0.0120, 0.0020], [0.0190, 0.0060], [0.0255, 0.0140], [0.0275, 0.0240], [0.0250, 0.0345], [0.0175, 0.0445], [0.0085, 0.0500], [0., 0.0515]]]);
            for e in [-1., 1.] {
                s.on(turned([e * (x + 0.06), y, h - 0.03], [0., 90. * e, 0.]), |s| s.turned("Brass", &knob, 32));
                s.taper("Iron", &[[e * x * 0.86, -0.004, h - 0.02], [e * x * 0.86, y * 0.6, h - 0.028], [e * x * 0.86, y - 0.004, h - 0.046], [e * x * 0.86, y - 0.022, h - 0.028]], &|_| 0.006, 8);
            }
            let (nx, nz) = (s.seg(64), s.seg(40));
            let q = s.w.d.from(0., 9.);
            let place = |i: usize, j: usize, back: f64| -> D3 {
                let (u, v) = (i as f64 / nx as f64 * 2. - 1., j as f64 / nz as f64);
                let foot = 0.24 * (1. - u.abs()) + if sci { 0. } else { 0.038 };
                let z = foot + (top - foot) * v;
                let deep = (1. - v).powf(0.7);
                // Folds that fall from the pole, some wide, some narrow, deeper the lower they are; one side a little more.
                let run = u * 8.2 + q + 0.9 * (u * 2.3 + q).sin();
                let run = run + 0.8 * (1. - v) * (v * 3.1 + q).sin();
                // Its sign lies nearly flat, as heavy cloth hangs; under it, where nothing holds the cloth, the folds open out.
                let open = ((0.36 - v) / 0.36).max(0.).powf(1.3);
                let fold = (0.0075 + 0.036 * open) * run.sin() + (0.0020 + 0.014 * open) * (2. * run + 0.7).sin() + 0.0024 * (u * 17. + q * 2. + v * 3.).sin() + 0.0045 * v.powi(4) * (u * 27. + q).sin() + 0.007 * (v * 5. + u * 2.).sin() - 0.024 * deep - 0.036 * open;
                [u * x * (1. - 0.060 * deep * (1. - u * u * 0.3)), (y - 0.016 + fold + back).min(-0.004), z]
            };
            let line = |j: usize| -> Vec<D3> { (0..=nx).map(|i| place(i, j, 0.)).collect() };
            let other = |j: usize| -> Vec<D3> { (0..=nx).rev().map(|i| place(i, j, 0.0025)).collect() };
            let rows: Vec<Vec<D3>> = (0..=nz).map(line).collect();
            s.sheet_of("Banner", &rows);
            let rows: Vec<Vec<D3>> = (0..=nz).map(other).collect();
            s.sheet_of("Banner", &rows);
            // A fringe of twisted cord along its foot.
            if !sci && s.level() < 2 {
                let n = 110 >> s.level();
                for k in 0..n {
                    let u = (k as f64 + 0.5) / n as f64 * nx as f64;
                    let (i, f) = ((u as usize).min(nx - 1), u.fract());
                    let (a, b) = (place(i, 0, 0.001), place(i + 1, 0, 0.001));
                    let c: D3 = std::array::from_fn(|q| a[q] + (b[q] - a[q]) * f);
                    let (l, lean) = (s.w.cut.from(0.030, 0.037), s.w.cut.from(-0.004, 0.004));
                    s.taper("Fringe", &[[c[0], c[1], c[2] + 0.004], [c[0] + lean * 0.4, c[1], c[2] - l * 0.5], [c[0] + lean, c[1], c[2] - l]], &|v| 0.0026 * (1. - 0.35 * v), 5);
                }
            }
            // The sleeve its pole goes through.
            s.bar("Banner", &[[-x, y, h - 0.03], [0., y, h - 0.03], [x, y, h - 0.03]], 0.019, 16);
        }
        "curtain" => {
            // Two lengths of cloth drawn aside on a pole before a window; the wall is y = 0, the floor z = 0.
            // It hangs clear of the sill and the frame, a finger before them.
            let (x, y) = (w / 2., -(d * 0.60).max(0.158));
            let rod = if old || st == "worn" { "Iron" } else if st == "modern" { "Brass" } else { "Steel" };
            let up = h - 0.04;
            s.bar(rod, &[[-x - 0.05, y, up], [0., y, up], [x + 0.05, y, up]], 0.011, 14);
            let knob = s.runs(&[&[[0.0110, -0.0060], [0.0150, -0.0050], [0.0160, -0.0010], [0.0130, 0.0025]], &[[0.0120, 0.0035], [0.0190, 0.0075], [0.0238, 0.0155], [0.0240, 0.0240], [0.0200, 0.0330], [0.0120, 0.0395], [0., 0.0420]]]);
            for e in [-1., 1.] {
                s.on(turned([e * (x + 0.05), y, up], [0., 90. * e, 0.]), |s| s.turned(rod, &knob, 28));
                s.limb(rod, &[[e * (x - 0.02), -0.002, up], [e * (x - 0.02), y, up]], &[[0.012, 0.012]; 2], 0.9, [0., 0., 1.]);
                s.on(turned([e * (x - 0.02), 0., up], [90., 0., 0.]), |s| s.turned(rod, &[[0.024, 0.], [0.023, 0.005], [0.010, 0.007], [0., 0.008]], 18));
            }
            for (k, e) in [-1f64, 1.].into_iter().enumerate() {
                let wide = w * (0.235 + s.w.d.from(-0.02, 0.02));
                let (nx, nz) = (s.seg(180), s.seg(30));
                let q = s.w.d.from(0., 9.);
                let m = 6.5 + s.w.d.from(-0.4, 0.4);
                let torn = st == "worn" && k == 1;
                let place = |i: usize, j: usize| -> D3 {
                    let (u, v) = (i as f64 / nx as f64, j as f64 / nz as f64);
                    let foot = 0.014 + if torn { 0.10 * (0.5 + 0.5 * (u * 17. + q).sin()) * (0.5 + 0.5 * (u * 7.3).cos()) } else { 0. };
                    let z = foot + (up - 0.022 - foot) * v;
                    // Pleats where rings hold it, no two as wide; going down some run into their neighbours.
                    // None runs straight: each drifts aside, and lower down the cloth swings and buckles a little.
                    let fall = 1. - v;
                    let slip = 0.043 * (u * 9.1 + q).sin() + 0.007 * (u * 21.3 + q * 1.7).sin() + fall * (0.040 * (u * 5.3 + q * 1.3 + v * 3.6).sin() + 0.008 * (u * 13.7 + q + v * 5.9).sin());
                    let a = (u + slip) * m * TAU + q * 0.2 + 0.9 * (v * 2.1 + q).sin() * (1. - v);
                    let low = (u + slip * 0.5) * m * 0.62 * TAU + q;
                    let down = (1. - v).powf(1.3);
                    let deep = 0.044 * (0.55 + 0.45 * down) * (1. + 0.42 * (u * 6.3 + q + 1.4 * fall).sin() + 0.10 * (u * 15. + q * 2.).sin() + 0.24 * fall * (v * 7.3 + u * 8.5 + q).sin());
                    // The top is pinched where rings hold it.
                    let open = 1. + 0.24 * (1. - v).powi(2) - 0.06 * (std::f64::consts::PI * v).sin();
                    // Cloth turns in round bends, so it is broad at each crest and steep between two.
                    let inner = (u - 0.5) * wide * open - 0.42 * wide * open / (m * TAU) * (2. * a).sin() * (1. - 0.5 * down) + fall * 0.022 * (v * 4.4 + q + u * 2.).sin();
                    let out = deep * (a.sin() * (1. - 0.55 * down) + 0.75 * down * low.sin() + 0.16 * (2. * a + 0.6).sin());
                    // Towards the window it swings less, and never as far as the sill.
                    [e * (x - wide / 2. - 0.03) + inner, y + if out > 0. { 0.056 * (1. - (-out / 0.056).exp()) } else { out }, z]
                };
                // One sheet, seen from both its sides: two so close would cut through each other in the steep of a fold.
                let rows: Vec<Vec<D3>> = (0..=nz).map(|j| (0..=nx).map(|i| place(i, j)).collect()).collect();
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
                if k % 2 == 0 { let t = s.w.d.from(-60., 60.); loaf(s, if old { "Slip" } else { "Ceramic" }, [x - 0.01, y, 0.014], 0.075, 0.040, t) } else { pot(s, if old { "Slip" } else { "Ceramic" }, [x, y, 0.009], &[[0.035, 0.], [0.038, 0.006], [0.062, 0.026], [0.074, 0.050]], 0.005, 28); s.on(at([x, y, 0.045]), |s| s.plate("Broth", &disc(0.066, 24), 0., 0.002, 0., 0.)) }
                let side = if k % 2 == 0 { 1. } else { -1. };
                mug(s, if old { if k % 2 == 0 { "Glaze" } else { "Pewter" } } else { "Ceramic" }, [x + side * 0.165, y + side * 0.05, 0.], 0.040, 0.105, turn);
                // A spoon.
                let q = [x - side * 0.150, y - 0.06];
                s.limb(if old { "Trim" } else { "Steel" }, &[[q[0], q[1], 0.004], [q[0] + 0.002, q[1] + 0.05, 0.008], [q[0] + 0.004, q[1] + 0.10, 0.008], [q[0] + 0.005, q[1] + 0.118, 0.006]], &[[0.012, 0.006], [0.0085, 0.006], [0.0075, 0.006], [0.011, 0.005]], 0.9, [0., 0., 1.]);
                // Its bowl, hollow and pointed at the front.
                let bowl = |r: f64, z: f64| -> Vec<D3> { (0..20).map(|i| { let a = TAU * i as f64 / 20.; [q[0] + 0.006 + r * 0.0175 * a.sin(), q[1] + 0.141 + r * 0.027 * -a.cos() * (1. + 0.10 * a.cos()), z] }).collect() };
                s.tube_of(if old { "Trim" } else { "Steel" }, &[bowl(0.45, 0.0010), bowl(0.85, 0.0045), bowl(1., 0.0085), bowl(0.90, 0.0088), bowl(0.72, 0.0055), bowl(0.30, 0.0032), bowl(0.02, 0.0028), bowl(0.02, 0.0010)]);
            }
            // Where no plate is: the jug behind, the candle before.
            let (c, cc) = if n < 3 { ([-0.23, 0.10], [0.12, -0.14]) } else { ([-0.05, 0.07], [-0.04, -0.11]) };
            let jug = if old { "Glaze" } else { "Ceramic" };
            pot(s, jug, [c[0] + 0.09, c[1] + 0.03, 0.], &[[0.050, 0.], [0.054, 0.006], [0.082, 0.070], [0.084, 0.110], [0.062, 0.165], [0.044, 0.195], [0.047, 0.225]], 0.006, 30);
            s.limb(jug, &[[c[0] + 0.050, c[1] + 0.03, 0.212], [c[0] + 0.005, c[1] + 0.03, 0.215], [c[0] - 0.018, c[1] + 0.03, 0.165], [c[0] + 0.012, c[1] + 0.03, 0.105]], &[[0.018, 0.010]; 3], 0.9, [0., 1., 0.]);
            if old {
                s.on(at([cc[0], cc[1], 0.]), |s| s.turned("Iron", &[[0.050, 0.], [0.052, 0.003], [0.050, 0.010], [0.030, 0.007], [0.022, 0.010], [0.021, 0.030], [0.017, 0.030], [0.017, 0.012], [0., 0.011]], 26));
                candle(s, cc[0], cc[1], 0.012, 0.0155, 0.15);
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
        "glassware" => s.on(at([0., 0., 0.0125]), |s| {
            // A tray with a rim, dark, so that what stands on it is seen.
            s.on(at([0., 0., -0.0125]), |s| { s.soft_box("Dark", [-w * 0.52, -d * 0.46, 0.], [w * 0.52, d * 0.46, 0.010], 0.03, 0.002); let (a, b) = (rr(w * 1.04, d * 0.92, 0.03, 5), rr(w * 1.04 - 0.012, d * 0.92 - 0.012, 0.025, 5)); s.tube_flat("Steel", &a, &b, 0.009, 0.020) });
            let g = 0.0028;
            // The lip of a glass is thick and catches the light.
            let lip = |s: &mut Shop, x: f64, y: f64, z: f64, r: f64| { let c: Vec<D3> = disc(r, s.seg(32)).into_iter().map(|p| [x + p[0], y + p[1], z]).collect(); s.hoop("Lip", &c, 0.0019, 8) };
            let flask = |s: &mut Shop, x: f64, y: f64, k: f64| {
                pot(s, "Glass", [x, y, 0.], &[[0.036 * k, 0.], [0.043 * k, 0.004], [0.044 * k, 0.010], [0.017 * k, 0.088 * k], [0.015 * k, 0.125 * k], [0.018 * k, 0.130 * k]], g, 32);
                s.on(at([x, y, 0.]), |s| s.turned("Liquid", &[[0.040 * k, 0.0035], [0.0415 * k, 0.010], [0.0290 * k, 0.046 * k], [0., 0.046 * k]], 28));
                lip(s, x, y, 0.130 * k, 0.018 * k);
            };
            let beaker = |s: &mut Shop, x: f64, y: f64, r: f64, h: f64, full: f64| {
                pot(s, "Glass", [x, y, 0.], &[[r * 0.94, 0.], [r, 0.004], [r, h * 0.97], [r * 1.05, h]], g, 32);
                lip(s, x, y, h, r * 1.045);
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
        }),
        "bottles" => {
            let n = if p.n == 0 { (w / 0.105).floor().max(1.) as usize } else { p.n as usize };
            for k in 0..n {
                let x = -w / 2. + w * (k as f64 + 0.5) / n as f64 + s.w.d.from(-0.010, 0.010);
                let y = s.w.d.from(-0.03, 0.03);
                let (r, q) = (s.w.d.from(0.034, 0.043), s.w.d.from(0.80, 1.));
                if s.w.d.next() < 0.62 {
                    let b = h * q;
                    // Blown hollow, and full of wine to some height or other.
                    let t = 0.0026;
                    s.on(at([x, y, 0.]), |s| {
                        s.turned("Bottle", &[[r * 0.40, 0.006], [r * 0.80, 0.], [r * 0.96, 0.003], [r, 0.012], [r, b * 0.55], [r * 0.97, b * 0.60], [r * 0.80, b * 0.665], [r * 0.50, b * 0.725], [r * 0.37, b * 0.78], [r * 0.33, b * 0.86], [r * 0.33, b * 0.93], [r * 0.42, b * 0.935], [r * 0.43, b * 0.950], [r * 0.41, b * 0.968], [r * 0.33, b * 0.972], [r * 0.33 - t, b * 0.968], [r * 0.33 - t, b * 0.86], [r * 0.37 - t, b * 0.78], [r * 0.50 - t, b * 0.725], [r * 0.80 - t, b * 0.665], [r * 0.97 - t, b * 0.60], [r - t, b * 0.55], [r - t, 0.014], [0., 0.016]], 28);
                        let full = b * s.w.d.from(0.36, 0.60);
                        let q = r - t - 0.0004;
                        s.turned("Wine", &[[q * 0.96, 0.0165], [q, 0.022], [q, full.min(b * 0.55)], [if full > b * 0.55 { q * 0.985 } else { q }, full], [0., full + 0.0002]], 24);
                    });
                    s.on(at([x, y, b * 0.915]), |s| s.turned("Trim", &[[r * 0.24, 0.], [r * 0.25, b * 0.055], [r * 0.29, b * 0.056 + 0.002], [r * 0.29, b * 0.056 + 0.014], [r * 0.25, b * 0.056 + 0.016], [0., b * 0.056 + 0.016]], 16));
                    if k % 4 != 1 { let e = r + 0.0006; let z = b * 0.18; let line = |z: f64| -> Vec<D3> { (0..=8).map(|i| { let a = -2.4 + 1.6 * i as f64 / 8.; [x + e * a.cos(), y + e * a.sin(), z] }).collect() }; s.sheet_of("Paper", &[line(z), line(b * 0.46)]);
                        if s.level() < 2 {
                            // A rule round it, a mark, its name in a broad line and small print under that.
                            let (z0, tall) = (z, b * 0.28);
                            let on = |a: f64, z: f64| -> D3 { let e = e + 0.0004; [x + e * a.cos(), y + e * a.sin(), z] };
                            let strip = |s: &mut Shop, a0: f64, a1: f64, v0: f64, v1: f64| { let l = |v: f64| -> Vec<D3> { (0..=6).map(|i| on(a0 + (a1 - a0) * i as f64 / 6., z0 + tall * v)).collect() }; s.sheet_of("Wine", &[l(v0), l(v1)]) };
                            let c = -1.6;
                            for (v0, v1) in [(0.045, 0.062), (0.938, 0.955)] { strip(s, c - 0.72, c + 0.72, v0, v1) }
                            for a in [c - 0.72, c + 0.72] { strip(s, a - 0.012, a + 0.012, 0.045, 0.955) }
                            match k % 3 {
                                0 => { for q in [[0.60, 0.14], [0.74, 0.27], [0.88, 0.14]].windows(2) { s.sheet_of("Wine", &[vec![on(c - q[0][1] + if q[0][0] < 0.65 { 0.13 } else { 0. }, z0 + tall * q[0][0]), on(c + q[0][1] - if q[0][0] < 0.65 { 0.13 } else { 0. }, z0 + tall * q[0][0])], vec![on(c - q[1][1] + if q[1][0] > 0.80 { 0.13 } else { 0. }, z0 + tall * q[1][0]), on(c + q[1][1] - if q[1][0] > 0.80 { 0.13 } else { 0. }, z0 + tall * q[1][0])]]) } }
                                1 => strip(s, c - 0.708, c + 0.708, 0.70, 0.938),
                                _ => for i in 0..3 { let a = c - 0.26 + 0.26 * f64::from(i); strip(s, a - 0.075, a + 0.075, 0.66, if i == 1 { 0.88 } else { 0.80 }) },
                            }
                            let word = s.w.d.from(0.34, 0.52);
                            strip(s, c - word, c + word, 0.40, 0.50);
                            for v in [0.29, 0.22, 0.15] { let a = s.w.d.from(0.18, 0.46); strip(s, c - a, c + a, v, v + 0.022) }
                        } }
                } else {
                    let b = h * q * 0.72;
                    let r = r * 1.15;
                    let shape = k % 3;
                    // A flat flask with a long neck, a jar tied over with cloth, or a jug of clay.
                    if shape == 0 {
                        let line = s.runs(&[
                            &[[r * 0.75, 0.], [r * 0.96, 0.002], [r * 1.03, 0.011], [r * 1.09, b * 0.14], [r * 1.09, b * 0.25], [r * 0.97, b * 0.41], [r * 0.66, b * 0.53], [r * 0.40, b * 0.62], [r * 0.305, b * 0.72], [r * 0.290, b * 0.84], [r * 0.290, b * 0.95]],
                            &[[r * 0.39, b * 0.953], [r * 0.435, b * 0.965], [r * 0.435, b * 0.985], [r * 0.39, b]],
                        ]);
                        s.on(at([x, y, 0.]), |s| s.turned("Amber", &line, 36));
                        s.on(at([x, y, b]), |s| s.turned("Trim", &[[r * 0.26, 0.], [r * 0.29, 0.016], [0., 0.018]], 12));
                        continue;
                    }
                    if shape == 1 {
                        pot(s, "Slip", [x, y, 0.], &[[r * 0.90, 0.], [r * 0.98, 0.006], [r, b * 0.55], [r * 0.92, b * 0.66], [r * 0.72, b * 0.70], [r * 0.74, b * 0.76]], 0.004, 28);
                        s.on(at([x, y, b * 0.70]), |s| { s.turned("Linen", &[[r * 0.86, -0.012], [r * 0.76, 0.004], [r * 0.80, 0.020], [r * 0.72, 0.030], [0., 0.034]], 26); let c: Vec<D3> = disc(r * 0.775, 24).into_iter().map(|p| [p[0], p[1], 0.006]).collect(); s.hoop("Trim", &c, 0.0022, 6) });
                        continue;
                    }
                    pot(s, if k % 2 == 0 { "Glaze" } else { "Clay" }, [x, y, 0.], &[[r * 0.7, 0.], [r * 0.78, 0.006], [r * 1.05, b * 0.34], [r * 0.98, b * 0.60], [r * 0.48, b * 0.82], [r * 0.46, b * 0.93], [r * 0.56, b]], 0.004, 26);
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
                staves(s, r, r * 0.80, h * 0.92, 20, 0.015);
                let f = |u: f64| r * (0.80 + 0.20 * u);
                for z in [0.10, 0.74] { band(s, f(z), f(z + 0.09), h * 0.92 * z, h * 0.083, 20) }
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
                let line: Vec<D3> = (0..4).map(|i| { let u = i as f64 / 3.; let out = far + long * lean * u * u.sqrt(); [out * a.cos(), out * a.sin(), ph * 0.84 - 0.012 + long * u * (1. - 0.10 * lean * u)] }).collect();
                let wide = s.w.d.from(0.040, 0.058);
                // A blade folded along its middle, turning as it rises, broadest above its half, drawn to a point.
                let wide = wide * s.w.d.from(0.72, 1.18);
                let way = crate::model::curve::spline(&line, false, 5);
                let m = way.len() - 1;
                let (turn, wag) = (s.w.d.from(-0.8, 0.8), s.w.d.from(0., 6.));
                let edge = |i: usize, side: f64, back: f64| -> D3 {
                    let v = i as f64 / m as f64;
                    let g = a + twist + turn * v;
                    let half = wide * 0.5 * (0.15 + 0.85 * (std::f64::consts::FRAC_PI_2 * (v * 1.9).min(1.)).sin().powf(0.85)) * (1. - v.powf(5.)).max(0.).powf(0.7) * (1. + 0.05 * (v * 13. + wag).sin());
                    // Across it, and out of it on its hollow side.
                    let (c, n) = ([-g.sin(), g.cos()], [g.cos(), g.sin()]);
                    let up = half * 0.50 * side * side - back * (1. - v * 0.5);
                    [way[i][0] + c[0] * half * side + n[0] * up, way[i][1] + c[1] * half * side + n[1] * up, way[i][2]]
                };
                for back in [0., 0.0032] { let rows: Vec<Vec<D3>> = (0..=m).map(|i| { let mut v: Vec<D3> = [-1., -0.72, -0.38, 0., 0.38, 0.72, 1.].iter().map(|q| edge(i, *q, back * (1. - q.abs() * 0.8))).collect(); if back == 0. { v.reverse() } v }).collect(); s.sheet_of("Leaf", &rows) }
            }
        }
        "picture" => {
            // It hangs on a wall at y = 0, its foot at z = 0.
            let f = if old || st == "worn" { 0.055 } else { 0.022 };
            let (x, y) = (w / 2., -0.028);
            let wide = old || st == "worn";
            // Its bars are moulded: out to a round shoulder, down a hollow, up to a thin inner bead.
            let section: &[[f64; 2]] = if wide { &[[0., 0.002], [0., 0.018], [0.004, 0.026], [0.010, 0.033], [0.017, 0.035], [0.024, 0.032], [0.028, 0.025], [0.036, 0.019], [0.043, 0.018], [0.046, 0.022], [0.050, 0.023], [0.053, 0.020], [0.055, 0.014], [0.055, 0.002]] } else { &[[0., 0.002], [0., 0.029], [0.0015, 0.0305], [0.0205, 0.0305], [0.022, 0.029], [0.022, 0.002]] };
            super::scene::mitred(s, if wide { "Brassleaf" } else { "Wood" }, [w, h], section);
            if !wide { s.board("Paper", [-x + f, y + 0.008, f], [x - f, y + 0.010, h - f]) }
            let i = if f > 0.03 { f } else { f + 0.075 };
            let y = if wide { -0.022 } else { y };
            s.board("Canvas", [-x + i - 0.002, y + 0.006, i - 0.002], [x - i + 0.002, y + 0.012, h - i + 0.002]);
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
            s.on(at([0., 0., z0]), |s| s.turned("Liquid", &[[g - 0.014, 0.047], [g - 0.014, (z1 - z0) * 0.86], [g - 0.016, (z1 - z0) * 0.863], [g - 0.024, (z1 - z0) * 0.857], [0., (z1 - z0) * 0.856]], 64));
            // Lamps under it and over it, so that it is brightest at its ends and dark in its middle.
            for (z, up) in [(z0 + 0.0455, 1.), (z1 - 0.0455, -1.)] { let o = |r: f64, z: f64| -> Vec<D3> { disc(r, 44).into_iter().map(|q| [q[0], q[1], z]).collect() }; s.tube_of("Tube", &[o(g - 0.020, z), o(g - 0.020, z + up * 0.006), o(g - 0.045, z + up * 0.006), o(g - 0.045, z)]) }
            // What is in it: a crystal grown on a stem, and what bubbles up.
            for k in 0..7 { let a = k as f64 * 2.399; let l = if k == 0 { 0.62 } else { s.w.d.from(0.22, 0.44) }; let lean = if k == 0 { 0.04 } else { 0.42 }; let t = if k == 0 { 0.10 } else { s.w.d.from(0.040, 0.062) }; let b = [a.cos() * 0.04, a.sin() * 0.04, z0 + 0.05]; let e = [b[0] + l * lean * a.cos(), b[1] + l * lean * a.sin(), b[2] + l]; let m = |u: f64| -> D3 { std::array::from_fn(|q| b[q] + (e[q] - b[q]) * u) }; s.taper("Crystal", &[b, m(0.4), m(0.78), e], &|u| t * if u < 0.78 { 0.72 + 0.36 * u } else { (1. - (u - 0.78) / 0.22).max(0.03) }, 6) }
            for _ in 0..26 { let (a, q) = (s.w.d.from(0., TAU), g * 0.86 * s.w.d.next().sqrt()); let z = s.w.d.from(z0 + 0.10, z0 + (z1 - z0) * 0.86); let r = s.w.d.from(0.003, 0.010); s.on(at([q * a.cos(), q * a.sin(), z]), |s| s.turned("Bubble", &[[0., -r], [r * 0.7, -r * 0.7], [r, 0.], [r * 0.7, r * 0.7], [0., r]], 10)) }
            s.plate("Lacquer", &o(r), z1, z1 + 0.05, 0.010, 0.010);
            s.plate("Panel", &o(r * 0.93), z1 + 0.05, h - 0.05, 0.004, 0.004);
            s.plate("Dark", &o(r * 0.80), h - 0.05, h, 0.006, 0.);
            // Hoses from low on its foot to its cap: out of a coupling, up, and into another.
            for a in [45f64, 135., 225.] {
                s.on(turned([0.; 3], [0., 0., a]), |s| {
                    let (e, q, lo, hi) = (r * 0.93, 0.095, 0.28, h - 0.20);
                    let mut line: Vec<D3> = vec![[e + 0.02, 0., lo]];
                    line.extend((1..=6).map(|i| { let g = TAU / 4. * i as f64 / 6.; [e + 0.035 + q * g.sin(), 0., lo + q * (1. - g.cos())] }));
                    line.extend((1..6).map(|i| [e + 0.035 + q + 0.012 * (TAU / 2. * i as f64 / 6.).sin(), 0.012 * (TAU * i as f64 / 6.).sin(), lo + q + (hi - lo - 2. * q) * i as f64 / 6.]));
                    line.extend((0..=6).map(|i| { let g = TAU / 4. * i as f64 / 6.; [e + 0.035 + q * g.cos(), 0., hi - q + q * g.sin()] }));
                    line.push([e + 0.02, 0., hi]);
                    s.bar("Rubber", &line, 0.020, 16);
                    for z in [lo, hi] { s.on(turned([e - 0.004, 0., z], [0., 90., 0.]), |s| { s.turned("Steel", &[[0.046, 0.], [0.046, 0.010], [0.034, 0.012], [0.034, 0.030], [0.031, 0.032], [0.031, 0.050], [0.026, 0.056]], 26); s.turned("Dark", &[[0.0345, 0.0155], [0.0365, 0.017], [0.0365, 0.026], [0.0345, 0.0275]], 26) }) }
                    // Clips hold it to the rings of the glass.
                    for z in [0.62, h - 0.52] { let x = e + 0.035 + q; s.on(at([x + 0.006, 0., z]), |s| s.turned("Steel", &[[0.0235, -0.014], [0.0245, -0.012], [0.0245, 0.012], [0.0235, 0.014]], 20)); s.board("Steel", [g + 0.030, -0.010, z - 0.006], [x - 0.016, 0.010, z + 0.006]) }
                });
            }
            // Its light falls from its foot and its cap, where the glass does not mirror it.
            for z in [0.20, h - 0.06] { s.shines([0., -r - 0.30, z], 15., false) }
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
                    s.front("Terminal", [-mw / 2. + 0.045, 0.065], [mw / 2. - 0.045, mh - 0.040], -0.143, 0.01, 0.03, 0.003);
                    // What it says, in lines of light.
                    let (sw, sh) = (mw - 0.09, mh - 0.105);
                    let tall = (sh * 0.88 / 13.0).min(sw * 0.90 / 11.4);
                    super::scene::typed(s, "Phosphor", &["STATION 12", "", "POWER   64", "WATER   31", "DOOR 4  SHUT", "", "WAIT "], [-sw * 0.44, mh - 0.040 - sh * 0.07 - tall], -0.1436, tall);
                    s.front("Dark", [mw / 2. - 0.085, 0.022], [mw / 2. - 0.045, 0.036], -0.143, 0.01, 0.003, 0.001);
                });
            } else {
                s.soft_box(if st == "scifi" { "Dark" } else { "Steel" }, [-0.12, -0.02, 0.], [0.12, 0.16, 0.012], 0.02, 0.003);
                s.limb(if st == "scifi" { "Dark" } else { "Steel" }, &[[0., 0.10, 0.01], [0., 0.095, h * 0.35], [0., 0.045, h * 0.62]], &[[0.05, 0.014]; 3], 0.6, [0., 1., 0.]);
                s.front("Dark", [-mw / 2., z], [mw / 2., h], 0., 0.022, 0.008, 0.003);
                s.front("Dark", [-mw * 0.25, z + mh * 0.2], [mw * 0.25, z + mh * 0.75], 0.018, 0.026, 0.03, 0.008);
                s.front("Screen", [-mw / 2. + 0.009, z + 0.014], [mw / 2. - 0.009, h - 0.009], -0.0006, 0.002, 0.003, 0.);
            }
            // Its cables go off over the back; one comes round to the keys.
            s.bar("Rubber", &[[0.06, 0.15, 0.05], [0.07, 0.20, 0.012], [0.10, 0.23, 0.0045], [0.16, d / 2. + 0.02, 0.0045]], 0.0036, 8);
            {
                // Slack, with a loop in it, and coiled where it leaves the keys.
                let way = crate::model::curve::spline(&[[-0.19, -d / 2. + 0.115, 0.009], [-0.215, -d / 2. + 0.150, 0.0045], [-0.262, -0.045, 0.0038], [-0.250, 0.030, 0.0038], [-0.200, 0.040, 0.0038], [-0.196, -0.004, 0.0072], [-0.238, 0.000, 0.0075], [-0.246, 0.085, 0.0038], [-0.180, 0.150, 0.0038], [-0.090, 0.165, 0.008]], false, 10);
                s.bar("Rubber", &way, 0.0030, 8);
                s.on(turned([-0.188, -d / 2. + 0.110, 0.0085], [-90., 0., 32.]), |s| s.turned("Rubber", &[[0.0062, 0.], [0.0062, 0.010], [0.0040, 0.024], [0.0032, 0.030]], 12));
            }
            let k0 = if st == "worn" { "Beige" } else { "Dark" };
            let y = -d / 2. + 0.02;
            s.soft_box(k0, [-0.222, y - 0.058, 0.], [0.222, y + 0.100, 0.016], 0.010, 0.005);
            s.soft_box("Dark", [-0.209, y - 0.045, 0.0150], [0.209, y + 0.086, 0.0163], 0.004, 0.);
            if s.level() == 0 { for j in 0..5 { for i in 0..14 { if j == 0 && (4..=9).contains(&i) { if i == 4 { s.soft_box("Keys", [-0.083, y - 0.040, 0.015], [0.082, y - 0.0205, 0.0245], 0.003, 0.0022) } continue } let x = -0.202 + 0.0290 * i as f64; let q = y - 0.040 + 0.0250 * j as f64; let u = 0.0245 + 0.0012 * j as f64; s.soft_box(if st == "worn" && ((j == 4 && i % 4 == 0) || (j == 0 && i > 11)) { "Tin" } else { "Keys" }, [x + 0.0012, q, 0.015], [x + 0.0222, q + 0.0195, u], 0.003, 0.0022) } } }
            s.on(turned([0.30, y + 0.01, 0.], [0., 0., -8.]), |s| s.pad(k0, [-0.030, -0.052, 0.], [0.030, 0.052, 0.030], &super::shop::Pad { r: 0.014, crown: 0.006, bulge: 0.002, folds: 0., ..Default::default() }));
        }
        _ => {
            // Straw thrown down in armfuls: in each most stalks lie one way, the rest is kicked about.
            let n = ((w * d * 420.) as usize).min(1500) >> s.level().min(3);
            let lots = ((w * d * 2.6).round() as usize).clamp(3, 14);
            let heaps: Vec<[f64; 4]> = (0..lots).map(|_| { let (a, q) = (s.w.d.from(0., TAU), s.w.d.next().sqrt() * 0.82); [w / 2. * q * a.cos(), d / 2. * q * a.sin(), s.w.d.from(0., TAU), s.w.d.from(0.12, 0.26)] }).collect();
            for k in 0..n {
                let g = heaps[k % lots];
                let loose = k % 5 == 0;
                let (a, q) = (s.w.d.from(0., TAU), if loose { s.w.d.next().sqrt() * 2.6 } else { s.w.d.next().powf(0.75) });
                let c = [(g[0] + g[3] * q * a.cos()).clamp(-w / 2., w / 2.), (g[1] + g[3] * q * a.sin()).clamp(-d / 2., d / 2.)];
                let z = 0.003 + if loose { 0. } else { (1. - q * q).max(0.) * s.w.d.from(0., h * 1.3) };
                let (b, l, up) = (g[2] + if loose { s.w.d.from(0., TAU) } else { s.w.d.from(-0.75, 0.75) }, s.w.d.from(0.05, 0.17), if loose { 0. } else { s.w.d.from(-0.20, 0.20) });
                let (e, bow, r) = ([l * b.cos(), l * b.sin()], s.w.d.from(-0.16, 0.16), s.w.d.from(0.0013, 0.0024));
                s.bar(if k % 3 == 0 { "Straw2" } else { "Straw" }, &[[c[0] - e[0], c[1] - e[1], (z - up * l).max(0.002)], [c[0] + e[1] * bow, c[1] - e[0] * bow, z + 0.004], [c[0] + e[0], c[1] + e[1], (z + up * l).max(0.002)]], r, 4);
            }
        }
    }
}
