//! The inner side of cloth with a thickness. It hangs on the same bones as the outer one, a millimetre behind it; where cloth swings
//! hard it is turned further than its bones say and the lining comes out over it. A game does not draw a face from behind,
//! so there nothing of that shows, if the material has one side; pictures made here leave out what a game would.

use super::Figure;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;

/// How far out a lining comes at most, metres.
const FAR: f32 = 0.008;

/// Whether all the cloth there is of a material has a lining: then one side of it is enough.
pub fn lined(f: &Figure, mat: &str) -> bool {
    let (Some(worn), Some(mats)) = (f.mesh.u32s("worn"), f.mesh.u32s("mat")) else { return false };
    let Some(k) = f.mats.iter().position(|m| m == mat) else { return false };
    let mut of = std::collections::BTreeMap::new();
    worn.iter().zip(mats).filter(|(w, m)| **w > 0 && **m as usize == k).for_each(|(w, _)| *of.entry(w / 2).or_insert(false) |= w % 2 == 1);
    !of.is_empty() && of.values().all(|x| *x)
}

/// The faces of a lining that are outside of their own garment where a pose has them.
pub fn out(f: &Figure, at: &[V3]) -> Vec<usize> {
    let Some(worn) = f.mesh.u32s("worn").filter(|w| w.iter().any(|w| w % 2 == 1)) else { return Vec::new() };
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let way = |t: &[V3; 3]| unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
    let place = |t: usize| tris[t].map(|v| at[v as usize]);
    let mut all: Vec<usize> = (1..=worn.iter().max().map_or(0, |w| w / 2)).flat_map(|g| {
        let own: Vec<[V3; 3]> = (0..tris.len()).filter(|t| worn[*t] == g * 2).map(place).collect();
        if own.is_empty() { return Vec::new() }
        let tree = Bvh::new(own);
        (0..tris.len()).into_par_iter().with_min_len(512).filter(|t| worn[*t] == g * 2 + 1).filter(|t| {
            let p = place(*t);
            let (n, mid) = (way(&p), mul(add(add(p[0], p[1]), p[2]), 1. / 3.));
            if len(n) < 0.5 { return false }
            // Its own outer side in front of a face that looks inward: it is on the wrong side of that.
            std::iter::once(mid).chain(p.iter().map(|q| add(mul(mid, 0.1), mul(*q, 0.9)))).any(|q| tree.ray(q, n, FAR).is_some_and(|h| dot(way(&tree.triangles()[h.tri as usize]), n) < 0.))
        }).collect()
    }).collect();
    all.sort_unstable();
    all
}

/// A figure as a clip has it, without what a game would not draw of it: those faces are drawn together to nothing, so it has as
/// many of them at every moment.
pub fn posed(f: &Figure, pose: &[super::Trs], amounts: &[f32]) -> Mesh {
    let m = f.posed_mesh(pose, amounts);
    let gone = out(f, &m.positions);
    if gone.is_empty() { return m }
    let mut verts = m.corner_verts.to_vec();
    for t in gone { verts[t * 3 + 1] = verts[t * 3]; verts[t * 3 + 2] = verts[t * 3] }
    Mesh { corner_verts: std::sync::Arc::new(verts), ..m }
}

/// So far below a plate's outer side its inner one is laid where it came through that, and so far out it is looked for, metres.
const UNDER: f32 = 0.0004;
const THROUGH: f32 = 0.006;

/// Which side of something stiff each face is, a plate, a shoe or a glove: 1 its outer one, 2 its inner one, 0 of nothing such. `shod`: which parts are shoes and gloves.
fn sides(m: &Mesh, shod: &std::ops::Range<u32>) -> Vec<u8> {
    let (plate, worn, part) = (m.u32s("plate"), m.u32s("worn"), m.u32s("part"));
    (0..m.faces()).map(|t| match (plate.map_or(0, |p| p[t]), worn.map_or(0, |w| w[t])) {
        (u32::MAX, _) => 2,
        (0, w) if w > 0 && part.is_some_and(|p| shod.contains(&p[t])) => 1 + (w % 2) as u8,
        (0, _) => 0,
        _ => 1,
    }).collect()
}

/// The inner side of what is stiff on a figure, face by face: where each comes out through the outer side of its own piece, and how far. `every`: at so
/// many places along a face's edge, 1 its middle alone.
fn through(m: &Mesh, side: &[u8], k: f32, every: impl Fn(&[V3; 3]) -> usize + Sync) -> Vec<(usize, f32)> {
    let Some(part) = m.u32s("part") else { return Vec::new() };
    let tris: Vec<(usize, [u32; 3])> = m.tris().enumerate().filter(|(t, _)| side[*t] > 0).collect();
    // What hangs together by its places: each lame is a piece, and lies over the next one as it may.
    let mut ids = std::collections::HashMap::new();
    let mut up: Vec<u32> = Vec::new();
    fn root(up: &mut [u32], mut a: u32) -> u32 { while up[a as usize] != a { up[a as usize] = up[up[a as usize] as usize]; a = up[a as usize] } a }
    let mut one = Vec::with_capacity(tris.len());
    for (t, v) in &tris {
        let [a, b, c] = v.map(|v| *ids.entry((part[*t], m.positions[v as usize].map(|x| (x + 0.).to_bits()))).or_insert_with(|| { up.push(up.len() as u32); up.len() as u32 - 1 }));
        for x in [b, c] { let (a, x) = (root(&mut up, a), root(&mut up, x)); up[a.max(x) as usize] = a.min(x) }
        one.push(a);
    }
    let piece: Vec<u32> = one.into_iter().map(|a| root(&mut up, a)).collect();
    let place = |v: &[u32; 3]| v.map(|v| m.positions[v as usize]);
    let mut outer: std::collections::BTreeMap<u32, Vec<[V3; 3]>> = Default::default();
    tris.iter().zip(&piece).filter(|x| side[x.0.0] == 1).for_each(|((_, v), p)| outer.entry(*p).or_default().push(place(v)));
    let outer: std::collections::BTreeMap<u32, Bvh> = outer.into_iter().map(|(p, t)| (p, Bvh::new(t))).collect();
    let way = |t: &[V3; 3]| unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
    tris.par_iter().zip(&piece).filter(|x| side[x.0.0] == 2).filter_map(|((t, v), p)| {
        let (tree, q) = (outer.get(p)?, place(v));
        let n = way(&q);
        if len(n) < 0.5 { return None }
        let e = every(&q);
        let mut most = 0f32;
        for i in 0..e { for j in 0..e - i {
            let (a, b) = ((i as f32 + 1. / 3.) / e as f32, (j as f32 + 1. / 3.) / e as f32);
            let c = add(mul(q[0], 1. - a - b), add(mul(q[1], a), mul(q[2], b)));
            if let Some(h) = tree.ray(c, n, THROUGH * k).filter(|h| dot(way(&tree.triangles()[h.tri as usize]), n) < -0.5) { most = most.max(h.t) }
        } }
        (most > 0.).then_some((*t, most))
    }).collect()
}

/// Lays the inner side of plates, shoes and gloves back under their outer one where thinning drew the two through each other: a plate is two millimetres thick, and
/// a triangle less moves either side by as much. The outer side stays, and so does every point the two share. `whole`: as it was before,
/// where a bead that rolls back over its own plate looks at that too; `was`: which of its points each is. `poses`: where those are as it moves,
/// for a shoe bends, and its two sides not quite alike.
pub fn under(m: &mut Mesh, whole: &Mesh, was: &[u32], shod: std::ops::Range<u32>, poses: &[Vec<V3>], k: f32) {
    let side = sides(m, &shod);
    if !side.contains(&2) { return }
    let tris: Vec<[u32; 3]> = m.tris().collect();
    let old: Vec<[u32; 3]> = whole.tris().collect();
    let curled: std::collections::HashSet<u32> = through(whole, &sides(whole, &shod), k, |_| 1).into_iter().flat_map(|(t, _)| old[t]).collect();
    let key = |p: V3| p.map(|x| (x + 0.).to_bits());
    let fixed: std::collections::HashSet<[u32; 3]> = tris.iter().zip(&side).filter(|(_, s)| **s != 2).flat_map(|(v, _)| v.map(|v| key(m.positions[v as usize]))).collect();
    let still: Vec<bool> = (0..m.vertices()).map(|v| curled.contains(&was[v]) || fixed.contains(&key(m.positions[v]))).collect();
    let fine = |q: &[V3; 3]| ((0..3).map(|i| len(sub(q[i], q[(i + 1) % 3]))).fold(0., f32::max) / (0.008 * k)).ceil().clamp(2., 12.) as usize;
    for _ in 0..8 {
        let out = through(m, &side, k, fine);
        // Points of one place go as one, by what the worst of its faces asks.
        let mut goes: std::collections::HashMap<[u32; 3], (f32, V3)> = Default::default();
        for (t, far) in out {
            let q = tris[t].map(|v| m.positions[v as usize]);
            let n = unit(cross(sub(q[1], q[0]), sub(q[2], q[0])));
            for v in tris[t].into_iter().filter(|v| !still[*v as usize]) {
                let g = goes.entry(key(m.positions[v as usize])).or_insert((0., [0.; 3]));
                *g = (g.0.max(far + UNDER * k), add(g.1, n));
            }
        }
        if goes.is_empty() { break }
        let at = (0..m.vertices()).map(|v| { let p = m.positions[v]; if still[v] { return p } goes.get(&key(p)).map_or(p, |(far, n)| add(p, mul(unit(*n), *far))) }).collect();
        m.positions = std::sync::Arc::new(at);
    }
    // A plate is stiff: what bends is a shoe or a glove. As deep as each place of its inner side has to be in the worst of those poses.
    let soft: Vec<u8> = side.iter().zip(m.u32s("part").unwrap_or_default()).map(|(s, p)| if shod.contains(p) { *s } else { 0 }).collect();
    if poses.is_empty() || !soft.contains(&2) { return }
    let at = m.positions.clone();
    let inner: Vec<[u32; 3]> = tris.iter().zip(&soft).filter(|(_, s)| **s == 2).map(|(t, _)| *t).collect();
    let mut deep: std::collections::HashMap<[u32; 3], f32> = Default::default();
    let ways = |p: &[V3]| -> std::collections::HashMap<[u32; 3], V3> {
        let mut all: std::collections::HashMap<[u32; 3], V3> = Default::default();
        for t in &inner {
            let q = t.map(|v| p[v as usize]);
            let n = cross(sub(q[1], q[0]), sub(q[2], q[0]));
            t.iter().for_each(|v| { let w = all.entry(key(at[*v as usize])).or_insert([0.; 3]); *w = add(*w, n) });
        }
        all.into_iter().map(|(p, n)| (p, unit(n))).collect()
    };
    let moved = |p: &[V3], ways: &std::collections::HashMap<[u32; 3], V3>, deep: &std::collections::HashMap<[u32; 3], f32>| -> Vec<V3> {
        p.iter().enumerate().map(|(v, q)| { let k = key(at[v]); match (still[v], deep.get(&k), ways.get(&k)) { (false, Some(d), Some(w)) => add(*q, mul(*w, *d)), _ => *q } }).collect()
    };
    let posed: Vec<(Vec<V3>, _)> = poses.iter().map(|p| { let q: Vec<V3> = was.iter().map(|w| p[*w as usize]).collect(); let w = ways(&q); (q, w) }).collect();
    for _ in 0..4 {
        let mut more: std::collections::HashMap<[u32; 3], f32> = Default::default();
        for (q, w) in &posed {
            let there = Mesh { positions: std::sync::Arc::new(moved(q, w, &deep)), ..m.clone() };
            for (t, far) in through(&there, &soft, k, fine) { for v in tris[t].iter().filter(|v| !still[**v as usize]) { let m = more.entry(key(at[*v as usize])).or_insert(0.); *m = m.max(far + UNDER * k) } }
        }
        if more.is_empty() { break }
        for (p, d) in more { let x = deep.entry(p).or_insert(0.); *x = (*x + d).min(THROUGH * k) }
    }
    if !deep.is_empty() { m.positions = std::sync::Arc::new(moved(&at, &ways(&at), &deep)) }
}
