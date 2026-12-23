//! Everything a picture is of, as triangles in the world with what they are made of, in one tree.

use super::light::{Group, Light, Lights, Lit, World, MOST};
use super::material::{Holes, Material};
use rayon::prelude::*;
use relay_mesh::bvh::{Bvh, Wide};
use relay_mesh::math::{cross, len, sub, unit, Xf, V3};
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
}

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

pub struct Scene {
    pub tree: Wide,
    pub tris: Vec<[V3; 3]>,
    pub faces: Vec<Face>,
    pub mats: Vec<Material>,
    pub lights: Lights,
    pub catch: Option<Catch>,
    /// Some surface has holes, or glass, or is not for the camera: rays have to ask.
    pub asks: bool,
    pub notes: Vec<String>,
    /// Light its matte places are known to get, once [`super::pool::fill`] has found it.
    pub pool: Option<super::pool::Pool>,
    /// Haze and smoke, once [`Scene::light_air`] has found the light in it.
    pub air: Option<Box<super::volume::Air>>,
}

impl Scene {
    pub fn new(things: &[Thing], list: Vec<Light>, world: std::sync::Arc<World>, catch: Option<Catch>) -> Scene {
        let mut notes = Vec::new();
        let count = things.iter().map(|t| t.mesh.corners() / 3).sum();
        let (mut tris, mut faces, mut mats): (Vec<[V3; 3]>, Vec<Face>, Vec<Material>) = (Vec::with_capacity(count), Vec::with_capacity(count), Vec::new());
        let mut glows: Vec<(usize, V3, Vec<Lit>)> = Vec::new();
        for t in things {
            let first = mats.len();
            mats.extend(t.mats.iter().cloned());
            if t.mats.is_empty() {
                mats.push(Material::default());
            }
            let (m, xf) = (t.mesh, &t.xf);
            let points: Vec<V3> = m.positions.par_iter().map(|p| xf.point(*p)).collect();
            let turn = xf.normal_matrix();
            let way = |n: &V3| unit(std::array::from_fn(|r| (0..3).map(|c| turn[r][c] * n[c] as f64).sum::<f64>() as f32));
            let flip = xf.determinant() < 0.;
            let (normal, uv, color, mat) = (m.v3s("normal"), m.v2s("uv"), m.rgba8s("color"), m.u32s("mat"));
            let start = tris.len();
            // What stands on nothing seen (no area) is left out: it has no way to face.
            let made: Vec<([V3; 3], Face)> = (0..m.corners() / 3).into_par_iter().filter_map(|f| {
                let c = if flip { [f * 3, f * 3 + 2, f * 3 + 1] } else { [f * 3, f * 3 + 1, f * 3 + 2] };
                let tri = c.map(|c| points[m.corner_verts[c] as usize]);
                let raw = cross(sub(tri[1], tri[0]), sub(tri[2], tri[0]));
                if len(raw) <= 0. || !raw.iter().all(|x| x.is_finite()) {
                    return None;
                }
                let ng = unit(raw);
                // One that faces the other way than its triangle is a broken file's: the triangle's is taken.
                let normal = normal.map_or([ng; 3], |n| c.map(|c| way(&n[c])).map(|n| if relay_mesh::math::dot(n, ng) > 0.02 { n } else { ng }));
                Some((tri, Face {
                    normal,
                    uv: uv.map_or([[0.; 2]; 3], |u| c.map(|c| u[c])),
                    color: color.map_or([if t.mats.is_empty() { [255; 4] } else { [0, 0, 0, 255] }; 3], |k| c.map(|c| k[c])),
                    mat: (first + (mat.map_or(0, |m| m[f]) as usize).min(t.mats.len().max(1) - 1)) as u32,
                    group: u32::MAX,
                    seen: t.seen,
                    subject: t.subject,
                    flat: normal.iter().all(|n| relay_mesh::math::dot(*n, ng) > 0.9999),
                }))
            }).collect();
            if color.is_none() {
                // Nothing painted: no stain, no wear.
                mats[first..].iter_mut().for_each(|m| (m.tint, m.wear, m.dirt) = (false, None, None));
            }
            for (tri, face) in made {
                tris.push(tri);
                faces.push(face);
            }
            for (k, m) in mats.iter_mut().enumerate().skip(first) {
                let mine = |f: &&Face| f.mat == k as u32;
                if m.glass > 0. && !m.thin && !closed(&tris[start..], &faces[start..], k as u32) {
                    notes.push(format!("{} is glass on a surface that does not close, so it is drawn as a thin pane; close it, or say thin=True", m.name));
                    m.thin = true;
                    m.table = None;
                    continue;
                }
                if m.needs_uv() && uv.is_none() && faces[start..].iter().any(|f| mine(&f)) {
                    notes.push(format!("{} has a picture and its mesh no UVs: one point of it colours all", m.name));
                }
                let glow = m.mean_emit();
                if glow.iter().any(|g| *g > 0.) {
                    let lit: Vec<Lit> = (start..tris.len()).filter(|i| faces[*i].mat == k as u32).map(|i| Lit { tri: i as u32, corners: tris[i], area: len(cross(sub(tris[i][1], tris[i][0]), sub(tris[i][2], tris[i][0]))) / 2. }).collect();
                    if !lit.is_empty() {
                        glows.push((k, glow, lit));
                    }
                }
            }
        }
        // The brightest are aimed for one by one; past the room there is, a path finds the rest itself.
        let mut groups: Vec<Group> = glows.into_iter().map(|(_, g, l)| Group::new(g, l)).collect();
        groups.sort_by(|a, b| b.power().total_cmp(&a.power()));
        groups.truncate(MOST.saturating_sub(list.len() + 1));
        for (i, g) in groups.iter().enumerate() {
            g.tris.iter().for_each(|t| faces[t.tri as usize].group = i as u32);
        }
        let asks = faces.iter().any(|f| !f.seen) || mats.iter().any(|m| m.holes != Holes::None || m.glass > 0.);
        let tree = Bvh::new(tris.clone()).wide();
        Scene { tree, tris, faces, mats, lights: Lights { list, groups, world }, catch, asks, notes, pool: None, air: None }
    }

    pub fn bytes(&self) -> usize {
        self.tree.bytes() + self.tris.len() * 36 + self.faces.len() * std::mem::size_of::<Face>() + self.pool.as_ref().map_or(0, |p| p.bytes()) + self.air.as_ref().map_or(0, |a| a.bytes())
    }
}

/// Whether the triangles of one material close round an inside: each edge met once each way.
fn closed(tris: &[[V3; 3]], faces: &[Face], mat: u32) -> bool {
    let mut points: HashMap<[i64; 3], u32> = HashMap::new();
    let mut edges: HashMap<(u32, u32), i32> = HashMap::new();
    let reach = tris.iter().flatten().flatten().fold(0f32, |a, x| a.max(x.abs())).max(1e-9);
    let step = reach as f64 * 1e-6;
    for (t, _) in tris.iter().zip(faces).filter(|(_, f)| f.mat == mat) {
        let id = t.map(|p| {
            let k = p.map(|x| (x as f64 / step).round() as i64);
            let next = points.len() as u32;
            *points.entry(k).or_insert(next)
        });
        for i in 0..3 {
            let (a, b) = (id[i], id[(i + 1) % 3]);
            if a != b {
                *edges.entry((a.min(b), a.max(b))).or_insert(0) += if a < b { 1 } else { -1 };
            }
        }
    }
    // A hair of a crack where points just missed each other is no opening.
    edges.values().filter(|n| **n != 0).count() * 200 <= edges.len()
}
