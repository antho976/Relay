//! What shoots: bows whose limbs bend and whose string stays as long as it was, arrows, and crossbows that lock and loose.

use super::body::{boxed, ease, line, mix, oval, steps, Body, Kind, Lay, Plate, Side, Stem, V2};
use super::haft::band;
use super::pole::{along, Leaf};
use super::{Arm, Make, Sort, Table, ROOT};
use relay_mesh::math::{add, len, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

pub const ARROWS: &[&str] = &["none", "bodkin", "broadhead", "barbed", "blunt", "fire"];

pub static BOW: Table = Table {
    weapon: "bow",
    nums: &[("long", 0.7, 2.3), ("brace", 0.08, 0.3), ("wide", 0.012, 0.07), ("draw", 0., 1.)],
    words: &[("arrow", ARROWS), ("wrap", &["leather", "cord", "none"])],
    sorts: &[
        Sort { name: "longbow", also: &["english", "war"], nums: &[1.82, 0.165, 0.032, 0.], words: &["none", "leather"] },
        Sort { name: "flatbow", also: &["hunting"], nums: &[1.55, 0.160, 0.046, 0.], words: &["none", "leather"] },
        Sort { name: "recurve", also: &["elven"], nums: &[1.45, 0.185, 0.036, 0.], words: &["none", "leather"] },
        Sort { name: "horse", also: &["composite", "mongol"], nums: &[1.18, 0.190, 0.034, 0.], words: &["none", "cord"] },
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
        Sort { name: "bolt", also: &["quarrel"], nums: &[0.36, 0.0110, 0.0110], words: &[] },
    ],
    make: |a, o| { arrow(a, o, ROOT, &a.kind, a.n("long"), a.n("thick") / 2., a.n("vane"), &|p| [p[0], p[1], p[2]]); o.point("nock", ROOT, [0.; 3], [0.; 3]); o.point("tip", ROOT, [0., 0., a.n("long")], [0.; 3]); },
};

pub static CROSSBOW: Table = Table {
    weapon: "crossbow",
    nums: &[("long", 0.25, 1.4), ("span", 0.2, 1.2), ("cocked", 0., 1.)],
    words: &[("bolt", &["none", "bolt"]), ("prod", &["steel", "wood"])],
    sorts: &[
        Sort { name: "hunting", also: &["light"], nums: &[0.78, 0.62, 1.], words: &["bolt", "wood"] },
        Sort { name: "heavy", also: &["arbalest", "siege", "windlass"], nums: &[0.96, 0.74, 1.], words: &["bolt", "steel"] },
        Sort { name: "hand", also: &["pistol", "small"], nums: &[0.42, 0.34, 1.], words: &["bolt", "steel"] },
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
    // ---- the shaft, a little fuller in its middle, and its nock
    let up = [0f32, 0., 1.];
    let x = [1f32, 0., 0.];
    b.held = 0.2;
    b.turned([0., 0., 0.010], up, x, &[[r * 1.04, 0.], [r * 1.04, 0.012], [r, 0.016], [r * 1.02, end * 0.5], [r * 0.96, end + 0.002]], n, 1., Kind::Soft(0));
    o.on(on, "Wood").put(&b, false, to);
    let mut b = Body::default();
    for s in [-1f32, 1.] { b.sweep(&[[0., s * r * 0.62, 0.012], [0., s * r * 0.70, 0.004], [0., s * r * 0.72, -0.003]], x, &|k| oval(r * (1.02 - 0.14 * k), r * 0.40, 1., 8), Kind::Soft(0), true) }
    o.on(on, if fine == 0 { "Wood" } else { "Horn" }).put(&b, false, to);
    // ---- its feathers, bound on before and behind
    if vane > 0.0005 {
        let (lo, l) = if bolt { (0.030, 0.095) } else { (0.032, if fine == 0 { 0.105 } else { 0.135 }) };
        let mut f = Body::default();
        let vanes = if bolt { 2 } else { 3 };
        for v in 0..vanes {
            let (s, c) = (v as f32 * TAU / vanes as f32 + PI / 2. * if bolt { 1. } else { 0. }).sin_cos();
            let (out, flat) = ([c, s, 0.], [-s, c, 0.]);
            let m = a.many(12, 5);
            let edge = |k: f32| -> f32 { vane * if bolt { (ease(k / 0.12) * (1. - 0.75 * ease((k - 0.25) / 0.75))).max(0.02) } else { (ease(k / 0.10) * (1. - k).max(0.).powf(0.62) * 1.08).max(0.02) } };
            for side in [-1f32, 1.] {
                let rows: Vec<Vec<V3>> = (0..=m).map(|i| { let k = i as f32 / m as f32; [0f32, 0.35, 0.7, 1.].iter().map(|h| {
                    // A vane bows a little, and its barbs lean to the tail.
                    let t = 0.00042 * (1. - 0.75 * h) + 0.0010 * h * h * if bolt { 0. } else { 1. };
                    let z = lo + l * k - 0.007 * h * if k > 0.05 { 1. } else { 0.4 };
                    add(add(mul(out, r * 0.92 + edge(k) * h), mul(flat, side * t)), [0., 0., z.max(lo - 0.004)])
                }).collect() }).collect();
                f.patch(&rows, false, Kind::Soft(0), Lay::Flat(out, up), &|_| mul(flat, side));
            }
        }
        o.on(on, "Feather").put(&f, false, to);
        let from = to([0.; 3]);
        o.lies.push(("Feather", from, unit(sub(to(up), from))));
        let mut t = Body::default();
        for z in [lo - 0.007, lo + l - 0.004] { let k = if fine == 0 { 3 } else { 5 }; for i in 0..k { t.turned([0., 0., z + 0.00165 * i as f32], up, x, &[[r * 0.98, 0.], [r + 0.0008, 0.0008], [r * 0.98, 0.0016]], n, 1., Kind::Soft(0)) } }
        o.on(on, if fine == 2 { "Wire" } else { "Thread" }).put(&t, false, to);
    }
    // ---- its head on a socket
    let mut m = Body::default();
    let sock = if bolt { 0.024 } else { 0.022 };
    let z0 = end - 0.004;
    m.turned([0., 0., z0], up, x, &[[r * 1.02, 0.], [r * 1.22, 0.001], [r * 1.16, 0.006], [r * 0.80, sock], [r * 0.62, sock + 0.004]], n, 1., Kind::Angle);
    let from = z0 + sock;
    let l = long - from;
    let mid = |u: f32| -> V2 { [0., from + l * u] };
    let id = |p: V3| p;
    let us = along(a.many(14, 6));
    let mut plain = |w: f32, t: f32, at: f32| { let side = |u: f32| w * if u < at { mix(0.30, 1., ease(u / at)) } else { (1. - ((u - at) / (1. - at)).powf(1.35)).max(0.) }; Leaf { mid: &mid, left: &side, right: &side, thick: &|u| mix(t, 0.0008, u.powf(1.5)), level: true, ground: (w * 0.34).min(0.003), hollow: 0.2, back: None, us: us.clone(), room: None, kin: 0 }.draw(&mut m, 2, &id) };
    match kind {
        "bodkin" | "bolt" => { let w = r * if bolt { 1.16 } else { 0.98 }; m.sweep(&line([0., 0., from], [0., 0., long], 8), x, &|k| { let q = w * if k < 0.22 { mix(0.72, 1., k / 0.22) } else { (1. - ((k - 0.22) / 0.78).powf(1.35)).max(0.01) }; vec![[q, 0.], [0., q], [-q, 0.], [0., -q]] }, Kind::Hard, true) }
        "broadhead" => plain(0.0145, 0.0026, 0.24),
        "barbed" => {
            plain(0.0060, 0.0030, 0.30);
            for s in [-1f32, 1.] {
                let at = |u: f32, v: f32| -> V2 { let top = [s * 0.0010, long - 0.004]; let tail = [s * 0.0175, from - 0.010]; let inner = [s * 0.0030, from + l * 0.34]; let outer = [mix(top[0], tail[0], u.powf(1.15)), mix(top[1], tail[1], u)]; let q = [mix(top[0], inner[0], (u * 1.5).min(1.)), mix(top[1], inner[1], u)]; let q = if u > 0.68 { super::body::mix2(q, tail, ((u - 0.68) / 0.32).powf(2.0) * 0.92) } else { q }; super::body::mix2(q, outer, v) };
                Plate { at: &at, half: &|u, v| mix(0.0022, 0.0009, u) * mix(1., 0.6, v), us: steps(0., 1., a.many(12, 6)), vs: steps(0., 1., 2), sides: [None, None, Some(Side::eased(0.0004)), Some(Side::sharp(0.0026))], room: None, kin: 3 }.draw(&mut m, &id);
            }
        }
        "blunt" => m.turned([0., 0., from - 0.006], up, x, &[[r * 0.9, 0.], [r * 1.5, 0.004], [r * 1.9, 0.010], [r * 1.9, l + 0.003], [r * 1.6, l + 0.006], [0., l + 0.006]], n.max(10), 1., Kind::Angle),
        _ => {
            // Rags soaked in pitch behind a long point.
            m.sweep(&line([0., 0., from], [0., 0., long], 6), x, &|k| { let q = r * 0.86 * (1. - k.powf(1.4)).max(0.01); vec![[q, 0.], [0., q], [-q, 0.], [0., -q]] }, Kind::Hard, true);
            let mut c = Body::default();
            let (lo, hi) = (from - 0.022, from + 0.028);
            let mid = |_: f32| [0f32, 0.];
            let half = |z: f32| { let k = ((z - lo) / (hi - lo)).clamp(0., 1.); let q = r * 0.9 + 0.0062 * (PI * k).sin().max(0.).powf(0.55); [q, q] };
            let s = Stem { mid: &mid, half: &half, round: 1. };
            s.draw(&mut c, &steps(lo, hi, 10), n.max(12), &|_, _| 0.);
            s.wound(&mut c, [lo + 0.002, hi - 0.004], 0.0095, a.many(18, 8), &[[0., 0.0002], [0.06, 0.0018], [0.5, 0.0015], [1.0, 0.0012], [1.08, 0.0002]], (0.4, 1.));
            s.wound(&mut c, [lo + 0.002, hi - 0.004], 0.0145, a.many(18, 8), &[[0., 0.0010], [0.06, 0.0028], [0.4, 0.0026], [0.62, 0.0020], [0.68, 0.0004]], (2.0, -1.));
            o.on(on, "Cloth").put(&c, false, to);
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

/// Bent so that a string as long as `rope` reaches from tip to tip by way of a nock at `x`.
fn bent(kind: &str, half: f32, rope: f32, x: f32) -> f32 {
    let (mut a, mut b) = (0f32, 170f32);
    for _ in 0..40 {
        let m = (a + b) / 2.;
        let l = limb(kind, half, m);
        let t = l.pts[l.tip];
        if len(sub(t, [x, 0., 0.])) > rope { a = m } else { b = m }
    }
    (a + b) / 2.
}

fn bow(a: &Arm, o: &mut Make) {
    let (long, wide, brace, draw, kind, fine) = (a.n("long"), a.n("wide") / 2., a.n("brace"), a.n("draw"), a.kind.as_str(), a.fine());
    // The arc is longer than the bow is tall.
    let mut half = long / 2.;
    for _ in 0..4 { let l = limb(kind, half, 0.); half *= long / 2. / l.pts[l.tip][2] }
    // Braced so far that the string stands a hand from the grip.
    let set = { let (mut p, mut q) = (-40f32, 60f32); for _ in 0..40 { let m = (p + q) / 2.; let l = limb(kind, half, m); if l.pts[l.tip][0] > -brace { p = m } else { q = m } } (p + q) / 2. };
    let rest = limb(kind, half, set);
    let tip = rest.pts[rest.tip];
    let rope = len(sub(tip, [tip[0], 0., 0.]));
    let reach = |d: f32| -> f32 { tip[0] - d * (0.70 - brace).min(long * 0.36) };
    let nock = reach(draw);
    let l = if draw > 0. { limb(kind, half, bent(kind, half, rope, nock)) } else { rest };
    let horse = kind == "horse";
    let flat = kind == "flatbow";
    let mat = "Wood";
    // ---- the stave: from tip to tip in one piece
    let size = |k: f32| -> V2 {
        // Half through (x) and half across (y) at a share up a limb.
        match kind {
            "longbow" => { let t = 1. - 0.60 * k.powf(1.3); [wide * 1.04 * t, wide * t] }
            "flatbow" => { let grip = 1. - ease(k / 0.16); [mix(0.0092 * (1. - 0.45 * k), 0.0175, grip), mix(wide * (1. - 0.72 * ease((k - 0.45) / 0.55)), 0.0140, grip)] }
            "recurve" => { let grip = 1. - ease(k / 0.17); [mix(0.0088 * (1. - 0.35 * k), 0.0190, grip), mix(wide * (1. - 0.50 * ease((k - 0.35) / 0.55)), 0.0138, grip)] }
            _ => { let grip = 1. - ease(k / 0.13); let ear = ease((k - 0.68) / 0.07); [mix(mix(0.0070, 0.0162, grip), 0.0125 * (1. - 0.45 * ease((k - 0.75) / 0.25)), ear), mix(mix(wide, 0.0138, grip), 0.0072, ear)] }
        }
    };
    let n = a.many(48, 14).min(64);
    let pick: Vec<usize> = (0..=n).map(|i| (i as f32 / n as f32 * 64.).round() as usize).collect();
    let sides = a.many(if flat || horse { 16 } else { 14 }, 8);
    let place = |i: i32| -> V3 { let p = l.pts[i.unsigned_abs() as usize]; if i < 0 { [p[0], p[1], -p[2]] } else { p } };
    let all: Vec<i32> = pick.iter().rev().map(|i| -(*i as i32)).chain(pick.iter().skip(1).map(|i| *i as i32)).collect();
    let pts: Vec<V3> = all.iter().map(|i| place(*i)).collect();
    let share = |t: f32| (t * 2. - 1.).abs();
    let section = |t: f32| -> Vec<V2> {
        let k = share(t);
        let [x, y] = size(k);
        // Flat at its back (+x), round in its belly.
        oval(x, y, 1., sides).iter().map(|[p, q]| { let s = if *p > 0. { if kind == "longbow" { 0.62 } else { 0.92 } } else { 1. }; let sq = if flat || horse { 0.72 } else { 1. }; [p * s, q.signum() * (q.abs() / y).powf(sq) * y] }).collect()
    };
    let m = o.of(mat);
    m.sweep(&pts, [1., 0., 0.], &section, Kind::Soft(0), true);
    // ---- horn: nocks, or on a composite its belly and ears
    let along_limb = |s: f32, from: f32, to: f32, n: usize| -> (Vec<V3>, Vec<f32>) { let ks = steps(from, to, n); (ks.iter().map(|k| { let i = k * 64.; let j = (i as usize).min(63); let p = relay_mesh::math::lerp(l.pts[j], l.pts[j + 1], i - j as f32); [p[0], p[1], s * p[2]] }).collect(), ks) };
    for s in [-1f32, 1.] {
        let from = if horse { 0.90 } else { 0.945 };
        let (p, ks) = along_limb(s, from, 1.0, a.many(12, 5));
        let grow = |k: f32| -> V2 { let i = (k * (ks.len() - 1) as f32).round() as usize; let q = size(ks[i.min(ks.len() - 1)]); let e = 0.0012 + 0.0010 * (1. - (k * 5.).min(1.)); let end = 1. - 0.55 * ease((k - 0.62) / 0.38); [(q[0] + e) * end, (q[1] + e) * end] };
        // The groove its string lies in.
        let at = 0.985f32;
        let groove = |k: f32| -> f32 { let q = mix(from, 1., k); 0.0016 * (1. - ((q - at) / 0.006).abs()).max(0.) };
        o.of("Horn").sweep(&p, [1., 0., 0.], &|k| { let [x, y] = grow(k); let g = groove(k); oval((x - g).max(0.0015), (y - g).max(0.0015), 1., a.many(14, 8)) }, Kind::Soft(0), true);
    }
    // ---- what the hand holds
    let grip = if horse { 0.052f32 } else { 0.060 };
    let mid = |z: f32| -> V2 { let i = (z.abs() / half * 64.).min(63.); let j = i as usize; let p = relay_mesh::math::lerp(l.pts[j], l.pts[j + 1], i - j as f32); [p[0] + if kind == "longbow" { -0.0025 } else { 0. }, 0.] };
    let around = |z: f32| -> V2 { let [x, y] = size(z.abs() / half); [x + 0.0003, y + 0.0003] };
    let s = Stem { mid: &mid, half: &around, round: 0.95 };
    if a.w("wrap") != "none" { let g = o.of("Grip"); g.held = 0.8; s.collar(g, -grip, &[[-0.0004, 0.], [0.0006, 0.001], [0.0006, grip * 2. - 0.001], [-0.0004, grip * 2.]], a.many(24, 10), Kind::Soft(3)); s.grip(g, [-grip, grip], a.w("wrap"), a.d()) }
    if fine == 0 { for z in [-grip, grip] { let t = o.of("Thread"); for k in 0..5 { s.bead(t, z + (k as f32 - 2.) * 0.0021, 0.0012, a.many(18, 8)) } } } else { for z in [-grip - 0.003, grip + 0.003] { band(o.of("Brass"), &s, z, a, fine) } }
    // Bindings of thread up the limbs.
    let places: &[f32] = if horse { &[0.24, 0.66, 0.74] } else if fine == 0 { &[] } else { &[0.22, 0.52, 0.80] };
    for k in places { for up in [-1f32, 1.] {
        let (p, ks) = along_limb(up, k - 0.014, k + 0.014, 6);
        o.of(if fine == 2 { "Wire" } else { "Thread" }).sweep(&p, [1., 0., 0.], &|t| { let i = (t * 6.).round() as usize; let [x, y] = size(ks[i.min(6)]); let e = 0.0009 * if i == 0 || i == 6 { 0. } else { 1. }; oval(x * 0.97 + e, y + e, if flat || horse { 0.85 } else { 1. }, a.many(16, 8)) }, Kind::Soft(0), true);
    } }
    if fine == 2 {
        // A rest for the arrow, and a stone over and under the hand.
        for q in [-1f32, 1.] { for z in [-grip - 0.030, grip + 0.030] { let p = s.at(z, q * PI / 2., 0.); o.of("Brass").turned(p, [0., q, 0.], [0., 0., 1.], &[[0.0068, -0.002], [0.0068, 0.0008], [0.0052, 0.0018]], a.many(20, 8), 1., Kind::Soft(0)); o.of("Gem").gem(add(p, [0., q * 0.0006, 0.]), [0., q, 0.], [0.0050; 2], 0.0034, true) } }
    }
    // ---- its string, in halves that each hang from a tip
    let t = l.pts[l.tip];
    let mid = [nock, 0., 0.];
    let r = 0.0015f32;
    for (up, name) in [(1f32, "string_up"), (-1., "string_low")] {
        // The halves end a hair apart, so that they are two.
        let mid = [mid[0], 0., up * 0.0002];
        let tip = [t[0], 0., up * t[2]];
        let from = add(tip, [-size(0.985)[0] * 0.9, 0., 0.]);
        let b = o.on(name, "String");
        let m = a.many(6, 4);
        b.bar(&line(from, mid, 6), &|_| r, m);
        // Served where the arrow's nock and the fingers go, and at its loop.
        let w = unit(sub(mid, from));
        let long = len(sub(mid, from));
        let c = o.on(name, if fine == 2 { "Wire" } else { "Thread" });
        c.bar(&[add(from, mul(w, long - 0.055)), mid], &|_| r * 1.55, m);
        c.bar(&[add(from, mul(w, 0.012)), add(from, mul(w, 0.060))], &|_| r * 1.5, m);
        // The loop round the horn.
        let q = size(0.985);
        let ring: Vec<V3> = (0..=14).map(|i| { let g = i as f32 / 14. * TAU; add(tip, [(q[0] + r * 0.6) * g.cos(), (q[1] + r * 0.6) * g.sin(), -up * 0.004 * (1. - g.cos())]) }).collect();
        o.on(name, "String").sweep(&ring, [0., 0., 1.], &|_| oval(r, r, 1., m), Kind::Soft(0), false);
        o.joint(name, if up > 0. { "limb_up_3" } else { "limb_low_3" }, tip);
    }
    // ---- the bones its limbs bend on
    let bone = |up: f32, k: f32| -> V3 { let p = l.pts[(k * 64.) as usize]; [p[0], 0., up * p[2]] };
    const B: [f32; 3] = [0.18, 0.42, 0.68];
    for (up, names) in [(1f32, ["limb_up_1", "limb_up_2", "limb_up_3"]), (-1., ["limb_low_1", "limb_low_2", "limb_low_3"])] { for i in 0..3 { o.joint(names[i], if i == 0 { ROOT } else { names[i - 1] }, bone(up, B[i])) } }
    o.bends.extend(["Wood", "Horn", "Thread", "Wire"]);
    // ---- drawn and let go
    if draw == 0. {
        let share = if horse || kind == "recurve" { [0.42f32, 0.36, 0.22] } else { [0.34, 0.36, 0.30] };
        // Where the tip goes when the three are turned by `m` degrees in all.
        let turned = |m: f32| -> (V3, f32) {
            let mut p = [bone(1., B[0]), bone(1., B[1]), bone(1., B[2]), tip];
            let mut sum = 0f32;
            for i in 0..3 { let (c, g) = (p[i], (m * share[i]).to_radians()); sum += m * share[i]; let (s, co) = g.sin_cos(); for q in p.iter_mut().skip(i + 1) { let d = sub(*q, c); *q = add(c, [d[0] * co - d[2] * s, 0., d[0] * s + d[2] * co]) } }
            (p[3], sum)
        };
        let pose = |d: f32| -> (f32, f32) {
            let x = reach(d);
            let (mut p, mut q) = (0f32, 120f32);
            for _ in 0..40 { let m = (p + q) / 2.; if len(sub(turned(m).0, [x, 0., 0.])) > rope { p = m } else { q = m } }
            let (t, sum) = turned((p + q) / 2.);
            let way = sub([x, 0., 0.], t);
            // From hanging straight down to the nock, about the axis across; the limb has turned it already.
            (sum, way[0].atan2(-way[2]).to_degrees() - sum)
        };
        let key = |list: &mut Vec<super::Turn>, t: f64, d: f32, shake: f32| {
            let (m, s) = if d > 0. { pose(d) } else { (shake, -shake) };
            for (up, names, string) in [(1f32, ["limb_up_1", "limb_up_2", "limb_up_3"], "string_up"), (-1., ["limb_low_1", "limb_low_2", "limb_low_3"], "string_low")] {
                for i in 0..3 { list.push((t, names[i], [0., -up * m * share[i], 0.])) }
                list.push((t, string, [0., -up * s, 0.]));
            }
        };
        let (mut a1, mut a2) = (Vec::new(), Vec::new());
        // An arrow goes with the string, always over its rest, and flies from it.
        let (mut s1, mut s2): (Vec<super::Turn>, Vec<super::Turn>) = Default::default();
        if a.w("arrow") != "none" {
            let (up, over) = (0.028f32, (size(0.05)[1] + 0.006) * 0.9);
            let lie = |x: f32| [0., up.atan2(-x).to_degrees(), over.atan2(-x).to_degrees()];
            let lies = |x: f32| -> V3 { let (p, q) = (lie(x), lie(nock)); [0., q[1] - p[1], p[2] - q[2]] };
            for i in 0..=8 { let k = i as f32 / 8.; let x = reach(ease(k)); s1.push((0.8 * k as f64, "arrow", [x - nock, 0., 0.])); a1.push((0.8 * k as f64, "arrow", lies(x))) }
            for (t, d) in [(0f64, 1f32), (0.03, 0.45), (0.06, 0.)] { let x = reach(d); s2.push((t, "arrow", [x - nock, 0., 0.])); a2.push((t, "arrow", lies(x))) }
            s2.push((0.30, "arrow", [9., 0., 0.]));
        }
        for i in 0..=8 { let k = i as f32 / 8.; key(&mut a1, 0.8 * k as f64, ease(k), 0.) }
        for (t, d, s) in [(0., 1., 0.), (0.03, 0.45, 0.), (0.06, 0., -2.2), (0.10, 0., 1.4), (0.15, 0., -0.8), (0.21, 0., 0.4), (0.30, 0., 0.)] { key(&mut a2, t, d, s) }
        o.motions.push(super::Motion { name: "Draw", seconds: 0.8, turns: a1, slides: s1 });
        o.motions.push(super::Motion { name: "Loose", seconds: 0.3, turns: a2, slides: s2 });
    }
    // ---- an arrow on it
    let y = size(0.05)[1] + 0.006;
    let which = a.w("arrow");
    if which != "none" {
        let long = 0.76f32.max(nock.abs() + 0.10);
        let rise = 0.0f32;
        let aim = unit([0. - nock, y * 0.9, 0.028 + rise]);
        let (up, side) = ([0f32, 1., 0.], relay_mesh::math::cross([0., 1., 0.], aim));
        let _ = up;
        let side = unit(side);
        let fore = relay_mesh::math::cross(aim, side);
        arrow(a, o, "arrow", which, long, 0.0043, 0.0135, &|p| add([nock, 0., 0.], add(mul(side, p[0]), add(mul(fore, p[1]), mul(aim, p[2])))));
        o.joint("arrow", ROOT, [nock, 0., 0.]);
    }
    o.point("grip_l", ROOT, [mid_x(&l, 0.), 0., 0.], [0.; 3]);
    o.point("nock", "string_up", [nock, 0., 0.], [0., 90., 0.]);
    o.point("rest", ROOT, [size(0.05)[0] * 0.4, y, 0.028], [0., 90., 0.]);
}

fn mid_x(l: &Limb, k: f32) -> f32 { l.pts[(k * 64.) as usize][0] }

fn crossbow(a: &Arm, o: &mut Make) {
    let (long, span, cocked, kind, fine) = (a.n("long"), a.n("span") / 2., a.n("cocked"), a.kind.as_str(), a.fine());
    let hand = kind == "hand";
    let k = if hand { 0.72f32 } else if kind == "heavy" { 1.12 } else { 1. };
    // The trigger hand is the origin; the tiller runs from the butt at -x to the prod at +x, its top at z = t.
    let front = if hand { long * 0.70 } else { long * 0.58 };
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
        let lock = 0.012 * k * (1. - ((x - 0.045) / 0.10).powi(2)).max(0.);
        // Slim where the hand goes round it, behind the lock.
        let wrist = if hand { 0. } else { 0.013 * k * (1. - ((x + 0.035) / 0.075).powi(2)).max(0.) };
        0.036 * k + stock + lock - wrist - 0.008 * k * ease((x - 0.14) / 0.1)
    };
    let high = |x: f32| -> f32 { let q = (x - back) / long; if hand { t } else { t - 0.022 * k * (1. - ease((q - 0.05) / 0.28)) } };
    let half = |x: f32| -> f32 { let q = (x - back) / long; 0.0185 * k * (1. - 0.10 * (PI * q).sin()) };
    let xs = steps(back, front, a.many(34, 10));
    let pts: Vec<V3> = xs.iter().map(|x| [*x, 0., (high(*x) + high(*x) - low(*x)) / 2.]).collect();
    let w = o.of("Wood");
    w.held = 0.4;
    let far: Vec<f32> = std::iter::once(0.).chain(pts.windows(2).scan(0f32, |s, w| { *s += len(sub(w[1], w[0])); Some(*s) })).collect();
    let whole = far[far.len() - 1];
    let find = |q: f32| -> f32 { let i = far.partition_point(|f| *f < q * whole).clamp(1, far.len() - 1); xs[i - 1] + (xs[i] - xs[i - 1]) * ((q * whole - far[i - 1]) / (far[i] - far[i - 1]).max(1e-9)).clamp(0., 1.) };
    w.sweep(&pts, y, &|q| { let x = find(q); let (h, v) = (half(x), low(x) / 2.); let c = 0.006 * k; let r = c * 1.9; vec![[h, -v + r], [h, v - c], [h - c, v], [-h + c, v], [-h, v - c], [-h, -v + r], [-h + r * 0.3, -v + r * 0.3], [-h + r, -v], [h - r, -v], [h - r * 0.3, -v + r * 0.3]] }, Kind::Angle, true);
    // The groove a bolt lies in, inlaid along the top.
    let nut = 0.050 * k;
    let g = o.of(if fine == 0 { "Horn" } else { "Brass" });
    for s in [-1f32, 1.] { g.sweep(&line([nut + 0.022 * k, s * 0.0078 * k, t - 0.0005], [front - 0.004, s * 0.0078 * k, t - 0.0005], 6), y, &|_| boxed(0.0030 * k, 0.0022, 0.0009), Kind::Angle, true) }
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
    let need = nut + 0.004 * k;
    let full = { let (mut p, mut q) = (0f32, 1.6f32); for _ in 0..40 { let m = (p + q) / 2.; if drawn(m).1 > need { p = m } else { q = m } } (p + q) / 2. };
    let c = full * cocked;
    let (tip, nx) = drawn(c);
    let sz = |u: f32| -> V2 { let q = u.abs(); if steel { [0.0052 * k * (1. - 0.35 * q), 0.0165 * k * (1. - 0.42 * q)] } else { [0.0125 * k * (1. - 0.48 * q), 0.0175 * k * (1. - 0.42 * q)] } };
    for (s, name) in [(-1f32, "limb_r"), (1., "limb_l")] {
        let l: Vec<V3> = steps(0.001, 1., a.many(22, 8)).iter().map(|u| bend(c, s * u)).collect();
        o.on(name, if steel { "Steel" } else { "Wood" }).sweep(&l, [1., 0., 0.], &|u| { let [x, z] = sz(u); if steel { boxed(x, z, x * 0.5) } else { oval(x, z, 0.8, a.many(14, 8)) } }, if steel { Kind::Angle } else { Kind::Soft(0) }, true);
        // Nocks that hold the string.
        let e = bend(c, s * 0.965);
        let q = sz(0.965);
        for d in [-1f32, 1.] { let p = bend(c, s * (0.965 + 0.016 * d)); let w = unit(sub(bend(c, s * (0.965 + 0.016 * d + 0.004)), p)); o.on(name, if steel { "Steel" } else { "Horn" }).sweep(&[sub(p, mul(w, 0.0028)), add(p, mul(w, 0.0028))], [1., 0., 0.], &|_| boxed(q[0] + 0.0024, q[1] + 0.0020, 0.0016), Kind::Angle, true) }
        o.joint(name, ROOT, [px, s * 0.018 * k, pz]);
        // ---- half the string each
        let string = if s < 0. { "string_r" } else { "string_l" };
        let end = [nx, s * 0.0002, t + 0.0012];
        let from = [e[0], e[1], e[2]];
        let r = 0.0030 * k;
        let b = o.on(string, "String");
        b.bar(&line(from, end, 8), &|_| r, a.many(8, 5));
        let ring: Vec<V3> = (0..=14).map(|i| { let g = i as f32 / 14. * TAU; add(e, [(q[0] + r * 0.8) * g.cos(), 0., (q[1] + r * 0.8) * g.sin()]) }).collect();
        b.sweep(&ring, y, &|_| oval(r, r, 1., 6), Kind::Soft(0), false);
        let w = unit(sub(end, from));
        let l = len(sub(end, from));
        o.on(string, "Thread").bar(&[add(from, mul(w, l - 0.060 * k)), end], &|_| r * 1.3, a.many(8, 5));
        o.joint(string, name, e);
    }
    // Cords that bind it to the wood, crosswise and round.
    let q = sz(0.);
    let bind = o.of(if fine == 2 { "Wire" } else { "Thread" });
    for s in [-1f32, 1.] { for i in 0..5 {
        let y0 = s * (0.0055 + 0.0040 * i as f32) * k;
        let ring: Vec<V3> = (0..=16).map(|j| { let g = j as f32 / 16. * TAU; let sq = |v: f32, r: f32| v.signum() * v.abs().powf(0.6) * r; [px + 0.014 * k - 0.008 * k + sq(g.cos(), q[0] + 0.018 * k), y0, pz + sq(g.sin(), q[1] + 0.0035 * k)] }).collect();
        bind.sweep(&ring, y, &|_| oval(0.0021 * k, 0.0021 * k, 1., 6), Kind::Soft(0), false);
    } }
    // ---- a stirrup for the foot
    if !hand {
        let r = 0.052 * k;
        let l: Vec<V3> = steps(0., 1., a.many(30, 12)).iter().map(|u| { let g = (u - 0.5) * PI * 1.62; let sx = 0.010 + r * 0.92 + r * 0.92 * g.cos(); let sy = r * 0.92 * g.sin(); [front + sx - 0.012, sy, pz - 0.004] }).collect();
        o.of("Iron").sweep(&l, [0., 0., 1.], &|u| { let e = 1. + 0.5 * (1. - (2. * u - 1.).abs()).powi(2); oval(0.0058 * k * e, 0.0038 * k, 0.9, a.many(12, 6)) }, Kind::Soft(0), true);
        for s in [-1f32, 1.] { let p = l[if s < 0. { 0 } else { l.len() - 1 }]; o.of("Iron").sweep(&[p, [front - 0.004, s * 0.012 * k, pz - 0.004]], [0., 0., 1.], &|_| oval(0.0054 * k, 0.0040 * k, 1., 8), Kind::Soft(0), true) }
    }
    // ---- the lock: a nut of horn that turns, and a long trigger under it
    let nr = 0.0165 * k;
    let nz = t - nr * 0.42;
    let turn = if cocked > 0.5 { 0f32 } else { -78. };
    let (ns, nc) = turn.to_radians().sin_cos();
    let spin = |p: V3| -> V3 { [nut + p[0] * nc + p[2] * ns, p[1], nz - p[0] * ns + p[2] * nc] };
    let mut b = Body::default();
    // Round, with a notch for the string cut across its top.
    let prof: Vec<V2> = (0..=22).map(|i| { let g = (112. + 316. * i as f32 / 22.).to_radians(); [nr * g.cos(), nr * g.sin()] }).chain([[nr * 0.36, nr * 0.36], [-nr * 0.20, nr * 0.36]]).collect();
    b.sweep(&[[0., -half(nut) * 0.52, 0.], [0., half(nut) * 0.52, 0.]], [1., 0., 0.], &|_| prof.iter().map(|p| [p[0], -p[1]]).collect(), Kind::Angle, true);
    o.on("nut", "Horn").put(&b, false, &spin);
    o.joint("nut", ROOT, [nut, 0., nz]);
    for s in [-1f32, 1.] {
        // A plate each side for its pin.
        let h = half(nut);
        let at = |u: f32, v: f32| -> V2 { let x = mix(nut - 0.034 * k, nut + 0.040 * k, u); let w = 0.0115 * k * (1. - 0.45 * (2. * u - 1.).abs().powf(3.)); [x, nz - 0.004 * k + (v - 0.5) * 2. * w] };
        Plate { at: &at, half: &|_, _| 0.0014, us: steps(0., 1., 12), vs: steps(0., 1., 2), sides: [Some(Side::eased(0.0006)), Some(Side::eased(0.0006)), Some(Side::eased(0.0006)), Some(Side::eased(0.0006))], room: (fine == 2).then_some([0.04, 0.96]), kin: 0 }.draw(o.of(if fine == 0 { "Iron" } else { "Steel" }), &|p| [p[0], p[1] + s * (h + 0.0004), p[2]]);
        for (dx, r) in [(0f32, 0.0046f32), (-0.024, 0.0026), (0.029, 0.0026)] { o.of(trim).dome([nut + dx * k, s * (h + 0.0016), nz - 0.004 * k], [0., s, 0.], r * k, r * 0.55 * k, a.many(12, 6)) }
    }
    let (tx, tz) = (0.030 * k, t - low(0.03) + 0.004);
    let pull = if hand { 0.050f32 } else { 0.150 };
    let l: Vec<V3> = if hand || kind == "hunting" { crate::forge::loft::curve(&[[tx, 0., tz + 0.012], [tx - 0.002, 0., tz - 0.008], [tx + 0.004, 0., tz - 0.022], [tx + 0.012, 0., tz - 0.036]], 5) } else { crate::forge::loft::curve(&[[tx + 0.01, 0., tz + 0.010], [tx + 0.002, 0., tz - 0.010], [tx - pull * 0.35, 0., tz - 0.030], [tx - pull * 0.75, 0., tz - 0.034], [tx - pull, 0., tz - 0.044]], 5) };
    o.on("trigger", "Iron").sweep(&l, y, &|u| { let e = 1. - 0.3 * u; oval(0.0044 * k * (1. + 0.5 * u), 0.0036 * k * e, 0.8, a.many(10, 6)) }, Kind::Soft(0), true);
    o.joint("trigger", ROOT, [tx, 0., tz + 0.006]);
    if hand || kind == "hunting" {
        // A guard round it.
        let q = 0.052 * if hand { 0.8 } else { 1. };
        let l: Vec<V3> = steps(0., 1., 18).iter().map(|u| { let g = PI * u; [tx + 0.006 + q * 0.72 * g.cos(), 0., tz + 0.004 - q * 0.86 * g.sin().max(0.).powf(0.7)] }).collect();
        o.of(trim).sweep(&l, y, &|u| { let e = 1. + 0.35 * (PI * u).sin(); boxed(0.0058 * k * e, 0.0015, 0.0007) }, Kind::Angle, true);
    }
    if hand {
        // A grip like a pistol's, under and behind the lock.
        let l = crate::forge::loft::curve(&[[-0.014, 0., 0.004], [-0.022, 0., -0.026], [-0.036, 0., -0.058], [-0.052, 0., -0.088]], 6);
        let g = o.of("Wood");
        g.held = 0.8;
        g.sweep(&l, y, &|u| oval(0.0135 * (1. + 0.12 * (PI * u).sin()), 0.0180 * (1. + 0.16 * u.powi(3)), 0.85, a.many(20, 8)), Kind::Soft(0), true);
        let e = l[l.len() - 1];
        o.of(trim).turned(e, [-0.5, 0., -0.86], y, &[[0.0150, -0.003], [0.0162, 0.], [0.0158, 0.004], [0.0110, 0.0068], [0., 0.0075]], n, 1.28, Kind::Angle);
    } else {
        // Its butt, shod.
        let x = back;
        let (h, zz) = (half(x), (high(x) + high(x) - low(x)) / 2.);
        let v = low(x) / 2.;
        o.of(trim).sweep(&[[x - 0.004, 0., zz], [x - 0.003, 0., zz], [x + 0.010, 0., zz], [x + 0.011, 0., zz]], y, &|u| { let e = if u < 0.05 || u > 0.95 { 0.0002 } else { 0.0018 }; boxed(h + e, v + e, 0.0065 * k) }, Kind::Angle, true);
    }
    if fine > 0 {
        for x in if hand { vec![front * 0.62] } else { vec![0.115 * k, front * 0.72, back + long * 0.20] } {
            let (h, v, z) = (half(x), low(x) / 2., (high(x) + high(x) - low(x)) / 2.);
            let e = 0.0014;
            // Round the sides and under, not over the groove.
            let l: Vec<V3> = [[-h - e, v * 0.72], [-h - e, 0.], [-h - e, -v + 0.010], [-h + 0.009, -v - e], [0., -v - e], [h - 0.009, -v - e], [h + e, -v + 0.010], [h + e, 0.], [h + e, v * 0.72]].iter().map(|[p, q]| [x, *p, z + q]).collect();
            o.of("Brass").sweep(&l, [1., 0., 0.], &|_| boxed(0.0055 * k, 0.0012, 0.0005), Kind::Angle, true);
            if fine == 2 { for s in [-1f32, 1.] { o.of("Gem").gem([x, s * (h + e + 0.0006), z + v * 0.18], [0., s, 0.], [0.0044 * k; 2], 0.0030, true) } }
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
        for (when, how) in [(0f64, 0f32), (0.05, 0.), (0.09, 1.), (0.12, 0.93), (0.16, 1.03), (0.22, 1.), (0.40, 1.)] {
            for (s, name, string) in [(-1f32, "limb_r", "string_r"), (1., "limb_l", "string_l")] {
                let b = base(s);
                let a0 = ang([tip[0], s * tip[1], 0.], b);
                let a1 = ang([t1[0], s * t1[1], 0.], b);
                let d = (a1 - a0) * how;
                turns.push((when, name, [0., 0., d]));
                // From pointing at the nut to pointing across.
                let s0 = ang([nx, 0., 0.], [tip[0], s * tip[1], 0.]);
                let want = -90. * s;
                let mut e = want - s0; if e > 180. { e -= 360. } else if e < -180. { e += 360. }
                turns.push((when, string, [0., 0., e * how - d]));
            }
        }
        turns.extend([(0., "trigger", [0.; 3]), (0.05, "trigger", [0., -14., 0.]), (0.20, "trigger", [0., -14., 0.]), (0.40, "trigger", [0.; 3])]);
        turns.extend([(0., "nut", [0.; 3]), (0.05, "nut", [0.; 3]), (0.08, "nut", [0., 78., 0.]), (0.40, "nut", [0., 78., 0.])]);
        o.motions.push(super::Motion { name: "Shoot", seconds: 0.4, turns, slides: if a.w("bolt") == "none" { Vec::new() } else { vec![(0., "bolt", [0.; 3]), (0.05, "bolt", [0.; 3]), (0.40, "bolt", [11., 0., 0.])] } });
        if kind == "heavy" { o.motions.push(super::Motion { name: "Wind", seconds: 2., turns: (0..=8).map(|i| (i as f64 * 0.25, "windlass", [0., 90. * i as f32, 0.])).collect(), slides: Vec::new() }) }
    }
    if a.w("bolt") != "none" {
        let from = if cocked > 0.5 { nut + nr * 0.6 } else { nut + 0.03 };
        let long = (front - from + 0.055 * k).max(0.12);
        arrow(a, o, "bolt", "bolt", long, 0.0055 * k.min(1.05), 0.0120 * k, &|p| [from + p[2], p[0], t + 0.0062 * k + p[1]]);
        o.joint("bolt", ROOT, [from, 0., t + 0.0062 * k]);
    }
    o.point("grip_r", ROOT, if hand { [-0.040, 0., -0.064] } else { [-0.030, 0., t - low(-0.03) * 0.55] }, if hand { [0., 28., 0.] } else { [0., 90., 0.] });
    if !hand { o.point("grip_l", ROOT, [front * 0.60, 0., t - low(front * 0.6) * 0.6], [0., 90., 0.]) }
    o.point("nock", "string_r", [nx, 0., t + 0.0012], [0., 90., 0.]);
    o.point("muzzle", ROOT, [front, 0., t + 0.0062 * k], [0., 90., 0.]);
}
