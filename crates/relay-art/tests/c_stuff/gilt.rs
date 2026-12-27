//! Ornament on models: which flat piece each face is on, and what is drawn on every one.
use super::said::{of, Way};
use super::{alike, clothes, l, layout_c, mesh_c, real, CMem, CMesh, Dice, Kept, L};
use art::engine::Engine;
use art::ornament::{ink::Drawn, motif, rank, Design};
use art::tex::{bake::Model, orn, uv};
use rayon::prelude::*;
use relay_art as art;
use relay_mesh::{Data, Domain, Mesh};
use std::ffi::c_void;
use std::sync::OnceLock;

#[repr(C)] struct CPic { lo: [f32; 2], cell: f32, n: [usize; 2], off: L<f32>, crest: L<f32>, ground: L<f32>, reach: f32 }
#[repr(C)] struct CSheets { id: L<u32>, at: L<[f32; 2]>, more: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] struct P2([f32; 2]);
type Twins = extern "C" fn(*mut CMem, *const CMesh, L<u8>, u32) -> L<u32>;
#[allow(improper_ctypes, improper_ctypes_definitions)]
extern "C" {
    fn recipe_way_RDesign() -> *const Way;
    fn gild_sheets(m: *mut CMem, mesh: *const CMesh, piece: L<u32>, flat: L<[f32; 2]>, twins: Twins, threads: u32) -> CSheets;
    fn gild_panels(m: *mut CMem, d: *const c_void, mesh: *const CMesh, s: *const CSheets, uses: L<u8>, px: f32, any: *mut bool, threads: u32) -> L<*const CPic>;
    fn gild_one(m: *mut CMem, d: *const c_void, w: f32, h: f32, round: bool, px: f32, threads: u32) -> *const CPic;
    fn gild_strip(m: *mut CMem, d: *const c_void, long: f32, px: f32, threads: u32) -> *const CPic;
    fn gild_at(d: *const CPic, is: u32, p: P2, px: f32) -> f32;
}
thread_local! { static TWINS: std::cell::RefCell<(Option<Mesh>, Vec<u32>)> = const { std::cell::RefCell::new((None, Vec::new())) } }
/// The Rust's answer, of the mesh told beforehand.
#[allow(improper_ctypes_definitions)]
extern "C" fn twins(_: *mut CMem, _: *const CMesh, on: L<u8>, _: u32) -> L<u32> {
    let on: Vec<bool> = unsafe { std::slice::from_raw_parts(on.p, on.n) }.iter().map(|x| *x != 0).collect();
    TWINS.with_borrow_mut(|t| { t.1 = uv::twins(t.0.as_ref().unwrap(), &on); l(&t.1) })
}
fn list<T>(x: &L<T>) -> &[T] { if x.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(x.p, x.n) } } }
fn drawn_same(what: &str, r: &Drawn, c: *const CPic, d: &mut Dice) {
    assert!(!c.is_null(), "{what}: nothing drawn");
    let c = unsafe { &*c };
    let bits = |v: &[f32]| v.iter().map(|x| x.to_bits()).collect::<Vec<_>>();
    assert_eq!((r.lo.map(f32::to_bits), r.cell.to_bits(), r.n, r.reach.to_bits()), (c.lo.map(f32::to_bits), c.cell.to_bits(), c.n, c.reach.to_bits()), "{what}");
    alike(&format!("{what} off"), &bits(&r.off), &bits(list(&c.off)));
    alike(&format!("{what} crest"), &bits(&r.crest), &bits(list(&c.crest)));
    alike(&format!("{what} ground"), &bits(&r.ground), &bits(list(&c.ground)));
    for _ in 0..60 {
        let p = [0, 1].map(|k| r.lo[k] + r.cell * r.n[k] as f32 * (d.unit() * 1.1 - 0.05));
        let px = d.pick(&[0.0002, 0.001, 0.02]);
        for (i, is) in [orn::Is::Mask, orn::Is::Crest, orn::Is::Off, orn::Is::Ground].into_iter().enumerate() { assert_eq!(is.of(r, p, px).to_bits(), unsafe { gild_at(c, i as u32, P2(p), px) }.to_bits(), "{what} {is:?} at {p:?}") }
    }
}
fn some_design(d: &mut Dice) -> Design {
    let one = |d: &mut Dice, l: &[&str]| d.pick(l).to_string();
    let f = |d: &mut Dice| d.unit() as f64;
    let mut o = Design { fill: (d.below(3) > 0).then(|| one(d, &motif::FILLS)), border: (0..d.below(4)).map(|_| if d.below(2) == 0 { "line".into() } else { one(d, &motif::BANDS) }).collect(), centre: (d.below(2) == 0).then(|| one(d, &motif::ROUNDS)),
        line: 0.0012 + f(d) * 0.002, size: 0.02 + f(d) * 0.05, wide: 0.006 + f(d) * 0.01, gap: f(d) * 0.006, seed: d.below(9999) as u32, ..Default::default() };
    if d.below(4) == 0 { o.field = Some((one(d, &["drop", "ogee", "lozenge", "four", "round", "blade"]), 0.02 + f(d) * 0.04, 0.02 + f(d) * 0.05)) }
    if d.below(4) == 0 { o.spine = Some((one(d, &motif::BANDS), 0.006 + f(d) * 0.02)) }
    if d.below(2) == 0 { o.family = Some(one(d, &rank::names())); if d.below(2) == 0 { o.fill = None } }
    o.every = d.below(6) == 0;
    o
}
/// An armoured one, whose plates know where on them each corner is, laid out; and it with fewer of its plates to be seen.
fn suits() -> &'static [(String, Mesh, uv::Layout)] {
    static ONE: OnceLock<Vec<(String, Mesh, uv::Layout)>> = OnceLock::new();
    ONE.get_or_init(|| {
        let text = "f = Figure('SK_Man')\nf.human(masc=.9, height=1.85, tris=9000)\nf.armor(['full', 'helm', 'mask'], 'Steel', trim='Gold')\nf.done(tris=24000)";
        let e = Engine::default();
        let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
        let suit = e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}"))[0].figure.mesh.clone();
        let mut all = vec![("a suit".to_string(), suit.clone())];
        let mut shown = suit.clone();
        shown.set_layer(uv::SEEN, Domain::Face, Data::F32(std::sync::Arc::new((0..suit.faces()).map(|f| ((f / 40 * 7919) % 100) as f32 / 100.).collect())));
        // Some of it sewn on to the next.
        if let Some(s) = suit.v3s(art::ornament::STRIP) {
            let s: Vec<[f32; 3]> = s.iter().enumerate().map(|(i, x)| if i / 3 / 900 % 3 == 1 && x[2] < -0.5 { [x[0], x[1], x[2] - 0.25] } else { *x }).collect();
            shown.set_layer(art::ornament::STRIP, Domain::Corner, Data::V3(std::sync::Arc::new(s)));
        }
        all.push(("a suit half hidden".into(), shown));
        // A hoop, laid out by who made it, with its ends sewn.
        let (n, r) = (48u32, 0.2f32);
        let at: Vec<[f32; 3]> = (0..=n).flat_map(|i| { let a = i as f32 / n as f32 * std::f32::consts::TAU; [[a.cos() * r, 0., -a.sin() * r], [a.cos() * r, 0.12, -a.sin() * r]] }).collect();
        let mut hoop = Mesh::from_triangles(at, &(0..n).flat_map(|i| { let k = i * 2; [[k, k + 2, k + 3], [k, k + 3, k + 1]] }).collect::<Vec<_>>());
        let names = art::ornament::LAID;
        let point = |f: &dyn Fn(u32) -> f32| Data::F32(std::sync::Arc::new((0..(n + 1) * 2).map(f).collect()));
        hoop.set_layer(names[0], Domain::Point, point(&|v| (v / 2) as f32 / n as f32 * std::f32::consts::TAU * r));
        hoop.set_layer(names[1], Domain::Point, point(&|v| (v % 2) as f32 * 0.12));
        hoop.set_layer(names[2], Domain::Point, point(&|_| 1.25));
        all.push(("a hoop".into(), hoop));
        all.extend(clothes().iter().cloned());
        all.into_iter().map(|(n, m)| { let on = vec![true; m.faces()]; let y = uv::unwrap(&m, &on, uv::Ask { size: 512, margin: 2 }, &vec![1.; m.faces()]); (n, m, y) }).collect()
    })
}

#[test]
fn ornament_is_drawn_on_the_same_panels() {
    let all: Vec<(&str, &Mesh, &uv::Layout, usize)> = suits().iter().map(|(n, m, y)| (n.as_str(), m, y, if m.faces() < 200 { 40 } else { 2 })).chain(real().iter().step_by(9).map(|r| (r.name.as_str(), &r.mesh, &r.layout, 1))).collect();
    let said: Vec<[usize; 5]> = all.par_iter().enumerate().map(|(i, (name, m, y, times))| {
        let d = &mut Dice(77 + i as u64);
        let start = std::time::Instant::now();
        let (mut k, mut mem) = (Kept::default(), CMem::new());
        let mesh = mesh_c(m, &mut k);
        let model = Model::new(m, y, &[]);
        let rust = orn::Sheets::new(&model);
        TWINS.set((Some((*m).clone()), Vec::new()));
        let lay = layout_c(y);
        let c = unsafe { gild_sheets(&mut *mem, &mesh, lay.piece, lay.flat, twins, 2) };
        alike(&format!("{name}: pieces"), &rust.id, list(&c.id));
        alike(&format!("{name}: places"), &rust.at.iter().map(|x| x.map(f32::to_bits)).collect::<Vec<_>>(), &list(&c.at).iter().map(|x| x.map(f32::to_bits)).collect::<Vec<_>>());
        let mut said = [0, rust.ring.len(), rust.seams.len(), rust.shown.len(), rust.of.len()];
        let mats = m.u32s("mat").map_or(1, |s| s.iter().max().map_or(1, |x| *x as usize + 1));
        for j in 0..*times {
            let design = some_design(d);
            let uses: Vec<bool> = (0..mats).map(|_| j == 0 || d.below(3) > 0).collect();
            let px = d.pick(&[0.0004, 0.0015, 0.004]);
            let set = orn::Set { design, place: orn::Place::Panels };
            let r = orn::panels(&set, m, &rust, &uses, px);
            let at = of(&mut mem, unsafe { recipe_way_RDesign() }, &set.design);
            let uses: Vec<u8> = uses.iter().map(|x| u8::from(*x)).collect();
            let mut any = false;
            let o = unsafe { gild_panels(&mut *mem, at, &mesh, &c, l(&uses), px, &mut any, 2) };
            assert_eq!(any, !r.panels.is_empty(), "{name}");
            let had: Vec<u32> = list(&o).iter().enumerate().filter(|x| !x.1.is_null()).map(|x| x.0 as u32).collect();
            assert_eq!(had, r.panels.keys().copied().collect::<Vec<_>>(), "{name}: {:?}", set.design);
            for (id, x) in &r.panels { drawn_same(&format!("{name} {id}: {:?}", set.design), x, list(&o)[*id as usize], d) }
            said[0] += had.len();
        }
        if start.elapsed().as_secs() > 3 { println!("{name}: {} faces, {:?}", m.faces(), start.elapsed()) }
        said
    }).collect();
    let sum = said.iter().fold([0; 5], |s, x| std::array::from_fn(|k| s[k] + x[k]));
    println!("{} models, {} panels drawn; {} go round, {} are sewn on or under another, {} part hidden, {} of lames", all.len(), sum[0], sum[1], sum[2], sum[3], sum[4]);
    assert!(sum.iter().all(|x| *x > 0));
}

#[test]
fn a_panel_of_its_own_and_a_band_are_the_same() {
    let way = unsafe { recipe_way_RDesign() };
    let d = &mut Dice(5);
    for i in 0..300 {
        let design = some_design(d);
        let px = d.pick(&[0.0002, 0.0008, 0.003, 0.02]);
        let mut mem = CMem::new();
        let at = of(&mut mem, way, &design);
        let (w, h, round, long) = (0.02 + d.unit() * 0.2, 0.02 + d.unit() * 0.2, d.below(2) == 0, d.pick(&[0.004, 0.0121, 0.3, 1.7, 30.]) * (0.5 + d.unit()));
        let one = orn::placed(&orn::Set { design: design.clone(), place: orn::Place::At { at: [0.; 3], up: [0.; 3], dir: None, size: [w as f64, h as f64], round } }, px, &[], |_, _, _| None).one.unwrap();
        drawn_same(&format!("{i} {design:?}"), &one, unsafe { gild_one(&mut *mem, at, w, h, round, px, 2) }, d);
        let c = unsafe { gild_strip(&mut *mem, at, long, px, 2) };
        if long > design.wide as f32 { drawn_same(&format!("band {i} {long} {design:?}"), &orn::strip(&design, long, orn::cell(&design, px)), c, d) } else { assert!(c.is_null()) }
    }
}
