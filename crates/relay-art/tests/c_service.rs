//! The service in C (c/service) against the Rust's: the same requests to both, each in a worktree of its own with the same files, and the answers
//! held letter by letter but for what is a time (`ms`, `eval_ms`, `paint_ms`); then every file of the two worktrees.
//!
//! `SERVICE=<word>` for the recipes with that in their names, `SERVICE_WORKER=<program>` to have the C make each asset in a process of its own.

use relay_art::service::Service;
use serde_json::{json, Value};
use std::ffi::{c_char, c_void, CString};
use std::path::{Path, PathBuf};

#[path = "c_check/more.rs"] mod more;
use more::{mem_close, mem_open, recipes, said, jot_text, Mem, Text};

#[repr(C)] struct Set { threads: u32, shelf: *const c_char, worker: *const *const c_char, keep: usize, left: Option<extern "C" fn() -> usize> }
extern "C" {
    fn service_open(s: *const Set) -> *mut c_void;
    fn service_close(s: *mut c_void);
    fn service_handle(s: *mut c_void, m: *mut Mem, req: *const c_void, line: i32) -> *const c_void;
    fn jot_read(m: *mut Mem, t: Text, w: *mut [u8; 1024]) -> *const c_void;
}
struct C(*mut c_void);
unsafe impl Sync for C {}
impl C {
    fn new() -> C {
        let words: Vec<CString> = said("SERVICE_WORKER").into_iter().flat_map(|p| [CString::new(p).unwrap(), CString::new("worker").unwrap()]).collect();
        let mut p: Vec<*const c_char> = words.iter().map(|w| w.as_ptr()).collect();
        p.push(std::ptr::null());
        let c = C(unsafe { service_open(&Set { threads: 2, shelf: std::ptr::null(), worker: if words.is_empty() { std::ptr::null() } else { p.as_ptr() }, keep: 0, left: None }) });
        std::mem::forget((words, p));
        c
    }
    fn ask(&self, req: &str) -> String {
        unsafe {
            let mut m = Box::new(Mem([0; 128]));
            mem_open(&mut *m);
            let t = jot_read(&mut *m, Text::of(req), &mut [0; 1024]);
            assert!(!t.is_null(), "{req}");
            let out = jot_text(&mut *m, service_handle(self.0, &mut *m, t, -1), false).get();
            mem_close(&mut *m);
            out
        }
    }
}
impl Drop for C { fn drop(&mut self) { unsafe { service_close(self.0) } } }

struct Twins { at: PathBuf, r: Service, c: C, n: usize, later: std::collections::BTreeMap<String, usize>, bad: Vec<String>, wrongs: usize }
const SIDES: [&str; 2] = ["rust", "in_c"];
impl Twins {
    fn new(tag: &str) -> Twins {
        let at = std::env::temp_dir().canonicalize().unwrap().join(format!("relay-art-c-service-{tag}-{}", std::process::id()));
        std::fs::create_dir(&at).unwrap();
        for s in SIDES { std::fs::create_dir(at.join(s)).unwrap() }
        Twins { at, r: Service::new(Default::default()), c: C::new(), n: 0, later: Default::default(), bad: Vec::new(), wrongs: 0 }
    }
    fn put(&self, rel: &str, text: impl AsRef<[u8]>) {
        for s in SIDES { let p = self.at.join(s).join(rel); std::fs::create_dir_all(p.parent().unwrap()).unwrap(); std::fs::write(p, text.as_ref()).unwrap() }
    }
    fn each(&self, f: impl Fn(&Path)) { for s in SIDES { f(&self.at.join(s)) } }
    /// Both asked the same; what the C answered, or None when it has it not yet.
    fn ask(&mut self, req: Value) -> Option<Value> {
        let root = |s: &str| self.at.join(s).to_string_lossy().into_owned();
        let of = |s: &str| { let mut q = req.clone(); if q.get("root").is_none() { q["root"] = json!(root(s)) } serde_json::to_string(&q).unwrap().replace("{ROOT}", &root(s)) };
        let c = self.c.ask(&of(SIDES[1]));
        self.n += 1;
        if let Some(i) = c.find("not in C yet") { *self.later.entry(c[i..].split('"').next().unwrap().into()).or_default() += 1; return None }
        let r = serde_json::to_string(&self.r.handle(&serde_json::from_str(&of(SIDES[0])).unwrap())).unwrap();
        let answer = Some(serde_json::from_str(&c).unwrap());
        let (r, c) = (timeless(&r.replace(&root(SIDES[0]), "{ROOT}")), timeless(&c.replace(&root(SIDES[1]), "{ROOT}")));
        // Where little memory is left both let go of what they had kept, each as much as it holds: what is made anew then is no difference.
        let low = relay_art::mem::left().is_some_and(|l| l < 6 << 30);
        let kept = |s: String| if low { s.replace("\"cached\":true", "\"cached\":false") } else { s };
        let (r, c) = (kept(r), kept(c));
        self.wrongs += usize::from(r.contains("\"ok\":false"));
        if said("SERVICE_SAY").is_some() { println!("{}\n    {}", req, r.chars().take(300).collect::<String>()) }
        if r != c { let i = r.bytes().zip(c.bytes()).position(|(a, b)| a != b).unwrap_or(r.len().min(c.len())).saturating_sub(60); let cut = |s: &str| s.bytes().skip(i).take(500).map(|b| b as char).collect::<String>(); self.bad.push(format!("{req}\n    at {i}: {}\n  C       : {}", cut(&r), cut(&c))) }
        answer
    }
    /// How many files there are, each the same on both sides.
    fn files(&mut self) -> usize {
        let (a, b) = (listed(&self.at.join(SIDES[0])), listed(&self.at.join(SIDES[1])));
        if a != b { self.bad.push(format!("files: {:?}\n  C {:?}", a.iter().filter(|x| !b.contains(x)).collect::<Vec<_>>(), b.iter().filter(|x| !a.contains(x)).collect::<Vec<_>>())) }
        for f in a.iter().filter(|f| b.contains(f)) {
            let read = |s| { let b = std::fs::read(self.at.join(s).join(f)).unwrap(); if f.ends_with("state.json") { stateless(&b) } else { b } };
            let (x, y) = (read(SIDES[0]), read(SIDES[1]));
            if x != y { let i = x.iter().zip(&y).position(|(a, b)| a != b).unwrap_or(x.len().min(y.len())); let cut = |b: &[u8]| String::from_utf8_lossy(&b[i.saturating_sub(80)..(i + 200).min(b.len())]).into_owned(); self.bad.push(format!("file {f}: {} and {} bytes, unlike at {i}: {}\n  C {}", x.len(), y.len(), cut(&x), cut(&y))) }
        }
        a.len()
    }
    fn done(self, what: &str, files: usize) {
        println!("{what}: {} asks, {} of them refused alike, {files} files; {} unlike", self.n, self.wrongs, self.bad.len());
        self.later.iter().for_each(|(w, n)| println!("  {n:4} {w}"));
        assert!(self.bad.is_empty(), "{}", self.bad.iter().take(14).cloned().collect::<Vec<_>>().join("\n"));
    }
}
impl Drop for Twins { fn drop(&mut self) { let _ = std::fs::remove_dir_all(&self.at); } }
/// A text of JSON with the numbers behind the words for a time taken out.
fn timeless(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    let mut rest = s;
    while let Some((i, w)) = ["\"ms\":", "\"eval_ms\":", "\"paint_ms\":"].iter().filter_map(|w| rest.find(w).map(|i| (i, w))).min() {
        out += &rest[..i + w.len()];
        rest = &rest[i + w.len()..];
        rest = &rest[rest.find([',', '}']).unwrap()..];
    }
    out + rest
}
fn stateless(b: &[u8]) -> Vec<u8> { let mut v: Value = serde_json::from_slice(b).unwrap(); v["steps"].as_array_mut().unwrap().iter_mut().for_each(|s| s["at"] = json!(0)); serde_json::to_vec(&v).unwrap() }
fn listed(d: &Path) -> Vec<String> {
    fn walk(top: &Path, d: &Path, out: &mut Vec<String>) { for e in std::fs::read_dir(d).unwrap().flatten() { let p = e.path(); if e.file_type().unwrap().is_dir() { walk(top, &p, out) } else { out.push(p.strip_prefix(top).unwrap().to_string_lossy().into_owned()) } } }
    let mut out = Vec::new();
    walk(d, d, &mut out);
    out.sort();
    out
}

const PROPS: &str = r##"
s = Asset("SM_Shrine")
s.box((.5, .5, .06), (0, 0, .03), "Stone")
s.lathe([(0, .06), (.05, .06), (.05, .24), (0, .25)], "Candle", seg=32)
s.lathe([(0, .25), (.01, .27), (0, .3)], "Flame", seg=16)
s.box((.4, .003, .4), (0, -.2, .28), "Net", bev=.0005)
s.box((.1, .1, .1), (.15, .1, .11), "Cushion")
s.texture({"Stone": tex.like("stone"), "Candle": tex.like("wax"), "Cushion": tex.like("cloth"),
           "Net": tex.mat(tex.layer(color="#e8e2d2", rough=.8), tex.layer(alpha=tex.noise("cells", size=.03).step(.3, .34)))}, size=256)
s.done(lods=[.5])
material("Candle", like="wax")
material("Flame", like="lamp", power=14)
material("Net", like="lace")
material("Cushion", like="velvet")
c = Asset("SM_Crate")
c.box((.6, .4, .3), (0, 0, .15), "Pine")
c.texture({"Pine": tex.like("wood")}, size=256)
c.done(lods=[.5], shatter=shatter(3))
d = Asset("SM_Safe")
d.box((.5, .5, .5), (0, 0, .25), "Iron")
d.texture({"Iron": tex.like("iron")}, size=256, out="dds")
d.done()
p = Asset("SM_Wall")
p.box((2, .2, 2), (0, 0, 1), "Brick")
p.box((.5, .5, .5), (0, 1, .25), "BlackSteel")
for i, n in enumerate(["GlassFrosted", "Water", "Red_Lens", "Skin", "SkinGlass", "GoldLeather", "Nothing", "Green Velvet"]):
    p.box((.1, .1, .1), (.2 * i, 2, .05), n)
p.done("mesh")
tex.tile("T_Brick", tex.like("brick"), size=256, metres=2.0)
"##;
const CRATE: &str = r#"
a = Asset("SM_Crate")
a.box((0.6, 0.4, 0.04), (0, 0, 0.02), "Oak")
for x in [-0.27, 0.27]:
    a.box((0.04, 0.4, 0.3), (x, 0, 0.19), "Oak")
a.box((0.1, 0.02, 0.1), (0, -0.21, 0.2), "Gold")
a.done()

b = Asset("SM_Pole")
b.box((0.1, 0.1, 2.0), (0, 0, 1.0), "BlackSteel")
b.done()
"#;
const ROOM: &str = r#"
a = Asset("SM_Table")
a.box((1.2, .7, .04), (0, 0, .73), "Oak")
for x in [-.55, .55]:
    for y in [-.3, .3]:
        a.box((.05, .05, .71), (x, y, .355), "Oak")
a.done()
b = Asset("SM_Cup")
b.lathe([(0, 0), (.04, 0), (.045, .1), (.04, .1), (.035, .01), (0, .01)], "Clay", seg=16)
b.done()
put("SM_Table", (1, 2, 0), 30)
put("SM_Table", (3, 2, 0))
put("SM_Cup", (1, 2, .75), 0, "pickup", value=3, name="cup")
put("SM_Cup", (3.1, 2.1, .76), rot=(5, 170, 200))
put("SM_Cup", (3.12, 2.12, .5), rot=(90, 0, 0))
print("placed")
"#;
/// One whose checks fail in several ways.
const BROKEN: &str = r#"
a = Asset("SM_Flipped")
a.lathe([(0, 0), (.02, 0), (.02, .03), (0, .03)], "Steel", inside = True)
a.done()
b = Asset("SM_Heavy")
for i in range(80):
    b.lathe([(0, 0), (.02, 0), (.02, .03), (0, .03)], "Steel", at = (i * .05, 0, 0), seg = 64)
b.done()
c = Asset("SM_Open")
c.tube([(0, 0, 0), (0, 0, .2)], .01, "Steel", cap = False)
c.done()
d = Asset("Lamp")
d.box((10, .1, .1), mat = "Steel")
d.done("boxes")
f = Asset("SM_Never")
f.box((.1, .1, .1), (0, 0, .3), "Steel")
"#;
const RULES: &str = "[defaults]\nbudget = 20000\ncollision = \"required\"\n[[class]]\nname = \"prop\"\nmatch = [\"SM_*\"]\npivot = \"base\"\nclosed = true\nname_prefix = \"SM_\"\nsize_max = [1, 1, 1]\n[room]\nmin = [0, 0, 0]\nmax = [3, 3, 3]\n";
fn filled(tag: &str) -> Twins {
    let t = Twins::new(tag);
    let here = Path::new(env!("CARGO_MANIFEST_DIR"));
    for (f, s) in [("props.star", PROPS), ("art/crate.star", CRATE), ("room.star", ROOM), ("broken.star", BROKEN), ("bad.star", "a = Asset(\"SM_X\")\na.box((1, 1), (0, 0, 0), \"Oak\")\n"), ("empty.star", ""), ("tile.star", "tex.tile(\"T_Mud\", tex.like(\"mud\"), size=128, metres=1.5)\n"), ("fire.star", "a = Asset(\"SM_Log\")\na.add(solid.cyl(.1, 1), \"Bark\")\na.done()\neffect(\"Orb\", \"orb\", at=[0, 0, 1], size=.3)\n")] { t.put(f, s) }
    for f in ["props.star", "art/crate.star", "room.star", "broken.star", "tile.star", "fire.star", "empty.star"] { let a = Service::new(Default::default()).handle(&json!({"op": "build", "root": t.at.join(SIDES[0]), "recipe": f})); assert_eq!(a["ok"], true, "{f}: {a}") }
    t.put("lid.glb", std::fs::read(here.join("../relay-solid/tests/lid.glb")).unwrap());
    t.put("crate.glb", std::fs::read(here.join("tests/whole/crate.glb")).unwrap());
    t.put("not.glb", b"glTF but no more");
    t.put("bytes.star", [0x61, 0xff, 0xfe]);
    t
}

#[test]
fn the_calls_answer_the_same() {
    let mut t = filled("calls");
    let mut files = 0;
    for q in [json!({"op": "ping"}), json!({"op": "now"}), json!({"op": "now", "recipe": "x.star"}), json!({"op": "spec", "topic": "show"}), json!({"op": "spec"}), json!({"op": "spec", "topic": "what"})] { if let Some(a) = t.ask(q) { assert_eq!(a["ok"], true) } }
    for f in ["art/crate.star", "room.star", "props.star", "broken.star", "bad.star", "empty.star", "tile.star", "fire.star", "none.star", "bytes.star", "art"] {
        for op in ["build", "check", "build"] { t.ask(json!({"op": op, "recipe": f, "id": 7})); }
        for n in ["SM_Crate", "SM_Never", "SM_Crat", "SM_Crate_S01", "T_Brick", "Orb"] { t.ask(json!({"op": "build", "recipe": f, "assets": [n]})); }
    }
    for f in ["lid.glb", "crate.glb", "not.glb", "none.glb"] { t.ask(json!({"op": "check", "path": f})); }
    for f in ["art/crate.star", "room.star"] {
        for q in ["{\"bbox\": \"SM_Crate\"}", "{\"bbox\": \"SM_Cup\"}", "{\"clearance\": [\"SM_Table\", \"SM_Cup\"]}", "{\"clearance\": [\"SM_Crate\", \"SM_Pole\"], \"near\": 0.5}", "{\"clearance\": [\"SM_Crate\", 3]}", "{\"section\": [\"SM_Table\", 0.3]}", "{\"section\": [\"SM_Crate\", 0.1]}", "{\"section\": [\"SM_Crate\"]}",
            "{\"ray\": {\"from\": [1, 2, 9], \"dir\": [0, 0, -1]}}", "{\"ray\": {\"from\": [1, 2, 9], \"dir\": [0, 0, 1], \"max\": 4}}", "{\"ray\": null}", "{\"height\": [1, 2]}", "{\"height\": [50, 2]}", "{\"height\": 3}", "{\"at\": [0.1, 0.1, 0.2]}", "{\"at\": [9, 9, 9], \"max\": 0.5}", "{\"layout\": true}", "{\"layout\": true, \"gap\": 0.2}", "{}", "{\"physics\": true}", "{\"parts\": false}", "null", "4"] {
            t.ask(json!({"op": "query", "recipe": f, "q": serde_json::from_str::<Value>(q).unwrap()}));
        }
        for p in [json!([1, 2, 0.8]), json!([0, 0, 0.2]), json!([90, 0, 0]), json!([1, 2]), json!("x")] { t.ask(json!({"op": "where", "recipe": f, "point": p.clone()})); t.ask(json!({"op": "where", "recipe": f, "point": p, "max": 0.05})); }
    }
    // The rules of the project, right and wrong.
    t.put("art.toml", RULES);
    for f in ["art/crate.star", "broken.star", "props.star"] { t.ask(json!({"op": "build", "recipe": f})); }
    t.ask(json!({"op": "query", "recipe": "room.star", "q": {"layout": true}}));
    t.put("art.toml", "[rules]\nbudget = \"many\"\n");
    t.ask(json!({"op": "build", "recipe": "art/crate.star"}));
    t.each(|r| std::fs::remove_file(r.join("art.toml")).unwrap());
    files += t.files();
    t.done("calls", files);
}

#[test]
fn an_export_leaves_the_same_files() {
    let mut t = filled("export");
    let mut files = 0;
    let ex = |r: &str, d: &str, more: Value| { let mut q = json!({"op": "export", "recipe": r, "dir": d}); q.as_object_mut().unwrap().extend(more.as_object().unwrap().clone()); q };
    let accept = json!([{"check": "watertight", "of": "SM_Open", "why": "a pipe whose ends stand inside of walls"}, {"check": "name", "why": "older levels ask for this very name in blueprints"}, {"check": "inside_out", "of": "steel/sm_flipped", "why": "seen from within, as a well"}]);
    for (r, d, more) in [
        ("art/crate.star", "out", json!({})), ("room.star", "out", json!({})), ("art/crate.star", "out", json!({"assets": ["SM_Pole"]})), ("props.star", "out/props", json!({})), ("fire.star", "out", json!({})), ("tile.star", "out", json!({})),
        ("props.star", "game/art", json!({"engine": "godot"})), ("art/crate.star", "game/art", json!({"engine": "godot"})), ("room.star", "game/other", json!({"engine": "godot"})), ("fire.star", "game/art", json!({"engine": "godot"})), ("props.star", "game/art", json!({"engine": "godot", "assets": ["SM_Wall", "T_Brick"]})),
        ("broken.star", "out", json!({})), ("broken.star", "out", json!({"force": true})), ("broken.star", "out", json!({"accept": accept})), ("broken.star", "out", json!({"accept": [{"check": "nope", "why": "it is fine"}]})), ("broken.star", "out", json!({"accept": 3})),
        ("art/crate.star", "../away", json!({})), ("art/crate.star", "/etc", json!({})), ("art/crate.star", "out", json!({"engine": "unity"})), ("bad.star", "out", json!({})), ("art/crate.star", "lid.glb", json!({})),
    ] { t.ask(ex(r, d, more)); files += t.files(); }
    // Said again with less in it, and after a person changed what lies there.
    t.put("props.star", PROPS.replace("c.done(lods=[.5], shatter=shatter(3))", "c.done()").replace("Asset(\"SM_Wall\")", "Asset(\"SM_Fence\")"));
    t.put("game/project.godot", "config_version=5\n");
    t.each(|r| { let f = r.join("game/art/Pine.tres"); if f.exists() { let s = std::fs::read_to_string(&f).unwrap(); std::fs::write(f, s + "roughness = 0.1\n").unwrap() } });
    for (r, d, more) in [("props.star", "out/props", json!({})), ("props.star", "game/art", json!({"engine": "godot"})), ("props.star", "game/art", json!({"engine": "godot"})), ("broken.star", "out", json!({"accept": {"check": "watertight", "of": "sm_open", "why": "its lower side always lies on a table"}}))] { t.ask(ex(r, d, more)); files += t.files(); }
    t.put("broken.star", BROKEN.replace("Lamp", "SM_Good"));
    t.ask(ex("broken.star", "out", json!({"accept": accept})));
    files += t.files();
    t.put("art/crate.star", CRATE.replace("0.6,", "0.7,"));
    t.put("art/old.star", CRATE);
    for (a, b) in [("art/crate.star", "art/old.star"), ("art/old.star", "room.star"), ("art/old.star", "art/old.star"), ("art/old.star", "none.star"), ("HEAD", "art/old.star")] { t.ask(json!({"op": "diff", "a": a, "b": b})); }
    t.done("exports", files);
}

#[test]
fn what_is_shown_is_the_same() {
    let mut t = filled("show");
    let mut files = 0;
    t.put("ref/a.png", b"\x89PNG\r\n\x1a\nxxxxxxxxxxx");
    t.put("ref/b.txt", b"no picture at all, this");
    for q in [
        json!({"path": "art/crate.star"}), json!({"path": "art/crate.star"}), json!({"path": "./art/crate.star", "of": "SM_Crate", "title": "  A   crate\n of oak ", "note": "x ".repeat(400)}),
        json!({"path": "art/crate.star", "of": ["SM_Pole", "SM_Crate"], "turn": 30, "tilt": -100, "zoom": 0.01, "at": [1, 2.5, 3], "overlay": "wire", "time": -3}),
        json!({"path": "art/crate.star", "of": "SM_Crate", "pins": [{"on": "Oak box", "text": "here"}, {"at": [0.1, 0.2, 0.3], "text": "there"}], "before": true, "reference": "ref/a.png"}),
        json!({"path": "art/crate.star", "of": "SM_Crate", "pins": [{"on": "Oak bo", "text": "here"}]}), json!({"path": "art/crate.star", "pins": 3}), json!({"path": "art/crate.star", "pins": [{"text": "x"}]}), json!({"path": "art/crate.star", "pins": [{"at": [1, 2], "text": "x"}]}),
        json!({"path": "room.star"}), json!({"path": "room.star", "of": "SM_Cup", "overlay": "lit"}), json!({"path": "props.star"}), json!({"path": "props.star", "of": ["T_Brick", "SM_Safe"]}), json!({"path": "tile.star"}), json!({"path": "lid.glb"}), json!({"path": "crate.glb", "before": "art/crate.star"}), json!({"path": "crate.glb", "of": "x"}),
        json!({"path": "not.glb"}), json!({"path": "none.glb"}), json!({"path": "empty.star"}), json!({"path": "bad.star"}), json!({"path": "ref/b.txt"}), json!({}), json!({"path": "art/crate.star", "turm": 3}), json!({"path": "art/crate.star", "colour": 3}), json!({"path": "art/crate.star", "overlay": "wires"}), json!({"path": "art/crate.star", "clip": "Walk"}),
        json!({"path": "art/crate.star", "reference": "ref/b.txt"}), json!({"path": "art/crate.star", "reference": "ref/none.png"}), json!({"path": "art/crate.star", "reference": "../x.png"}), json!({"path": "art/crate.star", "at": "x"}),
    ] { let mut q = q; q["op"] = json!("show"); t.ask(q); files += t.files(); }
    // What is shown follows its recipe.
    t.ask(json!({"op": "show", "path": "art/crate.star"}));
    t.put("art/crate.star", CRATE.replace("0.6,", "0.7,"));
    t.ask(json!({"op": "build", "recipe": "art/crate.star"}));
    t.ask(json!({"op": "build", "recipe": "room.star"}));
    t.ask(json!({"op": "show", "path": "art/crate.star", "before": true}));
    files += t.files();
    t.done("shown", files);
}

/// What an agent gets wrong: names, kinds of values, options of other calls; each in words that help.
#[test]
fn what_is_asked_wrong_is_told_the_same() {
    let mut t = filled("wrong");
    let many: usize = said("SERVICE_WRONG").map_or(12000, |n| n.parse().unwrap());
    let mut x = 0x9E37_79B9_7F4A_7C15u64;
    let mut below = move |n: usize| { x ^= x << 13; x ^= x >> 7; x ^= x << 17; (x >> 11) as usize % n };
    let ops = ["build", "check", "query", "where", "export", "diff", "show", "build", "query", "export", "show", "biuld", "", "stat", "spec"];
    let keys = ["recipe", "assets", "q", "point", "max", "dir", "engine", "accept", "a", "b", "picture", "path", "of", "title", "note", "clip", "time", "overlay", "turn", "tilt", "zoom", "at", "pins", "reference", "before", "camera", "light", "asset", "recipie", "poit", "root", "write_roots", "id", "force", "topic", "fresh", "inline", "Größe", "x y"];
    let texts = ["art/crate.star", "room.star", "tile.star", "none.star", "../x.star", "/etc/passwd", "{ROOT}/room.star", "{ROOT}/../x.star", "art/../room.star", "art/../../x", "./room.star", "out", "lid.glb", "SM_Crate", "SM_Pole", "SM_Table", "sm crate", "", " ", ".", "..", "a\nb", "Ünï", "link", "link/x.star", "loop", "art/crate.star/x", "far/x.star", "SM_Crate_S01"];
    std::fs::create_dir_all(t.at.join("else")).unwrap();
    std::fs::write(t.at.join("else/x.star"), CRATE).unwrap();
    let out = t.at.join("else");
    t.each(|r| { use std::os::unix::fs::symlink; symlink(&out, r.join("link")).unwrap(); symlink("loop", r.join("loop")).unwrap(); symlink("/nowhere/at/all", r.join("far")).unwrap(); });
    for _ in 0..many {
        let mut q = json!({"op": ops[below(ops.len())]});
        let usual = match q["op"].as_str().unwrap() { "query" => vec!["recipe", "q"], "where" => vec!["recipe", "point"], "export" => vec!["recipe", "dir"], "diff" => vec!["a", "b"], "show" => vec!["path"], _ => vec!["recipe"] };
        let mut value = |k: &str, below: &mut dyn FnMut(usize) -> usize| -> Value {
            let text = json!(texts[below(texts.len())]);
            match (k, below(8)) {
                ("recipe" | "path" | "a" | "b", 0..=4) => json!(texts[below(4)]),
                ("q", 0..=5) => { let k = ["bbox", "clearance", "section", "ray", "height", "at", "layout", "bbx"][below(8)]; let v = [text, json!([1, 2, 3]), json!(["SM_Crate", 0.1]), json!(["SM_Crate", "SM_Pole"]), json!({"from": [0, 0, 5], "dir": [0, 0, -1]}), json!(true)][below(6)].clone(); json!({ k: v }) }
                ("point" | "at", 0..=4) => json!([1, 0.5, below(3)]),
                ("root", _) => [json!("{ROOT}"), json!("here"), json!(3), json!("/"), json!("{ROOT}/art"), json!("/nowhere/at/all"), json!("{ROOT}/room.star"), json!("")][below(8)].clone(),
                ("write_roots", _) => [json!(["{ROOT}"]), json!([]), json!(["/usr"]), json!("x"), json!(["{ROOT}/art"]), json!(["{ROOT}/art", "{ROOT}"])][below(6)].clone(),
                (_, 0) => json!(null), (_, 1) => json!(below(9)), (_, 2) => json!(-0.5), (_, 3) => json!([text]), (_, 4) => json!({"on": text}), (_, 5) => json!(true),
                _ => text,
            }
        };
        for k in usual { if below(12) > 0 { q[k] = value(k, &mut below) } }
        for _ in 0..[0, 0, 1, 1, 2, 3][below(6)] { let k = keys[below(keys.len())]; q[k] = value(k, &mut below) }
        // What is shown lies under a name made of its path too, and the two worktrees are not called alike.
        if q["op"] == "show" && q["path"] == "{ROOT}/room.star" { q["path"] = json!("./room.star") }
        t.ask(q);
        if t.bad.len() > 20 { break }
    }
    assert!(t.wrongs > t.n / 3, "{} of {}", t.wrongs, t.n);
    assert_eq!(std::fs::read_dir(t.at.join("else")).unwrap().count(), 1, "a call wrote where it may not");
    assert_eq!(listed(&t.at.join("else")).len(), 1);
    for l in ["link", "loop", "far"] { t.each(|r| std::fs::remove_file(r.join(l)).unwrap()) }
    let files = t.files();
    t.done("asked wrong", files);
}

/// Every recipe there is: built, checked by the project's own rules, asked and exported.
#[test]
#[ignore]
fn every_recipe_answers_the_same() {
    let want = said("SERVICE").unwrap_or("home.star".into());
    let (mut t, mut files, mut many) = (Twins::new("all"), 0, 0);
    fn copy(from: &Path, to: &Path) { std::fs::create_dir_all(to).unwrap(); for e in std::fs::read_dir(from).unwrap().flatten() { let p = e.path(); if p.is_dir() { copy(&p, &to.join(e.file_name())) } else { std::fs::copy(&p, to.join(e.file_name())).unwrap(); } } }
    t.each(|r| { copy(Path::new(&more::root()), r); copy(&Path::new(env!("CARGO_MANIFEST_DIR")).join("recipes"), r) });
    for (name, text) in recipes().iter().filter(|r| r.0.contains(&want)) {
        t.put("one.star", text);
        many += 1;
        let Some(a) = t.ask(json!({"op": "build", "recipe": "one.star"})) else { continue };
        let before = t.bad.len();
        if a["ok"] == false { if want.len() > 4 { println!("{name}: {}", a["error"]["message"]) } continue }
        let assets: Vec<String> = a["assets"].as_array().into_iter().flatten().filter_map(|a| a["asset"].as_str().map(str::to_string)).collect();
        for n in assets.iter().take(12) { t.ask(json!({"op": "query", "recipe": "one.star", "q": {"bbox": n}})); t.ask(json!({"op": "query", "recipe": "one.star", "q": {"section": [n, a["tris"].as_f64().unwrap_or(0.2)]}})); }
        for q in [json!({"layout": true}), json!({"ray": {"from": [0.01, 0.02, 40], "dir": [0, 0, -1]}}), json!({"at": [0.3, 0.2, 0.1]}), json!({"height": [0.1, 0.2]})] { t.ask(json!({"op": "query", "recipe": "one.star", "q": q})); }
        if let [a, b, ..] = &assets[..] { t.ask(json!({"op": "query", "recipe": "one.star", "q": {"clearance": [a, b]}})); }
        let checks: std::collections::BTreeSet<String> = a["assets"].as_array().unwrap().iter().flat_map(|x| x["findings"].as_array().cloned().unwrap_or_default().into_iter().filter(|f| f["severity"] == "error").map(move |f| json!({"check": f["check"], "of": x["asset"], "why": "this recipe is a test and nobody plays it"}).to_string())).collect();
        let accept: Vec<Value> = checks.iter().map(|c| serde_json::from_str(c).unwrap()).collect();
        for engine in ["unreal", "godot"] { t.ask(json!({"op": "export", "recipe": "one.star", "dir": format!("out/{engine}"), "engine": engine, "accept": accept})); files += t.files(); }
        t.ask(json!({"op": "show", "path": "one.star"}));
        files += t.files();
        if t.bad.len() > before { t.bad.push(format!("  ^ {name}")) }
        t.each(|r| { for d in ["out", ".relay-art"] { let _ = std::fs::remove_dir_all(r.join(d)); } });
    }
    assert!(many > 0);
    assert!(t.n + t.later.values().sum::<usize>() > 0, "nothing was asked of any");
    t.done(&format!("{many} recipes of {want:?}"), files);
}
