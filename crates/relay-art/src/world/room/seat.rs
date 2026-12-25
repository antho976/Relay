//! What one sits on: chairs, armchairs, stools, benches and sofas. All face -y and stand on z = 0 about x = 0.

use super::case::{livery, printed};
use super::shop::{about, at, cut8, disc, rr, turned, Mover, Pad, Shop};
use super::Piece;
use crate::world::kit::Cut;
use relay_mesh::math::D3;
use std::f64::consts::{PI, TAU};

pub const KINDS: [&str; 6] = ["chair", "armchair", "stool", "bench", "office", "sofa"];

pub fn usual(kind: &str, style: &str) -> D3 {
    match (kind, style) {
        ("chair", "medieval") => [0.48, 0.46, 1.06],
        ("chair", "scifi") => [0.56, 0.56, 0.98],
        ("chair", _) => [0.50, 0.53, 0.84],
        ("armchair", "medieval") => [0.68, 0.60, 1.28],
        ("armchair", "modern") => [0.78, 0.82, 0.80],
        ("armchair", _) => [0.86, 0.88, 0.96],
        ("stool", "medieval") => [0.36, 0.36, 0.46],
        ("stool", _) => [0.40, 0.40, 0.68],
        ("bench", "medieval") => [1.60, 0.32, 0.46],
        ("bench", _) => [1.40, 0.42, 0.46],
        ("office", _) => [0.66, 0.66, 1.10],
        ("sofa", "medieval") => [1.70, 0.62, 1.12],
        _ => [2.10, 0.92, 0.80],
    }
}

/// A leg turned from square stock: blocks where rails go in, beads and a vase between them.
pub fn turned_leg(s: &mut Shop, mat: &'static str, p: [f64; 2], z0: f64, z1: f64, w: f64) {
    let h = z1 - z0;
    let c = Cut { bevel: w * 0.07, ..s.cut };
    let (low, high) = (h * 0.22, h * 0.24);
    let r = w / 2.;
    s.block(mat, [p[0] - r, p[1] - r, z0 + h * 0.06], [p[0] + r, p[1] + r, z0 + low], &c);
    s.block(mat, [p[0] - r, p[1] - r, z1 - high], [p[0] + r, p[1] + r, z1], &c);
    s.on(at([p[0], p[1], 0.]), |s| {
        s.turned(mat, &[[r * 0.72, z0], [r * 0.95, z0 + h * 0.015], [r * 1.02, z0 + h * 0.035], [r * 0.8, z0 + h * 0.055], [r * 0.7, z0 + h * 0.063]], 20);
        let (a, l) = (z0 + low - 0.004, h - low - high + 0.008);
        let f = |t: f64, k: f64| [r * k, a + l * t];
        s.turned(mat, &[f(0., 0.86), f(0.03, 0.98), f(0.06, 0.98), f(0.085, 0.74), f(0.11, 0.70), f(0.14, 0.90), f(0.17, 0.96), f(0.20, 0.90), f(0.23, 0.62), f(0.30, 0.66), f(0.45, 0.84), f(0.58, 0.96), f(0.68, 0.94), f(0.76, 0.76), f(0.80, 0.62), f(0.83, 0.62), f(0.86, 0.90), f(0.89, 0.98), f(0.92, 0.90), f(0.95, 0.72), f(0.97, 0.92), f(1., 0.92)], 24);
    });
}

/// A rail let into two posts, with the pegs that hold it.
fn rail(s: &mut Shop, mat: &'static str, lo: D3, hi: D3, along: usize, face: D3) {
    s.board(mat, lo, hi);
    if face == [0.; 3] { return }
    let mid = |k: usize| (lo[k] + hi[k]) / 2.;
    for e in [lo[along] - 0.022, hi[along] + 0.022] {
        for dz in [-0.22, 0.22] {
            let mut p = [mid(0), mid(1), mid(2) + dz * (hi[2] - lo[2])];
            p[along] = e;
            for k in 0..3 { if face[k] != 0. { p[k] = if face[k] > 0. { hi[k] } else { lo[k] } + face[k] * 0.0095 } }
            s.stud("Trim", p, face, 0.0052, 0.0022);
        }
    }
}

/// A board standing over x with an edge cut to a line: `edge(t)` is how high its upper or lower side is.
#[allow(clippy::too_many_arguments)]
pub fn shaped(s: &mut Shop, mat: &'static str, x0: f64, x1: f64, y: f64, t: f64, low: &dyn Fn(f64) -> f64, high: &dyn Fn(f64) -> f64) {
    let n = s.seg(24).max(8);
    let mut o: Vec<[f64; 2]> = (0..=n).map(|i| { let q = i as f64 / n as f64; [x0 + (x1 - x0) * q, low(q)] }).collect();
    o.extend((0..=n).rev().map(|i| { let q = i as f64 / n as f64; [x0 + (x1 - x0) * q, high(q)] }));
    s.on(turned([0., y, 0.], [90., 0., 0.]), |s| s.plate(mat, &o, -t, 0., 0.003, 0.003));
}

pub fn seat(s: &mut Shop, p: &Piece) {
    match (p.kind.as_str(), p.style.as_str()) {
        ("sofa", "medieval") => settle(s, p),
        ("sofa", "modern") => sofa_modern(s, p),
        ("sofa", "worn") => sofa_rolled(s, p),
        ("sofa", _) => sofa_scifi(s, p),
        ("bench", "medieval") => bench_plank(s, p),
        ("bench", "modern") => bench_modern(s, p),
        ("bench", "worn") => bench_worn(s, p),
        ("bench", _) => bench_scifi(s, p),
        ("stool", "medieval") => stool_three(s, p),
        ("stool", "scifi") => stool_scifi(s, p),
        ("stool", st) => stool_bar(s, p, st == "worn"),
        ("office", "medieval") => chair_medieval(s, p, true),
        ("office", st) => office(s, p, st),
        ("armchair", "medieval") => throne(s, p),
        ("armchair", "modern") => lounge(s, p),
        ("armchair", "worn") => sofa_rolled(s, p),
        ("armchair", _) => sofa_scifi(s, p),
        (_, "medieval") => chair_medieval(s, p, false),
        (_, "modern") => chair_modern(s, p),
        (_, "worn") => chair_worn(s, p),
        _ => chair_scifi(s, p),
    }
}

fn chair_medieval(s: &mut Shop, p: &Piece, arms: bool) {
    let [w, d, h] = p.size;
    let (x, y, sz) = (w / 2. - 0.024, d / 2. - 0.024, 0.45);
    let l = 0.048;
    for sx in [-1., 1.] { turned_leg(s, "Wood", [sx * x, -y], 0., sz - 0.022 + if arms { 0.24 } else { 0. }, l) }
    // The posts behind go up into the back and lean with it.
    for sx in [-1., 1.] {
        s.limb("Wood", &[[sx * x, y, 0.], [sx * x, y, sz * 0.55], [sx * x, y + 0.001, sz], [sx * x, y + 0.012, sz + 0.2], [sx * x, y + 0.055, h - 0.05]], &[[l, l], [l, l], [l, l], [l * 0.96, l * 0.94], [l * 0.88, l * 0.82]], 0.16, [0., 1., 0.]);
        s.on(at([sx * x, y + 0.0555, h - 0.052]), |s| s.turned("Wood", &[[0.017, 0.], [0.013, 0.008], [0.021, 0.016], [0.023, 0.026], [0.018, 0.037], [0.008, 0.044], [0.009, 0.049], [0., 0.055]], 18));
    }
    let i = x - l / 2. + 0.001;
    let iy = y - l / 2. + 0.001;
    // Aprons cut to an arch, and rails low down.
    shaped(s, "Wood", -i, i, -y - 0.012, 0.024, &|t| sz - 0.10 + 0.038 * (PI * t).sin().powf(0.6), &|_| sz - 0.022);
    for sx in [-1., 1.] {
        s.board("Wood", [sx * x - 0.011, -iy, sz - 0.085], [sx * x + 0.011, iy, sz - 0.022]);
        rail(s, "Wood", [sx * x - 0.012, -iy, 0.10], [sx * x + 0.012, iy, 0.138], 1, [sx, 0., 0.]);
    }
    s.board("Wood", [-i, y - 0.011, sz - 0.085], [i, y + 0.011, sz - 0.022]);
    rail(s, "Wood", [-x + 0.010, -0.012, 0.104], [x - 0.010, 0.012, 0.134], 0, [0., 0., 0.]);
    s.boards("Wood", [-w / 2. - 0.008, -d / 2. - 0.012, sz - 0.022], [w / 2. + 0.008, d / 2. - l - 0.002, sz + 0.004], 1, 3, 0.0025, 0.002);
    s.board("Wood", [-i, d / 2. - l, sz - 0.022], [i, d / 2. - 0.006, sz + 0.003]);
    // Its back: a crest cut to a bow, a rail, and turned spindles between.
    let lean = |z: f64| y + 0.055 * ((z - sz) / (h - 0.05 - sz)).clamp(0., 1.).powf(1.4);
    let (zr, zc) = (sz + 0.13, h - 0.19);
    s.on(at([0., lean(zr), 0.]), |s| s.board("Wood", [-i, -0.011, zr - 0.022], [i, 0.011, zr + 0.022]));
    s.on(at([0., lean(zc + 0.05), 0.]), |s| {
        shaped(s, "Wood", -i, i, -0.012, 0.024, &|t| zc + 0.012 * (TAU * t).cos(), &|t| zc + 0.078 + 0.040 * (PI * t).sin().powi(2) - 0.012 * (2. * PI * t).cos().powi(2));
    });
    let n = if p.n > 0 { p.n as usize } else { 5 };
    for k in 0..n {
        let u = -i + 2. * i * (k as f64 + 0.5) / n as f64;
        let a = [u, lean(zr), zr + 0.018];
        let b = [u, lean(zc + 0.02), zc + 0.012];
        s.taper("Wood", &(0..=14).map(|j| { let t = j as f64 / 14.; std::array::from_fn(|c| a[c] + (b[c] - a[c]) * t) }).collect::<Vec<D3>>(), &|t| { let q = (PI * t).sin(); 0.0075 + 0.0045 * q * q - if (0.44..0.56).contains(&t) { -0.0022 } else { 0. } }, 12);
    }
    if arms {
        for sx in [-1., 1.] {
            // Arms with a dip for the elbow, wide at the hand and rolled over.
            s.limb("Wood", &[[sx * x, y + 0.03, sz + 0.240], [sx * (x + 0.008), y * 0.35, sz + 0.224], [sx * (x + 0.010), -y * 0.45, sz + 0.226], [sx * (x + 0.006), -y - 0.030, sz + 0.238], [sx * (x + 0.004), -y - 0.072, sz + 0.224]], &[[0.036, 0.026], [0.046, 0.026], [0.054, 0.027], [0.066, 0.031], [0.062, 0.032]], 0.55, [0., 0., 1.]);
            s.on(turned([sx * (x + 0.004), -y - 0.070, sz + 0.216], [0., 90., 0.]), |s| s.turned("Wood", &[[0.012, -0.034], [0.020, -0.032], [0.0225, -0.028], [0.0225, 0.028], [0.020, 0.032], [0.012, 0.034]], 24));
        }
    }
}

/// A high seat of oak panels with a leather cushion: a lord's.
fn throne(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (l, sz) = (0.062, 0.44);
    let (x, y) = (w / 2. - l / 2., d / 2. - l / 2.);
    for sx in [-1., 1.] {
        turned_leg(s, "Wood", [sx * x, -y], 0., sz + 0.24, l);
        s.block("Wood", [sx * x - l / 2., y - l / 2., 0.], [sx * x + l / 2., y + l / 2., h - 0.09], &Cut { bevel: 0.005, ..s.cut });
        s.on(at([sx * x, y, h - 0.092]), |s| s.turned("Wood", &[[0.026, 0.], [0.030, 0.008], [0.020, 0.016], [0.019, 0.021], [0.031, 0.034], [0.034, 0.047], [0.028, 0.062], [0.013, 0.074], [0.014, 0.080], [0., 0.090]], 24));
        // Arms that end in a scroll.
        s.limb("Wood", &[[sx * x, y - l * 0.4, sz + 0.262], [sx * x, 0.02, sz + 0.262], [sx * x, -y - 0.03, sz + 0.250], [sx * x, -y - 0.085, sz + 0.236]], &[[0.058, 0.032], [0.066, 0.032], [0.076, 0.036], [0.072, 0.040]], 0.55, [0., 0., 1.]);
        s.on(turned([sx * x, -y - 0.082, sz + 0.222], [0., 90., 0.]), |s| s.turned("Wood", &[[0.015, -0.040], [0.024, -0.038], [0.028, -0.034], [0.028, 0.034], [0.024, 0.038], [0.015, 0.040]], 22));
        // Its sides, a panel in a frame.
        s.board("Wood", [sx * x - 0.013, -y + l / 2. - 0.001, sz - 0.115], [sx * x + 0.013, y - l / 2. + 0.001, sz - 0.03]);
        s.board("Wood", [sx * x - 0.014, -y + l / 2. - 0.001, 0.09], [sx * x + 0.014, y - l / 2. + 0.001, 0.135]);
        for k in 0..3 { let v = -y + l + (2. * y - 2. * l) * (k as f64 + 0.5) / 3.; s.taper("Wood", &(0..=10).map(|j| [sx * x, v, sz + 0.24 * j as f64 / 10.]).collect::<Vec<D3>>(), &|t| 0.009 + 0.006 * (PI * t).sin().powi(2), 12) }
    }
    let i = x - l / 2. + 0.001;
    shaped(s, "Wood", -i, i, -y - 0.013, 0.026, &|t| sz - 0.13 + 0.05 * (1. - (2. * t - 1.).abs().powf(3.)) - 0.022 * (1. - ((2. * t - 1.) * 5.).powi(2)).max(0.), &|_| sz - 0.03);
    rail(s, "Wood", [-i, -y - 0.015, 0.09], [i, -y + 0.015, 0.135], 0, [0., -1., 0.]);
    s.board("Wood", [-i, y - 0.014, 0.09], [i, y + 0.014, 0.135]);
    s.boards("Wood", [-i - l * 0.4, -d / 2. - 0.015, sz - 0.03], [i + l * 0.4, y - l / 2., sz - 0.006], 1, 3, 0.002, 0.);
    // The back: three panels in rails, and a crest.
    let (b0, b1) = (sz + 0.05, h - 0.20);
    s.board("Wood", [-i, y - 0.016, sz - 0.03], [i, y + 0.016, b0]);
    s.board("Wood", [-i, y - 0.016, b1], [i, y + 0.016, b1 + 0.055]);
    shaped(s, "Wood", -i, i, y - 0.017, 0.034, &|_| b1 + 0.053, &|t| { let q = (2. * t - 1.).abs(); b1 + 0.075 + 0.085 * (1. - q.powf(1.6)) + 0.018 * (q * PI * 3.).cos() * (1. - q) });
    let n = 2;
    for k in 0..=n { if k == 0 || k == n { continue } let u = -i + 2. * i * k as f64 / n as f64; s.board("Wood", [u - 0.022, y - 0.015, b0], [u + 0.022, y + 0.015, b1]) }
    for k in 0..n {
        let (a, b) = (-i + 2. * i * k as f64 / n as f64 + if k > 0 { 0.022 } else { 0. }, -i + 2. * i * (k + 1) as f64 / n as f64 - if k + 1 < n { 0.022 } else { 0. });
        fielded(s, "Wood", [a, b0], [b, b1], y - 0.008, 0.012);
        // A rose cut in each.
        let m = [(a + b) / 2., b0 + (b1 - b0) * 0.60];
        let q = (b - a) * 0.24;
        s.on(turned([m[0], y - 0.0190, m[1]], [90., 0., 0.]), |s| {
            s.turned("Wood", &[[q, -0.001], [q, 0.004], [q * 0.94, 0.007], [q * 0.86, 0.006], [q * 0.82, 0.002], [q * 0.80, -0.001]], 32);
            for i in 0..8 { let a = TAU * i as f64 / 8.; let (c, d) = (a.cos(), a.sin()); s.limb("Wood", &[[c * q * 0.16, d * q * 0.16, 0.001], [c * q * 0.48, d * q * 0.48, 0.0035], [c * q * 0.76, d * q * 0.76, 0.0005]], &[[q * 0.10, 0.004], [q * 0.32, 0.007], [q * 0.12, 0.004]], 0.95, [0., 0., 1.]) }
            s.turned("Wood", &[[q * 0.19, 0.001], [q * 0.18, 0.006], [q * 0.10, 0.009], [0., 0.0095]], 18);
        });
    }
    let c = Pad { r: 0.022, crown: 0.028, bulge: 0.006, folds: 0.003, sag: 0.006, ..Pad::default() };
    s.pad("Leather", [-i + 0.004, -y - 0.012, sz - 0.008], [i - 0.004, y - l / 2. - 0.006, sz + 0.048], &c);
    s.studs("Brass", &[[-i + 0.012, -y - 0.0135, sz + 0.004], [i - 0.012, -y - 0.0135, sz + 0.004]], 0.026, [0., -1., 0.], 0.0065);
}

/// A panel raised in its middle, its sides cut down thin where they go into the frame.
pub fn fielded(s: &mut Shop, mat: &'static str, lo: [f64; 2], hi: [f64; 2], y: f64, t: f64) {
    let e = ((hi[0] - lo[0]).min(hi[1] - lo[1]) * 0.16).min(0.045);
    if s.level() > 1 || e < 0.004 { s.board(mat, [lo[0], y, lo[1]], [hi[0], y + t, hi[1]]); return }
    let at = |by: f64, y: f64| -> Vec<D3> { vec![[lo[0] + by, y, lo[1] + by], [hi[0] - by, y, lo[1] + by], [hi[0] - by, y, hi[1] - by], [lo[0] + by, y, hi[1] - by]] };
    if s.level() > 0 { s.shell(mat, &[at(0., y + t), at(0., y), at(e, y - t * 0.55), at(e + 0.0025, y - t * 0.95), at(e + 0.006, y - t * 0.95)]); return }
    // A bead along the frame, a step down, then the field that rises to its edge.
    let b = e * 0.24;
    s.shell(mat, &[at(0., y + t), at(0., y - t * 0.55), at(b * 0.45, y - t * 0.62), at(b, y - t * 0.20), at(b + 0.0008, y + t * 0.45), at(b + e, y - t * 0.15), at(b + e + 0.0010, y - t * 0.85), at(b + e + 0.006, y - t * 0.95)]);
}

fn settle(s: &mut Shop, p: &Piece) {
    // A bench with a chest under its seat and a panelled back.
    let [w, d, h] = p.size;
    let (l, sz) = (0.065, 0.45);
    let (x, y) = (w / 2. - l / 2., d / 2. - l / 2.);
    let post = Cut { bevel: 0.006, ..s.cut };
    for sx in [-1., 1.] {
        s.block("Wood", [sx * x - l / 2., -y - l / 2., 0.], [sx * x + l / 2., -y + l / 2., sz + 0.23], &post);
        s.block("Wood", [sx * x - l / 2., y - l / 2., 0.], [sx * x + l / 2., y + l / 2., h], &post);
        s.on(at([sx * x, y, h - 0.002]), |s| s.turned("Wood", &[[0.030, 0.], [0.033, 0.010], [0.021, 0.018], [0.033, 0.040], [0.027, 0.060], [0., 0.078]], 22));
        s.limb("Wood", &[[sx * x, y - l * 0.4, sz + 0.246], [sx * x, 0., sz + 0.246], [sx * x, -y - 0.05, sz + 0.240]], &[[0.066, 0.036], [0.074, 0.036], [0.082, 0.040]], 0.5, [0., 0., 1.]);
        for (z0, z1) in [(0.07, 0.14), (sz - 0.07, sz - 0.005)] { s.board("Wood", [sx * x - 0.015, -y + l / 2. - 0.001, z0], [sx * x + 0.015, y - l / 2. + 0.001, z1]) }
        s.board("Wood", [sx * x - 0.006, -y + l / 2., 0.13], [sx * x + 0.006, y - l / 2., sz - 0.06]);
        for k in 0..4 { let v = -y + l * 0.8 + (2. * y - 1.6 * l) * (k as f64 + 0.5) / 4.; s.taper("Wood", &(0..=10).map(|j| [sx * x, v, sz - 0.01 + 0.245 * j as f64 / 10.]).collect::<Vec<D3>>(), &|t| 0.008 + 0.006 * (PI * t).sin().powi(2), 12) }
    }
    let i = x - l / 2. + 0.001;
    let n = 4;
    for (yy, z0, z1, thick) in [(-y - 0.012, 0.07, sz - 0.0042, 0.030), (y - 0.015, sz + 0.03, h - 0.10, 0.030)] {
        s.board("Wood", [-i, yy, z0], [i, yy + thick, z0 + 0.065]);
        s.board("Wood", [-i, yy, z1 - 0.065], [i, yy + thick, z1]);
        for k in 0..=n { let u = -i + 2. * i * k as f64 / n as f64; if k > 0 && k < n { s.board("Wood", [u - 0.026, yy + 0.001, z0 + 0.064], [u + 0.026, yy + thick - 0.001, z1 - 0.064]) } }
        for k in 0..n { let (a, b) = (-i + 2. * i * k as f64 / n as f64, -i + 2. * i * (k + 1) as f64 / n as f64); fielded(s, "Wood", [a + if k > 0 { 0.026 } else { 0. }, z0 + 0.064], [b - if k + 1 < n { 0.026 } else { 0. }, z1 - 0.064], yy + 0.011, 0.010) }
    }
    shaped(s, "Wood", -i, i, y - 0.017, 0.034, &|_| h - 0.102, &|t| h - 0.062 + 0.05 * (1. - (2. * t - 1.).powi(2)) + 0.010 * (t * PI * 9.).cos());
    // The seat is the chest's lid.
    let m = Mover { name: "Seat".into(), at: [0., y - l / 2. - 0.01, sz], axis: [-1., 0., 0.], slides: false, most: 72. };
    s.moves(m, |s| s.boards("Wood", [-i, -d / 2. - 0.022, sz - 0.004], [i, y - l / 2. - 0.012, sz + 0.022], 1, 2, 0.002, 0.));
    let pad = Pad { r: 0.026, crown: 0.018, bulge: 0.008, folds: 0.005, tufts: vec![[-0.42, -0.08], [0.0, 0.06], [0.42, -0.07], [-0.21, 0.07], [0.21, -0.08]].into_iter().map(|t| [t[0] * w / 1.7, t[1]]).collect(), deep: 0.016, ..Pad::default() };
    s.pad("Cloth", [-i + 0.01, -d / 2. - 0.004, sz + 0.020], [i - 0.01, y - l / 2. - 0.02, sz + 0.092], &Pad { r: 0.026, crown: 0.020, bulge: 0.008, folds: 0.0050, sag: 0.016, pipe: Some("Cloth"), ..pad.clone() });
}

fn bench_plank(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let t = 0.048;
    s.block("Wood", [-w / 2., -d / 2., h - t], [w / 2., d / 2., h], &Cut { bevel: 0.007, rough: 0.003, bulge: 0., grain: 0, knock: 0.25 });
    // Two slabs for legs, cut to feet, and a rail through them wedged outside.
    for sx in [-1., 1.] {
        let x = sx * (w / 2. - 0.20);
        let n = 9;
        let half = d / 2. - 0.018;
        let mut o: Vec<[f64; 2]> = vec![[-half, 0.], [-half * 0.42, 0.]];
        o.extend((1..n).map(|i| { let a = PI * i as f64 / n as f64; [-half * 0.42 * a.cos(), 0.085 * a.sin()] }));
        o.extend([[half * 0.42, 0.], [half, 0.], [half * 0.80, h * 0.34], [half * 0.74, h * 0.55], [half * 0.92, h - t], [-half * 0.92, h - t], [-half * 0.74, h * 0.55], [-half * 0.80, h * 0.34]]);
        s.on(turned([x - 0.023, 0., 0.], [90., 0., 90.]), |s| s.plate("Wood", &o, 0., 0.046, 0.004, 0.004));
        s.block("Trim", [x + sx * 0.030 - 0.008, -0.012, h * 0.40 - 0.035], [x + sx * 0.030 + 0.008, 0.012, h * 0.40 + 0.075], &Cut { bevel: 0.002, ..s.cut });
        for sy in [-1., 1.] { s.stud("Trim", [x, sy * d * 0.24, h], [0., 0., 1.], 0.011, 0.003) }
    }
    s.board("Wood", [-w / 2. + 0.135, -0.017, h * 0.40 - 0.033], [w / 2. - 0.135, 0.017, h * 0.40 + 0.033]);
}

fn stool_three(s: &mut Shop, p: &Piece) {
    let [w, _, h] = p.size;
    let r = w / 2.;
    s.turned("Wood", &[[r * 0.90, h - 0.052], [r * 0.97, h - 0.046], [r, h - 0.034], [r, h - 0.012], [r * 0.975, h - 0.004], [r * 0.93, h], [r * 0.6, h - 0.006], [r * 0.3, h - 0.0095], [0., h - 0.010]], 40);
    for k in 0..3 {
        let a = TAU * k as f64 / 3. - PI / 2. + 0.2;
        let (c, q) = (a.cos(), a.sin());
        let top = [c * r * 0.56, q * r * 0.56, h - 0.03];
        let foot = [c * r * 1.06, q * r * 1.06, 0.0];
        let on = |t: f64| -> D3 { std::array::from_fn(|k| foot[k] + (top[k] - foot[k]) * t) };
        s.taper("Wood", &(0..=12).map(|j| on(j as f64 / 12.)).collect::<Vec<_>>(), &|t| 0.0165 + 0.0045 * (PI * t).sin(), 14);
        let b = TAU * (k + 1) as f64 / 3. - PI / 2. + 0.2;
        let e = |a: f64, z: f64| -> D3 { let t = z / (h - 0.03); let f = r * (1.06 - 0.5 * t); [a.cos() * f, a.sin() * f, z] };
        s.taper("Wood", &[e(a, 0.14 + 0.02 * k as f64), std::array::from_fn(|i| (e(a, 0.14 + 0.02 * k as f64)[i] + e(b, 0.14 + 0.02 * k as f64)[i]) / 2.), e(b, 0.14 + 0.02 * k as f64)], &|t| 0.0085 + 0.0035 * (PI * t).sin(), 10);
        // The end of its tenon, wedged, seen in the seat.
        s.stud("Trim", [c * r * 0.52, q * r * 0.52, h - 0.0085], [0., 0., 1.], 0.013, 0.0022);
    }
}

fn chair_modern(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let sz = 0.44;
    let (x, y) = (w / 2. - 0.03, d / 2. - 0.05);
    for sx in [-1., 1.] {
        s.limb("Wood", &[[sx * (x + 0.012), -y - 0.02, 0.], [sx * x, -y, sz * 0.6], [sx * (x - 0.012), -y + 0.012, sz - 0.012]], &[[0.020, 0.020], [0.031, 0.031], [0.036, 0.036]], 1., [0., 1., 0.]);
        // A leg behind that sweeps up into the back.
        s.limb("Wood", &[[sx * (x - 0.006), y + 0.055, 0.], [sx * (x - 0.03), y + 0.012, sz * 0.62], [sx * (x - 0.036), y + 0.004, sz], [sx * (x - 0.018), y + 0.035, sz + 0.2], [sx * (x + 0.004), y + 0.062, h - 0.055]], &[[0.020, 0.022], [0.032, 0.036], [0.034, 0.042], [0.027, 0.030], [0.020, 0.022]], 1., [0., 1., 0.]);
        s.limb("Wood", &[[sx * (x - 0.012), -y + 0.02, sz - 0.052], [sx * (x - 0.034), y - 0.006, sz - 0.052]], &[[0.020, 0.044], [0.020, 0.044]], 0.5, [0., 0., 1.]);
    }
    for (yy, xx) in [(-y + 0.012, x - 0.014), (y - 0.004, x - 0.038)] { s.limb("Wood", &[[-xx, yy, sz - 0.052], [xx, yy, sz - 0.052]], &[[0.020, 0.044], [0.020, 0.044]], 0.5, [0., 0., 1.]) }
    // The crest is one bent piece, tall in its middle, that holds the back.
    let z = h - 0.075;
    s.limb("Wood", &[[-x - 0.022, y - 0.015, z + 0.01], [-x * 0.72, y + 0.062, z], [0., y + 0.098, z - 0.005], [x * 0.72, y + 0.062, z], [x + 0.022, y - 0.015, z + 0.01]], &[[0.026, 0.020], [0.030, 0.078], [0.022, 0.118], [0.030, 0.078], [0.026, 0.020]], 0.85, [0., 0., 1.]);
    let o = rr(2. * x - 0.03, 2. * y + 0.008, 0.055, s.seg(8));
    s.plate("Wood", &o, sz - 0.032, sz - 0.018, 0.004, 0.004);
    s.pad("Cloth", [-x + 0.012, -y - 0.012, sz - 0.018], [x - 0.012, y - 0.004, sz + 0.036], &Pad { r: 0.022, crown: 0.022, bulge: 0.006, folds: 0.0030, sag: 0.016, pipe: Some("Cloth"), ..Pad::default() });
}

fn lounge(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let x = w / 2. - 0.022;
    let sz = 0.40;
    for sx in [-1., 1.] {
        s.limb("Wood", &[[sx * x, -d * 0.40, 0.], [sx * x, -d * 0.36, 0.3], [sx * x, -d * 0.345, 0.555]], &[[0.026, 0.026], [0.034, 0.042], [0.034, 0.050]], 0.9, [0., 1., 0.]);
        s.limb("Wood", &[[sx * x, d * 0.46, 0.], [sx * x, d * 0.36, 0.3], [sx * x, d * 0.32, 0.545]], &[[0.026, 0.026], [0.034, 0.044], [0.034, 0.050]], 0.9, [0., 1., 0.]);
        // Arms like oars, wide where a hand lies.
        s.limb("Wood", &[[sx * x, d * 0.36, 0.545], [sx * (x + 0.004), d * 0.06, 0.572], [sx * (x + 0.004), -d * 0.24, 0.582], [sx * x, -d * 0.45, 0.565]], &[[0.040, 0.028], [0.052, 0.026], [0.082, 0.024], [0.060, 0.020]], 0.95, [0., 0., 1.]);
        s.limb("Wood", &[[sx * x, -d * 0.36, 0.30], [sx * x, d * 0.36, 0.215]], &[[0.024, 0.052], [0.024, 0.052]], 0.6, [0., 0., 1.]);
        s.limb("Wood", &[[sx * (x - 0.05), d * 0.20, 0.235], [sx * (x - 0.05), d * 0.36, 0.52], [sx * (x - 0.05), d * 0.47, h - 0.02]], &[[0.026, 0.044], [0.026, 0.040], [0.022, 0.028]], 0.8, [0., 1., 0.]);
    }
    let i = x - 0.012;
    s.limb("Wood", &[[-i, -d * 0.35, 0.298], [i, -d * 0.35, 0.298]], &[[0.026, 0.056], [0.026, 0.056]], 0.6, [0., 0., 1.]);
    s.limb("Wood", &[[-i, d * 0.30, 0.228], [i, d * 0.30, 0.228]], &[[0.026, 0.050], [0.026, 0.050]], 0.6, [0., 0., 1.]);
    let back = |t: f64| -> D3 { [0., d * (0.24 + 0.215 * t), 0.30 + (h - 0.33) * t] };
    for k in 0..6 { let q = back(0.08 + 0.89 * k as f64 / 5.); s.limb("Wood", &[[-i + 0.04, q[1] + 0.014, q[2]], [0., q[1] + 0.034, q[2]], [i - 0.04, q[1] + 0.014, q[2]]], &[[0.012, 0.030]; 3], 0.6, [0., 0., 1.]) }
    let soft = Pad { r: 0.045, crown: 0.030, bulge: 0.012, folds: 0.004, sag: 0.016, pipe: Some("Cloth"), ..Pad::default() };
    let slope = -7.;
    s.on(turned([0., -0.055, sz - 0.018], [slope, 0., 0.]), |s| s.pad("Cloth", [-i + 0.02, -d * 0.36, -0.062], [i - 0.02, d * 0.34, 0.062], &Pad { fine: true, ..soft.clone() }));
    s.on(turned([0., d * 0.27, 0.62], [90. - 19., 0., 0.]), |s| s.pad("Cloth", [-i + 0.028, -(h - 0.40) * 0.55, -0.052], [i - 0.028, (h - 0.40) * 0.62, 0.052], &Pad { sag: 0.006, fine: true, ..soft }));
}

fn sofa_modern(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let n = if p.n > 0 { p.n as usize } else { ((w - 0.3) / 0.72).round().clamp(1., 5.) as usize };
    let arm = 0.13;
    let base = 0.17;
    for sx in [-1., 1.] { for sy in [-1., 1.] { s.limb("Wood", &[[sx * (w / 2. - 0.085), sy * (d / 2. - 0.085), 0.], [sx * (w / 2. - 0.11), sy * (d / 2. - 0.11), base + 0.01]], &[[0.022, 0.022], [0.040, 0.040]], 1., [0., 1., 0.]) } }
    s.soft_box("Wood", [-w / 2. + 0.05, -d / 2. + 0.05, base], [w / 2. - 0.05, d / 2. - 0.04, base + 0.035], 0.02, 0.006);
    // A frame in cloth, its arms and back slim boxes with soft edges.
    let f = Pad { r: 0.035, crown: 0.004, bulge: 0.005, folds: 0.0016, ..Pad::default() };
    s.pad("Cloth", [-w / 2. + 0.02, -d / 2. + 0.02, base + 0.03], [w / 2. - 0.02, d / 2. - 0.02, base + 0.13], &f);
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-w / 2., -w / 2. + arm) } else { (w / 2. - arm, w / 2.) }; s.pad("Cloth", [a, -d / 2., base + 0.025], [b, d / 2., 0.60], &Pad { r: 0.05, pipe: Some("Cloth"), ..f.clone() }) }
    s.on(turned([0., d / 2. - 0.085, 0.], [-6., 0., 0.]), |s| s.pad("Cloth", [-w / 2. + arm - 0.01, -0.075, base + 0.05], [w / 2. - arm + 0.01, 0.065, h - 0.04], &Pad { r: 0.055, ..f.clone() }));
    let (x0, x1) = (-w / 2. + arm + 0.004, w / 2. - arm - 0.004);
    let each = (x1 - x0) / n as f64;
    for k in 0..n {
        let (a, b) = (x0 + each * k as f64 + 0.003, x0 + each * (k + 1) as f64 - 0.003);
        let sit = Pad { r: 0.036, crown: 0.030, bulge: 0.009, folds: 0.0030, sag: s.w.d.from(0.008, 0.022), pipe: Some("Cloth"), ..Pad::default() };
        s.pad("Cloth", [a, -d / 2. - 0.012, base + 0.125], [b, d / 2. - 0.20, base + 0.285], &sit);
        let tip = s.w.d.from(-1.5, 1.5);
        s.on(turned([(a + b) / 2., d / 2. - 0.205, base + 0.285 + 0.190], [90. - 15., tip, 0.]), |s| s.pad("Cloth", [(a - b) / 2. + 0.001, -0.222, -0.075], [(b - a) / 2. - 0.001, 0.222, 0.070], &Pad { r: 0.040, crown: 0.046, bulge: 0.007, folds: 0.0035, sag: 0., pipe: Some("Cloth"), ..Pad::default() }));
    }
    if n > 1 {
        // Two small ones thrown on it.
        for (x, turn, mat) in [(x0 + 0.20, 14., "Accent"), (x1 - 0.21, -20., "Leather")] {
            s.on(turned([x, d / 2. - 0.40, base + 0.285 + 0.215], [90. - 27., 0., turn]), |s| s.pillow(mat, 0.225, 0.215, 0.175));
        }
    }
}

/// A sofa or an armchair of a hundred years ago: rolled arms, buttons in its back, springs that have given up.
fn sofa_rolled(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let n = if p.kind == "armchair" { 1 } else if p.n > 0 { p.n as usize } else { ((w - 0.4) / 0.62).round().clamp(1., 5.) as usize };
    let worn = p.style == "worn";
    let arm = 0.17;
    let base = 0.13;
    for sx in [-1., 1.] { for sy in [-1., 1.] {
        s.on(at([sx * (w / 2. - 0.09), sy * (d / 2. - 0.10), 0.]), |s| s.turned("Wood", &[[0.012, 0.], [0.017, 0.006], [0.019, 0.03], [0.027, 0.06], [0.036, 0.085], [0.038, 0.10], [0.030, 0.112], [0.034, base - 0.008], [0.034, base + 0.01]], 22));
    } }
    let f = Pad { r: 0.03, crown: 0.003, bulge: 0.003, folds: 0.0008, ..Pad::default() };
    s.pad("Leather", [-w / 2. + 0.03, -d / 2. + 0.02, base], [w / 2. - 0.03, d / 2. - 0.02, base + 0.17], &f);
    // Arms: a board of upholstery with a roll on it, its front pleated to a button.
    for sx in [-1., 1.] {
        let x = sx * (w / 2. - arm * 0.55);
        s.pad("Leather", [x - 0.055, -d / 2. + 0.045, base + 0.05], [x + 0.055, d / 2. - 0.05, 0.53], &Pad { r: 0.022, bulge: 0., ..f.clone() });
        let r = 0.088;
        let zc = 0.555;
        let xc = x + sx * 0.022;
        let y0 = -d / 2. + 0.02;
        let line: Vec<D3> = (0..=20).map(|k| [xc, y0 + (d - 0.10) * k as f64 / 20., zc + 0.012 * (k as f64 / 20.)]).collect();
        let mut wob = Vec::new();
        for _ in 0..=20 { wob.push(s.w.cut.from(-0.0025, 0.0025)) }
        s.taper("Leather", &line, &|t| r + wob[((t * 20.) as usize).min(20)] + 0.004 * (t * 9.).sin(), 28);
        s.on(turned([xc, y0 + 0.004, zc], [90., 0., 0.]), |s| {
            s.turned("Leather", &[[r * 0.98, -0.02], [r * 1.0, 0.], [r * 0.93, 0.014], [r * 0.7, 0.020], [r * 0.4, 0.017], [0.012, 0.010], [0., 0.009]], 36);
            s.turned("Brass", &[[0.013, 0.009], [0.013, 0.013], [0.007, 0.018], [0., 0.019]], 16);
        });
        let ring: Vec<D3> = (0..34).map(|k| { let a = TAU * k as f64 / 34.; [xc + r * 0.97 * a.cos(), y0 - 0.0065, zc + r * 0.97 * a.sin()] }).collect();
        for (k, q) in ring.iter().enumerate() { if !(worn && matches!(k, 5 | 6 | 19)) { s.stud("Brass", *q, [0., -1., 0.], 0.0055, 0.003) } }
        s.studs("Brass", &[[x - 0.031, y0 + 0.0255, zc - r - 0.006], [x - 0.031, y0 + 0.0255, base + 0.185]], 0.017, [0., -1., 0.], 0.0055);
        s.studs("Brass", &[[x + 0.031, y0 + 0.0255, zc - r - 0.006], [x + 0.031, y0 + 0.0255, base + 0.185]], 0.017, [0., -1., 0.], 0.0055);
    }
    let (x0, x1) = (-w / 2. + arm + 0.012, w / 2. - arm - 0.012);
    // The back, deep buttoned in a diamond.
    let (bw, bh) = ((x1 - x0) + 0.05, h - base - 0.17 - 0.06);
    let cols = ((bw / 0.17).round() as usize).max(2);
    let mut tufts = Vec::new();
    for r in 0..3 { let y = bh * (0.36 - 0.27 * r as f64); let c = if r % 2 == 0 { cols } else { cols - 1 }; for k in 0..c { tufts.push([bw * 0.88 * ((k as f64 + 0.5) / c as f64 - 0.5) * if r % 2 == 0 { 1. } else { (cols - 1) as f64 / cols as f64 }, y]) } }
    s.on(turned([0., d / 2. - 0.135, base + 0.17 + bh / 2.], [90. - 10., 0., 0.]), |s| {
        s.pad("Leather", [-bw / 2., -bh / 2., -0.075], [bw / 2., bh / 2., 0.075], &Pad { r: 0.06, corner: 0.062, crown: 0.028, bulge: 0.008, folds: 0.002, tufts: tufts.clone(), deep: 0.036, ..Pad::default() });
        for t in &tufts { let (u, v) = (t[0] / (bw / 2.), t[1] / (bh / 2.)); let up = 0.075 + 0.028 * (1. - u.abs().powf(2.6)) * (1. - v.abs().powf(2.6)) - 0.036; s.on(at([t[0], t[1], up - 0.003]), |s| s.turned("Leather", &[[0.013, 0.], [0.0135, 0.004], [0.009, 0.0085], [0., 0.0095]], 12)) }
        // The roll along its top.
        s.taper("Leather", &(0..=20).map(|k| { let t = k as f64 / 20.; [-bw / 2. - 0.03 + (bw + 0.06) * t, bh / 2. + 0.018, -0.035 + 0.012 * (PI * t).sin()] }).collect::<Vec<D3>>(), &|t| 0.066 + 0.004 * (t * 17.).sin() * (t * 5.).cos(), 26);
    });
    let each = (x1 - x0) / n as f64;
    for k in 0..n {
        let (a, b) = (x0 + each * k as f64 + 0.003, x0 + each * (k + 1) as f64 - 0.003);
        let tip = if worn { s.w.d.from(-1.6, 1.6) } else { 0. };
        let sag = if worn { s.w.d.from(0.030, 0.048) } else { 0.012 };
        s.on(turned([(a + b) / 2., -0.075, base + 0.255], [tip * 0.5, tip, 0.]), |s| s.pad("Leather", [(a - b) / 2., -d / 2. + 0.055, -0.085], [(b - a) / 2., d / 2. - 0.13, 0.085], &Pad { r: 0.045, crown: 0.034, bulge: 0.012, folds: 0.0085, sag, pipe: Some("Leather"), ..Pad::default() }));
    }
    if worn {
        // Split where knees rubbed it: the lips of the leather curl back, and the stuffing comes out.
        let k = s.w.d.below(n) as f64;
        let l = s.w.d.from(0.030, 0.044);
        let x = x0 + each * (k + s.w.d.from(0.30, 0.68));
        let slope = s.w.d.from(-14., 14.);
        let up = base + 0.255 + s.w.d.from(-0.015, 0.018);
        s.on(turned([x, -d / 2. - 0.0245, up], [0., slope, 0.]), |s| {
            // A corner torn out of it: a rough cut across, another down, and the flap between them hangs forward.
            let mut rough = |a: [f64; 2], b: [f64; 2]| -> Vec<[f64; 2]> { (0..7).map(|i| { let t = i as f64 / 7.; let j = if i == 0 { 0. } else { s.w.cut.from(-0.0042, 0.0042) }; let (dx, dz) = (b[0] - a[0], b[1] - a[1]); let k = dx.hypot(dz).max(1e-9); [a[0] + dx * t - dz / k * j, a[1] + dz * t + dx / k * j] }).collect() };
            let (p, q, r) = ([-l, 0.004], [l, 0.], [l * 0.72, -l * 1.05]);
            let mut hole = rough(p, q);
            hole.extend(rough(q, r));
            let fold = rough(r, p);
            hole.extend(fold.iter().copied());
            // The same corner turned over about the line it still hangs by.
            let e = [(r[0] - p[0]), (r[1] - p[1])];
            let m = (e[0] * e[0] + e[1] * e[1]).max(1e-9);
            let over = |c: [f64; 2]| { let t = ((c[0] - p[0]) * e[0] + (c[1] - p[1]) * e[1]) / m; let f = [p[0] + e[0] * t, p[1] + e[1] * t]; [f[0] + (f[0] - c[0]) * 0.80, f[1] + (f[1] - c[1]) * 0.80] };
            let flap: Vec<[f64; 2]> = rough(p, q).into_iter().chain(rough(q, r)).map(over).chain(std::iter::once(r)).collect();
            let grown = |k: f64| -> Vec<[f64; 2]> { let c = [(p[0] + q[0] + r[0]) / 3., (p[1] + q[1] + r[1]) / 3.]; hole.iter().map(|h| [c[0] + (h[0] - c[0]) * k, c[1] + (h[1] - c[1]) * k]).collect() };
            s.on(turned([0.; 3], [90., 0., 0.]), |s| {
                s.plate("Foam", &grown(1.07), -0.010, 0.0010, 0.0006, 0.);
                s.plate("Dark", &grown(0.98), -0.010, 0.0018, 0., 0.);
            });
            let c = [(p[0] + q[0] + r[0]) / 3., (p[1] + q[1] + r[1]) / 3.];
            for i in 0..9 { let (a, k) = (TAU * i as f64 / 8., if i == 8 { 0. } else { 0.55 }); let h = grown(k)[(i * 21 / 8).min(20)]; let g = l * s.w.cut.from(0.20, 0.30); let _ = a; let h = if i == 8 { c } else { h }; s.pad("Foam", [h[0] - g, -0.0060, h[1] - g * 0.8], [h[0] + g, 0.010, h[1] + g * 0.8], &Pad { r: 0.007, crown: 0.002, bulge: 0.0015, folds: 0.0060, ..Pad::default() }) }
            s.on(about([p[0], 0., p[1]], [e[0], 0., e[1]], 13.), |s| s.on(turned([0., -0.0030, 0.], [90., 0., 0.]), |s| s.plate("Leather", &flap, 0., 0.0026, 0.0008, 0.0008)));
        });
    }
}

fn sofa_scifi(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let single = p.kind == "armchair";
    let n = if single { 1 } else if p.n > 0 { p.n as usize } else { ((w - 0.3) / 0.68).round().clamp(1., 5.) as usize };
    let arm = 0.14;
    // A plinth set back, with light under the shell.
    s.on(at([0., 0.02, 0.]), |s| { let o = cut8(w - 0.24, d - 0.26, 0.06); s.plate("Dark", &o, 0., 0.075, 0.003, 0.); });
    s.on(at([0., 0.02, 0.]), |s| { let o = cut8(w - 0.20, d - 0.22, 0.06); s.plate("Glow", &o, 0.075, 0.087, 0., 0.); });
    let o = cut8(w, d, 0.075);
    s.plate("Panel2", &cut8(w - 0.012, d - 0.012, 0.072), 0.087, 0.150, 0.003, 0.026);
    s.plate("Dark", &cut8(w - 0.030, d - 0.030, 0.066), 0.148, 0.160, 0., 0.);
    s.plate("Panel", &o, 0.157, 0.25, 0.010, 0.004);
    livery(s, [-w / 2. + 0.10, 0.170], [w / 2. - 0.10, 0.236], -d / 2.);
    for sx in [-1., 1.] {
        // Each arm a shell in side view, with a pad and a strip let in.
        let x = sx * (w / 2. - arm / 2.);
        let side: Vec<[f64; 2]> = vec![[-d / 2. + 0.05, 0.235], [d / 2. - 0.02, 0.235], [d / 2. - 0.02, 0.54], [d / 2. - 0.12, 0.615], [-d / 2. + 0.10, 0.575], [-d / 2. + 0.015, 0.50], [-d / 2. + 0.015, 0.30]];
        s.on(turned([x - arm / 2., 0., 0.], [90., 0., 90.]), |s| s.plate("Panel", &side, 0., arm, 0.011, 0.011));
        // A plate let into its front, and what the seat is called.
        s.front("Panel2", [x - arm * 0.30, 0.315], [x + arm * 0.30, 0.485], -d / 2. + 0.012, 0.006, 0.010, 0.0015);
        s.front("Lacquer", [x - arm * 0.30, 0.452], [x + arm * 0.30, 0.462], -d / 2. + 0.0112, 0.002, 0., 0.);
        if s.level() == 0 { printed(s, "Panel", "Panel2", [x - arm * 0.22, 0.408], 0.018, -d / 2. + 0.0116) }
        s.on(turned([x, -0.01, 0.590], [2.9, 0., 0.]), |s| s.soft_box("Dark", [-arm / 2. + 0.018, -d / 2. + 0.14, 0.], [arm / 2. - 0.018, d / 2. - 0.17, 0.024], 0.02, 0.010));
        let inn: Vec<[f64; 2]> = vec![[-d / 2. + 0.11, 0.33], [d / 2. - 0.12, 0.33], [d / 2. - 0.12, 0.47], [d / 2. - 0.17, 0.505], [-d / 2. + 0.15, 0.485], [-d / 2. + 0.11, 0.45]];
        let face = x + sx * arm / 2.;
        s.on(turned([if sx > 0. { face - 0.004 } else { face - 0.0035 }, 0., 0.], [90., 0., 90.]), |s| s.plate("Dark", &inn, 0., 0.0075, 0.002, 0.002));
        s.on(turned([if sx > 0. { face + 0.0025 } else { face - 0.0055 }, 0., 0.], [90., 0., 90.]), |s| s.plate("Glow", &[[-d / 2. + 0.15, 0.352], [d / 2. - 0.16, 0.352], [d / 2. - 0.16, 0.358], [-d / 2. + 0.15, 0.358]], 0., 0.003, 0., 0.));
        for (y, z) in [(-d / 2. + 0.06, 0.29), (d / 2. - 0.06, 0.29), (d / 2. - 0.06, 0.50)] { s.stud("Steel", [face, y, z], [sx, 0., 0.], 0.008, 0.003) }
    }
    let (x0, x1) = (-w / 2. + arm + 0.004, w / 2. - arm - 0.004);
    let side: Vec<[f64; 2]> = vec![[d / 2. - 0.24, 0.24], [d / 2., 0.24], [d / 2. + 0.0, h * 0.62], [d / 2. - 0.02, h - 0.05], [d / 2. - 0.06, h], [d / 2. - 0.115, h - 0.02]];
    s.on(turned([x0 - 0.002, 0., 0.], [90., 0., 90.]), |s| s.plate("Panel", &side, 0., x1 - x0 + 0.004, 0.010, 0.010));
    s.soft_box("Dark", [x0 - 0.002, -d / 2. + 0.012, 0.247], [x1 + 0.002, d / 2. - 0.10, 0.300], 0.004, 0.004);
    // What shows between two seats, at the foot of the back.
    s.soft_box("Dark", [x0 - 0.002, -0.10, 0.290], [x1 + 0.002, d / 2. - 0.17, 0.362], 0.003, 0.003);
    let lean = h - 0.42;
    s.on(turned([0., d / 2. - 0.178, 0.395 + lean / 2.], [90. - 14.5, 0., 0.]), |s| s.soft_box("Dark", [x0 - 0.002, -lean / 2. - 0.02, -0.050], [x1 + 0.002, lean / 2. + 0.002, 0.012], 0.004, 0.004));
    let each = (x1 - x0) / n as f64;
    for k in 0..n {
        let (a, b) = (x0 + each * k as f64 + 0.006, x0 + each * (k + 1) as f64 - 0.006);
        let c = Pad { r: 0.022, crown: 0.010, bulge: 0.003, folds: 0.0012, sag: 0.006, ..Pad::default() };
        let m = (a + b) / 2.;
        let half = (b - a) / 2.;
        // The seat in two pads with a channel between.
        for (y0, y1) in [(-d / 2. + 0.02, -0.075), (-0.060, d / 2. - 0.21)] { s.pad("Cloth", [a, y0, 0.25], [b, y1, 0.375], &c) }
        let len = h - 0.42;
        s.on(turned([m, d / 2. - 0.178, 0.395 + len / 2.], [90. - 14.5, 0., 0.]), |s| {
            for i in 0..3 { let (u, v) = (-len / 2. + len * i as f64 / 3. + 0.004, -len / 2. + len * (i + 1) as f64 / 3. - 0.004); s.pad("Cloth", [-half, u, -0.035], [half, v, 0.045], &c) }
        });
    }
}

fn bench_modern(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    for sx in [-1., 1.] {
        let x = sx * (w / 2. - 0.16);
        // A flat bar bent to a frame.
        let (y, z) = (d / 2. - 0.03, h - 0.095);
        for (lo, hi) in [([x - 0.022, -y, 0.], [x + 0.022, y, 0.010]), ([x - 0.022, -y, z - 0.010], [x + 0.022, y, z])] { s.soft_box("Steel", lo, hi, 0.002, 0.0015) }
        for sy in [-1., 1.] { s.soft_box("Steel", [x - 0.022, sy * y - 0.005, 0.], [x + 0.022, sy * y + 0.005, z], 0.002, 0.0015) }
    }
    s.soft_box("Wood", [-w / 2., -d / 2., h - 0.095], [w / 2., d / 2., h - 0.070], 0.012, 0.005);
    let n = ((w / 0.24).round() as usize).max(2);
    let tufts = (0..n).flat_map(|i| [-1., 1.].map(|sy| [w * ((i as f64 + 0.5) / n as f64 - 0.5), sy * d * 0.21])).collect::<Vec<_>>();
    s.pad("Leather", [-w / 2. + 0.006, -d / 2. + 0.006, h - 0.070], [w / 2. - 0.006, d / 2. - 0.006, h - 0.004], &Pad { r: 0.022, crown: 0.010, bulge: 0.004, folds: 0.0015, tufts: tufts.clone(), deep: 0.018, pipe: Some("Leather"), ..Pad::default() });
    for t in tufts { s.on(at([t[0], t[1], h - 0.0165]), |s| s.turned("Leather", &[[0.010, 0.], [0.0105, 0.003], [0.006, 0.007], [0., 0.0078]], 12)) }
}

fn bench_worn(s: &mut Shop, p: &Piece) {
    // A park or hall bench of slats on cast iron ends, one slat gone.
    let [w, d, h] = p.size;
    for sx in [-1., 1.] {
        let x = sx * (w / 2. - 0.12);
        s.limb("Iron", &[[x, -d / 2. - 0.01, 0.], [x, -d / 2. + 0.055, 0.15], [x, -d / 2. + 0.02, h - 0.06], [x, -d / 2. + 0.06, h - 0.034], [x, 0., h - 0.050], [x, d / 2. - 0.05, h - 0.034], [x, d / 2. - 0.02, h - 0.06], [x, d / 2. - 0.055, 0.15], [x, d / 2. + 0.01, 0.]], &[[0.040, 0.020], [0.034, 0.018], [0.034, 0.018], [0.036, 0.018], [0.036, 0.016], [0.036, 0.018], [0.034, 0.018], [0.034, 0.018], [0.040, 0.020]], 0.5, [1., 0., 0.]);
        s.limb("Iron", &[[x, -d / 2. + 0.045, 0.17], [x, 0., 0.215], [x, d / 2. - 0.045, 0.17]], &[[0.022, 0.014]; 3], 0.6, [1., 0., 0.]);
        for sy in [-1., 1.] { s.on(at([x, sy * (d / 2. + 0.004), 0.]), |s| s.soft_box("Iron", [-0.032, -0.030, 0.], [0.032, 0.030, 0.009], 0.012, 0.003)) }
    }
    let n = 5;
    for k in 0..n {
        let y = -d / 2. + d * (k as f64 + 0.5) / n as f64;
        let z = h - 0.040 - 0.012 * (1. - (2. * y / d).powi(2));
        let gone = k == 3;
        let (a, b) = if gone { (-w / 2., -w / 2. + w * 0.34) } else { (-w / 2., w / 2.) };
        let (tip, by) = (s.w.d.from(-0.5, 0.5), s.w.d.from(-0.006, 0.006));
        s.on(turned([by, y, z], [tip * 2., tip * 0.3, tip * 0.4]), |s| s.block("Painted", [a, -d / n as f64 * 0.42, 0.], [b, d / n as f64 * 0.42, 0.030], &Cut { bevel: 0.006, rough: 0.002, knock: 0.3, ..s.cut }));
        for sx in [-1., 1.] { let x = sx * (w / 2. - 0.12); if !(gone && sx > 0.) { s.stud("Iron", [x + by, y, z + 0.030], [0., 0., 1.], 0.009, 0.004) } }
    }
}

fn bench_scifi(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    for sx in [-1., 1.] {
        let o: Vec<[f64; 2]> = vec![[-d / 2. + 0.03, 0.], [d / 2. - 0.03, 0.], [d / 2. - 0.03, 0.05], [d / 2. - 0.09, 0.12], [d / 2. - 0.06, h - 0.11], [-d / 2. + 0.06, h - 0.11], [-d / 2. + 0.09, 0.12], [-d / 2. + 0.03, 0.05]];
        s.on(turned([sx * (w / 2. - 0.24) - 0.055, 0., 0.], [90., 0., 90.]), |s| s.plate("Panel2", &o, 0., 0.11, 0.008, 0.008));
        let u = sx * (w / 2. - 0.24);
        s.soft_box("Dark", [u - 0.064, -d / 2. + 0.020, 0.], [u + 0.064, d / 2. - 0.020, 0.012], 0.006, 0.003);
        for sy in [-1., 1.] {
            // A groove down each edge with light at its foot.
            let v = sy * (d / 2. - 0.0815);
            s.soft_box("Dark", [u - 0.016, v.min(v - sy * 0.012), 0.15], [u + 0.016, v.max(v - sy * 0.012), h - 0.15], 0.004, 0.);
            s.stud("Steel", [u - 0.040, sy * (d / 2. - 0.028), 0.030], [0., sy, 0.], 0.0075, 0.003);
            s.stud("Steel", [u + 0.040, sy * (d / 2. - 0.028), 0.030], [0., sy, 0.], 0.0075, 0.003);
        }
    }
    let side: Vec<[f64; 2]> = vec![[-d / 2. + 0.045, h - 0.13], [d / 2. - 0.045, h - 0.13], [d / 2., h - 0.09], [d / 2., h - 0.055], [d / 2. - 0.014, h - 0.045], [-d / 2. + 0.014, h - 0.045], [-d / 2., h - 0.055], [-d / 2., h - 0.09]];
    s.on(turned([-w / 2., 0., 0.], [90., 0., 90.]), |s| s.plate("Panel", &side, 0.10, w - 0.10, 0.004, 0.004));
    // Ends of the second tone, a tick of colour where they meet the rest.
    for (a, b) in [(0., 0.092), (w - 0.092, w)] { s.on(turned([-w / 2., 0., 0.], [90., 0., 90.]), |s| s.plate("Panel2", &side, a, b, 0.007, 0.007)) }
    let within: Vec<[f64; 2]> = side.iter().map(|q| [q[0] * 0.985, q[1]]).collect();
    s.on(turned([-w / 2., 0., 0.], [90., 0., 90.]), |s| s.plate("Dark", &within, 0.085, w - 0.085, 0., 0.));
    for sy in [-1., 1.] {
        let v = sy * d / 2.;
        s.soft_box("Glow", [-w / 2. + 0.16, v - 0.0025, h - 0.076], [w / 2. - 0.16, v + 0.0025, h - 0.069], 0., 0.);
        for sx in [-1., 1.] { let u = sx * (w / 2. - 0.118); s.soft_box("Lacquer", [u - 0.012, v - 0.0015, h - 0.088], [u + 0.012, v + 0.0015, h - 0.057], 0., 0.) }
    }
    let n = ((w / 0.46).round() as usize).max(1);
    for k in 0..n { let (a, b) = (-w / 2. + 0.02 + (w - 0.04) * k as f64 / n as f64 + 0.004, -w / 2. + 0.02 + (w - 0.04) * (k + 1) as f64 / n as f64 - 0.004); s.pad("Cloth", [a, -d / 2. + 0.018, h - 0.046], [b, d / 2. - 0.018, h - 0.002], &Pad { r: 0.016, crown: 0.007, bulge: 0.002, folds: 0.001, ..Pad::default() }) }
}

fn stool_bar(s: &mut Shop, p: &Piece, worn: bool) {
    let [w, _, h] = p.size;
    let r = w / 2.;
    let top = h - 0.045;
    let metal = if worn { "Iron" } else { "Brass" };
    for k in 0..4 {
        let a = TAU * (k as f64 + 0.5) / 4.;
        let q = |f: f64, z: f64| [a.cos() * r * f, a.sin() * r * f, z];
        if worn { s.taper("Iron", &(0..=8).map(|j| { let t = j as f64 / 8.; q(1.05 - 0.42 * t, top * t) }).collect::<Vec<_>>(), &|_| 0.0115, 12) } else { s.limb("Wood", &[q(1.06, 0.), q(0.88, top * 0.5), q(0.62, top)], &[[0.018, 0.018], [0.029, 0.029], [0.033, 0.033]], 1., [0., 0., 1.]) }
        s.on(at(q(1.055, 0.)), |s| s.turned("Rubber", &[[0.0145, 0.], [0.0155, 0.004], [0.0145, 0.022], [0.0125, 0.024]], 14));
    }
    for (z, thick) in if worn { vec![(0.17, 0.0065), (0.40, 0.0055)] } else { vec![(0.24, 0.0065)] } {
        let f = r * if worn { 1.05 - 0.42 * z / top } else { 1.06 - 0.36 * z / top } * 0.985;
        s.hoop(metal, &(0..48).map(|i| { let a = TAU * i as f64 / 48.; [f * a.cos(), f * a.sin(), z] }).collect::<Vec<D3>>(), thick, 12);
    }
    s.turned(if worn { "Iron" } else { "Wood" }, &[[r * 0.80, top - 0.018], [r * 0.86, top - 0.014], [r * 0.86, top - 0.002], [r * 0.84, top]], 40);
    if worn {
        // A round of elm, cracked across.
        s.turned("Wood", &[[r * 0.93, top], [r * 0.985, top + 0.006], [r, top + 0.016], [r * 0.985, top + 0.030], [r * 0.94, top + 0.036], [r * 0.6, top + 0.030], [r * 0.2, top + 0.028], [0., top + 0.028]], 44);
    } else {
        let n = 40;
        let o = disc(r * 0.98, n);
        s.plate("Wood", &o, top, top + 0.012, 0.004, 0.004);
        s.turned("Leather", &[[r * 0.93, top + 0.012], [r * 0.985, top + 0.020], [r * 0.995, top + 0.032], [r * 0.95, top + 0.046], [r * 0.80, top + 0.054], [r * 0.5, top + 0.056], [r * 0.2, top + 0.054], [0., top + 0.0535]], 44);
        s.hoop("Leather", &(0..56).map(|i| { let a = TAU * i as f64 / 56.; [r * 0.965 * a.cos(), r * 0.965 * a.sin(), top + 0.0435] }).collect::<Vec<D3>>(), 0.0036, 6);
    }
}

fn stool_scifi(s: &mut Shop, p: &Piece) {
    let [w, _, h] = p.size;
    let r = w / 2.;
    s.turned("Panel", &[[r * 1.05, 0.], [r * 1.10, 0.008], [r * 1.08, 0.020], [r * 0.86, 0.034], [r * 0.30, 0.052], [r * 0.22, 0.075]], 48);
    s.turned("Glow", &[[r * 0.90, 0.0318], [r * 0.905, 0.0345], [r * 0.875, 0.0365], [r * 0.87, 0.034]], 48);
    s.turned("Dark", &[[0.036, 0.05], [0.036, h * 0.42], [0.041, h * 0.43], [0.041, h * 0.47], [0.036, h * 0.48]], 28);
    s.turned("Steel", &[[0.024, h * 0.47], [0.024, h - 0.13]], 24);
    s.hoop("Steel", &(0..48).map(|i| { let a = TAU * i as f64 / 48.; [r * 0.86 * a.cos(), r * 0.86 * a.sin(), h * 0.33] }).collect::<Vec<D3>>(), 0.0085, 12);
    for k in 0..3 { let a = TAU * k as f64 / 3. + 0.5; s.limb("Steel", &[[0.03 * a.cos(), 0.03 * a.sin(), h * 0.36], [r * 0.86 * a.cos(), r * 0.86 * a.sin(), h * 0.33]], &[[0.014, 0.008], [0.014, 0.008]], 0.5, [0., 0., 1.]) }
    let m = Mover { name: "Seat".into(), at: [0., 0., h - 0.13], axis: [0., 0., 1.], slides: false, most: 360. };
    s.moves(m, |s| {
        s.turned("Dark", &[[0.05, h - 0.135], [0.062, h - 0.128], [r * 0.72, h - 0.082], [r * 0.86, h - 0.062]], 40);
        // A round shell with a groove run round it, light in the groove, and a pad set into its rim.
        let (a, b) = (h - 0.074, h - 0.024);
        s.turned("Panel", &[[r * 0.70, a], [r * 0.90, a + 0.004], [r * 0.985, a + 0.014], [r, a + 0.021], [r * 0.968, a + 0.0225], [r * 0.968, a + 0.0275], [r, a + 0.029], [r, b - 0.008], [r * 0.985, b - 0.001], [r * 0.965, b], [r * 0.90, b - 0.004]], 56);
        s.turned("Glow", &[[r * 0.970, a + 0.0225], [r * 0.976, a + 0.0235], [r * 0.976, a + 0.0265], [r * 0.970, a + 0.0275]], 56);
        s.turned("Cloth", &[[r * 0.905, b - 0.008], [r * 0.915, h - 0.012], [r * 0.88, h - 0.003], [r * 0.80, h], [r * 0.40, h - 0.003], [r * 0.375, h - 0.0055], [r * 0.35, h - 0.003], [r * 0.15, h - 0.004], [0., h - 0.0045]], 56);
    });
}

fn chair_worn(s: &mut Shop, p: &Piece) {
    // A kitchen chair painted many times over, one stick of its back gone and a leg shorter than the others.
    let [w, d, h] = p.size;
    let sz = 0.45;
    let (x, y) = (w / 2. - 0.05, d / 2. - 0.07);
    let lean = turned([0., 0., 0.], [0.35, -0.45, 0.]);
    s.on(lean, |s| {
        let n = 30;
        let o: Vec<[f64; 2]> = (0..n).map(|i| { let a = TAU * i as f64 / n as f64; let (c, q) = (a.cos(), a.sin()); let e = 3.2; let k = (c.abs().powf(e) + q.abs().powf(e)).powf(-1. / e); [c * k * (w / 2.) * (1. + 0.05 * -q), q * k * (d / 2. - 0.03) - 0.02] }).collect();
        s.plate("Painted", &o, sz - 0.036, sz, 0.012, 0.014);
        let leg = |sx: f64, sy: f64, t: f64| -> D3 { let (a, b) = ([sx * (x - 0.03), sy * (y - 0.035) - 0.015, sz - 0.03], [sx * (x + 0.035), sy * (y + 0.05) - 0.015, 0.]); std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t) };
        for sx in [-1., 1.] { for sy in [-1., 1.] {
            s.taper("Painted", &(0..=22).map(|j| leg(sx, sy, j as f64 / 22.)).collect::<Vec<_>>(), &|t| { let q = |a: f64, w: f64| (-((t - a) / w).powi(2)).exp(); 0.0125 + 0.0075 * q(0.42, 0.20) - 0.004 * q(0.16, 0.03) + 0.004 * q(0.21, 0.025) - 0.004 * q(0.68, 0.025) + 0.0045 * q(0.73, 0.03) - 0.0035 * t }, 14);
        } }
        for sx in [-1., 1.] { let (a, b) = (leg(sx, -1., 0.60), leg(sx, 1., 0.60)); s.taper("Painted", &(0..=10).map(|j| std::array::from_fn(|k| a[k] + (b[k] - a[k]) * j as f64 / 10.)).collect::<Vec<D3>>(), &|t| 0.0075 + 0.0055 * (PI * t).sin(), 12) }
        for (sy, t) in [(-1., 0.52), (1., 0.66)] { let (a, b) = (leg(-1., sy, t), leg(1., sy, t)); s.taper("Painted", &(0..=10).map(|j| std::array::from_fn(|k| a[k] + (b[k] - a[k]) * j as f64 / 10.)).collect::<Vec<D3>>(), &|t| 0.0075 + 0.0055 * (PI * t).sin(), 12) }
        // The back: two posts, a bowed crest and sticks.
        let foot = |u: f64| [u * (x - 0.012), y - 0.012 - 0.03 * u * u, sz - 0.006];
        let head = |u: f64| [u * (x + 0.012), y + 0.115 - 0.055 * u * u, h - 0.075];
        for sx in [-1., 1.] { let (a, b) = (foot(sx), head(sx)); s.taper("Painted", &(0..=18).map(|j| std::array::from_fn(|k| a[k] + (b[k] - a[k]) * j as f64 / 18.)).collect::<Vec<D3>>(), &|t| { let q = |a: f64, w: f64| (-((t - a) / w).powi(2)).exp(); 0.0135 + 0.004 * q(0.45, 0.2) - 0.0045 * q(0.13, 0.03) + 0.003 * q(0.19, 0.03) }, 14) }
        s.limb("Painted", &[[-x - 0.022, y + 0.055, h - 0.045], [-x * 0.5, y + 0.105, h - 0.042], [0., y + 0.120, h - 0.040], [x * 0.5, y + 0.105, h - 0.042], [x + 0.022, y + 0.055, h - 0.045]], &[[0.018, 0.058], [0.020, 0.080], [0.020, 0.088], [0.020, 0.080], [0.018, 0.058]], 0.5, [0., 0.16, 1.]);
        let sticks = 5;
        for k in 0..sticks {
            let u = -0.68 + 1.36 * k as f64 / (sticks - 1) as f64;
            let (a, b) = (foot(u), head(u));
            // One is broken off half way.
            let end = if k == 3 { 0.30 } else { 1. };
            s.taper("Painted", &(0..=12).map(|j| std::array::from_fn(|c| a[c] + (b[c] - a[c]) * end * j as f64 / 12.)).collect::<Vec<D3>>(), &|t| if end < 1. { if t > 0.9 { 0.004 } else { 0.0072 } } else { 0.0062 + 0.0028 * (PI * t).sin() }, 10);
        }
    });
}

fn chair_scifi(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let sz = 0.45;
    // One foot bolted down, a column, a shell that turns on it.
    let o = cut8(w * 0.72, d * 0.72, 0.09);
    s.plate("Dark", &o, 0., 0.022, 0.005, 0.);
    let o = cut8(w * 0.60, d * 0.60, 0.08);
    s.plate("Panel2", &o, 0.022, 0.036, 0.006, 0.);
    for sx in [-1., 1.] { for sy in [-1., 1.] { s.on(at([sx * w * 0.258, sy * d * 0.258, 0.0215]), |s| s.turned("Steel", &[[0.013, 0.], [0.013, 0.006], [0.011, 0.009], [0.006, 0.009], [0.006, 0.004]], 6)) } }
    s.turned("Dark", &[[0.075, 0.034], [0.062, 0.050], [0.048, 0.075], [0.046, 0.20], [0.052, 0.205], [0.052, 0.235], [0.046, 0.24], [0.046, 0.30]], 32);
    s.turned("Glow", &[[0.0525, 0.213], [0.0535, 0.215], [0.0535, 0.225], [0.0525, 0.227]], 32);
    let m = Mover { name: "Seat".into(), at: [0., 0., 0.30], axis: [0., 0., 1.], slides: false, most: 360. };
    s.moves(m, |s| {
        s.turned("Steel", &[[0.060, 0.296], [0.066, 0.302], [0.066, 0.316], [0.120, 0.345], [0.120, 0.352]], 32);
        // The shell in side view, one line from knee to neck.
        let pt: Vec<[f64; 2]> = vec![[-d / 2. + 0.015, sz - 0.075], [-d / 2. + 0.05, sz - 0.105], [d / 2. - 0.16, sz - 0.110], [d / 2. - 0.035, sz - 0.055], [d / 2. + 0.018, sz + 0.10], [d / 2. + 0.055, h - 0.05], [d / 2. + 0.043, h - 0.005], [d / 2. + 0.012, h - 0.008], [d / 2. - 0.040, sz + 0.12], [d / 2. - 0.085, sz + 0.010], [d / 2. - 0.17, sz - 0.032], [-d / 2. + 0.05, sz - 0.032], [-d / 2. + 0.012, sz - 0.045]];
        let wide = w - 0.10;
        // A white cheek on each side of a dark middle, a joint between them.
        let k = wide * 0.20;
        for (m, a, b) in [("Panel", 0., k), ("Panel2", k + 0.004, wide - k - 0.004), ("Panel", wide - k, wide)] { s.on(turned([-wide / 2., 0., 0.], [90., 0., 90.]), |s| s.plate(m, &pt, a, b, if m == "Panel" { 0.012 } else { 0.004 }, if m == "Panel" { 0.012 } else { 0.004 })) }
        // Colour on its knee, print on the back of it.
        s.front("Lacquer", [-wide * 0.10, sz - 0.071], [wide * 0.10, sz - 0.062], -d / 2. + 0.0125, 0.004, 0.002, 0.);
        if s.level() == 0 { s.on(turned([0., d / 2. + 0.0415, h - 0.22], [-8., 0., 180.]), |s| { s.front("Lacquer", [-0.095, 0.052], [0.095, 0.060], -0.0015, 0.003, 0., 0.); printed(s, "Panel", "Panel2", [-0.090, 0.004], 0.034, -0.0015) }) }
        for sx in [-1., 1.] {
            // Bands down its sides, and arms.
            s.limb("Dark", &[[sx * (wide / 2. + 0.003), -d / 2. + 0.06, sz - 0.070], [sx * (wide / 2. + 0.003), d / 2. - 0.13, sz - 0.072], [sx * (wide / 2. + 0.003), d / 2. - 0.03, sz + 0.05], [sx * (wide / 2. + 0.003), d / 2. + 0.030, h - 0.06]], &[[0.014, 0.034], [0.014, 0.036], [0.014, 0.036], [0.014, 0.026]], 0.4, [0., -0.5, 0.9]);
            s.limb("Dark", &[[sx * (wide / 2. + 0.012), d / 2. - 0.10, sz - 0.03], [sx * (wide / 2. + 0.026), d / 2. - 0.13, sz + 0.10], [sx * (wide / 2. + 0.026), d / 2. - 0.17, sz + 0.182]], &[[0.022, 0.046], [0.022, 0.038], [0.024, 0.040]], 0.5, [0., 1., 0.]);
            s.soft_box("Panel", [sx * (wide / 2. + 0.026) - 0.030, -d / 2. + 0.13, sz + 0.176], [sx * (wide / 2. + 0.026) + 0.030, d / 2. - 0.09, sz + 0.200], 0.018, 0.008);
            s.soft_box("Cloth", [sx * (wide / 2. + 0.026) - 0.023, -d / 2. + 0.145, sz + 0.199], [sx * (wide / 2. + 0.026) + 0.023, d / 2. - 0.11, sz + 0.212], 0.014, 0.007);
        }
        let c = Pad { r: 0.018, crown: 0.009, bulge: 0.002, folds: 0.0009, sag: 0.006, ..Pad::default() };
        s.pad("Cloth", [-wide / 2. + 0.022, -d / 2. + 0.03, sz - 0.036], [wide / 2. - 0.022, d / 2. - 0.125, sz + 0.016], &Pad { sag: 0.012, crown: 0.012, pipe: Some("Dark"), ..c.clone() });
        let (a, b) = ([d / 2. - 0.052, sz + 0.085], [d / 2. + 0.004, h - 0.045]);
        let len = (b[0] - a[0]).hypot(b[1] - a[1]);
        let tilt = (b[0] - a[0]).atan2(b[1] - a[1]).to_degrees();
        s.on(turned([0., a[0], a[1]], [90. - tilt, 0., 0.]), |s| {
            for (u, v) in [(0., 0.34), (0.36, 0.68), (0.70, 1.)] { s.pad("Cloth", [-wide / 2. + 0.022, len * u, -0.020], [wide / 2. - 0.022, len * v, 0.032], &c) }
        });
    });
}

fn office(s: &mut Shop, p: &Piece, style: &str) {
    let [w, d, h] = p.size;
    let sz = 0.47;
    let sci = style == "scifi";
    let (frame, shell, soft) = if sci { ("Steel", "Panel", "Cloth") } else if style == "worn" { ("Iron", "Iron", "Leather") } else { ("Steel", "Dark", "Cloth") };
    let r = w * 0.47;
    s.turned("Dark", &[[0.030, 0.085], [0.036, 0.092], [0.036, 0.135], [0.030, 0.142], [0.024, 0.142], [0.024, 0.28]], 24);
    s.turned("Steel", &[[0.0145, 0.27], [0.0145, 0.40]], 18);
    for k in 0..5 {
        let a = TAU * k as f64 / 5. + PI / 2.;
        let (c, q) = (a.cos(), a.sin());
        s.limb(frame, &[[c * 0.025, q * 0.025, 0.122], [c * r * 0.5, q * r * 0.5, 0.108], [c * r, q * r, 0.076]], &[[0.044, 0.036], [0.036, 0.028], [0.026, 0.018]], 0.6, [0., 0., 1.]);
        // A castor: a fork and two wheels.
        let turn = s.w.d.from(0., 360.);
        s.on(turned([c * r, q * r, 0.], [0., 0., turn]), |s| {
            s.turned("Steel", &[[0.0055, 0.048], [0.0055, 0.074]], 10);
            s.soft_box("Dark", [-0.0075, -0.026, 0.030], [0.0075, 0.018, 0.056], 0.004, 0.004);
            for sx in [-1., 1.] { s.on(turned([sx * 0.0145, -0.010, 0.026], [0., 90., 0.]), |s| s.turned("Rubber", &[[0.010, -0.0075], [0.022, -0.0075], [0.026, -0.0045], [0.026, 0.0045], [0.022, 0.0075], [0.010, 0.0075]], 22)) }
        });
    }
    let m = Mover { name: "Seat".into(), at: [0., 0., 0.40], axis: [0., 0., 1.], slides: false, most: 360. };
    s.moves(m, |s| {
        s.soft_box("Dark", [-0.09, -0.12, sz - 0.085], [0.09, 0.13, sz - 0.045], 0.02, 0.008);
        s.taper("Dark", &[[0.07, 0.02, sz - 0.062], [0.17, 0.01, sz - 0.064], [0.235, 0., sz - 0.068]], &|t| if t > 0.75 { 0.0085 } else { 0.0045 }, 10);
        // The other lever, and the wheel under the front that sets how hard it leans.
        s.taper("Dark", &[[-0.07, 0.06, sz - 0.062], [-0.17, 0.065, sz - 0.066], [-0.240, 0.070, sz - 0.074]], &|t| if t > 0.72 { 0.0105 } else { 0.0045 }, 10);
        s.on(turned([0., -0.118, sz - 0.068], [90., 0., 0.]), |s| s.turned("Dark", &[[0.008, 0.], [0.008, 0.030], [0.020, 0.032], [0.023, 0.036], [0.023, 0.054], [0.020, 0.058], [0., 0.059]], 20));
        let sw = w * 0.76;
        let sd = d * 0.74;
        s.plate(shell, &rr(sw, sd, 0.09, s.seg(8)), sz - 0.046, sz - 0.028, 0.006, 0.008);
        s.pad(soft, [-sw / 2. + 0.006, -sd / 2. + 0.006, sz - 0.028], [sw / 2. - 0.006, sd / 2. - 0.006, sz + 0.038], &Pad { r: 0.030, crown: 0.012, bulge: 0.004, folds: if style == "worn" { 0.005 } else { 0.0015 }, sag: 0.012, pipe: Some(soft), ..Pad::default() });
        // Its spine, and the back on it.
        s.limb("Dark", &[[0., 0.08, sz - 0.066], [0., sd / 2. + 0.028, sz - 0.060], [0., sd / 2. + 0.068, sz + 0.06], [0., sd / 2. + 0.056, sz + 0.26]], &[[0.052, 0.022], [0.052, 0.022], [0.050, 0.020], [0.044, 0.016]], 0.6, [0., 1., 0.3]);
        let bh = h - sz - 0.12;
        let bw = w * 0.70;
        s.on(turned([0., sd / 2. + 0.018, sz + 0.12 + bh / 2.], [90. - 9., 0., 0.]), |s| {
            // It curves round who sits, and stands out where their back is hollow.
            let (bow, lumbar) = (0.075, 0.034);
            s.pad(shell, [-bw / 2., -bh / 2., -0.041], [bw / 2., bh / 2., -0.018], &Pad { r: 0.011, crown: 0., bulge: 0., folds: 0., bow, lumbar: if sci { 0. } else { lumbar }, corner: if sci { 0.055 } else { 0.080 }, ..Pad::default() });
            if sci {
                // Its spine carries on up the shell; who made it, printed there.
                s.pad("Panel2", [-0.060, -bh / 2. + 0.010, -0.047 - bow * 0.35], [0.060, bh / 2. - 0.045, -0.034 - bow * 0.35], &Pad { r: 0.005, crown: 0., bulge: 0., folds: 0., corner: 0.012, ..Pad::default() });
                s.soft_box("Lacquer", [-0.060, bh / 2. - 0.080, -0.0478 - bow * 0.35], [0.060, bh / 2. - 0.070, -0.040 - bow * 0.35], 0., 0.);
            }
            if sci { for i in 0..3 { let (a, b) = (-bh / 2. + 0.02 + (bh - 0.04) * i as f64 / 3., -bh / 2. + 0.02 + (bh - 0.04) * (i + 1) as f64 / 3.); s.pad(soft, [-bw / 2. + 0.03, a + 0.004, -0.024], [bw / 2. - 0.03, b - 0.004, 0.022], &Pad { r: 0.016, crown: 0.008, bulge: 0.002, folds: 0.001, bow: bow * 0.86, ..Pad::default() }) } }
            else { s.pad(soft, [-bw / 2. + 0.008, -bh / 2. + 0.008, -0.024], [bw / 2. - 0.008, bh / 2. - 0.008, 0.030], &Pad { fine: style == "worn", r: 0.024, crown: 0.016, bulge: 0.003, folds: if style == "worn" { 0.004 } else { 0.0015 }, pipe: Some(soft), bow, lumbar, ..Pad::default() }) }
        });
        for sx in [-1., 1.] {
            let x = sx * (sw / 2. + 0.028);
            s.limb("Dark", &[[sx * 0.09, 0.02, sz - 0.066], [sx * sw * 0.44, 0.02, sz - 0.062], [x, 0.02, sz - 0.02], [x, 0.03, sz + 0.12], [x, 0.03, sz + 0.205]], &[[0.040, 0.014], [0.040, 0.014], [0.038, 0.016], [0.034, 0.016], [0.034, 0.018]], 0.5, [0., 1., 0.]);
            s.soft_box(if style == "worn" { "Leather" } else { "Rubber" }, [x - 0.040, -0.12, sz + 0.20], [x + 0.040, 0.13, sz + 0.228], 0.034, 0.011);
        }
    });
    let _ = about;
}
