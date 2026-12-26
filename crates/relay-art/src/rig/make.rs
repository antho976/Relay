//! A figure's body made from its recipe: bones, grown skin, things worn, weights and face
//! shapes, finished as an asset is. Its clips are [`super::act`]'s.

use super::cover::{self, Faced};
use super::grow::{self, Form, Lump};
use super::math::{euler, Trs};
use super::{globals, hang, hang_on, wear, Figure, Joint, Morph};
use crate::build::Assembled;
use crate::recipe::*;
use crate::solid::Files;
use rayon::prelude::*;
use relay_mesh::math::{add, len, mul, sub, Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

fn fault(at: &Span, message: impl Into<String>) -> RecipeError {
    RecipeError { at: at.clone(), message: message.into(), fix: None }
}

/// A place at rest.
fn spot(f: &Figure, g: &[Trs], s: &Spot) -> Result<V3, String> {
    match s {
        Spot::At(p) => Ok(p.map(|x| x as f32)),
        Spot::On(b) => super::motion::place(f, g, g, b),
    }
}

pub(crate) fn bone(f: &Figure, name: &str) -> Result<usize, String> {
    f.joint(name).ok_or_else(|| {
        let names: Vec<&str> = f.joints.iter().map(|j| j.name.as_str()).collect();
        format!("no bone named {name}{}", crate::nearest(name, &names).map(|n| format!("; did you mean {n}?")).unwrap_or_default())
    })
}

impl Figure {
    /// Only the faces `keep` says, with the points they use.
    pub fn with_faces(&self, keep: impl Fn(usize) -> bool) -> Figure {
        let mut f = self.clone();
        // Which point each was, carried through as a corner layer.
        let mut m = self.mesh.clone();
        m.set_layer("was", Domain::Corner, Data::U32(m.corner_verts.clone()));
        let mut m = m.select_faces(keep);
        let was = m.u32s("was").map(<[u32]>::to_vec).unwrap_or_default();
        let mut to = vec![u32::MAX; self.mesh.vertices()];
        f.skin = vec![hang(Vec::new()); m.vertices()];
        for (v, w) in m.corner_verts.iter().zip(&was) {
            to[*w as usize] = *v;
            f.skin[*v as usize] = self.skin[*w as usize];
        }
        m.layers.retain(|l| l.name != "was");
        f.mesh = m;
        f.morphs.iter_mut().for_each(|x| x.moves = x.moves.iter().filter(|(v, _)| to[*v as usize] != u32::MAX).map(|(v, d)| (to[*v as usize], *d)).collect());
        f.loose = 0;
        f
    }

    /// The same with about `tris` triangles. Points kept are points there were, so weights and
    /// face shapes stay with them.
    pub fn fewer(&self, tris: usize) -> Result<Figure, String> { self.fewer_in(&self.clips, tris) }

    /// The same, by how it goes in clips that may be another's of the same bones.
    pub fn fewer_in(&self, clips: &[super::Clip], tris: usize) -> Result<Figure, String> {
        let poses = self.unlike(clips);
        let mut m = self.mesh.clone();
        // Which point each was, carried through as a corner layer.
        m.set_layer("was", Domain::Corner, Data::U32(m.corner_verts.clone()));
        // Its seams kept as long as that will do: a triangle across two pieces of its paint shows a strip of all that lies between them there.
        let m = crate::solid::fewer_posed(&m, tris, &poses, false)?;
        let m = if m.faces() > tris { crate::solid::fewer(&m, tris, 0.)? } else { m };
        let was = m.u32s("was").ok_or("lost its points")?.to_vec();
        let mut to = std::collections::HashMap::new();
        let mut f = self.clone();
        (f.skin, f.mesh) = (Vec::new(), Mesh::default());
        let (mut at, mut from) = (Vec::new(), Vec::new());
        let corners = was.iter().map(|w| *to.entry(*w).or_insert_with(|| {
            from.push(*w);
            at.push(self.mesh.positions[*w as usize]);
            f.skin.push(self.skin[*w as usize]);
            at.len() as u32 - 1
        })).collect();
        f.mesh = Mesh { corner_verts: Arc::new(corners), positions: Arc::new(at), ..m };
        f.mesh.layers.retain(|l| l.name != "was");
        super::lining::under(&mut f.mesh, &self.mesh, &from, self.dress + self.cut..self.sewn, &poses, super::poke::size(self));
        f.morphs.iter_mut().for_each(|x| {
            x.moves = x.moves.iter().filter_map(|(v, d)| Some((*to.get(v)?, *d))).collect();
            x.moves.sort_by_key(|m| m.0);
        });
        // What thins it takes points in one place for one: a buckle's on a lame would be the lame's.
        super::harness::stiffen(&mut f);
        Ok(f)
    }

    /// Where its points are at a few moments of these clips that are the least alike.
    fn unlike(&self, clips: &[super::Clip]) -> Vec<Vec<V3>> {
        let n = self.mesh.vertices();
        let all: Vec<(&super::Clip, usize)> = clips.iter().filter(|c| c.frames.iter().all(|f| f.len() == self.joints.len())).flat_map(|c| (0..c.frames.len()).step_by(c.frames.len().div_ceil(8).max(1)).map(move |i| (c, i))).collect();
        if n < 2 || all.is_empty() { return Vec::new() }
        let at = |(c, i): (&super::Clip, usize)| self.posed(&c.frames[i], c.morphs.get(i).map_or(&[], |m| m));
        // By how far points of it are from others of it: where all of it goes to is no difference.
        let step = (n / 800).max(1);
        let apart = |p: &[V3]| -> Vec<f32> { (0..n).step_by(step).map(|v| len(sub(p[v], p[(v + n / 3) % n]))).collect() };
        let is: Vec<Vec<f32>> = all.par_iter().map(|m| apart(&at(*m))).collect();
        let mut far = vec![f32::MAX; all.len()];
        let (mut last, mut out) = (apart(&self.mesh.positions), Vec::new());
        for _ in 0..crate::solid::MOST_POSES {
            for (f, x) in far.iter_mut().zip(&is) { *f = f.min(x.iter().zip(&last).map(|(a, b)| (a - b) * (a - b)).sum::<f32>()) }
            let Some(next) = (0..all.len()).max_by(|a, b| far[*a].total_cmp(&far[*b]).then(b.cmp(a))).filter(|i| far[*i] > 1e-6) else { break };
            last = is[next].clone();
            out.push(at(all[next]));
        }
        out
    }

    /// The lines each bone that skin may hang on runs along: to its children, or a little on for the last.
    pub fn lines(&self, not: &[bool]) -> Vec<(u16, Vec<[V3; 2]>)> {
        let g = globals(&self.joints, &self.rest());
        let feet_up = |j: usize| self.joints[j].parent;
        (0..self.joints.len()).filter(|&j| !not[j]).map(|j| {
            let mut l: Vec<[V3; 2]> = (0..self.joints.len()).filter(|&k| self.joints[k].parent == Some(j) && !not[k]).map(|k| [g[j].t, g[k].t]).collect();
            if l.is_empty() {
                let d = feet_up(j).map_or([0.; 3], |p| mul(sub(g[j].t, g[p].t), 0.7));
                l.push([g[j].t, add(g[j].t, d)]);
            }
            (j as u16, l)
        }).collect()
    }
}

/// What holds a part.
enum Holder {
    /// The shapes its skin grew on.
    Grown,
    /// A body made whole: each point's own, found by its place.
    Whole,
    Bone(u16),
    /// What holds the body's skin under it.
    Body,
    Nearest,
    /// A plate, each lame of it by its own bones: which plate it is.
    Lames(usize),
    /// What is mounted on a surface, all of it as the place under its middle goes: where that is.
    Seat(V3),
    /// A shoe or a glove, each point by what it was made with: which of them it is.
    Fitted(usize),
}

/// Bones no skin should hang on: sockets, helpers for the game's own IK, and a root with others under it.
pub fn bare(f: &Figure, sockets: &[String]) -> Vec<bool> {
    f.joints.iter().map(|j| sockets.contains(&j.name) || j.name.starts_with("ik_") || (j.parent.is_none() && f.joints.len() > 1 && ["root", "armature"].contains(&j.name.to_lowercase().as_str()))).collect()
}

/// [`body`], from what is kept when the same was made a moment ago: what falls on a figure, hangs from it or is
/// placed by it each asks for it as it was then.
pub fn stood(r: &FigureRecipe, files: &Files) -> Result<Arc<Figure>, RecipeError> {
    type Held = Vec<([u8; 32], Arc<Figure>)>;
    static HELD: std::sync::Mutex<Held> = std::sync::Mutex::new(Vec::new());
    let mut h = blake3::Hasher::new();
    h.update(serde_json::to_string(r).expect("figure").as_bytes());
    let mut read = Vec::new();
    r.base.iter().map(|b| b.path.as_str()).chain(r.weights.as_deref()).for_each(|p| read.push(p));
    r.parts.iter().for_each(|p| crate::solid::files_of(&p.part.shape, &mut read));
    read.iter().for_each(|p| { h.update(&files.get(*p).map_or([0; 32], |(k, _)| *k)); });
    let key = *h.finalize().as_bytes();
    let held = || HELD.lock().unwrap_or_else(|e| e.into_inner());
    if let Some(f) = { let mut h = held(); h.iter().position(|(k, _)| *k == key).map(|i| { let e = h.remove(i); h.push(e.clone()); e.1 }) } { return Ok(f) }
    // Made without holding the others up; two at once make it twice, which harms nothing.
    let disk = crate::tex::shelf::disk().map(|d| (d, *blake3::Hasher::new().update(crate::cache::ENGINE_VERSION.as_bytes()).update(&key).finalize().as_bytes()));
    let f = match disk.as_ref().and_then(|(d, k)| crate::shelf::thing::<Figure>(d, "stood", k)) {
        Some(f) => Arc::new(f),
        None => {
            let from = std::time::Instant::now();
            let f = Arc::new(body(r, files)?);
            if let Some((d, k)) = disk.filter(|_| crate::shelf::long(from) && f.whole_on_disk()) { let f = f.clone(); crate::shelf::later(move || crate::shelf::put_thing(&d, "stood", &k, &*f)) }
            f
        }
    };
    let mut h = held();
    if h.len() >= 6 { h.remove(0); }
    h.push((key, f.clone()));
    Ok(f)
}

/// What is wrong with a thing larger both ways than the body that has it: a lock of hair a metre wide, a brooch in
/// centimetres. Said before all of it is dressed, painted and moved.
fn vast(m: &Mesh, body: &Mesh) -> Option<String> {
    let size = |m: &Mesh| m.bounds().map(|(a, b)| { let mut s: [f32; 3] = std::array::from_fn(|k| b[k] - a[k]); s.sort_by(|a, b| b.total_cmp(a)); s });
    let (own, tall) = (size(m)?, size(body)?[0]);
    (body.faces() > 0 && own[1] > 1.25 * tall).then(|| format!("it is {:.2} by {:.2} by {:.2} m, larger than the whole body, {tall:.2} m: a recipe is in metres (a lock of hair is .01 wide), and what the body only stands by is an asset of its own", own[0], own[1], own[2]))
}

pub fn body(r: &FigureRecipe, files: &Files) -> Result<Figure, RecipeError> {
    let mut clock = crate::now::clock("body");
    // For a quick look what is under a garment is pressed under it, and not let fall there once more.
    let quick = r.draft == crate::recipe::Draft::Is;
    let mut falls: Vec<&crate::recipe::Fall> = Vec::new();
    for f in r.parts.iter().filter_map(|w| crate::cloth::fall_of(&w.part.shape)) { if !falls.contains(&f) { falls.push(f) } }
    crate::cloth::ahead(&falls, files);
    let mut f = match &r.base {
        Some(b) => {
            let (_, base) = files.get(&b.path).ok_or_else(|| fault(&b.span, format!("{} was not read", b.path)))?;
            let mut f = (**base).clone();
            if b.turn != 0. || b.scale != 1. {
                f = f.turned(b.turn as f32, b.scale as f32);
            }
            if !b.clips {
                f.clips.clear();
            }
            if !b.drop.is_empty() {
                let mut slots = Vec::new();
                for d in &b.drop {
                    slots.push(f.mats.iter().position(|m| m == d).ok_or_else(|| fault(&b.span, format!("{} has no material {d}; it has {}", b.path, f.mats.join(", "))))? as u32);
                }
                let mat = f.mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_default();
                f = f.with_faces(|t| !slots.contains(&mat[t]));
            }
            f.name = r.name.clone();
            f
        }
        None => Figure { name: r.name.clone(), ..Default::default() },
    };
    clock.at("falls, base");
    // ---- bones
    for b in &r.bones {
        if f.joint(&b.name).is_some() {
            return Err(fault(&b.span, format!("there is already a bone named {}", b.name)));
        }
        let g = globals(&f.joints, &f.rest());
        let say = |e: String| fault(&b.span, e);
        let parent = b.parent.as_deref().map(|p| bone(&f, p)).transpose().map_err(say)?;
        if parent.is_none() && !f.joints.is_empty() {
            return Err(fault(&b.span, format!("{} needs a parent: a figure has one root, {}", b.name, f.joints[0].name)));
        }
        let here = Trs { t: spot(&f, &g, &b.at).map_err(say)?, r: euler(b.rot), s: [1.; 3] };
        f.joints.push(Joint { name: b.name.clone(), parent, rest: parent.map_or(here, |p| here.from(&g[p])) });
    }
    if f.joints.is_empty() {
        f.joints.push(Joint { name: "root".into(), parent: None, rest: Trs::HERE });
    }
    let g = globals(&f.joints, &f.rest());
    let sockets: Vec<String> = r.bones.iter().filter(|b| b.socket).map(|b| b.name.clone()).collect();
    let not = bare(&f, &sockets);
    clock.at("bones");
    // ---- what it is made of
    let mut mats: Vec<String> = Vec::new();
    let mut slot = |m: &str| -> u32 {
        mats.iter().position(|x| x == m).unwrap_or_else(|| { mats.push(m.to_string()); mats.len() - 1 }) as u32
    };
    let mut meshes: Vec<Mesh> = Vec::new();
    let mut holders: Vec<Holder> = Vec::new();
    let mut lumps: Vec<Lump> = Vec::new();
    // A material is of the shape that names it, not of all there are: the others have the first's, or are skin.
    let rest = r.lumps.first().filter(|_| r.human.is_none() && r.lumps.iter().any(|l| l.mat.is_some())).map(|l| l.mat.as_deref().unwrap_or("Skin"));
    for l in &r.lumps {
        let say = |e: String| fault(&l.span, e);
        let a = spot(&f, &g, &l.a).map_err(say)?;
        let named = |s: &Spot| match s { Spot::On(b) => Some(b.split('+').next().unwrap_or(b).to_string()), Spot::At(_) => None };
        // The bone it starts from holds it, unless it says another.
        let held = l.bone.clone().or_else(|| named(&l.a));
        let j = match held {
            Some(b) => bone(&f, &b).map_err(say)?,
            None if l.hollow => 0,
            None => return Err(fault(&l.span, "say which bone holds it: bone=\"spine_01\", or start it from one")),
        };
        let r = l.r.map(|x| x as f32);
        let form = match &l.b {
            Some(b) => Form::Bar { a, b: spot(&f, &g, b).map_err(say)?, ra: r[0], rb: r[1] },
            None => Form::Egg { at: a, r, turn: grow::rows(l.rot) },
        };
        let mat = l.mat.as_deref().or(rest.filter(|_| !l.hollow)).map_or(u32::MAX, &mut slot);
        lumps.push(Lump { form, bone: j as u16, mat, melt: l.melt as f32, hollow: l.hollow });
    }
    let person = match (&r.human, &r.beast) {
        (Some(h), _) => Some(super::human::figure::groups(h, r, &f, &lumps, &mut slot).map_err(|e| fault(&r.span, e))?),
        (_, Some(b)) => Some(super::human::figure::beast(b, r, &f, &lumps, &mut slot).map_err(|e| fault(&r.span, e))?),
        _ => None,
    };
    if let (Some(w), Some(b)) = (&person, &r.beast) {
        f.fluff = super::beast::coat::Hide::new(b).map_err(|e| fault(&r.span, e))?.fluff(&w.human.parts[0].at, &w.human.parts[0].tris);
    }
    if let Some(w) = &person {
        for (k, m) in w.meshes.iter().enumerate() {
            let mut m = m.clone();
            m.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![k as u32; m.faces()])));
            meshes.push(m);
            holders.push(Holder::Whole);
        }
    }
    // A leg of few long faces cannot bend with a boot that lies on it: up to where that ends it gets more.
    let near = r.shoes.iter().filter_map(super::shoe::close).reduce(f32::max).and_then(|high| {
        let at = |n: &str| Some(g[f.joints.iter().position(|j| super::moved::plain(&j.name) == n)?].t);
        let (foot, knee, hip) = (at("foot_l")?, at("calf_l")?, at("thigh_l")?);
        let top = if high > 1. { knee[2] + (hip[2] - knee[2]) * (high - 1.).min(0.9) } else { foot[2] + (knee[2] - foot[2]) * high };
        // As long as the leg is along itself: by how high it stands, one that lies down has no length.
        let leg = len(sub(hip, knee)) + len(sub(knee, foot));
        (leg > 0.).then_some((top + 0.06 * leg, 0.03 * leg))
    });
    if let Some((top, long)) = near.filter(|_| f.mesh.faces() > 0) {
        let (m, between) = grow::finer(&f.mesh, top, long);
        for &[a, b] in &between {
            let mut w: Vec<(u16, f32)> = f.skin[a as usize].iter().map(|x| (x.0, x.1 / 2.)).collect();
            for x in f.skin[b as usize] { match w.iter_mut().find(|y| y.0 == x.0) { Some(y) => y.1 += x.1 / 2., None => w.push((x.0, x.1 / 2.)) } }
            f.skin.push(super::hang(w));
        }
        // And a smile or a fuller calf moves a new point as it does the two it is between.
        let first = f.mesh.vertices() as u32;
        for s in &mut f.morphs {
            let mut by: std::collections::HashMap<u32, V3> = s.moves.iter().copied().collect();
            for (v, [a, b]) in (first..).zip(&between) {
                let of = |v: &u32| by.get(v).copied().unwrap_or_default();
                let d = mul(add(of(a), of(b)), 0.5);
                if d != [0.; 3] { by.insert(v, d); s.moves.push((v, d)) }
            }
        }
        f.mesh = m;
    }
    let usual = GrowRecipe { cell: 0., soft: 1, tris: 20_000, span: r.span.clone() };
    if let Some(gr) = r.grow.as_ref().or((!lumps.is_empty()).then_some(&usual)).filter(|_| person.is_none()) {
        let at = &gr.span;
        // Fine enough for the thinnest shape, by itself.
        let thin = lumps.iter().filter(|l| !l.hollow).map(|l| match &l.form { Form::Bar { ra, rb, .. } => ra.max(*rb), Form::Egg { r, .. } => r.iter().copied().fold(f32::MAX, f32::min) }).fold(f32::MAX, f32::min);
        let cell = if gr.cell > 0. { gr.cell as f32 } else { (thin * 0.6).clamp(0.004, 0.02) };
        let grown = grow::grow(&lumps, cell, gr.soft).map_err(|e| fault(at, e))?;
        if grown.dropped > 0 {
            f.notes.push(format!("{} loose bits of skin were left out; shapes that should touch do not", grown.dropped));
        }
        // A shape thinner than the grid is a gap in the skin, or not there at all.
        if let Some((k, _)) = grown.lost.iter().find(|x| x.1 >= 1.) {
            let more = grown.lost.iter().filter(|x| x.1 >= 1.).count() - 1;
            let need = grown.lost.iter().map(|x| lumps[x.0].form.thin()).fold(f32::MAX, f32::min) * 1.3;
            return Err(RecipeError { at: r.lumps[*k].span.clone(), message: format!("the shape on {} is {:.1} mm thick, too thin for a skin whose points are {:.1} mm apart: none of it is there{}", f.joints[lumps[*k].bone as usize].name, 2e3 * lumps[*k].form.thin(), 1e3 * cell, if more > 0 { format!(", nor of {more} others") } else { String::new() }),
                fix: Some(format!("grow({:.4}), or make it thicker", need.max(0.0005))) });
        }
        if !grown.lost.is_empty() {
            let mut names: Vec<&str> = grown.lost.iter().map(|x| f.joints[lumps[x.0].bone as usize].name.as_str()).collect();
            names.dedup();
            let need = grown.lost.iter().map(|x| lumps[x.0].form.thin()).fold(f32::MAX, f32::min) * 1.3;
            f.notes.push(format!("the skin has gaps where shapes are thinner than its points are apart, on {}: grow({need:.4})", names.join(", ")));
        }
        let mut m = grown.mesh;
        if gr.tris > 0 {
            m = crate::solid::fewer(&m, gr.tris as usize, 0.).map_err(|e| fault(at, e))?;
        }
        if let Some((top, long)) = near { m = grow::finer(&m, top, long).0 }
        let n = m.faces();
        let own = m.u32s("mat").map(<[u32]>::to_vec).unwrap_or_default();
        let any = lumps.iter().position(|l| l.mat != u32::MAX);
        if any.is_none() {
            slot("Skin");
        }
        crate::shapes::lay_box_uv(&mut m, 0, 1., (0., 0.));
        m.set_layer("mat", Domain::Face, Data::U32(Arc::new(own)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; n])));
        m.set_layer("rand", Domain::Face, Data::F32(Arc::new(vec![0.; n])));
        m.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![0; n])));
        meshes.push(m);
        holders.push(Holder::Grown);
    }
    let grown = !lumps.is_empty() || person.is_some();
    clock.at("what it is made of");
    // ---- clothes, cut from the skin there is
    let under: Option<Figure> = if f.mesh.faces() > 0 {
        Some(Figure { mesh: f.mesh.clone(), skin: f.skin.clone(), ..Default::default() })
    } else if let (Some(w), Some(m)) = (&person, meshes.first()) {
        Some(Figure { mesh: m.clone(), skin: m.positions.iter().map(|p| w.held(*p)).collect(), ..Default::default() })
    } else {
        meshes.first().filter(|_| grown).map(|m| Figure { skin: grow::soften(m, grow::held(&lumps, &m.positions), 3).into_iter().map(|w| hang_on(w, 4)).collect(), mesh: m.triangulate(), ..Default::default() })
    };
    f.bare = under.as_ref().map(|u| Arc::new(Figure { mesh: u.mesh.clone(), skin: u.skin.clone(), mats: f.mats.clone(), ..Default::default() }));
    let mut hidden: Vec<f32> = Vec::new();
    let mut fine: Vec<(u32, String, Mesh)> = Vec::new();
    // Armour and fittings of several stuffs, whole: what a game gets of them is light.
    let few = crate::forge::light::wanted(r);
    let mut whole: Vec<(u32, Mesh)> = Vec::new();
    // Folds under a suit of armour are seen in its gaps: its pictures hold them.
    let under_plates = few && r.plates.len() > 8;
    for c in &r.clothes {
        let say = |e: String| fault(&c.span, e);
        let Some(u) = &under else { return Err(say("wear() needs a body: grown muscles or a base()".into())) };
        let u = wear::Under { mesh: &u.mesh, skin: &u.skin };
        let on = wear::clothed(&f, &c.bones).map_err(say)?;
        let s = wear::inside(&f, &g, &u, &on);
        let k = meshes.len() as u32;
        let mut m = match &c.creases {
            None => wear::cut(&u, &s, c.out as f32, c.soft),
            Some(w) => {
                let (light, whole, beside) = wear::creased(&u, &s, c.out as f32, c.soft, &f, &super::crease::Ask { folds: w.much as f32, wide: w.wide as f32, out: c.out as f32, fine: if under_plates && w.fine == 1 { 0 } else { w.fine }, seams: &w.seams, pulls: &w.pulls });
                fine.push((k, c.mat.clone(), whole));
                if !beside.is_empty() { f.notes.push(format!("{}: beside it, so they do nothing: pulls= {}", c.mat, beside.iter().map(|k| format!("line {}", k + 1)).collect::<Vec<_>>().join(", "))) }
                light
            }
        };
        if let Some(l) = super::rings::wanted(c, r.plates.len()).then(|| super::rings::of(&m, c.out as f32)).flatten() {
            m.append(&l);
            // Its pictures are made with them.
            if let Some(x) = fine.last_mut().filter(|x| x.0 == k) { x.2.append(&super::rings::lit(l)) }
        }
        let n = m.faces();
        if n == 0 {
            return Err(say(format!("{} covers no skin: none hangs on {}", c.mat, c.bones.join(", "))));
        }
        crate::shapes::lay_box_uv(&mut m, 0, 1., (0., 0.));
        for (name, layer) in [("mat", Data::U32(Arc::new(vec![slot(&c.mat); n]))), ("wear", Data::F32(Arc::new(vec![0.; n]))), ("rand", Data::F32(Arc::new(vec![0.; n]))), ("part", Data::U32(Arc::new(vec![k; n])))] {
            m.set_layer(name, Domain::Face, layer);
        }
        meshes.push(m);
        holders.push(Holder::Body);
        if c.hide {
            hidden.resize(s.len(), -0.5);
            hidden.iter_mut().zip(&s).for_each(|(h, s)| *h = h.max(*s));
        }
    }
    f.dress = (meshes.len() - r.clothes.len()) as u32;
    f.cut = (r.clothes.len() + r.panels.len()) as u32;
    clock.at("clothes");
    // ---- panels and cords, each over the clothes and those before it
    let clothes = meshes.len() - r.clothes.len();
    let mut solids: Vec<(String, Mesh, u16)> = Vec::new();
    let mut laid_on: Vec<Option<usize>> = vec![None; r.clothes.len()];
    for p in &r.panels {
        let say = |e: String| fault(&p.span, format!("{}: {e}", p.name));
        let Some(u) = &under else { return Err(say("a panel needs a body: human(), grown muscles or a base()".into())) };
        let own = slot(&p.mat);
        let trim = p.trim.as_deref().map_or(own, &mut slot);
        // On a solid that a bone holds, a helmet: that is its skin, and what lies on it already is under it.
        let solid = p.on.as_ref().map(|name| {
            if let Some(s) = solids.iter().position(|s: &(String, Mesh, u16)| s.0 == *name) { return Ok(s) }
            let w = r.parts.iter().find(|w| w.part.mat == *name).ok_or_else(|| format!("there is no part of {name} to lie on: on= is the material of a solid added with bone="))?;
            let held = w.bone.as_deref().filter(|b| !["body", "auto"].contains(b)).ok_or_else(|| format!("{name} is not held by one bone: add it with bone="))?;
            let mut part = w.part.clone();
            if let Some(s) = &w.on {
                if super::mount::is(s) { return Err(format!("{name} is mounted on a surface: on= is for a solid put at a bone")) }
                part.xf = Xf::at_rot(spot(&f, &g, s)?.map(|x| x as f64), [0.; 3]).then_after(&part.xf);
            }
            let m = crate::shapes::part_mesh(&part, &r.name, 0, 0, 0, files)?.triangulate();
            solids.push((name.clone(), relay_mesh::Mesh::from_triangles(m.positions.to_vec(), &m.tris().collect::<Vec<_>>()), bone(&f, held)? as u16));
            Ok(solids.len() - 1)
        }).transpose().map_err(say)?;
        let below: Vec<&Mesh> = meshes[clothes..].iter().zip(&laid_on).filter(|(_, on)| **on == solid).map(|(m, _)| m).collect();
        let skin = solid.map_or(&u.mesh, |s| &solids[s].1);
        let mut m = super::panel::make(p, &wear::Under { mesh: skin, skin: &u.skin }, &below, own, trim).map_err(say)?;
        crate::shapes::lay_box_uv(&mut m, 0, 1., (0., 0.));
        m.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![meshes.len() as u32; m.faces()])));
        meshes.push(m);
        holders.push(solid.map_or(Holder::Body, |s| Holder::Bone(solids[s].2)));
        laid_on.push(solid);
    }
    if !hidden.is_empty() {
        // Well inside a hem, so no gap shows.
        if f.mesh.faces() > 0 {
            let m = f.mesh.clone();
            f = f.with_faces(|t| !m.face_verts(t).iter().all(|v| hidden[*v as usize] > 0.25));
        } else if let Some(m) = meshes.first_mut() {
            let was = m.clone();
            *m = was.select_faces(|t| !was.face_verts(t).iter().all(|v| hidden[*v as usize] > 0.25));
        }
    }
    clock.at("panels and cords");
    // ---- gloves, and shoes on the bare foot; a sole goes under it, and all is lifted by that at the very end
    let mut fits: Vec<super::fitted::Fitted> = Vec::new();
    for s in &r.shoes {
        let say = |e: String| fault(&s.span, format!("shoes(): {e}"));
        let Some(u) = &under else { return Err(say("they need a body: human(), grown muscles or a base()".into())) };
        let (pair, lift, arches) = super::shoe::make(s, &f, &g, &[u], &mut slot).map_err(say)?;
        if f.pitch != 0. { return Err(say("it stands in high heels already: put shoes on the body as it was before them".into())) }
        f.lift = f.lift.max(lift);
        if !arches.is_empty() { f.high = lift }
        f.pitch = arches.iter().map(|a| a.turn.to_degrees()).sum::<f32>() / arches.len().max(1) as f32;
        f.arches = arches;
        // Trousers go into what is high also when it was on before them.
        fits.extend(pair.into_iter().map(|one| {
            let is = |k: usize, of: &[&str]| r.parts.get(k).is_some_and(|w| crate::cloth::kind(&w.part.shape).is_some_and(|n| of.contains(&n.as_str())));
            // What ends far over a boot may be put on between them, and what goes down to it may not: it would go in too.
            let most = (one.after..r.parts.len()).find(|k| is(*k, &["trousers"])).filter(|k| (one.after..*k).all(|i| !crate::cloth::worn(&r.parts[i].part.shape) || is(i, &["shirt", "tshirt", "jacket", "vest", "cowl", "shawl", "shorts"])));
            // Asked for in words and not done: said, not passed over.
            if s.tuck == Some(true) && one.name.ends_with("_l") && !(one.tucks && (most.is_some() || (0..one.after).any(|k| is(k, &["trousers"])))) {
                f.notes.push(if !one.tucks { format!("shoes({:?}, tuck=True): these are too low to put trousers into; ask for a higher pair, as riding, or high=", s.kind) }
                    else if (0..r.parts.len()).any(|k| is(k, &["trousers"])) { "shoes(tuck=True) did not take the trousers in: a coat or a dress was put on between the two; add the trousers before it".into() }
                    else { "shoes(tuck=True) has nothing to take in: add cloth.wear(\"trousers\") to the figure".into() });
            }
            super::fitted::Fitted { after: if one.tucks { most.map_or(one.after, |k| k + 1) } else { one.after }, ..one }
        }));
    }
    for s in &r.gloves {
        let say = |e: String| fault(&s.span, format!("gloves(): {e}"));
        let Some(u) = &under else { return Err(say("they need a body: human(), grown muscles or a base()".into())) };
        fits.extend(super::glove::make(s, &f, &g, u, &mut slot).map_err(say)?);
    }
    for (i, one) in fits.iter_mut().enumerate() {
        one.mesh.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![meshes.len() as u32; one.mesh.faces()])));
        holders.push(Holder::Fitted(i));
        meshes.push(std::mem::take(&mut one.mesh));
    }
    let shod = meshes.len() - fits.len();
    clock.at("gloves");
    // ---- plates: over the skin, the clothes and what was worn before each
    let mut plates: Vec<(usize, super::plate::Made)> = Vec::new();
    if !r.plates.is_empty() {
        let everyone: Vec<Option<u16>> = (0..f.joints.len() as u16).map(Some).collect();
        let on = |m: &Mesh, u: &Figure| Figure { skin: grow::copied(&m.positions, u, &everyone).into_iter().map(|w| hang_on(w, 4)).collect(), mesh: m.clone(), ..Default::default() };
        // The whole skin, what is hidden of it too: a plate over a hidden chest is as far out as over a bare one.
        let mut below: Vec<Figure> = Vec::new();
        let mut lent: Vec<(usize, Vec<(usize, usize)>)> = Vec::new();
        if let Some(u) = &under {
            below.extend(meshes.iter().zip(&holders).filter(|(_, h)| matches!(h, Holder::Body | Holder::Fitted(_))).map(|(m, _)| on(&m.triangulate(), u)));
        }
        let mut worn: Vec<Option<Figure>> = r.parts.iter().map(|_| None).collect();
        let (mut slots, mut straps) = (Vec::new(), Vec::new());
        for p in &r.plates {
            let say = |e: String| fault(&p.span, format!("{}: {e}", p.name));
            let Some(u) = &under else { return Err(say("a plate needs a body: human(), grown muscles or a base()".into())) };
            for (i, w) in r.parts.iter().enumerate().take(p.after) {
                if worn[i].is_none() && crate::cloth::worn(&w.part.shape) && !crate::cloth::is_cord(&w.part.shape) {
                    let m = crate::shapes::part_mesh(&w.part, &r.name, 0, 0, 0, files).map_err(|e| fault(&w.part.span, format!("{}: {e}", w.part.mat)))?;
                    worn[i] = Some(on(&m.triangulate(), u));
                }
            }
            let own = slot(&p.mat);
            slots.push((own, p.trim.as_deref().map_or(own, &mut slot)));
            straps.push(p.straps.as_ref().map(|s| slot(&s.mat)));
        }
        let body: Vec<&Figure> = under.iter().chain(&below).collect();
        // Under what is strapped over them clothes lie flat; what hangs from a belt hangs over them as they fall.
        let tight: Vec<Option<Figure>> = if worn.iter().all(Option::is_none) { Vec::new() } else {
            let skin = relay_mesh::bvh::Bvh::new(body.iter().flat_map(|u| u.mesh.tris().map(|t| t.map(|v| u.mesh.positions[v as usize])).collect::<Vec<_>>()).collect());
            worn.iter().map(|w| w.as_ref().map(|w| { let mut t = w.clone(); t.mesh.positions = Arc::new(super::press::drawn(&w.mesh.positions, &skin, 0.007 * crate::star_plate::size(r) as f32)); t })).collect()
        };
        let all = super::plates::made(r, &f, &g, &body, [&worn, &tight], &slots, few).map_err(|(i, e)| fault(&r.plates[i].span, format!("{}: {e}", r.plates[i].name)))?;
        for (i, (p, mut made)) in r.plates.iter().zip(all).enumerate() {
            let say = |e: String| fault(&p.span, format!("{}: {e}", p.name));
            let skins: Vec<&Figure> = body.iter().copied().chain(if p.hang { &worn } else { &tight }.iter().take(p.after).flatten()).collect();
            let k = meshes.len() as u32;
            let n = made.mesh.faces();
            made.mesh.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![k; n])));
            if made.through.0 > 0.0005 {
                let [x, y, z] = made.through.1;
                f.notes.push(format!("{}: what is under it comes {:.1} mm through it at ({x:.2}, {y:.2}, {z:.2}): a larger out= or a higher stiff=", p.name, made.through.0 * 1000.));
            }
            if let Some(strap) = straps[i] {
                // Round what the lame it is on goes with: a pauldron's goes round the arm, and not over the back beside it.
                let round: Vec<String> = p.over.iter().filter(|o| p.hold[1].iter().any(|h| h.0 == **o)).cloned().collect();
                let on = super::wear::bones(&f, if round.is_empty() { &p.over } else { &round }).map_err(say)?;
                let of = |u: &Figure, v: u32| u.skin[v as usize].iter().max_by(|a, b| a.1.total_cmp(&b.1)).is_some_and(|x| x.1 > 0. && on[x.0 as usize].is_some());
                let near: Vec<[V3; 3]> = skins.iter().flat_map(|u| u.mesh.tris().filter(|t| t.iter().all(|v| of(u, *v))).map(|t| t.map(|v| u.mesh.positions[v as usize])).collect::<Vec<_>>()).collect();
                let before: Vec<(&str, &super::plate::Made)> = plates.iter().map(|(i, m)| (r.plates[*i].name.as_str(), m)).collect();
                let mats = [strap, slots[i].1];
                if let Some(mut s) = super::strap::make(p, &made, &before, r.plates.iter().any(|p| p.name == "gorget"), near, crate::star_plate::size(r) as f32, mats) {
                    s.mesh.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![k; s.mesh.faces()])));
                    made.mesh.append(&s.mesh);
                    if let Some(l) = &mut made.light {
                        let less = crate::forge::light::fewer(&s.mesh, crate::forge::light::OFF);
                        // Its rivets are the plate's own part: its pictures find them there.
                        let [_, gone] = crate::forge::light::laid(&[&s.mesh], &[&less], &[true]).remove(0);
                        l.append(&less.select_faces(|t| !gone[t]));
                    }
                    lent.push((plates.len(), s.other));
                }
            }
            holders.push(Holder::Lames(plates.len()));
            let own = std::mem::take(&mut made.mesh);
            meshes.push(match made.light.take() {
                Some(mut l) => {
                    crate::shapes::lay_box_uv(&mut l, 0, 1., (0., 0.));
                    l.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![k; l.faces()])));
                    whole.push((k, own));
                    l
                }
                None => own,
            });
            plates.push((plates.len(), made));
        }
        // Then the bones that carry them; what hangs on the edge of another hangs from it.
        let mut last: Vec<(String, usize)> = Vec::new();
        for (p, (_, made)) in r.plates.iter().zip(&mut plates) {
            let from = if p.hang { last.iter().rev().find(|(n, _)| p.above.contains(n)).map(|x| x.1) } else { None };
            made.lames = super::harness::add_to(&mut f, &p.name, &made.lames, &made.frames, p.hang, from);
            if p.hang { last.push((p.name.clone(), f.joints.len() - 1)) }
        }
        // What turns over the end of another plate stays over it.
        for i in 0..plates.len() {
            let made = &plates[i].1;
            let Some((at, frame)) = made.lames.last().zip(made.frames.get(made.lames.len() - 1)).filter(|_| !r.plates[i].hang) else { continue };
            for (_, (_, other)) in plates.iter().enumerate().take(i).filter(|(o, x)| r.plates[i].above.contains(&r.plates[*o].name) && x.1.lames.len() == 1) {
                super::harness::over_edge(&mut f, at[0].0 as usize, frame, other.lames[0][0].0 as usize, &other.outer);
            }
        }
        // A strap that begins on another plate goes with that one there.
        for (p, on) in lent { for (q, l) in on { let h = plates[q].1.lames[l].clone(); plates[p].1.lames.push(h) } }
    }
    // Garments that fell, each with where its edges are: they move as the skin under them does.
    let first = meshes.len();
    f.sewn = first as u32;
    let mut worn: Vec<Option<crate::cloth::Sewn>> = meshes.iter().map(|_| None).collect();
    let mut p_xf: Vec<Xf> = Vec::new();
    // All there is so far, for what is mounted on it; made again when more has come.
    let mut ground: Option<(usize, relay_mesh::bvh::Bvh, Vec<usize>)> = None;
    // Buttons, a belt and a cord go with the garment they are of, and swing if it does.
    let falls = |k: usize| crate::cloth::fall_of(&r.parts[k].part.shape);
    let swing_of: Vec<Option<Swing>> = (0..r.parts.len()).map(|k| r.parts[k].swing.or_else(|| {
        let of = falls(k).filter(|_| crate::cloth::is_cord(&r.parts[k].part.shape))?;
        r.parts.iter().enumerate().find(|(i, w)| w.swing.is_some() && falls(*i) == Some(of)).and_then(|(_, w)| w.swing)
    })).collect();
    // Each garment within those over it, before it is thinned and anything is sewn on it: by its part, the innermost first.
    let bare = f.mesh.tris().map(|t| t.map(|v| f.mesh.positions[v as usize])).chain(meshes[..shod].iter().flat_map(|m| { let m = m.triangulate(); let t: Vec<_> = m.tris().map(|t| t.map(|v| m.positions[v as usize])).collect(); t })).collect();
    let skin_under = relay_mesh::bvh::Bvh::new(bare);
    type Sheets = Vec<(usize, super::press::Layer)>;
    // A belt draws in the garment it is of, before that is laid within what is over it.
    // So far under a waistband what is tucked in is kept, for a back that bends.
    const TAIL: f32 = 0.11;
    // A dress with a wide skirt is one gathered at its waist, by a tape within.
    const TAPE: f32 = 0.018;
    let gown = |k: usize| crate::cloth::kind(&r.parts[k].part.shape).is_some_and(|n| n == "dress") && matches!(falls(k).map(|f| &f.cut), Some(Cut::Wear(w)) if w.skirt.is_some_and(|s| s >= 0.4) && w.open.is_none() && w.fit.is_none_or(|f| f.straight < 1.));
    let belt_on = |k: usize| r.parts.iter().find_map(|o| crate::cloth::belt_of(&o.part.shape).filter(|_| crate::cloth::fall_of(&o.part.shape).is_some_and(|f| falls(k) == Some(f)))).map(|w| w as f32).or_else(|| gown(k).then_some(TAPE))
        .filter(|_| !crate::cloth::kind(&r.parts[k].part.shape).is_some_and(|n| ["trousers", "shorts", "skirt", "kilt"].contains(&n.as_str())));
    let cinched = |l: &mut super::press::Layer, under: usize, w: f32, gown: bool| -> bool {
        let at = |n: &str| f.joints.iter().position(|j| super::moved::plain(&j.name) == n).map(|j| g[j].t);
        let (Some(spine), Some(neck), Some(foot)) = (at("spine_01"), at("neck_01"), at("foot_l")) else { return false };
        // Where the belt itself goes (cloth::trim).
        let size = ((neck[2] - foot[2]) / 1.4).clamp(0.2, 4.);
        super::cinch::drawn(l, &skin_under, [spine[0], spine[1], spine[2] + 0.03 * size], w, size, 0.0038 * under as f32, gown)
    };
    let belted: Vec<usize>;
    let mut only: Option<(usize, Arc<Vec<V3>>)> = None;
    let (layers, sheets): (Sheets, Sheets) = {
        let held = |w: &crate::recipe::Worn| w.on.is_none() && w.part.xf == Xf::IDENTITY && matches!(w.bone.as_deref(), None | Some("body" | "auto"));
        let own: Vec<usize> = (0..r.parts.len()).filter(|k| held(&r.parts[*k]) && matches!(falls(*k).map(|f| &f.cut), Some(Cut::Wear(_))) && crate::cloth::worn(&r.parts[*k].part.shape) && !crate::cloth::is_cord(&r.parts[*k].part.shape)
            // What is wound round a neck is laid over what is there, and presses nothing: it is a ring with an open middle, that has no inside.
            && !crate::cloth::kind(&r.parts[*k].part.shape).is_some_and(|n| n.starts_with("neck"))).collect();
        let sheet = |k: &usize| {
            let s = crate::cloth::sewn(&r.parts[*k].part.shape, files);
            super::press::Layer { from: swing_of[*k].map_or(f32::MIN, |_| super::swing::hips(&s, &f).0), at: s.points.iter().map(|p| p.0).collect(), arm: s.points.iter().map(|p| p.1).collect(), tris: s.tris, thick: s.t }
        };
        // A single one has none over it, but plates may be strapped over that.
        let alone = if own.len() == 1 && r.plates.iter().any(|p| p.after > own[0]) { vec![(own[0], sheet(&own[0]))] } else { Vec::new() };
        if let [k] = own[..] { if let Some(w) = belt_on(k) { let mut l = sheet(&k); if cinched(&mut l, 0, w, gown(k)) { only = Some((k, Arc::new(l.at))) } } }
        let mut all: Vec<super::press::Layer> = if own.len() < 2 { Vec::new() } else { own.iter().map(&sheet).collect() };
        // What an apron is tied by draws in what is under it, all round.
        let own_size: Vec<[usize; 2]> = all.iter().map(|l| [l.at.len(), l.tris.len()]).collect();
        for (l, k) in all.iter_mut().zip(&own) {
            let Some((at, tris)) = crate::cloth::girt(&r.parts[*k].part.shape, files) else { continue };
            let n = l.at.len() as u32;
            l.arm.extend(at.iter().map(|_| false));
            l.at.extend(at);
            l.tris.extend(tris.iter().map(|t| t.map(|v| v + n)));
        }
        // And with it all that is under it: a shirt left loose in there comes out through the belt where the coat is open.
        belted = own.iter().take(all.len()).enumerate().filter(|(n, k)| belt_on(**k).is_some_and(|w| { (0..*n).for_each(|m| { cinched(&mut all[m], m, w, false); }); cinched(&mut all[*n], *n, w, gown(**k)) })).map(|x| x.0).collect();
        super::press::tucked(&mut all, &skin_under, &|i, at, under| falls(own[i]).filter(|_| !quick).filter(|_| {
            // Only what goes into a waistband comes out over it: a shirt into trousers, and no trousers under a vest.
            let low = |k: usize| crate::cloth::kind(&r.parts[k].part.shape).is_some_and(|n| ["trousers", "shorts", "skirt", "kilt"].contains(&n.as_str()));
            !low(own[i]) && own[i + 1..].iter().any(|k| low(*k))
        }).and_then(|f| crate::cloth::tuck::loosened(f, files, at, under).ok().flatten()));
        // A belt is tight over all that is under it, whatever was tucked in and blouses out over it.
        for n in &belted { if let Some(w) = belt_on(own[*n]) { (0..*n).for_each(|m| { cinched(&mut all[m], m, w, false); }) } }
        all.iter_mut().zip(own_size).for_each(|(l, [at, tris])| { l.at.truncate(at); l.arm.truncate(at); l.tris.truncate(tris) });
        (own.into_iter().zip(all).collect(), alone)
    };
    clock.at("garments tucked in");
    let lies: Vec<Arc<Vec<V3>>> = layers.iter().map(|l| Arc::new(l.1.at.clone())).collect();
    let mut stood: Option<super::mount::Ground> = None;
    let mut plumbs: Vec<(usize, usize, usize, V3, V3)> = Vec::new();
    for (i, w) in r.parts.iter().enumerate() {
        let p = &w.part;
        let say = |e: String| fault(&p.span, e);
        let own = slot(&p.mat);
        let inner = p.inside.as_deref().map_or(own, &mut slot);
        let mut p = p.clone();
        let mount = w.on.as_ref().filter(|s| super::mount::is(s));
        if let Some(s) = w.on.as_ref().filter(|_| mount.is_none()) {
            let at = spot(&f, &g, s).map_err(say)?;
            // In a socket's own axes, as the game stands what it hangs there.
            let turned = r.bones.iter().find(|b| b.socket && matches!(s, Spot::On(s) if s.split('+').next() == Some(b.name.as_str()))).map_or([0.; 3], |b| b.rot);
            p.xf = Xf::at_rot(at.map(|x| x as f64), turned).then_after(&p.xf);
        }
        let mounted = match mount {
            Some(Spot::On(_)) if w.with => stood.clone(),
            Some(Spot::On(s)) => {
                if ground.as_ref().is_none_or(|g| g.0 != meshes.len()) {
                    let mut starts = Vec::new();
                    let mut tris: Vec<[V3; 3]> = Vec::new();
                    for (k, m) in std::iter::once(&f.mesh).chain(&meshes).enumerate() {
                        // As it was before it was thinned: a thing hangs the same on few triangles as on all.
                        let m = whole.iter().find(|w| k > 0 && w.0 as usize == k - 1).map_or(m, |w| &w.1).triangulate();
                        tris.extend((0..m.faces()).map(|t| { let v = m.face_verts(t); [0, 1, 2].map(|c| m.positions[v[c] as usize]) }));
                        starts.push(tris.len());
                    }
                    ground = Some((meshes.len(), relay_mesh::bvh::Bvh::new(tris), starts));
                }
                let on = &ground.as_ref().expect("just made").1;
                let starts = &ground.as_ref().expect("just made").2;
                // Of a garment, and not its sleeve.
                let cloth = |t: usize, p: V3| {
                    let k = starts.partition_point(|s| *s <= t);
                    k.checked_sub(1).and_then(|k| worn.get(k).and_then(Option::as_ref)).is_some_and(|s| s.points.iter().min_by(|a, b| len(sub(a.0, p)).total_cmp(&len(sub(b.0, p)))).is_some_and(|q| !q.1))
                };
                let at = super::mount::point_on(&super::mount::bones(&f, &g), on, s, &cloth).map_err(say)?;
                Some(if w.plumb.is_some() {
                    // All that hangs with it, each piece in the kit's own axes.
                    let mut kit: Vec<V3> = Vec::new();
                    for q in r.parts[i..].iter().enumerate().take_while(|(k, q)| *k == 0 || q.with && q.plumb == w.plumb).map(|x| x.1) {
                        kit.extend_from_slice(&crate::shapes::part_mesh(&q.part, &r.name, 0, own, inner, files).map_err(say)?.positions);
                    }
                    let belt = plates.iter().find(|(k, _)| r.plates[*k].name == "belt").map_or(&[][..], |(_, m)| &m.outer[..]);
                    super::mount::Ground::plumb(at, w.sink as f32).at_belt(belt, w.sink as f32).clear(on, &kit, &{
                        // All of the belt's own mesh, its buckle and its inner side too, as the ground has it.
                        let k = holders.iter().position(|h| matches!(h, Holder::Lames(n) if r.plates[*n].name == "belt"));
                        k.and_then(|k| Some(on.triangles()[starts[k]..*starts.get(k + 1)?].to_vec())).unwrap_or_default()
                    }).map_err(|(t, deep)| {
                        // Which mesh of the ground that triangle is of.
                        let k = Some(starts.partition_point(|s| *s <= t));
                        let of = match k.and_then(|k| holders.get(k.checked_sub(1)?)) { Some(Holder::Lames(n)) => r.plates[*n].name.as_str(), _ => "what is worn there" };
                        say(format!("{} would have to stand {:.0} mm off its belt to be clear of {of} below it: hang it further round (at=\"pelvis@..\"), or leave less room under {of} (out=)", w.plumb.as_deref().unwrap_or("it"), deep * 1000.))
                    })?
                } else {
                    let own = crate::shapes::part_mesh(&p, &r.name, 0, own, inner, files).map_err(say)?;
                    super::mount::Ground::new(on, at, super::mount::half(&own, w.bend), w.bend, w.sink as f32)
                })
            }
            _ => None,
        };
        stood = mounted.clone();
        if let Some(name) = w.plumb.as_ref().filter(|_| !w.with) {
            // It turns where it hangs, on a bone of its own: put in now, told what it is when all of it is there.
            let up = bone(&f, w.bone.as_deref().unwrap_or("pelvis")).map_err(say)?;
            f.joints.push(super::Joint { name: name.clone(), parent: Some(up), rest: super::math::Trs::HERE });
            plumbs.push((f.joints.len() - 1, up, meshes.len(), stood.as_ref().map_or([0.; 3], |m| m.xf().point([0.; 3])), stood.as_ref().map_or([1., 0., 0.], |m| m.along())));
        }
        p_xf.push(mounted.as_ref().map_or(p.xf, |m| m.xf().then_after(&p.xf)));
        if let Some(n) = (0..layers.len()).filter(|n| n + 1 < layers.len() || belted.contains(n)).find(|n| falls(layers[*n].0) == falls(i)) { crate::cloth::laid_under(&mut p.shape, &lies[n]) }
        if let Some((_, at)) = only.as_ref().filter(|o| falls(o.0) == falls(i)) { crate::cloth::laid_under(&mut p.shape, at) }
        let k = meshes.len() as u32;
        if swing_of[i].is_some() && crate::cloth::uv_of(&p.shape) == crate::recipe::Uv::Kept {
            let low = if crate::cloth::worn(&p.shape) { super::swing::hips(&crate::cloth::sewn(&p.shape, files), &f).0 } else { 1e6 };
            p.shape = crate::cloth::finer(&p.shape, 0.055, low as f64);
        }
        if !crate::cloth::is_cord(&p.shape) && crate::cloth::worn(&p.shape) {
            let of = r.parts.iter().filter(|o| crate::cloth::fall_of(&o.part.shape).is_some_and(|f| falls(i) == Some(f))).find_map(|o| crate::cloth::buttons(&o.part.shape));
            if let Some(b) = of { crate::cloth::holed(&mut p.shape, b) }
        }
        let mut made = crate::shapes::part_mesh(&p, &r.name, k, own, inner, files).map_err(say)?;
        let flesh = if f.mesh.faces() > 0 { Some(&f.mesh) } else { meshes.first().filter(|_| r.human.is_some() || r.grow.is_some()) };
        if let Some(e) = flesh.and_then(|b| vast(&made, b)) { return Err(say(e)) }
        let seat = mounted.as_ref().filter(|_| w.rides).map(|m| m.seat());
        if let Some(m) = mounted { m.lay(&mut made) }
        if few && crate::forge::light::is(&p.shape) {
            let l = crate::forge::light::fewer(&made, crate::forge::light::OFF);
            whole.push((k, std::mem::replace(&mut made, l)));
        }
        meshes.push(made);
        // A cape and a scarf too, not only what is sewn: how it fell, and what is wrong with it.
        crate::cloth::said(&p.shape, files, &mut f.cloth);
        worn.push(crate::cloth::worn(&p.shape).then(|| crate::cloth::sewn(&p.shape, files)));
        holders.push(match w.bone.as_deref() {
            _ if w.plumb.is_some() => Holder::Bone(plumbs.last().map_or(0, |p| p.0 as u16)),
            _ if seat.is_some() => Holder::Seat(seat.unwrap_or_default()),
            None | Some("body") if under.is_some() => Holder::Body,
            None | Some("auto") => Holder::Nearest,
            Some("body") => return Err(say("bone=\"body\" needs a body: grown muscles or a base()".into())),
            Some(b) => Holder::Bone(bone(&f, b).map_err(say)? as u16),
        });
    }
    clock.at("its parts made");
    // What is laid on the rest of a kit, stitches and wire, is in the pictures of that and nowhere else.
    for (_, on) in {
        let mut by: std::collections::BTreeMap<u32, Vec<usize>> = std::collections::BTreeMap::new();
        for (x, (k, _)) in whole.iter().enumerate().filter(|x| x.1.0 as usize >= first) {
            let at = match &holders[*k as usize] { Holder::Bone(b) => *b as u32, Holder::Body => u32::MAX, _ => continue };
            if swing_of[*k as usize - first].is_none() { by.entry(at).or_default().push(x) }
        }
        by
    } {
        let told = crate::forge::light::laid(&on.iter().map(|x| &whole[*x].1).collect::<Vec<_>>(), &on.iter().map(|x| &meshes[whole[*x].0 as usize]).collect::<Vec<_>>(), &vec![true; on.len()]);
        let mut laid = Vec::new();
        for (x, [all, few]) in on.iter().copied().zip(told) {
            if !few.contains(&true) { continue }
            let k = whole[x].0;
            let lies = whole[x].1.select_faces(|t| all[t]);
            whole[x].1 = whole[x].1.select_faces(|t| !all[t]);
            meshes[k as usize] = meshes[k as usize].select_faces(|t| !few[t]);
            laid.push(lies);
        }
        for l in laid {
            let under: Vec<(u32, &Mesh)> = on.iter().map(|x| (whole[*x].0, &whole[*x].1)).filter(|x| meshes[x.0 as usize].faces() > 0).collect();
            let l = crate::forge::light::lain(l.triangulate(), &under);
            whole.push((crate::forge::light::LAID, l));
        }
    }
    let mut pressed: Vec<(usize, Vec<super::press::Moves>)> = Vec::new();
    for (i, (joint, up, from, at, side)) in plumbs.iter().enumerate() {
        let to = plumbs.get(i + 1).map_or(meshes.len(), |p| p.2);
        let pts: Vec<V3> = meshes[*from..to].iter().flat_map(|m| m.positions.iter().copied()).collect();
        f.hung.push(super::harness::plumb(&mut f.joints, *joint, *up, *at, *side, &pts));
    }
    if let Some(b) = f.bare.as_mut().filter(|b| b.mats.is_empty()) { Arc::make_mut(b).mats = mats.clone() }
    let names = mats.clone();
    if !meshes.is_empty() {
        let done = r.done.clone().unwrap_or(Finish { ao: 0.1, sharp: 60., lods: Vec::new(), full: false, tris: None });
        let plain = Done { collide: Collide::No, ao: done.ao, sharp: done.sharp, lods: Vec::new(), shatter: None, tris: None, full: false };
        let whole = crate::finish::finish(&r.name, Assembled { mesh: crate::build::join(&meshes.iter().collect::<Vec<_>>()), mats: mats.clone() }, &plain, &[]);
        let mut m = whole.mesh;
        let part = m.u32s("part").map(<[u32]>::to_vec).unwrap_or_default();
        let side = m.u32s("worn").map_or_else(|| vec![0; m.faces()], <[u32]>::to_vec);
        let mut of = vec![0u32; m.vertices()];
        for (t, p) in part.iter().enumerate() {
            m.face_verts(t).iter().for_each(|v| of[*v as usize] = *p);
        }
        clock.at("pieces of plates and parts");
        // ---- each garment within those over it
        let was = m.positions.clone();
        {
            // From the outermost in: what is sewn on one stands further out than its sheet, and a face between points that lie under.
            let mut over: Vec<Arc<super::press::Over>> = Vec::new();
            for (i, l) in layers.iter().rev() {
                let k = first + i;
                if !over.is_empty() {
                    let mut goes = vec![super::press::Moves::still(l)];
                    over.iter().for_each(|o| goes[0].within(o.clone()));
                    let with: Vec<u32> = (first..holders.len()).filter(|o| falls(o - first) == falls(*i)).map(|o| o as u32).collect();
                    for o in &with { super::press::pressed(&mut m, &part, *o, if *o as usize == k { l.thick } else { 0. }, &goes[0]) }
                    if let Some(by) = super::press::faces_in(&m, &part, &side, k as u32, l, &over, &skin_under) {
                        for o in &with { super::press::pressed(&mut m, &part, *o, 0., &by) }
                        goes.push(by);
                    }
                    pressed.push((*i, goes));
                }
                over.extend(super::press::Over::of(&m, &part, &side, k as u32, l).map(Arc::new));
            }
            // Then each within the plates strapped over it.
            let hip = |n: &str| f.joints.iter().position(|j| super::moved::plain(&j.name) == n).map(|i| g[i].t);
            let fork = hip("thigh_l").zip(hip("thigh_r")).map(|(a, b)| [(a[0] + b[0]) / 2., a[2].min(b[2]) * 0.8]);
            for (i, l) in layers.iter().chain(&sheets) {
                let on: Vec<[V3; 3]> = plates.iter().filter(|(k, _)| r.plates[*k].after > *i && !r.plates[*k].hang && r.plates[*k].helm.is_none()).flat_map(|(_, m)| m.outer.iter().copied()).collect();
                if on.is_empty() { continue }
                let thick = 0.0042 * crate::star_plate::size(r) as f32 + l.thick / 2.;
                let Some(by) = super::press::strapped(l, &relay_mesh::bvh::Bvh::new(on), &skin_under, thick, fork) else { continue };
                for o in (first..holders.len()).filter(|o| falls(o - first) == falls(*i)) { super::press::pressed(&mut m, &part, o as u32, if o == first + i { l.thick } else { 0. }, &by) }
                match pressed.iter_mut().find(|p| p.0 == *i) { Some(p) => p.1.push(by), None => pressed.push((*i, vec![by])) }
            }
        }
        let m = m;
        clock.at("garments within");
        // ---- weights
        let from = match &r.weights {
            Some(p) => {
                let (_, from) = files.get(p).ok_or_else(|| fault(&r.span, format!("{p} was not read")))?;
                let to: Vec<Option<u16>> = super::moved::matched(from, &f, &[]).into_iter().map(|x| x.map(|x| x as u16)).collect();
                if to.iter().all(Option::is_none) || from.mesh.faces() == 0 {
                    return Err(fault(&r.span, format!("weights(): {p} has no skin on bones named as these are")));
                }
                Some((from, to))
            }
            None => None,
        };
        // The armour's own bones, put in since, hold what they were made for and nothing else.
        let not: Vec<bool> = (0..f.joints.len()).map(|j| not.get(j).copied().unwrap_or(true)).collect();
        let lines = f.lines(&not);
        let mut skin = vec![hang(Vec::new()); m.vertices()];
        // One part alone, its points numbered from its first.
        let one = |own: &[usize], at: &[V3]| -> Mesh {
            let mut to = vec![u32::MAX; m.vertices()];
            own.iter().enumerate().for_each(|(i, v)| to[*v] = i as u32);
            // A point that lies in one place with another part's is one with it, and that other's.
            let tris: Vec<[u32; 3]> = m.tris().filter(|t| t.iter().all(|v| to[*v as usize] != u32::MAX)).map(|t| t.map(|v| to[v as usize])).collect();
            Mesh::from_triangles(at.to_vec(), &tris)
        };
        // Garments after the rest, inner ones first: each takes the weights of what is under it. Then
        // what swings over them, a cape or hair: it is held by them and falls against them.
        let mut order: Vec<usize> = (0..holders.len()).collect();
        let swings = |k: usize| k.checked_sub(first).and_then(|i| swing_of[i]);
        // A plate put on after a garment is over it, not under.
        let base = first - plates.len();
        // So is a boot over trousers that go into it.
        let fit = |t: usize| t.checked_sub(shod).and_then(|i| fits.get(i));
        let on_top = |t: usize, k: usize| k >= first && ((base..first).contains(&t) && r.plates[t - base].after > k - first || fit(t).is_some_and(|x| x.after > k - first && x.tucks));
        // A cord along a cloth that hangs goes as that does: which part it is, after which it comes.
        let edges = |k: usize| k.checked_sub(first).filter(|i| worn[k].is_none() && swing_of[*i].is_some() && r.parts[*i].swing.is_none()).and_then(|i| {
            let of = falls(i).filter(|_| crate::cloth::is_cord(&r.parts[i].part.shape))?;
            (0..r.parts.len()).find(|o| *o != i && r.parts[*o].swing.is_some() && falls(*o) == Some(of)).map(|o| o + first)
        });
        // What is mounted sits on any of them: last.
        order.sort_by_key(|k| (matches!(holders[*k], Holder::Seat(_)), worn[*k].is_none() && swings(*k).is_some(), worn[*k].is_some(), swings(*k).is_some(), edges(*k).is_some()));
        let back = super::dress::back(&f);
        let mut hung = vec![false; holders.len()];
        // What swings, and which of it each part is or goes along with, from 1.
        let mut sways: Vec<super::swing::Sway> = Vec::new();
        let mut sway_of = vec![0u32; holders.len()];
        let mut sheets: Vec<(u32, Vec<_>)> = Vec::new();
        let mut seat: Option<(V3, Vec<(u16, f32)>)> = None;
        for k in order {
            let edged = edges(k);
            let holder = &holders[edged.unwrap_or(k)];
            let own: Vec<usize> = (0..m.vertices()).filter(|v| of[*v] == k as u32).collect();
            // As it was made: it is known by where it stands on its sheet.
            let at: Vec<V3> = own.iter().map(|v| was[*v]).collect();
            let below = worn[k].as_ref().filter(|_| !matches!(holder, Holder::Bone(_))).map(|s| (s, bare_skin(&f, &m, &skin, (shod, base..first), &|t| side[t] == 0 && hung[part[t] as usize] && !on_top(part[t] as usize, k) && (worn[part[t] as usize].is_none() || part[t] < k as u32)))).filter(|u| u.1.mesh.faces() > 0);
            // What a garment that swings lies on as it swings: all that is under it but what swings
            // itself, which it meets as that swings instead.
            let still = below.as_ref().filter(|_| swings(k).is_some()).map(|_| bare_skin(&f, &m, &skin, (shod, base..first), &|t| side[t] == 0 && hung[part[t] as usize] && !on_top(part[t] as usize, k) && (worn[part[t] as usize].is_none() || part[t] < k as u32) && !(worn[part[t] as usize].is_some() && swings(part[t] as usize).is_some()))).unwrap_or_default();
            let weights = match (holder, &from, &under) {
                _ if below.is_some() => below.map_or(Ok(Vec::new()), |(sewn, skin)| {
                    let (w, sheet) = super::dress::weights(&one(&own, &at), sewn, &skin, &f, quick);
                    if let (Some(s), Some(fabric)) = (swings(k), sewn.fabric) {
                        let p = &r.parts[k - first].part;
                        if let Some(o) = sheets.iter().find(|o| o.1 == sewn.points) {
                            // A cord along what swings.
                            sway_of[k] = o.0;
                        } else {
                            let name = crate::cloth::kind(&p.shape).unwrap_or_else(|| p.mat.to_lowercase());
                            sways.push(if super::swing::falls(sewn, &f) { super::swing::garment(&name, s, fabric, sewn, &sheet, (&skin, &still), &f) } else { super::swing::hung(&name, s, fabric, sewn, &sheet, if still.mesh.faces() > 0 { &still } else { &skin }, &f) }.map_err(|e| fault(&p.span, e))?);
                            sway_of[k] = sways.len() as u32;
                            sheets.push((sway_of[k], sewn.points.clone()));
                        }
                    }
                    Ok(w)
                })?,
                (Holder::Bone(j), ..) => vec![vec![(*j, 1.)]; own.len()],
                (Holder::Seat(p), ..) => {
                    if seat.as_ref().is_none_or(|s| s.0 != *p) {
                        let on = bare_skin(&f, &m, &skin, (shod, base..first), &|t| hung[part[t] as usize]);
                        seat = Some((*p, grow::copied(&[*p], &on, &(0..f.joints.len() as u16).map(Some).collect::<Vec<_>>()).remove(0)));
                    }
                    vec![seat.as_ref().expect("just made").1.clone(); own.len()]
                }
                (Holder::Lames(i), ..) => { let of = m.f32s(super::plate::HANG).unwrap_or_default(); super::plate::held(&own.iter().map(|v| of[*v]).collect::<Vec<_>>(), &plates[*i].1.lames) }
                (Holder::Fitted(i), ..) => { let of = m.f32s(super::fitted::MARK).unwrap_or_default(); own.iter().map(|v| fits[*i].hang.get(of[*v] as usize).cloned().unwrap_or_default()).collect() }
                (Holder::Whole, ..) => at.iter().map(|p| person.as_ref().map(|w| w.held(*p).into_iter().filter(|x| x.1 > 0.).collect()).unwrap_or_default()).collect(),
                (Holder::Body | Holder::Nearest, Some((from, to)), _) => grow::copied(&at, from, to),
                (Holder::Body, None, Some(u)) => grow::copied(&at, u, &(0..f.joints.len() as u16).map(Some).collect::<Vec<_>>()),
                _ => {
                    let one = one(&own, &at);
                    if matches!(holder, Holder::Grown) { grow::soften(&one, grow::held(&lumps, &at), 3) } else { grow::auto(&one, &lines) }
                }
            };
            if let Some(o) = edged {
                sway_of[k] = sway_of[o];
            } else if let Some(s) = swings(k).filter(|_| worn[k].is_none()) {
                let p = &r.parts[k - first].part;
                let under = bare_skin(&f, &m, &skin, (shod, base..first), &|t| side[t] == 0 && hung[part[t] as usize]);
                let name = p.mat.to_lowercase();
                let made = if crate::cloth::is_sheet(&p.shape) {
                    let mut sewn = crate::cloth::sewn(&p.shape, files);
                    sewn.points.iter_mut().for_each(|q| q.0 = p_xf[k - first].point(q.0));
                    let all: Vec<Option<u16>> = (0..f.joints.len() as u16).map(Some).collect();
                    let at: Vec<V3> = sewn.points.iter().map(|q| q.0).collect();
                    let own = match holder { Holder::Bone(j) => vec![vec![(*j, 1.)]; at.len()], _ => grow::copied(&at, &under, &all) };
                    super::swing::hung(&name, s, sewn.fabric.unwrap_or(crate::cloth::FABRICS[0].1), &sewn, &own, &under, &f)
                } else {
                    let (j, from) = match holder {
                        Holder::Bone(j) => (*j, g[*j as usize].t),
                        // The bone that holds most of the skin it is nearest to.
                        _ => {
                            let tree = relay_mesh::bvh::Bvh::of(&under.mesh);
                            let near = at.iter().filter_map(|p| tree.nearest(*p, 1.)).min_by(|a, b| a.0.total_cmp(&b.0));
                            near.map_or((0, g[0].t), |(_, q, t)| (under.skin[under.mesh.face_verts(t as usize)[0] as usize][0].0, q))
                        }
                    };
                    super::swing::rope(&name, s, &one(&own, &at), j, from, &under, &f)
                };
                sways.push(made.map_err(|e| fault(&p.span, e))?);
                sway_of[k] = sways.len() as u32;
            }
            for (v, w) in own.into_iter().zip(weights) {
                skin[v] = hang_on(super::dress::few(w.into_iter().filter(|(_, x)| *x > 0.004).collect(), 4, &back), 4);
            }
            hung[k] = true;
        }
        // A button goes whole with the cloth it is seen to be on, a cuff turned back and no sleeve under that.
        for k in (first..holders.len()).filter(|k| worn[*k].is_some() && crate::cloth::buttons(&r.parts[*k - first].part.shape).is_some()) {
            let on: Vec<u32> = (0..m.faces()).filter(|t| { let o = part[*t] as usize; o != k && o >= first && worn[o].is_some() && side[*t].is_multiple_of(2) && falls(o - first).is_some() && falls(o - first) == falls(k - first) }).map(|t| t as u32).collect();
            if on.is_empty() { continue }
            let tree = relay_mesh::bvh::Bvh::new(on.iter().map(|t| { let v = m.face_verts(*t as usize); [0, 1, 2].map(|c| m.positions[v[c] as usize]) }).collect());
            let own: Vec<usize> = (0..m.vertices()).filter(|v| of[*v] == k as u32).collect();
            let near = super::dress::round(&one(&own, &own.iter().map(|v| m.positions[*v]).collect::<Vec<_>>()).tris().collect::<Vec<_>>(), own.len());
            let mut had = vec![false; own.len()];
            for v in 0..own.len() {
                if std::mem::replace(&mut had[v], true) { continue }
                let (mut piece, mut i) = (vec![v], 0);
                while i < piece.len() { for n in &near[piece[i]] { if !std::mem::replace(&mut had[*n as usize], true) { piece.push(*n as usize) } } i += 1 }
                let mid = mul(piece.iter().fold([0.; 3], |s, i| add(s, m.positions[own[*i]])), 1. / piece.len() as f32);
                let Some((_, q, t)) = tree.nearest(mid, 0.03) else { continue };
                // The nearest corner of the face it is over holds it.
                let Some(c) = m.face_verts(on[t as usize] as usize).iter().copied().min_by(|a, b| len(sub(m.positions[*a as usize], q)).total_cmp(&len(sub(m.positions[*b as usize], q)))) else { continue };
                let with = skin[c as usize];
                piece.iter().for_each(|i| skin[own[*i]] = with);
            }
        }
        // The pad of an epaulette and its bullion are stiff and go as one with where the pad is sewn on; its strap bends from there to the collar.
        for k in (first..holders.len()).filter(|k| worn[*k].is_some() && crate::cloth::epaulettes(&r.parts[*k - first].part.shape)) {
            let on: Vec<u32> = (0..m.faces()).filter(|t| { let o = part[*t] as usize; o != k && o >= first && worn[o].is_some() && side[*t].is_multiple_of(2) && falls(o - first).is_some() && falls(o - first) == falls(k - first) && !crate::cloth::is_cord(&r.parts[o - first].part.shape) }).map(|t| t as u32).collect();
            if on.is_empty() { continue }
            let tree = relay_mesh::bvh::Bvh::new(on.iter().map(|t| { let v = m.face_verts(*t as usize); [0, 1, 2].map(|c| m.positions[v[c] as usize]) }).collect());
            for left in [false, true] {
                let own: Vec<usize> = (0..m.vertices()).filter(|v| of[*v] == k as u32 && (m.positions[*v][0] > 0.) == left).collect();
                let near = super::dress::round(&one(&own, &own.iter().map(|v| m.positions[*v]).collect::<Vec<_>>()).tris().collect::<Vec<_>>(), own.len());
                let (mut had, mut pieces) = (vec![false; own.len()], Vec::new());
                for v in 0..own.len() {
                    if std::mem::replace(&mut had[v], true) { continue }
                    let (mut piece, mut i) = (vec![v], 0);
                    while i < piece.len() { for n in &near[piece[i]] { if !std::mem::replace(&mut had[*n as usize], true) { piece.push(*n as usize) } } i += 1 }
                    pieces.push(piece);
                }
                // The strap is what comes nearest the neck.
                let inner = |p: &Vec<usize>| p.iter().map(|i| m.positions[own[*i]][0].abs()).fold(f32::MAX, f32::min);
                pieces.sort_by(|a, b| inner(a).total_cmp(&inner(b)));
                let pad: Vec<usize> = pieces.into_iter().skip(1).flatten().collect();
                if pad.is_empty() { continue }
                let mid = mul(pad.iter().fold([0.; 3], |s, i| add(s, m.positions[own[*i]])), 1. / pad.len() as f32);
                let Some((_, q, t)) = tree.nearest(mid, 0.08) else { continue };
                let Some(c) = m.face_verts(on[t as usize] as usize).iter().copied().min_by(|a, b| len(sub(m.positions[*a as usize], q)).total_cmp(&len(sub(m.positions[*b as usize], q)))) else { continue };
                let with = skin[c as usize];
                pad.iter().for_each(|i| skin[own[*i]] = with);
            }
        }
        // What is cut from the skin, mail or a suit, and what is sewn and does not swing lie pressed under a plate strapped over them and go with
        // that, more the further in from its edge: by the skin's own weights a shoulder that swings would drag mail out through the backplate.
        let mut pressed = Vec::new();
        if !plates.is_empty() {
            let after: Vec<Option<usize>> = holders.iter().enumerate().map(|(k, h)| match h { Holder::Body if k < first => Some(0), _ if k >= first && swing_of[k - first].is_none() => layers.iter().find(|l| falls(l.0) == falls(k - first)).map(|l| l.0 + 1), _ => None }).collect();
            let on: Vec<super::cover::Strap> = plates.iter().filter(|(k, x)| !r.plates[*k].hang && r.plates[*k].helm.is_none() && x.lames[0].len() == 1 && x.frames.len() == 1 && !x.outer.is_empty() && !x.rim.is_empty())
                .map(|(k, x)| super::cover::Strap::new(x.lames[0][0].0, r.plates[*k].after, &x.outer, &x.rim)).collect();
            pressed = super::cover::strapped(&m.positions, &|v| after[of[v] as usize], &mut skin, &f, crate::star_plate::size(r) as f32, &on);
        }
        clock.at("weights");
        // ---- what garments cover
        let mut covered = vec![false; f.mesh.faces() + m.faces()];
        if !pressed.is_empty() { (0..m.faces()).filter(|t| m.face_verts(*t).iter().all(|v| pressed[*v as usize])).for_each(|t| covered[f.mesh.faces() + t] = true) }
        // Which way the skin and what is on it face, the same for each that covers them.
        let sewn_on = (first..worn.len()).any(|k| worn[k].is_some() && r.parts[k - first].hide).then(|| Faced::pair(&f.mesh, &m));
        // The inner side of a garment faces the body: what covers it is behind it.
        let sides: Vec<bool> = m.u32s("worn").map_or_else(|| vec![false; m.faces()], |w| w.iter().zip(&part).map(|(w, p)| *w == 1 && worn[*p as usize].is_some()).collect());
        let arms = { let names: Vec<String> = f.joints.iter().map(|j| super::moved::plain(&j.name)).collect(); crate::cloth::wear::arm_bones(&f, &names) };
        let arm = |h: &super::Hang| h.iter().filter(|(b, _)| arms[*b as usize]).map(|x| x.1).sum::<f32>() > 0.5;
        let turned = |t: usize| if sides[t] { -1f32 } else { 1. };
        for (i, _) in r.parts.iter().enumerate().filter(|(_, w)| w.hide) {
            let k = (first + i) as u32;
            if let Some(sewn) = &worn[k as usize] {
                // What swings shows what is under it now and then, up to where it is held: from below one would look into the body there.
                let low = swing_of[i].map_or(f32::MIN, |_| super::swing::hips(sewn, &f).0 + 0.03);
                // And a hood shows the neck, down to where it stands on the shoulders, from below the chin.
                let high = if falls(i).is_some_and(|f| matches!(&f.cut, Cut::Wear(w) if w.hood)) { bone(&f, "neck_01").map_or(f32::MAX, |j| g[j].t[2] - 0.06) } else { f32::MAX };
                let kept = |m: &Mesh, t: usize| m.face_verts(t).iter().any(|v| !(low..high).contains(&m.positions[*v as usize][2]));
                let of: Vec<[u32; 3]> = m.tris().enumerate().filter(|(t, _)| part[*t] == k).map(|(_, v)| v).collect();
                let tree = relay_mesh::bvh::Bvh::new(of.iter().map(|t| t.map(|v| m.positions[v as usize])).collect());
                let at = f.mesh.faces();
                let [skin_n, worn_n] = sewn_on.as_ref().expect("a garment that hides");
                // What has no sleeves covers no arm for good: beside its side now, it is seen as soon as it is lifted.
                let armed = of.iter().flatten().filter(|v| arm(&skin[**v as usize])).count() * 50 > of.len() * 3;
                let lifted = |v: &[u32], skin: &[super::Hang]| !armed && v.iter().any(|v| arm(&skin[*v as usize]));
                let came = cover::CAME * super::poke::size(&f);
                cover::under(skin_n, &tree, &sewn.edges, &|_| came, &|t| (!lifted(f.mesh.face_verts(t), &f.skin)).then_some(1.)).into_iter().for_each(|t| covered[t] |= !kept(&f.mesh, t));
                cover::under(worn_n, &tree, &sewn.edges, &|t| if worn[part[t] as usize].is_none() && (part[t] as usize) < first { came } else { 0. }, &|t| (part[t] < k && !on_top(part[t] as usize, k as usize) && !lifted(m.face_verts(t), &skin)).then(|| turned(t))).into_iter().for_each(|t| covered[at + t] |= !kept(&m, t));
                // In an armpit two layers have no room and the inner one is squeezed out between sleeve and side: that is cloth nobody has seen come out of a coat.
                let outer: Vec<[V3; 3]> = m.tris().enumerate().filter(|(t, _)| part[*t] == k && !sides[*t]).map(|(_, v)| v.map(|v| m.positions[v as usize])).collect();
                cover::out(&m, &relay_mesh::bvh::Bvh::new(outer), &sewn.edges, &|t| part[t] < k && worn[part[t] as usize].is_some() && !on_top(part[t] as usize, k as usize) && !lifted(m.face_verts(t), &skin)).into_iter().for_each(|t| covered[at + t] |= !kept(&m, t));
            }
        }
        // What a closed solid holds, the head in a helmet: skin and clothes, not what is laid on it.
        for (i, w) in r.parts.iter().enumerate().filter(|(i, w)| w.hide && worn[first + i].is_none()) {
            let k = (first + i) as u32;
            let tree = relay_mesh::bvh::Bvh::new(m.tris().enumerate().filter(|(t, _)| part[*t] == k).map(|(_, v)| v.map(|v| m.positions[v as usize])).collect());
            // Out through the back of its nearest face, every way one looks.
            let within = |p: V3| [[0.31f32, 0.47, 0.83], [-0.62, 0.55, -0.56], [0.2, -0.93, 0.31]].iter().all(|d| tree.ray(p, *d, 10.).is_some_and(|h| { let [a, b, c] = tree.triangles()[h.tri as usize]; relay_mesh::math::dot(relay_mesh::math::cross(sub(b, a), sub(c, a)), *d) > 0. }));
            let hidden = |m: &Mesh, on: &dyn Fn(usize) -> bool| -> Vec<bool> {
                let mut near = vec![false; m.vertices()];
                (0..m.faces()).filter(|t| on(*t)).for_each(|t| m.face_verts(t).iter().for_each(|v| near[*v as usize] = true));
                let inside: Vec<bool> = { use rayon::prelude::*; m.positions.par_iter().zip(&near).map(|(p, n)| *n && within(*p)).collect() };
                (0..m.faces()).map(|t| m.face_verts(t).iter().all(|v| inside[*v as usize])).collect()
            };
            let mut gone = hidden(&f.mesh, &|_| true);
            gone.extend(hidden(&m, &|t| part[t] != k && (matches!(holders[part[t] as usize], Holder::Body | Holder::Whole | Holder::Grown) || worn[part[t] as usize].is_some())));
            if !gone.contains(&true) { return Err(fault(&w.part.span, "hide= leaves out what is inside a closed solid, and nothing is inside this one")) }
            gone.into_iter().enumerate().filter(|x| x.1).for_each(|(t, _)| covered[t] = true);
        }
        // The tail of a shirt in trousers: nobody sees it, and between two legs it is what comes through them.
        for (n, (i, l)) in layers.iter().enumerate() {
            let low = |k: usize| crate::cloth::kind(&r.parts[k].part.shape).is_some_and(|n| n == "trousers" || n == "shorts");
            let ends = |l: &super::press::Layer| l.at.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[2]), b.max(p[2])));
            let Some((_, o)) = layers[n + 1..].iter().find(|(j, o)| !low(*i) && low(*j) && r.parts[*j].hide && ends(o).0 < ends(l).0) else { continue };
            let limb: Vec<bool> = f.joints.iter().map(|j| { let n = super::moved::plain(&j.name); ["pelvis", "spine", "thigh", "calf"].iter().any(|b| n.starts_with(b)) }).collect();
            let to = ends(o).1 - TAIL * super::poke::size(&f);
            let at = f.mesh.faces();
            (0..m.faces()).filter(|t| part[*t] as usize >= first && falls(part[*t] as usize - first).is_some() && falls(part[*t] as usize - first) == falls(*i))
                .filter(|t| m.face_verts(*t).iter().all(|v| m.positions[*v as usize][2] < to && limb[skin[*v as usize][0].0 as usize])).for_each(|t| covered[at + t] = true);
        }
        // Then shoes and gloves: trousers go into a boot or lie over a shoe, and what is in one is not seen.
        let mut m = m;
        for (i, one) in fits.iter().enumerate() {
            let at = f.mesh.faces();
            // The skin in a shoe gives way to it, where the foot is fuller than the last.
            let bare: Vec<bool> = { let mut s = vec![false; m.positions.len()]; (0..m.faces()).filter(|t| (part[*t] as usize) < shod).for_each(|t| m.face_verts(t).iter().for_each(|v| s[*v as usize] = true)); s };
            for (mesh, skin, own) in [(&mut f.mesh, &mut f.skin, None), (&mut m, &mut skin, Some(&bare))] {
                skin.par_iter_mut().zip(&mesh.positions[..]).enumerate().filter(|(v, _)| own.is_none_or(|o| o[*v])).for_each(|(_, (h, p))| if let Some((w, much)) = one.on.holds(*p) {
                    let mut all: Vec<(u16, f32)> = h.iter().map(|x| (x.0, x.1 * (1. - much))).collect();
                    for (j, x) in w { match all.iter_mut().find(|y| y.0 == j) { Some(y) => y.1 += x * much, None => all.push((j, x * much)) } }
                    *h = hang_on(all, 4);
                });
                let to: Vec<V3> = mesh.positions.par_iter().enumerate().map(|(v, p)| if own.is_none_or(|o| o[v]) { one.on.pressed(*p) } else { *p }).collect();
                if to != mesh.positions[..] { mesh.positions = Arc::new(to) }
            }
            for k in (first..holders.len()).filter(|k| worn[*k].is_some() && k - first < one.after) {
                let t = worn[k].as_ref().map_or(0., |w| w.t);
                let (side, high) = m.tris().enumerate().filter(|(t, _)| part[*t] as usize == shod + i).flat_map(|(_, v)| v).map(|v| m.positions[v as usize]).fold((0f32, f32::MIN), |(s, h), p| (s + p[0], h.max(p[2])));
                let of = super::fitted::sides(&m, &part, k as u32, high + 0.12);
                let to = |v: usize, p: V3| -> V3 {
                    if of[v] * side < 0. { return p }
                    let own = if of[v] != 0. && p[0] * of[v] < 0.002 { [0.002 * of[v], p[1], p[2]] } else { p };
                    let q = if one.tucks { one.on.tucked(own) } else { one.on.cleared(own) };
                    if q == own { p } else { q }
                };
                super::fitted::moved(&mut m, &part, k as u32, t, &to);
                if one.tucks { continue }
                if !r.parts[k - first].hide { continue }
                let over = relay_mesh::bvh::Bvh::new(m.tris().enumerate().filter(|(t, _)| part[*t] == k as u32).map(|(_, v)| v.map(|v| m.positions[v as usize])).collect());
                (0..m.faces()).filter(|t| part[*t] as usize == shod + i && m.face_verts(*t).iter().all(|v| one.on.under(m.positions[*v as usize], &over))).for_each(|t| covered[at + t] = true);
            }
            if !one.hide { continue }
            let inside = |m: &Mesh, t: usize| m.face_verts(t).iter().all(|v| one.on.hides(m.positions[*v as usize]));
            (0..at).filter(|t| inside(&f.mesh, *t)).for_each(|t| covered[t] = true);
            // The body's own, what is cut from its skin, and what goes into them.
            let goes = |p: usize| p < shod || p >= first && worn[p].is_some() && p - first < one.after && one.tucks;
            (0..m.faces()).filter(|t| goes(part[*t] as usize) && inside(&m, *t)).for_each(|t| covered[at + t] = true);
        }
        // And what plates do: the skin and the clothes under them, but nothing that swings, nor plates.
        if r.plates.iter().any(|p| p.hide) {
            let [skin_n, worn_n] = Faced::pair(&f.mesh, &m);
            let at = f.mesh.faces();
            let mut outer: Vec<Vec<[V3; 3]>> = vec![Vec::new(); plates.len()];
            for (t, v) in m.tris().enumerate().filter(|(t, _)| side[*t] == 0 && (base..first).contains(&(part[*t] as usize))) { outer[part[t] as usize - base].push(v.map(|v| m.positions[v as usize])) }
            // One of the right leg has nothing under it on the left one, however near that stands.
            let sides: Vec<Option<bool>> = f.joints.iter().map(|j| { let n = super::moved::plain(&j.name); if n.ends_with("_l") { Some(true) } else if n.ends_with("_r") { Some(false) } else { None } }).collect();
            // The lames over a shoulder tip up with a raised arm: one looks in under them, and what they cover at rest is seen.
            let tips = |made: &super::plate::Made| made.frames.len() > 1 && made.lames.iter().flatten().any(|(j, _)| std::iter::successors(Some(*j as usize), |j| f.joints[*j].parent).any(|j| f.joints[j].name.starts_with("clavicle"))) && !made.lames.iter().flatten().any(|(j, _)| std::iter::successors(Some(*j as usize), |j| f.joints[*j].parent).any(|j| f.joints[j].name.starts_with("hand")));
            let gone: Vec<usize> = plates.par_iter().zip(outer).enumerate().filter(|(i, (p, _))| r.plates[*i].hide && !tips(&p.1)).flat_map_iter(|(i, ((_, made), tris))| {
                let k = base + i;
                let tree = relay_mesh::bvh::Bvh::new(tris);
                let mut own = made.lames.iter().flatten().map(|(j, _)| sides[*j as usize]);
                let own = own.next().flatten().filter(|s| own.all(|o| o == Some(*s)));
                let other = |v: &[u32], skin: &[super::Hang]| own.is_some_and(|s| v.iter().any(|v| sides[skin[*v as usize][0].0 as usize] == Some(!s)));
                let below = |p: usize| !(base..first).contains(&p) && fit(p).is_none() && (p < base || worn[p].is_some() && swings(p).is_none() && on_top(k, p));
                let mut gone = cover::under(&skin_n, &tree, &made.rim, &|_| 0., &|t| (!other(f.mesh.face_verts(t), &f.skin)).then_some(1.));
                gone.extend(cover::under(&worn_n, &tree, &made.rim, &|_| 0., &|t| (below(part[t] as usize) && !other(m.face_verts(t), &skin)).then(|| turned(t))).into_iter().map(|t| at + t));
                gone
            }).collect();
            gone.into_iter().for_each(|t| covered[t] = true);
        }
        if let Some(w) = &person {
            w.finish(&mut m, &part);
            f.morphs = w.morphs(&m, &of);
        }
        m.layers.retain(|l| matches!(l.name.as_str(), "normal" | "uv" | "color" | "mat" | "part" | crate::tex::bake::LEAF | crate::ornament::STRIP | crate::tex::sewn::SEWN) || crate::ornament::LAID.contains(&l.name.as_str()) || crate::tex::visage::LAYERS.contains(&l.name.as_str()) || l.name.strip_prefix("mark:").is_some_and(|n| crate::tex::mats::MARKS.contains(&n)));
        if worn.iter().any(Option::is_some) || !fits.is_empty() {
            // Which garment each face is of, from 1, twice, and one more on its inner side: see [`super::poke`].
            let mut n = 0;
            let mut of: Vec<u32> = worn.iter().enumerate().map(|(k, w)| if w.is_some() && !crate::cloth::is_cord(&r.parts[k - first].part.shape) { n += 1; n * 2 } else { 0 }).collect();
            // Buttons and a belt are of their garment, and no part of its outer side.
            for k in first..of.len() {
                let own = falls(k - first).filter(|_| of[k] == 0).and_then(|f| (first..of.len()).find(|o| of[*o].is_multiple_of(2) && of[*o] > 0 && falls(*o - first) == Some(f)));
                if let Some(o) = own { of[k] = of[o] + 1 }
            }
            // A strap is of the outermost of those before it that it lies on.
            for k in (first..of.len()).filter(|k| crate::cloth::is_strap(&r.parts[k - first].part.shape)) {
                let mut at: Vec<V3> = m.tris().zip(&part).filter(|x| *x.1 as usize == k).map(|(t, _)| m.positions[t[0] as usize]).collect();
                at = at.into_iter().step_by((m.faces() / 4000).max(1)).collect();
                let on = (first..k).filter(|o| of[*o] > 0 && of[*o].is_multiple_of(2)).rfind(|o| {
                    let tree = relay_mesh::bvh::Bvh::new(m.tris().zip(&part).filter(|x| *x.1 as usize == *o).map(|(t, _)| t.map(|v| m.positions[v as usize])).collect());
                    at.iter().filter(|p| tree.nearest(**p, 0.02).is_some()).count() * 3 > at.len()
                });
                if let Some(o) = on { of[k] = of[o] + 1 }
            }
            // A shoe or a glove counts among them where it was put on: over trousers that go into it, under a sleeve that hangs over it.
            if !fits.is_empty() {
                let mut all: Vec<(usize, usize)> = (first..of.len()).filter(|k| of[*k] > 0 && of[*k].is_multiple_of(2)).map(|k| (k - first + 1, k)).collect();
                let nth: Vec<u32> = all.iter().map(|(_, k)| of[*k]).collect();
                all.extend(fits.iter().enumerate().map(|(i, x)| (if x.tucks { x.after } else { 0 }, shod + i)));
                all.sort_by_key(|(at, k)| (*at, *k < first));
                let belong: Vec<(usize, usize)> = (first..of.len()).filter(|k| of[*k] % 2 == 1).filter_map(|k| nth.iter().position(|n| n + 1 == of[k]).map(|i| (k, i))).collect();
                let garments: Vec<usize> = (first..of.len()).filter(|k| of[*k] > 0 && of[*k].is_multiple_of(2)).collect();
                all.iter().enumerate().for_each(|(n, (_, k))| of[*k] = (n as u32 + 1) * 2);
                belong.into_iter().for_each(|(k, i)| of[k] = of[garments[i]] + 1);
            }
            f.keeps = r.parts.iter().enumerate().filter(|(i, w)| !w.hide && of[first + i] > 0).map(|(i, _)| of[first + i] / 2).collect();
            m.set_layer("worn", Domain::Face, Data::U32(Arc::new(part.iter().zip(side).map(|(p, s)| if of[*p as usize] > 0 { of[*p as usize] | s } else { 0 }).collect())));
        }
        if !plates.is_empty() {
            // Which lame of which plate each face is on the outer side of, what is under it as it bends: see [`super::poke`].
            let lame = m.v3s(crate::ornament::STRIP).map(<[V3]>::to_vec).unwrap_or_default();
            m.set_layer("plate", Domain::Face, Data::U32(Arc::new(part.iter().enumerate().map(|(t, p)| match *p as usize {
                p if !(base..first).contains(&p) => 0,
                p => if lame[t * 3][2] < -0.5 { (p - base) as u32 * 64 + (-lame[t * 3][2]).round() as u32 } else { u32::MAX },
            }).collect())));
        }
        if !sways.is_empty() {
            m.set_layer("swing", Domain::Face, Data::U32(Arc::new(part.iter().map(|p| sway_of[*p as usize]).collect())));
            f.sways = sways;
        }
        clock.at("what is covered");
        // ---- onto what was there
        if f.mesh.faces() == 0 {
            // The body itself is of its own materials, unless it has one.
            f.parts = (0..holders.len()).map(|k| if k >= first { r.parts[k - first].part.mat.clone() } else if (first - plates.len()..first).contains(&k) { r.plates[k + plates.len() - first].name.clone() } else if let Holder::Fitted(i) = holders[k] { fits[i].name.clone() } else if let Some(c) = k.checked_sub(f.dress as usize).and_then(|k| r.clothes.get(k)) { c.mat.clone() } else if let Some(p) = k.checked_sub(f.dress as usize + r.clothes.len()).and_then(|k| r.panels.get(k)) { p.name.clone() } else if matches!(holders[k], Holder::Grown) { mats.first().filter(|_| lumps.iter().all(|l| l.mat == u32::MAX)).cloned().unwrap_or_default() } else { String::new() }).collect();
            (f.mesh, f.skin, f.mats) = (m, skin, mats);
            f.look = super::Look { materials: f.mats.iter().map(|m| crate::gltf::plain_material(m)).collect(), ..Default::default() };
        } else {
            if f.mesh.rgba8s("color").is_none() {
                // A viewer multiplies a file's own materials by this: white leaves them as they were.
                let n = f.mesh.corners();
                f.mesh.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(vec![[255; 4]; n])));
            }
            let to: Vec<u32> = mats.iter().map(|n| f.mats.iter().position(|x| x == n).unwrap_or_else(|| {
                f.mats.push(n.clone());
                if f.look.materials.len() + 1 == f.mats.len() {
                    f.look.materials.push(crate::gltf::plain_material(n));
                }
                f.mats.len() - 1
            }) as u32).collect();
            let own = m.u32s("mat").map(|x| x.iter().map(|s| to[*s as usize]).collect()).unwrap_or_default();
            m.set_layer("mat", Domain::Face, Data::U32(Arc::new(own)));
            f.mesh.append(&m);
            f.skin.extend(skin);
        }
        // Points as its faces come to them and none without a face, whether any is covered or not: without its strips of hair it is
        // then the same figure to the last number whichever way they are left out.
        let loose = if covered.contains(&true) { 0 } else { f.loose };
        f = f.with_faces(|t| !covered[t]);
        f.loose = loose;
    }
    if r.texture.is_some() {
        for (i, w) in r.parts.iter().enumerate().filter(|(_, w)| w.part.xf == Xf::IDENTITY) {
            let mut shape = w.part.shape.clone();
            if let Some(n) = layers.iter().position(|l| l.0 == i) { crate::cloth::laid_under(&mut shape, &lies[n]) }
            if let Some(mut m) = crate::cloth::detailed(&shape, files).map_err(|e| fault(&w.part.span, e))? {
                if let Some((_, goes)) = pressed.iter().find(|p| p.0 == i) {
                    let all = vec![0; m.faces()];
                    goes.iter().enumerate().for_each(|(i, by)| super::press::pressed(&mut m, &all, 0, if i == 0 { worn[first + i].as_ref().map_or(0., |s| s.t) } else { 0. }, by));
                }
                fine.push(((first + i) as u32, w.part.mat.clone(), m))
            }
        }
    }
    f.fine = fine.into_iter().filter_map(|(k, mat, mut m)| {
        let (n, slot) = (m.faces(), f.mats.iter().position(|x| *x == mat)? as u32);
        m.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![k; n])));
        m.set_layer("mat", Domain::Face, Data::U32(Arc::new(vec![slot; n])));
        crate::shapes::lay_box_uv(&mut m, 0, 1., (0., 0.));
        Some((k, slot, Arc::new(m)))
    }).collect();
    // Those with a make for their pictures alone, faced as they are when they are the model's own.
    let sharp = r.done.as_ref().map_or(60., |d| d.sharp);
    let slots: Vec<u32> = names.iter().map(|n| f.mats.iter().position(|x| x == n).unwrap_or(0) as u32).collect();
    f.fine.extend({ use rayon::prelude::*; whole.into_par_iter().flat_map_iter(|(k, m)| {
        let done = Done { collide: Collide::No, ao: 0., sharp, lods: Vec::new(), shatter: None, tris: None, full: false };
        let m = crate::finish::finish("fine", Assembled { mesh: m, mats: names.clone() }, &done, &[]).mesh;
        let own = m.u32s("mat").map(<[u32]>::to_vec).unwrap_or_default();
        // In the order they come in it, and not by their slots: those hang on what else has the same name, and where a ray meets two at
        // once it is the first of them that it takes. A suit would be painted another way by what its straps are called.
        let mut seen = std::collections::HashSet::new();
        let all: Vec<u32> = own.iter().copied().filter(|s| seen.insert(*s)).collect();
        let slots = &slots;
        all.into_iter().map(move |s| {
            let mut one = m.select_faces(|t| own[t] == s);
            let n = one.faces();
            // What is laid on others says itself on which.
            if k != crate::forge::light::LAID { one.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![k; n]))) }
            one.set_layer("mat", Domain::Face, Data::U32(Arc::new(vec![slots[s as usize]; n])));
            (k, slots[s as usize], Arc::new(one))
        }).collect::<Vec<_>>()
    }).collect::<Vec<_>>() });
    super::graft::add_to(&mut f, r)?;
    clock.at("plates");
    clock.at("onto what was there");
    // ---- face shapes
    for s in &r.faces {
        let mut moves = Vec::new();
        let pulls = s.pulls.iter().map(|(c, r, d)| Ok((spot(&f, &g, c)?, *r as f32, d.map(|x| x as f32)))).collect::<Result<Vec<_>, String>>().map_err(|e| fault(&s.span, e))?;
        for (v, p) in f.mesh.positions.iter().enumerate() {
            let mut d = [0f32; 3];
            for (c, r, by) in &pulls {
                let x = 1. - (relay_mesh::math::len(sub(*p, *c)) / r).min(1.).powi(2);
                d = add(d, mul(*by, x * x));
            }
            if d.iter().any(|x| x.abs() > 1e-6) {
                moves.push((v as u32, d));
            }
        }
        if moves.is_empty() {
            return Err(fault(&s.span, format!("{} moves nothing: no skin within its reach", s.name)));
        }
        f.morphs.push(Morph { name: s.name.clone(), moves });
    }
    if let Some(h) = &r.human { f.stoop = ((h.age - 50.) / 30.).clamp(0., 1.2) as f32 }
    if let Some(h) = &r.human { f.girth = super::girth::Girth::needed(&f, h.weight >= 0.9 || !h.fat.is_empty()).map(Arc::new) }
    if let Some(m) = &r.eyes { super::face::add_eyes(&mut f, m).map_err(|e| fault(&r.span, e))? }
    super::holds::add_to(&mut f, &r.holds)?;
    // Last, so nothing above need know of them.
    if let Some(t) = &r.twist {
        let modelled = r.human.as_ref().is_some_and(|h| super::human::body::moulded(h));
        super::helpers::add(&mut f, t, if modelled { 0.15 } else { 0.38 }).map_err(|e| fault(&t.span, e))?;
    }
    if !r.plates.is_empty() {
        let straps: std::collections::HashMap<&str, u32> = r.plates.iter().filter_map(|p| { let s = p.straps.as_ref()?; Some((p.name.as_str(), f.mats.iter().position(|m| *m == s.mat)? as u32)) }).collect();
        let of: Vec<Option<u32>> = f.parts.iter().map(|n| straps.get(n.as_str()).copied()).collect();
        if let (Some(plate), Some(part), Some(mat)) = (f.mesh.u32s("plate"), f.mesh.u32s("part"), f.mesh.u32s("mat")) {
            let hide = (0..plate.len()).map(|t| u32::from(plate[t] > 0 && of.get(part[t] as usize).copied().flatten() == Some(mat[t]))).collect();
            f.mesh.set_layer(super::harness::LEATHER, Domain::Face, Data::U32(Arc::new(hide)));
        }
        super::harness::stiffen(&mut f);
    }
    Ok(f)
}

/// The body so far as something to read weights off: what was there, and the faces `keep` says,
/// each with the part it is of (from 1) as its layer, and which are of `plates`. Parts from `put_on`
/// on are what was put on the body.
fn bare_skin(f: &Figure, m: &Mesh, skin: &[super::Hang], (put_on, plates): (usize, std::ops::Range<usize>), keep: &dyn Fn(usize) -> bool) -> Figure {
    let mut tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let mut layer = vec![0u32; tris.len()];
    let n = f.mesh.vertices() as u32;
    let part = m.u32s("part").unwrap_or_default();
    for (t, v) in m.tris().enumerate().filter(|(t, _)| keep(*t)) {
        tris.push(v.map(|v| v + n));
        layer.push(part[t] + 1);
    }
    let at = f.mesh.positions.iter().chain(m.positions.iter()).copied().collect();
    let mut mesh = Mesh::from_triangles(at, &tris);
    // The parts put on it, for what only the near ones are anything to.
    mesh.set_layer("loose", Domain::Face, Data::U32(Arc::new(layer.iter().map(|l| if *l as usize > put_on { *l } else { 0 }).collect())));
    if !plates.is_empty() {
        mesh.set_layer("plate", Domain::Face, Data::U32(Arc::new(layer.iter().map(|l| plates.contains(&(*l as usize).wrapping_sub(1)) as u32).collect())));
    }
    mesh.set_layer("worn", Domain::Face, Data::U32(Arc::new(layer)));
    Figure { mesh, skin: f.skin.iter().chain(skin).copied().collect(), ..Default::default() }
}

/// Whether nothing is seen of a point from any way it looks: cloth all round it, however far, as in
/// an armpit, where it is not straight over it. `k`: how large the body is, a person 1.
pub(super) fn closed(cloth: &relay_mesh::bvh::Bvh, p: V3, out: V3, k: f32) -> bool { free(cloth, p, out, k).nth(1).is_none() }

/// The ways one looks out from a point past the cloth round it, of 26.
pub(super) fn free(cloth: &relay_mesh::bvh::Bvh, p: V3, out: V3, k: f32) -> impl Iterator<Item = usize> + '_ {
    const WAYS: usize = 26;
    let side = relay_mesh::math::unit(relay_mesh::math::cross(out, if out[0].abs() < 0.7 { [1., 0., 0.] } else { [0., 1., 0.] }));
    let up = relay_mesh::math::cross(out, side);
    (0..WAYS).filter(move |i| {
        // Evenly over the half it faces, less its lowest sixth: what grazes the skin meets the skin.
        let z = 1. - (*i as f32 + 0.5) / WAYS as f32 * 0.84;
        let (a, r) = (*i as f32 * 2.399_963, (1. - z * z).sqrt());
        let d = add(mul(out, z), add(mul(side, r * a.cos()), mul(up, r * a.sin())));
        !cloth.meets(add(p, mul(out, 0.001 * k)), d, 0.6 * k)
    })
}
