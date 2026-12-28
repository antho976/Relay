//! `c/fluid` beside `src/fluid`: the air at every step, what stands in its way, every kind of smoke at each step it is asked for, and
//! fire's film, bit by bit, the C on one thread and on eight. Run by `c/against.sh fluid`; FULL=1 for the kinds as large as they are.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod both;

use both::c::{List, Mem};
use relay_art::fluid::burn::{Burn, Seen};
use relay_art::fluid::flow::{Cell, Flow, Look, Push, Stir};
use relay_art::fluid::four::F4;
use relay_art::fluid::plume::{balls, Plume, Stand, KINDS, WIDTHS};
use relay_art::fluid::walls::Walls;
use relay_art::fluid::Cloud;
use std::ffi::{c_char, c_void};
use std::sync::Arc;

type V3 = [f32; 3];
type Tri = [V3; 3];

#[repr(C)] #[derive(Clone, Copy)]
struct Level { n: [usize; 3], p: List<f32>, b: List<f32>, t: List<f32> }
#[repr(C)] #[derive(Clone, Copy)]
struct Swell { at: V3, wide: f32, much: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct Drag { cell: u32, by: V3, much: f32 }
#[repr(C)]
struct CFlow { mem: *mut Mem, threads: u32, n: [usize; 3], v: List<Cell>, other: List<Cell>, third: List<Cell>, from: List<Cell>, open: bool, levels: usize, level: [Level; 9], swells: List<Swell>, walls: *const CWalls, dragged: List<Drag>, drift: V3 }
#[repr(C)] #[derive(Clone, Copy)]
struct CGate { n: [usize; 3], side: [List<f32>; 6], over: List<f32>, air: List<u8>, plain: List<u8> }
#[repr(C)]
struct CWalls { n: [usize; 3], gates: usize, gate: [CGate; 9], near: List<u8>, free: List<f32>, clear: List<u8>, trees: [u64; 21] }
#[repr(C)]
struct CPush { rise: f32, curl: f32, cool: f32, drag: f32, wind: V3 }
#[repr(C)] #[derive(Clone, Copy)]
struct Text { p: *const c_char, n: usize }
#[repr(C)] #[derive(Clone, Copy)]
struct CCloud { n: [usize; 3], lo: V3, step: f32, thick: List<f32>, heat: List<f32>, blocks: List<f32>, wide: [usize; 3], lost: bool }
#[repr(C)] #[derive(Clone, Copy)]
struct CPlume {
    n: [usize; 3], brief: usize, fine: usize, from: f32, tall: f32, rim: f32, heat: f32, rise: f32, curl: f32, cool: f32, drag: f32, gust: f32, gusts: f32, stir: f32, stirs: f32, calm: f32, stray: f32, thins: [f32; 2],
    points: usize, burst: usize, blast: f32, swells: f32, bursts: u32, throws: f32, ground: f32, lean: f32, clumps: [f32; 2], frays: f32, swirl: f32, arms: u32, tongues: f32, wind: V3, full: usize, burns: bool, cools: f32, open: bool, seed: u32, shutter: f32,
}
impl CPlume {
    fn of(p: &Plume) -> CPlume {
        CPlume { n: p.n, brief: p.short, fine: p.fine, from: p.from, tall: p.tall, rim: p.rim, heat: p.heat, rise: p.rise, curl: p.curl, cool: p.cool, drag: p.drag, gust: p.gust, gusts: p.gusts, stir: p.stir, stirs: p.stirs, calm: p.calm, stray: p.stray, thins: p.thins, points: p.points, burst: p.burst, blast: p.blast, swells: p.swells, bursts: p.bursts, throws: p.throws, ground: p.ground, lean: p.lean, clumps: p.clumps, frays: p.frays, swirl: p.swirl, arms: p.arms, tongues: p.tongues, wind: p.wind, full: p.full, burns: p.burns, cools: p.cools, open: p.open, seed: p.seed, shutter: p.shutter }
    }
    fn back(&self) -> Plume {
        let p = self;
        Plume { n: p.n, short: p.brief, fine: p.fine, from: p.from, tall: p.tall, rim: p.rim, heat: p.heat, rise: p.rise, curl: p.curl, cool: p.cool, drag: p.drag, gust: p.gust, gusts: p.gusts, stir: p.stir, stirs: p.stirs, calm: p.calm, stray: p.stray, thins: p.thins, points: p.points, burst: p.burst, blast: p.blast, swells: p.swells, bursts: p.bursts, throws: p.throws, ground: p.ground, lean: p.lean, clumps: p.clumps, frays: p.frays, swirl: p.swirl, arms: p.arms, tongues: p.tongues, wind: p.wind, full: p.full, burns: p.burns, cools: p.cools, open: p.open, seed: p.seed, shutter: p.shutter }
    }
}
type Tris = extern "C" fn(*mut c_void, *mut Mem) -> List<Tri>;
#[repr(C)] #[derive(Clone, Copy)]
struct CStand { from: usize, key: [u8; 32], of: *mut c_void, tris: Tris, was: Option<Tris>, steps: f32, drift: V3 }
#[repr(C)] #[derive(Clone, Copy)]
struct CBurn { base: f32, slim: f32, side: f32, high: f32, low: f32, churn: f32, cells: f32, burns: f32, seed: u32 }
type To = extern "C" fn(*mut c_void, V3x, V3x, f32, *mut usize, *mut i64) -> bool;
#[repr(C)] #[derive(Clone, Copy)]
struct V3x { c: V3 }
#[repr(C)]
struct CLook { v: *const Cell, n: [usize; 3], sy: usize, sz: usize, top: std::arch::x86_64::__m128 }

extern "C" {
    fn flow_new(m: *mut Mem, n: *const usize, open: bool, threads: u32) -> *mut CFlow;
    fn flow_step(f: *mut CFlow, p: *const CPush);
    fn flow_parted(f: *mut CFlow, rounds: usize);
    fn stir_new(m: *mut Mem, seed: u32) -> *const [Cell; 32768];
    fn walls_any(n: *const usize, t: List<Tri>) -> bool;
    fn walls_new(m: *mut Mem, n: *const usize, open: bool, t: List<Tri>, threads: u32) -> *const CWalls;
    fn walls_look(w: *const CWalls, l: *const CLook, p: V3x) -> [f32; 4];
    fn walls_until(w: *const CWalls, a: V3x, b: V3x) -> V3x;
    fn walls_along(w: *const CWalls, a: V3x, b: V3x) -> V3x;
    fn walls_out(w: *const CWalls, a: V3x) -> V3x;
    fn walls_free(w: *const CWalls, a: V3x, least: f32, out: *mut V3x) -> bool;
    fn walls_bytes(w: *const CWalls) -> usize;
    fn walls_dragged(m: *mut Mem, w: *const CWalls, was: List<Tri>, now: List<Tri>, steps: f32) -> List<Drag>;
    fn plume_named(kind: Text, out: *mut CPlume) -> bool;
    fn plume_told(m: *mut Mem, p: *const CPlume) -> Text;
    fn plume_roofs(p: *const CPlume, t: List<Tri>, threads: u32, out: *mut f32);
    fn plume_under(p: *const CPlume, roofs: *const f32) -> CPlume;
    fn plume_room(p: *const CPlume, out: *mut V3);
    fn plume_balls(p: V3x, seed: u32) -> f32;
    fn plume_blow(p: *const CPlume, steps: List<usize>, stands: List<CStand>, threads: u32, each: extern "C" fn(*mut c_void, usize, *const CCloud, *const c_void), of: *mut c_void);
    fn plume_sums(m: *mut Mem, moved: *const c_void, n: usize, to: To, of: *mut c_void) -> List<[i64; 3]>;
    fn cloud_softened(m: *mut Mem, c: *const CCloud, comes: f32, out: *mut CCloud) -> bool;
    fn cloud_at(c: *const CCloud, p: V3x) -> f32;
    fn cloud_hot(c: *const CCloud, p: V3x) -> f32;
    fn burn_looks(b: *const CBurn, steps: List<usize>, lo: *const f32, wide: *const f32, size: *const usize, threads: u32, each: extern "C" fn(*mut c_void, usize, List<[f32; 6]>), of: *mut c_void);
}

/// Numbers strewn about.
struct Any(u64);
impl Any {
    fn next(&mut self) -> u64 { self.0 = self.0.wrapping_add(0x9e37_79b9_7f4a_7c15); let mut z = self.0; z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9); z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb); z ^ (z >> 31) }
    fn f(&mut self, lo: f32, hi: f32) -> f32 { lo + (hi - lo) * ((self.next() >> 40) as f32 / (1u64 << 24) as f32) }
    fn v(&mut self, lo: f32, hi: f32) -> V3 { [self.f(lo, hi), self.f(lo, hi), self.f(lo, hi)] }
}
fn bits(a: &[f32], b: &[f32], what: &str) -> usize {
    assert_eq!(a.len(), b.len(), "{what}: how many");
    if let Some(i) = (0..a.len()).find(|i| a[*i].to_bits() != b[*i].to_bits() && !(a[*i].is_nan() && b[*i].is_nan())) {
        let bad = (0..a.len()).filter(|i| a[*i].to_bits() != b[*i].to_bits()).count();
        panic!("{what}: number {i} of {} is {:?} in Rust and {:?} in C, {bad} in all", a.len(), a[i], b[i]);
    }
    a.len()
}
fn cells(a: &[Cell], b: &[Cell], what: &str) -> usize { bits(a.as_flattened(), b.as_flattened(), what) }
fn block(lo: V3, hi: V3) -> Vec<Tri> {
    let p = |i: usize| -> V3 { std::array::from_fn(|k| if i >> k & 1 == 1 { hi[k] } else { lo[k] }) };
    [[0, 2, 3], [0, 3, 1], [4, 5, 7], [4, 7, 6], [0, 1, 5], [0, 5, 4], [2, 6, 7], [2, 7, 3], [0, 4, 6], [0, 6, 2], [1, 3, 7], [1, 7, 5]].iter().map(|t| t.map(p)).collect()
}
fn ball(at: V3, r: f32, n: usize) -> Vec<Tri> {
    let p = |i: usize, j: usize| -> V3 { let (a, b) = (i as f32 / n as f32 * std::f32::consts::PI, (j % (2 * n)) as f32 / n as f32 * std::f32::consts::PI); [at[0] + r * a.sin() * b.cos(), at[1] + r * a.sin() * b.sin(), at[2] + r * a.cos()] };
    (0..n).flat_map(|i| (0..2 * n).flat_map(move |j| [[(i, j), (i + 1, j), (i + 1, j + 1)], [(i, j), (i + 1, j + 1), (i, j + 1)]])).map(|t| t.map(|(i, j)| p(i, j))).collect()
}
fn x(c: V3) -> V3x { V3x { c } }

#[test]
fn whirls_and_balls() {
    let mut r = Any(3);
    let mut n = 0;
    for seed in [0, 1, 7, 0x5bd1_e995, u32::MAX] {
        let mut m = Mem::new();
        let s = Stir::new(seed);
        n += cells(&s.v, unsafe { &*stir_new(&mut *m, seed) }, "a box of whirls");
    }
    for i in 0..200_000 {
        let (p, seed) = (if i % 50 == 0 { r.v(-3e9, 3e9) } else { r.v(-9., 9.) }, r.next() as u32);
        assert_eq!(balls(p, seed).to_bits(), unsafe { plume_balls(x(p), seed) }.to_bits(), "{p:?}");
    }
    println!("{n} numbers and 200000 balls alike");
}

/// The air by itself: heat and speed strewn in, what swells, wind, a box that goes about, with and without things in the way.
#[test]
fn air_step_by_step() {
    let mut r = Any(11);
    let mut n = 0;
    for (round, size) in [[32, 32, 48], [16, 24, 40], [8, 8, 8], [5, 7, 9], [4, 4, 4], [1, 2, 3], [64, 32, 32], [18, 20, 12]].into_iter().enumerate() {
        for open in [true, false] { for what in 0..4 { for threads in [1, 8] {
            let mut m = Mem::new();
            let mut a = Flow::new(size, open);
            let c = unsafe { &mut *flow_new(&mut *m, size.as_ptr(), open, threads) };
            assert_eq!((a.n, a.levels.len()), (c.n, c.levels));
            let f = a.n.map(|n| n as f32);
            let tris: Vec<Tri> = match what { 0 => vec![], 1 => block([f[0] * 0.3, f[1] * 0.2, f[2] * 0.4], [f[0] * 0.8, f[1] * 0.6, f[2] * 0.55]), 2 => ball([f[0] * 0.5, f[1] * 0.4, f[2] * 0.6], f[0] * 0.23, 9), _ => { let mut t = block([-3., -3., f[2] * 0.7], [f[0] + 3., f[1] * 0.6, f[2] * 0.701]); t.extend((0..30).map(|_| { let p = r.v(0., f[2]); let mut q = || { let d = r.v(-3., 3.); [p[0] + d[0], p[1] + d[1], p[2] + d[2]] }; [q(), q(), q()] })); t } };
            let (mut w, mut cw) = (None, std::ptr::null());
            if what > 0 {
                w = Walls::new(a.n, open, tris.clone()).map(Arc::new);
                cw = unsafe { walls_new(&mut *m, a.n.as_ptr(), open, List::of(&tris), threads) };
                assert_eq!(w.is_none(), cw.is_null());
            }
            a.walls = w.clone();
            c.walls = cw;
            let drags: Vec<Drag> = match &w { Some(w) if round % 2 == 0 => { let was: Vec<Tri> = tris.iter().map(|t| t.map(|p| [p[0] - 1.1, p[1] + 0.4, p[2]])).collect(); let d = w.dragged(&was, &tris, 2.); let e = unsafe { walls_dragged(&mut *m, cw, List::of(&was), List::of(&tris), 2.) }; let e = e.get(); assert_eq!(d.len(), e.len()); d.iter().zip(e).for_each(|(d, e)| { assert_eq!(d.0, e.cell); bits(&[d.1[0], d.1[1], d.1[2], d.2], &[e.by[0], e.by[1], e.by[2], e.much], "what is dragged"); }); a.dragged = d; e.to_vec() } _ => vec![] };
            c.dragged = List::of(&drags);
            let drift = if round % 3 == 1 { [0.3, -0.2, 0.05] } else { [0.; 3] };
            (a.drift, c.drift) = (drift, drift);
            let swells = if what % 2 == 0 { vec![] } else { vec![Swell { at: [f[0] * 0.5, f[1] * 0.5, 3.], wide: 2.5, much: 0.6 }, Swell { at: [2., 2., f[2] * 0.5], wide: 1.2, much: 0.3 }] };
            a.swells = swells.iter().map(|s| (s.at, s.wide, s.much)).collect();
            c.swells = List::of(&swells);
            let start: Vec<Cell> = a.v.iter().map(|_| { let v = r.v(-1.5, 1.5); [v[0], v[1], v[2] + 0.3, r.f(-0.2, 1.)] }).collect();
            a.v.copy_from_slice(&start);
            unsafe { std::slice::from_raw_parts_mut(c.v.p, c.v.n) }.copy_from_slice(&start);
            let wind = if round % 2 == 1 { [0.1, 0., -0.02] } else { [0.; 3] };
            for step in 0..12 {
                a.step(&Push { rise: 0.08, curl: 0.05, cool: 0.02, drag: 0.01, wind });
                unsafe { flow_step(c, &CPush { rise: 0.08, curl: 0.05, cool: 0.02, drag: 0.01, wind }) };
                let name = format!("{size:?}, {what}, open {open}, {threads} threads, step {step}");
                n += bits(&a.levels[0].b, c.level[0].b.get(), &format!("pushed together: {name}"));
                n += bits(&a.levels[0].p, c.level[0].p.get(), &format!("pressure: {name}"));
                n += cells(&a.from, c.from.get(), &format!("came from: {name}"));
                n += cells(&a.v, c.v.get(), &format!("air: {name}"));
            }
            if what == 0 { a.parted(3); unsafe { flow_parted(c, 3) }; n += cells(&a.v, c.v.get(), "three rounds"); }
        } } }
    }
    println!("{n} numbers alike");
}

#[test]
fn what_stands_in_the_way() {
    let mut r = Any(5);
    let (mut n, mut asked) = (0, 0);
    for round in 0..60 {
        let size = [[24, 24, 32], [16, 16, 16], [10, 30, 22], [40, 20, 24]][round % 4];
        let f = size.map(|n| n as f32);
        let mut tris = Vec::new();
        for _ in 0..1 + r.next() % 4 {
            let at = [r.f(-2., f[0]), r.f(-2., f[1]), r.f(-2., f[2])];
            match r.next() % 4 {
                0 => { let d = r.v(0.01, 9.); tris.extend(block(at, [at[0] + d[0], at[1] + d[1], at[2] + d[2]])) }
                1 => tris.extend(ball(at, r.f(0.3, 8.), 8)),
                2 => { let d = r.v(1., 30.); tris.extend(block(at.map(f32::floor), [at[0].floor() + d[0].floor(), at[1].floor() + d[1].floor(), at[2].floor() + 0.5])) }
                _ => tris.extend((0..20).map(|_| [r.v(-5., 40.), r.v(-5., 40.), r.v(-5., 40.)])),
            }
        }
        if round % 7 == 3 { tris.push([[f32::NAN, 0., 0.], [1., 1., 1.], [2., 0., 0.]]) }
        if round == 50 { tris = block([900.; 3], [910.; 3]) }
        let open = round % 2 == 0;
        assert_eq!(Walls::any(size, &tris), unsafe { walls_any(size.as_ptr(), List::of(&tris)) });
        let Some(a) = Walls::new(size, open, tris.clone()) else { let mut m = Mem::new(); assert!(unsafe { walls_new(&mut *m, size.as_ptr(), open, List::of(&tris), 1) }.is_null()); continue };
        for threads in [1, 8] {
            let mut m = Mem::new();
            let p = unsafe { walls_new(&mut *m, size.as_ptr(), open, List::of(&tris), threads) };
            let c = unsafe { &*p };
            let name = format!("round {round}");
            assert_eq!(a.near, c.near.get(), "{name}");
            assert!(a.clear.iter().zip(c.clear.get()).all(|(a, b)| *a == (*b != 0)), "{name}");
            n += bits(&a.free, c.free.get(), &name);
            assert_eq!(a.gates.len(), c.gates);
            for (g, h) in a.gates.iter().zip(&c.gate) {
                assert_eq!(g.n, h.n);
                (0..6).for_each(|s| n += bits(&g.side[s], h.side[s].get(), &format!("{name}, side {s}")));
                n += bits(&g.over, h.over.get(), &name);
                assert!(g.air.iter().zip(h.air.get()).all(|(a, b)| *a == (*b != 0)) && g.plain.iter().zip(h.plain.get()).all(|(a, b)| *a == (*b != 0)), "{name}");
            }
            assert_eq!(a.bytes(), unsafe { walls_bytes(p) });
            if threads == 8 { continue }
            let v: Vec<Cell> = (0..size.iter().product()).map(|_| { let v = r.v(-1., 1.); [v[0], v[1], v[2], r.f(0., 1.)] }).collect();
            let top = F4::of(&[f[0] - 1.001, f[1] - 1.001, f[2] - 1.001, 0.]).to();
            let l = CLook { v: v.as_ptr(), n: size, sy: size[0], sz: size[0] * size[1], top: unsafe { std::mem::transmute::<Cell, std::arch::x86_64::__m128>(top) } };
            let _ = Look::new(&v, size);
            for _ in 0..4000 {
                let mut some = || [r.f(-2., f[0] + 2.), r.f(-2., f[1] + 2.), r.f(-2., f[2] + 2.)];
                let (p, q) = (some(), some());
                let d = r.f(0., 0.3);
                let q = if asked % 3 == 0 { q } else { std::array::from_fn(|k| p[k] + (q[k] - p[k]) * d) };
                bits(&a.look(&v, p), &unsafe { walls_look(c, &l, x(p)) }, &format!("{name}: the air at {p:?}"));
                bits(&a.until(p, q), &unsafe { walls_until(c, x(p), x(q)) }.c, &format!("{name}: until {p:?} {q:?}"));
                bits(&a.along(p, q), &unsafe { walls_along(c, x(p), x(q)) }.c, &format!("{name}: along {p:?} {q:?}"));
                bits(&a.out(p), &unsafe { walls_out(c, x(p)) }.c, &format!("{name}: out of {p:?}"));
                if asked % 40 == 0 { let mut o = x([0.; 3]); let is = unsafe { walls_free(c, x(p), 0.35, &mut o) }; assert_eq!(a.free(p, 0.35).map(|p| p.map(f32::to_bits)), is.then(|| o.c.map(f32::to_bits)), "{name}: free over {p:?}") }
                asked += 1;
            }
        }
    }
    println!("{n} numbers and {asked} questions of each kind alike");
}

fn cloud(a: &Cloud, c: &CCloud, what: &str) -> usize {
    assert_eq!((a.n, a.wide, a.lost), (c.n, c.wide, c.lost), "{what}");
    bits(&[a.lo[0], a.lo[1], a.lo[2], a.step], &[c.lo[0], c.lo[1], c.lo[2], c.step], &format!("{what}: its box"));
    bits(&a.thick, c.thick.get(), &format!("{what}: how thick")) + bits(&a.heat, c.heat.get(), &format!("{what}: how hot")) + bits(&a.blocks, c.blocks.get(), &format!("{what}: its blocks"))
}
struct Told<'a> { name: String, clouds: &'a [(Cloud, Vec<[i64; 3]>)], seen: usize, n: usize }
/// Where it goes to, as the sheets of an effect ask it.
fn sent(at: V3, went: V3, much: f32) -> Option<(usize, [i64; 3])> {
    let q = [(at[0] + 0.6) * 20., at[2] * 20.];
    (q.iter().all(|q| *q >= 0. && *q < 24.)).then(|| (q[1] as usize * 24 + q[0] as usize, [(went[0] * much * 65536.) as i64, (-went[2] * much * 65536.) as i64, (much * 256.) as i64]))
}
extern "C" fn sent_c(_: *mut c_void, at: V3x, went: V3x, much: f32, i: *mut usize, v: *mut i64) -> bool {
    let Some((j, w)) = sent(at.c, went.c, much) else { return false };
    unsafe { *i = j; (0..3).for_each(|k| *v.add(k) = w[k]) };
    true
}
extern "C" fn each(of: *mut c_void, i: usize, c: *const CCloud, moved: *const c_void) {
    let t = unsafe { &mut *of.cast::<Told>() };
    assert_eq!(i, t.seen);
    t.n += cloud(&t.clouds[i].0, unsafe { &*c }, &format!("{}, picture {i}", t.name));
    let mut m = Mem::new();
    assert_eq!(t.clouds[i].1, unsafe { plume_sums(&mut *m, moved, 24 * 24, sent_c, std::ptr::null_mut()) }.get(), "{}: how it moves", t.name);
    t.seen += 1;
}
#[derive(Clone)]
struct Stood { from: usize, tris: Vec<Tri>, was: Option<(f32, Vec<Tri>)>, drift: V3 }
extern "C" fn stood_tris(of: *mut c_void, _: *mut Mem) -> List<Tri> { List::of(&unsafe { &*of.cast::<Stood>() }.tris) }
extern "C" fn stood_was(of: *mut c_void, _: *mut Mem) -> List<Tri> { List::of(&unsafe { &*of.cast::<Stood>() }.was.as_ref().unwrap().1) }
fn blown(name: &str, p: &Plume, steps: &[usize], stood: &[Stood]) -> usize {
    let stands: Vec<Stand> = stood.iter().map(|s| Stand { from: s.from, key: [0; 32], tris: Box::new(|| s.tris.clone()), was: s.was.as_ref().map(|(n, w)| (*n, Box::new(|| w.clone()) as relay_art::fluid::plume::Tris)), drift: s.drift }).collect();
    let mut clouds = Vec::new();
    let from = std::time::Instant::now();
    p.blow(steps, &stands, |_, c, m| clouds.push((c, m.sums(24 * 24, sent))));
    let rust = from.elapsed().as_secs_f32();
    let c: Vec<CStand> = stood.iter().map(|s| CStand { from: s.from, key: [0; 32], of: (s as *const Stood).cast_mut().cast(), tris: stood_tris, was: s.was.as_ref().map(|_| stood_was as Tris), steps: s.was.as_ref().map_or(0., |w| w.0), drift: s.drift }).collect();
    let mut n = 0;
    for threads in [1, 8] {
        let mut t = Told { name: format!("{name} on {threads}"), clouds: &clouds, seen: 0, n: 0 };
        let from = std::time::Instant::now();
        unsafe { plume_blow(&CPlume::of(p), List::of(steps), List::of(&c), threads, each, (&mut t as *mut Told).cast()) };
        assert_eq!(t.seen, steps.len());
        println!("{name}: {} numbers, C on {threads} in {:.2} s, Rust in {rust:.2} s", t.n, from.elapsed().as_secs_f32());
        n += t.n;
    }
    n
}

#[test]
fn kinds_and_their_boxes() {
    let mut all: Vec<&str> = KINDS.to_vec();
    all.extend(["blast", "", "smok", "smokes"]);
    let near = [block([-3., -3., 0.3], [3., 3., 0.302]), block([0.05, -3., 0.3], [3., 3., 0.4]), ball([0., 0., 0.5], 0.4, 12), block([-0.7, -0.7, 0.1], [0.7, 0.7, 0.2]), vec![]];
    for k in all {
        let mut c = std::mem::MaybeUninit::<CPlume>::zeroed();
        let is = unsafe { plume_named(Text { p: k.as_ptr().cast(), n: k.len() }, c.as_mut_ptr()) };
        let p = Plume::named(k);
        assert_eq!(is, p.is_some(), "{k}");
        let Some(p) = p else { continue };
        let c = unsafe { c.assume_init() };
        assert_eq!(c.back(), p, "{k}");
        for q in [p.clone(), p.wider(2), Plume { wind: [0.03, -0.1, 1e-9], shutter: 0.35, seed: 77, ..p.clone() }] {
            let (mut m, c) = (Mem::new(), CPlume::of(&q));
            let t = unsafe { plume_told(&mut *m, &c) };
            assert_eq!(serde_json::to_string(&q).unwrap().as_bytes(), unsafe { std::slice::from_raw_parts(t.p.cast::<u8>(), t.n) });
            let mut room = [[0f32; 3]; 2];
            unsafe { plume_room(&c, room.as_mut_ptr()) };
            assert_eq!(room, q.room());
            for t in &near {
                let (a, mut b) = (q.roofs(t), [0f32; WIDTHS]);
                unsafe { plume_roofs(&c, List::of(t), 8, b.as_mut_ptr()) };
                bits(&a, &b, k);
                assert_eq!(q.clone().under(&a), unsafe { plume_under(&c, b.as_ptr()) }.back());
            }
        }
    }
}

/// Every kind made small, at many of its steps; blown aside, with the lens open, other seeds.
#[test]
fn every_kind() {
    let only = std::env::var("KIND").ok();
    let mut n = 0;
    for k in KINDS.iter().copied().chain(["blast"]).filter(|k| only.as_ref().is_none_or(|o| o == k)) {
        let p = Plume::named(k).unwrap();
        let small = Plume { n: p.n.map(|n| n / 16 * 8 + 8), fine: 2, points: 60_000, from: (p.from * 0.55).max(0.8), ..p.clone() };
        let steps: Vec<usize> = (0..170).filter(|s| s % 9 == 0 || *s < 4 || *s == 169).collect();
        n += blown(k, &small, &steps, &[]);
        n += blown(&format!("{k} in wind"), &Plume { wind: [0.2, -0.05, 0.], shutter: 1.5, seed: 9, fine: 1, ..small.clone() }, &[0, 1, 30, 31, 90], &[]);
        n += blown(&format!("{k}, wide"), &Plume { stray: 0.3, fine: 3, open: !p.open, ground: if p.bursts > 0 { 4. } else { 0. }, ..small }, &[2, 40, 66], &[]);
    }
    println!("{n} numbers alike");
}

#[test]
fn smoke_among_things() {
    let mut n = 0;
    let there = |from: usize, tris: Vec<Tri>| Stood { from, tris, was: None, drift: [0.; 3] };
    for k in ["smoke", "fire", "explosion", "magic", "dust"] {
        let p = Plume::named(k).unwrap();
        let p = Plume { n: [32, 32, 48], fine: 2, points: 40_000, from: (p.from * 0.5).max(0.8), ..p };
        let steps = [0, 5, 30, 61, 64, 90, 121];
        let bar = block([-0.4, -0.06, 0.3], [0.4, 0.06, 0.42]);
        let at = |s: usize| block([-0.30 + 0.018 * (s as f32 - 60.), -0.12, 0.25], [-0.26 + 0.018 * (s as f32 - 60.), 0.12, 0.45]);
        n += blown(&format!("{k} under a ceiling"), &p, &steps, &[there(0, block([-3., -3., 0.4], [3., 3., 0.402]))]);
        n += blown(&format!("{k} and a bar put there late"), &p, &steps, &[there(60, bar.clone()), there(100, vec![])]);
        n += blown(&format!("{k} and a paddle"), &p, &steps, &(60..90).step_by(2).map(|s| Stood { from: s, tris: at(s), was: Some((2., at(s - 2))), drift: [0.; 3] }).collect::<Vec<_>>());
        n += blown(&format!("{k} from within"), &p, &[0, 40], &[there(0, block([-0.2, -0.2, -0.5], [0.2, 0.2, 3.]))]);
        n += blown(&format!("{k} from all within"), &p, &[0, 40], &[there(0, block([-20.; 3], [20.; 3]))]);
        n += blown(&format!("{k} out of a ball that goes"), &Plume { shutter: 2., ..p.clone() }, &steps, &[Stood { from: 3, tris: ball([0., 0., -0.02], 0.1, 10), was: Some((1., ball([-0.01, 0., -0.02], 0.1, 10))), drift: [0.004, 0.001, 0.] }]);
    }
    println!("{n} numbers alike");
}

#[test]
fn as_large_as_they_are() {
    if std::env::var("FULL").is_err() { return }
    for (k, steps) in [("explosion", vec![40, 64]), ("smoke", vec![200])] { blown(k, &Plume::named(k).unwrap(), &steps, &[]); }
}

#[test]
fn clouds_made_soft() {
    let mut r = Any(8);
    let mut n = 0;
    for round in 0..120 {
        let size: [usize; 3] = if round == 0 { [2; 3] } else { std::array::from_fn(|_| 1 + (r.next() % 30) as usize) };
        let all = size.iter().product();
        let empty = round % 3 == 0;
        let thick: Vec<f32> = (0..all).map(|i| { let (x, y) = (i % size[0], i / size[0] % size[1]); if empty && (x < 3 || y < 3 || x + 3 >= size[0] || y + 3 >= size[1]) { 0. } else { r.f(0., 2.) } }).collect();
        let a = Cloud { n: size, lo: [r.f(-1., 0.), r.f(-1., 0.), r.f(-0.4, 0.1)], step: r.f(0.01, 0.1), heat: if round % 2 == 0 { (0..all).map(|_| r.f(0., 1.)).collect() } else { vec![] }, thick, ..Default::default() }.blocked();
        let c = CCloud { n: a.n, lo: a.lo, step: a.step, thick: List::of(&a.thick), heat: List::of(&a.heat), blocks: List::of(&a.blocks), wide: a.wide, lost: a.lost };
        for _ in 0..500 {
            let p = std::array::from_fn(|k| r.f(-1., size[k] as f32 + 1.));
            assert_eq!((a.at(p).to_bits(), a.hot(p).to_bits()), unsafe { (cloud_at(&c, x(p)).to_bits(), cloud_hot(&c, x(p)).to_bits()) }, "{p:?}");
        }
        let a = Arc::new(a);
        for comes in [0., 0.2, 1.] {
            let mut m = Mem::new();
            let mut out = c;
            let b = a.clone().softened(comes);
            assert_eq!(!Arc::ptr_eq(&a, &b), unsafe { cloud_softened(&mut *m, &c, comes, &mut out) }, "round {round}");
            n += cloud(&b, &out, &format!("round {round}"));
        }
    }
    println!("{n} numbers alike");
}

struct Films<'a> { rust: &'a [Vec<Seen>], seen: usize, n: usize, name: String }
extern "C" fn film(of: *mut c_void, i: usize, c: List<[f32; 6]>) {
    let t = unsafe { &mut *of.cast::<Films>() };
    let a: Vec<[f32; 6]> = t.rust[i].iter().map(|s| [s.c[0], s.c[1], s.c[2], s.c[3], s.way[0], s.way[1]]).collect();
    t.n += bits(a.as_flattened(), c.get().as_flattened(), &format!("{}, picture {i}", t.name));
    t.seen += 1;
}
#[test]
fn fire_that_burns() {
    let mut n = 0;
    let usual = Burn { base: 0.2, slim: 0.07, side: 0.45, high: 1.2, low: 0.15, churn: 1., cells: 40., burns: 22., seed: 3 };
    for (i, (b, size)) in [(usual.clone(), [96, 128]), (Burn { base: 0.06, slim: 0.06, side: 0.3, churn: 1.6, seed: 8, ..usual.clone() }, [40, 90]), (Burn { cells: 56., churn: 0.4, burns: 9., slim: 0.1, ..usual }, [64, 64])].into_iter().enumerate() {
        let steps = [0, 1, 7, 20, 21, 45, 80];
        let (lo, wide) = ([-0.5, -0.12], [1., 1.3]);
        let mut rust = Vec::new();
        let from = std::time::Instant::now();
        b.looks(&steps, lo, wide, size, |_, s| rust.push(s));
        let took = from.elapsed().as_secs_f32();
        assert!(rust[6].iter().any(|s| s.c[3] > 0.5), "it burns");
        let c = CBurn { base: b.base, slim: b.slim, side: b.side, high: b.high, low: b.low, churn: b.churn, cells: b.cells, burns: b.burns, seed: b.seed };
        for threads in [1, 8] {
            let mut t = Films { rust: &rust, seen: 0, n: 0, name: format!("fire {i} on {threads}") };
            let from = std::time::Instant::now();
            unsafe { burn_looks(&c, List::of(&steps), lo.as_ptr(), wide.as_ptr(), size.as_ptr(), threads, film, (&mut t as *mut Films).cast()) };
            assert_eq!(t.seen, steps.len());
            println!("fire {i}: C on {threads} in {:.2} s, Rust in {took:.2} s", from.elapsed().as_secs_f32());
            n += t.n;
        }
    }
    println!("{n} numbers alike");
}

#[repr(C)] struct Shelf { dir: *const c_char, worth: f64, cap: u64, since: std::sync::atomic::AtomicU64 }
#[repr(C)] struct CKeeps { of: *mut c_void, fns: [usize; 5] }
extern "C" {
    fn effect_keep_open(k: *mut c_void, shelf: *mut Shelf, most: usize);
    fn effect_keep_close(k: *mut c_void);
    fn effect_keep(k: *mut c_void) -> CKeeps;
    fn plume_at(m: *mut Mem, p: *const CPlume, steps: List<usize>, stands: List<CStand>, threads: u32, keep: *const CKeeps) -> List<CCloud>;
}
/// Smoke made once and kept: as `Plume::at` gives it, made anew, out of memory, off the disk, and where little has room.
#[test]
fn smoke_is_kept() {
    let dir = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("target/against/room-keep");
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();
    let path = std::ffi::CString::new(dir.to_str().unwrap()).unwrap();
    let mut n = 0;
    let stood = Stood { from: 3, tris: block([-0.1, -0.4, 0.2], [0.3, 0.4, 0.25]), was: None, drift: [0.; 3] };
    for (kind, solid) in [("incense", false), ("fire", true), ("explosion", false)] {
        let p = Plume::named(kind).unwrap();
        let stands = || -> Vec<Stand> { if solid { vec![Stand { from: 3, key: [7; 32], tris: Box::new(|| stood.tris.clone()), was: None, drift: [0.; 3] }] } else { vec![] } };
        let cs: Vec<CStand> = if solid { vec![CStand { from: 3, key: [7; 32], of: (&stood as *const Stood).cast_mut().cast(), tris: stood_tris, was: None, steps: 0., drift: [0.; 3] }] } else { vec![] };
        for steps in [vec![25usize], vec![10, 25, 31]] {
            let r = p.at(&steps, &stands());
            // Twice from each: made, then found; a new keep on the same folder finds one moment on the disk.
            for (round, most) in [(0, 400usize << 20), (1, 400 << 20), (2, 1 << 20), (3, 1)] {
                let mut shelf = Shelf { dir: path.as_ptr(), worth: 0., cap: 1 << 32, since: Default::default() };
                let mut k = vec![0u64; 1 << 16];
                let k = k.as_mut_ptr().cast();
                unsafe { effect_keep_open(k, if round == 3 { std::ptr::null_mut() } else { &mut shelf }, most) };
                let keep = unsafe { effect_keep(k) };
                for turn in 0..2 {
                    let mut m = Mem::new();
                    let from = std::time::Instant::now();
                    let c = unsafe { plume_at(&mut *m, &CPlume::of(&p), List::of(&steps), List::of(&cs), 4, &keep) };
                    let took = from.elapsed().as_secs_f32();
                    assert_eq!(r.len(), c.n);
                    for (i, (a, b)) in r.iter().zip(c.get()).enumerate() { n += cloud(a, b, &format!("{kind} {steps:?} round {round} turn {turn}, {i}")) }
                    if round < 2 { println!("{kind} {steps:?}, round {round} turn {turn}: {took:.3} s") }
                }
                unsafe { effect_keep_close(k) };
            }
        }
    }
    println!("{n} numbers of kept smoke alike, {} files", std::fs::read_dir(dir.join("smoke")).unwrap().count());
    let _ = std::fs::remove_dir_all(&dir);
}
