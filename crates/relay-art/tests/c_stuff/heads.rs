//! Faces: the numbers paint asks of them, where hair grows, and what is drawn on them hair by hair.
use super::said::{debug, of, Way};
use super::{alike, l, same, CMem, Dice, L};
use rayon::prelude::*;
use relay_art as art;
use art::rig::human::{body::Bones, build::HumanRecipe, bust, growth, head::Face, words};
use art::tex::field::{Batch, Field, Scene};
use art::tex::skin::{self, FaceIs, Under};
use art::tex::visage::{self, Drawn, Visage, What};
use relay_mesh::math::{add, V3};
use std::ffi::c_void;

#[repr(C)] struct CHead { tris: L<[V3; 3]>, over: L<[V3; 3]>, low: [V3; 5], high: [V3; 5] }
#[allow(improper_ctypes, improper_ctypes_definitions)]
extern "C" {
    fn recipe_way_RHumanFace() -> *const Way;
    fn recipe_way_RUnder() -> *const Way;
    fn recipe_way_RVisage() -> *const Way;
    fn recipe_way_RDrawn() -> *const Way;
    fn facial_run(f: *const c_void, is: u32, p: L<V3>, out: L<f32>);
    fn facial_hairs(f: *const c_void, much: f32, long: f32, seed: u32, p: L<V3>, n: L<V3>, px: f32, out: L<f32>);
    fn facial_under(u: *const c_void, p: L<V3>, out: L<f32>);
    fn growth_ground(m: *mut CMem, h: *const CHead, threads: u32) -> *const c_void;
    fn visage_strokes(m: *mut CMem, d: *const c_void, g: *const c_void) -> *const c_void;
    fn visage_drawn(s: *const c_void) -> usize;
    fn visage_run(v: *const c_void, g: *const c_void, s: *const c_void, marks: *const L<f32>, of: L<([u32; 3], V3)>, px: f32, out: L<f32>);
}
pub const KINDS: [&str; 7] = ["human", "child", "toon", "goblin", "orc", "ogre", "troll"];
pub fn people() -> Vec<HumanRecipe> {
    KINDS.iter().filter_map(|k| HumanRecipe::of(k)).flat_map(|h| (0..4).map(move |s| { let mut h = h.clone(); if s > 0 { words::someone(&mut h, s * 17 + 1) } if s == 2 { h.age = 78. } if s == 3 { h.masc = 1. - h.masc; h.weight = 0.95 } h })).collect()
}
pub fn ground(m: &mut CMem) -> *const c_void {
    let (b, g) = (bust::base(), growth::ground());
    let tris: Vec<[V3; 3]> = g.tris.iter().map(|t| t.0).collect();
    let at = |w: &str| [1, 2, 4, 6, 7].map(|k| b.on[b.point(&format!("{w}{k}"))]);
    // Kept as long as the program: the C goes on reading them.
    let h = CHead { tris: l(Box::leak(tris.into_boxed_slice())), over: l(&g.over), low: at("Ef"), high: at("Eg") };
    unsafe { growth_ground(m, &h, 4) }
}

#[test]
fn a_face_is_read_the_same() {
    const ALL: [FaceIs; 12] = [FaceIs::Lips, FaceIs::Parting, FaceIs::Iris, FaceIs::Lid, FaceIs::Upper, FaceIs::Brow, FaceIs::Beard, FaceIs::Scalp, FaceIs::Teeth, FaceIs::Threads, FaceIs::Under, FaceIs::Inner];
    let people = people();
    let faces: Vec<Option<Face>> = people.par_iter().map(|h| art::rig::human::face(h).ok()).collect();
    let d = &mut Dice(11);
    let (mut lined, mut some, mut on) = (0, [0usize; 14], 0);
    for (h, f) in people.iter().zip(&faces) {
        let Some(f) = f else { continue };
        lined += usize::from(f.lines.is_some());
        let mut m = CMem::new();
        let c = of(&mut m, unsafe { recipe_way_RHumanFace() }, f);
        super::ready::hold(&h.kind, &super::ready::both(unsafe { recipe_way_RHumanFace() }, f), &debug(&mut m, unsafe { recipe_way_RHumanFace() }, c));
        let near = [f.eye, f.mouth[0], f.mouth[1], f.nose, f.ear, f.chin, f.brow[1], f.at];
        let mut p: Vec<V3> = (0..3000).map(|i| {
            let at = near[i % near.len()];
            let r = d.pick(&[0.6, 2., 6., 14.]) * f.cm;
            let mut q = add(at, [d.between(-r, r), d.between(-r, r), d.between(-r, r)]);
            if d.below(2) == 0 { q[0] = -q[0] }
            q
        }).collect();
        p.extend([[0.; 3], f.eye, f.mouth[0], f.at, [-0., 1., 1.], [9., -9., 99.]]);
        let n: Vec<V3> = (0..p.len()).map(|_| art_unit(d)).collect();
        for (k, is) in ALL.iter().enumerate() {
            let rust: Vec<f32> = p.iter().map(|p| is.at(f, *p)).collect();
            let mut out = vec![9f32; p.len()];
            unsafe { facial_run(c, k as u32, l(&p), l(&out)) };
            std::hint::black_box(&mut out);
            same(&format!("{} {is:?}", h.kind), &rust, &out);
            some[k] += rust.iter().filter(|x| **x > 0. && **x < 1.).count();
        }
        for px in [3e-5, 2e-4, 1e-3] {
            let (much, long, seed) = (d.unit() * 1.4, d.unit() * 0.004, d.next());
            let rust: Vec<f32> = p.iter().zip(&n).map(|(p, n)| skin::stubble(f, much, long, seed, *p, *n, px)).collect();
            let mut out = vec![9f32; p.len()];
            unsafe { facial_hairs(c, much, long, seed, l(&p), l(&n), px, l(&out)) };
            std::hint::black_box(&mut out);
            same("hairs", &rust, &out);
            some[12] += rust.iter().filter(|x| **x > 0.).count();
        }
        let bones = h.bones().unwrap();
        let tall = h.height as f32;
        let q: Vec<V3> = (0..4000).map(|_| [d.between(-0.5, 0.5) * tall, d.between(-0.2, 0.2) * tall, d.between(0., 1.) * tall]).collect();
        for (top, lap) in [(true, false), (false, false), (false, true)] {
            let u = Under::new(&Bones(&bones), h.weight, top, lap);
            let c = of(&mut m, unsafe { recipe_way_RUnder() }, &u);
            let rust: Vec<f32> = q.iter().map(|p| u.at(*p)).collect();
            let mut out = vec![9f32; q.len()];
            unsafe { facial_under(c, l(&q), l(&out)) };
            std::hint::black_box(&mut out);
            same("underwear", &rust, &out);
            some[13] += rust.iter().filter(|x| **x > 0.).count();
        }
        on += 1;
    }
    println!("{on} faces, {lined} with lines; neither 0 nor 1: {some:?}");
    assert!(on > 15 && lined > 0 && some.iter().enumerate().all(|(k, x)| *x > 50 || k == 8), "{some:?}");
}
fn art_unit(d: &mut Dice) -> V3 { relay_mesh::math::unit([d.between(-1., 1.), d.between(-1., 1.), d.between(-1., 1.)]) }

#[test]
fn hair_is_drawn_on_a_face_the_same() {
    let d = &mut Dice(4);
    let (mut m, b) = (CMem::new(), bust::base());
    let g = ground(&mut m);
    // Places on its skin, as a picture's pixels are: three points and a share of each.
    let marks: Vec<Vec<f32>> = (0..6).map(|k| b.still.iter().zip(&b.over).map(|(s, o)| if k < 3 { s[k] } else { o[k - 3] }).collect()).collect();
    let own = b.nets.tris(&b.still, &|_| 2);
    let of_: Vec<([u32; 3], V3)> = (0..60_000).map(|_| {
        let t = own[d.below(own.len())].0;
        let (mut u, mut v) = (d.unit(), d.unit());
        if u + v > 1. { (u, v) = (1. - u, 1. - v) }
        (t, if d.below(50) == 0 { [1., 0., 0.] } else { [1. - u - v, u, v] })
    }).collect();
    let mut left = marks.clone();
    left[0].iter_mut().for_each(|x| *x = -*x);
    let mut all = vec![Visage::Lip, Visage::Lid, Visage::Ear, Visage::Beard, Visage::Scalp, Visage::Brow(0.), Visage::Brow(1.), Visage::Brow(0.37), Visage::Eggs(vec![]),
        Visage::Eggs(vec![[0., -11.1, -4.1, 2.3, 2.4, 1.9, 0.34], [4.3, -7.9, -3.2, 2.9, 3.0, 2.4, 0.62], [7.4, 0.8, -1.0, 1.9, 3.2, 4.0, 1.0], [0., -9., 5.2, 6.4, 5., 3.6, 0.8], [0.5, -8., -1., 9., 9., 9., 0.7]])];
    for (what, much, long) in [(What::Brow, 1., 1.), (What::Brow, 0.6, 1.3), (What::Stubble, 0.3, 0.1), (What::Stubble, 1., 0.2), (What::Scalp, 0.8, 0.3), (What::Moles, 1., 0.), (What::Moles, 0., 0.)] {
        all.push(Visage::Drawn(Drawn { what, much, long, masc: d.unit() as f64, seed: d.next(), cm: 0.0098 }));
    }
    let mut strokes = 0;
    for (k, v) in all.iter().enumerate() {
        let marks = if k % 2 == 0 { &marks } else { &left };
        let lists: Vec<L<f32>> = marks.iter().map(|x| l(x)).collect();
        let c = of(&mut m, unsafe { recipe_way_RVisage() }, v);
        let mut drawn = std::ptr::null();
        if let Visage::Drawn(x) = v {
            let own = of(&mut m, unsafe { recipe_way_RDrawn() }, x);
            drawn = unsafe { visage_strokes(&mut *m, own, g) };
            assert_eq!(x.strokes().all.len(), unsafe { visage_drawn(drawn) }, "{x:?}");
            strokes += x.strokes().all.len();
        }
        let scene = Scene { marks: visage::MARKS.iter().zip(marks).map(|(n, v)| (n.to_string(), v.clone())).collect(), ..Default::default() };
        for px in [2e-5f32, 1.5e-4, 1e-3] {
            let batch = Batch { px, p: vec![[0.; 3]; of_.len()], of: of_.clone(), ..Default::default() };
            let mut rust = vec![0f32; of_.len()];
            Field::Visage(Box::new(v.clone())).run(&batch, &scene, &mut rust);
            let mut out = vec![9f32; of_.len()];
            unsafe { visage_run(c, g, drawn, lists.as_ptr(), l(&of_), px, l(&out)) };
            std::hint::black_box(&mut out);
            same(&format!("{v:?}"), &rust, &out);
            if k != 8 && k != 16 { assert!(rust.iter().any(|x| *x > 0.), "{v:?}") }
        }
    }
    let none = [L::default(); 6];
    let mut out = vec![9f32; 4];
    unsafe { visage_run(of(&mut m, recipe_way_RVisage(), &Visage::Lip), g, std::ptr::null(), none.as_ptr(), l(&of_[..4]), 1., super::lm(&mut out)) };
    alike("no such marks", &[0f32; 4], &out);
    println!("{strokes} strokes, {} kinds, {} places", all.len(), of_.len());
}

// ------------------------------------------------------------------ the coats of a body

use super::ready::{both, hold, opt, Opt};
use super::said::Text;
use art::tex::mats;
#[repr(C)] struct CSkin { skin: [f64; 3], eyes: [f64; 3], hair: [f64; 3], lips: Opt<[f64; 3]>, brows: Opt<[f64; 3]>, fine: bool, blush: f64, stubble: f64, freckles: f64, scalp: f64, rough: f64, under: [f64; 3], top: bool, quilted: bool, seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CDigit { at: [V3; 4], nail: V3, thick: f32 }
#[repr(C)] struct CPerson { masc: f64, weight: f64, age: f64, old: f32, young: f32, brow_of: f32, brow_full: f32, eye_fold: f32, own: u32, brute: bool, scanned: bool, caged: bool, trunk: bool, belly: bool, face: *const c_void, scale: f32,
    hand: V3, lowerarm: V3, upperarm: V3, thigh: V3, calf: V3, foot: V3, ball: V3, neck: V3, pelvis: V3, spine: V3, finger: [[V3; 3]; 5], digits: [CDigit; 5], wrist: V3, side: V3, along: V3, up: V3, k: f32, ankle: V3, foot_k: f32, toes: [[V3; 4]; 5] }
#[repr(C)] struct CPlain { color: [f64; 3], wear: f64, dirt: f64, rough: f64, scale: f64, seed: u32 }
#[repr(C)] struct CLooksHelp { of: *const c_void, skin: extern "C" fn(*const c_void, *mut CMem, *const CPlain, *mut c_void) -> bool }
#[allow(improper_ctypes, improper_ctypes_definitions)]
extern "C" {
    fn recipe_way_RTextMats() -> *const Way;
    fn recipe_way_RLayers() -> *const Way;
    fn looks_person(m: *mut CMem, r: *const CPerson, k: *const CSkin, h: *const CLooksHelp, out: *mut L<u8>) -> bool;
    fn looks_person_dense(mat: Text) -> f64;
}
extern "C" fn plain(_: *const c_void, m: *mut CMem, h: *const CPlain, out: *mut c_void) -> bool {
    let h = unsafe { &*h };
    let x = mats::made("skin", &mats::Look { color: Some(h.color), wear: h.wear, dirt: h.dirt, rough: Some(h.rough), seed: h.seed, scale: h.scale, ..Default::default() }).unwrap();
    unsafe { let c = of(&mut *m, recipe_way_RLayers(), &x.layers); std::ptr::copy_nonoverlapping(c.cast::<u8>(), out.cast::<u8>(), 24) };
    true
}
fn person(m: &mut CMem, r: &HumanRecipe) -> Option<CPerson> {
    use art::rig::human::{body, brute, cast, foot, hand, scan};
    let f = art::rig::human::face(r).ok()?;
    let bones = r.bones().ok()?;
    let b = Bones(&bones);
    let (p, s, d) = (hand::Frame::new(&b), foot::Frame::new(r, &b, body::scale(&b)), hand::digits(r, &b));
    Some(CPerson { masc: r.masc, weight: r.weight, age: r.age, old: r.old(), young: r.young(), brow_of: growth::brow_of(r), brow_full: growth::brow_full(r), eye_fold: r.face("eye_fold"), own: r.own(), brute: brute::of(&r.kind).is_some(), scanned: scan::scanned(r), caged: cast::caged(r),
        trunk: r.without.iter().all(|w| w != "trunk"), belly: r.fat.iter().any(|f| f.much > 0.6 && f.at == "belly"), face: of(m, unsafe { recipe_way_RHumanFace() }, &f), scale: body::scale(&b),
        hand: b.at("hand_l"), lowerarm: b.at("lowerarm_l"), upperarm: b.at("upperarm_l"), thigh: b.at("thigh_l"), calf: b.at("calf_l"), foot: b.at("foot_l"), ball: b.at("ball_l"), neck: b.at("neck_01"), pelvis: b.at("pelvis"), spine: b.at("spine_01"),
        finger: ["thumb", "index", "middle", "ring", "pinky"].map(|n| [1, 2, 3].map(|i| b.at(&format!("{n}_0{i}_l")))), digits: d.map(|d| CDigit { at: d.at, nail: d.nail, thick: d.thick }),
        wrist: p.wrist, side: p.side, along: p.long, up: p.up, k: p.k, ankle: s.ankle, foot_k: s.k, toes: s.toes })
}
fn some_looks(d: &mut Dice, i: usize) -> skin::Looks {
    let rgb = |d: &mut Dice| [d.unit() as f64, d.unit() as f64 * 0.8, d.unit() as f64 * 0.7];
    let much = |d: &mut Dice| d.pick(&[0., 0., 0.4, 1.]) * d.unit() as f64;
    let c = d.pick(&[[0.6, 0.36, 0.25], [0.09, 0.045, 0.03], [0.2, 0.3, 0.12]]);
    skin::Looks { skin: if i % 2 == 0 { c } else { rgb(d) }, eyes: rgb(d), hair: rgb(d), lips: (d.below(3) == 0).then(|| rgb(d)), brows: (d.below(3) == 0).then(|| rgb(d)), fine_brows: d.below(2) == 0, blush: d.unit() as f64, stubble: much(d), freckles: much(d), scalp: much(d), rough: d.unit() as f64, under: rgb(d), top: d.below(2) == 0, quilted: d.below(3) == 0, seed: d.pick(&[0, 1, 7, 70_000_000]) }
}

#[test]
fn a_persons_coats_are_the_same() {
    let d = &mut Dice(21);
    let way = unsafe { recipe_way_RTextMats() };
    let help = CLooksHelp { of: std::ptr::null(), skin: plain };
    let mut people = people();
    people.extend(["elf", "dwarf", "giant"].iter().filter_map(|k| HumanRecipe::of(k)));
    let (mut many, mut coats, mut caged, mut without) = (0, 0, 0, 0);
    for (i, h) in people.iter().enumerate() {
        let mut h = h.clone();
        if i % 7 == 3 { h.without = vec!["trunk".into()]; without += 1 }
        let mut m = CMem::new();
        let Some(r) = person(&mut m, &h) else { continue };
        caged += usize::from(r.caged);
        for j in 0..6 {
            let k = some_looks(d, j);
            let c = CSkin { skin: k.skin, eyes: k.eyes, hair: k.hair, lips: opt(k.lips), brows: opt(k.brows), fine: k.fine_brows, blush: k.blush, stubble: k.stubble, freckles: k.freckles, scalp: k.scalp, rough: k.rough, under: k.under, top: k.top, quilted: k.quilted, seed: k.seed };
            let rust = skin::body(&h, &k).unwrap();
            let mut out = L::default();
            assert!(unsafe { looks_person(&mut *m, &r, &c, &help, &mut out) });
            hold(&format!("{} {j}", h.kind), &both(way, &rust), &debug(&mut m, way, &out));
            coats += rust.iter().map(|x| x.1.layers.len()).sum::<usize>();
            many += 1;
        }
    }
    for (n, by) in skin::DENSE.iter().copied().chain([("Skin", 0.), ("", 0.)]) { assert_eq!(unsafe { looks_person_dense(super::said::t(n)) }, by) }
    println!("{many} bodies painted, {caged} heads from the cage, {without} without a trunk, {coats} coats");
    assert!(caged > 3 && caged < people.len());
}
