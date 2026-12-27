//! A recipe's assets made by the C with all that is said of them (c/built), and checked (c/check), against the Rust: keys, sparser versions,
//! pieces and where they stood, and every finding, as the JSON an answer has, by the usual rules and by others made up.
//!
//! `CHECK=<word>` for the recipes with that in their names, `CHECK_ASSET=` for some assets, `CHECK_APART=<program>` to make each in a process of its own.

use relay_art as art;
use std::ffi::{c_char, c_void, CStr, CString};

#[path = "c_check/more.rs"] mod more;
use more::*;

#[repr(C)] struct Rules { matches: List<*const c_char>, name: *const c_char, budget: u64, max_materials: u64, max_hull_verts: u64, closed: bool, size_min: [f32; 3], size_max: [f32; 3], pivot: *const c_char, prefix: *const c_char, collision: *const c_char, texel: f32, texels: [f32; 2], texture_max: u32, texture_mb: f32, has_close: bool, close: bool }
#[repr(C)] struct Said { asset: *const c_char, class: *const c_char, ok: bool, tris: usize, findings: List<u8> }
extern "C" {
    fn check_asset(m: *mut Mem, b: *const c_void, r: *const c_void, rules: *const Rules, threads: u32) -> Said;
    fn check_tree(m: *mut Mem, c: *const Said) -> *const c_void;
}

struct Words(Vec<CString>);
impl Words { fn of(&mut self, s: &str) -> *const c_char { self.0.push(CString::new(s).unwrap()); self.0.last().unwrap().as_ptr() } }
fn rules(r: &art::check::Rules, w: &mut Words) -> Rules {
    Rules { matches: List::none(), name: w.of(&r.name), budget: r.budget as u64, max_materials: r.max_materials as u64, max_hull_verts: r.max_hull_verts as u64, closed: r.closed, size_min: r.size_min, size_max: r.size_max, pivot: w.of(&r.pivot), prefix: w.of(&r.name_prefix), collision: w.of(&r.collision), texel: r.texel, texels: r.texels, texture_max: r.texture_max, texture_mb: r.texture_mb, has_close: r.close.is_some(), close: r.close == Some(true) }
}
fn several() -> Vec<art::check::Rules> {
    let u = art::check::Rules::default();
    vec![u.clone(),
        art::check::Rules { name: "small".into(), budget: 60, max_materials: 1, max_hull_verts: 7, closed: true, size_min: [0.3; 3], size_max: [1.2, 0.8, 0.45], pivot: "base".into(), name_prefix: "S_".into(), collision: "none".into(), texel: 3.7, texels: [2000., 3000.], texture_max: 64, texture_mb: 0.1, close: Some(true), ..u.clone() },
        art::check::Rules { name: "middle \"x\"".into(), budget: 900, pivot: "center".into(), collision: "required".into(), size_min: [1e-7, 2.5, 0.1], size_max: [3e20, 1e7, 0.33], texel: 0.21, close: Some(false), ..u.clone() }]
}

#[test]
fn every_asset_is_said_the_same() {
    let (want, some) = (said("CHECK").unwrap_or("home.star".into()), said("CHECK_ASSET").unwrap_or_default());
    let all = if want.contains(':') { small() } else { recipes() };
    let (mut n, mut found, mut later, mut wrongs, mut looks, mut pieces, mut lods, mut bad) = (0, 0, std::collections::BTreeMap::<String, usize>::new(), 0, 0, 0, 0, Vec::new());
    for (name, text) in all.iter().filter(|r| r.0.contains(&want)) {
        let engine = art::engine::Engine::default();
        let tool = Tool::new(2);
        let recipe = match engine.recipe(FILE, text) {
            Ok(r) => r,
            Err(e) => { match read(&tool, text, |_, _| ()) { Err(c) if c == format!("{}:{}: {}", e.at.line, e.at.col, e.message) => wrongs += 1, Err(c) if c.contains("not in C yet") => {} c => bad.push(format!("{name}: {e}\n  C {c:?}")) } continue }
        };
        for a in recipe.assets.iter().filter(|a| a.done.is_some() && a.name.contains(&some)) {
            let only = [a.name.clone()];
            let c = made(&tool, text, &only, |m, ones| {
                ones.iter().map(|o| {
                    let mut w = Words(Vec::new());
                    let said: Vec<String> = several().iter().map(|r| { let r = rules(r, &mut w); unsafe { let s = check_asset(m, o.built, o.recipe, &r, 2); json(m, check_tree(m, &s)) } }).collect();
                    (unsafe { CStr::from_ptr(o.name) }.to_string_lossy().to_string(), o.at, o.key(), o.far(), said)
                }).collect::<Vec<_>>()
            });
            let c = match c { Ok(c) => c, Err(w) if w.contains("not in C yet") => { *later.entry(w[w.find("not in C").unwrap()..].to_string()).or_default() += 1; continue } Err(w) => { match engine.build_in(Some(std::path::Path::new(&root())), FILE, text, &only) { Err(e) if w == format!("{}:{}: {}", e.at.line, e.at.col, e.message) => wrongs += 1, _ => bad.push(format!("{name} {}: C {w}", a.name)) } continue } };
            let (_, r, _) = engine.build_in(Some(std::path::Path::new(&root())), FILE, text, &only).unwrap_or_else(|e| panic!("{name} {}: {e}", a.name));
            if r.len() != c.len() { bad.push(format!("{name} {}: {} things, C {}", a.name, r.len(), c.len())); continue }
            for (r, c) in r.iter().zip(&c) {
                n += 1;
                let of = recipe.assets.iter().find(|x| x.name == r.name);
                let same = (r.name.clone(), r.at.unwrap_or_default(), art::cache::hex(&r.built.key), r.built.lods.iter().map(|l| l.0).collect::<Vec<_>>());
                if (&same.0, &same.1, &same.2, &same.3) != (&c.0, &c.1, &c.2, &c.3) { bad.push(format!("{name} {same:?}\n  C {:?}", (&c.0, &c.1, &c.2, &c.3))) }
                looks += r.built.looks.len(); pieces += r.at.is_some() as usize; lods += r.built.lods.len();
                for (rules, c) in several().iter().zip(&c.4) {
                    let s = art::check::check(&r.built, of, rules);
                    found += s.findings.len();
                    let s = serde_json::to_string(&serde_json::to_value(&s).unwrap()).unwrap();
                    if &s != c { bad.push(format!("{name} {} by {}:\n    {s}\n  C {c}", r.name, rules.name)) }
                }
            }
        }
    }
    println!("{n} models and pieces ({pieces} pieces, {lods} sparser), {found} findings of 3 sets of rules, {looks} of them looks; {wrongs} wrong ones told the same; {} unlike", bad.len());
    later.iter().for_each(|(w, n)| println!("  {n:4} {w}"));
    assert!(bad.is_empty(), "{}", bad.iter().take(12).cloned().collect::<Vec<_>>().join("\n"));
}
