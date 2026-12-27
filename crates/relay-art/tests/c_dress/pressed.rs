//! One garment under another, a belt and plates over them: `c/dress/press.c` and `cinch.c` beside `src/rig/press.rs` and `cinch.rs`, on
//! outfits the Rust sewed and the way `make.rs` goes about it.

use super::both::{threads, F, M};
use super::mesh::c::{self, CMesh, List, Mem, V3f};
use super::mesh::{b3, same, take};
use super::rigs::{vs, Keep, Rng};
use relay_art::cloth::Sewn;
use relay_art::rig::press::{self, Layer, Moves, Over};
use relay_art::rig::{cinch, Figure};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, mul, V3};
use relay_mesh::Mesh;
use std::ffi::c_void;
use std::sync::Arc;

#[repr(C)] #[derive(Clone, Copy)] pub struct CLayer { at: List<V3>, tris: List<[u32; 3]>, thick: f32, arm: List<u8>, from: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct COver { tree: c::Bvh, tris: List<[u32; 3]>, up: List<V3>, arm: List<u8>, room: f32, from: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMoves { up: List<V3>, arm: List<u8>, from: f32, over: List<*const COver>, tree: c::Bvh, tris: List<[u32; 3]>, by: List<V3> }
#[repr(C)] pub struct CLoosen { of: *mut c_void, loosen: Option<extern "C" fn(*mut c_void, M, usize, List<V3>, List<u8>, *mut List<V3>) -> bool> }
type L = *const CLayer;
type T = *const c::Bvh;
extern "C" {
    fn press_flat(m: M, f: F, bare: F, threads: u32) -> List<V3>;
    fn press_still(m: M, l: L, threads: u32) -> CMoves;
    fn press_within(m: M, w: *mut CMoves, o: *const COver);
    fn press_at(w: *const CMoves, p: V3f) -> V3f;
    fn press_drawn(m: M, at: List<V3>, skin: T, flat: f32, threads: u32) -> List<V3>;
    fn press_strapped(m: M, l: L, plates: T, skin: T, thick: f32, fork: *const f32, threads: u32, out: *mut CMoves) -> bool;
    fn press_pressed(m: M, mesh: *mut CMesh, part: List<u32>, which: u32, t: f32, by: *const CMoves, threads: u32);
    fn press_over(m: M, mesh: *const CMesh, part: List<u32>, side: List<u32>, which: u32, l: L, threads: u32, out: *mut COver) -> bool;
    fn press_faces_in(m: M, mesh: *const CMesh, part: List<u32>, side: List<u32>, which: u32, l: L, over: List<*const COver>, skin: T, threads: u32, out: *mut CMoves) -> bool;
    fn press_tucked(m: M, all: *mut List<CLayer>, skin: T, loosen: CLoosen, threads: u32);
    fn cinch_drawn(l: *mut CLayer, skin: T, at: V3f, w: f32, size: f32, room: f32, gown: bool) -> bool;
}
fn flags(k: &mut Keep, v: &[bool]) -> List<u8> { k.list(v.iter().map(|x| u8::from(*x)).collect()) }
fn layer(k: &mut Keep, l: &Layer) -> CLayer { CLayer { at: k.list(l.at.clone()), tris: k.list(l.tris.clone()), thick: l.thick, arm: flags(k, &l.arm), from: l.from } }
fn alike(what: &str, a: &[V3], c: &List<V3>) -> usize {
    let (a, c) = (vs(a), vs(c.get()));
    assert!(a == c, "{what}: {} and {} points, {} not the same, first {:?}", a.len(), c.len(), a.iter().zip(&c).filter(|(a, c)| a != c).count(), a.iter().zip(&c).position(|(a, c)| a != c));
    a.len()
}
fn moves(what: &str, a: &Moves, c: &CMoves, near: &[V3], r: &mut Rng) -> usize {
    assert!(a.tris == c.tris.get() && a.from == c.from && a.arm.iter().map(|x| u8::from(*x)).eq(c.arm.get().iter().copied()), "{what}: tris, from, arms");
    let mut n = alike(&format!("{what}: up"), &a.up, &c.up) + alike(&format!("{what}: by"), &a.by, &c.by);
    for _ in 0..400 { let p = add(near[r.below(near.len())], mul(r.v(), 0.03)); assert_eq!(b3(a.at(p)), b3(unsafe { press_at(c, V3f(p)) }.0), "{what}: at {p:?}"); n += 1 }
    n
}
/// How a garment falls again where nothing is over it: here it only stands out a little further there.
fn loose(which: usize, at: &[V3], under: &[bool]) -> Option<Vec<V3>> { (which % 2 == 0).then(|| at.iter().zip(under).map(|(p, u)| if *u { *p } else { [p[0] * 1.01, p[1] * 1.01, p[2]] }).collect()) }
extern "C" fn loosen(of: *mut c_void, _: M, which: usize, at: List<V3>, under: List<u8>, out: *mut List<V3>) -> bool {
    let under: Vec<bool> = under.get().iter().map(|x| *x != 0).collect();
    loose(which, at.get(), &under).map(|v| unsafe { *out = (*of.cast::<Keep>()).list(v) }).is_some()
}

/// An outfit from the innermost out: what each is, its mesh and its sheet. `under`: the dressed figure as it hangs.
pub fn outfit(what: &str, all: &[(String, Mesh, Sewn)], f: &Figure, under: &Figure, r: &mut Rng) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let th = threads();
    let tris: Vec<[V3; 3]> = f.mesh.tris().map(|t| t.map(|v| f.mesh.positions[v as usize])).collect();
    let skin = Bvh::new(tris.clone());
    let cskin = unsafe { c::bvh_new(m, k.list(tris.clone()), th) };
    let (cu, cf) = (k.figure(under), k.figure(f));
    let mut n = alike(&format!("{what}: flat"), &press::flat(under, f), &unsafe { press_flat(m, &cu, &cf, th) });
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let bone = |s: &str| f.joints.iter().position(|j| relay_art::rig::moved::plain(&j.name) == s).map(|i| g[i].t).unwrap();
    let size = relay_art::rig::poke::size(f);
    let new = |s: &Sewn, from: f32| Layer { at: s.points.iter().map(|p| p.0).collect(), tris: s.tris.clone(), thick: s.t, arm: s.points.iter().map(|p| p.1).collect(), from };
    // A belt round each, at the waist and lower.
    for (name, _, s) in all { for (at, w, gown) in [(bone("spine_01"), 0.04, false), (bone("spine_02"), 0.03, true), (bone("pelvis"), 0.07, true), (add(bone("calf_l"), [0.; 3]), 0.05, false)] {
        let mut a = new(s, f32::MIN);
        let mut c = layer(&mut k, &a);
        let is = cinch::drawn(&mut a, &skin, at, w, size, 0.003, gown);
        assert_eq!(is, unsafe { cinch_drawn(&mut c, &cskin, V3f(at), w, size, 0.003, gown) }, "{what}, {name}: a belt");
        n += alike(&format!("{what}, {name}: a belt"), &a.at, &c.at);
    } }
    // Each within those over it.
    let froms = [f32::MIN, bone("calf_l")[2], bone("pelvis")[2]];
    let mut layers: Vec<Layer> = all.iter().map(|x| new(&x.2, froms[r.below(3)])).collect();
    for (l, x) in layers.iter().zip(all) { n += alike(&format!("{what}, {}: drawn", x.0), &press::drawn(&l.at, &skin, 0.004), &unsafe { press_drawn(m, k.list(l.at.clone()), &cskin, 0.004, th) }) }
    let mut cl = { let v = layers.iter().map(|l| layer(&mut k, l)).collect::<Vec<_>>(); k.list(v) };
    let mut more = Keep::default();
    press::tucked(&mut layers, &skin, &loose);
    unsafe { press_tucked(m, &mut cl, &cskin, CLoosen { of: (&raw mut more).cast(), loosen: Some(loosen) }, th) }
    for ((a, c), x) in layers.iter().zip(cl.get()).zip(all) { n += alike(&format!("{what}, {}: tucked", x.0), &a.at, &c.at) }
    // One mesh of them all, each as a part, with its normals and which side of it a face is on.
    let (mut at, mut tris, mut part, mut side) = (Vec::new(), Vec::new(), Vec::new(), Vec::new());
    for (i, (_, m, _)) in all.iter().enumerate() {
        let from = at.len() as u32;
        at.extend_from_slice(&m.positions);
        tris.extend(m.tris().map(|t| t.map(|v| v + from)));
        let own = m.u32s("worn").map(<[u32]>::to_vec);
        side.extend((0..tris.len() - part.len()).map(|t| own.as_ref().filter(|o| o.len() == m.tris().count()).map_or(0, |o| o[t])));
        part.resize(tris.len(), i as u32);
    }
    let mut a = Mesh::from_triangles(at, &tris);
    let up = relay_art::rig::smooth_normals(&a);
    a.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(Arc::new(a.corner_verts.iter().map(|v| up[*v as usize]).collect())));
    let mut c = { let g = k.mesh(&a); unsafe { c::mesh_copy(m, &g) } };
    let (cp, cs) = (k.list(part.clone()), k.list(side.clone()));
    let (mut over, mut cover): (Vec<Arc<Over>>, Vec<*const COver>) = Default::default();
    for (i, l) in layers.iter().enumerate().rev() {
        let what = format!("{what}, {}", all[i].0);
        let c_ = &cl.get()[i];
        if !over.is_empty() {
            let (mut w, mut cw) = (Moves::still(l), unsafe { press_still(m, c_, th) });
            for (o, co) in over.iter().zip(&cover) { w.within(o.clone()); unsafe { press_within(m, &mut cw, *co) } }
            n += moves(&format!("{what}: still"), &w, &cw, &l.at, r);
            press::pressed(&mut a, &part, i as u32, l.thick, &w);
            unsafe { press_pressed(m, &mut c, cp, i as u32, l.thick, &cw, th) }
            same(&format!("{what}: pressed"), &a, &take(&c));
            let by = press::faces_in(&a, &part, &side, i as u32, l, &over, &skin);
            let mut cb: CMoves = unsafe { std::mem::zeroed() };
            let is = unsafe { press_faces_in(m, &c, cp, cs, i as u32, c_, k.list(cover.clone()), &cskin, th, &mut cb) };
            assert_eq!(by.is_some(), is, "{what}: faces in");
            if let Some(by) = by {
                n += moves(&format!("{what}: faces in"), &by, &cb, &l.at, r);
                press::pressed(&mut a, &part, i as u32, 0., &by);
                unsafe { press_pressed(m, &mut c, cp, i as u32, 0., &cb, th) }
                same(&format!("{what}: pressed again"), &a, &take(&c));
            }
            n += a.vertices();
        }
        let (o, mut co) = (Over::of(&a, &part, &side, i as u32, l), unsafe { std::mem::zeroed::<COver>() });
        assert_eq!(o.is_some(), unsafe { press_over(m, &c, cp, cs, i as u32, c_, th, &mut co) }, "{what}: over");
        if let Some(o) = o {
            assert!(o.tris == co.tris.get() && o.arm.iter().map(|x| u8::from(*x)).eq(co.arm.get().iter().copied()) && (o.room, o.from) == (co.room, co.from), "{what}: over");
            n += alike(&format!("{what}: over"), &o.up, &co.up);
            over.push(Arc::new(o));
            cover.push(k.one(co));
        }
    }
    // Plates: the skin itself, standing off it, here and there.
    let up = relay_art::rig::smooth_normals(&f.mesh);
    for (off, z, high) in [(0.02, bone("calf_l")[2], 0.12), (0.012, bone("spine_03")[2], 0.15), (0.05, bone("thigh_l")[2], 0.3), (0.02, 9., 0.1)] {
        let on: Vec<[V3; 3]> = f.mesh.tris().map(|t| t.map(|v| add(f.mesh.positions[v as usize], mul(up[v as usize], off)))).filter(|t| t.iter().all(|p| (p[2] - z).abs() < high)).collect();
        let cplates = unsafe { c::bvh_new(m, k.list(on.clone()), th) };
        let plates = Bvh::new(on);
        for (l, (c_, x)) in layers.iter().zip(cl.get().iter().zip(all)) { for fork in [None, Some([0., bone("thigh_l")[2] * 0.8])] {
            let what = format!("{what}, {}: strapped", x.0);
            let thick = 0.0042 * size + l.thick / 2.;
            let by = press::strapped(l, &plates, &skin, thick, fork);
            let mut cb: CMoves = unsafe { std::mem::zeroed() };
            assert_eq!(by.is_some(), unsafe { press_strapped(m, c_, &cplates, &cskin, thick, fork.as_ref().map_or(std::ptr::null(), |f| f.as_ptr()), th, &mut cb) }, "{what}");
            if let Some(by) = by { n += moves(&what, &by, &cb, &l.at, r) } else { n += 1 }
        } }
    }
    n
}
