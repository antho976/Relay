//! What a recipe asks of a body (`c/call/flesh.c`, `c/call/beast.c`) beside src/star_flesh.rs and src/star_beast.rs: calls with good, odd and
//! wrong options in both, and what they wrote down or said was wrong. The figure they are asked of is the Rust's, told to the C.

use relay_art as art;
use art::recipe::FigureRecipe;
use art::rig::beast::build::BeastRecipe;
use art::rig::beast::kinds::KINDS;
use art::starlib::bind;
use starlark::environment::{GlobalsBuilder, Module};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::syntax::AstModule;
use starlark::values::{tuple::UnpackTuple, Value};
use starlark_map::small_map::SmallMap;
use std::cell::RefCell;
use std::ffi::{c_char, c_void, CStr, CString};

type Args<'v> = UnpackTuple<Value<'v>>;
type Named<'v> = SmallMap<String, Value<'v>>;

// ------------------------------------------------------------------ the C
#[repr(C)] #[derive(Clone, Copy)] struct Text { p: *const u8, n: usize }
#[repr(C)] #[derive(Clone, Copy)] struct Val { kind: u32, x: u64 }
#[repr(C)] #[derive(Clone, Copy)] struct List<T> { p: *mut T, n: usize, cap: usize }
impl<T> List<T> { fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } fn none() -> List<T> { List { p: std::ptr::null_mut(), n: 0, cap: 0 } } }
#[repr(C)] struct Rules { steps: usize, seconds: f64, bytes: usize, calls: u32, deep: u32, nest: u32, stack: usize, file: *const c_char }
#[repr(C)] struct Wrong { wrong: bool, at: bool, from: u32, to: u32, line: u32, col: u32, why: Text }
#[repr(C)] struct Param { name: *const c_char, how: u32 }
#[repr(C)] struct Native { name: *const c_char, run: extern "C" fn(S, Val, *const Val, *const Native) -> Val, params: *const Param, n: u32, more: *const c_void, of_type: *const c_char }
#[repr(C)] struct Bound { fname: *const c_char, names: *const *const c_char, n: usize, v: [Val; 128], s: S, read: [u64; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct Span { file: Text, line: u32, col: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Way { name: *const c_char, is: u32, how: u32, size: usize, n: usize, v: usize, parts: *const Part, of: Option<extern "C" fn() -> *const Way> }
#[repr(C)] #[derive(Clone, Copy)] struct Part { name: *const c_char, at: usize, of: extern "C" fn() -> *const Way, how: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Opt<T> { is: bool, v: T }
#[repr(C)] struct CPelt { coat: Text, pattern: Text, dye: Opt<[f64; 3]>, eyes: Opt<[f64; 3]>, nose: Opt<[f64; 3]>, mane: Opt<[f64; 3]>, horn: Opt<[f64; 3]>, marks: List<Text>, rough: Opt<f64>, seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Lobe { from: [f64; 6], wide: f64, drop: f64, both: bool }
#[repr(C)] #[derive(Clone, Copy)] struct Fat { at: *const c_char, much: f64, sag: f64, has_folds: bool, folds: u32, has_lobe: bool, lobe: Lobe, line: u32 }
/// Only what is read here of it is said (c_human.rs has it whole).
#[repr(C)] struct Human { kind: *const c_char, height: f64, slid: [f64; 13], tris: u32, face: [f64; 43], brows: bool, seed: u32, bare_brow: bool, bare_lid: bool, has_hair: bool, hair: Hair, shapes: List<Text>, fat: List<Fat>, without: List<Text> }
#[repr(C)] struct Hair { style: *const c_char, mat: *const c_char, has_color: bool, color: [f64; 3], long: f64, thick: f64, seed: u32, beard: f64, tris: u32 }
#[repr(C)] struct Places { of: *mut c_void, look: extern "C" fn(*mut c_void, *mut Mem, *const c_char, *mut [f64; 3], *mut [f64; 3], *mut *const c_char) -> bool }
#[repr(C)] struct FleshOf { f: *mut u8, human: *mut Human, places: *const Places }
#[repr(C, align(16))] struct Mem([u8; 128]);
type S = *mut c_void;
type Call = unsafe extern "C" fn(*mut FleshOf, *mut Bound, Span);
extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn star_rules() -> Rules;
    fn star_open(m: *mut Mem, r: *const Rules) -> S;
    fn star_keep(s: S, of: *mut c_void);
    fn star_run(s: S, text: *const u8, n: usize) -> bool;
    fn star_wrong(s: S) -> *const Wrong;
    fn star_failed(s: S) -> bool;
    fn star_unread(s: S, call: *mut *const c_char, option: *mut *const c_char, at: *mut u32) -> bool;
    fn star_give(s: S, name: *const c_char, v: Val);
    fn star_native(s: S, n: *const Native) -> Val;
    fn star_bind(s: S, b: *mut Bound, fname: *const c_char, names: *const *const c_char, n: usize, required: usize, args: Val, words: Val) -> bool;
    fn star_unbind(b: *mut Bound);
    fn recipe_read(m: *mut Mem, way: *const Way, from: Text, out: *mut c_void) -> bool;
    fn recipe_debug(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn recipe_way_RFigureRecipe() -> *const Way;
    fn recipe_way_RBeastRecipe() -> *const Way;
    fn recipe_way_RBoneRecipes() -> *const Way;
    fn recipe_way_RTexts() -> *const Way;
    fn call_beast(b: *mut Bound, out: *mut c_void);
    fn call_beast_bones(s: S, r: *const c_void, at: Span, out: *mut List<u8>);
    fn call_beast_looks(b: *mut Bound, r: *const c_void, out: *mut CPelt);
    fn call_without(b: *mut Bound) -> List<Text>;
    fn call_fat(f: *mut FleshOf, b: *mut Bound, at: Span);
    fn call_skin(f: *mut FleshOf, b: *mut Bound, at: Span);
    fn call_ink(f: *mut FleshOf, b: *mut Bound, at: Span);
    fn call_stain(f: *mut FleshOf, b: *mut Bound, at: Span);
    fn call_maw(f: *mut FleshOf, b: *mut Bound, at: Span);
    fn call_eye(f: *mut FleshOf, b: *mut Bound, at: Span);
    fn call_crust(f: *mut FleshOf, b: *mut Bound, at: Span);
    fn call_horn(f: *mut FleshOf, b: *mut Bound, at: Span);
    static call_BEAST: [*const c_char; 18];
    static call_FAT: [*const c_char; 7];
    static call_MAW: [*const c_char; 18];
    static call_EYE: [*const c_char; 9];
    static call_CRUST: [*const c_char; 12];
    static call_HORN: [*const c_char; 13];
    static call_SKIN: [*const c_char; 14];
    static call_STAIN: [*const c_char; 11];
    static call_INK: [*const c_char; 15];
}
const NONE: Val = Val { kind: 2, x: 0 };
fn string(t: Text) -> String { if t.n == 0 { String::new() } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(t.p, t.n) }).unwrap().into() } }
fn word(p: *const c_char) -> String { unsafe { CStr::from_ptr(p) }.to_str().unwrap().into() }
fn told(m: *mut Mem, way: *const Way, of: *const c_void) -> String { string(unsafe { recipe_debug(m, way, of) }) }

/// What the calls of one run write to.
struct Run { m: *mut Mem, on: *mut FleshOf, beast: *const c_void, said: Vec<String> }
thread_local!(static RUN: RefCell<Option<Run>> = const { RefCell::new(None) });
fn listed(n: &str) -> (&'static [*const c_char], usize, Option<Call>) {
    unsafe {
        match n {
            "beast" => (&call_BEAST, 1, None), "fat" => (&call_FAT, 0, Some(call_fat as Call)), "maw" => (&call_MAW, 1, Some(call_maw as Call)), "eye" => (&call_EYE, 1, Some(call_eye as Call)), "crust" => (&call_CRUST, 1, Some(call_crust as Call)),
            "horn" => (&call_HORN, 1, Some(call_horn as Call)), "skin" => (&call_SKIN, 0, Some(call_skin as Call)), "stain" => (&call_STAIN, 1, Some(call_stain as Call)), "ink" => (&call_INK, 0, Some(call_ink as Call)), _ => panic!("{n}"),
        }
    }
}
const BODY: &[&str] = &["on", "skin", "eyes", "hair", "lips", "brows", "blush", "stubble", "freckles", "scalp", "rough", "seed", "under", "top", "coat", "pattern", "nose", "mane", "horn", "marks"];
const WITHOUT: &[&str] = &["without"];
fn kept(n: &'static [&'static str]) -> &'static [*const c_char] { Box::leak(n.iter().map(|x| CString::new(*x).unwrap().into_raw().cast_const()).collect::<Vec<_>>().into_boxed_slice()) }
extern "C" fn called(s: S, _: Val, a: *const Val, of: *const Native) -> Val {
    let name = word(unsafe { (*of).name });
    let (names, required, call) = match name.as_str() { "body" => (kept(BODY), 1, None), "human" => (kept(WITHOUT), 0, None), n => listed(n) };
    let mut b: Bound = unsafe { std::mem::zeroed() };
    unsafe {
        let mut good = star_bind(s, &mut b, (*of).name, names.as_ptr(), names.len(), required, *a, *a.add(1));
        if good {
            RUN.with_borrow_mut(|run| {
                let run = run.as_mut().unwrap();
                let at = Span { file: Text { p: b"recipe.star".as_ptr(), n: 11 }, line: 0, col: 0 };
                match name.as_str() {
                    "beast" => {
                        let (mut r, mut bones) = ([0u64; 64], List::<u8>::none());
                        call_beast(&mut b, r.as_mut_ptr().cast());
                        if star_failed(s) { return }
                        call_beast_bones(s, r.as_ptr().cast(), at, &mut bones);
                        run.said.push(told(run.m, recipe_way_RBeastRecipe(), r.as_ptr().cast()));
                        run.said.push(told(run.m, recipe_way_RBoneRecipes(), (&raw const bones).cast()));
                    }
                    "body" => {
                        let mut k: CPelt = std::mem::zeroed();
                        call_beast_looks(&mut b, run.beast, &mut k);
                        let some = |t: Text| if t.p.is_null() { None } else { Some(string(t)) };
                        let c = |x: &Opt<[f64; 3]>| x.is.then_some(x.v);
                        let coat = some(k.coat).map(Ok).or(c(&k.dye).map(Err));
                        let looks = art::tex::hide::Looks { coat, pattern: some(k.pattern), eyes: c(&k.eyes), nose: c(&k.nose), mane: c(&k.mane), horn: c(&k.horn), marks: k.marks.get().iter().map(|t| string(*t)).collect(), rough: k.rough.is.then_some(k.rough.v), seed: k.seed };
                        run.said.push(format!("{looks:?}"));
                    }
                    "human" => { let l = call_without(&mut b); run.said.push(told(run.m, recipe_way_RTexts(), (&raw const l).cast())) }
                    _ => call.unwrap()(run.on, &mut b, at),
                }
            });
            good = !star_failed(s);
        }
        star_unbind(&mut b);
        if good { NONE } else { Val { kind: 1, x: 0 } }
    }
}
extern "C" fn look(of: *mut c_void, _: *mut Mem, at: *const c_char, o: *mut [f64; 3], d: *mut [f64; 3], why: *mut *const c_char) -> bool {
    let bones = unsafe { &*of.cast::<Vec<art::recipe::BoneRecipe>>() };
    match art::star_lines::look(bones, &word(at)) { Ok(l) => { unsafe { *o = [l[0], l[1], l[2]]; *d = [l[3], l[4], l[5]] }; true } Err(e) => { unsafe { *why = CString::new(e.to_string()).unwrap().into_raw() }; false } }
}

/// The recipe's calls without their `f.`; the figure they are asked of. What was said, or what was wrong.
fn in_c(text: &str, f: &FigureRecipe, beast: &BeastRecipe) -> Result<Vec<String>, String> {
    let mut mem = Mem([0; 128]);
    let m: *mut Mem = &mut mem;
    let way = unsafe { &*recipe_way_RFigureRecipe() };
    let mut fig = vec![0u64; way.size.div_ceil(8) + 1];
    let fig = fig.as_mut_ptr().cast::<u8>();
    let parts = unsafe { std::slice::from_raw_parts(way.parts, way.n) };
    let part = |n: &str| parts.iter().find(|p| word(p.name) == n).unwrap_or_else(|| panic!("no {n}"));
    unsafe {
        mem_open(m);
        let read = |t: &str, way: *const Way, out: *mut c_void| { let t = Box::leak(t.to_string().into_boxed_str()); assert!(recipe_read(m, way, Text { p: t.as_ptr(), n: t.len() }, out), "the C cannot read {t}") };
        for (n, t) in [("bones", format!("{:?}", f.bones)), ("lumps", format!("{:?}", f.lumps)), ("name", format!("{:?}", f.name))] { let p = part(n); read(&t, (p.of)(), fig.add(p.at).cast()) }
        let mut r = [0u64; 64];
        read(&format!("{beast:?}"), recipe_way_RBeastRecipe(), r.as_mut_ptr().cast());
        let mut human = f.human.as_ref().map(|h| { let mut c: Human = std::mem::zeroed(); c.height = h.height; c });
        let bones = f.bones.clone();
        let places = Places { of: std::ptr::from_ref(&bones).cast_mut().cast(), look };
        let mut on = FleshOf { f: fig, human: human.as_mut().map_or(std::ptr::null_mut(), |h| h), places: &places };
        let mut rules = star_rules();
        rules.file = c"recipe.star".as_ptr();
        let s = star_open(m, &rules);
        // As much of a CallStore as these calls look at: its memory and the file's name; the rest is nothing.
        let mut store = vec![0u64; 4096];
        store[0] = m as u64;
        store[1] = b"recipe.star".as_ptr() as u64;
        store[2] = 11;
        star_keep(s, store.as_mut_ptr().cast());
        let params = [Param { name: c"args".as_ptr(), how: 1024 }, Param { name: c"kwargs".as_ptr(), how: 2048 }];
        let names = [c"fat", c"maw", c"eye", c"crust", c"horn", c"skin", c"stain", c"ink", c"beast", c"body", c"human"];
        let natives: Vec<Native> = names.iter().map(|n| Native { name: n.as_ptr(), run: called, params: params.as_ptr(), n: 2, more: std::ptr::null(), of_type: std::ptr::null() }).collect();
        for (n, x) in names.iter().zip(&natives) { star_give(s, n.as_ptr(), star_native(s, x)) }
        RUN.set(Some(Run { m, on: &mut on, beast: r.as_ptr().cast(), said: Vec::new() }));
        let good = star_run(s, text.as_ptr(), text.len());
        let mut said = RUN.take().unwrap().said;
        let (mut call, mut option, mut at) = (std::ptr::null(), std::ptr::null(), 0);
        let why = string((*star_wrong(s)).why);
        let out = if (good || why.starts_with(art::STOPPED)) && star_unread(s, &mut call, &mut option, &mut at) { Err(format!("{}() `{}` does nothing here", word(call), word(option))) }
            else if !good { Err(why.lines().next().unwrap_or_default().trim().to_string()) }
            else {
                for n in ["hides", "stains", "inks", "grafts"] { let p = part(n); said.push(told(m, (p.of)(), fig.add(p.at).cast())) }
                if let Some(h) = &human { said.push(h.fat.get().iter().map(|f| format!("{:?} {:?} {:?} {:?} {:?}; ", word(f.at), f.much, f.sag, f.has_folds.then_some(f.folds), f.has_lobe.then_some((f.lobe.from, f.lobe.wide, f.lobe.drop, f.lobe.both)))).collect()) }
                Ok(said)
            };
        mem_close(m);
        out.map(|v| v.into_iter().map(|t| bare(&t)).collect())
    }
}
/// Without where in the text it was said.
fn bare(t: &str) -> String {
    let mut out = String::new();
    let mut rest = t;
    while let Some(i) = rest.find("span: ") {
        out += &rest[..i];
        rest = &rest[i + 6..];
        let end = rest.find([',', '}']).unwrap();
        // A Span as it is written: with braces of its own, or as file:line:col.
        rest = if rest.starts_with("Span {") { &rest[rest.find('}').unwrap() + 1..] } else { &rest[end..] };
    }
    out + rest
}

// ------------------------------------------------------------------ the Rust
thread_local!(static SAID: RefCell<(Option<BeastRecipe>, Vec<String>)> = const { RefCell::new((None, Vec::new())) });
#[starlark_module]
fn own(b: &mut GlobalsBuilder) {
    fn body<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<bool> {
        let b = bind("body", BODY, 1, &args.items, &kwargs)?;
        let r = SAID.with_borrow(|s| s.0.clone().unwrap());
        let k = art::star_beast::looks(&b, &r, eval.heap())?;
        SAID.with_borrow_mut(|s| s.1.push(format!("{k:?}")));
        Ok(true)
    }
    fn human<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<bool> {
        let b = bind("human", WITHOUT, 0, &args.items, &kwargs)?;
        let w = art::star_flesh::without(&b, eval.heap())?;
        SAID.with_borrow_mut(|s| s.1.push(format!("{w:?}")));
        Ok(true)
    }
    fn beast<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<bool> {
        let _ = eval;
        let r = art::star_beast::beast(&bind("beast", art::star_beast::NAMES, 1, &args.items, &kwargs)?)?;
        let bones = art::star_beast::bones(&r, &Default::default())?;
        SAID.with_borrow_mut(|s| { s.1.push(format!("{r:?}")); s.1.push(format!("{bones:?}")) });
        Ok(true)
    }
}
fn run(text: &str, more: bool) -> Result<art::Recipe, String> {
    let ast = AstModule::parse("recipe.star", text.to_owned(), &art::dialect()).unwrap_or_else(|e| panic!("{text}: {e}"));
    let store = art::starlib::Store { file: "recipe.star".to_string(), ..Default::default() };
    let globals = if more { GlobalsBuilder::standard().with(own).build() } else { art::globals() };
    art::unread::forget();
    let result = Module::with_temp_heap(|module| {
        let mut ev = Evaluator::new(&module);
        ev.extra = Some(&store);
        ev.before_stmt_for_dap(starlark::eval::BeforeStmtFunc::from_dyn(Box::new(art::Limit::new())));
        ev.eval_module(ast, &globals).map(|_| ())
    });
    let stopped = result.as_ref().is_err_and(|e| e.without_diagnostic().to_string().starts_with(art::STOPPED));
    if result.is_ok() || stopped { if let Some(e) = art::unread::error("recipe.star", text, store.ran.borrow_mut().make_contiguous()) { return Err(e.message.split(':').next().unwrap().into()) } }
    result.map_err(|e| e.without_diagnostic().to_string().lines().next().unwrap_or_default().trim().to_string())?;
    Ok(store.recipe.into_inner())
}
fn fats(f: &FigureRecipe) -> Option<String> { f.human.as_ref().map(|h| h.fat.iter().map(|f| format!("{:?} {:?} {:?} {:?} {:?}; ", f.at, f.much, f.sag, f.folds, f.lobe.as_ref().map(|l| (l.from, l.wide, l.drop, l.both)))).collect()) }

// ------------------------------------------------------------------ what is asked
struct Rng(u64);
impl Rng {
    fn next(&mut self) -> u64 { self.0 = self.0.wrapping_add(0x9e37_79b9_7f4a_7c15); let mut z = self.0; z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9); z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb); z ^ (z >> 31) }
    fn below(&mut self, n: usize) -> usize { (self.next() % n as u64) as usize }
    fn pick<'a>(&mut self, v: &[&'a str]) -> &'a str { v[self.below(v.len())] }
}
/// What an option may be given, what is right for it first; now and then what is right for none.
fn value(d: &mut Rng, call: &str, n: &str) -> String {
    if d.below(60) == 0 { return d.pick(&["None", "3", "'word'", "[1, 2]", "['a', 2]", "True", "-1", "1e9", "[]", "''", "\"a 'q' \\n\"", "0.5"]).into() }
    let places = ["'chest'", "'spine_02:.5@30'", "'back'", "['chest', 'back']", "'all'", "'face'", "'hands'", "'thigh_l:.4@90'", "'spine_01'", "'thigh_r:.2@170'", "'spine_02:.5'", "'chst'", "'zzz'", "'nobone:.5@20'", "'spine_02:@'", "'head:.6@0'", "'brow'", "'crown'", "'feet'", "'upperarm_l:.5@90+.01'"];
    let share = ["0", "1", ".3", ".55", "0.123456789", "1.0", "1.01", "-.1", "2", "2.5", "4"];
    let metres = [".05", ".1", ".12", ".2", ".013", ".003", "0", "1", "-1", "3.1", ".5", "6"];
    let whole = ["1", "2", "7", "0", "5", "6", "40", "2.5", "4096", "4097", "200", "201"];
    let colour = ["'#8a5a30'", "'brown'", "(.2, .3, .4)", "[0, 1, .5]", "'nocolour'", "(1, 2, 3)", "3", "'#zz'", "(.1, .2)", "'white'"];
    match (call, n) {
        ("beast", "kind") => format!("'{}'", if d.below(12) == 0 { d.pick(&["wulf", "zzz", "", "Wolf", "hors"]) } else { KINDS[d.below(KINDS.len())].name }),
        ("beast", "tris") => d.pick(&["6000", "20000", "36000.7", "400000", "5999", "-4"]).into(),
        ("beast", "height") => d.pick(&["1", ".8", ".02", "30", "31", ".01", "2.35"]).into(),
        ("beast", "hair") => d.pick(&["'strands'", "'solid'", "'fur'"]).into(),
        ("beast", "seed") => d.pick(&whole).into(),
        ("beast", _) => d.pick(&["1", ".7", ".65", "1.2", ".5", "0", "1.5", "2", "2.6", ".9", "1.05"]).into(),
        ("body", "coat") => d.pick(&["'bay'", "'grey'", "'black'", "'red'", "'#8a5a30'", "(.3, .2, .1)", "'white'", "'nocoat'", "'tabby'", "'green'", "7"]).into(),
        ("body", "pattern") => { let p = art::tex::hide::PATTERNS; if d.below(6) == 0 { "'strip'".into() } else { format!("'{}'", p[d.below(p.len())]) } }
        ("body", "marks") => { let p = art::tex::hide::MARKS; match d.below(5) { 0 => "'sock'".into(), 1 => format!("'{}'", p[d.below(p.len())]), 2 => "['blaze', 3]".into(), _ => format!("['{}', '{}']", p[d.below(p.len())], p[d.below(p.len())]) } }
        ("human", _) => d.pick(&["'head'", "['trunk', 'arms']", "['arms', 'head', 'arms']", "'legs'", "[]", "['head', 3]", "['arms', '']"]).into(),
        ("fat", "at") => d.pick(&["'belly'", "'all'", "['belly', 'chins']", "'spine_02:.5@30'", "'thigh_r:.2@170'", "'spine_01:.5@0'", "'bely'", "'zzz'", "['chest', 'thigh_l:.4@90']", "'nobone:.5@20'", "'upperarm_l:.5@90'"]).into(),
        ("fat", "wide" | "drop") => d.pick(&["0", ".05", ".2", ".1234", "1.1", "-1", ".9"]).into(),
        (_, "at" | "to") => d.pick(&places).into(),
        ("skin", "kind") => { let k = art::hide::KINDS; match d.below(8) { 0 => d.pick(&["'scr'", "'zzz'", "''"]).into(), 1 => format!("['{}', '{}']", k[d.below(k.len())], k[d.below(k.len())]), _ => format!("'{}'", k[d.below(k.len())]) } }
        ("stain", "kind") => { let k = art::hide::stain::KINDS; match d.below(8) { 0 => d.pick(&["'blod'", "'zzz'"]).into(), 1 => format!("['{}', '{}']", k[d.below(k.len())], k[d.below(k.len())]), _ => format!("'{}'", k[d.below(k.len())]) } }
        ("ink", "kind") => d.pick(&["'tattoo'", "'paint'", "'brand'", "'tatoo'", "'zzz'"]).into(),
        ("horn", "kind") => d.pick(&["'horn'", "'spike'", "'claw'", "'tusk'", "'thorn'", "'horns'", "'zzz'"]).into(),
        ("crust", "kind") => d.pick(&["'plates'", "'scutes'", "'knobs'", "'plate'", "'zzz'"]).into(),
        ("ink", "what") => { let all: Vec<&str> = art::hide::motifs::FLAT.iter().chain(&art::hide::motifs::BANDS).chain(&art::hide::motifs::FACES).copied().collect(); match d.below(6) { 0 => d.pick(&["'M0 0 L1 0 L1 1 Z'", "'m0 0'", "'Moon'", "'serpant'", "'zzz'", "''"]).into(), _ => format!("'{}'", all[d.below(all.len())]) } }
        ("ink", "text") => if d.below(12) == 0 { format!("'{}'", "é".repeat(401)) } else { d.pick(&["'Mark'", "''", "'Ærø'"]).into() },
        ("ink", "font") => d.pick(&["'serif'", "'sans'", "'runes'", "'mono'"]).into(),
        (_, "color" | "eyes" | "nose" | "mane" | "horn") => d.pick(&colour).into(),
        (_, "both" | "round") => d.pick(&["True", "False"]).into(),
        (_, "seed" | "teeth" | "rows" | "many" | "folds") => d.pick(&whole).into(),
        (_, "turn" | "bend" | "lean") => d.pick(&["0", "20", "-45.5", "170", "360", "400", "-701", "85"]).into(),
        (_, "age") => d.pick(&["5", "44", "95", "96", "4.9"]).into(),
        (_, "wide" | "high" | "deep" | "lip" | "long" | "tongue" | "reach" | "thick" | "size") => d.pick(&metres).into(),
        (_, "flesh" | "fang" | "mat" | "ball" | "on") => d.pick(&["'Flesh'", "'Gold'", "'M\"x'"]).into(),
        _ => d.pick(&share).into(),
    }
}
fn asked(d: &mut Rng, call: &str, names: &[String], required: usize) -> String {
    let much = 1 + d.below(5);
    let mut out: Vec<String> = Vec::new();
    // The first by its place, now and then.
    let by_place = required > 0 && d.below(2) == 0;
    for (i, n) in names.iter().enumerate() {
        let first = i < required || (i == 0 && matches!(call, "skin" | "ink") && d.below(5) > 0) || (n == "at" && d.below(4) > 0);
        if call == "ink" && n == "text" && out.first().is_some() && d.below(10) > 0 { continue }
        if !(if first { d.below(25) > 0 } else { d.below(names.len()) < much }) { continue }
        let v = if n == "on" && call == "body" { "1".into() } else { value(d, call, n) };
        out.push(if i == 0 && by_place { v } else { format!("{n}={v}") });
    }
    if d.below(80) == 0 { out.push("colour='red'".into()) }
    format!("{call}({})", out.join(", "))
}

const BEFORE: [&str; 6] = ["f.human(kind='human', height=1.8)", "f.human(kind='ogre')", "f.beast('wolf')", "f.bone('root', at=[0,0,0])\nf.bone('arm', 'root', at=[0,0,.6])", "f.bone('root', at=[0,0,0])\nf.bone('arm', 'root', at=[0,0,.6])\nf.egg((0,0,.5), .2, bone='arm')", ""];

/// Both, and what they say. `more`: the calls that are not a figure's.
fn same(before: &str, call: &str, more: bool, count: &mut [usize; 2]) {
    let start = format!("f = Figure('SK_T')\n{before}\n");
    let r = run(&start, false).unwrap_or_else(|e| panic!("{before}: {e}"));
    let beast = SAID.with_borrow(|s| s.0.clone()).unwrap();
    SAID.with_borrow_mut(|s| s.1.clear());
    let a = if more { run(call, true).map(|_| SAID.with_borrow_mut(|s| std::mem::take(&mut s.1))) } else { Ok(Vec::new()) };
    let a = a.and_then(|mut said| {
        let f = if more { r.figures[0].clone() } else { run(&format!("{start}f.{call}\n"), false)?.figures[0].clone() };
        said.extend([format!("{:?}", f.hides), format!("{:?}", f.stains), format!("{:?}", f.inks), format!("{:?}", f.grafts)]);
        said.extend(fats(&f));
        Ok(said.iter().map(|t| bare(t)).collect::<Vec<_>>())
    });
    let c = in_c(&format!("{call}\n"), &r.figures[0], &beast);
    count[a.is_err() as usize] += 1;
    if std::env::var("SAY").is_ok() { if let Err(e) = &a { println!("    {}", e.chars().take(70).collect::<String>()) } }
    assert_eq!(a, c, "{before}\n{call}");
}

#[test]
fn calls_of_flesh_say_the_same() {
    SAID.with_borrow_mut(|s| s.0 = BeastRecipe::of("horse"));
    let (mut d, mut n) = (Rng(5), [0; 2]);
    for call in ["fat", "maw", "eye", "crust", "horn", "skin", "stain", "ink"] {
        let (names, required, _) = listed(call);
        let names: Vec<String> = names.iter().map(|n| word(*n)).collect();
        for i in 0..std::env::var("MANY").map_or(700, |x| x.parse().unwrap()) { let text = asked(&mut d, call, &names, required); same(BEFORE[[0, 0, 1, 0, 2, 3, 4, 5][i % 8]], &text, false, &mut n) }
        println!("{call}: {} good, {} wrong so far", n[0], n[1]);
    }
    assert!(n[0] > 500 && n[1] > 500);
}
#[test]
fn beasts_and_their_looks_say_the_same() {
    let (mut d, mut n) = (Rng(6), [0; 2]);
    let of = |v: &[&str]| v.iter().map(|x| x.to_string()).collect::<Vec<_>>();
    for i in 0..2500 {
        SAID.with_borrow_mut(|s| s.0 = BeastRecipe::of(KINDS[i % KINDS.len()].name));
        let (call, names, required) = match i % 5 { 0 | 1 => ("beast", of(art::star_beast::NAMES), 1), 4 if i % 3 == 0 => ("human", of(WITHOUT), 0), _ => ("body", of(BODY), 1) };
        // What is a person's is told at once: most ask for none of it.
        let names = if call == "body" && d.below(8) > 0 { names.into_iter().filter(|n| !["skin", "hair", "lips", "brows", "blush", "stubble", "freckles", "scalp", "under", "top"].contains(&n.as_str())).collect() } else { names };
        let text = asked(&mut d, call, &names, required);
        same("", &text, true, &mut n);
    }
    println!("{} good, {} wrong", n[0], n[1]);
    assert!(n[0] > 300 && n[1] > 300);
}
