//! Hair that swings, by both: the lines it goes by, and what is made of them after they fell. The fall itself is the Rust's (rig::swing), handed in.
use super::hair::*;
use super::mesh::c::{List, Mem};
use super::mesh::{b, take};
use super::rig::{hang_bits, none, text, CFigure, CHang, CJoint, CTrs, Keep, Text};
use relay_art::groom::sway::swayed;
use relay_art::rig::{swing, veil, Figure, Joint};
use relay_mesh::math::V3;
use std::ffi::c_void;
use std::sync::Mutex;

#[repr(C)] #[derive(Clone, Copy)] struct CSwing { amount: f64, bones: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Row { nodes: List<V3>, thick: List<f32>, holder: u16, kind: Text, swing: CSwing }
#[repr(C)] #[derive(Clone, Copy)] struct Swayed { joints: List<CJoint>, clips: List<List<List<CTrs>>>, chains: List<u8>, swung: List<u8>, hang: List<List<CHang>> }
type Fall = extern "C" fn(*const c_void, M, *const CFigure, *const CFigure, List<(V3, f32)>, List<Row>, *mut Swayed, *mut Text) -> bool;
#[repr(C)] struct With { of: *const c_void, fall: Fall }
extern "C" {
    fn groom_swayed(m: M, f: *const CFigure, fall: *const With, threads: u32, out: *mut Swayed, why: *mut Text) -> bool;
    fn groom_swayed_onto(m: M, s: *const Swayed, f: *mut CFigure);
}
struct Whole { f: Figure, kept: swing::Kept, keep: Mutex<Keep>, took: Mutex<f64> }
extern "C" fn fall(of: *const c_void, m: M, _: *const CFigure, under: *const CFigure, all: List<(V3, f32)>, rows: List<Row>, out: *mut Swayed, _: *mut Text) -> bool {
    let t = std::time::Instant::now();
    let (w, u) = unsafe { (&*of.cast::<Whole>(), &*under) };
    let under = Figure { mesh: take(&u.mesh), skin: u.skin.get().iter().map(|h| h.map(|s| (s.bone, s.by))).collect(), joints: w.f.joints.clone(), ..Default::default() };
    let wall = veil::guarded(swing::wall(&under, &w.f, false, all.get(), &[]), &w.f);
    let sways: Vec<_> = rows.get().iter().map(|r| swing::line_of(&text(r.kind), relay_art::recipe::Swing { amount: r.swing.amount, bones: r.swing.bones }, r.nodes.get().to_vec(), r.thick.get().to_vec(), r.holder, wall.clone())).collect();
    let bare = Figure { mesh: w.f.mesh.clone(), skin: w.f.skin.clone(), joints: w.f.joints.clone(), ..Default::default() };
    let made = swing::swung(&bare, &sways, &w.f.clips, &w.kept, false);
    let mut k = w.keep.lock().unwrap();
    let clips: Vec<List<List<CTrs>>> = made.clips.iter().map(|c| { let f = c.iter().map(|p| super::strips::mine(m, k.pose(p))).collect(); super::strips::mine(m, k.list(f)) }).collect();
    unsafe { ((*out).joints, (*out).clips) = (super::strips::mine(m, k.joints(&made.joints)), super::strips::mine(m, k.list(clips))) }
    *w.took.lock().unwrap() += t.elapsed().as_secs_f64();
    true
}
fn joints(what: &str, a: &[Joint], c: &[CJoint]) -> usize {
    assert_eq!(a.len(), c.len(), "{what}: bones");
    for (a, c) in a.iter().zip(c) { assert_eq!((a.name.clone(), a.parent.unwrap_or(usize::MAX), super::rig::bits(&super::rig::trs(&a.rest))), (text(c.name), c.parent, super::rig::bits(&c.rest)), "{what}") }
    a.len() * 12
}
fn poses(what: &str, a: &[Vec<relay_art::rig::math::Trs>], c: &List<List<CTrs>>) -> usize {
    assert_eq!(a.len(), c.n, "{what}: frames");
    let mut n = 0;
    for (i, (a, c)) in a.iter().zip(c.get()).enumerate() {
        let (x, y) = (super::rig::pose_bits(a), super::rig::c_bits(c));
        assert_eq!(x.len(), y.len(), "{what}, frame {i}");
        if let Some(j) = x.iter().zip(&y).position(|(a, b)| a != b) { panic!("{what}, frame {i}, bone {j} of {}: {:?} {:?}", x.len(), x[j], y[j]) }
        n += x.len() * 10;
    }
    n
}
/// A figure with its clips and grooms.
pub fn compare(what: &str, f: &Figure) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let own: Vec<*const CGroom> = f.grooms.iter().map(|g| { let g = groom(&mut keep, m, g); keep.one(g) }).collect();
    let mut cf = keep.figure(f);
    let grooms = keep.list(own);
    cf.grooms = List { p: grooms.p.cast(), n: grooms.n, cap: grooms.cap };
    cf.bare = f.bare.as_ref().map_or(std::ptr::null(), |b| { let b = keep.figure(b); keep.one(b) });
    let w = Whole { f: f.clone(), kept: Default::default(), keep: Mutex::default(), took: Mutex::new(0.) };
    let t = std::time::Instant::now();
    let a = swayed(f, &Default::default(), false);
    let a_took = t.elapsed().as_secs_f64();
    let (mut c, mut why) = (Swayed { joints: none(), clips: none(), chains: none(), swung: none(), hang: none() }, std::ptr::null());
    let t = std::time::Instant::now();
    assert!(unsafe { groom_swayed(m, &cf, &With { of: std::ptr::from_ref(&w).cast(), fall }, 4, &mut c, &mut why) });
    let c_took = t.elapsed().as_secs_f64();
    let mut n = joints(what, &a.joints, c.joints.get());
    assert_eq!((a.clips.len(), a.hang.len()), (c.clips.n, c.hang.n), "{what}");
    for (i, (a, c)) in a.hang.iter().zip(c.hang.get()).enumerate() {
        let a = a.clone().unwrap_or_default();
        assert_eq!(a.len(), c.n, "{what}: hang of groom {i}");
        for (k, (a, c)) in a.iter().zip(c.get()).enumerate() { assert_eq!(hang_bits(&super::rig::hang(a)), hang_bits(c), "{what}: hang {k} of groom {i}") }
        n += a.len() * 8;
    }
    for (i, (a, c)) in a.clips.iter().zip(c.clips.get()).enumerate() { n += poses(&format!("{what}, clip {i}"), a, c) }
    // And put in the figure.
    let mut on = f.clone();
    a.onto(&mut on);
    cf.joints = super::strips::mine(m, cf.joints);
    cf.clips = super::strips::mine(m, cf.clips);
    for x in unsafe { std::slice::from_raw_parts_mut(cf.clips.p, cf.clips.n) } {
        x.frames = super::strips::mine(m, x.frames);
        for p in unsafe { std::slice::from_raw_parts_mut(x.frames.p, x.frames.n) } { *p = super::strips::mine(m, *p) }
    }
    cf.chains = none();
    unsafe { groom_swayed_onto(m, &c, &mut cf) }
    n += joints(what, &on.joints, cf.joints.get());
    for (a, c) in on.clips.iter().zip(cf.clips.get()) { n += poses(what, &a.frames, &c.frames) }
    let grooms: List<*const CGroom> = List { p: cf.grooms.p.cast(), n: cf.grooms.n, cap: 0 };
    for (a, c) in on.grooms.iter().zip(grooms.get()) { assert!(a.hang.iter().map(|h| hang_bits(&super::rig::hang(h))).eq(unsafe { &**c }.hang.get().iter().map(hang_bits)), "{what}: hang on it") }
    println!("{what}: {n}, {} bones, {a_took:.3} s and {:.3} s, {:.3} of it the fall handed in", a.joints.len(), c_took, w.took.lock().unwrap());
    let _ = b(0.);
    n
}
