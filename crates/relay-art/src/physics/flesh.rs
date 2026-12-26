//! A figure's body as bodies: which bones carry weight, how each is shaped, what it weighs and how
//! far it bends. Its own chains hang against these, and a ragdoll is made of them.

use super::m::*;
use super::shape::Convex;
use super::world::{Body, Heft, World, FREE};
use crate::rig::moved::plain;
use crate::rig::{globals, Figure};
use serde::Serialize;

/// One body of a figure, in its bone's own space.
#[derive(Debug, Clone)]
pub struct Limb {
    pub bone: usize,
    /// Its bone's name in Unreal's words.
    pub plain: String,
    /// The limb it hangs on, before it in the list.
    pub parent: Option<usize>,
    pub shape: Convex,
    pub heft: Heft,
    /// All the bones that go with it, its own first.
    pub bones: Vec<usize>,
    /// Where it hangs in the limb above: the joint's own axes in its bone's space, its first the
    /// one it bends about, its third along it. And how far it goes about each, in radians.
    pub frame: Q,
    pub ang: [[f64; 2]; 3],
}

/// A figure's bodies and how they hang together, for an engine's own ragdoll.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Said {
    pub bodies: Vec<SaidBody>,
    pub constraints: Vec<SaidJoint>,
    /// Two bones whose bodies pass through each other though no joint is between them. Those of a
    /// joint always do.
    pub pass: Vec<[String; 2]>,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct SaidBody {
    pub bone: String,
    /// `capsule`: from, to, radius. `box`: its middle and half sizes, square to the bone. All in the bone's own space.
    pub shape: &'static str,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub from: Option<V>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub to: Option<V>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub radius: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub at: Option<V>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub half: Option<V>,
    pub mass_kg: f64,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct SaidJoint {
    pub bone: String,
    pub on: String,
    /// The joint's own axes in the bone's space: x y z w.
    pub frame: Q,
    /// Least and most degrees about each of them.
    pub bend: [f64; 2],
    pub side: [f64; 2],
    pub twist: [f64; 2],
}

fn group(p: &str) -> Option<&'static str> {
    ["pelvis", "spine", "neck", "head", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot"].into_iter().find(|k| p.strip_prefix(k).is_some_and(|r| r.is_empty() || r.starts_with('_')) && !p.contains("twist") && !p.contains("correct") && !p.contains("ik"))
}

/// A share of a body's weight by what it is of, and how thick a limb is taken to be of its skin.
const SHARES: [(&str, f64); 10] = [("pelvis", 14.), ("spine", 32.), ("neck", 1.8), ("head", 6.4), ("upperarm", 2.7), ("lowerarm", 1.6), ("hand", 0.6), ("thigh", 11.), ("calf", 4.6), ("foot", 1.4)];

/// Points spread evenly over all ways there are.
fn ways(n: usize) -> impl Iterator<Item = V> {
    (0..n).map(move |i| {
        let z = 1. - (2 * i + 1) as f64 / n as f64;
        let (r, a) = ((1. - z * z).sqrt(), i as f64 * 2.399963229728653);
        [r * a.cos(), r * a.sin(), z]
    })
}

/// Of each triangle, how many hang together with it.
fn pieces(m: &relay_mesh::Mesh) -> Vec<usize> {
    let mut of: Vec<u32> = (0..m.positions.len() as u32).collect();
    let root = |of: &mut Vec<u32>, mut v: u32| { while of[v as usize] != v { of[v as usize] = of[of[v as usize] as usize]; v = of[v as usize] } v };
    for t in m.tris() { let a = root(&mut of, t[0]); for v in &t[1..] { let b = root(&mut of, *v); of[b as usize] = a } }
    let on: Vec<u32> = m.tris().map(|t| root(&mut of, t[0])).collect();
    let mut many = vec![0; of.len()];
    on.iter().for_each(|r| many[*r as usize] += 1);
    on.iter().map(|r| many[*r as usize]).collect()
}

/// The bodies of a figure, the ones that others hang on first. `rest`: its bones at rest.
pub fn limbs(f: &Figure) -> Vec<Limb> {
    // Hair weighs next to nothing and holds nothing up: with the layers of its coat as flesh a wolf is three wolves.
    let f = &*f.unhaired();
    let n = f.joints.len();
    let rest: Vec<Pose> = globals(&f.joints, &f.rest()).iter().map(|t| Pose::new(wide(t.t), qnorm(t.r.map(f64::from)))).collect();
    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
    let added = crate::rig::swing::added(f);
    // The skin each bone has most of, clothes and what swings left out where there is a body under them.
    let (swing, worn) = (f.mesh.u32s("swing"), f.mesh.u32s("worn"));
    let mut skin: Vec<Vec<V>> = vec![Vec::new(); n];
    for bare in [true, false] {
        let mut met = vec![false; f.skin.len()];
        let had: Vec<bool> = skin.iter().map(|s| s.len() >= 8).collect();
        for t in 0..f.mesh.faces() {
            if swing.is_some_and(|s| s[t] > 0) || bare && worn.is_some_and(|w| w[t] > 0) { continue }
            for v in f.mesh.face_verts(t).iter().map(|v| *v as usize) {
                let j = f.skin[v][0].0 as usize;
                if !had[j] && !std::mem::replace(&mut met[v], true) { skin[j].push(wide(f.mesh.positions[v])) }
            }
        }
    }
    let human = ["pelvis", "head", "thigh_l", "calf_l", "upperarm_l"].iter().all(|k| names.iter().any(|n| n == k));
    // Which bones are bodies; the rest go with the one above them that is.
    let mut own = vec![false; n];
    if human {
        let spine: Vec<usize> = (0..n).filter(|j| group(&names[*j]) == Some("spine")).collect();
        for j in 0..n {
            own[j] = match group(&names[j]) {
                None => false,
                // Three for the back, however many bones it has.
                Some("spine") => { let k = spine.iter().position(|s| *s == j).unwrap_or(0); spine.len() <= 3 || (k + 1) * 3 / spine.len() > k * 3 / spine.len() }
                Some("neck") => !(0..j).any(|k| group(&names[k]) == Some("neck")),
                Some(g) => !(0..j).any(|k| names[k] == names[j] && group(&names[k]) == Some(g)),
            } && !added[j];
        }
    } else {
        let size = |j: usize| { let (lo, hi) = super::shape::bounds(skin[j].iter().copied()); if skin[j].len() < 8 { 0. } else { len(sub(hi, lo)) } };
        let most = (0..n).map(size).fold(0., f64::max);
        for j in 0..n { own[j] = !added[j] && size(j) > most * 0.12 }
        // The largest forty.
        let mut all: Vec<usize> = (0..n).filter(|j| own[*j]).collect();
        all.sort_by(|a, b| size(*b).total_cmp(&size(*a)).then(a.cmp(b)));
        all.iter().skip(40).for_each(|j| own[*j] = false);
    }
    let mut of: Vec<Option<usize>> = vec![None; n];
    let mut out: Vec<Limb> = Vec::new();
    for j in 0..n {
        let up = f.joints[j].parent.and_then(|p| of[p]);
        if !own[j] {
            of[j] = up;
            if let (Some(u), false) = (up, added[j]) { out[u].bones.push(j) }
            continue;
        }
        of[j] = Some(out.len());
        out.push(Limb { bone: j, plain: names[j].clone(), parent: up, shape: Convex::ball(O, 0.01), heft: Heft::NONE, bones: vec![j], frame: STILL, ang: [FREE; 3] });
    }
    // What is above the first body, a clavicle's own skin and such, has gone with none: the first takes it.
    let tall = { let (lo, hi) = f.mesh.bounds().map_or((O, O), |(a, b)| (wide(a), wide(b))); (hi[2] - lo[2]).max(0.01) };
    for i in 0..out.len() {
        let at = rest[out[i].bone];
        let kind = if human { group(&out[i].plain) } else { None };
        // To the next body along it, or as far as its own skin goes.
        let next = (i + 1..out.len()).filter(|k| out[*k].parent == Some(i)).map(|k| rest[out[k].bone].x).max_by(|a, b| len(sub(*a, at.x)).total_cmp(&len(sub(*b, at.x))));
        let mut p: Vec<V> = out[i].bones.iter().flat_map(|b| skin[*b].iter().copied()).collect();
        // A neck as thick as it is long is no capsule: one that fits between its ends is so thin that the nape goes into the floor. It is as its skin is, without the shoulders.
        let thick = kind == Some("neck") && next.is_some_and(|end| {
            let d = sub(end, at.x);
            let (own, mut far): (Vec<V>, Vec<f64>) = p.iter().filter_map(|q| { let t = dot(sub(*q, at.x), d) / dot(d, d).max(1e-12); (0.15..1.15).contains(&t).then(|| (*q, len(sub(*q, mad(at.x, d, t))))) }).unzip();
            far.sort_by(f64::total_cmp);
            let thick = own.len() >= 12 && far[far.len() * 3 / 5] > len(d) * 0.48;
            if thick { p = own }
            thick
        });
        if !thick && matches!(kind, Some("upperarm" | "lowerarm" | "thigh" | "calf" | "neck")) {
            // Its own bone alone: a shoulder's skin is no arm.
            let end = next.unwrap_or(add(at.x, [0., 0., -0.1 * tall]));
            let d = sub(end, at.x);
            let mut far: Vec<f64> = p.iter().filter_map(|q| { let t = dot(sub(*q, at.x), d) / dot(d, d).max(1e-12); (0.15..0.85).contains(&t).then(|| len(sub(*q, mad(at.x, d, t)))) }).collect();
            far.sort_by(f64::total_cmp);
            let usual = tall * match kind { Some("thigh") => 0.045, Some("calf") => 0.03, Some("neck") => 0.03, Some("upperarm") => 0.026, _ => 0.021 };
            let r = far.get(far.len() * 3 / 5).copied().unwrap_or(usual).clamp(usual * 0.5, usual * 2.2).min(len(d) * 0.48);
            let u = unit(d);
            let (a, b) = (mad(at.x, u, r * 0.6), mad(end, u, -r * if kind == Some("calf") { 0.2 } else { 0.5 }));
            out[i].shape = Convex::capsule(at.undo().point(a), at.undo().point(b), r);
        } else {
            if p.len() < 4 {
                let r = 0.02 * tall;
                p = vec![at.x, next.unwrap_or(add(at.x, [0., 0., r]))].into_iter().flat_map(|q| ways(12).map(move |w| mad(q, w, r))).collect();
            }
            // What stands far out of it, a feather or a blade, is no part of its shape. Told by where
            // it is, not by how many points are there: a face has more than the back of a head.
            let cell = 0.02 * tall;
            let mut even = p.clone();
            even.sort_by_key(|q| q.map(|x| (x / cell).floor() as i64));
            even.dedup_by_key(|q| q.map(|x| (x / cell).floor() as i64));
            let mid = mul(even.iter().fold(O, |s, q| add(s, *q)), 1. / even.len() as f64);
            let mut far: Vec<f64> = even.iter().map(|q| len(sub(*q, mid))).collect();
            far.sort_by(f64::total_cmp);
            let most = far[far.len() * 9 / 10] * 1.35;
            p.retain(|q| len(sub(*q, mid)) <= most);
            // The farthest point each of many ways: round enough, and quick.
            let round: Vec<V> = ways(42).map(|w| p.iter().copied().max_by(|a, b| dot(*a, w).total_cmp(&dot(*b, w))).expect("a point")).map(|q| at.undo().point(q)).collect();
            out[i].shape = Convex::hull(&round).unwrap_or(Convex::ball(O, 0.02 * tall));
        }
    }
    // Weights: a person's by its height and girth, shared as a body's is; any other's by its size.
    let own: Vec<f64> = out.iter().map(|l| l.shape.volume()).collect();
    let mut mass: Vec<f64> = own.iter().map(|v| (v * 1000.).max(1e-4)).collect();
    if human {
        let all = (mass.iter().sum::<f64>() * 0.9).clamp(13. * tall * tall, 40. * tall * tall);
        let share: Vec<f64> = out.iter().map(|l| SHARES.iter().find(|s| Some(s.0) == group(&l.plain)).map_or(1., |s| s.1) / if group(&l.plain) == Some("spine") { out.iter().filter(|o| group(&o.plain) == Some("spine")).count() as f64 } else { 1. }).collect();
        let sum: f64 = share.iter().sum();
        // Half as a body's usually is, half as this one is made.
        let made: f64 = mass.iter().sum();
        for (m, s) in mass.iter_mut().zip(&share) { *m = all * (0.6 * s / sum + 0.4 * *m / made) }
    } else {
        // A hull rounds out every hollow of what it is round: all of them together weigh what its skin holds.
        // What is small lies on it and holds nothing: a lock is a sheet, open under it.
        let small = pieces(&f.mesh);
        let holds: f64 = f.mesh.tris().zip(small).filter(|t| t.1 >= 64).map(|(t, _)| { let [a, b, c] = t.map(|v| wide(f.mesh.positions[v as usize])); dot(a, cross(b, c)) / 6. }).sum();
        let by = ((holds.abs() - f.fluff as f64).max(holds.abs() * 0.4) * 1000. / mass.iter().sum::<f64>().max(1e-9)).clamp(0.2, 1.);
        mass.iter_mut().for_each(|m| *m *= by);
    }
    for (l, m) in out.iter_mut().zip(mass) {
        let (v, at, i) = solid(&l.shape);
        let k = m / v.max(1e-12);
        l.heft = Heft { mass: m, at, inertia: i.map(|r| mul(r, k)) };
        let least = m * (l.shape.reach * 0.25).powi(2);
        (0..3).for_each(|k| l.heft.inertia[k][k] = l.heft.inertia[k][k].max(least));
    }
    for i in 0..out.len() { let (q, a) = limits(&out, i, &rest, human); (out[i].frame, out[i].ang) = (q, a) }
    out
}

/// A convex piece's volume, middle and inertia about it, as if of density one.
fn solid(s: &Convex) -> (f64, V, M) {
    if s.r > 0. && s.p.len() <= 2 {
        let (a, b) = (s.p[0], *s.p.last().expect("a point"));
        let (l, r) = (len(sub(b, a)), s.r);
        let (c, e) = (std::f64::consts::PI * r * r * l, 4. / 3. * std::f64::consts::PI * r.powi(3));
        let along = c * r * r / 2. + e * 0.4 * r * r;
        let round = c * (r * r / 4. + l * l / 12.) + e * (0.4 * r * r + l * l / 4. + 0.375 * l * r);
        let u = if l > 1e-9 { unit(sub(b, a)) } else { [0., 0., 1.] };
        let i = std::array::from_fn(|x| std::array::from_fn(|y| (if x == y { round } else { 0. }) + (along - round) * u[x] * u[y]));
        return (c + e, mul(add(a, b), 0.5), i);
    }
    let (mut v, mut at, mut cov) = (0., O, [[0.; 3]; 3]);
    let o = s.middle;
    for t in s.fans() {
        let q = t.map(|x| sub(x, o));
        let d = dot(q[0], cross(q[1], q[2]));
        v += d / 6.;
        let s = add(add(q[0], q[1]), q[2]);
        at = mad(at, s, d / 24.);
        for i in 0..3 { for j in 0..3 { cov[i][j] += d / 120. * (q[0][i] * q[0][j] + q[1][i] * q[1][j] + q[2][i] * q[2][j] + s[i] * s[j]) } }
    }
    if v < 1e-12 { return (1e-9, o, [[1e-12, 0., 0.], [0., 1e-12, 0.], [0., 0., 1e-12]]) }
    let at = mul(at, 1. / v);
    let c: M = std::array::from_fn(|i| std::array::from_fn(|j| cov[i][j] - v * at[i] * at[j]));
    let tr = c[0][0] + c[1][1] + c[2][2];
    (v, add(at, o), std::array::from_fn(|i| std::array::from_fn(|j| if i == j { tr - c[i][j] } else { -c[i][j] })))
}

/// The turn whose X, Y and Z are these.
fn frame(x: V, z: V) -> Q {
    let z = unit(z);
    let x = unit(mad(x, z, -dot(x, z)));
    let y = cross(z, x);
    quat(&flip(&[x, y, z]))
}

/// A joint's own axes in its bone's space and how far it goes about each. Of a person: X is what it
/// bends about, forward or as a knee and an elbow do; Y to its side; Z along it, its twist.
fn limits(all: &[Limb], i: usize, rest: &[Pose], human: bool) -> (Q, [[f64; 2]; 3]) {
    let l = &all[i];
    let at = rest[l.bone];
    let kids = all.iter().filter(|o| o.parent == Some(i)).map(|o| rest[o.bone].x).max_by(|a, b| len(sub(*a, at.x)).total_cmp(&len(sub(*b, at.x))));
    let middle = at.point(l.shape.middle);
    let along = { let d = sub(kids.unwrap_or(middle), at.x); if len(d) > 1e-4 { unit(d) } else { [0., 0., 1.] } };
    // How far up from level it points at rest: an arm goes from hanging to nearly upright.
    let up = along[2].clamp(-1., 1.).asin().to_degrees();
    let deg = |a: [[f64; 2]; 3]| a.map(|r| r.map(f64::to_radians));
    let kind = if human { group(&l.plain) } else { None };
    // Bodies face -Y: a turn about +X takes a head forward and a shin back.
    let left = l.plain.ends_with("_l");
    let mirror = |r: [f64; 2]| if left { r } else { [-r[1], -r[0]] };
    let spine = all.iter().filter(|o| group(&o.plain) == Some("spine")).count().max(1) as f64;
    let (x, z, ang) = match kind {
        Some("spine") => ([1., 0., 0.], [0., 0., 1.], deg([[-15., 40.], [-22., 22.], [-28., 28.]].map(|r| r.map(|x| x / spine * 1.6)))),
        Some("neck") => ([1., 0., 0.], [0., 0., 1.], deg([[-25., 25.], [-20., 20.], [-30., 30.]])),
        Some("head") => ([1., 0., 0.], [0., 0., 1.], deg([[-30., 30.], [-22., 22.], [-45., 45.]])),
        // Out to its side, an arm goes forward about the upright and up and down about the way ahead.
        Some("upperarm") => (cross(along, [0., -1., 0.]), along, deg([[-45., 110.], mirror([up - 80., 95. + up]), [-60., 60.]])),
        Some("lowerarm") => (cross(along, [0., -1., 0.]), along, deg([[-3., 145.], [-3., 3.], [-70., 70.]])),
        Some("hand") => (cross(along, [0., -1., 0.]), along, deg([[-65., 65.], [-25., 25.], [-15., 15.]])),
        // A turn about -X brings a leg that hangs forward.
        Some("thigh") => ([-1., 0., 0.], along, deg([[-20., 115.], mirror([-40., 22.]), [-30., 30.]])),
        Some("calf") => ([1., 0., 0.], along, deg([[-3., 145.], [-3., 3.], [-10., 10.]])),
        Some("foot") => ([1., 0., 0.], along, deg([[-25., 45.], [-15., 15.], [-18., 18.]])),
        _ => (aside(along), along, deg([[-40., 40.], [-40., 40.], [-20., 20.]])),
    };
    let x = if len(cross(x, z)) < 1e-3 { aside(z) } else { x };
    (qmul(qinv(at.q), frame(x, z)), ang)
}

fn r(x: f64, by: f64) -> f64 { let y = (x * by).round() / by; if y == 0. { 0. } else { y } }

/// Whether two bodies that no joint is between are to pass through each other: they lie `deep` in
/// each other as the body stands, hips and a belly, or both hang on one piece of the back.
pub(super) fn pass(all: &[Limb], a: usize, b: usize, deep: f64) -> bool {
    deep > 0.012 || all[a].parent == all[b].parent && all[a].parent.is_some_and(|p| all[p].plain.starts_with("spine"))
}

/// The same, as a file says it.
pub fn said(f: &Figure) -> Option<Said> {
    let all = limbs(f);
    if all.len() < 2 { return None }
    let name = |i: usize| f.joints[all[i].bone].name.clone();
    let mm = |v: V| v.map(|x| r(x, 1e4));
    // As the file has them, a hull as its box: a box reaches farther, and what lies in it is another's.
    let rest = globals(&f.joints, &f.rest());
    let mut w = World::default();
    w.floor = None;
    for l in &all {
        let (s, t) = (&l.shape, &rest[l.bone]);
        w.add(Body::fixed(&l.plain, vec![if s.p.len() == 2 { s.clone() } else { Convex::block(s.lo, s.hi) }], Pose::new(wide(t.t), qnorm(t.r.map(f64::from)))));
    }
    let pairs = (0..all.len()).flat_map(|b| (0..b).map(move |a| (a, b))).filter(|(a, b)| all[*b].parent != Some(*a) && pass(&all, *a, *b, w.sunk(*b, &[*a])));
    Some(Said {
        pass: pairs.map(|(a, b)| [name(a), name(b)]).collect(),
        bodies: all.iter().enumerate().map(|(i, l)| {
            let (s, mass) = (&l.shape, r(l.heft.mass, 100.));
            if s.p.len() == 2 { return SaidBody { bone: name(i), shape: "capsule", from: Some(mm(s.p[0])), to: Some(mm(s.p[1])), radius: Some(r(s.r, 1e4)), at: None, half: None, mass_kg: mass } }
            let (at, half) = (mul(add(s.lo, s.hi), 0.5), mul(sub(s.hi, s.lo), 0.5));
            SaidBody { bone: name(i), shape: "box", from: None, to: None, radius: None, at: Some(mm(at)), half: Some(mm(half)), mass_kg: mass }
        }).collect(),
        constraints: all.iter().enumerate().filter_map(|(i, l)| l.parent.map(|p| {
            let d = l.ang.map(|a| a.map(|x| r(x.to_degrees(), 10.)));
            SaidJoint { bone: name(i), on: name(p), frame: l.frame.map(|x| r(x, 1e5)), bend: d[0], side: d[1], twist: d[2] }
        })).collect(),
    })
}
