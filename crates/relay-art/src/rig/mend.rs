//! What a figure's clothes need once its clips are there: the shapes they have where hips and knees bend far ([`super::flex`]), its hands' where they close ([`super::clench`]),
//! which every engine plays, and what is never seen of them and under them cut away ([`super::hide`]).

use super::{Figure, Morph};
use std::collections::HashMap;

/// What the shapes are named, a number after it.
pub const NAME: &str = "fold_";

/// The shapes, of the figure and of each sparser version, and how much of each every frame of every clip has.
#[derive(Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Mended {
    /// By the points there are before any face goes.
    shapes: Vec<Morph>,
    lods: Vec<Vec<Morph>>,
    amounts: Vec<Vec<Vec<f32>>>,
    /// The faces of the figure and of each sparser version that are never seen ([`super::hide`]): they go first.
    gone: Vec<Vec<usize>>,
    /// Of which sparser versions ([`laid`]).
    pub laid: [u8; 32],
}

/// Which sparser versions these are, by their points and faces. None is all zeros.
pub fn laid(lods: &[Figure]) -> [u8; 32] {
    if lods.is_empty() { return [0; 32] }
    let mut h = blake3::Hasher::new();
    for f in lods {
        h.update(&(f.mesh.positions.len() as u64).to_le_bytes());
        let mut b = Vec::with_capacity(12 * f.mesh.positions.len() + 4 * f.mesh.corners());
        f.mesh.positions.iter().flatten().for_each(|x| b.extend(x.to_le_bytes()));
        f.mesh.corner_verts.iter().for_each(|v| b.extend(v.to_le_bytes()));
        h.update(&b);
    }
    *h.finalize().as_bytes()
}

impl Mended {
    /// Whether faces go.
    pub fn takes(&self) -> bool { self.gone.iter().any(|g| !g.is_empty()) }

    /// Puts them on the figure they were made for.
    pub fn onto(&self, f: &mut Figure, lods: &mut [Figure]) {
        if !self.shapes.is_empty() {
            for (c, a) in f.clips.iter_mut().zip(&self.amounts) {
                if c.morphs.is_empty() { c.morphs = vec![vec![0.; f.morphs.len()]; c.frames.len()] }
                c.morphs.iter_mut().zip(a).for_each(|(m, a)| m.extend(a));
            }
            f.morphs.extend(self.shapes.iter().cloned());
            lods.iter_mut().zip(&self.lods).for_each(|(l, m)| l.morphs.extend(m.iter().cloned()));
        }
        for (f, gone) in std::iter::once(f).chain(lods).zip(&self.gone).filter(|x| !x.1.is_empty()) { *f = f.with_faces(|t| gone.binary_search(&t).is_err()) }
    }

    /// The same for other sparser versions of the same figure.
    pub fn of(&self, f: &Figure, lods: &[Figure]) -> Mended {
        if self.gone.is_empty() { return Mended { laid: laid(lods), ..self.clone() } }
        // A sparser version keeps points of the whole one where they were.
        let at: HashMap<[u32; 3], u32> = f.mesh.positions.iter().enumerate().map(|(i, p)| (p.map(f32::to_bits), i as u32)).collect();
        let less = lods.iter().map(|l| {
            let of: Vec<Option<u32>> = l.mesh.positions.iter().map(|p| at.get(&p.map(f32::to_bits)).copied()).collect();
            self.shapes.iter().map(|m| {
                let d: HashMap<u32, relay_mesh::math::V3> = m.moves.iter().copied().collect();
                Morph { name: m.name.clone(), moves: of.iter().enumerate().filter_map(|(i, o)| Some((i as u32, *d.get(&(*o)?)?))).collect() }
            }).collect()
        }).collect();
        let mut m = Mended { shapes: self.shapes.clone(), lods: less, amounts: self.amounts.clone(), gone: Vec::new(), laid: laid(lods) };
        // As they lie with their shapes on.
        let (mut whole, mut less) = (f.clone(), lods.to_vec());
        m.onto(&mut whole, &mut less);
        m.gone = vec![self.gone[0].clone()];
        m.gone.extend(less.iter().map(|l| if whole.mesh.u32s("worn").is_some_and(|w| w.iter().any(|w| *w != 0)) { super::hide::never(l, &whole.clips) } else { Vec::new() }));
        m
    }
}

/// The shapes the clothes have in its clips, and the faces of them and under them that go.
pub fn mend(f: &Figure, lods: &[Figure]) -> Mended {
    if f.clips.is_empty() { return Mended::default() }
    let (hands, much) = super::clench::clenched(f);
    let dressed = f.mesh.u32s("worn").is_some_and(|w| w.iter().any(|w| *w != 0));
    if !dressed && hands.is_empty() { return Mended::default() }
    let (mut shapes, mut amounts) = if dressed { super::flex::flexed(f) } else { (Vec::new(), much.iter().map(|c| vec![Vec::new(); c.len()]).collect()) };
    shapes.extend(hands);
    amounts.iter_mut().zip(much).for_each(|(a, m)| a.iter_mut().zip(m).for_each(|(a, m)| a.extend(m)));
    let mut m = Mended { shapes, lods: Vec::new(), amounts, gone: Vec::new(), laid: [0; 32] };
    let mut whole = f.clone();
    m.onto(&mut whole, &mut []);
    // Of a bare body nothing goes.
    m.gone = vec![if dressed { super::hide::never(&whole, &whole.clips) } else { Vec::new() }];
    m.of(f, lods)
}
