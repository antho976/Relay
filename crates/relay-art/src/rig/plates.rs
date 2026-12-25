//! The plates of a suit, side by side where none lies over the other; and each known again by what it is asked to be, the
//! body and the clothes under it, and the plates it lies on: another poleyn leaves the pauldrons as they are.

use super::math::Trs;
use super::plate::{self, Made};
use super::Figure;
use crate::cache::{floats, put, Key};
use crate::recipe::{FigureRecipe, PlateRecipe};
use rayon::prelude::*;
use relay_mesh::math::V3;
use std::sync::{Arc, Mutex};

/// Two suits and a little, bytes.
const KEPT: usize = 128 << 20;

type Kept = Mutex<Vec<(Key, usize, Arc<Made>)>>;

static MADE: Kept = Mutex::new(Vec::new());

/// What a plate reads of something under it.
fn known(f: &Figure) -> Key {
    let mut h = blake3::Hasher::new();
    put(&mut h, floats(&f.mesh.positions));
    put(&mut h, f.mesh.corner_verts.iter().copied());
    put(&mut h, f.skin.iter().flatten().flat_map(|(j, w)| [*j as u32, w.to_bits()]));
    *h.finalize().as_bytes()
}

/// All of them, or which cannot be made and why. `skins`: the body and what is of it; `worn`: what else is worn, by its
/// place among the parts, as it falls and as what is strapped over it draws it in; `slots`: the numbers of each plate's material and its trim's.
pub fn made(r: &FigureRecipe, f: &Figure, g: &[Trs], skins: &[&Figure], worn: [&[Option<Figure>]; 2], slots: &[(u32, u32)], few: bool) -> Result<Vec<Made>, (usize, String)> {
    by(&MADE, r, f, g, skins, worn, slots, few)
}

#[allow(clippy::too_many_arguments)]
fn by(kept: &Kept, r: &FigureRecipe, f: &Figure, g: &[Trs], skins: &[&Figure], worn: [&[Option<Figure>]; 2], slots: &[(u32, u32)], few: bool) -> Result<Vec<Made>, (usize, String)> {
    let mut h = blake3::Hasher::new();
    h.update(crate::cache::ENGINE_VERSION.as_bytes()).update(&known(f)).update(&[few as u8]);
    for j in &f.joints {
        put(&mut h, j.name.bytes().map(u32::from));
        put(&mut h, std::iter::once(j.parent.map_or(0, |p| p as u32 + 1)).chain(j.rest.t.iter().chain(&j.rest.r).chain(&j.rest.s).map(|x| x.to_bits())));
    }
    put(&mut h, g.iter().flat_map(|t| t.t.into_iter().chain(t.r).chain(t.s)).map(f32::to_bits));
    skins.iter().for_each(|s| { h.update(&known(s)); });
    let ground = *h.finalize().as_bytes();
    let over = worn.map(|w| w.par_iter().map(|w| w.as_ref().map(known)).collect::<Vec<Option<Key>>>());
    // Those made before it that it lies on.
    let of = |i: usize| (0..i).filter(move |o| r.plates[i].above.contains(&r.plates[*o].name));
    let one = |i: usize, all: &[Option<Arc<Made>>]| -> Result<Arc<Made>, String> {
        let p = &r.plates[i];
        let on: Vec<[V3; 3]> = of(i).filter_map(|o| all[o].as_ref()).flat_map(|m| m.outer.iter().copied()).collect();
        let mut h = blake3::Hasher::new();
        // Of what it is comes in with its slots.
        let bare = PlateRecipe { mat: String::new(), trim: None, straps: None, after: 0, ..p.clone() };
        h.update(&ground).update(serde_json::to_string(&(bare, slots[i])).expect("a plate").as_bytes());
        over[usize::from(!p.hang)].iter().take(p.after).flatten().for_each(|k| { h.update(k); });
        put(&mut h, on.iter().flat_map(|t| floats(t)));
        let key = *h.finalize().as_bytes();
        if let Some((_, _, m)) = kept.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|(k, ..)| *k == key) { return Ok(m.clone()) }
        let skins: Vec<&Figure> = skins.iter().copied().chain(worn[usize::from(!p.hang)].iter().take(p.after).flatten()).collect();
        let mut m = plate::make(p, f, g, &skins, &on, slots[i], few)?;
        crate::shapes::lay_box_uv(&mut m.mesh, 0, 1., (0., 0.));
        let m = Arc::new(m);
        let bytes = m.mesh.bytes() + m.light.as_ref().map_or(0, |l| l.bytes()) + m.outer.len() * 36;
        let mut kept = kept.lock().unwrap_or_else(|e| e.into_inner());
        kept.insert(0, (key, bytes, m.clone()));
        let mut all = 0;
        kept.retain(|k| { all += k.1; all <= KEPT });
        Ok(m)
    };
    let mut all: Vec<Option<Arc<Made>>> = vec![None; r.plates.len()];
    // The first that cannot be made, as if they were made one after another.
    let mut bad: Option<(usize, String)> = None;
    loop {
        let most = bad.as_ref().map_or(all.len(), |b| b.0);
        let next: Vec<usize> = (0..most).filter(|i| all[*i].is_none() && of(*i).all(|o| all[o].is_some())).collect();
        if next.is_empty() { break }
        let made: Vec<_> = next.par_iter().map(|i| one(*i, &all)).collect();
        for (i, m) in next.into_iter().zip(made) {
            match m { Ok(m) => all[i] = Some(m), Err(e) => { if bad.as_ref().is_none_or(|b| i < b.0) { bad = Some((i, e)) } } }
        }
    }
    match bad { Some(b) => Err(b), None => Ok(all.into_iter().flatten().map(Arc::unwrap_or_clone).collect()) }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeMap;

    #[test]
    fn a_changed_plate_is_made_and_those_on_it_alone() {
        let e = crate::engine::Engine::default();
        let mut r = e.recipe("t.star", "f = Figure('A')\nf.human(tris=8000)\nf.armor(['pauldron', 'poleyn'], 'Steel')\nf.done()\n").unwrap().figures[0].clone();
        let body = crate::rig::make::body(&FigureRecipe { plates: Vec::new(), gloves: Vec::new(), shoes: Vec::new(), ..r.clone() }, &Default::default()).unwrap();
        let g = crate::rig::globals(&body.joints, &body.rest());
        let slots = vec![(1, 1); r.plates.len()];
        let kept = Kept::default();
        let all = |kept: &Kept, r: &FigureRecipe| by(kept, r, &body, &g, &[&body], [&[], &[]], &slots, false).unwrap();
        let was = all(&kept, &r);
        r.plates.iter_mut().filter(|p| p.name == "poleyn_l").for_each(|p| p.out += 0.002);
        let (now, new) = (all(&kept, &r), all(&Kept::default(), &r));
        let mut same: BTreeMap<bool, Vec<&str>> = BTreeMap::new();
        for (i, p) in r.plates.iter().enumerate() {
            assert!(now[i].mesh == new[i].mesh && now[i].outer == new[i].outer && now[i].lames == new[i].lames, "{}", p.name);
            same.entry(Arc::ptr_eq(&was[i].mesh.positions, &now[i].mesh.positions)).or_default().push(&p.name);
        }
        assert!(same[&true].contains(&"pauldron_l") && same[&true].contains(&"poleyn_r") && same[&false].iter().all(|n| n.starts_with("poleyn") && n.ends_with("_l")), "{same:?}");
        // What cannot be made is the first of those, in the order they are put on.
        r.plates.iter_mut().skip(1).for_each(|p| p.over = vec!["tail".into()]);
        assert_eq!(by(&kept, &r, &body, &g, &[&body], [&[], &[]], &slots, false).err().map(|e| e.0), Some(1));
    }
}
