//! `c/human`'s cast, lump, unfold and snout beside `src/rig/human/{cast,lump,unfold,brute}.rs`: heads on their bodies, what is asked of them.

use super::both::*;
use super::heads::*;
use super::mesh::c::{List, Mem, V3f};
use super::rig::{fs, text, vs, Keep, Rng, Text};
use super::skins::{num, same_skin, Map3, Number, Rind};
use relay_art::rig::grow::{rows, Form};
use relay_art::rig::human::build::HumanRecipe;
use relay_art::rig::human::cast::{self, Cast, Near, Side, Top};
use relay_art::rig::human::chins::Heavy;
use relay_art::rig::human::field::{Field, Part, Piece, Shape, What};
use relay_art::rig::human::head::Face;
use relay_art::rig::human::{body, brute, lump, unfold};
use relay_mesh::math::{add, mul, V3};
use std::ffi::c_void;
use std::ptr::null;

type M = *mut Mem;
type R = *const CRecipe;
type Bs = List<super::rig::SkelBone>;
#[repr(C)] #[derive(Clone, Copy)] pub struct CLines { lids: [List<[f32; 2]>; 2], red: [List<[f32; 2]>; 2], line: List<[f32; 2]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFace { at: V3, cm: f32, eye: V3, ball: f32, lid: f32, open: V3, tilt: f32, mouth: [V3; 2], lips: [f32; 2], nose: V3, nose_wide: f32, cheek: V3, ear: V3, ear_size: f32, chin: V3, brow: List<V3>, hinge: V3, jaw: f32, iris: f32, lines: *const CLines }
#[repr(C)] #[derive(Clone, Copy)] pub struct CCast { pub at: List<V3>, pub up: List<V3>, is: List<f32>, lore: L, base: *const CBase, head: CHead, cm: f32, pub far: CMold, borne: List<u8> }
#[repr(C)] #[derive(Clone, Copy)] pub struct HeadTri { t: [u32; 3], wet: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Lids([List<V3>; 2]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CMove { pub name: Text, pub by: List<V3> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CNear { tree: super::mesh::c::Bvh, tris: List<[u32; 3]>, cast: *const CCast, moves: List<CMove> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CTop { skin: Rind, from: List<u32>, wet: List<u8> }
type C = *const CCast;
#[repr(C)] #[derive(Clone, Copy)] pub struct Own { is: Text, at: Text, much: f64 }
extern "C" {
    fn cast_blocked(m: M, l: L, h: R, threads: u32) -> CHead;
    pub fn cast_face(m: M, l: L, h: R, b: Bs, threads: u32) -> CFace;
    fn cast_parting(b: Bs, body: *const FleshField, cm: f32) -> f32;
    fn cast_new(m: M, l: L, h: R, b: Bs, body: *const FleshField, cut: Number, heavy: *const ChinHeavy, threads: u32) -> CCast;
    fn cast_sink(m: M, c: *mut CCast, f: *const FleshField, threads: u32);
    fn cast_tris(m: M, c: C, want: usize) -> List<HeadTri>;
    fn cast_lids(m: M, c: C) -> Lids;
    fn cast_corner(c: C) -> V3f;
    fn cast_feels(m: M, c: C, name: Text) -> List<V3>;
    fn cast_sided(name: Text, x: f32, cm: f32) -> f32;
    fn beside_new(m: M, c: C, names: List<Text>, threads: u32) -> CNear;
    fn beside_within(n: *const CNear, on: V3f, most: f32, out: *mut Carried) -> bool;
    fn beside_moved(n: *const CNear, name: Text, held: *const Carried, x: f32) -> V3f;
    fn crown_new(m: M, c: C, want: usize) -> CTop;
    fn crown_apart(m: M, t: *const CTop, cut: Number) -> f32;
    fn lump_out(m: M, f: *const FleshField, head: Number, cut: Number, cm: f32, size: Number, threads: u32) -> Rind;
    fn unfold_moves(at: List<V3>, tris: List<[u32; 3]>, on: *const u8, by: List<V3>);
    fn snout_plane(h: R, b: Bs, y: f32, out: *mut f32) -> bool;
    fn snout_tusk(m: M, h: R, c: C, cm: f32, out: *mut Rind) -> bool;
    fn snout_socket(m: M, h: R, c: C, cm: f32, out: *mut Rind) -> bool;
    fn snout_hide(kind: Text, n: *mut usize) -> *const Own;
    fn snout_colours(kind: Text, skin: *mut D3, eyes: *mut D3) -> bool;
}
fn two(a: &[[f32; 2]]) -> Vec<u32> { fs(a.as_flattened()) }
pub fn same_face(what: &str, a: &Face, c: &CFace) {
    let x = [a.at, a.eye, a.open, a.mouth[0], a.mouth[1], a.nose, a.cheek, a.ear, a.chin, a.hinge];
    let y = [c.at, c.eye, c.open, c.mouth[0], c.mouth[1], c.nose, c.cheek, c.ear, c.chin, c.hinge];
    for i in 0..x.len() { assert!(vs(&x[i..=i]) == vs(&y[i..=i]), "{what}: place {i} of the face: {:?} {:?}", x[i], y[i]) }
    let x = [a.cm, a.ball, a.lid, a.tilt, a.lips[0], a.lips[1], a.nose_wide, a.ear_size, a.jaw, a.iris];
    let y = [c.cm, c.ball, c.lid, c.tilt, c.lips[0], c.lips[1], c.nose_wide, c.ear_size, c.jaw, c.iris];
    assert_eq!(fs(&x), fs(&y), "{what}: {x:?} {y:?}");
    same_v(&format!("{what}: brow"), &a.brow, c.brow.get());
    assert_eq!(a.lines.is_some(), !c.lines.is_null());
    if let Some(l) = &a.lines { let k = unsafe { &*c.lines }; for i in 0..2 { assert!(two(&l.lids[i]) == two(k.lids[i].get()) && two(&l.red[i]) == two(k.red[i].get()), "{what}: lines") } assert!(two(&l.line) == two(k.line.get()), "{what}: line") }
}
pub fn same_cast(what: &str, a: &Cast, c: &CCast) -> usize {
    same_v(&format!("{what}: at"), &a.at, c.at.get());
    same_v(&format!("{what}: up"), &a.up, c.up.get());
    assert!(fs(a.is.as_flattened()) == fs(c.is.get()), "{what}: is");
    same_head(what, &a.head, &c.head);
    assert!(a.far.n == c.far.n && fs(&[a.far.cell]) == fs(&[c.far.cell]) && vs(&[a.far.lo]) == vs(&[c.far.lo]), "{what}: far's box");
    assert!(fs(&a.far.far) == fs(c.far.far.get()), "{what}: far");
    assert!(a.borne.iter().map(|x| u8::from(*x)).eq(c.borne.get().iter().copied()), "{what}: borne");
    a.at.len() * 10 + a.far.far.len()
}
const SHAPES: [&str; 13] = ["blink_l", "blink_r", "squint_l", "jaw_open", "smile_l", "smile_r", "frown_r", "pucker", "brow_up_l", "brow_down", "sneer_r", "wink", "smile"];
pub fn on_bodies(r: &mut Rng, times: usize) -> usize {
    let t0 = std::time::Instant::now();
    let mut base = Mem::new();
    let l = unsafe { skull_lore(&mut *base, 6) };
    let mut n = 0;
    for i in 0..times {
        let (mut mem, mut k) = (Mem::new(), Keep::default());
        let m: M = &mut *mem;
        let mut h: HumanRecipe = anybody(r, i);
        h.without.clear();
        if h.kind == "toon" { continue }
        if i > 20 && i % 5 == 0 { h.kind = ["ogre", "orc", "troll", "goblin"][r.below(4)].into() }
        let what = format!("{i}: {}", h.kind);
        let ch: R = { let c = recipe(&mut k, &h); k.one(c) };
        let bones = h.bones().unwrap();
        let b = body::Bones(&bones);
        let cb = c_bones(&mut k, m, unsafe { &*ch }).unwrap();
        let threads = [1, 6][i % 2];
        same_head(&format!("{what}: blocked"), &cast::blocked(&h), &unsafe { cast_blocked(m, l, ch, threads) });
        same_face(&what, &cast::face(&h, &b), &unsafe { cast_face(m, l, ch, cb, threads) });
        let pieces = body::pieces(&h, &b);
        let cp = unsafe { body_pieces(m, ch, cb, 6) };
        let (f, cf) = (Field::new(pieces.clone()), unsafe { flesh_field(m, cp, 6) });
        let cm = cast::place(&h, &b).1;
        assert_eq!(cast::parting(&b, &f, cm).to_bits(), unsafe { cast_parting(cb, &cf, cm) }.to_bits(), "{what}: parting");
        // The planes `make` has.
        let (s, neck_y, neck, skull) = (body::scale(&b), b.at("neck_02")[1], b.at("neck_01"), b.at("head"));
        let plane = brute::plane(&h, &b, neck_y);
        let mut o = [0f32; 2];
        assert_eq!(plane.is_some(), unsafe { snout_plane(ch, cb, neck_y, o.as_mut_ptr()) });
        if let Some(p) = plane { assert_eq!(fs(&p), fs(&o)) }
        let low = plane.is_none() && r.f() < 0.4;
        let z = plane.map_or(neck[2] + (skull[2] - neck[2]) * if low { 0.42 } else { cast::parting(&b, &f, cm) }, |p| p[1]);
        let lean = plane.map_or(0.2, |p| p[0]);
        let at_neck = move |p: V3| p[2] - z - if low { 1.1 * (p[0].abs() - 0.05 * s).max(0.) } else { lean * (p[1] - neck_y) + if plane.is_some() { 1.1 * (p[0].abs() - 0.15 * s).max(0.) } else { 0. } };
        let cut: cast::Cut = &at_neck;
        let (x, y) = if low { let ((c, a), (e, d)) = (fat(r, "chins"), fat(r, "neck")); (Heavy { chins: c, neck: e, jowls: None, brow: None, short: false }, ChinHeavy { chins: a, neck: d, ..Default::default() }) } else { Default::default() };
        let mut a = cast::cast(&h, &b, &f, cut, &x);
        let mut c = unsafe { cast_new(m, l, ch, cb, &cf, num(&cut), &y, threads) };
        n += same_cast(&what, &a, &c);
        for (p, q) in [(brute::tusk(&h, &a, cm), snout_tusk as unsafe extern "C" fn(M, R, C, f32, *mut Rind) -> bool), (brute::socket(&h, &a, cm), snout_socket)] {
            let mut o = super::rig::none::<u8>();
            let _ = &mut o;
            let mut s: Rind = unsafe { std::mem::zeroed() };
            let is = unsafe { q(m, ch, &c, cm, &mut s) };
            assert_eq!(is, p.is_some());
            if let Some(p) = p { same_skin(&format!("{what}: tusk"), &p, &s) }
        }
        // Horns on it, and something taken out.
        let mut own: Vec<(Shape, What)> = Vec::new();
        for j in 0..r.below(5) {
            let at = add(a.at[r.below(a.at.len())], mul(r.v(), 0.6 * cm));
            let v = r.v();
            let form = if r.f() < 0.5 { Form::Bar { a: at, b: add(at, mul(v, 9. * cm)), ra: (0.5 + r.f()) * cm, rb: 0.2 * cm } } else { Form::Egg { at, r: [(0.5 + r.f()) * cm, (0.5 + 2. * r.f()) * cm, cm], turn: rows([40. * r.f() as f64, 0., 10.]) } };
            own.push((Shape::Lump(form), if j % 3 == 1 { What::Take(0.3 * cm) } else { What::Join((0.1 + r.f()) * cm) }));
        }
        let (mut ps, mut cs) = (pieces, cp.get().to_vec());
        ps.push(Piece::new(a.shape(), What::Join(0.001 * s), Part::Head));
        let what_c = |w: &What| { let (is, by) = match w { What::Take(k) => (1, *k), What::Join(k) => (0, *k), _ => panic!() }; CWhat { is, by, press: null(), of: null(), flipped: false } };
        let bare = form(&Form::Bar { a: [0.; 3], b: [0.; 3], ra: 0., rb: 0. });
        let mut of = [null(); 6];
        of[1] = (&raw const c.far).cast::<c_void>();
        cs.push(unsafe { flesh_new(CShape { is: 2, form: bare, of }, what_c(&What::Join(0.001 * s)), part(Part::Head)) });
        for (p, w) in own { let Shape::Lump(x) = &p else { panic!() }; cs.push(unsafe { flesh_new(CShape { is: 0, form: form(x), of: [null(); 6] }, what_c(&w), part(Part::Own(8))) }); ps.push(Piece::new(p, w, Part::Own(8))) }
        let full = Field::new(ps);
        let cs = k.list(cs);
        let cfull = unsafe { flesh_field(m, cs, 6) };
        a.sink(&full);
        unsafe { cast_sink(m, &mut c, &cfull, threads) };
        n += same_cast(&format!("{what}: sunk"), &a, &c);
        let (head, size): (cast::Cut, cast::Cut) = (&|p| a.off(p), &|p| (0.4 + p[2].abs()) * cm);
        let (x, y) = (lump::out(&full, head, cut, cm, size), unsafe { lump_out(m, &cfull, num(&head), num(&cut), cm, num(&size), threads) });
        same_skin(&format!("{what}: lumps out"), &x, &y);
        n += x.at.len() * 3;
        for (a, c) in a.lids().iter().zip(unsafe { cast_lids(m, &c) }.0) { same_v("lids", a, c.get()) }
        same_v("corner", &[a.corner()], &[unsafe { cast_corner(&c) }.0]);
        let names: Vec<String> = SHAPES.iter().map(|x| x.to_string()).collect();
        let (x, y) = (Near::new(&a, &names), unsafe { beside_new(m, &c, k.texts(&names), threads) });
        for q in &names {
            let t = k.text(q);
            same_v(q, &a.feels(cast::whole(q)), unsafe { cast_feels(m, &c, k.text(cast::whole(q))) }.get());
            for _ in 0..20 {
                let p = add(a.at[r.below(a.at.len())], mul(r.v(), 6. * cm));
                let most = [4., 100.][r.below(2)] * cm;
                let mut o: Carried = unsafe { std::mem::zeroed() };
                let (u, v) = (x.within(p, most), unsafe { beside_within(&y, V3f(p), most, &mut o) });
                assert_eq!(u.is_some(), v);
                if let Some(u) = u { assert!(u.0 == o.v && vs(&[u.1]) == vs(&[o.by]), "{what}: near") }
                assert_eq!(vs(&[x.moved(q, &u, p[0])]), vs(&[unsafe { beside_moved(&y, t, if v { &o } else { null() }, p[0]) }.0]), "{what}: moved {q}");
                assert_eq!(cast::sided(q, p[0], cm).to_bits(), unsafe { cast_sided(t, p[0], cm) }.to_bits());
            }
        }
        for want in [200 + r.below(1500), 1000 + r.below(4000), 3000 + r.below(30_000)] {
            let (x, y) = (a.tris(want), unsafe { cast_tris(m, &c, want) });
            let z: Vec<_> = y.get().iter().map(|t| (t.t, t.wet)).collect();
            assert!(x == z, "{what}: {want} triangles, {} and {}, first at {:?}", x.len(), z.len(), x.iter().zip(&z).position(|(a, b)| a != b));
            let (x, y) = (Top::of(&a, want), unsafe { crown_new(m, &c, want) });
            same_skin(&what, &x.skin, &y.skin);
            assert!(x.from == y.from.get());
            assert_eq!(x.apart(cut).to_bits(), unsafe { crown_apart(m, &y, num(&cut)) }.to_bits(), "{what}: apart");
            n += z.len() * 3;
        }
        // A jaw that turns skin over, more or less of it.
        let t: Vec<[u32; 3]> = a.tris(4000).iter().map(|t| t.0).collect();
        let on: Vec<bool> = t.iter().map(|t| t[0] % 97 != 0).collect();
        let much = 0.5 + 2. * r.f();
        let mut by: Vec<V3> = a.feels("jaw_open").iter().map(|v| mul(*v, much)).collect();
        let cby = k.list(by.clone());
        unfold::unfold(&a.at, &t, |t| on[t], &mut by);
        unsafe { unfold_moves(k.list(a.at.clone()), k.list(t), k.list(on.iter().map(|x| u8::from(*x)).collect()).p, cby) };
        same_v(&format!("{what}: unfolded"), &by, cby.get());
        n += by.len();
        println!("{i} {} {n} {:?}", h.kind, t0.elapsed());
        let _: Option<(Map3, Side)> = None;
    }
    let mut k = Keep::default();
    for kind in ["ogre", "troll", "orc", "goblin", "man"] {
        let (mut many, a) = (0, brute::hide(kind));
        let c = unsafe { snout_hide(k.text(kind), &mut many) };
        assert_eq!(a.len(), many);
        for (i, a) in a.iter().enumerate() { let c = unsafe { &*c.add(i) }; assert_eq!((a.0, a.1, a.2), (&text(c.is)[..], &text(c.at)[..], c.much)) }
        let (mut s, mut e) = (D3([0.; 3]), D3([0.; 3]));
        assert_eq!(brute::colours(kind), unsafe { snout_colours(k.text(kind), &mut s, &mut e) }.then_some((s.0, e.0)));
    }
    n
}
