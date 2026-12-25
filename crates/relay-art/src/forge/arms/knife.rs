//! Daggers of their own kinds, beside those `sword()` makes: rondel, stiletto, parrying, kris, bowie, karambit.

use super::body::{ease, mix, smooth, steps, Kind, Plate, Side, V2};
use super::haft::{band, set};
use super::pole::{along, inlay, Leaf};
use super::body::Stem;
use super::{Arm, Make, Sort, Table};
use relay_mesh::math::V3;
use std::f32::consts::PI;

pub static DAGGER: Table = Table {
    weapon: "dagger",
    nums: &[("long", 0.06, 0.6), ("wide", 0.006, 0.08), ("thick", 0.002, 0.016), ("across", 0.01, 0.3), ("grip", 0.06, 0.2)],
    words: &[("wrap", &["wood", "leather", "cord", "wire"])],
    sorts: &[
        Sort { name: "rondel", also: &["rondelle"], nums: &[0.285, 0.0215, 0.0092, 0.050, 0.110], words: &["wood"] },
        Sort { name: "stiletto", also: &["misericorde"], nums: &[0.255, 0.0125, 0.0100, 0.074, 0.106], words: &["wire"] },
        Sort { name: "parrying", also: &["main gauche", "quillon"], nums: &[0.330, 0.0300, 0.0062, 0.150, 0.106], words: &["wire"] },
        Sort { name: "kris", also: &["wavy", "ritual"], nums: &[0.340, 0.0340, 0.0066, 0.092, 0.112], words: &["leather"] },
        Sort { name: "bowie", also: &["hunting", "survival"], nums: &[0.250, 0.0420, 0.0056, 0.078, 0.118], words: &["wood"] },
        Sort { name: "karambit", also: &["claw"], nums: &[0.115, 0.0290, 0.0084, 0.036, 0.100], words: &["cord"] },
    ],
    make,
};

fn make(a: &Arm, o: &mut Make) {
    let (long, wide, thick, across, grip, kind, fine) = (a.n("long"), a.n("wide") / 2., a.n("thick") / 2., a.n("across") / 2., a.n("grip"), a.kind.as_str(), a.fine());
    let trim: &'static str = if fine == 0 { "Steel" } else { "Brass" };
    let n = a.many(36, 12);
    // The hand's middle is the origin: the blade leaves the guard half a grip over it.
    let g = grip / 2.;
    let id = |p: V3| p;
    let us = along(a.many(if kind == "kris" { 96 } else { 40 }, 10));
    let claw = kind == "karambit";
    let bend = |u: f32| -> f32 { match kind { "kris" => wide * 0.42 * (u * PI * 6.4).sin() * ease(u / 0.12) * (1. - 0.55 * u), _ => 0. } };
    // It starts inside its guard, whatever its breadth.
    let from = g + if kind == "kris" { 0.0055 } else { 0.0015 };
    let mid = |u: f32| -> V2 {
        // A claw goes round from well inside its collar, drawn here to the other side; the rest go up.
        if claw { let t = u * 1.68; let r = long * 0.86; return [(r - r * t.cos()) + wide * 0.05, g - 0.007 + r * t.sin()] }
        [bend(u) - if kind == "bowie" { wide * 0.30 } else { 0. }, from + (g + long - from) * u]
    };
    let right = |u: f32| -> f32 { match kind {
        "rondel" => wide * (1. - u.powf(1.10)).max(0.),
        "stiletto" => wide * (1. - u.powf(1.25)).max(0.),
        "parrying" => wide * mix(1., 0.70, u) * (1. - ((u - 0.72) / 0.28).max(0.).powf(1.8)).max(0.),
        "kris" => wide * (1. + 0.55 * (1. - ease(u / 0.10))) * mix(1., 0.62, u) * (1. - ((u - 0.76) / 0.24).max(0.).powf(1.7)).max(0.),
        "bowie" => wide * 1.30 * mix(0.96, 1., ease(u / 0.5)) * (1. - ((u - 0.62) / 0.38).max(0.).powf(2.0)).max(0.),
        _ => wide * 1.05 * mix(1., 0.86, u) * (1. - ((u - 0.35) / 0.65).max(0.).powf(1.9)).max(0.),
    } };
    let left = |u: f32| -> f32 { match kind {
        // The back dips to a clipped point.
        "bowie" => { let k = ease((u - 0.62) / 0.10); let top = wide * 0.70 * (1. - k) + k * (wide * 0.34 * (1. - ((u - 0.70) / 0.30).clamp(0., 1.).powf(1.4))); top.max(0.) }
        "karambit" => wide * 0.72 * (1. - ((u - 0.4) / 0.6).max(0.).powf(1.8)).max(0.),
        "kris" => right(u) * (1. + 0.30 * (1. - ease(u / 0.08))),
        _ => right(u),
    } };
    // A blade that is one taper is thinned as fast as it is narrowed: the same section all the way up.
    let t = |u: f32| if kind == "rondel" { thick * (right(u) / wide).max(0.10) } else { thick * mix(1., 0.42, u) * (1. - 0.75 * u.powi(8)) };
    if kind == "bowie" {
        // One face from its back to its edge: as thick as its back for half its breadth, then ground.
        let face = |u: f32, v: f32| -> V2 { let m = mid(u); let (l, r) = (left(u), right(u)); [m[0] - l + (l + r) * v, m[1]] };
        let us: Vec<f32> = us[..us.len() - 1].iter().copied().chain([0.9985]).collect();
        Plate { at: &face, half: &|u, v| t(u) * mix(1., 0.80, ease((v - 0.35) / 0.4)), us, vs: steps(0., 1., a.many(10, 4)), sides: [None, None, Some(Side::eased(0.0010)), Some(Side::sharp(wide * 0.56))], room: (fine == 2).then_some([0.07, 0.93]), leaf: 0., kin: 0 }.draw(o.of("Blade"), &id);
    } else {
        // A claw is ground along its inner curve.
        let turned = |p: V3| if claw { [-p[0], p[1], p[2]] } else { p };
        // As broad a share all the way up a blade that is one taper, so that its line is straight too.
        let ground = match kind { "karambit" => wide * 0.80, "rondel" => wide, _ => (wide * 0.32).min(0.0045) };
        let hollow = match kind { "stiletto" | "rondel" => 0.05, "karambit" => 0.15, _ => 0.6 };
        let leaf = Leaf { mid: &mid, left: &left, right: &right, thick: &t, level: !claw, ground, hollow, back: claw.then_some(0.86), us, room: None, leaf: 0., kin: 0 };
        // What is bent is brushed round its bends.
        if claw || kind == "kris" { leaf.bent(o.of("Blade"), a.many(6, 3), &turned) } else { leaf.draw(o.of("Blade"), a.many(6, 3), &turned) }
        if fine == 2 && matches!(kind, "kris" | "karambit" | "parrying") {
            // Too narrow for a pattern: a wire of gold from the guard nearly to the point.
            let u = steps(if claw { 0.02 } else { 0.004 }, if claw { 0.88 } else if kind == "parrying" { 0.86 } else { 0.90 }, a.many(if claw { 48 } else { 96 }, 12));
            inlay(o.of("Brass"), &u, &|u| { let m = mid(u); (if claw { [-m[0], m[1]] } else { m }, t(u), left(u).min(right(u))) }, if claw { 0.0021 } else { 0.0020 });
        }
    }

    // ---- its grip
    let round = matches!(kind, "rondel" | "stiletto");
    let (rx, ry) = match kind { "rondel" => (0.0128, 0.0128), "stiletto" => (0.0100, 0.0092), "bowie" => (0.0168, 0.0108), "karambit" => (0.0160, 0.0098), "kris" => (0.0142, 0.0116), _ => (0.0132, 0.0104) };
    let center = |z: f32| -> V2 {
        let k = (z + g) / grip;
        match kind { "karambit" => [0.006 * (PI * k).sin() - 0.002, 0.], "kris" => [-0.012 * (1. - k).powi(2) + 0.004 * (PI * k).sin(), 0.], "bowie" => [-0.004 * (PI * k * 1.4).sin(), 0.], _ => [0., 0.] }
    };
    let half = |z: f32| -> V2 {
        let k = ((z + g) / grip).clamp(0., 1.);
        let s = match kind { "rondel" => 0.86 + 0.22 * (PI * k).sin(), "stiletto" => 0.72 + 0.42 * (PI * k).sin().max(0.).powf(1.4), "bowie" => 0.90 + 0.12 * (PI * (k * 1.9 + 0.1)).sin() + 0.18 * (1. - ease(k / 0.2)), "kris" => 0.86 + 0.16 * (PI * k).sin() + 0.2 * (1. - ease(k / 0.22)), "karambit" => 0.92 + 0.07 * (k * PI * 5.).sin(), _ => 0.88 + 0.16 * (PI * k).sin() };
        [rx * s, ry * s]
    };
    let s = Stem { mid: &center, half: &half, round: if round { 1. } else { 0.86 } };
    let wrap = a.w("wrap");
    let wood = wrap == "wood";
    let zs = steps(-g, g, a.many(if fine == 2 && wood { 44 } else { 18 }, 6));
    let c = o.of(if wood { "Wood" } else { "Grip" });
    c.held = 0.7;
    s.draw(c, &zs, if fine == 2 && wood { a.many(40, 12) } else { n.min(28) }, &|z, t| {
        if !(fine == 2 && wood) { return 0. }
        // Carved in a twist.
        let k = ease((z + g) / 0.012) * ease((g - z) / 0.012);
        let x = (t * 4. / std::f32::consts::TAU + z * 22.).rem_euclid(1.);
        -0.0016 * k * (1. - (PI * x).sin().max(0.).powf(0.55))
    });
    if !wood { let w = o.of(if wrap == "wire" { "Wire" } else { "Grip" }); w.held = 0.8; s.grip(w, [-g + 0.007, g - 0.007], wrap, a.d()) }
    if wood && fine < 2 {
        // Pins through it.
        for z in if kind == "bowie" { vec![-g * 0.62, 0., g * 0.62] } else { vec![-g * 0.45, g * 0.45] } { for q in [-1f32, 1.] { let p = s.at(z, q * PI / 2., 0.); o.of(if fine == 0 { "Steel" } else { "Brass" }).turned(p, [0., q, 0.], [1., 0., 0.], &[[0.0034, -0.002], [0.0034, 0.0003], [0.0026, 0.0008], [0., 0.0009]], a.many(16, 8), 1., Kind::Angle) } }
    }
    for z in [-g + 0.0035, g - 0.0035] { let m = o.of(trim); m.held = 0.6; s.collar(m, z - 0.0035, &[[-0.0006, 0.], [0.0012, 0.0003], [0.0020, 0.0018], [0.0012, 0.0030], [0.0012, 0.0040], [0.0020, 0.0052], [0.0012, 0.0067], [-0.0006, 0.0070]], n, Kind::Soft(0)) }

    // ---- its guard
    let m = o.of(trim);
    m.held = 0.45;
    let top = g;
    let disc = |r: f32, z: f32, up: f32, h: f32| -> (V3, V3, Vec<V2>) { ([0., 0., z], [0., 0., up], vec![[0.004, 0.], [r * 0.62, 0.0002], [r * 0.70, h * 0.20], [r * 0.94, h * 0.18], [r, h * 0.34], [r, h * 0.66], [r * 0.94, h * 0.82], [r * 0.70, h * 0.80], [r * 0.62, h], [0.004, h]]) };
    let y = [0f32, 1., 0.];
    match kind {
        "rondel" => { let (p, u, l) = disc(across, top, 1., 0.0085); m.turned(p, u, [1., 0., 0.], &l, a.many(56, 10), 1., Kind::Angle) }
        // A bolster that goes on with the handle's own line.
        "karambit" => s.collar(m, top - 0.0095, &[[-0.0006, 0.], [0.0013, 0.0006], [0.0016, 0.0016], [0.0015, 0.0070], [0.0004, 0.0100], [-0.0030, 0.0118], [-0.0092, 0.0122]], n, Kind::Angle),
        _ => {
            // Quillons: straight, turned to the blade, or one each way.
            let curl = match kind { "parrying" => 0.022, "kris" => 0.016, "stiletto" => 0., _ => 0.012 };
            let l: Vec<V3> = (0..=a.many(28, 8)).map(|i| { let x = i as f32 / a.many(28, 8) as f32 * 2. - 1.; let k = x.abs(); let way = if kind == "bowie" { x.signum() } else { 1. }; [x * across - if kind == "kris" { 0.004 } else { 0. }, 0., top + 0.0045 + way * curl * k.powi(3)] }).collect();
            let (h0, h1) = match kind { "stiletto" => (0.0056, 0.0030), "parrying" => (0.0068, 0.0040), _ => (0.0066, 0.0044) };
            m.sweep(&l, y, &|k| { let x = (k * 2. - 1.).abs(); let e = ease(1. - x * across / (wide * 1.4 + 0.004)); let th = mix(mix(h0 * 0.72, h1 * 0.8, x), thick + 0.0046, e); super::body::boxed(th, mix(h0, h1, x), th.min(h1) * 0.42) }, Kind::Angle, true);
            // Their ends.
            let (p, q) = (l[l.len() - 1], l[0]);
            for (e, s) in [(p, 1f32), (q, -1.)] {
                let r = match kind { "stiletto" => 0.0056, "parrying" => 0.0068, _ => 0.0058 };
                let d = relay_mesh::math::unit([s, 0., if kind == "bowie" { s } else { 1. } * 3. * curl / across]);
                let ball: Vec<V2> = [[0.55, -0.9], [0.8, -0.8], [0.8, -0.6], [0.62, -0.45]].iter().map(|[a, b]| [a * r, b * r]).chain((1..=9).map(|i| { let t = 0.55 + (PI - 0.55) * i as f32 / 9.; [if i == 9 { 0. } else { r * t.sin() }, r * 0.35 - r * t.cos()] })).collect();
                m.turned(relay_mesh::math::add(e, relay_mesh::math::mul(d, r * 0.4)), d, y, &ball, a.many(20, 8), 1., Kind::Angle);
            }
            if kind == "parrying" {
                // A shell that keeps the knuckles, on one side.
                // It stands well out from the guard and up toward the blade.
                let l: Vec<V3> = (0..=a.many(28, 8)).map(|i| { let t = PI * (i as f32 / a.many(28, 8) as f32 * 1.16 - 0.08); [0.023 * t.cos(), -0.0055 - 0.030 * t.sin(), top + 0.0045 + 0.0135 * t.sin()] }).collect();
                m.bar(&l, &|k| 0.0024 + 0.0020 * (PI * k).sin(), a.many(14, 6));
                // A foot at each end, brazed to the guard.
                for q in [-1f32, 1.] { m.turned([q * 0.0225, -0.0020, top + 0.0040], [0., -0.94, 0.34], [1., 0., 0.], &[[0.0056, 0.], [0.0056, 0.0026], [0.0050, 0.0038], [0.0037, 0.0050], [0.0031, 0.0066], [0.0040, 0.0076], [0.0040, 0.0084], [0.0028, 0.0094]], a.many(20, 8), 1., Kind::Angle) }
            }
        }
    }
    // ---- its pommel
    let foot = -g;
    let at = { let [x, _] = center(foot); [x, 0., foot] };
    let down = [0f32, 0., -1.];
    match kind {
        "rondel" => { let (_, _, l) = disc(across * 0.88, 0., 1., 0.0085); m.turned(at, down, [1., 0., 0.], &l, a.many(56, 10), 1., Kind::Angle); m.turned([0., 0., foot - 0.0085], down, [1., 0., 0.], &[[0.0052, 0.], [0.0052, 0.001], [0.0036, 0.0032], [0., 0.0040]], a.many(18, 8), 1., Kind::Angle) }
        "karambit" => {
            // A ring for a finger.
            let r = 0.0145f32;
            let c = [at[0] - 0.001, 0., foot - r - 0.0068];
            // The cap runs down into it on both sides: one casting.
            let p = [[-0.0008, rx * 0.98, ry * 1.02], [0.0010, rx * 0.92, ry * 0.96], [0.0032, 0.0122, 0.0070], [0.0056, 0.0112, 0.0052], [0.0082, 0.0118, 0.0043], [0.0100, 0.0126, 0.0037]];
            m.sweep(&super::body::line([at[0], 0., foot - p[0][0]], [c[0], 0., foot - p[5][0]], a.many(16, 6)), y, &|k| {
                let z = mix(p[0][0], p[5][0], k);
                let i = p.partition_point(|p| p[0] < z - 1e-7).clamp(1, 5);
                let t = ((z - p[i - 1][0]) / (p[i][0] - p[i - 1][0])).clamp(0., 1.);
                super::body::oval(mix(p[i - 1][2], p[i][2], t), mix(p[i - 1][1], p[i][1], t), 0.9, a.many(36, 10))
            }, Kind::Soft(0), true);
            let l: Vec<V3> = (0..=a.many(36, 12)).map(|i| { let t = PI / 2. + std::f32::consts::TAU * i as f32 / a.many(36, 12) as f32; [c[0] + r * t.cos(), 0., c[2] + r * t.sin()] }).collect();
            m.sweep(&l, y, &|k| { let near = 1. + 0.25 * ((2. * k - 1.).abs()).powi(6); super::body::oval(0.0044, 0.0036 * near, 0.85, a.many(14, 6)) }, Kind::Soft(0), false);
        }
        "bowie" => m.turned(at, down, [1., 0., 0.], &[[rx * 1.08, -0.001], [rx * 1.22, 0.001], [rx * 1.26, 0.006], [rx * 1.12, 0.0105], [rx * 0.6, 0.0125], [0., 0.013]], n, ry / rx, Kind::Angle),
        "kris" => { let r = 0.0150f32; let p: Vec<V2> = [[0.72, 0.], [0.86, 0.03], [0.86, 0.14], [0.66, 0.24], [0.74, 0.36], [1., 0.72], [1.02, 1.0], [0.84, 1.34], [0.46, 1.56], [0., 1.66]].iter().map(|[a, b]| [a * r, b * r]).collect(); m.turned(at, down, [1., 0., 0.], &smooth(&p, a.many(4, 1)), a.many(44, 10), 0.86, Kind::Soft(0)) }
        _ => { let r = if kind == "stiletto" { 0.0098 } else { 0.0142 }; let p: Vec<V2> = [[0.62, 0.], [0.72, 0.02], [0.72, 0.16], [0.54, 0.28]].iter().map(|[a, b]| [a * r, b * r]).chain((1..=12).map(|i| { let t = 0.55 + (PI - 0.55) * i as f32 / 12.; [if i == 12 { 0. } else { r * t.sin() }, r * 1.10 - r * t.cos()] })).collect(); m.turned(at, down, [1., 0., 0.], &p, a.many(44, 10), 1., Kind::Angle) }
    }
    if fine > 0 {
        let z = match kind { "rondel" => foot - 0.0118, "kris" => foot - 0.0235, "bowie" => foot - 0.0118, "stiletto" => foot - 0.0198, "karambit" => 1., _ => foot - 0.0290 };
        if z < 0. && fine == 2 { o.of("Gem").gem([at[0], 0., z], down, [if kind == "bowie" { 0.008 } else { 0.0056 }; 2], 0.0046, true) }
        if !matches!(kind, "karambit" | "rondel") {
            for q in [-1f32, 1.] {
                let y = q * (thick + 0.0044);
                // The shell of a parrying dagger is where a stone would be.
                if kind == "parrying" && q < 0. { continue }
                if fine == 2 { set(o, a, [if kind == "kris" { -0.004 } else { 0. }, y, top + 0.0045], [0., q, 0.], 0.0039, 0.004) } else { o.of("Steel").dome([0., y, top + 0.0045], [0., q, 0.], 0.0040, 0.0024, a.many(18, 8)) }
            }
        }
    }
    if fine == 2 { band(o.of("Brass"), &s, 0., a, 2) }
    o.hands(None);
    let e = if claw { let e = mid(1.); [-e[0], e[1]] } else { mid(1.) };
    o.point("tip", super::ROOT, [e[0], 0., e[1]], [0.; 3]);
}
