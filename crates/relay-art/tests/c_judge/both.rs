//! `c/judge` beside `src/rig`: the same figures, clips and recipes given to both, and each word of what they say.

use super::armour::armed;
use super::mesh::c::Mem;
use super::motion::*;
use relay_art::check::{Finding, Severity};
use relay_art::recipe::{Act, ClipRecipe, FigureRecipe};
use relay_art::rig::motion::Motion;
use relay_art::rig::{check, names as named, neck};
use relay_art::solid::Files;
use serde_json::{json, Value};
use std::sync::Arc;

pub type Said = std::collections::BTreeMap<String, usize>;
type F = *const CFigure;
#[repr(C)] #[derive(Clone, Copy)] struct Seam { long: f32, apart: f32, drawn: f32, usual: f32, apart_at: V3, drawn_at: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct CFoot { bone: Text, planted: List<[f32; 2]>, slide: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Busy { name: Text, much: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CMotion {
    clip: Text, seconds: f32, fps: f32, looped: bool, ok: bool, feet: List<CFoot>, travel: V3, has_speed: bool, has_goes: bool, has_rate: bool, has_turns: bool, has_went: bool,
    ground_speed: f32, goes: V3, turn_rate: f32, root_turns: f32, root_went: f32, did: List<CJson>, busiest: List<Busy>, still: List<Text>, findings: List<RigFinding>,
}
#[repr(C)] #[derive(Clone, Copy)] struct PhSaid { hits: List<u8>, broke: List<u8>, notes: List<Text> }
#[repr(C)] #[derive(Clone, Copy)] struct JudgeFiles { near: NearAsk, of: *const c_void, figure: Option<extern "C" fn(*const c_void, RText) -> F> }
#[repr(C)] #[derive(Clone, Copy)] struct Name { stands: Text, name: Text }
extern "C" {
    fn neck_seam(m: M, f: F, head: Text, body: Text, out: *mut Seam) -> bool;
    fn neck_wrong(m: M, f: F, said: *mut Text, fix: *mut Text) -> bool;
    fn judge_figure(m: M, f: F, cloth: List<RigFinding>, threads: u32) -> List<RigFinding>;
    fn judge_clip(m: M, f: F, c: *const CClip, near: NearAsk, threads: u32) -> CMotion;
    fn judge_track(m: M, f: F, c: *const CClip, bones: List<Text>, times: List<f32>, gaps: *const CJson, near: NearAsk, out: *mut CJson, why: *mut Text) -> bool;
    fn judge_other_side(m: M, f: F, j: usize) -> usize;
    fn judge_near_bone(f: F, g: P, j: usize, p: V3f) -> f32;
    fn judge_take(files: *const JudgeFiles, m: M, f: F, r#use: *const c_void, r: *const c_void, out: *mut CClip, why: *mut Text) -> bool;
    fn judge_need(m: M, f: F, clip: Text, out: *mut *const CClip, why: *mut Text) -> bool;
    fn judge_turned(m: M, f: F, degrees: f32, scale: f32) -> CFigure;
    fn judge_bare(m: M, r: *const c_void, bare: *mut c_void, clips: *mut List<usize>) -> bool;
    fn judge_soon(why: Text) -> bool;
    /// It gives a recipe back by value: where that goes is the first of what it is called with.
    fn judge_without(out: *mut c_void, m: M, r: *const c_void, files: *const List<Text>, n: usize, beside: List<Text>, names: *mut List<Name>) -> *mut c_void;
    fn judge_names_key(m: M, n: *const List<Name>) -> [u64; 4];
    fn judge_names_one(m: M, n: *const List<Name>, f: F) -> List<usize>;
    fn judge_names_onto(m: M, n: *const List<Name>, f: *mut CFigure);
    fn judge_names_told(m: M, n: *const List<Name>, f: F, first: List<usize>) -> CFigure;
    fn recipe_way_RFigureRecipe() -> *const c_void;
    fn recipe_way_RClipRecipe() -> *const c_void;
    fn recipe_debug(m: M, way: *const c_void, of: *const c_void) -> RText;
}
fn said_of(t: RText) -> String { String::from_utf8(unsafe { std::slice::from_raw_parts(t.p.cast::<u8>(), t.n) }.to_vec()).unwrap() }
fn first_diff<T: PartialEq + std::fmt::Debug>(what: &str, a: &[T], c: &[T]) {
    if a != c { let i = a.iter().zip(c).position(|(a, c)| a != c); panic!("{what}: {} and {} long, first apart {i:?}: {:?} and {:?}", a.len(), c.len(), i.map_or(a.last(), |i| Some(&a[i])), i.map_or(c.last(), |i| Some(&c[i]))) }
}
type Told = (String, bool, String, String, Vec<String>);
fn told_of(v: &[Finding]) -> Vec<Told> { v.iter().map(|f| (f.check.to_string(), f.severity == Severity::Error, f.message.clone(), f.fix.clone(), f.of.clone())).collect() }
fn c_told(v: &List<RigFinding>) -> Vec<Told> { v.get().iter().map(|f| (text(f.check), f.error, text(f.message), text(f.fix), f.of.get().iter().map(|t| text(*t)).collect())).collect() }
/// A clip with what weight did to it, and what must be true of it.
fn given_clip(m: M, keep: &mut Keep, c: &Clip) -> CClip {
    extern "C" { fn recipe_way_RExpects() -> *const c_void; }
    let mut k = said_full(m, keep, c);
    k.before = keep.pose(&c.before);
    if !c.expects.is_empty() { k.expects = unsafe { *read(m, keep, recipe_way_RExpects(), &c.expects).cast::<List<u8>>() } }
    let more = PhSaid { hits: none(), broke: none(), notes: keep.texts(&c.physics.notes) };
    let more = keep.one(more).cast();
    k.physics = keep.one(CBaked { has_from: c.physics.from.is_some(), from: c.physics.from.unwrap_or([0.; 2]), more }).cast();
    k
}
fn whole(m: M, keep: &mut Keep, f: &Figure) -> CFigure {
    let (a, mut c) = (armed(keep, f), body(keep, f));
    (c.slides, c.hung) = (a.slides, a.hung);
    let clips = f.clips.iter().map(|c| given_clip(m, keep, c)).collect();
    c.clips = keep.list(clips);
    c
}

/// A body with much wrong with it.
fn spoilt(f: &Figure, r: &mut Rng) -> Figure {
    let mut f = f.clone();
    let n = f.joints.len();
    for _ in 0..1 + r.below(4) {
        let j = r.below(n);
        match r.below(13) {
            0 => f.joints[j].name = ["a b", "x:y", "hand|l", "foot_l", "nothing", "gun"][r.below(6)].into(),
            1 => f.joints[j].rest.s = [1.2, 1., 1.],
            2 => f.joints[j].rest.t = add(f.joints[j].rest.t, mul(r.v(), 0.2)),
            3 => { f.joints[j].parent = None }
            4 => for _ in 0..200 { let v = r.below(f.skin.len()); f.skin[v] = [(0, 0.); 8]; f.skin[v][0] = (j as u16, 1.) },
            5 => for _ in 0..200 { let v = r.below(f.skin.len()); let w = 1. / 6.; for k in 0..6 { f.skin[v][k] = (((j + k) % n) as u16, w) } },
            6 => { let k = [0.01, 40., 0.5][r.below(3)]; let p: Vec<V3> = f.mesh.positions.iter().map(|p| mul(*p, k)).collect(); f.mesh.positions = p.into() }
            7 => { let up = r.s(); let p: Vec<V3> = f.mesh.positions.iter().map(|p| add(*p, [0., 0., up])).collect(); f.mesh.positions = p.into() }
            8 => f.loose = 1 + r.below(9),
            9 => f.notes.extend([relay_art::hide::UNPAINTED.to_string(), "no \"such\" thing".into()]),
            10 => { let p: Vec<V3> = f.mesh.positions.iter().map(|p| if p[2] > 1.45 { add(*p, [0., 0.003, 0.004]) } else { *p }).collect(); f.mesh.positions = p.into() }
            11 => { let v = r.below(f.mesh.vertices()); let mut p = f.mesh.positions.to_vec(); p[v] = add(p[v], mul(r.v(), 0.6)); f.mesh.positions = p.into() }
            _ => { for m in &mut f.mats { if r.below(3) == 0 { *m = ["Head", "Skin", "Cape"][r.below(3)].into() } } }
        }
    }
    f
}
pub fn figures(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    for i in 0..times + 1 {
        let f = &if i == 0 { f.clone() } else { spoilt(f, r) };
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = whole(m, &mut keep, f);
        let label = format!("{what}: {i}");
        let (h, s) = (keep.text("Head"), keep.text("Skin"));
        let mut o: Seam = unsafe { std::mem::zeroed() };
        let is = unsafe { neck_seam(m, &cf, h, s, &mut o) };
        let of = |long, apart: (f32, V3), drawn: (f32, V3), usual| ([long, apart.0, drawn.0, usual].map(b), b3(apart.1), b3(drawn.1));
        assert_eq!(neck::seam(f, "Head", "Skin").map(|s| of(s.long, s.apart, s.drawn, s.usual)), is.then(|| of(o.long, (o.apart, o.apart_at), (o.drawn, o.drawn_at), o.usual)), "{label}: seam");
        let (mut a, mut x) = (null(), null());
        let is = unsafe { neck_wrong(m, &cf, &mut a, &mut x) };
        assert_eq!(neck::wrong(f).map(|w| (w.0, w.1.to_string())), is.then(|| (text(a), text(x))), "{label}: neck");
        let cloth: Vec<RigFinding> = f.cloth.iter().flat_map(|c| &c.findings).map(|c| RigFinding { check: null(), error: c.bad, message: keep.text(&c.message), fix: keep.text(&c.fix), of: none() }).collect();
        let g = rig::globals(&f.joints, &f.rest());
        let cg = keep.pose(&g);
        for j in 0..f.joints.len() {
            let p = r.v();
            assert_eq!(b(check::near_bone(f, &g, j, p)), b(unsafe { judge_near_bone(&cf, cg, j, V3f(p)) }), "{label}: near {j}");
            assert_eq!(rig::motion::other_side(f, j), unsafe { judge_other_side(m, &cf, j) }, "{label}: other side of {j}");
        }
        let (a, c) = (told_of(&check::check(f)), c_told(&unsafe { judge_figure(m, &cf, keep.list(cloth), 1 + (i % 3) as u32) }));
        first_diff(&label, &a, &c);
        a.iter().for_each(|a| *said.entry(format!("{}: {}", a.0, a.2.split_whitespace().filter(|w| !w.contains(|c: char| c.is_ascii_digit())).take(4).collect::<Vec<_>>().join(" "))).or_default() += 1);
        n += a.len() + 1;
    }
    n
}
fn motion_of(m: &Motion) -> Vec<String> {
    let o = |x: Option<f32>| x.map(b);
    vec![
        format!("{} {} {} {} {}", m.clip, b(m.seconds), b(m.fps), m.looped, m.ok), format!("travel {:?}", b3(m.travel)), format!("speed {:?}", o(m.ground_speed)), format!("goes {:?}", m.goes.map(b3)), format!("rate {:?}", o(m.turn_rate)),
        format!("turns {:?} {:?}", o(m.root_turns), o(m.root_goes)), format!("feet {:?}", m.feet.iter().map(|f| (f.bone.clone(), f.planted.iter().map(|p| p.map(b)).collect::<Vec<_>>(), b(f.slide_cm))).collect::<Vec<_>>()),
        format!("did {:?}", m.did), format!("busiest {:?}", m.busiest.iter().map(|x| (x.0.clone(), b(x.1))).collect::<Vec<_>>()), format!("still {:?}", m.still),
    ]
}
fn c_motion_of(m: &CMotion) -> Vec<String> {
    let o = |is: bool, x: f32| is.then(|| b(x));
    vec![
        format!("{} {} {} {} {}", text(m.clip), b(m.seconds), b(m.fps), m.looped, m.ok), format!("travel {:?}", b3(m.travel)), format!("speed {:?}", o(m.has_speed, m.ground_speed)), format!("goes {:?}", m.has_goes.then(|| b3(m.goes))), format!("rate {:?}", o(m.has_rate, m.turn_rate)),
        format!("turns {:?} {:?}", o(m.has_turns, m.root_turns), o(m.has_went, m.root_went)), format!("feet {:?}", m.feet.get().iter().map(|f| (text(f.bone), f.planted.get().iter().map(|p| p.map(b)).collect::<Vec<_>>(), b(f.slide))).collect::<Vec<_>>()),
        format!("did {:?}", m.did.get().iter().map(json).collect::<Vec<_>>()), format!("busiest {:?}", m.busiest.get().iter().map(|x| (text(x.name), b(x.much))).collect::<Vec<_>>()), format!("still {:?}", m.still.get().iter().map(|t| text(*t)).collect::<Vec<_>>()),
    ]
}
/// Clips as they are; and with bones thrown about, frames gone, all kinds of things said of them.
pub fn clips(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    let f = &f.unhaired();
    let made = if f.clips.is_empty() { vec![any_clip(f, r)] } else { f.clips.clone() };
    for i in 0..times + 1 {
        for (k, c) in made.iter().enumerate().take(if i == 0 { 7 } else { 3 }) {
            let mut c = c.clone();
            if c.frames.len() > 90 { c.frames.truncate(90); c.morphs.truncate(90); c.free.clear(); c.props.clear() }
            if i > 0 {
                if r.below(3) == 0 { c = said_clip(f, r); c.free.clear(); c.props.clear() }
                let l = c.length();
                let last = c.frames.len();
                match r.below(8) {
                    0 => { let j = r.below(f.joints.len()); for p in c.frames.iter_mut().skip(last / 2) { p[j].r = math::norm(math::qmul(math::axis([1., 0., 0.], 2.2), p[j].r)) } }
                    1 => { let v = mul(r.v(), 0.3); for p in &mut c.frames { p[0].t = add(p[0].t, v) } }
                    2 => { let v = mul(r.v(), 0.02); for (i, p) in c.frames.iter_mut().enumerate() { p[0].t = add(p[0].t, mul(v, i as f32)); p[0].r = math::norm(math::qmul(math::axis([0., 0., 1.], 0.02 * i as f32), p[0].r)) } }
                    3 => { let j = 1 + r.below(f.joints.len() - 1); for p in &mut c.frames { p[j].t = mul(p[j].t, 1.4) } }
                    4 => { c.physics.from = Some([l * r.f(), if r.below(3) == 0 { l + 1. } else { l * r.f() }]); c.physics.notes = vec!["it fell \"so\"".into()] }
                    5 => { c.looped = true; c.notes = vec!["the ends of".into(), format!("{} ", rig::clean::POOR_LOOP), format!("{} it", rig::polish::OUT_OF_STEP)] }
                    6 => { let hands: Vec<usize> = (0..f.joints.len()).filter(|j| f.joints[*j].name.starts_with("upperarm_")).collect(); for j in hands { let q = math::axis(unit(r.v()), 1.); for p in &mut c.frames { p[j].r = math::norm(math::qmul(q, p[j].r)) } } }
                    _ => { c.name = ["Walk", "Run_Start", "it", "cycle"][r.below(4)].into(); c.before = f.rest(); c.looped = false; if r.below(2) == 0 { c.frames.truncate(1 + r.below(6)); c.morphs.clear() } }
                }
            }
            let c = &c;
            let (mut keep, mut mem) = (Keep::default(), Mem::new());
            let m = &mut *mem as M;
            let cf = whole(m, &mut keep, f);
            let cc = given_clip(m, &mut keep, c);
            let label = format!("{what}: {i}, {k}: {}", c.name);
            let a = rig::motion::measure(f, c);
            let mut helped = Helped { f, keep: Keep::default() };
            let o = unsafe { judge_clip(m, &cf, &cc, helped.help(1).near, 1 + (i % 2) as u32) };
            let (x, y) = (told_of(&a.findings), c_told(&o.findings));
            first_diff(&label, &x, &y);
            first_diff(&label, &motion_of(&a), &c_motion_of(&o));
            x.iter().for_each(|a| *said.entry(a.0.clone()).or_default() += 1);
            n += x.len() + 1;
        }
    }
    n
}
pub fn tracks(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let c = &if f.clips.is_empty() { any_clip(f, r) } else { f.clips[r.below(f.clips.len())].clone() };
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let cf = whole(m, &mut keep, f);
    let cc = given_clip(m, &mut keep, c);
    for i in 0..times {
        let bone = |r: &mut Rng| match r.below(14) { 0 => "nobody".to_string(), 1 => "pelvis+0.1,0,0".into(), 2 => "t".into(), _ => f.joints[r.below(f.joints.len())].name.clone() };
        let bones: Vec<String> = (0..r.below(4)).map(|_| bone(r)).collect();
        let at: Vec<f32> = (0..r.below(4)).map(|_| r.f() * (c.length() + 0.2)).collect();
        let gaps: Vec<Value> = (0..r.below(3)).map(|_| {
            let mut g = json!({"a": bone(r), "b": bone(r)});
            if r.below(3) == 0 { g["from"] = json!(r.f()) }
            if r.below(3) == 0 { g["to"] = json!(r.f() * 2.) }
            if r.below(2) == 0 { g["within"] = json!([0.1, 0.4, 2.][r.below(3)]) }
            if r.below(12) == 0 { g["b"] = json!(3) }
            g
        }).collect();
        let (cb, ct, cg) = (keep.texts(&bones), keep.list(at.clone()), json_give(&mut keep, &Value::Array(gaps.clone())));
        let mut helped = Helped { f, keep: Keep::default() };
        let (mut o, mut why) = (json_give(&mut keep, &Value::Null), null());
        let ok = unsafe { judge_track(m, &cf, &cc, cb, ct, &cg, helped.help(1).near, &mut o, &mut why) };
        let a = rig::motion::track(f, c, &bones, &at, &gaps);
        assert_eq!(a.as_ref().map(|v| v.to_string()).map_err(|e| e.clone()), if ok { Ok(json(&o).to_string()) } else { Err(text(why)) }, "{what}: {i}: {bones:?} {at:?} {gaps:?}");
        *said.entry(a.map_or_else(|e| e.split_whitespace().take(3).collect::<Vec<_>>().join(" "), |_| "told".into())).or_default() += 1;
    }
    times
}

extern "C" fn that(of: *const c_void, path: RText) -> F { if said_of(path) == "b.glb" { of.cast() } else { null() } }
/// Clips of one body's file on another, as `use()` asks for them.
pub fn takes(what: &str, f: &Figure, from: &Figure, r: &mut Rng, said: &mut Said) -> usize {
    let mut from = from.clone();
    for c in &mut from.clips { c.frames.truncate(40); c.morphs.clear() }
    if r.below(3) == 0 { from = from.turned([180., 90., 0.5][r.below(3)], 1.) }
    if r.below(9) == 0 { from.clips.clear() }
    let mut n = 0;
    for i in 0..3 {
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let (cf, cb) = (whole(m, &mut keep, f), whole(m, &mut keep, &from));
        let clip = match r.below(6) { 0 => None, 1 => Some("Nothing".to_string()), _ => from.clips.get(r.below(from.clips.len())).map(|c| c.name.clone()) };
        let map: Vec<(String, String)> = (0..if r.below(3) == 0 { 2 } else { 0 }).map(|_| (from.joints[r.below(from.joints.len())].name.clone(), f.joints[r.below(f.joints.len())].name.clone())).collect();
        let (path, feet) = (if r.below(12) == 0 { "c.glb" } else { "b.glb" }, r.below(4) > 0);
        let recipe = ClipRecipe { name: "It".into(), seconds: None, fps: [30., 24.][r.below(2)], looped: r.below(2) == 0, acts: vec![(Act::Use { path: Some(path.into()), clip: clip.clone(), feet, map: map.clone() }, Default::default())], span: Default::default() };
        let files: Files = [("b.glb".to_string(), (Default::default(), Arc::new(from.clone())))].into();
        let a = rig::act::take(f, Some(path), clip.as_deref(), feet, &map, &recipe, &[], &files);
        let given = read(m, &mut keep, unsafe { recipe_way_RClipRecipe() }, &recipe);
        extern "C" { fn recipe_way_RActUse() -> *const c_void; }
        #[allow(dead_code)] #[derive(Debug)] struct Use { path: Option<String>, clip: Option<String>, feet: bool, map: Vec<(String, String)> }
        let uses = read(m, &mut keep, unsafe { recipe_way_RActUse() }, &Use { path: Some(path.into()), clip: clip.clone(), feet, map: map.clone() });
        let mut helped = Helped { f, keep: Keep::default() };
        let by = JudgeFiles { near: helped.help(1).near, of: (&raw const cb).cast(), figure: Some(that) };
        let (mut o, mut why) = (cb.clips.get().first().copied().unwrap_or_else(|| unsafe { std::mem::zeroed() }), null());
        let ok = unsafe { judge_take(&by, m, &cf, uses, given, &mut o, &mut why) };
        let label = format!("{what}: {i}: {clip:?} {feet} {map:?}");
        match &a {
            Ok(c) => { assert!(ok, "{label}: {}", text(why)); same_clip(&label, c, &o); n += c.frames.len(); *said.entry("frames".into()).or_default() += c.frames.len() }
            Err(e) => { assert!(!ok, "{label}: it went, {e}"); assert_eq!(e, &text(why), "{label}"); n += 1; *said.entry(e.split_whitespace().take(5).collect::<Vec<_>>().join(" ")).or_default() += 1 }
        }
        let mut own = null();
        let name = clip.as_ref().map_or(null(), |c| keep.text(c));
        let is = unsafe { judge_need(m, &cb, name, &mut own, &mut why) };
        assert_eq!(from.need(clip.as_deref()).map(|c| c.name.clone()), if is { Ok(text(unsafe { &*own }.name)) } else { Err(text(why)) });
    }
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let (by, k) = (r.s() * 180., 0.5 + r.f());
    let (a, o) = (from.turned(by, k), unsafe { judge_turned(m, &whole(m, &mut keep, &from), by, k) });
    assert_eq!(pose_bits(&a.rest()), o.joints.get().iter().map(|j| bits(&j.rest)).collect::<Vec<_>>(), "{what}: turned");
    super::mesh::same(what, &a.mesh, &super::mesh::take(&o.mesh));
    for (c, k) in a.clips.iter().zip(o.clips.get()) { for (p, q) in c.frames.iter().zip(k.frames.get()) { assert!(pose_bits(p) == c_bits(q), "{what}: {} turned", c.name) } }
    for (a, c) in a.morphs.iter().zip(o.morphs.get()) { assert_eq!(a.moves.iter().map(|m| (m.0, b3(m.1))).collect::<Vec<_>>(), c.moves.get().iter().map(|m| (m.v, b3(m.by))).collect::<Vec<_>>(), "{what}: {} turned", a.name) }
    n
}

// ---- names
fn names_of(n: &List<Name>) -> Vec<(String, String)> { n.get().iter().map(|n| (text(n.stands), text(n.name))).collect() }
const NAMES: [&str; 14] = ["Steel", "Gold", "Skin", "Hoof", "Chainmail", "MAIL", "Hairpin", "a \"b\"", "\"", "Ease", "Suit", "\u{e9}t\u{e9}", "", "human"];
pub fn names(f: &FigureRecipe, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    for i in 0..times + 1 {
        let mut f = f.clone();
        if i > 0 {
            let mut other = |m: &mut String| if r.below(3) == 0 { *m = NAMES[r.below(NAMES.len())].into() };
            named::each(&mut f, |_, m| other(m));
            for p in &mut f.panels { if r.below(3) == 0 { p.on = f.parts.first().map(|w| w.part.mat.clone()) } }
            if r.below(20) == 0 { f.parts.clear() }
        }
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let beside: Vec<String> = (0..r.below(3)).map(|_| NAMES[r.below(NAMES.len())].to_string()).collect();
        let mut file = Figure { mats: vec![NAMES[r.below(NAMES.len())].into(), "Gold".into()], ..Default::default() };
        if r.below(2) == 0 { file.mats.clear() }
        let files: Files = [("x.glb".to_string(), (Default::default(), Arc::new(file.clone())))].into();
        let (a, all) = named::without(&f, &files, &beside);
        let given = read(m, &mut keep, unsafe { recipe_way_RFigureRecipe() }, &f);
        let (cfiles, cbeside) = ([keep.texts(&file.mats)], keep.texts(&beside));
        let (out, mut ns) = (keep.one([0u128; 512]).cast_mut().cast::<c_void>(), none());
        unsafe { judge_without(out, m, given, cfiles.as_ptr(), 1, cbeside, &mut ns) };
        assert_eq!(all.0, names_of(&ns), "{}: {i}", f.name);
        let (x, y) = (format!("{a:?}"), said_of(unsafe { recipe_debug(m, recipe_way_RFigureRecipe(), out) }));
        if x != y { let at = x.bytes().zip(y.bytes()).position(|(a, b)| a != b).unwrap_or(0); panic!("{}: {i}: {:?} and {:?}", f.name, x.get(at.saturating_sub(80)..at + 80), y.get(at.saturating_sub(80)..at + 80)) }
        let key = unsafe { judge_names_key(m, &ns) };
        assert_eq!(all.key().to_vec(), key.iter().flat_map(|x| x.to_le_bytes()).collect::<Vec<u8>>(), "{}: {i}: key", f.name);
        *said.entry(if all.none() { "none".into() } else { format!("{} names", all.0.len()) }).or_default() += 1;
        n += 1;
    }
    n
}
/// A made body whose materials are called after stand-ins.
pub fn told(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    use relay_art::engine::Body;
    let mut n = 0;
    for i in 0..times {
        let mut f = f.clone();
        f.clips.truncate(2);
        let all: Vec<(String, String)> = (0..r.below(13)).map(|k| (format!("\u{1}{k}\u{1}"), ["Steel", "Gold", "Fern leaf", "Skin", "\u{1}0\u{1}"][r.below(5)].to_string())).collect();
        let called = |r: &mut Rng, s: &mut String| if !all.is_empty() && r.below(3) > 0 { *s = [all[r.below(all.len())].0.clone(), format!("a {} and {}", all[r.below(all.len())].0, all[r.below(all.len())].0)][usize::from(r.below(4) == 0)].clone() };
        for m in &mut f.mats { called(r, m) }
        f.notes.push("this is of it".into());
        for s in f.parts.iter_mut().chain(&mut f.named).chain(&mut f.notes).chain(&mut f.hairy) { called(r, s) }
        for c in &mut f.clips { c.notes.push("it".into()); for s in &mut c.notes { called(r, s) } }
        if r.below(4) > 0 { f.look.materials = f.mats.iter().map(|m| match r.below(5) { 0 => json!({"name": m, "doubleSided": true}), 1 => json!({"name": "other"}), _ => relay_art::gltf::plain_material(m) }).collect() }
        if r.below(3) == 0 { let mut b = f.clone(); b.bare = None; f.bare = Some(Arc::new(b)) }
        if r.below(2) == 0 { f.fine = vec![(1, r.below(f.mats.len()) as u32, Arc::new(f.mesh.clone()))] }
        let names = named::Names(all.clone());
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let give = |keep: &mut Keep, f: &Figure| {
            let mut c = whole(m, keep, f);
            let l: Vec<CJson> = f.look.materials.iter().map(|v| json_give(keep, v)).collect();
            let l = keep.list(l);
            c.look[0] = List { p: l.p.cast(), n: l.n, cap: l.cap };
            let fine = f.fine.iter().map(|x| FinePart { part: x.0, slot: x.1, mesh: { let g = keep.mesh(&x.2); keep.one(g) } }).collect();
            let l = keep.list(fine);
            c.fine = List { p: l.p.cast(), n: l.n, cap: l.cap };
            c
        };
        let mut cf = give(&mut keep, &f);
        if let Some(b) = &f.bare { let b = give(&mut keep, b); cf.bare = keep.one(b).cast() }
        let ns = all.iter().map(|(a, n)| Name { stands: keep.text(a), name: keep.text(n) }).collect();
        let ns = keep.list(ns);
        let label = format!("{what}: {i}");
        let one = unsafe { judge_names_one(m, &ns, &cf) };
        assert_eq!(names.one(&f), (one.n > 0).then(|| one.get().to_vec()), "{label}: one");
        let same = |label: &str, a: &Figure, c: &CFigure| {
            let ws = |l: &List<Text>| l.get().iter().map(|t| text(*t)).collect::<Vec<_>>();
            assert_eq!([&a.mats, &a.parts, &a.named, &a.notes, &a.hairy], [&ws(&c.mats), &ws(&c.parts), &ws(&c.named), &ws(&c.notes), &ws(&c.hairy)], "{label}");
            let l: List<CJson> = List { p: c.look[0].p.cast(), n: c.look[0].n, cap: c.look[0].cap };
            assert_eq!(a.look.materials, l.get().iter().map(json).collect::<Vec<_>>(), "{label}: look");
            for (x, y) in a.clips.iter().zip(c.clips.get()) { assert_eq!(x.notes, ws(&y.notes), "{label}: clips") }
            super::mesh::same(label, &a.mesh, &super::mesh::take(&c.mesh));
            let l: List<FinePart> = List { p: c.fine.p.cast(), n: c.fine.n, cap: c.fine.cap };
            assert_eq!(a.fine.len(), l.n);
            for (x, y) in a.fine.iter().zip(l.get()) { assert_eq!((x.0, x.1), (y.part, y.slot), "{label}: fine"); super::mesh::same(label, &x.2, &super::mesh::take(unsafe { &*y.mesh })) }
            assert_eq!(a.bare.as_ref().map(|b| b.mats.clone()), (!c.bare.is_null()).then(|| ws(&unsafe { &*c.bare.cast::<CFigure>() }.mats)), "{label}: bare");
        };
        let b = names.told(&Body { figure: f.clone(), lods: Vec::new() });
        same(&format!("{label}: told"), &b.figure, &unsafe { judge_names_told(m, &ns, &cf, one) });
        let mut a = f.clone();
        names.onto(&mut a);
        let mut o = cf;
        unsafe { judge_names_onto(m, &ns, &mut o) };
        same(&format!("{label}: onto"), &a, &o);
        *said.entry(if one.n > 0 { "some of one name" } else { "each its own" }.into()).or_default() += 1;
        n += 1;
    }
    n
}
/// The Rust tries them itself; here the C says which on what body, and what of it is said.
pub fn soon(f: &FigureRecipe, said: &mut Said) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let given = read(m, &mut keep, unsafe { recipe_way_RFigureRecipe() }, f);
    let (out, mut which) = (keep.one([0u128; 512]).cast_mut().cast::<c_void>(), none());
    let files = Files::new();
    let mut got = Ok(());
    if unsafe { judge_bare(m, given, out, &mut which) } {
        let bare = FigureRecipe {
            parts: Vec::new(), clothes: Vec::new(), panels: Vec::new(), plates: Vec::new(), shoes: Vec::new(), gloves: Vec::new(), holds: Vec::new(), clips: Vec::new(), hung: Vec::new(), faces: Vec::new(),
            weights: None, texture: None, twist: None, human: f.human.clone().map(|mut h| { h.tris = 3000; h }), ..f.clone()
        };
        assert_eq!(format!("{bare:?}"), said_of(unsafe { recipe_debug(m, recipe_way_RFigureRecipe(), out) }));
        if let Ok(b) = rig::make::body(&bare, &files) {
            for c in which.get() {
                if let Err(e) = rig::act::clip(&b, &f.clips[*c], &[], &files) { println!("  {}: {}", f.clips[*c].name, e.message); let t = keep.text(&e.message); if unsafe { judge_soon(t) } { got = Err(e.message); break } }
            }
        }
    }
    let a = rig::act::soon(f, &files).map_err(|e| e.message);
    assert_eq!(a, got);
    *said.entry(a.map_or_else(|e| e.split_whitespace().take(3).collect::<Vec<_>>().join(" "), |_| "nothing to say".into())).or_default() += 1;
    1
}
