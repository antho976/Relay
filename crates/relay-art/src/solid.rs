//! Solids worked on after they are made: holes cut, bodies joined, edges bevelled, shells given
//! a thickness, surfaces rounded, bent and roughened, and triangles taken away. A recipe writes
//! them as one expression (`solid.box(..).cut(..).bevel(..)`); [`work`] makes the mesh.
//!
//! Joining and cutting is `manifold-rust`'s; what each made triangle came from is looked up, so
//! UVs and wear stay on the faces they were on, and faces a cut made are marked `inner`.

use crate::cache::Key;
use crate::recipe::{Shape, Solid};
use crate::rig::Figure;
use crate::sculpt::net::{carry, marked, MARK};
use crate::shapes::shape_mesh;
use manifold_rust::manifold::Manifold;
use manifold_rust::types::{MeshGL64, OpType};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, Xf, V3};
use relay_mesh::{Data, Domain, EdgeKind, Edges, Mesh};
use std::collections::{BTreeMap, HashMap};
use std::sync::Arc;

/// The files a recipe reads, by the path it wrote, with the hash of what is in them.
pub type Files = BTreeMap<String, (Key, Arc<Figure>)>;

type Made = Result<Mesh, String>;

/// The triangles of a mesh with the layers a solid carries: `uv`, `wear` and `inner`.
fn plain(m: &Mesh) -> Mesh {
    let mut t = m.weld(1e-6).triangulate();
    let n = t.faces();
    if t.v2s("uv").is_none() {
        t.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; n * 3])));
    }
    for l in ["wear", "inner"] {
        if t.f32s(l).is_none() {
            t.set_layer(l, Domain::Face, Data::F32(Arc::new(vec![0.; n])));
        }
    }
    t.layers.retain(|l| matches!(l.name.as_str(), "uv" | "wear" | "inner" | crate::ornament::STRIP) || l.name.starts_with(MARK));
    t
}

/// Bodies on their way through a cut or a join, and which mesh each id was.
#[derive(Default)]
pub(crate) struct Shop {
    from: HashMap<u32, (Mesh, bool)>,
}

impl Shop {
    /// A closed mesh as a body. `cutter`: the faces it leaves on others are inside faces.
    pub fn body(&mut self, m: &Mesh, cutter: bool, what: &str) -> Result<Manifold, String> {
        let t = plain(m);
        let id = Manifold::reserve_ids(1);
        let gl = MeshGL64 {
            num_prop: 3,
            vert_properties: t.positions.iter().flatten().map(|x| *x as f64).collect(),
            tri_verts: t.corner_verts.iter().map(|v| *v as u64).collect(),
            run_index: vec![0, t.corners() as u64],
            run_original_id: vec![id],
            face_id: (0..t.faces() as u64).collect(),
            ..Default::default()
        };
        let mut b = Manifold::from_mesh_gl64(&gl);
        if b.status() != manifold_rust::types::Error::NoError || b.is_empty() {
            b = Manifold::from_mesh_gl64_robust(&gl);
        }
        if b.status() != manifold_rust::types::Error::NoError || b.is_empty() {
            let r = t.report();
            return Err(match r.first_leak {
                Some(p) if r.open_edges > 0 => format!("{what} is not closed ({} open edges, the first at {:.3?}), so it cannot be cut or joined: a lathe closes by beginning and ending at radius 0 (a ring by ending on its first point again), a sheet with thicken(), what else has holes with mend()", r.open_edges, p),
                _ => format!("{what} cannot be used as a solid ({:?})", b.status()),
            });
        }
        self.from.insert(id, (t, cutter));
        Ok(b)
    }

    /// The mesh a body is now, its faces wearing what they wore where they came from.
    pub fn mesh(&self, b: &Manifold) -> Made {
        if b.status() != manifold_rust::types::Error::NoError {
            return Err(format!("the solids could not be worked ({:?})", b.status()));
        }
        // What a cut leaves thinner than a hundredth of a millimetre is not a face.
        let b = b.simplify(1e-5);
        let gl = b.get_mesh_gl64(-1);
        let np = gl.num_prop as usize;
        let at: Vec<V3> = gl.vert_properties.as_chunks::<3>().0.iter().map(|p| p.map(|x| x as f32)).collect();
        debug_assert_eq!(np, 3);
        let tris: Vec<[u32; 3]> = gl.tri_verts.as_chunks::<3>().0.iter().map(|t| t.map(|v| v as u32)).collect();
        let (mut uv, mut wear, mut inner) = (Vec::with_capacity(tris.len() * 3), Vec::with_capacity(tris.len()), Vec::with_capacity(tris.len()));
        let mut run = 0;
        for (t, tri) in tris.iter().enumerate() {
            while run + 1 < gl.run_index.len() && gl.run_index[run + 1] as usize <= t * 3 {
                run += 1;
            }
            let came = gl.run_original_id.get(run).and_then(|id| self.from.get(id));
            let f = gl.face_id.get(t).copied().unwrap_or(0) as usize;
            match came.filter(|(m, _)| f < m.faces()) {
                Some((m, cutter)) => {
                    let v = m.face_verts(f);
                    let [a, b, c] = [0, 1, 2].map(|k| m.positions[v[k] as usize]);
                    let u = m.v2s("uv").expect("plain");
                    uv.extend(tri.map(|p| mix(at[p as usize], [a, b, c], [u[f * 3], u[f * 3 + 1], u[f * 3 + 2]])));
                    wear.push(m.f32s("wear").expect("plain")[f]);
                    inner.push(if *cutter { 1. } else { m.f32s("inner").expect("plain")[f] });
                }
                // A plane's cut has no mesh behind it.
                None => {
                    uv.extend([[0.; 2]; 3]);
                    wear.push(0.);
                    inner.push(1.);
                }
            }
        }
        let mut m = Mesh::from_triangles(at, &tris);
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(wear)));
        m.set_layer("inner", Domain::Face, Data::F32(Arc::new(inner)));
        Ok(m)
    }
}

/// A corner's UV at `p` on a triangle, going on past its edges as it goes in it.
pub(crate) fn mix(p: V3, [a, b, c]: [V3; 3], u: [[f32; 2]; 3]) -> [f32; 2] {
    let (e, f, g) = (sub(b, a), sub(c, a), sub(p, a));
    let (ee, ef, ff, eg, fg) = (dot(e, e) as f64, dot(e, f) as f64, dot(f, f) as f64, dot(e, g) as f64, dot(f, g) as f64);
    let d = ee * ff - ef * ef;
    if d.abs() < 1e-24 {
        return u[0];
    }
    let (s, t) = (((ff * eg - ef * fg) / d) as f32, ((ee * fg - ef * eg) / d) as f32);
    std::array::from_fn(|k| u[0][k] + (u[1][k] - u[0][k]) * s + (u[2][k] - u[0][k]) * t)
}

/// One step of a solid's expression.
pub fn work(s: &Solid, files: &Files) -> Made {
    match s {
        Solid::Mix { of, how, with } => {
            let mut shop = Shop::default();
            let own = shape_mesh(of, files)?;
            let tools = with.iter().map(|w| shape_mesh(w, files)).collect::<Result<Vec<_>, _>>()?;
            let first = shop.body(&own, false, "the solid")?;
            let op = match how.as_str() { "cut" => OpType::Subtract, "keep" => OpType::Intersect, _ => OpType::Add };
            let others = tools.iter().zip(with).map(|(w, s)| shop.body(w, how != "join", "what it is worked with").map(|b| if copied(s) { one(b) } else { b })).collect::<Result<Vec<_>, _>>()?;
            let out = if how == "keep" {
                others.iter().fold(first, |a, b| a.boolean(b, op))
            } else {
                let tool = if others.len() > 1 { Manifold::batch_boolean(&others, OpType::Add) } else { others.into_iter().next().ok_or("nothing to work it with")? };
                first.boolean(&tool, op)
            };
            if out.is_empty() {
                return Err(format!("{how}() leaves nothing"));
            }
            let mut m = shop.mesh(&out)?;
            carry(&std::iter::once(&own).chain(&tools).filter(|m| marked(m)).collect::<Vec<_>>(), &mut m, 2e-3);
            Ok(m)
        }
        Solid::Moved { of, xf } => {
            let mut m = shape_mesh(of, files)?;
            m.transform(xf);
            Ok(m)
        }
        Solid::Bevel { of, r, seg, sharp, within } => { let m = shape_mesh(of, files)?; kept(&m, bevel(&m, *r, *seg, *sharp, within.as_ref()), *r) }
        Solid::Thicken { of, t } => { let m = shape_mesh(of, files)?; kept(&m, thicken(&m, *t as f32), *t) }
        Solid::Smooth { of, steps, sharp } => {
            let own = shape_mesh(of, files)?.weld(1e-6);
            let mut m = round_off(&own, *sharp);
            for _ in 1..*steps {
                m = round_off(&m, *sharp);
            }
            kept(&own, Ok(m), 0.)
        }
        Solid::Fewer { of, tris, error } => match shape_mesh(of, files)? {
            m if *tris > 0 && *error == 0. && crate::sculpt::is_fine(of) => Ok(crate::sculpt::net::thin(&m, *tris as usize, true)),
            m => fewer(&plain(&m), *tris as usize, *error as f32),
        },
        Solid::Dense { of, edge } => { let m = shape_mesh(of, files)?; kept(&m, dense(m.clone(), *edge as f32), 0.) }
        Solid::Sculpt(s) => crate::sculpt::run(s, &shape_mesh(&s.of, files)?),
        Solid::Warp { of, how, amount, axis, from, to } => {
            let m = shape_mesh(of, files)?;
            let m = match how.as_str() {
                "arc" | "screw" => match rows(&m, *amount, *axis as usize, *from, *to) { Some(r) => kept(&m, Ok(r?), 0.)?, None => m },
                _ => m,
            };
            warp(m, how, *amount, *axis as usize, *from, *to)
        }
        Solid::Rough { of, amount, size, seed } => {
            let mut m = shape_mesh(of, files)?.weld(1e-6);
            let n = crate::rig::smooth_normals(&m);
            let at = m.positions.iter().zip(&n).map(|(p, n)| add(*p, mul(*n, (*amount * noise(p.map(|x| x as f64 / size), *seed)) as f32))).collect();
            m.positions = Arc::new(at);
            Ok(m)
        }
        Solid::File { path, only } => {
            let (_, f) = files.get(path).ok_or_else(|| format!("{path} was not read"))?;
            from_file(f, path, only.as_deref())
        }
        Solid::Cloth(c) => crate::cloth::make(c, files),
        Solid::Openwork(o) => {
            let loops: Vec<Vec<[f32; 2]>> = o.loops.iter().map(|l| l.iter().map(|p| p.map(|x| x as f32)).collect()).collect();
            let panel = crate::ornament::Panel::outline(&loops).ok_or("the outline has no inside")?;
            crate::ornament::open::made(&o.design, &panel, o.t as f32, o.tris as usize, |m, n| Ok(fewer(m, n, 0.)?.weld(1e-7)))
        }
        Solid::Body(f) => Ok(plain(&crate::rig::make::stood(f, files).map_err(|e| e.message)?.mesh)),
        Solid::Model(o) => crate::model::work(o, files),
    }
}

/// Whether a shape is copies that may lie in one another.
fn copied(s: &Shape) -> bool {
    let Shape::Solid(s) = s else { return false };
    match s.as_ref() { Solid::Moved { of, .. } => copied(of), Solid::Model(_) => true, _ => false }
}

/// Bodies that lie in one another as one.
fn one(b: Manifold) -> Manifold {
    let parts = b.decompose();
    if parts.len() < 2 { b } else { Manifold::batch_boolean(&parts, OpType::Add) }
}

/// What was made of a mesh, no point of it farther from it than `by` or so, with the marks that were on it.
fn kept(from: &Mesh, made: Made, by: f64) -> Made {
    let mut m = made?;
    if marked(from) {
        let (lo, hi) = from.bounds().unwrap_or_default();
        carry(&[from], &mut m, (by.abs() as f32 * 1.5 / len(sub(hi, lo)).max(1e-6)).max(0.02));
    }
    Ok(m)
}

fn from_file(f: &Figure, path: &str, only: Option<&str>) -> Made {
    let mut m = f.mesh.clone();
    if let Some(o) = only {
        let i = f.mats.iter().position(|m| m == o).ok_or_else(|| format!("{path} has no material {o}; it has {}", f.mats.join(", ")))? as u32;
        let mat = m.u32s("mat").map(<[u32]>::to_vec).unwrap_or_default();
        m = m.select_faces(|t| mat.get(t) == Some(&i)).compact();
    }
    if m.faces() == 0 {
        return Err(format!("{path} has no triangles"));
    }
    m.layers.retain(|l| l.name == "uv");
    let n = m.faces();
    m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; n])));
    Ok(m)
}

// ------------------------------------------------------------------ bevels

/// How wide the narrowest face is that a bevel of `w` would take twice its width from and more, in a body with no more
/// than that to give; what is only a thin lip on something larger is left to whoever asks.
fn between(p: &[V3], t: &Mesh, w: f32, all: &[([u32; 2], [V3; 2], [V3; 2])]) -> Option<f64> {
    let (lo, hi) = t.bounds()?;
    let least = (0..3).map(|k| hi[k] - lo[k]).fold(f32::MAX, f32::min);
    if w * 2. <= least * 1.0001 {
        return None;
    }
    let way = |v: [u32; 2]| unit(sub(p[v[1] as usize], p[v[0] as usize]));
    let mut room = f32::MAX;
    for (i, (v, n, d)) in all.iter().enumerate() {
        for (u, m, _) in &all[i + 1..] {
            if dot(way(*v), way(*u)).abs() < 0.99 {
                continue;
            }
            for k in 0..2 {
                let off = sub(p[u[0] as usize], p[v[0] as usize]);
                // On the other side of the same face.
                if m.iter().any(|m| dot(*m, n[k]) > 0.9999) && dot(off, n[k]).abs() < 1e-4 && dot(off, d[k]) > 1e-5 {
                    room = room.min(dot(off, d[k]));
                }
            }
        }
    }
    (room < 2. * w * 0.9999).then(|| tidy(room as f64))
}

/// To a tenth of a millimetre, as it is told.
fn tidy(x: f64) -> f64 {
    (x * 1e4).floor() / 1e4
}

/// Takes a rounded strip `w` wide off every sharp outward edge, by cutting: for each run of such
/// edges, a bar whose section is what lies between the corner and an arc that meets both faces.
fn bevel(m: &Mesh, w: f64, seg: u32, sharp: f64, within: Option<&[[f64; 3]; 2]>) -> Made {
    let t = plain(m);
    let e = Edges::new(&t);
    let p = &t.positions;
    let least = (sharp.to_radians() as f32).cos();
    let inside = |v: V3| within.is_none_or(|[a, b]| (0..3).all(|k| v[k] as f64 >= a[k] - 1e-6 && v[k] as f64 <= b[k] + 1e-6));
    // Each sharp outward edge, along the way its first face runs it.
    struct Sharp {
        v: [u32; 2],
        n: [V3; 2],
        /// Into each face, across the edge.
        d: [V3; 2],
    }
    let mut all: Vec<Sharp> = Vec::new();
    for i in 0..e.len() {
        if e.kind(&t, i) != EdgeKind::Manifold {
            continue;
        }
        let cs = e.corners_of(i);
        let f = [e.corner_face[cs[0] as usize] as usize, e.corner_face[cs[1] as usize] as usize];
        let n = f.map(|f| t.face_normal(f));
        if dot(n[0], n[1]) > least || t.face_area(f[0]) < 1e-12 || t.face_area(f[1]) < 1e-12 {
            continue;
        }
        let v = [t.corner_verts[cs[0] as usize], t.corner_verts[cs[1] as usize]];
        let along = unit(sub(p[v[1] as usize], p[v[0] as usize]));
        let d = [unit(cross(n[0], along)), unit(cross(along, n[1]))];
        // Outward: the second face falls away from the first.
        if dot(d[1], n[0]) < -1e-4 && inside(p[v[0] as usize]) && inside(p[v[1] as usize]) {
            all.push(Sharp { v, n, d });
        }
    }
    if all.is_empty() {
        return Err(format!("bevel() found no outward edge sharper than {sharp} degrees{}", if within.is_some() { " in that box" } else { "" }));
    }
    if let Some(room) = between(p, &t, w as f32, &all.iter().map(|s| (s.v, s.n, s.d)).collect::<Vec<_>>()) {
        return Err(format!("bevel({w}) takes {w} m from both sides of a face {room} m wide: at most {}", tidy(room / 2.)));
    }
    // Runs: from edge to edge through points where two sharp edges meet nearly straight.
    let mut at: HashMap<u32, Vec<(usize, usize)>> = HashMap::new();
    all.iter().enumerate().for_each(|(i, s)| (0..2).for_each(|k| at.entry(s.v[k]).or_default().push((i, k))));
    let along = |i: usize| unit(sub(p[all[i].v[1] as usize], p[all[i].v[0] as usize]));
    let next = |i: usize, k: usize| -> Option<usize> {
        let here = &at[&all[i].v[k]];
        let &(j, kj) = here.iter().find(|(j, _)| *j != i)?;
        (here.len() == 2 && kj == 1 - k && dot(along(i), along(j)) > 0.5).then_some(j)
    };
    let mut used = vec![false; all.len()];
    let tree = relay_mesh::bvh::Bvh::of(&t);
    let solid_at = |q: V3| tree.ray(q, unit([0.31, 0.17, 0.93]), 1e6).is_some_and(|h| dot(t.face_normal(h.tri as usize), unit([0.31, 0.17, 0.93])) > 0.);
    let mut bars: Vec<Mesh> = Vec::new();
    let half = w as f32;
    for start in 0..all.len() {
        if used[start] {
            continue;
        }
        let mut first = start;
        while let Some(j) = next(first, 0).filter(|j| *j != start) {
            first = j;
        }
        let round = next(first, 0).is_some();
        let mut run = vec![first];
        used[first] = true;
        while let Some(j) = next(*run.last().unwrap_or(&first), 1).filter(|j| !used[*j]) {
            used[j] = true;
            run.push(j);
        }
        // The section at one edge, from a point on it.
        let section = |i: usize, o: V3| -> Vec<V3> {
            let s = &all[i];
            let wide = dot(s.d[0], s.d[1]).clamp(-1., 1.).acos();
            // An arc that touches both faces `w` from the edge.
            let r = half * (wide / 2.).tan();
            let mid = unit(add(s.d[0], s.d[1]));
            let c = add(o, mul(mid, half / (wide / 2.).cos()));
            let (a, b) = (add(o, mul(s.d[0], half)), add(o, mul(s.d[1], half)));
            let (ra, rb) = (mul(sub(a, c), 1. / r), mul(sub(b, c), 1. / r));
            let turn = dot(ra, rb).clamp(-1., 1.).acos();
            let mut q: Vec<V3> = (0..=seg).map(|k| {
                let x = k as f32 / seg as f32;
                if turn < 1e-3 { return lerp(a, b, x) }
                let (l, h) = (((1. - x) * turn).sin() / turn.sin(), (x * turn).sin() / turn.sin());
                add(c, mul(add(mul(ra, l), mul(rb, h)), r))
            }).collect();
            let off = half * 0.05 + 1e-5;
            q.push(add(b, mul(s.n[1], off)));
            q.push(add(o, mul(unit(add(s.n[0], s.n[1])), off * 1.5)));
            q.push(add(a, mul(s.n[0], off)));
            q
        };
        let n = run.len();
        let mut rings: Vec<Vec<V3>> = Vec::new();
        for k in 0..=n {
            let before = if k > 0 { Some(run[k - 1]) } else if round { Some(run[n - 1]) } else { None };
            let after = if k < n { Some(run[k]) } else if round { Some(run[0]) } else { None };
            if k == n && round {
                break;
            }
            match (before, after) {
                (Some(i), Some(j)) => {
                    let o = p[all[j].v[0] as usize];
                    let mitre = unit(add(along(i), along(j)));
                    let slide = |i: usize| -> Vec<V3> { let a = along(i); section(i, o).into_iter().map(|q| add(q, mul(a, dot(sub(o, q), mitre) / dot(a, mitre)))).collect() };
                    rings.push(slide(i).iter().zip(&slide(j)).map(|(a, b)| lerp(*a, *b, 0.5)).collect());
                }
                (one, other) => {
                    // An end: on past the corner, unless there is solid there.
                    let (i, k, way) = match (one, other) { (Some(i), _) => (i, 1, 1.), (_, Some(j)) => (j, 0, -1.), _ => continue };
                    let o = p[all[i].v[k] as usize];
                    let out = mul(along(i), way);
                    let probe = add(add(o, mul(out, half * 0.05)), mul(unit(add(all[i].d[0], all[i].d[1])), half * 0.05));
                    let past = if solid_at(probe) { 0. } else { half * 1.5 };
                    rings.push(section(i, add(o, mul(out, past))));
                }
            }
        }
        bars.push(bar(&rings, round));
    }
    let mut shop = Shop::default();
    let body = shop.body(&t, false, "the solid")?;
    let cutters = bars.iter().map(|b| shop.body(b, false, "a bevel")).collect::<Result<Vec<_>, _>>()?;
    let tool = Manifold::batch_boolean(&cutters, OpType::Add);
    let out = body.boolean(&tool, OpType::Subtract);
    if out.is_empty() {
        return Err(format!("a bevel of {w} m takes the whole thing away; use a smaller one"));
    }
    shop.mesh(&out)
}

/// Rings of points skinned into a closed bar, worn all over.
fn bar(rings: &[Vec<V3>], round: bool) -> Mesh {
    let k = rings[0].len() as u32;
    let n = rings.len() as u32;
    let mut faces: Vec<Vec<u32>> = Vec::new();
    for i in 0..if round { n } else { n - 1 } {
        let j = (i + 1) % n;
        for a in 0..k {
            let b = (a + 1) % k;
            faces.push(vec![i * k + a, i * k + b, j * k + b, j * k + a]);
        }
    }
    if !round {
        faces.push((0..k).rev().collect());
        faces.push((0..k).map(|a| (n - 1) * k + a).collect());
    }
    let refs: Vec<&[u32]> = faces.iter().map(Vec::as_slice).collect();
    let mut m = Mesh::from_faces(rings.concat(), &refs).triangulate();
    let c = mul(rings.iter().flatten().fold([0.; 3], |s, p| add(s, *p)), 1. / (k * n) as f32);
    let v: f32 = (0..m.faces()).map(|f| dot(sub(m.positions[m.face_verts(f)[0] as usize], c), m.face_normal_raw(f))).sum();
    if v < 0. {
        m.flip();
    }
    let f = m.faces();
    m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![1.; f])));
    m
}

// ------------------------------------------------------------------ shells and surfaces

/// An open sheet made `t` thick, inward from its faces (outward when below zero), its rim walled;
/// a closed body made hollow.
fn thicken(m: &Mesh, t: f32) -> Made {
    let m = m.weld(1e-6);
    let e = Edges::new(&m);
    let n = crate::rig::smooth_normals(&m);
    // How far along the point's normal its faces' planes move by `t`: more at an edge.
    let mut far = vec![1f32; m.vertices()];
    for f in 0..m.faces() {
        let d = m.face_normal(f);
        for &v in m.face_verts(f) {
            far[v as usize] = far[v as usize].min(dot(d, n[v as usize]).max(0.3));
        }
    }
    let count = m.vertices() as u32;
    let mut at = m.positions.to_vec();
    at.extend(m.positions.iter().zip(&n).zip(&far).map(|((p, n), c)| sub(*p, mul(*n, t / c))));
    let uv = m.v2s("uv").map(<[[f32; 2]]>::to_vec).unwrap_or_else(|| vec![[0.; 2]; m.corners()]);
    let worn = m.f32s("wear").map(<[f32]>::to_vec).unwrap_or_else(|| vec![0.; m.faces()]);
    let mut faces: Vec<Vec<u32>> = Vec::with_capacity(m.faces() * 2);
    let (mut u, mut wear, mut inner) = (Vec::with_capacity(m.corners() * 2), Vec::new(), Vec::new());
    for f in 0..m.faces() {
        faces.push(m.face_verts(f).to_vec());
        u.extend(&uv[m.face(f)]);
        faces.push(m.face_verts(f).iter().rev().map(|v| v + count).collect());
        u.extend(uv[m.face(f)].iter().rev());
        wear.extend([worn[f], 0.]);
        inner.extend([0., 1.]);
    }
    for i in 0..e.len() {
        if e.kind(&m, i) == EdgeKind::Open {
            let c = e.corners_of(i)[0] as usize;
            let r = m.face(e.corner_face[c] as usize);
            let d = if c + 1 == r.end { r.start } else { c + 1 };
            let (a, b) = (m.corner_verts[c], m.corner_verts[d]);
            faces.push(vec![b, a, a + count, b + count]);
            u.extend([uv[d], uv[c], uv[c], uv[d]]);
            wear.push(0.);
            inner.push(1.);
        }
    }
    let refs: Vec<&[u32]> = faces.iter().map(Vec::as_slice).collect();
    let mut o = Mesh::from_faces(at, &refs);
    if t < 0. {
        o.flip();
        u = o.v2s("uv").map(<[[f32; 2]]>::to_vec).unwrap_or(u);
    }
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(u)));
    o.set_layer("wear", Domain::Face, Data::F32(Arc::new(wear)));
    o.set_layer("inner", Domain::Face, Data::F32(Arc::new(inner)));
    Ok(o)
}

/// One Catmull-Clark step; edges sharper than `sharp` degrees, and rims, stay lines.
fn round_off(m: &Mesh, sharp: f64) -> Mesh {
    let e = Edges::new(m);
    let p = &m.positions;
    let mid: Vec<V3> = (0..m.faces()).map(|f| { let v = m.face_verts(f); mul(v.iter().fold([0.; 3], |s, i| add(s, p[*i as usize])), 1. / v.len() as f32) }).collect();
    let least = (sharp.to_radians() as f32).cos();
    let hard: Vec<bool> = (0..e.len()).map(|i| e.kind(m, i) != EdgeKind::Manifold || e.twin_faces(i).is_some_and(|(a, b)| sharp < 180. && dot(m.face_normal(a as usize), m.face_normal(b as usize)) < least)).collect();
    let half: Vec<V3> = (0..e.len()).map(|i| {
        let [a, b] = e.verts[i];
        let l = lerp(p[a as usize], p[b as usize], 0.5);
        match e.twin_faces(i).filter(|_| !hard[i]) {
            Some((f, g)) => lerp(l, lerp(mid[f as usize], mid[g as usize], 0.5), 0.5),
            None => l,
        }
    }).collect();
    let n = m.vertices();
    let (mut faces, mut count) = (vec![[0f32; 3]; n], vec![0f32; n]);
    for (f, c) in mid.iter().enumerate() {
        for &v in m.face_verts(f) {
            faces[v as usize] = add(faces[v as usize], *c);
            count[v as usize] += 1.;
        }
    }
    let (mut ends, mut spokes) = (vec![([0f32; 3], 0u32); n], vec![([0f32; 3], 0f32); n]);
    for (i, &[a, b]) in e.verts.iter().enumerate() {
        for (v, w) in [(a, b), (b, a)] {
            let l = lerp(p[a as usize], p[b as usize], 0.5);
            spokes[v as usize] = (add(spokes[v as usize].0, l), spokes[v as usize].1 + 1.);
            if hard[i] {
                ends[v as usize] = (add(ends[v as usize].0, p[w as usize]), ends[v as usize].1 + 1);
            }
        }
    }
    let mut at: Vec<V3> = (0..n).map(|v| match ends[v].1 {
        0 | 1 if count[v] > 0. => {
            let k = count[v];
            let (f, r) = (mul(faces[v], 1. / k), mul(spokes[v].0, 1. / spokes[v].1.max(1.)));
            mul(add(add(f, mul(r, 2.)), mul(p[v], k - 3.)), 1. / k)
        }
        2 => add(mul(p[v], 0.75), mul(ends[v].0, 0.125)),
        _ => p[v],
    }).collect();
    let (h0, m0) = (n as u32, (n + e.len()) as u32);
    at.extend(&half);
    at.extend(&mid);
    let uv = m.v2s("uv");
    let (mut out, mut u): (Vec<u32>, Vec<[f32; 2]>) = Default::default();
    let mut of = Vec::new();
    for f in 0..m.faces() {
        let r = m.face(f);
        let k = r.len();
        let get = |i: usize| uv.map_or([0.; 2], |u| u[r.start + i % k]);
        let avg = |a: [f32; 2], b: [f32; 2]| [(a[0] + b[0]) / 2., (a[1] + b[1]) / 2.];
        let c = (0..k).map(get).fold([0.; 2], |s, x| [s[0] + x[0] / k as f32, s[1] + x[1] / k as f32]);
        for i in 0..k {
            let (here, before) = (r.start + i, r.start + (i + k - 1) % k);
            out.extend([m.corner_verts[here], h0 + e.corner_edge[here], m0 + f as u32, h0 + e.corner_edge[before]]);
            u.extend([get(i), avg(get(i), get(i + 1)), c, avg(get(i + k - 1), get(i))]);
            of.push(f as u32);
        }
    }
    let quads: Vec<&[u32]> = out.as_chunks::<4>().0.iter().map(|q| q.as_slice()).collect();
    let mut o = Mesh::from_faces(at, &quads);
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(u)));
    for l in ["wear", "inner"] {
        if let Some(d) = m.layer(l) {
            o.set_layer(l, Domain::Face, d.data.gather(&of));
        }
    }
    o
}

/// Every triangle split in four until none has an edge longer than `edge`.
pub(crate) fn dense(m: Mesh, edge: f32) -> Made {
    let mut t = plain(&m);
    loop {
        let long = t.tris().map(|v| (0..3).map(|k| len(sub(t.positions[v[k] as usize], t.positions[v[(k + 1) % 3] as usize]))).fold(0., f32::max)).fold(0., f32::max);
        if long <= edge {
            return Ok(t);
        }
        if t.faces() > 500_000 {
            return Err(format!("dense({edge}) makes over two million triangles; use a longer edge"));
        }
        let e = Edges::new(&t);
        let h = t.vertices() as u32;
        let mut at = t.positions.to_vec();
        at.extend(e.verts.iter().map(|[a, b]| lerp(t.positions[*a as usize], t.positions[*b as usize], 0.5)));
        let uv = t.v2s("uv").expect("plain");
        let (mut tris, mut u, mut of) = (Vec::with_capacity(t.faces() * 4), Vec::with_capacity(t.corners() * 4), Vec::with_capacity(t.faces() * 4));
        for f in 0..t.faces() {
            let v = t.face_verts(f);
            let m: [u32; 3] = std::array::from_fn(|k| h + e.corner_edge[f * 3 + k]);
            let c: [[f32; 2]; 3] = std::array::from_fn(|k| uv[f * 3 + k]);
            let d: [[f32; 2]; 3] = std::array::from_fn(|k| { let n = c[(k + 1) % 3]; [(c[k][0] + n[0]) / 2., (c[k][1] + n[1]) / 2.] });
            for (a, b) in [([v[0], m[0], m[2]], [c[0], d[0], d[2]]), ([m[0], v[1], m[1]], [d[0], c[1], d[1]]), ([m[2], m[1], v[2]], [d[2], d[1], c[2]]), (m, d)] {
                tris.push(a);
                u.extend(b);
                of.push(f as u32);
            }
        }
        let mut o = Mesh::from_triangles(at, &tris);
        o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(u)));
        for l in ["wear", "inner"] {
            o.set_layer(l, Domain::Face, t.layer(l).expect("plain").data.gather(&of));
        }
        t = o;
    }
}

/// How many degrees a bend turns from one row of points to the next, where it has to put them in.
const ROW: f64 = 7.5;

/// The same shape with rows of points across the way it is to be bent or twisted by `amount` degrees; none when it has enough.
/// Only edges that go too far along that way are parted, each once for both its faces, so what is closed stays so.
fn rows(m: &Mesh, amount: f64, axis: usize, from: Option<f64>, to: Option<f64>) -> Option<Made> {
    let (lo, hi) = m.bounds()?;
    let (a, b) = (from.unwrap_or(lo[axis] as f64), to.unwrap_or(hi[axis] as f64));
    let n = (amount.abs() / ROW).ceil().clamp(1., 4096.);
    let h = (b - a) / n;
    if h < 1e-7 { return None }
    let far = |p: V3, q: V3| { let (p, q) = (p[axis] as f64, q[axis] as f64); (p.max(q).min(b) - p.min(q).max(a)).max(0.) };
    let long = |t: &Mesh| t.tris().flat_map(|v| [(v[0], v[1]), (v[1], v[2]), (v[2], v[0])]).map(|(p, q)| far(t.positions[p as usize], t.positions[q as usize])).fold(0., f64::max);
    let mut t = plain(m);
    if long(&t) <= 2.001 * h { return None }
    loop {
        let e = Edges::new(&t);
        // Where each edge is parted, as a share of it: at the row nearest its middle.
        let cut: Vec<Option<f32>> = e.verts.iter().map(|&[p, q]| {
            let (p, q) = (t.positions[p as usize], t.positions[q as usize]);
            if far(p, q) <= 1.001 * h { return None }
            let (x, y) = (p[axis] as f64, q[axis] as f64);
            let (l, r) = (x.min(y), x.max(y));
            let (first, last) = (((l - a) / h + 1e-3).ceil().max(0.), ((r - a) / h - 1e-3).floor().min(n));
            let k = (((l + r) / 2. - a) / h).round().clamp(first, last.max(first));
            let s = (a + k * h - x) / (y - x);
            (first <= last && s > 1e-4 && s < 1. - 1e-4).then_some(s as f32)
        }).collect();
        if cut.iter().all(Option::is_none) { return Some(Ok(t)) }
        if t.faces() > 1_000_000 { return Some(Err("bending it that far takes over two million triangles; use .fewer(tris=) on it first".into())) }
        let mut at = t.positions.to_vec();
        let mid: Vec<u32> = cut.iter().zip(&e.verts).map(|(c, [p, q])| c.map_or(u32::MAX, |s| { at.push(lerp(t.positions[*p as usize], t.positions[*q as usize], s)); at.len() as u32 - 1 })).collect();
        let uv = t.v2s("uv").expect("plain");
        let (mut tris, mut u, mut of): (Vec<[u32; 3]>, Vec<[f32; 2]>, Vec<u32>) = Default::default();
        for f in 0..t.faces() {
            let v = t.face_verts(f);
            // Its corners and the places on its edges, in turn.
            let c: [(u32, [f32; 2]); 3] = std::array::from_fn(|k| (v[k], uv[f * 3 + k]));
            let m: [Option<(u32, [f32; 2])>; 3] = std::array::from_fn(|k| {
                let i = e.corner_edge[f * 3 + k] as usize;
                let s = cut[i]?;
                let s = if e.verts[i][0] == v[k] { s } else { 1. - s };
                let (p, q) = (c[k].1, c[(k + 1) % 3].1);
                Some((mid[i], [p[0] + (q[0] - p[0]) * s, p[1] + (q[1] - p[1]) * s]))
            });
            let mut put = |x: [(u32, [f32; 2]); 3]| { tris.push(x.map(|x| x.0)); u.extend(x.map(|x| x.1)); of.push(f as u32) };
            match m {
                [None, None, None] => put(c),
                [Some(x), Some(y), Some(z)] => { put([c[0], x, z]); put([x, c[1], y]); put([z, y, c[2]]); put([x, y, z]) }
                _ => {
                    let some = m.iter().flatten().count();
                    // Turned so that the parted edges come first.
                    let k = (0..3).find(|&k| m[k].is_some() && (some == 1 || m[(k + 1) % 3].is_some())).unwrap_or(0);
                    let (p, q, r) = (c[k], c[(k + 1) % 3], c[(k + 2) % 3]);
                    match (m[k], m[(k + 1) % 3]) {
                        (Some(x), Some(y)) => {
                            put([x, q, y]);
                            let d = |a: u32, b: u32| len(sub(at[a as usize], at[b as usize]));
                            if d(x.0, r.0) <= d(p.0, y.0) { put([p, x, r]); put([x, y, r]) } else { put([p, x, y]); put([p, y, r]) }
                        }
                        (Some(x), None) => { put([p, x, r]); put([x, q, r]) }
                        _ => put(c),
                    }
                }
            }
        }
        let mut o = Mesh::from_triangles(at, &tris);
        o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(u)));
        for l in ["wear", "inner"] { o.set_layer(l, Domain::Face, t.layer(l).expect("plain").data.gather(&of)) }
        t = o;
    }
}

/// Bends, twists or tapers along an axis, between two places on it.
fn warp(mut m: Mesh, how: &str, amount: f64, axis: usize, from: Option<f64>, to: Option<f64>) -> Made {
    let (lo, hi) = m.bounds().ok_or("nothing to bend")?;
    let (a, b) = (from.unwrap_or(lo[axis] as f64), to.unwrap_or(hi[axis] as f64));
    if b - a < 1e-9 {
        return Err(format!("{}() has no length along that axis", match how { "arc" => "bend", "narrow" => "taper", _ => "twist" }));
    }
    let (u, v) = ((axis + 1) % 3, (axis + 2) % 3);
    let middle = |k: usize| (lo[k] as f64 + hi[k] as f64) / 2.;
    let at = m.positions.iter().map(|p| {
        let p = p.map(|x| x as f64);
        let t = ((p[axis] - a) / (b - a)).clamp(0., 1.);
        let mut q = p;
        match how {
            // Round an arc, toward the axis after next: a bar along x bends up in z.
            "arc" => {
                let whole = amount.to_radians();
                let r = (b - a) / whole;
                let g = whole * t;
                let over = p[axis] - (a + t * (b - a));
                let side = r - p[v];
                q[axis] = a + side * g.sin() + over * g.cos();
                q[v] = r - side * g.cos() + over * g.sin();
            }
            "screw" | "twist" => {
                let (s, c) = (amount * t).to_radians().sin_cos();
                q[u] = p[u] * c - p[v] * s;
                q[v] = p[u] * s + p[v] * c;
            }
            _ => {
                let k = 1. + (amount - 1.) * t;
                q[u] = middle(u) + (p[u] - middle(u)) * k;
                q[v] = middle(v) + (p[v] - middle(v)) * k;
            }
        }
        q.map(|x| x as f32)
    }).collect();
    let ends = (how == "arc" && amount.abs() > 359.99 && from.is_none() && to.is_none()).then(|| m.positions.iter().map(|p| if p[axis] - lo[axis] < 1e-6 { 1u8 } else if hi[axis] - p[axis] < 1e-6 { 2 } else { 0 }).collect::<Vec<_>>());
    m.positions = Arc::new(at);
    // All the way round its ends are one place: it is a ring, with no wall across it.
    if let Some(ends) = ends {
        let ring = m.select_faces(|f| { let e = ends[m.face_verts(f)[0] as usize]; e == 0 || m.face_verts(f).iter().any(|v| ends[*v as usize] != e) }).weld(2e-6);
        let r = ring.report();
        if ring.faces() < m.faces() && r.open_edges + r.non_manifold_edges + r.flipped_edges == 0 { return Ok(ring) }
    }
    Ok(m)
}

/// Three octaves of smooth noise, about -1 to 1.
pub(crate) fn noise(p: [f64; 3], seed: u64) -> f64 {
    let hash = |x: i64, y: i64, z: i64| -> f64 {
        let mut h = seed ^ (x as u64).wrapping_mul(0x9E37_79B9_7F4A_7C15) ^ (y as u64).wrapping_mul(0xC2B2_AE3D_27D4_EB4F) ^ (z as u64).wrapping_mul(0x1656_67B1_9E37_79F9);
        h = (h ^ (h >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        h = (h ^ (h >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        ((h ^ (h >> 31)) >> 11) as f64 / (1u64 << 53) as f64 * 2. - 1.
    };
    let one = |p: [f64; 3]| -> f64 {
        let i = p.map(|x| x.floor());
        let f: [f64; 3] = std::array::from_fn(|k| { let t = p[k] - i[k]; t * t * t * (t * (t * 6. - 15.) + 10.) });
        let i = i.map(|x| x as i64);
        let mut s = 0.;
        for c in 0..8i64 {
            let o = [c & 1, c >> 1 & 1, c >> 2 & 1];
            let w: f64 = (0..3).map(|k| if o[k] == 1 { f[k] } else { 1. - f[k] }).product();
            s += w * hash(i[0] + o[0], i[1] + o[1], i[2] + o[2]);
        }
        s
    };
    (one(p) + one(p.map(|x| x * 2.03 + 17.1)) * 0.5 + one(p.map(|x| x * 4.1 - 9.7)) * 0.25) / 1.4
}

// ------------------------------------------------------------------ fewer triangles

/// About `tris` triangles, or as few as stay within `error` metres (0: no limit). Points kept
/// are points there were, so what hangs on them stays true.
pub fn fewer(m: &Mesh, tris: usize, error: f32) -> Made {
    // A count is what was asked: seams may go to reach it.
    thinned(m, tris, error, error <= 0.)
}

/// The same by a count, its seams kept: no triangle of a cloth has a corner on another of its pieces.
pub fn fewer_sewn(m: &Mesh, tris: usize) -> Made {
    thinned(m, tris, 0., false)
}

/// A sheet that lies flat by its `uv`, thinned as it lies there by how far that moves and tilts it in the room: none of its
/// triangles is turned over on the flat, as one across a tight fold would be. Where it is sewn it keeps every point.
pub fn fewer_flat(m: &Mesh, tris: usize) -> Made {
    let t = m.triangulate();
    let uv = t.v2s("uv").ok_or("a sheet has no flat shape")?;
    let mut seen: HashMap<(u32, [u32; 2]), u32> = HashMap::new();
    let mut from: Vec<u32> = Vec::new();
    let index: Vec<u32> = (0..t.corners()).map(|c| *seen.entry((t.corner_verts[c], uv[c].map(f32::to_bits))).or_insert_with(|| { from.push(c as u32); from.len() as u32 - 1 })).collect();
    let mut on = vec![0u32; t.vertices()];
    from.iter().for_each(|c| on[t.corner_verts[*c as usize] as usize] += 1);
    let sewn: Vec<bool> = from.iter().map(|c| on[t.corner_verts[*c as usize] as usize] > 1).collect();
    let flat: Vec<V3> = from.iter().map(|c| { let [u, v] = uv[*c as usize]; [u, v, 0.] }).collect();
    // How it is turned counts as well as where it is: along a fold a shine shows a tilt long before a move of the same size.
    const TILT: f32 = 0.006;
    let n = crate::rig::smooth_normals(&t);
    let at: Vec<f32> = from.iter().flat_map(|c| { let v = t.corner_verts[*c as usize] as usize; let (p, n) = (t.positions[v], n[v]); [p[0], p[1], p[2], n[0], n[1], n[2]] }).collect();
    let kept = meshopt::simplify_with_attributes_and_locks_decoder(&index, &flat, &at, &[1., 1., 1., TILT, TILT, TILT], 6 * std::mem::size_of::<f32>(), &sewn, (tris * 3).min(index.len()), f32::MAX, meshopt::SimplifyOptions::ErrorAbsolute, None);
    if kept.is_empty() { return Err("nothing is left after taking triangles away".into()) }
    Ok(pick(&t, &from, &kept))
}

fn thinned(m: &Mesh, tris: usize, error: f32, loose: bool) -> Made {
    let t = m.triangulate();
    // A corner's own point: its place and all it wears.
    let mut seen: HashMap<Vec<u32>, u32> = HashMap::new();
    let mut from: Vec<u32> = Vec::new();
    let index: Vec<u32> = (0..t.corners()).map(|c| {
        let f = c / 3;
        let mut k: Vec<u32> = t.positions[t.corner_verts[c] as usize].map(f32::to_bits).to_vec();
        for l in &t.layers {
            let i = match l.domain { Domain::Corner => c, Domain::Face => f, Domain::Point => t.corner_verts[c] as usize };
            match &l.data {
                Data::F32(v) => k.push(v[i].to_bits()),
                Data::U32(v) => k.push(v[i]),
                Data::V2(v) => k.extend(v[i].map(f32::to_bits)),
                Data::V3(v) => k.extend(v[i].map(f32::to_bits)),
                // The colour's dirt changes point by point: it makes no seam.
                Data::Rgba8(_) => {}
            }
        }
        *seen.entry(k).or_insert_with(|| {
            from.push(c as u32);
            from.len() as u32 - 1
        })
    }).collect();
    let at: Vec<V3> = from.iter().map(|c| t.positions[t.corner_verts[*c as usize] as usize]).collect();
    let mut opts = meshopt::SimplifyOptions::ErrorAbsolute;
    if loose {
        opts |= meshopt::SimplifyOptions::Permissive;
    }
    // Never more than there are: meshopt asserts on it (debug builds of its C stop the process).
    let kept = meshopt::simplify_decoder(&index, &at, (tris * 3).min(index.len()), if error > 0. { error } else { f32::MAX }, opts, None);
    if kept.is_empty() {
        return Err("nothing is left after taking triangles away".into());
    }
    Ok(pick(&t, &from, &kept))
}

/// The triangles `kept` (three each) of points that were corners `from` of `t`, layers and all.
fn pick(t: &Mesh, from: &[u32], kept: &[u32]) -> Mesh {
    let corner: Vec<u32> = kept.iter().map(|i| from[*i as usize]).collect();
    let mut o = Mesh::from_triangles(t.positions.to_vec(), &corner.as_chunks::<3>().0.iter().map(|c| c.map(|c| t.corner_verts[c as usize])).collect::<Vec<_>>());
    let face: Vec<u32> = corner.iter().step_by(3).map(|c| c / 3).collect();
    for l in &t.layers {
        match l.domain {
            Domain::Corner => o.set_layer(&l.name, Domain::Corner, l.data.gather(&corner)),
            Domain::Face => o.set_layer(&l.name, Domain::Face, l.data.gather(&face)),
            Domain::Point => o.set_layer(&l.name, Domain::Point, l.data.clone()),
        }
    }
    o.compact()
}

// ------------------------------------------------------------------ broken pieces

/// A mesh broken in `n`: each piece what lies nearest its own seed, its broken faces marked by
/// `slot` in the `mat` layer. Pieces stand round their own middle; the second value is where.
pub fn shatter(parts: &[Arc<Mesh>], n: usize, seed: u64, along: [f64; 3], slot: u32) -> Result<Vec<(Mesh, V3)>, String> {
    use rayon::prelude::*;
    let mut state = seed ^ 0x5851_F42D_4C95_7F2D;
    let mut next = move || {
        state = state.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = state;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        ((z ^ (z >> 31)) >> 11) as f64 / (1u64 << 53) as f64
    };
    let whole = crate::build::join(parts);
    let (lo, hi) = whole.bounds().ok_or("nothing to break")?;
    let tree = relay_mesh::bvh::Bvh::of(&whole.triangulate());
    let up = unit([0.23, 0.11, 0.96]);
    let in_it = |p: V3| tree.ray(p, up, 1e6).is_some_and(|h| { let t = tree.triangles()[h.tri as usize]; dot(cross(sub(t[1], t[0]), sub(t[2], t[0])), up) > 0. });
    let mut seeds: Vec<V3> = Vec::new();
    for _ in 0..n * 400 {
        if seeds.len() == n {
            break;
        }
        let p: V3 = std::array::from_fn(|k| lo[k] + (hi[k] - lo[k]) * next() as f32);
        if in_it(p) {
            seeds.push(p);
        }
    }
    if seeds.len() < 2 {
        return Err("shatter() found no inside to break: the asset should be closed and thicker than a sheet".into());
    }
    let stretch = along.map(|x| 1. / x.max(1e-3) as f32);
    let tilt: Vec<V3> = (0..seeds.len() * seeds.len()).map(|_| std::array::from_fn(|_| (next() + next() + next() - 1.5) as f32 * 0.2)).collect();
    let mut shop = Shop::default();
    let bodies = parts.iter().map(|p| {
        // Each face takes its own material through the breaks as `inner`, at or under 0; a break's is 1.
        let mut own = Mesh::clone(p);
        own.set_layer("inner", Domain::Face, Data::F32(Arc::new(p.u32s("mat").map_or_else(|| vec![0.; p.faces()], |m| m.iter().map(|s| -(*s as f32)).collect()))));
        // The nails and hoops of a ready-made thing are open where they are sunk in: closed there, and one with what holds them.
        let body = shop.body(&own, false, "a part").or_else(|e| pinholes(&own).ok_or(e).and_then(|m| shop.body(&m, false, "a part")).map(one))?;
        Ok((body, p.u32s("part").and_then(|m| m.first()).copied().unwrap_or(0), p.f32s("rand").and_then(|m| m.first()).copied().unwrap_or(0.)))
    }).collect::<Result<Vec<_>, String>>()?;
    let pieces: Vec<Option<(Mesh, V3)>> = (0..seeds.len()).into_par_iter().map(|i| {
        let mut out = Mesh::new();
        for (body, part, rand) in &bodies {
            let mut b = body.clone();
            for j in 0..seeds.len() {
                if i == j || b.is_empty() {
                    continue;
                }
                let (s, t) = (seeds[i], seeds[j]);
                // Nearest in a space squeezed along the grain, so pieces come out long.
                let d: V3 = std::array::from_fn(|k| (t[k] - s[k]) * stretch[k] * stretch[k]);
                // The two sides of one break share its tilt.
                let lean = tilt[i.min(j) * seeds.len() + i.max(j)];
                let q = unit(d);
                let q = unit(add(q, if i < j { lean } else { mul(lean, -1.) }));
                let o = dot(q, lerp(s, t, 0.5));
                b = b.trim_by_plane(manifold_rust::linalg::Vec3::new(-q[0] as f64, -q[1] as f64, -q[2] as f64), -o as f64);
            }
            if b.is_empty() || b.volume() < 1e-12 {
                continue;
            }
            let Ok(mut m) = shop.mesh(&b) else { continue };
            let n = m.faces();
            let broken: Vec<u32> = m.f32s("inner").expect("made").iter().map(|x| if *x > 0.5 { slot } else { -*x as u32 }).collect();
            box_uv(&mut m, &broken, slot);
            m.set_layer("mat", Domain::Face, Data::U32(Arc::new(broken)));
            m.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![*part; n])));
            m.set_layer("rand", Domain::Face, Data::F32(Arc::new(vec![*rand; n])));
            out.append(&m);
        }
        if out.faces() == 0 {
            return None;
        }
        let (lo, hi) = out.bounds()?;
        let c = lerp(lo, hi, 0.5);
        out.transform(&Xf::translate(c.map(|x| -x as f64)));
        Some((out, c))
    }).collect();
    Ok(pieces.into_iter().flatten().collect())
}

/// A mesh closed where the makers of ready-made things leave it open: over the small rims of nails and rivets, and along
/// the side of a hoop that lies on what it holds. None when it is open as a sheet or a pipe is.
fn pinholes(m: &Mesh) -> Option<Mesh> {
    let mut t = plain(m);
    let (lo, hi) = t.bounds()?;
    let e = Edges::new(&t);
    // Each rim, from corner to corner as its faces run it.
    let mut next: BTreeMap<u32, u32> = BTreeMap::new();
    for i in (0..e.len()).filter(|i| e.kind(&t, *i) == EdgeKind::Open) {
        let c = e.corners_of(i)[0] as usize;
        let r = t.face(e.corner_face[c] as usize);
        let d = if c + 1 == r.end { r.start } else { c + 1 };
        if next.insert(t.corner_verts[d], t.corner_verts[c]).is_some() { return None }
    }
    let (mut uv, mut wear, mut inner) = (t.v2s("uv")?.to_vec(), t.f32s("wear")?.to_vec(), t.f32s("inner")?.to_vec());
    let (mut at, mut tris) = (t.positions.to_vec(), t.tris().collect::<Vec<_>>());
    let mut wide: Vec<Vec<u32>> = Vec::new();
    let mut close = |tri: [u32; 3], own: u32| {
        tris.push(tri);
        uv.extend([[0.; 2]; 3]);
        wear.push(0.);
        inner.push(inner[own as usize]);
    };
    // Of the stuff its first face is of.
    let mut stuff = vec![0u32; at.len()];
    t.corner_verts.iter().zip(e.corner_face.iter()).for_each(|(v, f)| stuff[*v as usize] = *f);
    while let Some((from, mut v)) = next.pop_first() {
        let mut rim = vec![from];
        while v != from { rim.push(v); v = next.remove(&v)?; }
        if rim.len() < 3 { return None }
        let mid = mul(rim.iter().fold([0.; 3], |s, v| add(s, at[*v as usize])), 1. / rim.len() as f32);
        if rim.iter().any(|v| len(sub(at[*v as usize], mid)) > len(sub(hi, lo)) * 0.05) { wide.push(rim); continue }
        at.push(mid);
        for k in 0..rim.len() { close([rim[k], rim[(k + 1) % rim.len()], at.len() as u32 - 1], stuff[from as usize]) }
    }
    // A band is open on the side that lies on what it goes round: from its one rim to its other, if that gives it a thickness.
    while let Some(a) = wide.pop() {
        let mid = |r: &[u32]| mul(r.iter().fold([0.; 3], |s, v| add(s, at[*v as usize])), 1. / r.len() as f32);
        let i = (0..wide.len()).filter(|i| wide[*i].len() == a.len()).min_by(|i, j| len(sub(mid(&wide[*i]), mid(&a))).total_cmp(&len(sub(mid(&wide[*j]), mid(&a)))))?;
        let mut b = wide.swap_remove(i);
        b.reverse();
        let k = (0..b.len()).min_by(|i, j| len(sub(at[b[*i] as usize], at[a[0] as usize])).total_cmp(&len(sub(at[b[*j] as usize], at[a[0] as usize]))))?;
        b.rotate_left(k);
        for k in 0..a.len() {
            let n = (k + 1) % a.len();
            close([a[k], a[n], b[n]], stuff[a[k] as usize]);
            close([a[k], b[n], b[k]], stuff[a[k] as usize]);
        }
    }
    t = Mesh::from_triangles(at, &tris);
    t.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    t.set_layer("wear", Domain::Face, Data::F32(Arc::new(wear)));
    t.set_layer("inner", Domain::Face, Data::F32(Arc::new(inner)));
    // The walls of a pipe that is only a skin would lie on themselves.
    let thin = |t: &Mesh| { let r = t.report(); r.volume <= r.area * 1e-4 };
    (!thin(&t)).then_some(t)
}

/// Lays the UVs of the faces in `slot` by the way each faces, in metres.
fn box_uv(m: &mut Mesh, mats: &[u32], slot: u32) {
    let mut uv = m.v2s("uv").expect("made").to_vec();
    for (f, mat) in mats.iter().enumerate() {
        if *mat == slot {
            let n = m.face_normal(f).map(f32::abs);
            let (a, b) = if n[0] >= n[1] && n[0] >= n[2] { (1, 2) } else if n[1] >= n[2] { (0, 2) } else { (0, 1) };
            for c in m.face(f) {
                let p = m.positions[m.corner_verts[c] as usize];
                uv[c] = [p[a], p[b]];
            }
        }
    }
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
}

/// The files a shape reads, each once.
pub fn files_of<'a>(s: &'a Shape, out: &mut Vec<&'a str>) {
    let Shape::Solid(s) = s else { return };
    match s.as_ref() {
        Solid::File { path, .. } => if !out.contains(&path.as_str()) { out.push(path) },
        Solid::Mix { of, with, .. } => {
            files_of(of, out);
            with.iter().for_each(|w| files_of(w, out));
        }
        Solid::Moved { of, .. } | Solid::Bevel { of, .. } | Solid::Thicken { of, .. } | Solid::Smooth { of, .. } | Solid::Fewer { of, .. } | Solid::Dense { of, .. } | Solid::Warp { of, .. } | Solid::Rough { of, .. } => files_of(of, out),
        Solid::Sculpt(s) => files_of(&s.of, out),
        Solid::Cloth(c) => crate::cloth::files_of_fall(&c.fall, out),
        Solid::Openwork(_) => {}
        Solid::Body(f) => {
            f.base.iter().map(|b| b.path.as_str()).chain(f.weights.as_deref()).for_each(|p| if !out.contains(&p) { out.push(p) });
            f.parts.iter().for_each(|p| files_of(&p.part.shape, out));
        }
        Solid::Model(o) => crate::model::each(o, &mut |s| files_of(s, out)),
    }
}
