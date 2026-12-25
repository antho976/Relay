//! Kitchens: units on a grid of 60 cm that stand side by side, from the hearth to the galley of a ship. A run is a
//! list of units; its back is y = depth / 2, its fronts look to -y, and it is centred over x = 0.

use super::light::fire;
use super::shop::{at, cut8, disc, rr, turned, Mover, Shop};
use super::store::door;
use super::table::drawer;
use super::Piece;
use crate::world::kit::Cut;
use relay_mesh::math::D3;
use std::f64::consts::{PI, TAU};

pub const UNITS: [&str; 9] = ["base", "drawers", "sink", "stove", "tall", "fridge", "wall", "hood", "gap"];
pub const STEP: f64 = 0.60;

/// What a kitchen of a style has when nothing is said.
pub fn usual_run(style: &str) -> Vec<String> {
    match style { "medieval" => vec!["base", "stove", "stove", "sink"], "worn" => vec!["sink", "base", "stove", "tall"], _ => vec!["fridge", "drawers", "sink", "base", "stove", "tall"] }.into_iter().map(String::from).collect()
}

pub fn size(units: &[String], style: &str) -> D3 { [units.len() as f64 * STEP, 0.62, if style == "medieval" { 2.10 } else { 2.15 }] }

fn main_of(style: &str) -> &'static str { match style { "modern" => "Lacquer", "worn" => "Painted", "scifi" => "Panel", _ => "Wood" } }

pub fn kitchen(s: &mut Shop, p: &Piece) {
    let n = p.with.len();
    let w = n as f64 * STEP;
    let top = if p.style == "medieval" { 0.88 } else { 0.90 };
    let mut k = 0;
    while k < n {
        // Two stoves side by side in an old kitchen are one hearth.
        let mut wide = 1;
        while p.style == "medieval" && p.with[k] == "stove" && k + wide < n && p.with[k + wide] == "stove" { wide += 1 }
        let x0 = -w / 2. + k as f64 * STEP;
        s.on(at([x0 + wide as f64 * STEP / 2., 0., 0.]), |s| unit(s, p, &p.with[k], k, wide as f64 * STEP, top));
        if p.fill > 0. && matches!(p.with[k].as_str(), "base" | "drawers") { s.on(at([x0 + STEP / 2., 0., 0.]), |s| super::small::dress(s, &p.style, p.with[..k].iter().filter(|u| matches!(u.as_str(), "base" | "drawers")).count(), STEP, top)) }
        k += wide;
    }
    // One worktop over each run of low units, cut round sinks and stoves.
    let low = |u: &str| matches!(u, "base" | "drawers" | "sink");
    let mut a = 0;
    while a < n {
        if !low(&p.with[a]) { a += 1; continue }
        let mut b = a;
        while b < n && low(&p.with[b]) { b += 1 }
        let (x0, x1) = (-w / 2. + a as f64 * STEP, -w / 2. + b as f64 * STEP);
        worktop(s, p, x0, x1, top, (a..b).filter(|i| p.with[*i] == "sink").map(|i| -w / 2. + (i as f64 + 0.5) * STEP).collect());
        a = b;
    }
}

fn worktop(s: &mut Shop, p: &Piece, x0: f64, x1: f64, top: f64, sinks: Vec<f64>) {
    let (y0, y1) = (-0.335, 0.31);
    let (mat, t) = match p.style.as_str() { "medieval" => ("Wood", 0.055), "worn" => ("Wood", 0.038), "scifi" => ("Steel", 0.030), _ => ("Stone", 0.030) };
    if matches!(p.style.as_str(), "medieval" | "worn") {
        // A sink of stone or enamel is a top of its own, the boards end at it.
        let mut x = x0;
        for c in sinks.iter().copied().chain([x1 + STEP]) {
            let e = (c - STEP / 2.).min(x1);
            if e - x > 0.02 { if p.style == "medieval" { s.boards(mat, [x, y0, top - t], [e, y1, top], 1, 3, 0.003, 0.003) } else { s.boards(mat, [x, y0, top - t], [e, y1, top], 1, 4, 0.0012, 0.) } }
            x = c + STEP / 2.;
        }
    } else {
        let (hw, hy) = (0.225, [-0.215, 0.165]);
        let outer = vec![[x0, y0], [x1, y0], [x1, y1], [x0, y1]];
        let holes: Vec<Vec<[f64; 2]>> = sinks.iter().map(|c| rr(2. * hw, hy[1] - hy[0], 0.03, 5).into_iter().rev().map(|q| [q[0] + c, q[1] + (hy[0] + hy[1]) / 2.]).collect()).collect();
        s.holed(mat, &outer, &holes, top - t, top);
        s.soft_box(mat, [x0, y0 - 0.0006, top - t], [x1, y0 + 0.010, top + 0.0003], 0.001, 0.0025);
    }
    // An upstand along the wall.
    if !matches!(p.style.as_str(), "scifi" | "medieval") { s.soft_box(if p.style == "worn" { "Painted" } else { mat }, [x0, y1 - 0.016, top], [x1, y1, top + 0.10], 0.001, 0.0015) }
}

fn unit(s: &mut Shop, p: &Piece, kind: &str, k: usize, w: f64, top: f64) {
    let m = main_of(&p.style);
    // Food keeps in a larder there, and what smoke there is goes up over the hearth.
    let kind = match (p.style.as_str(), kind) { ("medieval", "fridge") => "tall", ("medieval", "hood") => "wall", _ => kind };
    let x = w / 2.;
    let how = if p.style == "medieval" { "old" } else { p.style.as_str() }.to_string();
    let (f, back) = (-0.31, 0.31);
    let t = 0.018;
    let under = match p.style.as_str() { "medieval" => 0.055, "worn" => 0.038, _ => 0.030 };
    let name = |a: &str| format!("{a}{}", k + 1);
    let case = |s: &mut Shop, z0: f64, z1: f64, f: f64| {
        for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; s.board(m, [a, f + 0.022, z0], [b, back, z1]) }
        s.board(m, [-x + t, f + 0.024, z0], [x - t, back - 0.01, z0 + t]);
        s.board(m, [-x + t, back - 0.010, z0 + t], [x - t, back - 0.002, z1]);
    };
    let foot = |s: &mut Shop| { if p.style == "medieval" { for sx in [-1., 1.] { s.board(m, [sx * (x - 0.03) - 0.028, f + 0.02, 0.], [sx * (x - 0.03) + 0.028, f + 0.08, 0.102]); s.board(m, [sx * (x - 0.03) - 0.028, back - 0.08, 0.], [sx * (x - 0.03) + 0.028, back - 0.02, 0.102]) } } else { s.board("Dark", [-x, f + 0.075, 0.], [x, f + 0.092, 0.10]) } };
    let g = 0.002;
    match (p.style.as_str(), kind) {
        (_, "gap") => {}
        ("medieval", "stove") => hearth(s, w - 0.13),
        ("medieval", "sink") => {
            // A trough of stone on oak legs, a pail under it.
            for sx in [-1., 1.] { for sy in [-1., 1.] { s.block("Wood", [sx * (x - 0.05) - 0.035, sy * 0.24 - 0.035, 0.], [sx * (x - 0.05) + 0.035, sy * 0.24 + 0.035, top - 0.22], &Cut { bevel: 0.006, ..s.cut }) } }
            for sy in [-1., 1.] { s.board("Wood", [-x + 0.085, sy * 0.24 - 0.018, 0.16], [x - 0.085, sy * 0.24 + 0.018, 0.23]) }
            s.on(at([0., -0.012, 0.]), |s| s.basin("Rock", w - 0.02, 0.63, top - 0.225, top + 0.004, 0.075, 0.13, 0.02));
        }
        (_, "sink") => {
            foot(s);
            case(s, 0.10, top - under - 0.001, f);
            if p.style == "worn" { for (q, (a, b, side)) in [(-x + g, -g / 2., -1.), (g / 2., x - g, 1.)].into_iter().enumerate() { door(s, format!("{}{}", name("Door"), ["L", "R"][q]), m, [a, b], [0.104, top - under - 0.150], f, side, &how) } } else { door(s, name("Door"), m, [-x + g, x - g], [0.104, top - under - 0.006], f, -1., &how) }
            if p.style == "worn" { s.on(at([0., -0.025, 0.]), |s| s.basin("Enamel", w - 0.012, 0.60, top - under - 0.145, top + 0.006, 0.026, 0.155, 0.03)) } else {
                s.on(at([0., -0.025, 0.]), |s| s.basin(if p.style == "scifi" { "Dark" } else { "Steel" }, 0.462, 0.392, top - 0.20, top + 0.0012, 0.012, 0.185, 0.03));
                s.on(at([0., -0.025, top - 0.186]), |s| s.turned("Steel", &[[0.036, 0.], [0.036, 0.002], [0.028, 0.0008], [0.010, 0.0004], [0., 0.0004]], 28));
            }
            tap(s, p, top);
        }
        (_, "base") => { foot(s); case(s, 0.10, top - under - 0.001, f); s.board(m, [-x + t, f + 0.05, 0.46], [x - t, back - 0.01, 0.478]); door(s, name("Door"), m, [-x + g, x - g], [0.104, top - under - 0.006], f, if k.is_multiple_of(2) { -1. } else { 1. }, &how) }
        (_, "drawers") => {
            foot(s);
            case(s, 0.10, top - under - 0.001, f);
            let (z0, z1) = (0.104, top - under - 0.006);
            for (q, (a, b)) in [(0., 0.40), (0.40, 0.76), (0.76, 1.)].into_iter().enumerate() { drawer(s, format!("{}{}", name("Drawer"), ["A", "B", "C"][q]), m, [-x + g, x - g], [z0 + (z1 - z0) * a + if q > 0 { 0.001 } else { 0. }, z0 + (z1 - z0) * b - if q < 2 { 0.002 } else { 0. }], f + 0.002, 0.50, &how) }
        }
        (_, "wall") => {
            let (z0, z1, f) = (1.42, 2.12, -0.03);
            case(s, z0, z1, f);
            s.board(m, [-x + t, f + 0.024, z1 - t], [x - t, back - 0.01, z1]);
            s.board(m, [-x + t, f + 0.05, (z0 + z1) / 2.], [x - t, back - 0.01, (z0 + z1) / 2. + 0.016]);
            door(s, name("Door"), m, [-x + g, x - g], [z0, z1 - g], f, if k.is_multiple_of(2) { -1. } else { 1. }, &how);
            if p.style == "scifi" || p.style == "modern" { s.soft_box("Glow", [-x + 0.05, f + 0.06, z0 - 0.006], [x - 0.05, f + 0.075, z0], 0., 0.) }
        }
        (_, "tall") => {
            let z1 = if p.style == "medieval" { 1.95 } else { 2.12 };
            foot(s);
            case(s, 0.10, z1, f);
            s.soft_box(m, [-x, f + if p.style == "medieval" || p.style == "worn" { -0.02 } else { 0.004 }, z1], [x, back, z1 + 0.03], 0.002, 0.006);
            for z in [0.5, 1.28, 1.62] { s.board(m, [-x + t, f + 0.05, z], [x - t, back - 0.01, z + 0.016]) }
            door(s, name("DoorLow"), m, [-x + g, x - g], [0.104, 0.895], f, -1., &how);
            door(s, name("DoorHigh"), m, [-x + g, x - g], [0.899, z1 - g], f, -1., &how);
        }
        (_, "fridge") => fridge(s, p, k, w),
        (_, "hood") => {
            let mat = if p.style == "scifi" { "Panel" } else { "Steel" };
            let q = |hx: f64, y0: f64, z: f64| -> Vec<D3> { vec![[-hx, y0, z], [hx, y0, z], [hx, back, z], [-hx, back, z]] };
            s.shell(mat, &[q(x - 0.004, -0.20, 1.55), q(x - 0.002, -0.202, 1.552), q(x - 0.002, -0.202, 1.612), q(x - 0.004, -0.20, 1.615), q(0.135, 0.02, 1.80), q(0.13, 0.025, 1.81), q(0.13, 0.025, 2.40)]);
            for sx in [-1., 1.] { s.soft_box("Dark", [sx * 0.135 - 0.115, -0.16, 1.546], [sx * 0.135 + 0.115, 0.24, 1.553], 0.004, 0.001); s.on(turned([sx * 0.2, -0.17, 1.5515], [180., 0., 0.]), |s| s.turned("Glow", &[[0.024, 0.], [0.024, 0.003], [0.020, 0.004]], 20)) }
            for i in 0..4 { s.on(turned([-0.045 + 0.03 * i as f64, -0.202, 1.582], [90., 0., 0.]), |s| s.turned("Dark", &[[0.0075, 0.], [0.0075, 0.003], [0.006, 0.004]], 14)) }
        }
        ("worn", _) => range(s, w, top, k),
        _ => cooker(s, p, k, w, top),
    }
}

fn tap(s: &mut Shop, p: &Piece, top: f64) {
    let y = 0.215;
    match p.style.as_str() {
        "worn" => {
            // Two taps on a plate of enamel over it, crossed heads and a green stain.
            s.on(turned([0., 0.292, top + 0.17], [90., 0., 0.]), |s| s.plate("Enamel", &rr(0.56, 0.34, 0.02, 4), -0.018, 0., 0.003, 0.));
            for sx in [-1., 1.] {
                let x = sx * 0.09;
                s.on(turned([x, 0.292, top + 0.19], [90., 0., 0.]), |s| s.turned("Brass", &[[0.026, 0.], [0.027, 0.003], [0.018, 0.008], [0.011, 0.010], [0.011, 0.07]], 24));
                s.taper("Brass", &crate::model::curve::spline(&[[x, 0.228, top + 0.19], [x, 0.17, top + 0.192], [x, 0.135, top + 0.175], [x, 0.130, top + 0.135]], false, 8), &|_| 0.0105, 14);
                s.on(at([x, 0.195, top + 0.20]), |s| { s.turned("Brass", &[[0.013, 0.], [0.013, 0.016], [0.007, 0.020], [0.006, 0.036], [0.010, 0.040], [0.010, 0.048], [0., 0.050]], 18); for a in [0., PI / 2.] { let (c, q) = ((a + 0.35 * sx).cos(), (a + 0.35 * sx).sin()); s.bar("Brass", &[[-0.026 * c, -0.026 * q, 0.044], [0., 0., 0.044], [0.026 * c, 0.026 * q, 0.044]], 0.0048, 10) } });
            }
        }
        _ => {
            let m = if p.style == "scifi" { "Dark" } else { "Brass" };
            s.on(at([0., y, top]), |s| s.turned(m, &[[0.027, 0.], [0.027, 0.004], [0.021, 0.008], [0.0165, 0.012], [0.0165, 0.075], [0.014, 0.080]], 26));
            let mut l = vec![[0., y, top + 0.07], [0., y, top + 0.20]];
            l.extend((0..=12).map(|i| { let a = PI * i as f64 / 12.; [0., y - 0.085 + 0.085 * a.cos(), top + 0.27 + 0.085 * a.sin()] }));
            l.push([0., y - 0.17, top + 0.225]);
            s.bar(m, &l, 0.0115, 18);
            s.on(at([0., y - 0.17, top + 0.205]), |s| s.turned(m, &[[0.0125, 0.], [0.0135, 0.002], [0.0135, 0.022], [0.012, 0.024]], 20));
            s.bar(m, &[[0.012, y, top + 0.052], [0.035, y, top + 0.055], [0.082, y - 0.006, top + 0.075]], 0.0048, 12);
        }
    }
}

/// Four rings of iron and an oven under them, in steel, or a sheet of glass that heats.
fn cooker(s: &mut Shop, p: &Piece, k: usize, w: f64, top: f64) {
    let x = w / 2.;
    let sci = p.style == "scifi";
    let body = if sci { "Panel" } else { "Steel" };
    let f = -0.31;
    s.board("Dark", [-x, f + 0.075, 0.], [x, f + 0.092, 0.10]);
    s.soft_box(body, [-x + 0.001, f + 0.022, 0.10], [x - 0.001, 0.31, top - 0.012], 0.002, 0.002);
    s.soft_box(if sci { "Gloss" } else { "Steel" }, [-x + 0.001, -0.335, top - 0.014], [x - 0.001, 0.31, top], 0.004, 0.003);
    if sci || p.age > 0.9 {
        for (cx, cy, r) in [(-0.14, -0.13, 0.095), (0.14, -0.13, 0.075), (-0.14, 0.13, 0.075), (0.14, 0.13, 0.095)] { for q in [1., 0.62] { s.on(at([cx, cy, top - 0.0002]), |s| s.ring_of(if cx < 0. && cy < 0. { "Ember" } else { "Tube" }, r * q - 0.0014, r * q + 0.0014, 0., 0.0006)) } }
        if sci { s.on(at([0., -0.285, top - 0.0002]), |s| s.plate("Screen", &rr(0.15, 0.036, 0.003, 2), 0., 0.0006, 0., 0.)) }
    } else {
        s.soft_box("Dark", [-x + 0.02, -0.275, top - 0.001], [x - 0.02, 0.275, top + 0.0018], 0.02, 0.0012);
        for (cx, cy, r) in [(-0.145, -0.13, 0.048), (0.145, -0.13, 0.036), (-0.145, 0.135, 0.036), (0.145, 0.135, 0.048)] {
            s.on(at([cx, cy, top + 0.0015]), |s| { s.turned("Steel", &[[r * 1.12, 0.], [r * 1.12, 0.006], [r * 0.95, 0.010]], 32); s.turned("Cast", &[[r * 0.92, 0.009], [r * 0.95, 0.012], [r * 0.95, 0.018], [r * 0.85, 0.021], [r * 0.3, 0.0225], [0., 0.0225]], 32) });
        }
        // Grids of cast iron, one over each pair.
        for cx in [-0.145, 0.145] {
            let (a, b, z) = (0.128, 0.258, top + 0.036);
            let bar = |s: &mut Shop, p: D3, q: D3| s.limb("Cast", &[p, q], &[[0.011, 0.013]; 2], 0.4, [0., 0., 1.]);
            for sx in [-1., 1.] { bar(s, [cx + sx * a, -b, z], [cx + sx * a, b, z]); for sy in [-1., 1.] { s.limb("Cast", &[[cx + sx * a, sy * (b - 0.006), top + 0.001], [cx + sx * a, sy * (b - 0.006), z]], &[[0.014, 0.014]; 2], 0.3, [0., 1., 0.]) } }
            for v in [-b, 0., b] { bar(s, [cx - a, v, z], [cx + a, v, z]) }
            for v in [-0.132, 0.134] { for i in 0..4 { let t = TAU * i as f64 / 4.; let (c, q) = (t.cos(), t.sin()); let far = if i % 2 == 0 { a } else { 0.130 }; bar(s, [cx + c * 0.034, v + q * 0.034, z], [cx + c * far, v + q * far, z]) } }
        }
    }
    // Knobs, a door with a window, a bar to open it.
    s.on(turned([0., f + 0.022, top - 0.065], [90., 0., 0.]), |s| s.plate(if sci { "Dark" } else { "Steel" }, &rr(w - 0.006, 0.092, 0.002, 1), 0., 0.022, 0.002, 0.));
    if sci { s.on(turned([0., f, top - 0.065], [90., 0., 0.]), |s| s.plate("Screen", &cut8(0.22, 0.05, 0.01), 0., 0.0015, 0., 0.)); for i in 0..3 { s.on(turned([0.17 + 0.035 * i as f64, f, top - 0.065], [90., 0., 0.]), |s| s.turned("Glow", &[[0.0055, 0.], [0.0055, 0.0012]], 16)) } } else {
        for i in 0..5 { let u = -0.22 + 0.11 * i as f64; let a = [0., 40., 0., 0., -35.][i]; s.on(turned([u, f, top - 0.065], [90., a, 0.]), |s| { s.turned("Steel", &[[0.024, 0.], [0.024, 0.0025], [0.021, 0.0035]], 28); s.turned("Dark", &[[0.0185, 0.003], [0.0175, 0.020], [0.0155, 0.0225], [0., 0.0225]], 28); s.soft_box("Steel", [-0.0011, 0.003, 0.0222], [0.0011, 0.016, 0.0232], 0., 0.) }) }
    }
    let m = Mover { name: format!("Oven{}", k + 1), at: [0., f + 0.02, 0.165], axis: [1., 0., 0.], slides: false, most: 88. };
    s.moves(m, |s| {
        let (z0, z1) = (0.165, top - 0.125);
        s.on(turned([0., f + 0.022, (z0 + z1) / 2.], [90., 0., 0.]), |s| { let o = if sci { cut8(w - 0.008, z1 - z0, 0.025) } else { rr(w - 0.008, z1 - z0, 0.004, 2) }; s.plate(body, &o, -0.010, 0.022, 0.003, 0.001); let o = if sci { cut8(w - 0.11, z1 - z0 - 0.17, 0.02) } else { rr(w - 0.10, z1 - z0 - 0.17, 0.012, 4) }; s.on(at([0., -0.022, 0.]), |s| s.plate("Gloss", &o, 0.020, 0.0232, 0.001, 0.)) });
        let z = z1 - 0.052;
        s.bar(if sci { "Dark" } else { "Steel" }, &[[-0.225, f - 0.042, z], [0., f - 0.042, z], [0.225, f - 0.042, z]], 0.0095, 18);
        for sx in [-1., 1.] { s.on(turned([sx * 0.19, f, z], [90., 0., 0.]), |s| s.turned("Steel", &[[0.012, 0.], [0.008, 0.004], [0.0075, 0.042]], 16)) }
    });
    s.soft_box(body, [-x + 0.004, f, 0.104], [x - 0.004, f + 0.022, 0.160], 0.002, 0.002);
}

fn range(s: &mut Shop, w: f64, top: f64, k: usize) {
    // A cast iron range in chipped enamel, on bowed feet.
    let x = w / 2. - 0.012;
    let f = -0.29;
    for sx in [-1., 1.] { for sy in [-1., 1.] { s.limb("Iron", &[[sx * (x - 0.02), sy * 0.24, 0.], [sx * (x - 0.012), sy * 0.255, 0.05], [sx * (x - 0.055), sy * 0.22, 0.14]], &[[0.040, 0.034], [0.034, 0.030], [0.060, 0.050]], 0.5, [0., 1., 0.]) } }
    s.soft_box("Enamel", [-x, f, 0.13], [x, 0.29, top - 0.035], 0.018, 0.006);
    s.soft_box("Iron", [-x - 0.014, f - 0.020, top - 0.036], [x + 0.014, 0.300, top], 0.016, 0.006);
    for (cx, cy, r) in [(-0.13, -0.12, 0.092), (0.14, -0.12, 0.078), (-0.13, 0.13, 0.078), (0.14, 0.13, 0.092)] { s.on(at([cx, cy, top]), |s| { s.turned("Iron", &[[r, -0.002], [r, 0.0022], [r * 0.97, 0.003], [r * 0.70, 0.003], [r * 0.69, 0.0012], [r * 0.67, 0.003], [r * 0.36, 0.003], [r * 0.35, 0.0012], [r * 0.33, 0.003], [0., 0.003]], 40); s.soft_box("Iron", [r * 0.05, -0.006, 0.002], [r * 0.24, 0.006, 0.0042], 0.004, 0.001) }) }
    // A back with a shelf for plates.
    s.soft_box("Enamel", [-x, 0.268, top], [x, 0.296, top + 0.34], 0.004, 0.006);
    s.soft_box("Enamel", [-x, 0.15, top + 0.32], [x, 0.296, top + 0.342], 0.010, 0.006);
    for sx in [-1., 1.] { s.taper("Iron", &crate::model::curve::spline(&[[sx * (x - 0.04), 0.268, top + 0.20], [sx * (x - 0.04), 0.225, top + 0.24], [sx * (x - 0.04), 0.175, top + 0.320]], false, 6), &|_| 0.006, 8) }
    // Its pipe, behind the plates and between them, a collar where it leaves the top and where it goes through the shelf.
    s.bar("Iron", &[[0., 0.225, top], [0., 0.225, 1.6], [0., 0.225, 2.4]], 0.052, 26);
    for z in [top - 0.001, top + 0.338, 1.95] { s.on(at([0., 0.225, z]), |s| s.turned("Iron", &[[0.0525, 0.], [0.0565, 0.004], [0.0565, 0.028], [0.0525, 0.032]], 28)) }
    let leaf = |s: &mut Shop, name: String, a: f64, b: f64, z0: f64, z1: f64| {
        let m = Mover { name, at: [a, f, z0], axis: [0., 0., -1.], slides: false, most: 120. };
        s.moves(m, |s| {
            s.on(turned([(a + b) / 2., f + 0.001, (z0 + z1) / 2.], [90., 0., 0.]), |s| { s.plate("Enamel", &rr(b - a, z1 - z0, 0.020, 6), 0., 0.022, 0.009, 0.); s.plate("Iron", &rr(b - a + 0.012, z1 - z0 + 0.012, 0.024, 6), -0.001, 0.006, 0.002, 0.) });
            s.taper("Steel", &crate::model::curve::spline(&[[b - 0.045, f - 0.020, (z0 + z1) / 2. + 0.012], [b - 0.050, f - 0.050, (z0 + z1) / 2. + 0.010], [b - 0.10, f - 0.056, (z0 + z1) / 2. - 0.004]], false, 6), &|t| 0.0065 + 0.003 * t, 12);
            for z in [z0 + 0.035, z1 - 0.035] { s.on(at([a - 0.002, f - 0.006, z - 0.018]), |s| s.turned("Iron", &[[0.007, 0.], [0.008, 0.002], [0.008, 0.034], [0.007, 0.036]], 12)) }
        });
    };
    leaf(s, format!("Fire{}", k + 1), -x + 0.03, -0.035, 0.52, top - 0.075);
    leaf(s, format!("Ash{}", k + 1), -x + 0.03, -0.035, 0.18, 0.49);
    leaf(s, format!("Oven{}", k + 1), -0.005, x - 0.025, 0.18, top - 0.075);
    s.bar("Steel", &[[-x - 0.004, f - 0.060, top - 0.045], [0., f - 0.060, top - 0.045], [x + 0.004, f - 0.060, top - 0.045]], 0.0085, 14);
    for sx in [-1., 1.] { s.taper("Iron", &[[sx * (x - 0.02), f - 0.012, top - 0.018], [sx * (x - 0.02), f - 0.045, top - 0.028], [sx * (x - 0.02), f - 0.060, top - 0.045]], &|_| 0.0075, 10) }
}

fn hearth(s: &mut Shop, w: f64) {
    // A raised hearth of stone with its fire, a pot on a crane, under a hood of plaster on oak.
    let x = w / 2.;
    let c = Cut { bevel: 0.012, rough: 0.008, bulge: 0.006, grain: 0, knock: 0.25 };
    let rows = 3;
    let deck = 0.46;
    for r in 0..rows {
        let (z0, z1) = (deck * r as f64 / rows as f64, deck * (r + 1) as f64 / rows as f64);
        let n = ((w / 0.34).round() as usize).max(2);
        let mut cuts = vec![-x];
        for i in 1..n { cuts.push(-x + w * (i as f64 + if r % 2 == 1 { 0.32 } else { -0.05 } + s.w.d.from(-0.08, 0.08)) / n as f64) }
        cuts.push(x);
        for q in cuts.windows(2) { let j = s.w.d.from(-0.008, 0.008); s.block("Rock", [q[0] + 0.003, -0.34 + j, z0 + 0.003], [q[1] - 0.003, 0.31, z1 - 0.003], &c) }
    }
    s.board("Ash", [-x + 0.012, -0.32, 0.], [x - 0.012, 0.30, deck - 0.012]);
    s.block("Rock", [-x - 0.03, -0.38, deck], [x + 0.03, 0.31, deck + 0.06], &c);
    // Its back and cheeks, black with soot.
    let z = deck + 0.06;
    s.block("Iron", [-x, 0.235, z], [x, 0.31, 1.52], &c);
    for sx in [-1., 1.] { let mut a = z; while a < 1.42 { let b = (a + s.w.d.from(0.16, 0.24)).min(1.42); let (p, q) = if sx < 0. { (-x, -x + 0.13) } else { (x - 0.13, x) }; let out = s.w.d.from(-0.006, 0.006); s.block("Rock", [p, -0.29 + out, a + 0.003], [q, 0.235, b - 0.003], &c); a = b } }
    s.block("Wood", [-x - 0.05, -0.36, 1.42], [x + 0.05, -0.20, 1.58], &Cut { bevel: 0.012, rough: 0.006, bulge: 0., grain: 0, knock: 0.5 });
    let q = |hx: f64, y0: f64, z: f64| -> Vec<D3> { vec![[-hx, y0, z], [hx, y0, z], [hx, 0.31, z], [-hx, 0.31, z]] };
    s.shell("Plaster", &[q(x - 0.005, -0.265, 1.50), q(x - 0.005, -0.265, 1.60), q(x * 0.82, -0.16, 1.85), q(x * 0.66, -0.06, 2.12), q(x * 0.58, -0.02, 2.36), q(x * 0.58, -0.02, 2.985)]);
    // Beams along its sides carry the hood to the wall.
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x - 0.02, -x + 0.12) } else { (x - 0.12, x + 0.02) }; s.block("Wood", [a, -0.20, 1.415], [b, 0.31, 1.56], &Cut { bevel: 0.010, rough: 0.005, bulge: 0., grain: 1, knock: 0.4 }) }
    // Logs on two irons, embers under them.
    for sx in [-1., 1.] { let u = sx * w * 0.17; s.taper("Iron", &crate::model::curve::spline(&[[u, 0.15, z + 0.07], [u, -0.02, z + 0.075], [u, -0.13, z + 0.07], [u, -0.155, z + 0.14], [u, -0.15, z + 0.23]], false, 6), &|_| 0.009, 10); s.on(at([u, -0.15, z + 0.225]), |s| s.turned("Iron", &[[0.009, 0.], [0.020, 0.010], [0.022, 0.022], [0.014, 0.036], [0., 0.042]], 16)); s.taper("Iron", &[[u - 0.05, -0.15, z], [u, -0.14, z + 0.075], [u + 0.05, -0.15, z]], &|_| 0.008, 8) }
    for (a, b, r) in [([-w * 0.27, 0.05, z + 0.115], [w * 0.26, 0.02, z + 0.125], 0.044), ([-w * 0.25, -0.055, z + 0.112], [w * 0.28, -0.05, z + 0.108], 0.037), ([-w * 0.20, -0.02, z + 0.185], [w * 0.22, 0.03, z + 0.195], 0.038)] { let d = s.w.d.from(0., 3.); s.taper("Charred", &(0..=14).map(|i| { let t = i as f64 / 14.; std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t + if k == 2 { 0.006 * (t * 7. + d).sin() } else { 0. }) }).collect::<Vec<D3>>(), &|t| r * (1. + 0.10 * (t * 11. + d).sin()), 14);
        // Where it burns its crust has cracked, and it glows in there.
        for _ in 0..7 {
            let (t, q) = (s.w.d.from(0.26, 0.74), s.w.d.from(-0.9, 1.2));
            let (l, o) = (s.w.d.from(0.012, 0.030), r * (1. + 0.10 * (t * 11. + d).sin()) - 0.0035);
            let c: D3 = std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t + if k == 2 { 0.006 * (t * 7. + d).sin() } else { 0. });
            s.on(turned([c[0], c[1] - o * q.cos(), c[2] + o * q.sin()], [-q.to_degrees(), 0., 0.]), |s| s.block("Ember", [-l, -0.0045, -0.007], [l, 0.004, 0.007], &Cut { bevel: 0.002, rough: 0.004, bulge: 0., grain: 0, knock: 0.6 }));
        } }
    for _ in 0..46 { let (u, v) = (s.w.d.from(-0.24, 0.24) * w / 1.2, s.w.d.from(-0.12, 0.14)); let r = s.w.d.from(0.010, 0.026); let up = z + r * 0.5 + 0.03 * (1. - (u.abs() / (0.24 * w / 1.2)).powi(2)) * s.w.d.next(); let hot = s.w.d.next() < 0.55; s.block(if hot { "Ember" } else { "Charred" }, [u - r, v - r * 0.8, up - r * 0.6], [u + r, v + r * 0.8, up + r * 0.6], &Cut { bevel: r * 0.35, rough: r * 0.3, bulge: 0., grain: 0, knock: 0.4 }) }
    // Most of its light comes from before it, where it has room: so near to them it would bleach the logs.
    s.shines([0., -0.20, z + 0.32], 6., true);
    s.shines([0., -0.42, z + 0.50], 52., true);
    // It stands on the logs, not in front of them.
    fire(s, [0., 0.005, z + 0.085], [w * 0.52, 0.24, 0.40]);
    // A crane with a pot on its hook.
    let u = -x + 0.16;
    s.bar("Iron", &[[u, 0.20, z + 0.02], [u, 0.20, 1.1], [u, 0.20, 1.36]], 0.012, 12);
    s.limb("Iron", &[[u, 0.20, 1.30], [u + w * 0.22, 0.10, 1.30], [u + w * 0.40, 0.015, 1.30]], &[[0.012, 0.028]; 3], 0.3, [0., 0., 1.]);
    s.taper("Iron", &crate::model::curve::spline(&[[u, 0.20, 0.98], [u + w * 0.13, 0.145, 1.10], [u + w * 0.25, 0.085, 1.285]], false, 6), &|_| 0.0085, 8);
    let (px, py) = (u + w * 0.38, 0.02);
    s.chain("Iron", [px, py, 1.295], [px, py, 1.10], 0.0036, 0.036);
    pot(s, px, py, 0.84);
    // Ash that has fallen out in front.
    let n = 14;
    let o: Vec<[f64; 2]> = (0..n).map(|i| { let a = TAU * i as f64 / n as f64; let r = s.w.d.from(0.75, 1.1); [w * 0.30 * a.cos() * r, 0.02 + 0.19 * a.sin() * r] }).collect();
    s.plate("Ash", &o, z - 0.004, z + 0.012, 0.010, 0.);
}

/// A cauldron that hangs by its bail, its foot at `z`.
pub fn pot(s: &mut Shop, x: f64, y: f64, z: f64) {
    s.on(at([x, y, z]), |s| {
        let line = s.runs(&[
            &[[0., 0.], [0.050, 0.003], [0.086, 0.014], [0.114, 0.040], [0.129, 0.078], [0.127, 0.115], [0.116, 0.146], [0.1075, 0.162], [0.107, 0.171], [0.1135, 0.179]],
            &[[0.121, 0.182], [0.1235, 0.1855], [0.120, 0.1885], [0.108, 0.187]],
            &[[0.103, 0.181], [0.099, 0.168], [0.104, 0.148], [0.114, 0.125], [0.118, 0.10]],
            &[[0., 0.095]],
        ]);
        s.turned("Iron", &line, 48);
        for k in 0..3 { let a = TAU * k as f64 / 3. + 0.5; s.taper("Iron", &[[0.085 * a.cos(), 0.085 * a.sin(), 0.016], [0.098 * a.cos(), 0.098 * a.sin(), -0.01], [0.102 * a.cos(), 0.102 * a.sin(), -0.035]], &|t| 0.012 - 0.004 * t, 10) }
        let n = 16;
        s.taper("Iron", &(0..=n).map(|i| { let a = PI * i as f64 / n as f64; [0.126 * a.cos(), 0., 0.150 + 0.115 * a.sin()] }).collect::<Vec<D3>>(), &|_| 0.0046, 10);
        for sx in [-1., 1.] { s.hoop("Iron", &(0..14).map(|i| { let a = TAU * i as f64 / 14.; [sx * 0.126, 0.012 * a.cos(), 0.152 + 0.012 * a.sin()] }).collect::<Vec<D3>>(), 0.0036, 8) }
        // What is cooking in it.
        s.turned("Broth", &[[0.112, 0.140], [0.112, 0.142], [0.08, 0.1435], [0., 0.144]], 32);
    });
}

fn fridge(s: &mut Shop, p: &Piece, k: usize, w: f64) {
    let x = w / 2. - 0.004;
    let (m, r) = match p.style.as_str() { "worn" => ("Enamel", 0.07), "scifi" => ("Panel", 0.02), _ => ("Steel", 0.004) };
    let h = if p.style == "worn" { 1.45 } else { 2.0 };
    let f = -0.31;
    s.soft_box("Dark", [-x + 0.02, f + 0.09, 0.], [x - 0.02, 0.28, 0.07], 0.002, 0.002);
    let o = rr(2. * x, h - 0.06, r, s.seg(8));
    s.on(turned([0., 0., 0.06 + (h - 0.06) / 2.], [90., 0., 0.]), |s| s.plate(m, &o, -0.31, -f - 0.055, 0.004, 0.004));
    let split = if p.style == "worn" { 0. } else { 0.72 };
    for (name, z0, z1) in if split > 0. { vec![("Freezer", 0.062, split - 0.003), ("Fridge", split + 0.003, h - 0.002)] } else { vec![("Fridge", 0.064, h - 0.002)] } {
        let mv = Mover { name: format!("{name}{}", k + 1), at: [-x, f + 0.05, z0], axis: [0., 0., -1.], slides: false, most: 110. };
        s.moves(mv, |s| {
            let o = if p.style == "scifi" { cut8(2. * x, z1 - z0, 0.03) } else { rr(2. * x, z1 - z0, r, s.seg(8)) };
            s.on(turned([0., f + 0.054, (z0 + z1) / 2.], [90., 0., 0.]), |s| { s.plate("Rubber", &o.iter().map(|q| [q[0] * 0.97, q[1] * 0.985]).collect::<Vec<_>>(), 0., 0.012, 0., 0.); s.plate(m, &o, 0.008, if p.style == "worn" { 0.075 } else { 0.056 }, if p.style == "worn" { 0.026 } else { 0.004 }, 0.003) });
            if p.style == "worn" { let y = f - 0.021; let z = 0.86; s.taper("Steel", &crate::model::curve::spline(&[[x - 0.075, y + 0.002, z + 0.13], [x - 0.075, y - 0.038, z + 0.10], [x - 0.075, y - 0.046, z], [x - 0.075, y - 0.038, z - 0.10], [x - 0.075, y + 0.002, z - 0.13]], false, 6), &|t| 0.0095 + 0.004 * (PI * t).sin(), 14); s.on(turned([-0.12, y, z1 - 0.17], [90., 0., 0.]), |s| s.plate("Steel", &rr(0.13, 0.026, 0.012, 5), 0., 0.004, 0.0015, 0.)) }
            else if p.style == "scifi" { s.on(turned([x - 0.09, f - 0.002, z0 + (z1 - z0) * 0.5], [90., 0., 0.]), |s| { s.plate("Dark", &cut8(0.036, 0.24, 0.01), 0., 0.004, 0.001, 0.); s.plate("Glow", &rr(0.004, 0.16, 0.0015, 2), 0.004, 0.005, 0., 0.) }) }
            else { let (a, b) = if name == "Fridge" { (z0 + 0.06, z0 + 0.56) } else { (z1 - 0.50, z1 - 0.06) }; s.bar("Steel", &[[x - 0.05, f - 0.045, a], [x - 0.05, f - 0.045, (a + b) / 2.], [x - 0.05, f - 0.045, b]], 0.0095, 18); for z in [a + 0.04, b - 0.04] { s.on(turned([x - 0.05, f - 0.002, z], [90., 0., 0.]), |s| s.turned("Steel", &[[0.0075, 0.], [0.0075, 0.043]], 14)) } }
        });
    }
    let _ = disc;
}
