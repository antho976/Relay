//! What things stand on: tables, counters and desks. They face -y and stand on z = 0 about the origin.

use super::seat::{fielded, turned_leg};
use super::shop::{at, cut8, disc, rr, turned, Mover, Shop};
use super::Piece;
use crate::world::kit::Cut;
use relay_mesh::math::D3;
use std::f64::consts::{PI, TAU};

pub const TABLES: [&str; 5] = ["dining", "round", "side", "coffee", "counter"];
pub const DESKS: [&str; 2] = ["writing", "work"];

pub fn usual(what: &str, kind: &str, style: &str) -> D3 {
    match (what, kind, style) {
        ("desk", "work", "scifi") => [1.80, 0.80, 0.76],
        ("desk", _, "medieval") => [1.30, 0.68, 0.80],
        ("desk", ..) => [1.50, 0.72, 0.75],
        (_, "dining", "medieval") => [2.20, 0.86, 0.76],
        (_, "dining", "worn") => [1.10, 0.74, 0.76],
        (_, "dining", _) => [2.00, 0.95, 0.74],
        (_, "round", _) => [1.10, 1.10, 0.74],
        (_, "side", _) => [0.46, 0.42, 0.56],
        (_, "coffee", "worn") => [1.05, 0.55, 0.42],
        (_, "coffee", _) => [1.15, 0.62, 0.38],
        (_, "counter", "medieval") => [2.40, 0.66, 1.08],
        _ => [2.10, 0.82, 0.94],
    }
}

pub fn table(s: &mut Shop, p: &Piece) {
    match (p.what.as_str(), p.kind.as_str(), p.style.as_str()) {
        ("desk", _, "medieval") => desk_old(s, p),
        ("desk", _, "modern") => desk_modern(s, p),
        ("desk", _, "worn") => desk_pedestal(s, p),
        ("desk", ..) => desk_scifi(s, p),
        (_, "counter", "medieval") => bar_old(s, p),
        (_, "counter", "scifi") => counter_scifi(s, p),
        (_, "counter", st) => counter(s, p, st == "worn"),
        (_, "round", "medieval") => round_old(s, p),
        (_, "round", "scifi") => round_scifi(s, p),
        (_, "round", _) => round_modern(s, p),
        (_, "side", st) => side(s, p, st),
        (_, "coffee", "medieval") | (_, "dining", "medieval") => trestle(s, p),
        (_, "coffee", "modern") => coffee(s, p),
        (_, "dining", "modern") => slab(s, p),
        (_, "dining" | "coffee", "worn") => enamel(s, p),
        _ => holo(s, p),
    }
}

/// A drawer: its front, its sides and floor, and what it is pulled by. The front's middle is at (x, y, z).
#[allow(clippy::too_many_arguments)]
pub fn drawer(s: &mut Shop, name: String, mat: &'static str, x: [f64; 2], z: [f64; 2], y: f64, deep: f64, how: &str) {
    let m = Mover { name, at: [(x[0] + x[1]) / 2., y, (z[0] + z[1]) / 2.], axis: [0., -1., 0.], slides: true, most: deep * 0.72 };
    let (w, h) = (x[1] - x[0], z[1] - z[0]);
    let c = (x[0] + x[1]) / 2.;
    let zc = (z[0] + z[1]) / 2.;
    s.moves(m, |s| {
        let g = 0.002;
        match how {
            "old" => { s.framed(mat, [x[0] + g, z[0] + g], [x[1] - g, z[1] - g], y - 0.004, 0.022, (h * 0.17).clamp(0.012, 0.03)); fielded(s, mat, [x[0] + (h * 0.17).clamp(0.012, 0.03), z[0] + (h * 0.17).clamp(0.012, 0.03)], [x[1] - (h * 0.17).clamp(0.012, 0.03), z[1] - (h * 0.17).clamp(0.012, 0.03)], y + 0.007, 0.008) }
            "worn" => { let o = rr(w - 2. * g, h - 2. * g, 0.003, 2); s.on(turned([c, y - 0.006, zc], [90., 0., 0.]), |s| s.plate(mat, &o, -0.024, 0., 0.004, 0.001)) }
            "scifi" => {
                // A front in two: the dark part above, with the grip in it, and a white one below that says what is inside.
                let (lo, hi) = ([x[0] + g, z[0] + g], [x[1] - g, z[1] - g]);
                let cut = hi[1] - ((hi[1] - lo[1]) * 0.42).clamp(0.036, 0.062);
                s.front(mat, lo, [hi[0], cut - 0.0015], y - 0.004, 0.022, 0.005, 0.0028);
                s.front("Panel2", [lo[0], cut + 0.0015], hi, y - 0.004, 0.022, 0.005, 0.0028);
                s.front("Dark", [lo[0] + 0.004, cut - 0.004], [hi[0] - 0.004, cut + 0.004], y + 0.002, 0.012, 0., 0.);
                let tall = cut - lo[1];
                s.front("Lacquer", [hi[0] - 0.022, lo[1] + tall * 0.22], [hi[0] - 0.012, cut - tall * 0.22], y - 0.0048, 0.002, 0., 0.);
                if s.level() == 0 && tall > 0.045 { super::case::printed(s, "Panel2", "Panel", [lo[0] + 0.018, lo[1] + tall * 0.34], (tall * 0.30).min(0.022), y - 0.0043) }
            }
            _ => { let o = rr(w - 2. * g, h - 2. * g, 0.0015, 1); s.on(turned([c, y - 0.002, zc], [90., 0., 0.]), |s| s.plate(mat, &o, -0.019, 0., 0.0012, 0.001)) }
        }
        let inner = match how { "scifi" => "Steel", _ => "Trim" };
        if s.level() < 2 {
            let (a, b, t) = (x[0] + 0.012, x[1] - 0.012, 0.011);
            let (z0, z1) = (z[0] + 0.010, z[1] - 0.022);
            s.board(inner, [a, y + 0.016, z0], [a + t, y + deep, z1]);
            s.board(inner, [b - t, y + 0.016, z0], [b, y + deep, z1]);
            s.board(inner, [a + t, y + deep - t, z0], [b - t, y + deep, z1 - 0.004]);
            s.board(inner, [a + t, y + 0.016, z0 + 0.006], [b - t, y + deep - t, z0 + 0.013]);
        }
        // An old one has its field sunk in a frame, so what is screwed to it lies deeper.
        let up = if how == "scifi" { let hi = z[1] - g; hi - ((hi - z[0] - g) * 0.42).clamp(0.036, 0.062) / 2. } else { zc };
        pull(s, how, c, if how == "old" { y + 0.0012 } else { y - 0.004 }, up, w);
    });
}

/// What a door or a drawer is pulled by, on a face that looks to -y.
pub fn pull(s: &mut Shop, how: &str, x: f64, y: f64, z: f64, w: f64) {
    match how {
        "old" => {
            let l = if w > 0.5 { vec![-w * 0.27, w * 0.27] } else { vec![0.] };
            for dx in l {
                s.on(turned([x + dx, y - 0.002, z + 0.012], [90., 0., 0.]), |s| s.turned("Iron", &[[0.017, 0.], [0.017, 0.0022], [0.010, 0.0035], [0.0065, 0.009], [0., 0.011]], 14));
                let n = 20;
                s.hoop("Iron", &(0..n).map(|i| { let a = TAU * i as f64 / n as f64; [x + dx + 0.021 * a.sin(), y - 0.011 - 0.003 * (1. - a.cos()), z - 0.010 + 0.021 * a.cos()] }).collect::<Vec<D3>>(), 0.0032, 8);
            }
        }
        "worn" => {
            // A cup of pressed tin.
            let n = 10;
            let line = |r: f64, y: f64| -> Vec<D3> { let mut v: Vec<D3> = (0..=n).map(|i| { let a = PI * i as f64 / n as f64; [x - r * 1.5 * a.cos(), y, z - 0.012 + r * a.sin()] }).collect(); v.push([x + r * 1.5, y, z - 0.013]); v.push([x - r * 1.5, y, z - 0.013]); v };
            s.shell("Iron", &[line(0.031, y), line(0.030, y - 0.004), line(0.027, y - 0.014), line(0.019, y - 0.021), line(0.007, y - 0.0235)]);
            for dx in [-0.040, 0.040] { s.stud("Iron", [x + dx, y - 0.001, z - 0.004], [0., -1., 0.], 0.0035, 0.002) }
        }
        "scifi" => {
            let l = (w * 0.32).min(0.16);
            s.on(turned([x, y - 0.0005, z], [90., 0., 0.]), |s| { s.plate("Dark", &cut8(l, 0.026, 0.008), 0., 0.0035, 0.001, 0.); s.plate("Glow", &rr(l * 0.6, 0.0035, 0.0015, 2), 0.0035, 0.0045, 0., 0.) });
        }
        _ => {
            let l = (w * 0.35).clamp(0.06, 0.16);
            s.limb("Brass", &[[x - l / 2., y - 0.024, z], [x + l / 2., y - 0.024, z]], &[[0.0085, 0.0085]; 2], 1., [0., 0., 1.]);
            for sx in [-1., 1.] { s.on(turned([x + sx * l * 0.38, y, z], [90., 0., 0.]), |s| s.turned("Brass", &[[0.0065, 0.], [0.0065, 0.0015], [0.0036, 0.003], [0.0036, 0.022]], 12)) }
        }
    }
}

fn plank_top(s: &mut Shop, w: f64, d: f64, z: f64, t: f64, n: usize) {
    let c = Cut { bevel: 0.006, rough: 0.0022, bulge: 0., grain: 0, knock: 0.18 };
    let was = std::mem::replace(&mut s.cut, c);
    let e = 0.085;
    s.boards("Wood", [-w / 2. + e, -d / 2., z - t], [w / 2. - e, d / 2., z], 1, n, 0.003, 0.);
    // Boards across its ends keep it flat, pegged.
    for sx in [-1., 1.] {
        let (a, b) = if sx < 0. { (-w / 2., -w / 2. + e - 0.002) } else { (w / 2. - e + 0.002, w / 2.) };
        s.board("Wood", [a, -d / 2. - 0.004, z - t - 0.002], [b, d / 2. + 0.004, z + 0.001]);
        for k in 0..n { let y = -d / 2. + d * (k as f64 + 0.5) / n as f64; s.stud("Trim", [sx * (w / 2. - e * 0.5), y, z + 0.001], [0., 0., 1.], 0.0075, 0.0018) }
    }
    s.cut = was;
}

fn trestle(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let t = 0.052;
    plank_top(s, w, d, h, t, if d > 0.7 { 4 } else { 3 });
    let z1 = h - t;
    for sx in [-1., 1.] {
        let x = sx * (w / 2. - 0.42 * (w / 2.2).min(1.));
        // A slab cut like a vase, on a foot and under a bearer.
        let half = d * 0.29;
        let n = 26;
        let prof = |t: f64| -> f64 { let q = |a: f64, w: f64| (-((t - a) / w).powi(2)).exp(); half * (0.62 + 0.38 * (2. * t - 1.).powi(2) + 0.24 * q(0.52, 0.12) - 0.14 * q(0.30, 0.07) - 0.12 * q(0.74, 0.07)) };
        let (a, b) = (0.075, z1 - 0.065);
        let mut o: Vec<[f64; 2]> = (0..=n).map(|i| { let q = i as f64 / n as f64; [prof(q), a + (b - a) * q] }).collect();
        o.extend((0..=n).rev().map(|i| { let q = i as f64 / n as f64; [-prof(q), a + (b - a) * q] }));
        s.on(turned([x - 0.029, 0., 0.], [90., 0., 90.]), |s| s.plate("Wood", &o, 0., 0.058, 0.005, 0.005));
        let f = d * 0.43;
        let foot = vec![[-f, 0.], [-f * 0.62, 0.], [-f * 0.55, 0.018], [f * 0.55, 0.018], [f * 0.62, 0.], [f, 0.], [f, 0.030], [f * 0.86, 0.062], [f * 0.5, 0.082], [-f * 0.5, 0.082], [-f * 0.86, 0.062], [-f, 0.030]];
        s.on(turned([x - 0.042, 0., 0.], [90., 0., 90.]), |s| s.plate("Wood", &foot, 0., 0.084, 0.005, 0.005));
        let f = d * 0.45;
        let head = vec![[-f, z1], [-f, z1 - 0.022], [-f * 0.8, z1 - 0.068], [f * 0.8, z1 - 0.068], [f, z1 - 0.022], [f, z1]];
        s.on(turned([x - 0.038, 0., 0.], [90., 0., 90.]), |s| s.plate("Wood", &head, 0., 0.076, 0.004, 0.004));
        // The end of the rail comes through, with a wedge in it.
        s.block("Trim", [x + sx * 0.052 - 0.010, -0.014, h * 0.32 - 0.052], [x + sx * 0.052 + 0.010, 0.014, h * 0.32 + 0.098], &Cut { bevel: 0.003, ..s.cut });
    }
    let l = w / 2. - 0.42 * (w / 2.2).min(1.) + 0.10;
    s.block("Wood", [-l, -0.024, h * 0.32 - 0.052], [l, 0.024, h * 0.32 + 0.052], &Cut { bevel: 0.006, rough: 0.002, ..s.cut });
}

fn round_old(s: &mut Shop, p: &Piece) {
    let [w, _, h] = p.size;
    let r = w / 2.;
    let t = 0.045;
    // Planks sawn to a round, battens under them.
    let n = 5;
    for i in 0..n {
        let (a, b) = (-r + 2. * r * i as f64 / n as f64 + if i > 0 { 0.0014 } else { 0. }, -r + 2. * r * (i + 1) as f64 / n as f64 - if i + 1 < n { 0.0014 } else { 0. });
        let m = 14;
        let x = |y: f64| (r * r - y * y).max(0.0009).sqrt();
        let mut o: Vec<[f64; 2]> = (0..=m).map(|k| { let y = a + (b - a) * k as f64 / m as f64; [x(y), y] }).collect();
        o.extend((0..=m).rev().map(|k| { let y = a + (b - a) * k as f64 / m as f64; [-x(y), y] }));
        let up = s.w.d.from(-0.001, 0.001);
        s.plate("Wood", &o, h - t + up, h + up, 0.005, 0.005);
    }
    for x in [-r * 0.5, r * 0.5] { s.board("Wood", [x - 0.045, -r * 0.80, h - t - 0.035], [x + 0.045, r * 0.80, h - t]); for k in 0..5 { let y = -r * 0.72 + 1.44 * r * k as f64 / 4.; s.stud("Iron", [x, y, h + 0.0005], [0., 0., 1.], 0.0075, 0.0025) } }
    // A turned pillar on three clawed legs.
    let z1 = h - t - 0.074;
    s.board("Wood", [-r * 0.60, -0.050, h - t - 0.076], [r * 0.60, 0.050, h - t - 0.034]);
    let up = |z: f64| 0.300 + (z - 0.300) * (z1 - 0.300) / 0.340;
    let line = s.runs(&[
        &[[0.050, 0.140], [0.069, 0.143], [0.077, 0.154], [0.078, 0.170]],
        &[[0.078, 0.268], [0.0765, 0.281], [0.068, 0.291], [0.053, 0.297]],
        &[[0.050, up(0.302)], [0.0595, up(0.307)], [0.0640, up(0.3182)], [0.0595, up(0.329)], [0.050, up(0.334)]],
        &[[0.0440, up(0.337)], [0.0445, up(0.352)], [0.0520, up(0.392)], [0.0700, up(0.446)], [0.0800, up(0.494)], [0.0735, up(0.540)], [0.0560, up(0.576)], [0.0490, up(0.590)]],
        &[[0.050, up(0.592)], [0.0580, up(0.5955)], [0.0610, up(0.603)], [0.0580, up(0.6105)], [0.050, up(0.614)]],
        &[[0.0470, up(0.616)], [0.0530, up(0.6235)], [0.0660, up(0.6295)], [0.0850, up(0.6310)]],
        &[[0.085, z1 - 0.0085], [0.085, z1]],
    ]);
    s.turned("Wood", &line, 44);
    for k in 0..3 { let a = TAU * k as f64 / 3. + PI / 2.; let (c, q) = (a.cos(), a.sin()); s.limb("Wood", &[[c * 0.055, q * 0.055, 0.235], [c * r * 0.36, q * r * 0.36, 0.205], [c * r * 0.60, q * r * 0.60, 0.075], [c * r * 0.76, q * r * 0.76, 0.024]], &[[0.050, 0.092], [0.048, 0.070], [0.046, 0.050], [0.056, 0.046]], 0.45, [0., 0., 1.]) }
}

fn slab(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let n = 5;
    // Staves glued up to one top, its edge drawn in below.
    for k in 0..n {
        let (a, b) = (-d / 2. + d * k as f64 / n as f64, -d / 2. + d * (k + 1) as f64 / n as f64);
        let edge = |y: f64, out: f64, c: f64| -> f64 { let e = (d / 2. - y.abs()).max(0.); (w / 2. - out) - if e < c { c - (c * c - (c - e).powi(2)).max(0.).sqrt() } else { 0. } };
        let m = 8;
        let line = |z: f64, out: f64| -> Vec<D3> {
            let ys: Vec<f64> = (0..=m).map(|i| (a + (b - a) * i as f64 / m as f64).clamp(-d / 2. + out, d / 2. - out)).collect();
            let mut v: Vec<D3> = ys.iter().map(|y| [edge(*y, out, 0.045), *y, z]).collect();
            v.extend(ys.iter().rev().map(|y| [-edge(*y, out, 0.045), *y, z]));
            v
        };
        s.shell("Wood", &[line(h - 0.034, 0.016), line(h - 0.024, 0.005), line(h - 0.012, 0.0008), line(h - 0.006, 0.0002), line(h - 0.002, 0.0012), line(h, 0.0036)]);
    }
    let (x, y) = (w / 2. - 0.13, d / 2. - 0.10);
    for sx in [-1., 1.] { for sy in [-1., 1.] { s.limb("Wood", &[[sx * (x + 0.055), sy * (y + 0.035), 0.], [sx * x, sy * y, h - 0.034]], &[[0.026, 0.026], [0.054, 0.054]], 1., [0., 1., 0.]); s.on(turned([sx * (x + 0.0545), sy * (y + 0.0345), 0.], [0., 0., 0.]), |s| s.turned("Brass", &[[0.0135, 0.], [0.0142, 0.002], [0.0162, 0.050], [0.0155, 0.052]], 20)) } }
    for sy in [-1., 1.] { s.limb("Wood", &[[-x, sy * (y - 0.002), h - 0.066], [x, sy * (y - 0.002), h - 0.066]], &[[0.022, 0.064]; 2], 0.35, [0., 0., 1.]) }
    for sx in [-1., 1.] { s.limb("Wood", &[[sx * (x - 0.002), -y, h - 0.066], [sx * (x - 0.002), y, h - 0.066]], &[[0.022, 0.064]; 2], 0.35, [0., 0., 1.]) }
}

fn round_modern(s: &mut Shop, p: &Piece) {
    let [w, _, h] = p.size;
    let r = w / 2.;
    let worn = p.style == "worn";
    let n = s.seg(72);
    let line = |z: f64, by: f64| -> Vec<D3> { disc(r - by, n).iter().map(|q| [q[0], q[1], z]).collect() };
    if worn {
        // The enamel rolls over the edge and down behind the band.
        let mut o = vec![line(h - 0.032, 0.004), line(h - 0.030, 0.0005)];
        o.extend((0..=5).map(|k| { let a = f64::from(k) * std::f64::consts::FRAC_PI_2 / 5.; line(h - 0.011 + 0.011 * a.sin(), 0.011 * (1. - a.cos())) }));
        s.shell("Enameltop", &o);
        s.shell("Steel", &[line(h - 0.031, -0.0005), line(h - 0.029, -0.0025), line(h - 0.0165, -0.0025), line(h - 0.0145, -0.0005)]);
    } else { s.shell("Stone", &[line(h - 0.022, 0.022), line(h - 0.014, 0.008), line(h - 0.006, 0.0008), line(h - 0.002, 0.0008), line(h, 0.003)]) }
    let m = if worn { "Iron" } else { "Panel" };
    let line = s.runs(&[
        &[[r * 0.500, 0.], [r * 0.506, 0.003], [r * 0.500, 0.007]],
        &[[r * 0.490, 0.009], [r * 0.390, 0.018], [r * 0.270, 0.034], [r * 0.170, 0.064], [r * 0.110, 0.115], [0.043, 0.190], [0.034, 0.290], [0.0325, 0.380], [0.036, 0.470], [0.046, 0.555], [0.066, 0.622], [0.098, h - 0.063], [0.138, h - 0.038], [0.160, h - 0.030]],
        &[[0.160, h - 0.030], [0.160, h - 0.022]],
    ]);
    s.turned(m, &line, 56);
}

fn coffee(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    s.plate("Glass", &rr(w, d, 0.06, s.seg(9)), h - 0.012, h, 0.003, 0.003);
    let (x, y) = (w / 2. - 0.09, d / 2. - 0.08);
    for sx in [-1., 1.] { for sy in [-1., 1.] { s.limb("Wood", &[[sx * (x + 0.045), sy * (y + 0.03), 0.], [sx * x, sy * y, h * 0.55], [sx * (x + 0.012), sy * (y + 0.008), h - 0.014]], &[[0.022, 0.022], [0.038, 0.038], [0.024, 0.024]], 1., [0., 1., 0.]); s.on(at([sx * (x + 0.012), sy * (y + 0.008), h - 0.0145]), |s| s.turned("Rubber", &[[0.010, 0.], [0.010, 0.0024]], 14)) } }
    for sy in [-1., 1.] { s.limb("Wood", &[[-x, sy * y, h * 0.52], [x, sy * y, h * 0.52]], &[[0.018, 0.034]; 2], 0.6, [0., 0., 1.]) }
    for sx in [-1., 1.] { s.limb("Wood", &[[sx * x, -y, h * 0.52], [sx * x, y, h * 0.52]], &[[0.018, 0.034]; 2], 0.6, [0., 0., 1.]) }
    let n = 12;
    for k in 0..n { let u = -x + 0.03 + (2. * x - 0.06) * k as f64 / (n - 1) as f64; s.limb("Wood", &[[u, -y, h * 0.52 + 0.012], [u, y, h * 0.52 + 0.012]], &[[0.022, 0.010]; 2], 0.4, [0., 0., 1.]) }
    // Two books left on the slats.
    s.on(turned([-0.22, 0.10, h * 0.52 + 0.0175], [0., 0., 12.]), |s| { s.on(turned([0., 0., 0.], [0., 90., 0.]), |s| s.on(at([-0.032, -0.11, 0.]), |s| s.book(0.032, 0.21, 0.29))) });
    s.on(turned([-0.21, 0.11, h * 0.52 + 0.050], [0., 0., -9.]), |s| { s.on(turned([0., 0., 0.], [0., 90., 0.]), |s| s.on(at([-0.022, -0.10, 0.]), |s| s.book(0.022, 0.17, 0.24))) });
}

fn side(s: &mut Shop, p: &Piece, st: &str) {
    let [w, d, h] = p.size;
    let how = match st { "medieval" => "old", s => s };
    let main = match st { "worn" => "Painted", "scifi" => "Panel", _ => "Wood" };
    let (x, y) = (w / 2., d / 2.);
    match st {
        "medieval" => {
            let l = 0.044;
            for sx in [-1., 1.] { for sy in [-1., 1.] { turned_leg(s, "Wood", [sx * (x - 0.034), sy * (y - 0.034)], 0., h - 0.028, l) } }
            let i = x - 0.055;
            for sx in [-1., 1.] { s.board("Wood", [sx * (x - 0.034) - 0.010, -y + 0.055, h - 0.155], [sx * (x - 0.034) + 0.010, y - 0.055, h - 0.028]); s.board("Wood", [sx * (x - 0.034) - 0.012, -y + 0.055, 0.075], [sx * (x - 0.034) + 0.012, y - 0.055, 0.108]) }
            s.board("Wood", [-i, y - 0.046, h - 0.155], [i, y - 0.026, h - 0.028]);
            s.board("Wood", [-i, -y + 0.024, h - 0.160], [i, -y + 0.044, h - 0.150]);
            s.boards("Wood", [-i - 0.012, -y + 0.030, 0.108], [i + 0.012, y - 0.030, 0.124], 1, 3, 0.002, 0.);
            s.boards("Wood", [-x, -y, h - 0.028], [x, y, h], 1, 3, 0.002, 0.);
            drawer(s, "Drawer".into(), "Wood", [-i, i], [h - 0.149, h - 0.030], -y + 0.024, d - 0.08, how);
        }
        "scifi" => {
            s.plate("Dark", &cut8(w - 0.10, d - 0.10, 0.05), 0., 0.05, 0.003, 0.);
            s.plate("Panel", &cut8(w, d, 0.045), 0.05, 0.075, 0.006, 0.006);
            for sx in [-1., 1.] { s.soft_box("Panel", [sx * (x - 0.012) - 0.012, -y + 0.045, 0.074], [sx * (x - 0.012) + 0.012, y - 0.045, h - 0.045], 0.004, 0.003) }
            // Lined with the second tone, slots for air in its back, a mat and a cell that charges there.
            s.soft_box("Panel2", [-x + 0.022, y - 0.055, 0.074], [x - 0.022, y - 0.040, h - 0.045], 0.002, 0.002);
            for sx in [-1., 1.] { let a = sx * (x - 0.0245); s.soft_box("Panel2", [a - 0.0012, -y + 0.056, 0.074], [a + 0.0012, y - 0.054, 0.303], 0., 0.) }
            s.soft_box("Panel2", [-x + 0.022, -y + 0.048, 0.302], [x - 0.022, y - 0.054, 0.314], 0.002, 0.002);
            for k in 0..5 { let z = 0.20 + 0.016 * f64::from(k); s.front("Dark", [-x * 0.42, z], [x * 0.42, z + 0.006], y - 0.0554, 0.001, 0.003, 0.) }
            s.soft_box("Rubber", [-x + 0.040, -y + 0.070, 0.0745], [x - 0.040, y - 0.075, 0.0775], 0.012, 0.001);
            if s.level() < 2 { s.on(at([-x * 0.36, 0.02, 0.0775]), |s| super::case::canister(s, 0.80)); s.on(at([x * 0.24, 0., 0.0775]), |s| { s.plate("Lacquer", &cut8(0.150, 0.110, 0.014), 0., 0.075, 0.005, 0.003); s.plate("Panel2", &cut8(0.153, 0.113, 0.014), 0.028, 0.046, 0.001, 0.001) }) }
            // Each side: a plate let in, with a joint round it.
            for sx in [-1., 1.] { let a = sx * x; s.soft_box("Panel2", [a.min(a - sx * 0.003), -y + 0.085, 0.115], [a.max(a + sx * 0.0016), y - 0.085, h * 0.52], 0.010, 0.001); s.soft_box("Lacquer", [a.min(a + sx * 0.0012), -y + 0.085, h * 0.52 + 0.010], [a.max(a + sx * 0.0012), y - 0.085, h * 0.52 + 0.017], 0., 0.) }
            s.plate("Panel", &cut8(w, d, 0.045), h - 0.046, h - 0.010, 0.006, 0.006);
            s.plate("Dark", &cut8(w - 0.06, d - 0.06, 0.036), h - 0.010, h - 0.004, 0.002, 0.);
            s.on(at([0., -y - 0.0005, h - 0.028]), |s| s.soft_box("Glow", [-w * 0.32, -0.0015, -0.003], [w * 0.32, 0.0015, 0.003], 0., 0.));
            drawer(s, "Drawer".into(), "Panel", [-x + 0.026, x - 0.026], [0.316, h - 0.049], -y + 0.050, d - 0.12, how);
        }
        _ => {
            let t = 0.018;
            let (z0, z1) = (0.17, h - 0.02);
            for sx in [-1., 1.] { for sy in [-1., 1.] { if st == "worn" { s.on(at([sx * (x - 0.035), sy * (y - 0.035), 0.]), |s| s.turned(main, &[[0.011, 0.], [0.015, 0.02], [0.013, 0.05], [0.020, 0.09], [0.022, 0.12], [0.017, 0.14], [0.021, 0.155], [0.021, z0 + 0.004]], 18)) } else { s.limb(main, &[[sx * (x - 0.02), sy * (y - 0.02), 0.], [sx * (x - 0.05), sy * (y - 0.05), z0 + 0.004]], &[[0.017, 0.017], [0.032, 0.032]], 1., [0., 1., 0.]) } } }
            for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; s.board(main, [a, -y, z0], [b, y, z1]) }
            s.board(main, [-x + t, -y, z0], [x - t, y - 0.012, z0 + t]);
            s.board(main, [-x + t, -y + 0.02, z0 + (z1 - z0) * 0.47], [x - t, y - 0.012, z0 + (z1 - z0) * 0.47 + 0.014]);
            s.board(main, [-x + t, y - 0.012, z0], [x - t, y - 0.004, z1]);
            s.soft_box(main, [-x - 0.008, -y - 0.012, z1], [x + 0.008, y, h], 0.006, 0.005);
            let m = z0 + (z1 - z0) * 0.47 + 0.014;
            if st == "worn" { // Its lower drawer is lost.
                drawer(s, "Drawer".into(), main, [-x + t, x - t], [m, z1], -y, d - 0.05, how)
            } else { for (k, z) in [[z0 + t, m - 0.014], [m, z1]].into_iter().enumerate() { drawer(s, format!("Drawer{}", k + 1), main, [-x + t, x - t], z, -y, d - 0.05, how) } }
        }
    }
}

fn enamel(s: &mut Shop, p: &Piece) {
    // A kitchen table with an enamelled top, chipped, and one drawer.
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    s.soft_box("Enamel", [-x, -y, h - 0.020], [x, y, h], 0.035, 0.009);
    let l = 0.050;
    for sx in [-1., 1.] { for sy in [-1., 1.] {
        let (a, b) = (sx * (x - 0.075), sy * (y - 0.075));
        s.block("Painted", [a - l / 2., b - l / 2., h - 0.16], [a + l / 2., b + l / 2., h - 0.019], &Cut { bevel: 0.003, ..s.cut });
        s.on(at([a, b, 0.]), |s| { let z = h - 0.158; s.turned("Painted", &[[0.012, 0.], [0.015, 0.012], [0.014, 0.05], [0.017, 0.11], [0.019, 0.13], [0.014, 0.15], [0.016, 0.17], [0.022, z * 0.62], [0.024, z * 0.80], [0.017, z * 0.88], [0.023, z * 0.92], [0.023, z * 0.95], [0.017, z * 0.975], [0.024, z]], 20) });
    } }
    let (i, j) = (x - 0.10, y - 0.10);
    for sx in [-1., 1.] { s.board("Painted", [sx * (x - 0.066) - 0.010, -j, h - 0.125], [sx * (x - 0.066) + 0.010, j, h - 0.019]) }
    s.board("Painted", [-i, y - 0.076, h - 0.125], [i, y - 0.056, h - 0.019]);
    let k = 0.21;
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-i, -k) } else { (k, i) }; s.board("Painted", [a, -y + 0.056, h - 0.125], [b, -y + 0.076, h - 0.019]) }
    s.board("Painted", [-k, -y + 0.056, h - 0.125], [k, -y + 0.076, h - 0.116]);
    drawer(s, "Drawer".into(), "Painted", [-k, k], [h - 0.116, h - 0.022], -y + 0.057, d * 0.62, "worn");
}

fn holo(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let c = d * 0.24;
    let low = p.kind == "coffee";
    s.plate("Dark", &cut8(w * 0.52, d * 0.52, c * 0.5), 0., 0.030, 0.004, 0.);
    s.plate("Panel", &cut8(w * 0.46, d * 0.44, c * 0.42), 0.030, 0.046, 0.005, 0.);
    // Its foot: two blades and a light between.
    let z1 = h - 0.095;
    for sx in [-1., 1.] {
        let x = sx * w * 0.13;
        let o: Vec<[f64; 2]> = vec![[-d * 0.20, 0.044], [d * 0.20, 0.044], [d * 0.15, z1 * 0.5], [d * 0.27, z1], [-d * 0.27, z1], [-d * 0.15, z1 * 0.5]];
        s.on(turned([x - 0.035, 0., 0.], [90., 0., 90.]), |s| s.plate("Panel", &o, 0., 0.070, 0.010, 0.010));
        let o: Vec<[f64; 2]> = o.iter().map(|q| [q[0] * 0.72, 0.044 + (q[1] - 0.044) * 0.84 + (z1 - 0.044) * 0.08]).collect();
        s.on(turned([if sx > 0. { x + 0.033 } else { x - 0.039 }, 0., 0.], [90., 0., 90.]), |s| s.plate(if low { "Panel2" } else { "Dark" }, &o, 0., 0.006, 0.002, 0.002));
    }
    s.soft_box(if low { "Panel2" } else { "Dark" }, [-w * 0.10, -d * 0.09, 0.044], [w * 0.10, d * 0.09, z1], 0.012, 0.004);
    // Slots of light in its core, a bar between each.
    for sy in [-1., 1.] { for k in 0..4 { let u = w * 0.10 * 0.62 * (2. * k as f64 / 3. - 1.); s.soft_box("Tube", [u - 0.004, sy * d * 0.09 - 0.002, z1 * if low { 0.35 } else { 0.22 }], [u + 0.004, sy * d * 0.09 + 0.002, z1 * 0.86], 0., 0.) } }
    s.plate("Dark", &cut8(w * 0.80, d * 0.72, c * 0.8), z1, z1 + 0.030, 0.004, 0.004);
    if low { thin_rim(s, [w, d, h], c) } else { s.plate("Panel", &cut8(w, d, c), z1 + 0.030, h - 0.012, 0.016, 0.022) }
    // A dark seal keeps the line of light off the white of the rim.
    s.plate("Dark", &cut8(w - 0.080, d - 0.080, c - 0.025), h - 0.0125, h - 0.0108, 0., 0.);
    s.plate("Tube", &cut8(w - 0.096, d - 0.096, c - 0.030), h - 0.012, h - 0.0095, 0., 0.);
    s.plate("Map", &cut8(w - 0.110, d - 0.110, c - 0.034), h - 0.0095, h - 0.004, 0.002, 0.);
    for sx in [-1., 1.] { for sy in [-1., 1.] { s.on(at([sx * (w / 2. - 0.028), sy * (d / 2. - c - 0.02), h - 0.012]), |s| s.turned("Steel", &[[0.0085, 0.], [0.0085, 0.003], [0.007, 0.0045], [0.004, 0.0045], [0.004, 0.0015]], 6)) } }
}

/// The rim of the low one: thin, in three shells with a dark joint between each two, its edges cut and not rounded, over a
/// dark tray that stays back; a mark and a few strokes of print on its front.
fn thin_rim(s: &mut Shop, [w, d, h]: D3, c: f64) {
    let (x, y) = (w / 2., d / 2.);
    s.plate("Dark", &cut8(w * 0.93, d * 0.88, c * 0.90), h - 0.066, h - 0.040, 0.002, 0.014);
    s.plate("Dark", &cut8(w - 0.012, d - 0.012, c - 0.004), h - 0.041, h - 0.0135, 0., 0.);
    let (g, gap) = (x * 0.42, 0.0028);
    let shells: [Vec<[f64; 2]>; 3] = [
        vec![[-x + c, -y], [-g, -y], [-g, y], [-x + c, y], [-x, y - c], [-x, -y + c]],
        vec![[-g + gap, -y], [g - gap, -y], [g - gap, y], [-g + gap, y]],
        vec![[g, -y], [x - c, -y], [x, -y + c], [x, y - c], [x - c, y], [g, y]],
    ];
    for o in &shells {
        let line = |by: f64, z: f64| -> Vec<D3> { super::shop::inset(o, by).iter().map(|q| [q[0], q[1], z]).collect() };
        s.shell("Panel", &[line(0.0050, h - 0.040), line(0.0004, h - 0.0354), line(0., h - 0.0345), line(0., h - 0.0205), line(0.0006, h - 0.0192), line(0.0068, h - 0.0126), line(0.0080, h - 0.0120)]);
    }
    let u = g + 0.050;
    s.front("Lacquer", [u, h - 0.0305], [u + 0.034, h - 0.0245], -y - 0.0004, 0.002, 0.0008, 0.0002);
    if s.level() > 0 { return }
    for (k, wide) in [0.0030, 0.0012, 0.0012, 0.0045, 0.0012, 0.0026].into_iter().enumerate() {
        let a = u + 0.041 + k as f64 * 0.0062;
        s.front("Dark", [a, h - 0.0305], [a + wide, h - 0.0245], -y - 0.0003, 0.002, 0., 0.);
    }
}

fn round_scifi(s: &mut Shop, p: &Piece) {
    let [w, _, h] = p.size;
    let r = w / 2.;
    s.turned("Dark", &[[r * 0.56, 0.], [r * 0.57, 0.006], [r * 0.55, 0.026]], 56);
    let line = s.runs(&[
        &[[r * 0.500, 0.026], [r * 0.506, 0.032], [r * 0.495, 0.040]],
        &[[r * 0.480, 0.043], [r * 0.390, 0.053], [r * 0.300, 0.072], [r * 0.235, 0.108], [r * 0.203, 0.165], [r * 0.191, h * 0.33], [r * 0.190, h * 0.43], [r * 0.197, h * 0.55], [r * 0.222, h * 0.68], [r * 0.270, h * 0.78], [r * 0.345, h - 0.105], [r * 0.460, h - 0.062]],
        &[[r * 0.460, h - 0.060]],
    ]);
    s.turned("Panel", &line, 56);
    s.turned("Glow", &[[r * 0.1905, h * 0.40], [r * 0.198, h * 0.403], [r * 0.198, h * 0.425], [r * 0.1905, h * 0.428]], 56);
    s.turned("Dark", &[[r * 0.94, h - 0.060], [r * 0.99, h - 0.054], [r, h - 0.045], [r, h - 0.018], [r * 0.985, h - 0.008], [r * 0.965, h - 0.006]], 72);
    s.turned("Panel", &[[r * 0.964, h - 0.007], [r * 0.960, h - 0.001], [r * 0.88, h], [r * 0.60, h], [r * 0.595, h - 0.003]], 72);
    s.turned("Glow", &[[r * 0.594, h - 0.006], [r * 0.594, h - 0.002], [r * 0.575, h - 0.002], [r * 0.575, h - 0.006]], 72);
    s.turned("Map", &[[r * 0.574, h - 0.006], [r * 0.574, h - 0.0012], [r * 0.565, h - 0.0005]], 64);
    for k in 0..6 { let a = TAU * (k as f64 + 0.5) / 6.; s.limb("Dark", &[[a.cos() * r * 0.62, a.sin() * r * 0.62, h + 0.0002], [a.cos() * r * 0.955, a.sin() * r * 0.955, h + 0.0002]], &[[0.004, 0.0012]; 2], 0.2, [0., 0., 1.]) }
}

fn bar_old(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let t = 0.062;
    s.boards("Wood", [-x, -y - 0.05, h - t], [x, y, h], 1, 3, 0.003, 0.004);
    // Its front, frames and panels between posts, on a plinth.
    let n = ((w / 0.62).round() as usize).max(2);
    let f = -y + 0.05;
    s.board("Wood", [-x + 0.03, f - 0.030, 0.], [x - 0.03, f + 0.035, 0.115]);
    s.board("Wood", [-x + 0.03, f - 0.012, h - t - 0.105], [x - 0.03, f + 0.028, h - t]);
    for k in 0..=n {
        let u = -x + 0.075 + (w - 0.15) * k as f64 / n as f64;
        s.block("Wood", [u - 0.045, f - 0.020, 0.112], [u + 0.045, f + 0.032, h - t - 0.10], &Cut { bevel: 0.005, ..s.cut });
        // Brackets under the board that people lean on.
        let o: Vec<[f64; 2]> = vec![[f - 0.018, h - t - 0.22], [f - 0.018, h - t], [-y - 0.035, h - t], [-y - 0.030, h - t - 0.030], [f - 0.050, h - t - 0.075], [f - 0.030, h - t - 0.13]];
        s.on(turned([u - 0.022, 0., 0.], [90., 0., 90.]), |s| s.plate("Wood", &o, 0., 0.044, 0.004, 0.004));
        s.stud("Iron", [u, f - 0.020, 0.16], [0., -1., 0.], 0.008, 0.004);
        s.stud("Iron", [u, f - 0.020, h - t - 0.27], [0., -1., 0.], 0.008, 0.004);
        if k < n {
            let v = -x + 0.075 + (w - 0.15) * (k + 1) as f64 / n as f64;
            s.board("Wood", [u + 0.044, f - 0.006, h * 0.47], [v - 0.044, f + 0.026, h * 0.47 + 0.07]);
            fielded(s, "Wood", [u + 0.044, 0.113], [v - 0.044, h * 0.47 + 0.001], f + 0.006, 0.012);
            fielded(s, "Wood", [u + 0.044, h * 0.47 + 0.069], [v - 0.044, h - t - 0.104], f + 0.006, 0.012);
        }
    }
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x + 0.03, -x + 0.055) } else { (x - 0.055, x - 0.03) }; s.boards("Wood", [a, f + 0.03, 0.], [b, y - 0.02, h - t], 1, 3, 0.002, 0.) }
    // Behind it, a shelf with what is poured from.
    s.boards("Wood", [-x + 0.055, f + 0.035, h * 0.42], [x - 0.055, y - 0.04, h * 0.42 + 0.025], 1, 3, 0.002, 0.);
    // The rail for feet.
    let z = 0.17;
    let end = x - 0.10;
    s.bar("Brass", &[[-end, f - 0.115, z], [0., f - 0.115, z], [end, f - 0.115, z]], 0.017, 18);
    for sx in [-1., 1.] { s.on(turned([sx * end, f - 0.115, z], [0., sx * 90., 0.]), |s| s.turned("Brass", &[[0.0165, -0.004], [0.021, -0.002], [0.022, 0.004], [0.017, 0.013], [0.008, 0.018], [0., 0.019]], 18)) }
    // Each post holds it out on an arm from a round plate.
    for k in 0..=n { let u = (-x + 0.075 + (w - 0.15) * k as f64 / n as f64).clamp(-end + 0.03, end - 0.03); s.on(turned([u, f - 0.0195, z - 0.02], [90., 0., 0.]), |s| s.turned("Brass", &[[0.036, 0.], [0.037, 0.003], [0.033, 0.006], [0.018, 0.009], [0.015, 0.014]], 22)); s.taper("Brass", &[[u, f - 0.022, z - 0.02], [u, f - 0.070, z - 0.032], [u, f - 0.115, z - 0.014]], &|t| 0.0135 - 0.002 * t, 12); s.on(turned([u, f - 0.115, z], [0., 90., 0.]), |s| s.turned("Brass", &[[0.0175, -0.014], [0.0215, -0.012], [0.0215, 0.012], [0.0175, 0.014]], 18)) }
}

fn counter(s: &mut Shop, p: &Piece, worn: bool) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let main = if worn { "Painted" } else { "Wood" };
    let t = if worn { 0.035 } else { 0.040 };
    s.soft_box(if worn { "Enamel" } else { "Stone" }, [-x, -y, h - t], [x, y, h], 0.004, 0.003);
    if !worn { for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; s.soft_box("Stone", [a, -y, 0.], [b, y, h - t + 0.0003], 0.003, 0.003) } }
    let (i, f) = (x - t - 0.002, -y + if worn { 0.03 } else { 0.24 });
    s.board("Dark", [-i, f + 0.04, 0.], [i, y - 0.05, 0.09]);
    s.board(main, [-i, f + 0.02, 0.09], [i, y - 0.02, h - t]);
    // Ends of whole boards, from the floor to under the top.
    if worn { for sx in [-1., 1.] { let a = sx * i; let c = Cut { knock: 0., bevel: 0.0025, ..s.cut }; let m = (f + y - 0.02) / 2.; for (v0, v1) in [(f - 0.001, m - 0.0008), (m + 0.0008, y - 0.018)] { s.block(main, [a.min(a + sx * 0.022), v0, 0.], [a.max(a + sx * 0.022), v1, h - t + 0.0006], &c) } } }
    let n = ((w / 0.6).round() as usize).max(2);
    for k in 0..n {
        let (a, b) = (-i + 2. * i * k as f64 / n as f64, -i + 2. * i * (k + 1) as f64 / n as f64);
        if worn { s.framed(main, [a + 0.004, 0.10], [b - 0.004, h - t - 0.012], f, 0.021, 0.060); s.board(main, [a + 0.06, f + 0.010, 0.155], [b - 0.06, f + 0.019, h - t - 0.07]) } else {
            // Upright slats, close together.
            let m = ((b - a) / 0.030).round() as usize;
            for q in 0..m { let u = a + (b - a) * (q as f64 + 0.5) / m as f64; s.soft_box(main, [u - 0.0105, f, 0.09], [u + 0.0105, f + 0.021, h - t - 0.004], 0.002, 0.002) }
        }
    }
}

fn counter_scifi(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    s.board("Dark", [-x + 0.06, -y + 0.12, 0.], [x - 0.06, y - 0.04, 0.10]);
    let side: Vec<[f64; 2]> = vec![[-y + 0.09, 0.10], [y, 0.10], [y, h - 0.05], [-y + 0.05, h - 0.05], [-y + 0.02, h - 0.12], [-y + 0.10, h * 0.45], [-y + 0.05, 0.16]];
    // Plates side by side with a dark joint between them, a second tone at both ends, a plinth of it that runs through.
    let within: Vec<[f64; 2]> = side.iter().map(|q| [q[0] * 0.985, q[1]]).collect();
    // The fold in its front is a channel all along, so that each half is a flat plate.
    let (over, under) = ({ let mut o = side.clone(); o[0] = [-y + 0.0985, h * 0.45 + 0.012]; o[1] = [y, h * 0.45 + 0.012]; o.truncate(5); o }, vec![[-y + 0.09, 0.10], [y, 0.10], [y, h * 0.45 - 0.004], [-y + 0.0995, h * 0.45 - 0.004], [-y + 0.05, 0.16]]);
    s.on(turned([-x, 0., 0.], [90., 0., 90.]), |s| s.plate("Dark", &within, 0.01, w - 0.01, 0., 0.));
    let ends = 0.16;
    let m = (((w - 2. * ends) / 0.7).round() as usize).max(1);
    let mut cuts = vec![0., ends];
    cuts.extend((1..=m).map(|k| ends + (w - 2. * ends) * k as f64 / m as f64));
    cuts.push(w);
    for k in 0..cuts.len() - 1 { let last = k == 0 || k + 2 == cuts.len(); for half in [&over, &under] { s.on(turned([-x, 0., 0.], [90., 0., 90.]), |s| s.plate(if last { "Panel2" } else { "Panel" }, half, cuts[k] + if k > 0 { 0.0018 } else { 0. }, cuts[k + 1] - if last && k > 0 { 0. } else { 0.0018 }, if last { 0.004 } else { 0.0025 }, if last { 0.004 } else { 0.0025 })) } }
    s.on(turned([0., -y + 0.052, 0.155], [90. - 9.8, 0., 0.]), |s| { s.plate("Panel2", &cut8(w - 2. * ends - 0.012, 0.115, 0.012).iter().map(|q| [q[0], q[1] + 0.020]).collect::<Vec<_>>(), -0.012, 0.0062, 0.002, 0.); s.plate("Lacquer", &rr(w - 2. * ends - 0.012, 0.007, 0.001, 1).iter().map(|q| [q[0], q[1] + 0.088]).collect::<Vec<_>>(), -0.010, 0.0052, 0., 0.) });
    s.plate("Dark", &cut8(w + 0.02, d + 0.02, 0.05), h - 0.050, h - 0.035, 0.002, 0.004);
    s.plate("Panel", &cut8(w + 0.03, d + 0.03, 0.055), h - 0.035, h, 0.008, 0.008);
    let n = m;
    for k in 0..m {
        let u = -x + (cuts[k + 1] + cuts[k + 2]) / 2.;
        let wide = cuts[k + 2] - cuts[k + 1];
        s.on(turned([u, -y + 0.0505, h * 0.72], [90. + 9.9, 0., 0.]), |s| {
            s.plate("Dark", &cut8(wide - 0.12, h * 0.24, 0.030).iter().map(|q| [q[0], q[1] + h * 0.02]).collect::<Vec<_>>(), 0., 0.008, 0.002, 0.);
            s.plate("Glow", &rr(wide - 0.26, 0.007, 0.003, 2).iter().map(|q| [q[0], q[1] + h * 0.02]).collect::<Vec<_>>(), 0.008, 0.0095, 0., 0.);
            // Print under it, on the white.
            if s.level() == 0 { s.on(turned([0., -h * 0.165, 0.0026], [-90., 0., 0.]), |s| super::case::printed(s, "Panel2", "Panel", [-wide / 2. + 0.07, 0.], 0.026, 0.)) }
        });
    }
    s.soft_box("Glow", [-x + 0.07, -y + 0.118, 0.092], [x - 0.07, -y + 0.123, 0.099], 0., 0.);
    // Its back is seen when it stands free: a dark foot, and a hatch with a grip for each stretch of its front.
    s.on(turned([0.; 3], [0., 0., 180.]), |s| {
        s.board("Dark", [-x + 0.03, -y - 0.003, 0.10], [x - 0.03, -y + 0.004, 0.165]);
        for k in 0..n {
            let (a, b) = (-x + 0.04 + (w - 0.08) * k as f64 / n as f64, -x + 0.04 + (w - 0.08) * (k + 1) as f64 / n as f64);
            s.cut_front("Dark", [a + 0.004, 0.19], [b - 0.004, h - 0.085], -y - 0.002, 0.006, 0.034, 0.);
            s.cut_front("Panel", [a + 0.010, 0.196], [b - 0.010, h - 0.091], -y - 0.010, 0.012, 0.030, 0.003);
            let c = (a + b) / 2.;
            s.cut_front("Dark", [c - 0.075, h - 0.165], [c + 0.075, h - 0.125], -y - 0.0125, 0.004, 0.010, 0.001);
        }
    });
}

fn desk_old(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let l = 0.056;
    for sx in [-1., 1.] { for sy in [-1., 1.] { turned_leg(s, "Wood", [sx * (x - 0.05), sy * (y - 0.05)], 0., h - 0.032, l) } }
    s.boards("Wood", [-x, -y, h - 0.032], [x, y, h], 1, 4, 0.002, 0.002);
    let (i, j) = (x - 0.077, y - 0.077);
    let z0 = h - 0.175;
    for sx in [-1., 1.] { s.board("Wood", [sx * (x - 0.05) - 0.012, -j, z0], [sx * (x - 0.05) + 0.012, j, h - 0.032]); s.board("Wood", [sx * (x - 0.05) - 0.015, -j, 0.085], [sx * (x - 0.05) + 0.015, j, 0.130]) }
    s.board("Wood", [-i, y - 0.064, z0], [i, y - 0.040, h - 0.032]);
    s.board("Wood", [-x + 0.05, -0.020, 0.088], [x - 0.05, 0.020, 0.127]);
    s.board("Wood", [-i, -y + 0.036, z0 - 0.012], [i, -y + 0.062, z0]);
    for k in 1..3 { let u = -i + 2. * i * k as f64 / 3.; s.board("Wood", [u - 0.012, -y + 0.036, z0], [u + 0.012, -y + 0.062, h - 0.032]) }
    for k in 0..3 { let (a, b) = (-i + 2. * i * k as f64 / 3. + if k > 0 { 0.012 } else { 0. }, -i + 2. * i * (k + 1) as f64 / 3. - if k < 2 { 0.012 } else { 0. }); drawer(s, format!("Drawer{}", k + 1), "Wood", [a, b], [z0, h - 0.034], -y + 0.036, d - 0.14, "old") }
    // A gallery of pigeonholes at its back.
    let (g, zz) = (0.30, 0.235);
    let yy = y - 0.215;
    for (a, b) in [(-x + 0.02, -x + 0.02 + g), (x - 0.02 - g, x - 0.02)] {
        let c = (a + b) / 2.;
        for u in [a, c - 0.005, b - 0.010] { s.board("Wood", [u, yy, h], [u + 0.010, y - 0.022, h + zz]) }
        s.board("Wood", [a, yy, h], [b, y - 0.022, h + 0.010]);
        s.board("Wood", [a, y - 0.032, h], [b, y - 0.022, h + zz]);
        s.board("Wood", [a, yy + 0.004, h + zz * 0.52], [b, y - 0.03, h + zz * 0.52 + 0.009]);
    }
    s.boards("Wood", [-x + 0.006, yy - 0.012, h + zz], [x - 0.006, y - 0.012, h + zz + 0.018], 1, 2, 0.0015, 0.);
}

fn desk_modern(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    s.soft_box("Wood", [-x, -y, h - 0.026], [x, y, h], 0.022, 0.005);
    for sx in [-1., 1.] {
        // A steel frame at each end.
        let u = sx * (x - 0.09);
        s.limb("Steel", &[[u, -y + 0.05, h - 0.036], [u, -y + 0.045, h * 0.5], [u, -y + 0.040, 0.012]], &[[0.026, 0.026]; 2], 0.25, [1., 0., 0.]);
        s.limb("Steel", &[[u, y - 0.05, h - 0.036], [u, y - 0.045, h * 0.5], [u, y - 0.040, 0.012]], &[[0.026, 0.026]; 2], 0.25, [1., 0., 0.]);
        for z in [h - 0.039, 0.013] { s.limb("Steel", &[[u, -y + 0.030, z], [u, y - 0.030, z]], &[[0.026, 0.026]; 2], 0.25, [0., 0., 1.]) }
    }
    s.limb("Steel", &[[-x + 0.09, y - 0.07, h - 0.040], [x - 0.09, y - 0.07, h - 0.040]], &[[0.020, 0.026]; 2], 0.25, [0., 0., 1.]);
    // Two drawers hung under it at one side, from two flat bars that run from frame to frame.
    let (a, b, z0, z1) = (x - 0.60, x - 0.13, h - 0.206, h - 0.026);
    for v in [-y + 0.13, y - 0.17] { s.board("Steel", [-x + 0.085, v - 0.016, h - 0.0315], [x - 0.085, v + 0.016, h - 0.0255]); for u in [a - 0.012, b + 0.012] { s.board("Steel", [u - 0.002, v - 0.016, h - 0.075], [u + 0.002, v + 0.016, h - 0.030]); s.board("Steel", [(u - 0.012).min(u), v - 0.016, h - 0.0335], [u + 0.012, v + 0.016, h - 0.0305]); s.stud("Steel", [u, v, h - 0.062], [if u < (a + b) / 2. { -1. } else { 1. }, 0., 0.], 0.005, 0.0024) } }
    for u in [a, b - 0.014] { s.board("Wood", [u, -y + 0.06, z0], [u + 0.014, y - 0.12, z1]) }
    s.board("Wood", [a + 0.014, -y + 0.06, z0], [b - 0.014, y - 0.12, z0 + 0.014]);
    s.board("Wood", [a + 0.014, y - 0.134, z0 + 0.014], [b - 0.014, y - 0.12, z1]);
    let m = (z0 + 0.014 + z1) / 2.;
    for (k, z) in [[z0 + 0.015, m - 0.001], [m + 0.001, z1 - 0.002]].into_iter().enumerate() { drawer(s, format!("Drawer{}", k + 1), "Wood", [a + 0.015, b - 0.015], z, -y + 0.060, d - 0.22, "modern") }
}

fn desk_pedestal(s: &mut Shop, p: &Piece) {
    // An office desk of the fifties: two stacks of drawers, one missing, a leather top gone dry.
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    s.soft_box("Wood", [-x, -y, h - 0.034], [x, y, h - 0.002], 0.012, 0.007);
    s.soft_box("Leather", [-x + 0.09, -y + 0.07, h - 0.004], [x - 0.09, y - 0.09, h + 0.0004], 0.01, 0.0006);
    let q = 0.42;
    for sx in [-1., 1.] {
        let (a, b) = if sx < 0. { (-x + 0.03, -x + 0.03 + q) } else { (x - 0.03 - q, x - 0.03) };
        s.board("Wood", [a + 0.015, -y + 0.055, 0.], [b - 0.015, y - 0.045, 0.075]);
        for u in [a, b - 0.022] { s.board("Wood", [u, -y + 0.03, 0.073], [u + 0.022, y - 0.02, h - 0.034]) }
        s.board("Wood", [a + 0.022, -y + 0.032, 0.073], [b - 0.022, y - 0.02, 0.093]);
        s.board("Wood", [a + 0.022, y - 0.034, 0.093], [b - 0.022, y - 0.02, h - 0.034]);
        let zs = [0.095, 0.095 + 0.27, 0.095 + 0.27 + 0.155, h - 0.036];
        for k in 0..3 {
            let (z0, z1) = (zs[k] + if k > 0 { 0.008 } else { 0. }, zs[k + 1] - 0.008);
            if k < 2 { s.board("Wood", [a + 0.022, -y + 0.034, zs[k + 1] - 0.008], [b - 0.022, y - 0.06, zs[k + 1] + 0.008]) }
            if sx > 0. && k == 1 { continue }
            drawer(s, format!("Drawer{}{}", if sx < 0. { "L" } else { "R" }, k + 1), "Wood", [a + 0.022, b - 0.022], [z0, z1], -y + 0.033, d - 0.10, "worn");
        }
    }
    s.board("Wood", [-x + 0.03 + q, -y + 0.045, h - 0.115], [x - 0.03 - q, -y + 0.063, h - 0.034]);
    s.board("Wood", [-x + 0.03 + q, y - 0.055, h * 0.35], [x - 0.03 - q, y - 0.037, h - 0.034]);
}

fn desk_scifi(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    // A top that is cut away for whoever sits there, on two shells.
    let o: Vec<[f64; 2]> = vec![[-x + 0.06, -y], [-x * 0.52, -y], [-x * 0.42, -y + 0.13], [x * 0.42, -y + 0.13], [x * 0.52, -y], [x - 0.06, -y], [x, -y + 0.06], [x, y - 0.10], [x - 0.10, y], [-x + 0.10, y], [-x, y - 0.10], [-x, -y + 0.06]];
    s.plate("Panel", &o, h - 0.042, h, 0.007, 0.018);
    let i: Vec<[f64; 2]> = vec![[-x * 0.40, -y + 0.17], [x * 0.40, -y + 0.17], [x * 0.46, -y + 0.25], [x * 0.46, y - 0.26], [-x * 0.46, y - 0.26], [-x * 0.46, -y + 0.25]];
    s.plate("Dark", &i, h - 0.001, h + 0.0015, 0.001, 0.);
    for sx in [-1., 1.] {
        let u = sx * (x - 0.21);
        let side: Vec<[f64; 2]> = vec![[-y + 0.10, 0.06], [y - 0.05, 0.06], [y - 0.02, 0.12], [y - 0.02, h - 0.042], [-y + 0.04, h - 0.042], [-y + 0.04, 0.115]];
        s.on(turned([u - 0.16, 0., 0.], [90., 0., 90.]), |s| s.plate("Panel", &side, 0., 0.32, 0.010, 0.010));
        s.board("Dark", [u - 0.13, -y + 0.13, 0.], [u + 0.13, y - 0.07, 0.062]);
        s.soft_box("Glow", [u - 0.125, -y + 0.127, 0.046], [u + 0.125, -y + 0.131, 0.052], 0., 0.);
        if sx > 0. { for (k, z) in [[0.40, 0.535], [0.545, h - 0.050]].into_iter().enumerate() { drawer(s, format!("Drawer{}", k + 1), "Panel", [u - 0.148, u + 0.148], z, -y + 0.038, d * 0.6, "scifi") } } else {
            s.on(turned([u, -y + 0.040, h * 0.78], [90., 0., 0.]), |s| { s.plate("Dark", &cut8(0.27, 0.20, 0.02), 0., 0.006, 0.002, 0.); });
            for k in 0..5 { s.soft_box("Steel", [u - 0.10, -y + 0.030, h * 0.78 - 0.066 + 0.030 * k as f64], [u + 0.10, -y + 0.035, h * 0.78 - 0.056 + 0.030 * k as f64], 0.002, 0.002) }
        }
        let f = u + sx * 0.16;
        s.on(turned([if sx > 0. { f } else { f - 0.005 }, 0., 0.], [90., 0., 90.]), |s| s.plate("Panel2", &[[-y + 0.15, 0.13], [y - 0.13, 0.13], [y - 0.10, 0.16], [y - 0.10, h - 0.15], [y - 0.13, h - 0.12], [-y + 0.15, h - 0.12], [-y + 0.12, h - 0.15], [-y + 0.12, 0.16]], 0., 0.005, 0.002, 0.002));
        // What the legs are clad in, low down: a hatch of the second tone, a line of colour over it, print.
        let top = if sx > 0. { 0.385 } else { h * 0.60 };
        s.front("Panel2", [u - 0.148, 0.118], [u + 0.148, top - 0.030], -y + 0.0375, 0.006, 0.012, 0.0015);
        s.front("Lacquer", [u - 0.148, top - 0.020], [u + 0.148, top - 0.012], -y + 0.0390, 0.003, 0., 0.);
        if s.level() == 0 { super::case::printed(s, "Panel", "Panel2", [u - 0.125, top - 0.085], 0.030, -y + 0.0370); for (a, b) in [(-1., 0.), (1., 0.), (-1., 1.), (1., 1.)] { s.stud("Steel", [u + a * 0.132, -y + 0.0372, if b > 0. { top - 0.046 } else { 0.134 }], [0., -1., 0.], 0.0045, 0.0016) } }
    }
    s.soft_box("Dark", [-x + 0.37, y - 0.075, h * 0.40], [x - 0.37, y - 0.045, h - 0.042], 0.004, 0.003);
    if p.kind == "work" {
        // Three screens on a bar, a board of keys, a pad.
        s.limb("Dark", &[[-0.60, y - 0.13, h + 0.23], [0., y - 0.10, h + 0.23], [0.60, y - 0.13, h + 0.23]], &[[0.022, 0.040]; 3], 0.4, [0., 0., 1.]);
        s.soft_box("Dark", [-0.05, y - 0.125, h - 0.002], [0.05, y - 0.075, h + 0.25], 0.012, 0.004);
        s.plate("Dark", &cut8(0.34, 0.005, 0.001), h, h + 0.001, 0., 0.);
        for (k, turn) in [(-1., 24.), (0., 0.), (1., -24.)] {
            s.on(turned([k * 0.60, y - 0.175 - k * k * 0.10, h + 0.27], [0., 0., turn]), |s| s.on(turned([0., 0., 0.], [84., 0., 0.]), |s| {
                s.plate("Dark", &cut8(0.575, 0.345, 0.022), -0.022, 0., 0.003, 0.008);
                s.plate("Screen", &cut8(0.555, 0.325, 0.016), 0., 0.0022, 0.0008, 0.);
            }));
        }
        s.on(turned([0., -y + 0.30, h + 0.0015], [3., 0., 0.]), |s| {
            s.plate("Dark", &cut8(0.44, 0.14, 0.018), 0., 0.012, 0.003, 0.);
            for r in 0..4 { let n = 14; for k in 0..n { let u = -0.2 + 0.40 * (k as f64 + 0.5) / n as f64; let v = 0.045 - 0.030 * r as f64; let wide = if r == 3 && (4..10).contains(&k) { if k == 4 { 6. } else { continue } } else { 1. }; let u = if wide > 1. { u + 0.40 / 14. * 2.5 } else { u }; let half = 0.40 / 14. * wide / 2. - 0.0018; s.soft_box(if r == 0 && k == 0 { "Glow" } else { "Rubber" }, [u - half, v - 0.0125, 0.0118], [u + half, v + 0.0125, 0.0165], 0.0018, 0.0014) } }
        });
    }
}
