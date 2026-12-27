//! `c/vehicle` beside `src/vehicle`: every vehicle drawn by both, and each bit of what came out held against the other's, bone by
//! bone, part by part, point by point. Run by `c/against.sh vehicle`.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod both;

use both::c::{CMesh, List, Mem};
use relay_art::recipe::Span;
use relay_art::vehicle::{self, rig, shell, Painted, Spec, State, KINDS};
use std::ffi::{c_char, c_void, CStr};

type P = [f64; 3];
type Q = [f64; 2];

#[repr(C)] #[derive(Clone, Copy)]
struct CBone { name: *const c_char, parent: *const c_char, at: P, about: P }
#[repr(C)] #[derive(Clone, Copy)]
struct CHold { name: *const c_char, bone: *const c_char, at: P, rot: P }
#[repr(C)] #[derive(Clone, Copy)]
struct CShell { mem: *mut Mem, p: List<P>, n: List<P>, t: List<[u32; 3]>, soft: List<u8> }
#[repr(C)] #[derive(Clone, Copy)]
struct CPart { bone: *const c_char, of: u32, s: CShell }
#[repr(C)] #[derive(Clone, Copy)]
struct Craft { mem: *mut Mem, bones: List<CBone>, parts: List<*mut CPart>, points: List<CHold>, coarse: f64, share: f64 }
#[repr(C)] #[derive(Clone, Copy, Debug)]
struct Text { p: *const c_char, n: usize }
impl Text { fn of(s: &str) -> Text { Text { p: s.as_ptr().cast(), n: s.len() } } fn get(&self) -> &str { if self.n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(self.p.cast(), self.n) }).expect("UTF-8") } } }
#[repr(C)] #[derive(Clone, Copy)]
struct Opt<T> { is: bool, v: T }
impl<T: Copy> Opt<T> { fn of(o: Option<T>, none: T) -> Opt<T> { Opt { is: o.is_some(), v: o.unwrap_or(none) } } fn get(&self) -> Option<T> { self.is.then_some(self.v) } }
/// RVehicleSpec.
#[repr(C)] #[derive(Clone, Copy)]
struct CSpec { kind: Text, wrecked: bool, seed: u64, tris: u32, look: CPainted }
#[repr(C)] #[derive(Clone, Copy)]
struct CPainted { state: u32, paint: Opt<P>, second: Opt<P>, pixels: u32 }
impl CSpec { fn of(s: &Spec) -> CSpec { let l = &s.look; CSpec { kind: Text::of(&s.kind), wrecked: s.wrecked, seed: s.seed, tris: s.tris, look: CPainted { state: l.state as u32, paint: Opt::of(l.paint, [0.; 3]), second: Opt::of(l.second, [0.; 3]), pixels: l.pixels } } } }
#[repr(C)]
struct CSpan { file: Text, line: u32, col: u32 }
fn span() -> Span { Span { file: "a.star".into(), line: 3, col: 9 } }
impl CSpan { fn new() -> CSpan { CSpan { file: Text::of("a.star"), line: 3, col: 9 } } }
#[repr(C)]
struct CLook { kind: *const c_char, color: Opt<P>, wear: f64, dirt: f64, age: f64, rough: Opt<f64>, rust: Opt<f64>, scale: f64, seed: u32 }
#[repr(C)]
struct CMats { of: *mut c_void, made: extern "C" fn(*mut c_void, *mut Mem, *const c_char, *const CLook) -> List<u8>, grain: extern "C" fn(*const c_char) -> i32 }
#[repr(C)]
struct VehiclePart { bone: *const c_char, mat: *const c_char, tris: usize, grain: bool }
#[repr(C)] #[derive(Clone, Copy)]
struct WayPart { name: *const c_char, at: usize, of: extern "C" fn() -> *const Way, how: u32 }
#[repr(C)]
struct Way { name: *const c_char, is: u32, how: u32, size: usize, n: usize, v: usize, parts: *const WayPart, of: Option<extern "C" fn() -> *const Way> }
#[repr(C)] #[derive(Clone, Copy, Debug, PartialEq)]
struct Far { i: usize, d: f64 }

extern "C" {
    fn vehicle_drawn(mem: *mut Mem, kind: Text, coarse: f64) -> *mut Craft;
    fn vehicle_built(mem: *mut Mem, s: *const CSpec) -> *mut Craft;
    fn vehicle_usual(kind: Text) -> u32;
    fn vehicle_kind(kind: Text) -> *const c_char;
    fn vehicle_mesh(mem: *mut Mem, b: *const Craft, part: usize, fewer: extern "C" fn(*mut c_void, *mut Mem, *const CMesh, usize, *mut CMesh) -> bool, of: *mut c_void, out: *mut CMesh) -> *const c_char;
    fn vehicle_part(b: *const Craft, part: usize, kind: Text, state: u32) -> VehiclePart;
    fn vehicle_clips(mem: *mut Mem, b: *const Craft, kind: Text, span: CSpan) -> List<u8>;
    fn vehicle_texture(mem: *mut Mem, b: *const Craft, s: *const CSpec, span: CSpan, mats: *const CMats) -> Big;
    fn vehicle_settle(mem: *mut Mem, r: *mut u8, all: *mut List<u8>, mats: *const CMats);
    static vehicle_told: *const c_char;
    fn recipe_debug(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn recipe_way_RClipRecipes() -> *const Way;
    fn recipe_way_RTexture() -> *const Way;
    fn recipe_way_RRecipe() -> *const Way;
    fn recipe_way_RStuffs() -> *const Way;
    fn recipe_way_RLayer() -> *const Way;
    fn delaunay_of(mem: *mut Mem, at: List<Q>) -> List<[u32; 3]>;
    fn delaunay_sort(f: List<Far>);
    fn drawn_parted(mem: *mut Mem, loops: *mut List<List<Q>>, step: f64, all: *mut List<Q>) -> List<[u32; 3]>;
}

fn text(p: *const c_char) -> String { unsafe { CStr::from_ptr(p) }.to_str().expect("a name").to_string() }
fn bits3(p: &P) -> [u64; 3] { p.map(f64::to_bits) }
fn next(s: &mut u64) -> u64 { *s = s.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407); *s >> 24 }
fn real(s: &mut u64) -> f64 { (next(s) % (1 << 30)) as f64 / (1u64 << 30) as f64 }

/// How many triangles were alike.
fn same(what: &str, a: &rig::Rig, b: &Craft) -> usize {
    let names = |m: rig::M| rig::NAMES.iter().position(|n| n.0 == m).expect("a stuff") as u32;
    let (x, y): (Vec<_>, Vec<_>) = (a.parts.iter().map(|p| (p.0.clone(), names(p.1))).collect(), b.parts.get().iter().map(|p| { let p = unsafe { &**p }; (text(p.bone), p.of) }).collect());
    for (i, (p, q)) in x.iter().zip(&y).enumerate() { assert_eq!(p, q, "{what}: part {i}") }
    assert_eq!(x.len(), y.len(), "{what}: parts, {x:?} {y:?}");
    let mut n = 0;
    for (p, q) in a.parts.iter().zip(b.parts.get()) {
        let (s, c, at) = (&p.2, unsafe { &(**q).s }, format!("{what}: {} {:?}", p.0, p.1));
        for (i, (v, w)) in s.p.iter().zip(c.p.get()).enumerate() { assert_eq!(bits3(v), bits3(w), "{at}, place {i} of {} and {}: {v:?} {w:?}", s.p.len(), c.p.n) }
        for (i, (v, w)) in s.n.iter().zip(c.n.get()).enumerate() { assert_eq!(bits3(v), bits3(w), "{at}, way {i} of {}: {v:?} {w:?}", s.n.len()) }
        for (i, (v, w)) in s.t.iter().zip(c.t.get()).enumerate() { assert_eq!(v, w, "{at}, triangle {i} of {}", s.t.len()) }
        assert_eq!((s.p.len(), s.n.len(), s.t.len(), s.soft.len()), (c.p.n, c.n.n, c.t.n, c.soft.n), "{at}");
        assert!(s.soft.iter().zip(c.soft.get()).all(|(a, b)| *a as u8 == *b), "{at}: soft");
        n += s.t.len();
    }
    assert_eq!(a.bones.len(), b.bones.n, "{what}: bones");
    for (p, q) in a.bones.iter().zip(b.bones.get()) { assert_eq!((&p.name, &p.parent, bits3(&p.at), bits3(&p.about)), (&text(q.name), &text(q.parent), bits3(&q.at), bits3(&q.about)), "{what}: a bone") }
    assert_eq!(a.points.len(), b.points.n, "{what}: points");
    for (p, q) in a.points.iter().zip(b.points.get()) { assert_eq!((&p.name, &p.bone, bits3(&p.at), bits3(&p.rot)), (&text(q.name), &text(q.bone), bits3(&q.at), bits3(&q.rot)), "{what}: a point") }
    assert_eq!((a.coarse.to_bits(), a.share.to_bits()), (b.coarse.to_bits(), b.share.to_bits()), "{what}: share {} {}", a.share, b.share);
    n
}

/// Points joined to triangles, on grids where many lie alike far and at random, and the order the sort leaves like ones in.
#[test]
fn triangles_of_points() {
    let mut s = 7;
    let (mut n, mut most) = (0, 0);
    for round in 0..4000 {
        let many = 3 + next(&mut s) as usize % if round % 40 == 0 { 3000 } else { 120 };
        let wide = [1., 3., 8., 40.][round % 4];
        let at: Vec<Q> = (0..many).map(|i| match round % 5 {
            0 => [real(&mut s), real(&mut s)],
            1 => [(real(&mut s) * wide).floor(), (real(&mut s) * wide).floor()],
            2 => { let w = (many as f64).sqrt() as usize + 1; [(i % w) as f64 * 0.1 + if i / w % 2 == 1 { 0.002 } else { 0. }, (i / w) as f64 * 0.1] }
            3 => { let a = i as f64 / many as f64 * std::f64::consts::TAU; [a.cos() * 1.5, a.sin() * wide] }
            _ => [real(&mut s) * 1e-9 + (i % 3) as f64, (i % 3) as f64 * 0.5 + real(&mut s) * 1e-16],
        }).collect();
        let pts: Vec<_> = at.iter().map(|p| delaunator::Point { x: p[0], y: p[1] }).collect();
        let want: Vec<u32> = delaunator::triangulate(&pts).triangles.iter().map(|v| *v as u32).collect();
        let mut m = Mem::new();
        let got = unsafe { delaunay_of(&mut *m, List::of(&at)) };
        assert_eq!(want, got.get().concat(), "round {round} of {many}");
        n += want.len() / 3; most = most.max(many);
        let mut a: Vec<Far> = (0..many).map(|i| Far { i, d: match round % 4 { 0 => real(&mut s), 1 => (real(&mut s) * 9.).floor() - 4., 2 => i as f64 - many as f64 * real(&mut s), _ => ((i * i) % 17) as f64 } }).collect();
        let b = a.clone();
        a.sort_unstable_by(|a, b| a.d.total_cmp(&b.d));
        unsafe { delaunay_sort(List::of(&b)) };
        assert_eq!(a, b, "sort {round} of {many}");
    }
    println!("{n} triangles of up to {most} points alike");
}

#[test]
fn every_kind_as_drawn() {
    let one = std::env::var("KIND").unwrap_or_default();
    let mut n = 0;
    for (kind, ..) in KINDS { if one.is_empty() || one == kind {
        for coarse in [1., 0.5, 0.73, 1.3, 1.61, 2.2] {
            let a = vehicle::drawn(kind, coarse);
            let mut m = Mem::new();
            let b = unsafe { &*vehicle_drawn(&mut *m, Text::of(kind), coarse) };
            n += same(&format!("{kind} {coarse}"), &a, b);
        }
        println!("{kind} alike");
    } }
    println!("{n} triangles alike");
}

/// Thinned by the Rust, whose C is `c/solid`.
extern "C" fn fewer(_of: *mut c_void, mem: *mut Mem, m: *const CMesh, tris: usize, out: *mut CMesh) -> bool {
    match relay_art::solid::fewer(&both::take(unsafe { &*m }), tris, 0.) {
        Ok(thin) => { let g = both::give(&thin); unsafe { *out = both::c::mesh_copy(mem, &g.m) }; true }
        Err(_) => false,
    }
}

fn spec(kind: &str, tris: u32, wrecked: Option<u64>) -> Spec { Spec { kind: kind.into(), wrecked: wrecked.is_some(), seed: wrecked.unwrap_or(1), tris, look: Default::default() } }

/// Made for a number of triangles, wrecked by several seeds, and the meshes of all its parts.
#[test]
fn every_kind_as_built() {
    let one = std::env::var("KIND").unwrap_or_default();
    let full = std::env::var("FULL").is_ok();
    let (mut n, mut meshes) = (0, 0);
    for (i, (kind, ..)) in KINDS.iter().enumerate() { if one.is_empty() || one == *kind {
        let usual = vehicle::usual(kind);
        assert_eq!(usual, unsafe { vehicle_usual(Text::of(kind)) });
        let mut asked = vec![(20_000 + 7_000 * i as u32, None), (usual, Some(1)), (30_000, Some(2 + i as u64))];
        if full { asked.extend([(usual, None), (4_000, None), (400_000, None), (usual, Some(77)), (usual, Some(u64::MAX - 3)), (4_000, Some(5)), (400_000, Some(3)), (90_000, Some(1 << 50)), (0, None)]) }
        for (tris, wrecked) in asked {
            let (s, what) = (spec(kind, tris, wrecked), format!("{kind} {tris} {wrecked:?}"));
            let a = vehicle::build(&s);
            let mut m = Mem::new();
            let mem: *mut Mem = &mut *m;
            let b = unsafe { &*vehicle_built(mem, &CSpec::of(&s)) };
            n += same(&what, &a, b);
            for part in 0..=a.parts.len() {
                let mut out = std::mem::MaybeUninit::<CMesh>::uninit();
                let wrong = unsafe { vehicle_mesh(mem, b, part, fewer, std::ptr::null_mut(), out.as_mut_ptr()) };
                match vehicle::make(&vehicle::Piece { of: s.clone(), part: part as u16 }) {
                    Ok(x) => { assert!(wrong.is_null(), "{what}: {}", text(wrong)); both::same(&format!("{what}, mesh {part}"), &x, &both::take(unsafe { &*out.as_ptr() })); meshes += 1 }
                    Err(e) => assert_eq!(e, text(wrong), "{what}, mesh {part}"),
                }
            }
        }
        println!("{kind} alike");
    } }
    println!("{n} triangles, {meshes} meshes alike");
}

/// How long each takes to draw and to wreck them all, five times over: TIME=1, alone.
#[test]
fn time() {
    if std::env::var("TIME").is_err() { return }
    let specs: Vec<Spec> = KINDS.iter().flat_map(|(k, ..)| [spec(k, vehicle::usual(k), None), spec(k, vehicle::usual(k), Some(1))]).collect();
    for _ in 0..3 {
        let from = std::time::Instant::now();
        for _ in 0..5 { for s in &specs { std::hint::black_box(vehicle::build(s)); } }
        let rust = from.elapsed().as_secs_f64();
        let from = std::time::Instant::now();
        for _ in 0..5 { for s in &specs { let mut m = Mem::new(); std::hint::black_box(unsafe { vehicle_built(&mut *m, &CSpec::of(s)) }); } }
        let c = from.elapsed().as_secs_f64();
        println!("C {:.1} ms a vehicle, Rust {:.1} ms: {:.0} %", c * 1e3 / 90., rust * 1e3 / 90., c / rust * 100.);
    }
}

#[test]
fn names() {
    for (kind, _, other) in KINDS { for n in other.iter().chain([&kind]) { assert_eq!(kind, text(unsafe { vehicle_kind(Text::of(n)) })) } }
    assert!(unsafe { vehicle_kind(Text::of("cars")) }.is_null());
}

// ------------------------------------------------------------------ paint and clips

/// The ready materials asked for, in turn: the C is given one coat that says which, and what the Rust has for it is put there after.
fn asked<T>(f: impl FnOnce(&mut Vec<String>) -> T) -> T { thread_local!(static A: std::cell::RefCell<Vec<String>> = const { std::cell::RefCell::new(Vec::new()) }); A.with_borrow_mut(f) }
extern "C" fn made(_of: *mut c_void, mem: *mut Mem, name: *const c_char, l: *const CLook) -> List<u8> {
    let l = unsafe { &*l };
    let look = relay_art::tex::mats::Look { kind: (!l.kind.is_null()).then(|| text(l.kind)), color: l.color.get(), wear: l.wear, dirt: l.dirt, age: l.age, rough: l.rough.get(), rust: l.rust.get(), scale: l.scale, seed: l.seed, ..Default::default() };
    let coats = relay_art::tex::mats::made(&text(name), &look).map(|m| m.layers).unwrap_or_default();
    let which = asked(|a| { a.push(coats.iter().map(|l| format!("{l:?}")).collect::<Vec<_>>().join(", ")); a.len() - 1 });
    extern "C" { fn mem_grow(m: *mut Mem, p: *mut c_void, cap: *mut usize, want: usize, size: usize) -> *mut c_void; }
    unsafe {
        let (way, mut cap) = (&*recipe_way_RLayer(), 0);
        let p: *mut u8 = mem_grow(mem, std::ptr::null_mut(), &mut cap, 2, way.size).cast();
        std::ptr::write_bytes(p, 0, way.size * 2);
        p.add(at(way, "level")).cast::<f64>().write(1e9 + which as f64);
        List { p, n: 1, cap }
    }
}
extern "C" fn grain(name: *const c_char) -> i32 { relay_art::tex::grain::number(&text(name)).map_or(-1, i32::from) }
fn mats() -> CMats { CMats { of: std::ptr::null_mut(), made, grain } }
/// Where a part of a thing is.
fn at(way: &Way, name: &str) -> usize { part(way, name).at }
fn part(way: &Way, name: &str) -> WayPart { *unsafe { std::slice::from_raw_parts(way.parts, way.n) }.iter().find(|p| text(p.name) == name).unwrap_or_else(|| panic!("no {name}")) }
fn said(mem: *mut Mem, way: *const Way, of: *const c_void) -> String {
    let mut s = unsafe { recipe_debug(mem, way, of) }.get().to_string();
    let bare = "Layer { color: None, rough: None, metal: None, height: None, level: 1";
    while let Some(i) = s.find(bare) {
        let k: usize = s[i + bare.len()..].split('.').next().unwrap().parse().unwrap();
        let end = i + s[i..].find('}').unwrap() + 1;
        s.replace_range(i..end, &asked(|a| a[k].clone()));
    }
    s
}
fn alike(what: &str, a: &str, b: &str) -> usize {
    if a != b {
        let i = a.bytes().zip(b.bytes()).take_while(|x| x.0 == x.1).count();
        panic!("{what}, at {i}\n  Rust ..{}\n  C    ..{}", &a[i.saturating_sub(150)..(i + 150).min(a.len())], &b[i.saturating_sub(150)..(i + 150).min(b.len())]);
    }
    a.len()
}
const COLOR: P = [0.25, 0.031, 0.7];
/// A texture as it lies in the C, by its bytes.
#[repr(C, align(16))]
struct Big([u8; TEXTURE]);
const TEXTURE: usize = 232;

#[test]
fn paint_and_clips() {
    let mut n = 0;
    assert_eq!(TEXTURE, unsafe { (*recipe_way_RTexture()).size });
    assert_eq!(vehicle::told::SPEC, text(unsafe { vehicle_told }));
    for kind in KINDS.iter().map(|k| k.0).chain(["unheard of"]) { for state in [State::Clean, State::Dirty, State::Wrecked] { for (seed, pixels, paint, second) in [(1, 2048, None, None), (77, 256, Some(COLOR), None), (1 << 40 | 5, 8192, None, Some(COLOR)), (u64::MAX, 0, Some(COLOR), Some([1., 0., 0.5]))] {
        asked(Vec::clear);
        let s = Spec { kind: kind.into(), wrecked: state == State::Wrecked, seed, tris: 5000, look: Painted { state, paint, second, pixels } };
        let what = format!("{kind} {state:?} {seed}");
        let (a, mut m) = (vehicle::build(&s), Mem::new());
        let mem: *mut Mem = &mut *m;
        let b = unsafe { vehicle_built(mem, &CSpec::of(&s)) };
        n += alike(&format!("{what}: clips"), &format!("{:?}", vehicle::moves::clips(&a, kind, span())), &said(mem, unsafe { recipe_way_RClipRecipes() }, (&unsafe { vehicle_clips(mem, b, Text::of(kind), CSpan::new()) }) as *const _ as *const c_void));
        let t = unsafe { vehicle_texture(mem, b, &CSpec::of(&s), CSpan::new(), &mats()) };
        n += alike(&format!("{what}: paint"), &format!("{:?}", vehicle::coat::texture(&a, &s, span())), &said(mem, unsafe { recipe_way_RTexture() }, (&t as *const Big).cast()));
        for (i, p) in a.parts.iter().enumerate() {
            let q = unsafe { vehicle_part(b, i, Text::of(kind), state as u32) };
            assert_eq!((p.0.clone(), vehicle::coat::name(kind, state, p.1), p.2.t.len(), matches!(p.1, rig::M::Wood | rig::M::Deck)), (text(q.bone), text(q.mat), q.tris, q.grain), "{what}");
        }
    } } }
    println!("{n} letters alike");
}

/// Recipes with vehicles in them, other things, and materials that were told: what each is given for its look.
#[test]
fn a_recipe_settled() {
    use relay_art::recipe::{AssetRecipe, FigureRecipe, Part, Recipe, Shape, Solid, Uv, Worn};
    use relay_art::tex::stuff::Stuff;
    use relay_mesh::math::Xf;
    let mut n = 0;
    let bare = relay_art::engine::Engine::default().recipe("t.star", "a = Asset('SM_A')\na.add(solid.box((1, 1, 1)), 'Iron')\na.done()\n").unwrap_or_else(|e| panic!("{e}")).assets[0].clone();
    let vehicles = |k: usize, state: State, pixels: u32| Spec { kind: KINDS[k % 9].0.into(), wrecked: state == State::Wrecked, seed: k as u64, tris: 4000, look: Painted { state, paint: (k % 2 == 0).then_some(COLOR), second: (k % 3 == 0).then_some(COLOR), pixels } };
    for round in 0..24usize {
        asked(Vec::clear);
        let mut r = Recipe::default();
        let states = [State::Clean, State::Dirty, State::Wrecked];
        let mut all: Vec<Stuff> = ["Paint", "Trim", "Pane", "DeadLamp"].iter().enumerate().filter(|x| round >> x.0 & 1 == 1).map(|x| Stuff { name: x.1.to_string(), span: span(), ..Default::default() }).collect();
        let mut specs = Vec::new();
        for i in 0..3 {
            let (s, moved, none) = (vehicles(round + i, states[(round / 2 + i) % 3], if (round + i) % 3 == 0 { 0 } else { 512 }), i % 2 == 0, round % 5 == 4 && i == 1);
            let mut shape = relay_art::model::solid(relay_art::model::Op::Vehicle(vehicle::Piece { of: s.clone(), part: 1 }));
            if moved { shape = Shape::Solid(Box::new(Solid::Moved { of: shape, xf: Xf::at_rot([1., 2., 3.], [0.; 3]) })) }
            if none { shape = Shape::Box { size: [1.; 3], bev: 0., seg: 1 } }
            let part = Part { shape, mat: "x".into(), inside: None, xf: Xf::IDENTITY, grain: 0, uv: Uv::Box, uvscale: 1., wear_all: 0., offset: false, span: span() };
            if i < 2 { r.assets.push(AssetRecipe { parts: vec![part], ..bare.clone() }) } else { r.figures.push(FigureRecipe { parts: vec![Worn { part, on: None, bone: None, hide: false, swing: None, bend: false, sink: 0., with: false, rides: false, plumb: None }], ..Default::default() }) }
            specs.push((s, moved, none));
        }
        // The same by hand in the C's types.
        let mut m = Mem::new();
        let mem: *mut Mem = &mut *m;
        let mut keep: Vec<Vec<u128>> = Vec::new();
        let mut room = |bytes: usize| -> *mut u8 { keep.push(vec![0u128; bytes / 16 + 1]); keep.last_mut().unwrap().as_mut_ptr().cast() };
        unsafe {
            let way = &*recipe_way_RRecipe();
            let c = room(way.size);
            let shape_of = |of: *const Way| -> &'static Way { &*of };
            let mut put = |to: *mut u8, one: &'static Way, i: usize, room: &mut dyn FnMut(usize) -> *mut u8| {
                let (s, moved, none) = &specs[i];
                let parts = &*(part(one, "parts").of)();
                let item = shape_of(parts.of.unwrap()());
                let mem_part = room(item.size);
                to.add(at(one, "parts")).cast::<List<u8>>().write(List { p: mem_part, n: 1, cap: 1 });
                let (part_way, part_at) = if item.n < 12 { (item, 0) } else { (item, 0) };
                let (part_way, part_at) = if text(part_way.name) == "Worn" { let p = part(part_way, "part"); (shape_of((p.of)()), p.at) } else { (part_way, part_at) };
                mem_part.add(part_at + at(part_way, "span")).cast::<CSpan>().write(CSpan::new());
                let shape = shape_of((part(part_way, "shape").of)());
                let mut here = mem_part.add(part_at + at(part_way, "shape"));
                // An ENUM is a word that says which, then the thing itself; a box is where it is.
                let which = |w: &Way, name: &str| -> (u32, usize, Option<&'static Way>) { let i = std::slice::from_raw_parts(w.parts, w.n).iter().position(|p| text(p.name) == name).unwrap(); let p = *w.parts.add(i); (i as u32, p.at, Some(&*(p.of)())) };
                if *none { here.cast::<u32>().write(which(shape, "Box").0); return }
                for go in 0..1 + usize::from(*moved) {
                    let (k, off, boxed) = which(shape, "Solid");
                    here.cast::<u32>().write(k);
                    let solid = shape_of(boxed.unwrap().of.unwrap()());
                    let next = room(solid.size);
                    here.add(off).cast::<*mut u8>().write(next);
                    if go == 0 && *moved { let (k, off, w) = which(solid, "Moved"); next.cast::<u32>().write(k); here = next.add(off + at(w.unwrap(), "of")); continue }
                    let (k, off, boxed) = which(solid, "Model");
                    next.cast::<u32>().write(k);
                    let op = shape_of(boxed.unwrap().of.unwrap()());
                    let last = room(op.size);
                    next.add(off).cast::<*mut u8>().write(last);
                    let (k, off, piece) = which(op, "Vehicle");
                    last.cast::<u32>().write(k);
                    last.add(off + at(piece.unwrap(), "of")).cast::<CSpec>().write(CSpec::of(s));
                }
            };
            let lists = [("assets", 2usize, 0usize), ("figures", 1, 2)].map(|(name, many, from)| {
                let one = shape_of((*(part(way, name).of)()).of.unwrap()());
                let p = room(one.size * many);
                c.add(at(way, name)).cast::<List<u8>>().write(List { p, n: many, cap: many });
                for i in 0..many { put(p.add(one.size * i), one, from + i, &mut room) }
                (name, one, p, many)
            });
            let stuffs = recipe_way_RStuffs();
            let stuff = shape_of((*stuffs).of.unwrap()());
            let own = room(stuff.size * 4);
            for (i, s) in all.iter().enumerate() { let p = own.add(stuff.size * i); p.add(at(stuff, "name")).cast::<Text>().write(Text::of(match s.name.as_str() { "Paint" => "Paint", "Trim" => "Trim", "Pane" => "Pane", _ => "DeadLamp" })); p.add(at(stuff, "span")).cast::<CSpan>().write(CSpan::new()) }
            // Grown by the C, so its own.
            extern "C" { fn mem_grow(m: *mut Mem, p: *mut c_void, cap: *mut usize, want: usize, size: usize) -> *mut c_void; }
            let mut cap = 0;
            let grown: *mut u8 = mem_grow(mem, std::ptr::null_mut(), &mut cap, all.len().max(1), stuff.size).cast();
            std::ptr::copy_nonoverlapping(own, grown, stuff.size * all.len());
            let mut list = List { p: grown, n: all.len(), cap };
            vehicle_settle(mem, c, &mut list, &mats());
            vehicle::coat::settle(&mut r, &mut all);
            n += alike(&format!("round {round}, stuffs"), &format!("{all:?}"), &said(mem, stuffs, (&list as *const List<u8>).cast()));
            for (name, one, p, many) in lists {
                let t = part(one, "texture");
                for i in 0..many {
                    let rust = if name == "assets" { &r.assets[i].texture } else { &r.figures[i].texture };
                    n += alike(&format!("round {round}, {name} {i}"), &format!("{rust:?}"), &said(mem, (t.of)(), p.add(one.size * i + t.at).cast()));
                }
            }
        }
    }
    println!("{n} letters alike");
}
