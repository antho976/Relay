//! What hair asked of the body and the clothes it grew on. A shoulder plate a little longer grows no brow anew: what
//! grew once is known again by all that it could have met, in the room in which it looked.

use super::land::is_hairy;
use super::{Groom, GroomRecipe};
use crate::cache::{floats, put, Key};
use crate::rig::human::build::HumanRecipe;
use crate::rig::moved::plain;
use crate::rig::Figure;
use rayon::prelude::*;
use relay_mesh::math::V3;
use std::collections::HashMap;
use std::sync::atomic::{AtomicBool, AtomicU32, Ordering::Relaxed};
use std::sync::Arc;

/// The room it looked in: its least and its greatest corner; and whether it lies on what is worn.
pub struct Room([AtomicU32; 6], AtomicBool);

impl Default for Room {
    fn default() -> Room { Room(std::array::from_fn(|k| AtomicU32::new(if k < 3 { f32::MAX } else { f32::MIN }.to_bits())), AtomicBool::new(false)) }
}

impl Room {
    pub fn add(&self, p: V3) {
        let past = |at: &AtomicU32, x: f32, is: fn(&f32, &f32) -> bool| {
            let mut was = at.load(Relaxed);
            while is(&x, &f32::from_bits(was)) {
                match at.compare_exchange_weak(was, x.to_bits(), Relaxed, Relaxed) { Ok(_) => break, Err(now) => was = now }
            }
        };
        for (k, x) in p.into_iter().enumerate() {
            past(&self.0[k], x, f32::lt);
            past(&self.0[k + 3], x, f32::gt);
        }
    }

    /// It lies on what is worn there. Of two places of that just as near, which one is taken goes by all that is worn.
    pub fn lies(&self) { self.1.store(true, Relaxed) }

    /// All of it, and `more` round it; none when what is outside of it may have had a say.
    pub fn all(&self, more: f32) -> Option<[V3; 2]> {
        let at = |k: usize| f32::from_bits(self.0[k].load(Relaxed));
        (!self.1.load(Relaxed)).then(|| [std::array::from_fn(|k| at(k) - more), std::array::from_fn(|k| at(k + 3) + more)])
    }
}

/// One that grew, by what it is asked to be, the bare body and its bones; and by what was in its room.
pub struct Grown { of: Key, near: Key, pub groom: Arc<Groom> }

/// What of a groom does not hang on what is worn; none for one that asks more of a figure than what is near it.
pub fn key(g: &GroomRecipe, f: &Figure, bare: &Figure, human: Option<&HumanRecipe>) -> Option<Key> {
    let human = human.filter(|_| g.on.is_none())?;
    let mut h = blake3::Hasher::new();
    h.update(crate::cache::ENGINE_VERSION.as_bytes()).update(serde_json::to_string(&(GroomRecipe { look: Default::default(), ..g.clone() }, human, &bare.mats)).expect("hair").as_bytes());
    let (m, mat) = (&bare.mesh, bare.mesh.u32s("mat").unwrap_or_default());
    put(&mut h, floats(&m.positions).chain(m.corner_verts.iter().copied()).chain(mat.iter().copied()));
    put(&mut h, bare.skin.iter().flatten().flat_map(|(j, w)| [*j as u32, w.to_bits()]));
    // The bones it may hang on: the head and all it is on.
    let mut j = f.joints.iter().position(|j| plain(&j.name) == "head");
    while let Some(k) = j {
        let o = &f.joints[k];
        let r = &o.rest;
        h.update(o.name.as_bytes());
        put(&mut h, std::iter::once(k as u32).chain(r.t.iter().chain(&r.r).chain(&r.s).map(|x| x.to_bits())));
        j = o.parent;
    }
    Some(*h.finalize().as_bytes())
}

/// All of a figure that is in a room: its points and how its face moves them, its faces and which of them are of one thing.
fn within(f: &Figure, room: &[V3; 2]) -> Key {
    let in_room = |lo: V3, hi: V3| (0..3).all(|k| lo[k] <= room[1][k] && hi[k] >= room[0][k]);
    let at = &f.mesh.positions;
    let part = f.mesh.u32s("part").unwrap_or_default();
    let slot = f.mesh.u32s("named").or_else(|| f.mesh.u32s("mat")).unwrap_or_default();
    let names = if f.named.is_empty() { &f.mats } else { &f.named };
    let faces: Vec<(u32, u32, [V3; 3])> = f.mesh.corner_verts.par_chunks_exact(3).enumerate().with_min_len(4096).filter_map(|(t, v)| {
        let p = [0, 1, 2].map(|k| at[v[k] as usize]);
        let (lo, hi) = (std::array::from_fn(|k| p[0][k].min(p[1][k]).min(p[2][k])), std::array::from_fn(|k| p[0][k].max(p[1][k]).max(p[2][k])));
        in_room(lo, hi).then(|| (part.get(t).copied().unwrap_or(0), slot.get(t).copied().unwrap_or(0), p))
    }).collect();
    let mut h = blake3::Hasher::new();
    // Things by the order they are met in: their numbers go up and down with what is worn elsewhere.
    let mut things: HashMap<(u32, u32), [u32; 2]> = HashMap::new();
    for (part, slot, p) in &faces {
        let n = things.len() as u32;
        let of = things.entry((*part, *slot)).or_insert_with(|| [n, names.get(*slot as usize).is_some_and(|n| is_hairy(n)) as u32]);
        put(&mut h, of.iter().copied().chain(floats(p)));
    }
    // Points by themselves too, for what stirs with a face goes by the nearest.
    let mut nth: HashMap<u32, u32> = HashMap::new();
    for (v, p) in at.iter().enumerate().filter(|(_, p)| in_room(**p, **p)) {
        nth.insert(v as u32, nth.len() as u32);
        put(&mut h, floats(std::slice::from_ref(p)));
    }
    for (k, m) in f.morphs.iter().enumerate() {
        for (v, d) in &m.moves { if let Some(n) = nth.get(v) { put(&mut h, [k as u32, *n].into_iter().chain(floats(std::slice::from_ref(d)))) } }
    }
    *h.finalize().as_bytes()
}

/// `what` on the whole of this figure: where all is and how its face moves it, and which of it is of one thing.
pub fn on(what: &Key, f: &Figure) -> Key {
    let mut h = blake3::Hasher::new();
    h.update(what);
    put(&mut h, floats(&f.mesh.positions).chain(f.mesh.corner_verts.iter().copied()));
    for l in ["part", if f.mesh.u32s("named").is_some() { "named" } else { "mat" }] { put(&mut h, f.mesh.u32s(l).unwrap_or_default().iter().copied()) }
    h.update(serde_json::to_string(if f.named.is_empty() { &f.mats } else { &f.named }).expect("names").as_bytes());
    for m in &f.morphs { put(&mut h, m.moves.iter().flat_map(|(v, d)| [*v, d[0].to_bits(), d[1].to_bits(), d[2].to_bits()])) }
    put(&mut h, f.skin.iter().flatten().flat_map(|(j, w)| [*j as u32, w.to_bits()]));
    *h.finalize().as_bytes()
}

/// One of `kept`, all of what is asked for, that would grow just so on this figure, and something to know it by.
pub fn again(kept: &[Arc<Grown>], f: &Figure) -> Option<(Key, Arc<Groom>)> {
    kept.iter().find(|k| k.groom.room.is_some_and(|r| within(f, &r) == k.near)).map(|k| (k.name(), k.groom.clone()))
}

/// The same of what an earlier program wrote down.
pub fn read(dir: &std::path::Path, of: Key, f: &Figure) -> Option<Grown> {
    crate::shelf::thing::<Rooms>(dir, "rooms", &of)?.into_iter().find(|(room, near)| within(f, room) == *near).and_then(|(_, near)| {
        let groom = crate::shelf::thing::<Groom>(dir, "hair", &named(&of, &near))?;
        Some(Grown { of, near, groom: Arc::new(groom) })
    })
}

/// The rooms one groom grew in, and what was there: the last first.
type Rooms = Vec<([V3; 2], Key)>;
const ROOMS: usize = 6;

fn named(of: &Key, near: &Key) -> Key { *blake3::Hasher::new().update(of).update(near).finalize().as_bytes() }

impl Grown {
    pub fn write(&self, dir: &std::path::Path) {
        let Some(room) = self.groom.room else { return };
        crate::shelf::put_thing(dir, "hair", &self.name(), &*self.groom);
        let mut all: Rooms = crate::shelf::thing(dir, "rooms", &self.of).unwrap_or_default();
        all.retain(|x| x.1 != self.near);
        all.insert(0, (room, self.near));
        all.truncate(ROOMS);
        crate::shelf::put_thing(dir, "rooms", &self.of, &all);
    }

    /// None when it does not say where it looked.
    pub fn new(of: Key, groom: Arc<Groom>, f: &Figure) -> Option<Grown> {
        Some(Grown { of, near: within(f, &groom.room?), groom })
    }

    /// Whether it is what was asked for, on that body.
    pub fn is(&self, of: Key) -> bool { self.of == of }

    pub fn name(&self) -> Key { named(&self.of, &self.near) }
}

#[cfg(test)]
mod tests {
    use crate::engine::Engine;
    use std::sync::Arc;

    #[test]
    fn what_is_worn_elsewhere_grows_no_hair_anew() {
        let e = Engine::default();
        let made = |e: &Engine, plates: &str| {
            let r = e.recipe("t.star", &format!("f = Figure('A')\nf.human(tris=8000)\nf.groom('crop', thick=.1)\n{plates}f.done()\n")).unwrap();
            e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure
        };
        let knee = |x: f32| format!("f.plate('poleyn', 'Steel', out={x})\n");
        let (a, b) = (made(&e, &knee(0.004)), made(&e, &knee(0.006)));
        assert!(a.grooms.len() > 2 && a.grooms.iter().zip(&b.grooms).all(|(a, b)| Arc::ptr_eq(a, b)), "a knee has nothing to do with it");
        assert!(!Arc::ptr_eq(&a.mesh.positions, &b.mesh.positions));
        // The same as had it grown there, and another under a helmet.
        let new = made(&Engine::default(), &knee(0.006));
        assert!(b.grooms.iter().zip(&new.grooms).all(|(a, b)| a == b));
        let helmet = "f.helmet('sallet', 'Steel')\n";
        let (c, d) = (made(&e, helmet), made(&Engine::default(), helmet));
        assert!(c.grooms.iter().zip(&d.grooms).all(|(a, b)| a == b) && c.grooms.iter().zip(&a.grooms).any(|(a, b)| a != b));
    }
}
