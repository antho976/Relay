//! Hair grown by both on the same bodies.
use super::hair::*;
use super::heads::{skull_lore, Lore};
use super::both::{recipe, CRecipe};
use super::mesh::c::{List, Mem, V3f};
use super::mesh::b;
use super::rig::{text, vs, CFigure, Keep, Text};
use relay_art::groom::{self, make, Groom, GroomRecipe};
use relay_art::rig::beast::coat::{Hide, Long};
use relay_mesh::math::V3;
use std::ffi::{c_char, c_void};
use std::ptr::{null, null_mut};
use std::sync::{LazyLock, Mutex};

type O = *const c_void;
#[repr(C)] #[derive(Clone, Copy)] pub struct CHair { way: V3, long: f32, thick: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLong { much: f32, long: f32, first: V3, stiff: f32, gap: f32, fall: V3, tail: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHide {
    of: O, hair: extern "C" fn(O, V3f, V3f) -> CHair, hangs: extern "C" fn(O, V3f, *mut CLong) -> bool, falls: extern "C" fn(O, V3f, *const CLong) -> V3f, way: extern "C" fn(O, V3f, V3f) -> V3f,
    tuft: extern "C" fn(O, V3f) -> f32, close: extern "C" fn(O, V3f) -> f32, bare: extern "C" fn(O, V3f) -> f32, long: extern "C" fn(O, V3f) -> f32,
    kind: Text, size: f32, ear_size: f32, mane: f32, coat: f32, brush: bool, ear_ahead: V3,
}
fn hide(o: O) -> &'static Hide { unsafe { &*o.cast() } }
extern "C" fn hair(o: O, p: V3f, n: V3f) -> CHair { let h = hide(o).hair(p.0, n.0); CHair { way: h.way, long: h.long, thick: h.thick } }
extern "C" fn hangs(o: O, p: V3f, out: *mut CLong) -> bool {
    let Some(l) = hide(o).hangs(p.0) else { return false };
    unsafe { *out = CLong { much: l.much, long: l.long, first: l.first, stiff: l.stiff, gap: l.gap, fall: l.fall, tail: l.tail } }
    true
}
extern "C" fn falls(o: O, p: V3f, l: *const CLong) -> V3f { let l = unsafe { *l }; V3f(hide(o).falls(p.0, &Long { much: l.much, long: l.long, first: l.first, stiff: l.stiff, gap: l.gap, fall: l.fall, tail: l.tail })) }
extern "C" fn way(o: O, q: V3f, n: V3f) -> V3f { V3f(hide(o).way(q.0, n.0)) }
extern "C" fn tuft(o: O, q: V3f) -> f32 { hide(o).tuft(q.0) }
extern "C" fn close(o: O, q: V3f) -> f32 { hide(o).close(q.0) }
extern "C" fn bare(o: O, p: V3f) -> f32 { hide(o).bare(p.0) }
extern "C" fn long(o: O, p: V3f) -> f32 { hide(o).long(p.0) }
pub fn c_hide(k: &mut Keep, h: &Hide, kind: &str) -> CHide {
    CHide { of: std::ptr::from_ref(h).cast(), hair, hangs, falls, way, tuft, close, bare, long, kind: k.text(kind), size: h.size, ear_size: h.plan.skull.ear_size[0], mane: h.plan.mane, coat: h.plan.coat.iter().map(|c| c.2).fold(0., f32::max), brush: !h.plan.brush.is_empty(), ear_ahead: h.head.ear_axes()[2] }
}
#[repr(C)] pub struct GroomWith { pub lore: *const Lore, pub ground: *const c_void, pub hide: *const CHide, pub threads: u32 }
extern "C" {
    fn groom_grow(m: M, r: *const c_void, f: *const CFigure, bare: *const CFigure, human: *const CRecipe, with: *const GroomWith, out: *mut *mut CGroom, why: *mut Text) -> bool;
    fn groom_style_of(kind: Text, out: *mut Boxed) -> bool;
    fn groom_color(m: M, said: Text, why: *mut Text) -> Text;
    fn groom_mixed(said: Text, color: *mut Text, share: *mut f32) -> bool;
    fn groom_banded(kind: Text) -> f32;
    fn groom_styled(r: *const c_void, cm: f32) -> Boxed;
    fn groom_gathered(s: *const Boxed, size: i32, u: f32) -> f32;
    fn groom_across(s: *const Boxed, x: f32, left: f32, turn: f32, deep: f32, third: f32, lumps: V3f) -> V2;
    fn groom_all_of(m: M, r: *const c_void, h: *const CRecipe, paint: Paint) -> List<[u64; 0]>;
    static groom_HAIR: [Text; 22];
    static groom_OTHER: [Text; 8];
}
#[repr(C)] #[derive(Clone, Copy)] struct V2([f32; 2]);
#[repr(C)] #[derive(Clone, Copy)] struct Paint { of: O, tone: Option<extern "C" fn(O, Text, *mut [f64; 3]) -> bool> }

struct Base(#[allow(dead_code)] Box<Mem>, *const Lore);
unsafe impl Send for Base {}
unsafe impl Sync for Base {}
static LORE: LazyLock<Base> = LazyLock::new(|| { let mut m = Mem::new(); let l = unsafe { skull_lore(&mut *m, 6) }; Base(m, l.cast()) });
pub fn lore() -> *const Lore { LORE.1 }
/// The time each took and the most memory, all told.
pub static TOOK: Mutex<[f64; 2]> = Mutex::new([0.; 2]);

/// Two grooms, all that is kept of them.
pub fn alike(what: &str, m: M, a: &Groom, c: &CGroom) -> usize {
    assert_eq!((a.kind.clone(), a.mat.clone(), a.seed, b(a.cm), a.n, a.float, a.varied), (text(c.kind), text(c.mat), c.seed, b(c.cm), c.n, c.float, c.varied), "{what}");
    assert_eq!(format!("{:?}", a.style), told(m, unsafe { recipe_way_RStyle() }, std::ptr::from_ref(&c.style).cast()), "{what}");
    assert_eq!(format!("{:?}", a.look), told(m, unsafe { recipe_way_RLook() }, std::ptr::from_ref(&c.look).cast()), "{what}");
    let mut n = same(&format!("{what}: guides"), &a.guides, c.guides.get()) + same(&format!("{what}: ground"), &a.ground, c.ground.get()) + same1(&format!("{what}: roof"), &a.roof, c.roof.get());
    assert_eq!(a.side, c.side.get(), "{what}: sides");
    n += same(&format!("{what}: tie"), &a.tie, c.tie.get()) + same1(&format!("{what}: free"), &a.free, c.free.get());
    for (k, (x, y)) in [(&a.locks[0], &c.locks[0]), (&a.locks[1], &c.locks[1]), (&a.roots, &c.roots)].into_iter().enumerate() {
        assert_eq!(x.len(), y.n, "{what}: roots {k}");
        for (i, (x, y)) in x.iter().zip(y.get()).enumerate() { assert_eq!(bits(&root(x)), bits(y), "{what}: roots {k}, {i}"); }
        n += x.len() * 12;
    }
    let hang = |x: &relay_art::rig::Hang| super::rig::hang_bits(&super::rig::hang(x));
    let hangs = |what: &str, a: &[relay_art::rig::Hang], c: &[super::rig::CHang]| { assert_eq!(a.len(), c.len(), "{what}"); for (i, (x, y)) in a.iter().zip(c).enumerate() { assert_eq!(hang(x), super::rig::hang_bits(y), "{what}: hang {i}") } a.len() * 8 };
    n += hangs(what, &a.hang, c.hang.get());
    assert_eq!(a.cap.is_some(), !c.cap.is_null(), "{what}: cap");
    if let Some(x) = &a.cap {
        let y = unsafe { &*c.cap };
        assert!(vs(&x.at) == vs(y.at.get()) && vs(&x.up) == vs(y.up.get()) && x.tris == y.tris.get() && x.mid.map(b) == y.mid.map(b), "{what}: cap");
        n += same1(what, &x.much, y.much.get()) + hangs(what, &x.hang, y.hang.get());
    }
    assert_eq!(a.stir.len(), c.stir.n, "{what}: stir");
    for (x, y) in a.stir.iter().zip(c.stir.get()) {
        assert_eq!((x.0, x.1.len()), (y.shape, y.by.n), "{what}: stir");
        for (x, y) in x.1.iter().zip(y.by.get()) { assert_eq!([x.go, x.turn].map(|v| v.map(b)), y.map(|v| v.map(b)), "{what}: stirred"); n += 6 }
    }
    assert_eq!((a.tris, a.swing.is_some(), a.wind.map(b), a.tones.len()), (c.tris.is.then_some(c.tris.v), c.swings, c.wind.map(b), c.tones.n), "{what}");
    if let Some(s) = &a.swing { assert_eq!((s.amount.to_bits(), s.bones), (c.swing.amount.to_bits(), c.swing.bones), "{what}: swing") }
    assert_eq!(a.room.map(|r| r.map(|v| v.map(b))), c.has_room.then(|| c.room.map(|v| v.map(b))), "{what}: room");
    n
}

/// All the grooms of a recipe on a body, grown by both; and where each strand of them goes.
pub fn grown(body: &Body, all: &[GroomRecipe], strands_too: bool) -> usize {
    let mut n = 0;
    let r = &body.recipe.figures.iter().find(|f| f.name == body.what).unwrap();
    let mut keep = Keep::default();
    let (cf, cb) = (keep.figure(&body.f), keep.figure(&body.bare));
    let human = r.human.as_deref().map(|h| recipe(&mut keep, h));
    let own = r.beast.as_deref().and_then(|x| Hide::new(x).ok().map(|h| (h, x.kind.clone())));
    let ch = own.as_ref().map(|(h, k)| c_hide(&mut keep, h, k));
    let moves: Vec<relay_mesh::math::Xf> = body.f.clips.first().map(|c| body.f.moves(&c.frames[c.frames.len() / 2])).unwrap_or_else(|| { let mut p = body.f.rest(); for (i, p) in p.iter_mut().enumerate() { p.r = relay_art::rig::math::qmul(relay_art::rig::math::axis([0.3, 0.5, 0.8], 0.02 * (i % 7) as f32), p.r) } body.f.moves(&p) });
    let amounts: Vec<f32> = (0..body.f.morphs.len()).map(|i| [0., 0.4, 1., 0.1][i % 4]).collect();
    for (i, g) in all.iter().enumerate() {
        let what = &format!("{} {i} {}", body.what, g.kind);
        let mut mem = Mem::new();
        let m: M = &mut *mem;
        let cr = into_c(m, unsafe { recipe_way_RGroomRecipe() }, g);
        let l = lore();
        let with = GroomWith { lore: l, ground: unsafe { (*l).ground }, hide: ch.as_ref().map_or(null(), |h| h), threads: if i % 5 == 4 { 1 } else { 6 } };
        let t = std::time::Instant::now();
        let a = make::grow(g, &body.f, &body.bare, r.human.as_deref(), r.beast.as_deref());
        let a_took = t.elapsed().as_secs_f64();
        let (mut out, mut why) = (null_mut(), null());
        let t = std::time::Instant::now();
        let good = unsafe { groom_grow(m, cr, &cf, &cb, human.as_ref().map_or(null(), |h| h), &with, &mut out, &mut why) };
        let c_took = t.elapsed().as_secs_f64();
        if with.threads > 1 { let mut t = TOOK.lock().unwrap(); t[0] += a_took; t[1] += c_took }
        match a {
            Err(e) => { assert!(!good, "{what}: the Rust says {e}"); assert_eq!(e, text(why), "{what}"); n += 1 }
            Ok(a) => {
                assert!(good, "{what}: {}", if good { String::new() } else { text(why) });
                let c = unsafe { &*out };
                n += alike(what, m, &a, c);
                if strands_too { n += strands(what, &a, c, &moves, &amounts) }
            }
        }
        println!("{what}: {n}, {a_took:.3} s and {c_took:.3} s");
    }
    n
}

const STYLES: [&str; 30] = ["buzz", "crop", "tousled", "slick", "bob", "long", "waves", "curls", "ringlets", "afro", "mohawk", "undercut", "fringe", "pixie", "ponytail", "pigtails", "bun", "braid", "braids", "half_up", "dreads", "cornrows", "brows", "lashes", "beard", "moustache", "goatee", "stubble", "fur", "mane"];
pub fn kinds() -> Vec<String> {
    let c = unsafe { groom_HAIR.iter().chain(&groom_OTHER).map(|t| text(*t)).collect::<Vec<_>>() };
    assert_eq!(c, relay_art::groom::style::HAIR.iter().chain(&relay_art::groom::style::OTHER).map(|x| x.to_string()).collect::<Vec<_>>());
    c
}
pub fn styles(r: &mut super::rig::Rng) -> usize {
    let (mut keep, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m: M = &mut *mem;
    let way = unsafe { recipe_way_RStyle() };
    let _ = STYLES;
    for kind in kinds().iter().map(String::as_str).chain(STYLES).chain(["", "Bob", "cat", "wolf", "boar", "rat", "deer", "bear", "dog", "lion", "horse"]) {
        let mut out = Boxed([0; 22]);
        let a = groom::style::of(kind);
        assert_eq!(a.is_some(), unsafe { groom_style_of(keep.text(kind), &mut out) }, "{kind}");
        assert_eq!(b(groom::coat::banded(kind)), b(unsafe { groom_banded(keep.text(kind)) }));
        n += 1;
        let Some(a) = a else { continue };
        assert_eq!(format!("{a:?}"), told(m, way, std::ptr::from_ref(&out).cast()), "{kind}");
        for i in 0..60 {
            let mut g = GroomRecipe::usual(kind).unwrap();
            for k in 0..4 { if r.f() < 0.5 { g.metres[k] = Some(r.f() as f64 * [0.6, 0.05, 0.1, 0.3][k] - if k == 3 && i % 3 == 0 { 0.2 } else { 0. }) } }
            let (cm, u) = (0.004 + 0.01 * r.f(), 1.2 * r.f() - 0.1);
            let s = g.style(cm);
            let c = unsafe { groom_styled(into_c(m, recipe_way_RGroomRecipe(), &g), cm) };
            assert_eq!(format!("{s:?}"), told(m, way, std::ptr::from_ref(&c).cast()), "{kind}");
            for size in 0..2 { assert_eq!(b(s.gathered(size, u)), b(unsafe { groom_gathered(&c, size as i32, u) }), "{kind}") }
            let (x, left, turn, deep, third, l) = (30. * r.f(), 40. * r.f() - 1., 7. * r.f(), r.f(), r.below(3) as f32, [r.f(), r.f(), r.f()]);
            assert_eq!(<[f32; 2]>::from(s.across(x, left, turn, deep, third, l)).map(b), unsafe { groom_across(&c, x, left, turn, deep, third, V3f(l)) }.0.map(b), "{kind}");
            n += 50;
        }
    }
    for w in groom::words::WORDS.iter().map(|w| w.0.to_string()).chain(["Gray", " dark-gray ", "blond", "dark_blond", "BLOND", "blond ", "platinum blond", "ash blond hair", "mustard", "", "salt and pepper", "Salt-and-Pepper", "graygray", "blond blond", "#123456", "x x x x x x x x x x x x x x x x x x x x x x x x", "\u{a0}black"].map(String::from)) {
        let mut why: Text = null();
        let c = unsafe { groom_color(m, keep.text(&w), &mut why) };
        match groom::words::color(&w) { Ok(a) => assert_eq!(a, text(c), "{w}"), Err(e) => { assert!(c.is_null(), "{w}"); assert_eq!(e, text(why), "{w}") } }
        let (mut color, mut share) = (null::<c_char>(), 0.);
        let is = unsafe { groom_mixed(keep.text(&w), &mut color, &mut share) };
        assert_eq!(groom::words::mixed(&w).map(|x| (x.0.to_string(), b(x.1))), is.then(|| (text(color), b(share))), "{w}");
        n += 2;
    }
    n
}
/// All the hair a figure has, with what was not asked for.
pub fn all_of(body: &Body) -> Vec<GroomRecipe> { groom::all_of(body.recipe.figures.iter().find(|f| f.name == body.what).unwrap()) }
extern "C" fn tone_of(o: O, name: Text, out: *mut [f64; 3]) -> bool {
    let r: &relay_art::recipe::FigureRecipe = unsafe { &*o.cast() };
    let n = text(name);
    let Some(c) = r.texture.as_ref().and_then(|t| t.mats.iter().find(|x| x.0 == n)).and_then(|m| m.1.tone()) else { return false };
    unsafe { *out = c }
    true
}
/// The same said by the C, its paint's colours handed in.
pub fn all_of_c(what: &str, r: &relay_art::recipe::FigureRecipe) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let human = r.human.as_deref().map(|h| recipe(&mut keep, h));
    // What a figure is by itself: only its hair and where it stands are asked for.
    let mut own = relay_art::engine::Engine::default().recipe("t.star", "f = Figure('X')\nf.bone('root')\nf.done()\n").unwrap().figures[0].clone();
    own.span = r.span.clone();
    (own.grooms, own.hairs) = (r.grooms.clone(), r.hairs);
    let c = into_c(m, unsafe { recipe_way_RFigureRecipe() }, &own);
    let l = unsafe { groom_all_of(m, c, human.as_ref().map_or(null(), |h| h), Paint { of: std::ptr::from_ref(r).cast(), tone: Some(tone_of) }) };
    let a = groom::all_of(r);
    assert_eq!(a.len(), l.n, "{what}");
    let size = unsafe { way_size(recipe_way_RGroomRecipe()) };
    for (i, a) in a.iter().enumerate() { assert_eq!(format!("{a:?}"), told(m, unsafe { recipe_way_RGroomRecipe() }, unsafe { l.p.cast::<u8>().add(i * size).cast() }), "{what} {i}") }
    a.len() * 80
}

#[repr(C, align(16))] struct CHead([u8; 4096]);
extern "C" {
    fn groom_head_of(m: M, f: *const CFigure, bare: *const CFigure, human: *const CRecipe, with: *const GroomWith, out: *mut CHead, why: *mut Text) -> bool;
    fn groom_head_scalp(h: *const CHead, p: V3f) -> f32;
    fn groom_head_above(h: *const CHead, p: V3f) -> f32;
    fn groom_head_by_brows(h: *const CHead, p: V3f) -> bool;
    fn groom_head_grows(h: *const CHead, kind: Text, p: V3f) -> f32;
    fn groom_head_rim(m: M, h: *const CHead, side: f32, low: bool) -> List<V3>;
    fn groom_head_over_lip(h: *const CHead, p: V3f, out: *mut f32) -> bool;
    fn groom_head_place(h: *const CHead, name: Said, p: V3f) -> f32;
}
/// What a head says of every place of its skin and of places off it.
pub fn head(body: &Body, r: &mut super::rig::Rng) -> usize {
    let (mut keep, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m: M = &mut *mem;
    let own = body.recipe.figures.iter().find(|f| f.name == body.what).unwrap();
    let (cf, cb) = (keep.figure(&body.f), keep.figure(&body.bare));
    let human = own.human.as_deref().map(|h| recipe(&mut keep, h));
    let l = lore();
    let with = GroomWith { lore: l, ground: unsafe { (*l).ground }, hide: null(), threads: 4 };
    let (mut c, mut why) = (Box::new(CHead([0; 4096])), null());
    let good = unsafe { groom_head_of(m, &cf, &cb, human.as_ref().map_or(null(), |h| h), &with, &mut *c, &mut why) };
    let a = match groom::head::Head::of(&body.f, &body.bare, own.human.as_deref()) { Ok(a) => a, Err(e) => { assert!(!good); assert_eq!(e, text(why)); return 1 } };
    assert!(good);
    let (c, k) = (&*c as *const CHead, [keep.text("brows"), keep.text("beard"), keep.text("moustache"), keep.text("goatee")]);
    let top: Vec<V3> = body.bare.mesh.positions.iter().copied().filter(|p| p[2] > a.at[2] - 22. * a.size).collect();
    unsafe {
        for i in 0..top.len() + 4000 {
            let mut p = top[i % top.len()];
            if i >= top.len() { for x in &mut p { *x += (r.f() - 0.5) * 0.06 } }
            let q = V3f(p);
            assert_eq!(a.usual(p).is_some(), a.usual(p).is_some());
            assert_eq!(b(a.scalp(p)), b(groom_head_scalp(c, q)), "scalp {p:?} {} {}", a.scalp(p), groom_head_scalp(c, q));
            assert_eq!((b(a.above(p)), a.by_brows(p)), (b(groom_head_above(c, q)), groom_head_by_brows(c, q)), "{p:?} {:?} {} {}", a.usual(p), a.above(p), groom_head_above(c, q));
            for (w, k) in ["brows", "beard", "moustache", "goatee"].iter().zip(k) { assert_eq!(b(a.grows(w, p)), b(groom_head_grows(c, k, q)), "{w} {p:?}") }
            let mut up = 0.;
            assert_eq!(a.over_lip(p).map(b), groom_head_over_lip(c, q, &mut up).then(|| b(up)), "{p:?}");
            for w in groom::head::PLACES.iter().chain(&["nose"]) { assert_eq!(b(a.place(w, p)), b(groom_head_place(c, Said::of(w), q)), "{w} {p:?}") }
            n += 17;
        }
        for side in [1., -1.] { for low in [false, true] { n += same("rim", &a.rim(side, low), groom_head_rim(m, c, side, low).get()) } }
    }
    n
}

fn pick<'a>(r: &mut super::rig::Rng, l: &[&'a str]) -> &'a str { l[r.below(l.len())] }
/// A call of groom() with some of its words, each some way.
pub fn made_up(r: &mut super::rig::Rng, kind: &str, more: &str) -> String {
    let mut s = format!("f.groom('{kind}'{more}");
    let share = ["back", "wave", "curl", "clump", "frizz", "layers", "fringe", "wisps", "stand", "under", "tied", "gray", "wet", "vary"];
    for w in share { if r.f() < 0.16 { s += &format!(", {w}={:.3}", r.f()) } }
    for (w, lo, hi) in [("length", 0.01, 0.7), ("high", 0., 0.05), ("knot", -0.05, 0.05), ("part", -1., 1.), ("reach", 0.01, 0.1), ("shine", 0., 2.)] { if r.f() < 0.16 { s += &format!(", {w}={:.4}", lo + (hi - lo) * r.f()) } }
    if r.f() < 0.25 { s += &format!(", cut={}", pick(r, &["'ear'", "'jaw'", "'chin'", "'neck'", "'shoulder'", "'chest'", ".04", ".15", "False"])) }
    if r.f() < 0.2 { s += &format!(", where={}", pick(r, &["'top'", "'sides'", "['left', 'back']", "'nape'", "['front']", "'right'"])) }
    if r.f() < 0.2 { s += &format!(", wind=({:.1}, {:.1}, {:.1})", 20. * r.f() - 10., 20. * r.f() - 10., 4. * r.f()) }
    if r.f() < 0.12 { s += ", float=True" }
    if r.f() < 0.1 { s += ", swing=False" }
    if r.f() < 0.15 { s += &format!(", way=({:.1}, {:.1}, {:.1})", 2. * r.f() - 1., 2. * r.f() - 1., 2. * r.f() - 1.) }
    if r.f() < 0.12 { s += ", lines=[[(0, -.1, 1.7), (.05, -.12, 1.6), (.08, -.1, 1.5)], [(.03, 0, 1.75), (.1, .1, 1.7)]]" }
    if r.f() < 0.3 { s += &format!(", color={}, streaks=('#8ff0ff', {:.2}), tip='#ffffff'", pick(r, &["'#6b4a2c'", "'salt and pepper'", "'auburn'"]), r.f()) }
    if r.f() < 0.2 { s += &format!(", root='#201510', glow=('#ff8800', {:.2})", 3. * r.f()) }
    s += &format!(", seed={}", r.below(1000));
    if !more.contains("thick") { s += &format!(", thick={:.2}", 0.05 + 0.3 * r.f()) }
    s + ")"
}
