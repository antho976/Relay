//! What a figure's clothes need once its clips are there: the shapes they have where hips and knees bend far ([`super::flex`]),
//! which every engine plays, and what is never seen of them and under them cut away ([`super::hide`]).

use super::{Figure, Morph};
use std::collections::HashMap;

/// What the shapes are named, a number after it.
pub const NAME: &str = "fold_";

/// The shapes, of the figure and of each sparser version, and how much of each every frame of every clip has.
#[derive(Default, serde::Serialize, serde::Deserialize)]
pub struct Mended {
    shapes: Vec<Morph>,
    lods: Vec<Vec<Morph>>,
    amounts: Vec<Vec<Vec<f32>>>,
    /// The faces of the figure and of each sparser version that are never seen ([`super::hide`]): they go first.
    gone: Vec<Vec<usize>>,
}

impl Mended {
    /// Whether faces go.
    pub fn takes(&self) -> bool { self.gone.iter().any(|g| !g.is_empty()) }

    /// Puts them on the figure they were made for.
    pub fn onto(&self, f: &mut Figure, lods: &mut [Figure]) {
        for (f, gone) in std::iter::once(&mut *f).chain(&mut *lods).zip(&self.gone).filter(|x| !x.1.is_empty()) { *f = f.with_faces(|t| gone.binary_search(&t).is_err()) }
        if self.shapes.is_empty() { return }
        for (c, a) in f.clips.iter_mut().zip(&self.amounts) {
            if c.morphs.is_empty() { c.morphs = vec![vec![0.; f.morphs.len()]; c.frames.len()] }
            c.morphs.iter_mut().zip(a).for_each(|(m, a)| m.extend(a));
        }
        f.morphs.extend(self.shapes.iter().cloned());
        lods.iter_mut().zip(&self.lods).for_each(|(l, m)| l.morphs.extend(m.iter().cloned()));
    }
}

/// The shapes the clothes have in its clips, and the faces of them and under them that go.
pub fn mend(f: &Figure, lods: &[Figure]) -> Mended {
    if f.clips.is_empty() || f.mesh.u32s("worn").is_none_or(|w| w.iter().all(|w| *w == 0)) { return Mended::default() }
    let (shapes, amounts) = super::flex::flexed(f);
    // A sparser version keeps points of the whole one where they were.
    let at: HashMap<[u32; 3], u32> = f.mesh.positions.iter().enumerate().map(|(i, p)| (p.map(f32::to_bits), i as u32)).collect();
    let less = lods.iter().map(|l| {
        let of: Vec<Option<u32>> = l.mesh.positions.iter().map(|p| at.get(&p.map(f32::to_bits)).copied()).collect();
        shapes.iter().map(|m| {
            let d: HashMap<u32, relay_mesh::math::V3> = m.moves.iter().copied().collect();
            Morph { name: m.name.clone(), moves: of.iter().enumerate().filter_map(|(i, o)| Some((i as u32, *d.get(&(*o)?)?))).collect() }
        }).collect()
    }).collect();
    let mut m = Mended { shapes, lods: less, amounts, gone: Vec::new() };
    // As they lie with their shapes on.
    let (mut whole, mut less) = (f.clone(), lods.to_vec());
    m.onto(&mut whole, &mut less);
    m.gone = std::iter::once(&whole).chain(&less).map(|l| super::hide::never(l, &whole.clips)).collect();
    // And by the points that are left.
    let left = |l: &Figure, gone: &[usize]| if gone.is_empty() { l.morphs[f.morphs.len()..].to_vec() } else { l.with_faces(|t| gone.binary_search(&t).is_err()).morphs.split_off(f.morphs.len()) };
    m.shapes = left(&whole, &m.gone[0]);
    m.lods = less.iter().zip(&m.gone[1..]).map(|(l, g)| left(l, g)).collect();
    m
}
