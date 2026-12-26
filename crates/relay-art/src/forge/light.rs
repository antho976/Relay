//! Hard things for a game: few triangles that keep to within a hair of the whole make of a thing, which is baked into
//! their pictures. A sheet of metal is drawn again by the rows and columns its shape needs, with a plain bead for its
//! rolled edge; all else has the triangles taken away that nobody would miss.

use super::sheet::{At, Sheet};
use crate::recipe::{FigureRecipe, Shape};
use relay_mesh::math::{add, cross, dot, len, mul, sub, V3};
use relay_mesh::Mesh;

/// How far the few triangles of a small thing may lie from the whole, metres: a pixel of it when it fills a screen in somebody's hand.
/// Within, a normal map hides the difference; on an outline nothing does.
pub const OFF: f32 = 0.00015;

/// The same for one stuff: what is printed is all outline, a letter's round as much as a dial's hole.
pub fn hair(s: &Shape) -> f32 { if matches!(super::like(s), Some("ink" | "enamel")) { OFF * 0.25 } else { OFF } }

/// The part of what is laid on others and is in their pictures alone.
pub const LAID: u32 = u32::MAX;

/// How small a rivet's head is that a picture shows as well as triangles would, metres.
pub const STUD: f32 = 0.003;

/// How far a sheet's may, by how large it is: a breastplate by a millimetre, a finger's scale by less than half of one.
pub fn off(across: f32, down: f32) -> f32 { ((across * down).max(0.).sqrt() * 0.007).clamp(0.0002, 0.0009) }

/// Whether a figure is made so: one with pictures to bake into, unless it asks for all of it.
pub fn wanted(r: &FigureRecipe) -> bool { r.texture.is_some() && !r.done.as_ref().is_some_and(|d| d.full) }

/// Whether a shape is one that is thinned: what `forge` makes, wherever it was moved to. Guns and robots are drawn light from the start.
pub fn is(s: &Shape) -> bool { super::of(s).is_some_and(|t| !matches!(t, super::Thing::Gun(_) | super::Thing::Robot(_))) || super::tied(s).is_some() }

/// Whether its triangles may go at all: a pane shows every one that is gone, in what it mirrors and in what is bent through it, and no
/// normal map is on it to hide that.
pub fn thins(s: &Shape) -> bool { is(s) && !matches!(super::like(s), Some("glass" | "gem")) }

/// Whether it may be in the pictures of what it lies on: not what is printed there, whose edge is sharper than any picture's.
pub fn lies(s: &Shape) -> bool { thins(s) && !matches!(super::like(s), Some("ink" | "enamel")) }

/// The same mesh by as few triangles as stay within `off`. Points stay points it had, with all they wear.
pub fn fewer(m: &Mesh, off: f32) -> Mesh {
    match crate::solid::fewer_turned(m, off) { Ok(l) if l.faces() > 0 => lit(l.compact()), _ => m.clone() }
}

/// Tells each face of what is laid on others which of them it lies on, by the part they are: a wire round a grip is in the grip's pictures,
/// and in no hand's that is shut round it.
pub fn lain(mut lies: Mesh, on: &[(u32, &Mesh)]) -> Mesh {
    let on: Vec<(u32, relay_mesh::bvh::Bvh)> = on.iter().map(|(k, m)| (*k, relay_mesh::bvh::Bvh::new(faces(m, &|_| true)))).collect();
    if on.is_empty() { return lies }
    let part = faces(&lies, &|_| true).iter().map(|t| {
        let c = mul(add(add(t[0], t[1]), t[2]), 1. / 3.);
        on.iter().min_by(|a, b| { let d = |x: &relay_mesh::bvh::Bvh| x.nearest(c, 1.).map_or(f32::MAX, |n| n.0); d(&a.1).total_cmp(&d(&b.1)) }).expect("there is one").0
    }).collect();
    lies.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new(part)));
    lies
}

/// Each corner lit from the side its face looks to. Where an edge came down to a line, a face of the one side ends in a point that looked
/// as the other does: it takes the way of the faces round it that look as it does, in a point of its own if the ways are kept by points.
fn lit(mut m: Mesh) -> Mesh {
    use relay_mesh::Domain;
    let (Some(by), Some(way)) = (m.layer("normal").map(|l| l.domain), m.v3s("normal").map(<[V3]>::to_vec)) else { return m };
    if by == Domain::Face { return m }
    let at = |f: usize| -> Vec<V3> { m.face_verts(f).iter().map(|v| m.positions[*v as usize]).collect() };
    let flat: Vec<V3> = (0..m.faces()).map(|f| { let v = at(f); (1..v.len() - 1).fold([0f32; 3], |s, k| add(s, cross(sub(v[k], v[0]), sub(v[k + 1], v[0])))) }).collect();
    let mut round: Vec<Vec<u32>> = vec![Vec::new(); m.vertices()];
    (0..m.faces()).for_each(|f| m.face_verts(f).iter().for_each(|v| round[*v as usize].push(f as u32)));
    // Which corners look wrong, and where each should.
    let mut wrong: Vec<(usize, V3)> = Vec::new();
    let mut c = 0;
    for (f, n) in flat.iter().enumerate() {
        for v in m.face_verts(f) {
            let w = way[if by == Domain::Point { *v as usize } else { c }];
            if dot(w, *n) < 0.1 * len(*n) && len(*n) > 1e-12 {
                let sum = round[*v as usize].iter().map(|k| flat[*k as usize]).filter(|k| dot(*k, *n) > 0.6 * len(*k) * len(*n)).fold([0f32; 3], add);
                wrong.push((c, mul(sum, 1. / len(sum).max(1e-20))));
            }
            c += 1;
        }
    }
    if wrong.is_empty() { return m }
    let mut way = way;
    if by == Domain::Corner {
        wrong.iter().for_each(|(c, w)| way[*c] = *w);
        m.set_layer("normal", by, relay_mesh::Data::V3(std::sync::Arc::new(way)));
        return m;
    }
    let mut from: Vec<u32> = (0..m.vertices() as u32).collect();
    let mut verts = m.corner_verts.to_vec();
    let mut known: std::collections::HashMap<(u32, [i32; 3]), u32> = std::collections::HashMap::new();
    for (c, w) in wrong {
        let v = verts[c];
        verts[c] = *known.entry((v, w.map(|x| (x * 64.).round() as i32))).or_insert_with(|| { from.push(v); way.push(w); from.len() as u32 - 1 });
    }
    m.positions = std::sync::Arc::new(from.iter().map(|v| m.positions[*v as usize]).collect());
    m.corner_verts = std::sync::Arc::new(verts);
    m.layers.iter_mut().filter(|l| l.domain == Domain::Point).for_each(|l| l.data = l.data.gather(&from));
    m.set_layer("normal", by, relay_mesh::Data::V3(std::sync::Arc::new(way)));
    m
}

/// A sheet of metal by as few as stay within `off`; its inner side, which lies on what wears it, by fewer still, though never through it, nor
/// down into the lame that lies under it (`next`, made light already).
pub fn sheet(m: &Mesh, off: f32, thick: f32, next: Option<&Mesh>) -> Mesh {
    let m = fewer(m, off * 0.5);
    let Some(inner) = m.u32s("worn").map(<[u32]>::to_vec) else { return m };
    let outer = relay_mesh::bvh::Bvh::new(faces(&m, &|f| inner[f] != 1));
    let next = next.map(|n| { let inner = n.u32s("worn"); relay_mesh::bvh::Bvh::new(faces(n, &|f| inner.is_none_or(|i| i[f] != 1))) });
    let mut held = vec![false; m.faces()];
    for round in 1..=5 {
        let Ok(l) = crate::solid::fewer_of(&m, &|f| inner[f] == 1 && !held[f], off + thick * 0.6) else { return m };
        let Some(own) = l.u32s("worn") else { return m };
        let inside = faces(&l, &|f| own[f] == 1);
        let mut out = through(&inside, &outer, thick);
        let sound = out.is_empty();
        if let Some(n) = &next { out.extend(into(&inside, n, thick)) }
        if out.is_empty() { return lit(l) }
        // Where it would come out it stays as fine as it was.
        let near = (thick * 6. * round as f32).powi(2);
        let had = held.iter().filter(|h| **h).count();
        for f in (0..m.faces()).filter(|f| inner[*f] == 1) {
            let v = m.face_verts(f);
            let c = mul(v.iter().fold([0.; 3], |s, v| add(s, m.positions[*v as usize])), 1. / v.len() as f32);
            held[f] = held[f] || out.iter().any(|p| { let d = sub(*p, c); dot(d, d) < near });
        }
        // The two were made so close there: no finer make of it helps.
        if sound && (round == 5 || held.iter().filter(|h| **h).count() == had) { return lit(l) }
    }
    m
}

/// The triangles of those of its faces.
fn faces(m: &Mesh, which: &dyn Fn(usize) -> bool) -> Vec<[V3; 3]> {
    (0..m.faces()).filter(|f| which(*f)).flat_map(|f| { let v = m.face_verts(f); (1..v.len() - 1).map(|k| [v[0], v[k], v[k + 1]].map(|v| m.positions[v as usize])).collect::<Vec<_>>() }).collect()
}

/// Where an inner side is outside of the outer one: a place every few millimetres of it. It looks inward: an outer side met that way,
/// seen from behind, is under it.
fn through(inner: &[[V3; 3]], outer: &relay_mesh::bvh::Bvh, thick: f32) -> Vec<V3> { past(inner, outer, 1., thick * 2.5) }

/// Where an inner side is in what lies under it, whose outer side is met on the way out.
fn into(inner: &[[V3; 3]], under: &relay_mesh::bvh::Bvh, thick: f32) -> Vec<V3> { past(inner, under, -1., thick) }

/// The places of some faces, every few millimetres, from where `way` along each face's own an outer side is met within `far` that looks
/// the other way than the face does.
fn past(inner: &[[V3; 3]], outer: &relay_mesh::bvh::Bvh, way: f32, far: f32) -> Vec<V3> {
    let mut out = Vec::new();
    for [a, b, c] in inner {
        let (e, g) = (sub(*b, *a), sub(*c, *a));
        let n = cross(e, g);
        if len(n) < 1e-10 { continue }
        let n = mul(n, 1. / len(n));
        let k = ((len(e).max(len(g)).max(len(sub(*c, *b))) / 0.004).ceil() as usize).clamp(2, 24);
        for i in 0..=k { for j in 0..=k - i {
            // Its corners are places it had.
            if [i, j, k - i - j].contains(&k) { continue }
            let p = add(*a, add(mul(e, i as f32 / k as f32), mul(g, j as f32 / k as f32)));
            if outer.ray(p, mul(n, way), far).is_some_and(|h| { let [a, b, c] = outer.triangles()[h.tri as usize]; let o = cross(sub(b, a), sub(c, a)); dot(o, n) < -0.5 * len(o) }) { out.push(p) }
        } }
    }
    out
}

/// Which faces of some parts are of small things that lie on the rest of them: a stitch, the wire round a grip, a tack. Those are as
/// good in the pictures of what they lie on, and a picture's triangles are free. `whole` and `light`: each part's two makes.
/// `may`: which parts such things may be of. Told for each face of either make.
pub fn laid(whole: &[&Mesh], light: &[&Mesh], may: &[bool]) -> Vec<[Vec<bool>; 2]> { laid_on(whole, light, may, &vec![true; whole.len()]) }

/// The same where only some of the parts have pictures (`shown`): what lies on another stays, or it would be nowhere.
pub fn laid_on(whole: &[&Mesh], light: &[&Mesh], may: &[bool], shown: &[bool]) -> Vec<[Vec<bool>; 2]> {
    /// How high such a thing may stand, and how much each of its light make's triangles would cover.
    const HIGH: f32 = 0.0022;
    const WORTH: f32 = 1e-5;
    // Each part's pieces, told by the places they have: a light make has no place the whole one has not.
    struct Piece { may: bool, area: f32, light: usize, pts: Vec<V3> }
    let key = |p: V3| p.map(|x| (x + 0.).to_bits());
    let mut all: Vec<Piece> = Vec::new();
    let mut of: Vec<[Vec<usize>; 2]> = Vec::new();
    for ((w, l), may) in whole.iter().zip(light).zip(may) {
        let mut ids: std::collections::HashMap<[u32; 3], u32> = std::collections::HashMap::new();
        let at: Vec<u32> = w.positions.iter().map(|p| { let n = ids.len() as u32; *ids.entry(key(*p)).or_insert(n) }).collect();
        let mut up: Vec<u32> = (0..ids.len() as u32).collect();
        fn root(up: &mut [u32], mut a: u32) -> u32 { while up[a as usize] != a { up[a as usize] = up[up[a as usize] as usize]; a = up[a as usize] } a }
        for f in 0..w.faces() {
            let v = w.face_verts(f);
            for k in 1..v.len() { let (a, b) = (root(&mut up, at[v[0] as usize]), root(&mut up, at[v[k] as usize])); if a != b { up[a.max(b) as usize] = a.min(b) } }
        }
        let first = all.len();
        let mut named: Vec<usize> = vec![usize::MAX; up.len()];
        let mut piece = |up: &mut Vec<u32>, all: &mut Vec<Piece>, a: u32| -> usize {
            let r = root(up, a) as usize;
            if named[r] == usize::MAX { named[r] = all.len(); all.push(Piece { may: *may, area: 0., light: 0, pts: Vec::new() }) }
            named[r]
        };
        let mine: Vec<usize> = (0..w.faces()).map(|f| {
            let v = w.face_verts(f);
            let i = piece(&mut up, &mut all, at[v[0] as usize]);
            for k in 1..v.len() - 1 {
                let [a, b, c] = [v[0], v[k], v[k + 1]].map(|v| w.positions[v as usize]);
                all[i].area += len(cross(sub(b, a), sub(c, a))) / 2.;
            }
            i
        }).collect();
        let theirs: Vec<usize> = (0..l.faces()).map(|f| ids.get(&key(l.positions[l.face_verts(f)[0] as usize])).map_or(first, |a| piece(&mut up, &mut all, *a))).collect();
        theirs.iter().for_each(|i| all[*i].light += 1);
        for (p, a) in w.positions.iter().zip(&at) { let i = piece(&mut up, &mut all, *a); all[i].pts.push(*p) }
        of.push([mine, theirs]);
    }
    let small: Vec<bool> = all.iter().map(|p| p.may && p.light > 0 && p.area < WORTH * p.light as f32).collect();
    // What the rest is, and whether all of a small thing lies close on that.
    let tris: Vec<[V3; 3]> = whole.iter().zip(&of).zip(shown).filter(|x| *x.1).flat_map(|((w, [mine, _]), _)| (0..w.faces()).filter(|f| !small[mine[*f]]).flat_map(|f| { let v = w.face_verts(f); (1..v.len() - 1).map(|k| [v[0], v[k], v[k + 1]].map(|v| w.positions[v as usize])).collect::<Vec<_>>() }).collect::<Vec<_>>()).collect();
    let rest = relay_mesh::bvh::Bvh::new(tris);
    let gone: Vec<bool> = { use rayon::prelude::*; all.par_iter().zip(&small).map(|(p, s)| *s && p.pts.iter().all(|q| rest.nearest(*q, HIGH).is_some())).collect() };
    of.into_iter().map(|two| two.map(|l| l.into_iter().map(|i| gone[i]).collect())).collect()
}

/// How far a point is from a line between two.
fn from_line(p: V3, a: V3, b: V3) -> f32 {
    let (d, e) = (sub(b, a), sub(p, a));
    let t = (dot(d, e) / dot(d, d).max(1e-20)).clamp(0., 1.);
    len(sub(p, add(a, mul(d, t))))
}

/// Which of `n` lines of points are needed: between two that stay, every other lies within `off` of straight.
/// `at`: point `k` along the lines' other way, of line `i`.
fn needed(n: usize, m: usize, off: f32, at: &dyn Fn(usize, usize) -> V3, stays: &dyn Fn(usize) -> bool) -> Vec<usize> {
    let mut out = vec![0];
    let mut a = 0;
    while a + 1 < n {
        let mut b = a + 1;
        while b + 1 < n && !stays(b) && (0..m).all(|k| (a + 1..=b).all(|i| from_line(at(i, k), at(a, k), at(b + 1, k)) <= off)) { b += 1 }
        out.push(b);
        a = b;
    }
    out
}

impl<'a> Sheet<'a> {
    /// The same sheet for a game, over a `surface` without its small steps.
    pub fn light(&self, surface: &'a (dyn Fn(f32, f32) -> (V3, f32) + Sync), off: f32) -> Sheet<'a> {
        use rayon::prelude::*;
        let (w, h) = (self.across.len(), self.down.len());
        let at: Vec<V3> = (0..w * h).into_par_iter().with_min_len(256).map(|k| surface(self.across[k % w], self.down[k / w]).0).collect();
        // Its middle stays: what is laid out goes from there to both sides.
        let mid = (0..w).min_by(|a, b| self.across[*a].abs().total_cmp(&self.across[*b].abs())).unwrap_or(0);
        let columns = needed(w, h, off * 0.5, &|i, k| at[k * w + i], &|i| i == mid);
        let rows = needed(h, columns.len(), off * 0.5, &|j, k| at[j * w + columns[k]], &|_| false);
        // Two that lie nearer than what was given away between them could change places: a strip that looks the other way.
        let apart = |l: Vec<usize>, m: usize, at: &dyn Fn(usize, usize) -> V3, stays: &dyn Fn(usize) -> bool| -> Vec<usize> {
            let near = |a: usize, b: usize| (0..m).all(|k| len(sub(at(a, k), at(b, k))) < off);
            let (end, mut out) = (l.len() - 1, vec![l[0]]);
            for (i, b) in l.iter().enumerate().skip(1) {
                while i == end && out.len() > 1 && near(*b, out[out.len() - 1]) && !stays(out[out.len() - 1]) { out.pop(); }
                if i == end || stays(*b) || !near(*b, out[out.len() - 1]) { out.push(*b) }
            }
            out
        };
        let columns = apart(columns, h, &|i, k| at[k * w + i], &|i| i == mid);
        let rows = apart(rows, columns.len(), &|j, k| at[j * w + columns[k]], &|_| false);
        // How the whole one looks at each point that is left.
        let ways = rows.iter().flat_map(|j| columns.iter().map(|i| (*i, *j))).map(|(i, j)| {
            let (a, b) = (at[j * w + (i + 1).min(w - 1)], at[j * w + i.max(1) - 1]);
            let (c, d) = (at[(j + 1).min(h - 1) * w + i], at[(j.max(1) - 1) * w + i]);
            let n = cross(sub(c, d), sub(a, b));
            if len(n) < 1e-12 { [0.; 3] } else { mul(n, if self.turn { -1. } else { 1. } / len(n)) }
        }).collect();
        let half = |l: &Vec<At>| if l.len() > 9 { l.iter().step_by(2).copied().collect() } else { l.clone() };
        Sheet {
            surface, across: columns.iter().map(|i| self.across[*i]).collect(), down: rows.iter().map(|j| self.down[*j]).collect(),
            holes: self.holes.iter().map(half).collect(), rivets: self.rivets.iter().copied().filter(|r| r.1 >= STUD).collect(), plain: true, shown: true, ways, ..*self
        }
    }
}
