//! What is put right as a dressed body moves: `c/dress/girth.c`, `veil.c`, `lining.c` and `tear.c` beside their files of `src/rig`.

use super::both::{threads, F, M};
use super::mesh::c::{CMesh, List, Mem};
use super::mesh::{b3, same, take};
use super::rigs::{hang, hang_bits, none, same_clip, text, vs, CClip, CFigure, CTrs, Keep, Rng, Text};
use relay_art::rig::{girth, lining, look, tear, veil, Clip, Figure};
use relay_mesh::math::V3;
use std::ffi::c_void;
use std::sync::Arc;

#[repr(C)] #[derive(Clone, Copy)] pub struct CHalf { bone: usize, low: f32, step: f32, y: f32, out: List<[f32; 24]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CGirth { half: [CHalf; 2], size: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CTear { garment: Text, mm: f32, cm2: f32, time: f32, bone: Text, at: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct SeenFace { face: u32, area: f32 }
#[repr(C)] pub struct CLook { of: *const c_void, has: bool, sides: usize, shown: extern "C" fn(*const c_void, M, List<V3>, usize) -> List<SeenFace> }
extern "C" {
    fn girth_needed(m: M, f: F, wide: bool, out: *mut CGirth) -> bool;
    fn girth_clear(m: M, f: F, c: *mut CClip);
    fn veil_guarded(m: M, wall: CFigure, f: F) -> CFigure;
    fn lining_all(f: F, mat: Text) -> bool;
    fn lining_out(m: M, f: F, at: List<V3>, threads: u32) -> List<u32>;
    fn lining_posed(m: M, f: F, pose: List<CTrs>, amounts: List<f32>, threads: u32) -> CMesh;
    fn lining_under(m: M, mesh: *mut CMesh, whole: *const CMesh, was: List<u32>, shod: *const u32, poses: *const List<V3>, many: usize, k: f32, threads: u32);
    fn tear_of(m: M, f: F, c: *const CClip, look: *const CLook, threads: u32) -> List<CTear>;
    fn tear_gaps(m: M, at: List<V3>, tris: List<[u32; 3]>, hems: List<V3>, near: f32) -> List<V3>;
}
extern "C" fn shown(of: *const c_void, _: M, at: List<V3>, side: usize) -> List<SeenFace> {
    let w = unsafe { &*of.cast::<look::Worn>() };
    let v: &'static [SeenFace] = Box::leak(w.from(at.get(), &look::sides()[side]).shown.iter().map(|(face, area)| SeenFace { face: *face, area: *area }).collect());
    List::of(v)
}

/// A clip of this body with its arms turned about, so that they go through what is beside them.
fn swayed(f: &Figure, c: &Clip, r: &mut Rng) -> Clip {
    let mut c = c.clone();
    let (a, b) = (r.f() * 40. - 5., r.f() * 6.);
    for (side, s) in [("upperarm_l", 1f32), ("upperarm_r", -1.)] {
        let Some(j) = f.joints.iter().position(|j| j.name == side) else { continue };
        for (i, p) in c.frames.iter_mut().enumerate() {
            let q = relay_art::rig::math::axis([0., 1., 0.], (s * a * (0.6 + 0.4 * (i as f32 * 0.1 * b).sin())).to_radians());
            p[j].r = relay_art::rig::math::norm(relay_art::rig::math::qmul(p[j].r, q));
        }
    }
    if r.f() < 0.5 { c.lap = (0..c.frames.len() * 2 / 3).map(|_| [r.f() * 1.4 - 0.2, r.f() * 1.4 - 0.2]).collect() }
    if r.f() < 0.3 { c.looped = !c.looped }
    c
}

pub fn dressed(what: &str, f: &Figure, r: &mut Rng) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let mut cf = k.figure(f);
    if let Some(b) = &f.bare { let b = k.figure(b); cf.bare = k.one(b) }
    let mut n = 0;
    // ---- arms beside it
    let mut own = f.clone();
    for wide in [false, true] {
        let a = girth::Girth::needed(f, wide);
        let mut c: CGirth = unsafe { std::mem::zeroed() };
        assert_eq!(a.is_some(), unsafe { girth_needed(m, &cf, wide, &mut c) }, "{what}: girth");
        let Some(a) = a else { continue };
        assert_eq!(a.size.to_bits(), c.size.to_bits());
        for (a, c) in a.halves.iter().zip(&c.half) {
            assert_eq!((a.bone, a.low.to_bits(), a.step.to_bits(), a.y.to_bits(), a.out.len()), (c.bone, c.low.to_bits(), c.step.to_bits(), c.y.to_bits(), c.out.n), "{what}: girth");
            assert!(a.out.iter().flatten().map(|x| x.to_bits()).eq(c.out.get().iter().flatten().map(|x| x.to_bits())), "{what}: girth");
            n += a.out.len() * 24;
        }
        own.girth = Some(Arc::new(a));
        let mut cg = cf;
        cg.girth = (&raw const c).cast();
        let some = [super::rigs::none::<u8>(), List { p: std::ptr::dangling_mut(), n: 1, cap: 1 }];
        cg.sways = some[usize::from(!f.sways.is_empty())];
        for clip in &f.clips { for i in 0..3 {
            let mut a = if i == 0 { clip.clone() } else { swayed(f, clip, r) };
            let mut c = k.clip(&a);
            let was = a.frames.clone();
            girth::clear(&own, &mut a);
            unsafe { girth_clear(m, &cg, &mut c) }
            same_clip(&format!("{what}: {} {i}, arms clear", clip.name), &a, &c);
            n += a.frames.iter().zip(&was).filter(|(a, b)| a != b).count();
        } }
    }
    // ---- before its face
    for wall in [Figure { joints: f.joints.clone(), ..Default::default() }, Figure { joints: f.joints.clone(), mesh: f.mesh.clone(), skin: f.skin.clone(), ..Default::default() }] {
        let cw = k.figure(&wall);
        let (a, c) = (veil::guarded(wall, f), unsafe { veil_guarded(m, cw, &cf) });
        same(&format!("{what}: before its face"), &a.mesh, &take(&c.mesh));
        assert!(a.skin.iter().map(|h| hang_bits(&hang(h))).eq(c.skin.get().iter().map(hang_bits)), "{what}: before its face");
        n += a.skin.len();
    }
    // ---- its linings
    for mat in f.mats.iter().map(String::as_str).chain(["no such"]) { assert_eq!(lining::lined(f, mat), unsafe { lining_all(&cf, k.text(mat)) }, "{what}: {mat}"); n += 1 }
    let looks = look::Worn::new(f);
    for clip in &f.clips {
        let cc = k.clip(clip);
        for i in (0..clip.frames.len()).step_by((clip.frames.len() / 3).max(1)) {
            let am: &[f32] = clip.morphs.get(i).map_or(&[], |m| m);
            let at = f.posed(&clip.frames[i], am);
            let (a, c) = (lining::out(f, &at), unsafe { lining_out(m, &cf, k.list(at.clone()), threads()) });
            assert_eq!(a.iter().map(|t| *t as u32).collect::<Vec<_>>(), c.get(), "{what}: {} at {i}, a lining outside", clip.name);
            let (pose, am2) = (k.pose(&clip.frames[i]), k.list(am.to_vec()));
            same(&format!("{what}: {} at {i}", clip.name), &lining::posed(f, &clip.frames[i], am), &take(&unsafe { lining_posed(m, &cf, pose, am2, threads()) }));
            n += a.len() + 1;
        }
        let of = looks.as_ref().map_or(std::ptr::null(), |l| std::ptr::from_ref(l).cast());
        let c = unsafe { tear_of(m, &cf, &cc, &CLook { of, has: looks.is_some(), sides: look::sides().len(), shown }, threads()) };
        let a = tear::tears(f, clip);
        let bits = |mm: f32, cm2: f32, time: f32, at: V3| (mm.to_bits(), cm2.to_bits(), time.to_bits(), b3(at));
        assert_eq!(a.iter().map(|t| (t.garment.clone(), t.bone.clone(), bits(t.mm, t.cm2, t.time, t.at))).collect::<Vec<_>>(), c.get().iter().map(|t| (text(t.garment), text(t.bone), bits(t.mm, t.cm2, t.time, t.at))).collect::<Vec<_>>(), "{what}: {}", clip.name);
        n += a.len() + 1;
    }
    // ---- the inner side of what is stiff, once it is thinned
    let shod = f.dress + f.cut..f.sewn;
    for part in [2, 4] {
        let poses = f.unlike(&f.clips);
        let mut x = f.mesh.clone();
        x.set_layer("was", relay_mesh::Domain::Corner, relay_mesh::Data::U32(x.corner_verts.clone()));
        let Ok(x) = relay_art::solid::fewer_posed(&x, f.mesh.faces() / part, &poses, false) else { continue };
        let was = x.u32s("was").unwrap().to_vec();
        let (mut to, mut from, mut at) = (std::collections::HashMap::new(), Vec::new(), Vec::new());
        let corners = was.iter().map(|w| *to.entry(*w).or_insert_with(|| { from.push(*w); at.push(f.mesh.positions[*w as usize]); at.len() as u32 - 1 })).collect();
        let mut a = relay_mesh::Mesh { corner_verts: Arc::new(corners), positions: Arc::new(at), ..x };
        let k_ = relay_art::rig::poke::size(f);
        let mut c = k.mesh(&a);
        let (w, l) = (k.list(from.clone()), poses.iter().map(|p| k.list(p.clone())).collect::<Vec<_>>());
        let before = vs(&a.positions);
        lining::under(&mut a, &f.mesh, &from, shod.clone(), &poses, k_);
        unsafe { lining_under(m, &mut c, &cf.mesh, w, [shod.start, shod.end].as_ptr(), l.as_ptr(), l.len(), k_, threads()) }
        same(&format!("{what}: thinned to 1/{part}"), &a, &take(&c));
        n += vs(&a.positions).iter().zip(&before).filter(|(a, b)| a != b).count();
    }
    n
}
/// The ways through a sheet of cloth.
pub fn gaps(what: &str, s: &relay_art::cloth::Sewn) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let at: Vec<V3> = s.points.iter().map(|p| p.0).collect();
    let (cat, tris) = (k.list(at.clone()), k.list(s.tris.clone()));
    let mut n = 0;
    for (hems, near) in [(Vec::new(), 0.01), (s.edges.clone(), 0.004), (s.edges.iter().step_by(3).copied().collect(), 0.002)] {
        let h = if hems.is_empty() { none() } else { k.list(hems.clone()) };
        let (a, c) = (tear::gaps(&at, &s.tris, &hems, near), unsafe { tear_gaps(&mut *mem, cat, tris, h, near) });
        assert!(vs(&a) == vs(c.get()), "{what}: gaps");
        n += a.len() + 1;
    }
    n
}
