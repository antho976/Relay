//! What a figure is made of, out of its recipe: a trim that is gold and no longer brass moves no point, bends no bone and
//! grows no hair. So all of that is made of stand-ins for the names, and kept by a recipe that has none; the names are put
//! in at the end, or before it is painted, for paint is laid by them. A name that something else asks after (a hand that
//! holds the "Sword") stays as it is.
//!
//! Each thing put on it has stand-ins of its own, for a helmet's trim may be named as the armour's is today and otherwise
//! tomorrow. Which of them are one material, and which are one with something that a glove or a shoe has of itself, is said
//! once the body is made ([`Names::one`]) and before it moves: how heavy a limb is goes by how thick all is that is of one
//! material.

use super::Figure;
use crate::engine::Body;
use crate::recipe::FigureRecipe;
use crate::solid::Files;
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// What stands for a name, and the name.
#[derive(Default)]
pub struct Names(Vec<(String, String)>);

/// Each name of a material that a recipe gives to something put on the body, thing by thing. What melts into it is of the
/// body: that stays as it is named.
fn each(r: &mut FigureRecipe, mut f: impl FnMut(usize, &mut String)) {
    let mut n = 0;
    let mut of = |all: &mut dyn Iterator<Item = &mut String>| { all.for_each(|m| f(n, m)); n += 1 };
    r.clothes.iter_mut().for_each(|c| of(&mut std::iter::once(&mut c.mat)));
    r.panels.iter_mut().for_each(|p| of(&mut std::iter::once(&mut p.mat).chain(&mut p.trim)));
    r.plates.iter_mut().for_each(|p| of(&mut std::iter::once(&mut p.mat).chain(&mut p.trim).chain(p.straps.as_mut().map(|s| &mut s.mat))));
    r.parts.iter_mut().for_each(|w| of(&mut std::iter::once(&mut w.part.mat).chain(&mut w.part.inside)));
    r.gloves.iter_mut().for_each(|g| of(&mut std::iter::once(&mut g.mat).chain([&mut g.trim, &mut g.lining, &mut g.metal, &mut g.thread].into_iter().flatten())));
    r.shoes.iter_mut().for_each(|s| of(&mut std::iter::once(&mut s.mat).chain([&mut s.trim, &mut s.under, &mut s.lining, &mut s.lace, &mut s.metal, &mut s.thread, &mut s.post].into_iter().flatten())));
}

/// Names that a body, its paint or a gait knows of itself.
const KNOWN: [&str; 3] = ["Skin", "Head", "Hoof"];

/// A recipe as its shape is made from, and the names that were in it. `beside`: what the things that hang on it are of.
pub fn without(r: &FigureRecipe, files: &Files, beside: &[String]) -> (FigureRecipe, Names) {
    let mut out = r.clone();
    out.stuffs.clear();
    // What is in a file has its own.
    if r.base.is_some() || r.sim.is_some() { return (out, Names::default()) }
    // Mail ends in rings by its name, so that is settled while it has one.
    out.clothes.iter_mut().for_each(|c| c.rings = Some(super::rings::wanted(c, r.plates.len())));
    let mut names: Vec<String> = Vec::new();
    let mut rest = out.clone();
    each(&mut rest, |_, n| { let n = std::mem::take(n); if !names.contains(&n) { names.push(n) } });
    // Paint is laid when they are in again.
    rest.texture = None;
    // What a panel lies on is named by what that is of.
    rest.panels.iter_mut().for_each(|p| p.on = None);
    let said = [serde_json::to_string(&rest), serde_json::to_string(&(&rest.clips, &rest.grooms, &rest.hung))].map(|s| s.expect("a recipe"));
    // Bones are called after what swings, and hair keeps off what is hair.
    let swings: Vec<&str> = r.parts.iter().filter(|w| w.swing.is_some() || crate::cloth::is_cord(&w.part.shape)).map(|w| w.part.mat.as_str()).collect();
    let asked = |n: &str| { let q = serde_json::to_string(n).expect("a name"); said.iter().any(|s| s.contains(q.trim_matches('"'))) };
    names.retain(|n| !(swings.contains(&n.as_str()) || KNOWN.contains(&n.as_str()) || beside.contains(n) || crate::groom::land::is_hairy(n) || asked(n) || files.values().any(|(_, f)| f.mats.contains(n))));
    let mut all: Vec<(String, String)> = Vec::new();
    let mut had: Vec<(usize, usize)> = Vec::new();
    each(&mut out, |of, n| {
        if !names.contains(n) { return }
        let k = had.iter().find(|(o, k)| *o == of && all[*k].1 == *n).map_or(all.len(), |x| x.1);
        if k == all.len() {
            all.push((format!("\u{1}{k}\u{1}"), n.clone()));
            had.push((of, k));
        }
        n.clone_from(&all[k].0);
    });
    // It lies on the first solid of that name.
    for p in 0..out.panels.len() {
        let Some(on) = out.panels[p].on.clone() else { continue };
        if let Some(w) = r.parts.iter().position(|w| w.part.mat == on) { out.panels[p].on = Some(out.parts[w].part.mat.clone()) }
    }
    (out, Names(all))
}

impl Names {
    pub fn none(&self) -> bool { self.0.is_empty() }

    fn name<'a>(&'a self, m: &'a String) -> &'a String { self.0.iter().find(|x| x.0 == *m).map_or(m, |x| &x.1) }

    /// Whether they can be put in: no two of its materials would have one name.
    pub fn fit(&self, f: &Figure) -> bool { self.0.is_empty() || self.one(f).is_none() }

    /// Something to know them by.
    pub fn key(&self) -> [u8; 32] {
        *blake3::hash(serde_json::to_string(&self.0.iter().map(|x| &x.1).collect::<Vec<_>>()).expect("names").as_bytes()).as_bytes()
    }

    /// Of each material of a body the first of the same name, when there are such.
    pub fn one(&self, f: &Figure) -> Option<Vec<usize>> {
        let of: Vec<usize> = f.mats.iter().map(|m| f.mats.iter().position(|o| self.name(o) == self.name(m)).unwrap_or(0)).collect();
        of.iter().enumerate().any(|(i, k)| i != *k).then_some(of)
    }

    /// A body whose materials of one name are one material, by [`Names::one`].
    pub(crate) fn merge(b: &Body, first: &[usize]) -> Body {
        let one = |f: &Figure| -> Figure {
            let mut f = f.clone();
            let known = f.look.materials.len() == f.mats.len();
            let kept: Vec<usize> = (0..first.len()).filter(|i| first[*i] == *i).collect();
            let to: Vec<u32> = first.iter().map(|i| kept.partition_point(|k| k < i) as u32).collect();
            let slots = |m: &mut Mesh| if let Some(own) = m.u32s("mat").map(|x| x.iter().map(|s| to[*s as usize]).collect()) { m.set_layer("mat", Domain::Face, Data::U32(Arc::new(own))) };
            slots(&mut f.mesh);
            for (_, slot, m) in &mut f.fine {
                *slot = to[*slot as usize];
                slots(Arc::make_mut(m));
            }
            f.mats = kept.iter().map(|i| f.mats[*i].clone()).collect();
            if known { f.look.materials = kept.iter().map(|i| f.look.materials[*i].clone()).collect() }
            f
        };
        Body { figure: one(&b.figure), lods: b.lods.iter().map(one).collect() }
    }

    fn put(&self, s: &mut String) {
        if s.contains('\u{1}') { self.0.iter().for_each(|(a, n)| if s.contains(a.as_str()) { *s = s.replace(a.as_str(), n) }) }
    }

    /// A body as it is painted: things of one name of one material, and the names on them. What was under it all keeps
    /// what stands for them, for hair is known by that.
    pub(crate) fn told(&self, b: &Body) -> Body {
        let merged = if self.0.is_empty() { None } else { self.one(&b.figure).map(|which| Names::merge(b, &which)) };
        let mut b = merged.unwrap_or_else(|| Body { figure: b.figure.clone(), lods: b.lods.clone() });
        std::iter::once(&mut b.figure).chain(&mut b.lods).for_each(|f| {
            let bare = f.bare.take();
            self.onto(f);
            f.bare = bare;
        });
        b
    }

    /// Puts them where they belong.
    pub fn onto(&self, f: &mut Figure) {
        if self.0.is_empty() { return }
        for i in 0..f.mats.len() {
            if !f.mats[i].contains('\u{1}') { continue }
            let was = crate::gltf::plain_material(&f.mats[i]);
            self.put(&mut f.mats[i]);
            if let Some(m) = f.look.materials.get_mut(i).filter(|m| **m == was) { *m = crate::gltf::plain_material(&f.mats[i]) }
        }
        f.parts.iter_mut().chain(&mut f.named).chain(&mut f.notes).chain(&mut f.hairy).chain(f.clips.iter_mut().flat_map(|c| &mut c.notes)).for_each(|s| self.put(s));
        if let Some(b) = f.bare.as_mut().filter(|b| b.mats.iter().any(|m| m.contains('\u{1}'))) { Arc::make_mut(b).mats.iter_mut().for_each(|m| self.put(m)) }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::engine::Engine;

    fn made(e: &Engine, text: &str) -> crate::engine::Made {
        let r = e.recipe("t.star", text).unwrap();
        e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0)
    }

    #[test]
    fn another_name_makes_nothing_anew() {
        let text = |mat: &str, trim: &str| format!("f = Figure('A')\nf.human(tris=8000)\nf.wear('Suit', ['spine'], out=.004)\nf.armor(['pauldron', 'gauntlet'], '{mat}', trim='{trim}')\nf.shoes('shoe', '{mat}')\nf.helmet('sallet', 'Steel')\nf.done()\nf.clip('Ease', loop=True).idle(.5)\n");
        let e = Engine::default();
        let (a, b) = (made(&e, &text("Steel", "Silver")), made(&e, &text("Steel", "Gold")));
        assert!(Arc::ptr_eq(&a.figure.in_strands().mesh.positions, &b.figure.in_strands().mesh.positions), "one body for both");
        assert!(a.key != b.key && a.figure.mats.contains(&"Silver".into()) && b.figure.mats.contains(&"Gold".into()) && !b.figure.mats.contains(&"Silver".into()), "{:?} {:?}", a.figure.mats, b.figure.mats);
        // The same as one that never was of anything else, one whose two are one, one of what the shoes under it have of
        // themselves, and one that is of a name of the body's.
        for (m, t) in [("Steel", "Gold"), ("Gold", "Gold"), ("BlackCloth", "Brass"), ("Skin", "Gold")] {
            let r = e.recipe("t.star", &text(m, t)).unwrap();
            let (kept, new) = (made(&e, &text(m, t)), Engine::default().figure_of(&r, &r.figures[0], &Names::default(), &r.figures[0].stuffs, &Files::new(), &Default::default()).unwrap().unwrap());
            assert_eq!(crate::rig::glb::write(&kept.figure), crate::rig::glb::write(&new.figure), "{m} and {t}");
            assert_eq!((&kept.figure.mats, &kept.figure.parts), (&new.figure.mats, &new.figure.parts));
        }
    }

    #[test]
    fn a_painted_one_has_the_body_it_had() {
        let text = |mat: &str, trim: &str| format!("f = Figure('A')\nf.human(tris=6000)\nf.wear('Suit', ['spine'], out=.004)\nf.armor(['pauldron', 'gauntlet'], '{mat}', trim='{trim}')\nf.shoes('shoe', '{mat}')\nf.done()\nf.stain('blood', at='chest', on='{mat}')\n\
            f.texture(tex.body(f) | {{'Suit': tex.like('cloth'), 'Steel': tex.like('steel'), 'Gold': tex.like('gold'), 'Brass': tex.like('brass')}}, size=256)\n");
        let e = Engine::default();
        let first = made(&e, &text("Steel", "Brass"));
        // Another trim, the other way round, both of one name, and a trim that is not painted.
        for (m, t) in [("Steel", "Gold"), ("Gold", "Steel"), ("Gold", "Gold"), ("Steel", "Silver"), ("Steel", "Brass")] {
            let r = e.recipe("t.star", &text(m, t)).unwrap();
            let (kept, new) = (made(&e, &text(m, t)), Engine::default().figure_of(&r, &r.figures[0], &Names::default(), &r.figures[0].stuffs, &Files::new(), &Default::default()).unwrap().unwrap());
            assert_eq!(crate::rig::glb::write(&kept.figure), crate::rig::glb::write(&new.figure), "{m} and {t}");
            assert!(kept.figure.named == new.figure.named && kept.figure.parts == new.figure.parts && kept.figure.mesh.u32s("named") == new.figure.mesh.u32s("named"), "{m} and {t}: {:?} {:?}", kept.figure.named, new.figure.named);
            assert!(m == t || Arc::ptr_eq(&first.figure.in_strands().mesh.positions, &kept.figure.in_strands().mesh.positions), "{m} and {t}: another body");
        }
    }
}
