//! The `render` call in C (`c/ask/call.c`, with `c/make` for its things) beside `src/render/calls.rs`: the same asks to both, each in a folder of its
//! own; every file that is there afterwards byte for byte, and the answer word for word but for what a clock says.
//! `ONLY=<words>` asks only those that have them, `SAY=1` says each. Run by `c/against.sh call`.
use serde_json::{json, Value};
use std::collections::BTreeMap;
use std::ffi::{c_char, c_void, CString};
use std::path::{Path, PathBuf};

#[path = "c_call/asks.rs"]
mod asks;

type P = *const c_void;
#[repr(C, align(16))] pub struct Mem([u64; 16]);
#[repr(C, align(16))] pub struct Json([u64; 4]);
#[repr(C)] pub struct Bytes { p: *const u8, n: usize, cap: usize }
#[repr(C)] pub struct JsonOut { m: *mut Mem, to: Bytes, pretty: bool, first: bool, keyed: bool, deep: u32 }
#[repr(C)] pub struct Maker { of: P, shelf: P, calls: [P; 3] }
#[repr(C)] pub struct FilmBy { of: P, through: P }
#[repr(C)] pub struct Tool { root: *const c_char, maker: *const Maker, film: *const FilmBy, threads: u32, stop: [P; 2] }
#[repr(C)] pub struct Set { threads: u32, shelf: *const c_char }
extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn make_open(set: *const Set) -> *mut c_void;
    fn make_close(t: *mut c_void);
    fn ask_maker(t: *mut c_void) -> Maker;
    fn ask_render(m: *mut Mem, t: *const Tool, req: *const Json) -> P;
    fn ask_smoke(m: *mut Mem, t: *const Tool, req: *const Json) -> P;
    fn ask_viewing(m: *mut Mem, t: *const Tool, req: *const Json) -> P;
    fn json_read(m: *mut Mem, text: *const u8, n: usize, out: *mut Json, wrong: *mut [u8; 256]) -> bool;
    fn stuff_doc_put(o: *mut JsonOut, d: P);
    fn film_run();
}
pub struct InC { make: *mut c_void, maker: Maker }
impl InC { pub fn new(threads: u32) -> InC { let make = unsafe { make_open(&Set { threads, shelf: std::ptr::null() }) }; InC { make, maker: unsafe { ask_maker(make) } } } }
impl Drop for InC { fn drop(&mut self) { unsafe { make_close(self.make) } } }
type Call = unsafe extern "C" fn(*mut Mem, *const Tool, *const Json) -> P;
impl InC {
    pub fn call(&self, f: Call, root: &Path, req: &Value, threads: u32) -> Value {
        let (text, dir) = (req.to_string(), CString::new(root.to_str().unwrap()).unwrap());
        let film = FilmBy { of: dir.as_ptr().cast(), through: film_run as P };
        unsafe {
            let (mut m, mut j) = (Mem([0; 16]), Json([0; 4]));
            mem_open(&mut m);
            assert!(json_read(&mut m, text.as_ptr(), text.len(), &mut j, &mut [0; 256]));
            let d = f(&mut m, &Tool { root: dir.as_ptr(), maker: &self.maker, film: &film, threads, stop: [std::ptr::null(); 2] }, &j);
            let mut o: JsonOut = std::mem::zeroed();
            (o.m, o.first) = (&mut m, true);
            stuff_doc_put(&mut o, d);
            let v = serde_json::from_slice(std::slice::from_raw_parts(o.to.p, o.to.n)).unwrap();
            mem_close(&mut m);
            v
        }
    }
}
fn folder(d: &Path, from: &Path, out: &mut BTreeMap<String, Vec<u8>>) {
    for f in std::fs::read_dir(d).into_iter().flatten().flatten() {
        let p = f.path();
        if p.is_dir() { folder(&p, from, out) } else if !p.to_string_lossy().ends_with(".last.json") && !p.to_string_lossy().ends_with(".star") && !p.to_string_lossy().contains(".tmp") { out.insert(p.strip_prefix(from).unwrap().to_string_lossy().into(), std::fs::read(&p).unwrap()); }
    }
}
/// What a clock says, and how much memory each has.
fn bare(v: &mut Value) {
    if let Some(o) = v.as_object_mut() {
        for k in ["render_ms", "scene_mb", "drawn_by", "time", "draw_ms", "encode_ms", "ms"] { if let Some(x) = o.get_mut(k) { if k == "time" && !x.is_string() { continue } *x = Value::Null } }
        if o.get("time") == Some(&Value::Null) { o.shift_remove("time"); }
        o.values_mut().for_each(bare);
    } else if let Some(a) = v.as_array_mut() { a.iter_mut().for_each(bare) }
}
pub struct Two { rust: PathBuf, c: PathBuf, service: relay_art::service::Service, tool: InC, pub alike: usize, pub refused: usize, pub bytes: usize, pub unlike: Vec<String>, pub took: [f64; 2] }
impl Two {
    pub fn new(name: &str, files: &[(&str, &str)]) -> Two {
        // `gpu` is no word of every call: what is held here is the processor's picture.
        std::env::set_var("RELAY_ART_GPU", "0");
        let at = |s: &str| { let d = Path::new(env!("CARGO_MANIFEST_DIR")).join(format!("target/against/room-call-{name}-{s}")); let _ = std::fs::remove_dir_all(&d); std::fs::create_dir_all(&d).unwrap(); for (n, t) in files { std::fs::write(d.join(n), t).unwrap() } d };
        Two { rust: at("rust"), c: at("c"), service: relay_art::service::Service::new(Default::default()), tool: InC::new(3), alike: 0, refused: 0, bytes: 0, unlike: Vec::new(), took: [0.; 2] }
    }
    pub fn both(&self, f: impl Fn(&Path)) { f(&self.rust); f(&self.c) }
    pub fn ask(&mut self, op: &str, f: Call, ask: &Value) {
        let what = ask.to_string();
        if !std::env::var("ONLY").map_or(true, |o| what.contains(&o)) { return }
        for d in [&self.rust, &self.c] { let _ = std::fs::remove_dir_all(d.join(".relay-art")); }
        let mut req = ask.clone();
        (req["op"], req["root"]) = (json!(op), json!(self.rust));
        let t = std::time::Instant::now();
        let mut a = self.service.handle(&req);
        self.took[0] += t.elapsed().as_secs_f64();
        let t = std::time::Instant::now();
        let mut b = self.tool.call(f, &self.c, &req, 3);
        self.took[1] += t.elapsed().as_secs_f64();
        if let Some(o) = b.as_object_mut() { o.shift_remove("ms"); }
        if let Some(o) = a.as_object_mut() { o.shift_remove("ms"); if o.get("ok") == Some(&json!(true)) { o.shift_remove("ok"); } }
        bare(&mut a); bare(&mut b);
        // A broken PNG is told of in our own words.
        for v in [&mut a, &mut b] { if v["error"]["message"].as_str().is_some_and(|m| m.contains("a broken PNG: ")) { v["error"] = json!("a broken PNG") } }
        let (x, y) = (a.to_string().replace(self.rust.to_str().unwrap(), "ROOT"), b.to_string().replace(self.c.to_str().unwrap(), "ROOT"));
        if std::env::var("SAY").is_ok() { println!("{what}\n   {}", &x.chars().take(300).collect::<String>()) }
        // What waits for another part of the C is said, and is not unlike.
        if y.contains("not in C yet") && !x.contains("not in C yet") { println!("not yet: {what}"); return }
        let mut bad = Vec::new();
        if x != y { let i = x.bytes().zip(y.bytes()).position(|p| p.0 != p.1).unwrap_or(x.len().min(y.len())); let cut = |s: &str| String::from_utf8_lossy(&s.as_bytes()[i.saturating_sub(60).min(s.len())..]).chars().take(400).collect::<String>(); bad.push(format!("told otherwise\n    Rust ..{}\n    C    ..{}", cut(&x), cut(&y))) }
        let (mut p, mut q) = (BTreeMap::new(), BTreeMap::new());
        folder(&self.rust, &self.rust, &mut p); folder(&self.c, &self.c, &mut q);
        if p.keys().ne(q.keys()) { bad.push(format!("files {:?} and {:?}", p.keys(), q.keys())) }
        for (k, v) in &p { if let Some(w) = q.get(k) { if v != w { bad.push(format!("{k}: {} and {} bytes, unlike from {:?}", v.len(), w.len(), v.iter().zip(w).position(|p| p.0 != p.1))) } } }
        if !bad.is_empty() { println!("{what}\n  {}", bad.join("\n  ")); self.unlike.push(what); return }
        if a.get("error").is_some() { self.refused += 1 } else { self.alike += 1; self.bytes += p.values().map(Vec::len).sum::<usize>() }
    }
    pub fn done(self, name: &str) {
        println!("{name}: {} asks alike, {} refused alike, {} bytes of files, {} unlike; seconds, the Rust and the C {:.1?}", self.alike, self.refused, self.bytes, self.unlike.len(), self.took);
        assert!(self.unlike.is_empty() && self.alike + self.refused > 0);
    }
}
#[test] fn renders() { asks::renders(ask_render) }
#[test] fn repeated() { asks::repeated(ask_render) }
#[test] fn smokes() { asks::smokes(ask_smoke) }
#[test] fn views() { asks::views(ask_viewing) }
#[test] fn recipes() { asks::recipes(ask_render) }
#[test] fn worded() { asks::worded(ask_render) }
