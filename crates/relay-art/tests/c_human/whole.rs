//! `c/human/whole.c` and `tress.c` beside `src/rig/human/{mod,hair}.rs`: people made whole, every point, weight and movement.

use super::both::*;
use super::casts::CMove;
use super::heads::{skull_lore, L};
use super::mesh::c::{List, Mem};
use super::parts::{same_hang, some_fat};
use super::rig::{none, text, vs, Keep, Rng, Share, Text};
use relay_art::rig::grow::rows;
use relay_art::rig::human::build::{Hair, HumanRecipe};
use relay_art::rig::human::{hair, head, human, Human, More};
use relay_mesh::math::V3;
use std::ptr::null;

type M = *mut Mem;
#[repr(C)] #[derive(Clone, Copy)] pub struct CMore { is_bar: bool, bar: [V3; 2], at: V3, r: V3, turn: [V3; 3], bone: Text, melt: f32, mat: Text, hollow: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CGroup { pub at: List<V3>, pub tris: List<[u32; 3]>, pub mats: List<Text>, pub hang: List<List<Share>>, pub moves: List<CMove>, pub up: List<V3>, pub still: List<[f32; 6]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHuman { pub parts: List<CGroup>, pub names: List<Text> }
extern "C" { fn whole_make(m: M, l: L, h: *const CRecipe, more: List<CMore>, threads: u32, out: *mut CHuman, why: *mut Text) -> bool; }

pub fn c_more(k: &mut Keep, more: &[More]) -> List<CMore> {
    let v = more.iter().map(|x| CMore { is_bar: x.bar.is_some(), bar: x.bar.unwrap_or_default(), at: x.at, r: x.r, turn: x.turn, bone: k.text(&x.bone), melt: x.melt, mat: x.mat.as_ref().map_or(null(), |s| k.text(s)), hollow: x.hollow }).collect();
    k.list(v)
}
fn same_vs(what: &str, a: &[V3], c: &[V3]) {
    if vs(a) != vs(c) { let i = a.iter().zip(c).position(|(a, b)| a.map(f32::to_bits) != b.map(f32::to_bits)); panic!("{what}: {} and {}, first {i:?} {:?} {:?}", a.len(), c.len(), i.map(|i| a[i]), i.map(|i| c[i])) }
}
pub fn same_human(what: &str, a: &Human, c: &CHuman) -> usize {
    let mut n = 0;
    assert_eq!(a.names, c.names.get().iter().map(|t| text(*t)).collect::<Vec<_>>(), "{what}: names");
    for (i, (g, q)) in a.parts.iter().zip(c.parts.get()).enumerate() {
        let what = format!("{what}: group {i} of {} ({:?})", a.parts.len(), g.mats.first());
        same_vs(&format!("{what}: points"), &g.at, q.at.get());
        assert!(g.tris == q.tris.get(), "{what}: triangles, {} and {}", g.tris.len(), q.tris.n);
        let mats: Vec<String> = q.mats.get().iter().map(|t| text(*t)).collect();
        assert!(g.mats == mats, "{what}: materials, first {:?}", g.mats.iter().zip(&mats).position(|(a, b)| a != b));
        same_hang(&format!("{what}: held"), &g.hang, &q.hang);
        same_vs(&format!("{what}: ways"), &g.up, q.up.get());
        assert_eq!(g.moves.len(), q.moves.n, "{what}: moves");
        for (x, y) in g.moves.iter().zip(q.moves.get()) { assert_eq!(x.0, text(y.name)); same_vs(&format!("{what}: {}", x.0), &x.1, y.by.get()) }
        let (x, y): (Vec<_>, Vec<_>) = (g.still.iter().map(|s| s.map(f32::to_bits)).collect(), q.still.get().iter().map(|s| s.map(f32::to_bits)).collect());
        if x != y { let i = x.iter().zip(&y).position(|(a, b)| a != b); panic!("{what}: still {} {} {i:?} {:?} {:?}", x.len(), y.len(), i.map(|i| g.still[i]), i.map(|i| q.still.get()[i])) }
        n += g.at.len() * (6 + 3 * g.moves.len() + if g.still.is_empty() { 0 } else { 6 }) + g.tris.len() * 4 + g.hang.iter().map(|w| w.len() * 2).sum::<usize>();
    }
    assert_eq!(a.parts.len(), c.parts.n, "{what}: groups");
    n
}
/// One body in both. The answers compared, and how long each took.
pub fn beside(what: &str, l: L, h: &HumanRecipe, more: &[More], threads: u32) -> (usize, f64, f64) {
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let m: M = &mut *mem;
    let t = std::time::Instant::now();
    let a = human(h, more);
    let rust = t.elapsed().as_secs_f64();
    let (ch, cm) = (recipe(&mut k, h), c_more(&mut k, more));
    let (mut out, mut why) = (CHuman { parts: none(), names: none() }, null());
    let t = std::time::Instant::now();
    let ok = unsafe { whole_make(m, l, &ch, cm, threads, &mut out, &mut why) };
    let c = t.elapsed().as_secs_f64();
    match a { Ok(a) => { assert!(ok, "{what}: {}", text(why)); (same_human(what, &a, &out), rust, c) } Err(e) => { assert!(!ok, "{what}: {e}"); assert_eq!(e, text(why), "{what}"); println!("0 refused: {e}"); (1, rust, c) } }
}
pub fn some_more(r: &mut Rng, h: &HumanRecipe) -> Vec<More> {
    let (s, z) = (h.height as f32 / 1.8, h.height as f32);
    let mut out = Vec::new();
    for _ in 0..1 + r.below(3) {
        let (v, w) = (r.v(), r.v());
        let at = match r.below(4) { 0 => [0.05 * s + 0.02 * v[0] * s, -0.05 * s + 0.05 * v[1] * s, z - 0.02 * s], 1 => [0.0, -0.13 * s, z - 0.14 * s + 0.03 * v[2] * s], 2 => [0.15 * s, 0.05 * v[1] * s, z * 0.8], _ => [0.05 * v[0].abs() * s, 0.1 * s, z * (0.6 + 0.1 * v[2])] };
        let bar = (r.f() < 0.5).then(|| [at, [at[0] * 1.5, at[1] + 0.06 * w[1] * s, at[2] + 0.08 * s * w[2].abs()]]);
        let one = More { bar, at, r: if bar.is_some() { [0.022 * s, 0.008 * s, 0.] } else { [0.02 * s, 0.03 * s, 0.025 * s] }, turn: rows([r.f() as f64 * 40., 0., 0.]), bone: if at[2] > z * 0.84 { "head" } else if r.f() < 0.3 { "a_new_one" } else { "spine_03" }.into(), melt: 0.012 * s * r.f(), mat: (r.f() < 0.5).then(|| "Horn".into()), hollow: r.f() < 0.15 };
        let over = |p: V3| [-p[0], p[1], p[2]];
        if at[0] != 0. && r.f() < 0.97 { out.push(More { bar: one.bar.map(|b| b.map(over)), at: over(one.at), turn: one.turn.map(over), ..one.clone() }) }
        out.push(one);
    }
    out
}
pub fn people(r: &mut Rng, times: usize) -> usize {
    let (mut base, mut n) = (Mem::new(), 0);
    let l = unsafe { skull_lore(&mut *base, 6) };
    let from: usize = std::env::var("FROM").ok().and_then(|x| x.parse().ok()).unwrap_or(0);
    for i in 0..times {
        let mut h = anybody(r, i);
        if i >= 10 && i % 4 == 1 { h.kind = "toon".into() }
        if i % 3 > 0 { h.shapes = head::SHAPES.iter().filter(|_| r.f() < 0.5).map(|s| s.to_string()).collect() }
        if i % 4 == 2 { some_fat(r, &mut h) }
        if i % 2 == 1 {
            let seed = r.below(1000) as u32;
            h.hair = Some(Hair { style: hair::STYLES[(i / 2) % 10].into(), color: None, mat: "Hair".into(), long: 0.5 + r.f() as f64, thick: 0.6 + 0.8 * r.f() as f64, seed, beard: if r.f() < 0.4 { r.f() as f64 } else { 0. }, tris: [6000, 1000, 20000][r.below(3)] });
        }
        if r.f() < 0.2 { h.brows = false }
        if r.f() < 0.2 { h.bare_brow = true }
        if r.f() < 0.2 { h.bare_lid = true }
        let more = if i % 5 == 3 { some_more(r, &h) } else { Vec::new() };
        if i < from { continue }
        let threads = std::env::var("THREADS").ok().and_then(|x| x.parse().ok()).unwrap_or(if i % 6 == 5 { 1 } else { 6 });
        let (k, a, c) = beside(&format!("{i}: {} {} {:?}", h.kind, h.tris, h.without), l, &h, &more, threads);
        n += k;
        println!("{i} {} {} {:?} fat {} more {} hair {:?}: {n} {a:.2} {c:.2}", h.kind, h.tris, h.without, h.fat.len(), more.len(), h.hair.as_ref().map(|x| &x.style));
    }
    n
}
/// Bodies that cannot be: what is said of them is the same, word for word.
pub fn refused(r: &mut Rng, times: usize) -> usize {
    let mut base = Mem::new();
    let l = unsafe { skull_lore(&mut *base, 6) };
    let (mut n, mut said) = (0, 0);
    for i in 0..times {
        let mut h = HumanRecipe::of(["toon", "orc", "troll", "ogre"][i % 4]).unwrap();
        let mut more = Vec::new();
        h.tris = 6000;
        match i % 3 {
            0 => { more = some_more(r, &h); let mut x = more.pop().unwrap(); x.at[0] += 0.03; x.bar.iter_mut().flatten().for_each(|p| p[0] += 0.03); more.push(x) }
            // Heavy past all measure, on a neck that is hardly there: head and body do not meet, or a wrist lies in a thigh.
            1 => { some_fat(r, &mut h); for (at, much) in [("neck", 3.), ("chins", 4.), ("shoulders", 4.)] { if r.f() < 0.7 { h.fat.push(relay_art::rig::human::fat::Fat { at: at.into(), much: much * r.f() as f64 * 2., sag: 1., folds: None, lobe: None, span: Default::default() }) } } h.neck = 0.3 + r.f() as f64; h.head = 0.4 + r.f() as f64 }
            _ => { h.arms = 0.3 + 0.4 * r.f() as f64; h.hands = 0.5 + 3. * r.f() as f64; h.hips = 1. + r.f() as f64; h.weight = 1. + r.f() as f64; h.feet = 0.2 + 3. * r.f() as f64 }
        }
        let (k, ..) = beside(&format!("{i}: {}", h.kind), l, &h, &more, 6);
        said += usize::from(k == 1);
        n += k;
    }
    println!("{said} of {times} refused");
    assert!(said > 0);
    n
}
/// The least of so many readings of each, by turns. RAYON_NUM_THREADS and THREADS have to be the same number. KINDS=toon,orc for these alone,
/// ONLY=c or rust for one of the two.
pub fn times(rounds: usize) {
    let mut base = Mem::new();
    let l = unsafe { skull_lore(&mut *base, 6) };
    let threads: u32 = std::env::var("THREADS").expect("THREADS=6").parse().unwrap();
    assert_eq!(std::env::var("RAYON_NUM_THREADS").ok().and_then(|x| x.parse().ok()), Some(threads), "both on as many threads");
    let only = std::env::var("ONLY").unwrap_or_default();
    for kind in std::env::var("KINDS").unwrap_or("toon,orc,troll,ogre,human,goblin".into()).split(',') {
        let h = HumanRecipe::of(kind).unwrap();
        let (mut keep, mut rust, mut c) = (Keep::default(), f64::MAX, f64::MAX);
        let ch = recipe(&mut keep, &h);
        for _ in 0..rounds {
            if only != "c" { let t = std::time::Instant::now(); std::hint::black_box(relay_art::rig::human::make(&h, &[]).is_ok()); rust = rust.min(t.elapsed().as_secs_f64()) }
            if only != "rust" {
                let mut mem = Mem::new();
                let (mut out, mut why) = (CHuman { parts: none(), names: none() }, null());
                let t = std::time::Instant::now();
                assert!(unsafe { whole_make(&mut *mem, l, &ch, none(), threads, &mut out, &mut why) });
                c = c.min(t.elapsed().as_secs_f64());
            }
        }
        println!("0 {kind}, {} triangles, {threads} threads: Rust {:.0} ms, C {:.0} ms, {:.0} %", h.tris, rust * 1e3, c * 1e3, c / rust * 100.);
    }
}
