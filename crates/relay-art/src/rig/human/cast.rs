//! The cage of a head ([`super::bust`]) put on a body: carried to its place and size, its neck
//! laid on the body's own, cut in as many triangles as it may have where they show most, and what
//! the rest of the body has to know of it: how far off it is, where its lids, lips and brows lie,
//! and how each of its points moves in the shapes a face makes.

use super::body::Bones;
use super::build::HumanRecipe;
use super::bust::{base, ease, feel, head, Base, Head, Like, Of, BALL};
use super::scan::{self, base_of, scanned};
use super::cage::normals;
use super::field::{self, Field};
use super::head::{Face, Lines};
use super::skin::Skin;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::collections::{HashMap, HashSet};
use std::sync::Arc;

/// Whether a body's head is made from the cage: a stylised one is blocked out of round shapes.
pub fn caged(h: &HumanRecipe) -> bool {
    h.kind != "toon"
}

/// What a head goes by, off what its person is told to be. `f` is given its sliders.
fn like<T>(h: &HumanRecipe, f: impl FnOnce(&Like) -> T) -> T {
    // Weight past the usual hangs on it, laid by `fat`.
    let cheeks = h.fat.iter().filter(|f| matches!(f.at.as_str(), "cheeks" | "all")).map(|f| f.much).fold((h.weight - 1.).max(0.), f64::max) as f32;
    let heavy = (h.weight.min(1.) as f32 - 0.5) * 2. + 0.6 * cheeks.min(1.);
    f(&Like { face: &|n| h.face(n) + h.born(n), masc: h.masc as f32, old: h.old(), young: h.young(), heavy: heavy.max(0.), lean: (-heavy).max(0.) })
}

/// The cage of this person's head, still in its centimetres: a scan's points, or those of the cage a sculptor blocked.
pub fn blocked(h: &HumanRecipe) -> Head {
    if scanned(h) {
        let mut made = like(h, |l| scan::head(h, l));
        if super::brute::of(&h.kind).is_none() { rest(&mut made, h) } else { scan::at_ease(&mut made, h) }
        let mut made = super::brute::pressed(h, made);
        scan::lie(scan::scan(), &mut made);
        return made;
    }
    let mut made = like(h, |l| head(base(), l));
    if super::brute::of(&h.kind).is_none() { rest(&mut made, h) }
    super::brute::pressed(h, made)
}

/// Its teeth, upper and lower, its upper gum, and its tongue in the lower one, on its body: left halves, as many triangles as a figure of `tris` gives them.
pub fn mouth(h: &HumanRecipe, b: &Bones, tris: u32) -> [Skin; 4] {
    let (at, cm) = place(h, b);
    // A small one keeps what it has for its body.
    let k = (tris / if tris < 10_000 { 80 } else { 55 }).clamp(60, 1800) as usize;
    like(h, |l| scan::mouth(h, l, &|q| add(at, mul(q, cm)), [k, k * 3 / 5, k / 5, k * 2 / 5]))
}

/// How a head's points go in a shape.
fn felt(h: &Head, of: &'static Base, name: &str) -> Vec<V3> { if of.chains.is_some() { scan::feel(h, name) } else { feel(of, h, name) } }

/// A living face at rest is not a slack one: the corners of its mouth are held, its lower lids stand up to the eye, and
/// the lids and the brow bear a little on what it looks at; one is a little merrier than the next.
fn rest(h: &mut Head, who: &HumanRecipe) {
    let (b, masc, old) = (base_of(who), who.masc as f32, who.old());
    let die = |k: i32| crate::tex::noise::unit(crate::tex::noise::hash(k, 3, 29, who.own()));
    let scanned = b.chains.is_some();
    // People sit for a scan with their brows a little up and their mouths let go: at ease neither is so.
    let all = [("smile", 0.03 + 0.06 * die(1) + if scanned { 0.08 + 0.05 * old.min(1.) } else { -0.02 * old }), ("squint", if scanned { 0.04 * die(2) } else { 0.08 + 0.12 * die(2) }), ("brow_down", (0.10 * die(3) + 0.08 * masc + if scanned { 0.07 * (1. - 0.8 * old.min(1.)) } else { 0. }) * if scanned { 1. - who.young() } else { 1. })].map(|(n, by)| (felt(h, b, n), by));
    for (i, p) in h.on.iter_mut().enumerate() { all.iter().for_each(|(d, by)| *p = add(*p, mul(d[i], *by))) }
    if scanned { scan::at_ease(h, who) }
}

/// Where a head's middle is on its body, and the length of its centimetre.
pub fn place(h: &HumanRecipe, b: &Bones) -> (V3, f32) {
    // The template's head stands on its bone at the chin's height.
    let head = b.at("head");
    let cm = super::brute::cm(h, b).unwrap_or((h.height as f32 - head[2]) / 23.2);
    ([0., head[1] + 1.4 * cm, head[2] + 11.7 * cm], cm)
}

fn row(b: &Base, r: &str, k: impl Iterator<Item = usize>) -> Vec<u32> {
    k.map(|k| b.point(&format!("{r}{k}")) as u32).collect()
}

/// Where the parts of such a head are.
pub fn face(h: &HumanRecipe, b: &Bones) -> Face {
    let (c, made) = (base_of(h), blocked(h));
    let (at, cm) = place(h, b);
    let p = |q: V3| add(at, mul(q, cm));
    let fine = c.nets.smooth(&c.nets.through(&made.on, 6));
    // On a scan a name is where the usual head of the cage has it.
    let named = |n: &str| if c.chains.is_some() { scan::there(&fine, base().on[base().point(n)]) } else { fine[c.point(n)] };
    let plain = if c.chains.is_some() { c.nets.smooth(&c.nets.through(&c.on, 2)) } else { Vec::new() };
    let usual = |n: &str| if c.chains.is_some() { scan::there(&plain, base().on[base().point(n)]) } else { c.on[c.point(n)] };
    let e = made.eye;
    if let Some(l) = &c.chains { return seen(h, (c, l, &fine, e), (at, cm), &named, &usual) }
    let front = c.nets.chain(&row(c, "Eb", (0..16).chain([0]))).iter().map(|v| len(sub(fine[*v as usize], e.at))).sum::<f32>() / (16. * 8. + 1.);
    let (inner, outer) = (named("Ea0"), named("Ea8"));
    let mut f = Face {
        at, cm, eye: p(e.at), ball: BALL * e.size * cm, lid: front * cm, open: [0.4, 0.4, 0.9],
        tilt: ((outer[2] - inner[2]) / (outer[0] - inner[0])).atan(),
        mouth: [p(named("Lb5")), p(lerp(named("Lb0"), named("Lb10"), 0.5))],
        lips: [0.; 2], nose: p(named("N7m")), nose_wide: named("N7w")[0] / 1.87,
        cheek: p(add([4.5, -7.6, -3.6], sub(named("Ee11"), c.on[c.point("Ee11")]))),
        ear: p(add([6.75, 1.15, -1.0], sub(named("A14"), c.on[c.point("A14")]))),
        ear_size: len(sub(named("H4"), named("H11"))) / len(sub(c.on[c.point("H4")], c.on[c.point("H11")])),
        chin: p(named("Jb0")), brow: Vec::new(), hinge: p(add(super::bust::HINGE, sub(e.at, super::bust::EYE))), jaw: super::bust::JAW, iris: super::head::IRIS, lines: None,
    };
    // The brow lies on the edge of the bone: between the socket's rim and the loop over it.
    let over = |k: usize, t: f32| lerp(named(&format!("Ef{k}")), named(&format!("Eg{k}")), t);
    f.brow = super::growth::brow_lies(super::growth::brow_of(h)).iter().map(|(k, t)| { let q = over(*k, *t); p([q[0], q[1], q[2] - 0.12 * h.face("brow").max(0.)]) }).collect();
    let on = |v: &[u32]| -> Vec<V3> { c.nets.chain(v).iter().map(|v| p(fine[*v as usize])).collect() };
    let mut lids = [on(&row(c, "Ea", 0..9)), on(&row(c, "Ea", (8..16).chain([0])))].map(|l| l.iter().map(|q| { let e = f.at_eye(*q); [e[0], e[1]] }).collect::<Vec<_>>());
    let level = |mut l: Vec<[f32; 2]>| { l.sort_by(|a, b| a[0].total_cmp(&b[0])); l.dedup_by(|a, b| a[0] - b[0] < 1e-6); l };
    let flat = |r: &str, k: &mut dyn Iterator<Item = usize>| level(on(&row(c, r, k)).iter().map(|q| [q[0], q[2]]).collect());
    let upper = flat("Lb", &mut (0..6));
    let lower = flat("Lb", &mut (5..11));
    let mid = |x: f32| (read(&upper, x) + read(&lower, x)) / 2.;
    let line: Vec<[f32; 2]> = upper.iter().map(|q| [q[0], mid(q[0])]).collect();
    let lines = Lines { lids: lids.each_mut().map(|l| level(std::mem::take(l))), red: [flat("Ld", &mut (0..6)), flat("Ld", &mut (5..11))], line };
    f.open = [lines.lids[0].iter().map(|q| q[1]).fold(0., f32::max), -lines.lids[1].iter().map(|q| q[1]).fold(0., f32::min), lines.lids[0].iter().map(|q| q[0].abs()).fold(0., f32::max)];
    f.lips = [(read(&lines.red[0], 0.5 * cm) - read(&lines.line, 0.5 * cm)) / cm, (read(&lines.line, 0.) - read(&lines.red[1], 0.)) / cm];
    f.lines = Some(Arc::new(lines));
    f
}

/// The same of a head made from the scans.
fn seen(h: &HumanRecipe, (c, l, fine, e): (&Base, &super::bust::Chains, &[V3], super::bust::Eye), (at, cm): (V3, f32), named: &dyn Fn(&str) -> V3, usual: &dyn Fn(&str) -> V3) -> Face {
    let p = |q: V3| add(at, mul(q, cm));
    let on = |v: &[u32]| -> Vec<V3> { c.nets.chain(v).iter().map(|v| fine[*v as usize]).collect() };
    let [up, low] = [0, 1].map(|k| on(&l.lid[k]));
    let front = up.iter().chain(&low).map(|q| len(sub(*q, e.at))).sum::<f32>() / (up.len() + low.len()) as f32;
    let (inner, outer) = (up[0], up[up.len() - 1]);
    let level = |mut l: Vec<[f32; 2]>| { l.sort_by(|a, b| a[0].total_cmp(&b[0])); l.dedup_by(|a, b| a[0] - b[0] < 1e-6); l };
    let flat = |v: &[u32]| level(on(v).iter().map(|q| { let q = p(*q); [q[0], q[2]] }).collect());
    let (upper, lower) = (flat(&l.line[0]), flat(&l.line[1]));
    let [a, b] = [0, 1].map(|k| on(&l.line[k]));
    let corner = lerp(a[a.len() - 1], b[b.len() - 1], 0.5);
    let tip = fine.iter().zip(&c.still).filter(|(q, s)| q[0] == 0. && (-5.2..-2.).contains(&s[2])).map(|x| *x.0).fold([0.; 3], |a, q| if q[1] < a[1] { q } else { a });
    let shift = |n: &str| sub(named(n), usual(n));
    let far = |q: &dyn Fn(&str) -> V3| len(sub(q("H4"), q("H11")));
    let mut f = Face {
        at, cm, eye: p(e.at), ball: BALL * e.size * cm, lid: front * cm, open: [0.4, 0.4, 0.9],
        tilt: ((outer[2] - inner[2]) / (outer[0] - inner[0])).atan(),
        mouth: [p(corner), p(lerp(a[0], b[0], 0.5))], lips: [0.; 2], nose: p(tip), nose_wide: 1. + shift("N7w")[0] / 1.87,
        cheek: p(named("Ee11")), ear: p(add(usual_ear(), shift("A14"))), ear_size: 0.94 * far(named) / far(usual),
        chin: p(named("Jb0")), brow: Vec::new(), hinge: p([5.6, scan::scan().jaw[1], scan::scan().jaw[2]]), jaw: scan::scan().jaw[0], iris: scan::IRIS, lines: None,
    };
    f.cheek = p(add([4.5, -8.2, -3.6], shift("Ee11")));
    f.brow = super::growth::brow_lies(super::growth::brow_of(h)).iter().map(|(k, t)| { let q = lerp(named(&format!("Ef{k}")), named(&format!("Eg{k}")), *t); p([q[0], q[1], q[2] - 0.12 * h.face("brow").max(0.)]) }).collect();
    let rim = |v: &[V3]| level(v.iter().map(|q| { let e = f.at_eye(p(*q)); [e[0], e[1]] }).collect());
    let mid = |x: f32| (read(&upper, x) + read(&lower, x)) / 2.;
    let line: Vec<[f32; 2]> = upper.iter().map(|q| [q[0], mid(q[0])]).collect();
    let lines = Lines { lids: [rim(&up), rim(&low)], red: [flat(&l.red[0]), flat(&l.red[1])], line };
    f.open = [lines.lids[0].iter().map(|q| q[1]).fold(0., f32::max), -lines.lids[1].iter().map(|q| q[1]).fold(0., f32::min), lines.lids[0].iter().map(|q| q[0].abs()).fold(0., f32::max)];
    f.lips = [(read(&lines.red[0], 0.5 * cm) - read(&lines.line, 0.5 * cm)) / cm, (read(&lines.line, 0.) - read(&lines.red[1], 0.)) / cm];
    f.lines = Some(Arc::new(lines));
    f
}

/// Where the middle of a scan's ear is grown on, on the usual one.
fn usual_ear() -> V3 { [7.15, 0.9, -2.7] }

/// The height of a line given by points in order, over a place across.
pub fn read(l: &[[f32; 2]], x: f32) -> f32 {
    let Some(last) = l.last() else { return 0. };
    if x <= l[0][0] { return l[0][1] }
    let k = l.partition_point(|q| q[0] < x);
    if k >= l.len() { return last[1] }
    let (a, b) = (l[k - 1], l[k]);
    a[1] + (b[1] - a[1]) * (x - a[0]) / (b[0] - a[0]).max(1e-9)
}

/// The left half of a head on its body.
pub struct Cast {
    /// The smooth surface's points and how each faces, in the model.
    pub at: Vec<V3>,
    pub up: Vec<V3>,
    /// The same points on the usual head, in its centimetres.
    pub still: &'static [V3],
    /// How much of a point is the neck's, how much the mouth's inside, and how far the jaw takes that.
    pub is: Vec<[f32; 4]>,
    base: &'static Base,
    head: Head,
    cm: f32,
    far: field::Cast,
    /// By face of the cage: does something the recipe adds stand on it, whose rim wants a close skin.
    borne: Vec<bool>,
}

/// The plane a head and its body part at: how far above it a place is.
pub type Cut<'a> = &'a (dyn Fn(V3) -> f32 + Sync);

/// The middle of the neck at a height.
fn within_neck(b: &Bones, z: f32) -> V3 {
    let (a, c) = (b.at("neck_01"), b.at("head"));
    let t = ((z - a[2]) / (c[2] - a[2]).max(1e-6)).clamp(-1., 2.);
    [0., a[1] + (c[1] - a[1]) * t, z]
}

/// Where the plane head and body part at crosses the middle of the neck, when it is as steep as on one that carries its head
/// before its chest: there the middle at another height is not in the neck at all.
fn axis(b: &Bones, cut: Cut) -> Option<V3> {
    if cut([0.; 3]) - cut([0., 1., 0.]) < 0.25 { return None }
    let (a, c) = (b.at("neck_01")[2], b.at("head")[2]);
    let (mut lo, mut hi) = (a - (c - a), c + (c - a));
    for _ in 0..24 { let m = (lo + hi) / 2.; if cut(within_neck(b, m)) < 0. { lo = m } else { hi = m } }
    Some(within_neck(b, (lo + hi) / 2.))
}

/// Where a ray out of the middle of the neck, in the plane head and body part at, leaves the skin.
fn leaves(b: &Bones, body: &Field, cut: Cut, to: V3, cm: f32) -> V3 {
    let level = |mut q: V3| { q[2] -= cut(q); q };
    let from = axis(b, cut).unwrap_or_else(|| level(within_neck(b, to[2])));
    let way = unit([to[0], to[1] - from[1], 0.]);
    let at = |s: f32| level(add(from, mul(way, s)));
    let (mut lo, step) = (0., 0.25 * cm);
    while lo < 24. * cm && body.at(at(lo + step)) < 0. { lo += step }
    let mut hi = lo + step;
    for _ in 0..12 {
        let m = (lo + hi) / 2.;
        if body.at(at(m)) < 0. { lo = m } else { hi = m }
    }
    at((lo + hi) / 2.)
}

/// How high up the neck head and body part, as a share of it: over a slender neck's middle, but clear of heavy shoulders.
pub fn parting(b: &Bones, body: &Field, cm: f32) -> f32 {
    let (a, c) = (b.at("neck_01")[2], b.at("head")[2]);
    let wide = |t: f32| { let z = a + (c - a) * t; leaves(b, body, &|p| p[2] - z, [1., within_neck(b, z)[1], z], cm)[0] };
    let all: Vec<(f32, f32)> = (0..8).map(|i| 0.60 + 0.05 * i as f32).map(|t| (t, wide(t))).collect();
    let least = all.iter().map(|x| x.1).fold(f32::MAX, f32::min);
    all.iter().find(|x| x.1 < 1.16 * least).map_or(0.60, |x| x.0)
}

/// `heavy`: what hangs from it.
pub fn cast(h: &HumanRecipe, b: &Bones, body: &Field, cut: Cut, heavy: &super::chins::Heavy) -> Cast {
    let (c, mut made) = (base_of(h), blocked(h));
    let (at, cm) = place(h, b);
    let p = |q: V3| add(at, mul(q, cm));
    let axis = axis(b, cut);
    let on_neck = |q: V3| {
        if axis.is_some() {
            // Its neck is short and its shoulders stand up behind it: what is not near the skin already belongs elsewhere.
            let by = sub(body.onto(body.onto(q, cm * 0.1, 1.2 * cm), cm * 0.1, 1.2 * cm), q);
            return add(q, mul(by, (1.2 * cm / len(by).max(1e-9)).min(1.)));
        }
        let mut q = q; for _ in 0..3 { q = body.onto(q, cm * 0.1, 2. * cm) }
        q
    };
    // ---- the neck's rows are brought to where the body begins, and on to its skin
    // The middle of the cage's own last row, which such a neck is not under.
    let last: Vec<f32> = made.on.iter().zip(&c.of).filter(|(q, of)| q[0] == 0. && matches!(of, Of::Neck(t) if *t >= 1.)).map(|x| x.0[1]).collect();
    let mid = last.iter().sum::<f32>() / last.len().max(1) as f32;
    // The point of the head its column of the neck hangs from.
    let hung = |name: &str| -> V3 {
        let from = match &name[..1] { "J" => format!("Jd{}", &name[2..]), _ => format!("S14{}", &name[3..]) };
        p(made.on[c.point(&from)])
    };
    // The same on a scan, whose columns are not whole: neighbours hang from neighbouring places.
    let mut from_jaw: Vec<V3> = if c.chains.is_some() && axis.is_some() { scan::scan().hung.iter().map(|v| made.on[*v as usize]).collect() } else { Vec::new() };
    if !from_jaw.is_empty() {
        let rows: Vec<usize> = (0..from_jaw.len()).filter(|i| matches!(c.of[*i], Of::Neck(_))).collect();
        for _ in 0..24 {
            let next: Vec<V3> = rows.iter().map(|i| { let v = &scan::scan().beside[*i]; mul(v.iter().fold([0.; 3], |a, x| add(a, from_jaw[*x as usize])), 1. / v.len() as f32) }).collect();
            rows.iter().zip(next).for_each(|(i, q)| { let x = from_jaw[*i]; from_jaw[*i] = [if x[0] == 0. { 0. } else { q[0] }, q[1], q[2]] });
        }
    }
    let mut on: Vec<V3> = made.on.iter().zip(&c.of).enumerate().map(|(i, (q, of))| {
        let mut m = p(*q);
        if let Of::Neck(t) = of {
            let low = -16.5 + 0.85 * ((q[1] + 3.9) / 10.).clamp(0., 1.);
            // As far as the last row has to go to lie both on the body and in the plane, which rises with the shoulder.
            let from = p([q[0], q[1], low]);
            if let Some(x) = axis {
                let end = leaves(b, body, cut, [from[0], from[1] - p([0., mid, 0.])[1] + x[1], from[2]], cm);
                m = lerp(if c.chains.is_some() { p(from_jaw[i]) } else { hung(&c.names[i]) }, end, *t);
            } else {
                let end = leaves(b, body, cut, from, cm);
                m[2] += (end[2] - p([0., 0., low])[2]) * t;
                let to = on_neck(m);
                m = lerp(m, [to[0], to[1], m[2]], ease(t / 0.7));
            }
        }
        if q[0] == 0. { m[0] = 0. }
        m
    }).collect();
    let part = |of: &Of| -> [f32; 4] {
        match of {
            Of::Neck(t) => [1., *t, 0., 0.],
            Of::Bag(_, k) => [1., 0., 1., *k as f32 / 10.],
            Of::Lip(_, k) => [1., 0., 0., *k as f32 / 10.],
            _ => [1., 0., 0., 0.5],
        }
    };
    let is = c.nets.smooth(&c.of.iter().map(part).collect::<Vec<_>>());
    let mut fine = c.nets.smooth(&c.nets.through(&on, 6));
    // How far the rim still is from the plane, by its way round the neck: the rows over it move with it, and keep apart.
    let round = |q: &V3| q[0].atan2(at[1] + 1.2 * cm - q[1]);
    let mut rim: Vec<(f32, f32)> = fine.iter().zip(&is).filter(|(_, k)| k[1] > 0.999).map(|(q, _)| (round(q), cut(*q))).collect();
    rim.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.total_cmp(&b.1)));
    let above = |q: &V3| -> f32 {
        let a = round(q);
        let i = rim.partition_point(|x| x.0 < a);
        match (i.checked_sub(1).and_then(|i| rim.get(i)), rim.get(i)) {
            (Some(l), Some(r)) => l.1 + (r.1 - l.1) * ((a - l.0) / (r.0 - l.0).max(1e-6)),
            (Some(x), None) | (None, Some(x)) => x.1,
            _ => 0.,
        }
    };
    // The neck's cords and what else the body has there, finer than the cage could say it.
    fine.par_iter_mut().zip(&is).filter(|(_, k)| k[1] > 0.02).for_each(|(q, k)| {
        let mut to = *q;
        to[2] -= above(q) * ease((k[1] - 0.4) / 0.6);
        // What it lies on is found at its own height, so that a sloping shoulder brings no row down on the next.
        let on = on_neck(to);
        to = lerp(to, [on[0], on[1], to[2]], ease(k[1] / 0.7));
        if k[1] > 0.999 { to = leaves(b, body, cut, to, cm) }
        *q = [if q[0] == 0. { 0. } else { to[0].max(1e-5) }, to[1], to[2]];
    });
    std::mem::swap(&mut made.on, &mut on);
    // Kept in centimetres: what a face does is said in them.
    made.on.iter_mut().for_each(|q| *q = mul(sub(*q, at), 1. / cm));
    if c.chains.is_some() { relax(c, &mut fine, &is, 14) }
    if heavy.any() {
        fine = super::chins::fatten(c, &fine, body, (at, cm), heavy);
        if c.chains.is_some() { relax(c, &mut fine, &is, 8) }
    }
    let all = c.nets.tris(&fine, &|_| super::bust::LEVELS);
    let tris: Vec<[u32; 3]> = all.iter().map(|t| t.0).collect();
    let mut up = normals(&fine, &tris);
    up.iter_mut().zip(&fine).filter(|(_, q)| q[0] == 0.).for_each(|(n, _)| *n = unit([0., n[1], n[2]]));
    let far = off(c, &fine, &up, &is, cut, cm);
    Cast { at: fine, up, still: &c.still, is, base: c, head: made, cm, far, borne: Vec::new() }
}

/// The neck's rows drawn even between jaw and rim: a scan has them as its shoulders were, close here and wide there, and laid on
/// another body they would crease.
fn relax(b: &Base, at: &mut [V3], is: &[[f32; 4]], rounds: usize) {
    let Some(net) = b.nets.0.last() else { return };
    let on: Vec<(usize, f32)> = (0..at.len()).filter(|i| is[*i][1] > 0.05 && is[*i][1] < 0.999).map(|i| (i, 0.6 * ease((is[i][1] - 0.05) / 0.3))).collect();
    let mut near: Vec<Vec<u32>> = vec![Vec::new(); at.len()];
    for (x, y) in net.edges() { near[x as usize].push(y); near[y as usize].push(x) }
    for _ in 0..rounds {
        let new: Vec<V3> = on.par_iter().map(|(i, w)| {
            let n = &near[*i];
            // Beside the middle what is off it is there twice, once on the other side.
            let (mid, mut sum, mut all) = (at[*i][0] == 0., [0f32; 3], 0.);
            for v in n { let q = at[*v as usize]; let k = if mid && q[0] != 0. { 2. } else { 1. }; sum = add(sum, mul([if mid { 0. } else { q[0] }, q[1], q[2]], k)); all += k }
            lerp(at[*i], mul(sum, 1. / all), *w)
        }).collect();
        for ((i, _), q) in on.iter().zip(new) { at[*i] = q }
    }
}

/// How far off a head a place is, its mouth shut and without its inside.
fn off(b: &Base, at: &[V3], up: &[V3], is: &[[f32; 4]], cut: Cut, cm: f32) -> field::Cast {
    let shut: Vec<[u32; 3]> = b.nets.tris(at, &|_| 2).into_iter().filter(|(t, _)| t.iter().all(|v| is[*v as usize][2] < 0.02)).map(|t| t.0).collect();
    let tree = Bvh::new(shut.iter().map(|t| t.map(|v| at[v as usize])).collect());
    let (lo, hi) = tree.bounds();
    let cell = 0.33 * cm;
    let lo = [-2. * cell, lo[1] - 4. * cell, lo[2] - 2. * cell];
    let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] + 4. * cell - lo[k]) / cell).ceil() as usize + 1);
    let far: Vec<f32> = (0..n[0] * n[1] * n[2]).into_par_iter().map(|i| {
        let q: V3 = [i % n[0], i / n[0] % n[1], i / n[0] / n[1]].into_iter().zip(lo).map(|(i, l)| l + i as f32 * cell).collect::<Vec<_>>().try_into().unwrap_or([0.; 3]);
        // The right half is the left one's mirror.
        let q = [q[0].abs(), q[1], q[2]];
        let Some((d, on, t)) = tree.nearest(q, 1.) else { return 1f32 };
        let v = shut[t as usize];
        let w = shares(on, v.map(|v| at[v as usize]));
        let out = (0..3).fold([0.; 3], |s, k| add(s, mul(up[v[k] as usize], w[k])));
        let d = if dot(sub(q, on), out) < 0. { -d } else { d };
        // It ends where the body begins: under its open rim nothing says which side is in.
        d.max(-cut(q) - 0.15 * cm)
    }).collect();
    field::Cast { lo, cell, n, far: Arc::new(far) }
}

/// How much of each corner of a triangle a place on it is.
pub fn shares(p: V3, t: [V3; 3]) -> [f32; 3] {
    let (a, b, q) = (sub(t[1], t[0]), sub(t[2], t[0]), sub(p, t[0]));
    let (aa, ab, bb, qa, qb) = (dot(a, a), dot(a, b), dot(b, b), dot(q, a), dot(q, b));
    let d = aa * bb - ab * ab;
    if d.abs() < 1e-20 { return [1., 0., 0.] }
    let (v, w) = (((bb * qa - ab * qb) / d).clamp(0., 1.), ((aa * qb - ab * qa) / d).clamp(0., 1.));
    let u = (1. - v - w).max(0.);
    let s = u + v + w;
    [u / s, v / s, w / s]
}

impl Cast {
    /// How far a place is from the head, below zero inside.
    pub fn off(&self, p: V3) -> f32 {
        self.far.far(p)
    }

    /// Its skin sunk into what the recipe takes out of it, and closer where the recipe adds to it.
    pub fn sink(&mut self, f: &Field) {
        let b = self.base;
        let on: Vec<bool> = self.at.par_iter().map(|p| f.from_part(*p, |x| matches!(x, field::Part::Own(_))) < 0.7 * self.cm).collect();
        self.borne = vec![false; b.nets.0[0].faces.len()];
        for (t, k) in b.nets.tris(&self.at, &|_| super::bust::LEVELS) {
            if t.iter().any(|v| on[*v as usize]) { self.borne[k as usize] = true }
        }
        let Some(t) = super::lump::Taken::of(f, &|p| self.off(p), self.cm) else { return };
        self.at.par_iter_mut().zip(&self.is).filter(|(_, k)| k[2] < 0.02).for_each(|(p, _)| *p = t.on(f, *p));
        let tris: Vec<[u32; 3]> = self.base.nets.tris(&self.at, &|_| super::bust::LEVELS).iter().map(|t| t.0).collect();
        self.up = normals(&self.at, &tris);
        self.up.iter_mut().zip(&self.at).filter(|(_, q)| q[0] == 0.).for_each(|(n, _)| *n = unit([0., n[1], n[2]]));
    }

    /// As a shape of the body's field.
    pub fn shape(&self) -> field::Shape {
        field::Shape::Cast(self.far.clone())
    }

    /// About `want` triangles, where the smooth surface is missed most. With each, whether it is the mouth's inside.
    pub fn tris(&self, want: usize) -> Vec<([u32; 3], bool)> {
        let b = self.base;
        let miss = b.nets.misses(&self.at);
        // What is looked at counts for more than what is behind it or in the dark.
        let heed: Vec<f32> = b.nets.0[0].faces.iter().map(|f| {
            f.iter().map(|v| match b.of[*v as usize] { Of::Lid(0, _) => 1., Of::Lid(r, _) if r < 6 => 2.6, Of::Lip(..) => 2.2, Of::Bag(..) => 0.08, Of::Ear(..) => 1.5, _ => 1. }).fold(f32::MAX, f32::min)
        }).collect();
        // The nostrils' rims are thin, and seen from below.
        let rims: HashSet<u32> = if b.names.is_empty() { &[][..] } else { &["Nr", "Nh"][..] }.iter().flat_map(|r| row(b, r, 0..8)).collect();
        let heed: Vec<f32> = heed.iter().zip(&b.nets.0[0].faces).map(|(h, f)| if f.iter().filter(|v| rims.contains(v)).count() > 1 { h * 2. } else { *h }).collect();
        let heed: Vec<f32> = heed.iter().enumerate().map(|(i, h)| if self.borne.get(i) == Some(&true) { h * 8. } else { *h }).collect();
        let level = |f: usize, may: f32| (0..miss.len()).find(|l| miss[*l][f] * heed[f] < may).unwrap_or(miss.len());
        // Round its open end no edge is long beside the rest: the body's skin has one size there, and would crowd against it.
        let end: Vec<f32> = b.nets.0[0].faces.iter().map(|f| {
            let last = |v: u32| matches!(b.of[v as usize], Of::Neck(t) if t >= 1.);
            (0..f.len()).map(|k| (f[k], f[(k + 1) % f.len()])).filter(|e| last(e.0) && last(e.1)).map(|e| len(sub(self.at[e.0 as usize], self.at[e.1 as usize]))).fold(0., f32::max)
        }).collect();
        let least = |may: f32| {
            let mut l: Vec<f32> = (0..end.len()).filter(|f| end[*f] > 0.).flat_map(|f| { let n = 1 << level(f, may); (0..n).map(move |_| (f, n)) }).map(|(f, n)| end[f] / n as f32).collect();
            l.sort_by(f32::total_cmp);
            2. * l.get(l.len() / 2).copied().unwrap_or(1.)
        };
        let level = |f: usize, may: f32, least: f32| (level(f, may)..miss.len()).find(|l| end[f] / (1 << l) as f32 <= least).unwrap_or(miss.len());
        let count = |may: f32| { let l = least(may); (0..heed.len()).map(|f| { let n = b.nets.0[0].faces[f].len(); match level(f, may, l) { 0 => n - 2, l => (n * 2) << (2 * (l - 1)) } }).sum::<usize>() };
        let of = |ask: usize| {
            let (mut lo, mut hi) = (1e-6 * self.cm, self.cm);
            for _ in 0..30 {
                let m = (lo * hi).sqrt();
                if count(m) > ask { lo = m } else { hi = m }
            }
            let l = least(hi);
            b.nets.tris(&self.at, &|f| level(f, hi, l))
        };
        // Where a finer face meets a coarser one there are more than each has by itself: asked for so much less.
        let (mut ask, mut all) = (want, of(want));
        for _ in 0..4 {
            if all.len() * 100 <= want * 102 { break }
            ask = ask * want / all.len();
            all = of(ask);
        }
        let bag = |f: u32| b.nets.0[0].faces[f as usize].iter().any(|v| matches!(b.of[*v as usize], Of::Bag(..)));
        let all: Vec<([u32; 3], bool)> = all.into_iter().map(|(t, f)| (t, bag(f))).collect();
        if all.len() * 100 > want * 104 { self.fewer(all, want) } else { all }
    }

    /// Fewer than the cage itself has: points fall away where they are missed least. What is open stays as it is, for the
    /// body, the eyes and the lashes meet it there, and so does the line where the mouth's inside begins. And so does what
    /// is round the brows: hair asks the skin's points whether it grows there.
    fn fewer(&self, all: Vec<([u32; 3], bool)>, want: usize) -> Vec<([u32; 3], bool)> {
        let mut of: Vec<u32> = all.iter().flat_map(|t| t.0).collect();
        of.sort_unstable();
        of.dedup();
        let to = |v: u32| of.binary_search(&v).unwrap_or(0);
        let mut sides: HashMap<(u32, u32), [u32; 2]> = HashMap::new();
        for (t, wet) in &all {
            for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); sides.entry((a.min(b), a.max(b))).or_default()[*wet as usize] += 1 }
        }
        // A small head made from a scan has no triangles to give to rims and to its mouth's inside: all of it thins as one.
        let small = self.base.chains.is_some() && want < 1500;
        let mut stay = vec![false; of.len()];
        for ((a, b), n) in &sides {
            // The middle of a half head is open too, and may lose points along itself.
            let mid = self.at[*a as usize][0] == 0. && self.at[*b as usize][0] == 0.;
            // A scan's rim is fine for a small figure, and may thin out with what is over it: the body is sewn to what is left.
            let rim = self.base.chains.is_some() && [a, b].iter().all(|v| self.is[**v as usize][1] > 0.999 && self.at[**v as usize][0] > 0.);
            if small { continue }
            if n[0] + n[1] == 1 && !mid && !rim || n[0] > 0 && n[1] > 0 { [a, b].into_iter().for_each(|v| stay[to(*v)] = true) }
        }
        // The rim thins evenly: from the middle in front to the middle behind some of its points stay, each as far along it from
        // the last, and what lies between two of them may go. Left to itself it keeps a few short edges beside a long one.
        if self.base.chains.is_some() && !small {
            let rim = |v: u32| self.is[v as usize][1] > 0.999;
            let mut next: HashMap<u32, Vec<u32>> = HashMap::new();
            for ((a, b), _) in sides.iter().filter(|((a, b), n)| n[0] + n[1] == 1 && rim(*a) && rim(*b)) { next.entry(*a).or_default().push(*b); next.entry(*b).or_default().push(*a) }
            let mut line: Vec<u32> = next.iter().filter(|n| n.1.len() == 1).map(|n| *n.0).min().into_iter().collect();
            while let Some(on) = line.last().and_then(|v| next[v].iter().find(|n| line.len() < 2 || **n != line[line.len() - 2])).copied() {
                if line.contains(&on) { break }
                line.push(on);
            }
            let step = |i: usize| len(sub(self.at[line[i] as usize], self.at[line[i - 1] as usize]));
            let long: f32 = (1..line.len()).map(step).sum();
            // Two of its own steps, or three where few are to be had.
            let parts = (line.len().saturating_sub(1) / if want < 3500 { 3 } else { 2 }).max(8);
            let (mut gone, mut kept) = (0., 0);
            for (i, v) in line.iter().enumerate() {
                if i > 0 { gone += step(i) }
                if gone >= long * (kept as f32 - 0.25) / parts as f32 || i + 1 == line.len() { stay[to(*v)] = true; kept += 1 }
            }
        }
        // Lashes stand on the lids' front rims, and an eye is read by them.
        for v in self.base.chains.iter().filter(|_| want > 1000).flat_map(|c| c.lid.iter().chain(if want > 2500 { &c.edge[..] } else { &[] })).flatten() { if let Ok(i) = of.binary_search(v) { stay[i] = true } }
        // A scan has so many of them that a small head would be all brow.
        let brows = !small;
        for (t, _) in all.iter().filter(|t| brows && t.0.iter().any(|v| [0., 0.5, 1.].iter().any(|m| super::growth::brow(self.still[*v as usize], *m) > 0.))) { t.iter().for_each(|v| stay[to(*v)] = true) }
        // A few of them on a small one, along the brow's lower edge and its upper: the paint of a brow needs triangles that lie in it.
        if small && want > 400 {
            for i in 0..12 {
                let q = super::growth::brow_at(0.16 + 0.68 * (i / 2) as f32 / 5., 0.5);
                let q = [q[0], q[1], q[2] + if i % 2 == 0 { -0.24 } else { 0.24 }];
                let off = |v: u32| { let d = sub(self.still[v as usize], q); dot(d, d) };
                if let Some(k) = (0..of.len()).filter(|k| self.at[of[*k] as usize][0] > 0.).min_by(|a, b| off(of[*a]).total_cmp(&off(of[*b]))) { stay[k] = true }
            }
        }
        let at: Vec<V3> = of.iter().map(|v| self.at[*v as usize]).collect();
        let up: Vec<f32> = of.iter().flat_map(|v| self.up[*v as usize]).collect();
        let bags = all.iter().filter(|t| t.1).count();
        // It is dark in there.
        let few = (bags * 2 / 5).min(want / 9);
        let less = |stay: &[bool]| -> Vec<([u32; 3], bool)> { [false, true].into_iter().filter(|wet| !small || !wet).flat_map(|wet| {
            let index: Vec<u32> = all.iter().filter(|t| small || t.1 == wet).flat_map(|t| t.0.map(|v| to(v) as u32)).collect();
            let most = if small { want } else if wet { few } else { want.saturating_sub(few) };
            // How it is turned counts beside where it is: a face is read by its shading.
            let tilt = 0.35 * self.cm;
            let kept = meshopt::simplify_with_attributes_and_locks_decoder(&index, &at, &up, &[tilt; 3], 3 * std::mem::size_of::<f32>(), stay, (most * 3).min(index.len()), f32::MAX, meshopt::SimplifyOptions::ErrorAbsolute, None);
            kept.as_chunks::<3>().0.iter().map(|t| { let t = t.map(|v| of[v as usize]); (t, wet || small && t.iter().any(|v| self.is[*v as usize][2] > 0.5)) }).collect::<Vec<_>>()
        }).collect() };
        let mut made = less(&stay);
        // The body is sewn to the neck's rim: a sliver folded over beside it breaks the seam open. Then what is beside the rim stays too.
        let rim = |v: u32| self.is[v as usize][1] > 0.999;
        let own: HashSet<(u32, u32)> = made.iter().flat_map(|t| (0..3).map(move |k| (t.0[k], t.0[(k + 1) % 3]))).filter(|e| rim(e.0) && rim(e.1)).collect();
        let open: HashMap<u32, u32> = own.iter().filter(|e| !own.contains(&(e.1, e.0))).copied().collect();
        let ends: HashSet<u32> = open.values().copied().collect();
        let whole = open.keys().filter(|a| !ends.contains(a)).count() == 1 && ends.len() == open.len();
        if !whole {
            for (t, _) in all.iter().filter(|t| t.0.iter().any(|v| rim(*v))) { t.iter().for_each(|v| stay[to(*v)] = true) }
            made = less(&stay);
        }
        if !small { self.turned(&mut made) }
        made
    }

    /// Splinters are what is left where points of one line went: the edge along each is turned across the two triangles it parts.
    fn turned(&self, tris: &mut [([u32; 3], bool)]) {
        let p = |v: u32| self.at[v as usize];
        let face = |t: [u32; 3]| cross(sub(p(t[1]), p(t[0])), sub(p(t[2]), p(t[0])));
        let thin = |t: [u32; 3]| { let l = (0..3).map(|k| len(sub(p(t[k]), p(t[(k + 1) % 3])))).fold(0f32, f32::max); l * l / len(face(t)).max(1e-12) };
        for _ in 0..4 {
            let mut at: HashMap<(u32, u32), usize> = HashMap::new();
            for (i, (t, _)) in tris.iter().enumerate() { for k in 0..3 { at.insert((t[k], t[(k + 1) % 3]), i); } }
            let mut done = vec![false; tris.len()];
            let mut any = false;
            for i in 0..tris.len() {
                let (t, wet) = tris[i];
                let was = thin(t);
                if done[i] || was < 16. { continue }
                let long = |k: usize| len(sub(p(t[k]), p(t[(k + 1) % 3])));
                let k = (0..3).max_by(|a, b| long(*a).total_cmp(&long(*b))).unwrap_or(0);
                let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]);
                let Some(j) = at.get(&(b, a)).copied().filter(|j| !done[*j] && *j != i && tris[*j].1 == wet) else { continue };
                let Some(d) = tris[j].0.into_iter().find(|v| *v != a && *v != b) else { continue };
                if at.contains_key(&(c, d)) || at.contains_key(&(d, c)) { continue }
                let (x, y) = ([c, a, d], [d, b, c]);
                let way = add(face(t), face(tris[j].0));
                if dot(face(x), way) <= 0. || dot(face(y), way) <= 0. || thin(x).max(thin(y)) >= was.max(thin(tris[j].0)) { continue }
                (tris[i].0, tris[j].0) = (x, y);
                (done[i], done[j], any) = (true, true, true);
            }
            if !any { break }
        }
    }

    /// The rims of the upper and the lower lid, from the inner corner.
    pub fn lids(&self) -> [Vec<V3>; 2] {
        let b = self.base;
        if let Some(c) = &b.chains { return [0, 1].map(|k| b.nets.chain(&c.lid[k]).iter().map(|v| self.at[*v as usize]).collect()) }
        [row(b, "Eb", 0..9), row(b, "Eb", [0].into_iter().chain((8..16).rev()))].map(|r| b.nets.chain(&r).iter().map(|v| self.at[*v as usize]).collect())
    }

    /// Where the lids meet beside the nose.
    pub fn corner(&self) -> V3 {
        self.at[self.base.chains.as_ref().map_or_else(|| self.base.point("Ea0"), |c| c.lid[0][0] as usize)]
    }

    /// How far each point moves in a shape, whole, on the left side.
    pub fn feels(&self, name: &str) -> Vec<V3> {
        let b = self.base;
        let by = b.nets.smooth(&b.nets.through(&felt(&self.head, b, name), 6));
        by.into_iter().map(|d| mul(d, self.cm)).collect()
    }
}

/// How much of a shape a place has: all of it, or that of one side, both sharing the middle.
pub fn sided(name: &str, x: f32, cm: f32) -> f32 {
    match name.rsplit_once('_') {
        Some((_, "l")) => ease((x / cm + 0.6) / 1.2),
        Some((_, "r")) => ease((0.6 - x / cm) / 1.2),
        _ => 1.,
    }
}

/// A shape's name without its side.
pub fn whole(name: &str) -> &str {
    name.strip_suffix("_l").or(name.strip_suffix("_r")).unwrap_or(name)
}

/// What the head's skin does, asked at places near it: hair, brows and lashes go with it.
pub struct Near<'a> {
    tree: Bvh,
    tris: Vec<[u32; 3]>,
    cast: &'a Cast,
    moves: Vec<(String, Vec<V3>)>,
}

impl<'a> Near<'a> {
    pub fn new(cast: &'a Cast, names: &[String]) -> Near<'a> {
        let tris: Vec<[u32; 3]> = cast.base.nets.tris(&cast.at, &|_| 1).into_iter().filter(|(t, _)| t.iter().all(|v| cast.is[*v as usize][2] < 0.02)).map(|t| t.0).collect();
        let mut ways: Vec<&str> = names.iter().map(|n| whole(n)).collect();
        ways.sort_unstable();
        ways.dedup();
        let moves = ways.par_iter().map(|n| (n.to_string(), cast.feels(n))).collect();
        Near { tree: Bvh::new(tris.iter().map(|t| t.map(|v| cast.at[v as usize])).collect()), tris, cast, moves }
    }

    /// The left half's movement in a shape, by the finest net's points.
    pub fn of(&self, name: &str) -> &[V3] {
        self.moves.iter().find(|m| m.0 == whole(name)).map_or(&[], |m| &m.1)
    }

    /// The points a place goes with and their shares, `on` being the place on the skin it is held by.
    pub fn held(&self, on: V3) -> Option<([u32; 3], [f32; 3])> {
        self.within(on, 4. * self.cast.cm)
    }

    pub fn within(&self, on: V3, most: f32) -> Option<([u32; 3], [f32; 3])> {
        let q = [on[0].abs(), on[1], on[2]];
        let (_, p, t) = self.tree.nearest(q, most)?;
        let v = self.tris[t as usize];
        Some((v, shares(p, v.map(|v| self.cast.at[v as usize]))))
    }

    /// How far what is held there moves in a shape.
    pub fn moved(&self, name: &str, held: &Option<([u32; 3], [f32; 3])>, x: f32) -> V3 {
        let Some((v, w)) = held else { return [0.; 3] };
        let by = self.of(name);
        if by.is_empty() { return [0.; 3] }
        let d = (0..3).fold([0.; 3], |s, k| add(s, mul(by[v[k] as usize], w[k])));
        mul([if x < 0. { -d[0] } else { d[0] }, d[1], d[2]], sided(name, x, self.cast.cm))
    }
}

/// A head's own triangles, still apart from the body's.
pub struct Top {
    skin: Skin,
    /// The finest net's point each of its points is.
    from: Vec<u32>,
    wet: Vec<bool>,
}

impl Top {
    pub fn of(cast: &Cast, want: usize) -> Top {
        let mut to = vec![u32::MAX; cast.at.len()];
        let mut top = Top { skin: Skin::default(), from: Vec::new(), wet: Vec::new() };
        for (t, wet) in cast.tris(want) {
            let t = t.map(|v| {
                if to[v as usize] == u32::MAX {
                    to[v as usize] = top.from.len() as u32;
                    top.from.push(v);
                    top.skin.at.push(cast.at[v as usize]);
                }
                to[v as usize]
            });
            top.skin.tris.push(t);
            top.wet.push(wet);
        }
        top
    }

    pub fn count(&self) -> usize {
        self.skin.tris.len()
    }

    /// How far apart the points of its rim are.
    pub fn apart(&self, cut: Cut) -> f32 {
        let mut rim: Vec<V3> = self.skin.at.iter().filter(|p| cut(**p).abs() < 1e-5).copied().collect();
        if rim.len() < 3 { return 0. }
        let mid = rim.iter().map(|p| p[1]).sum::<f32>() / rim.len() as f32;
        rim.sort_by(|a, b| a[0].atan2(mid - a[1]).total_cmp(&b[0].atan2(mid - b[1])));
        rim.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>() / (rim.len() - 1) as f32
    }

    /// The body's half skin sewn to its rim, without the head itself. Gives where its points are, which are to stay.
    pub fn sew(&self, s: &mut Skin, cut: Cut, near: f32) -> Result<HashSet<[u32; 3]>, String> {
        s.cap_loose(cut, near);
        let own = s.tris.len();
        s.sew(&self.skin, cut, near)?;
        s.tris.drain(own..own + self.skin.tris.len());
        Ok(self.skin.at.iter().map(|p| p.map(f32::to_bits)).collect())
    }

    /// The head's triangles put after the body's. For each point the finest net's it is, and for each triangle what it is of.
    pub fn put(&self, s: &mut Skin) -> (Vec<Option<u32>>, Vec<Side>) {
        let was: HashMap<[u32; 3], u32> = s.at.iter().enumerate().map(|(v, p)| (p.map(f32::to_bits), v as u32)).collect();
        let mut of = vec![None; s.at.len()];
        let to: Vec<u32> = self.skin.at.iter().zip(&self.from).map(|(p, f)| {
            let v = was.get(&p.map(f32::to_bits)).copied().unwrap_or_else(|| { s.at.push(*p); of.push(None); s.at.len() as u32 - 1 });
            of[v as usize] = Some(*f);
            v
        }).collect();
        let mut is = vec![Side::Body; s.tris.len()];
        s.tris.extend(self.skin.tris.iter().map(|t| t.map(|v| to[v as usize])));
        is.extend(self.wet.iter().map(|w| if *w { Side::Mouth } else { Side::Head }));
        (of, is)
    }
}

/// What a triangle is of.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Side {
    Body,
    Head,
    Mouth,
}
