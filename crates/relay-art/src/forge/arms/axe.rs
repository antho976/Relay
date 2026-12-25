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
        Sort { name: "hatchet", also: &["hand"], nums: &[0.40, 0.098, 0.118, 0.029, 0.011], words: &["wood", "none", "hammer", "none"] },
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
            low: by(vec![held(-e * 0.80), (eye * 0.5, [0., -e * 0.98]), (eye, [x0, -e * 0.72]), (0.62, [x0 + q * 0.42, -e * 0.62]), (0.84, [x0 + q * 0.74, -h * 0.40]), (1., [r * 0.93, -h * 0.66])]),
            top: by(vec![held(e * 0.80), (eye * 0.5, [0., e * 0.96]), (eye, [x0, e * 0.86]), (0.62, [x0 + q * 0.42, e * 0.84]), (1., [r * 0.975, h * 0.34])]),
            edge: Way::new(&[[r * 0.93, -h * 0.66], [r * 0.985, -h * 0.42], [r * 1.008, -h * 0.16], [r * 1.004, h * 0.10], [r * 0.975, h * 0.34]]),
        },
        "bearded" => Cut {
            low: by(vec![held(-e), (eye * 0.5, [0., -e * 1.42]), (eye, [x0, -e * 0.92]), (0.56, [x0 + q * 0.30, -e * 0.60]), (0.74, [x0 + q * 0.47, -h * 0.26]), (0.88, [x0 + q * 0.60, -h * 0.53]), (1., [r * 0.80, -h * 0.70])]),
            top: by(vec![held(e), (eye * 0.5, [0., e * 1.30]), (eye, [x0, e * 0.92]), (0.62, [x0 + q * 0.38, e * 0.80]), (0.84, [x0 + q * 0.72, e * 1.02]), (1., [r * 0.985, h * 0.30])]),
            edge: Way::new(&[[r * 0.80, -h * 0.70], [r * 0.905, -h * 0.46], [r * 0.975, -h * 0.20], [r * 1.0, h * 0.06], [r * 0.985, h * 0.30]]),
        },
        "francisca" => Cut {
            low: by(vec![held(-e), (eye * 0.5, [0., -e * 1.1]), (eye, [x0, -e * 0.80]), (0.62, [x0 + q * 0.40, e * 0.05]), (0.84, [x0 + q * 0.72, -h * 0.02]), (1., [r * 0.90, -h * 0.20])]),
            top: by(vec![held(e), (eye * 0.5, [0., e * 1.05]), (eye, [x0, e * 1.04]), (0.62, [x0 + q * 0.42, e * 1.30]), (0.84, [x0 + q * 0.76, h * 0.52]), (1., [r * 0.99, h * 0.80])]),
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
            low: by(vec![held(-e * 0.84), (eye * 0.5, [0., -e * 1.04]), (eye, [x0, -e * 0.84]), (0.62, [x0 + q * 0.42, -e * 0.92]), (1., [r * 0.965, -h * 0.58])]),
            top: by(vec![held(e * 0.84), (eye * 0.5, [0., e * 0.98]), (eye, [x0, e * 0.86]), (0.62, [x0 + q * 0.42, e * 0.92]), (1., [r * 0.975, h * 0.48])]),
            edge: Way::new(&[[r * 0.965, -h * 0.58], [r * 0.998, -h * 0.30], [r * 1.008, -h * 0.04], [r * 1.0, h * 0.24], [r * 0.975, h * 0.48]]),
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
    let back = match poll { "hammer" => x0 + thick * 0.85, "none" => x0 + e * 0.30, _ => x0 + 0.001 };
    let c = cut(kind, back, x0, reach, edge, e);
    let thin = if kind == "broad" { 0.0019 } else if wedge { 0.0030 } else { 0.0028 };
    let double = kind == "double";
    let at_uv = |u: f32, v: f32| -> V2 {
        // The back of the eye is a straight line up.
        let held = Way::new(&[c.low.at(0.), c.top.at(0.)]);
        super::body::between(&held, &c.edge, &c.low, &c.top, u, v)
    };
    // Broad over the haft, then drawn out into the cheeks in one soft slope; round behind it, or a block to strike with.
    let thick_at = |x: f32| -> f32 {
        let full = ry + wall;
        if x < 0. {
            let s = (-x / back).clamp(0., 1.);
            return if poll == "hammer" { full * mix(1., 0.94, ease(s / 0.5)) } else { (full * (1. - s * s).max(0.).powf(0.5)).max(0.0012) };
        }
        let q = ((x - rx * 0.3) / (reach - rx * 0.3)).clamp(0., 1.);
        let cheek = if wedge { mix(full * 0.92, thin, q.powf(0.56)) } else { mix(ry * 0.62 + 0.0022, thin, 1. - (1. - q).powf(3.2)) };
        let k = (x / (x0 * if wedge { 2.0 } else { 1.52 })).clamp(0., 1.);
        cheek + (full - cheek).max(0.) * (1. + (PI * k).cos()) / 2.
    };
    let half = |u: f32, v: f32| -> f32 {
        let [x, _] = at_uv(u, v);
        thick_at(x)
    };
    let k = a.d();
    let count = |n: f32| -> usize { ((n * k).round() as usize).max(3) };
    let start = if double { 0.26f32 } else { 0.36 };
    // Closer where it is round behind, and where the eye goes over into the cheeks.
    let mut us: Vec<f32> = steps(0., 1., count(16.)).iter().map(|k| start * if double { *k } else { 1. - (PI / 2. * k).cos() * (1. - 0.25 * k) }).collect();
    us.extend(steps(0., 1., count(30.)).iter().skip(1).map(|k| start + (1. - start) * k.powf(1.25)));
    let room = if wedge { [0.52f32, 0.93] } else { [0.60, 0.95] };
    let sides = [if double || poll == "none" { None } else { Some(Side::eased(if poll == "hammer" { 0.0030 } else { 0.0016 })) }, Some(Side::sharp(a.n("ground"))), Some(Side::eased(0.0011)), Some(Side::eased(0.0011))];
    let plate = Plate { at: &at_uv, half: &half, us, vs: steps(0., 1., count(20.)), sides, room: (a.fine() == 2).then_some(room), leaf: 0., kin: 0 };
    let c0 = mid(at)[0];
    let m = o.of("Blade");
    m.held = 0.;
    plate.draw(m, &|p| [p[0] + c0, p[1], p[2] + at]);
    if double { plate.draw(m, &|p| [c0 - p[0], p[1], p[2] + at]) }
    // ---- its back
    if poll == "spike" {
        let l: Vec<V3> = (0..=10).map(|i| { let x = i as f32 / 10.; [c0 - x0 * 0.7 - reach * 0.62 * x, 0., at - edge * 0.16 * x * x] }).collect();
        spike(o.of("Blade"), &l, [0., 1., 0.], [0.0085, e * 0.72], 0.2);
    }
    // ---- over it
    h.with(|s| {
        let wide = rx * 0.58;
        if a.fine() > 0 { langets(o, s, a, at - e * 1.05, at - e * 1.05 - long * if a.fine() == 2 { 0.20 } else { 0.15 }, wide, if kind == "bearded" { e * 0.5 } else { 0. }) }
        let (n, fine) = (a.many(24, 10), a.fine());
        let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
        match top {
            "spike" => {
                let m = o.of("Blade");
                // On the head itself, whatever of the haft comes through it inside.
                let z = (at + e * if double { 1.18 } else { 1.0 }).min(high - 0.002);
                // A square shoulder forged on the socket, and the point out of the middle of it.
                let rows = [(-0.008f32, 1.02f32), (0.0040, 1.02), (0.0056, 0.96), (0.0062, 0.80), (0.0105, 0.68)];
                let l: Vec<V3> = rows.iter().map(|r| [c0, 0., z + r.0]).collect();
                m.sweep(&l, [1., 0., 0.], &|k| { let x = rows[0].0 + k * (rows[4].0 - rows[0].0); let s = rows.iter().min_by(|a, b| (a.0 - x).abs().total_cmp(&(b.0 - x).abs())).map_or(1., |r| r.1); super::body::boxed(rx * 1.06 * s, ry * 1.10 * s, rx * 0.16) }, Kind::Angle, true);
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
                let top = (0..=8).map(|i| thick_at(r * 1.3 * (i as f32 / 4. - 1.))).fold(0f32, f32::max);
                set(o, a, [c0, side * top, at], [0., side, 0.], r, 0.012);
            }
            band(o.of("Brass"), s, at - e * 1.05 - long * 0.20 - 0.018, a, 2);
        }
    });
    o.hands(two.then_some(low + 0.05 + long * 0.065));
    o.point("edge", super::ROOT, [c0 + reach, 0., at], [0.; 3]);
}
