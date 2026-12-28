//! Clothes cut from the skin and their creases: `c/dress/wear.c` and `crease.c` beside `src/rig/wear.rs`, `crease.rs` and `panel.rs`'s `laid`.

use super::both::{threads, F, M};
use super::mesh::c::{self, CMesh, List, Mem};
use super::mesh::{same, take};
use super::rigs::{hang, near, text, vs, CHang, CTrs, Keep, NearAsk, Rng, Text};
use relay_art::recipe::Garment;
use relay_art::rig::wear::{self, Sheet, Under};
use relay_art::rig::{crease, panel, Figure};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::V3;
use std::ptr::null;

type Line = Vec<([f64; 6], bool)>;
#[repr(C)] #[derive(Clone, Copy)] pub struct CSpot { a: [f64; 6], b: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Of { a: u32, b: u32, x: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSheet { pos: List<V3>, at: List<V3>, up: List<V3>, tris: List<[u32; 3]>, of: List<Of> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CAsk { folds: f32, wide: f32, out: f32, fine: u32, seams: List<List<CSpot>>, pulls: List<List<CSpot>> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Seg { a: V3, b: V3, n: V3, line: usize }
extern "C" {
    fn wear_bones(m: M, f: F, names: List<Text>, near: NearAsk, out: *mut List<f32>, why: *mut Text) -> bool;
    fn wear_clothed(m: M, f: F, names: List<Text>, near: NearAsk, out: *mut List<f32>, why: *mut Text) -> bool;
    fn wear_inside(m: M, f: F, g: List<CTrs>, mesh: *const CMesh, skin: List<CHang>, on: List<f32>) -> List<f32>;
    fn wear_sheet(m: M, mesh: *const CMesh, s: List<f32>, out: f32, soft: u32) -> CSheet;
    fn wear_cut(m: M, mesh: *const CMesh, s: List<f32>, out: f32, soft: u32) -> CMesh;
    fn wear_creased(m: M, mesh: *const CMesh, skin: List<CHang>, s: List<f32>, out: f32, soft: u32, f: F, ask: *const CAsk, threads: u32, light: *mut CMesh, fine: *mut CMesh, beside: *mut List<usize>);
    fn crease_laid(m: M, line: List<CSpot>, tree: *const c::Bvh, which: usize, outline: bool, out: *mut List<Seg>) -> Text;
}
fn bits(v: &[f32]) -> Vec<u32> { v.iter().map(|x| x.to_bits()).collect() }
fn lines(k: &mut Keep, l: &[Line]) -> List<List<CSpot>> { let v = l.iter().map(|l| k.list(l.iter().map(|(a, b)| CSpot { a: *a, b: *b }).collect())).collect(); k.list(v) }
fn on_bits(on: &[Option<f32>]) -> Vec<u32> { on.iter().map(|x| x.unwrap_or(-1.).to_bits()).collect() }

/// Names of bones, right and wrong.
pub fn names(f: &Figure, r: &mut Rng, times: usize) -> usize {
    let (mut k, mut mem, mut other) = (Keep::default(), Mem::new(), Keep::default());
    let m: M = &mut *mem;
    let cf = k.figure(f);
    let ask = NearAsk { of: (&raw mut other).cast(), near: Some(near) };
    let words = ["hand", "hand_l", "spine", "spine_*", "thigh_l", "thig", "upperarm", "", "*", "head", "pelvis.", "Spine", "finger", "index_01_l", "calf_-", "tail", "ball_r", "clavicel"];
    let parts = ["", "", "", ":1", ":.4", ":0", ":1.01", ":", ": .4", ":-0", ":+.5", ":nan", ":1e-1", ":x", ":.5:.5", ":inf", ":0.25 "];
    let mut n = 0;
    for _ in 0..times {
        let all: Vec<String> = (0..r.below(5)).map(|_| format!("{}{}", words[r.below(words.len())], parts[r.below(parts.len())])).collect();
        let c = k.texts(&all);
        for clothed in [false, true] {
            let (mut out, mut why) = (super::rigs::none(), null());
            let a = if clothed { wear::clothed(f, &all) } else { wear::bones(f, &all) };
            let ok = unsafe { if clothed { wear_clothed(m, &cf, c, ask, &mut out, &mut why) } else { wear_bones(m, &cf, c, ask, &mut out, &mut why) } };
            match a { Ok(a) => { assert!(ok, "{all:?}: {}", text(why)); assert_eq!(on_bits(&a), bits(out.get()), "{all:?}") } Err(e) => { assert!(!ok, "{all:?}: {e}"); assert_eq!(e, text(why), "{all:?}") } }
            n += 1;
        }
    }
    n
}
fn same_sheet(what: &str, a: &Sheet, c: &CSheet) -> usize {
    assert!(a.tris == c.tris.get(), "{what}: {} and {} triangles", a.tris.len(), c.tris.n);
    assert!(a.of.iter().map(|o| (o.0, o.1, o.2.to_bits())).eq(c.of.get().iter().map(|o| (o.a, o.b, o.x.to_bits()))), "{what}: of");
    for (n, a, c) in [("at", &a.at, &c.at), ("up", &a.up, &c.up), ("pos", &a.pos, &c.pos)] { let (a, c) = (vs(a), vs(c.get())); assert!(a == c, "{what}: {n}, first {:?} of {}", a.iter().zip(&c).position(|(a, c)| a != c), a.len()) }
    a.pos.len()
}

/// A garment of a recipe on a body: its cut, whole and step by step, and its creases if it asks for any.
pub fn garment(what: &str, w: &Garment, f: &Figure, r: &mut Rng, times: &mut [f64; 2]) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let u = Under { mesh: &f.mesh, skin: &f.skin };
    let on = wear::clothed(f, &w.bones).unwrap();
    let s = wear::inside(f, &g, &u, &on);
    let (cf, cg) = (k.figure(f), k.pose(&g));
    let (skin, con) = (k.list(f.skin.iter().map(hang).collect()), k.list(on.iter().map(|x| x.unwrap_or(-1.)).collect::<Vec<f32>>()));
    let cs = unsafe { wear_inside(m, &cf, cg, &cf.mesh, skin, con) };
    assert!(bits(&s) == bits(cs.get()), "{what}: inside, first {:?}", s.iter().zip(cs.get()).position(|(a, c)| a.to_bits() != c.to_bits()));
    let mut n = s.len();
    for (out, soft) in [(w.out as f32, w.soft), (r.f() * 0.04, r.below(6) as u32), (0.002, 0)] {
        let what = format!("{what}, {out} off, {soft} times");
        n += same_sheet(&what, &wear::sheet(&u, &s, out, soft), &unsafe { wear_sheet(m, &cf.mesh, cs, out, soft) });
        same(&what, &wear::cut(&u, &s, out, soft), &take(&unsafe { wear_cut(m, &cf.mesh, cs, out, soft) }));
    }
    let Some(x) = &w.creases else { return n };
    let (out, soft) = (w.out as f32, w.soft);
    let ask = crease::Ask { folds: x.much as f32, wide: x.wide as f32, out, fine: x.fine, seams: &x.seams, pulls: &x.pulls };
    let c = CAsk { folds: ask.folds, wide: ask.wide, out, fine: x.fine, seams: lines(&mut k, &x.seams), pulls: lines(&mut k, &x.pulls) };
    // Its lines by themselves, as an outline and not.
    let l = wear::sheet(&u, &s, out, soft);
    let tris: Vec<[V3; 3]> = l.tris.iter().map(|t| t.map(|v| l.pos[v as usize])).collect();
    let ct = unsafe { c::bvh_new(m, k.list(tris.clone()), 1) };
    let tree = Bvh::new(tris);
    for (i, (line, cl)) in x.seams.iter().chain(&x.pulls).zip(c.seams.get().iter().chain(c.pulls.get())).enumerate() { for outline in [false, true] {
        let (mut a, mut b) = (Vec::new(), super::rigs::none::<Seg>());
        let (e, why) = (panel::laid(line, &tree, i, outline, &mut a), unsafe { crease_laid(m, *cl, &ct, i, outline, &mut b) });
        assert_eq!(e.err().unwrap_or_default(), text(why), "{what}: line {i}");
        assert!(a.iter().map(|s| (vs(&[s.a, s.b, s.n]), s.line)).eq(b.get().iter().map(|s| (vs(&[s.a, s.b, s.n]), s.line))), "{what}: line {i}, {} and {} pieces", a.len(), b.n);
        n += a.len() + 1;
    } }
    let t = std::time::Instant::now();
    let (light, fine, beside) = wear::creased(&u, &s, out, soft, f, &ask);
    times[0] += t.elapsed().as_secs_f64();
    let (mut a, mut b, mut d) = (unsafe { std::mem::zeroed() }, unsafe { std::mem::zeroed() }, super::rigs::none());
    let t = std::time::Instant::now();
    unsafe { wear_creased(m, &cf.mesh, skin, cs, out, soft, &cf, &c, threads(), &mut a, &mut b, &mut d) }
    times[1] += t.elapsed().as_secs_f64();
    assert_eq!(beside, d.get(), "{what}: beside it");
    same(&format!("{what}: light"), &light, &take(&a));
    same(&format!("{what}: fine"), &fine, &take(&b));
    n + light.vertices() + fine.vertices()
}
