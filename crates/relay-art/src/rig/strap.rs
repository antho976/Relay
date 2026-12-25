//! The straps that close armour: round the open back of a cuisse, under an arm, from a breastplate to its backplate
//! over the shoulder and at the side, down from a fauld to the tassets it carries. Each is drawn taut over what is
//! there, skin, cloth and plate, and is part of the plate it is riveted to.

use super::harness::Frame;
use super::plate::Made;
use crate::forge::{join, loft::Skin, sheet::HANG};
use crate::recipe::PlateRecipe;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// How far from a strap's middle what it lies on is looked for.
const FAR: f32 = 0.45;

/// One strap: from where to where round what, and what it hangs on.
struct Way {
    /// It lies in the plane through `mid` across `along`, from the one place to the other.
    mid: V3,
    along: V3,
    ends: [V3; 2],
    /// Whether it goes the way round that does not pass this place.
    not: Option<V3>,
    wide: f32,
    buckle: Option<f32>,
    /// Lames of its own plate its two halves go with, or of another plate.
    hang: [On; 2],
    /// Where along it the leather between the two gives, from the one that is all the first's to the one that is all the second's.
    /// Both the same: it does not give.
    split: [f32; 2],
    /// How much farther out than its ends it may go.
    room: f32,
    /// All the way round, from the first of its ends to that again.
    shut: bool,
    /// What it goes with where it is on the far side of the limb, both its ends being the plate's.
    far: Option<On>,
}

#[derive(Clone, Copy, PartialEq)]
pub enum On { Own(usize), Other(usize, usize) }

/// Straps made: their mesh, with each point's lame, and the lames of other plates those past its own are.
pub struct Straps { pub mesh: Mesh, pub other: Vec<(usize, usize)> }

/// A line drawn tight over what is there, and the way out all along it.
fn taut(tris: &[[V3; 3]], w: &Way) -> Option<(Vec<V3>, Vec<V3>)> {
    let n = unit(w.along);
    let flat = |p: V3| { let d = sub(p, w.mid); sub(d, mul(n, dot(d, n))) };
    // Of this limb alone: a chest beside an arm, the other thigh, are none of what it goes round.
    let far = (w.ends.iter().map(|e| len(flat(*e))).fold(0., f32::max) * w.room + 0.02).min(FAR);
    let near: Vec<[V3; 3]> = tris.iter().filter(|t| t.iter().all(|p| dot(sub(*p, w.mid), n).abs() < w.wide * 1.5 + 0.02 && len(flat(*p)) < far)).copied().collect();
    if near.is_empty() { return None }
    let tree = Bvh::new(near);
    let e1 = unit(flat(w.ends[0]));
    let mut e2 = cross(n, e1);
    let turn = |p: V3, e2: V3| -> f32 { let d = flat(p); let a = dot(d, e2).atan2(dot(d, e1)); if a < 0. { a + std::f32::consts::TAU } else { a } };
    let mut whole = turn(w.ends[1], e2);
    let long = match w.not { Some(m) => { let a = turn(m, e2); a < whole } None => whole > std::f32::consts::PI };
    if long { e2 = mul(e2, -1.); whole = std::f32::consts::TAU - whole }
    if w.shut { whole = std::f32::consts::TAU }
    let steps = ((whole / 0.035).ceil() as usize).clamp(10, 180);
    let row = |off: f32| -> Option<Vec<f32>> {
        let c = add(w.mid, mul(n, off));
        let got: Vec<Option<f32>> = (0..=steps).map(|i| {
            let (s, o) = (whole * i as f32 / steps as f32).sin_cos();
            let d = add(mul(e1, o), mul(e2, s));
            tree.ray(add(c, mul(d, far)), mul(d, -1.), far).map(|h| far - h.t)
        }).collect();
        // Tight: no place of it is inside a line between two others.
        let at = |i: usize, r: f32| { let (s, o) = (whole * i as f32 / steps as f32).sin_cos(); [o * r, s * r] };
        let mut hull: Vec<(i64, [f32; 2])> = Vec::new();
        // One that is shut is tight where it meets itself too: half of it once more, before and after.
        let n = steps as i64;
        let more = if w.shut { n / 2 } else { 0 };
        for j in -more..=n + more {
            let i = if w.shut { j.rem_euclid(n) } else { j } as usize;
            let Some(r) = got[i] else { continue };
            let p = at(i, r);
            while hull.len() > 1 {
                let (a, b) = (hull[hull.len() - 2].1, hull[hull.len() - 1].1);
                if (b[0] - a[0]) * (p[1] - b[1]) - (b[1] - a[1]) * (p[0] - b[0]) > 0. { break }
                hull.pop();
            }
            hull.push((j, p));
        }
        if hull.len() < 2 { return None }
        // Read again all along.
        Some((0..=steps).map(|i| {
            let k = hull.partition_point(|h| h.0 <= i as i64).clamp(1, hull.len() - 1);
            let (a, b) = (hull[k - 1].1, hull[k].1);
            let d = at(i, 1.);
            let e = [b[0] - a[0], b[1] - a[1]];
            let x = d[0] * e[1] - d[1] * e[0];
            if x.abs() < 1e-6 { a[0].hypot(a[1]) } else { ((a[0] * e[1] - a[1] * e[0]) / x).clamp(0., FAR) }
        }).collect())
    };
    let h = w.wide * 0.46;
    let rows = [-1f32, -0.5, 0., 0.5, 1.].map(|k| (h * k, row(h * k)));
    let [a, b] = [0usize, 4].map(|k| rows[k].1.clone());
    let (a, b) = (a?, b?);
    let at = |i: usize, r: f32, off: f32| { let (s, o) = (whole * i as f32 / steps as f32).sin_cos(); add(add(w.mid, mul(n, off)), mul(add(mul(e1, o), mul(e2, s)), r)) };
    let ease = |v: Vec<f32>| -> Vec<f32> { let mut v = v; for _ in 0..3 { let was = v.clone(); for i in 1..v.len() - 1 { v[i] = was[i].max((was[i - 1] + 2. * was[i] + was[i + 1]) / 4.) } } v };
    // It lies tilted as the ground under its two edges is, and over all there is between them.
    let mid = ease((0..=steps).map(|i| { let tilt = (b[i] - a[i]) / (2. * h); rows.iter().filter_map(|(o, r)| Some(r.as_ref()?[i] - tilt * o)).fold(0., f32::max) }).collect());
    let line: Vec<V3> = (0..=steps).map(|i| at(i, mid[i], 0.)).collect();
    let up = (0..=steps).map(|i| {
        let along = sub(line[(i + 1).min(steps)], line[i.saturating_sub(1)]);
        let over = sub(at(i, mid[i] + (b[i] - a[i]) / 2., h), at(i, mid[i] - (b[i] - a[i]) / 2., -h));
        let u = unit(cross(along, over));
        if dot(u, sub(line[i], w.mid)) < 0. { mul(u, -1.) } else { u }
    }).collect();
    Some((line, up))
}

/// What was made of one stuff as a plate has it: `on` says which lame a point goes with.
fn stuff(skin: Skin, mat: u32, on: impl Fn(V3) -> f32) -> Mesh {
    let mut m = skin.mesh();
    let faces = m.faces();
    let on: Vec<f32> = m.positions.iter().map(|q| on(*q)).collect();
    m.set_layer(HANG, Domain::Point, Data::F32(Arc::new(on)));
    m.set_layer("mat", Domain::Face, Data::U32(Arc::new(vec![mat; faces])));
    m.set_layer("worn", Domain::Face, Data::U32(Arc::new(vec![0; faces])));
    m.set_layer("rand", Domain::Face, Data::F32(Arc::new(vec![0.; faces])));
    m
}

/// One of a frame's rows, as far down it as asked: its axis, its left edge, its middle and its right edge.
fn row(f: &Frame, v: f32) -> [V3; 4] {
    let x = v.clamp(0., 1.) * (f.rows.len() - 1) as f32;
    let i = (x as usize).min(f.rows.len() - 2);
    std::array::from_fn(|k| lerp(f.rows[i][k], f.rows[i + 1][k], x - i as f32))
}

fn ways(p: &PlateRecipe, made: &Made, plates: &[(&str, &Made)], gorget: bool, k: f32) -> Vec<Way> {
    let wide = |w: f32| w * k;
    let of = |n: &str| plates.iter().position(|x| x.0 == n);
    // Across its open side, `v` down it.
    let round = |lame: usize, v: f32, w: f32| -> Way {
        let f = &made.frames[lame];
        let ([c, l, m, r], [a, ..], [b, ..]) = (row(f, v), row(f, v - 0.12), row(f, v + 0.12));
        Way { mid: c, along: sub(b, a), ends: [l, r], not: Some(m), wide: wide(w), buckle: Some(0.24), hang: [On::Own(lame); 2], split: [1.; 2], room: 1.35, shut: false, far: None }
    };
    let base = p.name.strip_suffix("_l").or(p.name.strip_suffix("_r")).unwrap_or(&p.name);
    let last = made.frames.len() - 1;
    match base {
        "backplate" if of("breastplate").is_some() => {
            let front = &plates[of("breastplate").unwrap_or(0)].1.frames[0];
            let back = &made.frames[0];
            let mut out = Vec::new();
            for s in [1usize, 3] {
                // At its side, under the arm: the left edge of the one is at the right of the other.
                let (a, b) = (row(front, 0.70), row(back, 0.70));
                let (e, q) = (a[s], b[4 - s]);
                let on = |x: V3, m: V3, t: f32| lerp(x, m, t);
                out.push(Way { mid: mul(add(a[0], b[0]), 0.5), along: [0., 0., 1.], ends: [on(e, a[2], 0.16), on(q, b[2], 0.16)], not: None, wide: wide(0.022), buckle: Some(0.4), hang: [On::Own(0); 2], split: [1.; 2], room: 1.35, shut: false, far: None });
                // Over its shoulder; a gorget lies over them there.
                if gorget { continue }
                let (a, b) = (row(front, 0.07), row(back, 0.05));
                let (e, q) = (lerp(a[2], a[s], 0.86), lerp(b[2], b[4 - s], 0.86));
                let mid = add(mul(add(e, q), 0.5), [0., 0., -0.05 * k]);
                out.push(Way { mid, along: cross(sub(e, mid), sub(q, mid)), ends: [e, q], not: None, wide: wide(0.026), buckle: Some(0.3), hang: [On::Own(0); 2], split: [1.; 2], room: 2.2, shut: false, far: None });
            }
            out
        }
        // Its two ends meet at the back, where nobody buckles one.
        "belt" => {
            let [c, _, m, _] = row(&made.frames[0], 0.5);
            let ([a, ..], [b, ..]) = (row(&made.frames[0], 0.), row(&made.frames[0], 1.));
            let back = sub(mul(c, 2.), m);
            vec![Way { mid: c, along: sub(b, a), ends: [back; 2], not: None, wide: wide(0.043), buckle: Some(0.5), hang: [On::Own(0); 2], split: [1.; 2], room: 2., shut: true, far: None }]
        }
        "breastplate" => if p.straps.as_ref().is_some_and(|s| s.alone) { vec![round(0, 0.5, 0.026), round(0, 0.78, 0.026)] } else { Vec::new() },
        "cuisse" => vec![round(0, 0.24, 0.022), round(0, 0.72, 0.022)],
        "greave" => vec![round(0, 0.2, 0.015), round(0, 0.68, 0.015)],
        "vambrace" => vec![round(0, 0.24, 0.012), round(0, 0.72, 0.012)],
        "rerebrace" => vec![round(0, 0.5, 0.013)],
        // Held by what is on its edges ([`shut`]).
        "gorget" => Vec::new(),
        // Its last lame slides on the arm as that goes up, and the leather round the arm stays where it is.
        "pauldron" => { let arm = format!("rerebrace{}", &p.name[base.len()..]); vec![Way { far: of(&arm).map(|i| On::Other(i, 0)), ..round(last, 0.76, 0.018) }] }
        "tasset" => {
            // Two, down from the last of the faulds over its own upper edge. It turns at that edge, and there the leather gives.
            let Some((on, f)) = ["faulds", "belt"].iter().find_map(|n| of(n)).map(|i| (i, plates[i].1)) else { return Vec::new() };
            let [c, l, m, r] = row(&made.frames[0], 0.06);
            [l, r].iter().map(|e| {
                let at = lerp(m, *e, 0.5);
                let out = { let d = sub(at, c); unit([d[0], d[1], 0.]) };
                let mid = sub(at, mul(out, 0.22));
                let up = |h: f32| add(at, [0., 0., h * k]);
                Way { mid, along: cross(out, [0., 0., 1.]), ends: [up(0.036), up(-0.032)], not: None, wide: wide(0.017), buckle: Some(0.26), hang: [On::Other(on, f.frames.len() - 1), On::Own(0)], split: [0.40, 0.66], room: 1.35, shut: false, far: None }
            }).collect()
        }
        _ if p.lames <= 1 => { let n = p.straps.as_ref().map_or(0, |s| s.many) as usize; (0..n).map(|i| round(0, (i as f32 + 0.6) / (n as f32 + 0.2), 0.02)).collect() }
        _ => { let n = (p.straps.as_ref().map_or(0, |s| s.many) as usize).min(made.frames.len()); (0..n).map(|i| round(i * last / n.max(2).saturating_sub(1), 0.55, 0.018)).collect() }
    }
}

/// What holds the two halves of a gorget together where they meet on the shoulders: a hinge on its left, and on its right a hasp that goes
/// over a pin which is turned across it.
fn shut(front: &Made, back: &Made, k: f32, m: &mut Skin) {
    let [fore, aft] = [front, back].map(|p| Bvh::new(p.outer.clone()));
    for side in [1usize, 3] {
        let at = |v: f32| row(&front.frames[0], v);
        let ([c, ..], e) = (at(0.5), at(0.5)[side]);
        let along = unit(sub(at(0.62)[side], at(0.38)[side]));
        let out = { let d = sub(e, c); unit(sub(d, mul(along, dot(d, along)))) };
        // Over the edge, towards the other half.
        let over = { let b = cross(out, along); if dot(b, sub(e, at(0.5)[2])) < 0. { mul(b, -1.) } else { b } };
        let on = |tree: &Bvh, p: V3| -> Option<V3> { tree.ray(add(p, mul(out, 0.06 * k)), mul(out, -1.), 0.12 * k).map(|h| add(p, mul(out, 0.06 * k - h.t))) };
        let Some(edge) = (0..60).map(|i| add(e, mul(over, i as f32 * 0.001 * k))).take_while(|p| on(&fore, *p).is_some()).last() else { continue };
        let place = |tree: &Bvh, x: f32, y: f32, up: f32| on(tree, add(edge, add(mul(over, x * k), mul(along, y * k)))).map(|p| add(p, mul(out, up * k)));
        // Up over the roll of the edge from the one to the other.
        let leaf = |tree: &Bvh, from: f32, to: f32, first: V3, wide: &dyn Fn(f32) -> f32, m: &mut Skin| {
            let mut line = vec![first];
            line.extend((0..=5).filter_map(|i| place(tree, from + (to - from) * i as f32 / 5., 0., 0.0012)));
            if line.len() < 4 { return }
            let up = vec![out; line.len()];
            m.band(&line, &up, |x| wide(x) * k, 0.0018 * k, true);
        };
        let Some(low) = place(&aft, 0.0085, 0., 0.0032) else { continue };
        let high = place(&fore, -0.0005, 0., 0.0052).unwrap_or(low);
        let rivet = |tree: &Bvh, x: f32, y: f32, r: f32, washer: bool, m: &mut Skin| if let Some(p) = place(tree, x, y, 0.0019) { join::rivet(m, p, out, r * k, washer) };
        if side == 1 {
            leaf(&aft, 0.013, 0.028, low, &|_| 0.024, m);
            leaf(&fore, -0.008, -0.024, high, &|_| 0.024, m);
            // Its knuckles, on one pin.
            for y in [-0.0088f32, 0., 0.0088] {
                m.bar(&[-0.0041f32, -0.0036, 0., 0.0036, 0.0041].map(|d| add(lerp(low, high, 0.45), mul(along, (y + d) * k))), |_| 0.0038 * k, 14);
            }
            for y in [-0.0072, 0.0072] { rivet(&aft, 0.0215, y, 0.0021, false, m); rivet(&fore, -0.0175, y, 0.0021, false, m) }
        } else {
            leaf(&fore, -0.008, -0.026, high, &|x| 0.012 + 0.008 * x, m);
            leaf(&aft, 0.013, 0.026, high, &|x| 0.012 + 0.003 * (x * std::f32::consts::PI).sin(), m);
            for y in [-0.005, 0.005] { rivet(&fore, -0.020, y, 0.0021, false, m) }
            rivet(&aft, 0.0195, 0., 0.0034, true, m);
            if let Some(p) = place(&aft, 0.0195, 0., 0.0062) { m.bar(&[-0.0085f32, -0.004, 0., 0.004, 0.0085].map(|y| add(p, mul(along, y * k))), |x| (0.0021 - 0.0008 * (1. - (x * 2. - 1.).abs())) * k, 10) }
        }
    }
}

/// The straps of one plate. `under`: the skin and cloth it goes over; `mats`: the slots of leather and of the buckles.
pub fn make(p: &PlateRecipe, made: &Made, plates: &[(&str, &Made)], gorget: bool, under: Vec<[V3; 3]>, k: f32, mats: [u32; 2]) -> Option<Straps> {
    if let ("gorget", Some((_, back))) = (p.name.as_str(), plates.iter().find(|x| x.0 == "gorget_back")) {
        let mut metal = Skin::default();
        shut(made, back, k, &mut metal);
        if metal.is_empty() { return None }
        return Some(Straps { mesh: stuff(metal, mats[1], |_| 1.), other: Vec::new() });
    }
    let ways = ways(p, made, plates, gorget, k);
    if ways.is_empty() { return None }
    let mut tris = under;
    tris.extend(made.outer.iter());
    // What it is buckled to, and what it lies on.
    for (n, m) in plates { if p.above.iter().any(|a| a == n) && !(p.name.starts_with("pauldron") && !n.starts_with("rerebrace")) || p.name == "backplate" && *n == "breastplate" || p.name.starts_with("tasset") && n.starts_with("fauld") { tris.extend(m.outer.iter()) } }
    let own = made.frames.len();
    let mut other: Vec<(usize, usize)> = Vec::new();
    let mut mesh = Mesh::default();
    for w in &ways {
        let Some((line, up)) = taut(&tris, w) else { continue };
        let (mut hide, mut metal, mut thread) = (Skin::default(), Skin::default(), Skin::default());
        join::strap(&join::Strap { line: &line, up: &up, wide: w.wide, thick: (if w.shut { 0.0032 } else { 0.0024 } * k).min(w.wide * 0.14), buckle: w.buckle, rivets: !w.shut, sewn: false, on: [&[]; 2] }, &mut hide, &mut metal, &mut thread);
        let mut number = |on: On| -> f32 { match on { On::Own(l) => l as f32 + 1., On::Other(a, l) => { let i = other.iter().position(|o| *o == (a, l)).unwrap_or_else(|| { other.push((a, l)); other.len() - 1 }); (own + i) as f32 + 1. } } };
        let hang = w.hang.map(&mut number);
        let back = w.far.map(&mut number);
        // What a point goes with, by where along the strap it is nearest.
        let far: Vec<f32> = std::iter::once(0.).chain(line.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
        let whole = far[far.len() - 1].max(1e-6);
        for (skin, mat) in [(hide, mats[0]), (metal, mats[1])] {
            if skin.is_empty() { continue }
            let m = stuff(skin, mat, |q| {
                if hang[0] == hang[1] && back.is_none() { return hang[0] }
                let i = (0..line.len()).min_by(|a, b| len(sub(line[*a], q)).total_cmp(&len(sub(line[*b], q)))).unwrap_or(0);
                if let Some(b) = back {
                    let x = ((far[i] / whole).min(1. - far[i] / whole) / 0.24).clamp(0., 1.);
                    return super::plate::between(hang[0], b, x * x * (3. - 2. * x));
                }
                let share = ((far[i] / whole - w.split[0]) / (w.split[1] - w.split[0]).max(1e-6)).clamp(0., 1.);
                super::plate::between(hang[0], hang[1], share)
            });
            if mesh.faces() == 0 { mesh = m } else { mesh.append(&m) }
        }
    }
    (mesh.faces() > 0).then_some(Straps { mesh, other })
}
