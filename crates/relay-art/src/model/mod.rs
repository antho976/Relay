//! What a modeller reaches for past cutting and bevelling: copies in rows, rings, along lines and
//! strewn over a surface; sections, rope, chain and threads run along a line; bodies pushed, bent
//! and wrapped; panels, grooves and small parts on hard surfaces; and meshes put in order. A recipe
//! writes them in the same expression as every other solid (`star_model`); [`work`] makes them.

pub mod curve;
pub mod form;
pub mod order;
pub mod place;
pub mod text;

/// `art_spec("modelling")`.
pub const MODELLING: &str = r##"What a solid can do beyond cuts and bevels (art_spec("solids")). Each call gives a new solid; every one is good with no options.

Copies. s.array(n, step, rot, scale)   n a number, or (nx, ny, nz) with step=(dx, dy, dz) for a grid
  s.around(n, axis="z", r=0, turn=360, rise=0)   r moves each out first; rise= climbs, as a spiral stair does
  s.along(path, n | every, twist, scale)   x goes along it, z is up; scale and twist: numbers or lambda t: (t 0 to 1)
  s.mirror("x", weld=True)   with its other half, one body      s.scatter(on, n | density, scale=(.8, 1.2), seed)
  solid.scatter([a, b], on=ground, n=200)   several kinds, none in another. by= a tex field
  says where (tex.noise("fbm", .5).step(.4, .6)); slope=(0, 30) how steep; align=0 upright; sink= how deep; gap= how far apart
  s.rivets(every=.05, r=.006, inset, side="top", how="dome", head=solid)   along the rims of its flat faces: only the rivets
Paths (lists of points, for tube, sweep, rope, along ..): path.spline(pts) .arc(r, a0, a1) .circle(r) .helix(r, h, turns)
  .hang(a, b, slack=.1) .even(pts, n | every) .round(pts, r) .length(pts) .svg(d, size)
  What shines wants path.spline(pts, 48, fair=True) and seg=128: a glass, a bottle, a bell. Else its highlights have a corner at each point
Along a path. solid.sweep(section, path, size, scale, twist, closed)   section: points (x right, y up), or a name: round square
  diamond hexagon half_round blade strap angle channel tee i_beam rail gutter ogee cove ovolo bead crown skirting architrave step; scale and twist: numbers or lambda t:, so a horn is scale=lambda t: 1 - t
  solid.rope(path, r, strands=3, bound=False)   solid.braid(path, r, strands=3)   solid.chain(path, wire, how="oval"|"round"|"square"|"stud")
  Strands and links have as many sides as their length allows; seg= says otherwise.
Parts. solid.bolt(r, l, head="hex"|"square"|"round"|"socket"|"eye") .nut(r) .thread(r, h) .spring(r, h, turns, wire) .rivet(r, how)
  solid.gear(teeth, module, t, hole, spokes, helix)   two of one module run together, (teeth1 + teeth2) * module / 2 apart
  solid.grille(w, h, cell, wall, t, how="hex"|"square"|"round"|"diamond"|"slots")
  solid.text("Inn", size=.1, t=.01, font="serif"|"sans"|"runes")   raised if added, carved if cut; mid=True: its middle at `at`, as one letter's is, for a key; tube=.012: a neon tube along its outlines   solid.svg(d, size, t)
Faces. s.inset(by, deep, side="top")  s.extrude(by, side, inset)   side: top bottom front back left right sides all, or a direction
  s.grooves(every | at=[..], axis="z", w, deep)   s.greeble(size, side, share, seed)   machine parts: only the parts
Form. a.blend(b, c, r=.05)   melted together, edges kept elsewhere      s.offset(by)   s.follow(path)   bent along it
  s.lattice(lambda x, y, z: (dx, dy, dz), n=4)   x y z 0 to 1 across it, dx dy dz metres   s.wrap(on, offset=.002, way=(0, 0, -1))   laid on another's skin
Mesh. s.remesh(edge)   even triangles, sharp edges kept    s.remesh(voxel=.01)   one closed skin over anything
  s.mend(loose=.01)   a file's holes, turned faces and loose bits put right
  s.fit(height=1.8, pivot="base", up="y")   its size, pivot and up      s.trim(v0, v1)   UVs in a band of a trim sheet
  s.bounds()   ((x, y, z), (x, y, z)), to place others by
a.done(lods="auto")   as many as it needs, each for its size on the screen
a.done(collide="convex", hulls=8)   in convex pieces; also "box" "ball" "capsule", which cost a game least. Nanite: Unreal's import turns it on
from 10,000 triangles by itself.
```
a = Asset("SM_WellHead")
a.add(solid.cyl(.5, .7, at=(0, 0, .35), seg=48).cut(solid.cyl(.38, 2, seg=48)).grooves(every=.14, w=.01), "Stone")
a.add(solid.box((.09, .09, 1.5), at=(.5, 0, .75), bev=.008).around(2), "Wood")
a.add(solid.cyl(.05, 1.1, at=(0, 0, 1.35), rot=(0, 90, 0)), "Wood")
a.add(solid.rope([(0, -.05, 1.35), (0, -.05, .5)], r=.012), "Rope")
a.add(solid.bolt(.012, .05).move(at=(.56, 0, 1.35), rot=(0, -90, 0)).around(2), "Iron")
a.done(collide="convex", lods="auto")
```
Bridge, hatch, gears, lamp, horn, rune stone: crates/relay-art/recipes/modelling.star."##;

use crate::recipe::{Shape, Solid, Uv};
use crate::shapes::shape_mesh;
use crate::solid::Files;
use rayon::prelude::*;
use relay_mesh::math::{Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::sync::Arc;

/// One step of a solid that this module makes.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub enum Op {
    /// Copies of the shapes, each where it is put: which shape, and where.
    Copies { of: Vec<Shape>, #[serde(serialize_with = "places")] at: Vec<(u32, Xf)> },
    Scatter(place::Scatter),
    Studs(place::Studs),
    Sweep(curve::Sweep),
    Rope(curve::Rope),
    Chain(curve::Chain),
    Thread(curve::Thread),
    Lattice(form::Lattice),
    Follow(form::Follow),
    Wrap(form::Wrap),
    Panel(form::Panel),
    Grooves(form::Grooves),
    Greeble(form::Greeble),
    Fuse(form::Fuse),
    /// One side of a plane through the origin and its mirror image, as one body.
    Halves { of: Shape, axis: u8, keep: i8 },
    Remesh { of: Shape, edge: f64, sharp: f64 },
    Mend(order::Mend),
    Fit(order::Fit),
    Trim(order::Trim),
    /// A flat plate, no triangle of it without width.
    Flat(Shape),
    Grown(crate::world::Grown),
    Forged(crate::forge::Forged),
    /// A wire or a strap with the joints at its ends.
    Tied(crate::forge::tie::Tie),
    Fasten(crate::forge::fasten::Fasten),
    Hat(Box<crate::forge::hat::Hat>),
    Vehicle(crate::vehicle::Piece),
}

fn places<S: serde::Serializer>(at: &[(u32, Xf)], s: S) -> Result<S::Ok, S::Error> {
    s.collect_seq(at.iter().map(|(i, x)| (i, x.0)))
}

pub fn solid(op: Op) -> Shape {
    Shape::Solid(Box::new(Solid::Model(Box::new(op))))
}

pub fn work(op: &Op, files: &Files) -> Result<Mesh, String> {
    match op {
        Op::Copies { of, at } => place::copies(&meshes(of, files)?, at),
        Op::Scatter(s) => place::scatter(s, files),
        Op::Studs(s) => place::studs(s, files),
        Op::Sweep(s) => curve::sweep(s),
        Op::Rope(s) => curve::rope(s),
        Op::Chain(s) => curve::chain(s),
        Op::Thread(s) => Ok(curve::thread(s)),
        Op::Lattice(s) => form::lattice(s, mesh_of(&s.of, files)?),
        Op::Follow(s) => form::follow(s, mesh_of(&s.of, files)?),
        Op::Wrap(s) => form::wrap(s, mesh_of(&s.of, files)?, &mesh_of(&s.on, files)?),
        Op::Panel(s) => form::panel(s, mesh_of(&s.of, files)?),
        Op::Grooves(s) => form::grooves(s, mesh_of(&s.of, files)?),
        Op::Greeble(s) => form::greeble(s, &mesh_of(&s.on, files)?),
        Op::Fuse(s) => form::fuse(s, &meshes(&s.of.iter().map(form::rounder).collect::<Vec<_>>(), files)?).map(unslivered),
        Op::Flat(s) => Ok(unslivered(mesh_of(s, files)?)),
        Op::Halves { of, axis, keep } => order::halves(&mesh_of(of, files)?, *axis as usize, *keep),
        Op::Remesh { of, edge, sharp } => order::remesh(&mesh_of(of, files)?, *edge as f32, *sharp as f32),
        Op::Mend(s) => order::mend(s, &mesh_of(&s.of, files)?),
        Op::Fit(s) => order::fit(s, mesh_of(&s.of, files)?),
        Op::Trim(s) => order::trim(s, mesh_of(&s.of, files)?),
        Op::Grown(s) => crate::world::grow(s),
        Op::Forged(s) => crate::forge::make(s),
        Op::Tied(s) => crate::forge::tie::make(s, &mesh_of(&s.on, files)?),
        Op::Vehicle(s) => crate::vehicle::make(s),
        Op::Fasten(s) => crate::forge::fasten::make(s, &mesh_of(&s.a, files)?, &mesh_of(&s.b, files)?),
        Op::Hat(s) => crate::forge::hat::make(s, files),
    }
}

/// A shape to be used many times or worked on: what is sculpted is thinned first.
fn mesh_of(s: &Shape, files: &Files) -> Result<Mesh, String> {
    thinned(s, files, 6000)
}

pub fn thinned(s: &Shape, files: &Files, most: usize) -> Result<Mesh, String> {
    let m = shape_mesh(s, files)?;
    Ok(if crate::sculpt::is_fine(s) { crate::sculpt::net::thin(&m, most, false) } else { m })
}

fn meshes(of: &[Shape], files: &Files) -> Result<Vec<Mesh>, String> {
    of.par_iter().map(|s| mesh_of(s, files)).collect()
}

/// The shapes a step works on.
pub fn each<'a>(op: &'a Op, f: &mut dyn FnMut(&'a Shape)) {
    match op {
        Op::Copies { of, .. } => of.iter().for_each(f),
        Op::Scatter(s) => { s.of.iter().for_each(&mut *f); f(&s.on) }
        Op::Studs(s) => { f(&s.of); f(&s.on) }
        Op::Lattice(s) => f(&s.of),
        Op::Follow(s) => f(&s.of),
        Op::Fasten(s) => { f(&s.a); f(&s.b) }
        Op::Tied(s) => f(&s.on),
        Op::Wrap(s) => { f(&s.of); f(&s.on) }
        Op::Panel(s) => f(&s.of),
        Op::Grooves(s) => f(&s.of),
        Op::Greeble(s) => f(&s.on),
        Op::Fuse(s) => s.of.iter().for_each(f),
        Op::Halves { of, .. } | Op::Remesh { of, .. } | Op::Flat(of) => f(of),
        Op::Mend(s) => f(&s.of),
        Op::Fit(s) => f(&s.of),
        Op::Trim(s) => f(&s.of),
        Op::Hat(h) => if let Some((w, _)) = &h.with { f(w) },
        Op::Sweep(_) | Op::Rope(_) | Op::Chain(_) | Op::Thread(_) | Op::Grown(_) | Op::Forged(_) | Op::Vehicle(_) => {}
    }
}

/// Two triangles by number, and what they became.
type Turn = ([usize; 2], [[u32; 3]; 2]);

/// Triangles of no width given one by turning the line they share with the next.
fn turned(mut t: Vec<[u32; 3]>, at: impl Fn(u32) -> [f64; 3]) -> (Vec<[u32; 3]>, Vec<Turn>) {
    use curve::{inner, long, minus, outer};
    let mut done = Vec::new();
    let thin = |t: &[u32; 3]| { let p = t.map(&at); let l = (0..3).map(|k| long(minus(p[(k + 1) % 3], p[k]))).fold(0., f64::max); long(outer(minus(p[1], p[0]), minus(p[2], p[0]))) < l * l * 1e-4 };
    for _ in 0..4 {
        let bad: Vec<usize> = (0..t.len()).filter(|i| thin(&t[*i])).collect();
        if bad.is_empty() { break }
        let mut by: std::collections::HashMap<(u32, u32), usize> = Default::default();
        t.iter().enumerate().for_each(|(i, t)| for k in 0..3 { by.insert((t[k], t[(k + 1) % 3]), i); });
        let before = done.len();
        let mut used = std::collections::HashSet::new();
        for i in bad {
            // Its longest side, a to b, with c between them.
            let k = (0..3).max_by(|x, y| { let l = |k: usize| long(minus(at(t[i][(k + 1) % 3]), at(t[i][k]))); l(*x).total_cmp(&l(*y)) }).unwrap_or(0);
            let (a, b, c) = (t[i][k], t[i][(k + 1) % 3], t[i][(k + 2) % 3]);
            let Some(&j) = by.get(&(b, a)) else { continue };
            if j == i || used.contains(&i) || used.contains(&j) || thin(&t[j]) { continue }
            let Some(&d) = t[j].iter().find(|v| **v != a && **v != b) else { continue };
            let n = |t: [u32; 3]| { let p = t.map(&at); outer(minus(p[1], p[0]), minus(p[2], p[0])) };
            let (old, x, y) = (n(t[j]), [a, d, c], [d, b, c]);
            if inner(n(x), old) <= 0. || inner(n(y), old) <= 0. { continue }
            used.extend([i, j]);
            (t[i], t[j]) = (x, y);
            done.push(([i, j], [x, y]));
        }
        if done.len() == before { break }
    }
    (t, done)
}

/// The same of a mesh, whose UVs are laid flat.
fn unslivered(m: Mesh) -> Mesh {
    let mut m = m.weld(1e-7).triangulate();
    let old: Vec<[u32; 3]> = m.tris().collect();
    let (new, done) = turned(old.clone(), |v| m.positions[v as usize].map(f64::from));
    if done.is_empty() { return m }
    if let Some(uv) = m.v2s("uv").map(<[[f32; 2]]>::to_vec) {
        let mut to = uv.clone();
        let mut of = old;
        let mut now = uv;
        for ([i, j], [x, y]) in done {
            // What each of its four points had in the two it was.
            let has = |v: u32| [j, i].into_iter().find_map(|f| of[f].iter().position(|x| *x == v).map(|k| now[f * 3 + k])).unwrap_or_default();
            let (p, q) = (x.map(has), y.map(has));
            for k in 0..3 { to[i * 3 + k] = p[k]; to[j * 3 + k] = q[k] }
            (of[i], of[j]) = (x, y);
            now.clone_from(&to);
        }
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(to)));
    }
    m.corner_verts = Arc::new(new.into_iter().flatten().collect());
    m
}

/// Whether a shape's own UVs are kept when nothing is said of them, or laid by the side a face looks to.
pub fn uv_of(s: &Shape) -> Uv {
    let mut at = s;
    while let Shape::Solid(b) = at {
        match b.as_ref() {
            Solid::Model(o) => return if keeps_uv(o) { Uv::Kept } else { Uv::Box },
            Solid::Moved { of, .. } | Solid::Smooth { of, .. } | Solid::Fewer { of, .. } => at = of,
            _ => break,
        }
    }
    crate::cloth::uv_of(s)
}

fn keeps_uv(op: &Op) -> bool {
    let of = |s: &Shape| uv_of(s) == Uv::Kept || matches!(s, Shape::Tube { .. });
    match op {
        Op::Sweep(_) | Op::Rope(_) | Op::Chain(_) | Op::Trim(_) | Op::Forged(_) | Op::Fasten(_) | Op::Hat(_) | Op::Tied(_) => true,
        Op::Copies { of: s, .. } => s.iter().all(of),
        Op::Scatter(s) => s.of.iter().all(of),
        Op::Studs(s) => of(&s.of),
        Op::Lattice(s) => of(&s.of),
        Op::Follow(s) => of(&s.of),
        Op::Wrap(s) => of(&s.of),
        Op::Fit(s) => of(&s.of),
        Op::Grown(s) => s.keeps_uv(),
        _ => false,
    }
}

/// Whether how many sides it has is its generator's choice, not its recipe's.
pub fn own_sides(s: &Shape) -> bool {
    let Shape::Solid(s) = s else { return false };
    match &**s {
        Solid::Moved { of, .. } => own_sides(of),
        Solid::Model(o) => match &**o { Op::Grown(_) | Op::Forged(_) | Op::Fasten(_) | Op::Hat(_) | Op::Tied(_) | Op::Vehicle(_) => true, Op::Rope(r) => r.seg == 0, Op::Chain(c) => c.seg == 0, _ => false },
        _ => false,
    }
}

/// A shape's generators set to make their `level`th sparser version, or none if it has none.
pub fn at_level(s: &Shape, level: u8) -> Option<Shape> {
    let Shape::Solid(b) = s else { return None };
    let deep = |of: &Shape| at_level(of, level);
    Some(Shape::Solid(Box::new(match b.as_ref() {
        Solid::Model(m) => match m.as_ref() {
            Op::Grown(g) if g.fine() => return None,
            Op::Grown(g) => { let mut g = g.clone(); g.level = level; Solid::Model(Box::new(Op::Grown(g))) }
            Op::Copies { of, at } => {
                let new: Vec<Option<Shape>> = of.iter().map(deep).collect();
                if new.iter().all(Option::is_none) { return None }
                Solid::Model(Box::new(Op::Copies { of: new.into_iter().zip(of).map(|(n, o)| n.unwrap_or_else(|| o.clone())).collect(), at: at.clone() }))
            }
            _ => return None,
        },
        Solid::Moved { of, xf } => Solid::Moved { of: deep(of)?, xf: *xf },
        _ => return None,
    })))
}

/// Triangles being put together, each corner with its UV.
#[derive(Default, Clone)]
pub struct Skin {
    pub p: Vec<V3>,
    pub tris: Vec<[u32; 3]>,
    pub uv: Vec<[f32; 2]>,
    pub wear: Vec<f32>,
    /// What wind moves, 0 to 1 a point, where anything of it does.
    pub wind: Vec<f32>,
    /// Whether what is put in now is round, however few its sides; and what was, a triangle each.
    pub soft: bool,
    /// Whether each side is flat, however little it turns from the next.
    pub hard: bool,
    pub softs: Vec<f32>,
}

impl Skin {
    pub fn point(&mut self, p: V3) -> u32 {
        self.p.push(p);
        self.p.len() as u32 - 1
    }

    pub fn blown(&mut self, p: V3, wind: f32) -> u32 {
        self.wind.resize(self.p.len(), 0.);
        self.wind.push(wind);
        self.point(p)
    }

    pub fn tri(&mut self, v: [u32; 3], uv: [[f32; 2]; 3]) {
        self.tris.push(v);
        self.uv.extend(uv);
        self.wear.push(0.);
        self.softs.push(if self.hard { -1. } else { self.soft as u8 as f32 });
    }

    pub fn quad(&mut self, v: [u32; 4], uv: [[f32; 2]; 4]) {
        self.tri([v[0], v[1], v[2]], [uv[0], uv[1], uv[2]]);
        self.tri([v[0], v[2], v[3]], [uv[0], uv[2], uv[3]]);
    }

    /// Loops of equal length joined one to the next, counter-clockwise seen from where they start; a loop
    /// of one point is a tip. `us` goes along and `vs` round, with one more than there are points.
    pub fn rings(&mut self, rings: &[Vec<V3>], us: &[f32], vs: &[f32], closed: bool) {
        let id: Vec<Vec<u32>> = rings.iter().map(|r| r.iter().map(|p| self.point(*p)).collect()).collect();
        let n = rings.iter().map(Vec::len).max().unwrap_or(0);
        for i in 0..if closed { rings.len() } else { rings.len().saturating_sub(1) } {
            let (a, b) = (&id[i], &id[(i + 1) % id.len()]);
            let (ua, ub) = (us[i], us[(i + 1).min(us.len() - 1)]);
            for j in 0..n {
                let k = (j + 1) % n;
                let (va, vb) = (vs[j], vs[j + 1]);
                match (a.len() > 1, b.len() > 1) {
                    (true, true) => self.quad([a[j], b[j], b[k], a[k]], [[ua, va], [ub, va], [ub, vb], [ua, vb]]),
                    (true, false) => self.tri([a[j], b[0], a[k]], [[ua, va], [ub, (va + vb) / 2.], [ua, vb]]),
                    (false, true) => self.tri([a[0], b[j], b[k]], [[ua, (va + vb) / 2.], [ub, va], [ub, vb]]),
                    _ => {}
                }
            }
        }
    }

    /// Closes the end of what [`Skin::rings`] made, by the flat outline its loop was drawn from.
    pub fn cap(&mut self, ring: &[V3], flat: &[[f64; 2]], end: bool) {
        if ring.len() < 3 { return }
        let id: Vec<u32> = ring.iter().map(|p| self.point(*p)).collect();
        for t in turned(relay_mesh::tri::polygon(flat, &[]), |v| [flat[v as usize][0], flat[v as usize][1], 0.]).0 {
            let [a, b, c] = t.map(|i| flat[i as usize]);
            let ccw = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]) > 0.;
            let t = if ccw != end { t } else { [t[0], t[2], t[1]] };
            self.tri(t.map(|i| id[i as usize]), t.map(|i| flat[i as usize].map(|x| x as f32)));
        }
    }

    /// Another's triangles, its points put where `at` says.
    pub fn copy(&mut self, of: &Skin, at: impl Fn(V3) -> V3) {
        let first = self.p.len() as u32;
        if !of.wind.is_empty() {
            self.wind.resize(self.p.len(), 0.);
            self.wind.extend(&of.wind);
            self.wind.resize(self.p.len() + of.p.len(), 0.);
        }
        self.p.extend(of.p.iter().map(|p| at(*p)));
        self.tris.extend(of.tris.iter().map(|t| t.map(|v| v + first)));
        self.uv.extend(&of.uv);
        self.wear.extend(&of.wear);
        self.softs.extend(&of.softs);
    }

    pub fn add(&mut self, of: &Skin) {
        self.copy(of, |p| p);
    }

    /// As a mesh, points that lie on each other made one.
    pub fn mesh(self) -> Mesh {
        let mut m = Mesh::from_triangles(self.p, &self.tris);
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(self.uv)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(self.wear)));
        if self.softs.iter().any(|s| *s != 0.) { m.set_layer("soft", Domain::Face, Data::F32(Arc::new(self.softs))) }
        if !self.wind.is_empty() {
            let mut w = self.wind;
            w.resize(m.vertices(), 0.);
            m.set_layer(WIND, Domain::Point, Data::F32(Arc::new(w)));
        }
        m.weld(1e-7)
    }
}

/// The point layer that says how much wind moves a place.
pub const WIND: &str = "mark:wind";

/// The same numbers from the same seed on any machine.
#[derive(Clone)]
pub struct Dice(u64);

impl Dice {
    pub fn new(seed: u64, k: u64) -> Dice {
        Dice(seed.wrapping_mul(0xD6E8_FEB8_6659_FD93) ^ k.wrapping_mul(0x9E37_79B9_7F4A_7C15) ^ 0x5851_F42D)
    }

    #[allow(clippy::should_implement_trait)]
    pub fn next(&mut self) -> f64 {
        self.0 = self.0.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = self.0;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        ((z ^ (z >> 31)) >> 11) as f64 / (1u64 << 53) as f64
    }

    pub fn from(&mut self, a: f64, b: f64) -> f64 {
        a + (b - a) * self.next()
    }

    /// Either side of `a`, by up to a share `by` of it.
    pub fn about(&mut self, a: f64, by: f64) -> f64 {
        a * (1. + by * (2. * self.next() - 1.))
    }

    pub fn below(&mut self, n: usize) -> usize {
        ((self.next() * n as f64) as usize).min(n.saturating_sub(1))
    }

    /// Which of some, each as likely as its share of the running sums.
    pub fn pick(&mut self, sums: &[f64]) -> usize {
        let x = self.next() * sums.last().copied().unwrap_or(0.);
        sums.partition_point(|s| *s < x).min(sums.len().saturating_sub(1))
    }
}
