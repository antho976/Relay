//! What the tests of c/built, check, query and service share: the C's structs, and the recipes there are.
#![allow(dead_code)]
use std::ffi::{c_char, c_void, CStr, CString};

#[repr(C)] pub struct List<T> { pub p: *const T, pub n: usize, pub cap: usize }
impl<T> List<T> { pub fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } pub fn none() -> List<T> { List { p: std::ptr::null(), n: 0, cap: 0 } } }
#[repr(C, align(16))] pub struct Mem(pub [u8; 128]);
#[repr(C)] pub struct Text { pub p: *const u8, pub n: usize }
impl Text { pub fn of(s: &str) -> Text { Text { p: s.as_ptr(), n: s.len() } } pub fn get(&self) -> String { if self.n == 0 { String::new() } else { String::from_utf8_lossy(unsafe { std::slice::from_raw_parts(self.p, self.n) }).into() } } }
#[repr(C)] pub struct Set { threads: u32, shelf: *const c_char }
#[repr(C)] pub struct Wrong { line: u32, col: u32, message: *const c_char, fix: *const c_char }
#[repr(C)] pub struct One { pub name: *const c_char, pub built: *const c_void, pub recipe: *const c_void, pub cached: bool, pub made: usize, pub kept: usize, pub ms: f64, pub is_piece: bool, pub at: [f32; 3] }
#[repr(C)] pub struct Far { tris: usize, glb: List<u8> }
#[repr(C)] pub struct How { worker: *const *const c_char, stopped: *const c_void, of: *const c_void, go_on: *const c_void, kept: [*const c_void; 4] }
#[repr(C, align(16))] pub struct Recipe([u8; 8192]);
extern "C" {
    pub fn mem_open(m: *mut Mem);
    pub fn mem_close(m: *mut Mem);
    fn make_open(set: *const Set) -> *mut c_void;
    fn make_close(t: *mut c_void);
    fn built_read(t: *mut c_void, m: *mut Mem, file: *const c_char, text: *const c_char, n: usize, out: *mut Recipe, w: *mut Wrong) -> bool;
    fn built_make(t: *mut c_void, m: *mut Mem, r: *const Recipe, root: *const c_char, only: *const *const c_char, many: usize, how: *const How, out: *mut List<One>, w: *mut Wrong) -> bool;
    fn built_far(b: *const c_void, n: *mut usize) -> *const Far;
    fn built_size() -> usize;
    pub fn tree_text(m: *mut Mem, t: *const c_void, pretty: bool) -> Text;
}
pub const FILE: &str = "recipe.star";
pub fn root() -> String { concat!(env!("CARGO_MANIFEST_DIR"), "/tests/whole").into() }
pub fn said(k: &str) -> Option<String> { std::env::var(k).ok() }
pub struct Tool(pub *mut c_void);
impl Tool { pub fn new(threads: u32) -> Tool { Tool(unsafe { make_open(&Set { threads, shelf: std::ptr::null() }) }) } }
impl Drop for Tool { fn drop(&mut self) { unsafe { make_close(self.0) } } }
pub fn json(m: *mut Mem, t: *const c_void) -> String { unsafe { tree_text(m, t, false) }.get() }
impl One {
    /// The key stands behind the name.
    pub fn key(&self) -> String { let k: [u8; 32] = unsafe { std::ptr::read((self.built as *const u8).add(8).cast()) }; k.iter().map(|b| format!("{b:02x}")).collect() }
    pub fn far(&self) -> Vec<usize> { let mut n = 0; let p = unsafe { built_far(self.built, &mut n) }; (0..n).map(|i| unsafe { (*p.add(i)).tris }).collect() }
}
fn told(w: &Wrong) -> String { format!("{}:{}: {}", w.line, w.col, unsafe { CStr::from_ptr(w.message) }.to_string_lossy()) }
pub fn read<T>(t: &Tool, text: &str, f: impl FnOnce(*mut Mem, &Recipe) -> T) -> Result<T, String> {
    unsafe {
        assert!(built_size() <= std::mem::size_of::<Recipe>());
        let mut m = Box::new(Mem([0; 128]));
        mem_open(&mut *m);
        let (mut r, mut w) = (Box::new(Recipe([0; 8192])), std::mem::zeroed::<Wrong>());
        let file = CString::new(FILE).unwrap();
        let out = if built_read(t.0, &mut *m, file.as_ptr(), text.as_ptr().cast(), text.len(), &mut *r, &mut w) { Ok(f(&mut *m, &r)) } else { Err(told(&w)) };
        mem_close(&mut *m);
        out
    }
}
pub fn made<T>(t: &Tool, text: &str, only: &[String], f: impl FnOnce(*mut Mem, &[One]) -> T) -> Result<T, String> {
    let apart: Option<Vec<CString>> = said("CHECK_APART").map(|p| vec![CString::new(p).unwrap(), CString::new("worker").unwrap()]);
    read(t, text, |m, r| unsafe {
        let names: Vec<CString> = only.iter().map(|n| CString::new(n.as_str()).unwrap()).collect();
        let names: Vec<_> = names.iter().map(|n| n.as_ptr()).collect();
        let words: Vec<_> = apart.iter().flatten().map(|w| w.as_ptr()).chain([std::ptr::null()]).collect();
        let how = How { worker: if apart.is_some() { words.as_ptr() } else { std::ptr::null() }, stopped: std::ptr::null(), of: std::ptr::null(), go_on: std::ptr::null(), kept: [std::ptr::null(); 4] };
        let (mut out, mut w, root) = (List::none(), std::mem::zeroed::<Wrong>(), CString::new(root()).unwrap());
        if built_make(t.0, m, r, root.as_ptr(), names.as_ptr(), names.len(), &how, &mut out, &mut w) { Ok(f(m, out.get())) } else { Err(told(&w)) }
    })?
}
pub fn recipes() -> Vec<(String, String)> {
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
pub fn small() -> Vec<(String, String)> {
    let before = "def keep(v):\n    k = type(v)\n    if k == \"solid\": a.add(v, \"Kept\")\n    elif k == \"field\": a.texture({\"First\": tex.layer(tex.ramp(v, [\"#201008\", \"#e0d0c0\"]), rough = v)}, size = 128)\n    elif k in (\"kit\", \"piece\"): a.add(v)\n    elif k in (\"layer\", \"material\"): a.texture({\"First\": v}, size = 128)\na = Asset(\"SM_Q\")\ns = solid.box((1, 1, 1))\na.add(s, \"First\")\nrng = Rng(\"x\")\nm = physics.sim(\"AN_M\")\n";
    let calls = include_str!("../c_recipe/calls.txt").lines().take_while(|l| *l != "# wrong as they stand").filter(|l| !l.trim().is_empty() && !l.starts_with('#')).enumerate().map(|(i, l)| (format!("call:{i} {l}"), format!("{before}keep({l})\na.done()\n"))).collect::<Vec<_>>();
    let quoted = quoted().into_iter().filter(|q| q.1.contains("SM_Q")).map(|(n, q)| (format!("quoted:{n}"), if q.contains(".done(") { q } else { q + "a.done()\n" }));
    calls.into_iter().chain(quoted).collect()
}
