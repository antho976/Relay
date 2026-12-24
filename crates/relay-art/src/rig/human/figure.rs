//! A body made whole, put into a figure as its other parts are: meshes to be finished with them,
//! then each finished point's bones, normal and face shapes found again by its very place.

use super::build::HumanRecipe;
use super::{found, human, Group, Human, More};
use crate::recipe::FigureRecipe;
use crate::rig::beast::build::BeastRecipe;
use crate::rig::grow::{Form, Lump};
use crate::rig::{hang_on, Figure, Hang, Morph};
use relay_mesh::math::V3;
use relay_mesh::{Data, Domain, Mesh};
use std::collections::HashMap;
use std::sync::Arc;

pub struct Whole {
    pub meshes: Vec<Mesh>,
    human: Arc<Human>,
    /// The figure's bone for each of the body's.
    bones: Vec<u16>,
    at: HashMap<[u32; 3], (u32, u32)>,
}

/// The groups of a body as meshes, their materials given slots.
pub fn groups(h: &HumanRecipe, r: &FigureRecipe, f: &Figure, lumps: &[Lump], slot: &mut dyn FnMut(&str) -> u32) -> Result<Whole, String> {
    let mut h = h.clone();
    if let Some(g) = &r.grow {
        // grow(tris=0) is the skin as fine as it can be, for what is baked from it.
        h.tris = if g.tris == 0 { 160_000 } else { g.tris };
    }
    whole(human(&h, &mores(r, f, lumps))?, f, slot)
}

/// The same of a beast.
pub fn beast(b: &BeastRecipe, r: &FigureRecipe, f: &Figure, lumps: &[Lump], slot: &mut dyn FnMut(&str) -> u32) -> Result<Whole, String> {
    let mut b = b.clone();
    if let Some(g) = &r.grow {
        b.tris = if g.tris == 0 { 160_000 } else { g.tris };
    }
    whole(crate::rig::beast::beast(&b, &mores(r, f, lumps))?, f, slot)
}

/// And of a bird, a fish, a spider or a skeleton.
pub fn life(l: &crate::life::LifeRecipe, r: &FigureRecipe, f: &Figure, lumps: &[Lump], slot: &mut dyn FnMut(&str) -> u32) -> Result<Whole, String> {
    let mut l = l.clone();
    if let Some(g) = &r.grow { l.tris = if g.tris == 0 { l.tris } else { g.tris.max(l.kind().least) } }
    whole(crate::life::body(&l, &mores(r, f, lumps))?, f, slot)
}

/// What cap() and egg() add to a body.
fn mores(r: &FigureRecipe, f: &Figure, lumps: &[Lump]) -> Vec<More> {
    lumps.iter().zip(&r.lumps).map(|(l, said)| {
        let bone = f.joints[l.bone as usize].name.clone();
        let mat = said.mat.clone();
        let of = |bar, at, r, turn| More { bar, at, r, turn, bone, melt: l.melt, mat, hollow: l.hollow };
        match &l.form {
            Form::Bar { a, b, ra, rb } => of(Some([*a, *b]), *a, [*ra, *rb, 0.], [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]]),
            Form::Egg { at, r, turn } => of(None, *at, *r, *turn),
        }
    }).collect()
}

fn whole(made: Arc<Human>, f: &Figure, slot: &mut dyn FnMut(&str) -> u32) -> Result<Whole, String> {
    let bones = made.names.iter().map(|n| f.joint(n).map(|j| j as u16).ok_or_else(|| format!("the body needs its bone {n}"))).collect::<Result<_, _>>()?;
    let meshes = made.parts.iter().map(|g: &Group| {
        let mut m = Mesh::from_triangles(g.at.clone(), &g.tris);
        crate::shapes::lay_box_uv(&mut m, 0, 1., (0., 0.));
        let n = m.faces();
        m.set_layer("mat", Domain::Face, Data::U32(Arc::new(g.mats.iter().map(|x| slot(x)).collect())));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(vec![0.; n])));
        m.set_layer("rand", Domain::Face, Data::F32(Arc::new(vec![0.; n])));
        m
    }).collect();
    let at = found(&made.parts);
    Ok(Whole { meshes, human: made, bones, at })
}

impl Whole {
    fn of(&self, p: V3) -> Option<(&Group, usize)> {
        self.at.get(&p.map(f32::to_bits)).map(|(k, v)| (&self.human.parts[*k as usize], *v as usize))
    }

    pub fn held(&self, p: V3) -> Hang {
        hang_on(self.of(p).map(|(g, v)| g.hang[v].iter().filter(|x| x.1 > 0.004).map(|(b, w)| (self.bones[*b as usize], *w)).collect()).unwrap_or_default(), 4)
    }

    /// The skin's normals as the shape itself has them: few triangles then look like many.
    pub fn finish(&self, m: &mut Mesh, part: &[u32]) {
        let Some(n) = m.v3s("normal") else { return };
        let mut n = n.to_vec();
        for (c, n) in n.iter_mut().enumerate() {
            if part[c / 3] as usize >= self.human.parts.len() { continue }
            let Some((g, v)) = self.of(m.positions[m.corner_verts[c] as usize]) else { continue };
            if g.up[v] != [0.; 3] {
                *n = g.up[v];
            }
        }
        m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(n)));
        // Where each point of a face is on the usual one: its paint goes by that.
        if self.human.parts.iter().all(|g| g.still.is_empty()) { return }
        let still: Vec<[f32; 6]> = m.positions.iter().map(|p| self.of(*p).and_then(|(g, v)| g.still.get(v)).copied().unwrap_or([0., 0., -20., 3., 3., 0.])).collect();
        for (k, name) in crate::tex::visage::LAYERS.iter().enumerate() {
            m.set_layer(name, Domain::Point, Data::F32(Arc::new(still.iter().map(|s| s[k]).collect())));
        }
    }

    pub fn morphs(&self, m: &Mesh, part: &[u32]) -> Vec<Morph> {
        let names: Vec<&String> = self.human.parts.first().map(|g| g.moves.iter().map(|x| &x.0).collect()).unwrap_or_default();
        names.iter().enumerate().map(|(i, n)| Morph {
            name: n.to_string(),
            moves: m.positions.iter().enumerate().filter(|(v, _)| (part[*v] as usize) < self.human.parts.len()).filter_map(|(v, p)| {
                let (g, k) = self.of(*p)?;
                let d = g.moves[i].1[k];
                d.iter().any(|x| x.abs() > 1e-6).then_some((v as u32, d))
            }).collect(),
        }).collect()
    }
}
