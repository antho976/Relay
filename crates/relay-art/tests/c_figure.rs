//! Whole figures made from recipes by the C alone (c/fig, asked by c/make), and by the Rust: the .glb and its sparser versions, byte for byte, and
//! what is wrong with one told in the same words at the same place.
//!
//! `FIGURE=<word>` for the texts with that in their names (else tests/c_figure/ and the figures quoted in the tool's own tests), `ONE=<word>` for some
//! figures, `SAVE=<folder>` for the files of both, `THREADS=` for the C (2), `TOLD=1` says each; `TEXT=<file>` for one recipe alone. One that ends in "not in C yet" is counted and named; it is made by the Rust no more.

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
#[repr(C)] struct Want { still: bool, clips: *const *const c_char, many: usize }
extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn make_open(set: *const Set) -> *mut c_void;
    fn make_close(t: *mut c_void);
    fn make_looked(t: *mut c_void, m: *mut Mem, ask: *const Ask, name: *const c_char, want: *const Want, glb: *mut List<u8>, unmade: *mut List<*const c_char>, wrong: *mut Wrong) -> bool;
    fn make_recipe(t: *mut c_void, m: *mut Mem, ask: *const Ask, out: *mut List<File>, notes: *mut List<*const c_char>, wrong: *mut Wrong) -> bool;
}
const FILE: &str = "recipe.star";
type Files = BTreeMap<String, Vec<u8>>;

/// Where recipes read models from: what tests/whole/files.star reads is there. Those that read a body have a folder made for them, with a man in it
/// who walks and waves, facing another way.
struct Root(String, bool);
impl Root {
    fn of(text: &str) -> Root {
        if !text.contains("man.glb") { return Root(concat!(env!("CARGO_MANIFEST_DIR"), "/tests/whole").into(), false) }
        let to = String::from_utf8(std::process::Command::new("mktemp").arg("-d").output().unwrap().stdout).unwrap().trim().to_string();
        assert!(!to.is_empty(), "no folder to be had");
        let e = art::engine::Engine::default();
        let r = e.recipe(FILE, "f = Figure('SK_Man')\nf.human(height=1.95, tris=4000)\nf.clip('Walk', loop=True).walk(1.5)\nf.clip('Wave').gesture('wave')\nf.done()").unwrap();
        std::fs::write(format!("{to}/man.glb"), art::rig::glb::write(&e.figures(None, &r, &[]).unwrap()[0].figure)).unwrap();
        std::fs::copy(concat!(env!("CARGO_MANIFEST_DIR"), "/tests/c_fig/body.fbx"), format!("{to}/body.fbx")).unwrap();
        Root(to, true)
    }
}
impl Drop for Root { fn drop(&mut self) { if self.1 { for f in ["man.glb", "body.fbx"] { let _ = std::fs::remove_file(format!("{}/{f}", self.0)); } let _ = std::fs::remove_dir(&self.0); } } }
struct Tool(*mut c_void);
impl Tool { fn new(threads: u32) -> Tool { Tool(unsafe { make_open(&Set { threads, shelf: std::ptr::null() }) }) } }
impl Drop for Tool { fn drop(&mut self) { unsafe { make_close(self.0) } } }
fn in_c(t: &Tool, root: &str, text: &str, only: &[String]) -> Result<Files, String> {
    unsafe {
        let mut m = Mem([0; 128]);
        mem_open(&mut m);
        let names: Vec<CString> = only.iter().map(|n| CString::new(n.as_str()).unwrap()).collect();
        let names: Vec<_> = names.iter().map(|n| n.as_ptr()).collect();
        let (file, root) = (CString::new(FILE).unwrap(), CString::new(root).unwrap());
        let ask = Ask { file: file.as_ptr(), text: text.as_ptr().cast(), n: text.len(), root: root.as_ptr(), only: names.as_ptr(), many: names.len() };
        let (mut out, mut notes, mut wrong) = (List::none(), List::none(), std::mem::zeroed::<Wrong>());
        let ok = make_recipe(t.0, &mut m, &ask, &mut out, &mut notes, &mut wrong);
        let r = if ok { Ok(out.get().iter().map(|f| (CStr::from_ptr(f.name).to_string_lossy().into(), f.b.get().to_vec())).collect()) } else { Err(format!("{}:{}: {}", wrong.line, wrong.col, CStr::from_ptr(wrong.message).to_string_lossy())) };
        mem_close(&mut m);
        r
    }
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
fn in_rust(e: &art::engine::Engine, root: &str, recipe: &art::recipe::Recipe, name: &str) -> Result<Files, String> {
    let made = e.figures(Some(std::path::Path::new(root)), recipe, &[name.to_string()]).map_err(|e| format!("{}:{}: {}", e.at.line, e.at.col, e.message))?;
    let mut out = Files::new();
    for m in &made {
        out.insert(format!("{name}.glb"), art::rig::glb::write(&m.figure));
        for (i, l) in m.lods.iter().enumerate() { out.insert(format!("{name}_LOD{}.glb", i + 1), art::rig::glb::write(l)); }
        // Pictures that go beside it, as src/service.rs names them.
        for x in m.figure.maps.iter().flat_map(|x| x.all()).filter(|x| x.out != art::tex::Out::Glb) { for (end, b) in x.beside(false) { out.insert(format!("T_{}_{end}", art::tex::bare(&x.material)), b.to_vec()); } }
    }
    Ok(out)
}
fn moves(text: &str) -> bool { text.contains("Figure(") || text.contains("physics.sim(") }
fn said(k: &str) -> Option<String> { std::env::var(k).ok() }
fn own() -> Vec<(String, String)> {
    if let Some(t) = said("TEXT") { return vec![("own/text".into(), std::fs::read_to_string(t).unwrap())] }
    let mut v: Vec<_> = std::fs::read_dir(concat!(env!("CARGO_MANIFEST_DIR"), "/tests/c_figure")).into_iter().flatten().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "star")).collect();
    v.sort();
    v.into_iter().flat_map(|p| {
        let t = std::fs::read_to_string(&p).unwrap();
        // Several recipes a file, each after a line that begins with `# ---`.
        t.split("# ---").filter(|s| moves(s)).enumerate().map(|(i, s)| (format!("own/{}#{i}{}", p.file_name().unwrap().to_string_lossy(), s.lines().next().unwrap_or("")), format!("#{s}"))).collect::<Vec<_>>()
    }).collect()
}

#[test]
fn every_figure_is_the_same() {
    let want = said("FIGURE").unwrap_or("own/".into());
    let (some, told) = (said("ONE").unwrap_or_default(), said("TOLD").is_some());
    let threads = said("THREADS").and_then(|t| t.parse().ok()).unwrap_or(2);
    let from = said("FROM").map_or(0, |p| p.parse::<usize>().unwrap());
    let (part, parts) = (said("PART").map_or(0, |p| p.parse().unwrap()), said("PARTS").map_or(1, |p| p.parse().unwrap()));
    let (mut bad, mut later, mut good, mut files, mut bytes, mut wrongs, mut met) = (Vec::new(), BTreeMap::<String, usize>::new(), 0, 0, 0, 0, 0);
    let (mut all_c, mut all_r) = (0., 0.);
    let all: Vec<_> = own().into_iter().chain(recipes()).chain(quoted()).filter(|r| moves(&r.1) && r.0.contains(&want)).collect();
    for (name, text) in all.iter().enumerate().filter(|r| r.0 >= from && r.0 % parts == part).map(|r| r.1) {
        let root = Root::of(text);
        let engine = art::engine::Engine::default();
        let tool = Tool::new(threads);
        let recipe = match engine.recipe(FILE, text) { Ok(r) => r, Err(e) => { if name.starts_with("own/") { println!("BAD  {name} is no recipe: {}: {}", e.at.line, e.message); bad.push(name.clone()) } continue } };
        for f in recipe.figures.iter().filter(|f| f.name.contains(&some)) {
            met += 1;
            let t = Instant::now();
            let c = in_c(&tool, &root.0, text, &[f.name.clone()]);
            let c_s = t.elapsed().as_secs_f64();
            if let Err(w) = &c { if let Some(i) = w.find("not in C yet") { *later.entry(w[i..].to_string()).or_default() += 1; if told { println!("     {name} {}: {w}", f.name) } continue } }
            let t = Instant::now();
            let r = in_rust(&engine, &root.0, &recipe, &f.name);
            let r_s = t.elapsed().as_secs_f64();
            let (c, r) = match (c, r) {
                (Ok(c), Ok(r)) => (c, r),
                (Err(c), Err(r)) if c == r => { wrongs += 1; if told { println!("wrong {name} {}: {c}", f.name) } continue }
                (c, r) => { let u = format!("{name} {}: {:?}\n  C {:?}", f.name, r.map(|f| f.len()), c.map(|f| f.len())); println!("BAD  {u}"); bad.push(u); continue }
            };
            let mut unlikes = Vec::new();
            if let Some(d) = said("SAVE") { for (of, l) in [("rust", &r), ("c", &c)] { std::fs::create_dir_all(format!("{d}/{of}")).unwrap(); l.iter().for_each(|(n, b)| std::fs::write(format!("{d}/{of}/{n}"), b).unwrap()) } }
            if r.keys().ne(c.keys()) { unlikes.push(format!("files {:?}\n  C {:?}", r.keys(), c.keys())) }
            for (f, b) in &r { let Some(k) = c.get(f) else { continue }; files += 1; bytes += b.len(); if k != b { unlikes.push(unlike(f, b, k)) } }
            all_c += c_s; all_r += r_s;
            if told || !unlikes.is_empty() { println!("{} {name} {}: {} files, C {c_s:.3} s, Rust {r_s:.3} s", if unlikes.is_empty() { "ok  " } else { "BAD " }, f.name, r.len()) }
            if unlikes.is_empty() { good += 1 } else { unlikes.iter().take(3).for_each(|u| println!("       {u}")); bad.push(format!("{name} {}", f.name)) }
        }
    }
    println!("{met} figures of {} texts: {good} the same, {files} files, {bytes} bytes; {wrongs} wrong ones told the same; {} unlike; C {all_c:.1} s, Rust {all_r:.1} s", all.len(), bad.len());
    later.iter().for_each(|(w, n)| println!("  {n:4} {w}"));
    assert!(bad.is_empty() && good + wrongs > 0, "{} unlike:\n{}", bad.len(), bad.join("\n"));
}

/// A figure as it stands and in one clip, with what of it was left out (src/want.rs).
#[test]
fn only_what_is_asked_for_is_made() {
    use art::want::Want as W;
    let body = "f = Figure('A')\nf.human(tris=5000)\nf.shoes('ankle', 'Leather')\n";
    let cape = "f.add(cloth.cape(.9, on=f, fabric='silk'), 'Veil', bone='spine_05', swing=True)\n";
    let clips = "f.done()\nf.clip('Ease', loop=True).idle(.5)\nf.clip('Go').use(clip='Ease')\nf.clip('Kneel').go('kneel', knees=1)\n";
    let hair = "f.hair('long', '#5b3a21')\n";
    for text in [format!("{body}{clips}"), format!("{body}{cape}{clips}"), format!("{body}{hair}{clips}")] {
        let engine = art::engine::Engine::default();
        let recipe = engine.recipe(FILE, &text).unwrap_or_else(|e| panic!("{}: {}", e.at.line, e.message));
        let tool = Tool::new(2);
        for clip in [None, Some("Go"), Some("Run")] {
            let mut r = engine.figures_for(None, &recipe, &[], &W::of(clip)).unwrap();
            let r = r.remove(0);
            unsafe {
                let mut m = Mem([0; 128]);
                mem_open(&mut m);
                let (file, root, name, clip_) = (CString::new(FILE).unwrap(), CString::new("").unwrap(), CString::new("A").unwrap(), clip.map(|c| CString::new(c).unwrap()));
                let ask = Ask { file: file.as_ptr(), text: text.as_ptr().cast(), n: text.len(), root: root.as_ptr(), only: std::ptr::null(), many: 0 };
                let one = clip_.as_ref().map(|c| [c.as_ptr()]);
                let want = Want { still: clip.is_none(), clips: one.as_ref().map_or(std::ptr::null(), |c| c.as_ptr()), many: one.iter().len() };
                let (mut glb, mut unmade, mut wrong) = (List::none(), List::none(), std::mem::zeroed::<Wrong>());
                assert!(make_looked(tool.0, &mut m, &ask, name.as_ptr(), &want, &mut glb, &mut unmade, &mut wrong), "{clip:?}: {}", CStr::from_ptr(wrong.message).to_string_lossy());
                assert_eq!(unmade.get().iter().map(|n| CStr::from_ptr(*n).to_string_lossy().to_string()).collect::<Vec<_>>(), r.unmade, "{clip:?} of {text}");
                let b = art::rig::glb::write(&r.figure);
                assert!(b == glb.get(), "{clip:?} of {text}: {}", unlike("A.glb", &b, glb.get()));
                mem_close(&mut m);
            }
        }
    }
}
