//! What a body has that a man has not: a mouth of any size cut into its skin, eyes with lids
//! anywhere on it, horns, claws, spines and tusks that grow out of it. Each is put on the skin once
//! that is made, sewn into it where it is cut, and hangs on what the skin there hangs on.

pub mod crust;
pub mod eye;
pub mod horn;
pub mod maw;
pub mod paint;
mod soup;

use super::{globals, Figure};
use crate::hide::marks::chance;
use crate::recipe::{FigureRecipe, RecipeError, Span, Spot};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use serde::Serialize;
use soup::{Point, Soup};

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Graft {
    /// Where: a bone, how far along it and how far round, `spine_03:.5@0`.
    pub at: String,
    /// The same on the other side too.
    pub both: bool,
    pub seed: u32,
    pub what: What,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub enum What {
    Maw(maw::Maw),
    Eye(eye::Eye),
    Horn(horn::Horn),
    Crust(crust::Crust),
}

/// A place on the skin with its ways: right, up and out.
#[derive(Debug, Clone, Copy)]
pub struct Frame {
    pub at: V3,
    pub x: V3,
    pub y: V3,
    pub z: V3,
}

impl Frame {
    /// `turn`: degrees its up is turned from the body's, clockwise as one looks at it.
    pub fn new(at: V3, z: V3, turn: f32) -> Frame {
        let up = if z[2].abs() > 0.96 { [0., -z[2].signum(), 0.] } else { [0., 0., 1.] };
        let x = unit(cross(up, z));
        let y = cross(z, x);
        let (s, c) = turn.to_radians().sin_cos();
        Frame { at, x: sub(mul(x, c), mul(y, s)), y: add(mul(y, c), mul(x, s)), z }
    }

    /// Where a point is as it sees it.
    pub fn of(&self, p: V3) -> V3 {
        let d = sub(p, self.at);
        [dot(d, self.x), dot(d, self.y), dot(d, self.z)]
    }

    pub fn point(&self, p: V3) -> V3 {
        add(self.at, self.way(p))
    }

    pub fn way(&self, p: V3) -> V3 {
        add(add(mul(self.x, p[0]), mul(self.y, p[1])), mul(self.z, p[2]))
    }
}

/// What every graft is put on with.
pub struct Site<'a> {
    pub s: &'a mut Soup,
    pub frame: Frame,
    pub seed: u32,
    /// The skin as fine as it can be, for what is baked from it.
    pub fine: bool,
    /// The numbers of materials and of parts not used yet.
    pub mats: &'a mut dyn FnMut(&str) -> u32,
    pub part: u32,
    /// How large the body is beside a man of 1.8 m.
    pub size: f32,
}

impl Site<'_> {
    pub fn tree(&self) -> Bvh {
        Bvh::new(self.s.t.iter().filter(|t| t.part == 0).map(|t| t.v.map(|v| self.s.p[v as usize].at)).collect())
    }

    pub fn rand(&self, k: u32) -> f32 {
        chance(self.seed, k)
    }

    /// The skin nearest a place: what it hangs on and how it moves.
    pub fn held(&self, p: V3) -> Point {
        let near = self.s.p.iter().filter(|q| q.up != [0.; 3]).min_by(|a, b| len(sub(a.at, p)).total_cmp(&len(sub(b.at, p))));
        near.cloned().unwrap_or_default()
    }

    /// A tube of rings, each a list of as many points: its sides, and its last ring closed to a point.
    pub fn tube(&mut self, rings: Vec<Vec<Point>>, mat: u32, part: u32, tip: Option<Point>) {
        let ids: Vec<Vec<u32>> = rings.into_iter().map(|r| r.into_iter().map(|p| self.s.push(p)).collect()).collect();
        for w in ids.windows(2) { self.s.band(&w[0], &w[1], mat, part) }
        if let (Some(t), Some(l)) = (tip, ids.last()) {
            let t = self.s.push(t);
            for i in 0..l.len() { self.s.face([l[(i + 1) % l.len()], l[i], t], mat, part) }
        }
    }
}

pub(crate) fn ease(x: f32) -> f32 {
    crate::hide::marks::ease(x)
}

/// A smooth noise round a ring, -1 to 1: `n` waves or so in one turn.
pub(crate) fn round(seed: u32, k: u32, n: f32, turn: f32) -> f32 {
    let of = |i: u32, m: f32| (turn * std::f32::consts::TAU * (n * m).round().max(1.) + chance(seed, k * 7 + i) * std::f32::consts::TAU).sin();
    (of(0, 1.) + 0.6 * of(1, 1.7) + 0.4 * of(2, 2.9)) / 2.
}

/// What a place that has no skin says, `cut` when something may have taken it.
fn gone(e: String, cut: bool) -> String {
    e.replace("nothing to mount it on", "no skin") + if cut { ". A maw before it may have cut that away: put this further off, or make that smaller" } else { "" }
}

/// Every graft of a recipe, onto its figure.
pub fn add_to(f: &mut Figure, r: &FigureRecipe) -> Result<(), RecipeError> {
    if r.grafts.is_empty() { return Ok(()) }
    let fault = |g: &Graft, e: String| RecipeError { at: g.span.clone(), message: e, fix: None };
    let g = globals(&f.joints, &f.rest());
    let bones = super::mount::bones(f, &g);
    if f.mesh.faces() == 0 { return Err(fault(&r.grafts[0], format!("{} has no skin yet: a maw, an eye or a horn grows out of one. Make the body first, with human() or cap() and egg()", f.name))) }
    let part: Vec<u32> = f.mesh.u32s("part").map(<[u32]>::to_vec).unwrap_or_default();
    let slot: Vec<u32> = f.mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_default();
    // Eyes, teeth and hair of a human() are its own parts; what is inside its mouth stays as it is.
    let not: Vec<u32> = f.mats.iter().enumerate().filter(|(_, m)| r.human.is_some() && ["Eye", "Teeth", "Mouth"].contains(&m.as_str())).map(|(i, _)| i as u32).collect();
    // For words that say where on it: found on the body as it is made.
    let places = r.grafts.iter().filter(|g| matches!(g.what, What::Crust(_))).count();
    let words = places > 0 || r.grafts.iter().any(|g| horn::on_head(&g.at));
    let face = words.then(|| crate::hide::face(f, r.human.as_deref())).flatten();
    let mut s = Soup::of(f, &|i| part.get(i).is_none_or(|p| *p == 0) && !slot.get(i).is_some_and(|m| not.contains(m)));
    if s.t.is_empty() { return Err(fault(&r.grafts[0], format!("{} has no skin of its own for this to grow out of", f.name))) }
    let size = {
        let at = |n: &str| f.joint(n).map(|j| g[j].t[2]);
        let (lo, hi) = s.p.iter().fold((f32::MAX, f32::MIN), |b, p| (b.0.min(p.at[2]), b.1.max(p.at[2])));
        at("thigh_l").zip(at("foot_l")).map_or((hi - lo) / 1.8, |(t, f)| (t - f) / 0.86).clamp(0.02, 20.)
    };
    let fine = r.grow.as_ref().is_some_and(|g| g.tris == 0) || r.human.as_ref().is_some_and(|h| h.tris >= crate::engine::FINE);
    let mut next = part.iter().max().map_or(0, |p| p + 1);
    let mut names = std::mem::take(&mut f.mats);
    let mut look = std::mem::take(&mut f.look.materials);
    let mut slot = |m: &str| -> u32 {
        names.iter().position(|x| x == m).unwrap_or_else(|| { if look.len() == names.len() { look.push(crate::gltf::plain_material(m)) } names.push(m.to_string()); names.len() - 1 }) as u32
    };
    let mut made = Vec::new();
    for w in &r.grafts {
        if let What::Crust(c) = &w.what {
            let more = crusted(f, &mut s, w, c, Lay { places, face: face.clone(), fine, size, part: next, bones: &bones, mats: &mut slot }).map_err(|e| fault(w, e))?;
            next += more.len() as u32;
            made.extend(more);
            continue;
        }
        let mut spots: Vec<(V3, V3)> = Vec::new();
        let tree = Bvh::new(s.t.iter().filter(|t| t.part == 0).map(|t| t.v.map(|v| s.p[v as usize].at)).collect());
        if let What::Horn(h) = &w.what {
            horn::rows(h, &w.at, &bones, &tree, face.as_ref(), &mut |a, d| spots.push((a, d))).map_err(|e| fault(w, gone(e, !made.is_empty())))?;
        } else {
            spots.push(super::mount::point(&bones, &tree, &w.at).map_err(|e| fault(w, gone(e, !made.is_empty())))?);
        }
        if w.both {
            for (a, d) in spots.clone() {
                if a[0].abs() < 1e-3 && d[0].abs() < 1e-2 { continue }
                let m = |v: V3| [-v[0], v[1], v[2]];
                // On the skin of that side: the two need not be alike.
                spots.push((tree.nearest(m(a), 0.2 * size).map_or(m(a), |n| n.1), m(d)));
            }
        }
        for (k, (at, d)) in spots.into_iter().enumerate() {
            let mut site = Site { s: &mut s, frame: Frame::new(at, d, 0.), seed: w.seed.wrapping_mul(31).wrapping_add(k as u32 * 7919).wrapping_add(made.len() as u32), fine, mats: &mut slot, part: next, size };
            let mirrored = d[0] < 0.;
            let more = match &w.what {
                What::Maw(m) => maw::cut(&mut site, m),
                What::Eye(e) => eye::set(&mut site, e),
                What::Horn(h) => horn::grow(&mut site, h, mirrored),
                What::Crust(_) => Ok(Vec::new()),
            }.map_err(|e| fault(w, e))?;
            next += more.len() as u32;
            made.extend(more);
        }
    }
    (f.mats, f.look.materials) = (names, look);
    // Named like the others, if those are.
    if f.parts.len() as u32 + made.len() as u32 == next { f.parts.extend(made) }
    s.onto(f, r.base.is_none());
    Ok(())
}

/// What a crust is laid with.
struct Lay<'a> {
    /// How many crusts the body has.
    places: usize,
    face: Option<crate::rig::human::head::Face>,
    fine: bool,
    size: f32,
    part: u32,
    bones: &'a [crate::recipe::BoneRecipe],
    mats: &'a mut dyn FnMut(&str) -> u32,
}

fn crusted(f: &Figure, s: &mut Soup, g: &Graft, c: &crust::Crust, l: Lay) -> Result<Vec<String>, String> {
    use crate::hide::{ground::Ground, places::{Where, WORDS}};
    let mut mesh = relay_mesh::Mesh::from_triangles(s.p.iter().map(|p| p.at).collect(), &s.t.iter().filter(|t| t.part == 0).map(|t| t.v).collect::<Vec<_>>());
    mesh.layers.clear();
    let hangs: Vec<super::Hang> = s.p.iter().map(|p| super::hang_on(p.hang.clone(), 4)).collect();
    let ground = Ground::new(f, &mesh, &hangs, l.face.clone(), |_| true);
    let mut of = Vec::new();
    if let Some(w) = WORDS.iter().find(|w| **w == g.at) {
        if crate::hide::places::of_face(w) && l.face.is_none() { return Err(format!("crust() at {w:?}: this body has no head to have that on")) }
        of.push(Where::Word(w));
    } else {
        let look = crate::star_lines::look(l.bones, &g.at).map_err(|e| format!("crust() `at`: {e}"))?.map(|x| x as f32);
        for x in [1f32, -1.] {
            if x < 0. && (!g.both || look[0].abs() < 1e-4 && look[3].abs() < 1e-3) { continue }
            let (from, way) = ([look[0] * x, look[1], look[2]], [look[3] * x, look[4], look[5]]);
            let foot = ground.out(from, way, 0.8 * l.size).or_else(|| ground.near(from, 0.3 * l.size)).ok_or_else(|| format!("crust() at {:?}: there is no skin there", g.at))?;
            of.push(Where::Round { at: foot.at, up: foot.up, r: c.reach as f32, rim: 0. });
        }
    }
    let mut site = Site { s, frame: Frame::new([0.; 3], [0., -1., 0.], 0.), seed: g.seed, fine: l.fine, mats: l.mats, part: l.part, size: l.size };
    crust::lay(&mut site, c, &ground, &of, l.places)
}

/// Whether a recipe's place is said well enough to be looked for.
pub fn placed(at: &str) -> bool {
    super::mount::is(&Spot::On(at.to_string()))
}

/// A recipe's texture with paint for the materials of its grafts that it does not name; none when it names them all.
pub fn painted(r: &FigureRecipe, t: &crate::tex::Texture) -> Option<crate::tex::Texture> {
    let mut out: Option<crate::tex::Texture> = None;
    for g in &r.grafts {
        let own: Vec<(&str, &String)> = match &g.what {
            What::Maw(m) => vec![("flesh", &m.flesh), ("fang", &m.fang)],
            What::Eye(e) => vec![("flesh", &e.flesh), ("eyeball", &e.ball)],
            What::Horn(h) => vec![(if h.kind == "tusk" { "fang" } else { "horn" }, &h.mat)],
            What::Crust(c) => vec![("bone", &c.mat)],
        };
        for (kind, name) in own {
            let t = out.as_ref().unwrap_or(t);
            if t.mats.iter().any(|m| m.0 == *name) { continue }
            let color = if let What::Crust(c) = &g.what { c.color } else { None };
            let Some(layers) = paint::coats(kind, color, None, 0.4, 1) else { continue };
            let mut t = t.clone();
            t.mats.push((name.clone(), crate::tex::Mat { layers }));
            out = Some(t);
        }
    }
    out
}

/// The materials of what grows on a skin or is cut into it.
pub fn mats(r: &FigureRecipe) -> Vec<String> {
    r.grafts.iter().flat_map(|g| match &g.what {
        What::Maw(m) => vec![m.flesh.clone(), m.fang.clone()],
        What::Eye(e) => vec![e.ball.clone(), e.flesh.clone()],
        What::Horn(h) => vec![h.mat.clone()],
        What::Crust(c) => vec![c.mat.clone()],
    }).collect()
}

/// A texture with bone over the paint of whatever skin has a crust; none where no call asks for one.
pub fn boned(r: &FigureRecipe, f: &Figure, skins: &[String], t: &crate::tex::Texture) -> Option<crate::tex::Texture> {
    let all: Vec<(&crust::Crust, u32)> = r.grafts.iter().filter_map(|g| if let What::Crust(c) = &g.what { Some((c, g.seed)) } else { None }).collect();
    let (c, seed) = all.first()?;
    // The first with a colour has it for all: they are one bone.
    let color = all.iter().find_map(|a| a.0.color).or(c.color);
    let (mat, part) = (f.mesh.u32s("mat").unwrap_or_default(), f.mesh.u32s("part").unwrap_or_default());
    let mine = |n: &str| if skins.is_empty() { mat.iter().enumerate().any(|(i, m)| part.get(i).is_none_or(|p| *p == 0) && f.mats.get(*m as usize).is_some_and(|x| x == n)) } else { skins.iter().any(|s| s == n) };
    let mut t = t.clone();
    t.mats.iter_mut().filter(|m| mine(&m.0)).for_each(|m| m.1.layers.extend(paint::crusted(color, *seed)));
    Some(t)
}
