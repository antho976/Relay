//! What gives light: candles, lanterns, chandeliers, lamps on tables, floors, walls and ceilings. What shines is of
//! its own stuff ("Flame", "Bulb" or "Glow"), so an engine's light goes where it is ([`lights`]).

use super::shop::{at, cut8, rr, turned, Mover, Shop};
use super::Piece;
use relay_mesh::math::D3;
use std::f64::consts::{PI, TAU};

pub const KINDS: [&str; 6] = ["table", "floor", "ceiling", "wall", "candle", "lantern"];

pub fn usual(kind: &str, style: &str) -> D3 {
    match (kind, style) {
        ("floor", _) => [0.46, 0.46, 1.58],
        ("ceiling", "medieval") => [0.90, 0.90, 1.00],
        ("ceiling", "scifi") => [1.20, 0.30, 0.14],
        ("ceiling", _) => [0.46, 0.46, 0.90],
        ("wall", "medieval") => [0.16, 0.24, 0.62],
        ("wall", _) => [0.16, 0.20, 0.34],
        ("candle", _) => [0.30, 0.12, 0.42],
        ("lantern", _) => [0.18, 0.18, 0.36],
        (_, "medieval") => [0.15, 0.15, 0.22],
        _ => [0.32, 0.32, 0.50],
    }
}

/// A wax candle, burnt down some way, with its flame.
pub fn candle(s: &mut Shop, x: f64, y: f64, z: f64, r: f64, h: f64) {
    let h = h * s.w.d.from(0.72, 1.);
    let lean = s.w.d.from(-1.2, 1.2);
    s.on(turned([x, y, z], [lean, -lean * 0.7, 0.]), |s| {
        s.turned("Wax", &[[r * 1.02, 0.], [r, h * 0.3], [r * 0.985, h * 0.8], [r * 1.0, h - 0.004], [r * 0.93, h], [r * 0.80, h - 0.001], [r * 0.60, h - 0.0045], [0., h - 0.006]], 20);
        // Runs of wax down its side.
        if s.level() == 0 { for _ in 0..4 { let a = s.w.d.from(0., TAU); let l = h * s.w.d.from(0.25, 0.85); let q = r * s.w.d.from(0.10, 0.18); let on = |z: f64| [a.cos() * r * 0.98, a.sin() * r * 0.98, z]; s.taper("Wax", &[on(h - 0.001), on(h - l * 0.4), on(h - l * 0.8), on(h - l)], &|t| q * (0.75 + 0.7 * t.powi(3)), 8) } }
        s.bar("Wick", &[[0., 0., h - 0.007], [0.0006, 0., h + 0.004], [0.0026, 0., h + 0.0095]], 0.0009, 6);
        s.shines([0.001, 0., h + 0.024], 6., true);
        s.on(at([0.0015, 0., h + 0.004]), |s| s.turned("Flame", &[[0.0012, 0.], [0.0042, 0.0045], [0.0056, 0.0105], [0.0050, 0.018], [0.0030, 0.027], [0.0011, 0.035], [0., 0.040]], 16));
    });
}

fn shade(s: &mut Shop, r0: f64, r1: f64, z0: f64, z1: f64) {
    // Cloth on two wires, open above and below: a wall with two sides.
    let n = 48;
    let t = 0.0016;
    let ring = |r: f64, z: f64| -> Vec<D3> { (0..s.seg(n)).map(|i| { let a = TAU * i as f64 / s.seg(n) as f64; [r * a.cos(), r * a.sin(), z] }).collect() };
    let lines = vec![ring(r0, z0), ring((r0 + r1) / 2., (z0 + z1) / 2.), ring(r1, z1), ring(r1 - t, z1), ring((r0 + r1) / 2. - t, (z0 + z1) / 2.), ring(r0 - t, z0)];
    s.tube_of("Shade", &lines);
    for (r, z) in [(r0, z0 + 0.002), (r1, z1 - 0.002)] { let c = (0..n).map(|i| { let a = TAU * i as f64 / n as f64; [r * a.cos(), r * a.sin(), z] }).collect::<Vec<D3>>(); s.hoop("Shade", &c, 0.0026, 6) }
    for k in 0..3 { let a = TAU * k as f64 / 3.; s.bar("Brass", &[[0.006 * a.cos(), 0.006 * a.sin(), z1 - 0.030], [r1 * 0.5 * a.cos(), r1 * 0.5 * a.sin(), z1 - 0.026], [(r1 - 0.002) * a.cos(), (r1 - 0.002) * a.sin(), z1 - 0.005]], 0.0014, 6) }
}

fn bulb(s: &mut Shop, x: f64, y: f64, z: f64, r: f64, up: bool, watts: f64) {
    let d = if up { 1. } else { -1. };
    s.shines([x, y, z + d * r * 1.4], watts, false);
    s.on(turned([x, y, z], [if up { 0. } else { 180. }, 0., 0.]), |s| {
        s.turned("Brass", &[[0.0165, -0.040], [0.0185, -0.038], [0.0185, -0.004], [0.0150, 0.]], 20);
        s.turned("Bulb", &[[0.0125, 0.], [0.0135, 0.010], [r * 0.72, r * 0.80], [r * 0.96, r * 1.28], [r, r * 1.60], [r * 0.92, r * 2.0], [r * 0.62, r * 2.36], [r * 0.25, r * 2.52], [0., r * 2.55]], 26);
    });
}

pub fn lamp(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let r = w / 2.;
    match (p.kind.as_str(), p.style.as_str()) {
        ("lantern", "scifi") | ("candle", "scifi") => {
            s.plate("Panel", &cut8(w, d, 0.04), 0., 0.05, 0.004, 0.006);
            s.turned("Glow", &[[r * 0.56, 0.05], [r * 0.56, h * 0.66]], 32);
            s.shines([0., 0., h * 0.36], 40., false);
            for k in 0..4 { let a = TAU * (k as f64 + 0.5) / 4.; s.bar("Steel", &[[r * 0.86 * a.cos(), r * 0.86 * a.sin(), 0.045], [r * 0.86 * a.cos(), r * 0.86 * a.sin(), h * 0.36], [r * 0.86 * a.cos(), r * 0.86 * a.sin(), h * 0.67]], 0.0045, 10) }
            s.plate("Panel", &cut8(w, d, 0.04), h * 0.66, h * 0.66 + 0.045, 0.008, 0.003);
            s.taper("Dark", &(0..=16).map(|i| { let a = PI * i as f64 / 16.; [r * 0.72 * a.cos(), 0., h * 0.66 + 0.035 + (h * 0.34 - 0.045) * a.sin()] }).collect::<Vec<D3>>(), &|_| 0.0075, 12);
        }
        ("lantern", _) => {
            // Four panes in an iron frame, a hood with a chimney, a ring to carry it by; a door in front.
            let x = r * 0.80;
            let (z0, z1) = (0.030, h * 0.60);
            s.soft_box("Iron", [-r, -r, 0.], [r, r, 0.014], 0.006, 0.003);
            s.soft_box("Iron", [-x - 0.006, -x - 0.006, 0.014], [x + 0.006, x + 0.006, z0], 0.002, 0.002);
            for sx in [-1., 1.] { for sy in [-1., 1.] { s.soft_box("Iron", [sx * x - 0.006, sy * x - 0.006, z0], [sx * x + 0.006, sy * x + 0.006, z1], 0.001, 0.0012) } }
            s.soft_box("Iron", [-r * 0.98, -r * 0.98, z1], [r * 0.98, r * 0.98, z1 + 0.012], 0.004, 0.003);
            for (a, side) in [([0., x], 0), ([-x, 0.], 1), ([x, 0.], 1)] { if side == 0 { s.board("Glass", [-x + 0.006, a[1] - 0.001, z0], [x - 0.006, a[1] + 0.001, z1]) } else { s.board("Glass", [a[0] - 0.001, -x + 0.006, z0], [a[0] + 0.001, x - 0.006, z1]) } }
            let sq = |q: f64, z: f64| -> Vec<D3> { vec![[-q, -q, z], [q, -q, z], [q, q, z], [-q, q, z]] };
            s.shell("Iron", &[sq(r * 0.90, z1 + 0.012), sq(r * 0.86, z1 + 0.018), sq(r * 0.42, z1 + h * 0.15), sq(r * 0.38, z1 + h * 0.155)]);
            s.turned("Iron", &[[r * 0.30, z1 + h * 0.15], [r * 0.30, z1 + h * 0.19], [r * 0.42, z1 + h * 0.20], [r * 0.40, z1 + h * 0.212], [r * 0.16, z1 + h * 0.245], [r * 0.10, z1 + h * 0.262], [0., z1 + h * 0.265]], 20);
            let q = h * 0.055;
            s.hoop("Iron", &(0..28).map(|i| { let a = TAU * i as f64 / 28.; [q * 1.1 * a.cos(), 0., z1 + h * 0.265 + q * 0.92 + q * a.sin()] }).collect::<Vec<D3>>(), 0.0034, 10);
            let m = Mover { name: "Door".into(), at: [-x, -x, z0], axis: [0., 0., -1.], slides: false, most: 110. };
            s.moves(m, |s| {
                s.framed("Iron", [-x + 0.007, z0 + 0.002], [x - 0.007, z1 - 0.002], -x - 0.004, 0.006, 0.009);
                s.board("Glass", [-x + 0.014, -x - 0.002, z0 + 0.010], [x - 0.014, -x, z1 - 0.010]);
                s.on(turned([x - 0.012, -x - 0.004, (z0 + z1) / 2.], [90., 0., 0.]), |s| s.turned("Brass", &[[0.0035, 0.], [0.0035, 0.004], [0.006, 0.007], [0.005, 0.011], [0., 0.012]], 12));
            });
            s.turned("Iron", &[[0.030, z0], [0.032, z0 + 0.004], [0.017, z0 + 0.006], [0.017, z0 + 0.018], [0.0155, z0 + 0.018], [0.0155, z0 + 0.008]], 20);
            candle(s, 0., 0., z0 + 0.008, 0.0135, h * 0.24);
        }
        ("candle", _) => {
            // A stick with three arms, drip pans under each cup.
            let m = if p.style == "medieval" { "Iron" } else { "Brass" };
            s.turned(m, &[[0.060, 0.], [0.062, 0.004], [0.056, 0.010], [0.046, 0.014], [0.026, 0.022], [0.012, 0.036], [0.016, 0.044], [0.016, 0.050], [0.009, 0.058], [0.008, h * 0.36], [0.014, h * 0.385], [0.014, h * 0.41], [0.008, h * 0.43], [0.008, h * 0.54]], 32);
            let arm = w / 2. - 0.018;
            for sx in [-1., 1.] { s.taper(m, &crate::model::curve::spline(&[[0., 0., h * 0.40], [sx * arm * 0.45, 0., h * 0.33], [sx * arm * 0.92, 0., h * 0.38], [sx * arm, 0., h * 0.50]], false, 8), &|t| 0.0056 - 0.0010 * t, 12) }
            for (x, z) in [(0., h * 0.54), (-arm, h * 0.50), (arm, h * 0.50)] {
                s.on(at([x, 0., z]), |s| s.turned(m, &[[0.006, 0.], [0.024, 0.003], [0.029, 0.007], [0.0285, 0.009], [0.022, 0.0065], [0.013, 0.006], [0.0135, 0.026], [0.0150, 0.028], [0.0118, 0.028], [0.0115, 0.010]], 26));
                candle(s, x, 0., z + 0.010, 0.0110, h * 0.40);
            }
        }
        ("ceiling", "medieval") => {
            // A cartwheel of candles on chains; it hangs down from z = height.
            let z = 0.10;
            let n = 40;
            let ring = |a: f64, b: f64, q: f64, zz: f64| -> D3 { [q * a.cos(), q * a.sin(), zz + b] };
            for k in 0..8 {
                let (a0, a1) = (TAU * k as f64 / 8., TAU * (k + 1) as f64 / 8.);
                let m = 7;
                let lines: Vec<Vec<D3>> = (0..=m).map(|i| { let a = a0 + 0.004 + (a1 - a0 - 0.008) * i as f64 / m as f64; vec![ring(a, -0.028, r - 0.05, z), ring(a, -0.028, r, z), ring(a, 0.028, r, z), ring(a, 0.028, r - 0.05, z)] }).collect();
                s.shell("Wood", &lines);
            }
            let hoop = |s: &mut Shop, q: f64, t: f64| { let l: Vec<Vec<D3>> = (0..n).map(|i| { let a = TAU * i as f64 / n as f64; vec![ring(a, -0.020, q, z), ring(a, -0.020, q + t, z), ring(a, 0.020, q + t, z), ring(a, 0.020, q, z)] }).collect(); s.tube_of("Iron", &l) };
            hoop(s, r + 0.0005, 0.0035);
            for k in 0..4 { let a = TAU * k as f64 / 4. + 0.2; let (c, q) = (a.cos(), a.sin()); s.limb("Wood", &[[c * 0.04, q * 0.04, z], [c * (r - 0.045), q * (r - 0.045), z]], &[[0.050, 0.040]; 2], 0.2, [0., 0., 1.]) }
            s.turned("Wood", &[[0.050, z - 0.055], [0.066, z - 0.045], [0.070, z - 0.02], [0.070, z + 0.03], [0.055, z + 0.045], [0.040, z + 0.055]], 30);
            s.turned("Iron", &[[0.0715, z + 0.008], [0.0735, z + 0.010], [0.0735, z + 0.024], [0.0715, z + 0.026]], 30);
            let top = h - 0.02;
            for k in 0..4 { let a = TAU * k as f64 / 4. + 0.2 + PI / 4.; let (c, q) = (a.cos(), a.sin()); s.chain("Iron", [c * (r - 0.02), q * (r - 0.02), z + 0.036], [c * 0.018, q * 0.018, top - 0.11], 0.0036, 0.034); s.on(at([c * (r - 0.02), q * (r - 0.02), z + 0.028]), |s| s.hoop("Iron", &(0..16).map(|i| { let b = TAU * i as f64 / 16.; [0.011 * b.cos() * c, 0.011 * b.cos() * q, 0.006 + 0.011 * b.sin()] }).collect::<Vec<D3>>(), 0.003, 8)) }
            s.hoop("Iron", &(0..28).map(|i| { let a = TAU * i as f64 / 28.; [0.030 * a.cos(), 0., top - 0.085 + 0.030 * a.sin()] }).collect::<Vec<D3>>(), 0.0055, 12);
            s.chain("Iron", [0., 0., top - 0.058], [0., 0., top], 0.0042, 0.038);
            let m = if p.n > 0 { p.n as usize } else { 8 };
            for k in 0..m { let a = TAU * k as f64 / m as f64; let (c, q) = ((r - 0.026) * a.cos(), (r - 0.026) * a.sin()); s.on(at([c, q, z + 0.028]), |s| s.turned("Iron", &[[0.010, 0.], [0.036, 0.002], [0.043, 0.008], [0.0425, 0.010], [0.034, 0.005], [0.016, 0.005], [0.0165, 0.020], [0.015, 0.020], [0.014, 0.006]], 24)); candle(s, c, q, z + 0.032, 0.0145, 0.135) }
        }
        ("ceiling", "scifi") => {
            s.plate("Panel", &cut8(w, d, 0.05), h - 0.05, h, 0.002, 0.012);
            s.plate("Dark", &cut8(w - 0.05, d - 0.05, 0.04), h - 0.062, h - 0.048, 0., 0.003);
            s.plate("Glow", &cut8(w - 0.09, d - 0.09, 0.03), h - 0.066, h - 0.060, 0., 0.002);
            s.shines([0., 0., h - 0.075], 90., false);
            for sx in [-1., 1.] { s.soft_box("Steel", [sx * w * 0.25 - 0.004, -d / 2. + 0.03, h - 0.070], [sx * w * 0.25 + 0.004, d / 2. - 0.03, h - 0.060], 0.001, 0.001) }
        }
        ("ceiling", st) => {
            // Hangs from z = height.
            let m = if st == "worn" { "Tin" } else { "Lacquer" };
            s.turned("Brass", &[[0.048, h], [0.050, h - 0.003], [0.046, h - 0.022], [0.014, h - 0.030], [0.006, h - 0.034]].into_iter().rev().collect::<Vec<_>>(), 28);
            s.bar("Rubber", &[[0., 0., h - 0.032], [0., 0., h * 0.6], [0., 0., 0.215]], 0.0032, 8);
            let z = 0.0;
            let n = 56;
            let prof: Vec<[f64; 2]> = if st == "worn" { vec![[r, z], [r * 0.97, z + 0.016], [r * 0.80, z + 0.060], [r * 0.40, z + 0.115], [r * 0.22, z + 0.140], [r * 0.20, z + 0.185]] } else { vec![[r, z], [r * 0.985, z + 0.05], [r * 0.90, z + 0.11], [r * 0.70, z + 0.165], [r * 0.42, z + 0.198], [r * 0.13, z + 0.210]] };
            let side = |by: f64| -> Vec<Vec<D3>> { prof.iter().map(|q| (0..s.seg(n)).map(|i| { let a = TAU * i as f64 / s.seg(n) as f64; [(q[0] - by) * a.cos(), (q[0] - by) * a.sin(), q[1]] }).collect()).collect() };
            let mut lines = side(0.);
            lines.extend(side(0.0022).into_iter().rev());
            s.tube_of(m, &lines);
            s.turned("Brass", &[[r * 0.10, 0.180], [r * 0.21, 0.186], [r * 0.21, 0.214], [r * 0.12, 0.226], [0.006, 0.238]], 24);
            bulb(s, 0., 0., 0.165, 0.030, false, 55.);
        }
        ("wall", "medieval") => {
            // A torch in an iron bracket; the wall is y = depth / 2.
            let y = d / 2.;
            s.on(turned([0., y, h * 0.34], [90., 0., 0.]), |s| { let o: Vec<[f64; 2]> = vec![[-0.030, -0.10], [0., -0.135], [0.030, -0.10], [0.026, 0.], [0.030, 0.10], [0., 0.135], [-0.030, 0.10], [-0.026, 0.]]; s.plate("Iron", &o, 0., 0.006, 0.002, 0.) });
            for z in [h * 0.34 - 0.075, h * 0.34 + 0.075] { s.stud("Iron", [0., y - 0.006, z], [0., -1., 0.], 0.008, 0.006) }
            let (yy, lean) = (y - 0.115, 9.);
            for (z, q) in [(h * 0.36, 0.030), (h * 0.20, 0.026)] { s.taper("Iron", &[[0., y - 0.005, z - 0.02], [0., y - 0.05, z - 0.012], [0., yy + q, z]], &|_| 0.0065, 10); s.on(turned([0., yy - (z - h * 0.28) * 0.16 , z], [lean, 0., 0.]), |s| s.hoop("Iron", &(0..28).map(|i| { let a = TAU * i as f64 / 28.; [q * a.cos(), q * a.sin(), 0.] }).collect::<Vec<D3>>(), 0.0055, 10)) }
            s.on(turned([0., yy + 0.028, 0.], [lean, 0., 0.]), |s| {
                s.taper("Wood", &[[0., 0., 0.02], [0., 0., h * 0.3], [0.002, 0., h * 0.62]], &|t| 0.016 + 0.008 * t, 14);
                s.taper("Sacking", &(0..=16).map(|i| [0., 0., h * 0.56 + h * 0.20 * i as f64 / 16.]).collect::<Vec<D3>>(), &|t| 0.031 + 0.010 * (PI * t).sin() + 0.0025 * (t * 40.).sin(), 18);
                for z in [h * 0.60, h * 0.68] { s.hoop("Iron", &(0..24).map(|i| { let a = TAU * i as f64 / 24.; [0.041 * a.cos(), 0.041 * a.sin(), z + 0.006 * a.cos()] }).collect::<Vec<D3>>(), 0.0022, 6) }
                s.shines([0., 0., h * 0.90], 45., true);
                for (a, k, up) in [(0.3, 1., 0.), (2.4, 0.72, 0.01), (4.4, 0.66, 0.0)] { s.on(turned([0.013 * (a as f64).cos(), 0.013 * (a as f64).sin(), h * 0.755 + up], [(a as f64).sin() * -6., (a as f64).cos() * 6., 0.]), |s| s.turned("Flame", &[[0.010 * k, 0.], [0.026 * k, 0.018 * k], [0.032 * k, 0.045 * k], [0.026 * k, 0.085 * k], [0.013 * k, 0.130 * k], [0.004 * k, 0.165 * k], [0., 0.185 * k]], 14)) }
            });
        }
        ("wall", "scifi") => {
            let y = d / 2.;
            s.on(turned([0., y, h / 2.], [90., 0., 0.]), |s| { s.plate("Panel", &cut8(w, h, 0.035), 0., 0.045, 0.010, 0.); s.plate("Dark", &cut8(w - 0.04, h - 0.04, 0.026), 0.043, 0.050, 0.002, 0.); s.plate("Glow", &rr(w * 0.32, h * 0.62, 0.02, 6), 0.050, 0.056, 0.002, 0.) });
            s.shines([0., y - 0.09, h / 2.], 30., false);
        }
        ("wall", _) => {
            let y = d / 2.;
            s.on(turned([0., y, 0.12], [90., 0., 0.]), |s| s.turned("Brass", &[[0.045, 0.], [0.047, 0.004], [0.040, 0.012], [0.016, 0.016]], 30));
            s.taper("Brass", &crate::model::curve::spline(&[[0., y - 0.014, 0.12], [0., y - 0.07, 0.10], [0., y - 0.105, 0.125], [0., y - 0.105, 0.165]], false, 8), &|_| 0.0062, 12);
            s.on(at([0., y - 0.105, 0.]), |s| { bulb(s, 0., 0., 0.195, 0.022, true, 30.); s.on(at([0., 0., 0.]), |s| shade(s, w / 2., w * 0.32, h - 0.175, h)) });
        }
        ("floor", "medieval") => {
            // A tall iron stand with a ring of candles.
            for k in 0..3 { let a = TAU * k as f64 / 3. + 0.4; let (c, q) = (a.cos(), a.sin()); s.taper("Iron", &crate::model::curve::spline(&[[0., 0., 0.30], [c * 0.05, q * 0.05, 0.20], [c * 0.15, q * 0.15, 0.09], [c * 0.205, q * 0.205, 0.012]], false, 8), &|t| 0.0095 - 0.002 * t, 12); s.on(at([c * 0.208, q * 0.208, 0.]), |s| s.turned("Iron", &[[0.016, 0.], [0.018, 0.004], [0.012, 0.014], [0., 0.017]], 14)) }
            // Its shaft twisted in the middle.
            let zt = h - 0.24;
            s.bar("Iron", &[[0., 0., 0.22], [0., 0., 0.45], [0., 0., 0.62]], 0.0105, 12);
            for k in 0..4 { let a0 = TAU * k as f64 / 4.; s.bar("Iron", &(0..=30).map(|i| { let t = i as f64 / 30.; let a = a0 + TAU * 1.5 * t; let q = 0.006 + 0.012 * (PI * t).sin(); [q * a.cos(), q * a.sin(), 0.61 + 0.24 * t] }).collect::<Vec<D3>>(), 0.0048, 8) }
            s.bar("Iron", &[[0., 0., 0.84], [0., 0., 1.0], [0., 0., zt + 0.02]], 0.0105, 12);
            for z in [0.61, 0.85] { s.on(at([0., 0., z - 0.012]), |s| s.turned("Iron", &[[0.012, 0.], [0.019, 0.006], [0.019, 0.018], [0.012, 0.024]], 16)) }
            let q = r - 0.03;
            s.hoop("Iron", &(0..48).map(|i| { let a = TAU * i as f64 / 48.; [q * a.cos(), q * a.sin(), zt] }).collect::<Vec<D3>>(), 0.0065, 10);
            for k in 0..3 { let a = TAU * k as f64 / 3.; s.taper("Iron", &crate::model::curve::spline(&[[0.008 * a.cos(), 0.008 * a.sin(), zt - 0.12], [q * 0.5 * a.cos(), q * 0.5 * a.sin(), zt - 0.09], [q * a.cos(), q * a.sin(), zt]], false, 6), &|_| 0.0055, 10) }
            for k in 0..6 { let a = TAU * k as f64 / 6.; s.on(at([q * a.cos(), q * a.sin(), zt]), |s| s.turned("Iron", &[[0.006, 0.], [0.026, 0.006], [0.030, 0.011], [0.024, 0.0095], [0.014, 0.009], [0.0145, 0.026], [0.0128, 0.026], [0.0125, 0.012]], 24)); candle(s, q * a.cos(), q * a.sin(), zt + 0.012, 0.0122, 0.145) }
            s.on(at([0., 0., zt + 0.02]), |s| s.turned("Iron", &[[0.006, 0.], [0.026, 0.006], [0.030, 0.011], [0.024, 0.0095], [0.014, 0.009], [0.0145, 0.026], [0.0128, 0.026], [0.0125, 0.012]], 24));
            candle(s, 0., 0., zt + 0.032, 0.0122, 0.18);
        }
        ("floor", "scifi") | ("table", "scifi") => {
            let tall = p.kind == "floor";
            s.plate("Panel", &cut8(r * 1.3, r * 1.3, r * 0.3), 0., 0.028, 0.006, 0.);
            s.plate("Dark", &cut8(r * 0.9, r * 0.9, r * 0.2), 0.028, 0.034, 0.002, 0.);
            let k = if tall { 1.25 } else { 1.0 };
            s.limb("Dark", &[[r * 0.30, 0., 0.03], [r * 0.45, 0., h * 0.40], [r * 0.30, 0., h * 0.78], [-r * 0.10, 0., h * 0.95], [-r * 0.62, 0., h - 0.03]], &[[0.030 * k, 0.040 * k], [0.026 * k, 0.034 * k], [0.026 * k, 0.030 * k], [0.028 * k, 0.026 * k], [0.034 * k, 0.020 * k]], 0.4, [0., 1., 0.]);
            s.limb("Glow", &[[r * 0.18, 0., h * 0.905 - 0.004], [-r * 0.10, 0., h * 0.95 - 0.0145 * k], [-r * 0.60, 0., h - 0.0415 - 0.003 * k]], &[[0.012 * k, 0.004]; 3], 0.2, [0., 0., 1.]);
            s.shines([-r * 0.3, 0., h * 0.90], if tall { 60. } else { 25. }, false);
            s.turned("Steel", &[[0.012, 0.034], [0.012, 0.040], [0.009, 0.042]], 6);
        }
        ("floor", st) => {
            let m = if st == "worn" { "Iron" } else { "Brass" };
            s.turned(m, &[[0.140, 0.], [0.143, 0.004], [0.138, 0.013], [0.05, 0.020], [0.014, 0.030], [0.011, 0.045]], 48);
            s.bar(m, &[[0., 0., 0.03], [0., 0., h * 0.5], [0., 0., h - 0.26]], 0.0095, 16);
            s.on(at([0., 0., h * 0.5]), |s| s.turned(m, &[[0.0095, 0.], [0.014, 0.004], [0.014, 0.022], [0.0095, 0.026]], 20));
            bulb(s, 0., 0., h - 0.215, 0.030, true, 60.);
            if st == "worn" { s.on(turned([0., 0., 0.], [1.4, 2.2, 0.]), |s| shade(s, r, r * 0.55, h - 0.29, h)) } else { shade(s, r, r * 0.82, h - 0.28, h) }
        }
        (_, "medieval") => {
            // A dish with a ring to hold it by and one thick candle.
            s.turned("Iron", &[[0.045, 0.], [0.050, 0.002], [r * 0.90, 0.010], [r, 0.022], [r * 0.985, 0.0235], [r * 0.88, 0.0125], [0.050, 0.006], [0.019, 0.006], [0.0195, 0.030], [0.0215, 0.033], [0.0180, 0.033], [0.0175, 0.010]], 40);
            s.hoop("Iron", &(0..22).map(|i| { let a = TAU * i as f64 / 22.; [r + 0.018 + 0.019 * a.cos(), 0., 0.018 + 0.017 * a.sin()] }).collect::<Vec<D3>>(), 0.0032, 10);
            candle(s, 0., 0., 0.010, 0.0165, h * 0.80);
        }
        (_, st) => {
            // A turned foot of glazed clay, or a brass one bent out of true.
            let zs = h * 0.52;
            if st == "worn" { s.turned("Brass", &[[0.070, 0.], [0.073, 0.005], [0.064, 0.012], [0.030, 0.022], [0.018, 0.040], [0.026, 0.060], [0.034, 0.090], [0.028, 0.120], [0.014, 0.140], [0.012, zs - 0.05], [0.018, zs - 0.045], [0.018, zs - 0.035], [0.008, zs - 0.03], [0.008, zs]], 36) } else { s.turned("Ceramic", &[[0.045, 0.], [0.050, 0.004], [0.072, 0.040], [0.086, 0.085], [0.084, 0.130], [0.060, 0.175], [0.030, 0.200], [0.022, 0.212], [0.024, 0.218]], 44); s.turned("Brass", &[[0.020, 0.217], [0.024, 0.219], [0.024, 0.226], [0.010, 0.230], [0.0075, 0.234], [0.0075, zs]], 24) }
            bulb(s, 0., 0., zs + 0.040, 0.026, true, 35.);
            if st == "worn" { s.on(turned([0.006, 0., 0.], [1.6, -2.5, 0.]), |s| shade(s, r, r * 0.52, h - 0.215, h)) } else { shade(s, r, r * 0.74, h - 0.215, h) }
        }
    }
    let _ = PI;
}
