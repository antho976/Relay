//! Chests that are of their own time and not one chest in four colours: a blanket box with a cushion for a lid, a tin
//! trunk that has travelled, a sealed case with its foam and its canisters; and what a machine room keeps on a shelf.

use super::shop::{at, cut8, disc, rr, turned, Mover, Pad, Shop};
use super::Piece;
use relay_mesh::math::D3;
use std::f64::consts::PI;

fn lid(at: D3, most: f64) -> Mover { Mover { name: "Lid".into(), at, axis: [-1., 0., 0.], slides: false, most } }

/// A bin that is open at its top: its outside, its rim and its inside in one skin, its walls `t` thick.
#[allow(clippy::too_many_arguments)]
fn bin(s: &mut Shop, mat: &'static str, o: &dyn Fn(f64) -> Vec<[f64; 2]>, z0: f64, z1: f64, floor: f64, t: f64, r: f64) {
    let line = |by: f64, z: f64| -> Vec<D3> { o(by).iter().map(|q| [q[0], q[1], z]).collect() };
    s.shell(mat, &[line(r, z0), line(r * 0.3, z0 + r * 0.3), line(0., z0 + r), line(0., z1 - 0.003), line(0.003, z1), line(t - 0.003, z1), line(t, z1 - 0.003), line(t, floor)]);
}

/// A box of thin boards on a plinth set back, its lid a cushion to sit on.
pub(crate) fn blanket_box(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let soft = 0.075;
    let top = h - soft - 0.020;
    let (z0, t) = (0.055, 0.020);
    s.soft_box("Dark", [-x + 0.035, -y + 0.045, 0.], [x - 0.035, y - 0.02, z0 + 0.001], 0.002, 0.001);
    // Three boards to a side, jointed finger into finger at the corners.
    for sy in [-1., 1.] { let (a, b) = if sy < 0. { (-y, -y + t) } else { (y - t, y) }; s.boards("Wood", [-x + t, a, z0], [x - t, b, top], 2, 3, 0.0016, 0.) }
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; s.boards("Wood", [a, -y + t, z0], [b, y - t, top], 2, 3, 0.0016, 0.) }
    let n = if s.level() > 0 { 1 } else { 9 };
    for sx in [-1., 1.] { for sy in [-1., 1.] { for k in 0..n {
        let (z, up) = (z0 + (top - z0) * k as f64 / n as f64, (top - z0) / n as f64);
        // One of the front's, then one of the side's, whose end stands a hair proud.
        let own = k % 2 == 0;
        let (a, b) = (sx * x, sy * y);
        let (ox, oy) = if own { (0.0008, 0.) } else { (0., 0.0008) };
        s.board(if own { "Wood" } else { "Trim" }, [(a + sx * ox).min(a - sx * t), (b + sy * oy).min(b - sy * t), z + 0.0004], [(a + sx * ox).max(a - sx * t), (b + sy * oy).max(b - sy * t), z + up - 0.0004]);
    } } }
    s.board("Trim", [-x + t, -y + t, z0 + 0.004], [x - t, y - t, z0 + 0.016]);
    // Fingers find the lid at a slot let into the front.
    s.soft_box("Dark", [-0.075, -y - 0.0008, top - 0.020], [0.075, -y + 0.004, top - 0.001], 0.004, 0.0004);
    if s.level() < 2 {
        // A blanket lies in it.
        for (i, (q, m)) in [(0.055, "Blanket"), (0.050, "Linen")].iter().enumerate() { let a = z0 + 0.017 + 0.055 * i as f64; s.pad(m, [-x + 0.09, -y + 0.05, a], [x - 0.13, y - 0.06, a + q], &Pad { r: 0.024, crown: 0.004, bulge: 0.004, folds: 0.004, ..Pad::default() }) }
    }
    s.moves(lid([0., y - 0.004, top + 0.001], 80.), |s| {
        s.board("Wood", [-x, -y - 0.001, top + 0.001], [x, y, top + 0.019]);
        s.pad("Cloth", [-x + 0.003, -y + 0.002, top + 0.018], [x - 0.003, y - 0.003, h], &Pad { r: 0.022, crown: 0.010, bulge: 0.004, folds: 0.0025, sag: 0.004, pipe: Some("Cloth"), ..Pad::default() });
        // A tab of leather to lift it by.
        s.limb("Leather", &[[0., -y + 0.004, top + 0.010], [0., -y - 0.014, top + 0.004], [0., -y - 0.016, top - 0.024]], &[[0.044, 0.004]; 3], 0.4, [0., 1., 0.4]);
        for sx in [-1., 1.] { s.on(turned([sx * (x - 0.16) - 0.03, y + 0.001, top - 0.001], [0., 90., 0.]), |s| s.turned("Brass", &[[0.0045, 0.], [0.005, 0.001], [0.005, 0.059], [0.0045, 0.060]], 12)) }
    });
}

/// Sheet over wood, held by ribs of ash and corners of iron, a strap for each hand; it has been thrown about.
pub(crate) fn trunk(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let top = h * 0.66;
    let mut knock = Vec::new();
    for _ in 0..24 { knock.push(s.w.cut.from(-1., 1.)) }
    // The body and the lid as rings from corner to corner, dented where they were struck.
    let side = |by: f64| -> Vec<[f64; 2]> { rr(w - 2. * by, d - 2. * by, 0.014, 2) };
    bin(s, "Tin", &side, 0.012, top - 0.002, 0.030, 0.014, 0.006);
    // Lined with striped cloth, pasted in.
    let ring = |by: f64, z: f64| -> Vec<D3> { side(by).iter().map(|q| [q[0], q[1], z]).collect() };
    s.shell("Ticking", &[ring(0.0142, 0.0302), ring(0.0142, top - 0.016), ring(0.0157, top - 0.016), ring(0.0157, 0.0320)]);
    for sx in [-1., 1.] { for sy in [-1., 1.] { s.soft_box("Iron", [sx * (x - 0.03) - 0.022, sy * (y - 0.03) - 0.022, 0.], [sx * (x - 0.03) + 0.022, sy * (y - 0.03) + 0.022, 0.014], 0.006, 0.003) } }
    let ribs = [-0.62, -0.22, 0.22, 0.62].map(|u| u * x);
    let e = 0.011;
    for u in ribs {
        for sy in [-1., 1.] { let b = sy * (y + e / 2.); s.soft_box("Trim", [u - 0.016, b - e / 2., 0.030], [u + 0.016, b + e / 2., top - 0.012], 0.003, 0.003); for z in [0.055, top - 0.045] { s.stud("Iron", [u, b + sy * e / 2., z], [0., sy, 0.], 0.0055, 0.003) } }
    }
    // Iron along each edge and over each corner.
    let k = 0.0025;
    for z in [0.012, top - 0.034] {
        for sy in [-1., 1.] { let b = sy * y; s.soft_box("Iron", [-x - k, b.min(b + sy * k), z], [x + k, b.max(b + sy * k), z + 0.030], 0.002, 0.0008) }
        for sx in [-1., 1.] { let a = sx * x; s.soft_box("Iron", [a.min(a + sx * k), -y, z], [a.max(a + sx * k), y, z + 0.030], 0.002, 0.0008); for v in [-0.6, 0., 0.6] { s.stud("Iron", [a + sx * k, v * y, z + 0.015], [sx, 0., 0.], 0.0042, 0.0022) } }
    }
    for sx in [-1., 1.] {
        // A strap of leather to lift it by, slack between two loops.
        let a = sx * (x + k);
        s.limb("Leather", &[[a + sx * 0.004, -0.085, top * 0.62], [a + sx * 0.020, -0.045, top * 0.60], [a + sx * 0.026, 0., top * 0.585], [a + sx * 0.020, 0.045, top * 0.60], [a + sx * 0.004, 0.085, top * 0.62]], &[[0.030, 0.006]; 5], 0.4, [0., 0., 1.]);
        for v in [-0.080, 0.080] { s.soft_box("Iron", [a.min(a + sx * 0.010), v - 0.010, top * 0.62 - 0.021], [a.max(a + sx * 0.010), v + 0.010, top * 0.62 + 0.021], 0.003, 0.002) }
    }
    // Its lock, and a catch at either side.
    s.front("Brass", [-0.036, top - 0.082], [0.036, top - 0.004], -y - k, 0.004, 0.006, 0.001);
    s.on(turned([0., -y - k, top - 0.050], [90., 0., 0.]), |s| { s.turned("Dark", &[[0.0050, 0.], [0.0050, 0.0006]], 12); s.plate("Dark", &rr(0.0034, 0.018, 0.001, 1), 0., 0.0006, 0., 0.) });
    for sx in [-1., 1.] { s.front("Brass", [sx * x * 0.42 - 0.015, top - 0.060], [sx * x * 0.42 + 0.015, top - 0.004], -y - k, 0.005, 0.004, 0.0015) }
    s.moves(lid([0., y - 0.002, top], 82.), |s| {
        let g = 0.0006;
        let line = |by: f64, z: f64| -> Vec<D3> { rr(w - 2. * by, d - 2. * by, 0.014, 2).iter().map(|q| [q[0], q[1], z]).collect() };
        let bow = |by: f64, z: f64, up: f64| -> Vec<D3> { rr(w - 2. * by, d - 2. * by, 0.014, 2).iter().map(|q| { let v = (q[1] / y).clamp(-1., 1.); [q[0], q[1], z + up * (1. - v * v)] }).collect() };
        s.shell("Tin", &[line(0.014, top + 0.050), line(0.014, top + g), line(0., top + g), line(0., h - 0.052), bow(0.004, h - 0.042, 0.010), bow(0.030, h - 0.030, 0.024), bow(y * 0.55, h - 0.016, 0.012)]);
        s.shell("Ticking", &[line(0.0157, top + 0.0482), line(0.0157, top + 0.005), line(0.0142, top + 0.005), line(0.0142, top + 0.0498)]);
        for u in ribs {
            let arc: Vec<D3> = (0..=10).map(|i| { let v = 2. * i as f64 / 10. - 1.; [u, v * (y + 0.004), h - 0.034 + 0.030 * (1. - v.abs().powf(2.4)) + 0.0045] }).collect();
            s.limb("Trim", &arc, &[[0.032, 0.012]; 3], 0.3, [0., 0., 1.]);
            for sy in [-1., 1.] { let b = sy * (y + e / 2.); s.soft_box("Trim", [u - 0.016, b - e / 2., top + 0.012], [u + 0.016, b + e / 2., h - 0.030], 0.003, 0.003); s.soft_box("Iron", [u - 0.018, (b - e / 2.).min(b + sy * 0.009), h - 0.050], [u + 0.018, (b + e / 2.).max(b + sy * 0.009), h - 0.018], 0.002, 0.0015) }
        }
        for sy in [-1., 1.] { let b = sy * y; s.soft_box("Iron", [-x - k, b.min(b + sy * k), top + 0.002], [x + k, b.max(b + sy * k), top + 0.030], 0.002, 0.0008) }
        for sx in [-1., 1.] { let a = sx * x; s.soft_box("Iron", [a.min(a + sx * k), -y, top + 0.002], [a.max(a + sx * k), y, top + 0.030], 0.002, 0.0008) }
        for sx in [-1., 1.] { for sy in [-1., 1.] { s.pad("Iron", [sx * (x - 0.020) - 0.027, sy * (y - 0.020) - 0.027, h - 0.068], [sx * (x - 0.020) + 0.027, sy * (y - 0.020) + 0.027, h - 0.024], &Pad { r: 0.018, crown: 0., bulge: 0., folds: 0., ..Pad::default() }) } }
        // The hasp comes down over its lock, the catches over their hooks.
        s.front("Brass", [-0.017, top - 0.034], [0.017, top + 0.050], -y - k - 0.0045, 0.004, 0.005, 0.0012);
        for sx in [-1., 1.] { s.front("Brass", [sx * x * 0.42 - 0.010, top - 0.030], [sx * x * 0.42 + 0.010, top + 0.040], -y - k - 0.0055, 0.005, 0.004, 0.0018) }
        for u in [-0.42, 0.42] { s.on(turned([u * x - 0.03, y + 0.004, top], [0., 90., 0.]), |s| s.turned("Iron", &[[0.0050, 0.], [0.0056, 0.001], [0.0056, 0.059], [0.0050, 0.060]], 10)) }
    });
    let _ = knock;
}

/// A sealed case: ribs that take a blow, a bed of foam with what it was made to carry, arms that hold its lid.
pub(crate) fn sealed(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let top = h * 0.68;
    let c = 0.045;
    let o = |by: f64| cut8(w - 2. * by, d - 2. * by, c - by * 0.42);
    bin(s, "Panel", &o, 0.030, top - 0.005, top - 0.10, 0.030, 0.014);
    s.plate("Panel2", &cut8(w - 0.07, d - 0.07, 0.04), 0., 0.034, 0.002, 0.004);
    // Foam, cut out for four canisters, and a light round it under the rim.
    s.plate("Dark", &cut8(w - 0.062, d - 0.062, 0.03), top - 0.101, top - 0.045, 0.004, 0.);
    if s.level() < 2 {
        for i in 0..4 { let u = (i as f64 - 1.5) * (w - 0.16) / 4.; s.on(at([u, -0.02, top - 0.0455]), |s| canister(s, 0.62)) }
        s.soft_box("Glow", [-x + 0.09, y - 0.0325, top - 0.030], [x - 0.09, y - 0.0300, top - 0.024], 0., 0.);
    }
    s.plate("Rubber", &o(0.010), top - 0.0055, top - 0.0005, 0.001, 0.);
    // Feet in the second tone, a rib between them, bolts where they meet the shell.
    for sx in [-1., 1.] {
        let u = sx * x * 0.60;
        for sy in [-1., 1.] { let (a, b) = if sy < 0. { (-y - 0.012, -y + 0.004) } else { (y - 0.004, y + 0.012) }; s.soft_box("Panel2", [u - 0.050, a, 0.012], [u + 0.050, b, top - 0.030], 0.004, 0.005); for z in [0.045, top - 0.060] { s.stud("Steel", [u - 0.032, sy * (y + 0.012), z], [0., sy, 0.], 0.0062, 0.0025); s.stud("Steel", [u + 0.032, sy * (y + 0.012), z], [0., sy, 0.], 0.0062, 0.0025) } }
        // A handle that folds flat in its dish.
        let a = sx * x;
        s.soft_box("Panel2", [a.min(a + sx * 0.007), -0.095, top * 0.52], [a.max(a + sx * 0.007), 0.095, top * 0.52 + 0.060], 0.003, 0.003);
        s.bar("Steel", &[[a + sx * 0.006, -0.070, top * 0.52 + 0.045], [a + sx * 0.026, -0.066, top * 0.52 + 0.030], [a + sx * 0.028, 0., top * 0.52 + 0.026], [a + sx * 0.026, 0.066, top * 0.52 + 0.030], [a + sx * 0.006, 0.070, top * 0.52 + 0.045]], 0.0062, 12);
    }
    // What it is and how to stand it, printed small; a strip that tells its state.
    s.front("Panel2", [-x * 0.36, top * 0.30], [x * 0.36, top * 0.30 + 0.095], -y, 0.003, 0.006, 0.001);
    s.front("Glow", [-x * 0.33, top * 0.30 + 0.070], [x * 0.04, top * 0.30 + 0.076], -y - 0.003, 0.0008, 0., 0.);
    if s.level() == 0 { marks(s, [-x * 0.33, top * 0.30 + 0.018], 0.030, -y - 0.003); marks(s, [x * 0.04, top * 0.30 + 0.018], 0.040, -y - 0.003) }
    s.moves(lid([0., y - 0.012, top], 72.), |s| {
        let q = |by: f64, z: f64| -> Vec<D3> { o(by).iter().map(|q| [q[0], q[1], z]).collect() };
        s.shell("Panel", &[q(0.030, h - 0.030), q(0.030, top + 0.001), q(0., top + 0.001), q(0., h - 0.026), q(0.008, h - 0.008), q(0.022, h)]);
        // Ribs over its top that carry on from the feet.
        for sx in [-1., 1.] { let u = sx * x * 0.60; s.soft_box("Panel2", [u - 0.050, -y - 0.012, top + 0.030], [u + 0.050, -y + 0.004, h - 0.020], 0.004, 0.005); s.soft_box("Panel2", [u - 0.050, -y + 0.022, h - 0.006], [u + 0.050, y - 0.022, h + 0.006], 0.004, 0.004) }
        s.plate("Dark", &cut8(w - 0.075, d - 0.075, 0.03), h - 0.055, h - 0.029, 0., 0.006);
        // Its latches turn with it.
        for sx in [-1., 1.] { let u = sx * x * 0.60; s.soft_box("Steel", [u - 0.026, -y - 0.024, top - 0.055], [u + 0.026, -y - 0.012, top + 0.050], 0.006, 0.005); s.soft_box("Lacquer", [u - 0.020, -y - 0.028, top - 0.050], [u + 0.020, -y - 0.023, top - 0.010], 0.004, 0.002) }
        for sx in [-1., 1.] { let u = sx * x * 0.60; s.on(turned([u - 0.045, y + 0.004, top], [0., 90., 0.]), |s| s.turned("Steel", &[[0.0085, 0.], [0.0095, 0.002], [0.0095, 0.088], [0.0085, 0.090]], 14)) }
    });
    // The arms, from the bin to the lid as far as it is open.
    if p.open > 0.02 && s.level() < 2 {
        let a = (p.open * 72.).to_radians();
        for sx in [-1., 1.] { let u = sx * (x - 0.040); let r = d * 0.42; let (hy, hz) = (y - 0.012, top); let q = [u, hy - r * a.cos() - 0.020 * a.sin(), hz + r * a.sin() - 0.020 * a.cos() + 0.034 * a.cos()]; let foot = [u, y - 0.012 - d * 0.62, top - 0.055]; s.bar("Steel", &[foot, [(foot[0] + q[0]) / 2., (foot[1] + q[1]) / 2., (foot[2] + q[2]) / 2.], q], 0.0052, 10); s.bar("Dark", &[foot, [(foot[0] + q[0]) / 2., (foot[1] + q[1]) / 2., (foot[2] + q[2]) / 2.], [foot[0] * 0.42 + q[0] * 0.58, foot[1] * 0.42 + q[1] * 0.58, foot[2] * 0.42 + q[2] * 0.58]], 0.0085, 12) }
    }
}

/// Lines and squares of print, too small to read.
pub(crate) fn marks(s: &mut Shop, at: [f64; 2], high: f64, y: f64) { printed(s, "Panel", "Panel2", at, high, y) }

/// The same in any ink on any ground.
pub(crate) fn printed(s: &mut Shop, ink: &'static str, ground: &'static str, at: [f64; 2], high: f64, y: f64) {
    let [x, z] = at;
    s.front(ink, [x, z], [x + high, z + high], y, 0.0005, 0., 0.);
    s.front(ground, [x + high * 0.18, z + high * 0.18], [x + high * 0.82, z + high * 0.82], y - 0.0005, 0.0003, 0., 0.);
    for i in 0..4 { let v = z + high * (0.80 - 0.25 * f64::from(i)); let l = s.w.d.from(0.9, 2.3) * high; s.front(ink, [x + high * 1.25, v], [x + high * 1.25 + l, v + high * 0.11], y, 0.0005, 0., 0.) }
}

/// What tells one machine-made face from the next: at its left end a plate of the second tone with slots in it, a tick of
/// the warning colour, a joint down the face, and print. It looks to -y at `y`.
pub(crate) fn livery(s: &mut Shop, lo: [f64; 2], hi: [f64; 2], y: f64) {
    let (w, h) = (hi[0] - lo[0], hi[1] - lo[1]);
    let a = lo[0] + (w * 0.30).min(h * 3.2);
    s.front("Panel2", lo, [a, hi[1]], y - 0.0025, 0.006, 0.004, 0.0012);
    s.front("Lacquer", [a + 0.006, lo[1]], [a + 0.006 + (h * 0.12).clamp(0.006, 0.014), hi[1]], y - 0.0008, 0.002, 0., 0.);
    if s.level() > 1 { return }
    let n = ((h / 0.024) as usize).clamp(2, 6);
    for i in 0..n { let z = lo[1] + h * (i as f64 + 1.) / (n as f64 + 1.); s.front("Dark", [lo[0] + (a - lo[0]) * 0.14, z - 0.0035], [lo[0] + (a - lo[0]) * 0.62, z + 0.0035], y - 0.0029, 0.0012, 0.0034, 0.) }
    let j = lo[0] + w * 0.70;
    s.front("Dark", [j - 0.0014, lo[1]], [j + 0.0014, hi[1]], y - 0.0004, 0.001, 0., 0.);
    printed(s, "Panel2", "Panel", [a + 0.050, hi[1] - (h * 0.42).min(0.034)], (h * 0.30).min(0.024), y - 0.0004);
}

/// A canister that stands: a ribbed body, a coloured band, a cap with a bail.
pub(crate) fn canister(s: &mut Shop, k: f64) {
    s.turned("Steel", &[[0.044 * k, 0.], [0.050 * k, 0.005 * k], [0.050 * k, 0.030 * k], [0.047 * k, 0.034 * k], [0.047 * k, 0.110 * k], [0.050 * k, 0.114 * k], [0.050 * k, 0.140 * k], [0.044 * k, 0.150 * k], [0.026 * k, 0.154 * k], [0.026 * k, 0.166 * k], [0.022 * k, 0.170 * k]], 28);
    s.turned("Lacquer", &[[0.0468 * k, 0.050 * k], [0.0480 * k, 0.052 * k], [0.0480 * k, 0.092 * k], [0.0468 * k, 0.094 * k]], 28);
    if s.level() == 0 { let n = 14; s.bar("Steel", &(0..=n).map(|i| { let a = PI * i as f64 / n as f64; [0.030 * k * a.cos(), 0., 0.160 * k + 0.034 * k * a.sin()] }).collect::<Vec<D3>>(), 0.0026 * k, 8) }
}

/// What a machine room keeps on a shelf, of seven kinds; how much width it takes.
pub(crate) fn stores(s: &mut Shop, x: f64, y: f64, z: f64, most: f64) {
    let k = (most / 0.26).min(1.) * s.w.d.from(0.92, 1.05);
    let which = (s.w.d.below(7) + s.groups_so_far()) % 7;
    s.on(at([x, y, z + 0.0003]), |s| match which {
        0 => {
            // A case with a grip, a band and its state.
            let (w, d, h) = (0.185 * k, 0.17 * k, 0.135 * k);
            s.on(at([0., 0., 0.]), |s| s.plate("Lacquer", &cut8(w, d, 0.018), 0., h, 0.006, 0.004));
            s.on(at([0., 0., 0.]), |s| s.plate("Panel2", &cut8(w + 0.004, d + 0.004, 0.018), h * 0.40, h * 0.58, 0.002, 0.002));
            s.front("Glow", [w * 0.18, h * 0.46], [w * 0.36, h * 0.52], -d / 2. - 0.002, 0.0012, 0., 0.);
            s.bar("Steel", &[[-0.05 * k, 0., h - 0.002], [-0.045 * k, 0., h + 0.022 * k], [0.045 * k, 0., h + 0.022 * k], [0.05 * k, 0., h - 0.002]], 0.0045, 10);
        }
        1 => for dx in [-0.052, 0.052] { s.on(at([dx * k, if dx > 0. { 0.02 } else { 0. }, 0.]), |s| canister(s, k * if dx > 0. { 0.92 } else { 1.05 })) },
        2 => {
            // Three trays, one on the other, not quite square.
            for i in 0..3 { let a = s.w.d.from(-3., 3.); let z = 0.045 * k * f64::from(i); s.on(turned([0., 0., z], [0., 0., a]), |s| { s.plate("Panel", &rr(0.20 * k, 0.16 * k, 0.012, 3), 0., 0.0435 * k, 0.003, 0.006); s.front("Panel2", [-0.05 * k, 0.014 * k], [0.05 * k, 0.030 * k], -0.08 * k, 0.0016, 0.002, 0.) }) }
        }
        3 => {
            // Tubes in a rack.
            let (w, n) = (0.19 * k, 5);
            for z in [0.004, 0.062] { s.plate("Steel", &rr(w, 0.060 * k, 0.006, 2), z * k, (z + 0.005) * k, 0.001, 0.) }
            for sx in [-1., 1.] { s.soft_box("Steel", [sx * (w / 2. - 0.004) - 0.0025, -0.028 * k, 0.], [sx * (w / 2. - 0.004) + 0.0025, 0.028 * k, 0.070 * k], 0.001, 0.0006) }
            for i in 0..n { let u = (i as f64 - (n - 1) as f64 / 2.) * w * 0.18; let fill = s.w.d.from(0.4, 0.8); s.on(at([u, 0., 0.0092 * k]), |s| { s.turned("Glass", &[[0., 0.], [0.007 * k, 0.002 * k], [0.0095 * k, 0.010 * k], [0.0095 * k, 0.115 * k], [0.0110 * k, 0.117 * k], [0.0080 * k, 0.117 * k], [0.0080 * k, 0.010 * k], [0., 0.004 * k]], 14); s.turned("Lacquer", &[[0.0105 * k, 0.1175 * k], [0.0105 * k, 0.128 * k], [0.009 * k, 0.130 * k], [0., 0.130 * k]], 12); s.turned("Glow", &[[0., 0.0055 * k], [0.0070 * k, 0.012 * k], [0.0070 * k, 0.10 * k * fill], [0., 0.10 * k * fill]], 10) }) }
        }
        4 => {
            // A screen that leans on its stand.
            s.on(turned([0., -0.01, 0.006], [90. - 14., 0., 0.]), |s| { s.plate("Panel2", &rr(0.17 * k, 0.125 * k, 0.008, 3).iter().map(|q| [q[0], q[1] + 0.0625 * k]).collect::<Vec<_>>(), -0.010, 0., 0.003, 0.003); s.plate("Screen", &rr(0.150 * k, 0.104 * k, 0.003, 2).iter().map(|q| [q[0], q[1] + 0.0625 * k]).collect::<Vec<_>>(), 0., 0.0008, 0., 0.) });
            s.soft_box("Panel2", [-0.05 * k, -0.02, 0.], [0.05 * k, 0.075, 0.007], 0.003, 0.002);
        }
        5 => {
            // A coil of hose with its two ends.
            let n = 96;
            s.bar("Rubber", &(0..=n).map(|i| { let t = i as f64 / n as f64; let a = t * PI * 7.; [0.066 * k * a.cos(), 0.066 * k * a.sin(), 0.011 + 0.062 * k * t] }).collect::<Vec<D3>>(), 0.0105 * k, 10);
            s.on(turned([0.066 * k, 0., 0.011], [90., 0., 0.]), |s| s.turned("Steel", &[[0.010 * k, 0.], [0.0135 * k, 0.002], [0.0135 * k, 0.022 * k], [0.009 * k, 0.026 * k]], 12));
        }
        _ => {
            // A jar with something that keeps in it.
            s.turned("Panel2", &[[0.050 * k, 0.], [0.054 * k, 0.003], [0.054 * k, 0.018 * k], [0.050 * k, 0.021 * k]], 28);
            s.turned("Glass", &[[0.048 * k, 0.019 * k], [0.048 * k, 0.140 * k], [0.0455 * k, 0.140 * k], [0.0455 * k, 0.022 * k]], 28);
            s.turned("Glow", &[[0., 0.0225 * k], [0.018 * k, 0.026 * k], [0.026 * k, 0.045 * k], [0.022 * k, 0.075 * k], [0.012 * k, 0.095 * k], [0., 0.100 * k]], 10);
            s.turned("Panel2", &[[0.054 * k, 0.139 * k], [0.054 * k, 0.158 * k], [0.046 * k, 0.166 * k], [0., 0.166 * k]], 28);
        }
    });
}

/// A machine room's tall door: three plates with a joint between them, slots for air, a screen that tells what is in it.
pub(crate) fn locker_door(s: &mut Shop, mat: &'static str, w: f64, h: f64, toward: f64) {
    // Laid flat, its front up, its middle at the origin.
    s.plate("Panel2", &cut8(w, h, 0.030), -0.026, -0.006, 0.002, 0.002);
    let cuts = [-h / 2., -h * 0.20, h * 0.245, h / 2.];
    for i in 0..3 {
        let (a, b) = (cuts[i] + 0.004, cuts[i + 1] - 0.004);
        let o: Vec<[f64; 2]> = match i {
            0 => vec![[-w / 2. + 0.030, a], [w / 2. - 0.030, a], [w / 2. - 0.004, a + 0.026], [w / 2. - 0.004, b], [-w / 2. + 0.004, b], [-w / 2. + 0.004, a + 0.026]],
            2 => vec![[-w / 2. + 0.004, a], [w / 2. - 0.004, a], [w / 2. - 0.004, b - 0.026], [w / 2. - 0.030, b], [-w / 2. + 0.030, b], [-w / 2. + 0.004, b - 0.026]],
            _ => rr(w - 0.008, b - a, 0.003, 1).iter().map(|q| [q[0], q[1] + (a + b) / 2.]).collect(),
        };
        s.plate(mat, &o, -0.007, 0., 0.0035, 0.);
    }
    // Slots low down.
    let z = cuts[0] + (cuts[1] - cuts[0]) * 0.42;
    for i in 0..6 { let v = z + 0.021 * f64::from(i); s.plate("Dark", &rr(w * 0.46, 0.009, 0.004, 3).iter().map(|q| [q[0], q[1] + v]).collect::<Vec<_>>(), -0.0005, 0.0008, 0., 0.) }
    // The screen, in its bezel, with a band of the warning colour under it.
    let v = cuts[2] + (cuts[3] - cuts[2]) * 0.50;
    let u = -toward * w * 0.08;
    s.plate("Panel2", &cut8(w * 0.50, 0.150, 0.010).iter().map(|q| [q[0] + u, q[1] + v]).collect::<Vec<_>>(), 0., 0.006, 0.002, 0.);
    s.plate("Screen", &rr(w * 0.44, 0.118, 0.002, 1).iter().map(|q| [q[0] + u, q[1] + v]).collect::<Vec<_>>(), 0.006, 0.0068, 0., 0.);
    s.plate("Lacquer", &rr(w - 0.008, 0.020, 0.001, 1).iter().map(|q| [q[0], q[1] + cuts[2] - 0.026]).collect::<Vec<_>>(), 0., 0.0010, 0., 0.);
    for (a, b) in [(-1., -1.), (1., -1.), (-1., 1.), (1., 1.)] { let c = [a * (w / 2. - 0.022), if b < 0. { cuts[1] + 0.024 } else { cuts[2] - 0.050 }]; s.on(at([c[0], c[1], 0.]), |s| { s.turned("Steel", &[[0.0065, 0.], [0.0065, 0.0012], [0.0052, 0.0022], [0., 0.0022]], 12); let _ = disc(0.002, 6); }) }
}

/// A door faced with thin round slats that run up it.
pub(crate) fn reeded(s: &mut Shop, mat: &'static str, x: [f64; 2], z: [f64; 2], y: f64) {
    let f = 0.030;
    s.framed(mat, [x[0], z[0]], [x[1], z[1]], y, 0.020, f);
    s.board("Dark", [x[0] + f, y + 0.011, z[0] + f], [x[1] - f, y + 0.017, z[1] - f]);
    let n = (((x[1] - x[0] - 2. * f) / 0.024) as usize).max(3) >> s.level().min(2);
    let w = (x[1] - x[0] - 2. * f) / n as f64;
    for i in 0..n { let c = x[0] + f + w * (i as f64 + 0.5); s.limb(mat, &[[c, y + 0.009, z[0] + f], [c, y + 0.009, z[1] - f]], &[[w - 0.0016, 0.013]; 2], 0.9, [0., 1., 0.]) }
}
