//! What shoots: bows whose limbs bend and whose string stays as long as it was, arrows, and crossbows that lock and loose.

use super::body::{boxed, drawn, ease, line, mix, oval, steps, Body, Kind, Lay, Plate, Side, Stem, V2};
use super::haft::band;
use super::{Arm, Make, Sort, Table, ROOT};
use relay_mesh::math::{add, len, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

pub const ARROWS: &[&str] = &["none", "bodkin", "broadhead", "barbed", "blunt", "fire"];

pub static BOW: Table = Table {
    weapon: "bow",
    nums: &[("long", 0.7, 2.3), ("brace", 0.08, 0.3), ("wide", 0.012, 0.07), ("draw", 0., 1.)],
    words: &[("arrow", ARROWS), ("wrap", &["leather", "cord", "none"])],
    sorts: &[
        Sort { name: "longbow", also: &["english", "war"], nums: &[1.82, 0.175, 0.032, 0.], words: &["none", "leather"] },
        Sort { name: "flatbow", also: &["hunting"], nums: &[1.55, 0.175, 0.068, 0.], words: &["none", "leather"] },
        Sort { name: "recurve", also: &["elven"], nums: &[1.45, 0.205, 0.036, 0.], words: &["none", "leather"] },
        Sort { name: "horse", also: &["composite", "mongol"], nums: &[1.18, 0.205, 0.034, 0.], words: &["none", "cord"] },
    ],
    make: bow,
};

pub static ARROW: Table = Table {
    weapon: "arrow",
    nums: &[("long", 0.15, 1.2), ("thick", 0.004, 0.016), ("vane", 0., 0.03)],
    words: &[],
    sorts: &[
        Sort { name: "bodkin", also: &["war"], nums: &[0.76, 0.0086, 0.0135], words: &[] },
        Sort { name: "broadhead", also: &["hunting"], nums: &[0.76, 0.0084, 0.0140], words: &[] },
        Sort { name: "barbed", also: &["swallowtail"], nums: &[0.76, 0.0088, 0.0150], words: &[] },
        Sort { name: "blunt", also: &["bird"], nums: &[0.74, 0.0086, 0.0135], words: &[] },
        Sort { name: "fire", also: &["flaming"], nums: &[0.80, 0.0090, 0.0135], words: &[] },
        Sort { name: "bolt", also: &["quarrel"], nums: &[0.36, 0.0110, 0.0165], words: &[] },
    ],
    make: |a, o| { arrow(a, o, ROOT, &a.kind, a.n("long"), a.n("thick") / 2., a.n("vane"), &|p| if a.kind == "bolt" { p } else { [-p[1], p[0], p[2]] }); o.point("nock", ROOT, [0.; 3], [0.; 3]); o.point("tip", ROOT, [0., 0., a.n("long")], [0.; 3]); },
};

pub static CROSSBOW: Table = Table {
    weapon: "crossbow",
    nums: &[("long", 0.25, 1.4), ("span", 0.2, 1.2), ("cocked", 0., 1.)],
    words: &[("bolt", &["none", "bolt"]), ("prod", &["steel", "wood"])],
    sorts: &[
        Sort { name: "hunting", also: &["light"], nums: &[0.78, 0.62, 1.], words: &["bolt", "wood"] },
        Sort { name: "heavy", also: &["arbalest", "siege", "windlass"], nums: &[0.96, 0.74, 1.], words: &["bolt", "steel"] },
        Sort { name: "hand", also: &["pistol", "small"], nums: &[0.34, 0.34, 1.], words: &["bolt", "steel"] },
    ],
    make: crossbow,
};

/// An arrow whose nock is at the origin and that points up z, put where `to` says.
#[allow(clippy::too_many_arguments)]
pub fn arrow(a: &Arm, o: &mut Make, on: &'static str, kind: &str, long: f32, r: f32, vane: f32, to: &dyn Fn(V3) -> V3) {
    let fine = a.fine();
    let bolt = kind == "bolt";
    let n = a.many(12, 6);
    let head = match kind { "bodkin" => 0.062, "broadhead" => 0.058, "barbed" => 0.066, "blunt" => 0.030, "fire" => 0.085, _ => 0.056 };
    let end = long - head;
    let mut b = Body::default();
    // ---- the shaft, a little fuller in its middle, that ends inside its head and its nock
    let up = [0f32, 0., 1.];
    let x = [1f32, 0., 0.];
    b.held = 0.2;
    // Four lengths of it side by side in the picture.
    b.cut = (end - 0.016) / 4. - 0.002;
    let body = (1..=4).map(|i| { let k = i as f32 / 4.; [r * mix(1., 1.02, 1. - (2. * k - 1.).abs()) * mix(1., 0.96, (2. * k - 1.).max(0.)), mix(0.014, end - 0.002, k)] });
    b.turned([0.; 3], up, x, &[[r * 0.9, if bolt { 0.002 } else { 0.011 }], [r, 0.014]].into_iter().chain(body).collect::<Vec<_>>(), n, 1., Kind::Soft(0));
    o.on(on, "Wood").put(&b, false, to);
    let mut b = Body::default();
    let tail = if fine == 0 && !bolt { "Wood" } else { "Horn" };
    if bolt {
        // Flat behind, for a string that shoves it.
        b.turned([0.; 3], up, x, &[[r * 0.94, 0.], [r * 1.10, 0.0010], [r * 1.10, 0.0065], [r * 0.90, 0.0072]], n, 1., Kind::Angle);
    } else {
        // One piece with a slot for the string: a sleeve that goes over the shaft, and what is left of it on both sides of the slot.
        b.turned([0.; 3], up, x, &[[0., 0.0022], [r * 1.14, 0.0022], [r * 1.16, 0.0050], [r * 1.10, 0.0150], [r * 1.08, 0.0185], [r * 0.90, 0.0190]], n, 1., Kind::Angle);
        for s in [-1f32, 1.] {
            // Wider at its mouth than at its floor, its ends rounded off.
            let half = |k: f32| -> Vec<V2> { let q = r * mix(1.14, 1.24, k) * (1. - 0.35 * ((k - 0.62) / 0.38).max(0.).powi(2)); let gap = 0.00145 + 0.0007 * k * k; let a0 = (gap / q).asin(); (0..=10).map(|i| { let g = a0 + (PI - 2. * a0) * i as f32 / 10.; [q * g.cos(), s * q * g.sin()] }).collect() };
            b.sweep(&line([0., 0., 0.0024], [0., 0., -0.0068], 8), x, &half, Kind::Angle, true);
        }
    }
    o.on(on, tail).put(&b, false, to);
    // ---- its feathers, bound on before and behind
    if vane > 0.0005 {
        let (lo, l) = if bolt { let lo = 0.030f32.min(end * 0.14); (lo, 0.095f32.min((end - lo) * 0.52)) } else { (0.032, if fine == 0 { 0.105 } else { 0.135 }) };
        let mut f = Body::default();
        let vanes = if bolt { 2 } else { 3 };
        let mut quills = Body::default();
        for v in 0..vanes {
            let turn = v as f32 * TAU / vanes as f32 + if bolt { 0. } else { PI / 2. };
            // One or two barbs have parted, elsewhere on each: a slit that leans as they do.
            let odd = |k: usize| ((v * 7 + k * 5 + fine * 3 + kind.len() * 2) * 37 % 101) as f32 / 101.;
            let slits: Vec<V2> = (0..1 + (v + fine + kind.len()) % 2).map(|i| [0.16 + 0.34 * i as f32 + 0.28 * odd(i), 0.30 + 0.40 * odd(i + 4)]).collect();
            let torn = |k: f32| -> f32 { slits.iter().map(|[at, deep]| deep * (1. - (k - at).abs() / 0.0085).max(0.)).fold(0., f32::max) };
            // Low before, full behind, and cut off round at its tail: a shield's half, or a parabola.
            let round = |k: f32| -> f32 { if bolt || fine == 1 { (1. - (1. - (k / 0.11).min(1.)).powi(2)).max(0.).sqrt() * (1. - k).max(0.).powf(0.55) * 1.04 } else { (k / 0.16).min(1.).powf(0.62) * (1. - k).max(0.).powf(0.70) * 1.12 } };
            let edge = |k: f32| -> f32 { vane * round(k).max(0.02) * (1. - torn(k)) };
            // It goes a little round the shaft, which is what turns an arrow in its flight.
            let ways = |k: f32| -> (V3, V3) { let (s, c) = (turn + if bolt { 0. } else { 0.24 * (k - 0.5) }).sin_cos(); ([c, s, 0.], [-s, c, 0.]) };
            let mut ks = steps(0., 1., a.many(34, 8));
            ks.extend([0.006, 0.014, 0.05, 0.08, 0.985]);
            for [at, _] in &slits { ks.extend([at - 0.0086, *at, at + 0.0086]) }
            ks.sort_by(f32::total_cmp);
            ks.dedup_by(|a, b| (*a - *b).abs() < 0.0015);
            for side in [-1f32, 1.] {
                let rows: Vec<Vec<V3>> = ks.iter().map(|k| { let k = *k; let (out, flat) = ways(k); steps(0., 1., a.many(6, 3)).iter().map(|h| {
                    // A vane curls over at its edge, more behind than before, and its barbs lean to the tail.
                    let t = side * 0.00042 * (1. - 0.80 * h) + 0.0030 * h.powi(2) * (1.2 - k) * if bolt { 0.5 } else { 1. };
                    let z = lo + l * k - 0.0085 * h * (k / 0.06).min(1.);
                    add(add(mul(out, r * 0.92 + edge(k) * h), mul(flat, t)), [0., 0., z.max(lo - 0.003)])
                }).collect() }).collect();
                let flat = ways(0.5).1;
                f.patch(&rows, false, Kind::Soft(0), Lay::Flat(ways(0.5).0, up), &|_| mul(flat, side));
            }
            // The quill it grows from, that stands up from the shaft and thins forward.
            let q: Vec<V3> = steps(-0.05, 1.04, a.many(12, 4)).iter().map(|k| add(mul(ways(*k).0, r + 0.0004), [0., 0., lo + l * k])).collect();
            quills.sweep(&q, up, &|k| { let q = 0.0013 * (1. - 0.5 * k); oval(q, q, 1., 7) }, Kind::Soft(0), true);
        }
        o.on(on, "Horn").put(&quills, false, to);
        o.on(on, "Feather").put(&f, false, to);
        let from = to([0.; 3]);
        o.lies.push(("Feather", from, unit(sub(to(up), from))));
        let mut t = Body::default();
        for z in [lo - 0.007, lo + l - 0.004] { let k = if fine == 0 { 3 } else { 5 }; for i in 0..k { t.turned([0., 0., z + 0.00165 * i as f32], up, x, &[[r * 0.98, 0.], [r + 0.0008, 0.0008], [r * 0.98, 0.0016]], n, 1., Kind::Soft(0)) } }
        o.on(on, "Thread").put(&t, false, to);
        // Its owner's bands, painted before the feathers.
        if fine > 0 && lo + l + 0.044 < end {
            let mut c = Body::default();
            for (z, w) in [(0.016f32, 0.010f32), (0.029, 0.003), (0.035, 0.003)] { c.turned([0., 0., lo + l + z], up, x, &[[r * 0.99, 0.], [r * 1.03, 0.0003], [r * 1.03, w - 0.0003], [r * 0.99, w]], n, 1., Kind::Angle) }
            o.on(on, "Thread").put(&c, false, to);
        }
    }
    // ---- its head: a socket with a rolled mouth, and what it is for, drawn out of the same piece
    let mut m = Body::default();
    let z0 = end - 0.004;
    let n = a.many(28, 8);
    let whole = long - z0;
    let mouth = |to: &[[f32; 4]]| -> Vec<[f32; 4]> { [[0., r * 0.90, r * 0.90, 1.], [0.0003, r * 1.16, r * 1.16, 1.], [0.0012, r * 1.28, r * 1.28, 1.], [0.0024, r * 1.28, r * 1.28, 1.], [0.0034, r * 1.15, r * 1.15, 1.], [0.0070, r * 1.12, r * 1.12, 1.]].iter().chain(to).copied().collect() };
    // A rib that runs out in the middle of a flat blade.
    let rib = |m: &mut Body, high: f32| { let q = |k: f32| 0.0070 + (whole * high - 0.0070) * k; drawn(m, [0., 0., z0], &mouth(&[[q(0.30), r * 0.98, r * 0.98, 1.], [q(0.55), r * 0.70, r * 0.80, 1.], [q(0.80), r * 0.42, r * 0.58, 1.], [q(1.), 0.0004, 0.0009, 1.]]), 3, n, Kind::Angle) };
    match kind {
        // Round where it leaves its socket, square from there on.
        "bodkin" | "bolt" => {
            let w = r * if bolt { 1.62 } else { 1.30 };
            let q = |k: f32| 0.0070 + (whole - 0.0070) * k;
            let end: Vec<[f32; 4]> = steps(0., 1., 7).iter().map(|k| { let s = (w * (1. - k.powf(1.35))).max(0.0002); [q(0.42 + 0.58 * k), s, s, 2.] }).collect();
            drawn(&mut m, [0., 0., z0], &mouth(&[&[[q(0.12), r * 0.98, r * 0.98, 1.], [q(0.20), r * 0.92, r * 0.92, 1.05], [q(0.28), r * 1.02, r * 1.02, 1.45], [q(0.36), w * 0.93, w * 0.93, 1.92]], &end[..]].concat()), 2, n, Kind::Angle);
        }
        // Three fingers broad, its corners swept back a little.
        "broadhead" => {
            super::pole::barbed(&mut m, 0., [z0 + whole * 0.36, long], 0.0162, 0.0050, 0.0021, a.many(18, 6));
            rib(&mut m, 0.78);
        }
        "barbed" => {
            super::pole::barbed(&mut m, 0., [z0 + whole * 0.50, long], 0.0158, 0.019, 0.0024, a.many(18, 6));
            rib(&mut m, 0.84);
        }
        "blunt" => {
            // Turned: a bulb of hard wood on a plain one, of horn in a steel ring on a better one, of steel ringed with gold on the best.
            let s = whole / 0.034;
            let ball: &[V2] = match fine { 0 => &[[0.95, 0.], [1.24, 0.0004], [1.32, 0.0030], [1.50, 0.0070], [2.05, 0.0130], [2.55, 0.0195], [2.62, 0.0245], [2.30, 0.0295], [1.40, 0.0332], [0., 0.0342]], 1 => &[[0.95, 0.], [1.22, 0.0004], [1.24, 0.0040], [1.30, 0.0090], [1.90, 0.0125], [2.50, 0.0170], [2.66, 0.0215], [2.58, 0.0262], [2.40, 0.0296], [2.20, 0.0306], [1.40, 0.0310], [0., 0.0310]], _ => &[[0.95, 0.], [1.20, 0.0004], [1.16, 0.0050], [1.20, 0.0085], [1.85, 0.0112], [2.45, 0.0150], [2.62, 0.0195], [2.42, 0.0245], [1.80, 0.0288], [0.90, 0.0316], [0., 0.0322]] };
            let p: Vec<V2> = ball.iter().map(|[q, z]| [q * r, z * s]).collect();
            let p = super::body::smooth(&p, a.many(5, 1));
            let mut b = Body::default();
            b.turned([0., 0., z0], up, x, &p, a.many(40, 10), 1., Kind::Soft(0));
            if fine == 2 { m = b } else { o.on(on, "Wood").put(&b, false, to) }
            let ring = |b: &mut Body, z: f32, q: f32, h: f32| b.turned([0., 0., z0 + z * s], up, x, &[[q * r * 0.94, -h], [q * r + 0.0004, -h * 0.9], [q * r + 0.0009, -h * 0.4], [q * r + 0.0009, h * 0.4], [q * r + 0.0004, h * 0.9], [q * r * 0.94, h]], a.many(40, 10), 1., Kind::Angle);
            if fine == 1 { for (z, q) in [(0.0024, 1.22), (0.0085, 1.29)] { ring(&mut m, z, q, 0.0014) } ring(&mut m, 0.0215, 2.66, 0.0024) }
            if fine == 2 {
                let mut g = Body::default();
                ring(&mut g, 0.0195, 2.62, 0.0012);
                for (z, q) in [(0.0020, 1.19), (0.0076, 1.19)] { ring(&mut g, z, q, 0.0011) }
                // Lobes like a melon's, a gold wire in each furrow.
                for i in 0..8 { let (s1, c1) = (i as f32 / 8. * TAU).sin_cos(); let l: Vec<V3> = p.iter().filter(|q| q[1] > 0.0200 * s && q[0] > r * 0.30).map(|q| [c1 * (q[0] + 0.0001), s1 * (q[0] + 0.0001), z0 + q[1]]).collect(); if l.len() > 2 { g.bar(&l, &|k| 0.0006 * (1. - 0.4 * k), 6) } }
                g.turned([0., 0., z0 + 0.0312 * s], up, x, &[[0.0026, 0.], [0.0026, 0.0006], [0.0016, 0.0016], [0., 0.0020]], a.many(16, 6), 1., Kind::Soft(0));
                o.on(on, "Brass").put(&g, false, to);
            }
        }
        _ => {
            // Rags soaked in pitch behind a long point.
            let from = z0 + 0.022;
            let q = |k: f32| 0.0070 + (whole - 0.0070) * k;
            drawn(&mut m, [0., 0., z0], &mouth(&[&[[q(0.20), r * 0.90, r * 0.90, 1.], [q(0.34), r * 0.88, r * 0.88, 1.9]], &steps(0., 1., 6).iter().map(|k| { let s = (r * 0.95 * (1. - k.powf(1.5))).max(0.0002); [q(0.44 + 0.56 * k), s, s, 2.] }).collect::<Vec<_>>()[..]].concat()), 2, n, Kind::Angle);
            let mut c = Body::default();
            let (lo, hi) = (from - 0.022, from + 0.030);
            let mid = |_: f32| [0f32, 0.];
            // Each is wound by another hand.
            let own = fine as f32;
            let half = |z: f32| { let k = ((z - lo) / (hi - lo)).clamp(0., 1.); let q = r * mix(1.16, 0.60, k) + 0.0072 * (PI * (k + 0.05 * (own - 1.) * (PI * k).sin())).sin().max(0.).powf(0.46) * (1. + 0.10 * (k * (17. + 3. * own) + 2. * own).sin()); [q, q] };
            let s = Stem { mid: &mid, half: &half, round: 1. };
            s.draw(&mut c, &steps(lo, hi, 18), n.max(16), &|_, _| 0.0010);
            s.wound(&mut c, [lo + 0.002, hi - 0.004], 0.0095 + 0.0016 * own, a.many(18, 8), &[[0., 0.0002], [0.06, 0.0018], [0.5, 0.0015], [1.0, 0.0012], [1.08, 0.0002]], (0.4 + 2.1 * own, if fine == 1 { -1. } else { 1. }));
            s.wound(&mut c, [lo + 0.001, hi + 0.002], 0.0145 - 0.0014 * own, a.many(18, 8), &[[0., 0.0010], [0.06, 0.0028], [0.4, 0.0026], [0.62, 0.0020], [0.68, 0.0004]], (2.0 + 1.3 * own, if fine == 1 { 1. } else { -1. }));
            // Ends that have come loose, frayed to nothing.
            for i in 0..6 + fine {
                let g = i as f32 * (2.4 + 0.35 * own) + 1.9 * own;
                let (s1, c1) = g.sin_cos();
                let (z, way) = if i % 3 == 0 { (lo + 0.004, -1f32) } else { (mix(lo, hi, 0.26 + 0.09 * ((i * 3 + fine * 2) % 7) as f32), 1.) };
                let q = half(z)[0];
                let long = 0.007 + 0.0011 * ((i * 5 + fine * 3) % 7) as f32;
                // They lie along the rest and only their ends lift, torn in threads.
                let l: Vec<V3> = steps(0., 1., 7).iter().map(|k| { let out = half((z + way * long * k).clamp(lo, hi))[0].min(q) + 0.0026 * (1. - (1. - k * 4.).max(0.)) + long * 0.16 * k * k; let t = 0.62 * k; let l = (1. + t * t).sqrt(); [out * (c1 - s1 * t) / l, out * (s1 + c1 * t) / l, z + way * long * k] }).collect();
                c.sweep(&l, [-s1, c1, 0.], &|k| { let w = 0.0046 * (1. - 0.45 * k); vec![[w, 0.], [w * 0.3, 0.0005], [-w * 0.3, 0.0005], [-w, 0.], [-w * 0.3, -0.0005], [w * 0.3, -0.0005]] }, Kind::Soft(0), true);
                // Its end is threads: soft, thin, each its own way.
                for j in 0..7 {
                    let odd = ((i * 13 + j * 29 + fine * 17) % 23) as f32 / 23. - 0.5;
                    let (e, b) = (l[7], sub(l[7], l[6]));
                    let x = (j as f32 - 3.) * 0.00078;
                    let s = add(l[6], [-s1 * x, c1 * x, 0.]);
                    let far = 1.6 + 1.7 * (odd + 0.5);
                    let bent = [c1 * 0.0006 - s1 * odd * 0.0034, s1 * 0.0006 + c1 * odd * 0.0034, 0.];
                    let _ = e;
                    c.bar(&crate::forge::loft::curve(&[s, add(s, mul(b, 1.1)), add(s, add(mul(b, far * 0.75), mul(bent, 0.4))), add(s, add(mul(b, far), bent))], 2), &|k| 0.00026 * (1. - 0.7 * k), 3);
                }
            }
            o.on(on, "Cloth").put(&c, false, to);
            // Its pitch is told from its upper end.
            let from = to([0., 0., hi]);
            o.lies.push(("Cloth", from, unit(sub(to([0., 0., hi - 1.]), from))));
            // Tied on with cord, below and above.
            let mut t = Body::default();
            for (z, k) in [(lo + 0.006, 4), (hi - 0.010, 3)] { for i in 0..k { s.bead(&mut t, z + 0.0019 * i as f32, 0.0013, n.max(14)) } }
            let mut u = Body::default();
            u.put(&t, false, &|p| { let l = p[0].hypot(p[1]).max(1e-6); let q = 1. + 0.0022 / l; [p[0] * q, p[1] * q, p[2]] });
            o.on(on, "Thread").put(&u, false, to);
        }
    }
    o.on(on, "Steel").put(&m, false, to);
    if fine == 2 { let mut g = Body::default(); for z in [z0 - 0.012, z0 - 0.004] { g.turned([0., 0., z], up, x, &[[r * 0.98, 0.], [r + 0.0012, 0.0012], [r + 0.0012, 0.0024], [r * 0.98, 0.0036]], n, 1., Kind::Soft(0)) } o.on(on, "Brass").put(&g, false, to) }
}

/// The line of a limb from the hand up, and how it bends when the string is drawn.
struct Limb { pts: Vec<V3>, tip: usize }

/// How far each step of a limb is turned when all of it is turned by one degree: most in its working part.
fn work(kind: &str, k: f32) -> f32 { match kind { "horse" => ease((k - 0.14) / 0.12) * (1. - ease((k - 0.66) / 0.08)), "recurve" => ease((k - 0.16) / 0.14) * (1. - 0.75 * ease((k - 0.70) / 0.2)), _ => ease((k - 0.08) / 0.16) * (1. - 0.45 * ease((k - 0.7) / 0.3)) } }

/// The rest line at a share up the limb: how far forward (+x) it leans there, its direction in degrees from up.
fn lean(kind: &str, k: f32) -> f32 {
    match kind {
        "longbow" | "flatbow" => -2. - 19. * k.powf(1.1),
        // Its tips turn away from the archer again.
        "recurve" => 10. * (1. - ease(k / 0.2)) - 25. * ease(k / 0.34) + 66. * ease((k - 0.66) / 0.30),
        _ => 14. * (1. - ease(k / 0.16)) - 40. * ease(k / 0.26) + 14. * ease((k - 0.45) / 0.2) + 46. * ease((k - 0.68) / 0.06),
    }
}

/// The line, bent on by `more` degrees in all.
fn limb(kind: &str, half: f32, more: f32) -> Limb {
    let n = 64usize;
    let all: f32 = (0..n).map(|i| work(kind, (i as f32 + 0.5) / n as f32)).sum();
    let (mut p, mut turn) = ([0f32, 0., 0.], 0f32);
    let mut pts = vec![p];
    for i in 0..n {
        let k = (i as f32 + 0.5) / n as f32;
        turn -= more * work(kind, k) / all;
        let t = (lean(kind, k) + turn).to_radians();
        p = add(p, mul([t.sin(), 0., t.cos()], half / n as f32));
        pts.push(p);
    }
    Limb { pts, tip: n - 1 }
}

/// How far a limb's belly stands from its middle line, at a share up it.
type Belly<'a> = &'a dyn Fn(f32) -> f32;

/// The belly of a limb as a string finds it: its outline there, moved out by `gap`, from the tip down.
fn belly(pts: &[V3], tip: usize, half: Belly, gap: f32) -> Vec<V2> {
    (4..=tip).rev().map(|i| {
        let w = unit(sub(pts[(i + 1).min(pts.len() - 1)], pts[i - 1]));
        let d = half(i as f32 / (pts.len() - 1) as f32) + gap;
        [pts[i][0] - w[2] * d, pts[i][2] + w[0] * d]
    }).collect()
}

fn far(a: V2, b: V2) -> f32 { (a[0] - b[0]).hypot(a[1] - b[1]) }

/// A string drawn tight from the first of these to `end`, over whatever of the belly stands in its way.
fn taut(belly: &[V2], end: V2) -> Vec<V2> {
    let mut l: Vec<V2> = Vec::new();
    for c in belly.iter().copied().chain([end]) {
        while l.len() > 1 {
            let (a, b) = (l[l.len() - 2], l[l.len() - 1]);
            if (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]) > 0. { break }
            l.pop();
        }
        l.push(c);
    }
    l
}

/// The place on a line that is so far, as the crow flies, from the last of `on`.
fn next(l: &[V2], done: &mut f32, from: V2, chord: f32) -> V2 {
    let at = |s: f32| -> V2 { let mut s = s; for w in l.windows(2) { let d = far(w[0], w[1]); if s <= d { return super::body::mix2(w[0], w[1], s / d.max(1e-9)) } s -= d } l[l.len() - 1] };
    let (mut a, mut b) = (*done, *done + chord * 1.3);
    for _ in 0..24 { let m = (a + b) / 2.; if far(at(m), from) < chord { a = m } else { b = m } }
    *done = (a + b) / 2.;
    at(*done)
}

/// Half a string: rigid pieces end to end from the tip to the nock, short ones where it lies on the limb.
struct Rope { long: Vec<f32> }

impl Rope {
    /// Cut to a line it lies on at rest.
    fn new(l: &[V2]) -> Rope {
        let end = l[l.len() - 1];
        let mut at = vec![l[0]];
        if l.len() > 2 {
            let sum: Vec<f32> = l.windows(2).scan(0f32, |s, w| { *s += far(w[0], w[1]); Some(*s) }).collect();
            let (a, b) = (sum[0], sum[l.len() - 3]);
            // From where it first lies on the limb to where it leaves it.
            let cuts: Vec<f32> = if a > 0.03 { steps(a, b.max(a + 0.004), PIECES - 2) } else { steps(0., b, PIECES).split_off(1) };
            for c in cuts { let mut s = c; let mut p = end; for w in l.windows(2) { let d = far(w[0], w[1]); if s <= d { p = super::body::mix2(w[0], w[1], s / d); break } s -= d } at.push(p) }
        }
        at.push(end);
        Rope { long: at.windows(2).map(|w| far(w[0], w[1])).collect() }
    }

    /// Where its pieces meet on such a line, and how much too long the way to the nock is for its last one.
    fn on(&self, l: &[V2]) -> (Vec<V2>, f32) {
        let end = l[l.len() - 1];
        let (mut at, mut done) = (vec![l[0]], 0f32);
        for c in &self.long[..self.long.len() - 1] { let p = next(l, &mut done, at[at.len() - 1], *c); at.push(p) }
        let over = far(at[at.len() - 1], end) - self.long[self.long.len() - 1];
        at.push(end);
        (at, over)
    }
}

/// Between two numbers, where what `more` says of it turns from true to false.
fn until(a: f32, b: f32, more: &dyn Fn(f32) -> bool) -> f32 { let (mut a, mut b) = (a, b); for _ in 0..40 { let m = (a + b) / 2.; if more(m) { a = m } else { b = m } } (a + b) / 2. }

/// The pieces of each half of a string, from its tip: as many as lie on a limb, and the one that is drawn.
const PIECES: usize = 8;
const STRINGS: [[&str; PIECES + 1]; 2] = [["string_up_1", "string_up_2", "string_up_3", "string_up_4", "string_up_5", "string_up_6", "string_up_7", "string_up_8", "string_up"], ["string_low_1", "string_low_2", "string_low_3", "string_low_4", "string_low_5", "string_low_6", "string_low_7", "string_low_8", "string_low"]];

/// The bones a limb bends on, and where up it they are.
const BENDS: usize = 9;
const LIMBS: [[&str; BENDS]; 2] = [["limb_up_1", "limb_up_2", "limb_up_3", "limb_up_4", "limb_up_5", "limb_up_6", "limb_up_7", "limb_up_8", "limb_up_9"], ["limb_low_1", "limb_low_2", "limb_low_3", "limb_low_4", "limb_low_5", "limb_low_6", "limb_low_7", "limb_low_8", "limb_low_9"]];
const JOINTS: [f32; BENDS] = [0.15, 0.235, 0.32, 0.405, 0.49, 0.575, 0.66, 0.75, 0.85];

/// A stave's outline: flat at its back (+x), round in its belly.
fn stave_section(kind: &str, [x, y]: V2, n: usize, k: f32) -> Vec<V2> {
    // Round where a hand goes round it.
    let hold = 1. - ease((k - 0.15) / 0.06);
    let (back, sq) = match kind { "longbow" => (0.62, 1.), "flatbow" | "horse" => (0.92, 0.72), _ => (0.92, 1.) };
    let sq = mix(sq, 1., hold);
    oval(x, y, 1., n).iter().map(|[p, q]| [p * if *p > 0. { back } else { 1. }, q.signum() * (q.abs() / y).powf(sq) * y]).collect()
}

/// How a horn nock is rounded off, by the share up it.
fn horn_end(k: f32) -> f32 { 1. - 0.88 * ((k - 0.55) / 0.45).clamp(0., 1.).powf(2.6) }

/// Half a stave through (x) and half across (y) at a share up a limb.
fn stave(kind: &str, wide: f32, k: f32) -> V2 {
    match kind {
        "longbow" => { let t = 1. - 0.60 * k.powf(1.3); [wide * 1.04 * t, wide * t] }
        "flatbow" => { let grip = 1. - ease((k - 0.115) / 0.105); [mix(0.0064 * (1. - 0.30 * k), 0.0175, grip), mix(wide * (1. - 0.76 * ease((k - 0.42) / 0.58)), 0.0135, grip)] }
        "recurve" => { let grip = 1. - ease((k - 0.105) / 0.095); [mix(0.0088 * (1. - 0.35 * k), 0.0190, grip), mix(wide * (1. - 0.50 * ease((k - 0.35) / 0.55)), 0.0138, grip)] }
        _ => { let grip = 1. - ease(k / 0.13); let ear = ease((k - 0.68) / 0.07); [mix(mix(0.0070, 0.0162, grip), 0.0125 * (1. - 0.45 * ease((k - 0.75) / 0.25)), ear), mix(mix(wide, 0.0138, grip), 0.0072, ear)] }
    }
}

fn bow(a: &Arm, o: &mut Make) {
    let (long, wide, brace, draw, kind, fine) = (a.n("long"), a.n("wide") / 2., a.n("brace"), a.n("draw"), a.kind.as_str(), a.fine());
    // The arc is longer than the bow is tall.
    let mut half = long / 2.;
    for _ in 0..4 { let l = limb(kind, half, 0.); half *= long / 2. / l.pts[l.tip][2] }
    let horse = kind == "horse";
    let flat = kind == "flatbow";
    let size = |k: f32| -> V2 { stave(kind, wide, k) };
    let r = 0.0013f32;
    let horn = if horse { 0.90f32 } else { 0.945 };
    // The groove cut round its horn for the loop of the string, and how far that lies from the middle there: across x and y.
    let (cut, deep) = (63. / 64., 0.0021f32);
    let skin = |k: f32| -> V2 { let t = ((k - horn) / (1. - horn)).clamp(0., 1.); let q = size(k); let e = mix(0.0005, 0.0013, ease(t * 6.)); let g = deep * (1. - ((k - cut) / 0.0058).abs()).max(0.); [q[0], q[1]].map(|q| ((q + e) * horn_end(t) - g).max(0.0008)) };
    let belly_at = |k: f32| -> f32 { if k > horn { skin(k)[0] - 0.0004 } else { size(k)[0] + 0.0004 } };
    // A hand's middle is a little under the bow's, so that the arrow passes close over it, level with where it is nocked.
    let grip = if horse { 0.052f32 } else { 0.060 };
    let drop = 0.022f32;
    let nz = grip - drop + 0.018;
    let line_of = |l: &Limb| belly(&l.pts, l.tip, &belly_at, r + 0.0006);
    // Braced so far that the string stands a hand from the grip: it hangs from what of the limb is furthest back.
    let back = |l: &Limb| line_of(l).iter().fold(f32::MAX, |x, p| x.min(p[0]));
    let set = until(-40., 60., &|m| back(&limb(kind, half, m)) > -brace);
    let rest = limb(kind, half, set);
    let ends = [nz, -nz];
    let tight = line_of(&rest);
    let ropes = ends.map(|z| Rope::new(&taut(&tight, [-brace, z])));
    let reach = |d: f32| -> f32 { -brace - d * (0.70 - brace).min(long * 0.36) };
    let nock = reach(draw);
    let l = if draw > 0. { limb(kind, half, until(0., 170., &|m| ropes[0].on(&taut(&line_of(&limb(kind, half, m)), [nock, nz])).1 > 0.)) } else { rest };
    let tip = l.pts[l.tip];
    let mat = "Wood";
    // ---- the stave: from tip to tip in one piece
    let n = a.many(48, 14).min(64);
    let pick: Vec<usize> = (0..=n).map(|i| (i as f32 / n as f32 * 64.).round() as usize).collect();
    let sides = a.many(if flat || horse { 16 } else { 14 }, 8);
    let place = |i: i32| -> V3 { let p = l.pts[i.unsigned_abs() as usize]; if i < 0 { [p[0], p[1], -p[2]] } else { p } };
    let all: Vec<i32> = pick.iter().rev().map(|i| -(*i as i32)).chain(pick.iter().skip(1).map(|i| *i as i32)).collect();
    let pts: Vec<V3> = all.iter().map(|i| place(*i)).collect();
    let share = |t: f32| (t * 2. - 1.).abs();
    // Under its horn the wood is cut to a cone.
    let section = |t: f32| { let k = share(t); let c = 1. - 0.86 * ((k - horn - 0.006) / (0.988 - horn)).clamp(0., 1.); stave_section(kind, size(k).map(|x| x * c), sides, k) };
    let m = o.of(mat);
    m.sweep(&pts, [1., 0., 0.], &section, Kind::Soft(0), true);
    // ---- horn: nocks, or on a composite its belly and ears
    let along_limb = |s: f32, from: f32, to: f32, n: usize| -> (Vec<V3>, Vec<f32>) { let ks = steps(from, to, n); (ks.iter().map(|k| { let i = k * 64.; let j = (i as usize).min(63); let p = relay_mesh::math::lerp(l.pts[j], l.pts[j + 1], i - j as f32); [p[0], p[1], s * p[2]] }).collect(), ks) };
    for s in [-1f32, 1.] {
        let from = horn;
        let mut ks: Vec<f32> = steps(from, 1., a.many(20, 6)).into_iter().filter(|k| (k - cut).abs() > 0.0062).collect();
        // Close together where it is cut.
        ks.extend([-0.0059, -0.0042, -0.0024, -0.0008, 0.0008, 0.0024, 0.0042, 0.0059].map(|d| cut + d));
        ks.sort_by(f32::total_cmp);
        let p: Vec<V3> = ks.iter().map(|k| { let i = k * 64.; let j = (i as usize).min(63); let p = relay_mesh::math::lerp(l.pts[j], l.pts[j + 1], i - j as f32); [p[0], p[1], s * p[2]] }).collect();
        let far: Vec<f32> = std::iter::once(0.).chain(p.windows(2).scan(0f32, |s, w| { *s += len(sub(w[1], w[0])); Some(*s) })).collect();
        let whole = far[far.len() - 1];
        o.of("Horn").sweep(&p, [1., 0., 0.], &|k| { let i = far.partition_point(|f| *f < k * whole - 1e-6).min(ks.len() - 1); let q = ks[i]; let few = skin(q); let round = ease((q - from) / (1. - from) * 2.4); stave_section(kind, few, a.many(18, 8), q).iter().zip(oval(few[0], few[1], 1., a.many(18, 8))).map(|(s, o)| super::body::mix2(*s, o, round)).collect() }, Kind::Soft(0), true);
    }
    // ---- what the hand holds
    let mid = |z: f32| -> V2 { let i = (z.abs() / half * 64.).min(63.); let j = i as usize; let p = relay_mesh::math::lerp(l.pts[j], l.pts[j + 1], i - j as f32); [p[0] + if kind == "longbow" { -0.0025 } else { 0. }, 0.] };
    let around = |z: f32| -> V2 { let [x, y] = size(z.abs() / half); [x + 0.0008, y + 0.0008] };
    let s = Stem { mid: &mid, half: &around, round: 0.95 };
    if a.w("wrap") != "none" { let g = o.of("Grip"); g.held = 0.8; s.draw(g, &steps(-grip - drop, grip - drop, a.many(24, 6)), a.many(24, 10), &|_, _| 0.0001); s.grip(g, [-grip - drop, grip - drop], a.w("wrap"), a.d()) }
    if fine == 0 { for z in [-grip - drop, grip - drop] { let t = o.of("Thread"); for k in 0..5 { s.bead(t, z + (k as f32 - 2.) * 0.0021, 0.0012, a.many(18, 8)) } } } else { for z in [-grip - drop - 0.003, grip - drop + 0.003] { band(o.of("Brass"), &s, z, a, fine) } }
    // Bindings of thread up the limbs.
    let places: &[f32] = if horse { &[0.24, 0.66, 0.74] } else if fine == 0 { &[] } else { &[0.22, 0.52, 0.80] };
    for k in places { for up in [-1f32, 1.] {
        // Five rounded turns side by side between two flat ones, as square as the limb: metal on the best.
        let turns: &[f32] = &[-0.0002, 0.0013, 0.0016, 0.0011, 0.0019, 0.0023, 0.0019, 0.0011, 0.0019, 0.0023, 0.0019, 0.0011, 0.0019, 0.0023, 0.0019, 0.0011, 0.0016, 0.0013, -0.0002];
        let last = turns.len() - 1;
        let wide = 0.0080 / half;
        let (p, ks) = along_limb(up, k - wide, k + wide, last);
        o.of(if fine == 2 { "Brass" } else { "Thread" }).sweep(&p, [1., 0., 0.], &|t| { let i = ((t * last as f32).round() as usize).min(last); let e = turns[i]; stave_section(kind, size(ks[i]), a.many(20, 8), ks[i]).iter().map(|q| { let l = q[0].hypot(q[1]).max(1e-6); [q[0] * (1. + e / l), q[1] * (1. + e / l)] }).collect() }, Kind::Angle, true);
    } }
    if fine == 2 {
        // A rest for the arrow, and a stone over and under the hand.
        for q in [-1f32, 1.] { for z in [-grip - drop - if flat { 0.050 } else { 0.032 }, nz + if flat { 0.044 } else { 0.026 }] {
            // In the broad face of a flat one, in the side of a round one.
            if flat { let p = s.at(z, if q > 0. { 0. } else { PI }, 0.); let out = [q, 0., 0.]; let p = if q > 0. { [p[0] - size(z.abs() / half)[0] * 0.08, 0., p[2]] } else { p }; super::haft::set(o, a, add(p, [q * 0.0004, 0., 0.]), out, 0.0058, 0.003); continue }
            let p = s.at(z, q * PI / 2., 0.); o.of("Brass").turned(p, [0., q, 0.], [0., 0., 1.], &[[0.0068, -0.002], [0.0068, 0.0008], [0.0052, 0.0018]], a.many(20, 8), 1., Kind::Soft(0)); o.of("Gem").gem(add(p, [0., q * 0.0006, 0.]), [0., q, 0.], [0.0050; 2], 0.0034, true) } }
    }
    if fine > 0 {
        // A shelf of horn beside the hand for the arrow to lie on.
        let y0 = size(0.05)[1];
        let l: Vec<V3> = steps(0., 1., a.many(8, 3)).iter().map(|k| [mid(nz)[0] + 0.002, y0 - 0.003 + 0.0165 * k, nz - 0.0043 - 0.0017 + 0.0024 * k.powi(3)]).collect();
        o.of("Horn").sweep(&l, [1., 0., 0.], &|k| oval(mix(0.0125, 0.0075, k), mix(0.0030, 0.0013, k), 0.8, a.many(16, 6)), Kind::Soft(0), true);
    }
    // ---- its string, in halves that each hang from a tip and lie on the limb where that is in the way
    let now = line_of(&l);
    let lies: [Vec<V2>; 2] = [0, 1].map(|h| ropes[h].on(&taut(&now, [nock, ends[h]])).0);
    for (h, up) in [1f32, -1.].into_iter().enumerate() {
        let at: Vec<V3> = lies[h].iter().map(|p| [p[0], 0., up * p[1]]).collect();
        let last = at.len() - 1;
        let m = a.many(6, 4);
        let wound = "Thread";
        for i in 0..last {
            let name = STRINGS[h][PIECES - (last - 1 - i)];
            // The halves end a hair apart, so that they are two.
            let (from, to) = (at[i], if i + 1 == last { add(at[last], [0., 0., up * 0.0002]) } else { at[i + 1] });
            let w = unit(sub(to, from));
            // Each begins a little inside the one before.
            o.on(name, "String").bar(&line(if i > 0 { add(from, mul(w, -0.0004)) } else { from }, to, if i + 1 == last { 6 } else { 1 }), &|_| r, m);
            // Served where the arrow's nock and the fingers go.
            if i + 1 == last { o.on(name, wound).bar(&[add(to, mul(w, -0.055)), to], &|_| r * 1.5, m) }
            if i == 0 {
                // Whipped where the loop is closed.
                let s = (len(sub(to, from)) * 0.9).min(0.026);
                o.on(name, wound).bar(&[add(from, mul(w, 0.0025)), add(from, mul(w, s))], &|_| r * 1.45, m);
                // The loop, in the groove cut for it: it leaves that where the string does.
                let q = skin(cut);
                let (a0, b0) = (l.pts[l.tip - 1], l.pts[l.tip + 1]);
                let w = unit(sub(b0, a0));
                let ring: Vec<V3> = (0..=24).map(|i| {
                    let g = i as f32 / 24. * TAU;
                    let (x, y) = (-(q[0] + r * 0.9) * g.cos(), (q[1] + r * 0.9) * g.sin());
                    let p = add(tip, mul([w[2], 0., -w[0]], x));
                    [p[0], y, up * p[2]]
                }).collect();
                o.on(name, "String").sweep(&ring, [0., 0., 1.], &|_| oval(r, r, 1., m), Kind::Soft(0), false);
            }
            o.joint(name, if i == 0 { LIMBS[h][BENDS - 1] } else { STRINGS[h][PIECES - (last - i)] }, from);
        }
    }
    // ---- the bones its limbs bend on
    let bone = |up: f32, k: f32| -> V3 { let p = l.pts[(k * 64.) as usize]; [p[0], 0., up * p[2]] };
    for (up, names) in [(1f32, LIMBS[0]), (-1., LIMBS[1])] { for i in 0..BENDS { o.joint(names[i], if i == 0 { ROOT } else { names[i - 1] }, bone(up, JOINTS[i])) } }
    o.bends.extend(["Wood", "Horn", "Thread", "Brass"]);
    // ---- drawn and let go
    if draw == 0. {
        // Each bends as much as the wood round it would.
        let share: [f32; BENDS] = {
            let end = |i: usize| if i == 0 { 0. } else if i == BENDS { 1. } else { (JOINTS[i - 1] + JOINTS[i]) / 2. };
            let sum = |p: f32, q: f32| -> f32 { (0..64).map(|j| (j as f32 + 0.5) / 64.).filter(|k| *k >= p && *k < q).map(|k| work(kind, k)).sum() };
            let all = sum(0., 1.);
            std::array::from_fn(|i| sum(end(i), end(i + 1)) / all)
        };
        // The limb when the three are turned by `m` degrees in all, and how much its tip is turned.
        let turned = |m: f32| -> Limb {
            let joints = JOINTS.map(|b| bone(1., b));
            let mut pts = l.pts.clone();
            let mut on = joints;
            for i in 0..BENDS {
                let (c, (s, co)) = (on[i], (m * share[i]).to_radians().sin_cos());
                let go = |q: V3| -> V3 { let d = sub(q, c); add(c, [d[0] * co - d[2] * s, 0., d[0] * s + d[2] * co]) };
                on.iter_mut().skip(i + 1).for_each(|q| *q = go(*q));
                pts.iter_mut().skip((JOINTS[i] * 64.) as usize + 1).for_each(|q| *q = go(*q));
            }
            Limb { pts, tip: l.tip }
        };
        // How far each piece of half a string leans from up.
        let leans = |at: &[V2]| -> Vec<f32> { at.windows(2).map(|w| (w[1][0] - w[0][0]).atan2(w[0][1] - w[1][1]).to_degrees()).collect() };
        let pose = |h: usize, d: f32| -> (f32, Vec<f32>) {
            let end = [reach(d), ends[h]];
            let on = |m: f32| ropes[h].on(&taut(&line_of(&turned(m)), end));
            let m = if d <= 0. { 0. } else { until(0., 130., &|m| on(m).1 > 0.) };
            let (was, now) = (leans(&lies[h]), leans(&on(m).0));
            // Each turns from what it hangs on, which is turned already.
            let mut held = m;
            (m, was.iter().zip(now).map(|(a, b)| { let t = b - a - held; held += t; t }).collect())
        };
        let key = |list: &mut Vec<super::Turn>, t: f64, d: f32, shake: f32| {
            for (h, up, names) in [(0usize, 1f32, LIMBS[0]), (1, -1., LIMBS[1])] {
                let (m, s) = if d > 0. { pose(h, d) } else { let mut s = vec![0.; ropes[h].long.len()]; s[0] = -shake; (shake, s) };
                for i in 0..BENDS { list.push((t, names[i], [0., -up * m * share[i], 0.])) }
                let n = s.len();
                for (i, x) in s.into_iter().enumerate() { list.push((t, STRINGS[h][PIECES + 1 - n + i], [0., -up * x, 0.])) }
            }
        };
        let (mut a1, mut a2) = (Vec::new(), Vec::new());
        // An arrow goes with the string, always over its rest, and flies from it.
        let (mut s1, mut s2): (Vec<super::Turn>, Vec<super::Turn>) = Default::default();
        if a.w("arrow") != "none" {
            let over = (size(0.05)[1] + 0.006) * 0.9;
            let lies = |x: f32| -> V3 { [0., 0., over.atan2(-x).to_degrees() - over.atan2(-nock).to_degrees()] };
            for i in 0..=24 { let k = i as f32 / 24.; let x = reach(ease(k)); s1.push((0.8 * k as f64, "arrow", [x - nock, 0., 0.])); a1.push((0.8 * k as f64, "arrow", lies(x))) }
            for (t, d) in [(0f64, 1f32), (1. / 30., 0.42), (2. / 30., 0.)] { let x = reach(d); s2.push((t, "arrow", [x - nock, 0., 0.])); a2.push((t, "arrow", lies(x))) }
            s2.push((0.30, "arrow", [9., 0., 0.]));
        }
        // A key a frame: a string drawn off a curl is nowhere on a line between two others.
        for i in 0..=24 { let k = i as f32 / 24.; key(&mut a1, 0.8 * k as f64, ease(k).max(1e-4), 0.) }
        for (t, d, s) in [(0., 1., 0.), (1. / 30., 0.42, 0.), (2. / 30., 0., -2.2), (0.10, 0., 1.4), (4. / 30., 0., -0.8), (0.20, 0., 0.4), (0.30, 0., 0.)] { key(&mut a2, t, d, s) }
        o.motions.push(super::Motion { name: "Draw", seconds: 0.8, turns: a1, slides: s1 });
        o.motions.push(super::Motion { name: "Loose", seconds: 0.3, turns: a2, slides: s2 });
    }
    // ---- an arrow on it
    let y = size(0.05)[1] + 0.006;
    let which = a.w("arrow");
    if which != "none" {
        let long = 0.76f32.max(nock.abs() + 0.10);
        let aim = unit([0. - nock, y * 0.9, 0.]);
        let side = unit(relay_mesh::math::cross([0., 1., 0.], aim));
        let fore = relay_mesh::math::cross(aim, side);
        arrow(a, o, "arrow", which, long, 0.0043, 0.0135, &|p| add([nock, 0., nz], add(mul(side, p[0]), add(mul(fore, p[1]), mul(aim, p[2])))));
        o.joint("arrow", ROOT, [nock, 0., nz]);
    }
    o.point("grip_l", ROOT, [0., 0., -drop], [0.; 3]);
    o.point("nock", "string_up", [nock, 0., nz], [0., 90., 0.]);
    o.point("rest", ROOT, [size(0.05)[0] * 0.4, y, nz], [0., 90., 0.]);
}

fn crossbow(a: &Arm, o: &mut Make) {
    let (long, span, cocked, kind, fine) = (a.n("long"), a.n("span") / 2., a.n("cocked"), a.kind.as_str(), a.fine());
    let hand = kind == "hand";
    let k = if hand { 0.72f32 } else if kind == "heavy" { 1.12 } else { 1. };
    // The trigger hand is the origin; the tiller runs from the butt at -x to the prod at +x, its top at z = t.
    let front = if hand { long - 0.044 } else { long * 0.58 };
    let back = front - long;
    let t = 0.030 * k;
    let y = [0f32, 1., 0.];
    let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
    let n = a.many(26, 10);
    // ---- the tiller
    let low = |x: f32| -> f32 {
        // Its under side: deep at the lock, slim before it, a stock behind.
        let q = (x - back) / long;
        let stock = if hand { 0. } else { 0.030 * k * (1. - ease(q / 0.26)) };
        let lock = 0.012 * k * (1. - ((x - 0.045) / 0.10).powi(2)).max(0.) * if hand { 0.6 } else { 1. };
        // Slim where the hand goes round it, behind the lock.
        let wrist = if hand { 0. } else { 0.013 * k * (1. - ((x + 0.035) / 0.075).powi(2)).max(0.) };
        0.036 * k + stock + lock - wrist - 0.008 * k * ease((x - 0.14) / 0.1)
    };
    let high = |x: f32| -> f32 { let q = (x - back) / long; if hand { t } else { t - 0.022 * k * (1. - ease((q - 0.05) / 0.28)) } };
    let half = |x: f32| -> f32 { let q = (x - back) / long; 0.0185 * k * (1. - 0.10 * (PI * q).sin()) };
    // As far behind the bow as its string can be drawn.
    let nut = front - 0.016 * k - span * if a.w("prod") == "steel" { 0.62 } else { 0.66 };
    let nr = 0.0135 * k;
    // How high over its top a bolt lies, down in a groove.
    let lie = 0.0030 * k;
    // The outline of it: half across, half high, how round its upper and under corners are, how deep the groove is.
    let around = |h: f32, v: f32, c: f32, r: f32, [d, g, floor]: V3| -> Vec<V2> {
        let corner = |x: f32, z: f32, r: f32, from: f32| -> Vec<V2> { (0..=4).map(|i| { let g = (from + 90. * i as f32 / 4.).to_radians(); [x + r * g.cos(), z + r * g.sin()] }).collect() };
        let mut l = corner(h - r, -v + r, r, -90.);
        l.extend(corner(h - c, v - c, c, 0.));
        l.extend([[g, v], [g * mix(0.72, 0.96, floor), v - d * mix(0.72, 1., floor)], [0., v - d], [-g * mix(0.72, 0.96, floor), v - d * mix(0.72, 1., floor)], [-g, v]]);
        l.extend(corner(-h + c, v - c, c, 90.));
        l.extend(corner(-h + r, -v + r, r, 180.));
        l
    };
    // (how deep, how broad, how flat its floor): a square mortise the nut turns in, and from there on the round groove.
    let wide = 0.0105 * k;
    let (m0, m1) = (nut - nr * 1.18, nut + nr * 1.22);
    let slot = |x: f32| -> V3 { if x < m0 { [0., wide * 1.10, 1.] } else if x <= m1 { [nr * 0.95, wide * 1.10, 1.] } else { [0.0052 * k, 0.0064 * k, 0.] } };
    let mut xs = if hand { steps(0.012, front, a.many(30, 10)) } else { steps(back, front, a.many(46, 10)) };
    xs.retain(|x| [m0, m1].iter().all(|m| (x - m).abs() > 0.003));
    xs.extend([m0 - 0.0002, m0, m1, m1 + 0.0002]);
    xs.sort_by(f32::total_cmp);
    let mut form: Vec<(V3, Vec<V2>)> = Vec::new();
    if hand {
        // Its grip and its stock are one piece of wood: up the grip, over in a bend, and forward.
        let (x1, z1) = (0.012f32, high(0.012) - low(0.012) / 2.);
        let l = crate::forge::loft::curve(&[[-0.062, 0., -0.090], [-0.047, 0., -0.062], [-0.033, 0., -0.034], [-0.0195, 0., -0.0105], [-0.003, 0., z1 - 0.0025], [x1, 0., z1]], a.many(8, 3));
        let m = l.len() - 1;
        form.extend(l[..m].iter().enumerate().map(|(i, p)| { let q = i as f32 / m as f32; let s = ease((q - 0.45) / 0.55); let palm = (1. - ((q - 0.30) / 0.24).powi(2)).max(0.).powi(2); let (h, v) = (mix(0.0126 * (1. + 0.16 * palm), half(x1), s), mix(0.0160 * (1. + 0.17 * palm + 0.26 * (1. - q * 4.).max(0.).powi(2)), low(x1) / 2., s)); (*p, around(h, v, mix(h * 0.86, 0.0045 * k, s), mix(h * 0.86, 0.0114 * k, s), [0., mix(h * 0.10, wide * 1.10, s), 1.])) }));
    }
    form.extend(xs.iter().map(|x| ([*x, 0., high(*x) - low(*x) / 2.], around(half(*x), low(*x) / 2., 0.0045 * k, 0.0114 * k, slot(*x)))));
    let pts: Vec<V3> = form.iter().map(|f| f.0).collect();
    let far: Vec<f32> = std::iter::once(0.).chain(pts.windows(2).scan(0f32, |s, w| { *s += len(sub(w[1], w[0])); Some(*s) })).collect();
    let whole = far[far.len() - 1];
    let w = o.of("Wood");
    w.held = 0.4;
    w.sweep(&pts, y, &|q| { let i = far.iter().enumerate().min_by(|a, b| (a.1 - q * whole).abs().total_cmp(&(b.1 - q * whole).abs())).map_or(0, |x| x.0); form[i].1.clone() }, Kind::Angle, true);
    // A rail of horn or brass let into the wood along each side, in one piece from behind the nut to the bow.
    let g = o.of(if fine == 0 { "Horn" } else { "Brass" });
    let rail = 0.0131 * k;
    for s in [-1f32, 1.] {
        let l = line([m0 - 0.012 * k, s * rail, t - 0.0010 * k], [front - 0.003, s * rail, t - 0.0010 * k], a.many(24, 6));
        g.sweep(&l, y, &|u| { let e = (u.min(1. - u) / 0.012).min(1.); boxed(0.0016 * k * mix(0.35, 1., e), 0.0015 * k * mix(0.6, 1., e), 0.0005) }, Kind::Angle, true);
    }
    // ---- the prod: a bent bar across the front, bound on
    let steel = a.w("prod") == "steel";
    let px = front - 0.030 * k;
    let pz = t - 0.013 * k;
    let bend = |c: f32, u: f32| -> V3 { let s = span * u; let b = 0.10 + 0.62 * c; let x = px + 0.014 * k - span * b * u.abs().powf(1.9) * 0.50; let y = s * (1. - 0.10 * c * u * u); [x, y, pz] };
    // Its string is as long when it is spanned as when it is not.
    let tip0 = bend(0., 0.965);
    let rope = tip0[1] * 1.0;
    let drawn = |c: f32| -> (V3, f32) { let t = bend(c, 0.965); let d = (rope * rope - t[1] * t[1]).max(0.).sqrt(); (t, t[0] - d) };
    // So far that it lies behind the nut.
    let need = nut - nr * 0.05;
    let full = { let (mut p, mut q) = (0f32, 1.6f32); for _ in 0..40 { let m = (p + q) / 2.; if drawn(m).1 > need { p = m } else { q = m } } (p + q) / 2. };
    let c = full * cocked;
    let (tip, nx) = drawn(c);
    let sz = |u: f32| -> V2 { let q = u.abs(); if steel { [0.0052 * k * (1. - 0.35 * q), 0.0165 * k * (1. - 0.42 * q)] } else { [0.0125 * k * (1. - 0.48 * q), 0.0175 * k * (1. - 0.42 * q)] } };
    for (s, name) in [(-1f32, "limb_r"), (1., "limb_l")] {
        let l: Vec<V3> = steps(0.001, 1., a.many(22, 8)).iter().map(|u| bend(c, s * u)).collect();
        o.on(name, if steel { "Steel" } else { "Block" }).sweep(&l, [1., 0., 0.], &|u| { let [x, z] = sz(u); if steel { boxed(x, z, x * 0.5) } else { oval(x, z, 0.8, a.many(14, 8)) } }, if steel { Kind::Angle } else { Kind::Soft(0) }, true);
        // Nocks that hold the string.
        let e = bend(c, s * 0.965);
        let q = sz(0.965);
        // A tip of horn, or the steel's own, that swells to a notch for the string and is rounded off past it.
        let shape = [(0.900f32, 1.04f32), (0.918, 1.20), (0.945, 1.26), (0.953, 1.20), (0.958, 0.98), (0.972, 0.98), (0.977, 1.22), (0.990, 1.26), (1.010, 1.10), (1.026, 0.74), (1.034, 0.36)];
        let us: Vec<f32> = shape.windows(2).flat_map(|w| [w[0].0, (w[0].0 + w[1].0) / 2.]).chain([1.034]).collect();
        let l: Vec<V3> = us.iter().map(|u| bend(c, s * u)).collect();
        o.on(name, if steel { "Steel" } else { "Horn" }).sweep(&l, [1., 0., 0.], &|t| {
            let u = mix(0.900, 1.034, t);
            let i = shape.partition_point(|p| p.0 < u - 1e-5).clamp(1, shape.len() - 1);
            let f = mix(shape[i - 1].1, shape[i].1, ((u - shape[i - 1].0) / (shape[i].0 - shape[i - 1].0)).clamp(0., 1.));
            let [x, z] = sz(u.min(0.965));
            // Steel is thin: what it swells by it swells by to all sides.
            let more = if steel { (f - 1.) * 0.008 } else { 0. };
            let (x, z) = if steel { ((x + more).max(0.0014), (z + more * 0.6) * f.min(1.)) } else { (x * f, z * f) };
            oval(x, z, 0.8, a.many(16, 8))
        }, Kind::Angle, true);
        o.joint(name, ROOT, [px, s * 0.018 * k, pz]);
        // ---- half the string each
        let string = if s < 0. { "string_r" } else { "string_l" };
        let end = [nx, s * 0.0002, t + 0.0044 * k];
        let from = [e[0], e[1], e[2]];
        let r = 0.0021 * k;
        let b = o.on(string, "String");
        b.bar(&line(from, end, 8), &|_| r, a.many(8, 5));
        let ring: Vec<V3> = (0..=14).map(|i| { let g = i as f32 / 14. * TAU; add(e, [(q[0] * 0.98 + r * 0.55) * g.cos(), 0., (q[1] * 0.98 + r * 0.55) * g.sin()]) }).collect();
        b.sweep(&ring, y, &|_| oval(r, r, 1., 6), Kind::Soft(0), false);
        o.on(string, "Thread").bar(&[add(from, mul(unit(sub(end, from)), 0.010 * k)), add(from, mul(unit(sub(end, from)), 0.045 * k))], &|_| r * 1.35, a.many(8, 5));
        let w = unit(sub(end, from));
        let l = len(sub(end, from));
        // Its serving goes round the bend at the nut: each half ends in half of a ball, and the two are one.
        o.on(string, "Thread").bar(&[add(from, mul(w, l - 0.060 * k)), end], &|_| r * 1.3, a.many(12, 5));
        o.on(string, "Thread").turned(end, w, [0., 0., 1.], &(0..=6).map(|i| { let g = PI / 2. * i as f32 / 6.; [if i == 6 { 0. } else { r * 1.31 * g.cos() }, r * 1.31 * g.sin()] }).collect::<Vec<V2>>(), a.many(12, 5), 1., Kind::Soft(0));
        o.joint(string, name, e);
    }
    // Cords that bind it: turns side by side round the bow close to the wood, whose ends cross over each other on their way to two holes behind.
    let q = sz(0.);
    let bind = o.of(if fine == 2 { "Wire" } else { "Thread" });
    let mx = px + 0.014 * k;
    let c = 0.0023 * k;
    for s in [-1f32, 1.] {
        let h = half(px);
        let (hx, hz) = (q[0] + c * 0.86, q[1] + c * 0.86);
        let back = mx - 0.043 * k;
        for up in [-1f32, 1.] { bind.turned([back, s * (h - 0.001), pz + up * 0.0072 * k], [0., s, 0.], [0., 0., 1.], &[[0.0056 * k, 0.], [0.0056 * k, 0.0016], [0.0044 * k, 0.0026], [0.0030 * k, 0.0026], [0.0024 * k, 0.0010]], a.many(16, 8), 1., Kind::Soft(0)) }
        for i in 0..3 {
            let j = i as f32 - 1.;
            // Side by side on the bow, and beside each other again on the wood.
            let y1 = s * (h + c * 1.02 + c * 2.02 * i as f32);
            let hole = |up: f32| [back + 0.001 * k, s * (h - 0.0012), pz + up * 0.0072 * k + j * c * 0.6];
            let on = |up: f32, lift: f32, f: f32| { let to = [mx - hx, pz - up * hz * 0.55]; [mix(back, to[0], f), s * (h + c * (0.95 + lift)) + (y1 - s * (h + c * 0.95)) * (f - 0.35).max(0.) / 0.65 * 0.9, mix(pz + up * 0.0072 * k, to[1], f) + j * c * 1.9 * (1. - f * 0.8) * 0.75] };
            // From the upper hole down under the bow, from the lower one up over it and over the first.
            let mut l = vec![hole(1.), on(1., 0., 0.10), on(1., 0., 0.5), on(1., 0., 0.8)];
            l.extend((0..=10).map(|n| { let g = (205. + 310. * n as f32 / 10.).to_radians(); [mx + hx * g.cos().signum() * g.cos().abs().powf(0.8), y1, pz + hz * g.sin().signum() * g.sin().abs().powf(0.8)] }));
            l.extend([on(-1., 0.4, 0.8), on(-1., 1.9, 0.5), on(-1., 0.3, 0.10), hole(-1.)]);
            bind.bar(&crate::forge::loft::curve(&l[1..l.len() - 1], a.many(3, 1)).into_iter().fold(vec![l[0]], |mut v, p| { v.push(p); v }).into_iter().chain([l[l.len() - 1]]).collect::<Vec<_>>(), &|_| c, a.many(9, 5));
        }
    }
    // ---- a stirrup for the foot
    if !hand {
        let r = 0.052 * k;
        let l: Vec<V3> = steps(0., 1., a.many(30, 12)).iter().map(|u| { let g = (u - 0.5) * PI * 1.62; let sx = 0.010 + r * 0.92 + r * 0.92 * g.cos(); let sy = r * 0.92 * g.sin(); [front + sx - 0.012, sy, pz - 0.004] }).collect();
        o.of("Iron").sweep(&l, [0., 0., 1.], &|u| { let e = 1. + 0.5 * (1. - (2. * u - 1.).abs()).powi(2); oval(0.0058 * k * e, 0.0038 * k, 0.9, a.many(12, 6)) }, Kind::Soft(0), true);
        // A plate riveted to the end of the wood, with an eye each side that an end of it goes through.
        let (h, v) = (half(front), low(front) / 2.);
        let zc = t - v;
        o.of("Iron").sweep(&[[front - 0.0004, 0., zc - 0.002 * k], [front + 0.0022, 0., zc - 0.002 * k], [front + 0.0030, 0., zc - 0.002 * k]], y, &|u| { let e = if u > 0.9 { 0.0010 } else { 0. }; boxed(h * 0.94 - e, v * 0.70 - e, 0.0050 * k) }, Kind::Angle, true);
        for s in [-1f32, 1.] {
            let p = l[if s < 0. { 0 } else { l.len() - 1 }];
            o.of("Iron").turned([front + 0.0060 * k, s * 0.0122 * k - s * 0.0036 * k, p[2]], [0., s, 0.], [0., 0., 1.], &[[0.0058 * k, 0.], [0.0068 * k, 0.0008 * k], [0.0068 * k, 0.0064 * k], [0.0058 * k, 0.0072 * k]], a.many(18, 8), 1., Kind::Angle);
            o.of("Iron").dome([front + 0.0028, s * h * 0.62, zc - v * 0.48], [1., 0., 0.], 0.0030 * k, 0.0018, a.many(10, 6));
        }
        for s in [-1f32, 1.] { let p = l[if s < 0. { 0 } else { l.len() - 1 }]; o.of("Iron").sweep(&[p, [front - 0.004, s * 0.012 * k, pz - 0.004]], [0., 0., 1.], &|_| oval(0.0054 * k, 0.0040 * k, 1., 8), Kind::Soft(0), true) }
    }
    // ---- the lock: a round nut that turns in a slot, two claws that hold the string and let the bolt's tail between them
    let nz = t - nr * 0.40;
    let turn = if cocked > 0.5 { 0f32 } else { -78. };
    let (ns, nc) = turn.to_radians().sin_cos();
    let spin = |p: V3| -> V3 { [nut + p[0] * nc + p[2] * ns, p[1], nz - p[0] * ns + p[2] * nc] };
    let mut b = Body::default();
    let drum = |a0: f32, a1: f32, r0: f32, more: &[V2]| -> Vec<V2> { (0..=20).map(|i| { let g = (a0 + (a1 - a0) * i as f32 / 20.).to_radians(); [r0 * g.cos(), -r0 * g.sin()] }).chain(more.iter().copied()).collect() };
    // Its body, flat on top where the string lies; the claws stand up before that.
    b.sweep(&[[0., -wide, 0.], [0., wide, 0.]], [1., 0., 0.], &|_| drum(155., 385., nr, &[]), Kind::Angle, true);
    for s in [-1f32, 1.] {
        let claw: Vec<V2> = [[nr * 0.16, 0.], [nr * 0.10, nr * 0.62], [nr * 0.02, nr * 1.02], [nr * 0.30, nr * 1.12], [nr * 0.66, nr * 0.94], [nr * 0.92, nr * 0.50], [nr * 0.99, 0.]].iter().map(|p| [p[0], -p[1]]).collect();
        b.sweep(&[[0., s * wide * 0.42, 0.], [0., s * wide, 0.]], [1., 0., 0.], &|_| claw.clone(), Kind::Angle, true);
    }
    o.on("nut", if fine == 0 { "Horn" } else { "Steel" }).put(&b, false, &spin);
    o.joint("nut", ROOT, [nut, 0., nz]);
    for s in [-1f32, 1.] {
        // A plate each side for its pin.
        let h = half(nut);
        let at = |u: f32, v: f32| -> V2 { let x = mix(nut - 0.034 * k, nut + 0.040 * k, u); let w = 0.0115 * k * (1. - 0.45 * (2. * u - 1.).abs().powf(3.)); [x, nz - 0.004 * k + (v - 0.5) * 2. * w] };
        Plate { at: &at, half: &|_, _| 0.0014, us: steps(0., 1., 12), vs: steps(0., 1., 2), sides: [Some(Side::eased(0.0006)), Some(Side::eased(0.0006)), Some(Side::eased(0.0006)), Some(Side::eased(0.0006))], room: (fine == 2).then_some([0.04, 0.96]), leaf: 0., kin: 0 }.draw(o.of(if fine == 0 { "Iron" } else if fine == 1 { "Steel" } else { "Blade" }), &|p| [p[0], p[1] + s * (h + 0.0004), p[2]]);
        if fine == 2 { super::haft::set(o, a, [nut, s * (h + 0.0018), nz - 0.004 * k], [0., s, 0.], 0.0046 * k, 0.002) }
        for (dx, r) in [(0f32, 0.0046f32), (-0.024, 0.0026), (0.029, 0.0026)] { if fine == 2 && dx == 0. { continue } o.of(trim).dome([nut + dx * k, s * (h + 0.0016), nz - 0.004 * k], [0., s, 0.], r * k, r * 0.55 * k, a.many(12, 6)) }
    }
    let (tx, tz) = (0.030 * k, t - low(0.03) + 0.004);
    let pull = if hand { 0.050f32 } else { 0.150 };
    let l: Vec<V3> = if hand || kind == "hunting" { crate::forge::loft::curve(&[[tx, 0., tz + 0.012], [tx - 0.002, 0., tz - 0.008], [tx + 0.003, 0., tz - if hand { 0.017 } else { 0.022 }], [tx + if hand { 0.008 } else { 0.012 }, 0., tz - if hand { 0.0255 } else { 0.036 }]], 5) } else { { let under = |x: f32, d: f32| [x, 0., t - low(x) - d]; crate::forge::loft::curve(&[[tx + 0.01, 0., tz + 0.010], under(tx + 0.004, 0.006), under(tx - pull * 0.20, 0.0085), under(tx - pull * 0.50, 0.0085), under(tx - pull * 0.80, 0.0090), under(tx - pull * 0.95, 0.0140), under(tx - pull * 1.02, 0.0210)], 5) } };
    o.on("trigger", "Iron").sweep(&l, y, &|u| { let e = 1. - 0.3 * u; oval(0.0044 * k * (1. + 0.5 * u), 0.0036 * k * e, 0.8, a.many(10, 6)) }, Kind::Soft(0), true);
    o.joint("trigger", ROOT, [tx, 0., tz + 0.006]);
    if hand || kind == "hunting" {
        // A guard round it.
        let q = 0.052 * if hand { 0.8 } else { 1. };
        let l: Vec<V3> = steps(0., 1., 18).iter().map(|u| { let g = PI * u; [tx + 0.006 + q * 0.72 * g.cos(), 0., tz + 0.004 - q * 0.86 * g.sin().max(0.).powf(0.7)] }).collect();
        o.of(trim).sweep(&l, y, &|u| { let e = 1. + 0.35 * (PI * u).sin(); boxed(0.0058 * k * e, 0.0015, 0.0007) }, Kind::Angle, true);
    }
    if hand {
        // The end of its grip, shod.
        let (e, d) = (pts[0], unit(sub(pts[0], pts[1])));
        o.of(trim).turned(e, d, y, &[[0.0150, -0.004], [0.0168, -0.0035], [0.0172, 0.], [0.0166, 0.0040], [0.0118, 0.0070], [0., 0.0080]], a.many(40, 10), 1.26, Kind::Angle);
    } else {
        // Its butt, shod.
        let x = back;
        let (h, zz) = (half(x), (high(x) + high(x) - low(x)) / 2.);
        let v = low(x) / 2.;
        o.of(trim).sweep(&[[x - 0.004, 0., zz], [x - 0.003, 0., zz], [x + 0.010, 0., zz], [x + 0.011, 0., zz]], y, &|u| { let e = if u < 0.05 || u > 0.95 { 0.0002 } else { 0.0018 }; boxed(h + e, v + e, 0.0065 * k) }, Kind::Angle, true);
    }
    if fine > 0 {
        for x in if hand { vec![nut - 0.046, nut + 0.042] } else { vec![0.115 * k, front * 0.72, back + long * 0.20] } {
            let (h, v, z) = (half(x), low(x) / 2., (high(x) + high(x) - low(x)) / 2.);
            let e = 0.0015;
            // All the way round behind the nut; before it from rail to rail, for a bolt goes there.
            let w = 0.0052 * k;
            let ring = |e: f32| -> Vec<V2> { around(h + e, v + e, 0.0045 * k, 0.0114 * k, [0., wide * 1.10, 1.]) };
            let rows: Vec<Vec<V3>> = [(-w - 0.0004, -0.0012), (-w, e * 0.55), (-w + 0.0008, e), (w - 0.0008, e), (w, e * 0.55), (w + 0.0004, -0.0012)].iter().map(|(d, e)| {
                let r = ring(*e);
                // From the top on one side down and round to the top on the other.
                let r: Vec<V2> = if x < nut { r } else { let top = v + e; let at = r.iter().position(|p| p[0].abs() <= wide * 1.11 && p[1] > top - 0.0045 * k).unwrap_or(0); let mut q: Vec<V2> = r[at + 5..].iter().chain(&r[..at]).copied().collect(); q.insert(0, [-rail, top]); q.push([rail, top]); q };
                r.iter().map(|p| [x + d, p[0], z + p[1]]).collect()
            }).collect();
            let shut = x < nut;
            o.of("Brass").patch(&rows, shut, Kind::Angle, Lay::Strip, &|p| [0., p[1], p[2] - z]);
            if fine == 2 { for s in [-1f32, 1.] { o.of("Gem").gem([x, s * (h + e + 0.0006), z + v * 0.18], [0., s, 0.], [0.0044 * k; 2], 0.0030, true) } }
        }
    }
    if fine == 2 {
        // A line of gold let in along each side of the stock, before the lock and behind it.
        for s in [-1f32, 1.] { for (p, q) in [(nut + 0.046 * k, front - 0.050 * k - 0.030 * k), (if hand { 0.016 } else { back + long * 0.24 }, nut - 0.040 * k)] {
            if q - p < 0.02 { continue }
            let l: Vec<V3> = steps(p, q, a.many(18, 5)).iter().map(|x| [*x, s * (half(*x) + 0.0001), high(*x) - low(*x) * 0.42]).collect();
            o.of("Brass").sweep(&l, y, &|u| { let e = (u.min(1. - u) / 0.05).min(1.); boxed(0.0007, 0.0013 * k * mix(0.2, 1., e), 0.0004) }, Kind::Angle, true);
        } }
    }
    if hand {
        // Its grip bound in leather, each turn over the last, between two rings.
        let m = far[form.len() - xs.len()] ;
        let (p, q) = (m * 0.06, m * 0.60);
        let place = |d: f32| -> (V3, Vec<V2>) { let i = far.partition_point(|f| *f < d).clamp(1, far.len() - 1); let t = (d - far[i - 1]) / (far[i] - far[i - 1]); (relay_mesh::math::lerp(form[i - 1].0, form[i].0, t), form[i - 1].1.iter().zip(&form[i].1).map(|(a, b)| super::body::mix2(*a, *b, t)).collect()) };
        let wrap = |o: &mut Body, from: f32, to: f32, n: usize, kind: Kind, lift: &dyn Fn(f32, f32) -> f32| {
            let ds = steps(from, to, n);
            let l: Vec<V3> = ds.iter().map(|d| place(*d).0).collect();
            o.sweep(&l, y, &|u| { let d = mix(from, to, u); place(d).1.iter().map(|p| { let a = p[1].atan2(p[0]); let e = lift(d, a) / p[0].hypot(p[1]).max(1e-4); [p[0] * (1. + e), p[1] * (1. + e)] }).collect() }, kind, true);
        };
        let g = o.of("Grip");
        g.held = 0.8;
        let pitch = 0.0105f32;
        wrap(g, p, q, a.many(66, 12), Kind::Soft(0), &|d, a| { let x = ((d - p) / pitch + a / TAU).rem_euclid(1.); 0.0012 + 0.0011 * (1. - x) * ease(x / 0.10) });
        for d in [p, q] {
            let b = o.of(if fine == 0 { "Thread" } else { "Brass" });
            wrap(b, d - 0.0030, d + 0.0030, a.many(10, 5), Kind::Angle, &|x, _| { let u = (x - d) / 0.0030; 0.0004 + 0.0030 * (1. - u * u).max(0.).powf(0.6) });
        }
    }
    // ---- a windlass on the butt of a heavy one
    if kind == "heavy" {
        let c = [back + 0.040, 0., high(back + 0.04) + 0.021];
        for s in [-1f32, 1.] { o.of("Iron").sweep(&[[c[0], s * (half(c[0]) + 0.0022), c[2] - 0.055], [c[0], s * (half(c[0]) + 0.0022), c[2] + 0.010]], y, &|_| boxed(0.0022, 0.0100, 0.0008), Kind::Angle, true) }
        o.joint("windlass", ROOT, c);
        let w = half(c[0]) + 0.016;
        let m = o.on("windlass", "Wood");
        m.turned([0. + c[0], -half(c[0]) + 0.001, c[2]], y, [1., 0., 0.], &[[0.0125, 0.], [0.0095, 0.006], [0.0090, half(c[0])], [0.0095, half(c[0]) * 2. - 0.008], [0.0125, half(c[0]) * 2. - 0.002]], n, 1., Kind::Soft(0));
        let m = o.on("windlass", "Iron");
        m.bar(&[[c[0], -w, c[2]], [c[0], w, c[2]]], &|_| 0.0042, 10);
        for s in [-1f32, 1.] { m.sweep(&[[c[0], s * w, c[2]], [c[0] + s * 0.034, s * (w + 0.001), c[2] + s * 0.050], [c[0] + s * 0.036, s * (w + 0.002), c[2] + s * 0.053]], y, &|_| boxed(0.0030, 0.0056, 0.0012), Kind::Angle, true); m.bar(&[[c[0] + s * 0.034, s * w, c[2] + s * 0.050], [c[0] + s * 0.034, s * (w + 0.050), c[2] + s * 0.050]], &|_| 0.0036, 8) }
        for s in [-1f32, 1.] { o.on("windlass", "Wood").turned([c[0] + s * 0.034, s * (w + 0.012), c[2] + s * 0.050], [0., s, 0.], [1., 0., 0.], &[[0.0068, 0.], [0.0088, 0.004], [0.0094, 0.019], [0.0084, 0.034], [0.0060, 0.038]], a.many(18, 8), 1., Kind::Soft(0)) }
        // Its two ropes to a double hook, wound in and laid on the butt, clear of the hand that shoots.
        let hook = [c[0] + 0.088, 0f32, high(c[0] + 0.088) + 0.0072];
        for s in [-1f32, 1.] {
            o.of("String").bar(&crate::forge::loft::curve(&[[c[0] + 0.004, s * 0.0085, c[2] + 0.0118], [(c[0] + hook[0]) / 2., s * 0.0085, (c[2] + hook[2]) / 2. + 0.0020], [hook[0] - 0.004, s * 0.0085, hook[2]]], 6), &|_| 0.0021, 6);
            o.of("Iron").bar(&[[hook[0] - 0.006, s * 0.0085, hook[2]], [hook[0] + 0.012, s * 0.0085, hook[2]], [hook[0] + 0.017, s * 0.0085, hook[2] + 0.0030], [hook[0] + 0.016, s * 0.0085, hook[2] + 0.0075], [hook[0] + 0.011, s * 0.0085, hook[2] + 0.0085]], &|_| 0.0024, 8);
        }
        o.of("Iron").bar(&[[hook[0] - 0.003, -0.013, hook[2]], [hook[0] - 0.003, 0.013, hook[2]]], &|_| 0.0030, 10);
        // Its rope, wound on.
        let mid = |_: f32| [0f32, 0.];
        let half2 = |_: f32| [0.0092f32, 0.0092];
        let s = Stem { mid: &mid, half: &half2, round: 1. };
        let mut b = Body::default();
        s.wound(&mut b, [-0.0115, 0.0115], 0.0042, a.many(14, 8), &[[0., 0.], [0.12, 0.0028], [0.5, 0.0042], [0.88, 0.0028], [1., 0.]], (0., 1.));
        o.on("windlass", "String").put(&b, false, &|p| add(c, [p[0], p[2], -p[1]]));
    }
    // ---- its moves
    if cocked >= 1. {
        // The limbs spring forward by their own turn, the string to straight across.
        let (t1, _) = drawn(0.);
        let base = |s: f32| [px, s * 0.018 * k, pz];
        let ang = |p: V3, q: V3| (p[1] - q[1]).atan2(p[0] - q[0]).to_degrees();
        let mut turns: Vec<super::Turn> = Vec::new();
        let mut slides: Vec<super::Turn> = Vec::new();
        // The string stays a string: at each moment it leans so that its halves meet in the middle.
        let there = |how: f32| -> (f32, f32, f32) {
            let b = base(1.);
            let (a0, a1) = (ang([tip[0], tip[1], 0.], b), ang([t1[0], t1[1], 0.], b));
            let d = (a1 - a0) * how;
            let (s, c) = d.to_radians().sin_cos();
            let q = [tip[0] - b[0], tip[1] - b[1]];
            let e = [b[0] + q[0] * c - q[1] * s, b[1] + q[0] * s + q[1] * c];
            let long = len(sub([nx, 0., 0.], [tip[0], tip[1], 0.]));
            let x = e[0] - (long * long - e[1] * e[1]).max(0.).sqrt();
            (d, ang([x, 0., 0.], [e[0], e[1], 0.]) - ang([nx, 0., 0.], [tip[0], tip[1], 0.]) - d, x)
        };
        // As far as they go before the string is straight.
        let open = until(0., 1.6, &|h| { let b = base(1.); let d = ((ang([t1[0], t1[1], 0.], b) - ang([tip[0], tip[1], 0.], b)) * h).to_radians(); let q = [tip[0] - b[0], tip[1] - b[1]]; b[1] + q[0] * d.sin() + q[1] * d.cos() < len(sub([nx, 0., 0.], [tip[0], tip[1], 0.])) });
        // On whole frames of a clip that has thirty a second, or what lies between two of them is neither.
        let at = |i: u32| f64::from(i) / 30.;
        for (i, how) in [(0u32, 0f32), (1, 0.), (2, 0.42), (3, 1.), (4, 0.88), (5, 0.97), (6, 0.92), (7, 0.96), (8, 0.95), (12, 0.95)] {
            let (d, e, x) = there(how * open);
            for (s, name, string) in [(-1f32, "limb_r", "string_r"), (1., "limb_l", "string_l")] { turns.push((at(i), name, [0., 0., s * d])); turns.push((at(i), string, [0., 0., s * e])) }
            // The bolt goes with the string till that is straight, and leaves it there.
            if i <= 3 { slides.push((at(i), "bolt", [x - nx, 0., 0.])) }
        }
        slides.push((0.40, "bolt", [slides[slides.len() - 1].2[0] + 15., 0., 0.]));
        // A long lever that lies under the wood has little way to go.
        let squeeze = if kind == "heavy" { -2.6 } else { -14. };
        turns.extend([(0., "trigger", [0.; 3]), (1. / 30., "trigger", [0., squeeze, 0.]), (0.20, "trigger", [0., squeeze, 0.]), (0.40, "trigger", [0.; 3])]);
        turns.extend([(0., "nut", [0.; 3]), (1. / 30., "nut", [0.; 3]), (2. / 30., "nut", [0., 78., 0.]), (0.40, "nut", [0., 78., 0.])]);
        o.motions.push(super::Motion { name: "Shoot", seconds: 0.4, turns, slides: if a.w("bolt") == "none" { Vec::new() } else { slides } });
        if kind == "heavy" { o.motions.push(super::Motion { name: "Wind", seconds: 2., turns: (0..=8).map(|i| (i as f64 * 0.25, "windlass", [0., 90. * i as f32, 0.])).collect(), slides: Vec::new() }) }
    }
    if a.w("bolt") != "none" {
        let from = if cocked > 0.5 { nx + 0.0030 * k } else { nut + 0.03 };
        let long = (front - from + 0.055 * k).max(0.12);
        arrow(a, o, "bolt", "bolt", long, 0.0055 * k.min(1.05), 0.0165 * k, &|p| [from + p[2], p[0], t + lie + p[1]]);
        o.joint("bolt", ROOT, [from, 0., t + lie]);
    }
    o.point("grip_r", ROOT, if hand { [-0.040, 0., -0.064] } else { [-0.030, 0., t - low(-0.03) * 0.55] }, if hand { [0., 28., 0.] } else { [0., 90., 0.] });
    // Just before the nut: the fingers of a hand that is under it there end below the groove.
    if !hand { let x = nut + 0.020; o.point("grip_l", ROOT, [x, 0., t - low(x) * 0.6], [0., 90., 0.]) }
    o.point("nock", "string_r", [nx, 0., t + 0.0044 * k], [0., 90., 0.]);
    o.point("muzzle", ROOT, [front, 0., t + lie], [0., 90., 0.]);
}
