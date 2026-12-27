//! A recipe made into its files by the C alone (c/make), and by the Rust: every asset by its name, the .glb, its sparser versions, its pieces,
//! every picture beside it, and every tile, byte for byte.
//!
//! `WHOLE=<word>` for the recipes with that in their names (else those of recipes/), `WHOLE_ASSET=<word>` for some assets, `THREADS=` for the C (2).
//! `WHOLE_TOLD=1` says each asset. A thing that ends in "not in C yet" is counted and named; it is made by the Rust no more.

use relay_art as art;
use std::collections::BTreeMap;
use std::ffi::{c_char, c_void, CStr, CString};
use std::time::Instant;

#[repr(C)] struct List<T> { p: *const T, n: usize, cap: usize }
impl<T> List<T> { fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } fn none() -> List<T> { List { p: std::ptr::null(), n: 0, cap: 0 } } }
#[repr(C, align(16))] struct Mem([u8; 128]);
#[repr(C)] struct Set { threads: u32, shelf: *const c_char }
#[repr(C)] struct File { name: *const c_char, b: List<u8> }
#[repr(C)] struct Wrong { line: u32, col: u32, message: *const c_char, fix: *const c_char }
#[repr(C)] struct Ask { file: *const c_char, text: *const c_char, n: usize, root: *const c_char, only: *const *const c_char, many: usize }
extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn make_open(set: *const Set) -> *mut c_void;
    fn make_close(t: *mut c_void);
    fn make_recipe(t: *mut c_void, m: *mut Mem, ask: *const Ask, out: *mut List<File>, notes: *mut List<*const c_char>, wrong: *mut Wrong) -> bool;
}
const FILE: &str = "recipe.star";
type Files = BTreeMap<String, Vec<u8>>;

/// Where recipes read models from: what tests/whole/files.star reads is there.
fn root() -> String { concat!(env!("CARGO_MANIFEST_DIR"), "/tests/whole").into() }
struct Tool(*mut c_void);
impl Tool { fn new(threads: u32) -> Tool { Tool(unsafe { make_open(&Set { threads, shelf: std::ptr::null() }) }) } }
impl Drop for Tool { fn drop(&mut self) { unsafe { make_close(self.0) } } }
fn in_c(t: &Tool, text: &str, only: &[String]) -> Result<Files, String> {
    unsafe {
        let mut m = Mem([0; 128]);
        mem_open(&mut m);
        let names: Vec<CString> = only.iter().map(|n| CString::new(n.as_str()).unwrap()).collect();
        let names: Vec<_> = names.iter().map(|n| n.as_ptr()).collect();
        let (file, root) = (CString::new(FILE).unwrap(), CString::new(root()).unwrap());
        let ask = Ask { file: file.as_ptr(), text: text.as_ptr().cast(), n: text.len(), root: root.as_ptr(), only: names.as_ptr(), many: names.len() };
        let (mut out, mut notes, mut wrong) = (List::none(), List::none(), std::mem::zeroed::<Wrong>());
        let ok = make_recipe(t.0, &mut m, &ask, &mut out, &mut notes, &mut wrong);
        let r = if ok { Ok(out.get().iter().map(|f| (CStr::from_ptr(f.name).to_string_lossy().into(), f.b.get().to_vec())).collect()) } else { Err(format!("{}:{}: {}", wrong.line, wrong.col, CStr::from_ptr(wrong.message).to_string_lossy())) };
        mem_close(&mut m);
        r
    }
}
fn in_rust(e: &art::engine::Engine, text: &str, only: &[String]) -> Result<Files, String> {
    let (recipe, made, _) = e.build_in(Some(std::path::Path::new(&root())), FILE, text, only).map_err(|e| format!("{}:{}: {}", e.at.line, e.at.col, e.message))?;
    let mut out = Files::new();
    for o in &made {
        out.insert(format!("{}.glb", o.name), o.built.glb.clone());
        for (i, l) in o.built.lods.iter().enumerate() { out.insert(format!("{}_LOD{}.glb", o.name, i + 1), l.1.clone()); }
        for m in o.built.finished.maps.iter().flat_map(|m| m.all()).filter(|m| m.out != art::tex::Out::Glb) {
            for (end, b) in m.beside(false) { out.insert(format!("T_{}_{end}", art::tex::bare(&m.material)), b.to_vec()); }
        }
    }
    for t in recipe.tiles.iter().filter(|t| only.is_empty() || only.contains(&t.name)) { for (end, b) in e.tile(t).0.beside(false) { out.insert(format!("{}_{end}", t.name), b.to_vec()); } }
    Ok(out)
}

fn doc(b: &[u8]) -> Option<(serde_json::Value, &[u8])> {
    if b.len() < 20 || &b[..4] != b"glTF" { return None }
    let n = u32::from_le_bytes(b[12..16].try_into().unwrap()) as usize;
    Some((serde_json::from_slice(&b[20..20 + n]).ok()?, &b[28 + n..]))
}
/// Where two files begin to be unlike, in words; pictures with the same pixels in other bytes are told apart from the rest.
fn unlike(name: &str, a: &[u8], b: &[u8]) -> String {
    if let (Some((x, p)), Some((y, q))) = (doc(a), doc(b)) {
        let views = |v: &serde_json::Value| v["bufferViews"].as_array().unwrap().iter().map(|v| (v["byteOffset"].as_u64().unwrap_or(0) as usize, v["byteLength"].as_u64().unwrap() as usize)).collect::<Vec<_>>();
        let (v, w) = (views(&x), views(&y));
        let mut said = Vec::new();
        if v.len() != w.len() { said.push(format!("{} views, C {}", v.len(), w.len())) }
        for (i, (v, w)) in v.iter().zip(&w).enumerate() {
            let (s, t) = (&p[v.0..v.0 + v.1], &q[w.0..w.0 + w.1]);
            if s == t { continue }
            if s.starts_with(b"\x89PNG") { said.push(format!("view {i}: {}", unlike("picture.png", s, t))); continue }
            let n = s.chunks(4).zip(t.chunks(4)).filter(|x| x.0 != x.1).count();
            said.push(format!("view {i}: {} bytes, C {}, {n} numbers of {} differ", v.1, w.1, v.1 / 4));
        }
        if x["materials"] != y["materials"] { said.push(format!("materials\n    {}\n  C {}", x["materials"], y["materials"])) }
        if said.is_empty() { said.push(format!("words\n    {}\n  C {}", x.to_string().chars().take(600).collect::<String>(), y.to_string().chars().take(600).collect::<String>())) }
        return format!("{name}: {}", said.join("; "));
    }
    if a.starts_with(b"\x89PNG") {
        let px = |b: &[u8]| -> Option<(u32, u32, Vec<u8>)> { let mut r = png::Decoder::new(std::io::Cursor::new(b)).read_info().ok()?; let mut v = vec![0; r.output_buffer_size()?]; let i = r.next_frame(&mut v).ok()?; Some((i.width, i.height, v)) };
        let (x, y) = (px(a), px(b));
        if x.is_some() && x == y { return format!("{name}: SAME PIXELS, {} bytes, C {}", a.len(), b.len()) }
        if let (Some(x), Some(y)) = (x, y) { return format!("{name}: {}x{}, C {}x{}, {} of {} bytes differ", x.0, x.1, y.0, y.1, x.2.iter().zip(&y.2).filter(|p| p.0 != p.1).count(), x.2.len()) }
    }
    format!("{name}: {} bytes, C {}, unlike from {:?} on", a.len(), b.len(), a.iter().zip(b).position(|p| p.0 != p.1))
}

fn recipes() -> Vec<(String, String)> {
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let listed = |d: &str, end: &str| { let mut v: Vec<_> = std::fs::read_dir(here.join(d)).into_iter().flatten().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == end)).collect(); v.sort(); v };
    let mut out = Vec::new();
    for p in listed("recipes", "star") { out.push((format!("recipes/{}", p.file_name().unwrap().to_string_lossy()), std::fs::read_to_string(&p).unwrap())) }
    for p in listed("tests", "rs").into_iter().chain(listed("src", "rs")).filter(|p| !p.file_name().unwrap().to_string_lossy().starts_with("c_")) {
        let (t, name) = (std::fs::read_to_string(&p).unwrap(), p.file_name().unwrap().to_string_lossy().to_string());
        for (i, s) in t.split("r#\"").skip(1).enumerate() { let s = s.split("\"#").next().unwrap(); if s.contains('(') { out.push((format!("{name}#{i}"), s.to_string())) } }
    }
    let art = std::fs::read_to_string(here.join("../../docs/ART.md")).unwrap();
    for (i, s) in art.split("```").skip(1).step_by(2).enumerate() { out.push((format!("ART.md#{i}"), s.split_once('\n').map_or("", |s| s.1).to_string())) }
    for p in listed("tests/whole", "star") { out.push((format!("whole/{}", p.file_name().unwrap().to_string_lossy()), std::fs::read_to_string(&p).unwrap())) }
    out
}
/// Every text in quotes of the tool's own sources that calls something: most are recipes of a line or a few.
fn quoted() -> Vec<(String, String)> {
    fn walk(d: &std::path::Path, out: &mut Vec<std::path::PathBuf>) { for f in std::fs::read_dir(d).unwrap().flatten() { let p = f.path(); if p.is_dir() { walk(&p, out) } else if p.extension().is_some_and(|e| e == "rs") { out.push(p) } } }
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let mut files = Vec::new();
    walk(&here.join("src"), &mut files); walk(&here.join("tests"), &mut files); files.sort();
    let mut out = Vec::new();
    for p in files.iter().filter(|p| !p.file_name().unwrap().to_string_lossy().starts_with("c_")) {
        let t = std::fs::read_to_string(p).unwrap();
        let (b, mut i, mut n) = (t.as_bytes(), 0, 0);
        while i < b.len() {
            match b[i] {
                b'/' if b[i..].starts_with(b"//") => while i < b.len() && b[i] != b'\n' { i += 1 },
                b'\'' if b.get(i + 2) == Some(&b'\'') => i += 3,
                b'\'' if b.get(i + 1) == Some(&b'\\') => i += 4,
                b'r' if b[i..].starts_with(b"r#\"") => i += 3 + t[i + 3..].find("\"#").unwrap_or(0) + 2,
                b'"' => {
                    let mut s = Vec::new(); i += 1;
                    while i < b.len() && b[i] != b'"' {
                        if b[i] == b'\\' && i + 1 < b.len() {
                            i += 2;
                            match b[i - 1] { b'n' => s.push(b'\n'), b't' => s.push(b'\t'), b'\n' => while i < b.len() && b[i].is_ascii_whitespace() { i += 1 }, c => s.push(c) }
                        } else { s.push(b[i]); i += 1 }
                    }
                    i += 1; n += 1;
                    let s = String::from_utf8_lossy(&s).replace("{{", "{").replace("}}", "}");
                    if s.contains('(') && s.contains(')') { out.push((format!("{}\"{n}", p.file_name().unwrap().to_string_lossy()), format!("a = Asset(\"SM_Q\")\ns = solid.box((1, 1, 1))\n{s}\n"))); if s.contains("Asset(") { out.push((format!("{}\"{n}'", p.file_name().unwrap().to_string_lossy()), s)) } }
                }
                _ => i += 1,
            }
        }
    }
    out
}
/// The same, each made whole, and every call there is by itself, on a box. What one of them does to a picture is seen on a painted box.
fn small() -> Vec<(String, String)> {
    let before = "def keep(v):\n    k = type(v)\n    if k == \"solid\": a.add(v, \"Kept\")\n    elif k == \"field\": a.texture({\"First\": tex.layer(tex.ramp(v, [\"#201008\", \"#e0d0c0\"]), rough = v)}, size = 128)\n    elif k in (\"kit\", \"piece\"): a.add(v)\n    elif k in (\"layer\", \"material\"): a.texture({\"First\": v}, size = 128)\na = Asset(\"SM_Q\")\ns = solid.box((1, 1, 1))\na.add(s, \"First\")\nrng = Rng(\"x\")\nm = physics.sim(\"AN_M\")\n";
    let calls = include_str!("c_recipe/calls.txt").lines().take_while(|l| *l != "# wrong as they stand").filter(|l| !l.trim().is_empty() && !l.starts_with('#')).enumerate().map(|(i, l)| (format!("call:{i} {l}"), format!("{before}keep({l})\na.done()\n"))).collect::<Vec<_>>();
    let quoted = quoted().into_iter().filter(|q| q.1.contains("SM_Q")).map(|(n, q)| (format!("quoted:{n}"), if q.contains(".done(") { q } else { q + "a.done()\n" }));
    calls.into_iter().chain(quoted).collect()
}
fn said(k: &str) -> Option<String> { std::env::var(k).ok() }

#[test]
fn every_asset_is_the_same() {
    let want = said("WHOLE").unwrap_or("recipes/".into());
    let some = said("WHOLE_ASSET").unwrap_or_default();
    let threads = said("THREADS").and_then(|t| t.parse().ok()).unwrap_or(2);
    let told = said("WHOLE_TOLD").is_some();
    let (mut bad, mut later, mut good, mut files, mut bytes, mut wrongs, mut packed) = (Vec::new(), BTreeMap::<String, usize>::new(), 0, 0, 0, 0, 0);
    let (part, parts) = (said("PART").map_or(0, |p| p.parse().unwrap()), said("PARTS").map_or(1, |p| p.parse().unwrap()));
    let all = if want.contains(':') { small() } else { recipes() };
    for (name, text) in all.iter().filter(|r| r.0.contains(&want)).enumerate().filter(|r| r.0 % parts == part).map(|r| r.1) {
        if told { println!("- {name}") }
        let engine = art::engine::Engine::default();
        let tool = Tool::new(threads);
        let t = Instant::now();
        let read = engine.recipe(FILE, text);
        let read_s = t.elapsed().as_secs_f64();
        if told { println!("     read by the Rust in {read_s:.3} s") }
        let recipe = match read {
            Ok(r) => r,
            Err(e) => {
                let r = format!("{}:{}: {}", e.at.line, e.at.col, e.message);
                match in_c(&tool, text, &[]) { Err(c) if c == r => wrongs += 1, Err(c) if c.contains("not in C yet") => {} c => bad.push(format!("{name}: {r}\n  C {:?}", c.map(|_| "made"))) }
                continue
            }
        };
        let mut names: Vec<String> = recipe.assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.clone()).collect();
        names.extend(recipe.tiles.iter().map(|t| t.name.clone()));
        let (mut all_c, mut all_r, mut n, mut size) = (0., 0., 0, 0);
        for a in names.iter().filter(|a| a.contains(&some)) {
            let only = [a.clone()];
            let t = Instant::now();
            let c = in_c(&tool, text, &only);
            let c_s = t.elapsed().as_secs_f64();
            if let Err(w) = &c { if let Some(i) = w.find("not in C yet") { *later.entry(w[i..].to_string()).or_default() += 1; if told { println!("     {name} {a}: {w}") } continue } }
            let t = Instant::now();
            let r = in_rust(&engine, text, &only);
            let r_s = t.elapsed().as_secs_f64();
            let (c, r) = match (c, r) {
                (Ok(c), Ok(r)) => (c, r),
                (Err(c), Err(r)) if c == r => { wrongs += 1; continue }
                (c, r) => { bad.push(format!("{name} {a}: {:?}\n  C {:?}", r.map(|f| f.len()), c.map(|f| f.len()))); continue }
            };
            let mut unlikes = Vec::new();
            if r.keys().ne(c.keys()) { unlikes.push(format!("files {:?}\n  C {:?}", r.keys(), c.keys())) }
            for (f, b) in &r {
                let Some(k) = c.get(f) else { continue };
                files += 1; bytes += b.len(); size += b.len();
                if k != b { let u = unlike(f, b, k); if u.contains("SAME PIXELS") && !u.contains("differ") && !u.contains("materials") { packed += 1 } else { unlikes.push(u) } }
            }
            all_c += c_s; all_r += r_s; n += 1;
            if told || !unlikes.is_empty() { println!("{} {name} {a}: {} files, C {c_s:.3} s, Rust {r_s:.3} s", if unlikes.is_empty() { "ok  " } else { "BAD " }, r.len()) }
            if unlikes.is_empty() { good += 1 } else { unlikes.iter().take(6).for_each(|u| println!("       {u}")); bad.push(format!("{name} {a}")) }
        }
        if n > 0 && (told || !want.contains(':') || all_r > 1.) { println!("{name}: {n} things, {size} bytes, C {all_c:.3} s, Rust {all_r:.3} s") }
    }
    println!("{good} things the same, {files} files, {bytes} bytes; {packed} only packed otherwise; {wrongs} wrong ones told the same; {} unlike", bad.len());
    later.iter().for_each(|(w, n)| println!("  {n:4} {w}"));
    assert!(good + wrongs + packed + bad.len() > 0 || !later.is_empty(), "nothing called {want:?} {some:?} was found: nothing was compared");
    assert!(bad.is_empty(), "{} unlike:\n{}", bad.len(), bad.join("\n"));
}
