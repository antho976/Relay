//! A sculpting as the C is told it, and the fields it asks the Rust for.
use super::both::{said, List, Mem, Why};
use relay_art::recipe::{Sculpt, Step};
use relay_art::sculpt::net::Net;
use relay_art::tex::field::Field;
use relay_mesh::math::V3;
use std::ffi::{c_char, c_void, CString};

#[repr(C)] #[derive(Clone, Copy)]
struct Maybe { has: bool, x: f64 }      // c: Maybe
#[repr(C)] #[derive(Clone, Copy)]
struct CMark { name: *const c_char, by: *const Field }      // c: StepMark
#[repr(C)] #[derive(Clone, Copy)]
struct CStep {
    is: u32, seed: u32, by: *const Field, marks: List<CMark>, name: *const c_char,
    r: Maybe, size: Maybe, deep: Maybe, wide: Maybe, rough: Maybe,
    uneven: f64, share: f64, length: f64, pool: f64, age: f64, scale: f64,
    has_n: bool, has_grain: bool, n: u32, grain: u32, at: [f64; 3], way: [f64; 3], what: u32,
}      // c: Step
#[repr(C)]
struct CSculpt { fine: Maybe, share: u32, steps: List<CStep> }      // c: Sculpt
#[repr(C)] #[derive(Clone, Copy)]
pub struct CNetMark { pub name: *const c_char, pub v: List<f32> }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CNet { pub p: List<V3>, pub tris: List<[u32; 3]>, pub marks: List<CNetMark> }
#[repr(C)]
struct CNeeds { of: *const c_void, numbers: extern "C" fn(*const c_void, *mut Mem, *const CNet, List<V3>, *const *const Field, usize, f32, u32, *mut List<f32>) -> Why }      // c: SculptNeeds
unsafe impl Sync for CNeeds {}

fn keep<T>(x: T) -> &'static T { Box::leak(Box::new(x)) }
fn text(s: &str) -> *const c_char { keep(CString::new(s).unwrap()).as_ptr() }

pub fn told(s: &Sculpt) -> *const c_void {
    let m = |x: &Option<f64>| Maybe { has: x.is_some(), x: x.unwrap_or(0.) };
    let steps: Vec<CStep> = s.steps.iter().map(|x| {
        let mut c: CStep = unsafe { std::mem::zeroed() };
        let grain = |c: &mut CStep, g: &Option<u8>| (c.has_grain, c.grain) = (g.is_some(), g.unwrap_or(0) as u32);
        let n = |c: &mut CStep, n: &Option<u32>| (c.has_n, c.n) = (n.is_some(), n.unwrap_or(0));
        match keep(x.clone()) {
            Step::Push { by, marks } => { (c.is, c.by) = (0, by); c.marks = List::of(keep(marks.iter().map(|m| CMark { name: text(&m.0), by: &m.1 }).collect::<Vec<_>>())) }
            Step::Mark { name, by } => (c.is, c.name, c.by) = (1, text(name), by),
            Step::Worn { r, uneven, seed } => (c.is, c.r, c.uneven, c.seed) = (2, m(r), *uneven, *seed),
            Step::Chips { n: k, size, seed } => { (c.is, c.size, c.seed) = (3, m(size), *seed); n(&mut c, k) }
            Step::Snap { at, way, rough, grain: g, seed } => { (c.is, c.at, c.way, c.rough, c.seed) = (4, *at, *way, m(rough), *seed); grain(&mut c, g) }
            Step::Drips { n: k, r, long, pool, seed } => { (c.is, c.r, c.length, c.pool, c.seed) = (5, m(r), *long, *pool, *seed); n(&mut c, k) }
            Step::Tooled { deep, wide, seed } => (c.is, c.deep, c.wide, c.seed) = (6, m(deep), m(wide), *seed),
            Step::Pits { size, deep, share, seed } => (c.is, c.size, c.deep, c.share, c.seed) = (7, m(size), m(deep), *share, *seed),
            Step::Cracks { size, deep, share, grain: g, seed } => { (c.is, c.size, c.deep, c.share, c.seed) = (8, m(size), m(deep), *share, *seed); grain(&mut c, g) }
            Step::Dents { size, deep, share, seed } => (c.is, c.size, c.deep, c.share, c.seed) = (9, m(size), m(deep), *share, *seed),
            Step::Weather { what, age, scale, grain: g, seed } => { (c.is, c.age, c.scale, c.seed) = (10, *age, *scale, *seed); c.what = match what.as_str() { "wood" => 1, "metal" => 2, "clay" => 3, _ => 0 }; grain(&mut c, g) }
        }
        c
    }).collect();
    (keep(CSculpt { fine: m(&s.fine), share: s.share, steps: List::of(keep(steps)) }) as *const CSculpt).cast()
}

pub fn net(n: &CNet) -> Net {
    Net { p: n.p.get().to_vec(), tris: n.tris.get().to_vec(), marks: n.marks.get().iter().map(|m| (said(m.name).unwrap(), m.v.get().to_vec())).collect() }
}
extern "C" fn numbers(_: *const c_void, mem: *mut Mem, n: *const CNet, normals: List<V3>, fields: *const *const Field, many: usize, cell: f32, _: u32, out: *mut List<f32>) -> Why {
    extern "C" { fn mem_grow(m: *mut Mem, old: *mut c_void, cap: *mut usize, want: usize, size: usize) -> *mut c_void; }
    let f: Vec<&Field> = (0..many).map(|k| unsafe { &**fields.add(k) }).collect();
    let got = relay_art::sculpt::numbers(&net(unsafe { &*n }), normals.get(), &f, cell);
    for (k, v) in got.iter().enumerate() {
        let mut cap = 0;
        unsafe {
            let p = mem_grow(mem, std::ptr::null_mut(), &mut cap, v.len().max(1), 4).cast::<f32>();
            std::ptr::copy_nonoverlapping(v.as_ptr(), p, v.len());
            *out.add(k) = List { p, n: v.len(), cap };
        }
    }
    std::ptr::null()
}
pub fn needs() -> *const c_void {
    static NEEDS: CNeeds = CNeeds { of: std::ptr::null(), numbers };
    (&raw const NEEDS).cast()
}
pub fn share(s: *const c_void) -> u32 { unsafe { (*s.cast::<CSculpt>()).share } }

#[repr(C)]
struct CGrid { n: [usize; 3], lo: V3, cell: f32, d: List<f32>, marks: List<CNetMark> }
extern "C" {
    fn grid_filled(n: *const usize, lo: V3, cell: f32, d: List<f32>) -> CGrid;
    fn grid_value(g: *const CGrid, p: V3) -> f32;
    fn grid_net(mem: *mut Mem, g: *mut CGrid, whole: bool, threads: u32) -> CNet;
    fn grid_laid(mem: *mut Mem, n: *const CNet, cell: f32, lo: V3, many: *const usize, band: f32, threads: u32, out: *mut CGrid) -> Why;
    fn net_eased(mem: *mut Mem, n: *mut CNet, times: usize, threads: u32);
    fn net_drop_hollows(mem: *mut Mem, n: *mut CNet, share: f32);
    fn net_split(mem: *mut Mem, n: *mut CNet, edge: f32, threads: u32);
    fn net_area(n: *const CNet, threads: u32) -> f32;
    fn net_volume(n: *const CNet, threads: u32) -> f32;
    fn net_pieces(n: *const CNet) -> usize;
}
fn same(what: &str, x: &Net, y: &CNet) -> Result<(), String> {
    let y = net(y);
    let b = |p: &[V3]| p.iter().flatten().map(|x| x.to_bits()).collect::<Vec<_>>();
    if x.tris != y.tris || b(&x.p) != b(&y.p) || x.marks != y.marks { return Err(format!("{what}: {} points, {} triangles and {}, {}", x.p.len(), x.tris.len(), y.p.len(), y.tris.len())) }
    Ok(())
}
/// Balls run together, as numbers on a grid; its skin, and what is done to that.
pub fn grids(g: &mut super::both::Rng, threads: u32) -> Result<usize, String> {
    use relay_art::sculpt::grid::{melt, Grid};
    let n = [4 + g.next() as usize % 40, 4 + g.next() as usize % 40, 4 + g.next() as usize % 40];
    let cell = 0.01 + 0.02 * g.f();
    let lo = g.v(1.);
    let balls: Vec<([f32; 3], f32)> = (0..1 + g.next() % 9).map(|_| ([g.f() * n[0] as f32 * cell + lo[0], g.f() * n[1] as f32 * cell + lo[1], g.f() * n[2] as f32 * cell + lo[2]], cell * (1. + 9. * g.f()))).collect();
    let rough = [0., 0.02, 3.][g.next() as usize % 3] * cell;
    let hollow = g.next() % 3 == 0;
    let even = g.next() % 3 == 0;             // many places alike
    let mut d = Vec::new();
    for k in 0..n[2] { for j in 0..n[1] { for i in 0..n[0] {
        let p = [lo[0] + i as f32 * cell, lo[1] + j as f32 * cell, lo[2] + k as f32 * cell];
        let v = balls.iter().fold(1f32, |v, (c, r)| melt(v, relay_mesh::math::len(relay_mesh::math::sub(p, *c)) - r, cell * 2.));
        let v = if hollow { v.max(-v - cell * 2.5) } else { v };
        let edge = i == 0 || j == 0 || k == 0 || i + 1 == n[0] || j + 1 == n[1] || k + 1 == n[2];
        let v = if edge { v.abs() } else { v + rough * (g.f() - 0.5) };
        d.push(if even { (v / cell).round() * cell } else { v });
    } } }
    let mut x = Grid::filled(n, lo, cell, d.clone());
    let mut mem = Mem::new();
    let mem: *mut Mem = &mut *mem;
    let mut y = unsafe { grid_filled(n.as_ptr(), lo, cell, List::of(&d)) };
    for _ in 0..9 { let p = g.v(2.); let (a, b) = (x.value(p), unsafe { grid_value(&y, p) }); if a.to_bits() != b.to_bits() { return Err(format!("value: {a} and {b}")) } }
    let whole = g.next() % 2 == 0;
    let (mut a, mut b) = (x.net(whole), unsafe { grid_net(mem, &mut y, whole, threads) });
    same("net", &a, &b)?;
    let all = a.p.len() * 3 + a.tris.len() * 3;
    unsafe {
        if a.pieces() != net_pieces(&b) { return Err("pieces: they differ".into()) }
        for (x, y) in [(a.area(), net_area(&b, threads)), (a.volume(), net_volume(&b, threads))] { if (x - y).abs() > x.abs() * 1e-5 { return Err(format!("sum: {x} and {y}")) } }
        let by = [0.02, 0.2, 0.9][g.next() as usize % 3];
        a.drop_hollows(by); net_drop_hollows(mem, &mut b, by); same("hollows", &a, &b)?;
        a.eased(3); net_eased(mem, &mut b, 3, threads); same("eased", &a, &b)?;
        a.split(cell * 0.9); net_split(mem, &mut b, cell * 0.9, threads); same("split", &a, &b)?;
        if a.closed().is_ok() && !a.tris.is_empty() {
            let mut c: CGrid = std::mem::zeroed();
            let (n, at) = ([n[0] + 5, n[1] + 5, n[2] + 5], [lo[0] - cell * 2.1, lo[1] - cell * 2.2, lo[2] - cell * 2.3]);
            match (Grid::laid(&a, cell, at, n, cell * 4.), said(grid_laid(mem, &b, cell, at, n.as_ptr(), cell * 4., threads, &mut c))) {
                (Ok(x), None) => if x.d.iter().zip(c.d.get()).any(|(a, b)| a.to_bits() != b.to_bits()) || x.d.len() != c.d.n { return Err("laid: they differ".into()) },
                (Err(x), Some(y)) if x == y => {}
                (x, y) => return Err(format!("laid: {:?} and {y:?}", x.err())),
            }
        }
    }
    Ok(all)
}
