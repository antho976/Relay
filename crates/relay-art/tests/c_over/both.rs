//! `c/over` beside the files of `src/rig` it is the C of: the same figures and numbers given to both, and each bit of what they say.

use super::mesh::c::{self, CMesh};
use super::mesh::{same, take};
use super::motion::*;
use relay_art::recipe::{Garment, Hang as HangRecipe, PanelRecipe};
use relay_art::check::{Finding, Severity};
use relay_art::rig::broken::{self, Spot, Whole};
use relay_art::rig::{advice, cover, cross, look, panel, pend, poke, rings as ring, wear::{self, Under as OnSkin}};
use relay_mesh::bvh::Bvh;
use relay_mesh::Mesh;

pub type Said = std::collections::BTreeMap<String, usize>;
type F = *const CFigure;
#[repr(C)] #[derive(Clone, Copy)] pub struct Faced { m: *const CMesh, normal: List<V3>, from: List<u32>, faces: List<u32>, tris: List<[u32; 3]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Strap { bone: u16, after: usize, outer: CBvh, rim: CBvh }
#[repr(C)] #[derive(Clone, Copy)] pub struct Worn { tris: List<[u32; 3]>, of: List<u32>, under: List<u32>, rim: List<u8>, own: List<u8>, swings: List<u8>, k: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Seen { face: u32, area: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Patch { garment: u32, deep: f32, area: f32, faces: List<Seen>, worst: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Sight { through: List<Patch>, shown: List<Seen>, behind: List<Seen> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Poke { garment: Text, through: Text, mm: f32, cm2: f32, time: f32, bone: Text, at: V3, edge: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct HungAt { part: usize, hang: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] pub struct ClothFinding { message: Text, fix: Text, bad: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct ClothSaid { points: usize, seconds: f64, settled: bool, far: [f64; 3], crossings: usize, findings: List<ClothFinding> }
#[repr(C)] #[derive(Clone, Copy)] pub struct PendOf { joint: usize, base: usize, along: V3, inner: List<V3> }
#[repr(C)] #[derive(Clone, Copy)] pub struct PendBone { joint: usize, at: P }
extern "C" {
    fn recipe_way_RPanelRecipe() -> *const c_void;
    fn recipe_way_RGarment() -> *const c_void;
    fn recipe_way_RHang() -> *const c_void;
    fn over_panel(m: M, p: *const c_void, skin: *const CMesh, worn: *const *const CMesh, many: usize, mat: u32, trim: u32, threads: u32, out: *mut CMesh, why: *mut Text) -> bool;
    fn over_faced(m: M, mesh: *const CMesh) -> Faced;
    fn over_out(m: M, mesh: *const CMesh, outer: *const CBvh, edges: List<V3>, of: List<u8>, threads: u32) -> List<u32>;
    fn over_under(m: M, on: *const Faced, cloth: *const CBvh, edges: List<V3>, came: List<f32>, side: List<f32>, threads: u32) -> List<u32>;
    fn over_strap(m: M, bone: u16, after: usize, outer: List<[V3; 3]>, rim: List<V3>, threads: u32) -> Strap;
    fn over_strapped(m: M, at: List<V3>, of: List<usize>, skin: List<CHang>, f: F, k: f32, plates: List<Strap>, threads: u32) -> List<u8>;
    fn over_free(cloth: *const CBvh, p: V3f, out: V3f, k: f32) -> u32;
    fn over_mail(c: *const c_void, plates: usize) -> bool;
    fn over_rings(m: M, mesh: *const CMesh, out: f32, rings: *mut CMesh) -> bool;
    fn over_lit(m: M, mesh: *mut CMesh);
    fn seem_side(i: usize) -> [V3; 3];
    fn seem_worn(m: M, f: F, out: *mut Worn, threads: u32) -> bool;
    fn seem_from(m: M, w: *const Worn, at: List<V3>, side: *const [V3; 3], peel: bool) -> Sight;
    fn seem_beside(m: M, w: *const Worn) -> List<[u32; 3]>;
    fn seem_first(w: *const Worn, garment: u32) -> usize;
    fn seem_ends(m: M, at: List<V3>, own: List<[u32; 3]>, k: f32, threads: u32) -> List<[u32; 2]>;
    fn poke_all(m: M, f: F, c: *const CClip, threads: u32) -> List<Poke>;
    fn poke_buried(m: M, f: F, clips: *const CClip, many: usize, threads: u32) -> List<u32>;
    fn poke_stops(m: M, n: usize) -> List<usize>;
    fn poke_bare(m: M, f: F, w: *const Worn, sides: *const [V3; 3], many: usize, at: List<V3>) -> f32;
    fn cross_shawl(along: List<RText>, long: f64) -> bool;
    fn cross_hung(m: M, f: F, hung: *const HungAt, many: usize, out: *mut ClothSaid, threads: u32) -> bool;
    fn pend_swung(m: M, f: F, hung: List<PendOf>, threads: u32) -> List<List<PendBone>>;
    fn pend_onto(s: *const List<List<PendBone>>, clips: List<CClip>);
    fn advice_hows(m: M, f: F) -> List<u32>;
    fn advice_how(m: M, f: F, name: Text) -> u32;
    fn advice_room(m: M, h: u32, name: Text) -> Text;
    fn advice_torn(m: M, h: u32, twisted: bool) -> Text;
    fn advice_skin(m: M, twisted: bool, more: Text) -> Text;
    fn broken_whole(m: M, f: F, threads: u32) -> CWhole;
    fn broken_drawn(m: M, w: *const CWhole, at: List<V3>) -> List<f32>;
    fn broken_folded(m: M, w: *const CWhole, at: List<V3>) -> List<u8>;
    fn broken_marks(m: M, w: *const CWhole, at: List<V3>, drawn: List<f32>) -> List<u8>;
    fn broken_picture(m: M, tris: List<[u32; 3]>, at: List<V3>, view: usize, px: f32) -> CPicture;
    fn broken_seen(m: M, w: *const CWhole, at: List<V3>, frame: usize, threads: u32) -> List<CSpot>;
    fn broken_still(m: M, w: *const CWhole, threads: u32) -> List<CSpot>;
    fn broken_times(m: M, f: F, c: *const CClip) -> List<usize>;
    fn broken_check(m: M, w: *const CWhole, c: *const CClip, threads: u32) -> List<CSpot>;
    fn broken_finding(m: M, w: *const CWhole, s: *const CSpot, c: *const CClip, poses: usize) -> CFinding;
    fn broken_all(m: M, f: F, moving: *mut List<List<CFinding>>, threads: u32) -> List<CFinding>;
    fn broken_one(m: M, f: F, c: *const CClip, threads: u32) -> List<CFinding>;
    fn broken_posed(m: M, f: F, c: *const CClip, time: f32, threads: u32) -> List<Text>;
    fn broken_with(m: M, own: *mut List<CFinding>, found: List<CFinding>);
    fn broken_sort(m: M, own: *mut List<CFinding>);
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CSeam { v: [[u32; 2]; 2] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLock { piece: u32, points: List<u32>, long: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CWhole {
    f: F, k: f32, px: f32, tris: List<[u32; 3]>, part: List<u32>, layer: List<u32>, over: List<u32>, piece: List<u32>, flat: List<V3>, level: List<[u32; 2]>,
    leafy: List<u8>, inside: List<u8>, hem: List<u8>, thin: List<u8>, shown: List<u8>, sides: List<u8>, seams: List<CSeam>, garments: u32, hows: List<u32>, locks: List<CLock>,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CPicture { w: usize, h: usize, px: f32, id: List<u32>, z: List<f32> }
#[repr(C)] #[derive(Clone, Copy, Debug)] pub struct CSpot { kind: u32, cm2: f32, face: usize, layer: u32, view: usize, frame: usize, often: usize, times: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFinding { check: Text, error: bool, message: Text, fix: Text, of: List<Text> }
type Told = (String, bool, String, String, Vec<String>);
fn told(l: &[Finding]) -> Vec<Told> { l.iter().map(|f| (f.check.to_string(), f.severity == Severity::Error, f.message.clone(), f.fix.clone(), f.of.clone())).collect() }
fn c_told(l: &[CFinding]) -> Vec<Told> { l.iter().map(|f| (text(f.check), f.error, text(f.message), text(f.fix), f.of.get().iter().map(|t| text(*t)).collect())).collect() }
fn spots(l: &[Spot]) -> Vec<[u64; 8]> { l.iter().map(|s| [s.kind as u64, b(s.cm2) as u64, s.face as u64, s.layer as u64, s.view.unwrap_or(10) as u64, s.frame as u64, s.often as u64, b(s.times) as u64]).collect() }
fn c_spots(l: &[CSpot]) -> Vec<[u64; 8]> { l.iter().map(|s| [s.kind as u64, b(s.cm2) as u64, s.face as u64, s.layer as u64, s.view as u64, s.frame as u64, s.often as u64, b(s.times) as u64]).collect() }
fn how_of(h: &advice::How) -> u32 { *h as u32 }
/// What is broken in a body: as it is, in poses no body stands in, its mesh torn into more pieces, a piece put in the air, its parts called other names.
pub fn breaks(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    for i in 0..times + 1 {
        let mut f = f.clone();
        if i > 0 {
            f.clips = f.clips.iter().map(|c| stirred_clip(c, r)).collect();
            f.parts.iter_mut().for_each(|p| if r.below(3) == 0 { *p = ["Strap", "a Belt", "beard", "", "Hair of \"it\"", "\u{212a}nit", "Brow"][r.below(7)].into() });
            if r.below(2) == 0 { f.parts.truncate(1) }
            let mut m = f.mesh.clone();
            let verts = m.vertices();
            // Triangles taken out, and some moved off with points of their own.
            let mut at = m.positions.to_vec();
            let mut corners = m.corner_verts.to_vec();
            let mut skin = f.skin.clone();
            let mut whose: Vec<u32> = (0..verts as u32).collect();
            let away = [0.05, 0.3, 0.0005][r.below(3)];
            for _ in 0..r.below(30) { let t = r.below(m.faces()); let long = 1 + r.below(20); for t in t..(t + long).min(m.faces()) { for c in t * 3..t * 3 + 3 { let v = corners[c] as usize; if v >= verts { continue } at.push(add(at[v], [away, 0., 0.])); skin.push(skin[v]); whose.push(v as u32); corners[c] = at.len() as u32 - 1 } } }
            if m.corner_verts.len() == m.faces() * 3 && f.morphs.is_empty() { m.positions = at.into(); m.corner_verts = corners.into(); for l in &mut m.layers { if l.domain as u32 == 0 { l.data = l.data.gather(&whose) } } f.mesh = m; f.skin = skin }
            for _ in 0..r.below(40) { let v = r.below(f.skin.len()); let j = r.below(f.joints.len()); f.skin[v][0].0 = j as u16 }
        }
        let f = &f;
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = whole(m, &mut keep, f);
        let label = format!("{what}: {i}");
        let threads = 1 + (i % 2) as u32;
        first_diff(&format!("{label}: hows"), &advice::hows(f).iter().map(how_of).collect::<Vec<_>>(), unsafe { advice_hows(m, &cf) }.get());
        for name in f.parts.iter().chain(&f.mats).chain(&f.named).chain([&"nothing".to_string()]) { assert_eq!(how_of(&advice::how(f, name)), unsafe { advice_how(m, &cf, keep.text(name)) }, "{label}: {name}") }
        for h in [advice::How::Plate, advice::How::Skin, advice::How::Cloth, advice::How::Skirt, advice::How::Swings, advice::How::Other] {
            let t = i % 2 == 0;
            assert_eq!(advice::room(h, "a \"b\""), text(unsafe { advice_room(m, h as u32, keep.text("a \"b\"")) }));
            assert_eq!(advice::torn(h, t), text(unsafe { advice_torn(m, h as u32, t) }));
            assert_eq!(advice::skin(t, "more, "), text(unsafe { advice_skin(m, t, keep.text("more, ")) }));
        }
        // Whole figures are handed in without their hair, which a part that is called so is.
        let bald = whole(m, &mut keep, &f.unhaired());
        let (a, w) = (Whole::new(f), unsafe { broken_whole(m, &cf, threads) });
        assert_eq!((b(a.k), b(a.px), a.garments), (b(w.k), b(w.px), w.garments), "{label}");
        let flags = |v: &[bool]| v.iter().map(|x| *x as u8).collect::<Vec<_>>();
        let set = |v: &[u32]| { let mut o = vec![0u8; a.tris.len()]; v.iter().for_each(|p| o[*p as usize] = 1); o };
        first_diff(&format!("{label}: layer"), &a.layer, w.layer.get());
        first_diff(&format!("{label}: piece"), &a.piece, w.piece.get());
        first_diff(&format!("{label}: over"), &a.over, w.over.get());
        first_diff(&format!("{label}: flat"), &a.flat.iter().map(|x| b3(*x)).collect::<Vec<_>>(), &w.flat.get().iter().map(|x| b3(*x)).collect::<Vec<_>>());
        first_diff(&format!("{label}: level"), &a.level, w.level.get());
        first_diff(&format!("{label}: leafy"), &flags(&a.leafy), w.leafy.get());
        first_diff(&format!("{label}: inside"), &flags(&a.inside), w.inside.get());
        first_diff(&format!("{label}: hem"), &flags(&a.hem), w.hem.get());
        first_diff(&format!("{label}: thin"), &set(&a.thin), w.thin.get());
        first_diff(&format!("{label}: shown"), &set(&a.shown), w.shown.get());
        first_diff(&format!("{label}: seams"), &a.seams, &w.seams.get().iter().map(|s| s.v).collect::<Vec<_>>());
        first_diff(&format!("{label}: locks"), &a.locks.iter().map(|l| (l.0, l.1.clone(), b(l.2))).collect::<Vec<_>>(), &w.locks.get().iter().map(|l| (l.piece, l.points.get().to_vec(), b(l.long))).collect::<Vec<_>>());
        *said.entry("covered faces".into()).or_default() += a.over.iter().filter(|x| **x > 0).count();
        *said.entry("seams".into()).or_default() += a.seams.len();
        *said.entry("locks".into()).or_default() += a.locks.len();
        let at = f.posed(&any_pose(f, r), &[]);
        let ca = keep.list(at.clone());
        let bits = |v: &[f32]| v.iter().map(|x| b(*x)).collect::<Vec<_>>();
        let (drawn, cd) = (a.drawn(&at), unsafe { broken_drawn(m, &w, ca) });
        first_diff(&format!("{label}: drawn"), &bits(&drawn), &bits(cd.get()));
        first_diff(&format!("{label}: folded"), &a.folded(&at), unsafe { broken_folded(m, &w, ca) }.get());
        first_diff(&format!("{label}: marks"), &broken::marks(&a, &at, &drawn), unsafe { broken_marks(m, &w, ca, cd) }.get());
        for v in 0..10 {
            let (x, y) = (broken::picture(&a.tris, &at, broken::VIEWS[v], a.px), unsafe { broken_picture(m, w.tris, ca, v, w.px) });
            assert_eq!((x.w, x.h), (y.w, y.h), "{label}: view {v}");
            first_diff(&format!("{label}: picture {v}"), &x.id, y.id.get());
            first_diff(&format!("{label}: depth {v}"), &bits(&x.z), &bits(y.z.get()));
            n += x.id.iter().filter(|i| **i > 0).count();
        }
        first_diff(&format!("{label}: seen"), &spots(&broken::seen(&a, &at, 7)), &c_spots(unsafe { broken_seen(m, &w, ca, 7, threads) }.get()));
        first_diff(&format!("{label}: still"), &spots(&broken::still(&a)), &c_spots(unsafe { broken_still(m, &w, threads) }.get()));
        for (k, c) in std::iter::once(None).chain(f.clips.iter().map(Some)).enumerate() {
            let cc = if k == 0 { null() } else { unsafe { cf.clips.p.add(k - 1) as *const CClip } };
            if let Some(c) = c { assert_eq!(broken::times(f, c), unsafe { broken_times(m, &cf, cc) }.get()) }
            let (x, y) = (broken::check(&a, c), unsafe { broken_check(m, &w, cc, threads) });
            let which = c.map_or("rest", |c| &c.name);
            first_diff(&format!("{label}: {which}"), &spots(&x), &c_spots(y.get()));
            for (s, t) in x.iter().zip(y.get()) {
                let z = c_told(&[unsafe { broken_finding(m, &w, t, cc, 3) }]);
                assert_eq!(told(&[a.finding(s, c, 3)]), z, "{label}: {which}");
                *said.entry(format!("{:?}", s.kind)).or_default() += 1;
            }
            n += x.len();
            let time = r.f() * 2.;
            assert_eq!(broken::posed(f, c, time), unsafe { broken_posed(m, &bald, if k == 0 { null() } else { bald.clips.p.add(k - 1) as *const CClip }, time, threads) }.get().iter().map(|t| text(*t)).collect::<Vec<_>>(), "{label}: {which}: posed");
        }
        if i == 0 {
            let (x, mut moving) = (broken::all(f), List { p: null_mut(), n: 0, cap: 0 });
            let y = unsafe { broken_all(m, &bald, &mut moving, 2) };
            assert_eq!(told(&x.0), c_told(y.get()), "{label}: all");
            for (k, (x, y)) in x.1.iter().zip(moving.get()).enumerate() { assert_eq!(told(x), c_told(y.get()), "{label}: all of {k}"); *said.entry("told".into()).or_default() += x.len() }
            assert_eq!(x.1.len(), moving.n);
            if let Some(c) = f.clips.first() { assert_eq!(told(&broken::one(f, c)), c_told(unsafe { broken_one(m, &bald, bald.clips.p, 1) }.get())) }
        }
    }
    n
}
pub fn joins(r: &mut Rng, times: usize) -> usize {
    let checks = ["torn", "shows", "poke", "loose", "weights", "other", "plate", "ground"];
    for i in 0..times {
        let any = |r: &mut Rng| -> Vec<Finding> { (0..r.below(7)).map(|k| Finding { check: checks[r.below(8)], severity: if r.below(2) == 0 { Severity::Error } else { Severity::Warning }, message: format!("m{k}"), fix: String::new(), of: (0..r.below(4)).map(|_| ["a", "b"][r.below(2)].to_string()).collect(), at: None }).collect() };
        let (mut own, found) = (any(r), any(r));
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut give = |l: &[Finding]| { let l = l.iter().map(|f| CFinding { check: keep.text(f.check), error: f.severity == Severity::Error, message: keep.text(&f.message), fix: keep.text(&f.fix), of: { let t = f.of.iter().map(|t| keep.text(t)).collect(); keep.list(t) } }).collect::<Vec<_>>(); keep.list(l) };
        let (mut co, cf) = (give(&own), give(&found));
        broken::with(&mut own, found);
        unsafe { broken_with(m, &mut co, cf) }
        assert_eq!(told(&own), c_told(co.get()), "{i}");
    }
    times
}
fn first_diff<T: PartialEq + std::fmt::Debug>(what: &str, a: &[T], c: &[T]) {
    if a != c { let i = a.iter().zip(c).position(|(a, c)| a != c); panic!("{what}: {} and {} long, first apart {i:?}: {:?} and {:?}", a.len(), c.len(), i.map(|i| &a[i]), i.map(|i| &c[i])) }
}

/// One panel of a recipe, as it is and changed, on a body and on what is worn there.
pub fn panel(what: &str, p: &PanelRecipe, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    let suit = { let (g, u) = (rig::globals(&f.joints, &f.rest()), OnSkin { mesh: &f.mesh, skin: &f.skin }); let s = wear::inside(f, &g, &u, &wear::clothed(f, &["spine".to_string(), "pelvis".into(), "upperarm".into(), "thigh:.5".into()]).unwrap()); wear::cut(&u, &s, 0.008, 2) };
    for i in 0..times {
        let mut p = p.clone();
        if i > 0 {
            let a = |r: &mut Rng, a: f64, b: f64| a + (b - a) * r.f() as f64;
            p.rim = [0., p.rim, a(r, 0.001, 0.012)][r.below(3)]; p.thick = a(r, 0., 0.008); p.stiff = [0., 1., a(r, -0.2, 1.2)][r.below(3)]; p.out = a(r, 0., 0.01); p.fine = a(r, 0.004, 0.02);
            if p.along.is_some() { p.along = Some(a(r, 0.002, 0.04)) } else { p.inset = a(r, -0.004, 0.01) }
        }
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let (skin, cloth) = (keep.mesh(&f.mesh), keep.mesh(&suit));
        let worn: Vec<&Mesh> = if i % 2 == 0 { vec![&suit] } else { vec![] };
        let cw = [&raw const cloth];
        let cp = read(m, &mut keep, unsafe { recipe_way_RPanelRecipe() }, &p);
        let (mut out, mut why) = (unsafe { std::mem::zeroed::<CMesh>() }, null());
        let a = panel::make(&p, &OnSkin { mesh: &f.mesh, skin: &f.skin }, &worn, 3, 5);
        let ok = unsafe { over_panel(m, cp, &skin, cw.as_ptr(), worn.len(), 3, 5, 1 + (i % 2) as u32, &mut out, &mut why) };
        let label = format!("{what}: {i}: rim {} thick {} stiff {} out {} fine {} inset {} along {:?}", p.rim, p.thick, p.stiff, p.out, p.fine, p.inset, p.along);
        match a {
            Ok(a) => { assert!(ok, "{label}: {}", text(why)); same(&label, &a, &take(&out)); n += a.vertices() + a.faces(); *said.entry("made".into()).or_default() += 1 }
            Err(e) => { assert!(!ok, "{label}: it went, {e}"); assert_eq!(e, text(why), "{label}"); *said.entry(e.split(':').next().unwrap().chars().take(40).collect()).or_default() += 1 }
        }
    }
    n
}
/// The outer side of each garment of a dressed body, as triangles, and the ends of it.
fn garments(f: &Figure) -> Vec<(u32, Vec<[V3; 3]>, Vec<V3>)> {
    let Some(worn) = f.mesh.u32s("worn") else { return Vec::new() };
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let most = worn.iter().filter(|w| **w % 2 == 0).max().copied().unwrap_or(0) / 2;
    (1..=most).filter_map(|g| {
        let own: Vec<[u32; 3]> = tris.iter().zip(worn).filter(|x| *x.1 == g * 2).map(|x| *x.0).collect();
        let edges: Vec<V3> = wear::hems(&own).iter().map(|e| f.mesh.positions[e.0 as usize]).collect();
        (!own.is_empty()).then(|| (g, own.iter().map(|t| t.map(|v| f.mesh.positions[v as usize])).collect(), edges))
    }).collect()
}
pub fn covers(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    let bodies = [&f.mesh].into_iter().chain(f.bare.iter().map(|b| &b.mesh));
    for body in bodies { for (g, outer, edges) in garments(f) { for i in 0..times {
        // Some of it come out through what is over it, as far as its two bounds are, and further.
        let mut moved = body.clone();
        if i > 0 {
            let (n, mut at) = (rig::smooth_normals(body), body.positions.to_vec());
            for _ in 0..40 {
                let (mid, far, by) = (at[r.below(at.len())], 0.02 + r.f() * 0.08, r.f() * 0.05);
                // Some of it facing back at what it came through, as a sleeve beside a vest does.
                if r.below(2) == 0 { let c = std::sync::Arc::make_mut(&mut moved.corner_verts); for t in c.as_chunks_mut::<3>().0 { if len(sub(body.positions[t[0] as usize], mid)) < far { t.swap(1, 2) } } }
                for v in 0..at.len() { if len(sub(body.positions[v], mid)) < far { at[v] = add(body.positions[v], add(mul(n[v], by), mul(r.v(), 0.006))) } }
            }
            moved.positions = at.into();
        }
        let body = &moved;
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cb = keep.mesh(body);
        let (tree, ce) = (Bvh::new(outer.clone()), keep.list(edges.clone()));
        let ct = unsafe { c::bvh_new(m, keep.list(outer.clone()), 1) };
        let (faces, worn) = (body.faces(), body.u32s("worn"));
        let side: Vec<f32> = (0..faces).map(|t| if worn.is_some_and(|w| w[t] / 2 >= g) || i > 0 && r.below(20) == 0 { 0. } else if worn.is_some_and(|w| w[t] % 2 == 1) { -1. } else { 1. }).collect();
        let came: Vec<f32> = (0..faces).map(|_| if i == 0 { cover::CAME } else { [0., 0.008, 0.02][r.below(3)] }).collect();
        let on = cover::Faced::new(body);
        let con = unsafe { over_faced(m, &cb) };
        let a = cover::under(&on, &tree, &edges, &|t| came[t], &|t| (side[t] != 0.).then_some(side[t]));
        let c = unsafe { over_under(m, &con, &ct, ce, keep.list(came.clone()), keep.list(side.clone()), 1 + (i % 2) as u32) };
        let label = format!("{what}: garment {g}, {i}");
        first_diff(&format!("{label}: under"), &a.iter().map(|t| *t as u32).collect::<Vec<_>>(), c.get());
        *said.entry("under".into()).or_default() += a.len();
        let of: Vec<bool> = side.iter().map(|s| *s != 0.).collect();
        let b = cover::out(body, &tree, &edges, &|t| of[t]);
        let c = unsafe { over_out(m, &cb, &ct, ce, keep.list(of.iter().map(|x| *x as u8).collect()), 1 + (i % 2) as u32) };
        first_diff(&format!("{label}: out"), &b.iter().map(|t| *t as u32).collect::<Vec<_>>(), c.get());
        *said.entry("out".into()).or_default() += b.len();
        for _ in 0..200 {
            let v = r.below(body.vertices());
            let (p, o, k) = (add(body.positions[v], mul(r.v(), 0.02)), unit(r.v()), [1., 0.5][r.below(2)]);
            let a = rig::make::free(&tree, p, o, k).fold(0u32, |s, i| s | 1 << i);
            assert_eq!(a, unsafe { over_free(&ct, V3f(p), V3f(o), k) }, "{label}: free");
            assert_eq!(rig::make::closed(&tree, p, o, k), a.count_ones() < 2);
        }
        n += a.len() + b.len() + 200;
    } } }
    n
}
/// Weights under plates: those of the figure where it has any, and pieces of its skin moved out over bones of all kinds.
pub fn straps(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    let normal = rig::smooth_normals(&f.mesh);
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    for i in 0..times {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = keep.figure(f);
        let k = [1., 0.7, 1.4][r.below(3)];
        let (mut a, mut cs) = (Vec::new(), Vec::new());
        for _ in 0..if i == 0 { 1 } else { 1 + r.below(5) } {
            // A patch of the skin round a point, its rim the hems of it.
            let v = r.below(f.mesh.vertices());
            let (at, wide, off) = (f.mesh.positions[v], 0.04 + r.f() * 0.16, 0.004 + r.f() * 0.03);
            let own: Vec<[u32; 3]> = tris.iter().filter(|t| t.iter().all(|v| len(sub(f.mesh.positions[*v as usize], at)) < wide)).copied().collect();
            if own.is_empty() { continue }
            let p = |v: u32| add(f.mesh.positions[v as usize], mul(normal[v as usize], off));
            let (outer, rim): (Vec<[V3; 3]>, Vec<V3>) = (own.iter().map(|t| t.map(p)).collect(), wear::hems(&own).iter().map(|e| p(e.0)).collect());
            let (bone, after) = (f.skin[v][0].0, r.below(3));
            cs.push(unsafe { over_strap(m, bone, after, keep.list(outer.clone()), keep.list(rim.clone()), 1) });
            a.push(cover::Strap::new(bone, after, &outer, &rim));
        }
        let of: Vec<Option<usize>> = (0..f.mesh.vertices()).map(|_| (r.below(10) > 0).then(|| r.below(3))).collect();
        let mut skin = f.skin.clone();
        let ck = keep.list(skin.iter().map(hang).collect::<Vec<_>>());
        let gone = cover::strapped(&f.mesh.positions, &|v| of[v], &mut skin, f, k, &a);
        let c = unsafe { over_strapped(m, keep.list(f.mesh.positions.to_vec()), keep.list(of.iter().map(|x| x.unwrap_or(usize::MAX)).collect()), ck, &cf, k, keep.list(cs), 1 + (i % 2) as u32) };
        first_diff(&format!("{what}: {i}: gone"), &gone.iter().map(|g| *g as u8).collect::<Vec<_>>(), c.get());
        first_diff(&format!("{what}: {i}: weights"), &skin.iter().map(|h| hang_bits(&hang(h))).collect::<Vec<_>>(), &ck.get().iter().map(hang_bits).collect::<Vec<_>>());
        *said.entry("gone".into()).or_default() += gone.iter().filter(|g| **g).count();
        *said.entry("moved".into()).or_default() += skin.iter().zip(&f.skin).filter(|(a, b)| a != b).count();
        n += skin.len();
    }
    n
}
pub fn names(r: &mut Rng) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    for mat in ["Mail", "chainmail", "CHAIN", "Steel", "", "mai", "Émail", "M a i l", "xxmailxx"] { for rings in [None, Some(true), Some(false)] { for plates in [0, 8, 9] {
        let g = Garment { mat: mat.into(), bones: vec!["spine".into()], out: r.f() as f64, soft: 1, hide: true, creases: None, rings, span: Default::default() };
        let c = read(m, &mut keep, unsafe { recipe_way_RGarment() }, &g);
        assert_eq!(ring::wanted(&g, plates), unsafe { over_mail(c, plates) }, "{mat} {rings:?} {plates}");
    } } }
    81
}
pub fn rings(what: &str, w: &Garment, f: &Figure, r: &mut Rng, times: usize) -> usize {
    let (g, u) = (rig::globals(&f.joints, &f.rest()), OnSkin { mesh: &f.mesh, skin: &f.skin });
    let s = wear::inside(f, &g, &u, &wear::clothed(f, &w.bones).unwrap());
    let mut n = 0;
    for i in 0..times {
        let out = if i == 0 { w.out as f32 } else { 0.001 + r.f() * 0.02 };
        let mut sheet = wear::cut(&u, &s, out, w.soft);
        if i == 3 { let k: Vec<[u32; 3]> = sheet.tris().filter(|_| r.below(60) > 0).collect(); sheet = Mesh::from_triangles(sheet.positions.to_vec(), &k) }
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let (cs, mut c) = (keep.mesh(&sheet), unsafe { std::mem::zeroed::<CMesh>() });
        let (a, ok) = (ring::of(&sheet, out), unsafe { over_rings(m, &cs, out, &mut c) });
        assert_eq!(a.is_some(), ok, "{what}: {i}");
        let Some(a) = a else { continue };
        same(&format!("{what}: {i}"), &a, &take(&c));
        n += a.vertices();
        unsafe { over_lit(m, &mut c) }
        same(&format!("{what}: {i}: lit"), &ring::lit(a), &take(&c));
    }
    n
}
/// How the C has the figure, its clips with all that is said of them.
fn whole(m: M, keep: &mut Keep, f: &Figure) -> CFigure {
    let mut c = keep.figure(f);
    let clips = f.clips.iter().map(|c| said_full(m, keep, c)).collect();
    c.clips = keep.list(clips);
    c
}
fn seen_bits(v: &List<Seen>) -> Vec<(u32, u32)> { v.get().iter().map(|s| (s.face, b(s.area))).collect() }
fn sight_bits(v: &[(u32, f32)]) -> Vec<(u32, u32)> { v.iter().map(|s| (s.0, b(s.1))).collect() }
/// A pose of one of its clips, or one no body stands in.
fn any_pose(f: &Figure, r: &mut Rng) -> Vec<Trs> {
    let mut p = if f.clips.is_empty() { f.rest() } else { let c = &f.clips[r.below(f.clips.len())]; c.frames[r.below(c.frames.len())].clone() };
    for _ in 0..r.below(6) { let j = r.below(p.len()); p[j].r = math::norm(math::qmul(math::slerp(math::STILL, r.trs().r, 0.25), p[j].r)) }
    p
}
pub fn looks(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let cf = keep.figure(f);
    let sides = look::sides();
    for (i, s) in sides.iter().enumerate() { assert_eq!(s.map(b3), unsafe { seem_side(i) }.map(b3), "side {i}") }
    let mut w: Worn = unsafe { std::mem::zeroed() };
    let (a, ok) = (look::Worn::new(f), unsafe { seem_worn(m, &cf, &mut w, 2) });
    assert_eq!(a.is_some(), ok, "{what}");
    let Some(a) = a else { return 0 };
    let flags = |v: &[bool]| v.iter().map(|x| *x as u8).collect::<Vec<_>>();
    first_diff(&format!("{what}: of"), &a.of, w.of.get());
    first_diff(&format!("{what}: swings"), &flags(&a.swings), w.swings.get());
    first_diff(&format!("{what}: rim"), &flags(&a.rim), w.rim.get());
    first_diff(&format!("{what}: under"), &a.under, w.under.get());
    first_diff(&format!("{what}: own"), &flags(&a.own), w.own.get());
    assert_eq!(b(a.k), b(w.k));
    first_diff(&format!("{what}: beside"), &a.beside(), unsafe { seem_beside(m, &w) }.get());
    for g in 0..a.swings.len() as u32 + 1 { assert_eq!(a.first(g).unwrap_or(usize::MAX), unsafe { seem_first(&w, g) }) }
    let own: Vec<[u32; 3]> = a.tris.iter().filter(|_| r.below(4) > 0).copied().collect();
    first_diff(&format!("{what}: ends"), &look::ends(&f.mesh.positions, &own, 0.8), unsafe { seem_ends(m, keep.list(f.mesh.positions.to_vec()), keep.list(own.clone()), 0.8, 2) }.get());
    let mut n = a.tris.len() * 6;
    for i in 0..times {
        let pose = any_pose(f, r);
        let at = f.posed(&pose, &[]);
        let ca = keep.list(at.clone());
        for (q, s) in sides.iter().enumerate() {
            let peel = (q + i) % 2 == 0;
            let x = if peel { a.peeled(&at, s) } else { a.from(&at, s) };
            let c = unsafe { seem_from(m, &w, ca, s, peel) };
            let label = format!("{what}: {i}, side {q}");
            first_diff(&format!("{label}: shown"), &sight_bits(&x.shown), &seen_bits(&c.shown));
            first_diff(&format!("{label}: behind"), &sight_bits(&x.behind), &seen_bits(&c.behind));
            first_diff(&format!("{label}: through"), &x.through.iter().map(|p| (p.garment, b(p.deep), b(p.area), sight_bits(&p.faces), p.worst)).collect::<Vec<_>>(), &c.through.get().iter().map(|p| (p.garment, b(p.deep), b(p.area), seen_bits(&p.faces), p.worst)).collect::<Vec<_>>());
            *said.entry("through".into()).or_default() += x.through.len();
            *said.entry("behind".into()).or_default() += x.behind.len();
            n += x.shown.len() + x.behind.len();
        }
        let bare = poke::bare(f, &a, &sides, &at);
        assert_eq!(b(bare + 0.), b(unsafe { poke_bare(m, &cf, &w, sides.as_ptr(), sides.len(), ca) } + 0.), "{what}: {i}: bare");
        if bare > 0. { *said.entry("bare".into()).or_default() += 1 }
    }
    n
}
/// A clip stirred, so that more comes through.
fn stirred_clip(c: &Clip, r: &mut Rng) -> Clip {
    let mut c = c.clone();
    let turns: Vec<(usize, math::Q)> = (0..r.below(8)).map(|_| (r.below(c.frames[0].len()), math::slerp(math::STILL, r.trs().r, 0.2))).collect();
    for p in &mut c.frames { for (j, q) in &turns { p[*j].r = math::norm(math::qmul(*q, p[*j].r)) } }
    c
}
pub fn pokes(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    for i in 0..times {
        let mut f = f.clone();
        if i > 0 { let c = f.clips.iter().map(|c| stirred_clip(c, r)).collect(); f.clips = c }
        let f = &f;
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = whole(m, &mut keep, f);
        for (c, k) in f.clips.iter().zip(cf.clips.get()) {
            let label = format!("{what}: {i}: {}", c.name);
            let (a, p) = (poke::pokes(f, c), unsafe { poke_all(m, &cf, k, 1 + (i % 2) as u32) });
            first_diff(&label, &a.iter().map(|p| (p.garment.clone(), p.through.clone(), [p.mm, p.cm2, p.time, p.edge].map(b), p.bone.clone(), b3(p.at))).collect::<Vec<_>>(), &p.get().iter().map(|p| (text(p.garment), text(p.through), [p.mm, p.cm2, p.time, p.edge].map(b), text(p.bone), b3(p.at))).collect::<Vec<_>>());
            for p in &a { *said.entry(format!("{} through {}", p.through, p.garment)).or_default() += 1 }
            n += a.len();
            assert_eq!(poke::stops(c.frames.len()), unsafe { poke_stops(m, c.frames.len()) }.get());
        }
        let (a, c) = (poke::buried(f, &f.clips), unsafe { poke_buried(m, &cf, cf.clips.p, cf.clips.n, 2) });
        first_diff(&format!("{what}: buried"), &a.iter().map(|t| *t as u32).collect::<Vec<_>>(), c.get());
        *said.entry("buried".into()).or_default() += a.len();
        n += a.len();
    }
    n
}
pub fn shawls(r: &mut Rng, times: usize) -> usize {
    let mut keep = Keep::default();
    let words = ["upperarm_l", "UpperArm_r:.5", "hand", "neck_01", "spine_05@150", "head", "pelvis", "", "clav", "clavicle_l", "nec"];
    let mut yes = 0;
    for _ in 0..times {
        let all: Vec<String> = (0..r.below(6)).map(|_| words[r.below(words.len())].to_string()).collect();
        let long = [0.4, 0.8, 0.79, 2.][r.below(4)];
        let l = all.iter().map(|t| RText { p: keep.text(t), n: t.len() }).collect();
        let a = cross::shawl(&all, long);
        assert_eq!(a, unsafe { cross_shawl(keep.list(l), long) }, "{all:?} {long}");
        yes += a as usize;
    }
    assert!(yes > 20);
    times
}
pub fn crossings(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    for i in 0..times {
        let mut f = f.clone();
        if i > 0 { let c = f.clips.iter().map(|c| stirred_clip(c, r)).collect(); f.clips = c }
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = whole(m, &mut keep, &f);
        // Every part of it as if it had been hung.
        let along = |s: &[&str]| s.iter().map(|s| s.to_string()).collect::<Vec<_>>();
        let hangs: Vec<(usize, HangRecipe)> = (0..f.parts.len() + 1).map(|k| (k, HangRecipe { w: 0., h: [0.42, 1.2][r.below(2)], along: if r.below(3) > 0 { along(&["upperarm_l", "neck_01@180", "upperarm_r"]) } else { along(&["spine_05", "spine_04"]) }, face: None, flare: 0. })).collect();
        let given: Vec<(usize, &HangRecipe)> = hangs.iter().map(|(k, h)| (*k, h)).collect();
        let ch: Vec<HungAt> = hangs.iter().map(|(k, h)| HungAt { part: *k, hang: read(m, &mut keep, unsafe { recipe_way_RHang() }, h) }).collect();
        let (a, mut out) = (cross::hung(&f, &given), unsafe { std::mem::zeroed::<ClothSaid>() });
        let ok = unsafe { cross_hung(m, &cf, ch.as_ptr(), ch.len(), &mut out, 1 + (i % 2) as u32) };
        assert_eq!(a.is_some(), ok, "{what}: {i}");
        let a = a.map_or(Vec::new(), |a| a.findings);
        first_diff(&format!("{what}: {i}"), &a.iter().map(|f| (f.message.clone(), f.fix.clone(), f.bad)).collect::<Vec<_>>(), &out.findings.get().iter().map(|f| (text(f.message), text(f.fix), f.bad)).collect::<Vec<_>>());
        for x in &a { *said.entry(if x.message.contains("goes through") { if x.message.contains("at rest") { "through at rest" } else { "through in a clip" } } else { "behind" }.into()).or_default() += 1 }
        n += a.len();
    }
    n
}
/// What hangs from a belt, in the clips it has and in ones stirred, slower, not of a round, and on another floor.
/// The figure with more things hung on the first that hangs: the lower part of it on a bone of its own, of that again the lower, and one more
/// beside. None of the recipes hangs one on another, and the Rust and the C are to do the same with those too.
pub fn hung_on(f: &Figure) -> Option<Figure> {
    let mut f = f.clone();
    let (mut from, _, axis, _) = f.hung.iter().find_map(|h| h.over()).map(|h| (h.0, h.1, h.2, ()))?;
    let side = mul(axis, -1.);
    for (name, share) in [("on_it", 0.6), ("on_that", 0.5), ("beside", 0.3)] {
        let mut own: Vec<usize> = (0..f.skin.len()).filter(|v| f.skin[*v][0].0 as usize == from).collect();
        own.sort_by(|a, b| f.mesh.positions[*a][2].total_cmp(&f.mesh.positions[*b][2]));
        own.truncate((own.len() as f32 * share) as usize);
        let at = f.mesh.positions[*own.last()?];
        let pts: Vec<V3> = own.iter().map(|v| f.mesh.positions[*v]).collect();
        f.joints.push(relay_art::rig::Joint { name: name.into(), parent: Some(from), rest: Trs::HERE });
        let joint = f.joints.len() - 1;
        let h = relay_art::rig::harness::plumb(&mut f.joints, joint, from, at, side, &pts);
        f.hung.push(h);
        for v in own { for x in &mut f.skin[v] { *x = (0, 0.) } f.skin[v][0] = (joint as u16, 1.) }
        let rest = f.joints[joint].rest;
        for c in &mut f.clips { for p in &mut c.frames { p.push(rest) } }
        if name == "on_it" || name == "on_that" { from = joint }
    }
    Some(f)
}
pub fn hangs(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    for i in 0..times {
        let mut f = f.clone();
        if i > 0 {
            let mut c: Vec<Clip> = f.clips.iter().map(|c| stirred_clip(c, r)).collect();
            // Legs thrown out against what hangs there, so far that its strap has to give.
            if f.hung.iter().any(|h| h.over().is_some()) { for c in &mut c {
                let thighs: Vec<(usize, math::Q)> = (0..f.joints.len()).filter(|j| f.joints[*j].name.starts_with("thigh_")).map(|j| (j, math::axis(unit(r.v()), 0.5 + r.f() * 1.8))).collect();
                let many = c.frames.len().max(2) as f32;
                for (k, p) in c.frames.iter_mut().enumerate() { for (j, q) in &thighs { p[*j].r = math::norm(math::qmul(math::slerp(math::STILL, *q, (k as f32 / many * 6.).sin().abs()), p[*j].r)) } }
            } }
            for c in &mut c { if r.below(3) == 0 { c.looped = !c.looped } if r.below(3) == 0 { c.fps = [24., 60., 12.][r.below(3)] } if r.below(3) == 0 { c.frames.truncate(1 + r.below(8)) } if r.below(4) == 0 { c.stage.floor = Some(r.f() * 0.6) } if r.below(6) == 0 { c.frames[0].pop(); } }
            f.clips = c;
        }
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = whole(m, &mut keep, &f);
        let of: Vec<PendOf> = f.hung.iter().filter_map(|h| h.over()).map(|(joint, base, along, inner)| PendOf { joint, base, along, inner: keep.list(inner.to_vec()) }).collect();
        *said.entry("things".into()).or_default() += of.len();
        let (a, c) = (pend::swung(&f), unsafe { pend_swung(m, &cf, keep.list(of), 1 + (i % 2) as u32) });
        let label = format!("{what}: {i}");
        assert_eq!(a.0.len(), c.n, "{label}");
        for (k, (a, c)) in a.0.iter().zip(c.get()).enumerate() {
            assert_eq!(a.len(), c.n, "{label}: {}", f.clips[k].name);
            for (a, c) in a.iter().zip(c.get()) {
                assert_eq!(a.0, c.joint, "{label}");
                first_diff(&format!("{label}: {} of {}", f.joints[a.0].name, f.clips[k].name), &pose_bits(&a.1), &c_bits(&c.at));
                n += a.1.len();
            }
        }
        a.onto(&mut f);
        unsafe { pend_onto(&c, cf.clips) }
        for (a, c) in f.clips.iter().zip(cf.clips.get()) { same_clip(&format!("{label}: onto"), a, c) }
    }
    n
}
