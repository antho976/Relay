//! Where a head's skin and its body's meet. Each has its own material and mostly its own net, and nothing else is so near the
//! face: a rim that is not on the other shows as a slit, and one drawn in under the skin as a pit with long flaps round it.

use super::Figure;
use relay_mesh::math::{add, cross, len, mul, sub, V3};
use std::collections::BTreeMap;

/// How the two meet.
#[derive(Debug, Clone, Default)]
pub struct Seam {
    /// How long it is all round, in metres.
    pub long: f32,
    /// The widest slit between a point of the head's rim and the body's, and where.
    pub apart: (f32, V3),
    /// The longest edge that hangs on it, on either side, and where.
    pub drawn: (f32, V3),
    /// How long an edge of the two is that has its share of their skin.
    pub usual: f32,
}

/// The seam between the faces of two materials; none where they never meet.
pub fn seam(f: &Figure, head: &str, body: &str) -> Option<Seam> {
    let (h, b) = (f.mats.iter().position(|m| m == head)? as u32, f.mats.iter().position(|m| m == body)? as u32);
    let of = f.mesh.u32s("mat")?;
    // Points at one place are one: a net from a file has them twice where its picture is cut.
    let mut at: BTreeMap<[i32; 3], u32> = BTreeMap::new();
    let one: Vec<u32> = f.mesh.positions.iter().map(|p| { let n = at.len() as u32; *at.entry(p.map(|x| (x * 1e5).round() as i32)).or_insert(n) }).collect();
    let mut place = vec![[0f32; 3]; at.len()];
    one.iter().zip(f.mesh.positions.iter()).for_each(|(i, p)| place[*i as usize] = *p);
    let mut edges: BTreeMap<(u32, u32), Vec<u32>> = BTreeMap::new();
    let (mut skin, mut faces) = (0., 0.);
    for (t, v) in f.mesh.tris().enumerate() {
        let v = v.map(|v| one[v as usize]);
        if v[0] == v[1] || v[1] == v[2] || v[2] == v[0] { continue }
        let p = v.map(|v| place[v as usize]);
        if of[t] == h || of[t] == b { (skin, faces) = (skin + 0.5 * len(cross(sub(p[1], p[0]), sub(p[2], p[0]))), faces + 1.) }
        for k in 0..3 { let (a, b) = (v[k], v[(k + 1) % 3]); edges.entry((a.min(b), a.max(b))).or_default().push(of[t]) }
    }
    let span = |e: &(u32, u32)| len(sub(place[e.0 as usize], place[e.1 as usize]));
    let mut s = Seam { usual: (skin / 0.433f32 / f32::max(faces, 1.)).sqrt(), ..Seam::default() };
    let mut on = vec![false; place.len()];
    for (e, _) in edges.iter().filter(|(_, t)| t.contains(&h) && t.contains(&b)) {
        s.long += span(e);
        (on[e.0 as usize], on[e.1 as usize]) = (true, true);
    }
    for e in edges.iter().filter(|(e, t)| on[e.0 as usize] != on[e.1 as usize] && t.iter().all(|x| *x == h || *x == b)).map(|x| x.0) {
        let l = span(e);
        if l > s.drawn.0 { s.drawn = (l, mul(add(place[e.0 as usize], place[e.1 as usize]), 0.5)) }
    }
    // Open edges of the two that lie along each other, and not on each other.
    let open = |m: u32| -> Vec<[V3; 2]> { edges.iter().filter(|(_, t)| t.len() == 1 && t[0] == m).map(|(e, _)| [place[e.0 as usize], place[e.1 as usize]]).collect() };
    let (a, b) = (open(h), open(b));
    let near = 0.006 * f.mesh.positions.iter().map(|p| p[2]).fold(0., f32::max) / 1.8;
    for p in a.iter().flatten() {
        let d = b.iter().map(|[x, y]| super::check::to_segment(*p, *x, *y).0).fold(f32::MAX, f32::min);
        if d < near && d > s.apart.0 { s.apart = (d, *p) }
    }
    (s.long > 0. || s.apart.0 > 0.).then_some(s)
}

/// What is wrong with it, in words.
pub fn wrong(f: &Figure) -> Option<(String, &'static str)> {
    let s = seam(f, "Head", "Skin")?;
    let k = f.mesh.positions.iter().map(|p| p[2]).fold(0., f32::max) / 1.8;
    let at = |p: V3| format!("({:.2}, {:.2}, {:.2})", p[0], p[1], p[2]);
    const FIX: &str = "less flesh there: fat(much=) of chins, jowls and neck, or weight=; if it is a plain human(), it is a fault of the tool";
    if s.apart.0 > 0.001 * k { return Some((format!("the rim of the head stands {:.1} mm off the body's, at {}: one sees into it", s.apart.0 * 1e3, at(s.apart.1)), FIX)) }
    // A slack net has edges four times as long as the usual here and there.
    (s.drawn.0 > 8. * s.usual).then(|| (format!("skin is drawn {:.0} mm long to the seam between head and body, at {}: the two part where they do not lie on each other", s.drawn.0 * 1e3, at(s.drawn.1)), FIX))
}
