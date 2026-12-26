//! What a garment or a plate covers for good: faces nobody will see again, which are left out.

use super::make::{closed, free};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{cross, dot, len, mul, sub, V3};
use relay_mesh::Mesh;

/// How far off a point what is straight over it may be.
const DEEP: f32 = 0.05;
const RIM: f32 = 0.03;
/// How far out of a garment what is worn under it is looked for.
const OUT: f32 = 0.08;
const BESIDE: f32 = 0.012;
/// Skin that stands out of a garment by less than this on a grown body, well in from its edges, came out of it as it fell: in an armpit, or where a body is of few faces.
pub const CAME: f32 = 0.008;
/// From so far in from its outer side, past its own thickness: this share of what may have come out.
const IN: f32 = 0.5;
/// Under the edge of a plate that stands off the body one sees in further, the higher it stands: this many times as far.
const SEEN: f32 = 1.8;
/// Of 26 ways out of it so many may be free: down a wide sleeve, up a coat's skirt.
const PEEK: usize = 3;

/// A mesh with which way it faces at each point, and the faces round each: the same for each that covers it.
pub struct Faced<'a> { m: &'a Mesh, normal: Vec<V3>, from: Vec<u32>, faces: Vec<u32> }

impl<'a> Faced<'a> {
    pub fn new(m: &'a Mesh) -> Faced<'a> {
        let mut from = vec![0u32; m.vertices() + 1];
        (0..m.faces()).for_each(|t| m.face_verts(t).iter().for_each(|v| from[*v as usize + 1] += 1));
        for v in 0..m.vertices() { from[v + 1] += from[v] }
        let mut next = from.clone();
        let mut faces = vec![0u32; from[m.vertices()] as usize];
        (0..m.faces()).for_each(|t| m.face_verts(t).iter().for_each(|v| { let n = &mut next[*v as usize]; faces[*n as usize] = t as u32; *n += 1 }));
        Faced { m, normal: super::smooth_normals(m), from, faces }
    }

    pub fn pair(f: &'a Mesh, m: &'a Mesh) -> [Faced<'a>; 2] { [Faced::new(f), Faced::new(m)] }

    fn round(&self, v: usize) -> &[u32] { &self.faces[self.from[v] as usize..self.from[v + 1] as usize] }
}

/// The faces of `m` that came out through the outer side of a garment they are worn under, well in from its edges.
pub fn out(m: &Mesh, outer: &Bvh, edges: &[V3], of: &(dyn Fn(usize) -> bool + Sync)) -> Vec<usize> {
    let rim = Bvh::new(edges.iter().map(|p| [*p; 3]).collect());
    let normal = super::smooth_normals(m);
    // What is further off and looks back at it is a sleeve beside a vest's side, held off from it, and came through nothing.
    let past = |p: V3, n: V3| outer.nearest(p, OUT).is_some_and(|(d, q, t)| {
        let [a, b, c] = outer.triangles()[t as usize];
        let up = cross(sub(b, a), sub(c, a));
        d > 0.0002 && dot(sub(p, q), up) > 0. && (d < BESIDE || dot(n, up) > 0.) && rim.nearest(q, RIM).is_none()
    });
    let mut asked = vec![false; m.vertices()];
    (0..m.faces()).filter(|t| of(*t)).for_each(|t| m.face_verts(t).iter().for_each(|v| asked[*v as usize] = true));
    let came: Vec<bool> = m.positions.par_iter().zip(&normal).zip(&asked).with_min_len(512).map(|((p, n), a)| *a && past(*p, *n)).collect();
    (0..m.faces()).filter(|t| of(*t) && m.face_verts(*t).iter().any(|v| came[*v as usize])).collect()
}

/// The faces a garment covers for good: straight out from each of their points, and from those
/// round them, there is cloth near, well in from its edges. `side` gives none for faces that
/// are not under it, `came` how far one may have come out of it, and which way out is from them: 1 the way they face, -1 behind the inner side of another garment.
pub fn under(on: &Faced, cloth: &Bvh, edges: &[V3], came: &(dyn Fn(usize) -> f32 + Sync), side: &(dyn Fn(usize) -> Option<f32> + Sync)) -> Vec<usize> {
    let m = on.m;
    let rim = Bvh::new(edges.iter().map(|p| [*p; 3]).collect());
    // From farther off than a tenth more than its own half width no cloth is all round a point: of the ways `closed` looks,
    // 25 of 26 lie in no cone narrower than 75 degrees to a side, and it is seen under 66.
    let (lo, hi) = cloth.bounds();
    let (middle, wide) = (mul(relay_mesh::math::add(lo, hi), 0.5), len(sub(hi, lo)) * 0.55 + 0.002);
    let near = |p: V3| (0..3).all(|k| p[k] > lo[k] - DEEP - 0.002 && p[k] < hi[k] + DEEP + 0.002) || len(sub(p, middle)) < wide;
    let hits: Vec<u32> = m.positions.par_iter().enumerate().with_min_len(2048).filter(|(_, p)| near(**p)).filter_map(|(v, p)| {
        let s = on.round(v).iter().filter_map(|t| side(*t as usize)).reduce(f32::max)?;
        let n = on.normal[v];
        let out = mul(n, s);
        let came = on.round(v).first().map_or(0., |t| came(*t as usize));
        // What came out through its outer side by no more than `came` is asked from inside: it is under it as much as what lies round it. A skin
        // thinned to few faces cuts the corner of an armpit by half of one, and the cloth fell on it as it was before.
        let wide = || { let r = on.round(v); r.iter().map(|t| { let [a, b, c] = [0, 1, 2].map(|k| m.positions[m.face_verts(*t as usize)[k] as usize]); (len(sub(a, b)) + len(sub(b, c)) + len(sub(c, a))) / 3. }).sum::<f32>() / r.len().max(1) as f32 };
        let back = if came > 0. { cloth.nearest(*p, came.max((wide() * 0.5).min(came * 2.5))) } else { None }.and_then(|(_, q, t)| {
            let [a, b, c] = cloth.triangles()[t as usize];
            let up = relay_mesh::math::unit(cross(sub(b, a), sub(c, a)));
            (dot(up, out) > 0. && dot(sub(*p, q), up) > 0.).then(|| sub(q, mul(up, came * IN)))
        });
        let from = back.unwrap_or(*p);
        let p = &from;
        let straight = cloth.ray(sub(*p, mul(out, 0.001)), out, DEEP).is_some_and(|h| rim.nearest(*p, h.t * SEEN).is_none());
        // Down a collar that stands off the neck one sees the shoulder, with the shirt straight over it.
        let gone = rim.nearest(*p, RIM).is_none() && if straight { free(cloth, *p, out, 1.).nth(PEEK).is_none() } else { closed(cloth, *p, out, 1.) };
        gone.then_some(v as u32)
    }).collect();
    if hits.is_empty() { return Vec::new() }
    let mut hit = vec![false; m.vertices()];
    hits.iter().for_each(|v| hit[*v as usize] = true);
    // Between an arm and the side of the chest, both in one shirt, some ways end on what is covered itself: those are no way out either.
    // Without this a scrap of an armpit stays in there by itself, with all round it gone.
    let held = Bvh::new(m.tris().filter(|t| t.iter().all(|v| hit[*v as usize])).map(|t| t.map(|v| m.positions[v as usize])).collect());
    let more: Vec<u32> = m.positions.par_iter().enumerate().with_min_len(2048).filter(|(v, p)| !hit[*v] && near(**p)).filter_map(|(v, p)| {
        let s = on.round(v).iter().filter_map(|t| side(*t as usize)).reduce(f32::max)?;
        let out = mul(on.normal[v], s);
        if rim.nearest(*p, RIM).is_some() { return None }
        let own: Vec<usize> = free(&held, *p, out, 1.).collect();
        (own.len() < 26 && free(cloth, *p, out, 1.).filter(|i| own.contains(i)).nth(1).is_none()).then_some(v as u32)
    }).collect();
    more.iter().for_each(|v| hit[*v as usize] = true);
    let hits: Vec<u32> = hits.into_iter().chain(more).collect();
    // One ring of points in from where it ends.
    let mut well = vec![false; m.vertices()];
    hits.iter().for_each(|v| well[*v as usize] = on.round(*v as usize).iter().all(|t| m.face_verts(*t as usize).iter().all(|v| hit[*v as usize])));
    hits.iter().filter(|v| well[**v as usize]).flat_map(|v| on.round(*v as usize).iter().map(|t| *t as usize).filter(|t| { let f = m.face_verts(*t); f[0] == *v && f.iter().all(|v| well[*v as usize]) })).collect()
}

/// How far in from the edge of a plate what lies under it goes wholly with that, and how far past the edge not at all, metres.
const HELD: [f32; 2] = [0.02, 0.035];
/// The same for one on the trunk, beside which an arm goes up: over a hand's width, or what lies between is drawn out.
const WIDE: [f32; 2] = [0.055, 0.035];

/// So far in from the edge of one on the trunk, metres, it is left out. In a sleeve of plate one can look up from the hand.
const GONE: f32 = 0.055;

/// A plate as what it is strapped over knows it: its bone, how many garments were on before it, its outer side and its rim.
pub struct Strap { bone: u16, after: usize, outer: Bvh, rim: Bvh }

impl Strap {
    pub fn new(bone: u16, after: usize, outer: &[[V3; 3]], rim: &[V3]) -> Strap { Strap { bone, after, outer: Bvh::new(outer.to_vec()), rim: Bvh::new(rim.iter().map(|p| [*p; 3]).collect()) } }
}

/// Weights for what lies under plates strapped over it, and which of it nobody sees again: so far in no swing uncovers it, and there it could only come
/// out through the plate. `of`: by point, how many garments a plate must have been put on after to lie over it.
pub fn strapped(at: &[V3], of: &(dyn Fn(usize) -> Option<usize> + Sync), skin: &mut [super::Hang], f: &super::Figure, k: f32, plates: &[Strap]) -> Vec<bool> {
    if plates.is_empty() { return vec![false; at.len()] }
    // One of the right leg holds nothing of the left one, however near that stands.
    let sides: Vec<i32> = f.joints.iter().map(|j| { let n = super::moved::plain(&j.name); if n.contains("_l_") || n.ends_with("_l") { 1 } else if n.contains("_r_") || n.ends_with("_r") { -1 } else { 0 } }).collect();
    // Nor does the chest hold what is an arm's: in an armpit the two lie side by side, and an arm goes up.
    let on = |name: &str| -> Vec<bool> { (0..f.joints.len()).map(|j| std::iter::successors(Some(j), |j| f.joints[*j].parent).any(|j| f.joints[j].name.starts_with(name))).collect() };
    let (arm, leg) = (on("upperarm"), on("thigh"));
    skin.par_iter_mut().enumerate().with_min_len(512).map(|(v, h)| {
        let Some(own) = of(v) else { return false };
        let p = at[v];
        let armed: f32 = h.iter().filter(|w| arm[w.0 as usize]).map(|w| w.1).sum();
        let mut gone = false;
        let on: Vec<(f32, u16, f32)> = plates.iter().filter(|s| s.after >= own && sides[s.bone as usize] * sides[h[0].0 as usize] >= 0).filter_map(|s| {
            let (d, q, t) = s.outer.nearest(p, DEEP * k)?;
            let [a, b, c] = s.outer.triangles()[t as usize];
            let far = s.rim.nearest(p, 0.2 * k).map_or(0.2 * k, |r| r.0);
            // Under it, or past its edge.
            let beside = s.rim.nearest(q, 0.004 * k).is_some();
            if !beside && dot(sub(q, p), cross(sub(b, a), sub(c, a))) <= 0. { return None }
            let held = if arm[s.bone as usize] || leg[s.bone as usize] { HELD } else { WIDE };
            let x = ((if beside { -far } else { far } / k + held[1]) / (held[0] + held[1])).clamp(0., 1.);
            gone |= !beside && armed < 0.1 && !arm[s.bone as usize] && !leg[s.bone as usize] && far > GONE * k && d < DEEP * k * 0.7;
            // It lets go by degrees of what lies deeper.
            let x = x * ((DEEP * k - d) / (DEEP * k * 0.4)).clamp(0., 1.) * if arm[s.bone as usize] { 1. } else { (1. - 2.5 * armed).max(0.) };
            (x > 0.).then_some((x * x * (3. - 2. * x), s.bone, d))
        }).collect();
        // Where two lie over one another it goes with the one that lies on it.
        let low = on.iter().map(|x| x.2).fold(f32::MAX, f32::min).max(0.001 * k);
        let on: Vec<(f32, u16)> = on.into_iter().map(|(x, j, d)| (x * (low / d.max(low)).powi(3), j)).collect();
        let most = on.iter().map(|x| x.0).fold(0., f32::max);
        if most <= 0. { return gone }
        let sum: f32 = on.iter().map(|x| x.0).sum();
        let mut w: Vec<(u16, f32)> = h.iter().filter(|w| w.1 > 0.).map(|w| (w.0, w.1 * (1. - most))).collect();
        for (x, j) in on { let x = most * x / sum; match w.iter_mut().find(|w| w.0 == j) { Some(w) => w.1 += x, None => w.push((j, x)) } }
        *h = super::hang_on(w, 4);
        gone
    }).collect()
}
