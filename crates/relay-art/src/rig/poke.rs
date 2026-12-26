//! What comes through what as a dressed body moves: skin through a shirt, a shirt through the
//! jacket over it. At rest each garment lies on what is under it; in a pose each point that was
//! covered is asked whether it is still on the inner side of the cloth that covered it.

use super::{smooth_normals, Clip, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use serde::Serialize;

// Lengths are those of a person: a body has them by its own size ([`size`]).

/// Further than this under a garment nothing is covered by it.
const DEEP: f32 = 0.06;
/// What is through by less than this does not show: a thread's thickness.
const THIN: f32 = 0.002;
/// Less of it than this, square centimetres, nobody sees: of a garment through another, which has a colour of its own, and
/// of skin, of which there is some beside every edge.
const SEEN: [f32; 2] = [0.8, 1.6];
/// Poses of a clip that are looked at.
const TIMES: usize = 16;
/// What came through a plate this near its edge looks like what one sees beside it.
const BESIDE: f32 = 0.035;
/// Marks a material as one of [`Figure::named`], not of `mats`.
const NAMED: u32 = 1 << 31;

/// One garment, or plate, that something came through in a clip.
#[derive(Debug, Clone, Serialize)]
pub struct Poke {
    /// The materials: the garment's, and that of what came through it.
    pub garment: String,
    pub through: String,
    /// The worst, millimetres, and the most of it seen at once, square centimetres.
    pub mm: f32,
    pub cm2: f32,
    pub time: f32,
    pub bone: String,
    /// Where it is then, for a camera.
    pub at: V3,
    /// How much of that was by the edge of a plate, past which one sees more of it: one takes it for a shorter plate.
    #[serde(skip_serializing_if = "none")]
    pub edge: f32,
}

fn none(x: &f32) -> bool { *x <= 0. }

/// How large a body is to what comes through on it: on one of half a metre its other leg is nearer than a
/// person's skin is to a wide sleeve. What a shoe adds to its height is not it. A little over a person's it is as that.
pub fn size(f: &Figure) -> f32 {
    let k = super::motion::size_of(f, &super::globals(&f.joints, &f.rest()));
    if k > 1.35 { k } else { k.min(1.) }
}

/// What is through by less than this on it does not show. A thread is none thicker on a giant.
fn thin(k: f32) -> f32 { THIN * k.min(1.) }

/// A point under a plate: which face's middle or point it is, and where the cloth over it is.
struct Covered {
    /// Three points of the mesh and their shares: a face's middle.
    v: [u32; 3],
    area: f32,
    /// What it is of: a part and its material.
    mat: (u32, u32),
    /// The middle of the cloth over it, at rest.
    over: V3,
}

/// Which of what is through can be seen: not what lies between two thighs, in the pit of an arm or in a
/// fold, with something near before it whichever way one looks.
fn seen(under: &[Covered], deep: &mut [f32], at: &[V3], all: &Bvh, k: f32) {
    under.par_iter().with_min_len(256).zip(deep).filter(|(_, d)| **d > 0.).for_each(|(c, d)| {
        let [a, b, e] = c.v.map(|v| at[v as usize]);
        let n = unit(cross(sub(b, a), sub(e, a)));
        let p = add(mul(add(add(a, b), e), 1. / 3.), mul(n, 2e-3 * k));
        let u = unit(cross(n, if n[0].abs() < 0.8 { [1., 0., 0.] } else { [0., 1., 0.] }));
        let w = cross(n, u);
        let free = (0..8).map(|i| { let (s, c) = (i as f32 * std::f32::consts::FRAC_PI_4).sin_cos(); unit(add(n, add(mul(u, c), mul(w, s)))) }).chain([n]).filter(|r| all.ray(p, *r, 0.35 * k).is_none()).count();
        if free < 3 { *d = 0. }
    });
}

/// Faces under a garment that swings that come through it at the hips in some pose of some clip and
/// are never seen otherwise: they can go. Lower down a leg is seen from below, and stays.
pub fn buried(f: &Figure, clips: &[Clip]) -> Vec<usize> {
    let (Some(worn), Some(swing)) = (f.mesh.u32s("worn"), f.mesh.u32s("swing")) else { return Vec::new() };
    let hips: Vec<f32> = f.joints.iter().zip(super::globals(&f.joints, &f.rest())).filter(|(j, _)| super::moved::plain(&j.name).starts_with("thigh_")).map(|(_, g)| g.t[2]).collect();
    if hips.is_empty() { return Vec::new() }
    let k = size(f);
    let low = hips.iter().sum::<f32>() / hips.len() as f32 - 0.1 * k;
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let (which, over): (Vec<u32>, Vec<[u32; 3]>) = (0..tris.len()).filter(|t| swing[*t] > 0 && worn[*t] > 0 && worn[*t] % 2 == 0).map(|t| (worn[t] / 2, tris[t])).unzip();
    // What is put on after it, a shawl over a dress, is not under it however near it lies.
    let outer = which.iter().copied().max().unwrap_or(0);
    let top = over.iter().flatten().map(|v| f.mesh.positions[*v as usize][2]).fold(f32::MIN, f32::max);
    // A hand on a hip goes into a coat's side for a moment, and is not under it.
    let mut hand = vec![false; f.joints.len()];
    for j in 0..hand.len() { hand[j] = super::moved::plain(&f.joints[j].name).starts_with("hand_") || f.joints[j].parent.is_some_and(|p| hand[p]) }
    let of_hand = |t: usize| tris[t].iter().any(|v| f.skin[*v as usize].iter().filter(|(b, _)| hand[*b as usize]).map(|x| x.1).sum::<f32>() > 0.5);
    let mut left: Vec<(usize, bool)> = (0..tris.len()).filter(|t| swing[*t] == 0 && worn[*t] / 2 < outer && !of_hand(*t)).filter(|t| tris[*t].iter().all(|v| (low..top).contains(&f.mesh.positions[*v as usize][2]))).map(|t| (t, false)).collect();
    for c in clips {
        for i in (0..c.frames.len()).step_by(c.frames.len().div_ceil(TIMES).max(1)) {
            if left.is_empty() { return Vec::new() }
            let at = f.posed(&c.frames[i], &[]);
            let tree = Bvh::new(over.iter().map(|t| t.map(|v| at[v as usize])).collect());
            left = left.into_par_iter().with_min_len(128).filter_map(|(t, came)| {
                let [a, b, e] = tris[t].map(|v| at[v as usize]);
                let n = unit(cross(sub(b, a), sub(e, a)));
                // By its corners too: a large one is often only partly out.
                let mid = mul(add(add(a, b), e), 1. / 3.);
                let mut through = false;
                for p in [mid, mul(add(a, mid), 0.5), mul(add(b, mid), 0.5), mul(add(e, mid), 0.5)] {
                    let same = |h: &relay_mesh::bvh::Hit| which[h.tri as usize] > worn[t] / 2 && { let [a, b, e] = over[h.tri as usize].map(|v| at[v as usize]); dot(n, unit(cross(sub(b, a), sub(e, a)))) > 0. };
                    if tree.ray(add(p, mul(n, 1e-4 * k)), n, 0.15 * k).is_some_and(|h| same(&h)) { continue }
                    if tree.ray(p, mul(n, -1.), 0.05 * k).is_some_and(|h| same(&h)) { through = true } else { return None }
                }
                Some((t, came || through))
            }).collect();
        }
    }
    left.into_iter().filter(|x| x.1).map(|x| x.0).collect()
}

/// The frames of a clip that are looked at for what came through, and those half way between them where they are far apart.
pub(super) fn stops(n: usize) -> Vec<usize> { let far = n.div_ceil(TIMES).max(1); (0..n).step_by(if far > 5 { far / 2 } else { far }).collect() }

/// How much one sees of what came through garments that do not swing as they lie at `at`, square metres: only what counts as such.
pub(super) fn bare(f: &Figure, w: &super::look::Worn, sides: &[[V3; 3]], at: &[V3]) -> f32 {
    let (Some(worn), k) = (f.mesh.u32s("worn"), size(f)) else { return 0. };
    let swings = |g: u32| f.mesh.u32s("swing").zip(w.first(g)).is_some_and(|(s, t)| s[t] > 0);
    let mut most: std::collections::BTreeMap<(u32, bool), f32> = Default::default();
    for s in sides {
        let mut here: std::collections::BTreeMap<(u32, bool), f32> = Default::default();
        for p in w.from(at, s).through { *here.entry((p.garment, worn[p.worst as usize] == 0)).or_default() += p.area }
        for (p, a) in here { let m = most.entry(p).or_default(); *m = m.max(a) }
    }
    most.into_iter().filter(|((g, skin), a)| a * 1e4 >= SEEN[usize::from(*skin)] * k * k && !swings(*g)).map(|x| x.1).sum()
}

/// What came through each garment in a clip, as one sees it ([`super::look`]), worst first.
pub fn pokes(f: &Figure, c: &Clip) -> Vec<Poke> {
    let mut out = stiff(f, c);
    let Some(w) = super::look::Worn::new(f).filter(|_| !c.frames.is_empty()) else { return out };
    let (Some(mats), Some(worn)) = (f.mesh.u32s("mat"), f.mesh.u32s("worn")) else { return out };
    let (sides, part) = (super::look::sides(), f.mesh.u32s("part"));
    // A painted figure has one material for all: the body's own are kept beside it.
    let named = f.mesh.u32s("named").filter(|_| !f.named.is_empty());
    let of = |t: usize| (part.map_or(0, |p| p[t]), named.map_or(mats[t], |n| n[t] | NAMED));
    let name = |(part, mat): (u32, u32)| f.parts.get(part as usize).filter(|n| !n.is_empty()).or(if mat & NAMED != 0 { f.named.get((mat & !NAMED) as usize) } else { f.mats.get(mat as usize) }).cloned().unwrap_or_default();
    type Pair = (u32, (u32, u32));
    type Most = std::collections::BTreeMap<Pair, (f32, f32, u32)>;
    // For each pose, garment and what came through it, the side one sees most of it from.
    let seen: Vec<(usize, Most)> = (0..c.frames.len()).step_by(c.frames.len().div_ceil(TIMES).max(1)).collect::<Vec<_>>().into_par_iter().map(|i| {
        let at = f.posed(&c.frames[i], c.morphs.get(i).map_or(&[], |m| m));
        let mut most = std::collections::BTreeMap::new();
        for s in &sides {
            let mut here = Most::new();
            for p in w.from(&at, s).through {
                let e = here.entry((p.garment, of(p.worst as usize))).or_insert((0., 0., p.worst));
                e.0 += p.area;
                if p.deep > e.1 { (e.1, e.2) = (p.deep, p.worst) }
            }
            for (k, x) in here { most.entry(k).and_modify(|o: &mut (f32, f32, u32)| if x.0 > o.0 { *o = x }).or_insert(x); }
        }
        (i, most)
    }).collect();
    let mut pairs: Vec<Pair> = seen.iter().flat_map(|s| s.1.keys().copied()).collect();
    pairs.sort_unstable();
    pairs.dedup();
    for p in pairs {
        let all: Vec<(usize, (f32, f32, u32))> = seen.iter().filter_map(|(i, m)| m.get(&p).map(|x| (*i, *x))).collect();
        let Some((i, (area, _, _))) = all.iter().max_by(|a, b| a.1.0.total_cmp(&b.1.0).then(b.0.cmp(&a.0))).copied() else { continue };
        let (_, mm, t) = all.iter().max_by(|a, b| a.1.1.total_cmp(&b.1.1).then(b.0.cmp(&a.0))).map(|x| x.1).unwrap_or_default();
        let v = f.mesh.face_verts(t as usize)[0] as usize;
        let k = size(f);
        if area * 1e4 < SEEN[usize::from(worn[t as usize] == 0)] * k * k { continue }
        // What a hand holds is not under its glove, however the glove's fingers fold round it.
        let on = |t: usize| super::moved::plain(&f.joints[f.skin[f.mesh.face_verts(t)[0] as usize][0].0 as usize].name);
        if worn[t as usize] == 0 && on(t as usize).starts_with("grip") && w.first(p.0).is_some_and(|g| ["hand", "thumb", "index", "middle", "ring", "pinky", "lowerarm"].iter().any(|b| on(g).starts_with(b))) { continue }
        out.push(Poke { garment: w.first(p.0).map(|t| name(of(t))).unwrap_or_default(), through: name(p.1), mm: (mm * 1e4).round() / 10., cm2: (area * 1e5).round() / 10., time: (i as f32 / c.fps * 100.).round() / 100., bone: f.joints[f.skin[v][0].0 as usize].name.clone(), at: f.there(&c.frames[i], v).map(|x| (x * 100.).round() / 100.), edge: 0. });
    }
    out.sort_by(|a, b| b.cm2.total_cmp(&a.cm2));
    out
}

/// What comes through armour. A plate does not bend: a point that was under one at rest is asked
/// where it is to that plate now, against the plate as it was made.
fn stiff(f: &Figure, c: &Clip) -> Vec<Poke> {
    let Some(plate) = f.mesh.u32s("plate").filter(|p| p.iter().any(|x| *x > 0)) else { return Vec::new() };
    let Some(mats) = f.mesh.u32s("mat") else { return Vec::new() };
    let (at, part, swing) = (&f.mesh.positions, f.mesh.u32s("part"), f.mesh.u32s("swing"));
    let k = size(f);
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let own: Vec<usize> = (0..tris.len()).filter(|t| plate[*t] > 0 && plate[*t] != u32::MAX).collect();
    let tree = Bvh::new(own.iter().map(|t| tris[*t].map(|v| at[v as usize])).collect());
    // A face on the edge of its plate: what is past it came out from under it.
    let mut sides: std::collections::HashMap<[u32; 2], u32> = std::collections::HashMap::new();
    let pair = |t: &[u32; 3], i: usize| [t[i].min(t[(i + 1) % 3]), t[i].max(t[(i + 1) % 3])];
    own.iter().for_each(|t| (0..3).for_each(|i| *sides.entry(pair(&tris[*t], i)).or_default() += 1));
    let mut edge = vec![false; at.len()];
    sides.iter().filter(|(_, n)| **n == 1).for_each(|(e, _)| e.iter().for_each(|v| edge[*v as usize] = true));
    let hems = Bvh::new(sides.iter().filter(|(_, n)| **n == 1).map(|(e, _)| { let [a, b] = e.map(|v| at[v as usize]); [a, b, b] }).collect());
    let normal = smooth_normals(&f.mesh);
    let named = f.mesh.u32s("named").filter(|_| !f.named.is_empty());
    let of = |t: usize| (part.map_or(0, |p| p[t]), named.map_or(mats[t], |n| n[t] | NAMED));
    let under: Vec<(Covered, usize)> = (0..tris.len()).into_par_iter().with_min_len(512).filter_map(|t| {
        if plate[t] > 0 || swing.is_some_and(|s| s[t] > 0) { return None }
        let v = tris[t];
        let [a, b, c] = v.map(|v| at[v as usize]);
        let p = mul(add(add(a, b), c), 1. / 3.);
        let out = unit(v.iter().fold([0.; 3], |s, v| add(s, normal[*v as usize])));
        let h = tree.ray(sub(p, mul(out, 0.001 * k)), out, DEEP * k)?;
        let over = own[h.tri as usize];
        let [d, e, g] = tris[over].map(|v| at[v as usize]);
        if dot(out, cross(sub(e, d), sub(g, d))) <= 0. { return None }
        Some((Covered { v, area: len(cross(sub(b, a), sub(c, a))) / 2., mat: of(t), over: add(p, mul(out, h.t)) }, over))
    }).collect();
    if under.is_empty() || c.frames.is_empty() { return Vec::new() }
    let (covered, over): (Vec<Covered>, Vec<usize>) = under.into_iter().unzip();
    let beside: Vec<bool> = covered.iter().map(|c| hems.nearest(c.over, BESIDE * k).is_some()).collect();
    let frame = |p: [V3; 3]| { let x = unit(sub(p[1], p[0])); let z = unit(cross(x, sub(p[2], p[0]))); (p[0], x, cross(z, x), z) };
    // How far a place is out of the plate that covers it, both as that stood at rest.
    let past = |p: V3, over: usize| -> f32 {
        let Some((d, q, t)) = tree.nearest(p, DEEP * k) else { return 0. };
        let t = own[t as usize];
        if d < thin(k) || plate[t] != plate[over] || tris[t].iter().any(|v| edge[*v as usize]) { return 0. }
        let [a, b, e] = tris[t].map(|v| at[v as usize]);
        if dot(sub(p, q), cross(sub(b, a), sub(e, a))) <= 0. { 0. } else { d }
    };
    // What came through went out by an outer side on its way from where it lay at rest. Deep under a plate that stands off the inner side of
    // its rim may be the nearest, which looks to it: it is still under it.
    let through = |from: V3, to: V3| -> bool {
        let (way, far) = (unit(sub(to, from)), len(sub(to, from)));
        let mut gone = 0.;
        while gone < far {
            let Some(h) = tree.ray(add(from, mul(way, gone)), way, far - gone) else { return false };
            let [a, b, e] = tris[own[h.tri as usize]].map(|v| at[v as usize]);
            if dot(way, cross(sub(b, a), sub(e, a))) > 0. { return true }
            gone += h.t + 1e-5;
        }
        false
    };
    let step = c.frames.len().div_ceil(TIMES).max(1);
    let deep: Vec<(usize, Vec<f32>)> = (0..c.frames.len()).step_by(step).collect::<Vec<_>>().into_par_iter().map(|i| {
        let now = f.posed(&c.frames[i], c.morphs.get(i).map_or(&[], |m| m));
        let mut d: Vec<f32> = covered.iter().zip(&over).map(|(c, o)| {
            // Where it is on the plate that covered it, as that stood at rest.
            let p = mul(c.v.iter().fold([0.; 3], |s, v| add(s, now[*v as usize])), 1. / 3.);
            let ((o0, x0, y0, z0), (o1, x1, y1, z1)) = (frame(tris[*o].map(|v| at[v as usize])), frame(tris[*o].map(|v| now[v as usize])));
            let q = sub(p, o1);
            let p = add(o0, add(mul(x0, dot(q, x1)), add(mul(y0, dot(q, y1)), mul(z0, dot(q, z1)))));
            let d = past(p, *o);
            if d > 0. && through(mul(c.v.iter().fold([0.; 3], |s, v| add(s, at[*v as usize])), 1. / 3.), p) { d } else { 0. }
        }).collect();
        if d.iter().any(|d| *d > 0.) { seen(&covered, &mut d, &now, &Bvh::new(tris.iter().map(|t| t.map(|v| now[v as usize])).collect()), k) }
        (i, d)
    }).collect();
    // One for each plate and what came through it.
    // By the plate's part, and the part and the material of what came through.
    type Pair = (u32, (u32, u32));
    let mut worst: std::collections::BTreeMap<Pair, Poke> = std::collections::BTreeMap::new();
    let name = |(part, mat): (u32, u32)| f.parts.get(part as usize).filter(|n| !n.is_empty()).or(if mat & NAMED != 0 { f.named.get((mat & !NAMED) as usize) } else { f.mats.get(mat as usize) }).cloned().unwrap_or_default();
    for (i, d) in &deep {
        let mut here: std::collections::BTreeMap<Pair, (f32, f32, usize, f32)> = std::collections::BTreeMap::new();
        for (j, x) in d.iter().enumerate().filter(|x| *x.1 > 0.) {
            let e = here.entry((of(over[j]).0, covered[j].mat)).or_default();
            e.0 += covered[j].area;
            if beside[j] { e.3 += covered[j].area }
            if *x > e.1 { (e.1, e.2) = (*x, j) }
        }
        for ((p, m), (area, mm, j, edge)) in here {
            let v = covered[j].v[0] as usize;
            let one = Poke { garment: name(of(over[j])), through: name(m), mm: (mm * 1e4).round() / 10., cm2: (area * 1e5).round() / 10., time: (*i as f32 / c.fps * 100.).round() / 100., bone: f.joints[f.skin[v][0].0 as usize].name.clone(), at: f.there(&c.frames[*i], v).map(|x| (x * 100.).round() / 100.), edge: (edge * 1e5).round() / 10. };
            worst.entry((p, m)).and_modify(|o| if one.cm2 > o.cm2 { *o = one.clone() }).or_insert(one);
        }
    }
    worst.into_values().collect()
}
