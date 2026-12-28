//! `c/human/figure.c` and `seam.c` beside `src/rig/human/figure.rs`, `src/rig/neck.rs` and `face.rs`'s `add_eyes`: the people of the
//! repository's recipes, put into their figures.

use super::both::*;
use super::heads::L;
use super::mesh::c::{CMesh, List, Mem, V3f};
use super::rig::{none, text, vs, CFigure, CHang, Keep, Rng, Text};
use super::whole::{beside, c_more, CHuman, CMore};
use relay_art::recipe::{FigureRecipe, Spot};
use relay_art::rig::grow::{self, Form, Lump};
use relay_art::rig::human::figure;
use relay_art::rig::math::{euler, Trs};
use relay_art::rig::{globals, neck, Figure, Joint};
use relay_art::engine::Engine;
use relay_mesh::math::V3;
use relay_mesh::{Data, Domain, Mesh};
use std::ffi::c_void;
use std::ptr::null;
use std::sync::Arc;

type M = *mut Mem;
type F = *const CFigure;
#[repr(C)] #[derive(Clone, Copy)] pub struct SlotAsk { of: *mut c_void, slot: extern "C" fn(*mut c_void, Text) -> u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct WholeBody { meshes: List<CMesh>, human: *const CHuman, bones: List<u32>, at: super::skins::Map3, found: List<[u32; 2]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMorph { name: Text, moves: List<(u32, V3)> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSeam { long: f32, apart: f32, drawn: f32, usual: f32, apart_at: V3, drawn_at: V3 }
extern "C" {
    fn whole_mores(m: M, f: F, lumps: List<CLump>, mats: List<Text>) -> List<CMore>;
    fn whole_make(m: M, l: L, h: *const CRecipe, more: List<CMore>, threads: u32, out: *mut CHuman, why: *mut Text) -> bool;
    fn whole_body(m: M, made: *const CHuman, f: F, slot: SlotAsk, out: *mut WholeBody, why: *mut Text) -> bool;
    fn whole_held(m: M, w: *const WholeBody, p: V3f) -> CHang;
    fn whole_finish(m: M, w: *const WholeBody, mesh: *mut CMesh, part: List<u32>);
    fn whole_morphs(m: M, w: *const WholeBody, mesh: *const CMesh, part: List<u32>) -> List<CMorph>;
    fn whole_eyes(m: M, f: *mut CFigure, mat: Text, why: *mut Text) -> bool;
    fn seam_of(m: M, f: F, head: Text, body: Text, out: *mut CSeam) -> bool;
    fn seam_wrong(m: M, f: F, fix: *mut Text) -> Text;
}
extern "C" fn slot_of(of: *mut c_void, name: Text) -> u32 { let l = unsafe { &mut *of.cast::<Vec<String>>() }; put(l, &text(name)) }
fn put(l: &mut Vec<String>, name: &str) -> u32 { l.iter().position(|x| x == name).unwrap_or_else(|| { l.push(name.into()); l.len() - 1 }) as u32 }

/// The bones and the lumps of a figure as `make.rs` has them when its body is made.
fn begun(r: &FigureRecipe) -> Result<(Figure, Vec<Lump>), String> {
    let mut f = Figure { name: r.name.clone(), ..Default::default() };
    for b in &r.bones {
        let g = globals(&f.joints, &f.rest());
        let parent = b.parent.as_deref().map(|p| f.joint(p).ok_or("a bone")).transpose()?;
        let here = Trs { t: relay_art::rig::make::spot(&f, &g, &b.at)?, r: euler(b.rot), s: [1.; 3] };
        f.joints.push(Joint { name: b.name.clone(), parent, rest: parent.map_or(here, |p| here.from(&g[p])) });
    }
    let g = globals(&f.joints, &f.rest());
    let mut slots = Vec::new();
    let mut lumps = Vec::new();
    for l in &r.lumps {
        let a = relay_art::rig::make::spot(&f, &g, &l.a)?;
        let named = |s: &Spot| match s { Spot::On(b) => Some(b.split('+').next().unwrap_or(b).to_string()), Spot::At(_) => None };
        let j = l.bone.clone().or_else(|| named(&l.a)).and_then(|b| f.joint(&b)).unwrap_or(0);
        let x = l.r.map(|x| x as f32);
        let form = match &l.b { Some(b) => Form::Bar { a, b: relay_art::rig::make::spot(&f, &g, b)?, ra: x[0], rb: x[1] }, None => Form::Egg { at: a, r: x, turn: grow::rows(l.rot) } };
        lumps.push(Lump { form, bone: j as u16, mat: l.mat.as_deref().map_or(u32::MAX, |m| put(&mut slots, m)), melt: l.melt as f32, hollow: l.hollow });
    }
    Ok((f, lumps))
}
/// Every recipe of the repository: the .star files, and what sources, tests and docs/ART.md hold in quotes that makes a figure.
fn recipes() -> Vec<(String, String)> {
    fn walk(d: &std::path::Path, out: &mut Vec<std::path::PathBuf>) { for f in std::fs::read_dir(d).unwrap().flatten() { let p = f.path(); if p.is_dir() { walk(&p, out) } else { out.push(p) } } }
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let mut files = Vec::new();
    for d in ["recipes", "src", "tests"] { walk(&here.join(d), &mut files) }
    files.sort();
    let mut out = Vec::new();
    for p in &files {
        let name = p.strip_prefix(here).unwrap().to_string_lossy().to_string();
        let own = p.file_name().unwrap().to_string_lossy().starts_with("c_") || name.contains("/c_");
        if name.ends_with(".star") { out.push((name, std::fs::read_to_string(p).unwrap())); continue }
        if own || !name.ends_with(".rs") { continue }
        let t = std::fs::read_to_string(p).unwrap();
        let (b, mut i, mut n) = (t.as_bytes(), 0, 0);
        while i < b.len() {
            let s = match b[i] {
                b'/' if b[i..].starts_with(b"//") => { while i < b.len() && b[i] != b'\n' { i += 1 } continue }
                b'\'' if b.get(i + 2) == Some(&b'\'') => { i += 3; continue }
                b'\'' if b.get(i + 1) == Some(&b'\\') => { i += 4; continue }
                b'r' if b[i..].starts_with(b"r#\"") => { let z = t[i + 3..].find("\"#").unwrap(); let s = t[i + 3..i + 3 + z].to_string(); i += 3 + z + 2; s }
                b'"' => {
                    let mut s = Vec::new(); i += 1;
                    while i < b.len() && b[i] != b'"' {
                        if b[i] == b'\\' && i + 1 < b.len() { i += 2; match b[i - 1] { b'n' => s.push(b'\n'), b't' => s.push(b'\t'), b'\n' => while i < b.len() && b[i].is_ascii_whitespace() { i += 1 }, c => s.push(c) } }
                        else { s.push(b[i]); i += 1 }
                    }
                    i += 1;
                    String::from_utf8_lossy(&s).into_owned()
                }
                _ => { i += 1; continue }
            };
            n += 1;
            if s.contains("Figure(") { out.push((format!("{name}\"{n}"), s)) }
        }
    }
    // A file of small ones, a line between each: they are read one by one, for they use the same names.
    out = out.into_iter().flat_map(|(n, s)| if s.contains("\n# --- ") { s.split("\n# --- ").enumerate().map(|(i, x)| (format!("{n}\"{i}"), if i > 0 { format!("# --- {x}") } else { x.to_string() })).collect() } else { vec![(n, s)] }).collect();
    let art = std::fs::read_to_string(here.join("../../docs/ART.md")).unwrap();
    for (i, s) in art.split("```").skip(1).step_by(2).enumerate() { if s.contains("Figure(") { out.push((format!("ART.md\"{i}"), s.split_once('\n').map_or("", |s| s.1).to_string())) } }
    out
}
/// PEOPLE=saint,acting for those whose name has one of these alone. Says of each recipe how many people it asks for, and how many were made;
/// one whose text asks for people and that gives none fails, and so does one of these words that is no recipe's.
pub fn of_recipes(l: L, r: &mut Rng) -> usize {
    let (e, mut n) = (Engine::default(), 0);
    let only = std::env::var("PEOPLE").unwrap_or(".star".into());
    let mut done = std::collections::HashSet::new();
    let all = recipes();
    for w in only.split(',') { assert!(all.iter().any(|a| a.0.contains(w)), "no recipe is called {w}") }
    let (mut files, mut none_, mut people, mut twice, mut wrong, mut refused) = (0, 0, 0, 0, 0, 0);
    for (file, said) in all.iter().filter(|a| only.split(',').any(|w| a.0.contains(w))) {
        files += 1;
        let recipe = match e.recipe(file, said) { Ok(x) => x, Err(e) => { assert!(!file.ends_with(".star") || !said.contains(".human("), "{file}: {e}"); println!("0 {file}: no recipe by itself: {}", e.to_string().lines().next().unwrap_or("")); wrong += 1; continue } };
        let asked = recipe.figures.iter().filter(|f| f.human.is_some()).count();
        // Its words with no remarks.
        let words = said.lines().map(|l| l.split('#').next().unwrap()).filter(|l| l.contains(".human(")).count();
        assert!(asked > 0 || words == 0, "{file} asks for people {words} times, and none were found");
        println!("0 {file}: {} figures, {asked} of them people, in {words} lines", recipe.figures.len());
        if asked == 0 { none_ += 1 }
        for q in recipe.figures.iter().filter(|f| f.human.is_some()) {
            let what = format!("{file}, {}", q.name);
            let (mut f, lumps) = match begun(q) { Ok(x) => x, Err(e) => panic!("{what}: {e}") };
            let mut h = q.human.clone().unwrap();
            if let Some(g) = &q.grow { h.tris = if g.tris == 0 { 160_000 } else { g.tris } }
            let more = figure::mores(q, &f, &lumps);
            if !done.insert(serde_json::to_string(&(&h, &more)).unwrap()) { twice += 1; continue }
            people += 1;
            let (k_, a, c) = beside(&what, l, &h, &more, 6);
            n += k_;
            // ---- in its figure
            let (mut mem, mut k) = (Mem::new(), Keep::default());
            let m: M = &mut *mem;
            let mut mats: Vec<String> = Vec::new();
            let w = match figure::groups(&h, q, &f, &lumps, &mut |x| put(&mut mats, x)) { Ok(w) => w, Err(_) => { assert_eq!(k_, 1, "{what}: only one refuses it"); refused += 1; continue } };
            let cf = k.figure(&f);
            let cl = k.list(lumps.iter().map(|l| CLump { form: form(&l.form), bone: l.bone, mat: l.mat, melt: l.melt, hollow: l.hollow }).collect());
            let names: Vec<Text> = q.lumps.iter().map(|l| l.mat.as_ref().map_or(null(), |s| k.text(s))).collect();
            let cn = k.list(names);
            let (ch, cm) = (recipe_of(&mut k, &h), unsafe { whole_mores(m, &cf, cl, cn) });
            let own = c_more(&mut k, &more);
            assert_eq!(own.n, cm.n, "{what}: more");
            let (mut o, mut why, mut cmats) = (CHuman { parts: none(), names: none() }, null(), Vec::<String>::new());
            assert!(unsafe { whole_make(m, l, &ch, cm, 6, &mut o, &mut why) }, "{what}: {}", text(why));
            n += super::whole::same_human(&what, &w.human, &o);
            let mut cw: WholeBody = unsafe { std::mem::zeroed() };
            assert!(unsafe { whole_body(m, &o, &cf, SlotAsk { of: std::ptr::from_mut(&mut cmats).cast(), slot: slot_of }, &mut cw, &mut why) }, "{what}: {}", text(why));
            assert_eq!(mats, cmats, "{what}");
            let mut all = Mesh::default();
            let mut part: Vec<u32> = Vec::new();
            for (i, (a, c)) in w.meshes.iter().zip(cw.meshes.get()).enumerate() {
                super::mesh::same(&format!("{what}: mesh {i}"), a, &super::mesh::take(c));
                all.append(a);
                part.extend(vec![i as u32; a.faces()]);
            }
            assert_eq!(w.meshes.len(), cw.meshes.n);
            // One beside the body, and points it does not have.
            let far = Mesh::from_triangles(vec![[5., 0., 0.], [5., 1., 0.], [5., 0., 1.]], &[[0, 1, 2]]);
            all.append(&far);
            part.push(w.meshes.len() as u32);
            all.set_layer("normal", Domain::Corner, Data::V3(Arc::new((0..all.corners()).map(|_| relay_mesh::math::unit(r.v())).collect())));
            let mut by_point = vec![0u32; all.vertices()];
            for (t, v) in all.tris().enumerate() { for v in v { by_point[v as usize] = part[t] } }
            let given = super::mesh::give(&all);
            let mut cm = unsafe { super::mesh::c::mesh_copy(m, &given.m) };
            let (cp, cv) = (k.list(part.clone()), k.list(by_point.clone()));
            w.finish(&mut all, &part);
            unsafe { whole_finish(m, &cw, &mut cm, cp) };
            super::mesh::same(&format!("{what}: finished"), &all, &super::mesh::take(&cm));
            let (a2, c2) = (w.morphs(&all, &by_point), unsafe { whole_morphs(m, &cw, &cm, cv) });
            assert_eq!(a2.len(), c2.n);
            for (a, c) in a2.iter().zip(c2.get()) {
                assert_eq!(a.name, text(c.name));
                assert!(a.moves.iter().map(|(v, d)| (*v, d.map(f32::to_bits))).eq(c.moves.get().iter().map(|(v, d)| (*v, d.map(f32::to_bits)))), "{what}: {}", a.name);
            }
            f.skin = all.positions.iter().map(|p| w.held(*p)).collect();
            for (p, h) in all.positions.iter().zip(&f.skin) { let c = unsafe { whole_held(m, &cw, V3f(*p)) }; assert!(super::rig::hang(h) == c, "{what}: held {h:?}") }
            (f.mesh, f.mats) = (all, mats);
            // ---- where head and body meet; torn too
            for torn in [0., 0.0012, 0.02] {
                let mut g = f.clone();
                if torn > 0. { let slot = g.mats.iter().position(|m| m == "Head").unwrap_or(0) as u32; let on: std::collections::HashSet<u32> = { let of = g.mesh.u32s("mat").unwrap(); g.mesh.tris().enumerate().filter(|(t, _)| of[*t] == slot).flat_map(|(_, v)| v).collect() };
                    let at = g.mesh.positions.iter().enumerate().map(|(v, p)| if on.contains(&(v as u32)) { [p[0], p[1], p[2] + torn] } else { *p }).collect(); g.mesh.positions = Arc::new(at) }
                let mut cg = k.figure(&g);
                let mut s: CSeam = unsafe { std::mem::zeroed() };
                let (a, ok) = (neck::seam(&g, "Head", "Skin"), unsafe { seam_of(m, &cg, k.text("Head"), k.text("Skin"), &mut s) });
                assert_eq!(a.is_some(), ok, "{what}: seam");
                if let Some(a) = a { assert_eq!((a.long.to_bits(), a.apart.0.to_bits(), a.drawn.0.to_bits(), a.usual.to_bits(), vs(&[a.apart.1, a.drawn.1])), (s.long.to_bits(), s.apart.to_bits(), s.drawn.to_bits(), s.usual.to_bits(), vs(&[s.apart_at, s.drawn_at])), "{what}: seam {torn}") }
                let mut fix = null();
                let c = unsafe { seam_wrong(m, &cg, &mut fix) };
                match neck::wrong(&g) { Some((a, b)) => assert_eq!((a.as_str(), b), (text(c).as_str(), text(fix).as_str())), None => assert!(c.is_null()) }
                for mat in ["Eye", "nothing", "Teeth", "Head"] {
                    let mut b = g.clone();
                    let mut c = cg;
                    let (a, ok) = (relay_art::rig::face::add_eyes(&mut b, mat), unsafe { whole_eyes(m, &mut c, k.text(mat), &mut why) });
                    match a { Ok(()) => { assert!(ok); let own = k.figure(&b);
                        for (x, y) in own.joints.get().iter().zip(c.joints.get()) { assert_eq!((text(x.name), x.parent, vs(&[x.rest.t, x.rest.s]), x.rest.r.map(f32::to_bits)), (text(y.name), y.parent, vs(&[y.rest.t, y.rest.s]), y.rest.r.map(f32::to_bits)), "{what}: eyes") }
                        assert!(own.joints.n == c.joints.n && own.skin.get().iter().zip(c.skin.get()).all(|(a, b)| a == b), "{what}: eyes' skin"); } Err(e) => { assert!(!ok); assert_eq!(e, text(why)) } }
                }
                cg.loose = 0;
            }
            println!("{what}: {} {} triangles, {} more: {n} {a:.2} {c:.2}", h.kind, h.tris, more.len());
        }
    }
    println!("0 {files} recipes: {none_} with no people in them, {wrong} that are none by themselves; {people} people compared, {refused} of them refused, {twice} more the same as one before");
    assert!(people > 0);
    n
}
fn recipe_of(k: &mut Keep, h: &relay_art::rig::human::build::HumanRecipe) -> CRecipe { recipe(k, h) }
