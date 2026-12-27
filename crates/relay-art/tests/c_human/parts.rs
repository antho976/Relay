//! `c/human`'s fat, hang, uneven and mien beside `src/rig/human/{fat,hang,uneven,head}.rs`: flesh laid on, what holds each point, the two sides
//! of a face, a stylised head and what is not skin of any.

use super::both::*;
use super::casts::*;
use super::heads::*;
use super::mesh::c::{List, Mem, V3f};
use super::rig::{vs, Keep, Rng, Share, Text};
use super::skins::{num, rind_copy, same_skin, Rind};
use relay_art::rig::human::body::{self, Make};
use relay_art::rig::human::build::HumanRecipe;
use relay_art::rig::human::fat::{self, Fat, Lobe, PLACES};
use relay_art::rig::human::field::{Field, Part, Piece};
use relay_art::rig::human::skin::{Room, Skin};
use relay_art::rig::human::{cast, hang, head, uneven};
use relay_mesh::math::{add, mul, V3};
use std::ptr::null;

type M = *mut Mem;
type R = *const CRecipe;
type Bs = List<super::rig::SkelBone>;
type F = *const CFace;
type FF = *const FleshField;
#[repr(C)] #[derive(Clone, Copy)] pub struct CMake { m: M, threads: u32, pieces: List<Flesh>, part: CPart, joins: bool }
#[repr(C)] #[derive(Clone, Copy, Debug)] pub struct Mark { lip: i8, has_lid: bool, has_inside: bool, lid: V3, inside: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Cut { at: List<Mark>, wet: List<u8> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Hairs { brow: Rind, lash: Rind, with: List<V3> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Teeth([Rind; 3]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CUneven { pull: [[V3; 3]; 15], lids: [f32; 2], at: V3, cm: f32, eye: V3, ball: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Round { at: V3, r: f32, wide: f32 }
extern "C" {
    static hang_HAND: [Text; 6];
    fn fat_lay(m: M, h: R, b: Bs, f: F, p: List<Flesh>, threads: u32) -> List<Flesh>;
    fn cast_heavy(h: R) -> ChinHeavy;
    fn uneven_new(h: R, f: F, out: *mut CUneven) -> bool;
    fn uneven_on(u: *const CUneven, p: V3f) -> V3f;
    fn uneven_up(u: *const CUneven, p: V3f, n: V3f) -> V3f;
    fn hang_new(m: M, f: FF, h: R, b: Bs, names: List<Text>, points: List<V3>, threads: u32) -> List<List<Share>>;
    fn hang_even(m: M, h: List<List<Share>>, t: List<[u32; 3]>, names: List<Text>, bones: *const Text, many: usize, rounds: i32, threads: u32);
    fn hang_run_over(m: M, h: List<List<Share>>, at: List<V3>, t: List<[u32; 3]>, round: *const Round, n: usize, threads: u32);
    fn mien_pieces(b: *mut CMake, h: R, bones: Bs) -> CFace;
    fn mien_open(m: M, s: *mut Rind, f: F, threads: u32) -> Cut;
    fn mien_eye(m: M, f: F, fine: f32) -> Rind;
    fn mien_ball(m: M, at: V3f, big: f32) -> Rind;
    fn mien_brow_and_lash(m: M, f: F, field: FF, masc: f32, rim: List<V3>) -> Hairs;
    fn mien_teeth(m: M, f: F, fine: f32, maw: bool) -> Teeth;
    fn mien_gum(m: M, f: F, fine: f32, low: bool) -> Rind;
    fn mien_moved(f: F, name: Text, p: V3f, mark: *const Mark) -> V3f;
}
pub fn w_bits(w: &[Vec<(u16, f32)>]) -> Vec<Vec<(u16, u32)>> { w.iter().map(|w| w.iter().map(|(a, x)| (*a, x.to_bits())).collect()).collect() }
pub fn c_w(w: &List<List<Share>>) -> Vec<Vec<(u16, u32)>> { w.get().iter().map(|w| w.get().iter().map(|s| (s.bone, s.by.to_bits())).collect()).collect() }
pub fn same_hang(what: &str, a: &[Vec<(u16, f32)>], c: &List<List<Share>>) {
    let (x, y) = (w_bits(a), c_w(c));
    if x != y { let i = x.iter().zip(&y).position(|(a, b)| a != b); panic!("{what}: {} and {}, first {i:?}: {:?} {:?}", x.len(), y.len(), i.map(|i| &a[i]), i.map(|i| c.get()[i].get().iter().map(|s| (s.bone, s.by)).collect::<Vec<_>>())) }
}
/// Flesh said by a recipe: any place, more than once, all, and lobes of its own.
pub fn some_fat(r: &mut Rng, h: &mut HumanRecipe) {
    if r.f() < 0.4 { h.weight = 1. + r.f() as f64 }
    h.fat = (0..r.below(5)).map(|_| {
        let at = match r.below(12) { 0 => "all", 1 => "", _ => PLACES[r.below(18)] };
        let (v, w) = (r.v(), r.v());
        let lobe = at.is_empty().then(|| Lobe { from: [v[0] as f64 * 0.1, v[1] as f64 * 0.05, h.height * (0.6 + 0.1 * v[2] as f64), w[0] as f64, w[1] as f64, w[2] as f64], wide: 0.05 + 0.1 * r.f() as f64, drop: 0.1 * r.f() as f64, both: r.f() < 0.5 });
        Fat { at: at.into(), much: r.f() as f64 * 1.3, sag: r.f() as f64, folds: if r.f() < 0.5 { None } else { Some(r.below(6) as u32) }, lobe, span: Default::default() }
    }).collect();
}
pub fn laid(r: &mut Rng, times: usize) -> usize {
    let (mut base, mut n) = (Mem::new(), 0);
    let l = unsafe { skull_lore(&mut *base, 6) };
    let t0 = std::time::Instant::now();
    for i in 0..times {
        let (mut mem, mut k) = (Mem::new(), Keep::default());
        let m: M = &mut *mem;
        let mut h: HumanRecipe = anybody(r, i);
        h.without.clear();
        if i % 3 == 1 { h.kind = "toon".into() }
        if i % 5 == 4 { h.kind = ["ogre", "orc", "troll"][r.below(3)].into() }
        if i % 4 > 0 { some_fat(r, &mut h) }
        let what = format!("{i}: {}", h.kind);
        let ch: R = { let c = recipe(&mut k, &h); k.one(c) };
        let bones = h.bones().unwrap();
        let (b, cb) = (body::Bones(&bones), c_bones(&mut k, m, unsafe { &*ch }).unwrap());
        let threads = [1, 6][i % 2];
        let mut make = Make { pieces: body::pieces(&h, &b), part: Part::Head };
        let mut cmake = CMake { m, threads: 6, pieces: unsafe { body_pieces(m, ch, cb, 6) }, part: part(Part::Head), joins: false };
        let below = make.pieces.len();
        let caged = cast::caged(&h);
        let (face, cf) = if caged { (cast::face(&h, &b), unsafe { cast_face(m, l, ch, cb, 6) }) } else { (head::pieces(&h, &b, &mut make), unsafe { mien_pieces(&mut cmake, ch, cb) }) };
        same_face(&what, &face, &cf);
        same_pieces(&format!("{what}: with its head"), &make.pieces, cmake.pieces.get());
        n += make.pieces.len();
        let (x, y) = (fat::lay(&h, &b, &face, make.pieces.clone()), unsafe { fat_lay(m, ch, cb, &cf, cmake.pieces, threads) });
        same_pieces(&format!("{what}: with its fat, {:?}", h.fat), &x, y.get());
        let (f, z) = (Field::new(x), unsafe { flesh_field(m, y, 6) });
        n += same_field(&format!("{what}: fat"), &f, &z, r, 6000);
        let (x, y) = (fat::heavy(&h), unsafe { cast_heavy(ch) });
        for (a, c) in [(&x.chins, &y.chins), (&x.neck, &y.neck), (&x.jowls, &y.jowls), (&x.brow, &y.brow)] { assert_eq!(a.as_ref().map(|a| ((a.much as f32).to_bits(), (a.sag as f32).to_bits(), a.folds.unwrap_or(2))), c.has.then_some((c.much.to_bits(), c.sag.to_bits(), c.folds)), "{what}") }
        assert_eq!(x.short, y.brief);
        // ---- what holds it: its skin, and places about it
        let names: Vec<String> = bones.iter().map(|b| b.0.clone()).collect();
        let cn = k.texts(&names);
        let (lo, hi) = f.bounds();
        let cell = 0.012 * body::scale(&b);
        let mut s = Skin::of(&f, &Room { at: lo, axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], size: std::array::from_fn(|k| hi[k] - lo[k]), cell });
        let near = r.f() < 0.5;
        if near { for p in &mut s.at { let v = r.v(); *p = add(*p, mul(v, 0.02)) } }
        let (at, tris) = (k.list(s.at.clone()), k.list(s.tris.clone()));
        let mut x = hang::hang(&f, &h, &b, &names, &s.at);
        let y = unsafe { hang_new(m, &z, ch, cb, cn, at, threads) };
        same_hang(&format!("{what}: held"), &x, &y);
        hang::even(&mut x, &s.tris, &names, &hang::HAND, 4);
        unsafe { hang_even(m, y, tris, cn, hang_HAND.as_ptr(), 6, 4, threads) };
        same_hang(&format!("{what}: a hand's evened"), &x, &y);
        let round: Vec<_> = [("upperarm_l", 0.14, 0.034), ("thigh_l", 0.16, 0.028)].map(|(a, r, w)| (b.at(a), r, w)).to_vec();
        hang::run_over(&mut x, &s.at, &s.tris, &round);
        unsafe { hang_run_over(m, y, at, tris, round.iter().map(|x| Round { at: x.0, r: x.1, wide: x.2 }).collect::<Vec<_>>().as_ptr(), 2, threads) };
        same_hang(&format!("{what}: run over"), &x, &y);
        n += x.len() * 12;
        // ---- the two sides of a face
        let mut u: CUneven = unsafe { std::mem::zeroed() };
        let a = uneven::Uneven::of(&h, &face);
        assert_eq!(a.is_some(), unsafe { uneven_new(ch, &cf, &mut u) });
        if let Some(a) = a { for _ in 0..3000 {
            let p = add(face.at, mul(r.v(), 14. * face.cm));
            let v = relay_mesh::math::unit(r.v());
            assert_eq!(vs(&[a.on(p)]), vs(&[unsafe { uneven_on(&u, V3f(p)) }.0]), "{what}: uneven");
            assert_eq!(vs(&[a.up(p, v)]), vs(&[unsafe { uneven_up(&u, V3f(p), V3f(v)) }.0]), "{what}: uneven, up");
        } }
        // ---- what is not skin
        for fine in [0., 0.3, 0.5, 0.77, 1.] {
            same_skin(&format!("{what}: eye"), &head::eye(&face, fine), &unsafe { mien_eye(m, &cf, fine) });
            for maw in [false, true] {
                let (a, c) = (head::teeth(&face, fine, maw), unsafe { mien_teeth(m, &cf, fine, maw) });
                for (a, c) in [&a.0, &a.1, &a.2].into_iter().zip(&c.0) { same_skin(&format!("{what}: teeth {maw}"), a, c) }
            }
            let g = head::gums(&face, fine);
            same_skin("gums", &g.0, &unsafe { mien_gum(m, &cf, fine, false) });
            same_skin("gums", &g.1, &unsafe { mien_gum(m, &cf, fine, true) });
        }
        same_skin("ball", &head::ball(face.eye, face.ball), &unsafe { mien_ball(m, V3f(face.eye), face.ball) });
        let mut marks: Vec<(V3, Mark)> = (0..4000).map(|i| (add(face.at, mul(r.v(), 16. * face.cm)), Mark { lip: (i % 3) as i8 - 1, has_lid: false, has_inside: i % 7 == 0, lid: [0.; 3], inside: if i % 7 == 0 { r.f() } else { 0. } })).collect();
        for i in 0..1500 { let p = add(face.eye, mul(r.v(), 1.4 * face.lid)); let v = r.v(); marks.push((add(p, mul(v, 0.3 * face.cm)), Mark { lip: 0, has_lid: i % 2 == 0, has_inside: false, lid: if i % 2 == 0 { p } else { [0.; 3] }, inside: 0. })) }
        if !caged {
            // Its half skin, fine enough to be cut open.
            let cell = 0.32 * face.cm;
            let (lo, hi) = f.round(|p| p == Part::Head);
            let room = Room { at: [-2. * cell, lo[1] - 3. * cell, lo[2] + 6. * face.cm], axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], size: [hi[0] + 4. * cell, hi[1] - lo[1] + 6. * cell, hi[2] - lo[2] - 6. * face.cm + 3. * cell], cell };
            let mut s = Skin::of(&f, &room);
            s.keep(&|p| p[0], cell * 0.3);
            relay_art::rig::human::largest(&mut s, face.nose);
            let (at, tris) = (k.list(s.at.clone()), k.list(s.tris.clone()));
            // Lists of its own, which may grow.
            let mut c = unsafe { rind_copy(m, &Rind { at, tris }) };
            let a = head::open(&mut s, &face);
            let o = unsafe { mien_open(m, &mut c, &cf, threads) };
            same_skin(&format!("{what}: cut open"), &s, &c);
            assert!(a.wet.iter().map(|x| u8::from(*x)).eq(o.wet.get().iter().copied()), "{what}: wet");
            assert_eq!(a.lip.len(), o.at.n);
            for (v, q) in o.at.get().iter().enumerate() {
                assert!(a.lip[v] == q.lip && a.lid[v].map(|p| p.map(f32::to_bits)) == q.has_lid.then(|| q.lid.map(f32::to_bits)) && a.inside[v].map(f32::to_bits) == q.has_inside.then(|| q.inside.to_bits()), "{what}: mark {v} {q:?} {:?} {:?} {:?}", a.lip[v], a.lid[v], a.inside[v]);
                marks.push((s.at[v], *q));
            }
            let rim: Vec<V3> = a.lid.iter().flatten().copied().collect();
            for rim in [rim, Vec::new()] {
                let (a, c) = (head::brow_and_lash(&face, &f, h.masc as f32, &rim), unsafe { mien_brow_and_lash(m, &cf, &z, h.masc as f32, k.list(rim.clone())) });
                same_skin(&format!("{what}: brow"), &a.0, &c.brow);
                same_skin(&format!("{what}: lashes"), &a.1, &c.lash);
                same_v("with", &a.2, c.with.get());
            }
            n += s.at.len() * 5;
        }
        for name in head::SHAPES.iter().chain(&["nothing", "sneer_l", "brow_down_r"]) {
            let t = k.text(name);
            for (p, q) in &marks {
                let a = head::moved(&face, name, *p, q.lip, q.has_inside.then_some(q.inside), q.has_lid.then_some(q.lid));
                let c = unsafe { mien_moved(&cf, t, V3f(*p), q) }.0;
                assert_eq!(vs(&[a]), vs(&[c]), "{what}: {name} {p:?} {q:?}: {a:?} {c:?}");
            }
            n += marks.len();
        }
        println!("{i} {} {n} {:?}", h.kind, t0.elapsed());
        let _: Option<(Piece, usize)> = { let _ = (below, null::<u8>(), num as fn(_) -> _); None };
    }
    n
}
