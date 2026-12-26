//! A figure's hair by the strand, as the file a game engine takes strands from: Alembic, in the form its library calls Ogawa.
//! Unreal's own Groom (its plugins HairStrands and AlembicHairImporter) draws them as they are drawn here. Written by hand: of
//! the format it needs one sort of object, curves that are straight between their points, at one moment.
//!
//! The file is a tree of groups (how many, then where each is) and of data (how long, then the bytes); a place with its
//! highest bit set is data. An object is the group of its properties, its children, and what they are called. Checked
//! against the library's own (1.8.9, the one in Unreal 5.9), which reads what this writes and writes the same tree.

use super::{ease, Groom, Look};
use crate::rig::Figure;
use relay_mesh::math::V3;
use rayon::prelude::*;

const DATA: u64 = 1 << 63;

/// How many strands of a groom go into a game: of a head some fifty thousand, and thicker so that they cover as much.
fn most(g: &Groom) -> usize {
    match g.kind.as_str() {
        "fur" | "mane" => 200_000,
        "brows" | "lashes" => usize::MAX,
        "beard" | "moustache" | "goatee" | "stubble" => 27_000,
        _ => 50_000,
    }
}

/// How far a strand may be off its own line where points of it are left out: of its length, and within these, metres. What is
/// long is looked at from farther off.
const OFF: (f32, f32, f32) = (0.0022, 0.0001, 0.0007);

/// How much darker a hair is made for lying alone on a skin, where the engine reckons it among others as pale as itself: brows
/// and lashes wholly so (`render/hair.rs` does the same by `thin`), a beard half.
fn alone(g: &Groom) -> f32 {
    match g.kind.as_str() { "brows" | "lashes" => 2.25, "beard" | "moustache" | "goatee" | "stubble" => 1.3, _ => 1. }
}

/// How open a strand lies where it is most so: hairs a square millimetre over it, on the way out from the middle of them all.
/// What lies deeper than this is seen by nobody, and stands there so that no skin shows between the rest.
const DEEP: f32 = 3.5;

/// Which strands lie under so many others all along that a game may have fewer of them.
fn deep(at: &[V3], wide: &[f32], n: usize) -> Vec<bool> {
    use relay_mesh::math::{add, len, mul, sub, unit};
    const CELL: f32 = 0.006;
    let key = |p: V3| p.map(|x| (x / CELL).floor() as i32);
    let mut much: std::collections::HashMap<[i32; 3], f32> = std::collections::HashMap::new();
    // The middle of it at every height: out is away from there.
    let (mut mid, mut top) = (std::collections::HashMap::<i32, ([f32; 2], f32)>::new(), f32::MIN);
    for (line, w) in at.chunks_exact(n).zip(wide) {
        for p in line.windows(2) {
            let (l, m) = (len(sub(p[1], p[0])), mul(add(p[0], p[1]), 0.5));
            *much.entry(key(m)).or_default() += l * 2. * w / CELL.powi(3);
            let e = mid.entry((m[2] / 0.02).floor() as i32).or_default();
            (e.0[0], e.0[1], e.1, top) = (e.0[0] + m[0] * l, e.0[1] + m[1] * l, e.1 + l, top.max(m[2]));
        }
    }
    at.par_chunks_exact(n).map(|line| {
        (1..6).filter(|k| {
            let p = line[k * (n - 1) / 5];
            let Some((s, all)) = mid.get(&((p[2] / 0.02).floor() as i32)) else { return false };
            let out = unit([p[0] - s[0] / all.max(1e-9), p[1] - s[1] / all.max(1e-9), 0.12 * ease(1. - (top - p[2]) / 0.12)]);
            (1..8).map(|i| much.get(&key(add(p, mul(out, CELL * (i as f32 + 0.5))))).copied().unwrap_or(0.) * CELL).sum::<f32>() > DEEP
        }).count() >= 4
    }).collect()
}

/// One groom's strands as a game has them, in Unreal's centimetres and axes.
struct Bunch {
    counts: Vec<i32>,
    at: Vec<V3>,
    wide: Vec<f32>,
    color: Vec<V3>,
    /// Lines that are not drawn: the engine moves those, and the strands go with the ones by them.
    guides: usize,
}

/// Points of a guide a game has at most.
const GUIDE: usize = 14;

/// Which points of a guide a game has.
fn few(n: usize) -> Vec<usize> { let m = n.min(GUIDE); (0..m).map(|k| (k * (n - 1) + (m - 1) / 2) / (m - 1).max(1)).collect() }

/// The guides of what swings as slips of a mesh as narrow as a hair, on the bones they swing by. An engine whose groom takes
/// the weights of its guides from the nearest place of a mesh has them exact by this one.
pub fn guides(f: &Figure) -> Option<Vec<u8>> {
    use relay_mesh::math::{add, cross, len, mul, sub, unit};
    let (mut at, mut skin, mut tris) = (Vec::<V3>::new(), Vec::new(), Vec::<[u32; 3]>::new());
    for g in f.grooms.iter().filter(|g| !g.roots.is_empty() && g.swings()) {
        let few = few(g.n);
        for (line, hang) in g.guides.chunks_exact(g.n).zip(g.hang.chunks_exact(g.n)) {
            let from = at.len() as u32;
            for (j, k) in few.iter().enumerate() {
                let way = sub(line[(k + 1).min(g.n - 1)], line[k.max(&1) - 1]);
                let side = cross(way, if way[2].abs() > 0.8 * len(way) { [0., 1., 0.] } else { [0., 0., 1.] });
                let side = mul(if len(side) > 0. { unit(side) } else { [1., 0., 0.] }, 5e-5);
                at.extend([sub(line[*k], side), add(line[*k], side)]);
                skin.extend([hang[*k]; 2]);
                if j > 0 { let v = from + 2 * j as u32; tris.extend([[v - 2, v - 1, v], [v - 1, v + 1, v]]) }
            }
        }
    }
    if tris.is_empty() { return None }
    let mut mesh = relay_mesh::Mesh::from_triangles(at, &tris);
    mesh.set_layer("mat", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new(vec![0; tris.len()])));
    let one = Figure { name: format!("{}_Guides", f.name), joints: f.joints.clone(), skin, mesh, mats: vec!["Guides".into()], ..Default::default() };
    Some(crate::rig::glb::write(&one))
}

/// The points of a line that it cannot do without: what lies between two of them is no farther than `off` from straight.
fn needed(line: &[V3], off: f32) -> Vec<usize> {
    use relay_mesh::math::{dot, sub};
    let mut keep = vec![false; line.len()];
    let last = line.len() - 1;
    (keep[0], keep[last]) = (true, true);
    let mut left = vec![(0, last)];
    while let Some((a, b)) = left.pop() {
        if b - a < 2 { continue }
        let d = sub(line[b], line[a]);
        let whole = dot(d, d).max(1e-18);
        let far = |i: usize| { let e = sub(line[i], line[a]); let t = (dot(e, d) / whole).clamp(0., 1.); (0..3).map(|k| (e[k] - d[k] * t).powi(2)).sum::<f32>() };
        let (i, x) = (a + 1..b).map(|i| (i, far(i))).fold((a, 0.), |m, x| if x.1 > m.1 { x } else { m });
        if x > off * off { keep[i] = true; left.extend([(a, i), (i, b)]) }
    }
    (0..line.len()).filter(|i| keep[*i]).collect()
}

/// A strand without the corners that it has from point to point: an engine draws each as an edge, and a file needs a point for each.
fn smooth(line: &[V3]) -> Vec<V3> {
    let mut line = line.to_vec();
    for _ in 0..if line.len() > 24 { 2 } else { 0 } {
        let was = line.clone();
        for i in 1..line.len() - 1 { line[i] = std::array::from_fn(|k| 0.25 * (was[i - 1][k] + was[i + 1][k]) + 0.5 * was[i][k]) }
    }
    line
}

/// Of a coat's strands the share a game has, by how long each is, in the coat's centimetres: there are the skin's own layers under
/// them, so where it is long a few tufts of thick ones do, and where it is short, on a face, nearly all are there and as fine as they are.
fn thinned(g: &Groom, i: usize) -> f32 {
    let r = &g.roots[i];
    let long = g.tie[r.by[0] as usize][2] / g.cm;
    super::mix(1., 0.32, ease((long - 1.3) / 3.2)) * super::mix(1., 0.75, ease(2. * r.wide - 1.))
}

fn bunch(g: &Groom) -> Bunch {
    let (all, want) = (g.roots.len(), g.roots.len().min(most(g)));
    let coat = super::pelt::is_for(g);
    let shares: Vec<f32> = if coat { (0..all).map(|i| thinned(g, i)).collect() } else { Vec::new() };
    let less = (want as f32 / shares.iter().sum::<f32>().max(1.)).min(1.);
    let picked: Vec<u32> = if coat { (0..all as u32).filter(|i| super::luck(g.seed, *i, 171) < shares[*i as usize] * less).collect() } else { (0..want).map(|k| (k as u64 * all as u64 / want.max(1) as u64) as u32).collect() };
    let mut s = g.some(&g.posed(None, g.points()), &picked);
    let more = if coat { 1. } else { all as f32 / want.max(1) as f32 };
    let head = g.style.is_scalp() && g.style.long > 12. && s.n > 4;
    // Two of three that nobody sees go, and the third is as much wider.
    let under = if head { deep(&s.at, &s.wide, s.n) } else { vec![false; s.which.len()] };
    let stays: Vec<bool> = under.iter().scan(0u32, |k, u| { *k += *u as u32; Some(!u || *k % 3 == 0) }).collect();
    let n = s.n;
    let under: Vec<bool> = under.into_iter().zip(&stays).filter(|x| *x.1).map(|x| x.0).collect();
    s.at = s.at.chunks_exact(n).zip(&stays).filter(|x| *x.1).flat_map(|x| x.0.iter().copied()).collect();
    s.wide = s.wide.iter().zip(&stays).filter(|x| *x.1).map(|x| *x.0).collect();
    s.which = s.which.iter().zip(&stays).filter(|x| *x.1).map(|x| *x.0).collect();
    let (look, dark): (&Look, f32) = (&g.look, alone(g));
    let made: Vec<_> = s.at.par_chunks(s.n).zip(&s.wide).zip(&s.which).zip(&under).map(|(((line, w), i), under)| {
        let (more, slack) = if *under { (more * 1.9, 3.) } else { (more, 1.) };
        let more = if coat { (shares[*i as usize] * less).powf(-0.5) } else { more };
        let line = &smooth(line);
        let long: f32 = line.windows(2).map(|p| relay_mesh::math::len(relay_mesh::math::sub(p[1], p[0]))).sum();
        // Hair that falls to the shoulders and past is seen from where all of it is in the picture.
        let slack = slack * (1. + 0.5 * ease((long - 0.15) / 0.2));
        let keep = needed(line, (long * OFF.0).clamp(OFF.1, OFF.2) * slack);
        let own = g.tint(*i);
        let u = |k: usize| k as f32 / (s.n - 1) as f32;
        let at: Vec<V3> = keep.iter().map(|k| { let p = line[*k]; [p[0] * 100., -p[1] * 100., p[2] * 100.] }).collect();
        let wide: Vec<f32> = keep.iter().map(|k| 2. * w * more * 100. * crate::render::hair::tapered(u(*k))).collect();
        let color: Vec<V3> = keep.iter().map(|k| look.at(own, u(*k)).0.map(|c| c.max(0.).powf(dark))).collect();
        (at, wide, color)
    }).collect();
    let mut b = Bunch { counts: Vec::with_capacity(want), at: Vec::new(), wide: Vec::new(), color: Vec::new(), guides: 0 };
    if g.swings() {
        let few = few(g.n);
        b.guides = g.guides.len() / g.n;
        for line in g.guides.chunks_exact(g.n) {
            b.counts.push(few.len() as i32);
            b.at.extend(few.iter().map(|k| { let p = line[*k]; [p[0] * 100., -p[1] * 100., p[2] * 100.] }));
            b.wide.extend(few.iter().map(|_| 0.01));
            b.color.extend(few.iter().map(|_| look.color));
        }
    }
    for (at, wide, color) in made { b.counts.push(at.len() as i32); b.at.extend(at); b.wide.extend(wide); b.color.extend(color) }
    b
}

/// The strands of a figure's hair at rest: the file, and what is in it, a line for each of its groups in their order.
pub fn written(f: &Figure) -> Option<(Vec<u8>, serde_json::Value)> {
    let grooms: Vec<&Groom> = f.grooms.iter().map(|g| &**g).filter(|g| !g.roots.is_empty()).collect();
    if grooms.is_empty() { return None }
    let bunches: Vec<Bunch> = grooms.iter().map(|g| bunch(g)).collect();
    let said: Vec<_> = grooms.iter().zip(&bunches).map(|(g, b)| serde_json::json!({
        "kind": g.kind, "mat": g.mat, "strands": b.counts.len() - b.guides, "guides": b.guides, "of": g.roots.len(), "points": b.at.len(),
        "wide_mm": (b.wide.iter().fold(0f32, |a, w| a.max(*w)) * 1000.).round() / 100., "shine": g.look.shine, "wet": g.look.wet, "gray": g.look.gray,
        "color": g.look.color, "coat": super::pelt::is_for(g), "thin": g.thin(), "glow": g.look.glow.map(|(c, p)| [c[0], c[1], c[2], p]),
    })).collect();
    let (counts, at) = (bunches.iter().flat_map(|b| b.counts.iter().copied()).collect::<Vec<i32>>(), bunches.iter().flat_map(|b| b.at.iter().copied()).collect::<Vec<V3>>());
    let (wide, color) = (bunches.iter().flat_map(|b| b.wide.iter().copied()).collect::<Vec<f32>>(), bunches.iter().flat_map(|b| b.color.iter().copied()).collect::<Vec<V3>>());
    let group: Vec<i32> = bunches.iter().enumerate().flat_map(|(i, b)| std::iter::repeat_n(i as i32, b.counts.len())).collect();
    let guide: Vec<i32> = bunches.iter().flat_map(|b| (0..b.counts.len()).map(|i| (i < b.guides) as i32)).collect();
    let file = curves(&counts, &at, &wide, &color, &group, &guide);
    let said = serde_json::json!({"strands": counts.len() - guide.iter().sum::<i32>() as usize, "points": at.len(), "mb": (file.len() as f64 / 1e4).round() / 100., "groups": said});
    Some((file, said))
}

/// A file of this format as it is written: what is put down is never touched again but the place of the root.
struct Tree(Vec<u8>);

impl Tree {
    fn data(&mut self, parts: &[&[u8]]) -> u64 {
        let long: usize = parts.iter().map(|p| p.len()).sum();
        if long == 0 { return DATA }
        let at = self.0.len() as u64;
        self.0.extend((long as u64).to_le_bytes());
        parts.iter().for_each(|p| self.0.extend(*p));
        at | DATA
    }

    fn group(&mut self, of: &[u64]) -> u64 {
        if of.is_empty() { return 0 }
        let at = self.0.len() as u64;
        self.0.extend((of.len() as u64).to_le_bytes());
        of.iter().for_each(|x| self.0.extend(x.to_le_bytes()));
        at
    }

    /// The one sample of a property, by whose digest a reader knows it from others.
    fn sample(&mut self, bytes: &[u8]) -> u64 { let key = blake3::hash(bytes); self.data(&[&key.as_bytes()[..16], bytes]) }

    /// A property of many values: its sample, and that they lie in one row.
    fn many(&mut self, bytes: &[u8]) -> u64 { let s = self.sample(bytes); self.group(&[s, DATA]) }
}

fn floats(v: &[f32]) -> Vec<u8> { v.iter().flat_map(|x| x.to_le_bytes()).collect() }

/// Kinds of number, as the format counts them.
const U8: u32 = 1;
const I32: u32 = 6;
const F32: u32 = 10;
const F64: u32 = 11;

/// What a property is: its name, 1 for one value and 2 for many, of what number, how many in each, and which of the words
/// at the end of the file tell more of it. All that do not change in time.
fn head(out: &mut Vec<u8>, name: &str, sort: u32, pod: u32, each: u32, words: u32) {
    out.extend((sort | pod << 4 | 0x400 | if sort == 1 { 0x800 } else { 0 } | each << 12 | words << 20).to_le_bytes());
    out.extend([1, name.len() as u8]);
    out.extend(name.as_bytes());
}

/// Bunches of straight lines through points, each as wide at each point, in the colour it has there, and of a group.
fn curves(counts: &[i32], at: &[V3], wide: &[f32], color: &[V3], group: &[i32], guide: &[i32]) -> Vec<u8> {
    let param = |scope: &str, vector: bool, each: u32, pod: &str| format!("arrayExtent=1;geoScope={scope};{}isGeomParam=true;podExtent={each};podName={pod}", if vector { "interpretation=vector;" } else { "" });
    let words = [
        param("uni", false, 1, "int32_t"), param("vtx", true, 3, "float32_t"), "interpretation=box".into(), "geoScope=vtx;interpretation=point".into(), param("vtx", false, 1, "float32_t"),
        "schema=AbcGeom_Curve_v2;schemaBaseType=AbcGeom_GeomBase_v1".into(), "schema=AbcGeom_Curve_v2;schemaBaseType=AbcGeom_GeomBase_v1;schemaObjTitle=AbcGeom_Curve_v2:.geom".into(),
    ];
    let mut t = Tree(Vec::with_capacity(at.len() * 28 + counts.len() * 8 + 4096));
    t.0.extend(b"Ogawa\xff\x00\x01");
    t.0.extend([0; 8]);

    let (mut low, mut high) = ([f32::MAX; 3], [f32::MIN; 3]);
    for p in at { for k in 0..3 { low[k] = low[k].min(p[k]); high[k] = high[k].max(p[k]) } }
    let whole = |v: &[i32]| v.iter().flat_map(|x| x.to_le_bytes()).collect::<Vec<u8>>();

    let of_group = t.many(&whole(group));
    let of_color = t.many(&floats(color.as_flattened()));
    let of_guide = t.many(&whole(guide));
    let mut more = Vec::new();
    head(&mut more, "groom_group_id", 2, I32, 1, 1);
    head(&mut more, "groom_color", 2, F32, 3, 2);
    head(&mut more, "groom_guide", 2, I32, 1, 1);
    let more = t.data(&[&more]);
    let more = t.group(&[of_group, of_color, of_guide, more]);

    let room = t.sample(&low.iter().chain(&high).flat_map(|x| (*x as f64).to_le_bytes()).collect::<Vec<_>>());
    let room = t.group(&[room]);
    let points = t.many(&floats(at.as_flattened()));
    let many = t.many(&whole(counts));
    // Straight between points, open, of no basis.
    let sort = t.sample(&[1, 0, 0, 0]);
    let sort = t.group(&[sort]);
    let width = t.many(&floats(wide));
    let mut heads = Vec::new();
    head(&mut heads, ".selfBnds", 1, F64, 6, 3);
    head(&mut heads, "P", 2, F32, 3, 4);
    head(&mut heads, "nVertices", 2, I32, 1, 0);
    head(&mut heads, "curveBasisAndType", 1, U8, 4, 0);
    head(&mut heads, "width", 2, F32, 1, 5);
    heads.extend(0u32.to_le_bytes());
    heads.push(14);
    heads.extend(b".arbGeomParams");
    let heads = t.data(&[&heads]);
    let shape = t.group(&[room, points, many, sort, width, more, heads]);

    let mut geom = (6u32 << 20).to_le_bytes().to_vec();
    geom.extend(b"\x05.geom");
    let geom = t.data(&[&geom]);
    let own = t.group(&[shape, geom]);
    // The object's one child is none; what it says of children is two digests of nothing.
    let none = t.data(&[&[0; 32]]);
    let hair = t.group(&[own, none]);
    let mut names = 4u32.to_le_bytes().to_vec();
    names.extend(b"hair\x07");
    names.extend([0; 32]);
    let names = t.data(&[&names]);
    let empty = t.data(&[]);
    let nothing = t.group(&[empty]);
    let top = t.group(&[nothing, hair, names]);

    let made = t.data(&[b"_ai_Application=relay-art"]);
    let mut time = 1u32.to_le_bytes().to_vec();
    time.extend(1f64.to_le_bytes());
    time.extend(1u32.to_le_bytes());
    time.extend(0f64.to_le_bytes());
    let time = t.data(&[&time]);
    let told: Vec<u8> = words.iter().flat_map(|w| std::iter::once(w.len() as u8).chain(w.bytes())).collect();
    let told = t.data(&[&told]);
    let (form, library) = (t.data(&[&0u32.to_le_bytes()]), t.data(&[&10809u32.to_le_bytes()]));
    let root = t.group(&[form, library, top, made, time, told]);
    t.0[8..16].copy_from_slice(&root.to_le_bytes());
    t.0
}

#[cfg(test)]
mod tests {
    use super::*;

    /// The tree read back by its own rules: groups and data where they are said to be, to the last.
    #[test]
    fn a_file_is_a_tree_that_can_be_walked() {
        let f = curves(&[2, 3], &[[0., 0., 0.], [0., 1., 0.], [1., 0., 0.], [1., 1., 0.], [1., 2., 0.]], &[0.1, 0.05, 0.1, 0.07, 0.02], &[[0.5, 0.25, 0.1]; 5], &[0, 1], &[1, 0]);
        assert_eq!(&f[..8], b"Ogawa\xff\x00\x01");
        let n = |at: usize| u64::from_le_bytes(f[at..at + 8].try_into().unwrap());
        let (mut left, mut data, mut held) = (vec![n(8)], 0, 0);
        while let Some(x) = left.pop() {
            if x & DATA != 0 {
                let at = (x & !DATA) as usize;
                if at != 0 { let long = n(at) as usize; assert!(at + 8 + long <= f.len()); data += 1; held += 8 + long }
            } else if x != 0 { let k = n(x as usize) as usize; held += 8 + 8 * k; left.extend((0..k).map(|i| n(x as usize + 8 + 8 * i))) }
        }
        assert_eq!((data, held + 16), (18, f.len()), "all that is written hangs on the tree, once");
        assert!(f.windows(60).any(|w| w == floats(&[0., 0., 0., 0., 1., 0., 1., 0., 0., 1., 1., 0., 1., 2., 0.])), "the points lie in it as they are");
    }

    #[test]
    fn points_are_left_out_where_a_line_is_straight() {
        let straight: Vec<V3> = (0..20).map(|i| [0., 0., i as f32 * 0.01]).collect();
        assert_eq!(needed(&straight, OFF.2), [0, 19]);
        let bent: Vec<V3> = (0..60).map(|i| { let a = i as f32 * 0.1; [0.03 * a.cos(), 0.03 * a.sin(), 0.] }).collect();
        let k = needed(&bent, OFF.2);
        assert!(k.len() > 15 && k.len() < 60, "{}", k.len());
    }
}
