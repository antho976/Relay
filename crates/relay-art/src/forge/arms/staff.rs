//! Wizards' staffs: a pole or a grown branch, and what is held at its head.

use super::body::{ease, mix, oval, steps, Body, Kind, Lay, Plate, Side, V2};
use super::haft::{band, Haft, STUFFS, WRAPS};
use super::{Arm, Make, Motion, Sort, Table, ROOT};
use relay_mesh::math::{add, cross, len, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

pub static STAFF: Table = Table {
    weapon: "staff",
    nums: &[("long", 0.8, 2.6), ("thick", 0.018, 0.07), ("stone", 0.01, 0.12)],
    words: &[("haft", STUFFS), ("wrap", WRAPS)],
    sorts: &[
        Sort { name: "gnarled", also: &["root", "druid"], nums: &[1.75, 0.040, 0.036], words: &["wood", "leather"] },
        Sort { name: "crook", also: &["shepherd", "spiral"], nums: &[1.80, 0.034, 0.030], words: &["wood", "cord"] },
        Sort { name: "orb", also: &["globe"], nums: &[1.72, 0.030, 0.046], words: &["wood", "leather"] },
        Sort { name: "crystal", also: &["shard"], nums: &[1.70, 0.032, 0.030], words: &["wood", "leather"] },
        Sort { name: "crescent", also: &["moon"], nums: &[1.78, 0.029, 0.030], words: &["wood", "wire"] },
        Sort { name: "quarter", also: &["walking", "plain"], nums: &[1.80, 0.032, 0.020], words: &["wood", "leather"] },
    ],
    make,
};

/// Wandering of a grown thing: -1 to 1, the same for the same place.
fn wander(x: f32, k: f32) -> f32 { (x * 1.0 + k).sin() * 0.55 + (x * 2.3 + k * 1.7).sin() * 0.30 + (x * 4.9 + k * 2.9).sin() * 0.15 }

/// A bar that grew: its line, its breadth along it, bark ridges that run round it slowly.
fn root(o: &mut Body, l: &[V3], r: &dyn Fn(f32) -> f32, n: usize, twist: f32) {
    let side = { let w = unit(sub(l[1], l[0])); unit(cross(w, if w[1].abs() < 0.9 { [0., 1., 0.] } else { [1., 0., 0.] })) };
    o.sweep(l, side, &|k| { let q = r(k); (0..n).map(|i| { let t = i as f32 / n as f32 * TAU; let g = 1. + 0.10 * (t * 3. + k * twist).sin() + 0.06 * (t * 5. - k * twist * 1.4).sin(); [t.cos() * q * g, t.sin() * q * g] }).collect() }, Kind::Soft(0), true);
}

/// A crystal that grows from `at`: six-sided, with a point cut askew.
fn shard(m: &mut Body, at: V3, way: V3, r: f32, long: f32, turn: f32) {
    let w = unit(way);
    let a = unit(cross(w, if w[1].abs() < 0.9 { [0., 1., 0.] } else { [1., 0., 0.] }));
    let b = cross(w, a);
    let ring = |z: f32, q: f32, tilt: f32| -> Vec<V3> { (0..6).map(|i| { let t = turn + i as f32 / 6. * TAU; let q = q * [1., 0.86, 1.08, 0.94, 1.05, 0.9][i]; add(at, add(mul(w, z + tilt * t.cos()), add(mul(a, q * t.cos()), mul(b, q * t.sin())))) }).collect() };
    let tip = add(at, add(mul(w, long), mul(a, r * 0.18)));
    let rows = vec![ring(-r * 0.5, r * 0.80, 0.), ring(long * 0.12, r * 0.98, 0.), ring(long * 0.70, r, r * 0.24), vec![tip; 6]];
    m.patch(&rows, true, Kind::Hard, Lay::Strip, &|p| { let d = sub(p, at); let along = relay_mesh::math::dot(d, w); add(sub(d, mul(w, along)), mul(w, if along > long * 0.7 { r * 0.3 } else { 0. })) });
    m.cap(&rows[0], mul(w, -1.), Kind::Hard);
}

fn make(a: &Arm, o: &mut Make) {
    let (long, thick, stone, kind, fine) = (a.n("long"), a.n("thick"), a.n("stone"), a.kind.as_str(), a.fine());
    let grown = matches!(kind, "gnarled" | "crook");
    // The hand a little over its middle.
    let low = -long * 0.58;
    let head = match kind { "gnarled" => 0.17, "crook" => 0.24, "orb" => stone * 2. + 0.055, "crystal" => 0.20, "crescent" => 0.20, _ => 0.02 };
    let high = low + long - head;
    let wild = if kind == "gnarled" { 0.016f32 } else { 0.007 };
    // Straight where hands go round it.
    let calm = |z: f32| 1. - 0.85 * ease((z + 0.66) / 0.14) * (1. - ease((z - 0.12) / 0.14));
    let cut = kind == "quarter" && fine == 0;
    let mid = |z: f32| -> V2 { if cut { return [0.0075 * (z * 2.3 + 0.4).sin(), 0.0050 * (z * 3.1 + 1.).sin()] }
        if !grown { return [0., 0.] } let k = (ease((z - low) / 0.3) * 0.8 + 0.2) * calm(z); [wild * wander(z * 5.2, 0.6) * k, wild * 0.8 * wander(z * 4.6, 2.9) * k] };
    let swell = |z: f32| -> f32 {
        let k = ((z - low) / (high - low)).clamp(0., 1.);
        if kind == "gnarled" { 0.62 + 0.50 * k * k + 0.09 * wander(z * 19., 1.) + 0.26 * ease((k - 0.86) / 0.10) } else if grown { 0.86 + 0.16 * k + 0.05 * wander(z * 17., 1.) } else { 1.04 - 0.10 * (PI * k).sin() - 0.08 * k }
    };
    // Under the roots that open there its own end is drawn in.
    let under = |z: f32| swell(z) * if kind == "gnarled" { 1. - 0.34 * ease((z - high + 0.050) / 0.050) } else { 1. };
    let hold = if a.w("wrap") == "none" { vec![] } else { vec![[-0.10, 0.12], [-0.53, -0.31]] };
    let h = Haft { mid: &mid, swell: &under, hold: hold.clone(), head: high - if fine == 2 { 0.07 } else { 0. }, knots: if cut { vec![[0.44, 0.8, 0.020, 0.0030], [0.58, 2.9, 0.017, 0.0024], [-0.20, 4.4, 0.019, 0.0028], [-0.76, 1.7, 0.020, 0.0030], [0.24, 5.4, 0.015, 0.0020]] } else { vec![] }, ..Haft::new(a, low, high, thick) };
    let n = a.many(48, 10);
    let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
    if grown {
        // Knots and ridges that go round it as it grew.
        let round = a.many(if kind == "gnarled" { 28 } else { 20 }, 8);
        let deep = if kind == "gnarled" { 0.0032f32 } else { 0.0010 };
        h.with(|s| {
            let zs = steps(low, high, a.many(130, 24));
            s.draw(o.of("Wood"), &zs, round, &|z, t| {
                let k = 1. - 0.8 * if hold.iter().any(|h| z > h[0] - 0.02 && z < h[1] + 0.02) { 1. } else { 0. };
                let ridge = (t * 3. + z * 9.).sin().abs().powf(0.7) - 0.6 + 0.5 * (t * 5. - z * 13.).sin();
                // A few knots, each at its place.
                let knot: f32 = (0..9).map(|i| { let (kz, kt) = (mix(low, high, (i as f32 * 0.618 + 0.21).fract()), i as f32 * 2.4); let (dz, dt) = ((z - kz) / 0.020, ((t - kt + PI).rem_euclid(TAU) - PI) / 0.55); let q = (dz * dz + dt * dt).sqrt(); (1. - ease(q / 1.6)) * 1.6 - (1. - ease(q / 0.55)) * 1.3 }).sum();
                // Its top goes in under what grows over it.
                let under = match kind { "gnarled" => h.rx * 0.62 * ease((z - high + 0.085) / 0.085), "crook" => h.rx * 0.40 * ease((z - high + 0.030) / 0.026), _ => 0. };
                k * (deep * ridge + if kind == "gnarled" { 0.0030 } else { 0.0014 } * knot) - under
            });
            for q in &hold {
                let g = o.of(if a.w("wrap") == "wire" { "Wire" } else { "Grip" });
                g.held = 0.75;
                s.grip(g, *q, a.w("wrap"), a.d() * 0.72);
                for z in *q { if fine == 0 { let c = o.of("Grip"); for k in [-1f32, 1.] { s.bead(c, z + k * 0.0026, 0.0026, n) } } else { band(o.of(trim), s, z, a, fine) } }
            }
        });
    } else { h.draw(a, o) }
    h.foot(a, o, 0.);
    let top = { let [x, y] = mid(high); [x, y, high] };
    let r0 = h.rx * swell(high);
    let y = [0f32, 1., 0.];
    let up = [0f32, 0., 1.];
    let mut gem: Option<V3> = None;
    match kind {
        "gnarled" => {
            // Roots climb the pole, wind round one another, and open into a hand that closes over a stone.
            let c = add(top, [0., 0., 0.088]);
            let many = 6;
            for i in 0..many {
                let t = i as f32 / many as f32 * TAU + 0.35;
                let w = wander(i as f32 * 3.1, 0.4);
                // Every other one presses on it.
                let near = if i % 2 == 1 { 0.66f32 } else { 1. };
                let q = stone * 1.16 + 0.004;
                let climb = [0.345f32, 0.18, 0.28, 0.13, 0.32, 0.22][i % 6];
                let turn = 4.6f32;
                let mut l: Vec<V3> = Vec::new();
                let m = a.many((climb / 0.022) as usize, 4);
                for k in 0..=m {
                    let k = k as f32 / m as f32;
                    let z = high - climb * (1. - k) - 0.006;
                    let g = t - turn * (1. - k) * climb * 2.2 + 0.25 * wander(z * 11., i as f32 * 1.9);
                    let on = mix(0.80, 0.98, ease(k * 3.)) * mix(1., 0.72, ease((k - 0.8) / 0.2));
                    let [x, y] = mid(z);
                    l.push([x + h.rx * swell(z) * on * g.cos(), y + h.ry * swell(z) * on * g.sin(), z]);
                }
                let (d, e) = ([t.cos(), t.sin(), 0.], [-t.sin(), t.cos(), 0.]);
                let hand = crate::forge::loft::curve(&[l[l.len() - 1], add(c, add(mul(d, q * 0.98), add(mul(e, 0.005 * w), [0., 0., -stone * 0.95]))), add(c, add(mul(d, q * 1.16 * near), add(mul(e, 0.012), [0., 0., -stone * 0.05]))), add(c, add(mul(d, q * 0.98 * near), add(mul(e, 0.019), [0., 0., stone * (0.90 + 0.2 * w)]))), add(c, add(mul(d, q * (0.52 + 0.2 * w.abs())), add(mul(e, 0.018), [0., 0., stone * (1.62 + 0.4 * w)]))), add(c, add(mul(d, q * (0.42 + 0.45 * w.abs())), add(mul(e, 0.004), [0., 0., stone * (2.2 + 0.7 * w)])))], a.many(7, 3));
                l.extend(hand.into_iter().skip(1));
                // One strand from the pole to its tip: no corner where it leaves the others.
                let whole: f32 = l.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
                let up: f32 = l[..=m].windows(2).map(|w| len(sub(w[1], w[0]))).sum();
                let before = up / whole;
                let many = a.many((whole / 0.011) as usize, 12);
                let mut l = crate::forge::loft::even(&l, many);
                for _ in 0..a.many(14, 3) { let was = l.clone(); for j in 1..many - 1 { l[j] = add(mul(was[j], 0.5), mul(add(was[j - 1], was[j + 1]), 0.25)) } }
                let thick = |k: f32| r0 * if k < before { mix(0.10, 0.55, ease(k / before * 1.15)) } else { let x = (k - before) / (1. - before); mix(0.55, 0.035, x) * (1. + 0.10 * (x * 21. + i as f32).sin()) };
                if fine > 0 {
                    // Shod in metal to their tips.
                    let from = l.len() - (l.len() / 5).max(3);
                    let far: Vec<f32> = std::iter::once(0.).chain(l.windows(2).scan(0f32, |s, w| { *s += len(sub(w[1], w[0])); Some(*s) })).collect();
                    let from_k = far[from] / far[far.len() - 1];
                    let t = &l[from..];
                    o.of("Brass").bar(t, &|k| { let k = mix(from_k, 1., k); thick(k) * 1.10 + 0.0007 }, a.many(12, 6));
                    let w = unit(sub(t[1], t[0]));
                    o.of("Brass").bar(&[sub(t[0], mul(w, 0.0015)), add(t[0], mul(w, 0.0035))], &|_| thick(from_k) * 1.25 + 0.0010, a.many(14, 7));
                }
                root(o.of("Wood"), &l, &thick, a.many(12, 6), 9.);
            }
            // The heart of the wood between them.
            o.of("Wood").turned(add(top, [0., 0., -0.004]), up, [1., 0., 0.], &[[r0 * 0.30, -0.012], [r0 * 0.56, 0.004], [r0 * 0.50, 0.018], [r0 * 0.60, 0.034], [r0 * 0.62, 0.042], [r0 * 0.44, 0.047], [0., 0.047]], n, 1., Kind::Soft(0));
            gem = Some(c);
            // Bands that hold the split.
        }
        "crook" => {
            // One turn and a half, thinner to its end.
            let rr = head * 0.46;
            let c = add(top, [rr * 0.62, 0., head - rr]);
            let mut p = vec![{ let [x, y] = mid(high - 0.050); [x, y, high - 0.050] }, { let [x, y] = mid(high - 0.020); [x, y, high - 0.020] }, add(top, [-0.002, 0., 0.022])];
            let m = 20;
            for i in 0..=m { let k = i as f32 / m as f32; let t = PI * 1.10 - k * TAU * 1.42; let q = rr * mix(1., 0.24, k.powf(0.85)); p.push(add(c, [q * t.cos(), 0.004 * (k * 9.).sin(), q * t.sin()])) }
            let mut l = crate::forge::loft::even(&crate::forge::loft::curve(&p, 6), a.many(100, 30));
            // No corner where its stem goes over into the turn.
            for _ in 0..a.many(24, 4) { let was = l.clone(); for j in 1..l.len() / 3 { l[j] = add(mul(was[j], 0.5), mul(add(was[j - 1], was[j + 1]), 0.25)) } }
            // Slim in its ferrule, as thick as the pole when it has left that.
            let joint = 0.046 / l.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
            // Buds and a ridge down its back, as a fern uncurls.
            root(o.of("Wood"), &l, &|k| r0 * mix(1.04, 0.24, ((k - 0.06) / 0.94).max(0.).powf(1.1)) * mix(0.86, 1., ease((k - joint) / 0.045)) * (1. + 0.035 * (k * 43.).sin() * (k * 17.).sin()), a.many(20, 8), 20.);
            if fine > 0 {
                // Thorns of metal along its outer side.
                let many = if fine == 2 { 9 } else { 5 };
                for i in 0..many {
                    let at = 0.16 + 0.60 * i as f32 / (many - 1) as f32;
                    let j = (at * (l.len() - 1) as f32) as usize;
                    let (q, w) = (l[j], unit(sub(l[j + 1], l[j - 1])));
                    let out = unit(sub(q, c));
                    let r = r0 * mix(1.04, 0.24, ((at - 0.06) / 0.94).powf(1.1));
                    // Round, on a swelling of its own, and leaning the way the wood grew.
                    let b = add(q, mul(out, r * 0.80));
                    let to = |o: f32, f: f32| add(b, add(mul(out, r * o), mul(w, r * f)));
                    let l = crate::forge::loft::curve(&[to(-0.12, -0.02), to(0.34, 0.08), to(0.70, 0.48), to(0.90, 1.05), to(0.96, 1.70)], a.many(5, 2));
                    o.of("Brass").bar(&l, &|k| r * (0.27 * (1. - k).powf(0.85) + 0.018 + 0.24 * (1. - ease(k / 0.24))), a.many(14, 7));
                }
            }
            let e = l[l.len() - 1];
            o.of(trim).turned(e, unit(sub(e, l[l.len() - 3])), y, &[[r0 * 0.26, -0.022], [r0 * 0.37, -0.0205], [r0 * 0.40, -0.0180], [r0 * 0.33, -0.0155], [r0 * 0.33, -0.0040], [r0 * 0.42, -0.0010], [r0 * 0.42, 0.0030], [r0 * 0.26, 0.0068], [0., 0.0080]], a.many(28, 8), 1., Kind::Angle);
            gem = Some(add(e, [0., 0., -stone * 0.05]));
            h.with(|s| { 
                // A ferrule over the joint, on both of them.
                let r = 0.0042;
                s.collar(o.of(trim), high - 0.058, &[[-0.001, 0.], [r * 0.7, 0.0004], [r * 1.35, 0.0020], [r * 1.35, 0.0050], [r, 0.0072], [r, 0.0388], [r * 1.35, 0.0410], [r * 1.35, 0.0440], [r * 1.1, 0.0456], [r * 0.4, 0.0466], [-0.0060, 0.0458]], n, Kind::Angle);
                if fine > 0 { band(o.of(trim), s, high - 0.084, a, fine) }
             });
        }
        "orb" => {
            let c = add(top, [0., 0., 0.040 + stone]);
            let m = o.of(if fine == 0 { "Iron" } else { "Brass" });
            let q = r0;
            m.turned(top, up, [1., 0., 0.], &[[q * 0.98, -0.034], [q * 1.16, -0.032], [q * 1.24, -0.026], [q * 1.10, -0.019], [q * 1.06, -0.006], [q * 1.30, 0.], [q * 1.34, 0.006], [q * 0.94, 0.014], [q * 0.80, 0.020], [q * 1.20, 0.030], [stone * 0.50, 0.0385], [stone * 0.66, 0.0440], [stone * 0.68, 0.0465], [stone * 0.64, 0.0482], [stone * 0.30, 0.0430]], n, 1., Kind::Angle);
            // Claws that close over it.
            let many = if fine == 0 { 4 } else { 6 };
            let claw = |k: f32| mix(0.0074, 0.0014, k.powf(1.5)) * (0.45 + 0.55 * ease(k / 0.22)) * (stone / 0.046).sqrt();
            for i in 0..many {
                let t = (i as f32 + 0.5) / many as f32 * TAU;
                let d = [t.cos(), t.sin(), 0.];
                let l: Vec<V3> = (0..=a.many(16, 6)).map(|k| { let k = k as f32 / a.many(16, 6) as f32; let g = -1.46 + 2.20 * k; let q = stone + claw(k) * 0.36 + 0.022 * stone * (1. - k).powi(4); add(c, add(mul(d, q * g.cos()), [0., 0., q * g.sin()])) }).collect();
                m.sweep(&l, cross(d, up), &|k| { let w = claw(k); vec![[w, -w * 0.4], [w, w * 0.2], [0., w * 0.72], [-w, w * 0.2], [-w, -w * 0.4]] }, Kind::Soft(0), true);
                if fine == 2 { m.dome(l[l.len() - 1], unit(add(d, [0., 0., 0.8])), 0.0044, 0.0040, 8) }
            }
            if fine == 2 {
                // A ring round its middle.
                let l: Vec<V3> = (0..=48).map(|i| { let t = i as f32 / 48. * TAU; add(c, [stone * 1.12 * t.cos(), stone * 1.12 * t.sin(), 0.]) }).collect();
                m.sweep(&l, up, &|_| oval(0.0040, 0.0018, 1., 8), Kind::Soft(0), false);
            }
            o.on("stone", "Gem").turned(c, up, [1., 0., 0.], &(0..=a.many(24, 10)).map(|i| { let t = PI * i as f32 / a.many(24, 10) as f32; [if i == 0 || i == a.many(24, 10) { 0. } else { stone * t.sin() }, -stone * t.cos()] }).collect::<Vec<_>>(), a.many(44, 14), 1., Kind::Soft(0));
            // What is seen in it: a slow whirl of light, leaning over to whoever looks.
            let core = o.on("stone", "Core");
            let lean = |r: f32, t: f32, z: f32| -> V3 { let (s, q) = (0.62f32).sin_cos(); let p = [r * t.cos(), r * t.sin(), z]; add(c, [p[0], p[1] * q - p[2] * s, p[1] * s + p[2] * q]) };
            core.turned(c, up, [1., 0., 0.], &(0..=a.many(8, 4)).map(|i| { let n = a.many(8, 4); let t = PI * i as f32 / n as f32; [if i == 0 || i == n { 0. } else { stone * 0.085 * t.sin() }, -stone * 0.085 * t.cos()] }).collect::<Vec<_>>(), a.many(14, 8), 1., Kind::Soft(0));
            for arm in 0..14 {
                // Two arms of it, each of many threads that drift apart as they go out.
                let i = arm as f32;
                let (from, far) = ((arm % 2) as f32 * PI + 0.62 * wander(i * 2.7, 0.3), mix(0.34, 0.66, (i * 0.618).fract()));
                let l: Vec<V3> = (0..=a.many(18, 8)).map(|k| { let k = k as f32 / a.many(18, 8) as f32; lean(stone * mix(0.05, far, k.powf(0.9)), from + (3.0 + 0.5 * wander(i * 1.3, 2.)) * k, stone * 0.16 * k * wander(k * 3. + i * 1.9, 1.)) }).collect();
                core.bar(&l, &|k| stone * (0.017 * (1. - k).powf(0.8) + 0.0016), a.many(5, 3));
            }
            for i in 0..a.many(30, 8) { let i = i as f32; let p = lean(stone * mix(0.16, 0.70, (i * 0.618).fract()), i * 2.4, stone * 0.24 * (i * 1.7).sin()); let r = stone * mix(0.004, 0.013, (i * 0.377).fract().powi(3)); core.turned(p, up, [1., 0., 0.], &[[0., -r], [r, 0.], [0., r]], 5, 1., Kind::Hard) }
            o.joint("stone", ROOT, c);
        }
        "crystal" => {
            let q = r0;
            let m = o.of(if fine == 0 { "Iron" } else { "Brass" });
            m.turned(top, up, [1., 0., 0.], &[[q * 0.98, -0.040], [q * 1.18, -0.038], [q * 1.22, -0.030], [q * 1.08, -0.024], [q * 1.10, -0.004], [q * 1.36, 0.004], [q * 1.68, 0.013], [q * 1.74, 0.017], [q * 1.68, 0.0195], [q * 1.56, 0.0185], [q * 1.24, 0.0100], [q * 0.70, 0.0080], [0., 0.0075]], n, 1., Kind::Angle);
            // Leaves of metal that come up inside its rim and open round the stones.
            let open = |k: f32| q * 1.02 + 0.031 * (PI * k * 0.75).sin().powf(1.7) + 0.020 * k.powf(4.);
            let many = if fine == 0 { 3 } else { 4 };
            for i in 0..many {
                let t = (i as f32 + 0.5) / many as f32 * TAU;
                let (s, c) = t.sin_cos();
                let l = if fine == 0 { 0.085 } else { 0.110 };
                let rows: Vec<Vec<V3>> = (0..=a.many(14, 6)).map(|j| { let k = j as f32 / a.many(14, 6) as f32; let w = 0.0152 * (PI * (0.20 + 0.80 * k.powf(0.86))).sin().max(0.).powf(0.85).max(0.012); let e = mix(1., 0.25, k * k) * mix(0.3, 1., ease(k / 0.3)); let out = open(k); let z = 0.004 + l * k;
                    [(-1f32, -0.0010f32), (-0.80, 0.0006), (-0.26, 0.0012), (-0.10, 0.0030), (0., 0.0040), (0.10, 0.0030), (0.26, 0.0012), (0.80, 0.0006), (1., -0.0010), (0.6, -0.0030), (0., -0.0026), (-0.6, -0.0030)].iter().map(|(x, d)| { let (r, e) = (out + d * e, x * w); add(top, [r * c - e * s, r * s + e * c, z]) }).collect() }).collect();
                m.patch(&rows, true, Kind::Angle, Lay::Strip, &|p| { let z = ((p[2] - top[2] - 0.004) / l).clamp(0., 1.); let out = open(z); [p[0] - top[0] - out * c, p[1] - top[1] - out * s, 0.] });
                m.cap(&rows[rows.len() - 1], up, Kind::Angle);
            }
            let g = o.on("stone", "Gem");
            let b = add(top, [0., 0., 0.010]);
            let r = stone;
            shard(g, b, [0.03, 0.02, 1.], r * 0.78, head * 0.94, 0.3);
            // One between every two leaves, and a few small ones close to the great one.
            for i in 0..many * 2 {
                let t = i as f32 / (many * 2) as f32 * TAU;
                if i % 2 == 1 { continue }
                let odd = [0.62f32, 0.50, 0.57, 0.44][(i / 2) % 4];
                let (s, c) = t.sin_cos();
                shard(g, add(b, [c * r * 0.52, s * r * 0.52, 0.]), [c * 0.42, s * 0.42, 1.], r * mix(0.36, 0.50, (odd - 0.44) / 0.18), head * odd, i as f32 * 0.7);
            }
            o.joint("stone", ROOT, b);
        }
        "crescent" => {
            let q = r0;
            let mat: &'static str = if fine == 0 { "Steel" } else { "Brass" };
            o.of(mat).turned(top, up, [1., 0., 0.], &[[q * 0.98, -0.044], [q * 1.20, -0.042], [q * 1.26, -0.034], [q * 1.08, -0.027], [q * 1.02, -0.008], [q * 1.30, 0.], [q * 1.22, 0.008], [q * 0.74, 0.016], [q * 0.62, 0.024], [q * 0.92, 0.030], [q * 0.80, 0.037], [q * 0.4, 0.040]], n, 1., Kind::Angle);
            let rr = head * 0.48;
            let c = add(top, [0., 0., 0.030 + rr]);
            // Two arcs that meet in points: thick at its foot.
            let arc = |r: f32, dz: f32, g: f32| -> V2 { [r * g.sin(), c[2] + dz - r * g.cos()] };
            let gap = 2.58f32;
            let at = |u: f32, v: f32| -> V2 { let g = (u * 2. - 1.) * gap; let (p, q) = (arc(rr, 0., g), arc(rr * 0.80, rr * 0.13, g * 1.045)); let tip = ease(((u * 2. - 1.).abs() - 0.30) / 0.70) * 0.80; super::body::mix2(super::body::mix2(q, p, tip), p, v) };
            Plate { at: &at, half: &|u, _| mix(0.0058, 0.0016, (u * 2. - 1.).abs().powf(1.6)), us: steps(0., 1., a.many(56, 16)), vs: steps(0., 1., a.many(4, 2)), sides: [Some(Side::eased(0.0008)), Some(Side::eased(0.0008)), Some(Side::eased(0.0018)), Some(Side::sharp(0.0085))], room: (fine > 0).then_some([0.16, 0.84]), leaf: 0., kin: 0 }.draw(o.of("Blade"), &|p| p);
            let g = add(c, [0., 0., rr * 0.10]);
            // Four thin claws come up from the foot of the moon and hold its stone.
            let root = c[2] - rr * 0.68;
            for i in 0..4 {
                let (s, q) = ((i as f32 + 0.5) / 4. * TAU).sin_cos();
                let l = crate::forge::loft::curve(&[[0.004 * q, 0.004 * s, root - 0.006], [0.005 * q, 0.005 * s, root + rr * 0.16], [stone * 0.55 * q, stone * 0.55 * s, g[2] - stone * 0.72], [stone * 0.80 * q, stone * 0.80 * s, g[2] - stone * 0.02], [stone * 0.52 * q, stone * 0.52 * s, g[2] + stone * 0.52]], a.many(5, 2));
                o.of(mat).bar(&l, &|k| mix(0.0030, 0.0011, k), a.many(9, 5));
            }
            o.of(mat).turned([0., 0., root - 0.004], up, [1., 0., 0.], &[[0.0088, 0.], [0.0096, 0.003], [0.0070, 0.007], [0.0056, 0.010], [0.0072, 0.013], [0.0050, 0.017]], a.many(24, 10), 1., Kind::Soft(0));
            gem = Some(g);
        }
        _ => {
            // A walker's: shod at both ends.
            h.with(|s| { let m = o.of(trim); s.sleeve(m, high - 0.034, high - 0.004, 0.0016, n); if fine == 2 { s.pearls(m, high - 0.019, 0.0019, a.many(18, 8)) } });
            if fine > 0 { let q = r0 * 1.02; o.of(trim).turned([top[0], top[1], high - 0.004], up, [1., 0., 0.], &{ let mut p = super::haft::knob(q, q * 2.2); if fine == 1 { let e = p.len() - 2; p.truncate(e); p.extend([[q * 0.62, q * 2.12], [q * 0.44, q * 2.20], [q * 0.22, q * 2.25], [0., q * 2.26]]) } super::body::smooth(&p, 3) }, n, 1., Kind::Soft(0)); if fine == 2 { super::haft::set(o, a, [top[0], top[1], high - 0.004 + q * 2.17], up, q * 0.44, 0.003) } }
        }
    }
    if let Some(c) = gem {
        // A stone cut to two points, or a rough one in a grown staff.
        let g = o.on("stone", "Gem");
        if grown && kind == "gnarled" { shard(g, add(c, [0., 0., -stone * 0.95]), [0.08, 0.05, 1.], stone * 0.78, stone * 2.15, 0.4) } else {
            let q = stone * if kind == "crook" { 0.62 } else { 0.70 };
            g.turned(c, up, [1., 0., 0.], &[[0., -stone * 1.15], [q * 0.92, -stone * 0.24], [q, 0.], [q * 0.92, stone * 0.24], [0., stone * 1.15]], 8, 1., Kind::Hard);
        }
        o.joint("stone", ROOT, c);
        if kind == "crescent" { let turns = (0..=4).map(|i| (i as f64, "stone", [0., 0., 90. * i as f32])).collect(); o.motions.push(Motion { name: "Turn", seconds: 4., turns, slides: Vec::new() }) }
        if kind == "crook" {
            // Held by two caps on the end of the wood.
            for s in [-1f32, 1.] { o.of(trim).turned(add(c, [0., 0., s * stone * 0.62]), [0., 0., s], [1., 0., 0.], &[[stone * 0.36, 0.], [stone * 0.40, 0.0018], [stone * 0.20, stone * 0.50], [0.0010, stone * 0.62]], a.many(16, 8), 1., Kind::Angle) }
        }
    }
    o.hands(Some(-0.42));
    o.point("cast", ROOT, gem.unwrap_or(add(top, [0., 0., head * 0.6])), [0.; 3]);
}
