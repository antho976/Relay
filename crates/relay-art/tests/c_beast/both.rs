//! What a beast is in C, and each part of it given to both.

use super::mesh::c::{List, Mem, V3f};
use super::rig::{text, Keep, Rng, Share, SkelBone, Text};
use relay_art::rig::beast::build::{BeastRecipe, Plan, BODY};
use relay_art::rig::beast::kinds::{Foot, Skull, Stands, KINDS};
use relay_art::rig::beast::{body, head::{self, Head}, tufts, wing::Wing};
use relay_art::rig::human::{Human, More};
use relay_mesh::math::{add, mul, V3};
use std::ffi::c_void;
use std::ptr::null;

pub type M = *mut Mem;
#[repr(C)] #[derive(Clone, Copy)] pub struct RText { p: *const u8, n: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct CRecipe { kind: RText, sliders: [f64; 14], tris: u32, seed: u32, shapes: List<RText>, strands: bool, solid: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFoot { is: u32, wide: f32, toe: f32, claw: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Table<T> { p: *const T, n: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSkull {
    long: f32, down: f32, rings: Table<[f32; 5]>, eye: V3, ball: f32, looks: V3, lids: V3, ear: V3, ear_size: [f32; 2], ear_way: V3, ear_shape: Table<[f32; 2]>, nose: [f32; 4], nostril: [f32; 4],
    lips: Table<[f32; 2]>, hinge: [f32; 2], lumps: Table<[f32; 7]>, fang: f32, whisk: f32, coat: Table<[f32; 5]>,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct Back { name: Text, at: [f32; 2] }
#[repr(C)] #[derive(Clone, Copy)] pub struct Strap { line: List<[f32; 2]>, wide: f32, high: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Coat { at: V3, r: f32, thick: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CPlan {
    kind: *const c_void, foot: CFoot, back: List<Back>, fore: [V3; 6], hind: [V3; 5], tail: List<V3>, trunk: List<[f32; 6]>, neck: List<[f32; 4]>, fore_r: List<[f32; 5]>, hind_r: List<[f32; 5]>,
    straps: List<Strap>, coat: List<Coat>, strands: bool, has_wing: bool, wing: [f32; 28], mane: f32, bushy: f32, brush: List<V3>, horns: f32, skull: CSkull, last: [f32; 9],
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CHead { of: CSkull, at: V3, ahead: V3, up: V3, long: f32, ears: f32, young: f32, muscle: f32, muzzle: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct F<const N: usize>(pub [f32; N]);
#[repr(C)] #[derive(Clone, Copy)] pub struct OverLine { at: V3, over: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMore { is_bar: bool, bar: [V3; 2], at: V3, r: V3, turn: [V3; 3], bone: Text, melt: f32, mat: Text, hollow: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMove { name: Text, by: List<V3> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CGroup { at: List<V3>, tris: List<[u32; 3]>, mats: List<Text>, hang: List<List<Share>>, moves: List<CMove>, up: List<V3>, still: List<[f32; 6]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHuman { parts: List<CGroup>, names: List<Text> }
type H = *const CHead;
type P = *const CPlan;
extern "C" {
    fn beast_of(kind: Text, out: *mut CRecipe) -> bool;
    fn beast_has_mane(r: *const CRecipe) -> bool;
    fn beast_furred(r: *const CRecipe) -> bool;
    fn beast_winged(r: *const CRecipe) -> bool;
    fn beast_bones(m: M, r: *const CRecipe, out: *mut List<SkelBone>, why: *mut Text) -> bool;
    fn beast_plan(m: M, r: *const CRecipe, out: *mut CPlan, why: *mut Text) -> bool;
    fn beast_coat_at(p: P, at: V3f, q: V3f) -> f32;
    fn beast_parted(p: P, at: V3f) -> f32;
    fn beast_ruff(p: P, q: V3f) -> f32;
    fn beast_stuffed(p: P, at: V3f, q: V3f) -> f32;
    fn beast_head(p: P) -> CHead;
    fn beast_head_p(h: H, x: f32, t: f32, u: f32) -> V3f;
    fn beast_head_way(h: H, x: f32, t: f32, u: f32) -> V3f;
    fn beast_of_place(h: H, p: V3f) -> V3f;
    fn beast_side(h: H, t: f32, u: f32) -> f32;
    fn beast_eye(h: H) -> V3f;
    fn beast_ball(h: H) -> f32;
    fn beast_eye_axes(h: H) -> F<9>;
    fn beast_at_eye(h: H, p: V3f) -> V3f;
    fn beast_in_eye(h: H, p: V3f) -> f32;
    fn beast_lips_at(h: H, t: f32) -> f32;
    fn beast_outline(h: H, t: f32) -> F<3>;
    fn beast_ear_axes(h: H) -> F<9>;
    fn beast_in_ear(h: H, p: V3f) -> f32;
    fn beast_ear_deep(h: H, p: V3f) -> f32;
    fn beast_ear_tuft(h: H, p: V3f) -> f32;
    fn beast_ear_rim(h: H, p: V3f) -> F<4>;
    fn beast_up_ear(h: H, p: V3f) -> f32;
    fn beast_of_jaw(h: H, p: V3f) -> f32;
    fn beast_moved(h: H, name: Text, p: V3f, lid: *const V3, jaw: f32, ear: f32) -> V3f;
    fn trunk_top(m: M, p: P) -> List<OverLine>;
    fn tufts_crest(m: M, p: P, h: H) -> List<OverLine>;
    fn beast_make(m: M, r: *const CRecipe, more: List<CMore>, threads: u32, out: *mut CHuman, why: *mut Text) -> bool;
    static beast_SHAPES: [Text; 7];
}
pub fn rtext(s: &str) -> RText { RText { p: s.as_ptr(), n: s.len() } }
pub fn recipe(k: &mut Keep, r: &BeastRecipe) -> CRecipe {
    let shapes = r.shapes.iter().map(|s| rtext(s)).collect();
    CRecipe { kind: rtext(&r.kind), sliders: [r.height, r.bulk, r.muscle, r.age, r.legs, r.neck, r.head, r.muzzle, r.ears, r.tail, r.claws, r.fur, r.horns, r.wings], tris: r.tris, seed: r.seed, shapes: k.list(shapes), strands: r.strands, solid: r.solid }
}
pub fn known(kind: &str) -> bool { let mut k = Keep::default(); let t = k.text(kind); unsafe { beast_of(t, &mut std::mem::zeroed()) } }

/// Beasts of every kind: as it is, then with its sliders anywhere they may be, a few of them far off or all.
pub fn beasts(d: &mut Rng, each: usize) -> Vec<BeastRecipe> {
    let only = std::env::var("BEAST").unwrap_or_default();
    KINDS.iter().filter(|k| k.name.contains(&only)).flat_map(|k| (0..each).map(|i| {
        let mut r = BeastRecipe::of(k.name).unwrap();
        r.tris = 36_000;
        if i == 0 { r.shapes = head::SHAPES.map(String::from).to_vec(); return r }
        r.seed = d.below(1000) as u32;
        r.tris = [1200, 3000, 9000, 24_000, 60_000][d.below(5)];
        r.strands = d.f() < 0.35;
        r.height *= 0.2 + 2. * d.f() as f64;
        if i % 4 == 3 { r.shapes = ["jaw_open", "snarl", "blink_l", "nothing"].map(String::from).to_vec() }
        let far = if i % 3 == 0 { 1. } else { 0.35 };
        for (n, lo, hi) in BODY {
            if d.f() > 0.6 { continue }
            let v = match n { "bulk" => &mut r.bulk, "muscle" => &mut r.muscle, "age" => &mut r.age, "legs" => &mut r.legs, "neck" => &mut r.neck, "head" => &mut r.head, "muzzle" => &mut r.muzzle, "ears" => &mut r.ears, "tail" => &mut r.tail, "claws" => &mut r.claws, "fur" => &mut r.fur, "horns" => &mut r.horns, "wings" => &mut r.wings, _ => panic!("{n}") };
            let to = match d.below(6) { 0 => lo, 1 => hi, _ => lo + (hi - lo) * d.f() as f64 };
            *v += (to - *v) * far;
        }
        // None at all, not nearly none.
        if d.f() < 0.15 { r.fur = 0. }
        if d.f() < 0.15 { r.horns = 0. }
        if d.f() < 0.15 { r.wings = 0. }
        r
    }).collect::<Vec<_>>()).collect()
}
pub fn said(r: &BeastRecipe) -> String { serde_json::to_string(r).unwrap() }

/// Numbers as they lie in memory, so that two of them can be held against each other.
#[derive(Default)] pub struct Bits(pub Vec<u32>);
impl Bits {
    pub fn f(&mut self, v: &[f32]) -> &mut Bits { self.0.extend(v.iter().map(|x| if x.is_nan() { 0x7fc0_0000 } else { x.to_bits() })); self }
    pub fn u(&mut self, v: usize) -> &mut Bits { self.0.push(v as u32); self }
    pub fn v(&mut self, v: &[V3]) -> &mut Bits { self.u(v.len()); for p in v { self.f(p); } self }
    pub fn t(&mut self, s: &str) -> &mut Bits { self.u(s.len()); self.0.extend(s.bytes().map(u32::from)); self }
    fn rows<const N: usize>(&mut self, v: &[[f32; N]]) -> &mut Bits { self.u(v.len()); for p in v { self.f(p); } self }
}
fn table<T>(t: &Table<T>) -> &[T] { if t.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(t.p, t.n) } } }
fn skull(b: &mut Bits, s: &Skull) {
    b.f(&[s.long, s.down]).rows(s.rings).f(&s.eye).f(&[s.ball]).f(&s.looks).f(&s.lids).f(&s.ear).f(&s.ear_size).f(&s.ear_way).rows(s.ear_shape).f(&s.nose).f(&s.nostril).rows(s.lips).f(&s.hinge).rows(s.lumps).f(&[s.fang, s.whisk]).rows(s.coat);
}
fn c_skull(b: &mut Bits, s: &CSkull) {
    b.f(&[s.long, s.down]).rows(table(&s.rings)).f(&s.eye).f(&[s.ball]).f(&s.looks).f(&s.lids).f(&s.ear).f(&s.ear_size).f(&s.ear_way).rows(table(&s.ear_shape)).f(&s.nose).f(&s.nostril).rows(table(&s.lips)).f(&s.hinge).rows(table(&s.lumps)).f(&[s.fang, s.whisk]).rows(table(&s.coat));
}
fn wing(w: &Wing) -> Vec<f32> { [w.root, w.elbow, w.wrist].iter().chain(&w.tips).chain([&w.flank]).flatten().copied().chain(w.thick).collect() }
fn plan(p: &Plan) -> Bits {
    let mut b = Bits::default();
    match p.foot { Foot::Paw { wide, toe, claw } => b.u(0).f(&[wide, toe, claw]), Foot::Talon { wide, toe, claw } => b.u(1).f(&[wide, toe, claw]), Foot::Hoof { wide } => b.u(2).f(&[wide, 0., 0.]), Foot::Cloven { wide } => b.u(3).f(&[wide, 0., 0.]) };
    for (n, at) in &p.back { b.t(n).f(at); }
    b.v(&p.fore).v(&p.hind).v(&p.tail).rows(&p.trunk).rows(&p.neck).rows(&p.fore_r).rows(&p.hind_r).u(p.straps.len());
    for (l, w, h) in &p.straps { b.rows(l).f(&[*w, *h]); }
    b.u(p.coat.len());
    for (at, r, t) in &p.coat { b.f(at).f(&[*r, *t]); }
    b.u(p.strands as usize).u(p.wing.is_some() as usize);
    if let Some(w) = &p.wing { b.f(&wing(w)); }
    b.f(&[p.mane, p.bushy, p.horns]).v(&p.brush);
    skull(&mut b, &p.skull);
    b.f(&[p.long, p.muscle, p.fat, p.old, p.young, p.claws, p.fur, p.ears, p.muzzle]);
    b
}
fn c_plan(p: &CPlan) -> Bits {
    let mut b = Bits::default();
    b.u(p.foot.is as usize).f(&[p.foot.wide, p.foot.toe, p.foot.claw]);
    for x in p.back.get() { b.t(&text(x.name)).f(&x.at); }
    b.v(&p.fore).v(&p.hind).v(p.tail.get()).rows(p.trunk.get()).rows(p.neck.get()).rows(p.fore_r.get()).rows(p.hind_r.get()).u(p.straps.n);
    for s in p.straps.get() { b.rows(s.line.get()).f(&[s.wide, s.high]); }
    b.u(p.coat.n);
    for c in p.coat.get() { b.f(&c.at).f(&[c.r, c.thick]); }
    b.u(p.strands as usize).u(p.has_wing as usize);
    if p.has_wing { b.f(&p.wing); }
    b.f(&[p.mane, p.bushy, p.horns]).v(p.brush.get());
    c_skull(&mut b, &p.skull);
    b.f(&p.last);
    b
}
pub fn same(what: &str, a: &Bits, c: &Bits) -> usize {
    if a.0 != c.0 {
        let i = a.0.iter().zip(&c.0).position(|(x, y)| x != y).unwrap_or(a.0.len().min(c.0.len()));
        let of = |v: &[u32]| v[i.min(v.len())..(i + 6).min(v.len())].iter().map(|x| format!("{:?}", f32::from_bits(*x))).collect::<Vec<_>>();
        let far = a.0.iter().zip(&c.0).filter(|(x, y)| x != y).count();
        if std::env::var("WHICH").is_ok() { let w: Vec<usize> = (0..a.0.len().min(c.0.len()) / 3).filter(|v| (1..4).any(|k| a.0.get(v * 3 + k) != c.0.get(v * 3 + k))).collect(); println!("WHICH {w:?}"); for v in w.iter().take(60) { println!("  {v} {:?} {:?}", &a.0[v * 3 + 1..v * 3 + 4].iter().map(|x| f32::from_bits(*x)).collect::<Vec<_>>(), &c.0[v * 3 + 1..v * 3 + 4].iter().map(|x| f32::from_bits(*x)).collect::<Vec<_>>()) } }
        panic!("{} and {} numbers, {far} of them apart, first at {i}: {:?} and {:?} in {what}", a.0.len(), c.0.len(), of(&a.0), of(&c.0));
    }
    a.0.len()
}
fn lines(l: &[(V3, V3)]) -> Bits { let mut b = Bits::default(); for x in l { b.f(&x.0).f(&x.1); } b }
fn c_lines(l: &List<OverLine>) -> Bits { let mut b = Bits::default(); for x in l.get() { b.f(&x.at).f(&x.over); } b }
/// Places in a beast's own heights: all over it, and most of them about its head.
pub fn places(h: &Head, d: &mut Rng, n: usize) -> Vec<V3> {
    (0..n).map(|i| {
        let v = d.v();
        let from = match i % 8 { 0 | 1 => [0., 0., 0.6], 2 => h.eye(), 3 => h.ear_root(), 4 => h.p(0., h.front(), h.lips_at(h.front())), 5 => h.hinge(), 6 => h.p(0., 0.5, 0.), _ => h.p(h.of.nostril[2], h.of.nostril[0], h.of.nostril[1]) };
        add(from, mul(v, match i % 8 { 0 | 1 => 1., 2 => 0.2 * h.long, 3 => 0.5 * h.long, _ => 0.4 * h.long }))
    }).collect()
}

/// What a beast is planned as and how its head lies, asked of both.
pub fn planned(what: &str, r: &BeastRecipe, d: &mut Rng) -> usize {
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let m: M = &mut *mem;
    let c = recipe(&mut k, r);
    let mut cp: CPlan = unsafe { std::mem::zeroed() };
    let mut why: Text = null();
    assert!(unsafe { beast_plan(m, &c, &mut cp, &mut why) }, "{what}: {}", text(why));
    let p = r.plan().unwrap();
    let mut n = same(&format!("{what}: plan"), &plan(&p), &c_plan(&cp));
    assert_eq!((r.has_mane(), r.furred(), r.winged()), unsafe { (beast_has_mane(&c), beast_furred(&c), beast_winged(&c)) }, "{what}");
    let own = BeastRecipe::of(&r.kind).unwrap();
    let mut usual: CRecipe = unsafe { std::mem::zeroed() };
    assert!(unsafe { beast_of(k.text(&r.kind), &mut usual) });
    let want = recipe(&mut k, &own);
    assert_eq!((want.sliders.map(f64::to_bits), want.tris, want.seed, want.strands, want.solid), (usual.sliders.map(f64::to_bits), usual.tris, usual.seed, usual.strands, usual.solid), "{what}: usual");
    let mut bones = super::rig::none();
    assert!(unsafe { beast_bones(m, &c, &mut bones, &mut why) });
    let (mut a, mut b) = (Bits::default(), Bits::default());
    for (n, on, at) in r.bones().unwrap() { a.t(&n).t(on.as_deref().unwrap_or("-")).f(&at); }
    for x in bones.get() { b.t(&text(x.name)).t(&if x.on.is_null() { "-".to_string() } else { text(x.on) }).f(&x.at); }
    n += same(&format!("{what}: bones"), &a, &b);
    n += same(&format!("{what}: top"), &lines(&body::top_line(&p)), &c_lines(&unsafe { trunk_top(m, &cp) }));
    // ---- the head
    let h = Head::new(&p);
    let ch = unsafe { beast_head(&cp) };
    let (mut a, mut b) = (Bits::default(), Bits::default());
    skull(&mut a, &h.of);
    c_skull(&mut b, &ch.of);
    a.v(&[h.at, h.ahead, h.up]).f(&[h.long, h.ears, h.young, h.muscle, h.muzzle]);
    b.v(&[ch.at, ch.ahead, ch.up]).f(&[ch.long, ch.ears, ch.young, ch.muscle, ch.muzzle]);
    a.v(&h.eye_axes()).v(&h.ear_axes()).f(&h.eye()).f(&[h.ball()]);
    unsafe { b.u(3).f(&beast_eye_axes(&ch).0).u(3).f(&beast_ear_axes(&ch).0).f(&beast_eye(&ch).0).f(&[beast_ball(&ch)]) };
    n += same(&format!("{what}: head"), &a, &b);
    n += same(&format!("{what}: crest"), &lines(&tufts::crest(&p, &h)), &c_lines(&unsafe { tufts_crest(m, &cp, &ch) }));
    let names: Vec<(String, Text)> = head::SHAPES.iter().copied().chain(["smile"]).map(|s| (s.to_string(), k.text(s))).collect();
    for (i, s) in head::SHAPES.iter().enumerate() { assert_eq!(text(unsafe { beast_SHAPES[i] }), *s) }
    for q in places(&h, d, 400) {
        let (mut a, mut b) = (Bits::default(), Bits::default());
        let (t, u, x) = (d.f() * 1.3 - 0.15, d.f() - 0.5, d.f() - 0.5);
        let in_ = h.of_place(q);
        a.f(&h.p(x, t, u)).f(&h.way(x, t, u)).f(&in_).f(&[h.side(t, u), h.in_eye(q), h.lips_at(t)]).f(&h.outline(t)).f(&h.at_eye(q)).f(&[h.in_ear(q), h.ear_deep(q), h.ear_tuft(q), h.ear_rim(q).0, head::up_ear(&h, q), h.of_jaw(q)]).f(&h.ear_rim(q).1);
        a.f(&[p.coat_at(q, in_), p.parted(q), p.ruff(in_), p.stuffed(q, in_)]);
        let (v, i) = (V3f(q), V3f(in_));
        unsafe {
            let rim = beast_ear_rim(&ch, v).0;
            b.f(&beast_head_p(&ch, x, t, u).0).f(&beast_head_way(&ch, x, t, u).0).f(&beast_of_place(&ch, v).0).f(&[beast_side(&ch, t, u), beast_in_eye(&ch, v), beast_lips_at(&ch, t)]).f(&beast_outline(&ch, t).0).f(&beast_at_eye(&ch, v).0);
            b.f(&[beast_in_ear(&ch, v), beast_ear_deep(&ch, v), beast_ear_tuft(&ch, v), rim[0], beast_up_ear(&ch, v), beast_of_jaw(&ch, v)]).f(&rim[1..]);
            b.f(&[beast_coat_at(&cp, v, i), beast_parted(&cp, v), beast_ruff(&cp, i), beast_stuffed(&cp, v, i)]);
        }
        let (jaw, ear) = (d.f(), if d.f() < 0.5 { 0. } else { d.f() });
        let lid = (d.f() < 0.3).then(|| add(q, mul(d.v(), 0.01)));
        for (s, cs) in &names { a.f(&head::moved(&h, s, q, lid, jaw, ear)); b.f(&unsafe { beast_moved(&ch, *cs, v, lid.as_ref().map_or(null(), |l| l), jaw, ear) }.0); }
        n += same(&format!("{what}: at {q:?}, {t} {u} {x}"), &a, &b);
    }
    n
}

/// Things a recipe adds to a body: in pairs, in the middle, and one that stands alone, which neither takes.
pub fn added(r: &BeastRecipe, d: &mut Rng, lone: bool) -> Vec<More> {
    let k = r.height as f32;
    let p = r.plan().unwrap();
    let h = Head::new(&p);
    let mut out = Vec::new();
    for i in 0..1 + d.below(4) {
        let at = mul(match i { 0 => h.p(0., 0.4, 0.2), 1 => [0., 0., 0.95], 2 => p.at("spine_02"), _ => h.p(0.1, 0.2, 0.) }, k);
        let r0 = (0.02 + 0.05 * d.f()) * k;
        let x = if i % 2 == 0 { 0. } else { 0.1 * k * d.f() };
        let bone = ["head", "spine_02", "pack", "head"][i % 4].to_string();
        let mat = (d.f() < 0.5).then(|| "Metal".to_string());
        for s in if x == 0. { vec![1f32] } else { vec![1., -1.] } {
            let a = [x * s, at[1], at[2]];
            let one = More { bar: (i != 2).then(|| [a, [a[0] * 1.5, a[1] - 0.02 * k, a[2] + 0.12 * k]]), at: a, r: if i != 2 { [r0, r0 * 0.6, 0.] } else { [r0, r0 * 1.4, r0 * 0.8] }, turn: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], bone: bone.clone(), melt: 0.02 * k, mat: mat.clone(), hollow: i == 3 };
            out.push(one);
        }
    }
    if lone { let mut x = out[0].clone(); x.at[0] += 0.1; x.bar = x.bar.map(|b| b.map(|p| [p[0] + 0.1, p[1], p[2]])); out.push(x) }
    out
}
fn group_bits(g: &relay_art::rig::human::Group) -> [Bits; 6] {
    let mut o: [Bits; 6] = Default::default();
    o[0].v(&g.at);
    o[1].0.extend(g.tris.iter().flatten());
    for x in &g.mats { o[2].t(x); }
    for w in &g.hang { o[3].u(w.len()); for (a, x) in w { o[3].u(*a as usize).f(&[*x]); } }
    for (n, v) in &g.moves { o[4].t(n).v(v); }
    o[5].v(&g.up).u(g.still.len());
    o
}
fn c_group_bits(g: &CGroup) -> [Bits; 6] {
    let mut o: [Bits; 6] = Default::default();
    o[0].v(g.at.get());
    o[1].0.extend(g.tris.get().iter().flatten());
    for x in g.mats.get() { o[2].t(&text(*x)); }
    for w in g.hang.get() { o[3].u(w.n); for s in w.get() { o[3].u(s.bone as usize).f(&[s.by]); } }
    for x in g.moves.get() { o[4].t(&text(x.name)).v(x.by.get()); }
    o[5].v(g.up.get()).u(g.still.n);
    o
}
/// The whole of a beast.
pub fn made(what: &str, r: &BeastRecipe, more: &[More], a: &Result<Human, String>, threads: u32) -> usize {
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let m: M = &mut *mem;
    let c = recipe(&mut k, r);
    let cm = more.iter().map(|x| CMore { is_bar: x.bar.is_some(), bar: x.bar.unwrap_or_default(), at: x.at, r: x.r, turn: x.turn, bone: k.text(&x.bone), melt: x.melt, mat: x.mat.as_ref().map_or(null(), |t| k.text(t)), hollow: x.hollow }).collect();
    let cm = k.list(cm);
    let mut o: CHuman = unsafe { std::mem::zeroed() };
    let mut why: Text = null();
    let t = std::time::Instant::now();
    let ok = unsafe { beast_make(m, &c, cm, threads, &mut o, &mut why) };
    println!("    the C {:.2?} on {threads}", t.elapsed());
    let a = match a { Ok(a) => a, Err(e) => { assert!(!ok, "{what}: {e}"); assert_eq!(text(why), *e, "{what}"); return 1 } };
    assert!(ok, "{what}: {}", text(why));
    assert_eq!(a.names, o.names.get().iter().map(|n| text(*n)).collect::<Vec<_>>(), "{what}: names");
    let of = |g: &relay_art::rig::human::Group| (g.mats.first().cloned().unwrap_or_default(), g.at.len(), g.tris.len());
    let cof = |g: &CGroup| (g.mats.get().first().map(|x| text(*x)).unwrap_or_default(), g.at.n, g.tris.n);
    let (x, y): (Vec<_>, Vec<_>) = (a.parts.iter().map(of).collect(), o.parts.get().iter().map(cof).collect());
    assert_eq!(x, y, "{what}: parts");
    let mut n = 0;
    for (i, (g, q)) in a.parts.iter().zip(o.parts.get()).enumerate() {
        for ((p, q), of) in group_bits(g).iter().zip(&c_group_bits(q)).zip(["points", "triangles", "materials", "weights", "shapes", "ways up"]) { n += same(&format!("{what}: part {i} {}: {of}", x[i].0), p, q) }
    }
    n
}
/// How it stands.
#[allow(dead_code)] pub fn stands(s: Stands) -> u32 { match s { Stands::Four => 0, Stands::Arms => 1, Stands::Wings => 2 } }
