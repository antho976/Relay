//! Beasts: the coats of paint they are known by, and what is read off their hide at each place.
use super::ready::{both, hold, opt, Opt};
use super::said::{debug, t, Text, Way};
use super::{CMem, Dice, L};
use relay_art as art;
use art::rig::beast::{build::BeastRecipe, kinds::{Foot, KINDS}};
use art::tex::hide::{self, Beast};
use std::ffi::{c_char, c_void, CStr};

#[repr(C)] struct CPelt { coat: Text, pattern: Text, dye: Opt<[f64; 3]>, eyes: Opt<[f64; 3]>, nose: Opt<[f64; 3]>, mane: Opt<[f64; 3]>, horn: Opt<[f64; 3]>, marks: L<Text>, rough: Opt<f64>, seed: u32 }
#[repr(C)] struct CBeast { of: [*const c_void; 2], kind: Text, height: f64, fur: f64, ear: f32, old: f32, ball: f32, whisk: f32, claws: f32, horns: f32, mane: f32, foot: u32, horned: bool, winged: bool, brush: bool }
#[allow(improper_ctypes, improper_ctypes_definitions)]
extern "C" {
    fn recipe_way_RTextMats() -> *const Way;
    fn looks_beast(m: *mut CMem, r: *const CBeast, k: *const CPelt, out: *mut L<u8>);
    fn looks_beast_dense(mat: Text) -> f64;
    fn looks_coats(kind: Text) -> *const *const c_char;
    static looks_patterns: [*const c_char; 7];
    static looks_beast_marks: [*const c_char; 5];
}
/// Every kind, as it usually is, and some of other builds.
pub fn beasts() -> Vec<BeastRecipe> {
    KINDS.iter().flat_map(|k| (0..4).map(|i| {
        let mut r = BeastRecipe::of(k.name).unwrap();
        match i { 1 => { r.age = 0.95; r.height *= 1.6; r.seed = 7 } 2 => { r.fur = 0.; r.horns = 0.; r.wings = 0.; r.claws = 0. } 3 => { r.age = 0.; r.height *= 0.3; r.strands = true } _ => {} }
        r
    })).collect()
}
#[test]
fn a_beasts_coats_are_the_same() {
    let d = &mut Dice(31);
    let way = unsafe { recipe_way_RTextMats() };
    let word = |p: *const c_char| unsafe { CStr::from_ptr(p) }.to_str().unwrap();
    assert_eq!(unsafe { looks_patterns }.map(word), hide::PATTERNS);
    assert_eq!(unsafe { looks_beast_marks }.map(word), hide::MARKS);
    for (n, by) in hide::DENSE.iter().copied().chain([("Skin", 0.), ("", 0.)]) { assert_eq!(unsafe { looks_beast_dense(t(n)) }, by) }
    let (mut many, mut coats) = (0, 0);
    for r in beasts() {
        let b = Beast::new(&r).unwrap();
        let p = &b.hide.plan;
        let c = CBeast { of: [std::ptr::null(); 2], kind: t(&r.kind), height: r.height, fur: r.fur, ear: p.skull.ear_size[0], old: p.old, ball: b.hide.head.ball(), whisk: p.skull.whisk, claws: p.claws, horns: p.horns, mane: p.mane,
            foot: match p.foot { Foot::Paw { .. } => 0, Foot::Talon { .. } => 1, Foot::Hoof { .. } => 2, Foot::Cloven { .. } => 3 }, horned: !p.kind.horns.is_empty(), winged: p.wing.is_some(), brush: !p.brush.is_empty() };
        let names = hide::coats(&r.kind);
        let had = unsafe { looks_coats(t(&r.kind)) };
        for (i, n) in names.iter().enumerate() { assert_eq!(word(unsafe { *had.add(i) }), *n) }
        assert!(unsafe { *had.add(names.len()) }.is_null());
        for j in 0..names.len() + 22 {
            let rgb = |d: &mut Dice| { let g = d.unit() as f64; match d.below(4) { 0 => [g; 3], 1 => [g, g * 0.96, g * 0.98], 2 => [g, g * 0.93, g * 0.8], _ => [g, d.unit() as f64, d.unit() as f64] } };
            let may = |d: &mut Dice| (d.below(4) == 0).then(|| rgb(d));
            let coat = if j < names.len() { Some(Ok(names[j].to_string())) } else { match j - names.len() { 0 => None, 1 => Some(Ok("nosuch".to_string())), 2 => Some(Err([0.; 3])), _ => Some(Err(rgb(d))) } };
            let marks: Vec<String> = hide::MARKS.iter().filter(|_| d.below(3) == 0).map(|s| s.to_string()).collect();
            let pattern = (j > names.len()).then(|| hide::PATTERNS[j % 7].to_string());
            let k = hide::Looks { coat, pattern, eyes: may(d), nose: may(d), mane: may(d), horn: may(d), marks, rough: (d.below(3) == 0).then(|| d.unit() as f64), seed: d.pick(&[0, 1, 9, 80_000_000]) };
            let mut words: Vec<Text> = k.marks.iter().map(|x| t(x)).collect();
            let pelt = CPelt { coat: k.coat.as_ref().and_then(|x| x.as_ref().ok()).map_or(t(""), |x| t(x)), pattern: k.pattern.as_ref().map_or(t(""), |x| t(x)), dye: opt(k.coat.as_ref().and_then(|x| x.as_ref().err()).copied()), eyes: opt(k.eyes), nose: opt(k.nose), mane: opt(k.mane), horn: opt(k.horn),
                marks: L { p: words.as_mut_ptr(), n: words.len(), cap: words.len() }, rough: opt(k.rough), seed: k.seed };
            let rust = hide::body(&r, &k).unwrap();
            let mut m = CMem::new();
            let mut out = L::default();
            unsafe { looks_beast(&mut *m, &c, &pelt, &mut out) };
            hold(&format!("{} {j}", r.kind), &both(way, &rust), &debug(&mut m, way, &out));
            many += 1;
            coats += rust.iter().map(|x| x.1.layers.len()).sum::<usize>();
        }
    }
    println!("{many} beasts painted, {coats} coats");
}
