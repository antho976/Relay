//! Everything a picture is of, as triangles in the world with what they are made of, in one tree.

use super::lamps;
use super::light::{Group, Light, Lights, Lit, World};
use super::material::{Holes, Material};
use rayon::prelude::*;
use super::crowd::{Crowd, Twin};
use relay_mesh::bvh::{Bvh, Moving, Wide};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};
use relay_mesh::Mesh;
use std::collections::HashMap;

/// A mesh put somewhere: `normal`, `uv` and `color` a corner where it has them, `mat` a face.
pub struct Thing<'a> {
    pub mesh: &'a Mesh,
    pub mats: &'a [Material],
    pub xf: Xf,
    /// The camera sees it; when not, it still shades, mirrors and lights the rest.
    pub seen: bool,
    /// What the picture is of, and not what it stands on.
    pub subject: bool,
    /// Where it is again and again in what `xf` places: held once however many there are. Empty: once, at `xf`.
    pub many: &'a [Twin],
}

/// Where a ray met a triangle, and where on it: `u` towards its second corner, `v` its third.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Met {
    pub t: f32,
    pub u: f32,
    pub v: f32,
    pub tri: u32,
    /// Which of the scene's copies it is on; [`ONCE`] for what is there once.
    pub of: u32,
}

pub const ONCE: u32 = u32::MAX;

/// What a triangle holds besides its corners.
#[derive(Debug, Clone, Copy)]
pub struct Face {
    pub normal: [V3; 3],
    pub uv: [[f32; 2]; 3],
    pub color: [[u8; 4]; 3],
    pub mat: u32,
    /// Where its light is aimed for, or `u32::MAX`.
    pub group: u32,
    pub seen: bool,
    pub subject: bool,
    /// Its normals all face as it does: nothing to put right for a shadow.
    pub flat: bool,
}

/// A floor without end that only takes shadows, at a height.
#[derive(Debug, Clone, Copy)]
pub struct Catch {
    pub z: f32,
    /// How much light it throws back up at what stands on it.
    pub color: f32,
}

/// What goes about while the picture is taken: the last of the scene's triangles, from `first` on.
struct Goes {
    first: u32,
    tree: Moving,
    /// The way of each corner at each moment, a triangle's one after another ([`packed`]).
    normals: Vec<[u32; 3]>,
}

impl Goes {
    /// Apart from the one place that asks, which mostly has a triangle that stands still.
    #[inline(never)]
    fn ways(&self, tri: u32, when: f32) -> [V3; 3] {
        let (k, t) = self.tree.moment(when);
        let i = tri as usize * (self.tree.steps() + 1) + k;
        let (a, b) = (self.normals[i].map(unpacked), self.normals[i + 1].map(unpacked));
        std::array::from_fn(|c| std::array::from_fn(|x| a[c][x] + (b[c][x] - a[c][x]) * t))
    }
}

pub struct Scene {
    /// What stands still. What does not is in `goes`, and nothing is where nothing moves.
    tree: Wide,
    goes: Option<Goes>,
    /// What is there many times. Its triangles are the last ones, where they are in the thing itself.
    crowd: Crowd,
    /// Where each triangle is; one that goes about, half way through the time the picture takes.
    pub tris: Vec<[V3; 3]>,
    pub faces: Vec<Face>,
    pub mats: Vec<Material>,
    /// Which of the things each of them is of.
    pub whose: Vec<u32>,
    pub lights: Lights,
    pub catch: Option<Catch>,
    /// Some surface has holes, or glass, or is not for the camera: rays have to ask.
    pub asks: bool,
    pub notes: Vec<String>,
    /// Light its matte places are known to get, once [`super::pool::fill`] has found it.
    pub pool: Option<super::pool::Pool>,
    /// Haze and smoke, once [`Scene::light_air`] has found the light in it.
    pub air: Option<Box<super::volume::Air>>,
    /// The sky as the eye has it, and the air of a wide view.
    pub plate: Option<super::sky::Plate>,
    pub wide: Option<super::far::Far>,
    /// Hair as strands, where any is.
    pub hair: Option<Box<super::hair::Hair>>,
    /// Orbs, beams and other light with a shape.
    pub glows: Option<Box<crate::fx::Glows>>,
    /// How wide a pixel is at the eye, and how much wider a metre on, in metres; 0 is not known.
    pub pixel: [f32; 2],
}

/// A triangle that goes about: where it is in the list, and its corners and their ways at each moment.
type Going = (u32, Vec<[V3; 3]>, Vec<[u32; 3]>);

/// How much more a small flame gives than its picture's brightness has it, and what that comes to at most: square metres of it as seen from
/// one side. A torch as large as that gives what it shows.
const CAST: [f32; 2] = [110., 0.016];

/// What flames drawn as things (a lantern's, a candle's) cast. A picture shows one far darker than it is beside all it lights: the rest comes from a
/// ball round it that no path meets. No more than `room` of them.
pub fn cast(things: &[Thing], room: usize) -> Vec<Light> {
    let mut out: Vec<Light> = Vec::new();
    for t in things {
        let (mat, uv) = (t.mesh.u32s("mat"), t.mesh.v2s("uv"));
        for (k, m) in t.mats.iter().enumerate().filter(|(_, m)| m.name.to_lowercase().contains("flame") && m.emit.iter().any(|e| *e > 0.)) {
            let (mut sum, mut all, mut lit) = ([0f32; 3], 0f32, Vec::new());
            for f in (0..t.mesh.corners() / 3).filter(|f| mat.map_or(0, |m| m[*f] as usize).min(t.mats.len() - 1) == k) {
                let corners = [0, 1, 2].map(|c| t.mesh.positions[t.mesh.corner_verts[f * 3 + c] as usize]);
                let area = len(cross(sub(corners[1], corners[0]), sub(corners[2], corners[0]))) / 2.;
                // By where it lies in its picture, of which a flame is a small part.
                let mid = uv.map_or([0.; 2], |u| [0, 1].map(|x| (u[f * 3][x] + u[f * 3 + 1][x] + u[f * 3 + 2][x]) / 3.));
                sum = add(sum, mul(m.read(mid, [1.; 3], 1.5, 0., f32::MAX).emit, area));
                all += area;
                lit.push(Lit { tri: f as u32, corners, area });
            }
            if all <= 0. { continue }
            let glow = mul(sum, 1. / all);
            for (at, r, area) in lamps::flames(&lit) {
                let gives = (CAST[0] * area).min(CAST[1]) - area;
                if gives <= 0. { continue }
                // As much each way as the flame seen from a side would, that much brighter.
                let ball = |x: &Xf| {
                    let (o, by) = (x.point(at), (x.determinant().abs() as f32).cbrt());
                    Light { glow: mul(glow, gives / (std::f32::consts::PI * r * r)), ghost: true, ..Light::ball(o, r * by, [1.; 3]) }
                };
                if t.many.is_empty() { out.push(ball(&t.xf)) } else { out.extend(t.many.iter().take(room).map(|c| ball(&t.xf.then_after(&c.place())))) }
            }
        }
    }
    out.truncate(room);
    out
}

impl Scene {
    pub fn new(things: &[Thing], list: Vec<Light>, world: std::sync::Arc<World>, catch: Option<Catch>) -> Scene {
        Scene::over(&[things], 0., list, world, catch)
    }

    /// The same things at each of an odd number of moments, evenly through the time the picture takes; between
    /// two of them all goes straight. A point that never gets `least` metres from its middle place stands still.
    pub fn over(moments: &[&[Thing]], least: f32, list: Vec<Light>, world: std::sync::Arc<World>, catch: Option<Catch>) -> Scene {
        assert!(moments.len() % 2 == 1 && moments.iter().all(|m| m.len() == moments[0].len()), "the same things, at an odd number of moments");
        let things = moments[moments.len() / 2];
        // Of each triangle that goes about: where it is in the list, and its corners and their ways at each moment.
        let mut going: Vec<Going> = Vec::new();
        let mut notes = Vec::new();
        let count = things.iter().map(|t| t.mesh.corners() / 3).sum();
        let (mut tris, mut faces, mut mats): (Vec<[V3; 3]>, Vec<Face>, Vec<Material>) = (Vec::with_capacity(count), Vec::with_capacity(count), Vec::new());
        let mut whose = Vec::new();
        let mut glows: Vec<(Option<usize>, V3, Vec<Lit>)> = Vec::new();
        // What is there many times comes after all that is there once, in its own space.
        let mut kinds: Vec<(std::ops::Range<usize>, &Thing)> = Vec::new();
        let one = |t: &(usize, &Thing)| t.1.many.is_empty();
        for (ti, t) in things.iter().enumerate().filter(one).chain(things.iter().enumerate().filter(|t| !one(t))) {
            let first = mats.len();
            mats.extend(t.mats.iter().cloned());
            if t.mats.is_empty() {
                mats.push(Material::default());
            }
            whose.resize(mats.len(), ti as u32);
            let once = t.many.is_empty();
            // How dense the hair is of what is there many times nothing tells.
            if !once { mats[first..].iter_mut().for_each(|m| m.strips = None) }
            let (m, xf) = (t.mesh, if once { &t.xf } else { &Xf::IDENTITY });
            let points: Vec<V3> = m.positions.par_iter().map(|p| xf.point(*p)).collect();
            let way = turned(xf);
            let flip = xf.determinant() < 0.;
            let (normal, uv, color, mat) = (m.v3s("normal"), m.v2s("uv"), m.rgba8s("color"), m.u32s("mat"));
            let start = tris.len();
            // What stands on nothing seen (no area) is left out: it has no way to face.
            let corners = |f: usize| if flip { [f * 3, f * 3 + 2, f * 3 + 1] } else { [f * 3, f * 3 + 1, f * 3 + 2] };
            let made: Vec<([V3; 3], Face, usize)> = (0..m.corners() / 3).into_par_iter().filter_map(|f| {
                let c = corners(f);
                let tri = c.map(|c| points[m.corner_verts[c] as usize]);
                let raw = cross(sub(tri[1], tri[0]), sub(tri[2], tri[0]));
                if len(raw) <= 0. || !raw.iter().all(|x| x.is_finite()) {
                    return None;
                }
                let ng = unit(raw);
                let mat = (first + (mat.map_or(0, |m| m[f]) as usize).min(t.mats.len().max(1) - 1)) as u32;
                // One that faces the other way than its triangle is a broken file's: the triangle's is taken. A strip of hair says which
                // way that goes instead ([`super::hair::combed`]).
                let runs = mats[mat as usize].strips.is_some();
                let normal = normal.map_or([ng; 3], |n| c.map(|c| way(&n[c])).map(|n| if runs || dot(n, ng) > 0.02 { n } else { ng }));
                Some((tri, Face {
                    normal,
                    uv: uv.map_or([[0.; 2]; 3], |u| c.map(|c| u[c])),
                    color: color.map_or([if t.mats.is_empty() { [255; 4] } else { [0, 0, 0, 255] }; 3], |k| c.map(|c| k[c])),
                    mat,
                    group: u32::MAX,
                    seen: t.seen,
                    subject: t.subject,
                    flat: normal.iter().all(|n| dot(*n, ng) > 0.9999),
                }, f))
            }).collect();
            if moments.len() > 1 && once {
                let all: Vec<&Thing> = moments.iter().map(|m| &m[ti]).collect();
                going.extend(goes(&all, &points, least, &made.iter().map(|t| corners(t.2)).collect::<Vec<_>>()).into_iter().map(|(i, at, n)| (start as u32 + i, at, n)));
            }
            if color.is_none() {
                // Nothing painted: no stain, no wear.
                mats[first..].iter_mut().for_each(|m| (m.tint, m.wear, m.dirt) = (false, None, None));
            }
            for (tri, face, _) in made {
                tris.push(tri);
                faces.push(face);
            }
            for (k, m) in mats.iter_mut().enumerate().skip(first) {
                let mine = |f: &&Face| f.mat == k as u32;
                if m.glass > 0. && !m.thin && m.water.is_none() && !closed(&tris[start..], &faces[start..], k as u32) {
                    notes.push(format!("{} is glass on a surface that does not close, so it is drawn as a thin pane; close it, or say thin=True", m.name));
                    m.as_pane();
                    continue;
                }
                if m.needs_uv() && uv.is_none() && faces[start..].iter().any(|f| mine(&f)) {
                    notes.push(format!("{} has a picture and its mesh no UVs: one point of it colours all", m.name));
                }
                let glow = m.mean_emit();
                if glow.iter().any(|g| *g > 0.) {
                    let lit: Vec<Lit> = (start..tris.len()).filter(|i| faces[*i].mat == k as u32).map(|i| Lit { tri: i as u32, corners: tris[i], area: len(cross(sub(tris[i][1], tris[i][0]), sub(tris[i][2], tris[i][0]))) / 2. }).collect();
                    if !lit.is_empty() {
                        glows.push(((!once).then_some(kinds.len()), glow, lit));
                    }
                }
            }
            if !once {
                kinds.push((start..tris.len(), t));
            }
        }
        // What goes about is put last, in the order it has.
        if !going.is_empty() {
            let mut last = vec![false; tris.len()];
            going.iter().for_each(|g| last[g.0 as usize] = true);
            let still = tris.len() - going.len();
            let mut next = [0, still];
            let to: Vec<u32> = last.iter().map(|l| { let n = &mut next[*l as usize]; *n += 1; *n as u32 - 1 }).collect();
            let order = |of: &[bool]| -> Vec<usize> { [false, true].iter().flat_map(|w| of.iter().enumerate().filter(move |x| x.1 == w).map(|x| x.0)).collect() };
            let order = order(&last);
            tris = order.iter().map(|i| tris[*i]).collect();
            faces = order.iter().map(|i| faces[*i]).collect();
            glows.iter_mut().flat_map(|g| &mut g.2).for_each(|l| l.tri = to[l.tri as usize]);
            for (f, g) in faces[still..].iter_mut().zip(&going) {
                f.flat &= (0..moments.len()).all(|k| { let [a, b, c] = g.1[k]; let ng = unit(cross(sub(b, a), sub(c, a))); g.2[k].iter().all(|n| dot(unpacked(*n), ng) > 0.9999) });
            }
        }
        let goes = (!going.is_empty()).then(|| {
            let at: Vec<Vec<[V3; 3]>> = (0..moments.len()).map(|k| going.iter().map(|g| g.1[k]).collect()).collect();
            Goes { first: (tris.len() - going.len()) as u32, tree: Moving::new(&at), normals: going.iter().flat_map(|g| g.2.iter().copied()).collect() }
        });
        // What goes about was moved past them.
        let first = kinds.first().map_or(tris.len(), |k| k.0.start) - going.len();
        let crowd = Crowd::new(kinds.iter().map(|(r, t)| (&tris[r.start - going.len()..r.end - going.len()], (r.start - going.len()) as u32, t.many.iter().map(|c| (t.xf.then_after(&c.place()), c.tint)).collect())).collect());
        // Each lamp is aimed for by itself, the brightest first; of a thing that is there many times each lamp of each.
        let mut groups: Vec<(Group, u32)> = Vec::new();
        let mut own: Vec<Vec<Group>> = kinds.iter().map(|_| Vec::new()).collect();
        for (kind, glow, lit) in glows {
            for l in lamps::apart(lit, 256) {
                match kind {
                    None => groups.push((Group::new(glow, l), groups.len() as u32)),
                    Some(k) => {
                        l.iter().for_each(|t| faces[t.tri as usize].group = own[k].len() as u32);
                        own[k].push(Group::new(glow, l));
                    }
                }
            }
        }
        if let Some(m) = &goes {
            groups.iter_mut().for_each(|g| g.0.reaches(|t| (0..=m.tree.steps()).filter(|_| t.tri >= m.first).flat_map(|k| m.tree.corners(t.tri - m.first, k as f32 / m.tree.steps() as f32)).collect()));
        }
        let (mut begin, mut of) = (Vec::new(), 0);
        if own.iter().any(|o| !o.is_empty()) {
            for (kind, at) in crowd.places() {
                let Some(mine) = own.get(kind as usize).filter(|o| !o.is_empty() && groups.len() + o.len() <= lamps::ROOM) else { begin.push(u32::MAX); continue };
                begin.push(of);
                of += mine.len() as u32;
                for g in mine { groups.push((g.put(*at), groups.len() as u32)) }
            }
        }
        let single = groups.len() - of as usize;
        groups.sort_by(|a, b| b.0.power().total_cmp(&a.0.power()));
        let mut to = vec![0; of as usize];
        for (i, (g, was)) in groups.iter().enumerate() {
            if let Some(w) = (*was as usize).checked_sub(single) { to[w] = i as u32 } else { g.tris.iter().for_each(|t| faces[t.tri as usize].group = i as u32) }
        }
        let lights = Lights::new(list, groups.into_iter().map(|g| g.0).collect(), world, begin, to);
        let asks = faces.iter().any(|f| !f.seen) || mats.iter().any(|m| m.holes != Holes::None || m.glass > 0.);
        let tree = Bvh::new(tris[..first].to_vec()).wide();
        Scene { tree, goes, crowd, tris, faces, mats, whose, lights, catch, asks, notes, pool: None, air: None, plate: None, wide: None, pixel: [0.; 2], hair: None, glows: None }
    }

    /// The picture's hair, and which of it each of its strips is.
    pub fn comb(&mut self, hair: Option<super::hair::Hair>) {
        if let Some(h) = &hair { h.name(self.mats.iter_mut()) }
        self.hair = hair.map(Box::new);
    }

    /// Whether anything goes about while the picture is taken: each path then has a moment of its own.
    pub fn moves(&self) -> bool {
        self.goes.is_some() || self.glows.as_ref().is_some_and(|g| g.moves())
    }

    /// Where a triangle is at a moment, 0 to 1 through the time the picture takes.
    #[inline]
    pub fn corners(&self, tri: u32, when: f32) -> [V3; 3] {
        match &self.goes {
            Some(g) if tri >= g.first => g.tree.corners(tri - g.first, when),
            _ => self.tris[tri as usize],
        }
    }

    /// The ways of its corners then.
    #[inline]
    pub(super) fn ways(&self, tri: u32, when: f32) -> [V3; 3] {
        match &self.goes {
            Some(g) if tri >= g.first => g.ways(tri - g.first, when),
            _ => self.faces[tri as usize].normal,
        }
    }

    /// [`Scene::corners`] of what a ray met, on the copy it met it on.
    #[inline]
    pub fn corners_of(&self, m: &Met, when: f32) -> [V3; 3] {
        if m.of == ONCE { self.corners(m.tri, when) } else { self.crowd.corners(m.of, &self.tris[m.tri as usize]) }
    }

    #[inline]
    pub(super) fn ways_of(&self, m: &Met, when: f32) -> [V3; 3] {
        if m.of == ONCE { self.ways(m.tri, when) } else { self.crowd.ways(m.of, &self.faces[m.tri as usize].normal) }
    }

    /// What the colours there are times, for a copy that has a tint of its own.
    #[inline]
    pub(super) fn tint(&self, m: &Met) -> Option<V3> {
        if m.of == ONCE {
            return None;
        }
        let t = self.crowd.tint(m.of);
        (t != [255; 4]).then(|| [t[0], t[1], t[2]].map(|x| x as f32 / 255.))
    }

    /// How large it was in the middle over how large it is then; nothing where it does not go about.
    #[inline]
    pub(super) fn shrunk(&self, tri: u32, now: &[V3; 3]) -> Option<f32> {
        self.goes.as_ref().filter(|g| tri >= g.first)?;
        let area = |t: &[V3; 3]| len(cross(sub(t[1], t[0]), sub(t[2], t[0])));
        Some(area(&self.tris[tri as usize]) / area(now).max(1e-20))
    }

    /// The nearest triangle a ray meets at a moment, of those `sees` says yes to.
    #[inline]
    pub(super) fn first(&self, o: V3, d: V3, tmax: f32, when: f32, mut sees: impl FnMut(&Met) -> bool) -> Option<Met> {
        let once = |m: &relay_mesh::bvh::Met, by: u32| Met { t: m.t, u: m.u, v: m.v, tri: m.tri + by, of: ONCE };
        let mut best = self.tree.first(o, d, tmax, |m| sees(&once(m, 0))).map(|m| once(&m, 0));
        if let Some(g) = &self.goes {
            best = g.tree.first(o, d, best.map_or(tmax, |m| m.t), when, |m| sees(&once(m, g.first))).map(|m| once(&m, g.first)).or(best);
        }
        if !self.crowd.is_empty() {
            best = self.crowd.first(o, d, best.map_or(tmax, |m| m.t), &mut sees).or(best);
        }
        best
    }

    /// Whether a ray gets through at a moment: `lets` is asked about each triangle on the way until it says no.
    #[inline]
    pub(super) fn passes(&self, o: V3, d: V3, tmax: f32, when: f32, mut lets: impl FnMut(&Met) -> bool) -> bool {
        let once = |m: &relay_mesh::bvh::Met, by: u32| Met { t: m.t, u: m.u, v: m.v, tri: m.tri + by, of: ONCE };
        self.tree.passes(o, d, tmax, |m| lets(&once(m, 0)))
            && self.goes.as_ref().is_none_or(|g| g.tree.passes(o, d, tmax, when, |m| lets(&once(m, g.first))))
            && (self.crowd.is_empty() || self.crowd.passes(o, d, tmax, &mut lets))
    }

    /// All its triangles are let go of, once nothing more is looked for.
    pub(super) fn done(&mut self) {
        (self.tris, self.goes, self.crowd, self.hair) = (Vec::new(), None, Crowd::default(), None);
    }

    pub fn bytes(&self) -> usize {
        self.tree.bytes() + self.lights.bytes() + self.crowd.bytes() + self.goes.as_ref().map_or(0, |g| g.tree.bytes() + g.normals.len() * 12) + self.tris.len() * 36 + self.faces.len() * std::mem::size_of::<Face>() + self.pool.as_ref().map_or(0, |p| p.bytes()) + self.air.as_ref().map_or(0, |a| a.bytes()) + self.plate.as_ref().map_or(0, |p| p.bytes()) + self.wide.as_ref().map_or(0, |w| w.bytes()) + self.hair.as_ref().map_or(0, |h| h.bytes()) + self.glows.as_ref().map_or(0, |g| g.bytes())
    }
}

/// How a thing turns the ways its surface faces.
fn turned(xf: &Xf) -> impl Fn(&V3) -> V3 {
    let turn = xf.normal_matrix();
    move |n| unit(std::array::from_fn(|r| (0..3).map(|c| turn[r][c] * n[c] as f64).sum::<f64>() as f32))
}

/// Of a thing at each moment, the triangles (by their place in `tris`, their corners) of which any point ever gets
/// `least` from `mid`, where its points are in the middle. A point that does not is held there for all it is a corner
/// of, so that no gap opens between what moves and what stands still.
fn goes(at: &[&Thing], mid: &[V3], least: f32, tris: &[[usize; 3]]) -> Vec<Going> {
    assert!(at.iter().all(|t| t.mesh.positions.len() == mid.len() && t.mesh.corners() == at[0].mesh.corners()), "one mesh, at different moments");
    let (half, verts) = (at.len() / 2, &at[at.len() / 2].mesh.corner_verts);
    let points: Vec<Vec<V3>> = at.iter().enumerate().map(|(k, t)| if k == half { mid.to_vec() } else { t.mesh.positions.par_iter().map(|p| t.xf.point(*p)).collect() }).collect();
    let moves: Vec<bool> = (0..mid.len()).into_par_iter().map(|v| points.iter().any(|p| len(sub(p[v], mid[v])) > least)).collect();
    if !moves.iter().any(|m| *m) {
        return Vec::new();
    }
    let ways: Vec<_> = at.iter().map(|t| (t.mesh.v3s("normal"), turned(&t.xf))).collect();
    let mat = at[0].mesh.u32s("mat");
    let runs = |c: usize| at[0].mats.get(mat.map_or(0, |m| m[c / 3] as usize)).is_some_and(|m| m.strips.is_some());
    tris.par_iter().enumerate().filter(|(_, c)| c.iter().any(|c| moves[verts[*c] as usize])).map(|(i, c)| {
        let corners: Vec<[V3; 3]> = points.iter().map(|p| c.map(|c| { let v = verts[c] as usize; if moves[v] { p[v] } else { mid[v] } })).collect();
        let normals = corners.iter().zip(&ways).map(|(tri, (n, way))| {
            let ng = unit(cross(sub(tri[1], tri[0]), sub(tri[2], tri[0])));
            let runs = runs(c[0]);
            n.map_or([ng; 3], |n| c.map(|c| way(&n[c])).map(|n| if runs || dot(n, ng) > 0.02 { n } else { ng })).map(packed)
        }).collect();
        (i as u32, corners, normals)
    }).collect()
}

/// A way in 32 bits, folded onto a square: within a hundredth of a degree.
pub(super) fn packed(n: V3) -> u32 {
    let k = 1. / (n[0].abs() + n[1].abs() + n[2].abs()).max(1e-20);
    let (x, y) = (n[0] * k, n[1] * k);
    let (x, y) = if n[2] >= 0. { (x, y) } else { ((1. - y.abs()) * 1f32.copysign(x), (1. - x.abs()) * 1f32.copysign(y)) };
    let q = |x: f32| ((x * 32767.).round() as i32 + 32768) as u32;
    q(x) << 16 | q(y)
}

pub(super) fn unpacked(p: u32) -> V3 {
    let q = |x: u32| (x as i32 - 32768) as f32 / 32767.;
    let (x, y) = (q(p >> 16), q(p & 0xffff));
    let z = 1. - x.abs() - y.abs();
    unit(if z >= 0. { [x, y, z] } else { [(1. - y.abs()) * 1f32.copysign(x), (1. - x.abs()) * 1f32.copysign(y), z] })
}

/// Whether the triangles of one material close round an inside.
fn closed(tris: &[[V3; 3]], faces: &[Face], mat: u32) -> bool {
    let reach = tris.iter().flatten().flatten().fold(0f32, |a, x| a.max(x.abs()));
    closes(tris.iter().zip(faces).map(|(t, f)| (f.mat == mat, *t)), reach)
}

/// The same of all the triangles of a thing, each with whether it is of the material: every edge is met once each way.
/// What is set in it closes it as well, eyes in a slime, as long as it goes most of the way round by itself: a pane in
/// a wall does not. `reach`: how far off nought any is.
pub(super) fn closes(tris: impl Iterator<Item = (bool, [V3; 3])>, reach: f32) -> bool {
    let mut points: HashMap<[i64; 3], u32> = HashMap::new();
    // Of each edge: whether the material has it, its own turns and everything's.
    let mut edges: HashMap<(u32, u32), (bool, i32, i32)> = HashMap::new();
    let (mut way, mut area) = ([0f64; 3], 0f64);
    let step = reach.max(1e-9) as f64 * 1e-6;
    for (own, t) in tris {
        if own {
            let n = cross(sub(t[1], t[0]), sub(t[2], t[0]));
            (0..3).for_each(|k| way[k] += n[k] as f64);
            area += len(n) as f64;
        }
        let id = t.map(|p| {
            let k = p.map(|x| (x as f64 / step).round() as i64);
            let next = points.len() as u32;
            *points.entry(k).or_insert(next)
        });
        for i in 0..3 {
            let (a, b) = (id[i], id[(i + 1) % 3]);
            if a != b {
                let (e, turn) = (edges.entry((a.min(b), a.max(b))).or_default(), if a < b { 1 } else { -1 });
                *e = (e.0 || own, e.1 + if own { turn } else { 0 }, e.2 + turn);
            }
        }
    }
    // A hair of a crack where points just missed each other is no opening.
    let of: Vec<_> = edges.values().filter(|e| e.0).collect();
    let few = |open: usize| open * 200 <= of.len();
    let round = way.iter().map(|x| x * x).sum::<f64>().sqrt() <= area * 0.15;
    few(of.iter().filter(|e| e.1 != 0).count()) || round && few(of.iter().filter(|e| e.1 != 0 && e.2 != 0).count())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_slime_with_eyes_set_in_it_is_full_and_a_pane_in_a_wall_is_not() {
        // A box, some of its sides of glass: `glass(side)`.
        let bx = |glass: &dyn Fn(usize) -> bool| -> Vec<(bool, [V3; 3])> {
            let p = |i: usize| [(i & 1) as f32, (i >> 1 & 1) as f32, (i >> 2) as f32];
            let sides = [[0, 4, 6, 2], [1, 3, 7, 5], [0, 1, 5, 4], [2, 6, 7, 3], [0, 2, 3, 1], [4, 5, 7, 6]];
            sides.iter().enumerate().flat_map(|(s, q)| [[q[0], q[1], q[2]], [q[0], q[2], q[3]]].map(|t| (glass(s), t.map(p)))).collect()
        };
        let whole = bx(&|_| true);
        assert!(closes(whole.iter().copied(), 1.));
        assert!(!closes(whole[2..].iter().copied(), 1.), "a side is missing");
        assert!(!closes(bx(&|s| s == 0).into_iter(), 1.), "one side of glass is a pane");
        // One small corner of a side is of something else.
        let mut eye = whole.clone();
        let (a, b, c) = (eye[0].1[0], eye[0].1[1], eye[0].1[2]);
        let m = std::array::from_fn(|k| a[k] + (b[k] - a[k]) * 0.1);
        eye.splice(0..1, [(false, [a, m, c]), (true, [m, b, c])]);
        let n = [m, a];
        assert!(!closes(eye.iter().copied().filter(|t| t.0), 1.), "{n:?} is open by itself");
        // Its neighbour still has the long edge, so that one is cut as well.
        let at = eye.iter().position(|t| t.1.contains(&a) && t.1.contains(&b)).expect("the side beside it");
        let t = eye[at].1;
        let i = (0..3).find(|i| t[*i] == b && t[(i + 1) % 3] == a).expect("the same edge the other way");
        eye.splice(at..=at, [(true, [b, m, t[(i + 2) % 3]]), (true, [m, a, t[(i + 2) % 3]])]);
        assert!(closes(eye.iter().copied(), 1.), "what is set in it closes it");
    }

    #[test]
    fn a_way_is_the_same_out_of_its_square() {
        for i in 0..2000 {
            let u = |k: f32| ((i as f32 * k + 0.37).fract() - 0.5) * 2.;
            let n = unit([u(0.7548), u(0.5698), u(0.3247)]);
            assert!(dot(n, unpacked(packed(n))) > 0.999_999, "{n:?}");
        }
        for n in [[0., 0., 1.], [0., 0., -1.], [1., 0., 0.], [0., -1., 0.]] {
            assert!(len(sub(unpacked(packed(n)), n)) < 1e-4, "{n:?} {:?}", unpacked(packed(n)));
        }
    }
}
