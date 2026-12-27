//! Hair: how it is cut into parts, its tree and how dense it lies, what one hair does to light, and pictures with it.
use crate::c::{self, *};
use crate::parts::{self, Keep, Luck};
use crate::scenes::{self, both, mesh, tables};
use relay_art::groom::{Look, Strands};
use relay_art::render::hair::{self as h, Comb, Hair, Sheaf, Shown, Tress};
use relay_art::render::light::World;
use relay_art::render::material::{Material, Strips};
use relay_art::render::scene::Thing;
use relay_art::render::shoot::Shot;
use relay_art::render::trace::Rules;
use relay_mesh::math::{add, mul, sub, unit, Xf, V3};
use relay_mesh::{Data, Domain};
use std::sync::Arc;

#[repr(C)] #[derive(Clone, Copy)] pub struct CLook { color: V3, root: MaybeV3, tip: MaybeV3, streak: MaybeV3, streaks: f32, gray: f32, glow: MaybeV3, glows: f32, wet: f32, shine: f32, vary: f32, banded: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Tint { streak: bool, gray: f32, bright: f32, own: MaybeV3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CTress { points: usize, at: List<V3>, wide: List<f32>, which: List<u32>, lock: List<u32>, look: CLook, tones: List<V3>, seed: u32, thin: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CSheaf { mesh: *const CMesh, xf: [[f64; 4]; 3], mats: List<c::Material> }
type Spread = [f32; 4];
#[repr(C)] #[derive(Clone, Copy)] struct Lobes { v: [[f32; 4]; 4], s: f32, round: f32, tilt: [[f32; 2]; 3], glance: f32, low: f32, all: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Kind { look: CLook, thin: f32, darkens: f32, lobes: Lobes, table: *const Spread }
#[repr(C, align(16))] #[derive(Clone, Copy)] struct Pack { a: [[f32; 4]; 3], b: [[f32; 4]; 3], r: [f32; 4], id: [u32; 4], ways: [[u32; 4]; 2], span: [f32; 4] }
#[repr(C, align(16))] #[derive(Clone, Copy)] struct Node { lo: [[f32; 4]; 3], hi: [[f32; 4]; 3], to: [u32; 4] }
#[repr(C)] #[derive(Clone, Copy)] struct Own { groom: u32, tint: Tint }
#[repr(C)] #[derive(Clone, Copy)] struct Grid { lo: V3, cell: f32, n: [usize; 3], at: List<[f32; 4]>, open: List<f32> }
#[repr(C)] #[derive(Clone, Copy)] struct CHair { nodes: List<Node>, packs: List<Pack>, own: List<Own>, kinds: List<Kind>, named: List<c::Strips>, grid: Grid, under: V3, exact: bool }
#[allow(improper_ctypes)]
extern "C" {
    fn hair_combs(m: M, t: *const Tables, tresses: *const CTress, n: usize, sheaves: *const CSheaf, many: usize, threads: u32, out: *mut CHair, parts: *mut List<[u32; 11]>) -> bool;
    fn hair_new(m: M, t: *const Tables, tresses: *const CTress, n: usize, sheaves: *const CSheaf, many: usize, exact: bool, threads: u32, out: *mut CHair) -> bool;
    fn hair_name(h: *const CHair, mats: *mut c::Material, n: usize);
    fn hair_combed(m: M, a: *const CMesh, mats: *const c::Material, n: usize, out: *mut CMesh) -> bool;
    fn hair_hooks(h: *const CHair) -> c::Hair;
    fn hair_kind(m: M, l: *const CLook, thin: f32, threads: u32) -> Kind;
    fn hair_under(k: *const Kind, color: V3_) -> V3_;
}
impl Bits for Tint { fn bits(&self, to: &mut Vec<u64>) { (self.streak, self.gray, self.bright, self.own).bits(to) } }

fn curls(r: &mut Luck, many: usize, points: usize, size: f32) -> Strands {
    let (curl, deep) = (r.by(0., 0.004), r.by(0.1, 1.) * size);
    let mut s = Strands { n: points, ..Default::default() };
    for i in 0..many {
        let (at, to, turn) = ([r.by(-1., 1.) * size, r.by(-1., 1.) * deep, size], r.v3(0.2), r.by(0., 6.));
        s.at.extend((0..points).map(|k| { let u = k as f32 / (points - 1) as f32; let a = turn + u * 20.; [at[0] + to[0] * size * u + curl * a.sin(), at[1] + to[1] * size * u + curl * a.cos(), at[2] - 2. * size * u] }));
        s.wide.push(r.by(30e-6, 60e-6));
        s.which.push((i * 3 + r.of(3)) as u32);
    }
    // Some hang straight, some on a net of even squares, so that halves of them are as large as each other, and some a long way off.
    if r.odd(3) { let even = r.odd(2); for (k, p) in s.at.iter_mut().enumerate() { let (i, u) = (k / points, (k % points) as f32 / (points - 1) as f32); let at = if even { [(i % 16) as f32 / 512., (i / 16) as f32 / 512.] } else { [(i * 7 % 101) as f32 * 2e-4, (i * 13 % 89) as f32 * 2e-4] }; *p = [at[0], at[1], size - u * if even { 0.0625 } else { 0.03 + (i % 50) as f32 * 0.0008 }] } if even { s.wide.fill(1. / 16384.) } }
    if many > 20 && r.odd(4) { for k in 0..3 * points { s.at[k][0] += size * 40. } }
    // One with no length, and one whose end is nowhere.
    if many > 20 { let n = points; for k in 0..n { s.at[k] = s.at[0] } s.at[2 * n - 1][1] = f32::NAN; }
    s
}
fn look(r: &mut Luck) -> Look {
    Look { color: r.part3().map(|x| 0.01 + x * 0.8), said: true, root: r.odd(3).then(|| r.part3()), tip: r.odd(3).then(|| r.part3()), streak: r.odd(3).then(|| (r.part3(), r.one())), gray: if r.odd(3) { r.one() } else { 0. }, glow: r.odd(5).then(|| (r.part3(), r.one())), wet: if r.odd(3) { r.part() } else { 0. }, shine: r.by(0.02, 2.), vary: r.one(), banded: if r.odd(4) { r.part() } else { 0. } }
}
fn c_look(l: &Look) -> CLook { CLook { color: l.color, root: l.root.into(), tip: l.tip.into(), streak: l.streak.map(|s| s.0).into(), streaks: l.streak.map_or(0., |s| s.1), gray: l.gray, glow: l.glow.map(|s| s.0).into(), glows: l.glow.map_or(0., |s| s.1), wet: l.wet, shine: l.shine, vary: l.vary, banded: l.banded } }
pub fn c_tress(t: &Tress) -> CTress { CTress { points: t.strands.n, at: List::of(&t.strands.at), wide: List::of(&t.strands.wide), which: List::of(&t.strands.which), lock: List::of(t.lock), look: c_look(t.look), tones: List::of(t.tones), seed: t.seed, thin: t.thin } }

fn made(what: &str, a: &Hair, b: &CHair) {
    same!(a.nodes.iter().map(|n| (n.lo, n.hi, n.to)).collect::<Vec<_>>(), b.nodes.get().iter().map(|n| (n.lo, n.hi, n.to)).collect::<Vec<_>>(), "{what}: the tree");
    same!(a.packs.iter().map(|p| (p.a, p.b, p.r, p.id, p.ways, p.span)).collect::<Vec<_>>(), b.packs.get().iter().map(|p| (p.a, p.b, p.r, p.id, p.ways, p.span)).collect::<Vec<_>>(), "{what}: its parts");
    same!(a.own.iter().map(|o| (o.groom as u32, (o.tint.streak, o.tint.gray, o.tint.bright, o.tint.own))).collect::<Vec<_>>(), b.own.get().iter().map(|o| (o.groom, o.tint)).collect::<Vec<_>>(), "{what}: what each has of its own");
    same!((a.grid.lo, a.grid.cell, a.grid.n), (b.grid.lo, b.grid.cell, b.grid.n), "{what}: the grid");
    same!(&a.grid.at, b.grid.at, "{what}: how dense");
    same!(&a.grid.open, b.grid.open, "{what}: how open");
    same!(a.kinds.len(), b.kinds.n, "{what}: kinds");
    for (k, q) in a.kinds.iter().zip(b.kinds.get()) {
        let l = &k.lobes;
        same!((l.v, l.s, l.round, l.tilt, l.glance), (q.lobes.v.map(|v| v[0]), q.lobes.s, q.lobes.round, q.lobes.tilt, q.lobes.glance), "{what}: lobes");
        same!(k.table.iter().map(|s| [s.on, s.back, s.far, s.far_wide]).collect::<Vec<_>>(), unsafe { std::slice::from_raw_parts(q.table, k.table.len()) }.to_vec(), "{what}: how it spreads light");
    }
}

pub fn hairs() {
    let mut r = Luck(55);
    let mut met = [0usize; 3];
    for i in 0..40 {
        let what = format!("hair {i}");
        let (mut k, mut m) = (Keep::default(), Mem::new());
        let size = 0.03;
        let grooms = if i % 5 == 4 { 0 } else { 1 + r.of(3) };
        let all: Vec<(Strands, Look, Vec<V3>, Vec<u32>, u32, f32)> = (0..grooms).map(|_| {
            let (many, points) = ([3, 300, 1500, 4000][r.of(4)], [2, 5, 12, 20][r.of(4)]);
            let s = curls(&mut r, many, points, size);
            let lock = s.which.iter().map(|w| w / 7).collect();
            (s, look(&mut r), if r.odd(3) { (0..many).map(|_| r.part3()).collect() } else { Vec::new() }, lock, r.next() as u32, r.part())
        }).collect();
        let tresses: Vec<Tress> = all.iter().map(|(s, l, tones, lock, seed, thin)| Tress { strands: s, look: l, tones, seed: *seed, lock, thin: *thin }).collect();
        // Strips of it on some things: of two kinds, one of them twice.
        let kinds: Vec<Strips> = (0..2).map(|_| Strips { dense: r.by(10., 900.), shine: r.by(0.1, 2.), wet: r.part(), thin: r.part(), kind: None }).collect();
        let things: Vec<(relay_mesh::Mesh, Vec<Material>)> = (0..if i % 5 > 2 { 3 } else { 0 }).map(|_| {
            let mut a = scenes::shape(&mut r, 3);
            a.positions = Arc::new(a.positions.iter().map(|p| mul(*p, size)).collect());
            if r.odd(2) { let n = a.corners() / 3; a.set_layer("mat", Domain::Face, Data::U32(Arc::new((0..n).map(|f| (f % 4) as u32).collect()))) }
            let mats = (0..3).map(|j| Material { strips: (j < 2).then(|| kinds[r.of(2)]), ..parts::some_material(&mut r, &[]) }).collect();
            (a, mats)
        }).collect();
        let xf = Xf::translate([0.01, 0., 0.02]);
        let sheaves: Vec<Sheaf> = things.iter().map(|(a, mats)| Sheaf { mesh: a, xf, mats }).collect();
        let ct: Vec<CTress> = tresses.iter().map(c_tress).collect();
        let cmats: Vec<Vec<c::Material>> = things.iter().map(|(_, mats)| mats.iter().map(|m| parts::material(m, &mut k)).collect()).collect();
        let cs: Vec<CSheaf> = things.iter().zip(&cmats).map(|((a, _), mats)| CSheaf { mesh: mesh(a, &mut k), xf: xf.0, mats: List::of(mats) }).collect();
        let exact = i % 4 == 3;
        let a = Comb::new(&tresses, &sheaves).map(|c| c.grown(exact));
        let mut b: CHair = unsafe { std::mem::zeroed() };
        let is = unsafe { hair_new(&mut *m, tables(), ct.as_ptr(), ct.len(), cs.as_ptr(), cs.len(), exact, 1 + i as u32 % 8, &mut b) };
        assert_eq!(a.is_some(), is, "{what}");
        for ((s, mats), cm) in things.iter().zip(&cmats) {
            let a = h::combed(s, mats);
            let mut o: CMesh = unsafe { std::mem::zeroed() };
            let is = unsafe { hair_combed(&mut *m, mesh(s, &mut k), cm.as_ptr(), cm.len(), &mut o) };
            assert_eq!(a.is_some(), is, "{what}: combed");
            if let Some(a) = a {
                let l = o.layers.get().iter().find(|l| unsafe { std::ffi::CStr::from_ptr(l.name) }.to_bytes() == b"normal").unwrap();
                same!(a.v3s("normal").unwrap().to_vec(), List { p: l.data.list.p.cast::<V3>(), n: l.data.list.n, cap: l.data.list.cap }, "{what}: combed");
            }
        }
        let Some(a) = a else { continue };
        made(&what, &a, &b);
        let (mut bare, mut parts): (CHair, List<[u32; 11]>) = unsafe { std::mem::zeroed() };
        assert!(unsafe { hair_combs(&mut *m, tables(), ct.as_ptr(), ct.len(), cs.as_ptr(), cs.len(), 1 + i as u32 % 8, &mut bare, &mut parts) });
        crate::lists::told_hair(&what, &Comb::new(&tresses, &sheaves).unwrap(), &raw mut *m, (&raw const bare).cast(), parts.p.cast_const().cast(), parts.n);
        for ((_, mats), cm) in things.iter().zip(&cmats) {
            let (mut x, mut y) = (mats.clone(), cm.clone());
            a.name(x.iter_mut());
            unsafe { hair_name(&b, y.as_mut_ptr(), y.len()) };
            same!(x.iter().map(|m| m.strips.and_then(|s| s.kind)).collect::<Vec<_>>(), y.iter().map(|m| (m.hair && m.strips.kind != u32::MAX).then_some(m.strips.kind)).collect::<Vec<_>>(), "{what}: which kind");
        }
        let q = unsafe { hair_hooks(&b) };
        assert_eq!(q.exact, exact);
        for j in 0..3000 {
            let to = r.v3(size * 1.1);
            let o = match r.of(4) { 0 => r.v3(size), 1 => [to[0], -0.3, to[2]], _ => add(to, mul(r.way(), 0.2)) };
            let d = if r.odd(20) { r.way() } else { unit(sub(to, o)) };
            let (near, far) = (if r.odd(2) { 0. } else { 1e-5 }, if r.odd(3) { r.by(0., 0.3) } else { f32::MAX });
            let mut o_ = c::HairMet::default();
            let first = a.first(o, d, near, far);
            let is = (q.first)(q.of, V3_(o), V3_(d), near, far, &mut o_);
            let t = |m: &h::Meets| (m.t, m.strand, m.along, m.h, m.way, m.wide);
            same!(first.as_ref().map(t), is.then_some((o_.t, o_.strand, o_.along, o_.h, o_.way, o_.wide)), "{what}: met {j}");
            let (luck, own) = (r.one(), r.by(0., 1e-4));
            let far = if far > 9. { 1. } else { far };
            same!((a.many(o, d, far, luck, own), a.shade(o, d, far)), ((q.many)(q.of, V3_(o), V3_(d), far, luck, own), (q.shade)(q.of, V3_(o), V3_(d), far)), "{what}: on the way {j} {o:?} {d:?} {far}");
            met[0] += (a.shade(o, d, far)[0] < 1.) as usize;
            let painted = (r.odd(4) || first.is_none()).then(|| Shown { kind: r.of(a.kinds.len()) as u32, color: r.part3(), glow: r.part3() });
            let m = first.unwrap_or(h::Meets { t: 1., strand: 0, along: r.one(), h: r.by(-0.999, 0.999), way: if r.odd(5) { d } else { r.way() }, wide: 5e-5 });
            let cm = c::HairMet { t: m.t, strand: m.strand, along: m.along, h: m.h, way: m.way, wide: m.wide };
            let at = add(o, mul(d, m.t));
            let s = match &painted { Some(p) => a.shown(p, &m, at, d), None => a.met(&m, at, d) };
            met[1] += painted.is_none() as usize;
            let cp = painted.map(|p| c::HairShown { kind: p.kind, color: p.color, glow: p.glow });
            let mut z: c::HairStrand = unsafe { std::mem::zeroed() };
            (q.met)(q.of, &cm, cp.as_ref().map_or(std::ptr::null(), |p| p), V3_(at), V3_(d), &mut z);
            same!((s.color, s.glow, s.facing(), s.leaves()), (z.color, z.glow, z.facing, (q.leaves)(q.of, &z)), "{what}: a strand {j}");
            for _ in 0..3 {
                let (way, n, u) = (r.way(), [0., r.one(), r.by(0., 60.)][r.of(3)], r.two()[0]);
                same!(s.answer(way, n, exact, u), (q.answer)(q.of, &z, V3_(way), n, u), "{what}: answer {j} {way:?} {n} {u} {m:?}");
                let (pick, u) = (r.two()[0], [r.two()[0], r.two()[0], r.two()[0]]);
                let (mut w, mut keep) = ([0.; 3], [0.; 3]);
                (q.bounce)(q.of, &z, pick, V3_(u), &mut w, &mut keep);
                same!(s.bounce(pick, u), (w, keep), "{what}: bounce {j} {pick} {u:?}");
            }
        }
        // And seen in a picture, on a thing.
        if i % 4 != 1 && i % 4 != 3 { continue }
        let mut on = scenes::shape(&mut r, 1);
        on.positions = Arc::new(on.positions.iter().map(|p| mul(*p, size * 0.6)).collect());
        let mats = [Material { color: [0.5, 0.3, 0.2], ..Default::default() }];
        let mut list: Vec<Thing> = vec![Thing { mesh: &on, mats: &mats, xf: Xf::translate([0.; 3]), seen: true, subject: true, many: &[] }];
        list.extend(things.iter().map(|(a, mats)| Thing { mesh: a, mats, xf, seen: true, subject: true, many: &[] }));
        let light = relay_art::render::light::Light::area([0.3, -0.4, 0.4], [0.; 3], [0.2; 2], true, [2.; 3]);
        let mut two = both(&[&list], 0., vec![light], World::even([0.3; 3]).into(), None, 4);
        a.name(two.rust.mats.iter_mut());
        two.rust.hair = Some(Box::new(a));
        two.hand_in();
        two.c.hair = &q;
        let eye = relay_art::render::eye::View { turn: r.by(0., 360.), ..Default::default() }.fit([40, 40], (0..8).map(|i| [0, 1, 2].map(|k| if i >> k & 1 == 1 { size } else { -size })), [0.; 3], size * 1.7);
        two.rust.pixel = eye.pixels(40);
        two.c.pixel = two.rust.pixel;
        let rl = Rules { depth: 6, caustics: false, clamp: 6., world: true, behind: [0.; 3] };
        two.paths(&what, &eye, &rl, 300, i as u64);
        let shot = Shot { size: [40, 40], samples: 12, noise: 0.02, until: None, seed: 5, rules: rl, exposure: 1., clean: true };
        two.picture(&what, &eye, &shot, (i % 8 == 1).then_some(([0.; 3], size * 2.)), 1 + i as u32 % 8);
        met[2] += 1;
    }
    println!("hair: {} ways in its shade, {} strands, {} pictures; {}", met[0], met[1], met[2], crate::lists::told());
    assert!(met[0] > 5000 && met[1] > 20000 && met[2] > 10, "{met:?}");
}

/// A head's worth of it: made ready, and in a picture.
pub fn speed() {
    let mut r = Luck(9);
    let s = curls(&mut r, 40_000, 16, 0.08);
    let lock: Vec<u32> = s.which.iter().map(|w| w / 7).collect();
    let l = Look { color: [0.1, 0.05, 0.02], ..Default::default() };
    let t = [Tress { strands: &s, look: &l, tones: &[], seed: 3, lock: &lock, thin: 0. }];
    let eye = relay_art::render::eye::View::default().fit([256, 256], [[-0.08; 3], [0.08; 3]].into_iter(), [0.; 3], 0.14);
    let light = relay_art::render::light::Light::area([0.6, -0.8, 0.8], [0.; 3], [0.3; 2], true, [8.; 3]);
    let shot = Shot { size: [256, 256], samples: 24, noise: 0., until: None, seed: 1, rules: Rules { depth: 6, caustics: false, clamp: 6., world: true, behind: [0.; 3] }, exposure: 1., clean: true };
    for threads in [1, 8] {
        let on = rayon::ThreadPoolBuilder::new().num_threads(threads as usize).build().unwrap();
        let mut best = [f64::MAX; 8];
        for _ in 0..3 {
            let mut m = Mem::new();
            let mut b: CHair = unsafe { std::mem::zeroed() };
            let c = std::time::Instant::now();
            let a = on.install(|| Hair::new(&t, false)).unwrap();
            best[6] = best[6].min(c.elapsed().as_secs_f64());
            let c = std::time::Instant::now();
            unsafe { hair_new(&mut *m, tables(), &c_tress(&t[0]), 1, std::ptr::null(), 0, false, threads, &mut b) };
            best[7] = best[7].min(c.elapsed().as_secs_f64());
            let q = unsafe { hair_hooks(&b) };
            let mut two = both(&[&[]], 0., vec![light.clone()], World::even([0.3; 3]).into(), None, 4);
            two.rust.hair = Some(Box::new(a));
            two.hand_in();
            two.c.hair = &q;
            let t = two.picture("speed", &eye, &shot, None, threads);
            (0..6).for_each(|k| best[k] = best[k].min(t[k]));
        }
        println!("hair, {threads} threads, seconds: made ready {:.3} and {:.3}, rays {:.3} and {:.3}", best[6], best[7], best[1], best[4]);
    }
}

/// The hair of a real picture: the C's own code asked of it, and its strands, as far as its parts tell of them, made ready by both.
pub fn real(what: &str, h: &Hair, keep: &mut Keep, mem: &mut Mem) -> *const c::Hair {
    let mut ends: Vec<(u32, V3, V3, f32)> = h.packs.iter().flat_map(|p| (0..4).filter(|l| p.id[*l] != u32::MAX).map(move |l| (p.id[l], [0, 1, 2].map(|k| p.a[k][l]), [0, 1, 2].map(|k| p.b[k][l]), p.r[l]))).collect();
    ends.sort_by_key(|e| e.0);
    // Strands of like many points together, as one groom each.
    let mut by: std::collections::BTreeMap<(usize, u16), Strands> = Default::default();
    for s in ends.chunk_by(|a, b| a.0 >> 12 == b.0 >> 12) {
        let id = s[0].0 >> 12;
        let of = by.entry((s.len() + 1, h.own[id as usize].groom)).or_insert_with(|| Strands { n: s.len() + 1, ..Default::default() });
        of.at.extend(s.iter().map(|e| e.1).chain([s[s.len() - 1].2]));
        of.wide.push(s[0].3);
        of.which.push(id);
    }
    let locks: Vec<Vec<u32>> = by.values().map(|s| s.which.iter().map(|i| i / 9).collect()).collect();
    let tresses: Vec<Tress> = by.iter().zip(&locks).map(|((k, s), lock)| Tress { strands: s, look: &h.kinds[k.1 as usize].look, tones: &[], seed: 7, lock, thin: h.kinds[k.1 as usize].thin }).collect();
    let ct: Vec<CTress> = tresses.iter().map(c_tress).collect();
    let mut b: CHair = unsafe { std::mem::zeroed() };
    let mut m = Mem::new();
    let is = unsafe { hair_new(&mut *m, tables(), ct.as_ptr(), ct.len(), std::ptr::null(), 0, h.exact, 8, &mut b) };
    let a = Comb::new(&tresses, &[]).map(|c| c.grown(h.exact));
    assert_eq!(a.is_some(), is, "{what}: made again");
    if let Some(a) = a { made(&format!("{what}: made again"), &a, &b); println!("{what}: {} strands of hair, {} parts", h.own.len(), ends.len()) }
    // What the Rust made, as the C has it.
    let kinds: Vec<Kind> = h.kinds.iter().map(|k| unsafe { hair_kind(mem, &c_look(&k.look), k.thin, 4) }).collect();
    let own: Vec<Own> = h.own.iter().map(|o| Own { groom: o.groom as u32, tint: Tint { streak: o.tint.streak, gray: o.tint.gray, bright: o.tint.bright, own: o.tint.own.into() } }).collect();
    let under = unsafe { hair_under(&kinds[0], V3_(kinds[0].look.color)) }.0;
    let nodes: Vec<Node> = h.nodes.iter().map(|n| Node { lo: n.lo, hi: n.hi, to: n.to }).collect();
    let packs: Vec<Pack> = h.packs.iter().map(|p| Pack { a: p.a, b: p.b, r: p.r, id: p.id, ways: p.ways, span: p.span }).collect();
    let (kinds, own, nodes, packs) = unsafe { (&*keep.put(kinds), &*keep.put(own), &*keep.put(nodes), &*keep.put(packs)) };
    let c = CHair { nodes: List::of(nodes), packs: List::of(packs), own: List::of(own), kinds: List::of(kinds), named: List::default(), grid: Grid { lo: h.grid.lo, cell: h.grid.cell, n: h.grid.n, at: List::of(&h.grid.at), open: List::of(&h.grid.open) }, under, exact: h.exact };
    made(what, h, &c);
    let hooks = unsafe { hair_hooks(keep.put(c)) };
    keep.put(hooks)
}
