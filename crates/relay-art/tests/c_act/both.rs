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
        assert!(unsafe { hand_of(&mut *home as M, &cf, keep.text(name), none(), &mut k, &mut why) });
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
