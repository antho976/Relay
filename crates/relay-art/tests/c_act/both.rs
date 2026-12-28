use super::mesh::{b, b3};
use super::motion::*;
use relay_mesh::Mesh;
use rig::grip::{self, Ask, Grip, Kind, Shape, Thing, KINDS};
use std::sync::Arc;

pub type Said = std::collections::BTreeMap<String, usize>;
#[repr(C)] #[derive(Clone, Copy)] pub struct CHandle { at: V3, way: V3, ends: [f32; 2], r: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CWall { tree: CBvh, ways: List<[V3; 7]>, closed: bool, whole: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] pub struct CThingOf { wall: CWall, tree: CBvh, dots: List<V3>, lo: V3, hi: V3, has_handle: bool, handle: CHandle }
#[repr(C)] #[derive(Clone, Copy)] pub struct CAsk { has_kind: bool, kind: u32, at: V3, has_axis: bool, axis: V3, roll: f32, flip: bool, has_up: bool, up: V3, now: CTrs, seat: bool, other: *const CHold }
extern "C" {
    fn grip_thing(m: M, mesh: *const super::mesh::c::CMesh, out: *mut CThingOf) -> bool;
    fn grip_far(t: *const CThingOf, p: V3f, most: f32, out: *mut f32) -> bool;
    fn grip_shape(m: M, t: *const CThingOf, near: V3f, k: f32, told: *const V3) -> CShape;
    fn grip_suits(s: *const CShape, k: f32) -> u32;
    fn grip_close(m: M, h: *const CHand, t: *const CThingOf, ask: *const CAsk) -> CGrip;
    fn grip_missed(g: *const CGrip, k: f32, out: *mut f32) -> bool;
    fn grip_wrong(m: M, g: *const CGrip, k: f32) -> Text;
    fn grip_hand_at(h: *const CHand, held: *const CTrs, at: *const CTrs) -> CTrs;
    fn grip_thing_at(h: *const CHand, held: *const CTrs, hand: *const CTrs) -> CTrs;
}
pub fn kind_of(k: Kind) -> u32 { KINDS.iter().position(|x| x.1 == k).unwrap() as u32 }
fn shape_bits(s: &Shape) -> Vec<u32> { s.at.iter().chain(s.ways.iter().flatten()).chain(&s.half).chain(&s.ends).chain([&s.long]).map(|x| b(*x)).chain([s.whole as u32]).collect() }
fn c_shape_bits(s: &CShape) -> Vec<u32> { s.at.iter().chain(s.ways.iter().flatten()).chain(&s.half).chain(&s.ends).chain([&s.long]).map(|x| b(*x)).chain([s.whole as u32]).collect() }
pub fn same_grip(what: &str, a: &Grip, c: &CGrip) {
    assert_eq!((kind_of(a.kind), shape_bits(&a.shape)), (c.kind, c_shape_bits(&c.shape)), "{what}: shape");
    assert_eq!(a.open.map(|d| d.map(b)), c.open.0.map(|d| d.map(b)), "{what}: open");
    assert_eq!(bits(&trs(&a.held)), bits(&c.held), "{what}: held");
    assert_eq!(a.digits.map(|d| d.map(b)), c.digits.0.map(|d| d.map(b)), "{what}: digits");
    assert_eq!(a.off.map(|o| o.map(|o| o.map(b))), c.off.map(|o| o.is.then(|| o.off.map(b))), "{what}: off");
}
/// Tube, ball, block, sheet, cup, sword: made of plain faces.
fn tube(at: V3, r: [f32; 2], h: f32, n: usize, shut: bool) -> Mesh {
    let mut p: Vec<V3> = (0..2).flat_map(|k| (0..n).map(move |i| { let a = i as f32 / n as f32 * std::f32::consts::TAU; add(at, [a.cos() * r[k], a.sin() * r[k], (k as f32 - 0.5) * h]) })).collect();
    let n = n as u32;
    let mut t: Vec<[u32; 3]> = (0..n).flat_map(|i| { let j = (i + 1) % n; [[i, j, i + n], [j, j + n, i + n]] }).collect();
    if shut { p.push(add(at, [0., 0., -h / 2.])); p.push(add(at, [0., 0., h / 2.])); t.extend((0..n).flat_map(|i| { let j = (i + 1) % n; [[j, i, 2 * n], [i + n, j + n, 2 * n + 1]] })) }
    Mesh::from_triangles(p, &t)
}
fn block(at: V3, half: V3) -> Mesh { Mesh::from_faces((0..8u32).map(|k| std::array::from_fn(|a| at[a] + if k >> a & 1 == 1 { half[a] } else { -half[a] })).collect(), &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]) }
fn ball(r: V3, n: usize) -> Mesh {
    let at = |i: usize, j: usize| -> V3 { let (a, e) = (j as f32 / (2 * n) as f32 * std::f32::consts::TAU, (i as f32 / n as f32 - 0.5) * std::f32::consts::PI); [r[0] * a.cos() * e.cos(), r[1] * a.sin() * e.cos(), r[2] * e.sin()] };
    let mut p = Vec::new(); for i in 1..n { for j in 0..2 * n { p.push(at(i, j)) } } p.push([0., 0., -r[2]]); p.push([0., 0., r[2]]);
    let w = 2 * n as u32; let (s, e) = (p.len() as u32 - 2, p.len() as u32 - 1); let mut t = Vec::new();
    for i in 0..n as u32 - 2 { for j in 0..w { let k = (j + 1) % w; t.push([i * w + j, i * w + k, (i + 1) * w + j]); t.push([i * w + k, (i + 1) * w + k, (i + 1) * w + j]) } }
    for j in 0..w { let k = (j + 1) % w; t.push([k, j, s]); let o = (n as u32 - 2) * w; t.push([o + j, o + k, e]) }
    Mesh::from_triangles(p, &t)
}
fn joined(all: &[Mesh]) -> Mesh {
    let (mut p, mut t) = (Vec::new(), Vec::new());
    for m in all { let o = p.len() as u32; let m = m.triangulate(); p.extend(m.positions.iter().copied()); t.extend(m.tris().map(|v| v.map(|x| x + o))) }
    Mesh::from_triangles(p, &t)
}
/// Something to take: about as large as a hand so big takes, and put anywhere.
pub fn thing(r: &mut Rng, k: f32) -> Mesh {
    let s = k * (0.5 + r.f());
    let mut m = match r.below(9) {
        0 => tube([0.; 3], [0.016 * s; 2], 0.4 * s + r.f(), 14, true),
        1 => tube([0.; 3], [0.03 * s, 0.04 * s], 0.1 * s, 18, r.below(2) == 0),
        2 => ball([0.03 * s, 0.03 * s, 0.03 * s * (1. + r.f())], 8),
        3 => block([0.; 3], [0.08 * s, 0.05 * s, 0.004 * s]),
        4 => block([0.; 3], [r.f() * 0.2 * s + 0.002, r.f() * 0.1 * s + 0.002, r.f() * 0.05 * s + 0.002]),
        5 => tube([0.; 3], [0.004 * s; 2], 0.15 * s, 8, true),
        6 => Mesh::from_triangles(vec![[-0.1, -0.1, 0.], [0.1, -0.1, 0.], [0.1, 0.1, 0.02], [-0.1, 0.1, 0.]].iter().map(|p: &V3| mul(*p, s)).collect(), &[[0, 1, 2], [0, 2, 3]]),
        7 => block([0.; 3], [0.5, 0.4, 0.1]),
        _ => {
            // A sword: a handle told as one, a guard, a blade, a pommel.
            let grip = tube([0.; 3], [0.014 * s, 0.013 * s], 0.18 * s, 16, true);
            let n = grip.vertices();
            let mut m = joined(&[grip, block([0., 0., 0.1 * s], [0.09 * s, 0.012 * s, 0.01 * s]), block([0., 0., 0.5 * s], [0.022 * s, 0.004 * s, 0.4 * s]), ball([0.02 * s; 3], 5)]);
            let v: Vec<f32> = (0..m.vertices()).map(|i| if i < n { if m.positions[i][2] > 0. { 1. } else { 0.5 } } else { 0. }).collect();
            m.set_layer("mark:held", relay_mesh::Domain::Point, relay_mesh::Data::F32(Arc::new(v)));
            m
        }
    };
    let t = Trs { s: [1.; 3], ..r.trs() };
    if r.below(3) > 0 { m.positions = Arc::new(m.positions.iter().map(|p| t.point(*p)).collect()) }
    if r.below(20) == 0 { return Mesh::new() }
    m
}
pub struct Taken { pub h: hand::Hand, pub hold: *const CHold, pub grip: Grip, pub k: *const CHand }
pub fn grips(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut keep = Keep::default();
    let mut home = Mem::new();
    let cf = body(&mut keep, f);
    let mut hands = Vec::new();
    for name in ["hand_l", "hand_r"] {
        let (mut k, mut why) = (unsafe { std::mem::zeroed::<CHand>() }, null());
        let Ok(h) = hand::Hand::of(f, name, &[]) else { continue };
        assert!(unsafe { fingers_of(&mut *home as M, &cf, keep.text(name), none(), &mut k, &mut why) });
        hands.push((h, keep.one(k)));
    }
    let mut n = 0;
    for i in 0..if hands.is_empty() { 0 } else { times } {
        let mut mem = Mem::new();
        let m = &mut *mem as M;
        let (h, k) = &hands[r.below(hands.len())];
        if h.digits.iter().flatten().any(|f| f.skin.iter().all(|s| s.is_empty())) && h.skin.is_empty() { *said.entry("no skin".into()).or_default() += 1 }
        let mesh = thing(r, h.k);
        let mut ct = unsafe { std::mem::zeroed::<CThingOf>() };
        let ok = unsafe { grip_thing(m, &keep.mesh(&mesh), &mut ct) };
        let Some(t) = Thing::new(&mesh) else { assert!(!ok); continue };
        assert!(ok);
        assert_eq!(t.handle.map(|h| (b3(h.at), b3(h.way), h.ends.map(b))), ct.has_handle.then(|| (b3(ct.handle.at), b3(ct.handle.way), ct.handle.ends.map(b))), "{what}: {i}: handle");
        let size = len(sub(t.hi, t.lo));
        for _ in 0..40 {
            let p = if r.below(4) == 0 { mesh.positions[r.below(mesh.vertices())] } else { std::array::from_fn(|q| t.lo[q] + (t.hi[q] - t.lo[q]) * (r.f() * 1.4 - 0.2)) };
            let (most, mut d) = ([0.01, 0.05, 1.][r.below(3)], 0.);
            let ok = unsafe { grip_far(&ct, V3f(p), most, &mut d) };
            assert_eq!(t.far(p, most).map(b), ok.then(|| b(d)), "{what}: {i}: far from {p:?}");
        }
        let near = if r.below(3) == 0 { t.middle() } else { add(t.middle(), mul(r.v(), size * 0.4)) };
        let told = some(r, 3, 1.).map(|_| r.v());
        let s = grip::shape(&t, near, h.k, told);
        let cs = unsafe { grip_shape(m, &ct, V3f(near), h.k, told.as_ref().map_or(null(), |x| x)) };
        assert_eq!(shape_bits(&s), c_shape_bits(&cs), "{what}: {i}: shape");
        assert_eq!(kind_of(grip::suits(&s, h.k)), unsafe { grip_suits(&cs, h.k) });
        let one = |r: &mut Rng, other: Option<&Taken>, h: &hand::Hand, k: *const CHand| -> (Grip, CGrip) {
            let kind = (r.below(2) == 0).then(|| KINDS[r.below(7)].1);
            let now = Trs { s: [1.; 3], ..r.trs() };
            let (axis, up) = (some(r, 4, 1.).map(|_| r.v()), some(r, 2, 1.).map(|_| r.v()));
            let (roll, flip, seat) = ([0., 0., 40., -200.][r.below(4)], r.below(4) == 0, r.below(5) > 0);
            let wall = |held: &Trs| { let o = other.unwrap(); o.h.wall_in(&o.h.moves(&o.grip.digits), &held.then(&Trs::HERE.from(&o.grip.held))) };
            let ask = Ask { kind, at: near, axis, roll, flip, up, now, seat, other: if other.is_some() { Some(&wall) } else { None } };
            let a = grip::grip(h, &t, &ask);
            let ck = CAsk { has_kind: kind.is_some(), kind: kind.map_or(0, kind_of), at: near, has_axis: axis.is_some(), axis: axis.unwrap_or_default(), roll, flip, has_up: up.is_some(), up: up.unwrap_or_default(), now: trs(&now), seat, other: other.map_or(null(), |o| o.hold) };
            let c = unsafe { grip_close(m, k, &ct, &ck) };
            same_grip(&format!("{what}: {i}: {kind:?} on {}", mesh.vertices()), &a, &c);
            (a, c)
        };
        let (a, c) = one(r, None, h, *k);
        *said.entry(KINDS[c.kind as usize].0.into()).or_default() += 1;
        for size in [h.k, 0.1, 3.] {
            let mut d = 0.;
            let is = unsafe { grip_missed(&c, size, &mut d) };
            assert_eq!(a.missed(size).map(b), is.then(|| b(d)));
            let w = unsafe { grip_wrong(m, &c, size) };
            assert_eq!(a.wrong(size), (!w.is_null()).then(|| text(w)), "{what}: {i}");
        }
        let at = r.trs();
        assert_eq!(bits(&trs(&grip::hand_at(h, &a.held, &at))), bits(&unsafe { grip_hand_at(*k, &c.held, &trs(&at)) }));
        assert_eq!(bits(&trs(&grip::thing_at(h, &a.held, &at))), bits(&unsafe { grip_thing_at(*k, &c.held, &trs(&at)) }));
        if hands.len() > 1 && r.below(3) == 0 {
            let hold = CHold { hand: *k, digits: c.digits, has_on: true, grip: c, joint: h.joint, follows: false, name: null(), always: true };
            let taken = Taken { h: h.clone(), hold: &hold, grip: a, k: *k };
            let (h2, k2) = &hands[r.below(2)];
            one(r, Some(&taken), h2, *k2);
            *said.entry("both".into()).or_default() += 1;
        }
        n += 1;
    }
    n
}

// ---- what hands hold
#[repr(C)] #[derive(Clone, Copy)] pub struct SwayAsk { of: *mut c_void, goes: Option<extern "C" fn()> }
#[repr(C)] #[derive(Clone, Copy)] pub struct HoldHelp { near: NearAsk, sways: SwayAsk }
extern "C" {
    fn hold_add(m: M, f: *mut CFigure, all: *const *const c_void, n: usize, help: *const HoldHelp, at: *mut usize, why: *mut Text) -> bool;
    fn hold_hung(m: M, f: *const CFigure, bone: usize, out: *mut super::mesh::c::CMesh) -> bool;
    fn hold_drive(m: M, f: *const CFigure, c: *mut CClip, acted: bool, fist: f32);
    fn hold_standing(m: M, f: *const CFigure) -> P;
    fn hold_said(m: M, f: *const CFigure) -> List<Text>;
    fn hold_check(m: M, f: *const CFigure, out: *mut List<super::rig::RigFinding>);
    fn recipe_way_RHoldRecipe() -> *const c_void;
}
/// A body with things hung on it: in a hand, across the back, on the hip, on a bone of its own or on the hand itself.
pub fn laden(f: &Figure, r: &mut Rng) -> Figure {
    let mut f = f.clone();
    f.holds.clear();
    let g = rig::globals(&f.joints, &f.rest());
    let on: Vec<usize> = (0..f.joints.len()).filter(|j| ["hand_l", "hand_r", "pelvis", "spine_03", "head", "thumb_02_l"].contains(&f.joints[*j].name.as_str())).collect();
    for i in 0..1 + r.below(3) {
        let mut up = on[r.below(on.len())];
        if r.below(2) == 0 { up = f.joint(["hand_l", "hand_r"][r.below(2)]).unwrap_or(up) }
        let mut at = Trs { s: [1.; 3], t: add(g[up].t, mul(r.v(), 0.08)), ..r.trs() };
        let mut bone = up;
        for k in 0..r.below(3) {
            let j = f.joints.len();
            let mut named = f.joints[0].clone();
            (named.name, named.parent, named.rest) = (format!("{}_{i}_{k}", ["grip_r", "sling", "sword"][r.below(3)]), Some(bone), at.from(&rig::globals(&f.joints, &f.rest())[bone]));
            f.joints.push(named);
            bone = j;
            at.t = add(at.t, mul(r.v(), 0.05));
        }
        let k = rig::motion::scale_of(&g);
        let mut m = thing(r, k);
        if m.vertices() == 0 { continue }
        m.positions = Arc::new(m.positions.iter().map(|p| { let q = sub(*p, m.bounds().unwrap().0); add(at.t, math::turn(at.r, mul(q, 0.6))) }).collect());
        let mut m = m.triangulate();
        let t = m.faces();
        m.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(Arc::new(vec![f.parts.len() as u32 + (r.below(9) == 0) as u32; t])));
        m.set_layer("mat", relay_mesh::Domain::Face, relay_mesh::Data::U32(Arc::new(vec![f.mats.len() as u32; t])));
        if r.below(4) == 0 { m.set_layer("plate", relay_mesh::Domain::Face, relay_mesh::Data::U32(Arc::new(vec![1; t]))) }
        let n = m.vertices();
        f.mesh.append(&m);
        let mut hang = [(0u16, 0f32); 8]; hang[0] = (bone as u16, 1.);
        let mut skin = f.skin.to_vec(); skin.extend(vec![hang; n]); f.skin = skin.into();
        f.parts.push(format!("thing {i}")); f.mats.push(format!("Stuff {i}"));
    }
    f
}
fn same_holds(what: &str, f: &Figure, c: &CFigure) {
    let k = List::<*const CHold> { p: c.holds.p.cast(), n: c.holds.n, cap: c.holds.cap };
    assert_eq!(f.holds.len(), k.n, "{what}: holds");
    for (a, k) in f.holds.iter().zip(k.get()) {
        let k = unsafe { &**k };
        same_hand(what, &a.hand, unsafe { &*k.hand });
        assert_eq!((a.digits.map(|d| d.map(b)), a.always, a.on.is_some()), (k.digits.0.map(|d| d.map(b)), k.always, k.has_on), "{what}: hold");
        if let Some(o) = &a.on { same_grip(what, &o.grip, &k.grip); assert_eq!((o.joint, o.follows, o.name.as_str()), (k.joint, k.follows, text(k.name).as_str()), "{what}: on") }
    }
}
pub fn holds(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    use rig::holds;
    if f.joint("hand_l").is_none() && f.joint("hand_r").is_none() { return 0 }
    let mut n = 0;
    for i in 0..times {
        let mut f = laden(f, r);
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut cf = body(&mut keep, &f);
        let bones: Vec<String> = f.joints.iter().map(|j| j.name.clone()).filter(|n| ["grip_r_", "sling_", "sword_", "hand_"].iter().any(|k| n.starts_with(k))).collect();
        let all: Vec<relay_art::recipe::HoldRecipe> = (0..1 + r.below(3)).map(|k| relay_art::recipe::HoldRecipe {
            hand: if r.below(20) == 0 { "paw".into() } else { ["hand_r", "hand_l"][(k + i) % 2].into() },
            what: match r.below(12) { 0..=2 => None, 3 => Some(format!("Stuff {}", r.below(2))), 4 => Some("thing 0".into()), 5 if r.below(3) == 0 => Some("swrd_0_0".into()), _ => Some(bones[r.below(bones.len())].clone()) },
            at: some(r, 4, 1.).map(|_| r.v().map(|x| x as f64 * 0.1)), axis: some(r, 5, 1.).map(|_| r.v().map(|x| x as f64)), kind: (r.below(4) == 0).then(|| KINDS[r.below(7)].1),
            roll: [0., 0., 90.][r.below(3)], flip: r.below(4) == 0, seat: r.below(4) > 0, pose: (r.below(8) == 0).then(|| ["fist", "relaxed", "flat", "claw"][r.below(4)].into()), span: Default::default(),
        }).collect();
        for b in 0..f.joints.len() {
            let mut o = unsafe { std::mem::zeroed() };
            let is = unsafe { hold_hung(m, &cf, b, &mut o) };
            let a = holds::hung(&f, b);
            assert_eq!(a.is_some(), is, "{what}: {i}: hung on {b}");
            if let Some(a) = a { super::mesh::same(what, &a, &super::mesh::take(&o)) }
        }
        let ways: Vec<*const c_void> = all.iter().map(|h| read(m, &mut keep, unsafe { recipe_way_RHoldRecipe() }, h)).collect();
        let was = f.clone();
        let mut helped = Helped { f: &was, keep: Keep::default() };
        let help = HoldHelp { near: helped.help(1).near, sways: SwayAsk { of: null_mut(), goes: None } };
        let (mut at, mut why) = (0, null());
        let a = holds::add_to(&mut f, &all);
        let ok = unsafe { hold_add(m, &mut cf, ways.as_ptr(), ways.len(), &help, &mut at, &mut why) };
        let label = format!("{what}: {i}: {all:?}");
        match &a { Ok(()) => assert!(ok, "{label}: {}", text(why)), Err(e) => { assert!(!ok, "{label}: it went, {}", e.message); assert_eq!(e.message, text(why), "{label}"); *said.entry(e.message.split_whitespace().take(3).collect::<Vec<_>>().join(" ")).or_default() += 1 } }
        same_holds(&label, &f, &cf);
        super::mesh::same(&label, &f.mesh, &super::mesh::take(&cf.mesh));
        assert!(pose_bits(&f.rest()) == cf.joints.get().iter().map(|j| bits(&j.rest)).collect::<Vec<_>>(), "{label}: rest");
        assert_eq!(holds::said(&f), unsafe { hold_said(m, &cf) }.get().iter().map(|t| text(*t)).collect::<Vec<_>>());
        let (mut own, mut got) = (Vec::new(), none());
        holds::check(&f, &mut own);
        unsafe { hold_check(m, &cf, &mut got) };
        assert_eq!(own.iter().map(|o| (o.check.to_string(), matches!(o.severity, relay_art::check::Severity::Error), o.message.clone(), o.fix.to_string())).collect::<Vec<_>>(), findings(got.get()), "{label}");
        own.iter().for_each(|o| *said.entry(format!("{:?}", o.severity)).or_default() += 1);
        assert!(pose_bits(&holds::standing(&f)) == c_bits(&unsafe { hold_standing(m, &cf) }), "{label}: standing");
        for _ in 0..3 {
            let mut c = any_clip(&f, r);
            if r.below(2) == 0 { c.free = (0..r.below(3)).map(|s| (s, (0..c.frames.len()).map(|_| [0., 1., r.f()][r.below(3)]).collect())).collect() }
            let (acted, fist) = (r.below(3) == 0, r.f());
            let mut k = said_full(m, &mut keep, &c);
            holds::drive(&f, &mut c, acted, fist);
            unsafe { hold_drive(m, &cf, &mut k, acted, fist) };
            same_whole(&label, &c, &k);
            *said.entry("driven".into()).or_default() += 1;
            if c.notes.iter().any(|n| n.contains("cannot reach")) { *said.entry("short".into()).or_default() += 1 }
        }
        if f.holds.iter().any(|h| h.on.as_ref().is_some_and(|o| o.follows)) { *said.entry("follows".into()).or_default() += 1 }
        n += a.is_ok() as usize;
    }
    n
}

// ---- a whole body that reaches
#[repr(C)] #[derive(Clone, Copy)] pub struct KeptOne { line: List<usize>, by: List<f32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Wanted { at: V3, by: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CWant { line: List<usize>, to: List<Wanted> }
#[repr(C)] pub struct HelpedBy { far: List<List<f32>>, stood: List<u8> }
extern "C" {
    fn entire_outline(m: M, p: List<[f32; 2]>) -> List<[f32; 2]>;
    fn entire_outside(line: List<[f32; 2]>, p: [f32; 2]) -> f32;
    fn entire_help(m: M, f: *const CFigure, c: *mut CClip, arms: List<CWant>, held: List<KeptOne>, out: *mut HelpedBy, why: *mut Text) -> bool;
    fn entire_lead(f: *const CFigure, rest: P, p: P, line: List<usize>, to: V3, pole: *const V3, by: f32, soft: f32, far: f32);
    fn entire_balance(m: M, f: *const CFigure, c: *const CClip, when: List<u8>, cm: *mut f32, t: *mut f32) -> bool;
}
/// How much a thing is there over the frames: it comes, stays and goes; or now and then.
fn comes(r: &mut Rng, n: usize) -> Vec<f32> {
    let (a, z, e) = (r.f() * n as f32 * 0.6, n as f32 * (0.5 + 0.6 * r.f()), 1. + 8. * r.f());
    let odd = r.below(10) == 0;
    (0..n).map(|i| if odd { [0., 1., r.f()][r.below(3)] } else { ((i as f32 - a) / e).clamp(0., 1.).min(((z - i as f32) / e).clamp(0., 1.)) }).collect()
}
pub fn wholes(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    use rig::whole;
    for _ in 0..400 {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let grid = r.below(2) == 0;
        let p: Vec<[f32; 2]> = (0..r.below(30)).map(|_| if grid { [r.below(4) as f32 * 0.1, r.below(4) as f32 * -0.1] } else { [r.f(), r.f() - 0.5] }).collect();
        let c = unsafe { entire_outline(&mut *mem, keep.list(p.clone())) };
        let a = whole::outline(p);
        let two = |v: &[[f32; 2]]| v.iter().map(|x| x.map(b)).collect::<Vec<_>>();
        assert_eq!(two(&a), two(c.get()), "{what}: outline");
        for _ in 0..4 { let q = [r.f() * 1.5 - 0.2, r.f() - 0.5]; assert_eq!(b(whole::outside(&a, q)), b(unsafe { entire_outside(c, q) }), "{what}: outside") }
    }
    let all = arms(f);
    if all.is_empty() { return 0 }
    // Those the acts ask for: hands and feet, with a finger's or a tail's line now and then.
    let ends: Vec<[usize; 3]> = all.iter().copied().filter(|l| ["hand_", "foot_", "forefoot_", "head"].iter().any(|k| f.joints[l[2]].name.starts_with(k))).collect();
    let feet = rig::motion::feet(f);
    let mut n = 0;
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let bare;
        let f = if r.below(6) == 0 { let mut g = f.clone(); g.mesh = Mesh::default(); g.skin = Vec::new().into(); bare = g; &bare } else { f };
        let cf = body(&mut keep, f);
        let rest = f.rest();
        let g = rig::globals(&f.joints, &rest);
        let size = rig::motion::scale_of(&g);
        let mut c = any_clip(f, r);
        if r.below(3) == 0 { c.frames.iter_mut().for_each(|p| *p = rest.clone()) }
        c.frames.truncate(24);
        let len = c.frames.len();
        let mut line = |r: &mut Rng| -> Vec<usize> {
            let l = if ends.is_empty() || r.below(12) == 0 { all[r.below(all.len())] } else { ends[r.below(ends.len())] };
            let mut v = vec![l[2], l[1], l[0]];
            if r.below(8) == 0 { if let Some(up) = f.joints[l[0]].parent { v.push(up) } }
            v
        };
        let mut lines = vec![line(r)];
        if r.below(3) == 0 { let l = line(r); if l[0] != lines[0][0] { lines.push(l) } }
        let wants: Vec<whole::Want> = lines.iter().map(|l| {
            let by = comes(r, len);
            let far = [0.1, 0.5, 1., 2.][r.below(4)] * size;
            let (at, on) = (add(g[l[0]].t, mul(sub(r.v(), [0.5, 0.5, 0.5]), far)), mul(r.v(), 0.01 * size));
            whole::Want { line: l.clone(), to: by.iter().enumerate().map(|(i, b)| (add(at, mul(on, i as f32)), *b)).collect() }
        }).collect();
        let held: Vec<whole::Hold> = (0..r.below(3)).filter_map(|_| { let l = line(r); (!lines.iter().any(|o| o[0] == l[0]) && !feet.contains(&l[0])).then(|| whole::Hold { line: l, by: comes(r, len) }) }).collect();
        let cw: Vec<CWant> = wants.iter().map(|w| CWant { line: keep.list(w.line.clone()), to: keep.list(w.to.iter().map(|t| Wanted { at: t.0, by: t.1 }).collect()) }).collect();
        let ch: Vec<KeptOne> = held.iter().map(|h| KeptOne { line: keep.list(h.line.clone()), by: keep.list(h.by.clone()) }).collect();
        let (cw, ch) = (keep.list(cw), keep.list(ch));
        let label = format!("{what}: {i}: {:?} held {}", lines, held.len());
        let when: Vec<u8> = (0..len).map(|_| (r.below(3) > 0) as u8).collect();
        let weigh = |c: &Clip, k: &CClip, keep: &mut Keep| {
            let a = whole::balance(f, c, |i| when[i] > 0).map(|(x, y)| (b(x), b(y)));
            let (mut x, mut y) = (0., 0.);
            let is = unsafe { entire_balance(m, &cf, k, keep.list(when.clone()), &mut x, &mut y) };
            assert_eq!(a, is.then(|| (b(x), b(y))), "{label}: balance");
            a.is_some()
        };
        let mut k = said_full(m, &mut keep, &c);
        if weigh(&c, &k, &mut keep) { *said.entry("balance".into()).or_default() += 1 }
        let (mut o, mut why) = (HelpedBy { far: none(), stood: none() }, null());
        let a = whole::help(f, &mut c, &wants, &held);
        let ok = unsafe { entire_help(m, &cf, &mut k, cw, ch, &mut o, &mut why) };
        let key = match &a { Err(e) => { assert!(!ok, "{label}: it went, {e}"); assert_eq!(e, &text(why), "{label}"); e.split_whitespace().take(3).collect::<Vec<_>>().join(" ") }
            Ok(h) => {
                assert!(ok, "{label}: {}", text(why));
                assert_eq!(h.stood, o.stood.get().iter().map(|s| *s > 0).collect::<Vec<_>>(), "{label}: stood");
                assert_eq!(h.far.iter().map(|v| fs(v)).collect::<Vec<_>>(), o.far.get().iter().map(|v| fs(v.get())).collect::<Vec<_>>(), "{label}: far");
                n += 1;
                if c.did.last().is_some_and(|d| d["body"].is_string()) { "not needed".into() } else { format!("helped {}{}", lines.len(), if lines.iter().any(|l| feet.contains(&l[0])) { " leg" } else { "" }) }
            } };
        *said.entry(key).or_default() += 1;
        same_whole(&label, &c, &k);
        weigh(&c, &k, &mut keep);
        for (w, p) in wants.iter().zip(c.frames.iter().cycle().step_by(3)) {
            let (pole, by, soft, far) = ((r.below(3) == 0).then(|| r.v()), [0., 1., 0.97, r.f()][r.below(4)], [0., 0.03][r.below(2)], [f32::MAX, r.f() * size][r.below(2)]);
            let (mut a, cp) = (p.clone(), keep.pose(p));
            whole::lead(f, &g, &mut a, &w.line, w.to[0].0, pole, by, soft, far);
            unsafe { entire_lead(&cf, keep.pose(&g), cp, keep.list(w.line.clone()), w.to[0].0, pole.as_ref().map_or(null(), |p| p), by, soft, far) };
            assert!(pose_bits(&a) == c_bits(&cp), "{label}: lead {pole:?} {by} {soft} {far}");
        }
    }
    n
}

// ---- hands that take things
#[repr(C)] #[derive(Clone, Copy)] pub struct CPropBy { by: *const CHold, from: f32, to: f32 }      // c: PropHold
#[repr(C)] #[derive(Clone, Copy)] pub struct Moved1 { of: usize, at: CTrs }
extern "C" {
    fn grab_take(m: M, f: *const CFigure, c: *mut CClip, g: *const c_void, near: NearAsk, threads: u32, why: *mut Text) -> bool;
    fn grab_needs(all: *const *const c_void, n: usize) -> f64;
    fn grab_moved(m: M, c: *const CClip, time: f32) -> List<Moved1>;
    fn recipe_way_RGrab() -> *const c_void;
}
pub fn same_props(what: &str, a: &Clip, k: &CClip) {
    let props = List::<CProp> { p: k.props.p.cast(), n: k.props.n, cap: k.props.cap };
    for (a, k) in a.props.iter().zip(props.get()) {
        assert_eq!(a.led.iter().map(|l| (l.0, fs(&l.1))).collect::<Vec<_>>(), k.led.get().iter().map(|l| (l.limb, fs(l.by.get()))).collect::<Vec<_>>(), "{what}: led");
        let by = List::<CPropBy> { p: k.by.p.cast(), n: k.by.n, cap: k.by.cap };
        assert_eq!(a.by.iter().map(|x| x.1.map(b)).collect::<Vec<_>>(), by.get().iter().map(|x| [b(x.from), b(x.to)]).collect::<Vec<_>>(), "{what}: held when");
        for (a, k) in a.by.iter().zip(by.get()) { let k = unsafe { &*k.by }; same_hand(what, &a.0.hand, unsafe { &*k.hand }); let o = a.0.on.as_ref().unwrap(); same_grip(what, &o.grip, &k.grip); assert_eq!((a.0.digits.map(|d| d.map(b)), o.joint, o.follows, o.name.as_str()), (k.digits.0.map(|d| d.map(b)), k.joint, k.follows, text(k.name).as_str()), "{what}: hold") }
    }
}
/// A table before the body with things on it, one in the air, some on the floor.
pub fn laid(f: &Figure, r: &mut Rng) -> rig::stage::Stage {
    let g = rig::globals(&f.joints, &f.rest());
    let k = rig::motion::scale_of(&g);
    let mut s = rig::stage::Stage::default();
    if r.below(8) == 0 { s.floor = None }
    let high = [0.3, 0.75, 1.][r.below(3)] * k;
    let boxed = |at: V3, h: V3| Mesh::from_faces((0..8u32).map(|q| std::array::from_fn(|a| at[a] + if q >> a & 1 == 1 { h[a] } else { -h[a] })).collect(), &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]);
    let away = 0.3 + 0.3 * r.f();
    if r.below(5) > 0 { s.put("table".into(), boxed([0., -(away + 0.25) * k, high - 0.03 * k], [0.6 * k, 0.25 * k, 0.03 * k])) }
    for i in 0..1 + r.below(3) {
        let mut m = thing(r, k);
        let Some((lo, hi)) = m.bounds() else { continue };
        let on = [high, high, high, 0., 1.2 * k][r.below(5)];
        let at = [(r.f() - 0.5) * 0.8 * k, -(away + 0.05 + 0.25 * r.f()) * k, on];
        m.positions = Arc::new(m.positions.iter().map(|p| add(at, [p[0] - (lo[0] + hi[0]) / 2., p[1] - (lo[1] + hi[1]) / 2., p[2] - lo[2]])).collect());
        s.put(["cup", "old lamp", "rod"][i].into(), m);
    }
    s
}
pub fn a_grab(f: &Figure, r: &mut Rng, long: f64, what: &[String]) -> rig::grab::Grab {
    let k = rig::motion::scale_of(&rig::globals(&f.joints, &f.rest())) as f64;
    let start = [0., 0.3, 0.6][r.below(3)] * long * r.f() as f64;
    let pose = r.below(5) == 0;
    let carry = r.below(3) == 0;
    let to: Vec<rig::grab::Put> = if r.below(3) > 0 { Vec::new() } else { (0..1 + r.below(3)).map(|_| (start + r.f() as f64 * (long - start) * 1.1, [(r.f() as f64 - 0.5) * k, -(0.2 + 0.4 * r.f() as f64) * k, (0.6 + 0.6 * r.f() as f64) * k], (r.below(2) == 0).then(|| r.v().map(|x| x as f64 * 90.)))).collect() };
    rig::grab::Grab {
        hand: if r.below(40) == 0 { "paw".into() } else { ["hand_r", "hand_l"][r.below(2)].into() }, what: if r.below(30) == 0 { "cop".into() } else { what[r.below(what.len())].clone() },
        pose: pose.then(|| ["fist", "relaxed", "flat", "point", "fits"][if r.below(6) == 0 { 4 } else { r.below(4) }].into()),
        at: some(r, 5, 1.).map(|_| r.v().map(|x| x as f64 * 0.1 * k)), axis: some(r, 6, 1.).map(|_| r.v().map(|x| x as f64)), kind: (r.below(5) == 0).then(|| KINDS[r.below(7)].1), roll: [0., 0., 90.][r.below(3)], flip: r.below(4) == 0,
        start: if r.below(30) == 0 { long + 1. } else { start }, end: (r.below(2) == 0).then(|| if r.below(20) == 0 { start - 0.1 } else { start + 0.05 + r.f() as f64 * long }), reach: some(r, 4, 0.).map(|_| 0.02 + r.f() as f64), leave: some(r, 4, 0.).map(|_| 0.02 + r.f() as f64),
        carry, to, much: [1., 1., 0.5][r.below(3)],
    }
}
pub fn grabs(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    use rig::grab;
    if f.joint("hand_l").is_none() && f.joint("hand_r").is_none() { return 0 }
    let mut n = 0;
    for i in 0..times {
        let bare;
        let f = if r.below(3) == 0 { bare = laden(f, r); &bare } else { f };
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = body(&mut keep, f);
        let mut c = any_clip(f, r);
        if r.below(2) == 0 { c.frames.iter_mut().for_each(|p| *p = f.rest()) }
        if r.below(4) == 0 { c.free = vec![(r.below(2), (0..c.frames.len()).map(|_| r.f()).collect())] }
        c.stage = laid(f, r);
        let mut names: Vec<String> = c.stage.things.iter().filter(|t| t.name != "table").map(|t| t.name.clone()).collect();
        names.extend(f.joints.iter().map(|j| j.name.clone()).filter(|n| ["grip_r_", "sling_", "sword_"].iter().any(|k| n.starts_with(k))));
        if names.is_empty() { names.push("table".into()) }
        let long = c.length() as f64;
        let mut k = said_full(m, &mut keep, &c);
        let mut helped = Helped { f, keep: Keep::default() };
        let near = helped.help(1).near;
        let mut all = Vec::new();
        for step in 0..1 + r.below(4) {
            // Two hands on one thing, often.
            if step == 1 && r.below(2) == 0 { names.truncate(1) }
            let g = a_grab(f, r, long, &names);
            let way = read(m, &mut keep, unsafe { recipe_way_RGrab() }, &g);
            let label = format!("{what}: {i}, {step}: {g:?}");
            let a = grab::grab(f, &mut c, &g);
            let mut why = null();
            let ok = unsafe { grab_take(m, &cf, &mut k, way, near, 1, &mut why) };
            let key = match &a { Ok(()) => { assert!(ok, "{label}: {}", text(why)); n += 1; if g.pose.is_some() { "pose".into() } else { c.notes.last().map_or("fine".to_string(), |n| n.split_whitespace().skip(1).take(2).collect::<Vec<_>>().join(" ")) } }
                Err(e) => { assert!(!ok, "{label}: it went, {e}"); assert_eq!(e, &text(why), "{label}"); e.split_whitespace().take(3).collect::<Vec<_>>().join(" ") } };
            *said.entry(key).or_default() += 1;
            same_whole(&label, &c, &k);
            same_props(&label, &c, &k);
            if c.props.iter().any(|p| p.by.len() > 1) { *said.entry("two on one".into()).or_default() += 1 }
            for _ in 0..3 { let t = r.f() * long as f32 * 1.1; assert_eq!(grab::moved(&c, t).iter().map(|x| (x.0, bits(&trs(&x.1)))).collect::<Vec<_>>(), unsafe { grab_moved(m, &k, t) }.get().iter().map(|x| (x.of, bits(&x.at))).collect::<Vec<_>>(), "{label}: moved") }
            all.push((g, way));
        }
        let acts: Vec<_> = all.iter().map(|x| (relay_art::recipe::Act::Grab(Box::new(x.0.clone())), Default::default())).collect();
        let ways: Vec<_> = all.iter().map(|x| x.1).collect();
        assert_eq!(grab::needs(&acts).to_bits(), unsafe { grab_needs(ways.as_ptr(), ways.len()) }.to_bits());
    }
    n
}

// ---- a recipe's steps
use relay_art::recipe::{Act, KeyAt, NoSpan, Spot};
#[repr(C)] #[derive(Clone, Copy)] pub struct ActHelp { pub near: NearAsk, pub threads: u32, pub of: *mut c_void, pub fall: *const c_void, pub face: *const c_void, pub stand: StandAsk }
extern "C" {
    fn act_work(m: M, f: *const CFigure, c: *mut CClip, nth: usize, acts: List<u8>, done: List<CClip>, help: *const ActHelp, why: *mut Text) -> bool;
    fn recipe_way_RActNoSpans() -> *const c_void;
}
pub const FACE: [f64; 3] = [0., 0., 0.];
fn ends(f: &Figure, r: &mut Rng) -> String {
    let all: Vec<&str> = f.joints.iter().map(|j| j.name.as_str()).filter(|n| ["hand_l", "hand_r", "foot_l", "foot_r", "head", "forefoot_l", "ball_l", "lowerarm_r"].contains(n)).collect();
    if r.below(40) == 0 { "hnd_l".into() } else if all.is_empty() || r.below(10) == 0 { f.joints[r.below(f.joints.len())].name.clone() } else { all[r.below(all.len())].into() }
}
pub fn any_act(f: &Figure, r: &mut Rng, long: f64, nth: usize) -> Act {
    let g = rig::globals(&f.joints, &f.rest());
    let k = rig::motion::scale_of(&g) as f64;
    let t = |r: &mut Rng| r.f() as f64 * long;
    let end = |r: &mut Rng, s: f64| (r.below(2) == 0).then(|| s + r.f() as f64 * (long - s));
    let fade = [0., 0.1, 0.25][r.below(3)];
    let start = if r.below(2) == 0 { 0. } else { t(r) * 0.6 };
    let near = |r: &mut Rng, b: &str, wide: f64| {
        let p = f.joint(b).map_or([0.; 3], |j| g[j].t);
        let q: V3 = r.v();
        if r.below(4) == 0 { let on = &f.joints[r.below(f.joints.len())].name; Spot::On(match r.below(8) { 0 => format!("{on}+0,.05,.1"), 1 => format!("{on}^.1,0,.1"), 2 => "nobody".into(), _ => on.clone() }) } else { Spot::At(std::array::from_fn(|i| p[i] as f64 + (q[i] as f64) * wide * k)) }
    };
    let mut keys = |r: &mut Rng, b: &str| -> Vec<(f64, Spot)> { let w = [0.1, 0.4, 1.][r.below(3)]; (0..1 + r.below(3)).map(|_| (t(r), near(r, b, w))).collect() };
    let of = |r: &mut Rng| f.joints[r.below(f.joints.len())].name.clone();
    let d3 = |r: &mut Rng, by: f64| -> [f64; 3] { r.v().map(|x| x as f64 * by) };
    match r.below(20) {
        0 | 1 => { let bone = of(r); Act::Key { bone, keys: (0..1 + r.below(4)).map(|_| KeyAt { t: if r.below(60) == 0 { long + 1. } else { t(r) }, rot: (r.below(4) > 0).then(|| d3(r, 90.)), at: (r.below(3) == 0).then(|| d3(r, 0.1)), ease: [Ease::Smooth, Ease::Stop, Ease::Linear, Ease::Hold, Ease::In, Ease::Out][r.below(6)] }).collect(), add: r.below(2) == 0 } }
        2 => Act::Face { name: if f.morphs.is_empty() || r.below(8) == 0 { "smle".into() } else { f.morphs[r.below(f.morphs.len())].name.clone() }, keys: (0..1 + r.below(4)).map(|_| (t(r), r.f() as f64)).collect() },
        3..=8 => {
            let bone = ends(f, r);
            let to = keys(r, &bone);
            Act::Reach { to, pole: (r.below(4) == 0).then(|| near(r, &bone, 1.)), start, end: end(r, start), fade, rot: (r.below(4) == 0).then(|| d3(r, 90.)), held: (r.below(4) == 0 && bone.starts_with("hand")).then(|| rig::palm::Held { palm: Some(d3(r, 1.)), fingers: (r.below(2) == 0).then(|| d3(r, 1.)) }), chain: if r.below(6) == 0 { 1 + r.below(5) as u32 } else { 2 }, body: nth % 3 > 0 && r.below(2) == 0, bone }
        }
        9 => { let bone = if f.joint("head").is_some() { "head".into() } else { of(r) }; Act::Aim { to: keys(r, &bone), start, end: end(r, start), fade, most: [30., 70., 180.][r.below(3)], bone } }
        10 => Act::Plant { bones: (0..r.below(3)).map(|_| ends(f, r)).collect(), start, end: end(r, start), fade },
        11 => Act::Touch { parts: ["hands", "hand_l", "feet", "seat"].iter().filter(|_| r.below(4) == 0).map(|s| s.to_string()).collect(), start, end: end(r, start), fade: some(r, 2, fade) },
        12 => Act::Layer { clip: if r.below(12) == 0 { "nxt".into() } else { "next".into() }, bones: (0..r.below(3)).map(|_| of(r)).collect(), weight: [1., 0.5][r.below(2)], start, fade, add: r.below(2) == 0 },
        13 => Act::Spring { bone: of(r), stiff: [200., 60.][r.below(2)], damp: [10., 3.][r.below(2)], heavy: [0., 1.][r.below(2)] },
        14 => [Act::Loop { blend: 0.02 + r.f() as f64 * 0.3 }, Act::Speed { by: 0.5 + r.f() as f64 }][r.below(2)].clone(),
        15 => { let a = t(r) * 0.5; Act::Trim { start: a, end: if r.below(8) == 0 { long * 2. } else { a + (long - a) * (0.4 + 0.6 * r.f() as f64) } } }
        16 => [Act::Reverse, Act::Mirror][r.below(2)].clone(),
        17 => { let turn = r.below(2) == 0; [Act::RootMotion { turn }, Act::InPlace { turn }][r.below(2)].clone() }
        18 => Act::Turn { by: r.s() as f64 * 170., stand: ["", "next", "nxt"][[0, 0, 0, 1, 1, 2][r.below(6)]].into() },
        _ => {
            let legs = act::gait(f, &a_walk()).map_or(0.9, |g| g.2);
            let mut w = any_walk(f, r, legs);
            if r.below(3) == 0 { w.path = (0..1 + r.below(2)).map(|k| [r.s() as f64 * legs, -(k as f64 * 2. + 1.) * legs]).collect() }
            if r.below(3) == 0 { w.turn = r.s() as f64 * 90. }
            if r.below(3) == 0 { w.start = Some(if r.below(2) == 0 { String::new() } else { "next".into() }) }
            if r.below(3) == 0 { w.stop = Some(String::new()) }
            if r.below(8) == 0 { w.over = Some(if r.below(2) == 0 { Vec::new() } else { vec!["table".into()] }) }
            Act::Walk(Box::new(w))
        }
    }
}
pub fn works(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    let mut f = f.clone();
    if f.morphs.is_empty() { f.morphs = ["smile", "blink_l"].iter().map(|n| rig::Morph { name: n.to_string(), moves: Vec::new() }).collect() }
    let f = &f;
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = body(&mut keep, f);
        let mut next = any_clip(f, r);
        next.name = "next".into();
        let cn = keep.clip(&next);
        let (done, cdone) = (vec![next], keep.list(vec![cn]));
        let mut c = match i % 3 { 0 => said_clip(f, r), 1 => low_clip(f, r), _ => { let mut c = any_clip(f, r); if r.below(2) == 0 { c.stage = laid(f, r) } if r.below(2) == 0 && !f.morphs.is_empty() { c.morphs = vec![vec![0.; f.morphs.len()]; c.frames.len()] } c } };
        c.props.clear();
        let mut k = said_full(m, &mut keep, &c);
        let mut helped = Helped { f, keep: Keep::default() };
        let h = helped.help(1);
        let help = ActHelp { near: h.near, threads: 1 + (i % 2) as u32, of: null_mut(), fall: null(), face: null(), stand: h.stand };
        let acts: Vec<(Act, NoSpan)> = (0..1 + r.below(5)).map(|k| (any_act(f, r, c.length() as f64, k), NoSpan::default())).collect();
        let ways = read(m, &mut keep, unsafe { recipe_way_RActNoSpans() }, &acts).cast::<List<u8>>();
        for nth in 0..acts.len() {
            if c.frames.len() < 3 { break }
            let label = format!("{what}: {i}, {nth} of {acts:?}");
            // As it goes for a whole clip: a walk that has a length of its own is given that much.
            if let Act::Walk(w) = &acts[nth].0 {
                let long = if w.path.is_empty() { act::stride(f, w).map(|s| s / w.speed * rig::turning::beats(w)) } else { act::along_path(f, w).map(|x| x.1) };
                if let Ok(s) = long { let n = ((s * c.fps as f64).round() as usize).clamp(3, 200) + 1; c = Clip { fps: c.fps, looped: c.looped && w.start.is_none() && w.stop.is_none(), frames: vec![f.rest(); n], stage: c.stage.clone(), ..Clip::default() }; k = said_full(m, &mut keep, &c) }
            }
            let a = act::work(f, &mut c, nth, &acts, &done);
            let mut why = null();
            let ok = unsafe { act_work(m, &cf, &mut k, nth, *ways, cdone, &help, &mut why) };
            let word = format!("{:?}", acts[nth].0).split(|c: char| !c.is_alphanumeric()).next().unwrap().to_string();
            match &a {
                Ok(()) => { assert!(ok, "{label}: {}", text(why)); n += 1; *said.entry(word).or_default() += 1; if c.notes.iter().any(|n| n.contains("short of its place")) { *said.entry("short".into()).or_default() += 1 } }
                Err(e) => { assert!(!ok, "{label}: it went, {e}"); assert_eq!(e, &text(why), "{label}"); *said.entry(format!("{word}: no")).or_default() += 1 }
            }
            // What is refused half way is thrown away.
            if a.is_err() { break }
            same_whole(&label, &c, &k);
            assert_eq!(c.expects.len(), k.expects.n, "{label}");
        }
    }
    n
}
#[repr(C)] #[derive(Clone, Copy)] pub struct PlayHelp { near: NearAsk, threads: u32, of: *mut c_void, lives: *const c_void }
unsafe extern "C" {
    fn show_play(m: M, f: *const CFigure, c: *mut CClip, plays: *const [u64; 26], n: usize, fresh: bool, long: bool, first: P, h: *const PlayHelp, why: *mut Text) -> bool;
    fn recipe_way_RPlay() -> *const c_void;
}
/// A body whose face does nothing by itself: that is another part's.
pub fn faceless(f: &Figure) -> Figure {
    let mut f = f.clone();
    f.morphs.clear();
    for j in &mut f.joints { if j.name.contains("eye") { j.name = j.name.replace("eye", "orb") } }
    f
}
pub fn any_play(f: &Figure, r: &mut Rng) -> rig::acting::Play {
    use rig::acting::{beast, fight, gesture, Play, What, STANCES, STYLES};
    let four = beast::is(f);
    let what = if four { [What::Idle, What::Look, What::Strike, What::Hit, What::Fall, What::Gesture, What::Gesture, What::Strike, What::Stance][r.below(9)] } else { [What::Stance, What::Idle, What::Look, What::Strike, What::Strike, What::Strike, What::Block, What::Dodge, What::Jump, What::Hit, What::Fall, What::Gesture, What::Gesture, What::Gesture][r.below(14)] };
    let of = |r: &mut Rng, v: &[&str]| v[r.below(v.len())].to_string();
    let odd = r.below(60) == 0;
    let kind = if odd { "sideways".into() } else { match what {
        What::Strike => if four != (r.below(40) == 0) { of(r, &beast::STRIKES) } else { of(r, &fight::STRIKES) },
        What::Block => if r.below(4) == 0 { String::new() } else { of(r, &fight::BLOCKS) },
        What::Dodge => if r.below(6) == 0 { String::new() } else { of(r, &fight::DODGES) },
        What::Fall => if r.below(6) == 0 { String::new() } else { of(r, &fight::FALLS) },
        What::Gesture => if four != (r.below(40) == 0) { of(r, &beast::GESTURES) } else { of(r, &gesture::GESTURES) },
        What::Jump => of(r, &["", "", "start", "loop", "land"]),
        What::Hit => of(r, &["", "head"]),
        _ => String::new(),
    } };
    let tall = f.mesh.bounds().map_or(1.7, |b| b.1[2] - b.0[2]) as f64;
    let n = |r: &mut Rng, a: f64, z: f64| a + (z - a) * r.f() as f64;
    Play {
        what, kind,
        seconds: (r.below(4) == 0).then(|| n(r, 0.3, 4.)), hold: if r.below(3) == 0 { n(r, 0., 1.) } else { 0. }, power: if r.below(2) == 0 { 1. } else { n(r, 0.1, 2.4) },
        side: [None, None, Some(0), Some(1)][r.below(4)],
        at: match r.below(3) { 0 => { let (x, y, z) = (n(r, -0.7, 0.7) * tall, n(r, -0.9, 0.2) * tall, n(r, 0., 1.2) * tall); Some(relay_art::recipe::Spot::At([x, y, z])) } 1 if r.below(4) == 0 => Some(relay_art::recipe::Spot::On(of(r, &["head", "hand_r", "nowhere", "pelvis"]))), _ => None },
        far: (r.below(4) == 0).then(|| n(r, -0.1, 1.2) * tall), high: (r.below(4) == 0).then(|| n(r, 0., 0.5) * tall), way: (r.below(3) == 0).then(|| if r.below(3) == 0 { [90., 180., -90., -180.][r.below(4)] } else { n(r, -170., 170.) }),
        stance: (r.below(3) == 0).then(|| if r.below(40) == 0 { "upside".into() } else { of(r, &STANCES) }), style: (r.below(4) == 0).then(|| of(r, &STYLES)),
        seed: r.below(1000) as u64, count: [1, 1, 2, 3][r.below(4)], start: String::new(),
    }
}
pub fn plays(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut plain = faceless(f);
    // A beast's lips and nose are its acting's own.
    if rig::acting::beast::is(f) { plain.morphs = ["else", "snarl", "sniff_l", "sniff_r"].iter().map(|n| rig::Morph { name: n.to_string(), moves: Vec::new() }).collect() }
    let mut n = 0;
    for i in 0..times {
        let mut f = plain.clone();
        // Now and then with something in its hands.
        if i % 3 == 1 && (plain.joint("hand_l").is_some() || plain.joint("hand_r").is_some()) {
            let mut g = laden(&f, r);
            let bones: Vec<String> = g.joints.iter().map(|j| j.name.clone()).filter(|n| ["grip_r_", "sling_", "sword_"].iter().any(|k| n.starts_with(k))).collect();
            let all: Vec<_> = (0..1 + r.below(2)).filter(|_| !bones.is_empty()).map(|k| relay_art::recipe::HoldRecipe { hand: ["hand_r", "hand_l"][k].into(), what: Some(bones[r.below(bones.len())].clone()), at: None, axis: None, kind: None, roll: 0., flip: false, seat: true, pose: None, span: Default::default() }).collect();
            if rig::holds::add_to(&mut g, &all).is_ok() { f = g }
        }
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = body(&mut keep, &f);
        let mut helped = Helped { f: &f, keep: Keep::default() };
        let help = PlayHelp { near: helped.help(1).near, threads: 1 + (i % 2) as u32, of: null_mut(), lives: null() };
        let fresh = r.below(3) > 0;
        let long = fresh && r.below(5) == 0;
        let mut c = if fresh { Clip { fps: [30f32, 24., 60.][r.below(3)], looped: r.below(4) == 0, frames: vec![f.rest(); if long { 10 + r.below(200) } else { 1 }], ..Clip::default() } } else { said_clip(&f, r) };
        c.props.clear();
        if r.below(4) == 0 { c.stage = laid(&f, r) }
        if !plain.morphs.is_empty() { c.morphs = (0..c.frames.len()).map(|_| (0..4).map(|_| if fresh { 0. } else { r.f() }).collect()).collect() }
        let first = if fresh { if r.below(5) == 0 { Some(any_clip(&f, r).frames[0].clone()) } else { None } } else { c.frames.last().cloned() };
        let list: Vec<rig::acting::Play> = (0..[1, 1, 2, 3, 5][r.below(5)]).map(|_| any_play(&f, r)).collect();
        let mut k = said_full(m, &mut keep, &c);
        let given: Vec<[u64; 26]> = list.iter().map(|p| unsafe { *read(m, &mut keep, recipe_way_RPlay(), p).cast::<[u64; 26]>() }).collect();
        let at = first.as_ref().map_or(none(), |p| keep.pose(p));
        let label = format!("{what}: {i}: fresh {fresh} long {long} {list:?}");
        let mut why = null();
        let a = rig::acting::play(&f, &mut c, &list, fresh, long, first);
        let was = k.frames.n;
        let ok = unsafe { show_play(m, &cf, &mut k, given.as_ptr(), given.len(), fresh, long, at, &help, &mut why) };
        match &a {
            Ok(()) => { assert!(ok, "{label}: {}", text(why)); n += 1; for p in &list { *said.entry(format!("{:?} {}", p.what, p.kind)).or_default() += 1 } }
            Err(e) => { assert!(!ok, "{label}: it went, {e}"); assert_eq!(e, &text(why), "{label}"); *said.entry(format!("no: {}", e.split_whitespace().take(4).collect::<Vec<_>>().join(" "))).or_default() += 1; continue }
        }
        // FIND=1: goes on, so that all that differ are seen at once.
        if std::env::var("FIND").is_ok() { if std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| same_whole("", &c, &k))).is_err() { let all: Vec<_> = c.frames.iter().zip(k.frames.get()).enumerate().filter_map(|(i, (a, k))| { let k = k.get(); let j = (0..a.len()).find(|j| bits(&trs(&a[*j])) != bits(&k[*j]))?; let far = (0..a.len()).map(|j| len(sub(a[j].t, k[j].t)) + (0..4).map(|q| (a[j].r[q] - k[j].r[q]).abs()).sum::<f32>()).fold(0f32, f32::max); Some((i, j, far)) }).collect(); println!("WHERE base {was} of {}, {} differ: {:?}, hill {:?}", c.frames.len(), all.len(), &all[..all.len().min(5)], c.roam.under); println!("DIFFERS {label}") } } else { same_whole(&label, &c, &k) }
    }
    n
}

// ---- c/roam: down and up again
#[repr(C)] #[derive(Clone, Copy)] pub struct LapAsk { of: *mut c_void, on: extern "C" fn(*mut c_void, M, *const CFigure, P, List<P>, *const [usize; 3], usize, *const List<f32>, bool, f32), flat: extern "C" fn(*mut c_void, M, *const CFigure, P, List<P>, *const [usize; 3], usize, *const List<f32>), calm: extern "C" fn(*mut c_void, M, List<P>, *const [usize; 3], usize, *const List<f32>, f32) }
#[repr(C)] #[derive(Clone, Copy)] pub struct RoamHelp { near: NearAsk, stand: StandAsk, lap: LapAsk, threads: u32 }
fn back(p: P) -> Vec<math::Trs> { p.get().iter().map(|t| math::Trs { t: t.t, r: t.r, s: t.s }).collect() }
/// The Rust's own answer, put into the frames given.
fn with(frames: List<P>, arms: *const [usize; 3], many: usize, much: *const List<f32>, does: impl FnOnce(&mut Vec<Vec<math::Trs>>, &[[usize; 3]], [Vec<f32>; 2])) {
    let mut all: Vec<_> = frames.get().iter().map(|p| back(*p)).collect();
    let much = [0, 1].map(|k| unsafe { *much.add(k) }.get().to_vec());
    does(&mut all, unsafe { std::slice::from_raw_parts(arms, many) }, much);
    for (p, a) in frames.get().iter().zip(&all) { for (j, t) in a.iter().enumerate() { unsafe { *p.p.add(j) = trs(t) } } }
}
extern "C" fn on_thighs(of: *mut c_void, _: M, _: *const CFigure, rest: P, frames: List<P>, arms: *const [usize; 3], many: usize, much: *const List<f32>, fell: bool, fps: f32) { let f = unsafe { &*of.cast::<Figure>() }; with(frames, arms, many, much, |a, arms, much| rig::lap::on_thighs(f, &back(rest), a, arms, &much, fell, fps)) }
extern "C" fn flat(of: *mut c_void, _: M, _: *const CFigure, rest: P, frames: List<P>, arms: *const [usize; 3], many: usize, much: *const List<f32>) { let f = unsafe { &*of.cast::<Figure>() }; with(frames, arms, many, much, |a, arms, much| rig::lap::flat(f, &back(rest), a, arms, much)) }
extern "C" fn calm(_: *mut c_void, _: M, frames: List<P>, arms: *const [usize; 3], many: usize, held: *const List<f32>, most: f32) { with(frames, arms, many, held, |a, arms, held| rig::lap::calm(a, arms, &held, most)) }
pub fn roam_help(helped: &mut Helped, f: &Figure, threads: u32) -> RoamHelp { let h = helped.help(threads); RoamHelp { near: h.near, stand: h.stand, lap: LapAsk { of: (f as *const Figure).cast_mut().cast(), on: on_thighs, flat, calm }, threads } }
unsafe extern "C" {
    fn go_moves(m: M, f: *const CFigure, c: *mut CClip, moves: *const c_void, n: usize, fresh: bool, first: P, help: *const RoamHelp, why: *mut Text) -> bool;
    fn recipe_way_RGo() -> *const c_void;
}
const GO: usize = 12;
pub fn any_go(r: &mut Rng) -> rig::go::Go {
    use rig::go::{Go, To};
    let n = |r: &mut Rng, a: f64, z: f64| a + (z - a) * r.f() as f64;
    Go {
        to: [To::Stand, To::Knee, To::Kneel, To::Heels, To::Sit, To::Sit, To::Fours, To::Crawl, To::Belly, To::Lie, To::Back, To::Stand][r.below(12)],
        seconds: (r.below(4) == 0).then(|| n(r, 0.4, 5.)), hold: if r.below(3) == 0 { n(r, 0., 4.) } else { 0. }, knee: r.below(2), hands: r.below(4) > 0,
        on: (r.below(4) == 0).then(|| [0., 0.45, 0.6, 1.4, n(r, 0., 0.8)][r.below(5)]), speed: [0.5, 0.25, n(r, 0.1, 1.2)][r.below(3)], cycles: 1 + r.below(3) as u32, start: String::new(),
    }
}
/// Something behind it to sit on, or beside where it would, or none.
fn seats(f: &Figure, r: &mut Rng) -> rig::stage::Stage {
    let k = rig::motion::scale_of(&rig::globals(&f.joints, &f.rest()));
    let mut s = rig::stage::Stage::default();
    let turned = [0., 0.3 * r.f()][r.below(2)];
    for i in 0..[0, 1, 1, 1, 2][r.below(5)] {
        let (half, high) = ([(0.15 + 0.4 * r.f()) * k, (0.08 + 0.25 * r.f()) * k], [0.45, 0.3, 0.6, 0.1, 0.8][r.below(5)] * k);
        let at = [(r.f() - 0.5) * [0.1, 1.5][r.below(2)] * k, (0.25 + 0.6 * r.f()) * k + turned];
        s.put(["chair", "old log"][i].into(), Mesh::from_faces((0..8u32).map(|q| [at[0] + if q & 1 == 1 { half[0] } else { -half[0] }, at[1] + if q & 2 == 2 { half[1] } else { -half[1] }, if q & 4 == 4 { high } else { 0. }]).collect(), &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]));
    }
    s
}
pub fn goes(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = body(&mut keep, f);
        let mut helped = Helped { f, keep: Keep::default() };
        let help = roam_help(&mut helped, f, 1 + (i % 2) as u32);
        let fresh = r.below(3) > 0;
        let mut c = if fresh { Clip { fps: [30f32, 24., 60.][r.below(3)], looped: r.below(3) == 0, frames: vec![f.rest(); [0, 1, 1, 260][r.below(4)]], ..Clip::default() } } else { said_clip(f, r) };
        c.props.clear();
        if r.below(3) > 0 { c.stage = seats(f, r) }
        // Mostly from how it stands: what a walk ends in is seldom that.
        if !fresh && r.below(4) > 0 { let (n, rest) = (c.frames.len(), f.rest()); c.frames[n - 1] = rest }
        let first = if fresh { f.rest() } else { c.frames.last().unwrap().clone() };
        let list: Vec<_> = (0..[1, 1, 2, 3, 5][r.below(5)]).map(|_| any_go(r)).collect();
        let mut k = said_full(m, &mut keep, &c);
        let size = std::mem::size_of::<[u64; GO]>();
        let given: Vec<[u64; GO]> = list.iter().map(|p| unsafe { *read(m, &mut keep, recipe_way_RGo(), p).cast::<[u64; GO]>() }).collect();
        assert_eq!(size * list.len(), std::mem::size_of_val(&given[..]));
        let at = keep.pose(&first);
        let label = format!("{what}: {i}: fresh {fresh} looped {} fps {} {list:?}", c.looped, c.fps);
        let mut why = null();
        let was = k.frames.n;
        let a = rig::go::go(f, &mut c, &list, fresh, first);
        let ok = unsafe { go_moves(m, &cf, &mut k, given.as_ptr().cast(), given.len(), fresh, at, &help, &mut why) };
        match &a {
            Ok(()) => { assert!(ok, "{label}: {}", text(why)); n += 1; for p in &list { *said.entry(format!("{:?}", p.to)).or_default() += 1 } }
            Err(e) => { assert!(!ok, "{label}: it went, {e}"); assert_eq!(e, &text(why), "{label}"); *said.entry(format!("no: {}", e.split_whitespace().take(5).collect::<Vec<_>>().join(" "))).or_default() += 1; continue }
        }
        if std::env::var("FIND").is_ok() { if std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| same_whole("", &c, &k))).is_err() { let all: Vec<_> = c.frames.iter().zip(k.frames.get()).enumerate().filter_map(|(i, (a, k))| { let k = k.get(); let j = (0..a.len()).find(|j| bits(&trs(&a[*j])) != bits(&k[*j]))?; let far = (0..a.len()).map(|j| len(sub(a[j].t, k[j].t)) + (0..4).map(|q| (a[j].r[q] - k[j].r[q]).abs()).sum::<f32>()).fold(0f32, f32::max); Some((i, j, far)) }).collect(); println!("WHERE base {was} of {} against {}, {} differ: {:?}", c.frames.len(), k.frames.n, all.len(), &all[..all.len().min(5)]); println!("DIFFERS {label}") } } else { same_whole(&label, &c, &k) }
    }
    n
}

unsafe extern "C" {
    fn roam_go(m: M, f: *const CFigure, c: *mut CClip, r: *const c_void, fresh: bool, first: P, last: P, threads: u32, why: *mut Text) -> bool;
    fn recipe_way_RRoam() -> *const c_void;
}
const ROAM: usize = 26;
/// A move of a kind: mostly as one would ask for it, so big a body as this is, now and then what it can not.
pub fn any_roam(r: &mut Rng, how: rig::roam::How, k: f64, looped: bool, beast: bool) -> rig::roam::Roam {
    use rig::roam::{How, Roam};
    let mut o = Roam::new(how);
    let n = |r: &mut Rng, a: f64, z: f64| a + (z - a) * r.f() as f64;
    let some = |r: &mut Rng, of: usize, a: f64, z: f64| (r.below(of) == 0).then(|| if r.below(12) == 0 { [n(r, 0., 3. * z), 100. * z, 1e9, 0.][r.below(4)] } else { n(r, a, z) });
    let slow = k.sqrt();
    match how {
        How::Stairs => { o.way = ["up", "down"][r.below(2)].into(); o.count = [1, 2, 3, 5, 8, 0][r.below(6)]; o.high = some(r, 3, 0.1 * k, 0.24 * k); o.deep = some(r, 3, 0.2 * k, 0.4 * k); o.wide = some(r, 4, 0.6, 3.); o.speed = some(r, 3, 0.3 * slow, 1.6 * slow); o.by = [1, 1, 2, 0, 3][r.below(5)]; o.hand = [None, None, Some(0), Some(1)][r.below(4)] }
        How::Ladder => { o.way = ["up", "down"][r.below(2)].into(); o.count = [8, 10, 12, 7, 3][r.below(5)]; o.high = some(r, 3, 0.2 * k, 0.36 * k); o.speed = some(r, 3, 0.2 * slow, 0.7 * slow) }
        How::Mantle | How::Hang | How::PullUp | How::Drop => { o.high = some(r, 1, 0.5 * k, 2.8 * k); if how != How::Mantle && r.below(2) == 0 { o.high = Some(n(r, 2.1, 2.7) * k) } o.wide = some(r, 4, 0.6, 3.); if how == How::Hang { o.seconds = some(r, 3, 1., 7.) } }
        How::Shimmy => { o.way = ["left", "right"][r.below(2)].into(); o.high = some(r, 3, 2.1 * k, 2.8 * k); o.speed = some(r, 3, 0.15 * slow, 0.45 * slow); o.wide = some(r, 4, 0.6, 3.) }
        How::Vault => { o.high = some(r, 2, 0.6 * k, 1.2 * k); o.deep = some(r, 3, 0.05, 0.6 * k); o.speed = some(r, 2, 2.9 * slow, 5.5 * slow); o.wide = some(r, 4, 0.6, 3.) }
        How::Rope => { o.way = ["up", "down"][r.below(2)].into(); o.speed = some(r, 3, 0.1 * slow, 0.35 * slow) }
        How::Cliff => { o.way = ["up", "down"][r.below(2)].into(); o.count = r.below(9) as u32; o.speed = some(r, 3, 0.05 * slow, 0.2 * slow) }
        How::Swim => { o.part = if looped { ["tread", "crawl", "breast", "under", "crawl"][r.below(5)] } else { "dive" }.into(); if r.below(12) == 0 { o.part = "dive".into() } o.speed = some(r, 3, 0.7 * slow, 1.4 * slow); o.high = some(r, 2, 0., 3. * k); o.seconds = some(r, 4, 1., 3.) }
        How::Fly => {
            o.part = if looped { ["hover", "forward", "glide", "flap", "fall", "skydive", "parachute"][r.below(if beast { 4 } else { 7 })] } else { ["take_off", "land"][r.below(2)] }.into();
            if r.below(15) == 0 { o.part = ["land", "hover", "skydive"][r.below(3)].into() }
            if r.below(2) == 0 { o.way = "ahead".into() }
            o.speed = some(r, 3, 3., 20.); o.high = some(r, 3, 0.5 * k, 6. * k); o.seconds = some(r, 3, 1., 5.); o.bank = [None, Some(0.), Some(n(r, -50., 50.))][r.below(3)]; if r.below(3) == 0 { o.power = r.f() as f64 }
        }
    }
    o.travel = r.below(2) == 0;
    o
}
/// Moves one after another in a clip, what goes on from what before it and what does not.
pub fn roams(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    use rig::roam::How;
    let k = rig::motion::scale_of(&rig::globals(&f.joints, &f.rest())) as f64;
    let beast = rig::acting::beast::is(f);
    let mut n = 0;
    let mut ended: Vec<Vec<math::Trs>> = vec![f.rest()];
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = body(&mut keep, f);
        let looped = r.below(2) == 0;
        let list: Vec<How> = if beast && r.below(8) > 0 { [vec![How::Fly], vec![How::Fly, How::Fly]][r.below(2)].clone() } else if looped { vec![[How::Stairs, How::Ladder, How::Hang, How::Shimmy, How::Rope, How::Cliff, How::Swim, How::Swim, How::Fly, How::Fly, How::Vault][r.below(11)]] } else {
            [vec![How::Stairs], vec![How::Ladder], vec![How::Mantle], vec![How::Hang, How::PullUp], vec![How::Hang, How::Drop], vec![How::Vault], vec![How::Swim], vec![How::Fly, How::Fly], vec![How::Stairs, How::Stairs], vec![How::PullUp, How::Stairs], vec![How::Drop], vec![How::Mantle, How::Swim], vec![How::Ladder, How::Ladder], vec![How::Fly], vec![How::Shimmy], vec![How::Mantle, How::Mantle, How::Fly]][r.below(16)].clone()
        };
        let mut fresh = r.below(4) > 0;
        let mut c = if fresh { Clip { fps: [30f32, 24., 60.][r.below(3)], looped, frames: vec![f.rest()], ..Clip::default() } } else { let mut c = said_clip(f, r); c.looped = looped; c };
        c.props.clear();
        if r.below(3) == 0 { c.stage = seats(f, r) }
        for (nth, how) in list.iter().enumerate() {
            let mut g = any_roam(r, *how, k, looped, beast);
            if list.len() == 2 && nth == 1 && *how == How::Fly && r.below(5) > 0 { g.part = "land".into(); if r.below(2) == 0 { g.high = None } }
            if list.len() == 2 && nth == 0 && *how == How::Fly { g.part = "take_off".into() }
            let pose = |r: &mut Rng| (r.below(3) == 0).then(|| ended[r.below(ended.len())].clone());
            let first = if fresh { pose(r) } else { c.frames.last().cloned() };
            let last = pose(r);
            let mut ck = said_full(m, &mut keep, &c);
            let given = read(m, &mut keep, unsafe { recipe_way_RRoam() }, &g);
            let (a, b) = (keep.pose(&first.clone().unwrap_or_default()), keep.pose(&last.clone().unwrap_or_default()));
            let label = format!("{what}: {i}: {nth}: fresh {fresh} looped {looped} fps {} first {} last {} {g:?}", c.fps, first.is_some(), last.is_some());
            let mut why = null();
            let is = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| rig::roam::go(f, &mut c, &g, fresh, first.clone(), last.clone())));
            let Ok(is) = is else { println!("PANIC {label}"); break };
            let ok = unsafe { roam_go(m, &cf, &mut ck, given.cast(), fresh, a, b, 1 + (i % 2) as u32, &mut why) };
            let word = format!("{how:?} {} {}", g.part, g.way);
            match &is {
                Ok(()) => { assert!(ok, "{label}: {}", text(why)); n += 1; *said.entry(word).or_default() += 1 }
                Err(e) => { assert!(!ok, "{label}: it went, {e}"); assert_eq!(e, &text(why), "{label}"); *said.entry(format!("no: {}", e.split_whitespace().take(5).collect::<Vec<_>>().join(" "))).or_default() += 1; break }
            }
            if !c.roam.away.is_empty() { *said.entry("put away".into()).or_default() += 1 }
            if std::env::var("FIND").is_ok() {
                if let Err(e) = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| same_whole("", &c, &ck))) {
                    let all: Vec<_> = c.frames.iter().zip(ck.frames.get()).enumerate().filter_map(|(i, (a, k))| { let k = k.get(); let j = (0..a.len()).find(|j| bits(&trs(&a[*j])) != bits(&k[*j]))?; let far = (0..a.len()).map(|j| len(sub(a[j].t, k[j].t)) + (0..4).map(|q| (a[j].r[q] - k[j].r[q]).abs()).sum::<f32>()).fold(0f32, f32::max); Some((i, j, far)) }).collect();
                    println!("WHERE {} against {}, {} differ: {:?} {}", c.frames.len(), ck.frames.n, all.len(), &all[..all.len().min(5)], e.downcast_ref::<String>().map_or(String::new(), |s| s.chars().take(1500).collect()));
                    if let Some((i, ..)) = all.first() { let (a, b) = (&c.frames[*i], ck.frames.get()[*i].get()); for j in (0..a.len()).filter(|j| bits(&trs(&a[*j])) != bits(&b[*j])).take(6) { println!("  {} {:?} against {:?} {:?}", f.joints[j].name, a[j], b[j].t, b[j].r) } }
                    println!("DIFFERS {label}");
                    break
                }
            } else { same_whole(&label, &c, &ck) }
            if ended.len() < 8 { ended.push(c.frames.last().unwrap().clone()) } else { let q = 1 + r.below(7); ended[q] = c.frames.last().unwrap().clone() }
            fresh = false;
        }
    }
    n
}

#[repr(C)] pub struct MadeHelp { act: ActHelp, roam: RoamHelp, of: *mut c_void, take: *const c_void, lives: *const c_void, girth: *const c_void, harness: *const c_void }
unsafe extern "C" {
    fn made_clip(m: M, f: *const CFigure, r: *const c_void, stage: *const c_void, done: List<CClip>, h: *const MadeHelp, out: *mut CClip, at: *mut usize, why: *mut Text) -> bool;
    fn recipe_way_RClipRecipe() -> *const c_void;
}
/// Microseconds the Rust and the C took for the same clips; `THREADS` says on how many.
pub static TOOK: (std::sync::atomic::AtomicU64, std::sync::atomic::AtomicU64) = (std::sync::atomic::AtomicU64::new(0), std::sync::atomic::AtomicU64::new(0));
pub fn threads(n: u32) -> u32 { std::env::var("THREADS").map_or(n, |t| t.parse().unwrap()) }
/// A body with nothing on it that another part puts right.
fn plain(f: &Figure) -> Figure { let mut f = faceless(f); f.girth = None; f.slides.clear(); f.hung.clear(); f.clips.clear(); f }
fn made(what: &str, f: &Figure, r: &relay_art::recipe::ClipRecipe, done: &mut Vec<Clip>, threads: u32, said: &mut Said) -> bool {
    use relay_art::recipe::ClipRecipe;
    let files = relay_art::solid::Files::new();
    let scenes = ClipRecipe { seconds: Some(0.1), acts: r.acts.iter().filter(|a| matches!(a.0, Act::Scene { .. })).cloned().collect(), ..r.clone() };
    let Ok(stage) = act::clip(f, &scenes, &[], &files) else { return false };
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let cf = body(&mut keep, f);
    let ck: Vec<CClip> = done.iter().map(|c| said_full(m, &mut keep, c)).collect();
    let cdone = keep.list(ck);
    let bare = said_full(m, &mut keep, &stage);
    let none = keep.one([0u128; 16]).cast::<c_void>();
    let stood: *const c_void = if bare.stage.is_null() { none } else { bare.stage.cast() };
    let given = read(m, &mut keep, unsafe { recipe_way_RClipRecipe() }, r);
    let mut helped = Helped { f, keep: Keep::default() };
    let roam = roam_help(&mut helped, f, threads);
    let h = MadeHelp { act: ActHelp { near: roam.near, threads, of: null_mut(), fall: null(), face: null(), stand: roam.stand }, roam, of: null_mut(), take: null(), lives: null(), girth: null(), harness: null() };
    let label = format!("{what}: {r:?}");
    let label: String = label.chars().take(3000).collect();
    let t = std::time::Instant::now();
    let a = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| match std::env::var("THREADS") { Ok(n) => rayon::ThreadPoolBuilder::new().num_threads(n.parse().unwrap()).build().unwrap().install(|| act::clip(f, r, done, &files)), _ => act::clip(f, r, done, &files) }));
    TOOK.0.fetch_add(t.elapsed().as_micros() as u64, std::sync::atomic::Ordering::Relaxed);
    let Ok(a) = a else { println!("PANIC {label}"); return false };
    let (mut out, mut at, mut why): (CClip, usize, Text) = (unsafe { std::mem::zeroed() }, 0, null());
    let t = std::time::Instant::now();
    let ok = unsafe { made_clip(m, &cf, given, stood, cdone, &h, &mut out, &mut at, &mut why) };
    TOOK.1.fetch_add(t.elapsed().as_micros() as u64, std::sync::atomic::Ordering::Relaxed);
    match a {
        Ok(c) => {
            assert!(ok, "{label}: {}", text(why));
            assert_eq!(c.name, text(out.name), "{label}");
            // What is made of an earlier clip leaves that clip as it was.
            for (a, k) in done.iter().zip(cdone.get()) { same_clip(&format!("{label}: and {} is still itself", a.name), a, k) }
            same_whole(&label, &c, &out);
            for (a, _) in &r.acts { *said.entry(format!("{a:?}").split(|c: char| !c.is_alphanumeric()).next().unwrap().into()).or_default() += 1 }
            done.push(c);
            true
        }
        Err(e) => { assert!(!ok, "{label}: it went, {}", e.message); assert_eq!(e.message, text(why), "{label}"); *said.entry(format!("no: {}", e.message.split_whitespace().take(5).collect::<Vec<_>>().join(" "))).or_default() += 1; false }
    }
}
/// Things to stand about it, as a recipe has them.
fn scene() -> Act {
    static IT: std::sync::OnceLock<Act> = std::sync::OnceLock::new();
    IT.get_or_init(|| {
        let text = "f = Figure('A')\nf.human(tris=6000)\nf.done()\nc = f.clip('It', 1)\nc.scene({'table': solid.box((1, .5, .04), at=(0, -.62, .78)), 'cup': solid.cyl(.034, .1, at=(-.14, -.55, .85)), 'crate': solid.box((.4, .4, .3), at=(0, -.7, .15))})\n";
        let r = relay_art::engine::Engine::default().recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
        r.figures[0].clips[0].acts[0].0.clone()
    }).clone()
}
/// Whole clips: what a recipe might say one after another, those before it asked for by name.
pub fn clips(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    use relay_art::recipe::ClipRecipe;
    let f = &plain(f);
    let beast = rig::acting::beast::is(f);
    let k = rig::motion::scale_of(&rig::globals(&f.joints, &f.rest())) as f64;
    let mut done: Vec<Clip> = Vec::new();
    let mut n = 0;
    for i in 0..times {
        let name = if i < 2 { ["next", "Idle"][i].to_string() } else { format!("c{i}") };
        let looped = r.below(3) == 0;
        let long = 0.4 + 1.6 * r.f() as f64;
        let mut acts: Vec<Act> = Vec::new();
        let kind = if i < 2 { 0 } else { r.below(9) };
        let things: Vec<String> = ["table", "cup", "crate"].map(String::from).into();
        if kind == 6 || r.below(4) == 0 { acts.push(scene()) } else if r.below(5) == 0 { acts.push(Act::Scene { things: Vec::new(), floor: [None, Some(0.1)][r.below(2)] }) }
        let before = |r: &mut Rng, done: &[Clip]| -> String { if done.is_empty() || r.below(3) > 0 { String::new() } else if r.below(20) == 0 { "nxt".into() } else { done[r.below(done.len())].name.clone() } };
        match kind {
            0 => for _ in 0..1 + r.below(3) { let mut p = any_play(f, r); p.start = before(r, &done); acts.push(Act::Play(Box::new(p))) },
            1 => for _ in 0..1 + r.below(2) { let mut g = any_go(r); g.start = before(r, &done); acts.push(Act::Go(g)) },
            2 | 3 => for _ in 0..1 + r.below(2) { let how = [rig::roam::How::Stairs, rig::roam::How::Ladder, rig::roam::How::Mantle, rig::roam::How::Hang, rig::roam::How::Swim, rig::roam::How::Fly, rig::roam::How::Vault][if beast { 5 } else { r.below(7) }]; let mut g = any_roam(r, how, k, looped, beast); g.start = before(r, &done); g.stop = before(r, &done); acts.push(Act::Roam(Box::new(g))) },
            4 => acts.push(Act::Use { path: (r.below(12) == 0).then(|| "a.glb".to_string()), clip: (r.below(12) > 0).then(|| if done.is_empty() { "no".into() } else { done[r.below(done.len())].name.clone() }), feet: true, map: Vec::new() }),
            5 => acts.push(Act::Polish(Box::new(rig::polish::Polish { how: rig::polish::How::Blend, names: (0..2).map(|_| if done.is_empty() { "no".into() } else { done[r.below(done.len())].name.clone() }).collect(), much: r.f() as f64, ..Default::default() }))),
            6 => for _ in 0..1 + r.below(2) { acts.push(Act::Grab(Box::new(a_grab(f, r, long, &things)))) },
            _ => {}
        }
        for q in 0..r.below(4) { acts.push(any_act(f, r, long, q)) }
        if r.below(6) == 0 { let mut p = any_play(f, r); p.start = String::new(); acts.push(Act::Play(Box::new(p))) }
        let seconds = if matches!(kind, 2 | 3 | 5) { (r.below(12) == 0).then_some(long) } else if kind > 6 { (r.below(4) > 0).then_some(long) } else { (r.below(2) == 0).then_some(long) };
        let it = ClipRecipe { name, seconds, fps: [30., 24., 60.][r.below(3)], looped, acts: acts.into_iter().map(|a| (a, Default::default())).collect(), span: Default::default() };
        if made(&format!("{what}: {i}"), f, &it, &mut done, threads(1 + (i % 2) as u32), said) { n += 1 }
        if done.len() > 6 { let q = 2 + r.below(4); done.remove(q); }
    }
    n
}
/// The clips that the recipes of this tool ask for, each on its own body.
pub fn asked(file: &str, said: &mut Said) -> (usize, usize) {
    let e = relay_art::engine::Engine::default();
    let mut all = (*e.recipe(file, &std::fs::read_to_string(format!("recipes/{file}")).unwrap()).unwrap()).clone();
    for f in &mut all.figures { f.texture = None }
    let bodies = e.figures(None, &all, &[]).unwrap_or_else(|e| panic!("{file}: {e}"));
    let (mut n, mut left) = (0, 0);
    for f in &all.figures {
        let Some(b) = bodies.iter().find(|b| b.figure.name == f.name) else { continue };
        let b = plain(&b.figure);
        let mut done = Vec::new();
        for (i, c) in f.clips.iter().enumerate() {
            let mut c = c.clone();
            // What a face does and what falls by its weight is of another part.
            c.acts.retain(|a| !matches!(a.0, Act::Face2(_) | Act::Ragdoll(_)));
            if made(&format!("{file}, {}: {}", f.name, c.name), &b, &c, &mut done, threads(1 + (i % 2) as u32), said) { n += 1 } else { left += 1; println!("not made: {} {}", f.name, c.name) }
        }
    }
    (n, left)
}
#[repr(C)] #[derive(Clone, Copy)] pub struct TextOpt { is: bool, v: RText }
#[repr(C)] #[derive(Clone, Copy)] pub struct RealOpt { is: bool, v: f64 }
#[repr(C)] pub struct SetAsk { name: Text, walk: f64, run: RealOpt, ways: u32, starts: bool, turns: bool, jump: bool, root: bool, style: TextOpt, stance: TextOpt, seed: u64 }
unsafe extern "C" {
    fn moveset_clips(m: M, ask: *const SetAsk, clips: *mut List<u8>, at: *mut List<u8>);
    fn recipe_debug(m: M, way: *const c_void, of: *const c_void) -> RText;
    fn recipe_way_RBlendSamples() -> *const c_void;
    fn recipe_way_RClipRecipes() -> *const c_void;
    static moveset_ACTING: [std::ffi::c_char; 1]; static moveset_MOVING: [std::ffi::c_char; 1];
}
/// The whole set of f.locomotion(), as the words that tell all of it; and what an agent reads of acting and moving.
pub fn sets(r: &mut Rng, times: usize) -> usize {
    use rig::set::{clips, Ask};
    unsafe {
        assert!(text(moveset_ACTING.as_ptr()) == rig::acting::told::ACTING, "acting");
        assert!(text(moveset_MOVING.as_ptr()) == rig::roam::told::MOVING, "moving");
    }
    let mut n = 0;
    for _ in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let a = Ask { name: ["", "Sword_", "é "][r.below(3)].into(), walk: r.f() as f64 * 3., run: (r.below(3) > 0).then(|| 1. + r.f() as f64 * 6.), ways: [1, 4, 8, 3][r.below(4)], starts: r.below(2) == 0, turns: r.below(2) == 0, jump: r.below(2) == 0,
            style: (r.below(2) == 0).then(|| "tired".into()), stance: (r.below(2) == 0).then(|| "sword".into()), root: r.below(2) == 0, seed: r.below(99) as u64 };
        let mut say = |t: &Option<String>| TextOpt { is: t.is_some(), v: t.as_ref().map_or(RText { p: null(), n: 0 }, |t| RText { p: keep.text(t), n: t.len() }) };
        let (style, stance) = (say(&a.style), say(&a.stance));
        let ask = SetAsk { name: keep.text(&a.name), walk: a.walk, run: RealOpt { is: a.run.is_some(), v: a.run.unwrap_or(0.) }, ways: a.ways, starts: a.starts, turns: a.turns, jump: a.jump, root: a.root, style, stance, seed: a.seed };
        let (mut c, mut at): (List<u8>, List<u8>) = unsafe { (std::mem::zeroed(), std::mem::zeroed()) };
        unsafe { moveset_clips(m, &ask, &mut c, &mut at) };
        let (clips, samples) = clips(&a, &Default::default());
        let words = |t: RText| String::from_utf8(unsafe { std::slice::from_raw_parts(t.p.cast::<u8>(), t.n) }.to_vec()).unwrap();
        assert_eq!(words(unsafe { recipe_debug(m, recipe_way_RClipRecipes(), (&raw const c).cast()) }), format!("{clips:?}"), "{a:?}");
        assert_eq!(words(unsafe { recipe_debug(m, recipe_way_RBlendSamples(), (&raw const at).cast()) }), format!("{samples:?}"), "{a:?}");
        n += clips.len();
    }
    n
}
