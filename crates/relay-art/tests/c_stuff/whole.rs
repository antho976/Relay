//! Whole pictures: coats of a recipe turned into what C paints by, and every special surface on them, against the Rust's painting.
use super::said::{of, Way};
use super::{own, l, layout_c, mesh_c, scans, shelf, CLayout, CMem, CMesh, CShelf, Kept, L};
use art::engine::Engine;
use art::finish::Finished;
use art::tex::{bake, field::Field, hide, paint, skin, uv, Layer, Texture};
use relay_art as art;
use relay_mesh::{math::V3, Mesh};
use std::ffi::{c_char, c_void, CStr};
use std::sync::Arc;
use std::time::Instant;

#[repr(C, align(8))] #[derive(Clone, Copy)] struct CField([u64; 44]);
#[repr(C, align(8))] #[derive(Clone, Copy)] struct CCoat([u64; 115]);
#[repr(C, align(8))] #[derive(Clone, Copy)] struct CProbe([u64; 48]);
#[repr(C, align(8))] struct CStuffs([u64; 16]);
#[repr(C, align(8))] struct CModel([u64; 12]);
#[repr(C)] #[derive(Clone, Copy)] struct CUnder { t: f32, face: u32, n: [f32; 2] }
#[repr(C)] struct CSlot { is: bool, coats: L<*const CCoat> }
#[repr(C)] struct CAsk {
    model: *const CModel, high: *const c_void, faces: L<u32>, hits: L<CUnder>, side: usize, margin: usize, names: L<*const c_char>, layers: L<CSlot>, over: L<*const CCoat>, shaded: bool, shade: CField, tiled: bool, tile: f32,
    worked: L<u8>, deep: bool, grained: bool, grain: f32, last: *const c_void, stop: *const u8,
}
#[repr(C)] #[derive(Clone, Copy)] struct CPic { is: u32, png: L<u8> }
#[repr(C)] struct CDone { files: L<CPic>, probes: L<CProbe>, mean: f32, dark: f32, light: f32, notes: L<*const c_char>, painted: *mut c_void, stopped: bool }
#[repr(C)] #[derive(Clone, Copy)] struct P3(V3);
#[repr(C)] struct CLie { over: f32, down: f32, tail: f32, along: f32, head: f32 }
#[repr(C)] struct CPelt {
    of: *const hide::Beast, lie: extern "C" fn(&hide::Beast, P3, P3) -> CLie, of_place: extern "C" fn(&hide::Beast, P3) -> P3, leather: extern "C" fn(&hide::Beast, P3, *mut [f32; 2]),
    ear_deep: extern "C" fn(&hide::Beast, P3) -> f32, in_ear: extern "C" fn(&hide::Beast, P3) -> f32, at_eye: extern "C" fn(&hide::Beast, P3) -> P3, in_eye: extern "C" fn(&hide::Beast, P3) -> f32,
    coat_at: extern "C" fn(&hide::Beast, P3, P3) -> f32, between: extern "C" fn(&hide::Beast, P3) -> f32,
    lock: extern "C" fn(&Strewn, P3, P3, f32, *mut [f32; 5]), scale: extern "C" fn(&Strewn, P3, P3, *mut [f32; 4]), nap: extern "C" fn(&Nap, P3, P3, *mut [f32; 4]),
    size: f32, ear_out: V3, ball: f32, fang: f32, ear: f32, eye: f32, lids: f32, toed: bool, toe: f32, kind: *const c_char,
}
use art::rig::beast::{nap::Nap, strewn::{self, Strewn}};
type Strew = extern "C" fn(*const c_void, *mut CMem, *const u8, u32, L<V3>, L<[u32; 3]>, L<f32>, u32) -> *const c_void;
#[repr(C)] struct CKit { scans: *mut c_void, tiles: *mut CShelf, ground: *const c_void, bodies: *const c_void, marked: Option<extern "C" fn(*const c_void, *const u8) -> *const own::CMarked>, pelt: Option<extern "C" fn(*const c_void, *const u8) -> *const CPelt>, strew: Option<Strew> }
#[allow(improper_ctypes, improper_ctypes_definitions)]
extern "C" {
    fn recipe_way_RLayers() -> *const Way;
    fn recipe_way_RField() -> *const Way;
    fn stuff_coats(m: *mut CMem, of: *const c_void, kit: *const CKit) -> L<CCoat>;
    fn stuff_field(m: *mut CMem, of: *const c_void, kit: *const CKit) -> CField;
    fn stuff_ways(kit: *const CKit) -> CStuffs;
    fn bake_model(m: *mut CMem, mesh: *const CMesh, l: *const CLayout, tangent: L<[f32; 4]>) -> CModel;
    fn bake_high(m: *mut CMem, mesh: *const CMesh, own: u32, low: *const CMesh, cage: f32, threads: u32) -> *const c_void;
    fn bake_probes(m: *mut CMem, model: *const CModel, h: *const c_void, wanted: L<CField>, side: usize, threads: u32) -> L<CProbe>;
    fn paint_all(m: *mut CMem, ask: *const CAsk, probes: L<CProbe>, stuffs: *const CStuffs, threads: u32) -> CDone;
    fn paint_done(p: *mut c_void);
}

// ---- what a beast's hide answers
extern "C" fn lie(b: &hide::Beast, q: P3, n: P3) -> CLie { let w = b.hide.lie(q.0, n.0).1; CLie { over: w.over, down: w.down, tail: w.tail, along: w.along, head: w.head } }
extern "C" fn of_place(b: &hide::Beast, q: P3) -> P3 { P3(b.hide.head.of_place(q.0)) }
extern "C" fn leather(b: &hide::Beast, q: P3, out: *mut [f32; 2]) { unsafe { *out = b.hide.leather(q.0) } }
extern "C" fn ear_deep(b: &hide::Beast, q: P3) -> f32 { b.hide.head.ear_deep(q.0) }
extern "C" fn in_ear(b: &hide::Beast, q: P3) -> f32 { b.hide.head.in_ear(q.0) }
extern "C" fn at_eye(b: &hide::Beast, q: P3) -> P3 { P3(b.hide.head.at_eye(q.0)) }
extern "C" fn in_eye(b: &hide::Beast, q: P3) -> f32 { b.hide.head.in_eye(q.0) }
extern "C" fn coat_at(b: &hide::Beast, q: P3, t: P3) -> f32 { b.hide.plan.coat_at(q.0, t.0) }
extern "C" fn between(b: &hide::Beast, q: P3) -> f32 { b.hide.between(q.0) }
extern "C" fn lock(s: &Strewn, p: P3, n: P3, long: f32, out: *mut [f32; 5]) { unsafe { *out = strewn::lock(s, p.0, n.0, long) } }
extern "C" fn scale(s: &Strewn, p: P3, n: P3, out: *mut [f32; 4]) { unsafe { *out = strewn::scale(s, p.0, n.0) } }
extern "C" fn nap(s: &Nap, p: P3, n: P3, out: *mut [f32; 4]) { unsafe { *out = s.on(p.0, n.0) } }
/// `laid`: what was strewn for the C, which reads it as long as it paints; gone with the beast.
struct Bodies { beast: hide::Beast, pelt: CPelt, _kind: std::ffi::CString, laid: std::sync::Mutex<(Vec<Box<Nap>>, Vec<Box<Strewn>>)>, own: Option<own::Beast> }
impl Bodies {
    fn new(beast: hide::Beast) -> Box<Bodies> {
        let kind = std::ffi::CString::new(beast.of.kind.clone()).unwrap();
        let (h, k) = (beast.hide.clone(), beast.hide.head.of.clone());
        let toes = h.plan.foot.toes();
        let pelt = CPelt { of: std::ptr::null(), lie, of_place, leather, ear_deep, in_ear, at_eye, in_eye, coat_at, between, lock, scale, nap, size: h.size, ear_out: h.head.ear_axes()[2], ball: h.head.ball(), fang: k.fang, ear: k.ear_size[0], eye: k.ball, lids: k.lids[0], toed: toes.is_some(), toe: toes.map_or(0., |t| t[1]), kind: kind.as_ptr() };
        let mut b = Box::new(Bodies { beast, pelt, _kind: kind, laid: Default::default(), own: None });
        b.pelt.of = &b.beast;
        b
    }
}
extern "C" fn pelt(b: *const c_void, _: *const u8) -> *const CPelt { let b = beast_of(b); match &b.own { Some(o) => unsafe { own::beast_pelt(std::ptr::null(), &o.is) }.cast(), None => &b.pelt } }
fn beast_of<'a>(b: *const c_void) -> &'a Bodies { unsafe { (*b.cast::<Thing>()).bodies.as_deref().unwrap() } }
/// By their key, which is what a field of them begins with.
extern "C" fn marked(b: *const c_void, of: *const u8) -> *const own::CMarked { let key = unsafe { std::slice::from_raw_parts(of, 32) }; unsafe { &(*b.cast::<Thing>()).skins }.iter().find(|s| s.key() == key).map_or(std::ptr::null(), |s| &s.is) }
#[allow(improper_ctypes_definitions)]
extern "C" fn strew(b: *const c_void, m: *mut CMem, _: *const u8, row: u32, at: L<V3>, tris: L<[u32; 3]>, px: L<f32>, threads: u32) -> *const c_void {
    fn s<'a, T>(x: L<T>) -> &'a [T] { if x.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(x.p, x.n) } } }
    let of = beast_of(b);
    if let Some(o) = &of.own { return unsafe { own::beast_strew(std::ptr::null(), m, &o.is, row, at, tris, px, threads) } }
    let (b, mut laid) = (&of.beast, of.laid.lock().unwrap());
    if row == u32::from(hide::NAP) { laid.0.push(Box::new(b.nap(s(at), s(tris), s(px)))); std::ptr::from_ref(&**laid.0.last().unwrap()).cast() } else { laid.1.push(Box::new(b.strew(row as u8, s(at), s(tris)))); std::ptr::from_ref(&**laid.1.last().unwrap()).cast() }
}

/// Something painted: the model a game gets, the detailed one, and the texture of its recipe.
struct Thing { name: String, mesh: Mesh, mats: Vec<String>, high: Option<(Mesh, Vec<String>)>, own: u32, t: Texture, bodies: Option<Box<Bodies>>, skins: Vec<own::Skin>, named: Option<Texture> }
fn things(text: &str, name: &str) -> Vec<Thing> {
    let r = Engine::default().recipe(name, text).unwrap_or_else(|e| panic!("{name}: {e}"));
    r.assets.iter().filter(|a| a.texture.is_some() && a.parts.iter().all(|p| art::sculpt::fine(&p.shape).is_none())).map(|a| {
        let files = Default::default();
        let mut t = a.texture.clone().unwrap();
        t.size = t.size.min(512);
        let mats = art::build::slots(a);
        let done = a.done.clone().unwrap_or(art::recipe::Done { collide: art::recipe::Collide::Hull, ao: 0.10, sharp: 50., lods: Vec::new(), shatter: None, tris: None, full: false });
        let parts: Vec<Arc<Mesh>> = art::build::part_meshes(a, &files).unwrap().into_iter().map(Arc::new).collect();
        let of = |p: &[Mesh]| -> Finished { let mut out = Mesh::new(); p.iter().for_each(|m| out.append(m)); art::finish::finish(&a.name, art::build::Assembled { mesh: out, mats: mats.clone() }, &done, &a.hulls) };
        let f = if t.light { of(&art::build::part_meshes(&art::tex::lighter(a), &files).unwrap()) } else { of(&parts.iter().map(|m| Mesh::clone(m)).collect::<Vec<_>>()) };
        let high = (t.light || !t.high.is_empty()).then(|| art::engine::detailed(&a.name, &parts, &mats, &t, done.sharp, &files).unwrap());
        Thing { name: format!("{name}, {}", a.name), mesh: f.mesh.clone(), mats: f.mats.clone(), high, own: parts.len() as u32, t, bodies: None, skins: Vec::new(), named: None }
    }).collect()
}

/// One picture painted by both, with all that comes before it the Rust's own, and again with another colour, and with another height.
fn painted(x: &Thing, threads: u32, time: &mut [f64; 2], ground: *const c_void) -> usize { painted_so(x, threads, time, ground, 3) }
fn painted_so(x: &Thing, threads: u32, time: &mut [f64; 2], ground: *const c_void, rounds: usize) -> usize {
    let (mesh, side) = (&x.mesh, x.t.size as usize);
    let names = x.high.as_ref().map_or(&x.mats, |h| &h.1).clone();
    let on: Vec<bool> = match mesh.u32s("mat") { Some(s) => s.iter().map(|s| x.t.mats.iter().any(|m| m.0 == x.mats[*s as usize])).collect(), None => vec![true; mesh.faces()] };
    let y = uv::unwrap(mesh, &on, uv::Ask { size: x.t.size, margin: x.t.margin }, &vec![1.; mesh.faces()]);
    let tangent = bake::tangents(mesh, &y.uv);
    let (faces, _) = bake::raster(&y, side, 2);
    let high = x.high.as_ref().map(|h| bake::High::new(h.0.clone(), x.own, mesh, None));
    let model = bake::Model::new(mesh, &y, &tangent);
    let hits = high.as_ref().map_or(Vec::new(), |h| bake::under(&model, h, &faces, side).0);
    let (mut m, mut k) = (CMem::new(), Kept::default());
    let (g, lay) = (mesh_c(mesh, &mut k), layout_c(&y));
    let cm = unsafe { bake_model(&mut *m, &g, &lay, l(&tangent)) };
    let gh = x.high.as_ref().map(|h| mesh_c(&h.0, &mut k));
    let ch = gh.as_ref().map_or(std::ptr::null(), |h| unsafe { bake_high(&mut *m, h, x.own, &g, 0., threads) });
    let kit = CKit { scans: scans(), tiles: shelf(), ground, bodies: std::ptr::from_ref(x).cast(), marked: (!x.skins.is_empty()).then_some(marked), pelt: x.bodies.is_some().then_some(pelt), strew: x.bodies.is_some().then_some(strew) };
    let stuffs = unsafe { stuff_ways(&kit) };
    let (mut last, mut clast, mut n) = (None::<Arc<art::tex::again::Painted>>, std::ptr::null_mut::<c_void>(), 0);
    // The C is told of a skin's marks by their key.
    let (mut t, mut told) = (x.t.clone(), x.named.clone());
    for round in 0..rounds {
        for t in std::iter::once(&mut t).chain(&mut told) {
            if round == 1 { for m in t.mats.iter_mut().step_by(2) { for l in &mut m.1.layers { if let Some(art::tex::Paint::One(c)) = &mut l.color { c[0] = c[0] * 0.5 + 0.1 } } } }
            if round == 2 { for m in &mut t.mats { if let Some(l) = m.1.layers.first_mut() { l.height = Some(Field::Num(0.001)); l.level = 0.01 } } }
        }
        let ct = told.as_ref().unwrap_or(&t);
        // Those of the C are gone after each: what is kept for the next may not hold on to them.
        let mut own = CMem::new();
        let layers: Vec<Option<Vec<&Layer>>> = names.iter().map(|n| t.mats.iter().find(|m| m.0 == *n).map(|m| m.1.layers.iter().collect())).collect();
        let shade = Field::Ao(0.1);
        let mut wanted = vec![shade.clone()];
        for l in t.mats.iter().flat_map(|m| &m.1.layers).chain(&t.over) { for f in l.fields() { f.each(&mut |x| {
            if matches!(x, Field::Ao(_) | Field::Edge(_) | Field::Cavity(_) | Field::Thin(_) | Field::Proud(_) | Field::Beside { .. }) && !matches!(x, Field::Beside { of, .. } if of.is_empty()) && !wanted.contains(x) { wanted.push(x.clone()) }
        }) } }
        let probes = bake::probes(&model, high.as_ref(), &wanted, (side / 2).max(256));
        let mut field = |f: &Field| unsafe { let c = of(&mut own, recipe_way_RField(), f); stuff_field(&mut *own, c, &kit) };
        let cwanted: Vec<CField> = wanted.iter().map(&mut field).collect();
        let cshade = field(&shade);
        let cprobes = unsafe { bake_probes(&mut *own, &cm, ch, l(&cwanted), (side / 2).max(256), threads) };
        let mut coats = |v: &Vec<Layer>| -> Vec<*const CCoat> { unsafe { let c = of(&mut own, recipe_way_RLayers(), v); let o = stuff_coats(&mut *own, c, &kit); assert_eq!(o.n, v.len()); (0..o.n).map(|i| o.p.add(i).cast_const()).collect() } };
        let some: Vec<Option<Vec<*const CCoat>>> = names.iter().map(|n| ct.mats.iter().find(|m| m.0 == *n).map(|m| coats(&m.1.layers))).collect();
        let over = coats(&ct.over);
        let mut slots: Vec<CSlot> = some.iter().map(|s| CSlot { is: s.is_some(), coats: s.as_ref().map_or(L::default(), |s| l(s)) }).collect();
        let cnames: Vec<*const c_char> = names.iter().map(|n| k.text(n)).collect();
        let deep = round == 2;
        let grain = (t.grain > 0.).then_some(y.said.density);
        let ask = paint::Ask { model: &model, high: high.as_ref(), faces: &faces, hits: &hits, side, margin: t.margin.max(4) as usize, names: names.clone(), layers, over: t.over.iter().collect(), shade: Some(shade.clone()), tile: None, worked: Vec::new(), deep, grain, last: last.clone() };
        let chits: Vec<CUnder> = hits.iter().map(|u| CUnder { t: u.t, face: u.face, n: u.n }).collect();
        let cask = CAsk { model: &cm, high: ch, faces: l(&faces), hits: l(&chits), side, margin: ask.margin, names: l(&cnames), layers: super::lm(&mut slots), over: l(&over), shaded: true, shade: cshade, tiled: false, tile: 0., worked: L::default(), deep, grained: grain.is_some(), grain: grain.unwrap_or(0.), last: clast, stop: std::ptr::null() };
        let mut out = CMem::new();
        let at = Instant::now();
        let c = unsafe { paint_all(&mut *out, &cask, cprobes, &stuffs, threads) };
        time[1] += at.elapsed().as_secs_f64();
        let at = Instant::now();
        let r = paint::paint(&ask, probes);
        time[0] += at.elapsed().as_secs_f64();
        let what = format!("{} round {round}", x.name);
        fn s<'a, T>(x: L<T>) -> &'a [T] { if x.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(x.p, x.n) } } }
        assert_eq!(r.notes, s(c.notes).iter().map(|p| unsafe { CStr::from_ptr(*p) }.to_str().unwrap().to_string()).collect::<Vec<_>>(), "{what}");
        assert_eq!(r.files.iter().map(|f| f.0 as u32).collect::<Vec<_>>(), s(c.files).iter().map(|f| f.is).collect::<Vec<_>>(), "{what}: which files");
        for ((kind, a), b) in r.files.iter().zip(s(c.files)) {
            if **a != *s(b.png) {
                let (p, q) = (paint::pixels(a).unwrap(), paint::pixels(s(b.png)).unwrap());
                let off: Vec<usize> = (0..p.1.len().min(q.1.len())).filter(|i| p.1[*i] != q.1[*i]).collect();
                let mat = |f: &u32| if *f == u32::MAX { "none".into() } else { x.mats[mesh.u32s("mat").map_or(0, |s| s[*f as usize]) as usize].clone() };
                panic!("{what}: {kind:?} differs in {} of {} pixels, first {:?}", off.len(), p.1.len(), off.first().map(|i| (i % p.0, i / p.0, p.1[*i], q.1[*i], faces.get(*i).map(mat))));
            }
            n += a.len();
        }
        assert_eq!([r.mean, r.dark, r.light].map(f32::to_bits), [c.mean, c.dark, c.light].map(f32::to_bits), "{what}: how bright");
        last = r.painted.map(Arc::new);
        if !clast.is_null() { unsafe { paint_done(clast) } }
        clast = c.painted;
    }
    if !clast.is_null() { unsafe { paint_done(clast) } }
    n
}
fn all_of(all: &[Thing], what: &str, ground: *const c_void) {
    let (mut time, mut n) = ([0.; 2], 0);
    for (i, x) in all.iter().enumerate() { n += painted(x, [2, 1][i % 2], &mut time, ground) }
    println!("{what}: {} things painted three times, {} KB of files the same; Rust {:.2} s, C {:.2} s", all.len(), n >> 10, time[0], time[1]);

}
#[test]
fn recipes_are_painted_whole_the_same() {
    for file in ["textures.star", "modelling.star", "world.star"] { let text = std::fs::read_to_string(format!("recipes/{file}")).unwrap(); all_of(&things(&text, file), file, std::ptr::null()) }
}
/// All that this part answers for, put on by hand.
const SPECIAL: &str = "
a = Asset('Chest')
a.add(solid.box((.6, .4, .35), bev=.01), 'Gilt')
a.add(solid.cyl(.08, .5, at=(.6, 0, 0)), 'Wood')
a.add(solid.box((.4, .3, .3), at=(-.7, 0, 0)), 'Brick')
a.texture({'Gilt': tex.like('gold', wear=.08).add(tex.engrave('filigree', metal='gold', size=.05, line=.002, high=1)), 'Wood': tex.like('wood'), 'Brick': tex.like('brick')}, size=512).done()
";
#[test]
fn special_surfaces_are_painted_the_same() { all_of(&things(SPECIAL, "special"), "special surfaces", std::ptr::null()) }

/// A made body with what `coats` paints on it.
fn body(text: &str, name: &str, coats: Vec<(String, art::tex::Mat)>, bodies: Option<Box<Bodies>>) -> Thing {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    let f = &e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}"))[0].figure;
    let mut t = things("a = Asset('T')\na.add(solid.box((.1, .1, .1)), 'M')\na.texture({'M': tex.like('steel')}, size=512).done()", "t").remove(0).t;
    t.mats = coats.into_iter().filter(|c| f.mats.contains(&c.0)).collect();
    println!("{name}: {} faces, {:?} of {:?}", f.mesh.faces(), t.mats.iter().map(|m| (&m.0, m.1.layers.len())).collect::<Vec<_>>(), f.mats);
    Thing { name: name.into(), mesh: f.mesh.clone(), mats: f.mats.clone(), high: None, own: 1, t, bodies, skins: Vec::new(), named: None }
}
fn beasts() -> Vec<Thing> {
    use art::rig::beast::build::BeastRecipe;
    // The first by the Rust's answers, all of them by what the C made itself.
    [("wolf", false), ("wolf", true), ("horse", true), ("dragon", true), ("lion", true), ("raptor", true), ("boar", true)].into_iter().map(|(kind, own)| {
        let mut r = BeastRecipe::of(kind).unwrap();
        r.tris = 12_000;
        let coats = hide::body(&r, &hide::Looks::default()).unwrap();
        body(&format!("f = Figure('SK_B')\nf.beast('{kind}', tris=12000)\nf.done()"), kind, coats, Some({ let mut b = Bodies::new(hide::Beast::new(&r).unwrap()); b.own = own.then(|| own::Beast::new(&r)); b }))
    }).collect()
}
#[test]
fn beasts_are_painted_the_same() { all_of(&beasts(), "beasts", std::ptr::null()) }
/// Bodies with all that can be worked into a skin and drawn on it, blood and mud over that.
fn skins(of: &[&'static str]) -> Vec<Thing> {
    of.iter().map(|made| {
        let text = format!("f = Figure('SK_M')\nf.{made}\nf.skin('scar', at='spine_03:.5@30')\nf.skin(['veins', 'warts', 'moles'], much=.8)\nf.skin('stitches', at='thigh_l:.4@90')\nf.ink('serpent', at='spine_02:.4@180', size=.2)\nf.ink(text='Mark', at='thigh_l:.5@20', color='#702010')\nf.stain('blood', at='chest', much=.7)\nf.stain('mud', at='legs')\nf.texture(tex.body(f), size=512)\nf.done()");
        // MARKS=ink: only the lines with that in them.
        let only = std::env::var("MARKS").unwrap_or_default();
        let text: String = text.lines().filter(|l| only.is_empty() || !["f.skin", "f.ink", "f.stain"].iter().any(|w| l.starts_with(w)) || l.contains(&only)).map(|l| format!("{l}\n")).collect();
        let e = Engine::default();
        let r = e.recipe("t.star", &text).unwrap_or_else(|e| panic!("{e}"));
        let mut plain = (*r).clone();
        plain.figures[0].texture = None;
        let f = e.figures(None, &plain, &[]).unwrap_or_else(|e| panic!("{e}"))[0].figure.clone();
        let of = &r.figures[0];
        let mut t = of.texture.clone().unwrap();
        let on = art::hide::skins(of, &f);
        let slot = f.mesh.u32s("mat").unwrap();
        let mat = |i: usize| &f.mats[slot[i] as usize];
        let ok = |m: Result<art::hide::marks::Marks, (art::recipe::Span, String)>| Arc::new(m.unwrap_or_else(|e| panic!("{}", e.1)));
        use art::hide::{coats, ink, marks::Marks, stain};
        let named = |m: &Marks| Arc::new(Marks::named(m.key));
        let human = of.human.as_deref();
        let mut all = vec![ok(art::hide::made(&f, &f.mesh, &f.skin, human, &of.hides, [7; 32], |i| on.contains(mat(i))))];
        let mut bare = coats::filled(&t, named(&all[0]), &on, 1);
        t = coats::filled(&t, all[0].clone(), &on, 1);
        for (k, h) in of.inks.iter().enumerate() {
            let m = ok(ink::made(&f, &f.mesh, &f.skin, human, h, [20 + k as u8; 32], |i| ink::on_it(h, mat(i), &on)));
            bare = ink::filled(&bare, h, named(&m), &on);
            t = ink::filled(&t, h, m.clone(), &on);
            all.push(m);
        }
        for (k, h) in of.stains.iter().enumerate() {
            let m = ok(stain::made(&f, &f.mesh, &f.skin, human, h, [40 + k as u8; 32], |i| stain::on_it(h, mat(i), &on)));
            bare = stain::filled(&bare, h, named(&m), &on);
            t = stain::filled(&t, h, m.clone(), &on);
            all.push(m);
        }
        for t in [&mut t, &mut bare] { t.size = 256; t.mats.retain(|c| f.mats.contains(&c.0)) }
        println!("{made}: {} faces, {:?}", f.mesh.faces(), t.mats.iter().map(|m| (&m.0, m.1.layers.len())).collect::<Vec<_>>());
        let bodies = of.beast.as_deref().map(|b| { let mut x = Bodies::new(hide::Beast::new(b).unwrap()); x.own = Some(own::Beast::new(b)); x });
        Thing { name: made.to_string(), mesh: f.mesh.clone(), mats: f.mats.clone(), high: None, own: 1, t, bodies, skins: all.iter().map(own::Skin::new).collect(), named: Some(bare) }
    }).collect()
}
#[test]
fn marked_skins_are_painted_the_same() { let mut m = CMem::new(); all_of(&skins(&["human(kind='human', age=70, tris=9000)", "human(kind='ogre', tris=9000)"]), "marked skins", super::heads::ground(&mut m)) }
#[test]
fn a_marked_beast_is_painted_the_same() { let n: usize = skins(&["beast('boar', tris=9000)"]).iter().map(|x| painted_so(x, 2, &mut [0.; 2], std::ptr::null(), 1)).sum(); println!("a marked beast: {} KB of files the same", n >> 10) }
fn people() -> Vec<Thing> {
    use art::rig::human::build::HumanRecipe;
    ["human", "orc", "goblin"].into_iter().map(|kind| {
        let r = HumanRecipe::of(kind).unwrap();
        let k = skin::Looks { skin: [0.55, 0.32, 0.22], eyes: [0.1, 0.2, 0.3], hair: [0.08, 0.05, 0.03], lips: None, brows: None, fine_brows: false, under: [0.5, 0.45, 0.4], seed: 3, rough: 0.5, stubble: 0.6, freckles: 0.7, scalp: 0.5, blush: 0.5, top: true, quilted: kind == "orc" };
        body(&format!("f = Figure('SK_P')\nf.human(kind='{kind}', tris=16000)\nf.done()"), kind, skin::body(&r, &k).unwrap(), None)
    }).collect()
}
#[test]
fn people_are_painted_the_same() { let mut m = CMem::new(); all_of(&people(), "people", super::heads::ground(&mut m)) }

/// Ornament of every place and make, on turned wood and on brick, sewn thread along a line.
#[test]
fn ornament_is_painted_the_same() {
    let mut all = Vec::new();
    for (i, more) in ["at=(0, 0, .175), across=.16, up=(0, 1, 0)", "at=(0, 0, .175), across=(.3, .1), up=(1, 0, 0), how='cut'", "along=[(-.28, .1, .176), (.1, -.1, .176), (.28, .1, .176)], wide=.03", "along=[(-.2, .1, .1), (.2, .1, .1)], wide=.03", "family='rose', how='etched'", "size=.04, how='inlaid', metal='silver'", "border=['line', 'rope'], centre='sun', line=.0002"].iter().enumerate() {
        let what = if more.starts_with("along") { "border=['line', 'beads'], line=.002, " } else if more.contains("line=") || more.contains("family") { "" } else { "'filigree', line=.002, " };
        let text = format!("a = Asset('O{i}')\na.add(solid.box((.6, .4, .35), bev=.01), 'Gilt')\na.add(solid.box((.2, .9, .1), at=(.7, 0, 0)), 'Wood')\na.add(solid.cyl(.12, .5, at=(-.6, 0, 0)), 'Brick')\na.texture({{'Gilt': tex.like('steel').add(tex.engrave({what}{more})), 'Wood': tex.like('wood'), 'Brick': tex.like('brick')}}, size=512).done()");
        all.extend(things(&text, &format!("ornament {i}")));
    }
    // Round a ball, where some of what is before a medallion is too deep or looks away.
    for across in [".34", "(.36, .2)", ".2"] { all.extend(things(&format!("a = Asset('B')\na.add(solid.ball(.2), 'Gilt')\na.texture({{'Gilt': tex.like('steel').add(tex.engrave('filigree', line=.002, at=(0, 0, .2), across={across}, up=(0, 1, 0)))}}, size=512).done()"), "a ball")) }
    // And a plate a little deeper than it goes, and one not quite so deep.
    all.extend(things("a = Asset('P')\na.add(solid.box((.06, .06, .4)), 'Gilt')\na.add(solid.box((.5, .1, .02), at=(0, .02, .08)), 'Gilt')\na.add(solid.box((.1, .5, .02), at=(0, .02, .05)), 'Gilt')\na.texture({'Gilt': tex.like('steel').add(tex.engrave('filigree', line=.002, at=(0, 0, .2), across=.2, up=(0, 1, 0)))}, size=512).done()", "plates"));
    all_of(&all, "ornament", std::ptr::null());
}
/// Every ready stuff on a few shapes, light over dark, on models with bevels baked in and without.
fn every_stuff() -> String {
    let mut text = String::new();
    for (i, some) in art::tex::mats::NAMES.chunks(6).enumerate() {
        text += &format!("a = Asset('S{i}')\n");
        let mut mats = String::new();
        for (k, name) in some.iter().enumerate() {
            let at = format!("({}, 0, 0)", k as f64 * 0.5);
            text += &match k % 3 { 0 => format!("a.add(solid.box((.4, .3, .2), at={at}, bev=.01), 'M{k}')\n"), 1 => format!("a.add(solid.ball(.15, at={at}), 'M{k}')\n"), _ => format!("a.add(solid.cyl(.1, .5, at={at}), 'M{k}')\n") };
            mats += &format!("'M{k}': tex.like('{name}'), ");
        }
        text += &format!("a.texture({{{mats}}}, size=256{}).done()\n", if i % 3 == 0 { ", light=True" } else { "" });
    }
    text
}
#[test]
fn every_ready_stuff_is_painted_the_same() { all_of(&things(&every_stuff(), "stuffs"), "every ready stuff", std::ptr::null()) }

#[repr(C)] struct CTile { name: *const c_char, size: u32, metres: f64, coats: L<CCoat>, green: u32, out: u32 }
#[repr(C)] struct CWith { stuffs: *const CStuffs, kept: *mut c_void, stop: *const u8, threads: u32 }
/// Only what of it is read here; the rest is room.
#[repr(C)] struct CMaps { size: u32, material: *const c_char, green: u32, out: u32, files: L<CPic>, more: [u64; 64] }
extern "C" { fn sheet_tile(m: *mut CMem, t: *const CTile, with: *const CWith, out: *mut CMaps) -> bool; }
#[test]
fn pictures_that_repeat_are_the_same() {
    let e = Engine::default();
    let mut tiles: Vec<art::tex::Tile> = ["textures.star", "wood.star"].iter().flat_map(|f| e.recipe(f, &std::fs::read_to_string(format!("recipes/{f}")).unwrap()).unwrap().tiles.clone()).collect();
    for x in things(&every_stuff(), "stuffs") { for (k, m) in x.t.mats.iter().enumerate() { let mut t = tiles[0].clone(); t.name = m.0.clone(); t.layers = m.1.layers.clone(); t.metres = [0.4, 1., 2.5][k % 3]; tiles.push(t) } }
    let mut n = 0;
    for (i, t) in tiles.iter_mut().enumerate() {
        t.size = [256, 128][i % 2];
        let r = art::tex::tile(t);
        let (mut m, mut k) = (CMem::new(), Kept::default());
        let kit = CKit { scans: scans(), tiles: shelf(), ground: std::ptr::null(), bodies: std::ptr::null(), marked: None, pelt: None, strew: None };
        let c = unsafe { let c = of(&mut m, recipe_way_RLayers(), &t.layers); CTile { name: k.text(&t.name), size: t.size, metres: t.metres, coats: stuff_coats(&mut *m, c, &kit), green: 0, out: if t.out == art::tex::Out::Dds { 4 } else { 0 } } };
        let stuffs = unsafe { stuff_ways(&kit) };
        let mut out: CMaps = unsafe { std::mem::zeroed() };
        assert!(unsafe { sheet_tile(&mut *m, &c, &CWith { stuffs: &stuffs, kept: std::ptr::null_mut(), stop: std::ptr::null(), threads: 2 }, &mut out) });
        let files = unsafe { std::slice::from_raw_parts(out.files.p, out.files.n) };
        assert_eq!(files.len(), r.files.len());
        for (a, b) in r.files.iter().zip(files) { assert!(a.0 as u32 == b.is && **a.1 == *unsafe { std::slice::from_raw_parts(b.png.p, b.png.n) }, "tile {i} {}: {:?}", t.name, a.0); n += b.png.n }
    }
    println!("{} tiles, {} KB the same", tiles.len(), n >> 10);
}

/// How long a painting takes, both on so many threads: the best of three.
#[test] #[ignore]
fn speed_of_whole_pictures() {
    let mut m = CMem::new();
    let ground = super::heads::ground(&mut m);
    let file = |f: &str| things(&std::fs::read_to_string(format!("recipes/{f}")).unwrap(), f);
    let ornament = |i: u32| things(&format!("a = Asset('O')\na.add(solid.box((.6, .4, .35), bev=.01), 'Gilt')\na.texture({{'Gilt': tex.like('steel').add(tex.engrave('filigree', seed={i}, line=.002))}}, size=512).done()"), "o");
    // The Rust keeps ornament it drew once for the whole program: another seed each time.
    let only = std::env::var("ONLY").unwrap_or_default();
    for (what, sets) in [("recipes", vec![file("textures.star")]), ("ready stuffs", vec![things(&every_stuff(), "s")]), ("ornament", (0..6).map(ornament).collect()), ("beasts", vec![beasts()]), ("people", vec![people()])] {
        if !what.contains(&only) { continue }
        if !only.is_empty() { for x in &sets[0] { let mut t = [0.; 2]; painted_so(x, 6, &mut t, ground, 1); painted_so(x, 6, &mut t, ground, 1); println!("    {} {:?}: {t:.3?}", x.name, x.t.mats.iter().map(|m| &m.0).collect::<Vec<_>>()) } }
        for threads in [1usize, 6] {
            let pool = rayon::ThreadPoolBuilder::new().num_threads(threads).build().unwrap();
            let mut best = [f64::MAX; 2];
            for k in 0..3 {
                let set = &sets[if sets.len() > 1 { k + if threads > 1 { 3 } else { 0 } } else { 0 }];
                let mut t = [0.; 2];
                struct Lent<'a>(&'a [Thing], *const c_void);
                unsafe impl Sync for Lent<'_> {}
                let lent = Lent(set, ground);
                pool.install(|| { let l = &lent; l.0.iter().for_each(|x| { painted_so(x, threads as u32, &mut t, l.1, 1); }) });
                for i in 0..2 { best[i] = best[i].min(t[i]) }
            }
            println!("{what}, {threads} threads: Rust {:.3} s, C {:.3} s, {:.0} %", best[0], best[1], best[1] / best[0] * 100.);
        }
    }
}
