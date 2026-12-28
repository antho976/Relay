//! Robots in C (`c/mech`) beside `src/mech`, bit for bit: every kind at every size, its bones, parts, clips, paint, and what follows of
//! itself. `c/against.sh mech`; MECH=spider for one kind.

#[path = "c_model/both.rs"]
#[allow(dead_code)]
mod both;
#[path = "c_rig/both.rs"]
#[allow(dead_code)]
mod rigs;
#[path = "c_solid/sculpted.rs"]
#[allow(dead_code)]
mod sculpted;
#[path = "c_solid/both.rs"]
#[allow(dead_code)]
mod solids;

use both::{Fonts, FLAT};
use rayon::prelude::*;
use relay_art::mech::kit::{Skin, STUFFS};
use relay_art::mech::{self, moves, paint, told, Built, Piece, Robot, KINDS, WHOLE};
use relay_art::recipe::Span;
use relay_art::rig::math::{euler, Trs};
use relay_art::rig::{Clip, Figure, Joint};
use relay_mesh::Mesh;
use rigs::{CClip, CFigure, Keep};
use solids::mesh;
use mesh::c::{CMesh, List, Mem};
use mesh::{b, b3, d};
use std::ffi::{c_char, c_void};

type P = *const c_char;
type M = *mut Mem;
#[repr(C)] #[derive(Clone, Copy)] struct Text { p: *const u8, n: usize }
#[repr(C)] struct CRobot { kind: Text, height: f64, tris: u32, number: Text, legs: u32 }
#[repr(C)] struct CPieceOf { robot: CRobot, piece: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CKind { name: P, also: [P; 2], height: f64, tris: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CBone { name: P, parent: P, at: [f32; 3], own: bool, sink: [f32; 3] }
#[repr(C)] #[derive(Clone, Copy)] struct CPart { bone: P, stuff: u32, pts: List<[f32; 3]>, tris: List<[u32; 3]>, used: List<f32> }
#[repr(C)] #[derive(Clone, Copy)] struct Soot { at: [f32; 3], r: f32 }
#[repr(C)] struct CBuilt { bones: List<CBone>, parts: List<CPart>, soot: List<Soot> }
#[repr(C)] #[derive(Clone, Copy)] struct CBox { bone: P, at: [f32; 3], half: [f32; 3] }
#[repr(C)] struct CAsk { has: [bool; 2], speed: f64, seconds: f64, much: f64, travel: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CKey { t: f64, turns: bool, goes: bool, rot: [f64; 3], at: [f64; 3] }
#[repr(C)] #[derive(Clone, Copy)] struct CTrack { bone: P, keys: List<CKey> }
#[repr(C)] #[derive(Clone, Copy)] struct CCue { name: P, at: f64, lasts: bool, long: f64, bone: P }
#[repr(C)] struct CMoved { seconds: f64, looped: bool, keys: List<CTrack>, cues: List<CCue> }
#[repr(C)] struct CCoat { of: [[f64; 3]; 4], wear: f64, dirt: f64, seed: u32, has_size: bool, size: u32 }
#[repr(C)] struct CSpan { file: Text, line: u32, col: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CPaint { of: [P; 4] }      // c: MechPaint
#[repr(C)] struct Way { name: P, is: u32, how: u32, size: usize, rest: [usize; 4] }
#[repr(C)] struct Writer { fonts: *const Fonts, flat: *const c_void }      // c: ForgeWriter
unsafe impl Sync for Writer {}
unsafe impl Send for Writer {}
#[repr(C)] struct Needs { threads: u32, of: *const c_void, written: unsafe extern "C" fn() }
#[repr(C)] struct Out { m: M, to: List<u8>, pretty: bool, first: bool, keyed: bool, deep: u32 }
/// Room for a thing the C returns whole, whatever its size.
#[repr(C)] struct Large([u64; 512]);
extern "C" {
    fn forge_written();
    fn recipe_way_RTexture() -> *const Way;
    fn recipe_way_RStuffs() -> *const Way;
    fn recipe_debug(m: M, way: *const Way, of: *const c_void) -> Text;
    static mech_KINDS: [CKind; 4];
    static mech_COATS: [CPaint; 10];
    static mech_GLOWS: [[P; 2]; 6];
    static mech_SPEC: [c_char; 1];
    static mech_STUFFS: [u32; 10];
    fn mech_kind(n: P) -> *const CKind;
    fn mech_least(n: P) -> u32;
    fn mech_stuff_name(s: u32) -> P;
    fn mech_built(m: M, r: *const CRobot, by: *const Needs) -> *const CBuilt;
    fn mech_made_of(p: *const CPieceOf, b: *const CBuilt) -> P;
    fn mech_make(m: M, piece: u32, b: *const CBuilt, threads: u32, out: *mut CMesh, why: *mut P) -> bool;
    fn mech_rams(m: M, f: *const CFigure, c: *mut CClip);
    fn mech_boxes(m: M, f: *const CFigure) -> List<CBox>;
    fn mech_collision(m: M, f: *const CFigure, o: *mut Out);
    fn mech_act(w: P) -> P;
    fn mech_moved(m: M, r: *const CRobot, b: *const CBuilt, what: P, ask: *const CAsk, fps: f64) -> CMoved;
    fn mech_stuffs(m: M, c: *const CCoat, span: CSpan) -> List<u8>;
    fn mech_glow(m: M, c: *const CCoat) -> P;
    fn mech_plain(n: P) -> P;
}
const _: () = assert!(size_of::<Large>() == 4096);
extern "C" { fn mech_texture(m: M, r: *const CRobot, b: *const CBuilt, c: *const CCoat, span: CSpan) -> Large; }

static WRITER: std::sync::LazyLock<Writer> = std::sync::LazyLock::new(|| Writer { fonts: both::keep(Fonts::new(std::fs::read("assets/fonts/serif.ttf").unwrap(), std::fs::read("assets/fonts/sans.ttf").unwrap())), flat: (&raw const FLAT).cast() });
fn t(s: &str) -> Text { Text { p: s.as_ptr(), n: s.len() } }
fn text(p: P) -> String { rigs::text(p) }
fn wanted(n: &str) -> bool { std::env::var("MECH").map_or(true, |w| n.contains(&w)) }
fn give(r: &Robot) -> CRobot { CRobot { kind: t(&r.kind), height: r.height, tris: r.tris, number: t(&r.number), legs: r.legs } }
fn built(m: M, r: &Robot) -> *const CBuilt { unsafe { mech_built(m, &give(r), &Needs { threads: 1, of: (&raw const *WRITER).cast(), written: forge_written }) } }
fn robot(kind: &str, height: f64, tris: u32, number: &str, legs: u32) -> Robot { Robot { kind: kind.into(), height, tris, number: number.into(), legs } }
fn usual() -> Vec<Robot> { KINDS.iter().filter(|k| wanted(k.name)).map(|k| robot(k.name, k.height, k.tris, "07", 8)).collect() }

/// The Rust keeps the last four it built: more at once, and each part of one builds it again.
fn few<T: Send>(f: impl FnOnce() -> T + Send) -> T { rayon::ThreadPoolBuilder::new().num_threads(3).build().unwrap().install(f) }

/// Every kind: at sizes, as fine as it may be, numbers, legs; a few of each together, not all with all.
fn all() -> Vec<Robot> {
    let mut v = usual();
    for k in KINDS.iter().filter(|k| wanted(k.name)) {
        for x in [0.1, 0.37, 1.7, 10.] { v.push(robot(k.name, k.height * x, k.tris, "A9", 8)) }
        for n in ["", " ", "1", "XW-8", "é%"] { v.push(robot(k.name, k.height, mech::least(k.name), n, 8)) }
        for x in [0.35, 0.5, 0.7, 1.4, 2., 3.5] { v.push(robot(k.name, k.height, (f64::from(k.tris) * x) as u32, "07", 8)) }
        v.push(robot(k.name, k.height * 1.1, 1, "B", 8));
        if k.name == "spider" { for l in [4, 6] { for x in [0.3, 1., 2.] { v.push(robot(k.name, k.height * x, (f64::from(k.tris) * x) as u32, "3", l)) } } }
    }
    v
}

#[test]
fn builds() {
    let n: Vec<[usize; 4]> = few(|| all().par_iter().map(|r| {
        let what = format!("{r:?}");
        let mut mem = Mem::new();
        let m = &raw mut *mem;
        let (x, y) = (r.built(), unsafe { &*built(m, r) });
        assert_eq!(x.bones.len(), y.bones.n, "{what}: bones");
        for (a, c) in x.bones.iter().zip(y.bones.get()) { assert_eq!((a.name.clone(), a.parent.clone().unwrap_or_default(), b3(a.at), a.own, b3(a.sink)), (text(c.name), text(c.parent), b3(c.at), c.own, b3(c.sink)), "{what}: a bone") }
        assert_eq!(x.soot.iter().map(|s| (b3(s.0), b(s.1))).collect::<Vec<_>>(), y.soot.get().iter().map(|s| (b3(s.at), b(s.r))).collect::<Vec<_>>(), "{what}: soot");
        let names = |x: &Built| x.parts.iter().map(|p| (p.0.clone().unwrap_or_default(), p.1 as u32, p.2.pts.len(), p.2.tris.len())).collect::<Vec<_>>();
        assert_eq!(names(&x), y.parts.get().iter().map(|p| (text(p.bone), p.stuff, p.pts.n, p.tris.n)).collect::<Vec<_>>(), "{what}: parts");
        let mut points = 0;
        for (i, (p, c)) in x.parts.iter().zip(y.parts.get()).enumerate() {
            let said = format!("{what}: part {i} {:?} {:?}", p.0, p.1);
            let at = p.2.pts.iter().zip(c.pts.get()).position(|(a, c)| b3(*a) != b3(*c));
            assert!(at.is_none(), "{said}: point {at:?}, {:?} and the C {:?}", p.2.pts[at.unwrap()], c.pts.get()[at.unwrap()]);
            assert!(p.2.tris == c.tris.get(), "{said}: triangles");
            points += p.2.pts.len();
        }
        // The meshes, each part's and each stuff's.
        let pieces = (0..=x.parts.len() as u32).chain((0..11).map(|s| WHOLE + s));
        let mut made = 0;
        for piece in pieces {
            let (mut out, mut why): (CMesh, P) = (unsafe { std::mem::zeroed() }, std::ptr::null());
            let p = Piece { robot: r.clone(), piece };
            let ok = unsafe { mech_make(m, piece, y, 1 + made as u32 % 2, &mut out, &mut why) };
            match mech::make(&p) { Ok(e) => { assert!(ok, "{what} {piece}: {}", text(why)); mesh::same(&format!("{what}: piece {piece}"), &e, &mesh::take(&out)); made += 1 } Err(e) => { assert!(!ok); assert_eq!(e, text(why)) } }
            assert_eq!(p.stuff(), text(unsafe { mech_made_of(&CPieceOf { robot: give(r), piece }, y) }));
        }
        [x.bones.len(), x.parts.len(), points, made]
    }).collect());
    let s = |k: usize| n.iter().map(|x| x[k]).sum::<usize>();
    println!("{} robots: {} bones, {} parts, {} points, {} meshes", n.len(), s(0), s(1), s(2), s(3));
}

fn asks() -> Vec<(moves::Ask, f64)> {
    let a = |speed: Option<f64>, seconds: Option<f64>, much: f64, travel: bool, fps: f64| (moves::Ask { speed, seconds, much, travel }, fps);
    vec![a(None, None, 1., false, 30.), a(Some(0.05), None, 0., true, 24.), a(Some(3.), Some(4.), 2., true, 30.), a(Some(60.), Some(0.2), 1.3, false, 60.), a(None, Some(9.7), 0.5, false, 12.), a(Some(1.), Some(60.), 1., true, 5.)]
}
/// A figure of a robot's bones with all its parts on, as `f.robot()` leaves it, and a clip of it moved.
fn figure(r: &Robot, x: &Built) -> Figure {
    let at = |n: &str| x.bones.iter().position(|b| b.name == n).unwrap();
    let joints: Vec<Joint> = x.bones.iter().map(|b| { let up = b.parent.as_deref().map(at); let o = up.map_or([0.; 3], |u| x.bones[u].at); Joint { name: b.name.clone(), parent: up, rest: Trs::at(relay_mesh::math::sub(b.at, o)) } }).collect();
    let (mut mesh, mut skin) = (Mesh::default(), Vec::new());
    for (bone, _, s) in &x.parts {
        let one = Skin::mesh(s);
        let own = bone.as_deref().map(at).unwrap_or(0) as u16;
        // A hose has several.
        skin.extend((0..one.positions.len()).map(|i| { let mut h = [(0u16, 0f32); 8]; h[0] = (own, if bone.is_some() { 1. } else { 0.5 }); if bone.is_none() { h[1] = ((i % joints.len()) as u16, 0.5) } h }));
        if mesh.faces() == 0 { mesh = one } else { mesh.append(&one) }
    }
    Figure { name: r.kind.clone(), joints, mesh, skin, ..Figure::default() }
}
fn clip(f: &Figure, m: &moves::Moved, fps: f64) -> Clip {
    let mut frames = vec![f.rest(); (m.seconds * fps).round() as usize + 1];
    for (bone, keys) in &m.keys {
        let j = f.joints.iter().position(|j| j.name == *bone).unwrap();
        for (p, k) in frames.iter_mut().zip(keys) { if let Some(r) = k.rot { p[j].r = euler(r) } if let Some(a) = k.at { for q in 0..3 { p[j].t[q] += a[q] as f32 } } }
    }
    Clip { name: "c".into(), fps: fps as f32, looped: m.looped, frames, ..Clip::default() }
}

#[test]
fn moving() {
    let mut who = usual();
    for k in KINDS.iter().filter(|k| wanted(k.name)) { for x in [0.1, 10.] { who.push(robot(k.name, k.height * x, 1, "", 8)) } }
    if wanted("spider") { for l in [4, 6] { who.push(robot("spider", 1.2, 1, "", l)) } }
    let n: Vec<[usize; 5]> = few(|| who.par_iter().map(|r| {
        let (mut mem, mut keep, mut n) = (Mem::new(), Keep::default(), [0; 5]);
        let m = &raw mut *mem;
        let (x, y) = (r.built(), built(m, r));
        let f = figure(r, &x);
        let cf = keep.figure(&f);
        let boxes: Vec<_> = mech::boxes(&f).into_iter().map(|x| (x.0, b3(x.1), b3(x.2))).collect();
        assert_eq!(boxes, unsafe { mech_boxes(m, &cf) }.get().iter().map(|x| (text(x.bone), b3(x.at), b3(x.half))).collect::<Vec<_>>(), "{r:?}: boxes");
        let mut o = Out { m, to: rigs::none(), pretty: false, first: true, keyed: false, deep: 0 };
        unsafe { mech_collision(m, &cf, &mut o) };
        assert_eq!(serde_json::to_string(&mech::collision(&f)).unwrap(), std::str::from_utf8(o.to.get()).unwrap(), "{r:?}: collision");
        n[4] += boxes.len();
        for (what, _) in moves::ACTS { for (i, (ask, fps)) in asks().into_iter().enumerate() {
            let said = format!("{r:?} {what} {ask:?} at {fps}");
            let a = moves::moved(r, what, &ask, fps);
            let c = unsafe { mech_moved(m, &give(r), y, keep.text(what), &CAsk { has: [ask.speed.is_some(), ask.seconds.is_some()], speed: ask.speed.unwrap_or(0.), seconds: ask.seconds.unwrap_or(0.), much: ask.much, travel: ask.travel }, fps) };
            assert_eq!((d(a.seconds), a.looped), (d(c.seconds), c.looped), "{said}");
            assert_eq!(a.cues.iter().map(|c| (c.0.to_string(), d(c.1), c.2.map(d), c.3.to_string())).collect::<Vec<_>>(), c.cues.get().iter().map(|c| (text(c.name), d(c.at), c.lasts.then(|| d(c.long)), text(c.bone))).collect::<Vec<_>>(), "{said}: cues");
            assert_eq!(a.keys.iter().map(|k| (k.0.clone(), k.1.len())).collect::<Vec<_>>(), c.keys.get().iter().map(|k| (text(k.bone), k.keys.n)).collect::<Vec<_>>(), "{said}: what moves");
            // Frame by frame, so that what is told is the first to differ.
            for i in 0..a.keys.first().map_or(0, |k| k.1.len()) { for (p, q) in a.keys.iter().zip(c.keys.get()) {
                let (p_, q_) = (&p.1[i], &q.keys.get()[i]);
                let some = |x: Option<[f64; 3]>| x.map(|x| x.map(d));
                assert!((d(p_.t), some(p_.rot), some(p_.at)) == (d(q_.t), q_.turns.then(|| q_.rot.map(d)), q_.goes.then(|| q_.at.map(d))), "{said}: frame {i}, {}: {p_:?}\n and the C {:?}", p.0, (q_.t, q_.rot, q_.at));
                n[1] += 1;
            } }
            n[0] += 1;
            // Its rams and its hoses after it.
            if i > 2 && r.height != 1.2 { continue }
            let mut rc = clip(&f, &a, fps);
            rc.frames.truncate(200);
            rc.roam.away = vec![3];
            let mut cc = keep.clip(&rc);
            mech::rams(&f, &mut rc);
            unsafe { mech_rams(m, &cf, &mut cc) };
            rigs::same_clip(&said, &rc, &cc);
            assert_eq!(rc.roam.away, cc.roam.away.get(), "{said}: away");
            n[2] += 1; n[3] += rc.frames.len();
        } }
        n
    }).collect());
    let s = |k: usize| n.iter().map(|x| x[k]).sum::<usize>();
    println!("{} robots: {} clips of {} keys; {} laid, {} frames; {} boxes", n.len(), s(0), s(1), s(2), s(3), s(4));
}

/// A figure that is no robot has nothing done to it.
#[test]
fn others() {
    let f = Figure { name: "post".into(), joints: vec![Joint { name: "root".into(), parent: None, rest: Trs::at([0.; 3]) }], ..Figure::default() };
    let (mut mem, mut keep) = (Mem::new(), Keep::default());
    let m = &raw mut *mem;
    let (cf, mut c) = (keep.figure(&f), keep.clip(&Clip { frames: vec![f.rest()], ..Clip::default() }));
    unsafe {
        mech_rams(m, &cf, &mut c);
        let mut o = Out { m, to: rigs::none(), pretty: false, first: true, keyed: false, deep: 0 };
        mech_collision(m, &cf, &mut o);
        assert_eq!((c.roam.away.n, o.to.get(), mech_boxes(m, &cf).n, mech::boxes(&f).len()), (0, &b"null"[..], 0, 0));
    }
}

#[test]
fn painted() {
    let span = || Span { line: 3, col: 5, ..Span::default() };
    let coat = |i: usize, k: u32| { let c = paint::COATS[i % 10]; let h = |s: &str| relay_art::tex::mats::hex(s).unwrap(); paint::Coat { paint: h(c.1), trim: h(c.2), mark: h(c.3), glow: h(paint::GLOWS[i % 6].1), wear: [0.35, 0., 1., 0.62][i % 4], dirt: [0.35, 1., 0., 0.2][(i / 4 + i) % 4], seed: [1, 0, 77, u32::MAX / 9][i % 4], size: [None, Some(256), Some(1024), Some(4096)][(k as usize + i) % 4] } };
    let n: Vec<[usize; 2]> = few(|| all().par_iter().enumerate().map(|(at, r)| {
        let mut n = [0; 2];
        let mut mem = Mem::new();
        let m = &raw mut *mem;
        let y = built(m, r);
        for i in [at, at + 7, at * 3 + 1] {
            let c = coat(i, at as u32);
            let k = CCoat { of: [c.paint, c.trim, c.mark, c.glow], wear: c.wear, dirt: c.dirt, seed: c.seed, has_size: c.size.is_some(), size: c.size.unwrap_or(0) };
            let file = span().file.to_string();
            let sp = || CSpan { file: t(&file), line: 3, col: 5 };
            let words = |t: Text| unsafe { std::str::from_utf8(std::slice::from_raw_parts(t.p, t.n)) }.unwrap().to_string();
            let tex = paint::texture(r, &c, span());
            let stuffs = paint::stuffs(&c, &span());
            let (a, b) = unsafe { ({ let x = mech_texture(m, &give(r), y, &k, sp()); words(recipe_debug(m, recipe_way_RTexture(), (&raw const x).cast())) }, { let x = mech_stuffs(m, &k, sp()); words(recipe_debug(m, recipe_way_RStuffs(), (&raw const x).cast())) }) };
            for (x, y) in [(format!("{tex:?}"), a), (format!("{stuffs:?}"), b)] {
                if x != y { let at = x.bytes().zip(y.bytes()).take_while(|(a, b)| a == b).count(); let cut = |s: &str| String::from_utf8_lossy(&s.as_bytes()[at.saturating_sub(200)..(at + 200).min(s.len())]).into_owned(); panic!("{r:?} {c:?}, at {at}:\n{}\n and the C\n{}", cut(&x), cut(&y)) }
                n[0] += 1; n[1] += x.len();
            }
            assert_eq!(paint::glow(&c), text(unsafe { mech_glow(m, &k) }));
        }
        n
    }).collect());
    println!("{} paints and lights, {} letters", n.iter().map(|x| x[0]).sum::<usize>(), n.iter().map(|x| x[1]).sum::<usize>());
}

#[test]
fn words() {
    let mut keep = Keep::default();
    let mut n = 0;
    unsafe {
        for (k, c) in KINDS.iter().zip(&mech_KINDS) { assert_eq!((k.name.to_string(), k.also.iter().map(|s| s.to_string()).collect::<Vec<_>>(), k.height, k.tris), (text(c.name), c.also.iter().filter(|a| !a.is_null()).map(|a| text(*a)).collect(), c.height, c.tris)); n += 1 }
        for (k, c) in paint::COATS.iter().zip(&mech_COATS) { assert_eq!([k.0, k.1, k.2, k.3].map(str::to_string), c.of.map(|p| text(p))); n += 1 }
        for (k, c) in paint::GLOWS.iter().zip(&mech_GLOWS) { assert_eq!([k.0, k.1].map(str::to_string), c.map(|p| text(p))); n += 1 }
        for (k, c) in STUFFS.iter().zip(&mech_STUFFS) { assert_eq!((k.0 as u32, k.1.to_string()), (*c, text(mech_stuff_name(*c)))); n += 1 }
        for w in ["drone", "quad", "flier", "spider", "crawler", "humanoid", "android", "soldier", "mech", "walker", "", "Mech", "idle", "hover", "stand", "walk", "fly", "run", "attack", "fire", "strike", "shut_down", "shutdown", "power_down", "off", "Steel", "Frame", "Rubber", "Dark", "Lens", "Glass", "Glow_00ff00", "Glow", "Armor", "Glo"] {
            let p = keep.text(w);
            let k = mech_kind(p);
            assert_eq!(mech::kind(w).map(|k| k.name.to_string()).unwrap_or_default(), if k.is_null() { String::new() } else { text((*k).name) });
            assert_eq!((mech::least(w), moves::act(w).unwrap_or("").to_string(), paint::plain(w).to_string()), (mech_least(p), text(mech_act(p)), text(mech_plain(p))), "{w}");
            n += 4;
        }
        assert_eq!(told::SPEC, text(mech_SPEC.as_ptr()));
    }
    println!("{n} words, and what it says of itself");
}

/// How long the C takes beside the Rust: `c/against.sh mech speed --ignored --nocapture`.
#[test]
#[ignore]
fn speed() {
    let best = |f: &mut dyn FnMut()| (0..5).map(|_| { let t = std::time::Instant::now(); f(); t.elapsed().as_secs_f64() * 1e3 }).fold(f64::MAX, f64::min);
    for r in usual() {
        let mut i = 0;
        // Another height each time, or the Rust hands back what it kept.
        let rust = best(&mut || { i += 1; std::hint::black_box(Robot { height: r.height + f64::from(i) * 1e-7, ..r.clone() }.built()); });
        let c = best(&mut || { let mut m = Mem::new(); std::hint::black_box(built(&raw mut *m, &r)); });
        let ask = moves::Ask { much: 1., ..Default::default() };
        r.built();
        let rust_moved = best(&mut || { std::hint::black_box(moves::moved(&r, "attack", &ask, 60.)); });
        let mut mem = Mem::new();
        let m = &raw mut *mem;
        let (y, mut keep) = (built(m, &r), Keep::default());
        let what = keep.text("attack");
        let c_moved = best(&mut || { let mut m = Mem::new(); std::hint::black_box(unsafe { mech_moved(&raw mut *m, &give(&r), y, what, &CAsk { has: [false; 2], speed: 0., seconds: 0., much: 1., travel: false }, 60.) }); });
        println!("{:9} built {rust:6.1} ms, C {c:6.1}; a clip {rust_moved:6.2} ms, C {c_moved:6.2}", r.kind);
    }
}
