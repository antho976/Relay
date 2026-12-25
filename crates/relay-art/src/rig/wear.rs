//! Clothes cut from the body's own skin: the part over some bones, moved out a little, its hems
//! straight and turned in. They hang on the bones the skin under them does, so nothing pokes through.

use super::math::Trs;
use super::{Figure, Hang};
use relay_mesh::math::{add, dot, lerp, mul, sub, unit, V3};
use relay_mesh::Mesh;
use std::collections::HashMap;

/// What clothes are cut from: a skin and what holds each of its points.
pub struct Under<'a> {
    pub mesh: &'a Mesh,
    pub skin: &'a [Hang],
}

/// The bones a name means, with how much of their length: `upperarm` is both upper arms, `spine`
/// the whole back, `thigh_l:0.4` the first 0.4 of one thigh. `spine_*` is `spine`.
pub fn bones(f: &Figure, names: &[String]) -> Result<Vec<Option<f32>>, String> {
    let mut out = vec![None; f.joints.len()];
    for n in names {
        let (name, part) = match n.split_once(':') {
            Some((a, b)) => (a, b.parse::<f32>().ok().filter(|x| (0. ..=1.).contains(x)).ok_or_else(|| format!("{n:?}: after the : goes how much of the bone, 0 to 1"))?),
            None => (n.as_str(), f32::INFINITY),
        };
        let name = name.trim_end_matches('*').trim_end_matches(['_', '.', '-']);
        let mut hit = false;
        for (j, o) in f.joints.iter().zip(&mut out) {
            if j.name == name || j.name.strip_prefix(name).is_some_and(|r| r.starts_with(['_', '.', '-'])) {
                (*o, hit) = (Some(part), true);
            }
        }
        if !hit {
            let all: Vec<&str> = f.joints.iter().flat_map(|j| [j.name.as_str(), j.name.split(['_', '.']).next().unwrap_or("")]).collect();
            return Err(format!("no bone named {name}{}", crate::nearest(name, &all).map(|n| format!("; did you mean {n}?")).unwrap_or_default()));
        }
    }
    Ok(out)
}

/// [`bones`], and what is worn on a whole hand is on its fingers too: "hand:1" ends where they start.
pub fn clothed(f: &Figure, names: &[String]) -> Result<Vec<Option<f32>>, String> {
    let mut on = bones(f, names)?;
    let hand = |j: usize, on: &[Option<f32>]| on[j].is_some_and(f32::is_infinite) && matches!(super::moved::plain(&f.joints[j].name).as_str(), "hand_l" | "hand_r");
    for j in 0..on.len() {
        if on[j].is_none() && std::iter::successors(f.joints[j].parent, |p| f.joints[*p].parent).any(|p| hand(p, &on)) { on[j] = Some(f32::INFINITY) }
    }
    Ok(on)
}

/// How far inside the cut each point is: the hem is where it is 0, and well inside from 0.25.
pub fn inside(f: &Figure, g: &[Trs], u: &Under, on: &[Option<f32>]) -> Vec<f32> {
    let ends: Vec<Option<V3>> = (0..f.joints.len()).map(|j| (0..f.joints.len()).filter(|&k| f.joints[k].parent == Some(j)).map(|k| g[k].t).max_by(|a, b| relay_mesh::math::len(sub(*a, g[j].t)).total_cmp(&relay_mesh::math::len(sub(*b, g[j].t))))).collect();
    u.mesh.positions.iter().zip(u.skin).map(|(p, h)| {
        h.iter().filter(|(_, w)| *w > 0.).filter_map(|(j, w)| {
            let j = *j as usize;
            let part = on[j]?;
            if part.is_infinite() {
                return Some(*w);
            }
            let way = sub(ends[j]?, g[j].t);
            let long = dot(way, way).sqrt().max(1e-4);
            let along = dot(sub(*p, g[j].t), way) / long;
            // Straight well past the hem, so it is cut straight whatever the size of the triangles.
            Some(w * (0.5 + (part * long - along) / 0.04).clamp(-2., 3.))
        }).sum::<f32>() - 0.5
    }).collect()
}

/// A garment before its hems are turned in: where it lies, the skin under each point and the way out
/// there, and which of the skin's points it came from (a share of the way from one to another).
#[derive(Clone, Default)]
pub struct Sheet {
    pub pos: Vec<V3>,
    pub at: Vec<V3>,
    pub up: Vec<V3>,
    pub tris: Vec<[u32; 3]>,
    pub of: Vec<(u32, u32, f32)>,
}

/// Clothes that stand off the skin by more than this are padded.
const PADDED: f32 = 0.014;

/// The skin where `s` is above 0, cut along that line, `out` metres off and evened out `soft`
/// times, with its hems turned in to the skin.
pub fn cut(u: &Under, s: &[f32], out: f32, soft: u32) -> Mesh {
    let l = sheet(u, s, out, soft);
    let hems = hems(&l.tris);
    hemmed(&l, &hems, out)
}

/// The edges one triangle has, as that triangle goes along them.
pub(super) fn hems(tris: &[[u32; 3]]) -> Vec<(u32, u32)> {
    let mut edges: HashMap<(u32, u32), i32> = HashMap::new();
    for t in tris {
        for k in 0..3 {
            let (a, b) = (t[k], t[(k + 1) % 3]);
            *edges.entry((a.min(b), a.max(b))).or_default() += 1;
        }
    }
    let mut hems: Vec<(u32, u32)> = tris.iter().flat_map(|t| (0..3).map(|k| (t[k], t[(k + 1) % 3]))).filter(|(a, b)| edges[&(*a.min(b), *a.max(b))] == 1).collect();
    hems.sort_unstable();
    hems
}

/// A sheet with its hems turned in.
pub fn hemmed(l: &Sheet, hems: &[(u32, u32)], out: f32) -> Mesh {
    let (mut pos, mut tris) = (l.pos.clone(), l.tris.clone());
    let mut turned: HashMap<u32, u32> = HashMap::new();
    for &(a, b) in hems {
        let [c, d] = [a, b].map(|v| *turned.entry(v).or_insert_with(|| { pos.push(add(l.at[v as usize], mul(l.up[v as usize], out * 0.1))); pos.len() as u32 - 1 }));
        tris.extend([[b, a, c], [b, c, d]]);
    }
    Mesh::from_triangles(pos, &tris)
}

/// The same with its creases ([`super::crease`]): the light one, the fine one with its normals, and which pulls lie beside it.
pub fn creased(u: &Under, s: &[f32], out: f32, soft: u32, f: &Figure, ask: &super::crease::Ask) -> (Mesh, Mesh, Vec<usize>) {
    let made = super::crease::creased(&sheet(u, s, out, soft), f, u, ask);
    let light = hemmed(&made.light, &hems(&made.light.tris), out);
    let n = made.fine.tris.len();
    let mut fine = hemmed(&made.fine, &hems(&made.fine.tris), out);
    // Smooth over the sheet; a hem's turned side by itself.
    let round = super::smooth_normals(&Mesh::from_triangles(made.fine.pos.clone(), &made.fine.tris));
    let normal = (0..fine.corners()).map(|c| if c / 3 < n { round[fine.corner_verts[c] as usize] } else { fine.face_normal(c / 3) }).collect();
    fine.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(std::sync::Arc::new(normal)));
    (light, fine, made.beside.clone())
}

fn sheet(u: &Under, s: &[f32], out: f32, soft: u32) -> Sheet {
    let normal = super::smooth_normals(u.mesh);
    // Each point is one of the skin's, or on an edge the hem crosses.
    let mut made: HashMap<(u32, u32), u32> = HashMap::new();
    let (mut at, mut up) = (Vec::<V3>::new(), Vec::<V3>::new());
    let mut of: Vec<(u32, u32, f32)> = Vec::new();
    let mut tris: Vec<[u32; 3]> = Vec::new();
    for t in u.mesh.tris() {
        let mut point = |a: u32, b: u32| -> u32 {
            let k = (a.min(b), a.max(b));
            *made.entry(k).or_insert_with(|| {
                let (a, b) = (k.0 as usize, k.1 as usize);
                let x = if a == b { 0. } else { (s[a] / (s[a] - s[b])).clamp(0.02, 0.98) };
                at.push(lerp(u.mesh.positions[a], u.mesh.positions[b], x));
                up.push(unit(lerp(normal[a], normal[b], x)));
                of.push((k.0, k.1, x));
                at.len() as u32 - 1
            })
        };
        let mut poly: Vec<u32> = Vec::with_capacity(4);
        for k in 0..3 {
            let (a, b) = (t[k], t[(k + 1) % 3]);
            if s[a as usize] > 0. {
                poly.push(point(a, a));
            }
            if (s[a as usize] > 0.) != (s[b as usize] > 0.) {
                poly.push(point(a, b));
            }
        }
        (2..poly.len()).for_each(|k| tris.push([poly[0], poly[k - 1], poly[k]]));
    }
    // An edge one triangle has is a hem's.
    let mut edges: HashMap<(u32, u32), i32> = HashMap::new();
    for t in &tris {
        for k in 0..3 {
            let (a, b) = (t[k], t[(k + 1) % 3]);
            *edges.entry((a.min(b), a.max(b))).or_default() += 1;
        }
    }
    let mut hems: Vec<(u32, u32)> = tris.iter().flat_map(|t| (0..3).map(|k| (t[k], t[(k + 1) % 3]))).filter(|(a, b)| edges[&(*a.min(b), *a.max(b))] == 1).collect();
    hems.sort_unstable();
    let mut near: Vec<Vec<u32>> = vec![Vec::new(); at.len()];
    edges.keys().for_each(|(a, b)| { near[*a as usize].push(*b); near[*b as usize].push(*a); });
    // Hems are evened along themselves, or they would draw up.
    let mut rim: Vec<Vec<u32>> = vec![Vec::new(); at.len()];
    hems.iter().for_each(|(a, b)| { rim[*a as usize].push(*b); rim[*b as usize].push(*a); });
    near.iter_mut().zip(rim).for_each(|(n, r)| { if !r.is_empty() { *n = r } n.sort_unstable(); });
    let mut pos: Vec<V3> = at.iter().zip(&up).map(|(p, n)| add(*p, mul(*n, out))).collect();
    // What is thick goes straight over what is hollow under it: a padded suit is as smooth as it is thick.
    let step = tris.iter().map(|t| { let d = sub(at[t[0] as usize], at[t[1] as usize]); dot(d, d).sqrt() }).sum::<f32>() / tris.len().max(1) as f32;
    let soft = if out > PADDED { soft + ((2.2 * out / step.max(1e-4)).powi(2) as u32).min(240) * soft.min(4) / 2 } else { soft };
    for _ in 0..soft {
        let even: Vec<V3> = pos.iter().zip(&near).map(|(p, n)| if n.is_empty() { *p } else { lerp(*p, mul(n.iter().fold([0.; 3], |s, i| add(s, pos[*i as usize])), 1. / n.len() as f32), 0.5) }).collect();
        // Never nearer the skin than most of the way out.
        pos = even.iter().zip(&at).zip(&up).map(|((q, p), n)| { let d = dot(sub(*q, *p), *n); if d < out * 0.7 { add(*q, mul(*n, out * 0.7 - d)) } else { *q } }).collect();
    }
    Sheet { pos, at, up, tris, of }
}
