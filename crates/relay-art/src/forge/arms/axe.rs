//! Axes: a haft through an eye, cheeks drawn thin to a crescent, and an edge ground on both sides.

use super::body::{ease, mix, steps, Body, Kind, Plate, Side, V2, Way};
use super::haft::{band, langets, set, Haft, STUFFS, WRAPS};
use super::{Arm, Make, Sort, Table};
use relay_mesh::math::V3;
use std::f32::consts::PI;

pub const POLLS: &[&str] = &["flat", "hammer", "spike", "none"];
pub const TOPS: &[&str] = &["none", "cap", "spike"];

pub static AXE: Table = Table {
    weapon: "axe",
    nums: &[("long", 0.2, 2.2), ("edge", 0.04, 0.5), ("reach", 0.04, 0.4), ("thick", 0.016, 0.06), ("ground", 0.002, 0.04)],
    words: &[("haft", STUFFS), ("wrap", WRAPS), ("poll", POLLS), ("top", TOPS)],
    sorts: &[
        Sort { name: "hatchet", also: &["hand"], nums: &[0.40, 0.092, 0.105, 0.030, 0.011], words: &["wood", "none", "hammer", "none"] },
        Sort { name: "bearded", also: &["viking", "skeggox"], nums: &[0.72, 0.185, 0.135, 0.032, 0.013], words: &["wood", "leather", "flat", "none"] },
        Sort { name: "francisca", also: &["throwing"], nums: &[0.44, 0.120, 0.140, 0.029, 0.011], words: &["wood", "none", "none", "none"] },
        Sort { name: "broad", also: &["dane", "danish"], nums: &[1.25, 0.270, 0.190, 0.033, 0.014], words: &["wood", "leather", "none", "none"] },
        Sort { name: "double", also: &["labrys", "battle"], nums: &[0.92, 0.250, 0.150, 0.034, 0.014], words: &["wood", "leather", "none", "spike"] },
        Sort { name: "felling", also: &["woodcutter", "lumber"], nums: &[0.84, 0.115, 0.145, 0.034, 0.016], words: &["wood", "none", "hammer", "none"] },
    ],
    make,
};

/// The outline of a blade for an eye that is half `e` high: low, top (each at its share from the back of the eye to the edge) and the edge.
struct Cut { low: Way, top: Way, edge: Way }

fn cut(kind: &str, back: f32, x0: f32, r: f32, h: f32, e: f32) -> Cut {
    let held = |z: f32| (0f32, [-back, z]);
    // Its cheeks begin at the side of the eye.
    let eye = 0.36f32;
    let by = |l: Vec<(f32, V2)>| Way::by(&l);
    let q = r - x0;
    match kind {
        "hatchet" => Cut {
            low: by(vec![held(-e), (eye * 0.5, [0., -e * 1.12]), (eye, [x0, -e * 0.92]), (0.62, [x0 + q * 0.42, -h * 0.30]), (1., [r * 0.955, -h * 0.60])]),
            top: by(vec![held(e), (eye * 0.5, [0., e * 1.04]), (eye, [x0, e]), (0.62, [x0 + q * 0.42, e * 1.02]), (1., [r * 0.965, h * 0.40])]),
            edge: Way::new(&[[r * 0.955, -h * 0.60], [r * 0.995, -h * 0.36], [r * 1.008, -h * 0.10], [r * 0.998, h * 0.17], [r * 0.965, h * 0.40]]),
        },
        "bearded" => Cut {
            low: by(vec![held(-e), (eye * 0.5, [0., -e * 1.42]), (eye, [x0, -e * 0.92]), (0.56, [x0 + q * 0.30, -e * 0.60]), (0.74, [x0 + q * 0.47, -h * 0.26]), (0.88, [x0 + q * 0.60, -h * 0.53]), (1., [r * 0.80, -h * 0.70])]),
            top: by(vec![held(e), (eye * 0.5, [0., e * 1.30]), (eye, [x0, e * 0.92]), (0.62, [x0 + q * 0.38, e * 0.80]), (0.84, [x0 + q * 0.72, e * 1.02]), (1., [r * 0.985, h * 0.30])]),
            edge: Way::new(&[[r * 0.80, -h * 0.70], [r * 0.905, -h * 0.46], [r * 0.975, -h * 0.20], [r * 1.0, h * 0.06], [r * 0.985, h * 0.30]]),
        },
        "francisca" => Cut {
            low: by(vec![held(-e), (eye * 0.5, [0., -e * 1.1]), (eye, [x0, -e * 0.80]), (0.62, [x0 + q * 0.40, e * 0.05]), (0.84, [x0 + q * 0.72, -h * 0.02]), (1., [r * 0.90, -h * 0.20])]),
            top: by(vec![held(e), (eye * 0.5, [0., e * 1.05]), (eye, [x0, e * 1.10]), (0.62, [x0 + q * 0.42, e * 1.9]), (0.84, [x0 + q * 0.76, h * 0.56]), (1., [r * 0.99, h * 0.80])]),
            edge: Way::new(&[[r * 0.90, -h * 0.20], [r * 0.975, h * 0.06], [r * 1.0, h * 0.32], [r * 1.005, h * 0.57], [r * 0.99, h * 0.80]]),
        },
        "broad" => Cut {
            low: by(vec![held(-e), (eye * 0.5, [0., -e * 1.45]), (eye, [x0, -e * 0.90]), (0.58, [x0 + q * 0.34, -e * 0.95]), (0.80, [x0 + q * 0.62, -h * 0.25]), (1., [r * 0.76, -h * 0.52])]),
            top: by(vec![held(e), (eye * 0.5, [0., e * 1.30]), (eye, [x0, e * 0.90]), (0.58, [x0 + q * 0.34, e * 0.92]), (0.80, [x0 + q * 0.64, h * 0.20]), (1., [r * 0.86, h * 0.48])]),
            edge: Way::new(&[[r * 0.76, -h * 0.52], [r * 0.90, -h * 0.33], [r * 0.985, -h * 0.08], [r * 0.985, h * 0.18], [r * 0.93, h * 0.36], [r * 0.86, h * 0.48]]),
        },
        "double" => Cut {
            low: by(vec![(0., [0., -e * 1.25]), (0.16, [x0 * 0.6, -e * 1.12]), (0.26, [x0, -e * 0.86]), (0.52, [x0 + q * 0.30, -e * 0.86]), (0.78, [x0 + q * 0.56, -h * 0.26]), (1., [r * 0.74, -h * 0.50])]),
            top: by(vec![(0., [0., e * 1.25]), (0.16, [x0 * 0.6, e * 1.12]), (0.26, [x0, e * 0.86]), (0.52, [x0 + q * 0.30, e * 0.86]), (0.78, [x0 + q * 0.56, h * 0.26]), (1., [r * 0.74, h * 0.50])]),
            edge: Way::new(&(0..=10).map(|i| { let s = i as f32 / 5. - 1.; [r * (1. - 0.26 * s * s), h * 0.50 * s] }).collect::<Vec<_>>()),
        },
        _ => Cut {
            low: by(vec![held(-e), (eye * 0.5, [0., -e * 1.16]), (eye, [x0, -e * 0.98]), (0.62, [x0 + q * 0.42, -e * 1.12]), (1., [r * 0.975, -h * 0.54])]),
            top: by(vec![held(e), (eye * 0.5, [0., e * 1.02]), (eye, [x0, e]), (0.62, [x0 + q * 0.42, e * 1.04]), (1., [r * 0.975, h * 0.46])]),
            edge: Way::new(&[[r * 0.975, -h * 0.54], [r * 1.0, -h * 0.28], [r * 1.008, -h * 0.04], [r * 1.0, h * 0.22], [r * 0.975, h * 0.46]]),
        },
    }
}

/// A four-sided spike along a line: broad at its root, `r` half its breadth.
pub fn spike(m: &mut Body, line: &[V3], side: V3, r: V2, belly: f32) {
    m.sweep(line, side, &|k| { let w = (if k < 0.12 { mix(0.86, 1., k / 0.12) } else { (1. - ((k - 0.12) / 0.88).powf(1.0 + belly)).max(0.) }).max(0.004); vec![[r[0] * w, 0.], [0., r[1] * w], [-r[0] * w, 0.], [0., -r[1] * w]] }, Kind::Hard, true);
}

fn make(a: &Arm, o: &mut Make) {
    let (long, thick, kind) = (a.n("long"), a.n("thick"), a.kind.as_str());
    let two = long > 0.8;
    // The hand is a little over the foot; with two hands the upper one is at the origin.
    let low = if two { -long * 0.26 } else { -long * 0.17 };
    let high = low + long;
    let (edge, reach) = (a.n("edge"), a.n("reach"));
    let swing = matches!(kind, "felling" | "hatchet");
    let mid = |z: f32| -> V2 {
        if !swing { return [0., 0.] }
        // A woodman's haft: a long bow forward, then back to a fawn's foot.
        let k = ((z - low) / long).clamp(0., 1.);
        [long * (0.020 * (PI * k).sin() - 0.030 * (1. - ease(k / 0.24))) * ease((1. - k) / 0.2 + 0.0), 0.]
    };
    let swell = |z: f32| -> f32 {
        let k = (z - low) / long;
        if swing { 1. + 0.26 * (1. - ease(k / 0.10)) - 0.10 * (PI * ((k - 0.08) / 0.8).clamp(0., 1.)).sin() + 0.10 * ease((k - 0.75) / 0.2) } else { 1. + 0.10 * (1. - ease(k / 0.06)) - 0.06 * (PI * k.clamp(0., 1.)).sin() }
    };
    let e = (edge * 0.5).clamp(0.022, 0.034 + thick * 0.1);
    let top = a.w("top");
    // Its head sits a finger under the end of the haft.
    let at = high - e * match kind { "bearded" | "broad" => 1.30, "double" => 1.25, _ => 1.05 } - 0.0045;
    let hold = if a.w("wrap") == "none" { vec![] } else if two { vec![[low + 0.05, low + 0.05 + long * 0.13], [-0.06, long * 0.16]] } else { vec![[-0.055, 0.085_f32.min(at - e * 2.4)]] };
    let h = Haft { mid: &mid, swell: &swell, hold, head: match a.fine() { 0 => at - e * 1.5, 1 => at - e * 1.05 - long * 0.15, _ => at - e * 1.05 - long * 0.20 + 0.001 }, ..Haft::new(a, low, high, thick) };
    h.draw(a, o);
    h.foot(a, o, 0.);

    // ---- its head
    let (rx, ry) = (h.rx * swell(at), h.ry * swell(at));
    let wedge = matches!(kind, "hatchet" | "felling");
    let wall = if wedge { 0.0070f32 } else { 0.0052 };
    let x0 = rx + wall;
    let poll = a.w("poll");
    let back = match poll { "hammer" => x0 + thick * 0.85, _ => x0 + 0.001 };
    let c = cut(kind, back, x0, reach, edge, e);
    let thin = if kind == "broad" { 0.0019 } else if matches!(kind, "hatchet" | "felling") { 0.0052 } else { 0.0028 };
    let double = kind == "double";
    let at_uv = |u: f32, v: f32| -> V2 {
        // The back of the eye is a straight line up.
        let held = Way::new(&[c.low.at(0.), c.top.at(0.)]);
        super::body::between(&held, &c.edge, &c.low, &c.top, u, v)
    };
    let half = |u: f32, v: f32| -> f32 {
        let [x, _] = at_uv(u, v);
        let eye = { let k = x / (x0 + 0.0015); (ry + wall) * (1. - k * k).max(0.).powf(0.42) };
        let q = ((x - rx * 0.6) / (reach - rx * 0.6)).clamp(0., 1.);
        let neck = if wedge { ry + wall * 0.25 } else { ry * 0.62 + 0.0022 };
        let cheek = mix(neck, thin, if wedge { 1. - (1. - q).powf(1.9) } else { 1. - (1. - q).powf(3.2) });
        // A poll nearly as broad as the eye, with a waist before its face.
        let hind = if x < 0. && back > x0 + 0.004 { let s = (-x / back).clamp(0., 1.); (ry + wall) * (0.74 + 0.20 * ease((s - 0.70) / 0.2)) } else { 0. };
        let body = if x < 0. { hind } else { cheek };
        (eye.powi(6) + body.powi(6)).powf(1. / 6.).max(0.0012)
    };
    let k = a.d();
    let count = |n: f32| -> usize { ((n * k).round() as usize).max(3) };
    let start = if double { 0.26f32 } else { 0.36 };
    let mut us = steps(0., start, count(12.));
    us.extend(steps(start, 1., count(26.)).into_iter().skip(1));
    let room = if wedge { [0.52f32, 0.93] } else { [0.60, 0.95] };
    let sides = [if double { None } else { Some(Side::eased(0.0016)) }, Some(Side::sharp(a.n("ground"))), Some(Side::eased(0.0011)), Some(Side::eased(0.0011))];
    let plate = Plate { at: &at_uv, half: &half, us, vs: steps(0., 1., count(20.)), sides, room: (a.fine() == 2).then_some(room), leaf: 0., kin: 0 };
    let c0 = mid(at)[0];
    let m = o.of("Blade");
    m.held = 0.;
    plate.draw(m, &|p| [p[0] + c0, p[1], p[2] + at]);
    if double { plate.draw(m, &|p| [c0 - p[0], p[1], p[2] + at]) }
    // ---- its back
    if poll == "hammer" {
        // A struck face, rounded over.
        let (y, z) = ((ry + wall) * 0.92, e * 0.96);
        let rows = [(0.004f32, 0.90f32), (0.0005, 1.0), (-0.0045, 1.03), (-0.0075, 0.97), (-0.0090, 0.82), (-0.0094, 0.50)];
        let l: Vec<V3> = rows.iter().map(|r| [c0 - back + r.0, 0., at]).collect();
        let whole = rows[0].0 - rows[5].0;
        o.of("Blade").sweep(&l, [0., 1., 0.], &|k| { let x = rows[0].0 - k * whole; let s = rows.iter().min_by(|a, b| (a.0 - x).abs().total_cmp(&(b.0 - x).abs())).map_or(1., |r| r.1); super::body::oval(y * s, z * s, 0.42, a.many(40, 12)) }, Kind::Soft(20), true);
    }
    if poll == "spike" {
        let l: Vec<V3> = (0..=10).map(|i| { let x = i as f32 / 10.; [c0 - x0 * 0.7 - reach * 0.62 * x, 0., at - edge * 0.16 * x * x] }).collect();
        spike(o.of("Blade"), &l, [0., 1., 0.], [0.0085, e * 0.72], 0.2);
    }
    if poll == "none" && !double {
        // A nib on the back of the eye.
        o.of("Blade").turned([c0 - x0 + 0.001, 0., at], [-1., 0., 0.], [0., 0., 1.], &[[e * 1.02, -0.006], [e * 0.98, -0.0015], [e * 0.86, 0.0030], [e * 0.62, 0.0070], [e * 0.30, 0.0098], [0., 0.0106]], a.many(32, 10), (ry + wall) * 0.80 / e, Kind::Soft(20));
    }
    // ---- over it
    h.with(|s| {
        let wide = rx * 0.58;
        if a.fine() > 0 { langets(o, s, a, at - e * 1.05, at - e * 1.05 - long * if a.fine() == 2 { 0.20 } else { 0.15 }, wide) }
        let (n, fine) = (a.many(24, 10), a.fine());
        let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
        match top {
            "spike" => {
                let m = o.of("Blade");
                let z = high - 0.002;
                m.turned([c0, 0., z], [0., 0., 1.], [1., 0., 0.], &[[rx * 1.16, -0.004], [rx * 1.20, 0.], [rx * 1.05, 0.004], [rx * 0.72, 0.009], [rx * 0.66, 0.014]], n, h.ry / h.rx, Kind::Angle);
                spike(m, &super::body::line([c0, 0., z + 0.010], [c0, 0., z + 0.010 + edge * 0.44], 10), [1., 0., 0.], [rx * 0.62, ry * 0.66], 0.25);
            }
            "cap" => o.of(trim).turned([c0, 0., high - 0.001], [0., 0., 1.], [1., 0., 0.], &[[rx * 1.10, -0.004], [rx * 1.16, 0.001], [rx * 1.02, 0.006], [rx * 0.55, 0.012], [0., 0.014]], n, h.ry / h.rx, Kind::Angle),
            _ => {
                // A wedge driven into the end of the wood.
                let z = high - 0.0006;
                if h.stuff == "wood" { o.of("Iron").sweep(&[[c0, 0., z - 0.004], [c0, 0., z + 0.0012]], [1., 0., 0.], &|_| super::body::boxed(rx * 0.62, 0.0014, 0.0003), Kind::Angle, true) }
            }
        }
        if fine == 2 {
            // A stone in the eye's own side, set in brass.
            for side in [-1f32, 1.] {
                let r = (e * 0.34).min(0.0092);
                // On the highest of what is under it.
                let top = (0..=8).map(|i| { let x = r * 1.3 * (i as f32 / 4. - 1.); let (eye, body) = { let k = x / (x0 + 0.0015); ((ry + wall) * (1. - k * k).max(0.).powf(0.42), { let q = ((x - rx * 0.6) / (reach - rx * 0.6)).clamp(0., 1.); let neck = if wedge { ry + wall * 0.25 } else { ry * 0.62 + 0.0022 }; if x < 0. { 0. } else { mix(neck, thin, if wedge { 1. - (1. - q).powf(1.9) } else { 1. - (1. - q).powf(3.2) }) } }) }; (eye.powi(6) + body.powi(6)).powf(1. / 6.) }).fold(0f32, f32::max);
                set(o, a, [c0, side * top, at], [0., side, 0.], r, 0.012);
            }
            band(o.of("Brass"), s, at - e * 1.05 - long * 0.20 - 0.018, a, 2);
        }
    });
    o.hands(two.then_some(low + 0.05 + long * 0.065));
    o.point("edge", super::ROOT, [c0 + reach, 0., at], [0.; 3]);
}
