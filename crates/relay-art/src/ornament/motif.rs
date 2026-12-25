//! What is drawn again and again: bands along an edge, medallions, and patterns over a whole panel.

use super::ink::*;
use super::panel::{long, walk};
use super::Panel;
use std::f32::consts::{PI, TAU};

pub const BANDS: [&str; 13] = ["line", "beads", "rope", "key", "wave", "vine", "knot", "leaves", "chevron", "lozenge", "arches", "runes", "dots"];
pub const ROUNDS: [&str; 8] = ["sun", "rose", "cross", "star", "lily", "eye", "moon", "knot"];
pub const FILLS: [&str; 9] = ["filigree", "vine", "scales", "lattice", "rays", "knot", "damask", "flutes", "plain"];

/// One repeat of a band: how long it is for its width, and its lines, across from -1 (the edge's
/// side) to 1, along from 0 to 1. Widths are shares of half the band.
fn repeat(kind: &str, half: f32, k: usize, dice: &mut Dice) -> Vec<Stroke> {
    let curve = |n: usize, f: &dyn Fn(f32) -> P| (0..=n).map(|i| f(i as f32 / n as f32)).collect::<Vec<P>>();
    match kind {
        "beads" => vec![Stroke::dot([0.5, 0.], 0.62)],
        "dots" => vec![Stroke::dot([0.5, 0.], 0.3)],
        "rope" => vec![Stroke { at: curve(8, &|t| [t * 1.6 - 0.3, -(PI * (t - 0.5)).sin() * 0.86]).into_iter().enumerate().map(|(i, p)| (p, 0.34 * (1. - ((i as f32 - 4.) / 4.).powi(2) * 0.45))).collect(), over: false }],
        "key" => vec![Stroke::even([[0., -0.75], [0., 0.75], [0.8, 0.75], [0.8, -0.3], [0.4, -0.3], [0.4, 0.22]], half), Stroke::even([[0., -0.75], [1., -0.75]], half)],
        "wave" => {
            // A stem that rises and curls over itself.
            let curl = curve(26, &|t| { let a = -PI * 0.5 + t * PI * 2.6; let r = 0.76 * (1. - t * 0.8); [0.6 + a.cos() * r * 0.27, 0.02 + a.sin() * r] });
            vec![Stroke::taper(curl, half * 1.25, half * 0.7), Stroke::even(curve(10, &|t| [-0.18 + t * 0.78, 0.5 - 1.24 * (t * PI / 2.).sin()]), half * 1.1), Stroke::dot([0.6, 0.04], half * 1.7), Stroke::leaf([0.2, -0.4], [0.16, 0.8], 0.16, 0.1)]
        }
        "vine" => {
            // Drawn by hand, no turn of it is the last one again: how far its curl winds and how wide, where its leaves sit, and now
            // and then a flower stands where a curl would.
            let up = if k.is_multiple_of(2) { 1. } else { -1. };
            let [swing, wind, wide, a, b, c] = std::array::from_fn(|_| dice.roll());
            let flower = k % 5 == 3 || a > 0.86;
            let stem = curve(10, &|t| [t, -(t * PI).sin() * (0.54 + 0.18 * swing) * up]);
            let mid = [0.52 + 0.08 * (b - 0.5), 0.16 * up];
            let mut out = vec![Stroke::even(stem, half)];
            if flower {
                let at = |t: f32, r: f32| [mid[0] + (t * TAU).cos() * r * 0.45, mid[1] + (t * TAU).sin() * r];
                out.push(Stroke::taper(vec![[0.30, -0.44 * up], [0.44, -0.24 * up], mid], half, half * 0.8));
                out.extend((0..5).map(|i| Stroke::leaf(at(i as f32 / 5. + c * 0.2, 0.14), at(i as f32 / 5. + c * 0.2, 0.60 + 0.1 * wide), 0.22, 0.03)));
                out.push(Stroke::dot(mid, half * 1.9));
            } else {
                let (turns, r0) = (1.7 + 0.8 * wind, 0.50 + 0.15 * wide);
                let curl = curve(22, &|t| { let a = -PI * 0.5 - t * PI * turns; let r = r0 * (1. - t * 0.78); [mid[0] + a.cos() * r * 0.26, mid[1] + a.sin() * r * up] });
                out.extend([Stroke::taper(curl, half, half * 0.7), Stroke::dot(mid, half * 1.5)]);
            }
            out.push(Stroke::leaf([0.05, 0.], [0.20 + 0.09 * a, (0.70 + 0.20 * c) * up], 0.22 + 0.06 * wide, 0.12));
            if b > 0.25 { out.push(Stroke::leaf([0.95, 0.], [0.83 + 0.07 * swing, (0.62 + 0.24 * wind) * up], 0.17 + 0.06 * c, -0.12)) }
            if c > 0.45 { out.push(Stroke::leaf([0.52, -0.56 * up], [0.66 + 0.1 * a, -(0.80 + 0.1 * b) * up], 0.13, 0.05)) }
            out
        }
        "leaves" => vec![Stroke::even([[0., 0.], [1., 0.]], half * 0.8), Stroke::leaf([0.05, 0.05], [0.95, 0.86], 0.3, 0.14), Stroke::leaf([0.05, -0.05], [0.95, -0.86], 0.3, -0.14)],
        "chevron" => vec![Stroke::even([[0., -0.8], [0.5, 0.8], [1., -0.8]], half * 1.2)],
        "lozenge" => vec![Stroke::even([[0., 0.], [0.5, 0.84], [1., 0.], [0.5, -0.84], [0., 0.]], half), Stroke::dot([0.5, 0.], half * 2.)],
        "arches" => vec![Stroke::even(curve(7, &|t| [0.5 * (1. - (1. - t).powi(2)).max(0.).sqrt() * 0.92 + 0.04, -0.85 + 1.6 * t]), half), Stroke::even(curve(7, &|t| [1. - 0.5 * (1. - (1. - t).powi(2)).max(0.).sqrt() * 0.92 - 0.04, -0.85 + 1.6 * t]), half),
            Stroke::dot([0.5, -0.05], half * 1.8), Stroke::leaf([0.5, -0.8], [0.5, -0.25], half * 1.5, 0.)],
        "runes" => {
            let stave = 0.3 + dice.roll() * 0.1;
            let mut s = vec![Stroke::even([[stave, -0.8], [stave, 0.8]], half)];
            for _ in 0..2 + usize::from(dice.roll() > 0.5) {
                let (y, d) = ((dice.roll() * 5.).floor() * 0.3 - 0.6, if dice.roll() > 0.5 { 0.45 } else { -0.45 });
                let x = if dice.roll() > 0.3 { 0.78 } else { 0.05 };
                s.push(Stroke::even([[stave, y], [x, (y + d).clamp(-0.8, 0.8)]], half));
            }
            s
        }
        _ => vec![Stroke::even([[0., 0.], [1., 0.]], half)],
    }
}

fn aspect(kind: &str) -> f32 {
    match kind { "beads" => 1.45, "dots" => 1.6, "rope" => 0.95, "key" => 2.5, "wave" => 2.3, "vine" => 2.2, "leaves" => 1.6, "chevron" => 1.5, "lozenge" => 1.7, "arches" => 1.35, "runes" => 1.5, "knot" => 3.2, _ => 1. }
}

/// A band `wide` across, laid along a line; `half` is half a line's width.
pub fn band(kind: &str, line: &[P], shut: bool, wide: f32, half: f32, seed: u32) -> Vec<Stroke> {
    let r = wide / 2.;
    let all = long(line, shut);
    if all < wide { return Vec::new() }
    let fine = ((all / (r * 0.12).max(half * 0.8)).ceil() as usize).clamp(16, 60_000);
    let at = walk(line, shut, fine);
    let n = at.len();
    let on = |s: f32, t: f32| -> P {
        let x = s * fine as f32;
        let i = x.floor();
        let get = |k: i64| if shut { at[k.rem_euclid(n as i64) as usize] } else { at[k.clamp(0, n as i64 - 1) as usize] };
        let (a, b) = (get(i as i64), get(i as i64 + 1));
        // The way across from a little farther off, so a corner bends it and does not break it.
        let d = unit(sub(get(i as i64 + 4), get(i as i64 - 3)));
        add(lerp(a, b, x - i), mul(left(d), t * r))
    };
    if kind == "line" {
        return vec![Stroke::even((0..=fine).map(|i| on(i as f32 / fine as f32, 0.)), half)];
    }
    let mut count = (all / (wide * aspect(kind))).round().max(1.);
    if kind == "vine" { count = (count / 2.).round().max(1.) * 2. }
    let thin = half / r;
    if kind == "knot" { return plait(&on, count, half, r, fine) }
    let mut dice = Dice::new(seed);
    let cut = |s: Stroke| -> Stroke {
        // Long lines go along the bend.
        let mut at = Vec::new();
        for w in s.at.windows(2) {
            let ((a, ra), (b, rb)) = (w[0], w[1]);
            let n = ((b[0] - a[0]).abs() * all / count / (r * 0.3)).ceil().max(1.) as usize;
            (0..n).for_each(|i| { let t = i as f32 / n as f32; at.push((lerp(a, b, t), ra + (rb - ra) * t)) });
        }
        at.extend(s.at.last());
        Stroke { at, over: s.over }
    };
    // It draws together and out again as it goes, a little, and comes out even at both ends.
    let (sway, waves) = (if matches!(kind, "vine" | "leaves" | "wave") && count > 3. { 0.13 } else { 0. }, (count / 6.).round().max(1.));
    let along = |x: f32| x + sway * waves.recip() / TAU * (x * waves * TAU).sin();
    (0..count as usize).flat_map(|k| repeat(kind, thin, k, &mut dice).into_iter().map(cut).map(|s| s.mapped(|p| on(along((k as f32 + p[0]) / count), p[1]), r)).collect::<Vec<_>>()).collect()
}

/// Three strands over and under each other.
fn plait(on: &dyn Fn(f32, f32) -> P, count: f32, half: f32, r: f32, fine: usize) -> Vec<Stroke> {
    let w = (r * 0.2).max(half * 1.2);
    let y = |s: f32, k: usize| (TAU * (s * count + k as f32 / 3.)).sin() * (1. - w / r);
    let mut under = Vec::new();
    let mut over = Vec::new();
    let step = 1. / (count * 24.);
    let n = ((1. / step) as usize).min(fine * 4);
    for k in 0..3 {
        // Over where it goes up through another, under where it goes down.
        let up = |s: f32| (TAU * (s * count + k as f32 / 3.)).cos() > 0.;
        let mut run: Vec<(P, f32)> = Vec::new();
        let mut was = up(0.);
        for i in 0..=n {
            let s = i as f32 / n as f32;
            run.push((on(s, y(s, k)), w));
            if up(s) != was || i == n {
                let all = std::mem::take(&mut run);
                run.extend(all.last());
                if was { over.push(Stroke { at: all, over: true }) } else { under.push(Stroke { at: all, over: false }) }
                was = up(s);
            }
        }
    }
    under.extend(over);
    under
}

/// A medallion of radius `r`.
pub fn round(kind: &str, c: P, r: f32, half: f32) -> Vec<Stroke> {
    let ring = |r: f32, w: f32| { let n = ((r / half).sqrt() * 14.) as usize + 24; Stroke::even((0..=n).map(|i| add(c, mul(way(i as f32 / n as f32 * TAU), r))), w) };
    let at = |a: f32, x: f32| add(c, mul(way(a), r * x));
    let up = PI / 2.;
    let poly = |n: usize, f: &dyn Fn(usize) -> P| (0..=n).map(f).collect::<Vec<P>>();
    let mut out = Vec::new();
    match kind {
        "sun" => {
            out.extend([ring(r * 0.34, half * 1.2), Stroke::dot(c, r * 0.2)]);
            for k in 0..16 {
                let a = up + k as f32 / 16. * TAU;
                if k % 2 == 0 { out.push(Stroke::taper(vec![at(a, 0.42), at(a, 1.)], r * 0.055, half * 0.4)) }
                else { out.push(Stroke::taper((0..=14).map(|i| { let t = i as f32 / 14.; at(a + (t * TAU * 1.1).sin() * 0.07 * (1. - t * 0.5), 0.42 + 0.46 * t) }).collect(), r * 0.045, half * 0.4)) }
            }
        }
        "rose" => {
            out.extend([ring(r * 0.16, half), Stroke::dot(c, r * 0.09)]);
            for (n, a0, from, to, w) in [(6, 0., 0.2, 0.58, 0.13), (6, 0.5, 0.42, 0.88, 0.15), (12, 0.25, 0.8, 1., 0.045)] {
                for k in 0..n { let a = up + (k as f32 + a0) / n as f32 * TAU; out.push(Stroke::leaf(at(a, from), at(a, to), r * w, 0.)) }
            }
        }
        "cross" => {
            for k in 0..4 {
                let a = up + k as f32 / 4. * TAU;
                out.push(Stroke::taper(vec![at(a, 0.16), at(a, 0.8)], r * 0.06, r * 0.13));
                out.push(Stroke::taper(vec![at(a - 0.2, 0.86), at(a, 0.97), at(a + 0.2, 0.86)], half, half));
                out.push(Stroke::leaf(at(a + PI / 4., 0.2), at(a + PI / 4., 0.62), r * 0.07, 0.));
            }
            out.extend([ring(r * 0.52, half), Stroke::dot(c, r * 0.12)]);
        }
        "star" => {
            for (k0, w) in [(0, half * 1.3), (1, half * 1.3)] {
                out.push(Stroke { at: poly(4, &|k| at(up + (k as f32 * 2. + k0 as f32) / 8. * TAU, 0.96)).into_iter().map(|p| (p, w)).collect(), over: k0 == 1 });
            }
            out.extend([ring(r * 0.4, half), Stroke::dot(c, r * 0.14)]);
            (0..8).for_each(|k| out.push(Stroke::leaf(at(up + k as f32 / 8. * TAU, 0.44), at(up + k as f32 / 8. * TAU, 0.8), r * 0.06, 0.)));
        }
        "lily" => {
            let q = |x: f32, y: f32| add(c, [x * r, y * r]);
            out.push(Stroke::leaf(q(0., -0.3), q(0., 1.), r * 0.24, 0.));
            for s in [-1., 1.] {
                out.push(Stroke { at: (0..=18).map(|i| { let t = i as f32 / 18.; let a = PI * (1. - t * 1.55); (q(s * (0.42 + a.cos() * 0.34 * (1. - t * 0.2)), 0.12 + a.sin() * 0.62 * (1. - t * 0.35)), r * 0.11 * (1. - t * 0.62)) }).collect(), over: false });
                out.push(Stroke::taper((0..=8).map(|i| { let t = i as f32 / 8.; q(s * (0.05 + 0.42 * t * t), -0.38 - 0.42 * t + 0.16 * t * t) }).collect(), r * 0.08, half * 0.7));
            }
            out.extend([Stroke::even([q(-0.36, -0.3), q(0.36, -0.3)], r * 0.06), Stroke::leaf(q(0., -0.36), q(0., -1.), r * 0.1, 0.)]);
        }
        "eye" => {
            let lid = |s: f32| Stroke::even((0..=20).map(|i| { let t = i as f32 / 10. - 1.; add(c, [t * r * 0.8, s * (1. - t * t) * r * 0.42]) }), half * 1.2);
            out.extend([lid(1.), lid(-1.), ring(r * 0.24, half * 1.2), Stroke::dot(c, r * 0.12)]);
            for k in 0..9 { let a = up + (k as f32 - 4.) * 0.27; out.push(Stroke::taper(vec![at(a, 0.56 - (k as f32 - 4.).abs() * 0.012), at(a, 1.)], r * 0.035, half * 0.4)) }
            for k in 0..5 { let a = -up + (k as f32 - 2.) * 0.3; out.push(Stroke::taper(vec![at(a, 0.54), at(a, 0.84)], r * 0.03, half * 0.4)) }
        }
        "moon" => {
            out.push(Stroke { at: (0..=24).map(|i| { let t = i as f32 / 24.; let a = 0.75 + t * (TAU - 1.5); (add(c, mul(way(a), r * 0.62)), (r * 0.2 * (1. - (2. * t - 1.).powi(2))).max(half * 0.4)) }).collect(), over: false });
            out.extend([ring(r * 0.95, half), Stroke::dot(add(c, [r * 0.32, 0.]), r * 0.1)]);
        }
        _ => {
            // A ring of loops, each over the one before it.
            for k in 0..8 {
                let a = up + k as f32 / 8. * TAU;
                let q = at(a, 0.58);
                let loopy: Vec<P> = (0..=20).map(|i| add(q, mul(way(a + PI + i as f32 / 20. * TAU), r * 0.36))).collect();
                out.push(Stroke { at: loopy.into_iter().map(|p| (p, half * 1.1)).collect(), over: true });
            }
            out.extend([ring(r * 0.14, half), Stroke::dot(c, half * 1.6)]);
        }
    }
    out
}

/// A pattern over a whole panel, `size` its repeat; what is outside is taken away after.
pub fn over(kind: &str, panel: &Panel, size: f32, half: f32, from: P) -> Vec<Stroke> {
    let mid = panel.mid();
    let (w, h) = (panel.hi[0] - panel.lo[0], panel.hi[1] - panel.lo[1]);
    let mut out = Vec::new();
    // On a ring the repeats meet at its seam.
    let across = |s: f32| if panel.ring { w / (w / s).round().max(1.) } else { s };
    match kind {
        "scales" => {
            let s = across(size);
            let (nx, ny) = ((w / s / 2.) as i32 + 2, (h / (s * 0.55)) as i32 + 2);
            for j in 0..=ny {
                for i in -nx..=nx {
                    let c = [mid + (i as f32 + 0.5 * (j % 2) as f32) * s, panel.lo[1] + j as f32 * s * 0.55];
                    out.push(Stroke::even((0..=12).map(|k| { let a = PI + k as f32 / 12. * PI; add(c, [a.cos() * s * 0.5, a.sin() * s * 0.56]) }), half));
                    out.push(Stroke::taper(vec![add(c, [0., -s * 0.42]), add(c, [0., -s * 0.12])], half * 0.8, half * 0.3));
                }
            }
        }
        "lattice" => {
            let s = across(size);
            let (nx, ny) = ((w / s / 2.) as i32 + 2, (h / s) as i32 + 2);
            for j in 0..=ny {
                for i in -nx..=nx {
                    let c = [mid + i as f32 * s, panel.lo[1] + j as f32 * s];
                    out.push(Stroke::even([add(c, [-s / 2., 0.]), add(c, [0., s / 2.]), add(c, [s / 2., 0.])], half));
                    out.push(Stroke::even([add(c, [-s / 2., 0.]), add(c, [0., -s / 2.]), add(c, [s / 2., 0.])], half));
                    (0..4).for_each(|k| out.push(Stroke::leaf(c, add(c, mul(way(PI / 4. * (2 * k + 1) as f32), s * 0.2)), half * 1.5, 0.)));
                    out.push(Stroke::dot(add(c, [s / 2., 0.]), half * 2.));
                }
            }
        }
        "rays" => {
            let far = w.hypot(h);
            let n = ((TAU * 0.3 * w.min(h) / size).round().max(4.) * 4.) as usize;
            for k in 0..n {
                let a = PI / 2. + k as f32 / n as f32 * TAU;
                let l = if k % 2 == 0 { far } else { far * 0.4 };
                out.push(Stroke::taper(vec![add(from, mul(way(a), size * 0.5)), add(from, mul(way(a), l))], half * 0.6, half * if k % 2 == 0 { 2.4 } else { 0.5 }));
            }
        }
        "knot" => {
            // Bands that cross at right angles, each over one and under the next.
            let s = across(size);
            let (nx, ny) = ((w / s) as i32 + 2, (h / s) as i32 + 2);
            let t = (s * 0.13).max(half * 1.4);
            for lift in [false, true] {
                for j in -ny..=ny {
                    for i in -nx..=nx {
                        let c = [mid + i as f32 * s * 0.5, (panel.lo[1] + panel.hi[1]) / 2. + j as f32 * s * 0.5];
                        if (i + j) % 2 != 0 { continue }
                        let up = ((i + j) / 2 + j) % 2 == 0;
                        let d = |a: f32, b: f32| [add(c, [-a, -b]), add(c, [a, b])];
                        let q = s * 0.25;
                        let (one, two) = (d(q, q), d(q, -q));
                        let (o, u) = if up { (one, two) } else { (two, one) };
                        out.push(if lift { Stroke { at: o.map(|p| (p, t)).to_vec(), over: true } } else { Stroke::even(u, t) });
                    }
                }
            }
        }
        "damask" => {
            let s = across(size);
            let (nx, ny) = ((w / s / 2.) as i32 + 2, (h / (s * 0.75)) as i32 + 2);
            for j in 0..=ny {
                for i in -nx..=nx {
                    let c = [mid + (i as f32 + 0.5 * (j % 2) as f32) * s, panel.lo[1] + j as f32 * s * 0.75];
                    out.extend(round("lily", add(c, [0., s * 0.02]), s * 0.27, half));
                    for x in [-1., 1.] {
                        // A frame of leaves round each, one stem for two.
                        out.push(Stroke::even((0..=12).map(|k| { let t = k as f32 / 12.; add(c, [x * s * (0.5 - 0.48 * (t * PI).cos().abs().powf(1.6) * f32::from(t > 0.5) - 0.48 * (t * PI).cos().abs().powf(1.6) * f32::from(t <= 0.5)), s * (t - 0.5) * 0.98]) }), half));
                        out.push(Stroke::leaf(add(c, [x * s * 0.42, s * 0.2]), add(c, [x * s * 0.2, s * 0.36]), half * 2.6, 0.15 * x));
                        out.push(Stroke::leaf(add(c, [x * s * 0.42, -s * 0.2]), add(c, [x * s * 0.2, -s * 0.36]), half * 2.6, -0.15 * x));
                    }
                }
            }
        }
        "flutes" => {
            let s = across(size);
            let n = (w / s / 2.) as i32 + 2;
            for i in -n..=n { let x = mid + i as f32 * s; out.push(Stroke::even([[x, panel.lo[1] - s], [x, panel.hi[1] + s]], half)) }
        }
        _ => {}
    }
    out
}
