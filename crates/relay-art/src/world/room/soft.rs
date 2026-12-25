//! Beds and rugs. A bed's covers are cloth that falls on it ([`covers`]).

use super::case::livery;
use super::seat::{fielded, shaped, turned_leg};
use super::shop::{at, cut8, disc, rr, turned, Pad, Shop};
use super::Piece;
use crate::recipe::{Cloth, Cut as Shaped, Fall, Shape, Solid};
use crate::tex::noise;
use crate::world::kit::Cut;
use relay_mesh::math::{Xf, D3};
use std::f64::consts::{PI, TAU};

pub const BEDS: [&str; 4] = ["single", "double", "bunk", "pallet"];
pub const RUGS: [&str; 4] = ["woven", "plain", "round", "hide"];

pub fn usual(what: &str, kind: &str, style: &str) -> D3 {
    match (what, kind, style) {
        ("rug", "round", _) => [2.00, 2.00, 0.014],
        ("rug", "hide", _) => [1.90, 1.60, 0.014],
        ("rug", _, _) => [2.60, 1.70, 0.012],
        (_, "double", "medieval") => [1.70, 2.12, 1.35],
        (_, "double", _) => [1.72, 2.12, 1.00],
        (_, "bunk", _) => [1.00, 2.06, 1.85],
        (_, "pallet", _) => [0.95, 1.95, 0.34],
        (_, _, "medieval") => [1.05, 2.06, 1.10],
        _ => [1.00, 2.08, 0.95],
    }
}

/// Where a bed's mattress lies: its corners.
pub fn mattress(p: &Piece) -> [D3; 2] {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    match (p.kind.as_str(), p.style.as_str()) {
        ("pallet", _) => [[-x + 0.03, -y + 0.03, h - 0.19], [x - 0.03, y - 0.03, h - 0.02]],
        ("bunk", _) => [[-x + 0.055, -y + 0.055, 0.36], [x - 0.055, y - 0.055, 0.50]],
        (_, "medieval") => [[-x + 0.055, -y + 0.055, 0.36], [x - 0.055, y - 0.06, 0.55]],
        (_, "modern") => [[-x + 0.03, -y + 0.04, 0.29], [x - 0.03, y - 0.08, 0.52]],
        (_, "worn") => [[-x + 0.04, -y + 0.05, 0.40], [x - 0.04, y - 0.05, 0.56]],
        _ => [[-x + 0.10, -y + 0.10, 0.36], [x - 0.10, y - 0.16, 0.50]],
    }
}

/// The covers of a bed as cloth: each stuff and how it falls. The head is at +y.
pub fn covers(p: &Piece) -> Vec<(&'static str, Shape)> {
    if p.what != "bed" || p.fill <= 0. { return Vec::new() }
    let [lo, hi] = mattress(p);
    let (w, l) = (hi[0] - lo[0], hi[1] - lo[1]);
    let mid = [(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2.];
    let bed = |z0: f64, z1: f64, more: f64| Shape::Solid(Box::new(Solid::Moved { of: Shape::Box { size: [w + more, l + more, z1 - z0], bev: 0.045, seg: 4 }, xf: Xf::translate([mid[0], mid[1], (z0 + z1) / 2.]) }));
    let of = |name: &str| crate::cloth::FABRICS.iter().find(|f| f.0 == name).map(|f| (f.1, f.2)).expect("a fabric of its own");
    let make = |fabric: &str, cw: f64, cl: f64, y: f64, z: f64, on: Vec<Shape>, rumple: f64, seed: u64, turn: f64, thick: f64, step: f64| {
        let (mut f, t) = of(fabric);
        let t = t.max(thick);
        if thick > 0. { f.bend *= 1.4 }
        Shape::Solid(Box::new(Solid::Cloth(Box::new(Cloth {
            fall: Fall { cut: Shaped::Rect { w: cw, h: cl, lay: None }, fabric: f, step, at: Some(Xf::at_rot([mid[0], y, z], [0., 0., turn])), on, floor: Some(0.), pin: Vec::new(), slack: 0., rumple, seed: seed + p.seed, friction: 0.9 + 1.2 * rumple, gravity: 1., wind: [0.; 3], time: 3.2, gap: t / 2. + 0.0012 + step * 0.05, least: t / 2. + 0.0008, layers: true },
            t, hem: 0.010, tris: 9000, cord: None, extra: None, trim: None, fine: None, under: None,
        }))))
    };
    let top = hi[2] + 0.02;
    let mut v = Vec::new();
    // A bed with sides holds its covers in; one without lets them hang.
    let hangs = if p.kind == "bunk" { 0.10 } else { match p.style.as_str() { "modern" => 0.34, "worn" => 0.30, "medieval" => 0.22, _ => 0.115 } };
    let mess = match p.style.as_str() { "worn" => 1.7, "scifi" => 0.22, "medieval" => 1.7, _ => 1.5 };
    let mut on = vec![bed(lo[2], hi[2] + 0.012, 0.01)];
    // What stands beside the mattress holds them too.
    let [w0, d0, _] = p.size;
    let rail = |w: f64, d: f64, z0: f64, z1: f64| Shape::Solid(Box::new(Solid::Moved { of: Shape::Box { size: [w, d, z1 - z0], bev: 0.006, seg: 2 }, xf: Xf::translate([0., 0., (z0 + z1) / 2.]) }));
    match (p.kind.as_str(), p.style.as_str()) {
        ("bunk", _) => {}
        ("pallet", _) => on.push(rail(w0 + 0.034, d0 + 0.02, 0., 0.150)),
        (_, "medieval") => on.push(rail(w0 - 0.036, d0 - 0.18, 0.24, 0.424)),
        (_, "modern") => on.push(rail(w0 + 0.020, d0 + 0.020, 0.155, 0.300)),
        (_, "worn") => on.push(rail(w0 - 0.050, d0 - 0.06, 0.33, 0.376)),
        _ => on.push(rail(w0 - 0.02, d0 - 0.02, 0.12, 0.362)),
    }
    let long = l * if p.style == "worn" { 0.62 } else { 0.74 };
    // A board at the foot stops them there.
    let foot = match p.style.as_str() { _ if p.kind == "bunk" || p.kind == "pallet" => 0., "medieval" => 0.045, "worn" => 0.030, _ => -hangs * 0.7 };
    let main = if p.style == "medieval" { "wool" } else { "cotton" };
    v.push(("Blanket", make(main, w + 2. * hangs, long - foot, lo[1] + (long + foot) / 2., top + 0.03, on.clone(), mess, 3, match p.style.as_str() { "worn" => 7., "medieval" => 1.6, "scifi" => 0., _ => -1.4 }, match p.style.as_str() { "modern" => 0.011, "scifi" => 0.013, "medieval" => 0.011, _ => 0.008 }, if p.style == "scifi" { 0.024 } else { 0.026 })));
    v
}

/// Something turned whose bellies are round, as a ball is, whatever few places are told of it.
fn ball(s: &mut Shop, mat: &'static str, prof: &[[f64; 2]]) {
    if s.level() > 1 { s.turned(mat, prof, 16); return }
    let line: Vec<D3> = prof.iter().map(|q| [q[0], 0., q[1]]).collect();
    let round: Vec<[f64; 2]> = crate::model::curve::spline(&line, false, 4).into_iter().map(|q| [q[0].max(0.), q[2]]).collect();
    s.turned(mat, &round, 34);
}

pub fn bed(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let [lo, hi] = mattress(p);
    let c = Pad { r: 0.045, crown: 0.012, bulge: 0.012, folds: match p.style.as_str() { _ if p.kind == "bunk" => 0.0022, "medieval" => 0.009, "worn" => 0.006, _ => 0.002 }, sag: match p.style.as_str() { "medieval" | "worn" => 0.022, _ => 0.004 }, pipe: Some(if p.style == "scifi" { "Cloth" } else { "Linen" }), ..Pad::default() };
    let pillow = |s: &mut Shop, cx: f64, z: f64, w: f64, t: f64| { let tip = s.w.d.from(-5., 5.); s.on(turned([cx, hi[1] - 0.235, z + 0.060 * t], [10., 0., tip]), |s| s.pillow("Linen", w / 2., 0.215, 0.165 * t)) };
    match (p.kind.as_str(), p.style.as_str()) {
        ("pallet", _) => {
            for k in 0..9 { let v = -y + d * (k as f64 + 0.5) / 9.; let off = s.w.d.from(-0.01, 0.01); s.board("Wood", [-x + off, v - 0.045, 0.120], [x + off, v + 0.045, 0.142]) }
            for u in [-x + 0.05, 0., x - 0.05] { s.board("Wood", [u - 0.045, -y, 0.098], [u + 0.045, y, 0.120]); for v in [-y + 0.06, 0., y - 0.06] { s.board("Wood", [u - 0.045, v - 0.06, 0.0], [u + 0.045, v + 0.06, 0.098]) } }
            s.pad("Sacking", [lo[0], lo[1], 0.142], hi, &Pad { folds: 0.017, sag: 0.052, r: 0.075, crown: 0.034, bulge: 0.020, corner: 0.11, pipe: Some("Sacking"), tufts: vec![[-0.19, -0.62], [0.20, -0.60], [-0.18, -0.02], [0.21, 0.03], [-0.20, 0.55], [0.18, 0.58]], deep: 0.020, ..c });
            // Tied through with twine, the ends left long.
            if s.level() == 0 { for (u, v) in [(-0.19, -0.62), (0.20, -0.60), (-0.18, -0.02), (0.21, 0.03)] { let z = hi[2] - 0.004; for k in 0..2 { let a = s.w.d.from(0., TAU); s.bar("Straw2", &[[u, v, z - 0.012], [u + 0.012 * a.cos(), v + 0.012 * a.sin(), z + 0.012], [u + 0.034 * a.cos(), v + 0.034 * a.sin(), z + 0.004 + 0.004 * f64::from(k)]], 0.0016, 5) } } }
            // Straw comes out of a seam.
            if s.level() == 0 { for k in 0..150 { let a = s.w.d.from(0., TAU); let near = k % 3 == 0; let foot = k % 2 == 0; let along = s.w.d.from(-0.22, 0.22); let z = if near { 0.17 + s.w.d.from(0., 0.07) } else { 0.004 + s.w.d.from(0., 0.012) }; let off = if near { s.w.d.from(-0.02, 0.02) } else { s.w.d.from(-0.14, 0.02) }; let q = if foot { [-0.10 + along * 1.3, lo[1] + off, z] } else { [lo[0] + off, lo[1] + 0.35 + along, z] }; let a = if near { if foot { -PI / 2. + (a / TAU - 0.5) * 1.9 } else { PI + (a / TAU - 0.5) * 1.9 } } else { a }; let l = s.w.d.from(0.05, 0.14); let up = s.w.d.from(-0.1, 0.1); s.bar("Straw", &[q, [q[0] + l * a.cos() * 0.5, q[1] + l * a.sin() * 0.5, (q[2] + up * l).max(0.004)], [q[0] + l * a.cos(), q[1] + l * a.sin(), (q[2] + up * l * 0.6).max(0.003)]], 0.0014, 4) } }
            let tip = s.w.d.from(-14., 14.);
            s.on(turned([0.03, hi[1] - 0.235, hi[2] + 0.035], [8., 0., tip]), |s| s.pillow("Sacking", 0.24, 0.19, 0.11));
        }
        ("bunk", st) => {
            // Two berths, one over the other: where each one's bed stands.
            let tiers = [lo[2] - 0.02, h - 0.52];
            match st {
                "medieval" => {
                    let l = 0.075;
                    for sx in [-1., 1.] { for sy in [-1., 1.] {
                        let q = [sx * (x - l / 2.), sy * (y - l / 2.)];
                        s.board("Wood", [q[0] - l / 2., q[1] - l / 2., 0.], [q[0] + l / 2., q[1] + l / 2., h - 0.07]);
                        s.on(at([q[0], q[1], h - 0.072]), |s| { s.turned("Wood", &[[0.034, 0.], [0.039, 0.004], [0.039, 0.010], [0.022, 0.018], [0.019, 0.022]], 28); ball(s, "Wood", &[[0.019, 0.020], [0.033, 0.034], [0.037, 0.050], [0.030, 0.068], [0.014, 0.079], [0., 0.082]]) });
                        // Pegs through each joint.
                        for z in tiers { for (e, u) in [(0.022, 0.012), (-0.022, -0.012)] { s.stud("Trim", [sx * x, sy * (y - l / 2.) + u, z + 0.005 + e], [sx, 0., 0.], 0.0065, 0.006); s.stud("Trim", [sx * (x - l / 2.) + u, sy * y, z + 0.005 + e], [0., sy, 0.], 0.0065, 0.006) } }
                    } }
                    for z in tiers {
                        for sx in [-1., 1.] { s.board("Wood", [sx * (x - 0.030) - 0.017, -y + l - 0.002, z - 0.075], [sx * (x - 0.030) + 0.017, y - l + 0.002, z + 0.065]) }
                        for sy in [-1., 1.] {
                            // Boards let into two rails close each end.
                            let (v, tall) = (sy * (y - 0.036), if sy > 0. { 0.36 } else { 0.27 });
                            s.board("Wood", [-x + l - 0.002, v - 0.018, z - 0.075], [x - l + 0.002, v + 0.018, z + 0.065]);
                            s.board("Wood", [-x + l - 0.002, v - 0.018, z + tall - 0.055], [x - l + 0.002, v + 0.018, z + tall]);
                            s.boards("Wood", [-x + l, v - 0.008, z + 0.060], [x - l, v + 0.008, z + tall - 0.050], 0, 5, 0.004, 0.);
                            // Tongues between them: no light comes through.
                            s.board("Wood", [-x + l, v - 0.003, z + 0.060], [x - l, v + 0.003, z + tall - 0.050]);
                        }
                    }
                    s.board("Wood", [x - 0.044, -y + 0.55, h - 0.24], [x - 0.012, y - l + 0.002, h - 0.17]);
                    s.board("Wood", [x - 0.044, -y + 0.55, h - 0.52], [x - 0.012, -y + 0.61, h - 0.235]);
                }
                "scifi" => {
                    // Head and foot are two shells; a tray hangs between them at each height.
                    let t = 0.075;
                    for sy in [-1., 1.] {
                        let face = |s: &mut Shop, out: f64, f: &mut dyn FnMut(&mut Shop)| s.on(turned([0., sy * (y - if out > 0. { 0. } else { t }), h / 2.], [if sy * out > 0. { -90. } else { 90. }, 0., 0.]), |s| f(s));
                        s.on(turned([0., sy * y - if sy > 0. { 0. } else { -t }, h / 2.], [90., 0., 0.]), |s| s.plate("Panel", &cut8(w, h, 0.12), 0., t, 0.014, 0.014));
                        face(s, 1., &mut |s| { s.plate("Panel2", &cut8(w - 0.16, h - 0.16, 0.09), -0.003, 0.006, 0.003, 0.); s.plate("Dark", &cut8(w * 0.42, 0.14, 0.03), 0.004, 0.010, 0.002, 0.); s.plate("Glow", &rr(w * 0.30, 0.010, 0.004, 2), 0.009, 0.0115, 0., 0.) });
                        if sy < 0. {
                            // Which berth it is, a locker for boots under that, and slots for its air.
                            let f = -y - 0.006;
                            super::scene::stencil(s, "Panel", "B2", [-w * 0.30, h * 0.66], f - 0.0006, 0.20);
                            s.front("Lacquer", [-w / 2. + 0.085, h * 0.62], [w / 2. - 0.085, h * 0.62 + 0.022], f - 0.0008, 0.002, 0., 0.);
                            s.front("Dark", [-w * 0.33, 0.130], [w * 0.33, h * 0.36 + 0.004], f - 0.0004, 0.002, 0.022, 0.);
                            s.front("Panel", [-w * 0.33 + 0.004, 0.134], [w * 0.33 - 0.004, h * 0.36], f - 0.009, 0.012, 0.020, 0.003);
                            s.front("Dark", [w * 0.12, h * 0.36 - 0.075], [w * 0.27, h * 0.36 - 0.035], f - 0.0105, 0.004, 0.010, 0.001);
                            if s.level() < 2 { for k in 0..5 { let z = 0.175 + 0.020 * f64::from(k); s.front("Dark", [-w * 0.26, z], [w * 0.02, z + 0.008], f - 0.0095, 0.001, 0.004, 0.) } }
                            if s.level() == 0 { super::case::printed(s, "Panel2", "Panel", [-w * 0.28, h * 0.36 - 0.075], 0.040, f - 0.0094); super::case::printed(s, "Panel", "Panel2", [w * 0.10, h * 0.665], 0.034, f - 0.0006) }
                        }
                        s.soft_box("Dark", [-x + 0.10, sy * (y - t / 2.) - 0.045, -0.0], [x - 0.10, sy * (y - t / 2.) + 0.045, 0.030], 0.004, 0.);
                    }
                    for (k, z) in tiers.into_iter().enumerate() {
                        let e = y - t + 0.004;
                        s.soft_box("Panel2", [-x + 0.012, -e, z - 0.115], [x - 0.012, e, z + 0.004], 0.022, 0.012);
                        // A lip on each long side, lower where one climbs in.
                        for sx in [-1., 1.] { let o: Vec<[f64; 2]> = if sx < 0. { vec![[-e, z - 0.03], [e, z - 0.03], [e, z + 0.22], [-e, z + 0.22]] } else { vec![[-e, z - 0.03], [e, z - 0.03], [e, z + 0.22], [e - 0.42, z + 0.22], [e - 0.56, z + 0.070], [-e, z + 0.070]] }; s.on(turned([sx * (x - 0.030) - 0.016, 0., 0.], [90., 0., 90.]), |s| s.plate("Panel", &o, 0., 0.032, 0.008, 0.008)) }
                        s.soft_box("Dark", [x - 0.016, -e * 0.86, z - 0.082], [x - 0.007, e * 0.86, z - 0.046], 0.003, 0.);
                        s.soft_box("Glow", [x - 0.0085, -e * 0.80, z - 0.068], [x - 0.0050, e * 0.80, z - 0.060], 0., 0.);
                        // A lamp to read by, on the shell at one's head.
                        s.soft_box("Dark", [-0.16, y - t - 0.026, z + 0.36], [0.16, y - t + 0.003, z + 0.405], 0.004, 0.004);
                        s.soft_box("Glow", [-0.14, y - t - 0.020, z + 0.3575], [0.14, y - t - 0.004, z + 0.361], 0., 0.);
                        if k == 1 { for v in [-0.02, 0.44] { s.limb("Steel", &[[x - 0.030, v, z + if v > 0.3 { 0.20 } else { 0.05 }], [x - 0.030, v, z + 0.325]], &[[0.012, 0.012]; 2], 0.9, [1., 0., 0.]) } s.bar("Dark", &[[x - 0.030, -0.06, z + 0.325], [x - 0.030, 0.21, z + 0.325], [x - 0.030, 0.48, z + 0.325]], 0.015, 14) }
                    }
                }
                _ => {
                    let l = 0.040;
                    for sx in [-1., 1.] { for sy in [-1., 1.] {
                        let q = [sx * (x - l / 2.), sy * (y - l / 2.)];
                        s.bar("Iron", &[[q[0], q[1], 0.02], [q[0], q[1], h * 0.5], [q[0], q[1], h]], l / 2., 18);
                        s.on(at([q[0], q[1], 0.]), |s| s.turned("Rubber", &[[0.021, 0.], [0.0245, 0.005], [0.0245, 0.026], [0.019, 0.034]], 18));
                        s.on(at([q[0], q[1], h - 0.004]), |s| s.turned("Iron", &[[0.021, 0.], [0.023, 0.004], [0.018, 0.014], [0., 0.018]], 18));
                        // Where the upper bed is slotted on the lower, and the plates that the rails hook in.
                        s.on(at([q[0], q[1], h * 0.52]), |s| s.turned("Iron", &[[0.019, 0.], [0.0245, 0.004], [0.0245, 0.050], [0.019, 0.054]], 18));
                        for z in tiers { s.board("Iron", [q[0] - 0.024, q[1] - if sy > 0. { 0.075 } else { 0.018 }, z - 0.055], [q[0] + 0.024, q[1] + if sy > 0. { 0.018 } else { 0.075 }, z + 0.050]); for (v, e) in [(0.050, -0.028), (0.050, 0.024)] { s.stud("Steel", [sx * (x + 0.004), q[1] - sy * v, z + e], [sx, 0., 0.], 0.0075, 0.007) } }
                    } }
                    for z in tiers {
                        // Rails of angle iron with springs hooked from side to side.
                        for sx in [-1., 1.] { let u = sx * (x - 0.017); s.board("Iron", [u - 0.003, -y + l - 0.004, z - 0.045], [u + 0.003, y - l + 0.004, z + 0.030]); s.board("Iron", [(u - sx * 0.034).min(u), -y + l - 0.004, z - 0.045], [(u - sx * 0.034).max(u), y - l + 0.004, z - 0.040]) }
                        for k in 0..13 { let v = -y + 0.10 + (d - 0.2) * k as f64 / 12.; s.limb("Steel", &[[-x + 0.018, v, z - 0.006], [0., v, z - 0.018], [x - 0.018, v, z - 0.006]], &[[0.022, 0.0022]; 3], 0.1, [0., 0., 1.]) }
                        for sy in [-1., 1.] {
                            let (v, top) = (sy * (y - l / 2.), z + if sy > 0. { 0.34 } else { 0.27 });
                            for q in [z - 0.020, top] { s.bar("Iron", &[[-x + l * 0.6, v, q], [0., v, q], [x - l * 0.6, v, q]], 0.0125, 14) }
                            for k in 1..7 { let u = -x + l / 2. + (w - l) * k as f64 / 7.; s.bar("Iron", &[[u, v, z - 0.020], [u, v, (z + top) / 2.], [u, v, top]], 0.0052, 8) }
                        }
                    }
                    // A bent rail keeps one in.
                    let up = h - 0.20;
                    s.bar("Iron", &crate::model::curve::spline(&[[x - 0.020, -y + 0.60, h - 0.50], [x - 0.020, -y + 0.60, up - 0.06], [x - 0.020, -y + 0.66, up], [x - 0.020, 0.1, up], [x - 0.020, y - l * 0.6, up]], false, 6), 0.0115, 12);
                }
            }
            for z in tiers {
                let dz = z + 0.004 - lo[2];
                if st == "medieval" { let n = 11; for k in 0..n { let v = -y + 0.10 + (d - 0.20) * k as f64 / (n - 1) as f64; s.board("Wood", [-x + 0.03, v - 0.035, z - 0.012], [x - 0.03, v + 0.035, z + 0.002]) } }
                s.pad(if st == "scifi" { "Cloth" } else { "Ticking" }, [lo[0], lo[1] + if st == "scifi" { 0.03 } else { 0. }, lo[2] + dz], [hi[0], hi[1] - if st == "scifi" { 0.03 } else { 0. }, hi[2] + dz], &c);
                pillow(s, 0., hi[2] + dz, 0.55, 0.9);
            }
            // A ladder on the open side, hooked over the upper rail.
            let (rail, rung) = match st { "medieval" => ("Wood", "Wood"), "scifi" => ("Dark", "Steel"), _ => ("Iron", "Iron") };
            let top = h - 0.46;
            for v in [-y + 0.12, -y + 0.48] {
                s.limb(rail, &[[x + 0.13, v, 0.], [x + 0.018, v, top]], &[[0.036, 0.022]; 2], if st == "medieval" { 0.2 } else { 0.7 }, [1., 0., 0.]);
                s.on(turned([x + 0.13, v, 0.], [0., 0., 0.]), |s| s.soft_box("Rubber", [-0.021, -0.014, 0.], [0.021, 0.014, 0.020], 0.003, 0.));
                if st != "medieval" { s.bar("Steel", &crate::model::curve::spline(&[[x + 0.026, v, top - 0.05], [x + 0.022, v, top + 0.015], [x + 0.002, v, top + 0.030], [x - 0.020, v, top + 0.015], [x - 0.022, v, top - 0.02]], false, 5), 0.0055, 8) }
            }
            for k in 0..4 { let t = (k as f64 + 0.9) / 4.6; let u = x + 0.13 - 0.112 * t; if st == "medieval" { s.bar(rung, &[[u, -y + 0.10, top * t], [u, -y + 0.30, top * t], [u, -y + 0.50, top * t]], 0.0145, 14) } else { s.soft_box(rung, [u - 0.026, -y + 0.12, top * t - 0.006], [u + 0.020, -y + 0.48, top * t + 0.006], 0.002, 0.) } }
        }
        (_, "medieval") => {
            let l = 0.085;
            for sx in [-1., 1.] {
                turned_leg(s, "Wood", [sx * (x - l / 2.), -y + l / 2.], 0., 0.78, l);
                s.on(at([sx * (x - l / 2.), -y + l / 2., 0.778]), |s| { s.turned("Wood", &[[0.036, 0.], [0.042, 0.004], [0.042, 0.010], [0.026, 0.016], [0.022, 0.020]], 34); ball(s, "Wood", &[[0.022, 0.018], [0.036, 0.034], [0.042, 0.054], [0.036, 0.075], [0.018, 0.090], [0., 0.095]]) });
                turned_leg(s, "Wood", [sx * (x - l / 2.), y - l / 2.], 0., h - 0.12, l);
                s.on(at([sx * (x - l / 2.), y - l / 2., h - 0.122]), |s| { s.turned("Wood", &[[0.036, 0.], [0.042, 0.004], [0.042, 0.010], [0.026, 0.016], [0.022, 0.020]], 34); ball(s, "Wood", &[[0.022, 0.018], [0.038, 0.038], [0.044, 0.060], [0.037, 0.084], [0.018, 0.102], [0., 0.108]]) });
                s.board("Wood", [sx * (x - 0.040) - 0.018, -y + l, 0.24], [sx * (x - 0.040) + 0.018, y - l, 0.42]);
            }
            let i = x - l + 0.001;
            // Head and foot: panels in rails.
            for (yy, top, n) in [(-y + 0.028, 0.70, 3), (y - 0.058, h - 0.22, 3)] {
                s.board("Wood", [-i, yy, 0.24], [i, yy + 0.034, 0.36]);
                s.board("Wood", [-i, yy, top - 0.075], [i, yy + 0.034, top]);
                for k in 1..n { let u = -i + 2. * i * k as f64 / n as f64; s.board("Wood", [u - 0.030, yy + 0.001, 0.359], [u + 0.030, yy + 0.033, top - 0.074]) }
                for k in 0..n { let (a, b) = (-i + 2. * i * k as f64 / n as f64 + if k > 0 { 0.030 } else { 0. }, -i + 2. * i * (k + 1) as f64 / n as f64 - if k + 1 < n { 0.030 } else { 0. }); fielded(s, "Wood", [a, 0.359], [b, top - 0.074], yy + 0.012, 0.011) }
            }
            shaped(s, "Wood", -i, i, y - 0.058, 0.034, &|_| h - 0.222, &|q| { let a = (2. * q - 1.).abs(); h - 0.19 + 0.13 * (1. - a.powf(1.8)) + 0.016 * (a * PI * 4.).cos() * (1. - a) });
            for k in 0..9 { let v = -y + 0.14 + (d - 0.28) * k as f64 / 8.; s.board("Wood", [-x + 0.05, v - 0.05, 0.335], [x - 0.05, v + 0.05, 0.355]) }
            s.pad("Ticking", lo, hi, &c);
        }
        (_, "modern") => {
            for sx in [-1., 1.] { for sy in [-1., 1.] { s.limb("Wood", &[[sx * (x - 0.10), sy * (y - 0.12), 0.], [sx * (x - 0.13), sy * (y - 0.15), 0.17]], &[[0.024, 0.024], [0.046, 0.046]], 1., [0., 1., 0.]) } }
            // A rail along each side, so that the grain runs round it.
            let (z0, z1, t) = (0.165, 0.295, 0.030);
            s.soft_box("Wood", [-x, -y, z0], [x, -y + t, z1], 0.004, 0.004);
            s.soft_box("Wood", [-x, y - 0.05 - t, z0], [x, y - 0.05, z1], 0.004, 0.004);
            for sx in [-1., 1.] { let a = sx * x; s.soft_box("Wood", [a.min(a - sx * t), -y + t + 0.0004, z0], [a.max(a - sx * t), y - 0.05 - t - 0.0004, z1], 0.004, 0.004) }
            for k in 0..9 { let v = -y + 0.12 + (d - 0.29) * k as f64 / 8.; s.board("Trim", [-x + t, v - 0.045, 0.262], [x - t, v + 0.045, 0.282]) }
            for sx in [-1., 1.] { for sy in [-1., 1.] { s.board("Trim", [sx * (x - 0.10) - 0.045, sy * (y - 0.12) - 0.045, 0.160], [sx * (x - 0.10) + 0.045, sy * (y - 0.12) + 0.045, 0.262]) } }
            // An upholstered head in channels.
            let n = ((w / 0.21).round() as usize).max(3);
            s.soft_box("Wood", [-x - 0.02, y - 0.050, 0.10], [x + 0.02, y - 0.022, h - 0.02], 0.004, 0.004);
            for k in 0..n { let (a, b) = (-x - 0.02 + (w + 0.04) * k as f64 / n as f64, -x - 0.02 + (w + 0.04) * (k + 1) as f64 / n as f64); s.on(turned([(a + b) / 2., y - 0.075, 0.28 + (h - 0.28) / 2.], [90., 0., 0.]), |s| s.pad("Cloth", [(a - b) / 2. + 0.001, -(h - 0.28) / 2., -0.028], [(b - a) / 2. - 0.001, (h - 0.28) / 2., 0.040], &Pad { r: 0.032, crown: 0.012, bulge: 0.002, folds: 0.0012, ..Pad::default() })) }
            s.pad("Linen", lo, hi, &c);
        }
        (_, "worn") => {
            // Iron: hoops at head and foot with rods in them, brass knobs gone dull, a sprung base.
            for (yy, top) in [(-y + 0.02, h * 0.78), (y - 0.02, h)] {
                let r = 0.012;
                let n = 14;
                let bend = 0.16;
                let mut line = vec![[-x + 0.02, yy, 0.02], [-x + 0.02, yy, top * 0.5]];
                line.extend((0..=n).map(|i| { let a = PI - PI / 2. * i as f64 / n as f64; [-x + 0.02 + bend + bend * a.cos(), yy, top - bend + bend * a.sin()] }));
                line.extend((0..=n).map(|i| { let a = PI / 2. - PI / 2. * i as f64 / n as f64; [x - 0.02 - bend + bend * a.cos(), yy, top - bend + bend * a.sin()] }));
                line.extend([[x - 0.02, yy, top * 0.5], [x - 0.02, yy, 0.02]]);
                s.bar("Iron", &line, r, 14);
                for z in [0.40, top - 0.20] { s.bar("Iron", &[[-x + 0.02, yy, z], [0., yy, z], [x - 0.02, yy, z]], 0.008, 10) }
                let k0 = ((w / 0.13).round() as usize).max(4);
                for k in 1..k0 { let u = -x + 0.02 + (w - 0.04) * k as f64 / k0 as f64; if k == 3 && yy < 0. { continue } s.bar("Iron", &[[u, yy, 0.40], [u, yy, (top + 0.2) / 2.], [u, yy, top - 0.20]], 0.0052, 8); for z in [0.40, top - 0.20] { s.on(at([u, yy, z - 0.011]), |s| s.turned("Iron", &[[0.006, 0.], [0.0135, 0.005], [0.0145, 0.011], [0.0135, 0.017], [0.006, 0.022]], 14)) } }
                for sx in [-1., 1.] { s.on(at([sx * (x - 0.02), yy, 0.]), |s| { s.turned("Rubber", &[[0.017, 0.], [0.020, 0.004], [0.020, 0.018], [0.014, 0.026]], 14) }); }
                for sx in [-1., 1.] { s.on(turned([sx * (x - 0.02 - bend * 0.293), yy, top - bend * 0.293 + r * 0.6], [0., sx * 45., 0.]), |s| { s.turned("Iron", &[[0.010, 0.], [0.0155, 0.003], [0.0155, 0.007], [0.009, 0.010]], 20); ball(s, "Iron", &[[0.009, 0.009], [0.018, 0.019], [0.0205, 0.030], [0.016, 0.043], [0.007, 0.050], [0., 0.0515]]) }) }
            }
            for sx in [-1., 1.] { let u = sx * (x - 0.03); s.board("Iron", [u - 0.002, -y + 0.02, 0.335], [u + 0.002, y - 0.02, 0.372]); s.board("Iron", [(u - sx * 0.032).min(u), -y + 0.02, 0.335], [(u - sx * 0.032).max(u), y - 0.02, 0.339]) }
            for k in 0..14 { let v = -y + 0.10 + (d - 0.2) * k as f64 / 13.; let sag = 0.02; s.limb("Steel", &[[-x + 0.03, v, 0.345], [0., v, 0.345 - sag], [x - 0.03, v, 0.345]], &[[0.022, 0.0022]; 3], 0.1, [0., 0., 1.]) }
            s.pad("Ticking", [lo[0], lo[1], 0.345], hi, &c);
        }
        _ => {
            // A cradle of two shells with the bed let into it.
            s.plate("Dark", &cut8(w - 0.24, d - 0.30, 0.10), 0., 0.09, 0.004, 0.);
            s.plate("Glow", &cut8(w - 0.20, d - 0.26, 0.10), 0.09, 0.102, 0., 0.);
            // The lower shell of the second tone, a dark joint, the upper one in plates with print at the foot.
            s.plate("Panel2", &cut8(w - 0.016, d - 0.016, 0.124), 0.102, 0.205, 0.003, 0.040);
            s.plate("Dark", &cut8(w - 0.040, d - 0.040, 0.115), 0.200, 0.222, 0., 0.);
            s.plate("Panel", &cut8(w, d, 0.13), 0.212, 0.36, 0.014, 0.004);
            livery(s, [-x + 0.16, 0.232], [x - 0.16, 0.338], -y);
            let o: Vec<[f64; 2]> = vec![[y - 0.17, 0.34], [y, 0.34], [y, h * 0.80], [y - 0.05, h], [y - 0.10, h - 0.01], [y - 0.135, 0.62]];
            s.on(turned([-x + 0.07, 0., 0.], [90., 0., 90.]), |s| s.plate("Panel", &o, 0., w - 0.14, 0.012, 0.012));
            s.on(turned([0., y - 0.1245, h - 0.14], [90. + 7., 0., 0.]), |s| { s.plate("Dark", &cut8(w * 0.62, 0.11, 0.02), -0.004, 0.006, 0.002, 0.); s.plate("Glow", &rr(w * 0.5, 0.010, 0.004, 2), 0.006, 0.0075, 0., 0.) });
            for sx in [-1., 1.] { let o: Vec<[f64; 2]> = vec![[y * 0.42, 0.34], [y - 0.12, 0.34], [y - 0.12, 0.60], [y - 0.22, 0.63], [y * 0.52, 0.52]]; s.on(turned([sx * (x - 0.045) - 0.03, 0., 0.], [90., 0., 90.]), |s| s.plate("Panel", &o, 0., 0.06, 0.010, 0.010)); s.soft_box("Glow", [sx * x - 0.003, -y * 0.45, 0.300], [sx * x + 0.003, y * 0.60, 0.308], 0., 0.);
                for v in [-0.62, 0.70] { s.soft_box("Dark", [sx * x - 0.0008, v * y - 0.0016, 0.216], [sx * x + 0.0008, v * y + 0.0016, 0.350], 0., 0.) }
                s.soft_box("Lacquer", [sx * x - 0.0012, y * 0.72, 0.232], [sx * x + 0.0012, y * 0.735, 0.338], 0., 0.) }
            s.plate("Dark", &cut8(w - 0.14, d - 0.18, 0.09), 0.355, 0.366, 0., 0.);
            s.pad("Linen", lo, hi, &c);
        }
    }
    if !matches!(p.kind.as_str(), "bunk" | "pallet") {
        if w > 1.35 { for sx in [-1., 1.] { pillow(s, sx * w * 0.23, hi[2], w * 0.40, 1.); } } else { pillow(s, 0., hi[2], (w * 0.66).min(0.68), 1.) }
    }
    let _ = (h, Cut { ..s.cut });
}

/// A woven rug lies in low waves, its corners a little up; its ends are fringed.
pub fn rug(s: &mut Shop, p: &Piece) {
    let [w, d, t] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let seed = p.seed as u32;
    let flat = 1. - p.age * 0.0;
    let wave = move |q: [f64; 2]| -> f64 {
        let n = |f: f64, k: u32| noise::smooth([(q[0] * f) as f32, (q[1] * f) as f32, k as f32 * 7.3 + 0.5], seed ^ k, [0; 3]) as f64 - 0.5;
        let e = (x - q[0].abs()).min(y - q[1].abs()).max(0.);
        let a = (n(1.1, 1) - 0.12).max(0.) * 0.055 + (n(3.1, 2) - 0.2).max(0.) * 0.03 * (-e / 0.25).exp();
        // One corner of a flat weave has turned up; a hide lifts all round where it dried.
        let turned = if p.kind == "plain" { 0.055 * (-((x - q[0]).hypot(y + q[1])) / 0.10).exp() } else { 0. };
        turned + (a * flat).max(0.) * (1. - (-((x + 0.05 - q[0].abs()).hypot(y + 0.05 - q[1].abs())) / 0.2).exp() * 0.6)
    };
    // Its outline: straight, round or a beast's.
    let cell = 0.045 * f64::from(1u32 << s.level().min(3));
    let edge: Vec<[f64; 2]> = match p.kind.as_str() {
        "round" => disc(x, s.seg(96)),
        "hide" => {
            // Half of it, nose to tail, then the other half with its own small differences.
            const HALF: [[f64; 2]; 22] = [[0., 1.0], [0.10, 0.99], [0.15, 0.90], [0.13, 0.80], [0.24, 0.72], [0.42, 0.74], [0.66, 0.92], [0.80, 0.94], [0.84, 0.86], [0.74, 0.70], [0.62, 0.50], [0.60, 0.20], [0.63, -0.10], [0.62, -0.36], [0.72, -0.60], [0.94, -0.84], [0.96, -0.96], [0.86, -1.0], [0.62, -0.88], [0.36, -0.80], [0.12, -0.84], [0.05, -0.92]];
            let mut v: Vec<D3> = HALF.iter().map(|q| [q[0] * y * 1.02, q[1] * x, 0.]).collect();
            v.extend(HALF.iter().rev().take(HALF.len() - 1).map(|q| [-q[0] * y * s.w.d.from(0.96, 1.05), q[1] * x * s.w.d.from(0.98, 1.01), 0.]));
            let line = crate::model::curve::spline(&v, true, 5);
            line.iter().map(|q| { let j = (noise::smooth([(q[0] * 30.) as f32, (q[1] * 30.) as f32, 0.5], seed ^ 9, [0; 3]) as f64 - 0.5) * 0.02; [q[1] * (1. + j), -q[0] * (1. + j)] }).collect()
        }
        _ => rr(w, d, 0.006, 1),
    };
    let hide = p.kind == "hide";
    let mat = if hide { "Hide" } else { "Rug" };
    let t = if hide { t * 0.20 } else if p.kind == "plain" { t * 0.55 } else { t };
    // Its rim in even steps, then a grid of points within, cut into triangles together.
    let rim: Vec<D3> = { let l: Vec<D3> = edge.iter().map(|q| [q[0], q[1], 0.]).collect(); let round = crate::model::curve::length(&l, true); if edge.len() > 8 { crate::model::curve::even(&l, ((round / cell) as usize).max(24), true) } else { let mut v = Vec::new(); for i in 0..l.len() { let (a, b) = (l[i], l[(i + 1) % l.len()]); let m = ((crate::model::curve::long(crate::model::curve::minus(b, a)) / cell).ceil() as usize).max(1); v.extend((0..m).map(|k| crate::model::curve::between(a, b, k as f64 / m as f64))) } v } };
    // Woven by hand: no side of it is ruled.
    let sway = match p.kind.as_str() { "plain" => 0.016, "woven" => 0.007, _ => 0. };
    let rim: Vec<D3> = rim.into_iter().map(|q| { let n = |k: u32| (noise::smooth([(q[0] * 4.3) as f32, (q[1] * 4.3) as f32, k as f32 * 3.1 + 0.4], seed ^ (90 + k), [0; 3]) as f64 - 0.5) * 2. * sway; [q[0] + n(1), q[1] + n(2), q[2]] }).collect();
    let edge: Vec<[f64; 2]> = rim.iter().map(|q| [q[0], q[1]]).collect();
    let inside = |q: [f64; 2]| { let n = edge.len(); let mut c = false; for i in 0..n { let (a, b) = (edge[i], edge[(i + 1) % n]); if (a[1] > q[1]) != (b[1] > q[1]) && q[0] < (b[0] - a[0]) * (q[1] - a[1]) / (b[1] - a[1]) + a[0] { c = !c } } c };
    let near = |q: [f64; 2]| { let n = edge.len(); (0..n).map(|i| { let (a, b) = (edge[i], edge[(i + 1) % n]); let (ux, uy) = (b[0] - a[0], b[1] - a[1]); let t = (((q[0] - a[0]) * ux + (q[1] - a[1]) * uy) / (ux * ux + uy * uy).max(1e-12)).clamp(0., 1.); (q[0] - a[0] - ux * t).hypot(q[1] - a[1] - uy * t) }).fold(f64::MAX, f64::min) };
    let mut pts: Vec<[f64; 2]> = rim.iter().map(|q| [q[0], q[1]]).collect();
    let count = pts.len();
    let (nx, ny) = ((w / cell) as i32, (d / cell) as i32);
    for j in 0..=ny { for i in 0..=nx { let q = [-x + w * (i as f64 + if j % 2 == 0 { 0.25 } else { 0.75 }) / nx as f64, -y + d * (j as f64 + 0.5) / ny as f64]; if inside(q) && near(q) > cell * 0.5 { pts.push(q) } } }
    let tri = delaunator::triangulate(&pts.iter().map(|q| delaunator::Point { x: q[0], y: q[1] }).collect::<Vec<_>>()).triangles;
    let faces: Vec<[usize; 3]> = tri.as_chunks::<3>().0.iter().copied().filter(|f| { let c = [0, 1].map(|k| f.iter().map(|i| pts[*i][k]).sum::<f64>() / 3.); inside(c) }).collect();
    let lift = |q: [f64; 2]| if hide { 0.012 * (-near(q) / 0.045).exp() * (0.4 + noise::smooth([(q[0] * 3.) as f32, (q[1] * 3.) as f32, 0.9], seed ^ 21, [0; 3]) as f64 * 1.6) } else { 0. };
    let wave = |q: [f64; 2]| wave(q) + lift(q);
    s.cloth_of(mat, &pts, &faces, count, t, &wave);
    if hide && s.level() < 2 {
        // Hair stands out over its rim, in tufts.
        let n = rim.len();
        for (i, a) in rim.iter().enumerate() {
            let b = rim[(i + 1) % n];
            let (ux, uy) = (b[0] - a[0], b[1] - a[1]);
            let l = ux.hypot(uy).max(1e-9);
            let out = if inside([a[0] + ux / 2. + uy / l * 0.004, a[1] + uy / 2. - ux / l * 0.004]) { [-uy / l, ux / l] } else { [uy / l, -ux / l] };
            let m = (l / 0.0015).ceil() as usize >> s.level();
            for k in 0..m {
                // Short locks that lie flat, one over the next, back along the beast as the rest of its hair does.
                let u = (k as f64 + s.w.cut.next()) / m as f64;
                let back = -0.026 * s.w.cut.next();
                let q = [a[0] + ux * u + out[0] * back, a[1] + uy * u + out[1] * back];
                let (long, side) = (s.w.cut.from(0.026, 0.042), s.w.cut.from(-0.25, 0.25));
                let lie = [out[0] * 0.75 + 0.62 * if out[0] < -0.3 { -1. } else { 1. } + uy / l * side, out[1] * 0.95 + ux / l * side];
                let k0 = lie[0].hypot(lie[1]).max(1e-6);
                let way = [lie[0] / k0, lie[1] / k0];
                let z = wave(q) + t + s.w.cut.from(0.0006, 0.0022);
                let r = s.w.cut.from(0.0013, 0.0025);
                let mut strip: [Vec<D3>; 2] = [Vec::new(), Vec::new()];
                for (v, wide, up) in [(-0.45, 0.9, -0.0034), (0.30, 1., -0.0002), (1., 0.10, -0.0040)] {
                    let c = [q[0] + way[0] * long * v, q[1] + way[1] * long * v];
                    for (j, w) in [-1., 1.].into_iter().enumerate() { strip[j].push([c[0] - way[1] * r * wide * w, c[1] + way[0] * r * wide * w, (z + up).max(0.0012)]) }
                }
                s.sheet_of(mat, &strip);
            }
        }
    }
    if p.kind == "round" {
        // Bound round its edge with a cord.
        let ring: Vec<D3> = rim.iter().map(|q| [q[0], q[1], wave([q[0], q[1]]) + t * 0.5]).collect();
        s.hoop("Fringe", &ring, t * 0.62, 8);
    }
    if p.kind == "woven" || p.kind == "plain" {
        // Its fringe: knotted ends of the warp at its two short sides.
        if s.level() < 2 { for sx in [-1., 1.] { let plain = p.kind == "plain"; let n = (d / if plain { 0.0320 } else { 0.017 }) as usize; for k in 0..n {
            let v = -y + d * (k as f64 + 0.5) / n as f64;
            let (l, a) = (s.w.cut.from(0.055, 0.075), s.w.cut.from(-0.35, 0.35));
            // Where the weave ends at that place: its edge is not straight.
            let x = if p.kind != "plain" { x } else { (0..edge.len()).filter_map(|i| { let (a, b) = (edge[i], edge[(i + 1) % edge.len()]); ((a[1] > v) != (b[1] > v)).then(|| sx * (a[0] + (b[0] - a[0]) * (v - a[1]) / (b[1] - a[1]))) }).fold(f64::MIN, f64::max) };
            let x = if x < w * 0.4 { w / 2. - 0.010 } else { x };
            let z = wave([sx * x, v]);
            if plain {
                // The ends of the warp come out of the weave side by side, four and four are tied in a knot, and from there
                // they fall to the floor, soft, and lie as they fell.
                let m = (4usize >> s.level()).max(2);
                let (l, a) = (s.w.cut.from(0.078, 0.098), s.w.cut.from(-0.30, 0.30));
                let high = z + t * 0.45;
                let fall = |u: f64| { let q = ((u - 0.012) / (0.026 + high * 0.9)).clamp(0., 1.); 1. - q * q * (3. - 2. * q) };
                let to = |u: f64, side: f64, low: f64| -> D3 { [sx * (x + u), v + side + a * (u - 0.014).max(0.), low + (high - low) * fall(u)] };
                let sunk = |q: D3| [q[0], q[1], q[2] - t * 0.18];
                for i in 0..m {
                    let o = i as f64 - (m as f64 - 1.) / 2.;
                    let wide = 4. / m as f64;
                    let (l, p, q) = (l * s.w.cut.from(0.84, 1.10), s.w.cut.from(-1., 1.), s.w.cut.from(-1., 1.));
                    let low = 0.0019 + 0.0024 * s.w.cut.next();
                    let tied = if i % 2 == 0 { 0.0011 } else { -0.0011 };
                    let mut line = vec![sunk(to(-0.0015, o * wide * 0.0070, low)), sunk(to(0.004, o * wide * 0.0060, low)), to(0.0125, o * wide * 0.0011, low), to(0.0200, o * wide * 0.0011, low), to(0.036, o * wide * 0.0034 + p * 0.0030, low), to(0.036 + (l - 0.036) * 0.5, o * wide * 0.0052 + p * 0.0075, low), to(l, o * wide * 0.0050 + q * 0.0110, 0.0016)];
                    for c in &mut line[2..4] { c[2] += tied }
                    let line = crate::model::curve::even(&crate::model::curve::spline(&line, false, 5), if s.level() == 0 { 8 } else { 4 }, false);
                    s.taper("Wool", &line, &|q| if q < 0.86 { 0.0021 - 0.0004 * q } else { 0.0018 - 0.0050 * (q - 0.86) }, 4);
                }
                let knot: Vec<D3> = (0..=4).map(|k| to(0.0105 + 0.0025 * f64::from(k), 0., 0.003)).collect();
                s.taper("Wool", &knot, &|q| 0.0026 + 0.0024 * (std::f64::consts::PI * q).sin().max(0.), 6);
                continue;
            }
            s.taper("Fringe", &[[sx * (x - 0.006), v, z + t * 0.5], [sx * (x + 0.012), v, z + t * 0.45], [sx * (x + l * 0.6), v + a * l * 0.4, 0.004], [sx * (x + l), v + a * l, 0.003]], &|q| if q < 0.22 { 0.0036 } else { 0.0026 + 0.0012 * q }, 5);
        } } }
    }
}
