//! What is asked of grooms that are there: by what they are known again, what a file's figure makes of them, how a face carries them, what a picture and a
//! paint are handed, and which pictures of a figure are its hair's.

use super::hair::{groom, same, same1, Body, CGroom, CLook, M};
use super::mesh::c::{List, Mem};
use super::mesh::b;
use super::rig::{none, text, CFigure, CXf, Keep, Rng, Text};
use relay_art::groom::{self, make, near, Groom, GroomRecipe};
use relay_art::rig::Figure;
use relay_art::tex::Maps;
use relay_mesh::math::V3;
use std::ptr::null;
use std::sync::Arc;

type Key = [u8; 32];
#[repr(C)] #[derive(Clone, Copy)] struct Before { of: Key, near: Key, groom: *const CGroom }
#[repr(C)] #[derive(Clone, Copy)] struct Lines { n: usize, at: List<V3>, wide: List<f32>, which: List<u32>, lock: List<u32>, look: *const CLook, tones: List<V3>, seed: u32, thin: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Some3(bool, V3);
#[repr(C)] #[derive(Clone, Copy)] struct Some3f(bool, V3, f32);
#[repr(C)] #[derive(Clone, Copy)] struct PicLook { color: V3, root: Some3, tip: Some3, streak: Some3, streaks: f32, gray: f32, glow: Some3, glows: f32, wet: f32, shine: f32, vary: f32, banded: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Tress { points: usize, at: List<V3>, wide: List<f32>, which: List<u32>, lock: List<u32>, look: PicLook, tones: List<V3>, seed: u32, thin: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CSaid { size: u32, pieces: usize, overlaps: usize, outside: usize, coverage: [f32; 4], high: bool, missed: f32, cage: f32, unpainted: List<Text>, mean: f32, dark: f32, light: f32, mb: f32, took: [f32; 3], notes: List<Text> }
#[repr(C)] #[derive(Clone, Copy)] struct CMaps { size: u32, material: Text, green: u32, out: u32, files: List<u64>, said: CSaid, grained: bool, metres: f32, strength: f32, others: List<CMaps> }
extern "C" {
    fn groom_near_key(words: (*const u8, usize), f: *const CFigure, bare: *const CFigure) -> Key;
    fn groom_near_within(f: *const CFigure, room: [V3; 2], threads: u32) -> Key;
    fn groom_near_on(what: *const Key, f: *const CFigure) -> Key;
    fn groom_near_named(of: *const Key, near: *const Key) -> Key;
    fn groom_near_again(kept: List<Before>, f: *const CFigure, threads: u32) -> *const Before;
    fn groom_kept(m: M, f: *const CFigure, was: *const CFigure, g: List<*const CGroom>) -> List<*const CGroom>;
    fn groom_shifts(m: M, f: *const CFigure, at: List<V3>, threads: u32) -> List<List<V3>>;
    fn groom_lines(m: M, g: *const CGroom, moves: List<CXf>, amounts: List<f32>, of: usize, threads: u32) -> Lines;
    fn groom_tress(l: *const Lines) -> Tress;
    fn groom_places(m: M, g: *const CGroom, at: *mut List<V3>, up: *mut List<V3>);
    fn groom_painted(g: *mut CGroom, tones: List<V3>);
    fn groom_near_write(s: *mut CShelf, g: *const Before);
    fn groom_near_read(m: M, s: *const CShelf, of: *const Key, f: *const CFigure, threads: u32, out: *mut Before) -> bool;
    fn groom_near_unpack(m: M, from: *const List<u8>, out: *mut *mut CGroom) -> bool;
    fn groom_near_pack(m: M, to: *mut List<u8>, g: *const CGroom);
    fn mkdtemp(t: *mut u8) -> *mut u8;
    fn groom_maps_with(m: M, had: *const CMaps, more: *const CMaps) -> *const CMaps;
    fn groom_maps_bare(m: M, all: *const CMaps, hairy: List<Text>) -> *const CMaps;
    fn groom_maps_mb(all: *const CMaps, hairy: List<Text>) -> f32;
}
fn some(a: Option<V3>, c: Some3) { assert_eq!(a.map(|v| v.map(b)), c.0.then(|| c.1.map(b))) }

#[repr(C)] struct CShelf { dir: *const u8, worth: f64, cap: u64, since: u64 }
/// Hair on the disk: what each program finds again of what it wrote down itself, on that body and on the other, and how many rooms back.
fn shelved(kept: &[Arc<near::Grown>], ckept: &[Before], bodies: [(&Figure, &CFigure); 2], r: &mut Rng) -> usize {
    let mut n = 0;
    let mut at = format!("{}/target/grooms-XXXXXX\0", env!("CARGO_MANIFEST_DIR")).into_bytes();
    assert!(!unsafe { mkdtemp(at.as_mut_ptr()) }.is_null());
    let dir = std::path::PathBuf::from(std::str::from_utf8(&at[..at.len() - 1]).unwrap());
    let (own, his) = (format!("{}/c\0", dir.display()), dir.join("rust"));
    let mut s = CShelf { dir: own.as_ptr(), worth: 0., cap: 4 << 30, since: 0 };
    let mut found = [0; 2];
    let mut held = |s: &CShelf| for g in kept {
        for (f, c) in bodies {
            let (mut mem, mut b) = (Mem::new(), Before { of: [0; 32], near: [0; 32], groom: null() });
            let m: M = &mut *mem;
            let is = unsafe { groom_near_read(m, s, &g.of, c, 3, &mut b) };
            let a = near::read(&his, g.of, f);
            assert_eq!(a.is_some(), is, "{}: on the disk", g.groom.kind);
            found[is as usize] += 1;
            let Some(a) = a else { continue };
            assert_eq!((a.of, a.near), (b.of, b.near));
            n += super::grown::alike("off the disk", m, &a.groom, unsafe { &*b.groom });
        }
    };
    held(&s);
    for (g, c) in kept.iter().zip(ckept) { g.write(&his); unsafe { groom_near_write(&mut s, c) } }
    held(&s);
    // Other rooms it grew in since: five more, and it is known still; one more yet, and it is not.
    for k in 0..6u8 {
        for (g, c) in kept.iter().zip(ckept) {
            near::Grown { of: g.of, near: [k; 32], groom: g.groom.clone() }.write(&his);
            unsafe { groom_near_write(&mut s, &Before { near: [k; 32], ..*c }) }
        }
        if k > 3 { held(&s) }
    }
    // Bytes that are cut short or changed are no groom, or another; they are never read past their end.
    let mut mem = Mem::new();
    let (m, mut b, mut out): (M, _, _) = (&mut *mem, none::<u8>(), std::ptr::null_mut());
    if let Some(c) = ckept.first() {
        unsafe { groom_near_pack(m, &mut b, c.groom) };
        for i in 0..60 {
            let mut v = b.get().to_vec().into_boxed_slice().into_vec();
            if i % 2 == 0 { v.truncate(r.below(v.len())); v.shrink_to_fit() } else { let k = if i % 4 == 1 { r.below(900.min(v.len() - 1)) } else { r.below(v.len() - 1) }; v[k] ^= 1 << r.below(8) }
            let is = unsafe { groom_near_unpack(m, &List::of(&v), &mut out) };
            assert!(i % 2 == 1 || !is, "one cut short");
        }
    }
    std::fs::remove_dir_all(&dir).unwrap();
    println!("on the disk: {} grooms, found {} times and {} times not", kept.len(), found[1], found[0]);
    assert!(kept.is_empty() || found[0] > 0 && found[1] > 0);
    n
}

/// A body's hair, known again on `other`, the same person in other clothes.
pub fn known(body: &Body, other: &Body, all: &[GroomRecipe]) -> usize {
    let (mut keep, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m: M = &mut *mem;
    let r = body.recipe.figures.iter().find(|f| f.name == body.what).unwrap();
    let human = r.human.as_deref();
    let (cf, co, cb) = (keep.figure(&body.f), keep.figure(&other.f), keep.figure(&body.bare));
    let (mut kept, mut ckept, mut grooms) = (Vec::new(), Vec::new(), Vec::new());
    for g in all {
        let Ok(made) = make::grow(g, &body.f, &body.bare, human, r.beast.as_deref()) else { continue };
        let made = Arc::new(made);
        let cg = groom(&mut keep, m, &made);
        let on = near::on(&[7; 32], &body.f);
        assert_eq!(on, unsafe { groom_near_on(&[7; 32], &cf) }, "{}: on all of it", g.kind);
        n += 1;
        n += handed(&made, &cg, &body.f, m, &mut keep);
        grooms.push(made.clone());
        let Some(of) = near::key(g, &body.f, &body.bare, human) else { continue };
        let words = format!("{}{}", relay_art::cache::ENGINE_VERSION, serde_json::to_string(&(GroomRecipe { look: Default::default(), ..g.clone() }, human.unwrap(), &body.bare.mats)).unwrap());
        assert_eq!(of, unsafe { groom_near_key((words.as_ptr(), words.len()), &cf, &cb) }, "{}: its key", g.kind);
        let Some(room) = made.room else { continue };
        let grown = near::Grown::new(of, made.clone(), &body.f).unwrap();
        unsafe {
            assert_eq!([near::within(&body.f, &room), near::within(&other.f, &room)], [groom_near_within(&cf, room, 6), groom_near_within(&co, room, 1)], "{}: its room", g.kind);
            assert_eq!(grown.name(), groom_near_named(&of, &grown.near));
        }
        ckept.push(Before { of, near: grown.near, groom: keep.one(cg) });
        kept.push(Arc::new(grown));
        n += 5;
    }
    n += shelved(&kept, &ckept, [(&body.f, &cf), (&other.f, &co)], &mut Rng(77));
    // Whichever is first of those that would grow so.
    for i in 0..kept.len() {
        for (f, c) in [(&body.f, &cf), (&other.f, &co)] {
            let (a, c) = (near::again(&kept[i..], f), unsafe { groom_near_again(List::of(&ckept[i..]), c, 6).as_ref() });
            assert_eq!(a.is_some(), c.is_some());
            if let (Some(a), Some(c)) = (a, c) { assert_eq!(a.0, unsafe { groom_near_named(&c.of, &c.near) }); n += 1 }
        }
    }
    // Read back from a file its bones and shapes stand otherwise, and some are gone.
    let mut f = (*body.f).clone();
    let gone = f.joints.len() - 3;
    let mut joints: Vec<_> = f.joints.to_vec();
    joints.rotate_left(5);
    joints.truncate(gone);
    f.joints = joints.into();
    let mut morphs: Vec<_> = f.morphs.to_vec();
    morphs.reverse();
    morphs.truncate(morphs.len().saturating_sub(1).max(1).min(morphs.len()));
    f.morphs = morphs.into();
    let cgs: Vec<*const CGroom> = grooms.iter().map(|g| { let c = groom(&mut keep, m, g); keep.one(c) }).collect();
    let cn = keep.figure(&f);
    let a = groom::kept(f, &body.f, grooms.clone());
    let c = unsafe { groom_kept(m, &cn, &cf, List::of(&cgs)) };
    assert_eq!(a.grooms.len(), c.n);
    for (a, c) in a.grooms.iter().zip(c.get()) { n += super::grown::alike("kept", m, a, unsafe { &**c }) }
    let c = unsafe { groom_kept(m, &cf, &cf, List::of(&cgs)) };
    assert!(c.get().iter().eq(&cgs), "the same bones: the same hair");
    n
}
/// What a picture and a paint are given of a groom, and how the face carries its roots.
fn handed(g: &Groom, cg: &CGroom, f: &Figure, m: M, keep: &mut Keep) -> usize {
    let mut n = 0;
    let at: Vec<V3> = g.roots.iter().step_by(1 + g.roots.len() / 400).map(|r| r.at).chain(g.guides.iter().step_by(97).copied()).collect();
    let cf = keep.figure(f);
    let (a, c) = (groom::shifts(f, &at), unsafe { groom_shifts(m, &cf, List::of(&at), 6) });
    assert_eq!(a.len(), c.n);
    for (a, c) in a.iter().zip(c.get()) { n += same("shifts", a, c.get()) }
    let mut p = f.rest();
    for (i, p) in p.iter_mut().enumerate() { p.r = relay_art::rig::math::qmul(relay_art::rig::math::axis([0.3, 0.5, 0.8], 0.02 * (i % 7) as f32), p.r) }
    let moves = f.moves(&p);
    let cm = keep.list(moves.iter().map(|x| CXf(std::array::from_fn(|r| x.0[r]))).collect());
    let amounts: Vec<f32> = (0..f.morphs.len()).map(|i| [0., 0.4, 1.][i % 3]).collect();
    let s = g.strands(&g.posed_with(Some(&moves), &amounts, g.points()), 5);
    let lock: Vec<u32> = s.which.iter().map(|i| g.roots[*i as usize].lock[0]).collect();
    unsafe {
        let l = groom_lines(m, cg, cm, List::of(&amounts), 5, 6);
        let t = groom_tress(&l);
        assert_eq!((t.points, t.which.get(), t.lock.get(), t.seed, b(t.thin)), (s.n, &s.which[..], &lock[..], g.seed, b(g.thin())));
        n += same("lines", &s.at, t.at.get()) + same1("wide", &s.wide, t.wide.get()) + same("tones", &g.tones, t.tones.get());
        let (a, c) = (&g.look, &t.look);
        assert_eq!([a.gray, a.wet, a.shine, a.vary, a.banded].map(b), [c.gray, c.wet, c.shine, c.vary, c.banded].map(b));
        assert_eq!(a.color.map(b), c.color.map(b));
        some(a.root, c.root); some(a.tip, c.tip);
        some(a.streak.map(|x| x.0), c.streak); some(a.glow.map(|x| x.0), c.glow);
        if let Some(x) = a.streak { assert_eq!(b(x.1), b(c.streaks)) }
        if let Some(x) = a.glow { assert_eq!(b(x.1), b(c.glows)) }
        // What `Groom::painted` asks its paint, and the colour it is then all in all.
        let places: Vec<(V3, V3)> = g.roots.iter().map(|r| { let u = g.ground[r.by[0] as usize * g.n]; (r.at, [u[0], u[1], u[2]]) }).collect();
        let (mut at, mut up) = (none(), none());
        groom_places(m, cg, &mut at, &mut up);
        n += same("places", &places.iter().map(|x| x.0).collect::<Vec<_>>(), at.get()) + same("ways", &places.iter().map(|x| x.1).collect::<Vec<_>>(), up.get());
        let tones: Vec<V3> = g.roots.iter().map(|r| r.at.map(|x| (x * 37.).fract().abs())).collect();
        let k = tones.len().max(1) as f32;
        let color: V3 = std::array::from_fn(|i| tones.iter().map(|t| t[i]).sum::<f32>() / k);
        let mut own = *cg;
        groom_painted(&mut own, List::of(&tones));
        assert_eq!((color.map(b), own.tones.n), (own.look.color.map(b), tones.len()));
    }
    n
}
/// Pictures of made-up names, some of them its hair's.
pub fn pictures(r: &mut Rng) -> usize {
    let mut n = 0;
    for _ in 0..3000 {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m: M = &mut *mem;
        const NAMES: [&str; 6] = ["Skin", "Hair", "Hair_brows", "Coat", "Hair_lashes", "Steel"];
        let one = |r: &mut Rng, i: u32| { let mut x = Maps { size: i, material: NAMES[r.below(6)].into(), green: relay_art::tex::Green::Unreal, out: relay_art::tex::Out::Glb, files: Vec::new(), said: Default::default(), grain: None, others: Vec::new() }; x.said.memory_mb = r.f() * 9.; x };
        let mut names = Keep::default();
        let mut c_of = |x: &Maps, others: List<CMaps>| { let mut c: CMaps = unsafe { std::mem::zeroed() }; c.size = x.size; c.material = names.text(&x.material); c.said.mb = x.said.memory_mb; c.others = others; c };
        let mut all = one(r, 0);
        all.others = (1..r.below(6) as u32 + 1).map(|i| Arc::new(one(r, i))).collect();
        let others: Vec<CMaps> = all.others.iter().map(|x| c_of(x, none())).collect();
        let call = c_of(&all, List::of(&others));
        let f = Figure { hairy: NAMES.iter().filter(|_| r.f() < 0.4).map(|x| x.to_string()).collect(), maps: Some(Arc::new(all.clone())), ..Default::default() };
        let hairy = keep.texts(&f.hairy);
        let same = |a: Option<&Maps>, c: *const CMaps| unsafe {
            assert_eq!(a.is_some(), !c.is_null());
            let Some(a) = a else { return };
            let own: Vec<(u32, String, u32)> = std::iter::once(&*c).chain((*c).others.get()).map(|x| (x.size, text(x.material), b(x.said.mb))).collect();
            assert_eq!(a.all().map(|x| (x.size, x.material.clone(), b(x.said.memory_mb))).collect::<Vec<_>>(), own);
        };
        unsafe {
            same(f.painted().as_deref(), groom_maps_bare(m, &call, hairy));
            assert!(groom_maps_bare(m, null(), hairy).is_null());
            assert_eq!(b(f.maps.iter().flat_map(|m| m.all()).filter(|m| f.hairy.contains(&m.material)).map(|m| m.said.memory_mb).sum::<f32>()), b(groom_maps_mb(&call, hairy)));
            // More put with them, or first.
            let more = one(r, 77);
            let cmore = c_of(&more, none());
            let mut both = all.clone();
            both.others.push(Arc::new(more.clone()));
            same(Some(&both), groom_maps_with(m, &call, &cmore));
            same(Some(&more), groom_maps_with(m, null(), &cmore));
        }
        n += 5;
    }
    n
}
