//! Sheet metal and helmets: patches of balls, cylinders and waves with holes, rolls, ropes and rivets, and every plate of every helmet,
//! each with the make a game gets of it.
use super::solids::mesh::c::{CMesh, List, Mem};
use super::solids::mesh::{give, same, take};
use super::words;
use rayon::prelude::*;
use relay_art::forge::{helm, light, sheet};
use relay_mesh::math::{add, V3};
use relay_mesh::Mesh;
use std::ffi::{c_char, c_void, CString};

#[repr(C)] #[derive(Clone, Copy)] struct Place { at: V3, t: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Form { at: extern "C" fn(*const c_void, f32, f32) -> Place, of: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] struct Rivet { at: [f32; 2], r: f32, head: u32 }
#[repr(C)]
struct CSheet { surface: Form, across: List<f32>, down: List<f32>, holes: List<List<[f32; 2]>>, on_ball: bool, two: bool, ball: V3, ball_pole: V3, turn: bool, pole: bool, ends: [bool; 2], lap: f32, thick: f32, roll: f32, inner: f32, roped: f32, number: f32, mat: u32, trim: u32, edge: u32, rivets: List<Rivet>, plain: bool, shown: bool, ways: List<V3> }
#[repr(C)] struct Made { mesh: CMesh, outer: List<[V3; 3]> }
#[repr(C)] struct Ask { kind: *const c_char, plate: *const c_char, open: f32, thick: f32, roll: f32, roped: f32, border: f32, step: f32, rivets: u32, head: u32, fine: f32, mat: u32, trim: u32, few: bool }
#[repr(C)] #[derive(Clone, Copy, Debug)] struct Skull { at: V3, up: f32, down: f32, fore: f32, back: f32, side: f32 }
#[repr(C)] struct HelmMade { mesh: CMesh, light: CMesh, has_light: bool, outer: List<[V3; 3]>, rim: List<V3>, ends: [V3; 2], low: V3 }
#[repr(C)] struct On { part: u32, mesh: *const CMesh }
#[repr(C)] #[derive(Clone)] struct Gone { whole: List<u8>, light: List<u8> }
extern "C" {
    fn mesh_copy(m: *mut Mem, of: *const CMesh) -> CMesh;
    fn smith_work(m: *mut Mem, s: *const CSheet, strip: *mut f32, rim: *mut List<V3>, threads: u32, out: *mut Made) -> *const c_char;
    fn smith_steps(m: *mut Mem, long: f32, fine: f32, marks: List<f32>) -> List<f32>;
    fn smith_slot(m: *mut Mem, a: [f32; 2], b: [f32; 2], x: f32, y: f32, n: usize) -> List<[f32; 2]>;
    fn spare_of(m: *mut Mem, s: *const CSheet, surface: Form, off: f32, threads: u32) -> CSheet;
    fn spare_sheet(m: *mut Mem, of: *const CMesh, off: f32, thick: f32, next: *const CMesh, threads: u32) -> CMesh;
    fn spare_fewer(m: *mut Mem, of: *const CMesh, off: f32) -> CMesh;
    fn spare_lain(m: *mut Mem, lies: *mut CMesh, on: *const On, n: usize, threads: u32);
    fn spare_laid(m: *mut Mem, whole: *const *const CMesh, light: *const *const CMesh, may: *const bool, shown: *const bool, n: usize, threads: u32) -> List<Gone>;
    fn helm_skull(m: *mut Mem, pts: List<V3>, neck: V3, out: *mut Skull) -> *const c_char;
    fn helm_make(m: *mut Mem, a: *const Ask, h: *const Skull, threads: u32, out: *mut HelmMade) -> *const c_char;
}
type Surface<'a> = &'a (dyn Fn(f32, f32) -> (V3, f32) + Sync);
extern "C" fn asked(of: *const c_void, s: f32, v: f32) -> Place { let f = unsafe { &*of.cast::<Surface>() }; let (at, t) = f(s, v); Place { at, t } }
fn form(f: &Surface) -> Form { Form { at: asked, of: (f as *const Surface).cast() } }
fn list<T>(l: &[T]) -> List<T> { List { p: l.as_ptr().cast_mut(), n: l.len(), cap: l.len() } }
fn bits(l: &[V3]) -> Vec<[u32; 3]> { l.iter().map(|p| p.map(f32::to_bits)).collect() }

pub struct Lot(pub u64);
impl Lot {
    pub fn next(&mut self) -> u64 { self.0 = self.0.wrapping_add(0x9e37_79b9_7f4a_7c15); let mut z = self.0; z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9); z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb); z ^ (z >> 31) }
    pub fn f(&mut self, a: f32, b: f32) -> f32 { a + (b - a) * ((self.next() >> 40) as f32 / (1u32 << 24) as f32) }
    pub fn one(&mut self, n: u64) -> bool { self.next() % n == 0 }
}
fn many(usual: u64) -> u64 { std::env::var("MANY").ok().and_then(|n| n.parse().ok()).unwrap_or(usual) }

/// One sheet and its light make, the C beside the Rust; how many points were the same.
fn patch(seed: u64) -> Result<usize, String> {
    let mut r = Lot(seed);
    let (kind, wide, high) = (r.next() % 4, r.f(0.5, 5.5), r.f(0.4, 2.0));
    let (big, wave, turn) = (r.f(0.03, 0.2), r.f(0., 0.12), r.one(2));
    let pole = kind == 1 && r.one(2);
    let at = [r.f(-1., 1.), r.f(-1., 1.), r.f(0., 2.)];
    let (o, up) = (at, [0f32, 0., 1.]);
    let raw = |s: f32, v: f32, wave: f32| -> (V3, f32) {
        let a = s * wide / 2. * if turn { -1. } else { 1. };
        match kind {
            // A cylinder that narrows; a ball from its top down; a saddle; a sheet nearly flat.
            0 => { let k = big * (1. - 0.3 * v) + wave * 0.1 * (v * 9. + a * 2.).sin(); (add(o, [a.sin() * k, -a.cos() * k, -v * high * big]), -v * high * big) }
            1 => { let e = if pole { v * high } else { 0.2 + v * high }; let k = big * (1. + wave * (a * 3.).sin() * v); (add(o, [a.sin() * e.sin() * k, -a.cos() * e.sin() * k, e.cos() * k]), e * big) }
            2 => (add(o, [s * big, wave * s * s * big * 9. - v * v * big * 0.3, -v * high * big]), -v * high * big * (1. + s.abs() * 0.2)),
            _ => (add(o, [s * big * if turn { -1. } else { 1. }, wave * 0.2 * (v * 7.).sin() * big, -v * high * big]), v * high * big),
        }
    };
    let surface = |s: f32, v: f32| { let (p, t) = raw(s, v, wave); (add(p, [0., -0.0004 * (1. - (v * 14.).min(1.)), 0.]), t) };
    let bare = |s: f32, v: f32| raw(s, v, wave * 0.9);
    let (across, down) = (big * wide.min(3.) / 2., big * high);
    let fine = r.f(0.004, 0.02);
    let marks: Vec<f32> = (0..r.next() % 5).map(|_| r.f(-0.01, across * 1.1)).collect();
    let to = sheet::steps(across, fine, &marks);
    {
        let mut m = Mem::new();
        if unsafe { smith_steps(&mut *m, across, fine, list(&marks)) }.get().iter().map(|x| x.to_bits()).collect::<Vec<_>>() != to.iter().map(|x| x.to_bits()).collect::<Vec<_>>() { return Err("steps".into()) }
    }
    let s: Vec<f32> = to.iter().rev().map(|x| -x).chain(to.iter().skip(1).copied()).collect();
    let v = sheet::steps(down, fine, &marks);
    let mut holes = Vec::new();
    for _ in 0..if r.one(2) { r.next() % 6 } else { 0 } {
        let at = [r.f(-0.85, 0.85), r.f(0.15, 0.85)];
        let (a, b) = (r.f(0.02, 0.10), r.f(0.02, 0.08));
        holes.push(if r.one(2) { sheet::round(at, a, b, 6 + r.next() as usize % 14) } else {
            let to = [at[0] + r.f(-0.1, 0.1), at[1] + r.f(-0.08, 0.08)];
            let l = sheet::slot(at, to, a * 0.5, b * 0.5, 7);
            let mut m = Mem::new();
            if unsafe { smith_slot(&mut *m, at, to, a * 0.5, b * 0.5, 7) }.get().iter().map(|x| x.map(f32::to_bits)).collect::<Vec<_>>() != l.iter().map(|x| x.map(f32::to_bits)).collect::<Vec<_>>() { return Err("a slot".into()) }
            l
        });
    }
    let thick = r.f(0.0008, 0.003);
    let roll = if r.one(4) { 0. } else { r.f(0.0008, 0.005) };
    let few = r.one(2);
    let rust = sheet::Sheet {
        surface: &surface, across: s, down: v, holes, ball: (kind == 1 || r.one(6)).then_some((o, up)), two: wide > 200f32.to_radians(), turn: r.one(2), pole, ends: [r.one(2), r.one(2)], lap: if r.one(2) { r.f(0., 0.15) } else { 0. },
        thick, roll, inner: if r.one(2) { roll * 0.5 } else { roll }, roped: if r.one(3) { r.f(0.1, 0.5) } else { 0. }, number: 1. + (r.next() % 5) as f32, mat: 0, trim: 1, edge: 1 + (r.next() % 2) as u32,
        rivets: (0..r.next() % 5).map(|_| ([r.f(-0.95, 0.95), r.f(0.05, 0.95)], r.f(0.001, 0.006), [sheet::Head::Dome, sheet::Head::Rose, sheet::Head::Flat][r.next() as usize % 3])).collect(),
        plain: false, shown: !few, ways: Vec::new(),
    };
    let (whole, plain): (Surface, Surface) = (&surface, &bare);
    let mut m = Mem::new();
    let (hs, rs) = (rust.holes.iter().map(|h| list(h)).collect::<Vec<_>>(), rust.rivets.iter().map(|(at, r, h)| Rivet { at: *at, r: *r, head: match h { sheet::Head::Dome => 0, sheet::Head::Rose => 1, sheet::Head::Flat => 2 } }).collect::<Vec<_>>());
    let (ball, ball_pole) = rust.ball.unwrap_or_default();
    let c = CSheet { surface: form(&whole), across: list(&rust.across), down: list(&rust.down), holes: list(&hs), on_ball: rust.ball.is_some(), two: rust.two, ball, ball_pole, turn: rust.turn, pole, ends: rust.ends, lap: rust.lap, thick, roll, inner: rust.inner, roped: rust.roped, number: rust.number, mat: rust.mat, trim: rust.trim, edge: rust.edge, rivets: list(&rs), plain: false, shown: rust.shown, ways: list(&[]) };
    let threads = [1, 8][seed as usize % 2];
    let mut n = 0;
    let off = light::off(across * 2., down).min(thick * 0.6);
    let mut both = |rust: &sheet::Sheet, c: &CSheet, m: &mut Mem| -> Result<Option<(Mesh, CMesh)>, String> {
        let (mut a, mut ra) = (seed as f32 % 7., Vec::new());
        let (mut b, mut rb): (f32, List<V3>) = (a, unsafe { std::mem::zeroed() });
        let mut out: Made = unsafe { std::mem::zeroed() };
        let why = words(unsafe { smith_work(m, c, &mut b, &mut rb, threads, &mut out) });
        match rust.work(&mut a, &mut ra) {
            Err(e) => if e == why { Ok(None) } else { Err(format!("{e:?}, and the C {why:?}")) },
            Ok(w) => {
                if !why.is_empty() { return Err(format!("the C says {why}")) }
                super::apart(&w.mesh, &take(&out.mesh)).map_or(Ok(()), Err)?;
                same("", &w.mesh, &take(&out.mesh));
                if a.to_bits() != b.to_bits() { return Err(format!("strips {a} and {b}")) }
                if bits(&ra) != bits(rb.get()) { return Err("its rim".into()) }
                if bits(w.outer.as_flattened()) != bits(out.outer.get().as_flattened()) { return Err("its outer side".into()) }
                n += w.mesh.vertices();
                Ok(Some((w.mesh, out.mesh)))
            }
        }
    };
    let Some(_) = both(&rust, &c, &mut m)? else { return Ok(1) };
    let (lr, lc) = (rust.light(plain, off), unsafe { spare_of(&mut *m, &c, form(&plain), off, threads) });
    let same_f = |a: &[f32], b: &[f32]| a.iter().map(|x| x.to_bits()).eq(b.iter().map(|x| x.to_bits()));
    if !same_f(&lr.across, lc.across.get()) || !same_f(&lr.down, lc.down.get()) { return Err(format!("the rows or columns of its light make: {} {}, and the C {} {}", lr.across.len(), lr.down.len(), lc.across.n, lc.down.n)) }
    if bits(&lr.ways) != bits(lc.ways.get()) { return Err("how its light make looks".into()) }
    if let Some((x, y)) = both(&lr, &lc, &mut m)? {
        let mut under = x.clone();
        under.positions = std::sync::Arc::new(under.positions.iter().map(|p| add(*p, [0., 0., -down * 0.1])).collect());
        let next = r.one(2).then(|| give(&under));
        let (rl, cl) = (light::sheet(&x, off, thick, next.as_ref().map(|_| &under)), unsafe { spare_sheet(&mut *m, &y, off, thick, next.as_ref().map_or(std::ptr::null(), |n| &n.m), threads) });
        super::apart(&rl, &take(&cl)).map_or(Ok(()), |e| Err(format!("thinned: {e}")))?;
        same("thinned", &rl, &take(&cl));
        n += rl.vertices();
    }
    Ok(n)
}
fn told(all: Vec<(String, Result<usize, String>)>) {
    let bad: Vec<_> = all.iter().filter_map(|(k, r)| r.as_ref().err().map(|e| format!("  {k}: {}", e.chars().take(700).collect::<String>()))).collect();
    println!("{} things, the same: {} of {} points", all.len(), all.len() - bad.len(), all.iter().filter_map(|a| a.1.as_ref().ok()).sum::<usize>());
    assert!(bad.is_empty(), "\n== {} part\n{}", bad.len(), bad.iter().take(12).cloned().collect::<Vec<_>>().join("\n"));
}
fn caught(f: impl FnOnce() -> Result<usize, String>) -> Result<usize, String> {
    std::panic::catch_unwind(std::panic::AssertUnwindSafe(f)).unwrap_or_else(|e| Err(e.downcast_ref::<String>().cloned().or_else(|| e.downcast_ref::<&str>().map(|s| s.to_string())).unwrap_or_default()))
}
#[test]
fn made_up_sheets() { told((0..many(300)).into_par_iter().map(|i| (format!("sheet {i}"), caught(|| patch(i)))).collect()) }

fn head(r: &mut Lot) -> (Vec<V3>, V3) {
    // A ball drawn long, a chin, a neck under it.
    let (w, d, h, neck) = (r.f(0.06, 0.095), r.f(0.085, 0.115), r.f(0.10, 0.14), [r.f(-0.02, 0.02), r.f(-0.05, 0.05), r.f(1.3, 1.7)]);
    let mut pts: Vec<V3> = (0..900).map(|i| { let (a, e) = (i as f32 * 2.4, (i as f32 / 899. * 2. - 1.).asin()); [neck[0] + a.sin() * e.cos() * w, neck[1] - a.cos() * e.cos() * d, neck[2] + h + e.sin() * h * 0.98] }).collect();
    if r.one(12) { pts.truncate(700) }
    (pts, neck)
}
#[test]
fn every_helmet() {
    let mut all = Vec::new();
    for k in helm::KINDS { for p in helm::plates(k) { for i in 0..many(6) { all.push((k.to_string(), p, i)) } } }
    all.push(("bucket".into(), "", 1));
    all.push(("great".into(), "visor", 1));
    told(all.into_par_iter().map(|(kind, plate, i)| (format!("{kind} {plate} {i}"), caught(|| {
        let mut r = Lot(i * 77 + kind.len() as u64);
        let (pts, neck) = head(&mut r);
        let (mut m, mut c) = (Mem::new(), Skull { at: [0.; 3], up: 0., down: 0., fore: 0., back: 0., side: 0. });
        let why = words(unsafe { helm_skull(&mut *m, list(&pts), neck, &mut c) });
        let s = match helm::Skull::of(&pts, neck) { Ok(s) => s, Err(e) => return if e == why { Ok(1) } else { Err(e) } };
        if format!("{:?}", (s.at, s.up, s.down, s.fore, s.back, s.side)) != format!("{:?}", (c.at, c.up, c.down, c.fore, c.back, c.side)) { return Err(format!("{s:?}, and the C {c:?}")) }
        let usual = i == 0;
        let ask = helm::Ask { kind: &kind, plate, open: if usual || r.one(2) { 0. } else { r.f(-10., 80.) }, thick: if usual { 0.0016 } else { r.f(0.001, 0.003) }, roll: if usual { 0.002 } else if r.one(3) { 0. } else { r.f(0.001, 0.004) }, roped: if r.one(3) { r.f(0.1, 0.5) } else { 0. },
            border: if usual || r.one(2) { 0.012 } else { r.f(0., 0.02) }, step: r.f(0.0004, 0.0015), rivets: if r.one(2) { (r.next() % 12) as u32 } else { 0 }, head: [sheet::Head::Dome, sheet::Head::Rose, sheet::Head::Flat][r.next() as usize % 3], fine: r.f(0.004, 0.012), mat: 0, trim: 1, few: i % 3 != 1 };
        let (k, p) = (CString::new(kind.as_str()).unwrap(), CString::new(plate).unwrap());
        let cask = Ask { kind: k.as_ptr(), plate: p.as_ptr(), open: ask.open, thick: ask.thick, roll: ask.roll, roped: ask.roped, border: ask.border, step: ask.step, rivets: ask.rivets, head: match ask.head { sheet::Head::Dome => 0, sheet::Head::Rose => 1, sheet::Head::Flat => 2 }, fine: ask.fine, mat: 0, trim: 1, few: ask.few };
        let mut out: HelmMade = unsafe { std::mem::zeroed() };
        let why = words(unsafe { helm_make(&mut *m, &cask, &c, [1, 8][i as usize % 2], &mut out) });
        match helm::make(&ask, &s) {
            Err(e) => if e == why { Ok(1) } else { Err(format!("{e:?}, and the C {why:?}")) },
            Ok(w) => {
                if !why.is_empty() { return Err(format!("the C says {why}")) }
                super::apart(&w.mesh, &take(&out.mesh)).map_or(Ok(()), Err)?;
                same("", &w.mesh, &take(&out.mesh));
                if w.light.is_some() != out.has_light { return Err("its light make".into()) }
                if let Some(l) = &w.light { super::apart(l, &take(&out.light)).map_or(Ok(()), |e| Err(format!("light: {e}")))?; same("light", l, &take(&out.light)) }
                if bits(&w.rim) != bits(out.rim.get()) { return Err("its rim".into()) }
                if bits(w.outer.as_flattened()) != bits(out.outer.get().as_flattened()) { return Err("its outer side".into()) }
                if bits(&w.frame.top) != bits(&out.ends) || bits(&[w.frame.low]) != bits(&[out.low]) { return Err("its frame".into()) }
                Ok(w.mesh.vertices())
            }
        }
    }))).collect())
}

/// What lies on what in weapons: a wire round a grip, stitches in a strap, a dial's marks.
#[test]
fn what_lies_on_others() {
    let all = ["forge.sword(\"arming\", wrap=\"wire\")", "forge.scabbard(forge.sword(\"arming\"))", "forge.clock()", "forge.shield()", "forge.axe()", "forge.dagger()", "forge.flask()", "forge.nameplate(\"No. 4\")", "forge.halberd()", "forge.pouch()"];
    told(all.iter().flat_map(|w| (0..3).map(move |i| (*w, i))).collect::<Vec<_>>().into_par_iter().map(|(w, i)| (format!("{w} {i}"), caught(|| {
        let r = super::said::run(&format!("a = Asset(\"SM_M\")\na.add({w})\n")).map_err(|e| format!("SAY {e}"))?;
        let mut whole: Vec<Mesh> = Vec::new();
        for p in &r.assets[0].parts { whole.push(relay_art::model::mesh_of(&p.shape, &relay_art::solid::Files::default())?) }
        let off = [light::OFF, 0.0006, 0.002][i];
        let few: Vec<Mesh> = whole.iter().map(|m| light::fewer(m, off)).collect();
        let n = whole.len();
        let may: Vec<bool> = (0..n).map(|k| i != 1 || k % 2 == 0).collect();
        let shown: Vec<bool> = (0..n).map(|k| i != 2 || k != 0).collect();
        let (gw, gl): (Vec<_>, Vec<_>) = (whole.iter().map(give).collect(), few.iter().map(give).collect());
        let mut m = Mem::new();
        for (g, l) in gw.iter().zip(&few) { let c = unsafe { spare_fewer(&mut *m, &g.m, off) }; super::apart(l, &take(&c)).map_or(Ok(()), |e| Err(format!("fewer: {e}")))?; same("fewer", l, &take(&c)) }
        let (pw, pl): (Vec<_>, Vec<_>) = (gw.iter().map(|g| &raw const g.m).collect(), gl.iter().map(|g| &raw const g.m).collect());
        let c = unsafe { spare_laid(&mut *m, pw.as_ptr(), pl.as_ptr(), may.as_ptr(), if i == 2 { shown.as_ptr() } else { std::ptr::null() }, n, 3) };
        let x = light::laid_on(&whole.iter().collect::<Vec<_>>(), &few.iter().collect::<Vec<_>>(), &may, &shown);
        let mut laid = 0;
        for (k, ([a, b], c)) in x.iter().zip(c.get()).enumerate() {
            if a.iter().map(|b| *b as u8).collect::<Vec<_>>() != c.whole.get() || b.iter().map(|b| *b as u8).collect::<Vec<_>>() != c.light.get() { return Err(format!("what lies on others, part {k}")) }
            laid += b.iter().filter(|b| **b).count();
        }
        if n > 1 {
            let on: Vec<(u32, &Mesh)> = whole[1..].iter().enumerate().map(|(k, m)| (k as u32 * 3, m)).collect();
            let con: Vec<On> = gw[1..].iter().enumerate().map(|(k, g)| On { part: k as u32 * 3, mesh: &g.m }).collect();
            let mut own = unsafe { mesh_copy(&mut *m, &gw[0].m) };
            unsafe { spare_lain(&mut *m, &mut own, con.as_ptr(), con.len(), 3) };
            same("lain", &light::lain(whole[0].clone(), &on), &take(&own));
        }
        Ok(laid)
    }))).collect())
}

extern "C" {
    fn recipe_way_RHat() -> *const super::Way;
    fn hat_make(m: *mut Mem, h: *const c_void, s: *const Skull, pts: List<V3>, with: *const CMesh, threads: u32, out: *mut CMesh) -> *const c_char;
    fn hat_trimmed(h: *const c_void) -> bool;
}
use relay_art::forge::hat::{self, Hat};
fn hat_of(h: &Hat, s: &Skull, pts: &[V3], with: Option<&Mesh>, threads: u32, rust: Result<Mesh, String>) -> Result<usize, String> {
    let t = super::told(unsafe { recipe_way_RHat() }, &format!("{h:?}"));
    let with = with.map(give);
    if hat::trimmed(h) != unsafe { hat_trimmed(t.at()) } { return Err("whether it is trimmed".into()) }
    super::beside(|| rust, |m, out| unsafe { hat_make(m, t.at(), s, list(pts), with.as_ref().map_or(std::ptr::null(), |w| &w.m), threads, out) })
}
#[test]
fn every_hat() {
    let all: Vec<_> = hat::KINDS.iter().flat_map(|k| (0..many(6)).map(move |i| (*k, i))).collect();
    told(all.into_par_iter().map(|(kind, i)| (format!("{kind} {i}"), caught(|| {
        let mut r = Lot(i * 131 + kind.len() as u64 * 7 + kind.as_bytes()[1] as u64);
        let (pts, neck) = loop { let (p, n) = head(&mut r); if p.len() == 900 { break (p, n) } };
        let s = helm::Skull::of(&pts, neck)?;
        let c = Skull { at: s.at, up: s.up, down: s.down, fore: s.fore, back: s.back, side: s.side };
        let mut maybe = |lo: f32, hi: f32| if i == 0 || r.one(2) { None } else { Some(r.f(lo, hi) as f64) };
        let mut h = Hat { kind: kind.into(), on: relay_art::recipe::Shape::Box { size: [1.; 3], bev: 0., seg: 1 }, tall: maybe(0.02, 0.6), brim: maybe(0.01, 0.4), band: maybe(0., 0.2), tilt: maybe(-30., 45.), lean: maybe(-30., 30.).unwrap_or(0.), points: 0, swags: 0, gems: true, with: None, fine: maybe(0.3, 3.).unwrap_or(1.), part: 0 };
        if hat::open(kind) { if r.one(2) { h.points = 3 + (r.next() % 38) as u32 } h.gems = !r.one(3) } else if i == 0 || r.one(2) { h.swags = 1 + (r.next() % 24) as u32 }
        let mut n = 0;
        for part in 0..5 {
            h.part = part;
            let rust = hat::parts(&h, s, &pts).0.into_iter().nth(part as usize).ok_or("no such part".to_string()).and_then(|m| if m.is_empty() { Err(format!("a {} like this has no {}", h.kind, hat::PARTS[part as usize])) } else { Ok(m.mesh()) });
            n += hat_of(&h, &c, &pts, None, [1, 8][i as usize % 2], rust).map_err(|e| format!("part {part}: {e}"))?;
        }
        Ok(n)
    }))).collect())
}
/// On a body's own head, with something on its front and at its sides.
#[test]
fn hats_on_a_head() {
    let of = ["f.hat('toque', 'Felt', beads='Gold', swags=6, front=forge.ornament('crest', size=.12), sides=forge.tassel(), mats={'Thread': 'Red'})", "f.hat('circlet', 'Gold', front=forge.medallion(size=.03))"];
    told(of.iter().map(|w| (w.to_string(), caught(|| {
        let r = super::said::run(&format!("f = Figure(\"SK_M\")\nf.human()\n{w}\n")).map_err(|e| format!("SAY {e}"))?;
        let files = relay_art::solid::Files::default();
        let (mut n, mut head) = (0, None);
        for p in &r.figures[0].parts {
            let relay_art::recipe::Shape::Solid(s) = &p.part.shape else { continue };
            let relay_art::recipe::Solid::Model(o) = &**s else { continue };
            let relay_art::model::Op::Hat(h) = &**o else { continue };
            if head.is_none() { head = Some(hat::skull(&files, &h.on)?) }
            let (s, pts) = head.as_ref().unwrap();
            let c = Skull { at: s.at, up: s.up, down: s.down, fore: s.fore, back: s.back, side: s.side };
            let with = match &h.with { Some((w, _)) => Some(relay_art::shapes::shape_mesh(w, &files)?), None => None };
            // Who wears it is not asked of the C, but handed in as its head.
            let bare = Hat { on: relay_art::recipe::Shape::Box { size: [1.; 3], bev: 0., seg: 1 }, ..(**h).clone() };
            n += hat_of(&bare, &c, pts, with.as_ref(), 8, hat::make(h, &files))?;
        }
        if n == 0 { return Err("no hat".into()) }
        Ok(n)
    }))).collect())
}

#[repr(C)] #[derive(Clone)] struct CLook { check: *const c_char, message: *const c_char, fix: *const c_char, face: usize }
extern "C" {
    fn recipe_way_RPart() -> *const super::Way;
    fn unheld_looks(m: *mut Mem, of: *const CMesh, parts: *const List<u8>, threads: u32) -> List<CLook>;
    fn forge_strapped(s: *const c_void) -> bool;
    fn forge_like(m: *mut Mem, s: *const c_void, robot: extern "C" fn(*const c_void) -> *const c_char) -> *const c_char;
    fn spare_is(s: *const c_void) -> bool;
    fn spare_thins(m: *mut Mem, s: *const c_void, robot: extern "C" fn(*const c_void) -> *const c_char) -> bool;
    fn spare_lies(m: *mut Mem, s: *const c_void, robot: extern "C" fn(*const c_void) -> *const c_char) -> bool;
    fn spare_hair(m: *mut Mem, s: *const c_void, robot: extern "C" fn(*const c_void) -> *const c_char) -> f32;
}
/// What a robot's piece is like is asked of the robots: here it has one answer.
extern "C" fn robot(_: *const c_void) -> *const c_char { c"enamel".as_ptr() }

static SEEN: std::sync::Mutex<std::collections::BTreeMap<String, usize>> = std::sync::Mutex::new(std::collections::BTreeMap::new());
/// What is said of an asset's parts, and what each of them is.
fn looks(parts: &[relay_art::recipe::Part], threads: u32) -> Result<usize, String> {
    use relay_art::forge;
    let files = relay_art::solid::Files::default();
    let mut all = Mesh::default();
    let (mut kept, mut room): (Vec<super::Told>, Vec<u128>) = (vec![], vec![]);
    let way = unsafe { recipe_way_RPart() };
    let size = unsafe { (*way).size };
    for (i, p) in parts.iter().enumerate() {
        let mut m = relay_art::model::mesh_of(&p.shape, &files)?;
        m.transform(&p.xf);
        let mut only = Mesh { positions: m.positions.clone(), face_offsets: m.face_offsets.clone(), corner_verts: m.corner_verts.clone(), ..Default::default() };
        only.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new(vec![i as u32; m.faces()])));
        let only = only.triangulate();
        if all.faces() == 0 { all = only } else { all.append(&only) }
        // A part's shape is its first.
        let t = super::told(way, &format!("{p:?}"));
        let (s, mut m) = (&p.shape, Mem::new());
        let like = words(unsafe { forge_like(&mut *m, t.at(), robot) });
        let piece = matches!(forge::of(s), Some(forge::Thing::Robot(_)));
        if !piece && like != forge::like(s).unwrap_or("") { return Err(format!("part {i} is like {:?}, and the C {like:?}", forge::like(s))) }
        let (a, b) = unsafe { ([forge_strapped(t.at()), spare_is(t.at()), spare_thins(&mut *m, t.at(), robot), spare_lies(&mut *m, t.at(), robot)], spare_hair(&mut *m, t.at(), robot)) };
        if !piece && (a != [forge::strapped(s), light::is(s), light::thins(s), light::lies(s)] || b != light::hair(s)) { return Err(format!("part {i} {a:?} {b}")) }
        kept.push(t);
    }
    room.resize(1 + size * parts.len() / 16, 0);
    for (i, t) in kept.iter().enumerate() { unsafe { std::ptr::copy_nonoverlapping(t.at().cast::<u8>(), room.as_mut_ptr().cast::<u8>().add(i * size), size) } }
    let (g, mut m) = (give(&all), Mem::new());
    let l = List { p: room.as_mut_ptr().cast::<u8>(), n: parts.len(), cap: parts.len() };
    let c: Vec<_> = unsafe { unheld_looks(&mut *m, &g.m, &l, threads) }.get().iter().map(|l| (words(l.check), words(l.message), words(l.fix), (l.face != usize::MAX).then_some(l.face))).collect();
    let r: Vec<_> = forge::loose::loose(&all, parts).into_iter().map(|l| (l.check.to_string(), l.message, l.fix.to_string(), l.face)).collect();
    if r != c { return Err(format!("{r:?}, and the C {c:?}")) }
    for l in &r { *SEEN.lock().unwrap().entry(l.0.clone()).or_default() += 1 }
    Ok(all.vertices())
}
fn looked(of: Vec<(String, String)>) {
    if std::env::var("SAY").is_err() { std::panic::set_hook(Box::new(|_| {})) }
    let all: Vec<(String, Result<usize, String>)> = of.par_iter().enumerate().flat_map_iter(|(i, (n, s))| super::said::run(s).map_or_else(|e| { if n.starts_with("made") { println!("SAY {:.300}", e.lines().take(4).collect::<Vec<_>>().join(" ")) } vec![] }, |r| r.assets).into_iter().filter(|a| !a.parts.is_empty()).map(move |a| (n.clone(), caught(|| looks(&a.parts, [1, 8][i % 2])))).collect::<Vec<_>>()).collect();
    // What the Rust itself cannot make is no part of this.
    let (ours, not): (Vec<_>, Vec<_>) = all.into_iter().partition(|a| a.1.as_ref().map_or_else(|e| e.contains("and the C") || e.starts_with("part "), |_| true));
    println!("{} the Rust does not make here: {:?}", not.len(), not.iter().take(3).map(|n| format!("{} {:.90}", n.0, n.1.as_ref().unwrap_err())).collect::<Vec<_>>());
    println!("said: {:?}", SEEN.lock().unwrap());
    told(ours);
}
#[test]
fn what_is_loose_in_recipes() { let of = std::env::var("OF").unwrap_or_default(); looked(super::said::recipes().into_iter().filter(|r| if of.is_empty() { !r.0.ends_with(".star") } else { r.0.contains(&of) }).collect()) }
/// A board, and on it plates, marks, screws, wires and ribbons, each a little off or not.
#[test]
fn made_up_loose() {
    looked((0..many(400)).map(|i| {
        let mut r = Lot(i * 977 + 5);
        let mut s = String::from("a = Asset(\"SM_L\")\n");
        let (w, h) = (r.f(0.1, 0.5), r.f(0.1, 0.4));
        s += &format!("board = solid.box(({w}, .02, {h}), at=(0, .01, 0))\na.add(board, 'Oak')\n");
        let mats = ["Steel", "Old Iron", "BRASS", "Paper", "Gilt", "Rubber"];
        for _ in 0..1 + r.next() % 3 {
            let (t, m, k) = (r.f(0.0003, 0.013), mats[r.next() as usize % 6], r.f(0.3, 1.1));
            s += &format!("plate = solid.box(({}, {t}, {}), at=({}, {}, 0))\na.add(plate, '{m}')\n", w * k, h * r.f(0.1, 1.), r.f(-0.05, 0.05), -t / 2. + [0., 0.001, -0.004][r.next() as usize % 3]);
            if r.one(3) { s += &format!("a.add(forge.fasten(plate, board, '{}', r=.004, inset=.012), 'Steel')\n", ["screws", "rivets", "nails", "bolts"][r.next() as usize % 4]) }
        }
        if r.one(2) { s += &format!("a.add(solid.box((.05, .006, .05), at=({}, -.006, {})), 'Bakelite')\n", r.f(-w / 2., w / 2.), r.f(-h / 2., h / 2.)) }
        if r.one(2) {
            // Keys with their letters.
            let (size, off) = (r.f(0.01, 0.03), r.f(0., 0.006));
            for k in 0..2 + r.next() % 6 { let x = k as f32 * 0.035 - 0.08; s += &format!("a.add(solid.cyl({}, .004).move(at=({x}, -.05, {h}), rot=(90, 0, 0)), 'Key')\na.add(solid.cyl({}, .0004).move(at=({}, -.0522, {}), rot=(90, 0, 0)), 'Mark')\n", size / 2., size * 0.3, x + off, h + off * 0.3) }
        }
        for _ in 0..r.next() % 4 {
            let (half, y) = (r.f(0.0004, 0.004), [-0.0001, -0.003, -0.02, 0.01][r.next() as usize % 4]);
            let (x, z) = (r.f(-w * 0.6, w * 0.6), r.f(-h / 2., h / 2.));
            s += &match r.next() % 4 {
                0 => format!("a.tube([({x}, {y}, {z}), ({}, -.05, {}), ({}, {}, {z})], {half}, 'Wire')\n", x + 0.05, z + 0.03, x + 0.12, y * r.f(0., 1.5)),
                1 => format!("a.add(solid.sweep(section=[({}, {}), ({}, {}), ({}, {}), ({}, {})], path=[({x}, {y}, {z}), ({}, -.04, {z}), ({}, {y}, {z})]), 'Leather')\n", -half, -half * 6., half, -half * 6., half, half * 6., -half, half * 6., x + 0.06, x + 0.15),
                2 => format!("a.add(solid.box(({}, .012, .0008)).move(at=({x}, {}, {z})), 'Tape')\n", r.f(0.05, 0.3), y - 0.004),
                _ => format!("a.add(forge.wire([({x}, {y}, {z}), ({}, -.05, {}), ({}, {y}, {z})], on=board, r={half}))\n", x + 0.05, z + 0.03, x + 0.12),
            };
        }
        if r.one(3) { s += &format!("a.add(forge.dial(.03, scale=(0, 10, 1)).move(at=({}, -.004, .06)))\n", r.f(-0.1, 0.1)) }
        (format!("made up {i}"), s)
    }).collect())
}
