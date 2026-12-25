//! What breaks what it does not cut: maces and war hammers.

use super::axe::spike;
use super::body::{boxed, ease, line, mix, smooth, steps, Body, Kind, Plate, Side, V2};
use super::haft::{band, knob, langets, set, Haft, STUFFS, WRAPS};
use super::{Arm, Make, Sort, Table};
use relay_mesh::math::{add, mul, unit, V3};
use std::f32::consts::{PI, TAU};

pub static MACE: Table = Table {
    weapon: "mace",
    nums: &[("long", 0.25, 1.8), ("head", 0.03, 0.2), ("thick", 0.014, 0.06), ("flanges", 4., 12.)],
    words: &[("haft", STUFFS), ("wrap", WRAPS)],
    sorts: &[
        Sort { name: "flanged", also: &["gothic", "pernach"], nums: &[0.64, 0.052, 0.024, 7.], words: &["iron", "leather"] },
        Sort { name: "morningstar", also: &["spiked"], nums: &[0.70, 0.048, 0.031, 8.], words: &["wood", "leather"] },
        Sort { name: "ball", also: &["round", "knobbed"], nums: &[0.60, 0.046, 0.028, 8.], words: &["wood", "leather"] },
        Sort { name: "club", also: &["studded", "cudgel"], nums: &[0.78, 0.040, 0.034, 6.], words: &["wood", "cord"] },
    ],
    make: mace,
};

pub static HAMMER: Table = Table {
    weapon: "hammer",
    nums: &[("long", 0.3, 2.3), ("head", 0.05, 0.4), ("face", 0.016, 0.16), ("beak", 0., 0.3), ("thick", 0.016, 0.06)],
    words: &[("haft", STUFFS), ("wrap", WRAPS), ("top", super::axe::TOPS)],
    sorts: &[
        Sort { name: "war", also: &["warhammer", "horseman"], nums: &[0.68, 0.075, 0.040, 0.115, 0.027], words: &["wood", "leather", "spike"] },
        Sort { name: "maul", also: &["great", "sledge"], nums: &[1.12, 0.230, 0.105, 0., 0.036], words: &["wood", "leather", "cap"] },
        Sort { name: "lucerne", also: &["pronged", "beak"], nums: &[1.75, 0.078, 0.046, 0.135, 0.034], words: &["wood", "leather", "spike"] },
        Sort { name: "mallet", also: &["wooden"], nums: &[0.95, 0.250, 0.125, 0., 0.037], words: &["wood", "cord", "none"] },
    ],
    make: hammer,
};

/// The outline of a ring that stands out round, `r` where it leaves the pole, `out` far, its middle at `z`.
fn bead(r: f32, z: f32, out: f32) -> Vec<V2> {
    std::iter::once([r, z - out * 0.95]).chain((0..=8).map(|i| { let g = PI * (i as f32 / 8. - 0.5); [r + out * (0.18 + 0.72 * g.cos()), z + out * 0.78 * g.sin()] })).chain([[r, z + out * 0.95]]).collect()
}

/// Turned about the pole by `a`.
fn round(a: f32) -> impl Fn(V3) -> V3 { let (s, c) = a.sin_cos(); move |p| [p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2]] }

/// A pyramid that stands on a face, its foot let in.
fn pyramid(m: &mut Body, at: V3, out: V3, side: V3, r: f32, high: f32, n: usize) {
    // Hollow a little on its way to the point.
    m.turned(at, out, side, &[[r, -r * 0.5], [r, 0.], [r * 0.76, high * 0.24], [r * 0.42, high * 0.62], [r * 0.09, high * 0.95], [0., high]], n, 1., Kind::Hard);
}

fn mace(a: &Arm, o: &mut Make) {
    let (long, thick, r, kind, fine) = (a.n("long"), a.n("thick"), a.n("head"), a.kind.as_str(), a.fine());
    let low = -long * 0.15;
    let high = low + long;
    let two = long > 0.95;
    let club = kind == "club";
    let tall = match kind { "flanged" => r * 2.3, "club" => long * 0.42, _ => r * 1.9 };
    let foot = high - tall - if club { 0. } else { 0.012 };
    let swell = |z: f32| -> f32 {
        let k = ((z - low) / long).clamp(0., 1.);
        if club { mix(1.10 - 0.18 * ease(k / 0.12), r / (thick * 0.52), ease((k - 0.22) / 0.62)) * (1. + ease((k - 0.20) / 0.2) * (0.040 * (k * 17.).sin() + 0.022 * (k * 41. + 1.).sin())) } else { 1. + 0.12 * (1. - ease(k / 0.05)) - 0.08 * (PI * k).sin() }
    };
    let hold = if a.w("wrap") == "none" { vec![] } else { vec![[-0.055, 0.075]] };
    let bent = |z: f32| -> V2 { if club { let k = ((z - low) / long).clamp(0., 1.); [0.013 * (k * 5.4).sin() * k.sqrt(), 0.006 * (k * 5. + 1.).sin() * k] } else { [0., 0.] } };
    let banded = if kind == "flanged" { 0.03 } else { long * 0.15 + 0.030 };
    let h = Haft { swell: &swell, mid: &bent, hold, head: foot - if club { 0. } else { match fine { 0 => 0., 1 => 0.05, _ => banded - 0.017 } }, dome: if club { 0.034 } else { 0. }, knots: if club {
        // Between the nails, whose rows are half a step round from each other: none stands on a knot.
        let step = TAU / a.n("flanges").round();
        vec![[foot + tall * if fine == 0 { 0.27 } else { 0.21 }, step * 0.5, 0.019, 0.0056], [foot + tall * if fine == 0 { 0.64 } else { 0.44 }, step * 5., 0.020, 0.0056], [foot + tall * if fine == 0 { 0.27 } else { 0.73 }, step * 2.5, 0.018, 0.0060], [foot - long * 0.10, 4.2, 0.018, 0.0040]]
    } else { vec![] }, ..Haft::new(a, low, if club { high } else { foot + tall * 0.9 }, thick) };
    h.draw(a, o);
    h.foot(a, o, 0.);
    let n = a.many(56, 12);
    let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
    let head: &'static str = "Steel";
    let q = h.rx;
    let c = foot + tall * 0.5;
    // A thong from a hole over the foot would hang here: a ring keeps the hand from sliding.
    h.with(|s| if !club { if fine > 0 { band(o.of(trim), s, 0.105, a, fine) } else { s.bead(o.of("Iron"), 0.095, 0.0032, n) } });
    match kind {
        "flanged" => {
            let core = q * 1.16;
            let m = o.of(head);
            m.turned([0., 0., foot], [0., 0., 1.], [1., 0., 0.], &[&[[q * 0.98, -0.016], [core, -0.0155]], &bead(core, -0.011, 0.0045)[..], &bead(core * 1.02, 0.009, 0.0055)[..], &bead(core * 1.02, tall - 0.0050, 0.0055)[..], &[[core * 0.94, tall + 0.002]]].concat(), n, 1., Kind::Angle);
            // What it ends in.
            let k = [[0.92, -0.0006], [0.62, 0.004], [0.56, 0.007], [0.80, 0.011], [0.92, 0.016], [0.78, 0.021], [0.40, 0.0245], [0., 0.0255]].map(|[x, z]| [x * core, tall + 0.002 + z * core / 0.0155]);
            o.of(if fine == 2 { "Brass" } else { head }).turned([0., 0., foot], [0., 0., 1.], [1., 0., 0.], &smooth(&k, a.many(4, 1)), n, 1., Kind::Soft(0));
            let many = a.n("flanges").round() as usize;
            let (z0, z1) = (foot + 0.0080, foot + tall - 0.0016);
            // Out in a hollow to a shoulder, a point, and back.
            let out = |v: f32| -> f32 { let d = (v - 0.52).abs() / 0.5; let peak = 1. - 0.52 * d.powf(0.72) - 0.10 * (PI * (d * 1.5).min(1.)).sin(); core + (r - core) * peak.clamp(0.08, 1.) * (1. - (1. - (0.97 - d) / 0.13).clamp(0., 1.).powf(2.4)).max(0.).powf(0.5) };
            let at = |u: f32, v: f32| -> V2 { let x = mix(core * 0.8, out(v), u); [x, mix(z0, z1, 0.5 + (v - 0.5) * mix(1., 0.94, u))] };
            let half = |u: f32, _: f32| mix(0.0058, 0.0032, u.powf(0.6)) * (r / 0.052).max(0.6);
            let p = Plate { at: &at, half: &half, us: steps(0., 1., a.many(4, 2)), vs: { let n = a.many(17, 4); let near = |k: f32| 1. - (1. - k).powf(1.5); steps(0., 1., n).iter().map(|k| 0.52 - 0.52 * near(1. - k)).chain(steps(0., 1., n).iter().skip(1).map(|k| 0.52 + 0.48 * near(*k))).collect() }, sides: [None, Some(Side { wide: (r - core) * 0.40, left: 0.0006 }), Some(Side::eased(0.0014)), Some(Side::eased(0.0014))], room: None, leaf: 0., kin: 0 };
            let m = o.of(head);
            for i in 0..many { p.draw(m, &round(i as f32 / many as f32 * TAU)) }
            if fine == 2 {
                // A line of gold along each, on both its sides.
                let g = o.of("Brass");
                let on = |u: f32, v: f32, s: f32| -> V3 { let p = at(u, v); [p[0], s * (half(u, v) + 0.0002), p[1]] };
                for i in 0..many { let to = round(i as f32 / many as f32 * TAU); for s in [-1f32, 1.] { let l: Vec<V3> = steps(0.02, 0.98, a.many(26, 6)).iter().map(|v| to(on(0.54 - 0.34 * ((v - 0.5).abs() * 2.).powi(7), *v, s))).collect(); g.bar(&l, &|_| 0.0011, 5) } }
                // Studs down between them.
                let b = o.of("Brass");
                for i in 0..many { let (s, c) = ((i as f32 + 0.5) / many as f32 * TAU).sin_cos(); for k in 0..3 { let z = foot + tall * (0.30 + 0.20 * k as f32); b.dome([c * core * 0.99, s * core * 0.99, z], [c, s, 0.], 0.0030, 0.0022, a.many(12, 6)) } }
            }
        }
        "club" => {
            h.with(|s| {
                let m = o.of(trim);
                let zs: Vec<f32> = if fine == 0 { vec![foot + tall * 0.42, foot + tall * 0.86] } else { vec![foot + tall * 0.30, foot + tall * 0.58, foot + tall * 0.88] };
                for z in &zs { s.sleeve(m, z - 0.011, z + 0.011, 0.0022, n) }
                let f = o.of(if fine == 2 { "Steel" } else { "Iron" });
                let many = a.n("flanges").round() as usize;
                let rows = zs.len() + 1;
                let ends: Vec<f32> = std::iter::once(foot + tall * 0.12).chain(zs.iter().copied()).chain([high + 0.006]).collect();
                for k in 0..rows {
                    let z = (ends[k] + ends[k + 1]) / 2.;
                    if ends[k + 1] - ends[k] < 0.04 || k + 1 == rows { continue }
                    for i in 0..many {
                        let t = (i as f32 + 0.5 * (k % 2) as f32) / many as f32 * TAU;
                        let (p, q) = (s.at(z, t, 0.), s.at(z, t, 0.01));
                        let out = unit(relay_mesh::math::sub(q, p));
                        if fine == 0 { f.dome(p, out, 0.0062, 0.0046, a.many(10, 6)) } else { f.turned(p, out, [0., 0., 1.], &[[0.0088, -0.001], [0.0088, 0.0012], [0.0070, 0.0026]], a.many(14, 8), 1., Kind::Angle); pyramid(f, add(p, mul(out, 0.0022)), out, [0., 0., 1.], 0.0062, if fine == 2 { 0.026 } else { 0.017 }, 4) }
                    }
                }
                for z in &zs { for i in 0..6 { let t = (i as f32 + 0.5) / 6. * TAU; let (p, q) = (s.at(*z, t, 0.002), s.at(*z, t, 0.01)); o.of(if fine == 0 { "Iron" } else { "Steel" }).dome(p, relay_mesh::math::sub(q, p), 0.0030, 0.0020, 7) } }
            });
        }
        _ => {
            // A ball on a collar, and what stands on it.
            let star = kind == "morningstar";
            let m = o.of(head);
            let k = (q * 1.15 / r).min(0.9).asin();
            let mut prof = vec![[q * 0.98, -0.026], [q * 1.20, -0.025], [q * 1.30, -0.021], [q * 1.18, -0.016], [q * 1.12, -0.012]];
            let z = |t: f32| r - r * t.cos();
            prof.extend((0..=a.many(20, 8)).map(|i| { let t = k + (PI - k) * i as f32 / a.many(20, 8) as f32; [r * t.sin(), z(t) - z(k)] }));
            let last = prof.len() - 1; prof[last][0] = 0.;
            let (at, mid) = ([0., 0., c - r + z(k)], [0., 0., c]);
            m.turned(at, [0., 0., 1.], [1., 0., 0.], &prof, n, 1., Kind::Angle);
            if star {
                // Rows of them that take turns, and one on top.
                for (row, (up, many)) in [(-0.62f32, 8usize), (0., 8), (0.62, 8)].iter().enumerate() {
                    for i in 0..*many {
                        let t = (i as f32 + 0.5 * (row % 2) as f32) / *many as f32 * TAU;
                        let d = [up.cos() * t.cos(), up.cos() * t.sin(), up.sin()];
                        let p = add(mid, mul(d, r * 0.985));
                        let b = if fine == 2 { "Brass" } else { head };
                        o.of(b).turned(p, d, [0., 0., 1.], &[[r * 0.262, -r * 0.075], [r * 0.262, -r * 0.018], [r * 0.246, r * 0.030], [r * 0.206, r * 0.070], [r * 0.165, r * 0.085]], a.many(24, 8), 1., Kind::Soft(0));
                        pyramid(o.of(head), add(p, mul(d, r * 0.06)), d, [0., 0., 1.], r * 0.200, r * 0.78, if fine == 0 { 6 } else { 4 });
                    }
                }
                o.of(if fine == 2 { "Brass" } else { head }).turned([0., 0., c + r * 0.985], [0., 0., 1.], [1., 0., 0.], &[[r * 0.36, -r * 0.09], [r * 0.36, -r * 0.02], [r * 0.32, r * 0.04], [r * 0.26, r * 0.085], [r * 0.20, r * 0.10]], a.many(28, 8), 1., Kind::Soft(0));
                pyramid(o.of(head), [0., 0., c + r * 1.02], [0., 0., 1.], [1., 0., 0.], r * 0.22, r * 1.35, if fine == 0 { 6 } else { 4 });
            } else {
                // Lobes in relief, and knobs where they cross.
                let many = a.n("flanges").round() as usize;
                for (up, off) in [(0f32, 0.), (0.72, 0.5), (-0.72, 0.5)] {
                    for i in 0..many {
                        let t = (i as f32 + off) / many as f32 * TAU;
                        let d = [up.cos() * t.cos(), up.cos() * t.sin(), up.sin()];
                        let p = add(mid, mul(d, r * 0.98));
                        let g = r * if up == 0. { 0.27 } else { 0.21 };
                        if fine == 0 { pyramid(o.of(head), p, d, [0., 0., 1.], g, g * 0.80, 4) } else {
                            o.of(if fine == 2 { "Brass" } else { head }).turned(p, d, [0., 0., 1.], &{ let sag = r - (r * r - (g * 1.16).powi(2)).max(0.).sqrt(); [[g * 1.16, -sag - 0.002], [g * 1.17, -sag * 0.75 + 0.0012], [g * 1.08, -sag * 0.4 + 0.0026], [g * 0.94, 0.0034], [g * 0.80, 0.0030]] }, a.many(28, 8), 1., Kind::Soft(0));
                            pyramid(o.of(head), add(p, mul(d, 0.0016)), d, [0., 0., 1.], g * 0.82, g * 0.95, 4);
                        }
                    }
                }
                if fine > 0 {
                    // Ribs from its collar to its crown, between the studs of its middle row.
                    let b = o.of(if fine == 2 { "Brass" } else { head });
                    for i in 0..many {
                        let t = (i as f32 + 0.5) / many as f32 * TAU;
                        let l: Vec<V3> = steps(-1.30, 1.30, a.many(18, 7)).iter().map(|u| add(mid, mul([u.cos() * t.cos(), u.cos() * t.sin(), u.sin()], r * 1.004))).collect();
                        b.bar(&l, &|_| r * 0.045, 6);
                    }
                }
                let t = o.of(if fine == 0 { head } else { trim });
                t.turned([0., 0., c + r * 0.975], [0., 0., 1.], [1., 0., 0.], &smooth(&knob(r * 0.22, r * 0.62), a.many(3, 1)), a.many(44, 8), 1., Kind::Soft(0));
            }
            if fine > 0 { h.with(|s| langets(o, s, a, c - r - 0.010, c - r - 0.010 - long * 0.15, q * 0.55, 0.017)) }
        }
    }
    if fine == 2 && kind != "club" { h.with(|s| band(o.of("Brass"), s, foot - banded, a, 2)) }
    o.hands(two.then_some(-long * 0.12));
    o.point("strike", super::ROOT, [r, 0., c], [0.; 3]);
}

fn hammer(a: &Arm, o: &mut Make) {
    let (long, thick, head, face, kind, fine) = (a.n("long"), a.n("thick"), a.n("head"), a.n("face") / 2., a.kind.as_str(), a.fine());
    let two = long > 0.85;
    let low = if two { -long * 0.27 } else { -long * 0.17 };
    let high = low + long;
    let block = matches!(kind, "maul" | "mallet");
    let top = a.w("top");
    let tall = if block { face } else { face * 1.05 };
    let at = high - tall - if block { 0.022 } else { 0.012 };
    let swell = |z: f32| -> f32 { let k = ((z - low) / long).clamp(0., 1.); 1. + 0.12 * (1. - ease(k / 0.05)) - 0.06 * (PI * k).sin() };
    let hold = if a.w("wrap") == "none" { vec![] } else if two { vec![[low + 0.05, low + 0.05 + long * 0.14], [-0.07, long * 0.13]] } else { vec![[-0.055, 0.080]] };
    let down = long * if fine == 0 { 0.13 } else if fine == 1 { 0.19 } else { 0.22 };
    let over = if top == "none" { high } else { at + tall * 0.6 };
    let h = Haft { swell: &swell, hold, head: at - tall - if kind == "mallet" { 0. } else { down.min(0.3) - if fine == 2 { 0.002 } else { 0. } }, ..Haft::new(a, low, over, thick) };
    h.draw(a, o);
    h.foot(a, o, if kind == "lucerne" { 0.09 } else { 0. });
    let (rx, ry) = (h.rx * swell(at), h.ry * swell(at));
    let n = a.many(48, 10);
    let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
    let y = [0f32, 1., 0.];
    let body = |m: &mut Body, rows: &[(f32, f32, f32, f32)]| {
        // (x, half through, half up, corner): sections along x, each step an edge by its angle.
        let l: Vec<V3> = rows.iter().map(|r| [r.0, 0., at]).collect();
        let far: Vec<f32> = std::iter::once(0.).chain(rows.windows(2).scan(0f32, |s, w| { *s += (w[1].0 - w[0].0).abs(); Some(*s) })).collect();
        let whole = far[far.len() - 1];
        m.sweep(&l, y, &|k| { let i = far.iter().enumerate().min_by(|p, q| (p.1 / whole - k).abs().total_cmp(&(q.1 / whole - k).abs())).map_or(0, |x| x.0); boxed(rows[i].1, rows[i].2, rows[i].3) }, Kind::Angle, true);
    };
    if block {
        let l = head / 2.;
        let wood = kind == "mallet";
        let m = o.of(if wood { "Block" } else { "Steel" });
        let (f, c) = (face, face * if wood { 0.42 } else { 0.24 });
        let e = 0.005f32;
        // A barrel of wood, its ends beaten round; how thick it is there.
        let barrel = |x: f32| f * (1.04 - 0.04 * (x / l).powi(2));
        if wood { let mut r: Vec<(f32, f32, f32, f32)> = vec![(-l, f - e * 2.2, f - e * 2.2, c), (-l + e * 0.5, f - e * 0.9, f - e * 0.9, c)]; r.extend(steps(-l + e * 1.6, l - e * 1.6, 12).iter().map(|x| (*x, barrel(*x), barrel(*x), c))); r.extend([(l - e * 0.5, f - e * 0.9, f - e * 0.9, c), (l, f - e * 2.2, f - e * 2.2, c)]); body(m, &r) } else {
            // Two broad faces, a waist cut in between them and the eye.
            let w = f * 0.86;
            body(m, &[(-l, f * 0.90, f * 0.90, c), (-l + f * 0.12, f, f, c), (-l + f * 0.62, f, f, c), (-l + f * 0.74, w, w, c), (-l * 0.18 - f * 0.22, w, w, c), (l * 0.18 + f * 0.22, w, w, c), (l - f * 0.74, w, w, c), (l - f * 0.62, f, f, c), (l - f * 0.12, f, f, c), (l, f * 0.90, f * 0.90, c)]);
        }
        // Bands of iron or brass round it.
        let t = 0.0042f32;
        let belts: Vec<f32> = if wood { match fine { 0 => vec![-l * 0.74, l * 0.74], 1 => vec![-l * 0.80, -l * 0.34, l * 0.34, l * 0.80], _ => vec![-l * 0.76, -l * 0.42, l * 0.42, l * 0.76] } } else { vec![] };
        for x in &belts {
            let q = o.of(trim);
            let g = barrel(x.abs() - 0.014);
            body(q, &[(x - 0.0142, g - 0.003, g - 0.003, c), (x - 0.014, g + t * 0.7, g + t * 0.7, c), (x - 0.0125, g + t, g + t, c), (x + 0.0125, g + t, g + t, c), (x + 0.014, g + t * 0.7, g + t * 0.7, c), (x + 0.0142, g - 0.003, g - 0.003, c)]);
            for (sy, sz) in [(1f32, 0.), (-1., 0.), (0., 1.), (0., -1.)] { for d in [-0.45f32, 0.45] {
                let p = [*x, sy * (g + t) + if sy == 0. { d * f } else { 0. }, at + sz * (g + t) + if sz == 0. { d * f } else { 0. }];
                o.of(if fine == 0 { "Iron" } else { "Steel" }).dome(p, [0., sy, sz], 0.0052, 0.0034, a.many(10, 6));
            } }
        }
        if !wood && fine > 0 {
            // Studs or stones on its cheeks.
            for s in [-1f32, 1.] {
                let w = f * 0.86;
                let b = o.of("Brass");
                b.turned([0., s * w, at], [0., s, 0.], [0., 0., 1.], &[[f * 0.46, -0.002], [f * 0.46, 0.0026], [f * 0.41, 0.0044], [f * 0.33, 0.0044], [f * 0.30, 0.0020]], a.many(36, 14), 1., Kind::Angle);
                if fine == 2 { o.of("Gem").gem([0., s * (w + 0.0012), at], [0., s, 0.], [f * 0.29; 2], f * 0.20, true) } else { o.of("Steel").turned([0., s * w, at], [0., s, 0.], [0., 0., 1.], &[[f * 0.31, 0.], [f * 0.30, 0.0024], [f * 0.18, 0.0052], [0., 0.0062]], a.many(28, 12), 1., Kind::Soft(0)) }
                for sx in [-1f32, 1.] { for (dx, dz) in [(0.62f32, 0.5f32), (0.62, -0.5)] { o.of("Brass").dome([sx * (l - f * 0.37), s * f, at + dz * f * dx], [0., s, 0.], f * 0.055, f * 0.035, a.many(12, 6)) } }
            }
        }
        if wood && fine == 2 {
            // Shod at both ends, and a plate engraved on each cheek under a rim of brass.
            for s in [-1f32, 1.] {
                let e = |x: f32| s * x;
                let rows = [(e(l - 0.0130), f * 0.96, f * 0.96, c), (e(l - 0.0125), f * 1.045, f * 1.045, c), (e(l - 0.0010), f * 1.045, f * 1.045, c), (e(l + 0.0025), f * 1.00, f * 1.00, c), (e(l + 0.0045), f * 0.90, f * 0.90, c)];
                body(o.of("Steel"), &rows);
                let (hx, hz) = (l * 0.42 - 0.022, f * 0.52);
                let y0 = barrel(0.) + 0.0002;
                let eased = Some(Side::eased(0.0014));
                Plate { at: &|u, v| [(u - 0.5) * 2. * hx, at + (v - 0.5) * 2. * hz], half: &|_, _| 0.0030, us: steps(0., 1., 4), vs: steps(0., 1., 4), sides: [eased; 4], room: Some([0., 1.]), leaf: 0., kin: 0 }.draw(o.of("Blade"), &|p| [p[0], p[1] + s * y0, p[2]]);
                for (sx, sz) in [(1f32, 1f32), (-1., 1.), (-1., -1.), (1., -1.)] { o.of("Brass").dome([sx * (hx + 0.0005), s * (y0 + 0.0026), at + sz * (hz + 0.0005)], [0., s, 0.], 0.0062, 0.0040, a.many(16, 8)) }
            }
        }
        if wood { o.of("Iron").sweep(&line([0., 0., at - f * 1.12], [0., 0., at - f * 0.98], 1), y, &|_| boxed(ry * 2.0, rx * 2.0, 0.004), Kind::Angle, true) }
        if !wood && fine == 2 {
            // Plaques to engrave on its cheeks, and a brass line round each end.
            let w = f * 0.86;
            for s in [-1f32, 1.] { for sx in [-1f32, 1.] {
                let (x0, x1, hz) = (f * 0.50, l - f * 0.80, w * 0.66);
                let at2 = |u: f32, v: f32| -> V2 { [sx * mix(x0, x1, u), at + (v - 0.5) * 2. * hz] };
                let eased = Some(Side::eased(0.0014));
                Plate { at: &at2, half: &|_, _| 0.0022, us: steps(0., 1., 4), vs: steps(0., 1., 4), sides: [eased; 4], room: Some([0., 1.]), leaf: 0., kin: 0 }.draw(o.of("Blade"), &|p| [p[0], p[1] + s * (f * 0.86 + 0.0012), p[2]]);
            } }
            for x in [-l + f * 0.37, l - f * 0.37] { body(o.of("Brass"), &[(x - 0.010, f * 1.00, f * 1.00, c), (x - 0.009, f * 1.035, f * 1.035, c), (x + 0.009, f * 1.035, f * 1.035, c), (x + 0.010, f * 1.00, f * 1.00, c)]) }
        }
    } else {
        let f = face;
        let eye = ry + 0.0058;
        let g = (f * 0.60).max(eye * 0.92);
        // A square neck that spreads to its face.
        let m = o.of("Steel");
        let c = f * 0.20;
        let x0 = rx + 0.0055;
        // Its neck has a groove its band lies in.
        body(m, &[(-x0, eye * 0.90, f * 0.92, c), (-x0 + 0.0015, eye, f, c), (x0 - 0.0015, eye, f, c), (x0, eye * 0.92, f * 0.94, c), (x0 + 0.004, g, g, g * 0.28), (head * 0.60, g * 0.96, g * 0.96, g * 0.28), (head * 0.625, g * 0.88, g * 0.88, g * 0.28), (head * 0.70, g * 0.88, g * 0.88, g * 0.30), (head * 0.725, g * 1.00, g * 1.00, g * 0.30), (head * 0.80, f * 0.98, f * 0.98, f * 0.24)].iter().copied().chain(if kind == "lucerne" { vec![(head * 0.86, f, f, f * 0.24)] } else { vec![(head * 0.95, f, f, f * 0.24), (head, f * 0.90, f * 0.90, f * 0.24)] }).collect::<Vec<_>>());
        // Teeth that fill it; or four prongs that part from it, each to a chisel's edge.
        for (sy, sz) in [(1f32, 1f32), (-1., 1.), (-1., -1.), (1., -1.)] {
            if kind == "lucerne" {
                // One block split in four: they go on from it, flush, and the slots between them have round bottoms.
                let (x1, t) = (head * 0.86 - 0.0004, head * 0.74);
                let ks: Vec<f32> = steps(0., 1., a.many(30, 8)).iter().map(|k| k.powf(1.5)).collect();
                let gap = |k: f32| 0.0006 + f * 0.40 * ((k - 0.10) / 0.90).max(0.).powf(0.56);
                let out = |k: f32| f * mix(0.998, 1.07, ease((k - 0.05) / 0.6));
                let l: Vec<V3> = ks.iter().map(|k| { let q = (out(*k) + gap(*k)) / 2.; [x1 + t * k, sy * q, at + sz * q] }).collect();
                m.sweep(&l, y, &|k| {
                    let k = ks[ks.iter().enumerate().min_by(|a, b| (a.1 - k).abs().total_cmp(&(b.1 - k).abs())).map_or(0, |x| x.0)];
                    let w = (out(k) - gap(k)) / 2. * if k > 0.62 { 1. - 0.90 * ((k - 0.62) / 0.38).powf(1.25) } else { 1. };
                    // Outside its corner is the block's own; inside they are nearly sharp.
                    let (co, ci) = ((f * 0.24).min(w * 0.55), w * mix(0.03, 0.30, ease((k - 0.08) / 0.3)));
                    let cut = |cy: f32, cz: f32| if cy == sy && cz == sz { co } else { ci };
                    let [a, b, c, d] = [cut(1., 1.), cut(-1., 1.), cut(-1., -1.), cut(1., -1.)];
                    vec![[w, -w + d], [w, w - a], [w - a, w], [-w + b, w], [-w, w - b], [-w, -w + c], [-w + c, -w], [w - d, -w]]
                }, Kind::Angle, true);
            } else {
                let q = f * 0.450;
                m.turned([head - 0.0004, sy * q, at + sz * q], [1., 0., 0.], unit([0., 1., 1.]), &[[q * 1.27, -0.004], [q * 1.27, 0.], [q * 0.10, f * 0.56], [0., f * 0.60]], 4, 1., Kind::Hard);
            }
        }
        // Its beak: four-sided, bent a little down.
        let b = a.n("beak");
        if b > 0.01 {
            let l: Vec<V3> = (0..=a.many(14, 5)).map(|i| { let x = i as f32 / a.many(14, 5) as f32; [-x0 * 0.7 - b * x, 0., at + f * 0.10 - b * 0.26 * x.powf(2.1)] }).collect();
            m.sweep(&l, y, &|k| { let w = (1. - k.powf(1.25)).max(0.012); let (p, q) = (eye * 0.80 * w, f * 0.80 * w); vec![[p, 0.], [p * 0.2, q], [-p * 0.2, q], [-p, 0.], [-p * 0.2, -q], [p * 0.2, -q]] }, Kind::Hard, true);
            if fine == 2 {
                // Gold let in along the ridge on each side of it.
                for s in [-1f32, 1.] { let j = steps(0.04, 0.84, a.many(14, 5)); let p = |x: f32| -> V3 { let w = (1. - x.powf(1.25)).max(0.012); [-x0 * 0.7 - b * x, s * eye * 0.80 * w, at + f * 0.10 - b * 0.26 * x.powf(2.1)] }; let l: Vec<V3> = j.iter().map(|x| p(*x)).collect(); o.of("Brass").bar(&l, &|k| 0.0017 * (1. - k.powi(2)).max(0.12), 8) }
            }
            if fine > 0 { o.of("Brass").sweep(&[[-x0 - 0.010, 0., at + f * 0.10], [-x0 - 0.003, 0., at + f * 0.10]], y, &|_| boxed(eye * 0.92, f * 0.94, f * 0.24), Kind::Angle, true) }
        }
        if fine > 0 { let q = o.of("Brass"); body(q, &[(head * 0.626, g * 0.86, g * 0.86, g * 0.28), (head * 0.630, g * 1.03, g * 1.03, g * 0.31), (head * 0.640, g * 1.09, g * 1.09, g * 0.33), (head * 0.686, g * 1.09, g * 1.09, g * 0.33), (head * 0.696, g * 1.03, g * 1.03, g * 0.31), (head * 0.699, g * 0.86, g * 0.86, g * 0.28)]) }
        if fine == 2 { for s in [-1f32, 1.] {
            set(o, a, [0., s * eye, at], [0., s, 0.], f * 0.40, 0.006);
            // A plate engraved on each cheek of its neck.
            let (xa, xb) = (x0 + 0.0055, head * 0.605);
            let eased = Some(Side::eased(0.0008));
            Plate { at: &|u, v| [mix(xa, xb, u), at + (v - 0.5) * 1.48 * g], half: &|_, _| 0.0016, us: steps(0., 1., 4), vs: steps(0., 1., 4), sides: [eased; 4], room: Some([0., 1.]), leaf: 0., kin: 0 }.draw(o.of("Blade"), &|p| [p[0], p[1] + s * (g * 0.98 + 0.0002), p[2]]);
        } }
    }
    h.with(|s| {
        if kind != "mallet" {
            langets(o, s, a, at - tall * 0.94, at - tall * 0.94 - down.min(0.30), rx * 0.60, 0.);
            if fine == 2 { band(o.of("Brass"), s, at - tall - down.min(0.30) - 0.016, a, 2) }
        }
        let z = if kind == "maul" { at + face * 0.855 } else if block { at + tall } else { at + face };
        match top {
            "spike" => {
                let m = o.of("Steel");
                m.turned([0., 0., z], [0., 0., 1.], [1., 0., 0.], &[[rx * 1.18, -0.002], [rx * 1.24, 0.002], [rx * 1.16, 0.005], [rx * 0.98, 0.0085], [rx * 0.80, 0.0105], [rx * 0.60, 0.0115]], n, ry / rx, Kind::Angle);
                spike(m, &line([0., 0., z + 0.004], [0., 0., z + 0.012 + if kind == "lucerne" { 0.24 } else { 0.085 }], 12), [1., 0., 0.], [rx * 0.66, ry * 0.72], 0.15);
            }
            "cap" => { let r = rx * 1.35; o.of(trim).turned([0., 0., z], [0., 0., 1.], [1., 0., 0.], &smooth(&[[r * 1.16, -0.006], [r * 1.20, 0.001], [r * 1.10, 0.0050], [r * 0.90, 0.0075], [r * 0.86, 0.0105], [r * 0.92, 0.0140], [r * 0.80, 0.0185], [r * 0.45, 0.0215], [0., 0.0225]], a.many(4, 1)), n, 0.94, Kind::Soft(0)); if fine == 2 { o.of("Gem").gem([0., 0., z + 0.0205], [0., 0., 1.], [r * 0.42; 2], r * 0.34, true) } }
            _ => {}
        }
    });
    o.hands(two.then_some(low + 0.05 + long * 0.07));
    o.point("strike", super::ROOT, [if block { head / 2. } else { head }, 0., at], [0.; 3]);
}
