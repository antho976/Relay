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
        Sort { name: "longbow", also: &["english", "war"], nums: &[1.82, 0.175, 0.032, 0.], words: &["none", "leather"] },
        Sort { name: "flatbow", also: &["hunting"], nums: &[1.55, 0.175, 0.062, 0.], words: &["none", "leather"] },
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
    make: |a, o| { arrow(a, o, ROOT, &a.kind, a.n("long"), a.n("thick") / 2., a.n("vane"), &|p| [p[0], p[1], p[2]]); o.point("nock", ROOT, [0.; 3], [0.; 3]); o.point("tip", ROOT, [0., 0., a.n("long")], [0.; 3]); },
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
    b.turned([0.; 3], up, x, &[[r * 0.9, if bolt { 0.002 } else { 0.011 }], [r, 0.014], [r * 1.02, end * 0.5], [r * 0.96, end - 0.002]], n, 1., Kind::Soft(0));
    o.on(on, "Wood").put(&b, false, to);
    let mut b = Body::default();
    let tail = if fine == 0 && !bolt { "Wood" } else { "Horn" };
    if bolt {
        // Flat behind, for a string that shoves it.
        b.turned([0.; 3], up, x, &[[r * 0.94, 0.], [r * 1.06, 0.0012], [r * 1.06, 0.006], [r * 0.98, 0.0075]], n, 1., Kind::Angle);
    } else {
        // One piece with a slot for the string: a sleeve, and what is left of it on both sides of that.
        b.turned([0.; 3], up, x, &[[r * 1.05, 0.0035], [r * 1.08, 0.009], [r * 0.99, 0.0165]], n, 1., Kind::Soft(0));
        for s in [-1f32, 1.] {
            let half = |k: f32| -> Vec<V2> { let q = r * mix(1.05, 0.96, k); let gap = 0.0016f32; let a0 = (gap / q).asin(); (0..=8).map(|i| { let g = a0 + (PI - 2. * a0) * i as f32 / 8.; [q * g.cos(), s * q * g.sin()] }).collect() };
            b.sweep(&[[0., 0., 0.0038], [0., 0., 0.], [0., 0., -0.0036], [0., 0., -0.0048]], x, &|k| half(if k > 0.95 { 3. } else { k }), Kind::Angle, true);
        }
    }
    o.on(on, tail).put(&b, false, to);
    // ---- its feathers, bound on before and behind
    if vane > 0.0005 {
        let (lo, l) = if bolt { (0.030, 0.095) } else { (0.032, if fine == 0 { 0.105 } else { 0.135 }) };
        let mut f = Body::default();
        let vanes = if bolt { 2 } else { 3 };
        let mut quills = Body::default();
        for v in 0..vanes {
            let turn = v as f32 * TAU / vanes as f32 + if bolt { 0. } else { PI / 2. };
            let m = a.many(26, 8);
            // A few barbs have parted at the edge, not at the same place on each.
            let torn = |k: f32| -> f32 { [(0.31f32, 0.34f32), (0.58, 0.22), (0.80, 0.42)].iter().enumerate().map(|(i, (at, deep))| { let at = at + 0.05 * ((v * 3 + i * 2) % 5) as f32 / 5.; deep * (1. - ((k - at) / 0.024).abs()).max(0.) }).fold(0., f32::max) };
            let edge = |k: f32| -> f32 { vane * if bolt { (ease(k / 0.10) * (1. - 0.55 * k) * (1. - ease((k - 0.90) / 0.10))).max(0.03) } else { (ease(k / 0.10) * (1. - k).max(0.).powf(0.62) * 1.08).max(0.02) } * (1. - torn(k)) };
            // It goes a little round the shaft, which is what turns an arrow in its flight.
            let ways = |k: f32| -> (V3, V3) { let (s, c) = (turn + if bolt { 0. } else { 0.16 * (k - 0.5) }).sin_cos(); ([c, s, 0.], [-s, c, 0.]) };
            for side in [-1f32, 1.] {
                let rows: Vec<Vec<V3>> = (0..=m).map(|i| { let k = i as f32 / m as f32; let (out, flat) = ways(k); [0f32, 0.35, 0.7, 1.].iter().map(|h| {
                    // A vane bows a little, and its barbs lean to the tail.
                    let t = side * 0.00040 * (1. - 0.75 * h) + 0.0016 * h * h * if bolt { 0. } else { 1. };
                    let z = lo + l * k - 0.007 * h * if k > 0.05 { 1. } else { 0.4 };
                    add(add(mul(out, r * 0.92 + edge(k) * h), mul(flat, t)), [0., 0., z.max(lo - 0.004)])
                }).collect() }).collect();
                let flat = ways(0.5).1;
                f.patch(&rows, false, Kind::Soft(0), Lay::Flat(ways(0.5).0, up), &|_| mul(flat, side));
            }
            // The quill it grows from.
            let q: Vec<V3> = steps(-0.05, 1.03, 8).iter().map(|k| add(mul(ways(*k).0, r * 0.97), [0., 0., lo + l * k])).collect();
            quills.bar(&q, &|k| 0.0010 * (1. - 0.45 * k), 6);
        }
        o.on(on, "Horn").put(&quills, false, to);
        o.on(on, "Feather").put(&f, false, to);
        let from = to([0.; 3]);
        o.lies.push(("Feather", from, unit(sub(to(up), from))));
        let mut t = Body::default();
        for z in [lo - 0.007, lo + l - 0.004] { let k = if fine == 0 { 3 } else { 5 }; for i in 0..k { t.turned([0., 0., z + 0.00165 * i as f32], up, x, &[[r * 0.98, 0.], [r + 0.0008, 0.0008], [r * 0.98, 0.0016]], n, 1., Kind::Soft(0)) } }
        o.on(on, if fine == 2 { "Wire" } else { "Thread" }).put(&t, false, to);
        // Its owner's bands, painted before the feathers.
        if fine > 0 {
            let mut c = Body::default();
            for (z, w) in [(0.016f32, 0.010f32), (0.029, 0.003), (0.035, 0.003)] { c.turned([0., 0., lo + l + z], up, x, &[[r * 0.99, 0.], [r * 1.03, 0.0003], [r * 1.03, w - 0.0003], [r * 0.99, w]], n, 1., Kind::Angle) }
            o.on(on, "Thread").put(&c, false, to);
        }
    }
    // ---- its head on a socket
    let mut m = Body::default();
    let sock = if bolt { 0.024 } else { 0.022 };
    let z0 = end - 0.004;
    m.turned([0., 0., z0], up, x, &[[r * 0.90, 0.], [r * 1.18, 0.0004], [r * 1.24, 0.0014], [r * 1.18, 0.0030], [r * 1.12, 0.007], [r * 0.80, sock], [r * 0.62, sock + 0.004]], n, 1., Kind::Angle);
    let from = z0 + sock;
    let l = long - from;
    let mid = |u: f32| -> V2 { [0., from + l * u] };
    let id = |p: V3| p;
    let us = along(a.many(14, 6));
    let mut plain = |w: f32, t: f32, at: f32, ground: f32, hollow: f32| { let side = |u: f32| w * if u < at { mix(0.30, 1., ease(u / at)) } else { (1. - ((u - at) / (1. - at)).powf(1.35)).max(0.) }; Leaf { mid: &mid, left: &side, right: &side, thick: &|u| mix(t, 0.0008, u.powf(1.5)), level: true, ground, hollow, back: None, us: us.clone(), room: None, leaf: 0., kin: 0 }.draw(&mut m, 3, &id) };
    match kind {
        // Round where it meets its socket, square from there on.
        "bodkin" | "bolt" => { let w = r * if bolt { 1.22 } else { 1.02 }; m.sweep(&line([0., 0., from - 0.004], [0., 0., long], 14), x, &|k| {
            let q = if k < 0.26 { mix(0.70 * r, w, ease(k / 0.26)) } else { w * (1. - ((k - 0.26) / 0.74).powf(1.35)).max(0.01) };
            let sq = 1. + ease((k - 0.04) / 0.16);
            (0..16).map(|i| { let (s, c) = (i as f32 / 16. * TAU).sin_cos(); [q * c.signum() * c.abs().powf(sq), q * s.signum() * s.abs().powf(sq)] }).collect()
        }, Kind::Angle, true) }
        "broadhead" => plain(0.0150, 0.0032, 0.16, 0.0042, 0.9),
        "barbed" => {
            super::pole::barbed(&mut m, 0., [from + 0.010, long], 0.0150, 0.017, 0.0030, a.many(14, 6));
            m.sweep(&line([0., 0., from - 0.002], [0., 0., from + l * 0.72], 8), x, &|k| oval(r * mix(0.74, 0.30, k), r * mix(0.76, 0.34, k), 1., 10), Kind::Soft(0), true);
        }
        "blunt" => m.turned([0., 0., from - 0.006], up, x, &[[r * 0.86, 0.], [r * 0.98, 0.003], [r * 1.35, 0.007], [r * 1.80, 0.011], [r * 2.04, 0.0145], [r * 2.10, l * 0.5 + 0.006], [r * 2.08, l + 0.0010], [r * 1.98, l + 0.0034], [r * 1.78, l + 0.0050], [r * 1.50, l + 0.0056], [r * 1.20, l + 0.0050], [r * 0.70, l + 0.0040], [0., l + 0.0036]], n.max(20), 1., Kind::Soft(0)),
        _ => {
            // Rags soaked in pitch behind a long point.
            m.sweep(&line([0., 0., from], [0., 0., long], 6), x, &|k| { let q = r * 0.86 * (1. - k.powf(1.4)).max(0.01); vec![[q, 0.], [0., q], [-q, 0.], [0., -q]] }, Kind::Hard, true);
            let mut c = Body::default();
            let (lo, hi) = (from - 0.022, from + 0.028);
            let mid = |_: f32| [0f32, 0.];
            let half = |z: f32| { let k = ((z - lo) / (hi - lo)).clamp(0., 1.); let q = r * 0.78 + 0.0066 * (PI * k).sin().max(0.).powf(0.40); [q, q] };
            let s = Stem { mid: &mid, half: &half, round: 1. };
            s.draw(&mut c, &steps(lo, hi, 18), n.max(16), &|_, _| 0.0010);
            s.wound(&mut c, [lo + 0.002, hi - 0.004], 0.0095, a.many(18, 8), &[[0., 0.0002], [0.06, 0.0018], [0.5, 0.0015], [1.0, 0.0012], [1.08, 0.0002]], (0.4, 1.));
            s.wound(&mut c, [lo + 0.001, hi + 0.002], 0.0145, a.many(18, 8), &[[0., 0.0010], [0.06, 0.0028], [0.4, 0.0026], [0.62, 0.0020], [0.68, 0.0004]], (2.0, -1.));
            o.on(on, "Cloth").put(&c, false, to);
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
            let cuts: Vec<f32> = if a > 0.03 { steps(a, b.max(a + 0.004), 2) } else { steps(0., b, 5).split_off(1) };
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

/// The pieces of each half of a string, from its tip.
const STRINGS: [[&str; 6]; 2] = [["string_up_1", "string_up_2", "string_up_3", "string_up_4", "string_up_5", "string_up"], ["string_low_1", "string_low_2", "string_low_3", "string_low_4", "string_low_5", "string_low"]];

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
        "flatbow" => { let grip = 1. - ease(k / 0.17); [mix(0.0072 * (1. - 0.35 * k), 0.0175, grip), mix(wide * (1. - 0.74 * ease((k - 0.40) / 0.60)), 0.0135, grip)] }
        "recurve" => { let grip = 1. - ease(k / 0.17); [mix(0.0088 * (1. - 0.35 * k), 0.0190, grip), mix(wide * (1. - 0.50 * ease((k - 0.35) / 0.55)), 0.0138, grip)] }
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
    let belly_at = |k: f32| -> f32 { size(k)[0] + if k > if horse { 0.90 } else { 0.945 } { 0.0012 } else { 0.0004 } };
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
    let horn = if horse { 0.90f32 } else { 0.945 };
    // Under its horn the wood is cut to a cone.
    let section = |t: f32| { let k = share(t); let c = 1. - 0.86 * ((k - horn - 0.006) / (0.988 - horn)).clamp(0., 1.); stave_section(kind, size(k).map(|x| x * c), sides, k) };
    let m = o.of(mat);
    m.sweep(&pts, [1., 0., 0.], &section, Kind::Soft(0), true);
    // ---- horn: nocks, or on a composite its belly and ears
    let along_limb = |s: f32, from: f32, to: f32, n: usize| -> (Vec<V3>, Vec<f32>) { let ks = steps(from, to, n); (ks.iter().map(|k| { let i = k * 64.; let j = (i as usize).min(63); let p = relay_mesh::math::lerp(l.pts[j], l.pts[j + 1], i - j as f32); [p[0], p[1], s * p[2]] }).collect(), ks) };
    for s in [-1f32, 1.] {
        let from = horn;
        let (p, ks) = along_limb(s, from, 1.0, a.many(20, 6));
        let grow = |k: f32| -> V2 { let i = (k * (ks.len() - 1) as f32).round() as usize; let q = size(ks[i.min(ks.len() - 1)]); let e = mix(0.0005, 0.0013, ease(k * 6.)); let end = horn_end(k); [(q[0] + e) * end, (q[1] + e) * end] };
        // The groove its string lies in.
        let at = 0.985f32;
        let groove = |k: f32| -> f32 { let q = mix(from, 1., k); 0.0016 * (1. - ((q - at) / 0.006).abs()).max(0.) };
        o.of("Horn").sweep(&p, [1., 0., 0.], &|k| { let [x, y] = grow(k); let g = groove(k); let q = mix(from, 1., k); let round = ease(k * 2.4); let few = [(x - g).max(0.0008), (y - g).max(0.0008)]; stave_section(kind, few, a.many(16, 8), q).iter().zip(oval(few[0], few[1], 1., a.many(16, 8))).map(|(s, o)| super::body::mix2(*s, o, round)).collect() }, Kind::Soft(0), true);
    }
    // ---- what the hand holds
    let mid = |z: f32| -> V2 { let i = (z.abs() / half * 64.).min(63.); let j = i as usize; let p = relay_mesh::math::lerp(l.pts[j], l.pts[j + 1], i - j as f32); [p[0] + if kind == "longbow" { -0.0025 } else { 0. }, 0.] };
    let around = |z: f32| -> V2 { let [x, y] = size(z.abs() / half); [x + 0.0008, y + 0.0008] };
    let s = Stem { mid: &mid, half: &around, round: 0.95 };
    if a.w("wrap") != "none" { let g = o.of("Grip"); g.held = 0.8; s.collar(g, -grip - drop, &[[-0.0004, 0.], [0.0006, 0.001], [0.0006, grip * 2. - 0.001], [-0.0004, grip * 2.]], a.many(24, 10), Kind::Soft(3)); s.grip(g, [-grip - drop, grip - drop], a.w("wrap"), a.d()) }
    if fine == 0 { for z in [-grip - drop, grip - drop] { let t = o.of("Thread"); for k in 0..5 { s.bead(t, z + (k as f32 - 2.) * 0.0021, 0.0012, a.many(18, 8)) } } } else { for z in [-grip - drop - 0.003, grip - drop + 0.003] { band(o.of("Brass"), &s, z, a, fine) } }
    // Bindings of thread up the limbs.
    let places: &[f32] = if horse { &[0.24, 0.66, 0.74] } else if fine == 0 { &[] } else { &[0.22, 0.52, 0.80] };
    for k in places { for up in [-1f32, 1.] {
        let (p, ks) = along_limb(up, k - 0.012, k + 0.012, 8);
        // Turns side by side, as square as the limb, with an end that stands off it.
        o.of(if fine == 2 { "Wire" } else { "Thread" }).sweep(&p, [1., 0., 0.], &|t| { let i = ((t * 8.).round() as usize).min(8); let e = if i == 0 || i == 8 { 0.0007 } else if i % 2 == 1 { 0.0014 } else { 0.0010 }; stave_section(kind, size(ks[i]), sides, ks[i]).iter().map(|q| { let l = q[0].hypot(q[1]).max(1e-6); [q[0] * (1. + e / l), q[1] * (1. + e / l)] }).collect() }, Kind::Angle, true);
    } }
    if fine == 2 {
        // A rest for the arrow, and a stone over and under the hand.
        for q in [-1f32, 1.] { for z in [-grip - drop - 0.032, nz + 0.026] { let p = s.at(z, q * PI / 2., 0.); o.of("Brass").turned(p, [0., q, 0.], [0., 0., 1.], &[[0.0068, -0.002], [0.0068, 0.0008], [0.0052, 0.0018]], a.many(20, 8), 1., Kind::Soft(0)); o.of("Gem").gem(add(p, [0., q * 0.0006, 0.]), [0., q, 0.], [0.0050; 2], 0.0034, true) } }
    }
    // ---- its string, in halves that each hang from a tip and lie on the limb where that is in the way
    let now = line_of(&l);
    let lies: [Vec<V2>; 2] = [0, 1].map(|h| ropes[h].on(&taut(&now, [nock, ends[h]])).0);
    for (h, up) in [1f32, -1.].into_iter().enumerate() {
        let at: Vec<V3> = lies[h].iter().map(|p| [p[0], 0., up * p[1]]).collect();
        let last = at.len() - 1;
        let m = a.many(6, 4);
        let wound: &'static str = if fine == 2 { "Wire" } else { "Thread" };
        for i in 0..last {
            let name = STRINGS[h][5 - (last - 1 - i)];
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
                // The loop round the horn.
                // In its groove, from the belly where the string leaves it, up round the back.
                let q = size(0.985);
                let k = horn_end(if horse { 0.85 } else { 0.73 });
                let (a0, b0) = (l.pts[l.tip - 1], l.pts[l.tip + 1]);
                let w = unit(sub(b0, a0));
                let ring: Vec<V3> = (0..=20).map(|i| {
                    let g = i as f32 / 20. * TAU;
                    let (x, y, z) = (-(q[0] + 0.0013) * k * g.cos(), (q[1] + 0.0013) * k * g.sin(), 0.0045 * (1. - g.cos()) / 2.);
                    let p = add(tip, add(mul([w[2], 0., -w[0]], x), mul(w, z)));
                    // It begins where the string does.
                    let on = lies[h][0];
                    let near = ((1. + g.cos()) / 2.).powi(6);
                    [mix(p[0], on[0], near), y, up * mix(p[2], on[1], near)]
                }).collect();
                o.on(name, "String").sweep(&ring, [0., 0., 1.], &|_| oval(r, r, 1., m), Kind::Soft(0), false);
            }
            o.joint(name, if i == 0 { ["limb_up_3", "limb_low_3"][h] } else { STRINGS[h][5 - (last - i)] }, from);
        }
    }
    // ---- the bones its limbs bend on
    let bone = |up: f32, k: f32| -> V3 { let p = l.pts[(k * 64.) as usize]; [p[0], 0., up * p[2]] };
    const B: [f32; 3] = [0.18, 0.42, 0.68];
    for (up, names) in [(1f32, ["limb_up_1", "limb_up_2", "limb_up_3"]), (-1., ["limb_low_1", "limb_low_2", "limb_low_3"])] { for i in 0..3 { o.joint(names[i], if i == 0 { ROOT } else { names[i - 1] }, bone(up, B[i])) } }
    o.bends.extend(["Wood", "Horn", "Thread", "Wire"]);
    // ---- drawn and let go
    if draw == 0. {
        let share = if horse || kind == "recurve" { [0.42f32, 0.36, 0.22] } else { [0.34, 0.36, 0.30] };
        // The limb when the three are turned by `m` degrees in all, and how much its tip is turned.
        let turned = |m: f32| -> Limb {
            let joints = B.map(|b| bone(1., b));
            let mut pts = l.pts.clone();
            let mut on = joints;
            for i in 0..3 {
                let (c, (s, co)) = (on[i], (m * share[i]).to_radians().sin_cos());
                let go = |q: V3| -> V3 { let d = sub(q, c); add(c, [d[0] * co - d[2] * s, 0., d[0] * s + d[2] * co]) };
                on.iter_mut().skip(i + 1).for_each(|q| *q = go(*q));
                pts.iter_mut().skip((B[i] * 64.) as usize + 1).for_each(|q| *q = go(*q));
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
            for (h, up, names) in [(0usize, 1f32, ["limb_up_1", "limb_up_2", "limb_up_3"]), (1, -1., ["limb_low_1", "limb_low_2", "limb_low_3"])] {
                let (m, s) = if d > 0. { pose(h, d) } else { let mut s = vec![0.; ropes[h].long.len()]; s[0] = -shake; (shake, s) };
                for i in 0..3 { list.push((t, names[i], [0., -up * m * share[i], 0.])) }
                let n = s.len();
                for (i, x) in s.into_iter().enumerate() { list.push((t, STRINGS[h][6 - n + i], [0., -up * x, 0.])) }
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
    let xs = steps(back, front, a.many(34, 10));
    let pts: Vec<V3> = xs.iter().map(|x| [*x, 0., (high(*x) + high(*x) - low(*x)) / 2.]).collect();
    let w = o.of("Wood");
    w.held = 0.4;
    let far: Vec<f32> = std::iter::once(0.).chain(pts.windows(2).scan(0f32, |s, w| { *s += len(sub(w[1], w[0])); Some(*s) })).collect();
    let whole = far[far.len() - 1];
    let find = |q: f32| -> f32 { let i = far.partition_point(|f| *f < q * whole).clamp(1, far.len() - 1); xs[i - 1] + (xs[i] - xs[i - 1]) * ((q * whole - far[i - 1]) / (far[i] - far[i - 1]).max(1e-9)).clamp(0., 1.) };
    w.sweep(&pts, y, &|q| { let x = find(q); let (h, v) = (half(x), low(x) / 2.); let c = 0.006 * k; let r = c * 1.9; vec![[h, -v + r], [h, v - c], [h - c, v], [-h + c, v], [-h, v - c], [-h, -v + r], [-h + r * 0.3, -v + r * 0.3], [-h + r, -v], [h - r, -v], [h - r * 0.3, -v + r * 0.3]] }, Kind::Angle, true);
    // The groove a bolt lies in, inlaid along the top.
    // As far behind the bow as its string can be drawn.
    let nut = front - 0.016 * k - span * if a.w("prod") == "steel" { 0.62 } else { 0.66 };
    let nr = 0.0135 * k;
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
        for d in [-1f32, 1.] { let p = bend(c, s * (0.965 + 0.016 * d)); let w = unit(sub(bend(c, s * (0.965 + 0.016 * d + 0.004)), p)); o.on(name, if steel { "Steel" } else { "Horn" }).sweep(&[sub(p, mul(w, 0.0028)), add(p, mul(w, 0.0028))], [1., 0., 0.], &|_| boxed(q[0] + 0.0024, q[1] + 0.0020, 0.0016), Kind::Angle, true) }
        o.joint(name, ROOT, [px, s * 0.018 * k, pz]);
        // ---- half the string each
        let string = if s < 0. { "string_r" } else { "string_l" };
        let end = [nx, s * 0.0002, t + 0.0044 * k];
        let from = [e[0], e[1], e[2]];
        let r = 0.0021 * k;
        let b = o.on(string, "String");
        b.bar(&line(from, end, 8), &|_| r, a.many(8, 5));
        let ring: Vec<V3> = (0..=14).map(|i| { let g = i as f32 / 14. * TAU; add(e, [(q[0] + r * 0.8) * g.cos(), 0., (q[1] + r * 0.8) * g.sin()]) }).collect();
        b.sweep(&ring, y, &|_| oval(r, r, 1., 6), Kind::Soft(0), false);
        o.on(string, "Thread").bar(&[add(from, mul(unit(sub(end, from)), 0.010 * k)), add(from, mul(unit(sub(end, from)), 0.045 * k))], &|_| r * 1.35, a.many(8, 5));
        let w = unit(sub(end, from));
        let l = len(sub(end, from));
        o.on(string, "Thread").bar(&[add(from, mul(w, l - 0.060 * k)), end], &|_| r * 1.3, a.many(8, 5));
        o.joint(string, name, e);
    }
    // Cords that bind it: from a hole in the wood behind it, over and under it on both sides, drawn tight.
    let q = sz(0.);
    let bind = o.of(if fine == 2 { "Wire" } else { "Thread" });
    let mx = px + 0.014 * k;
    for s in [-1f32, 1.] {
        let h = half(px);
        bind.turned([mx - 0.040 * k, s * (h - 0.001), pz], [0., s, 0.], [0., 0., 1.], &[[0.0062 * k, 0.], [0.0062 * k, 0.0022], [0.0034 * k, 0.0030], [0.0030 * k, 0.0012]], 14, 1., Kind::Soft(0));
        for i in 0..5 {
            let c = 0.0019 * k;
            let y1 = s * (h + 0.0024 * k + 0.0038 * k * i as f32);
            let (hx, hz) = (q[0] + c * 0.7, q[1] + c * 0.7);
            let hole = [mx - 0.040 * k, s * (h - 0.002), pz];
            // Each turn a little further out and a little over the last.
            let l = [hole, [mx - hx - 0.010 * k, s * (h + c) + 0.6 * (y1 - s * (h + c)), pz + hz * 0.90], [mx - hx * 0.6, y1, pz + hz], [mx + hx * 0.6, y1, pz + hz], [mx + hx, y1, pz + hz * 0.6], [mx + hx, y1, pz - hz * 0.6], [mx + hx * 0.6, y1, pz - hz], [mx - hx * 0.6, y1, pz - hz], [mx - hx - 0.010 * k, s * (h + c) + 0.6 * (y1 - s * (h + c)), pz - hz * 0.90], hole];
            bind.bar(&l, &|_| c, a.many(8, 5));
        }
    }
    // ---- a stirrup for the foot
    if !hand {
        let r = 0.052 * k;
        let l: Vec<V3> = steps(0., 1., a.many(30, 12)).iter().map(|u| { let g = (u - 0.5) * PI * 1.62; let sx = 0.010 + r * 0.92 + r * 0.92 * g.cos(); let sy = r * 0.92 * g.sin(); [front + sx - 0.012, sy, pz - 0.004] }).collect();
        o.of("Iron").sweep(&l, [0., 0., 1.], &|u| { let e = 1. + 0.5 * (1. - (2. * u - 1.).abs()).powi(2); oval(0.0058 * k * e, 0.0038 * k, 0.9, a.many(12, 6)) }, Kind::Soft(0), true);
        for s in [-1f32, 1.] { let p = l[if s < 0. { 0 } else { l.len() - 1 }]; o.of("Iron").sweep(&[p, [front - 0.004, s * 0.012 * k, pz - 0.004]], [0., 0., 1.], &|_| oval(0.0054 * k, 0.0040 * k, 1., 8), Kind::Soft(0), true) }
    }
    // ---- the lock: a round nut that turns in a slot, two claws that hold the string and let the bolt's tail between them
    let nz = t - nr * 0.40;
    let turn = if cocked > 0.5 { 0f32 } else { -78. };
    let (ns, nc) = turn.to_radians().sin_cos();
    let spin = |p: V3| -> V3 { [nut + p[0] * nc + p[2] * ns, p[1], nz - p[0] * ns + p[2] * nc] };
    let mut b = Body::default();
    let wide = 0.0105 * k;
    let drum = |a0: f32, a1: f32, r0: f32, more: &[V2]| -> Vec<V2> { (0..=20).map(|i| { let g = (a0 + (a1 - a0) * i as f32 / 20.).to_radians(); [r0 * g.cos(), -r0 * g.sin()] }).chain(more.iter().copied()).collect() };
    // Its body, flat on top where the string lies; the claws stand up before that.
    b.sweep(&[[0., -wide, 0.], [0., wide, 0.]], [1., 0., 0.], &|_| drum(155., 385., nr, &[]), Kind::Angle, true);
    for s in [-1f32, 1.] {
        let claw: Vec<V2> = [[nr * 0.16, 0.], [nr * 0.10, nr * 0.62], [nr * 0.02, nr * 1.02], [nr * 0.30, nr * 1.12], [nr * 0.66, nr * 0.94], [nr * 0.92, nr * 0.50], [nr * 0.99, 0.]].iter().map(|p| [p[0], -p[1]]).collect();
        b.sweep(&[[0., s * wide * 0.42, 0.], [0., s * wide, 0.]], [1., 0., 0.], &|_| claw.clone(), Kind::Angle, true);
    }
    o.on("nut", if fine == 0 { "Horn" } else { "Steel" }).put(&b, false, &spin);
    o.joint("nut", ROOT, [nut, 0., nz]);
    // The slot it stands in, shod.
    for s in [-1f32, 1.] { o.of(trim).sweep(&line([nut - nr * 1.5, s * (wide + 0.0022 * k), t + 0.0002], [nut + nr * 1.5, s * (wide + 0.0022 * k), t + 0.0002], 2), y, &|_| boxed(0.0016 * k, 0.0014 * k, 0.0005), Kind::Angle, true) }
    for s in [-1f32, 1.] {
        // A plate each side for its pin.
        let h = half(nut);
        let at = |u: f32, v: f32| -> V2 { let x = mix(nut - 0.034 * k, nut + 0.040 * k, u); let w = 0.0115 * k * (1. - 0.45 * (2. * u - 1.).abs().powf(3.)); [x, nz - 0.004 * k + (v - 0.5) * 2. * w] };
        Plate { at: &at, half: &|_, _| 0.0014, us: steps(0., 1., 12), vs: steps(0., 1., 2), sides: [Some(Side::eased(0.0006)), Some(Side::eased(0.0006)), Some(Side::eased(0.0006)), Some(Side::eased(0.0006))], room: (fine == 2).then_some([0.04, 0.96]), leaf: 0., kin: 0 }.draw(o.of(if fine == 0 { "Iron" } else { "Steel" }), &|p| [p[0], p[1] + s * (h + 0.0004), p[2]]);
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
        let g = o.of("Block");
        g.held = 0.5;
        // It flares into the wood over it.
        g.sweep(&l, y, &|u| { let root = 1. - ease(u / 0.30); oval(0.0130 * (1. + 0.10 * (PI * u).sin()), 0.0175 * (1. + 0.16 * u.powi(3)) + 0.0085 * root, 0.85, a.many(24, 10)) }, Kind::Soft(0), true);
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
        // Its two ropes to a double hook, stowed behind the nut.
        let hook = [nut - 0.052 * k, 0f32, t + 0.0075];
        for s in [-1f32, 1.] {
            o.of("String").bar(&crate::forge::loft::curve(&[[c[0] + 0.004, s * 0.0085, c[2] + 0.0118], [(c[0] + hook[0]) / 2., s * 0.0085, (c[2] + hook[2]) / 2. + 0.0045], [hook[0] - 0.004, s * 0.0085, hook[2]]], 6), &|_| 0.0021, 6);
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
        for (when, how) in [(0f64, 0f32), (0.05, 0.), (0.060, 0.12), (0.070, 0.40), (0.078, 0.72), (0.084, 0.92), (0.09, 1.), (0.105, 0.90), (0.12, 0.97), (0.14, 0.92), (0.17, 0.96), (0.22, 0.95), (0.40, 0.95)] {
            let (d, e, x) = there(how * open);
            for (s, name, string) in [(-1f32, "limb_r", "string_r"), (1., "limb_l", "string_l")] { turns.push((when, name, [0., 0., s * d])); turns.push((when, string, [0., 0., s * e])) }
            // The bolt goes with the string till that is straight, and leaves it there.
            if when <= 0.09 { slides.push((when, "bolt", [x - nx, 0., 0.])) }
        }
        slides.push((0.40, "bolt", [slides[slides.len() - 1].2[0] + 15., 0., 0.]));
        turns.extend([(0., "trigger", [0.; 3]), (0.05, "trigger", [0., -14., 0.]), (0.20, "trigger", [0., -14., 0.]), (0.40, "trigger", [0.; 3])]);
        turns.extend([(0., "nut", [0.; 3]), (0.05, "nut", [0.; 3]), (0.08, "nut", [0., 78., 0.]), (0.40, "nut", [0., 78., 0.])]);
        o.motions.push(super::Motion { name: "Shoot", seconds: 0.4, turns, slides: if a.w("bolt") == "none" { Vec::new() } else { slides } });
        if kind == "heavy" { o.motions.push(super::Motion { name: "Wind", seconds: 2., turns: (0..=8).map(|i| (i as f64 * 0.25, "windlass", [0., 90. * i as f32, 0.])).collect(), slides: Vec::new() }) }
    }
    if a.w("bolt") != "none" {
        let from = if cocked > 0.5 { nx + 0.0030 * k } else { nut + 0.03 };
        let long = (front - from + 0.055 * k).max(0.12);
        arrow(a, o, "bolt", "bolt", long, 0.0055 * k.min(1.05), 0.0165 * k, &|p| [from + p[2], p[0], t + 0.0062 * k + p[1]]);
        o.joint("bolt", ROOT, [from, 0., t + 0.0062 * k]);
    }
    o.point("grip_r", ROOT, if hand { [-0.040, 0., -0.064] } else { [-0.030, 0., t - low(-0.03) * 0.55] }, if hand { [0., 28., 0.] } else { [0., 90., 0.] });
    if !hand { let x = mix(nut, front, 0.46); o.point("grip_l", ROOT, [x, 0., t - low(x) * 0.6], [0., 90., 0.]) }
    o.point("nock", "string_r", [nx, 0., t + 0.0044 * k], [0., 90., 0.]);
    o.point("muzzle", ROOT, [front, 0., t + 0.0062 * k], [0., 90., 0.]);
}
