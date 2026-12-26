//! Garments cut from the body they are worn on. A shell is laid round the body, smooth where the
//! body is not; cut off at the neck, the cuffs and the hem; taken apart along the seams a tailor
//! would put in; each piece laid flat with as little stretching as can be. The flat pieces are
//! the pattern: their lengths, made longer and wider, are the cloth's, and their places its UVs.

use super::hit::Wall;
use super::pattern::Pattern;
use super::solve::*;
use crate::recipe::{Shape, Solid, Spot, Wear};
use crate::rig::moved::plain;
use crate::rig::{globals, Figure};
use crate::solid::Files;
use rayon::prelude::*;
use relay_mesh::Mesh;
use std::collections::HashMap;

/// What a kind of garment is unless told otherwise.
pub struct Kind {
    pub name: &'static str,
    pub fabric: &'static str,
    pub sleeve: f64,
    pub leg: f64,
    pub neck: f64,
    pub ease: f64,
    pub wide: f64,
    pub long: f64,
    pub skirt: Option<f64>,
    pub open: Option<f64>,
    /// It starts at the waist.
    pub low: bool,
    /// It lies over the shoulders and arms as one, down to the height `sleeve` along the arm is at.
    pub over: bool,
    /// How it is cut unless told ([`super::fit::FITS`]), and the room it has over that.
    pub fit: Option<(&'static str, f64)>,
}

const TOP: Kind = Kind { name: "shirt", fabric: "cotton", sleeve: 0.97, leg: 0.06, neck: 0.1, ease: 0.008, wide: 1.13, long: 1.08, skirt: None, open: None, low: false, over: false, fit: Some(("regular", 0.)) };

pub const KINDS: &[Kind] = &[
    TOP,
    Kind { name: "tshirt", sleeve: 0.33, neck: 0., long: 1.03, ..TOP },
    Kind { name: "jacket", fabric: "denim", sleeve: 0.93, leg: 0.04, neck: 0.3, ease: 0.014, open: Some(0.04), wide: 1.12, long: 1.06, fit: Some(("regular", 0.004)), ..TOP },
    Kind { name: "coat", fabric: "wool", sleeve: 0.93, leg: 0.62, neck: 0.3, ease: 0.016, open: Some(0.03), skirt: Some(0.12), long: 1.04, fit: Some(("regular", 0.005)), ..TOP },
    Kind { name: "vest", fabric: "wool", sleeve: 0., leg: 0.02, neck: 0., ease: 0.012, open: Some(0.03), wide: 1.05, long: 1., fit: Some(("slim", 0.004)), ..TOP },
    Kind { name: "dress", sleeve: 0.2, leg: 0.6, neck: 0., skirt: Some(0.3), long: 1., fit: Some(("slim", 0.)), ..TOP },
    Kind { name: "trousers", fabric: "denim", leg: 0.97, ease: 0.009, wide: 1.1, long: 1.05, low: true, ..TOP },
    Kind { name: "shorts", leg: 0.42, ease: 0.012, wide: 1.12, long: 1., low: true, ..TOP },
    Kind { name: "skirt", leg: 0.45, skirt: Some(0.35), wide: 1.05, long: 1., low: true, fit: None, ..TOP },
    Kind { name: "kilt", fabric: "leather", leg: 0.42, ease: 0.012, skirt: Some(0.2), wide: 1.05, long: 1., low: true, fit: None, ..TOP },
    Kind { name: "cowl", fabric: "wool", sleeve: 0.45, ease: 0.02, wide: 1.06, long: 1.02, over: true, fit: None, ..TOP },
    // `skirt` of these two is how much more cloth there is in them than the way round.
    Kind { name: "apron", fabric: "linen", leg: 0.42, ease: 0.001, wide: 1., long: 1., skirt: Some(0.3), sleeve: 0.2, fit: None, ..TOP },
    Kind { name: "shawl", fabric: "wool", leg: 0.5, ease: 0.003, wide: 1., long: 1., skirt: Some(0.2), sleeve: 0.9, fit: None, ..TOP },
    Kind { name: "neckcloth", fabric: "linen", ease: 0.001, wide: 1., long: 1., fit: None, ..TOP },
    Kind { name: "neckerchief", fabric: "cotton", ease: 0.001, wide: 1., long: 1., fit: None, ..TOP },
];

/// The edges a garment may have; `front` where it is open.
pub const EDGES: &[&str] = &["neck", "waist", "cuff", "hem", "front"];

/// The names of cuts that are still to find their best way round the shoulder and the neck.
const SHOULDER: &str = "shoulder";
const NECK: &str = "throat";

#[derive(Clone)]
struct Ring {
    name: &'static str,
    at: V,
    way: V,
    /// For a shoulder, the elbow.
    past: V,
}

/// Where a body's own bones say a garment ends, and the seams at its shoulders.
struct Plan {
    cuts: Vec<Ring>,
    /// From shoulder to shoulder, what a neck is measured by.
    broad: f64,
    shoulders: Vec<Ring>,
    /// Which cuts go round an arm or a leg, and what they go round; not those said.
    limbs: Vec<(usize, [V; 3])>,
    /// Along each arm, for its sleeve to be unrolled round.
    arms: Vec<[V; 3]>,
    /// Two legs with a seam between them.
    legs: bool,
    /// Where a skirt starts, and the points it hangs round.
    skirt: Option<(f64, Vec<V>)>,
    /// Where a hood is sewn on, and how much more room there is in it.
    hood: Option<(Ring, f64)>,
}

fn middle(p: &[V]) -> V {
    mul(p.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / p.len() as f64)
}

fn along(line: &[V], t: f64) -> (V, V) {
    let l: Vec<f64> = line.windows(2).map(|w| len(sub(w[1], w[0]))).collect();
    let mut d = t * l.iter().sum::<f64>();
    let last = l.len() - 1;
    for (i, l) in l.iter().enumerate() {
        if d <= *l || i == last {
            let way = unit(sub(line[i + 1], line[i]));
            return (add(line[i], mul(way, d)), way);
        }
        d -= l;
    }
    (line[0], [0., 0., 1.])
}

/// The foot of a body's neck and of its head. One made to go under another's head may have no bone
/// for either: then they are where they would be over the middle of its shoulders.
pub fn throat(bone: impl Fn(&str) -> Option<V>) -> Option<(V, V)> {
    let (neck, head) = (bone("neck_01"), bone("head"));
    if let (Some(n), Some(h)) = (neck, head) {
        return Some((n, h));
    }
    let (l, r) = (bone("upperarm_l")?, bone("upperarm_r")?);
    let (middle, broad) = (mul(add(l, r), 0.5), len(sub(l, r)));
    let neck = neck.unwrap_or_else(|| head.map_or(add(middle, [0., 0., broad * 0.2]), |h| add(middle, mul(sub(h, middle), 0.4))));
    Some((neck, head.unwrap_or(add(neck, [0., 0., broad * 0.3]))))
}

/// How low the hem of what hangs as a skirt does is meant to be; none for anything else.
pub fn hem_of(w: &Wear, body: Option<&Figure>) -> Option<f64> {
    let flare = w.skirt.filter(|_| !matches!(w.kind.as_str(), "apron" | "shawl"))?;
    KINDS.iter().find(|k| k.name == w.kind && !k.over)?;
    let p = plan(w, body).ok()?;
    let (top, hem) = (p.skirt.as_ref()?.0, p.cuts.iter().find(|c| c.name == "hem")?.at[2]);
    Some(top - (top - hem) * (1. + flare * flare).sqrt())
}

/// How far a point is from an arm or a leg, as a share of how long that is.
fn from_limb(l: &[V; 3], p: V) -> f64 {
    let off = |a: V, b: V| { let d = sub(b, a); len(sub(p, add(a, mul(d, (dot(sub(p, a), d) / dot(d, d).max(1e-12)).clamp(0., 1.))))) };
    off(l[0], l[1]).min(off(l[1], l[2])) / (len(sub(l[1], l[0])) + len(sub(l[2], l[1]))).max(1e-9)
}

fn plan(w: &Wear, body: Option<&Figure>) -> Result<Plan, String> {
    let mut p = Plan { cuts: Vec::new(), broad: 0., shoulders: Vec::new(), limbs: Vec::new(), arms: Vec::new(), legs: false, skirt: None, hood: None };
    let g = body.map(|f| globals(&f.joints, &f.rest()));
    if let Some(k) = KINDS.iter().find(|k| k.name == w.kind) {
        let (Some(f), Some(g)) = (body, &g) else {
            return Err(format!("a {} finds the arms and legs by bones, and what it is worn on has none: give on= a Figure, or leave the kind out and say where it ends with cuts=[(\"neck\", (x, y, z), (0, 0, 1)), ..]", k.name));
        };
        let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
        let bone = |n: &str| names.iter().position(|x| x == n).map(|i| wide(g[i].t)).ok_or_else(|| {
            let has: Vec<&str> = f.joints.iter().map(|j| j.name.as_str()).take(40).collect();
            format!("a {} needs the bone {n}, and this body has none by that name or a like one; it has {}. Without the kind, cuts=[..] says where it ends", k.name, has.join(", "))
        });
        let leg = |s: &str| -> Result<[V; 3], String> { Ok([bone(&format!("thigh_{s}"))?, bone(&format!("calf_{s}"))?, bone(&format!("foot_{s}"))?]) };
        let legs = [leg("l")?, leg("r")?];
        let middle = mul(add(legs[0][0], legs[1][0]), 0.5);
        let up = [0., 0., 1.];
        if k.low {
            let waist = match bone("spine_01") { Ok(s) => add(s, mul(sub(s, middle), 0.3)), Err(_) => add(middle, [0., 0., 0.12]) };
            p.cuts.push(Ring { name: "waist", at: [waist[0], waist[1], waist[2]], way: [0., -0.06, 1.], past: [0.; 3] });
        } else {
            let (l, r) = (bone("upperarm_l")?, bone("upperarm_r")?);
            p.broad = len(sub(l, r));
            let (neck, head) = throat(|n| bone(n).ok()).unwrap_or((l, r));
            if w.hood {
                bone("head")?;
                // Open at the face: round where a plane goes down through the head's front, its top further forward.
                let j = names.iter().position(|n| n == "head").unwrap_or(0) as u16;
                let of = |p: &(&[f32; 3], &crate::rig::Hang)| p.1.iter().filter(|b| b.0 == j).map(|b| b.1).sum::<f32>() > 0.6;
                let (lo, hi) = f.mesh.positions.iter().zip(&f.skin).filter(of).fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), (p, _)| (std::array::from_fn(|k| l[k].min(p[k] as f64)), std::array::from_fn(|k| h[k].max(p[k] as f64))));
                if lo[0] > hi[0] {
                    return Err("a hood goes over the head, and none of this body hangs on the bone head".into());
                }
                let (at, more) = ([head[0], lo[1] + (hi[1] - lo[1]) * 0.22, (lo[2] + hi[2]) / 2.], (hi[2] - lo[2]) * 0.11);
                // Of one whose chest is as far forward as the face it leans back, to come out over the chest.
                let lean = f.mesh.positions.iter().zip(&f.skin).filter(|p| !of(p)).map(|(p, _)| wide(*p)).filter(|p| p[2] < at[2] - 0.05 && p[2] > neck[2] - 0.35 && (p[0] - at[0]).abs() < 0.2)
                    .map(|p| (at[1] - p[1] + w.ease + more + 0.015) / (at[2] - p[2])).fold(-0.1, f64::max);
                p.cuts.push(Ring { name: "neck", at, way: unit([0., -1., lean.min(1.)]), past: [0.; 3] });
                p.hood = Some((Ring { name: NECK, at: neck, way: unit([0., -0.35, 1.]), past: [0.; 3] }, more));
            } else {
                p.cuts.push(Ring { name: NECK, at: neck, way: sub(head, neck), past: [0.; 3] });
            }
            for s in ["l", "r"] {
                let arm = [bone(&format!("upperarm_{s}"))?, bone(&format!("lowerarm_{s}"))?, bone(&format!("hand_{s}"))?];
                let out = [(arm[0][0] - neck[0]).signum(), 0., 0.];
                let seam = Ring { name: SHOULDER, at: arm[0], way: out, past: arm[1] };
                // Of arms held out level a cut across the body would leave them whole.
                if k.over && unit(sub(arm[1], arm[0]))[2] < -0.3 { continue }
                if w.sleeve > 0.02 {
                    let (at, way) = along(&arm, w.sleeve);
                    p.limbs.push((p.cuts.len(), arm));
                    p.cuts.push(Ring { name: "cuff", at, way, past: [0.; 3] });
                    p.shoulders.push(seam);
                    p.arms.push(arm);
                } else {
                    p.limbs.push((p.cuts.len(), arm));
                    p.cuts.push(seam);
                }
            }
        }
        if let Some(flare) = w.skirt {
            let (a, _) = along(&legs[0], w.leg);
            // It is made standing out as a cone and hangs down from there: as long as its side is, not as high as it stands.
            let top = middle[2] + 0.04;
            let z = top - (top - a[2]) / (1. + flare * flare).sqrt();
            p.cuts.push(Ring { name: "hem", at: [middle[0], middle[1], z], way: mul(up, -1.), past: [0.; 3] });
            // Not the arms: they may hang beside the legs.
            let arm: Vec<bool> = arm_bones(f, &names);
            let pts = f.mesh.positions.iter().zip(&f.skin).filter(|(_, s)| s.iter().filter(|(b, _)| arm[*b as usize]).map(|x| x.1).sum::<f32>() < 0.3).map(|(p, _)| wide(*p)).collect();
            p.skirt = Some((top, pts));
        } else if k.low {
            p.legs = true;
            for l in &legs {
                let (at, way) = along(l, w.leg);
                p.limbs.push((p.cuts.len(), *l));
                p.cuts.push(Ring { name: "cuff", at, way, past: [0.; 3] });
            }
        } else if k.over {
            let arm = |s: &str| -> Result<f64, String> { Ok(along(&[bone(&format!("upperarm_{s}"))?, bone(&format!("lowerarm_{s}"))?, bone(&format!("hand_{s}"))?], w.sleeve).0[2]) };
            let z = arm("l")?.max(arm("r")?).min(bone("upperarm_l")?[2] - 0.05);
            // From arm to arm it hangs over what is between them, as a skirt does over two legs.
            p.skirt = Some((bone("upperarm_l")?[2], f.mesh.positions.iter().map(|p| wide(*p)).collect()));
            p.cuts.push(Ring { name: "hem", at: [middle[0], middle[1], z], way: mul(up, -1.), past: [0.; 3] });
        } else {
            let (a, _) = along(&legs[0], w.leg);
            p.cuts.push(Ring { name: "hem", at: [middle[0], middle[1], a[2]], way: mul(up, -1.), past: [0.; 3] });
        }
    }
    let (found, mut said) = (p.cuts.len(), Vec::new());
    for c in &w.cuts {
        let name = EDGES.iter().find(|e| **e == c.name).ok_or("a cut has a name no edge has")?;
        let at = match (&c.at, body, &g) {
            (Spot::At(q), ..) => *q,
            (Spot::On(s), Some(f), Some(g)) => wide(crate::rig::motion::place(f, g, g, s)?),
            (Spot::On(s), ..) => return Err(format!("a cut is at the bone {s}, but what it is worn on has no bones")),
        };
        if len(c.way) < 1e-9 {
            return Err(format!("the {} cut needs a way that is past it, not (0, 0, 0)", c.name));
        }
        // One said is instead of the one found: there is one neck, waist and hem, and the cuff is that
        // of the arm or leg it is on, however far along. Those found and not said stay.
        let instead = (0..found).filter(|i| match p.cuts[*i].name {
            NECK => *name == "neck",
            SHOULDER => *name == "cuff",
            n => n == *name,
        }).filter_map(|i| match p.limbs.iter().find(|l| l.0 == i) {
            None => Some((0., i)),
            Some((_, l)) => Some((from_limb(l, at), i)).filter(|x| x.0 < 0.3),
        }).min_by(|a, b| a.0.total_cmp(&b.0));
        let ring = Ring { name, at, way: unit(c.way), past: [0.; 3] };
        match instead {
            Some((_, i)) => { p.cuts[i] = ring; said.push(i) }
            None => p.cuts.push(ring),
        }
    }
    p.limbs.retain(|l| !said.contains(&l.0));
    Ok(p)
}

/// Which bones are an arm's, from the shoulder on.
pub fn arm_bones(f: &Figure, names: &[String]) -> Vec<bool> {
    let mut arm = vec![false; names.len()];
    for j in 0..names.len() {
        arm[j] = names[j].starts_with("upperarm") || names[j].starts_with("lowerarm") || names[j].starts_with("hand") || f.joints[j].parent.is_some_and(|p| arm[p]);
    }
    arm
}

/// The body as it is before this garment, when it is a figure.
pub fn figure(s: &Shape, files: &Files) -> Result<Option<std::sync::Arc<Figure>>, String> {
    match s {
        Shape::Solid(s) => match s.as_ref() {
            Solid::Body(r) => crate::rig::make::stood(r, files).map(Some).map_err(|e| e.message),
            _ => Ok(None),
        },
        _ => Ok(None),
    }
}

/// Whether it lies close on what is under it: what is cut to a body, and what is wound round a neck, over the shirt's collar drawn in.
fn close(w: &Wear) -> bool { w.fit.is_some() || w.kind.starts_with("neck") }

/// The figure a garment is cut on, with what it wears already pressed flat: see [`crate::rig::press`].
pub fn laid(w: &Wear, files: &Files) -> Result<Option<std::sync::Arc<Figure>>, String> {
    let Some(f) = figure(&w.on, files)? else { return Ok(None) };
    let Shape::Solid(s) = &w.on else { return Ok(Some(f)) };
    let Solid::Body(r) = s.as_ref() else { return Ok(Some(f)) };
    let cloth = |s: &Shape| super::worn(s) || super::is_cord(s);
    if !close(w) || !r.parts.iter().any(|p| cloth(&p.part.shape)) { return Ok(Some(f)) }
    let mut bare = r.as_ref().clone();
    bare.parts.retain(|p| !cloth(&p.part.shape));
    bare.plates.iter_mut().map(|p| &mut p.after).chain(bare.shoes.iter_mut().map(|p| &mut p.after)).chain(bare.gloves.iter_mut().map(|p| &mut p.after)).for_each(|a| *a = (*a).min(bare.parts.len()));
    let bare = crate::rig::make::stood(&bare, files).map_err(|e| e.message)?;
    let at = crate::rig::press::flat(&f, &bare);
    let mut f = f.as_ref().clone();
    f.mesh.positions = std::sync::Arc::new(at);
    Ok(Some(std::sync::Arc::new(f)))
}

/// A body that ends open, at the neck where another head goes on or at a wrist, closed there, and
/// the edges it ended at. Left open, its inside is as much outside as the rest: it is wrapped in and
/// out, and a cut may take the inner layer of one sleeve and the outer of the other.
pub fn ended(m: Mesh) -> (Mesh, Vec<Vec<V>>) {
    let w = m.weld(1e-6).triangulate();
    let mut tris: Vec<[u32; 3]> = w.tris().collect();
    let sides: std::collections::HashSet<[u32; 2]> = tris.iter().flat_map(|t| [[t[0], t[1]], [t[1], t[2]], [t[2], t[0]]]).collect();
    // The other way round, as what closes it goes.
    let mut open: std::collections::BTreeMap<u32, Vec<u32>> = Default::default();
    sides.iter().filter(|e| !sides.contains(&[e[1], e[0]])).for_each(|e| open.entry(e[1]).or_default().push(e[0]));
    if open.is_empty() {
        return (m, Vec::new());
    }
    open.values_mut().for_each(|n| n.sort_unstable());
    let at: Vec<V> = w.positions.iter().map(|p| wide(*p)).collect();
    let area = |t: &[u32; 3]| { let [a, b, c] = t.map(|v| at[v as usize]); len(cross(sub(b, a), sub(c, a))) / 2. };
    // How much skin there is of the piece each point is on.
    fn root(p: &mut [u32], mut x: u32) -> u32 {
        while p[x as usize] != x {
            p[x as usize] = p[p[x as usize] as usize];
            x = p[x as usize];
        }
        x
    }
    let mut up: Vec<u32> = (0..at.len() as u32).collect();
    for t in &tris {
        for k in 1..3 {
            let (a, b) = (root(&mut up, t[0]), root(&mut up, t[k]));
            up[a.max(b) as usize] = a.min(b);
        }
    }
    let mut skin = vec![0f64; at.len()];
    tris.iter().for_each(|t| skin[root(&mut up, t[0]) as usize] += area(t));
    let small = w.bounds().map_or(0., |(lo, hi)| 0.02 * len(sub(wide(hi), wide(lo))));
    let mut tree = None;
    let mut rims = Vec::new();
    while let Some((&from, _)) = open.first_key_value() {
        let mut l = vec![from];
        while let Some(n) = open.get_mut(&l[l.len() - 1]) {
            let v = n.remove(0);
            if n.is_empty() { open.remove(&l[l.len() - 1]); }
            if v == from { break }
            l.push(v);
        }
        // An eye's or a mouth's hole is no end.
        if l.len() < 3 || l.iter().map(|v| len(sub(at[*v as usize], at[from as usize]))).fold(0., f64::max) < small {
            continue;
        }
        let round: Vec<u32> = (0..l.len() as u32).collect();
        let lid: Vec<[u32; 3]> = Mesh::from_faces(l.iter().map(|v| w.positions[*v as usize]).collect(), &[&round]).triangulate().tris().map(|t| t.map(|i| l[i as usize])).collect();
        // A sheet, a hair card or a cape, has an edge and no end: what would close it is as large as it is.
        if lid.iter().map(area).sum::<f64>() * 4. > skin[root(&mut up, from) as usize] {
            continue;
        }
        // Nor does a sleeve or a trouser leg end where the arm or the leg comes out of it.
        let tree = tree.get_or_insert_with(|| relay_mesh::bvh::Bvh::of(&w));
        let (mut across, mut met) = (0., 0.);
        for [a, b] in lid.iter().flat_map(|t| [[t[0], t[1]], [t[1], t[2]], [t[2], t[0]]]).filter(|e| e[0] < e[1] && !sides.contains(e) && !sides.contains(&[e[1], e[0]])) {
            let (p, q) = (at[a as usize], at[b as usize]);
            across += len(sub(q, p));
            if tree.segment_hits(narrow(add(p, mul(sub(q, p), 0.03))), narrow(add(p, mul(sub(q, p), 0.97)))).is_some() {
                met += len(sub(q, p));
            }
        }
        if met * 4. > across {
            continue;
        }
        tris.extend(lid);
        rims.push(l.iter().map(|v| at[*v as usize]).collect());
    }
    if rims.is_empty() { (m, rims) } else { (Mesh::from_triangles(w.positions.to_vec(), &tris), rims) }
}

/// What a garment lies on. A skirt has nothing of the arms past its sleeves: hands that hang beside
/// the hips would be in the way of it, and it would be drawn tight between them and the legs.
pub fn on(w: &Wear, files: &Files) -> Result<Mesh, String> {
    let known = KINDS.iter().find(|k| k.name == w.kind).filter(|_| w.skirt.is_some());
    let laid = laid(w, files)?;
    let Some((k, f)) = known.zip(laid.clone()) else {
        return match laid.filter(|_| close(w)) { Some(f) => Ok(f.mesh.clone()), None => crate::shapes::shape_mesh(&w.on, files) };
    };
    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
    let (arm, g) = (arm_bones(&f, &names), globals(&f.joints, &f.rest()));
    let bone = |n: String| names.iter().position(|x| *x == n).map(|i| wide(g[i].t));
    let ends: Vec<(V, V)> = ["l", "r"].iter().filter_map(|s| {
        let l = [bone(format!("upperarm_{s}"))?, bone(format!("lowerarm_{s}"))?, bone(format!("hand_{s}"))?];
        let (at, way) = along(&l, if k.low { 0.1 } else { w.sleeve });
        Some((add(at, mul(way, 0.05)), way))
    }).collect();
    let past: Vec<bool> = f.mesh.positions.iter().zip(&f.skin).map(|(p, h)| {
        let p = wide(*p);
        h.iter().filter(|(b, _)| arm[*b as usize]).map(|x| x.1).sum::<f32>() > 0.5
            && ends.iter().min_by(|a, b| len(sub(p, a.0)).total_cmp(&len(sub(p, b.0)))).is_some_and(|(at, way)| dot(sub(p, *at), *way) > 0.)
    }).collect();
    // Welded first: only where it is cut is it closed again, not along every seam of its pictures.
    let mut m = f.mesh.clone();
    m.set_layer("past", relay_mesh::Domain::Corner, relay_mesh::Data::U32(std::sync::Arc::new(m.corner_verts.iter().map(|v| past[*v as usize] as u32).collect())));
    let m = m.weld(1e-6).triangulate();
    let past = m.u32s("past").map(<[u32]>::to_vec).unwrap_or_default();
    let (mut tris, mut cut): (Vec<[u32; 3]>, Vec<[u32; 3]>) = (Vec::new(), Vec::new());
    m.tris().enumerate().for_each(|(t, v)| if past[t * 3..t * 3 + 3].contains(&1) { cut.push(v) } else { tris.push(v) });
    let mut at = m.positions.to_vec();
    let sides = |of: &[[u32; 3]]| -> std::collections::HashSet<[u32; 2]> { of.iter().flat_map(|t| [[t[0], t[1]], [t[1], t[2]], [t[2], t[0]]]).collect() };
    let gone = sides(&cut);
    let mut open: Vec<[u32; 2]> = sides(&tris).into_iter().filter(|e| gone.contains(&[e[1], e[0]])).collect();
    open.sort_unstable();
    // Each arm closed by a fan to the middle of its edge.
    let mut to: HashMap<u32, u32> = HashMap::new();
    fn top(to: &HashMap<u32, u32>, mut v: u32) -> u32 { while let Some(n) = to.get(&v).filter(|n| **n != v) { v = *n } v }
    for [a, b] in &open {
        let (a, b) = (top(&to, *a), top(&to, *b));
        if a != b { to.insert(a.max(b), a.min(b)); }
    }
    let mut middle: Vec<(u32, u32, V)> = Vec::new();
    for [a, _] in &open {
        let (k, p) = (top(&to, *a), wide(at[*a as usize]));
        match middle.iter_mut().find(|m| m.0 == k) { Some(m) => (m.1, m.2) = (m.1 + 1, add(m.2, p)), None => middle.push((k, 1, p)) }
    }
    let from = at.len() as u32;
    at.extend(middle.iter().map(|m| narrow(mul(m.2, 1. / m.1 as f64))));
    for [a, b] in open {
        let k = top(&to, a);
        let c = middle.iter().position(|m| m.0 == k).unwrap_or(0) as u32 + from;
        tris.push([b, a, c]);
    }
    Ok(Mesh::from_triangles(at, &tris))
}

pub fn shell(w: &Wear, files: &Files, wall: &Wall, step: f64, gap: f64, seed: u32) -> Result<Pattern, String> {
    let body = laid(w, files)?;
    let mut plan = plan(w, body.as_deref())?;
    // An arm with no hand on it, or a leg with no foot, may end before its cuff would: the cuff is there.
    for (i, l) in &plan.limbs {
        let c = &mut plan.cuts[*i];
        for r in wall.ends.iter().filter(|r| c.name == "cuff" && from_limb(l, middle(r)) < 0.15) {
            let far = r.iter().map(|p| dot(sub(*p, c.at), c.way));
            let (off, most) = (far.clone().fold(f64::MAX, f64::min) - 0.004, far.fold(f64::MIN, f64::max));
            // Where the limb goes on past it, that is only the hem of something worn, or of the skin that is hidden under it.
            if off < 0. && !wall.points().any(|p| dot(sub(p, c.at), c.way) > most + 0.03 && from_limb(l, p) < 0.1) { c.at = add(c.at, mul(c.way, off)) }
        }
    }
    if plan.cuts.is_empty() {
        return Err("a garment with no kind needs cuts=[(\"neck\", (x, y, z), (0, 0, 1)), ..]: without one it has no way in".into());
    }
    let ease = w.ease.max(gap + 0.002);
    let cutting = w.fit.and_then(|f| cutting(f, w, &plan, body.as_deref()?, wall, ease, step));
    let mut gaps = super::fit::Gaps { legs: legs_of(w, files)?, arms: Vec::new() };
    if let Some((c, arms)) = cutting.as_ref().filter(|_| w.sleeve > 0.1) { gaps.arms = c.armholes(arms, &|p| wall.look(p, 0.1).map_or(0.1, |l| l.0)) }
    let cutting = cutting.map(|c| c.0);
    let mut s = round(wall, &plan, w, ease, step, cutting.as_ref(), &gaps)?;
    if w.kind == "shirt" && w.fit.is_some() { s.tails = 0.06 * plan.broad / 0.36 }
    s.torn = (w.torn, seed);
    // Where the sleeves are sewn on, told before they are cut off: the way round a short one that is shortest goes out by its hem.
    let seams: Vec<Option<Ring>> = plan.shoulders.iter().map(|c| s.shoulder(c, c.past).ok()).collect();
    for c in &plan.cuts {
        match c.name {
            SHOULDER => { let c = Ring { name: "cuff", ..s.shoulder(c, c.past)? }; s.cut(&c)? }
            NECK => { let c = s.neck(c, w.neck, wall, plan.broad, ease)?; s.cut(&c)? }
            // A slit between two rags may close on itself where the shell's points happen to lie badly for it: other rags then.
            "hem" | "cuff" if s.torn.0 > 0. => {
                let was = (s.at.clone(), s.tris.clone(), s.rim.clone());
                let mut done = s.cut(c);
                for k in 1..8 {
                    if done.is_ok() { break }
                    (s.at, s.tris, s.rim) = was.clone();
                    s.torn.1 = seed.wrapping_add(k * 7919);
                    done = s.cut(c);
                }
                s.torn.1 = seed;
                done?
            }
            _ => s.cut(c)?,
        }
    }
    s.largest();
    s.compact();
    // ---- pieces: what a tailor cuts
    let mut piece = vec![0u8; s.tris.len()];
    for (i, c) in seams.iter().enumerate() {
        // Of a body with no neck, or a cut of one's own, it may lie past what was cut off since: then as the garment is now.
        let was = (Shell { at: s.at.clone(), tris: s.tris.clone(), rim: s.rim.clone(), tails: s.tails, torn: s.torn }, piece.clone());
        let past = match c.as_ref().map(|c| s.past(c, &mut piece)) {
            Some(Ok((past, _))) => past,
            _ => { (s, piece) = was; let c = s.shoulder(&plan.shoulders[i], plan.shoulders[i].past)?; s.past(&c, &mut piece)?.0 }
        };
        past.iter().enumerate().filter(|(_, p)| **p).for_each(|(t, _)| piece[t] = i as u8 + 1);
    }
    let sleeves = plan.shoulders.len() as u8;
    let middle = plan.cuts.iter().find(|c| c.name == "waist" || c.name == NECK || c.name == "neck").unwrap_or(&plan.cuts[0]).at;
    if plan.legs {
        let of = s.at.iter().map(|p| p[0] - middle[0]).collect::<Vec<_>>();
        s.split(of, &mut piece, None);
        piece.iter_mut().enumerate().for_each(|(t, p)| *p = if s.centre(t)[0] > middle[0] { 1 } else { 2 });
    }
    // A hood of two halves, sewn over the top of the head and down its back.
    let hood = piece.iter().copied().max().unwrap_or(0) + 1;
    if let Some((c, _)) = &plan.hood {
        let (past, _) = s.past(c, &mut piece)?;
        past.iter().zip(piece.iter_mut()).filter(|(o, p)| **o && **p == 0).for_each(|(_, p)| *p = hood);
        s.split(s.at.iter().map(|p| p[0] - middle[0]).collect(), &mut piece, Some(hood));
        piece.iter_mut().enumerate().filter(|(t, p)| **p == hood && s.centre(*t)[0] > middle[0]).for_each(|(_, p)| *p = hood + 1);
    }
    // Side seams, halfway between front and back at the body's widest.
    let bodies: Vec<u8> = if plan.legs { vec![1, 2] } else { vec![0] };
    let from = piece.iter().copied().max().unwrap_or(0) + 1;
    // Cut down the middle, what of the back were taken for the front would leave a notch in it.
    let bare = w.open.and_then(|_| s.bare(plan.broad));
    for (i, b) in bodies.iter().enumerate() {
        let side = s.side(&piece, *b, bare);
        let of: Vec<f64> = s.at.iter().map(|p| p[1] - side(p[2])).collect();
        s.split(of, &mut piece, Some(*b));
        for (t, p) in piece.iter_mut().enumerate() {
            let c = s.centre(t);
            if *p == *b && c[1] > side(c[2]) {
                *p = from + i as u8;
            }
        }
    }
    // An open front is two pieces.
    let right = from + bodies.len() as u8;
    if w.open.is_some() {
        s.split(s.at.iter().map(|p| p[0] - middle[0]).collect(), &mut piece, Some(0));
        piece.iter_mut().enumerate().filter(|(t, p)| **p == 0 && s.centre(*t)[0] > middle[0]).for_each(|(_, p)| *p = right);
    }
    s.tidy(&mut piece, step * 0.4);
    s.relax(wall, ease * 0.8, 6, &piece, &gaps);
    if let Some(open) = w.open {
        s.open(middle, open, &piece, [0, right]);
    }
    let edges = s.edges();
    let mut arms: Vec<u32> = s.tris.iter().zip(&piece).filter(|(_, p)| (1..=sleeves).contains(*p)).flat_map(|(t, _)| *t).collect();
    arms.sort_unstable();
    arms.dedup();
    // ---- flat
    let mut flat = vec![[[0f64; 2]; 3]; s.tris.len()];
    let mut x = 0.;
    for k in 0..=piece.iter().copied().max().unwrap_or(0) {
        let of: Vec<usize> = (0..s.tris.len()).filter(|t| piece[*t] == k).collect();
        if of.is_empty() {
            continue;
        }
        let roll = (sleeves > 0 && (1..=sleeves).contains(&k)).then(|| plan.arms[k as usize - 1]);
        let back = bodies.iter().enumerate().any(|(i, _)| from + i as u8 == k);
        let view = if plan.hood.is_some() && (hood..hood + 2).contains(&k) { [0., 1.] } else { [if back { -1. } else { 1. }, 0.] };
        let mut laid = lay(&s, &of, roll, view);
        let name = if (1..=sleeves).contains(&k) { "sleeve" } else if plan.legs && (k == 1 || k == 2) || k == 0 || k == right && w.open.is_some() { "front" } else if (from..from + bodies.len() as u8).contains(&k) { "back" } else if plan.hood.is_some() && (hood..hood + 2).contains(&k) { "hood" } else { "" };
        // Each is laid as seen from outside it; both of a pair take the one drawing.
        if let Some((_, drawn)) = w.pieces.iter().find(|p| p.0 == name) {
            drawn_onto(&mut laid, drawn);
        }
        let (lo, hi) = laid.iter().flatten().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
        for (t, q) in of.iter().zip(laid) {
            flat[*t] = q.map(|q| [q[0] - lo[0] + x, q[1] - lo[1]]);
        }
        x += hi[0] - lo[0] + 0.03;
    }
    let slack = cutting.as_ref().map(|c| std::sync::Arc::new(c.slack(w.folds)));
    let sides = sides(&s.at, &s.tris, &flat, w, step * 0.15, slack.as_deref().map(|s| (s, &arms[..])));
    let mut p = Pattern { at: s.at, tris: s.tris, flat, sides: Some(sides), woven: true, lines: edges, arms, slack, ..Default::default() };
    for h in &w.hold {
        let l: Vec<u32> = p.lines.iter().filter(|l| l.0 == h.as_str()).flat_map(|l| l.1.clone()).collect();
        // What is buttoned round a wrist lies flat round it, and the sleeve gathers above.
        if h == "cuff" && w.fit.is_some() && w.sleeve > 0.8 && !plan.legs {
            let deep = (CUFF * plan.broad / 0.36).max(step);
            p.held.extend(p.arms.iter().filter(|v| l.iter().any(|q| len(sub(p.at[**v as usize], p.at[*q as usize])) < deep)));
        }
        p.held.extend(l);
    }
    Ok(p)
}

/// How deep a cuff is on a grown person, metres.
const CUFF: f64 = 0.052;

/// How long each side of a garment's triangles is cut.
pub fn sides(at: &[V], tris: &[[u32; 3]], flat: &[[[f64; 2]; 3]], w: &Wear, least: f64, slack: Option<(&super::slack::Slack, &[u32])>) -> Vec<[f64; 3]> {
    let mut arm = vec![false; at.len()];
    slack.iter().flat_map(|s| s.1).for_each(|v| arm[*v as usize] = true);
    flat.iter().zip(tris).map(|(f, t)| std::array::from_fn(|k| {
        let j = (k + 1) % 3;
        // Where a piece could not be laid flat without crushing it, near what it is on the body.
        let (l, own) = (((f[k][0] - f[j][0]) * w.wide).hypot((f[k][1] - f[j][1]) * w.long), len(sub(at[t[k] as usize], at[t[j] as usize])));
        let more = slack.map_or(1., |(s, _)| s.side(at[t[k] as usize], at[t[j] as usize], arm[t[k] as usize] && arm[t[j] as usize]));
        (l.clamp(own * 0.75, own * 1.5) * more).max(least)
    })).collect()
}

/// The pieces a garment may be drawn as.
pub const PIECES: &[&str] = &["front", "back", "sleeve", "hood"];

/// A piece as laid flat made the shape of one drawn: row by row up it, its width where it is
/// across the drawn one's there, and its height that of the drawn one. What it was sewn to is
/// sewn to the drawn piece's sides as they come.
fn drawn_onto(laid: &mut [[[f64; 2]; 3]], drawn: &[[f64; 2]]) {
    let all = || laid.iter().flatten();
    let (lo, hi) = all().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
    let (dlo, dhi) = drawn.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
    if hi[1] - lo[1] < 1e-6 || dhi[1] - dlo[1] < 1e-6 {
        return;
    }
    // Across the laid piece at each of a few heights, evened out.
    const ROWS: usize = 24;
    let row = |y: f64| (((y - lo[1]) / (hi[1] - lo[1])) * ROWS as f64).clamp(0., ROWS as f64 - 1e-9) as usize;
    let mut across = vec![(f64::MAX, f64::MIN); ROWS];
    all().for_each(|p| { let r = &mut across[row(p[1])]; *r = (r.0.min(p[0]), r.1.max(p[0])) });
    for i in 0..ROWS {
        if across[i].0 > across[i].1 {
            across[i] = (0..ROWS).map(|j| (j.abs_diff(i), across[j])).filter(|x| x.1.0 <= x.1.1).min_by_key(|x| x.0).map_or((lo[0], hi[0]), |x| x.1);
        }
    }
    let at = |y: f64| { let f = ((y - lo[1]) / (hi[1] - lo[1]) * ROWS as f64 - 0.5).clamp(0., ROWS as f64 - 1.); let (i, x) = (f.floor() as usize, f.fract()); let j = (i + 1).min(ROWS - 1); (across[i].0 + (across[j].0 - across[i].0) * x, across[i].1 + (across[j].1 - across[i].1) * x) };
    // Across the drawn one at a height: its leftmost and rightmost there.
    let cross = |y: f64| {
        let mut ends = (f64::MAX, f64::MIN);
        for i in 0..drawn.len() {
            let (a, b) = (drawn[i], drawn[(i + 1) % drawn.len()]);
            if (a[1] - y) * (b[1] - y) <= 0. && a[1] != b[1] {
                let x = a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]);
                ends = (ends.0.min(x), ends.1.max(x));
            }
        }
        if ends.0 > ends.1 { (dlo[0], dhi[0]) } else { ends }
    };
    for p in laid.iter_mut().flatten() {
        let t = (p[1] - lo[1]) / (hi[1] - lo[1]);
        let y = dlo[1] + t * (dhi[1] - dlo[1]);
        let (a, b) = at(p[1]);
        let s = if b - a > 1e-9 { (p[0] - a) / (b - a) } else { 0.5 };
        let (c, d) = cross(y.clamp(dlo[1] + 1e-9, dhi[1] - 1e-9));
        *p = [c + (d - c) * s, y];
    }
}

// ------------------------------------------------------------------ the shell

/// A mesh being cut to shape. Each point's `rim` is the edge it is on.
struct Shell {
    at: Vec<V>,
    tris: Vec<[u32; 3]>,
    rim: Vec<Option<&'static str>>,
    /// How much higher its hem is at the sides than before and behind, as a shirt's is.
    tails: f64,
    /// How ragged its lower edges are, 0 to 1, and which rags of the many it might have.
    torn: (f64, u32),
}

/// How much higher a ragged edge is `u` of the way round it: rags as wide as a hand, each its own length and torn slantwise, and
/// here and there a slit far up between two.
fn ragged(u: f64, round: f64, seed: u32) -> f64 {
    let n = (round / 0.09).round().clamp(5., 48.);
    let own = |k: f64, w: u32| crate::groom::luck(seed, k.rem_euclid(n) as u32, 700 + w) as f64;
    // The rags are not all as wide.
    let at = u.rem_euclid(1.) * n;
    let edge = |k: f64| k + 0.55 * (own(k, 0) - 0.5);
    let k = if at < edge(at.floor()) { at.floor() - 1. } else if at >= edge(at.floor() + 1.) { at.floor() + 1. } else { at.floor() };
    let (a, b) = (edge(k), edge(k + 1.));
    let t = ((at - a) / (b - a).max(1e-6)).clamp(0., 1.);
    let slant = 0.45 * (own(k, 2) - 0.5) * (2. * t - 1.);
    // How near the slit at either side of it is, in metres.
    let wide = round / n;
    let slit = |k: f64, off: f64| { let deep = own(k, 3).powi(2); deep * (1. - off * wide / 0.028).max(0.) };
    0.75 * own(k, 1) + slant + 0.9 * slit(k, at - a) + 0.9 * slit(k + 1., b - at)
}

/// How far `p` is from a loop, below zero inside it.
pub fn from_loop(p: [f64; 2], l: &[[f64; 2]]) -> f64 {
    let (mut d, mut inside) = (f64::MAX, true);
    for i in 0..l.len() {
        let (a, b) = (l[i], l[(i + 1) % l.len()]);
        let e = [b[0] - a[0], b[1] - a[1]];
        let q = [p[0] - a[0], p[1] - a[1]];
        let t = ((q[0] * e[0] + q[1] * e[1]) / (e[0] * e[0] + e[1] * e[1]).max(1e-18)).clamp(0., 1.);
        d = d.min((q[0] - e[0] * t).hypot(q[1] - e[1] * t));
        inside &= e[0] * q[1] - e[1] * q[0] >= 0.;
    }
    if inside { -d } else { d }
}

/// The hull of points on a plane, turning left.
pub fn hull(mut p: Vec<[f64; 2]>) -> Vec<[f64; 2]> {
    p.sort_by(|a, b| a[0].total_cmp(&b[0]).then(a[1].total_cmp(&b[1])));
    p.dedup();
    if p.len() < 3 {
        return p;
    }
    let mut out: Vec<[f64; 2]> = Vec::new();
    for pass in 0..2 {
        let from = out.len();
        let mut one = |q: [f64; 2]| {
            while out.len() >= from + 2 {
                let (a, b) = (out[out.len() - 2], out[out.len() - 1]);
                if (b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0]) > 0. { break }
                out.pop();
            }
            out.push(q);
        };
        if pass == 0 { p.iter().for_each(|q| one(*q)) } else { p.iter().rev().for_each(|q| one(*q)) }
        out.pop();
    }
    out
}

/// The outermost surface where `far` (by the grid's row and the place) goes above zero, points
/// `step` apart in the box. Outside is what can be reached from the box's sides: what is measured
/// from may be open, or many bodies that go through each other. `cut`: some of it goes on past the
/// sides, so only their corners are sure to be outside. `shut`: whether something stands between two neighbours, for one that
/// is wrapped nearer than the grid is wide: the outside went through a shirt into the air under it.
fn outer(lo: V, hi: V, step: f64, cut: bool, shut: &dyn Fn(V, V) -> bool, far: &(dyn Fn(usize, V) -> f64 + Sync), then: &(dyn Fn(V, f64) -> f64 + Sync)) -> Result<(Vec<V>, Vec<[u32; 4]>), String> {
    let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] - lo[k]) / step).ceil() as usize + 1);
    if n.iter().product::<usize>() > 12_000_000 {
        return Err(format!("a step of {step} m is too small for a garment on something {:.1} m tall", hi[2] - lo[2]));
    }
    let ix = |x: usize, y: usize, z: usize| (z * n[1] + y) * n[0] + x;
    let mut grid: Vec<f32> = (0..n[2]).into_par_iter().flat_map_iter(|z| (0..n[1]).flat_map(move |y| (0..n[0]).map(move |x| far(z, [lo[0] + x as f64 * step, lo[1] + y as f64 * step, lo[2] + z as f64 * step]) as f32))).collect();
    let mut out = vec![false; grid.len()];
    let mut todo: Vec<usize> = Vec::new();
    for z in 0..n[2] {
        for y in 0..n[1] {
            for x in 0..n[0] {
                let (side, end) = (x == 0 || x == n[0] - 1, y == 0 || y == n[1] - 1);
                if if cut { side && end && grid[ix(x, y, z)] > 0. } else { side || end } {
                    out[ix(x, y, z)] = true;
                    todo.push(ix(x, y, z));
                }
            }
        }
    }
    while let Some(i) = todo.pop() {
        let (x, y, z) = (i % n[0], i / n[0] % n[1], i / n[0] / n[1]);
        let place = |i: usize| [lo[0] + (i % n[0]) as f64 * step, lo[1] + (i / n[0] % n[1]) as f64 * step, lo[2] + (i / n[0] / n[1]) as f64 * step];
        let mut go = |j: usize| if !out[j] && grid[j] > 0. && !((grid[i] + grid[j]) < step as f32 && shut(place(i), place(j))) { out[j] = true; todo.push(j) };
        if x > 0 { go(i - 1) }
        if x + 1 < n[0] { go(i + 1) }
        if y > 0 { go(i - n[0]) }
        if y + 1 < n[1] { go(i + n[0]) }
        if z > 0 { go(i - n[0] * n[1]) }
        if z + 1 < n[2] { go(i + n[0] * n[1]) }
    }
    grid.iter_mut().zip(&out).for_each(|(d, o)| if !o { *d = -d.abs().max(1e-5) });
    // What is cut open once inside and outside are told apart: before, it would let the outside in.
    grid.par_iter_mut().enumerate().with_min_len(4096).for_each(|(i, d)| *d = then([lo[0] + (i % n[0]) as f64 * step, lo[1] + (i / n[0] % n[1]) as f64 * step, lo[2] + (i / n[0] / n[1]) as f64 * step], *d as f64) as f32);
    let (pos, quads) = crate::rig::grow::net(&grid, n, narrow(lo), step as f32);
    let (pos, quads, _) = crate::rig::grow::whole(pos, quads);
    Ok((pos.into_iter().map(wide).collect(), quads))
}

/// What a body is to the cloth on it: one skin round all of it, however many pieces it is made of
/// and wherever they cross. Cloth cannot tell which side of two crossing sheets it is on. It goes
/// across what is narrower than twice `over`: the pocket behind a plate's edge, which cloth does not go down.
///
/// `within`: only what is in that box, of a body that goes on past its sides.
pub fn wrapped(m: &Mesh, over: f64, within: Option<[V; 2]>) -> Result<Mesh, String> { round_all(m, over, within, None) }

/// The same with room between the legs for the seam of what has two.
pub fn parted(m: &Mesh, legs: Option<super::fit::Between>) -> Result<Mesh, String> { round_all(m, 0., None, legs) }

fn round_all(m: &Mesh, over: f64, within: Option<[V; 2]>, legs: Option<super::fit::Between>) -> Result<Mesh, String> {
    // The same body for each length a coat is tried at.
    let Some(d) = crate::tex::shelf::disk() else { return wrapped_anew(m, over, within, legs) };
    let mut h = blake3::Hasher::new();
    h.update(crate::cache::ENGINE_VERSION.as_bytes()).update(&over.to_le_bytes()).update(&[within.is_some() as u8]).update(&(m.positions.len() as u64).to_le_bytes());
    within.iter().flatten().flatten().for_each(|x| { h.update(&x.to_le_bytes()); });
    legs.iter().for_each(|l| { h.update(b"parted").update(&l.x.to_le_bytes()).update(&l.top.to_le_bytes()); });
    crate::cache::put(&mut h, crate::cache::floats(&m.positions).chain(m.tris().flatten()));
    let key = *h.finalize().as_bytes();
    if let Some((at, tris)) = crate::shelf::thing::<(Vec<[f32; 3]>, Vec<[u32; 3]>)>(&d, "wrapped", &key) { return Ok(Mesh::from_triangles(at, &tris)) }
    let from = std::time::Instant::now();
    let w = wrapped_anew(m, over, within, legs)?;
    if crate::shelf::long(from) { let w = w.clone(); crate::shelf::later(move || crate::shelf::put_thing(&d, "wrapped", &key, &(w.positions.to_vec(), w.tris().collect::<Vec<_>>()))) }
    Ok(w)
}

fn wrapped_anew(m: &Mesh, over: f64, within: Option<[V; 2]>, legs: Option<super::fit::Between>) -> Result<Mesh, String> {
    const CELL: f64 = 0.008;
    let wall = Wall::new(m);
    let (lo, hi) = wall.bounds();
    let off = over.max(CELL * 0.8);
    let far = off + 2.5 * CELL;
    // Something very large is wrapped more coarsely.
    let cell = CELL.max((0..3).map(|k| (hi[k] - lo[k]) as f64 + 2. * far).product::<f64>().cbrt() / 210.);
    let (off, far) = (off.max(cell * 0.8), far.max(cell * 3.3));
    let (mut from, mut to, mut cut) = (wide(lo).map(|x| x - far - cell), wide(hi).map(|x| x + far + cell), false);
    if let Some([a, b]) = within {
        for k in 0..3 {
            if a[k] > from[k] { (from[k], cut) = (a[k], true) }
            if b[k] < to[k] { (to[k], cut) = (b[k], true) }
        }
    }
    let (at, quads) = outer(from, to, cell, cut, &|_, _| false, &|_, p| {
        let d = wall.look(p, far as f32);
        // Beside what is taken off between two legs it is flesh all through, or that would open into the hollow of them.
        match legs.map(|l| l.slot(p)) {
            Some(s) if s > -far => d.map_or(far, |l| l.0).max(s + off) - off,
            _ => d.map_or(far, |l| l.0.abs()) - off,
        }
    }, &|_, d| d)?;
    // Back to the skin, but not onto it: a thin plate keeps two sides a cloth can tell apart.
    // Nor back into what is kept free between two legs: thighs that touch have their skin there, and a point put on it was a thorn in the fork.
    let at = at.into_par_iter().map(|p| if legs.is_some_and(|l| l.slot(p) > -cell * 0.6) { p } else { wall.look(p, far as f32 * 2.).map(|(_, q, _)| add(q, mul(unit(sub(p, q)), 0.0025))).filter(|q| legs.is_none_or(|l| l.slot(*q) <= 0.)).unwrap_or(p) }).map(narrow).collect::<Vec<_>>();
    Ok(Mesh::from_faces(at, &quads.iter().map(|q| q.as_slice()).collect::<Vec<_>>()).triangulate())
}

/// What is kept free between the legs of what has two.
pub fn legs_of(w: &Wear, files: &Files) -> Result<Option<super::fit::Between>, String> {
    if w.skirt.is_some() || !KINDS.iter().any(|k| k.name == w.kind && k.low) { return Ok(None) }
    let Some(f) = figure(&w.on, files)? else { return Ok(None) };
    // Nor is mail or another skin worn over it: its hem between the thighs is not where they part.
    let bare = match &w.on { Shape::Solid(s) => match s.as_ref() { Solid::Body(r) if !r.clothes.is_empty() => {
        Some(crate::rig::make::stood(&crate::recipe::FigureRecipe { clothes: Vec::new(), panels: Vec::new(), parts: Vec::new(), plates: Vec::new(), shoes: Vec::new(), gloves: Vec::new(), ..r.as_ref().clone() }, files).map_err(|e| e.message)?)
    } _ => None }, _ => None };
    let f = bare.unwrap_or(f);
    let g = globals(&f.joints, &f.rest());
    let hip = |s: &str| f.joints.iter().position(|j| plain(&j.name) == s).map(|i| wide(g[i].t));
    // A shirt that hangs down there is not the body.
    let worn = f.mesh.u32s("worn");
    Ok(hip("thigh_l").zip(hip("thigh_r")).and_then(|(l, r)| super::fit::Between::new([l, r], f.mesh.tris().enumerate().filter(|(t, _)| worn.is_none_or(|w| w[*t] == 0)).map(|(_, t)| t).map(|t| t.map(|v| wide(f.mesh.positions[v as usize]))))))
}

/// How a garment is cut, measured on the body it is for; None where it has no arms and legs to go by.
fn cutting(f: super::fit::Fit, w: &Wear, plan: &Plan, body: &Figure, wall: &Wall, ease: f64, step: f64) -> Option<(super::fit::Cutting, Vec<[V; 3]>)> {
    let k = KINDS.iter().find(|k| k.name == w.kind)?;
    let g = globals(&body.joints, &body.rest());
    let names: Vec<String> = body.joints.iter().map(|j| plain(&j.name)).collect();
    let bone = |n: String| names.iter().position(|x| *x == n).map(|i| wide(g[i].t));
    let limb = |of: [&str; 3]| -> Vec<[V; 3]> { ["l", "r"].iter().filter_map(|s| Some([bone(format!("{}_{s}", of[0]))?, bone(format!("{}_{s}", of[1]))?, bone(format!("{}_{s}", of[2]))?])).collect() };
    let (arms, legs) = (limb(["upperarm", "lowerarm", "hand"]), limb(["thigh", "calf", "foot"]));
    let skin: Vec<V> = wall.points().collect();
    let arm = arm_bones(body, &names);
    let trunk: Vec<V> = body.mesh.positions.iter().zip(&body.skin).filter(|(_, s)| s.iter().filter(|(b, _)| arm[*b as usize]).map(|x| x.1).sum::<f32>() < 0.3).map(|(p, _)| wide(*p)).collect();
    let low = plan.cuts.iter().find(|c| c.name == "hem").map_or(0., |c| c.at[2]);
    let top = (!k.low).then(|| arms.iter().map(|a| a[0][2]).sum::<f64>() / arms.len().max(1) as f64);
    let m = super::fit::Measure { arms: if k.low { &[] } else { &arms }, legs: if plan.legs { &legs } else { &[] }, sleeve: w.sleeve, leg: w.leg, top, low, skin: &skin, trunk: &trunk };
    let c = super::fit::Cutting::new(super::fit::Fit { ease, ..f }, &m, step);
    Some((c, if k.low { Vec::new() } else { arms }))
}

/// The shell round a body, `ease` off it.
fn round(wall: &Wall, plan: &Plan, w: &Wear, ease: f64, step: f64, cut: Option<&super::fit::Cutting>, gaps: &super::fit::Gaps) -> Result<Shell, String> {
    let (lo, hi) = wall.bounds();
    let (mut lo, mut hi) = (wide(lo), wide(hi));
    // Nothing is needed far past where it ends.
    for c in &plan.cuts {
        if c.way[2] < -0.98 { lo[2] = lo[2].max(c.at[2] - 4. * step) }
        if c.way[2] > 0.98 { hi[2] = hi[2].min(c.at[2] + 0.12) }
    }
    let flare = w.skirt.unwrap_or(0.);
    let wider = plan.skirt.as_ref().map_or(0., |(z, _)| (z - lo[2]).max(0.) * flare);
    let more = plan.hood.as_ref().map_or(0., |h| h.1);
    let reach = ease + more + 2.5 * step + cut.map_or(0., |_| w.fit.map_or(0., |f| f.cuff.max(f.hem) * 1.5));
    // A hood stands off the head and the neck.
    let own = |p: V| cut.map_or(ease, |c| c.room(p));
    let room = |p: V| plan.hood.as_ref().map_or_else(|| own(p), |(c, more)| {
        let ease = own(p);
        let x = ((p[2] - c.at[2]) / (more * 2.5)).clamp(0., 1.);
        if (p[0] - c.at[0]).abs() > more * 7. { ease } else { ease + more * x * x * (3. - 2. * x) }
    });
    for k in 0..2 {
        lo[k] -= reach + step + wider;
        hi[k] += reach + step + wider;
    }
    lo[2] -= if lo[2] > wide(wall.bounds().0)[2] { 0. } else { reach };
    hi[2] += if hi[2] < wide(wall.bounds().1)[2] { 0. } else { reach };
    // A row of the grid between the legs, or it would not see a gap narrower than itself.
    if let Some(b) = gaps.legs { lo[0] = b.x - ((b.x - lo[0]) / step).ceil() * step }
    // The skirt goes straight down and out from the widest there is above.
    let rows = ((hi[2] - lo[2]) / step).ceil() as usize + 1;
    let mut rounds: Vec<Vec<[f64; 2]>> = vec![Vec::new(); rows];
    if let Some((top, pts)) = &plan.skirt {
        let mut have: Vec<[f64; 2]> = Vec::new();
        for z in (0..rows).rev() {
            let h = lo[2] + z as f64 * step;
            if h > *top { continue }
            have.extend(pts.iter().filter(|p| (p[2] - h).abs() <= step).map(|p| [p[0], p[1]]));
            have = hull(std::mem::take(&mut have));
            rounds[z] = have.clone();
        }
    }
    let (at, quads) = outer(lo, hi, step, false, &|a, b| wall.between(a, b), &|z, p| {
        // One that lies closer than the grid is wide is all of the body's skin and what is under it, or the grid would see through it.
        let near = room(p);
        let d = wall.look(p, reach as f32).map_or(reach, |l| if near < step { l.0 } else { l.0.abs() }) - near;
        let d = cut.map_or(d, |c| d.min(c.off(p).max(-reach)));
        if rounds[z].len() < 3 { return d }
        let top = plan.skirt.as_ref().map_or(0., |s| s.0);
        d.min(from_loop([p[0], p[1]], &rounds[z]) - ease - (top - p[2]).max(0.) * flare)
    }, &|p, d| gaps.open(p, d, ease, step))?;
    if quads.is_empty() {
        return Err("there is nothing of the body between the cuts".into());
    }
    let tris = quads.iter().flat_map(|q| {
        let d = |a: usize, b: usize| len(sub(at[q[a] as usize], at[q[b] as usize]));
        if d(0, 2) <= d(1, 3) { [[q[0], q[1], q[2]], [q[0], q[2], q[3]]] } else { [[q[0], q[1], q[3]], [q[1], q[2], q[3]]] }
    }).collect();
    let mut s = Shell { rim: vec![None; at.len()], at, tris, tails: 0., torn: (0., 0) };
    // Cloth does not go into every hollow: smooth over about a hand's width, and never into the body.
    let times = ((0.05 / step).powi(2) * 0.8).clamp(6., 60.) as usize;
    s.relax(wall, ease * 0.8, times, &[], gaps);
    Ok(s)
}

impl Shell {
    fn centre(&self, t: usize) -> V {
        mul(self.tris[t].iter().fold([0.; 3], |s, v| add(s, self.at[*v as usize])), 1. / 3.)
    }

    /// The triangles at each edge, in the order edges are met.
    fn sides(&self) -> Vec<([u32; 2], Vec<u32>)> { sides_of(&self.tris) }

    /// Points moved to the middle of those round them, and out of the body. An edge, and a seam
    /// between two pieces, moves only along itself.
    fn relax(&mut self, wall: &Wall, off: f64, times: usize, piece: &[u8], gaps: &super::fit::Gaps) {
        let between = gaps.legs;
        let e = self.sides();
        let was: Vec<f64> = between.iter().flat_map(|b| self.at.iter().map(|p| p[0] - b.x)).collect();
        let mut near: Vec<Vec<u32>> = vec![Vec::new(); self.at.len()];
        let mut rim: Vec<Vec<u32>> = vec![Vec::new(); self.at.len()];
        for ([a, b], t) in &e {
            let seam = t.len() == 2 && !piece.is_empty() && piece[t[0] as usize] != piece[t[1] as usize];
            let to = if t.len() == 1 || seam { &mut rim } else { &mut near };
            to[*a as usize].push(*b);
            to[*b as usize].push(*a);
        }
        let border: Vec<bool> = { let mut o = vec![false; self.at.len()]; e.iter().filter(|(_, t)| t.len() == 1).for_each(|([a, b], _)| (o[*a as usize], o[*b as usize]) = (true, true)); o };
        let much: Vec<f64> = self.at.iter().map(|p| gaps.loose(*p)).collect();
        for i in 0..times {
            self.at = self.at.par_iter().enumerate().with_min_len(512).map(|(v, p)| {
                let n = if rim[v].is_empty() { &near[v] } else if rim[v].len() == 2 { &rim[v] } else { return *p };
                if n.is_empty() {
                    return *p;
                }
                let m = mul(n.iter().fold([0.; 3], |s, q| add(s, self.at[*q as usize])), 1. / n.len() as f64);
                let k = 0.5 * much[v];
                add(mul(*p, 1. - k), mul(m, k))
            }).collect();
            if i % 4 == 3 || i + 1 == times {
                self.at.par_iter_mut().enumerate().with_min_len(256).filter(|(v, _)| !border[*v]).for_each(|(_, p)| {
                    if let Some((d, _, n)) = wall.look(*p, off as f32 + 0.03).filter(|l| l.0 < off) {
                        *p = add(*p, mul(n, off - d));
                    }
                });
                if let Some(b) = between { self.at.iter_mut().zip(&was).for_each(|(p, w)| b.side(p, *w, 0.003)) }
            }
        }
    }

    /// The triangles a plane passes, those round `at` only: numbered, and which of them those are.
    fn ring(&self, of: &[f64], at: V) -> Option<Vec<bool>> {
        let sign = |v: u32| of[v as usize] > 0.;
        let crossed = |t: &[u32; 3]| sign(t[0]) != sign(t[1]) || sign(t[1]) != sign(t[2]);
        let mut up: Vec<u32> = (0..self.tris.len() as u32).collect();
        fn root(p: &mut [u32], mut x: u32) -> u32 {
            while p[x as usize] != x {
                p[x as usize] = p[p[x as usize] as usize];
                x = p[x as usize];
            }
            x
        }
        for ([a, b], t) in self.sides() {
            if sign(a) != sign(b) && t.len() == 2 {
                let (a, b) = (root(&mut up, t[0]), root(&mut up, t[1]));
                up[a.max(b) as usize] = a.min(b);
            }
        }
        // The middle of each ring by its box: points are not spread evenly round it.
        let mut boxes: HashMap<u32, (V, V)> = HashMap::new();
        for (t, v) in self.tris.iter().enumerate().filter(|(_, t)| crossed(t)) {
            let b = boxes.entry(root(&mut up, t as u32)).or_insert(([f64::MAX; 3], [f64::MIN; 3]));
            for v in v {
                (0..3).for_each(|k| { b.0[k] = b.0[k].min(self.at[*v as usize][k]); b.1[k] = b.1[k].max(self.at[*v as usize][k]); });
            }
        }
        let mut near: Vec<(f64, u32)> = boxes.into_iter().map(|(r, (a, b))| (len(sub(mul(add(a, b), 0.5), at)), r)).collect();
        near.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
        let first = near.first()?.1;
        Some((0..self.tris.len()).map(|t| crossed(&self.tris[t]) && root(&mut up, t as u32) == first).collect())
    }

    /// Triangles split along where `of` is zero, those of `only` when given. Points near it go onto it first,
    /// so no slivers are left. `keep` follows the triangles.
    fn divide<T: Copy>(&mut self, mut of: Vec<f64>, only: &[bool], keep: &mut Vec<T>) -> Vec<f64> {
        let mut to: HashMap<u32, (f64, u32)> = HashMap::new();
        let mut es: Vec<[u32; 2]> = self.tris.iter().zip(only).filter(|(_, o)| **o).flat_map(|(t, _)| [[t[0], t[1]], [t[1], t[2]], [t[2], t[0]]]).map(|e| [e[0].min(e[1]), e[0].max(e[1])]).collect();
        es.sort_unstable();
        es.dedup();
        for [a, b] in &es {
            let (p, q) = (of[*a as usize], of[*b as usize]);
            if p * q < 0. {
                let t = p / (p - q);
                for (v, w, t) in [(*a, *b, t), (*b, *a, 1. - t)] {
                    if t < 0.36 && to.get(&v).is_none_or(|o| (t, w) < *o) {
                        to.insert(v, (t, w));
                    }
                }
            }
        }
        let was = self.at.clone();
        for (v, (t, w)) in to {
            if self.rim[v as usize].is_some() && self.rim[w as usize].is_none() {
                continue;
            }
            self.at[v as usize] = add(mul(was[v as usize], 1. - t), mul(was[w as usize], t));
            of[v as usize] = 0.;
        }
        let mut new: HashMap<[u32; 2], u32> = HashMap::new();
        let old = std::mem::take(&mut self.tris);
        let was = std::mem::take(keep);
        for (i, t) in old.iter().enumerate() {
            let s = t.map(|v| of[v as usize]);
            let mixed = s.iter().any(|x| *x < 0.) && s.iter().any(|x| *x > 0.);
            if !only[i] || !mixed {
                self.tris.push(*t);
                keep.push(was[i]);
                continue;
            }
            let mut mid = |s: &mut Shell, a: u32, b: u32| *new.entry([a.min(b), a.max(b)]).or_insert_with(|| {
                let k = of[a as usize] / (of[a as usize] - of[b as usize]);
                s.at.push(add(mul(s.at[a as usize], 1. - k), mul(s.at[b as usize], k)));
                s.rim.push(if s.rim[a as usize].is_some() && s.rim[a as usize] == s.rim[b as usize] { s.rim[a as usize] } else { None });
                s.at.len() as u32 - 1
            });
            if let Some(z) = (0..3).find(|k| s[*k] == 0.) {
                let (a, b, c) = (t[z], t[(z + 1) % 3], t[(z + 2) % 3]);
                let m = mid(self, b, c);
                self.tris.extend([[a, b, m], [a, m, c]]);
                keep.extend([was[i]; 2]);
            } else {
                // One corner alone on its side.
                let z = (0..3).find(|k| s[*k] * s[(*k + 1) % 3] < 0. && s[*k] * s[(*k + 2) % 3] < 0.).unwrap_or(0);
                let (a, b, c) = (t[z], t[(z + 1) % 3], t[(z + 2) % 3]);
                let (m, n) = (mid(self, a, b), mid(self, a, c));
                self.tris.extend([[a, m, n], [m, b, c], [m, c, n]]);
                keep.extend([was[i]; 3]);
            }
        }
        // One beside them that was left whole has a point on its side now: cut there too, or there is a slit.
        for _ in 0..3 {
            let mut more = Vec::new();
            for (i, t) in self.tris.iter_mut().enumerate() {
                let at = |k: usize| { let (a, b) = (t[k], t[(k + 1) % 3]); new.get(&[a.min(b), a.max(b)]).copied() };
                let Some((k, m)) = (0..3).find_map(|k| at(k).map(|m| (k, m))) else { continue };
                let (b, c) = (t[(k + 1) % 3], t[(k + 2) % 3]);
                more.push(([m, b, c], keep[i]));
                t[(k + 1) % 3] = m;
            }
            if more.is_empty() { break }
            more.into_iter().for_each(|(t, k)| { self.tris.push(t); keep.push(k) });
        }
        of.resize(self.at.len(), 0.);
        of
    }

    /// Split at the plane of a ring; for each triangle whether it is past it, all the way on, and
    /// for each point whether it is on the ring. `piece` follows the triangles.
    fn past(&mut self, c: &Ring, piece: &mut Vec<u8>) -> Result<(Vec<bool>, Vec<bool>), String> {
        let tail = |p: V| if c.name == "hem" && self.tails > 0. { let (x, y) = (p[0] - c.at[0], (p[1] - c.at[1]) * 1.4); self.tails * ((x / x.hypot(y).max(1e-6)).powi(4) - 0.4) } else { 0. };
        // Torn no higher than leaves most of it: a third of the way to where it is held.
        let low = self.torn.0 > 0. && matches!(c.name, "hem" | "cuff");
        let round = if low { self.way_round(c) } else { None };
        let rags = |p: V| round.map_or(0., |(round, mid)| {
            let y = unit(cross(c.way, if unit(c.way)[0].abs() < 0.8 { [1., 0., 0.] } else { [0., 1., 0.] }));
            let (x, d) = (unit(cross(y, c.way)), sub(p, mid));
            self.torn.0 * (0.05 + 0.05 * round).min(0.16) * ragged(dot(d, y).atan2(dot(d, x)) / std::f64::consts::TAU, round, self.torn.1)
        });
        let of: Vec<f64> = self.at.iter().map(|p| dot(sub(*p, c.at), c.way) + tail(*p) + rags(*p)).collect();
        let say = || format!("({:.2}, {:.2}, {:.2})", c.at[0], c.at[1], c.at[2]);
        let ring = self.ring(&of, c.at).ok_or_else(|| {
            let (lo, hi) = self.at.iter().fold((f64::MAX, f64::MIN), |(l, h), p| (l.min(p[2]), h.max(p[2])));
            format!("the {} cut at {} meets nothing of the garment, which is from {lo:.2} to {hi:.2} high there", c.name, say())
        })?;
        let mut both: Vec<(bool, u8)> = ring.iter().copied().zip(piece.iter().copied()).collect();
        let of = self.divide(of, &ring, &mut both);
        let mark: Vec<bool>;
        (mark, *piece) = both.into_iter().unzip();
        // From the triangles past it, on over every edge but the ring's own.
        let up = |t: &[u32; 3]| t.iter().map(|v| of[*v as usize]).fold(0., |a: f64, b| if b.abs() > a.abs() { b } else { a }) > 0.;
        // A point put on the ring takes triangles in that the plane did not pass: they are the ring's too.
        let zero = |v: u32| of[v as usize] == 0.;
        let mut on = vec![false; self.at.len()];
        self.tris.iter().zip(&mark).filter(|(_, m)| **m).for_each(|(t, _)| t.iter().filter(|v| zero(**v)).for_each(|v| on[*v as usize] = true));
        let mut near: Vec<Vec<u32>> = vec![Vec::new(); self.tris.len()];
        for ([a, b], t) in self.sides() {
            if t.len() == 2 && !(on[a as usize] && on[b as usize] && up(&self.tris[t[0] as usize]) != up(&self.tris[t[1] as usize])) {
                near[t[0] as usize].push(t[1]);
                near[t[1] as usize].push(t[0]);
            }
        }
        let mut past = vec![false; self.tris.len()];
        let mut todo: Vec<u32> = (0..self.tris.len() as u32).filter(|t| mark[*t as usize] && up(&self.tris[*t as usize])).collect();
        todo.iter().for_each(|t| past[*t as usize] = true);
        while let Some(t) = todo.pop() {
            for n in &near[t as usize] {
                if !past[*n as usize] {
                    past[*n as usize] = true;
                    todo.push(*n);
                }
            }
        }
        if self.tris.iter().zip(&mark).zip(&past).any(|((t, m), p)| *m && *p && !up(t)) {
            return Err(format!("the {} cut at {} does not go all the way round: what is past it is joined to the rest some other way. Do the hands touch the body, or the legs each other? Move the cut, or use a smaller step", c.name, say()));
        }
        Ok((past, on))
    }

    /// How far it is round where a plane meets the shell nearest `r.at`, and the middle of that.
    fn way_round(&self, r: &Ring) -> Option<(f64, V)> {
        let of: Vec<f64> = self.at.iter().map(|p| dot(sub(*p, r.at), r.way)).collect();
        let ring = self.ring(&of, r.at)?;
        let (mut long, mut middle) = (0., [0.; 3]);
        for (t, _) in self.tris.iter().zip(&ring).filter(|(_, r)| **r) {
            let on: Vec<V> = (0..3).filter_map(|k| { let (a, b) = (t[k] as usize, t[(k + 1) % 3] as usize); ((of[a] > 0.) != (of[b] > 0.)).then(|| { let k = of[a] / (of[a] - of[b]); add(mul(self.at[a], 1. - k), mul(self.at[b], k)) }) }).collect();
            if on.len() == 2 {
                let l = len(sub(on[0], on[1]));
                long += l;
                middle = add(middle, mul(add(on[0], on[1]), l / 2.));
            }
        }
        (long > 0.).then(|| (long, mul(middle, 1. / long)))
    }

    /// Where a neckline goes: at the foot of the neck, where it begins to widen into the shoulders,
    /// lower in front; `up` it from there, a share of the neck, or below it. On a body that ends
    /// before its head does, no higher than where it ends.
    fn neck(&self, c: &Ring, up: f64, wall: &Wall, broad: f64, ease: f64) -> Result<Ring, String> {
        // `c.way` is the whole neck here, from its lowest bone to the head.
        let (long, axis) = (len(c.way), unit(c.way));
        let high = |p: V| dot(sub(p, c.at), axis);
        let top = |r: f64| wall.points().filter(|p| len(sub(sub(*p, c.at), mul(axis, high(*p)))) < broad * r).map(high).fold(f64::MIN, f64::max);
        // A head is well past the bone at its foot; a neck cut off is not.
        let whole = top(0.3) >= long + broad * 0.3;
        // Not of the shoulders beside it.
        let top = top(0.1);
        let rim = wall.ends.iter().filter(|_| !whole).map(|r| (len(sub(middle(r), c.at)), r)).filter(|r| r.0 < broad).min_by(|a, b| a.0.total_cmp(&b.0)).map(|r| r.1);
        // Lower in front, or as an open end already is.
        let lean = rim.map_or(0.5 - 0.4 * up.clamp(0., 1.), |r| {
            let m = middle(r);
            let (a, b) = r.iter().map(|p| sub(*p, m)).fold((0., 1e-9), |(a, b), d| (a + d[1] * d[2], b + d[1] * d[1]));
            (a / b).clamp(0., 0.5)
        });
        let way = unit([0., -lean, 1.]);
        let at = |t: f64| Ring { name: "neck", at: add(c.at, mul(c.way, t)), way, past: [0.; 3] };
        let along = dot(c.way, way);
        // Under all of an open end; of a closed one, not over it.
        let end = match rim {
            Some(r) if along > 0. => r.iter().map(|p| dot(sub(*p, c.at), way)).fold(f64::MAX, f64::min) / along - 0.004 / long,
            _ => f64::MAX,
        };
        let from = if whole { -10 } else { (((top / long).min(end) / 0.05).floor().max(-40.) as i32 - 12).min(-10) };
        let mut round: Vec<(f64, f64)> = (from..=20).map(|i| i as f64 * 0.05).filter(|t| *t < end).chain((end < 1.).then_some(end)).filter_map(|t| self.way_round(&at(t)).map(|l| (t, l.0))).collect();
        if !whole {
            round.retain(|(t, l)| *l > broad * 0.6 && (rim.is_some() || self.highest(&at(*t), axis) + t * long < top - ease - 0.005));
        }
        let least = round.iter().map(|r| r.1).fold(f64::MAX, f64::min);
        let Some(thin) = round.iter().position(|r| r.1 <= least * 1.001) else {
            let (p, what) = if top > -long * 2. { (add(c.at, mul(axis, top - 0.02)), "this body ends") } else { (c.at, "nothing of this body is by the foot of its neck,") };
            return Err(format!("there is no neck to cut a neckline at: {what} at ({:.2}, {:.2}, {:.2}). Say where the garment ends there, a point inside the body and the way out: cuts=[(\"neck\", (x, y, z), (0, -0.3, 1))]; its other ends stay as they are", p[0], p[1], p[2]));
        };
        if whole {
            let foot = round[..=thin].iter().rev().take_while(|r| r.1 < least * 1.35).last().map_or(0., |r| r.0);
            return Ok(at(foot + up));
        }
        // Nothing of the neck is left where it is as wide as the shoulders: the garment ends where the body does.
        let last = round.last().map_or(0., |r| r.0);
        let foot = if least > broad * 1.5 { last } else { round[..=thin].iter().rev().take_while(|r| r.1 < least * 1.35).last().map_or(0., |r| r.0) };
        Ok(at((foot + up).min(last)))
    }

    /// How far along `axis` from `r.at` the ring nearest it goes.
    fn highest(&self, r: &Ring, axis: V) -> f64 {
        let of: Vec<f64> = self.at.iter().map(|p| dot(sub(*p, r.at), r.way)).collect();
        let ring = self.ring(&of, r.at).unwrap_or_default();
        self.tris.iter().zip(&ring).filter(|(_, r)| **r).flat_map(|(t, _)| *t).map(|v| dot(sub(self.at[v as usize], r.at), axis)).fold(f64::MIN, f64::max)
    }

    /// Where a tailor sets a sleeve in: of the planes over the shoulder the one whose way round
    /// is shortest, for that one goes through the armpit and not through the chest or the arm.
    /// The `elbow` is past it, and less than half of the garment.
    fn shoulder(&self, c: &Ring, elbow: V) -> Result<Ring, String> {
        let arm = (0..self.tris.len()).min_by(|a, b| len(sub(self.centre(*a), elbow)).total_cmp(&len(sub(self.centre(*b), elbow)))).map(|t| self.centre(t)).unwrap_or(elbow);
        let mut best: Option<(f64, Ring)> = None;
        for out in 0..4 {
            for turn in -8..=5 {
                let a = turn as f64 * 5f64.to_radians();
                let r = Ring { name: SHOULDER, at: add(add(c.at, mul(c.way, out as f64 * 0.012)), [0., 0., 0.04]), way: [c.way[0] * a.cos(), 0., a.sin()], past: [0.; 3] };
                let Some((round, _)) = self.way_round(&r) else { continue };
                let long = round + out as f64 * 0.03;
                if best.as_ref().is_none_or(|b| long < b.0) {
                    let mut trial = Shell { at: self.at.clone(), tris: self.tris.clone(), rim: self.rim.clone(), tails: 0., torn: (0., 0) };
                    let Ok((past, _)) = trial.past(&r, &mut vec![0; self.tris.len()]) else { continue };
                    let near = (0..trial.tris.len()).min_by(|a, b| len(sub(trial.centre(*a), arm)).total_cmp(&len(sub(trial.centre(*b), arm))));
                    if near.is_some_and(|t| past[t]) && past.iter().filter(|p| **p).count() * 2 < past.len() {
                        best = Some((long, r));
                    }
                }
            }
        }
        best.map(|b| b.1).ok_or_else(|| format!("no way was found round the shoulder at ({:.2}, {:.2}, {:.2}): the arm and the chest are one there. What was put on the arm before it, a plate or a sleeve, may join them: put this on first. Or the arms touch the body: hold them further out, or a smaller step=", c.at[0], c.at[1], c.at[2]))
    }

    fn cut(&mut self, c: &Ring) -> Result<(), String> {
        // Where the plane grazes a fold or a point of the shell, one a thread's breadth beside it goes round clean.
        let was = (self.at.clone(), self.tris.clone(), self.rim.clone());
        let mut found = self.past(c, &mut vec![0; self.tris.len()]);
        for by in [0.0008, -0.0008, 0.0017, -0.0017, 0.003, -0.003] {
            if found.is_ok() { break }
            (self.at, self.tris, self.rim) = was.clone();
            let beside = Ring { at: add(c.at, mul(unit(c.way), by)), ..*c };
            if let Ok(x) = self.past(&beside, &mut vec![0; self.tris.len()]) { found = Ok(x) }
        }
        let (past, on) = found?;
        for (v, on) in on.iter().enumerate() {
            if *on && self.rim[v].is_none() {
                self.rim[v] = Some(c.name);
            }
        }
        let mut i = 0;
        self.tris.retain(|_| { i += 1; !past[i - 1] });
        if self.tris.is_empty() {
            return Err(format!("the {} cut leaves nothing: its way is the side that goes, turn it round", c.name));
        }
        self.flaps();
        Ok(())
    }

    /// Without the scraps a cut leaves where the shell lay in a fold there: a few triangles joined to the rest along an edge that
    /// two others already share.
    fn flaps(&mut self) {
        let sides = self.sides();
        let odd: Vec<u32> = sides.iter().filter(|s| s.1.len() > 2).flat_map(|s| s.1.clone()).collect();
        if odd.is_empty() { return }
        let mut near: Vec<Vec<u32>> = vec![Vec::new(); self.tris.len()];
        for (_, t) in sides.iter().filter(|s| s.1.len() == 2) { near[t[0] as usize].push(t[1]); near[t[1] as usize].push(t[0]) }
        let mut out = vec![false; self.tris.len()];
        for from in odd {
            let (mut piece, mut i) = (vec![from], 0);
            while i < piece.len() && piece.len() <= 60 {
                for n in &near[piece[i] as usize] { if !piece.contains(n) { piece.push(*n) } }
                i += 1;
            }
            if piece.len() <= 60 { piece.iter().for_each(|t| out[*t as usize] = true) }
        }
        let mut i = 0;
        self.tris.retain(|_| { i += 1; !out[i - 1] });
    }

    /// Only the piece with the most triangles: a hand's shell past a cut cuff is none of it.
    fn largest(&mut self) {
        let mut up: Vec<u32> = (0..self.at.len() as u32).collect();
        fn root(p: &mut [u32], mut x: u32) -> u32 {
            while p[x as usize] != x {
                p[x as usize] = p[p[x as usize] as usize];
                x = p[x as usize];
            }
            x
        }
        for t in &self.tris {
            for k in 1..3 {
                let (a, b) = (root(&mut up, t[0]), root(&mut up, t[k]));
                up[a.max(b) as usize] = a.min(b);
            }
        }
        let mut size = vec![0usize; self.at.len()];
        self.tris.iter().for_each(|t| size[root(&mut up, t[0]) as usize] += 1);
        let most = (0..size.len()).rev().max_by_key(|i| size[*i]).unwrap_or(0) as u32;
        self.tris.retain(|t| root(&mut up, t[0]) == most);
    }

    /// The points in use, in the order they are used.
    fn compact(&mut self) {
        let mut to = vec![u32::MAX; self.at.len()];
        let (mut at, mut rim) = (Vec::new(), Vec::new());
        for v in self.tris.iter_mut().flatten() {
            if to[*v as usize] == u32::MAX {
                to[*v as usize] = at.len() as u32;
                at.push(self.at[*v as usize]);
                rim.push(self.rim[*v as usize]);
            }
            *v = to[*v as usize];
        }
        (self.at, self.rim) = (at, rim);
    }

    /// Split along where `of` is zero, in one piece or everywhere.
    fn split(&mut self, of: Vec<f64>, piece: &mut Vec<u8>, only: Option<u8>) {
        let on: Vec<bool> = piece.iter().map(|p| only.is_none_or(|o| o == *p)).collect();
        self.divide(of, &on, piece);
    }

    /// Where a neckline as wide as the shoulders is lowest, and halfway between its front and its
    /// back: above that there is a back and no front.
    fn bare(&self, broad: f64) -> Option<(f64, f64)> {
        let (lo, hi) = self.at.iter().zip(&self.rim).filter(|(_, r)| **r == Some("neck")).fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), (p, _)| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
        (broad > 0. && hi[0] - lo[0] > broad * 0.75).then(|| (lo[2], (lo[1] + hi[1]) / 2.))
    }

    /// Where the side seam runs on a piece: at each height the middle of where it is widest;
    /// up to a neckline that is `bare`, between the front and the back of that.
    fn side(&self, piece: &[u8], one: u8, bare: Option<(f64, f64)>) -> impl Fn(f64) -> f64 {
        let of: Vec<V> = (0..self.tris.len()).filter(|t| piece[*t] == one).map(|t| self.centre(t)).collect();
        let (lo, hi) = of.iter().fold((f64::MAX, f64::MIN), |(l, h), p| (l.min(p[2]), h.max(p[2])));
        let n = (((hi - lo) / 0.03).ceil() as usize).max(1);
        let mut ends = vec![[(f64::MAX, 0.), (f64::MIN, 0.)]; n + 1];
        for p in &of {
            let e = &mut ends[(((p[2] - lo) / 0.03) as usize).min(n)];
            if p[0] < e[0].0 { e[0] = (p[0], p[1]) }
            if p[0] > e[1].0 { e[1] = (p[0], p[1]) }
        }
        let mut y: Vec<f64> = ends.iter().map(|e| if e[0].0 < e[1].0 { (e[0].1 + e[1].1) / 2. } else { f64::NAN }).collect();
        for i in 1..y.len() { if y[i].is_nan() { y[i] = y[i - 1] } }
        for i in (0..y.len() - 1).rev() { if y[i].is_nan() { y[i] = y[i + 1] } }
        for _ in 0..12 {
            y = (0..y.len()).map(|i| (y[i.saturating_sub(1)] + 2. * y[i] + y[(i + 1).min(y.len() - 1)]) / 4.).collect();
        }
        if let Some((top, mid)) = bare {
            for (i, y) in y.iter_mut().enumerate() {
                *y += (mid - *y) * ((lo + (i as f64 + 0.5) * 0.03 - top) / 0.06 + 1.).clamp(0., 1.);
            }
        }
        move |z| {
            let k = ((z - lo) / 0.03 - 0.5).clamp(0., (y.len() - 1) as f64);
            let i = (k as usize).min(y.len() - 1);
            y[i] + (y[(i + 1).min(y.len() - 1)] - y[i]) * (k - i as f64)
        }
    }

    /// Points too near each other made one, and holes a triangle wide closed: cutting leaves both, and
    /// a thread of no length or a sliver of cloth never comes to rest.
    fn tidy(&mut self, piece: &mut Vec<u8>, least: f64) {
        for _ in 0..12 {
            let sides = self.sides();
            // What a point must stay on: the edge of the garment, a seam, or neither.
            let mut rank = vec![0u8; self.at.len()];
            let kind = |t: &[u32]| if t.len() != 2 { 2 } else { u8::from(piece[t[0] as usize] != piece[t[1] as usize]) };
            let mut near: Vec<Vec<u32>> = vec![Vec::new(); self.at.len()];
            let mut pieces: Vec<Vec<u8>> = vec![Vec::new(); self.at.len()];
            for ([a, b], t) in &sides {
                let k = kind(t);
                for (v, o) in [(*a, *b), (*b, *a)] {
                    rank[v as usize] = rank[v as usize].max(k);
                    near[v as usize].push(o);
                    pieces[v as usize].extend(t.iter().map(|t| piece[*t as usize]));
                }
            }
            pieces.iter_mut().for_each(|p| { p.sort_unstable(); p.dedup() });
            let mut short: Vec<(f64, u32, u32, usize)> = sides.iter().filter_map(|([a, b], t)| {
                let l = len(sub(self.at[*a as usize], self.at[*b as usize]));
                if l >= least { return None }
                // The one that goes is on no more than the one that stays, and slides along what it is on.
                let more = |v: u32| (rank[v as usize], pieces[v as usize].len());
                let (go, stay) = if more(*a) <= more(*b) { (*a, *b) } else { (*b, *a) };
                let same = pieces[go as usize].iter().all(|p| pieces[stay as usize].contains(p));
                let on = rank[go as usize] == 0 || (kind(t) == rank[go as usize] && same);
                on.then_some((l, go, stay, t.len()))
            }).collect();
            short.sort_by(|a, b| a.0.total_cmp(&b.0).then((a.1, a.2).cmp(&(b.1, b.2))));
            let mut busy = vec![false; self.at.len()];
            let mut to: Vec<u32> = (0..self.at.len() as u32).collect();
            let mut any = false;
            for (_, go, stay, faces) in short {
                let round = [go, stay].into_iter().flat_map(|v| near[v as usize].iter().copied().chain([v]));
                if round.clone().any(|v| busy[v as usize]) { continue }
                // Only where they share as many points as triangles, or the cloth would be pinched.
                if near[go as usize].iter().filter(|v| near[stay as usize].contains(v)).count() != faces { continue }
                round.for_each(|v| busy[v as usize] = true);
                to[go as usize] = stay;
                any = true;
            }
            if !any { break }
            let old = std::mem::take(&mut self.tris);
            let was = std::mem::take(piece);
            for (t, p) in old.into_iter().zip(was) {
                let t = t.map(|v| to[v as usize]);
                if t[0] != t[1] && t[1] != t[2] && t[2] != t[0] {
                    self.tris.push(t);
                    piece.push(p);
                }
            }
        }
        for (_, l, closed) in self.edges() {
            if closed && l.len() == 3 {
                let of = self.tris.iter().position(|t| t.contains(&l[0]) && t.contains(&l[1])).unwrap_or(0);
                self.tris.push([l[1], l[0], l[2]]);
                piece.push(piece[of]);
            }
        }
        self.compact();
    }

    /// The seam between two pieces undone, its edges drawn `wide` apart.
    fn open(&mut self, middle: V, wide: f64, piece: &[u8], of: [u8; 2]) {
        let mut on = vec![false; self.at.len()];
        for ([a, b], t) in self.sides() {
            if t.len() == 2 {
                let p = [piece[t[0] as usize], piece[t[1] as usize]];
                if p == of || p == [of[1], of[0]] {
                    [a, b].iter().for_each(|v| on[*v as usize] = true);
                }
            }
        }
        // A hood sewn on over it holds the two together there.
        self.tris.iter().zip(piece).filter(|(_, p)| !of.contains(p)).for_each(|(t, _)| t.iter().for_each(|v| on[*v as usize] = false));
        let count = self.at.len();
        let mut twin = vec![u32::MAX; count];
        for v in (0..count).filter(|v| on[*v]) {
            twin[v] = self.at.len() as u32;
            self.at.push(self.at[v]);
            self.rim.push(Some("front"));
            self.rim[v] = Some("front");
        }
        for (t, _) in self.tris.iter_mut().zip(piece).filter(|(_, p)| **p == of[1]) {
            t.iter_mut().filter(|v| (**v as usize) < count && on[**v as usize]).for_each(|v| *v = twin[*v as usize]);
        }
        // Drawn aside, less the further from the edge.
        let far = wide * 2.5 + 0.02;
        let side: Vec<f64> = { let mut s = vec![0.; self.at.len()]; self.tris.iter().zip(piece).filter(|(_, p)| of.contains(p)).for_each(|(t, p)| t.iter().for_each(|v| s[*v as usize] = if *p == of[1] { 1. } else { -1. })); s };
        // And not at all where it is sewn to a sleeve or the back: it would be drawn over them.
        let mut sewn = vec![[false; 2]; self.at.len()];
        self.tris.iter().zip(piece).for_each(|(t, p)| t.iter().for_each(|v| sewn[*v as usize][usize::from(of.contains(p))] = true));
        let sewn: Vec<V> = self.at.iter().zip(&sewn).filter(|(_, s)| **s == [true; 2]).map(|x| *x.0).collect();
        self.at.par_iter_mut().zip(side).with_min_len(64).filter(|(_, s)| *s != 0.).for_each(|(p, s)| {
            let (d, off) = ((p[0] - middle[0]).abs(), sewn.iter().map(|q| len(sub(*q, *p))).fold(f64::MAX, f64::min));
            p[0] += s * wide / 2. * (1. - d / far).max(0.).min(off / (off + d).max(1e-9) * 1.2);
        });
    }

    fn edges(&self) -> Vec<(&'static str, Vec<u32>, bool)> { borders(&self.tris, &self.rim) }
}

/// Each side of the triangles, in the order they are met, and the triangles at it.
fn sides_of(tris: &[[u32; 3]]) -> Vec<([u32; 2], Vec<u32>)> {
    let mut index: HashMap<[u32; 2], u32> = HashMap::with_capacity(tris.len() * 3 / 2);
    let mut out: Vec<([u32; 2], Vec<u32>)> = Vec::with_capacity(tris.len() * 3 / 2);
    for (t, v) in tris.iter().enumerate() {
        for k in 0..3 {
            let e = [v[k].min(v[(k + 1) % 3]), v[k].max(v[(k + 1) % 3])];
            let i = *index.entry(e).or_insert_with(|| { out.push((e, Vec::new())); out.len() as u32 - 1 });
            out[i as usize].1.push(t as u32);
        }
    }
    out
}

/// The borders as lines of points, each under the name of the cut that made it.
pub fn borders(tris: &[[u32; 3]], rim: &[Option<&'static str>]) -> Vec<(&'static str, Vec<u32>, bool)> {
    let mut next: HashMap<u32, u32> = HashMap::new();
    for (e, t) in sides_of(tris) {
        if t.len() == 1 {
            let v = tris[t[0] as usize];
            let k = (0..3).find(|k| { let (a, b) = (v[*k], v[(k + 1) % 3]); [a.min(b), a.max(b)] == e }).unwrap_or(0);
            next.insert(v[k], v[(k + 1) % 3]);
        }
    }
    let mut from: Vec<u32> = next.keys().copied().collect();
    from.sort_unstable();
    let mut seen = vec![false; rim.len()];
    let mut out = Vec::new();
    for f in from {
        if seen[f as usize] { continue }
        let mut l = vec![f];
        seen[f as usize] = true;
        while let Some(n) = next.get(&l[l.len() - 1]).filter(|n| !seen[**n as usize]) {
            seen[*n as usize] = true;
            l.push(*n);
        }
        // One border goes by several names where the front is open: cut where it changes.
        let name = |v: u32| rim[v as usize].unwrap_or("hem");
        let n = l.len();
        match (0..n).find(|i| name(l[*i]) != name(l[(i + n - 1) % n])) {
            None => out.push((name(f), l, true)),
            Some(first) => {
                l.rotate_left(first);
                let mut i = 0;
                while i < n {
                    let mut j = i;
                    while j + 1 < n && name(l[j + 1]) == name(l[i]) { j += 1 }
                    let mut part = l[i..=j].to_vec();
                    // Edges meet at the front's points.
                    if name(l[i]) != "front" {
                        part.insert(0, l[(i + n - 1) % n]);
                        part.push(l[(j + 1) % n]);
                    }
                    out.push((name(l[i]), part, false));
                    i = j + 1;
                }
            }
        }
    }
    out
}

// ------------------------------------------------------------------ laid flat

/// The longest edge of a flat piece laid on a circle about as large as it is; None of all other points,
/// and of a piece that has no edge.
fn disc(tris: &[[usize; 3]], own: &[([[f64; 2]; 3], [f64; 3])], n: usize) -> Option<Vec<Option<[f64; 2]>>> {
    let sides: std::collections::HashSet<(usize, usize)> = tris.iter().flat_map(|t| (0..3).map(|k| (t[k], t[(k + 1) % 3]))).collect();
    let mut next: std::collections::BTreeMap<usize, (usize, f64)> = Default::default();
    for (t, (q, _)) in tris.iter().zip(own) {
        for k in 0..3 {
            let j = (k + 1) % 3;
            if !sides.contains(&(t[j], t[k])) { next.insert(t[k], (t[j], (q[k][0] - q[j][0]).hypot(q[k][1] - q[j][1]))); }
        }
    }
    let mut best: (f64, Vec<(usize, f64)>) = (0., Vec::new());
    while let Some(first) = next.keys().next().copied() {
        let (mut at, mut run, mut l) = (first, 0., Vec::new());
        while let Some((to, d)) = next.remove(&at) { l.push((at, run)); run += d; at = to }
        if run > best.0 { best = (run, l) }
    }
    if best.1.len() < 3 { return None }
    let r = (own.iter().map(|(q, _)| q[1][0] * q[2][1] / 2.).sum::<f64>() / std::f64::consts::PI).sqrt();
    let mut out = vec![None; n];
    best.1.iter().for_each(|(v, d)| { let a = d / best.0 * std::f64::consts::TAU; out[*v] = Some([a.cos() * r, a.sin() * r]) });
    Some(out)
}

/// Triangles of the shell laid flat, each turned but hardly stretched (as rigid as possible,
/// Liu 2008): seen from the front, from the back or the side (`from`: which way is to the right), or unrolled round an arm.
fn lay(s: &Shell, of: &[usize], roll: Option<[V; 3]>, from: [f64; 2]) -> Vec<[[f64; 2]; 3]> {
    // Points of this piece; one on the line a sleeve is unrolled from is there twice.
    let mut index: HashMap<(u32, bool), usize> = HashMap::new();
    let mut x: Vec<[f64; 2]> = Vec::new();
    let place = |v: u32| -> [f64; 2] {
        let p = s.at[v as usize];
        let Some(arm) = roll else { return [p[0] * from[0] + p[1] * from[1], p[2]] };
        // Round the arm from its top, and down along it.
        let mut best = (f64::MAX, [0.; 2]);
        let mut run = 0.;
        for i in 0..2 {
            let d = sub(arm[i + 1], arm[i]);
            let l = len(d);
            let way = mul(d, 1. / l);
            let t = dot(sub(p, arm[i]), way);
            let q = sub(p, add(arm[i], mul(way, t.clamp(if i == 0 { -1. } else { 0. }, if i == 1 { l + 1. } else { l }))));
            if len(q) < best.0 {
                let up = unit(sub([0., 0., 1.], mul(way, way[2])));
                let side = cross(way, up);
                best = (len(q), [dot(q, side).atan2(dot(q, up)), -run - t]);
            }
            run += l;
        }
        best.1
    };
    let mut tris: Vec<[usize; 3]> = Vec::with_capacity(of.len());
    for t in of {
        let v = s.tris[*t];
        let mut p = v.map(place);
        let mut over = [false; 3];
        if roll.is_some() && p.iter().map(|p| p[0]).fold(f64::MIN, f64::max) - p.iter().map(|p| p[0]).fold(f64::MAX, f64::min) > std::f64::consts::PI {
            (0..3).filter(|k| p[*k][0] < 0.).collect::<Vec<_>>().into_iter().for_each(|k| { p[k][0] += std::f64::consts::TAU; over[k] = true; });
        }
        tris.push(std::array::from_fn(|k| *index.entry((v[k], over[k])).or_insert_with(|| { x.push(p[k]); x.len() - 1 })));
    }
    if roll.is_some() {
        // From an angle to a length, with the sleeve's own thickness.
        let r = of.iter().flat_map(|t| s.tris[*t]).map(|v| { let p = s.at[v as usize]; let [a, b, c] = roll.unwrap_or_default(); [(a, b), (b, c)].map(|(a, b)| { let d = sub(b, a); let t = (dot(sub(p, a), d) / dot(d, d)).clamp(0., 1.); len(sub(p, add(a, mul(d, t)))) }).into_iter().fold(f64::MAX, f64::min) }).sum::<f64>() / (of.len() * 3) as f64;
        x.iter_mut().for_each(|p| p[0] *= r);
    }
    let area = |x: &[[f64; 2]], t: &[usize; 3]| (x[t[1]][0] - x[t[0]][0]) * (x[t[2]][1] - x[t[0]][1]) - (x[t[1]][1] - x[t[0]][1]) * (x[t[2]][0] - x[t[0]][0]);
    if tris.iter().map(|t| area(&x, t)).sum::<f64>() < 0. {
        x.iter_mut().for_each(|p| p[0] = -p[0]);
    }
    // ---- each triangle as it is, on its own plane, and what its angles weigh
    let own: Vec<([[f64; 2]; 3], [f64; 3])> = of.iter().map(|t| {
        let [a, b, c] = s.tris[*t].map(|v| s.at[v as usize]);
        let (e, f) = (sub(b, a), sub(c, a));
        let l = len(e).max(1e-9);
        let along = dot(e, f) / l;
        let h = len(cross(e, f)) / l;
        let q = [[0., 0.], [l, 0.], [along, h]];
        let cot = |k: usize| { let (o, p, r) = (q[k], q[(k + 1) % 3], q[(k + 2) % 3]); let (u, v) = ([p[0] - o[0], p[1] - o[1]], [r[0] - o[0], r[1] - o[1]]); ((u[0] * v[0] + u[1] * v[1]) / (u[0] * v[1] - u[1] * v[0]).abs().max(1e-12)).clamp(0.05, 10.) };
        // The weight of the edge from k is the angle across from it.
        (q, [cot(2), cot(0), cot(1)])
    }).collect();
    let n = x.len();
    let mut rows: Vec<Vec<(usize, f64)>> = vec![Vec::new(); n];
    let mut full = vec![0f64; n];
    for (t, (_, w)) in tris.iter().zip(&own) {
        for k in 0..3 {
            let (a, b) = (t[k], t[(k + 1) % 3]);
            for (a, b) in [(a, b), (b, a)] {
                match rows[a].iter_mut().find(|r| r.0 == b) { Some(r) => r.1 += w[k], None => rows[a].push((b, w[k])) }
                full[a] += w[k];
            }
        }
    }
    let times = |v: &[[f64; 2]]| -> Vec<[f64; 2]> { (0..n).map(|i| rows[i].iter().fold([full[i] * v[i][0] * (1. + 1e-9), full[i] * v[i][1] * (1. + 1e-9)], |s, (j, w)| [s[0] - w * v[*j][0], s[1] - w * v[*j][1]])).collect() };
    let sum = |a: &[[f64; 2]], b: &[[f64; 2]]| a.iter().zip(b).fold([0.; 2], |s, (a, b)| [s[0] + a[0] * b[0], s[1] + a[1] * b[1]]);
    // Conjugate gradients from where it is, `held` points staying.
    let solve = |x: &mut [[f64; 2]], b: &[[f64; 2]], held: Option<&[bool]>, turns: usize| {
        let ax = times(x);
        let free = |i: usize| held.is_none_or(|h| !h[i]);
        let mut r: Vec<[f64; 2]> = b.iter().zip(&ax).enumerate().map(|(i, (b, a))| if free(i) { [b[0] - a[0], b[1] - a[1]] } else { [0.; 2] }).collect();
        let mut d: Vec<[f64; 2]> = r.iter().zip(&full).map(|(r, f)| [r[0] / f, r[1] / f]).collect();
        let mut rz = sum(&r, &d);
        for _ in 0..turns {
            let mut ad = times(&d);
            if held.is_some() { ad.iter_mut().enumerate().filter(|(i, _)| !free(*i)).for_each(|(_, a)| *a = [0.; 2]) }
            let da = sum(&d, &ad);
            let k = [0, 1].map(|i| if da[i] > 1e-24 { rz[i] / da[i] } else { 0. });
            for i in 0..n {
                x[i] = [x[i][0] + k[0] * d[i][0], x[i][1] + k[1] * d[i][1]];
                r[i] = [r[i][0] - k[0] * ad[i][0], r[i][1] - k[1] * ad[i][1]];
            }
            let z: Vec<[f64; 2]> = r.iter().zip(&full).map(|(r, f)| [r[0] / f, r[1] / f]).collect();
            let now = sum(&r, &z);
            if now[0] + now[1] < 1e-18 { break }
            let k = [0, 1].map(|i| if rz[i] > 1e-24 { now[i] / rz[i] } else { 0. });
            rz = now;
            (0..n).for_each(|i| d[i] = [z[i][0] + k[0] * d[i][0], z[i][1] + k[1] * d[i][1]]);
        }
    };
    let ease = |x: &mut Vec<[f64; 2]>| for _ in 0..60 {
        let mut b = vec![[0f64; 2]; n];
        for (t, (q, w)) in tris.iter().zip(&own) {
            // The turn that takes the triangle nearest to where it lies.
            let (mut c, mut z) = (0., 0.);
            for k in 0..3 {
                let j = (k + 1) % 3;
                let (u, v) = ([q[k][0] - q[j][0], q[k][1] - q[j][1]], [x[t[k]][0] - x[t[j]][0], x[t[k]][1] - x[t[j]][1]]);
                c += w[k] * (u[0] * v[0] + u[1] * v[1]);
                z += w[k] * (u[0] * v[1] - u[1] * v[0]);
            }
            let l = c.hypot(z).max(1e-30);
            let (c, z) = (c / l, z / l);
            for k in 0..3 {
                let j = (k + 1) % 3;
                let u = [q[k][0] - q[j][0], q[k][1] - q[j][1]];
                let r = [w[k] * (c * u[0] - z * u[1]), w[k] * (z * u[0] + c * u[1])];
                b[t[k]] = [b[t[k]][0] + r[0], b[t[k]][1] + r[1]];
                b[t[j]] = [b[t[j]][0] - r[0], b[t[j]][1] - r[1]];
            }
        }
        solve(x, &b, None, 40);
    };
    // The share of it that lies face down.
    let turned = |x: &[[f64; 2]]| { let (down, all) = tris.iter().map(|t| area(x, t)).fold((0., 0.), |(d, a), s| (d + (-s).max(0.), a + s.abs())); down / f64::max(all, 1e-12) };
    let seen = x.clone();
    ease(&mut x);
    if turned(&x) > 2e-3 {
        // Folded where the piece went round out of sight: from its rim on a circle instead, where nothing lies on anything.
        if let Some(mut y) = disc(&tris, &own, n) {
            let held: Vec<bool> = y.iter().map(|p| p.is_some()).collect();
            let mut flat: Vec<[f64; 2]> = y.drain(..).map(|p| p.unwrap_or([0.; 2])).collect();
            solve(&mut flat, &vec![[0.; 2]; n], Some(&held), 800);
            ease(&mut flat);
            if turned(&flat) < turned(&x) {
                // The same way up as it was seen.
                let mid = |x: &[[f64; 2]]| { let s = x.iter().fold([0.; 2], |s, p| [s[0] + p[0], s[1] + p[1]]); [s[0] / n as f64, s[1] / n as f64] };
                let (a, b) = (mid(&flat), mid(&seen));
                let (c, z) = flat.iter().zip(&seen).fold((0., 0.), |(c, z), (p, q)| { let (u, v) = ([p[0] - a[0], p[1] - a[1]], [q[0] - b[0], q[1] - b[1]]); (c + u[0] * v[0] + u[1] * v[1], z + u[0] * v[1] - u[1] * v[0]) });
                let l = c.hypot(z).max(1e-30);
                x = flat.iter().map(|p| { let u = [p[0] - a[0], p[1] - a[1]]; [(c * u[0] - z * u[1]) / l, (z * u[0] + c * u[1]) / l] }).collect();
            }
        }
    }
    // Up is up: the whole piece turned as it was laid.
    tris.iter().map(|t| t.map(|v| x[v])).collect()
}
