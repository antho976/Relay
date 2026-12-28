//! The recipe language in C (c/star) against starlark-rust, with the tool's own dialect: the same text through both must print
//! the same, call the same things with the same arguments, and be wrong at the same place in the same words.
//!
//! What a recipe calls of the tool is a stand-in on both sides: a thing that has every attribute, can be called and reckoned
//! with, and writes down each time it is. `STAR_KEY=<file>` writes programs and answers for c/star/test.c, which then needs no Rust.

use allocative::Allocative;
use starlark::any::ProvidesStaticType;
use starlark::environment::{Globals, GlobalsBuilder, LibraryExtension, Module};
use starlark::eval::{Arguments, BeforeStmtFunc, BeforeStmtFuncDyn, Evaluator};
use starlark::starlark_module;
use starlark::starlark_simple_value;
use starlark::syntax::AstModule;
use starlark::values::dict::AllocDict;
use starlark::values::list::AllocList;
use starlark::values::none::NoneType;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, NoSerialize, StarlarkPagablePanic, StarlarkValue, Value, ValueLike};
use starlark_derive::starlark_value;
use std::cell::{Cell, RefCell};
use std::ffi::{c_char, c_void};
use std::fmt::Write;

const FILE: &str = "recipe.star";
const NUMS: &[&str] = &["random", "uniform", "gauss", "height", "width", "top", "long"];
/// Flat points; points; a dict: what recipes unpack, walk over or add to.
const FLAT: &[&str] = &["rr", "rect", "arc"];
const POINTS: &[&str] = &["hang", "spline", "circle", "line", "spiral", "offset", "walk", "points", "bend", "helix", "along", "scatter", "flat"];

// ------------------------------------------------------------------ starlark-rust

#[derive(Default, ProvidesStaticType)]
struct Log { out: RefCell<String>, n: Cell<i64> }

#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
struct Thing(String);
starlark_simple_value!(Thing);
impl std::fmt::Display for Thing { fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result { write!(f, "<{}>", self.0) } }

thread_local!(static LOG: Log = Log::default());
fn say(line: String) -> i64 { LOG.with(|l| { l.out.borrow_mut().push_str(&line); l.out.borrow_mut().push('\n'); let n = l.n.get(); l.n.set(n + 1); n }) }
fn reckon<'v>(heap: Heap<'v>, line: String, op: &str) -> Value<'v> { let n = say(line); heap.alloc(Thing(format!("{op}#{n}"))) }

#[starlark_value(type = "Thing")]
impl<'v> StarlarkValue<'v> for Thing {
    fn get_attr(&self, a: &str, heap: Heap<'v>) -> Option<Value<'v>> { Some(heap.alloc(Thing(format!("{}.{a}", self.0)))) }
    fn write_hash(&self, h: &mut starlark::collections::StarlarkHasher) -> starlark::Result<()> { std::hash::Hash::hash(&self.0, h); Ok(()) }
    fn equals(&self, o: Value<'v>) -> starlark::Result<bool> { Ok(o.downcast_ref::<Thing>().is_some_and(|o| o.0 == self.0)) }
    fn minus(&self, heap: Heap<'v>) -> starlark::Result<Value<'v>> { Ok(reckon(heap, format!("- {self}"), "-")) }
    fn add(&self, o: Value<'v>, heap: Heap<'v>) -> Option<starlark::Result<Value<'v>>> { Some(Ok(reckon(heap, format!("{self} + {}", o.to_repr()), "+"))) }
    fn radd(&self, o: Value<'v>, heap: Heap<'v>) -> Option<starlark::Result<Value<'v>>> { Some(Ok(reckon(heap, format!("{} + {self}", o.to_repr()), "+"))) }
    fn mul(&self, o: Value<'v>, heap: Heap<'v>) -> Option<starlark::Result<Value<'v>>> { Some(Ok(reckon(heap, format!("{self} * {}", o.to_repr()), "*"))) }
    fn rmul(&self, o: Value<'v>, heap: Heap<'v>) -> Option<starlark::Result<Value<'v>>> { Some(Ok(reckon(heap, format!("{} * {self}", o.to_repr()), "*"))) }
    fn sub(&self, o: Value<'v>, heap: Heap<'v>) -> starlark::Result<Value<'v>> { Ok(reckon(heap, format!("{self} - {}", o.to_repr()), "-")) }
    fn div(&self, o: Value<'v>, heap: Heap<'v>) -> starlark::Result<Value<'v>> { Ok(reckon(heap, format!("{self} / {}", o.to_repr()), "/")) }

    fn invoke(&self, _me: Value<'v>, args: &Arguments<'v, '_>, eval: &mut Evaluator<'v, '_, '_>) -> starlark::Result<Value<'v>> {
        let heap = eval.heap();
        let a: Vec<Value> = args.positions(heap)?.collect();
        let words = args.names_map()?;
        let all: Vec<String> = a.iter().map(|v| v.to_repr()).chain(words.iter().map(|(k, v)| format!("{}={}", k.as_str(), v.to_repr()))).collect();
        let k = say(format!("{}({})", self.0, all.join(", ")));
        let last = self.0.rsplit('.').next().unwrap_or("");
        Ok(match last {
            _ if NUMS.contains(&last) => heap.alloc((k % 8) as f64 / 8.),
            "randint" if !a.is_empty() => a[0],
            "choice" if !a.is_empty() => { let v: Vec<Value> = a[0].iterate(heap)?.collect(); if v.is_empty() { Value::new_none() } else { v[k as usize % v.len()] } }
            "body" | "paint" => heap.alloc(AllocDict([("Skin", 1), ("Suit", 2)])),
            _ if FLAT.contains(&last) => heap.alloc(AllocList((0..3).map(|i| (i as f64, i as f64 * 0.5)))),
            _ if POINTS.contains(&last) => heap.alloc(AllocList((0..3).map(|i| (i as f64, i as f64 * 0.5, 0.0)))),
            _ => heap.alloc(Thing(format!("{last}#{k}"))),
        })
    }
}

#[starlark_module]
fn printing(b: &mut GlobalsBuilder) {
    fn print(#[starlark(args)] args: UnpackTuple<Value>) -> anyhow::Result<NoneType> {
        let line = args.items.iter().map(|v| v.unpack_str().map(str::to_string).unwrap_or_else(|| v.to_str())).collect::<Vec<_>>().join(" ");
        LOG.with(|l| { l.out.borrow_mut().push_str(&line); l.out.borrow_mut().push('\n') });
        Ok(NoneType)
    }
}

/// A function that takes options as those of the tool do, and says what it read: `star_bind` and its readers against `starlib::bind` and its.
#[starlark_module]
fn with_options(b: &mut GlobalsBuilder) {
    fn opts<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: starlark::collections::SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let b = relay_art::starlib::bind("opts", &["at", "r", "seg", "cap", "mat", "size", "long", "turn", "pts"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let at = b.v3("at", [0.; 3], heap)?;
        let (r, seg, cap, mat) = (b.f64("r", 0.5)?, b.uint("seg", 12, 3)?, b.bool("cap", true)?, b.string("mat", "Steel")?);
        let size = match b.get("size") { None => [1.; 2], Some(v) => relay_art::starlib::vecn::<2>(v, heap, "opts() `size`")? };
        let (long, turn) = (b.f64("long", 1.)?, b.f64("turn", 0.)?);
        let n = match b.get("pts") { None => 0, Some(v) => relay_art::starlib::list(v, heap, "opts() `pts`")?.len() };
        LOG.with(|l| writeln!(l.out.borrow_mut(), "{} {} {} {r} {seg} {cap} {mat} {} {} {long} {turn} {n}", at[0], at[1], at[2], size[0], size[1])).unwrap();
        Ok(NoneType)
    }
}

fn plain() -> GlobalsBuilder { GlobalsBuilder::extended_by(&[LibraryExtension::StructType, LibraryExtension::Json, LibraryExtension::Map, LibraryExtension::Filter, LibraryExtension::Partial]) }

/// Every name the tool gives a recipe that is not the language's own, `math` or `vec`: `Asset`, `solid.box`.
fn names() -> Vec<String> {
    let own: Vec<String> = plain().build().names().map(|n| n.as_str().to_string()).chain(["math", "vec", "print"].map(String::from)).collect();
    let mut out = Vec::new();
    for (name, v) in relay_art::globals().iter().filter(|g| !own.iter().any(|o| o == g.0)) {
        if v.to_value().get_type() == "namespace" { out.extend(v.to_value().dir_attr().into_iter().map(|a| format!("{name}.{a}"))) } else { out.push(name.to_string()) }
    }
    out.sort_by_key(|n| (n.contains('.'), n.clone()));
    out
}

fn with_stand_ins(names: &[String]) -> Globals {
    let mut b = plain().with(printing).with(with_options).with_namespace("math", relay_art::starlib::math).with_namespace("vec", relay_art::starlib::vec);
    for n in names.iter().filter(|n| !n.contains('.')) { b.set(n, Thing(n.clone())) }
    let mut spaces: Vec<&str> = names.iter().filter_map(|n| n.split_once('.').map(|n| n.0)).collect();
    spaces.dedup();
    for s in spaces {
        b.namespace(s, |b| for n in names.iter().filter(|n| n.split_once('.').is_some_and(|n| n.0 == s)) { b.set(&n[s.len() + 1..], Thing(n.clone())) });
    }
    b.build()
}

struct Steps { n: usize, most: usize }
impl<'e> BeforeStmtFuncDyn<'e> for Steps {
    fn call<'v>(&mut self, _: starlark::codemap::FileSpanRef, _: bool, _: &mut Evaluator<'v, '_, 'e>) -> starlark::Result<()> {
        self.n += 1;
        if self.n <= self.most { return Ok(()) }
        Err(starlark::Error::new_other(anyhow::anyhow!("the recipe ran {} statements without finishing; a loop is too long or never ends (RELAY_ART_EVAL_STEPS raises the limit)", self.most)))
    }
}

/// All that a program did, and how it ended. None: starlark-rust itself panicked, as over json.decode("1e999").
fn in_rust(globals: &Globals, text: &str, most: usize) -> Option<String> { std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| through_rust(globals, text, most))).ok() }
fn through_rust(globals: &Globals, text: &str, most: usize) -> String {
    LOG.with(|l| { l.out.borrow_mut().clear(); l.n.set(0) });
    let done = AstModule::parse(FILE, text.to_string(), &relay_art::dialect()).and_then(|ast| Module::with_temp_heap(|module| {
        let mut ev = Evaluator::new(&module);
        let _ = ev.set_max_callstack_size(200);
        ev.before_stmt_for_dap(BeforeStmtFunc::from_dyn(Box::new(Steps { n: 0, most })));
        ev.eval_module(ast, globals).map(|_| ())
    }));
    let mut out = LOG.with(|l| std::mem::take(&mut *l.out.borrow_mut()));
    match done {
        Ok(()) => out.push_str("ok\n"),
        Err(e) => {
            match e.span().map(|s| s.resolve_span()) {
                Some(r) => write!(out, "wrong {}:{}-{}:{}", r.begin.line + 1, r.begin.column + 1, r.end.line + 1, r.end.column + 1).unwrap(),
                None => out.push_str("wrong -"),
            }
            writeln!(out, " {}", e.without_diagnostic()).unwrap();
        }
    }
    out
}

// ------------------------------------------------------------------ c/star (star.h)

#[repr(C)] #[derive(Clone, Copy)] struct Text { p: *const c_char, n: usize }
#[repr(C)] #[derive(Clone, Copy)] struct Val { kind: u32, x: u64 }
#[repr(C)] struct Host { of_type: *const HostType, of: *mut c_void }      // c: Host
#[repr(C)] struct StarRules { steps: usize, seconds: f64, bytes: usize, calls: u32, deep: u32, nest: u32, stack: usize, file: *const c_char }
#[repr(C)] struct StarWrong { wrong: bool, at: bool, from: u32, to: u32, line: u32, col: u32, why: Text }
#[repr(C)] struct Param { name: *const c_char, how: u32 }
type Fn = extern "C" fn(*mut c_void, Val, *const Val, *const Native) -> Val;
#[repr(C)] struct Native { name: *const c_char, run: Fn, params: *const Param, n: u32, more: *const c_void, of_type: *const c_char }
#[repr(C)] struct HostType {
    name: *const c_char, methods: *const Native, n: usize,
    attr: extern "C" fn(*mut c_void, Val, Text) -> Val,
    show: extern "C" fn(*mut c_void, Val) -> Text,
    same: extern "C" fn(Val, Val) -> bool,
    hash: extern "C" fn(Val, *mut u64) -> bool,
    op: extern "C" fn(*mut c_void, u32, Val, Val, bool) -> Val,
    call: extern "C" fn(*mut c_void, Val, *const Val, usize, Val) -> Val,
}
struct Still<T>(T);
unsafe impl<T> Sync for Still<T> {}
#[repr(C, align(16))] struct Mem([u8; 128]);
extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn star_rules() -> StarRules;
    fn star_open(m: *mut Mem, r: *const StarRules) -> *mut c_void;
    fn star_run(s: *mut c_void, text: *const c_char, n: usize) -> bool;
    fn star_reads(s: *mut c_void, text: *const c_char, n: usize) -> bool;
    fn star_wrong(s: *const c_void) -> *const StarWrong;
    fn star_math(s: *mut c_void);
    fn star_give(s: *mut c_void, name: *const c_char, v: Val);
    fn star_give_in(s: *mut c_void, space: Val, name: *const c_char, v: Val);
    fn star_space(s: *mut c_void, name: *const c_char) -> Val;
    fn star_native(s: *mut c_void, n: *const Native) -> Val;
    fn star_host(s: *mut c_void, t: *const HostType, of: *mut c_void) -> Val;
    fn star_text(s: *mut c_void, t: Text) -> Val;
    fn star_tuple(s: *mut c_void, of: *const Val, n: usize) -> Val;
    fn star_list(s: *mut c_void, of: *const Val, n: usize) -> Val;
    fn star_dict(s: *mut c_void) -> Val;
    fn star_put(s: *mut c_void, d: Val, k: Val, v: Val) -> bool;
    fn star_repr(s: *mut c_void, v: Val) -> Text;
    fn star_str(s: *mut c_void, v: Val) -> Text;
    fn star_items(s: *mut c_void, v: Val, items: *mut *const Val, n: *mut usize) -> bool;
}
const UNSET: Val = Val { kind: 0, x: 0 };
const WRONG: Val = Val { kind: 1, x: 0 };
const NONE: Val = Val { kind: 2, x: 0 };
fn real(d: f64) -> Val { Val { kind: 5, x: d.to_bits() } }
fn text(s: &str) -> Text { Text { p: s.as_ptr().cast(), n: s.len() } }
fn seen<'a>(t: Text) -> &'a str { if t.n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(t.p.cast(), t.n) }).expect("good UTF-8 from C") } }

static THING: Still<HostType> = Still(HostType { name: c"Thing".as_ptr(), methods: std::ptr::null(), n: 0, attr, show, same, hash, op, call });
type Name = Box<String>;                // where it is does not change when the list grows
thread_local!(static THINGS: RefCell<Vec<Name>> = const { RefCell::new(Vec::new()) });
fn thing(s: *mut c_void, name: String) -> Val {
    let b = Box::new(name);
    let p: *const String = &*b;
    THINGS.with(|t| t.borrow_mut().push(b));
    unsafe { star_host(s, &THING.0, p as *mut c_void) }
}
fn called<'a>(v: Val) -> &'a String { unsafe { &*((*(v.x as *const Host)).of as *const String) } }
fn repr(s: *mut c_void, v: Val) -> String { seen(unsafe { star_repr(s, v) }).to_string() }
extern "C" fn attr(s: *mut c_void, me: Val, name: Text) -> Val { thing(s, format!("{}.{}", called(me), seen(name))) }
extern "C" fn show(s: *mut c_void, me: Val) -> Text { let t = format!("<{}>", called(me)); let v = unsafe { star_text(s, text(&t)) }; unsafe { star_str(s, v) } }
extern "C" fn same(a: Val, b: Val) -> bool { a.kind == b.kind && called(a) == called(b) }
extern "C" fn hash(v: Val, h: *mut u64) -> bool { unsafe { *h = called(v).bytes().fold(7u64, |h, b| h.wrapping_mul(31).wrapping_add(b as u64)) }; true }
extern "C" fn op(s: *mut c_void, op: u32, a: Val, b: Val, turned: bool) -> Val {
    let sign = match op { 10 => "-", 11 => "+", 12 => "*", 14 => "/", 22 => "-", _ => return UNSET };
    if turned && op != 11 && op != 12 { return UNSET }
    let (l, r) = if turned { (b, a) } else { (a, b) };
    let k = say(if op == 22 { format!("- {}", repr(s, a)) } else { format!("{} {sign} {}", repr(s, l), repr(s, r)) });
    thing(s, format!("{sign}#{k}"))
}
fn items<'a>(s: *mut c_void, v: Val) -> Option<&'a [Val]> {
    let (mut p, mut n) = (std::ptr::null(), 0);
    unsafe { star_items(s, v, &mut p, &mut n) }.then(|| if n == 0 { &[][..] } else { unsafe { std::slice::from_raw_parts(p, n) } })
}
extern "C" fn call(s: *mut c_void, me: Val, a: *const Val, n: usize, words: Val) -> Val {
    let a = if n == 0 { &[][..] } else { unsafe { std::slice::from_raw_parts(a, n) } };
    let mut all: Vec<String> = a.iter().map(|v| repr(s, *v)).collect();
    // The words' own list of pairs: a dict walks over its keys, so its values are asked for through its text alone.
    all.extend(pairs(words).iter().map(|(k, v)| format!("{}={}", seen(unsafe { star_str(s, *k) }), repr(s, *v))));
    let name = called(me);
    let k = say(format!("{name}({})", all.join(", ")));
    let last = name.rsplit('.').next().unwrap_or("");
    match last {
        _ if NUMS.contains(&last) => real((k % 8) as f64 / 8.),
        "randint" if n > 0 => a[0],
        "choice" if n > 0 => match items(s, a[0]) { None => WRONG, Some([]) => NONE, Some(v) => v[k as usize % v.len()] },
        "body" | "paint" => unsafe {
            let d = star_dict(s);
            for (k, v) in [("Skin", 1), ("Suit", 2)] { star_put(s, d, star_text(s, text(k)), Val { kind: 4, x: v }); }
            d
        },
        _ if FLAT.contains(&last) || POINTS.contains(&last) => {
            let wide = if FLAT.contains(&last) { 2 } else { 3 };
            let v: Vec<Val> = (0..3).map(|i| unsafe { star_tuple(s, [real(i as f64), real(i as f64 * 0.5), real(0.)].as_ptr(), wide) }).collect();
            unsafe { star_list(s, v.as_ptr(), 3) }
        }
        _ => thing(s, format!("{last}#{k}")),
    }
}
/// A dict's pairs (`Dict` and `Pair` of in.h).
fn pairs(v: Val) -> Vec<(Val, Val)> {
    #[repr(C)] struct Pair { key: Val, value: Val, hash: u32 }      // c: Pair
    #[repr(C)] struct Dict { p: *const Pair, n: usize }      // c: Dict, its head
    let d = unsafe { &*(v.x as *const Dict) };
    if d.n == 0 { return Vec::new() }
    unsafe { std::slice::from_raw_parts(d.p, d.n) }.iter().map(|p| (p.key, p.value)).collect()
}
extern "C" fn print(s: *mut c_void, _: Val, a: *const Val, _: *const Native) -> Val {
    let line = items(s, unsafe { *a }).unwrap_or(&[]).iter().map(|v| seen(unsafe { star_str(s, *v) })).collect::<Vec<_>>().join(" ");
    LOG.with(|l| { l.out.borrow_mut().push_str(&line); l.out.borrow_mut().push('\n') });
    NONE
}
static REST: Still<Param> = Still(Param { name: c"args".as_ptr(), how: 1024 });
static PRINT: Still<Native> = Still(Native { name: c"print".as_ptr(), run: print, params: &REST.0, n: 1, more: std::ptr::null(), of_type: std::ptr::null() });

#[repr(C)] struct Bound { fname: *const c_char, names: *const *const c_char, n: usize, v: [Val; 128], s: *mut c_void, read: [u64; 2] }
extern "C" {
    fn star_bind(s: *mut c_void, b: *mut Bound, fname: *const c_char, names: *const *const c_char, n: usize, required: usize, args: Val, words: Val) -> bool;
    fn star_in_bound(b: *const Bound, name: *const c_char) -> Val;
    fn bound_num(s: *mut c_void, b: *const Bound, name: *const c_char, out: *mut f64) -> bool;
    fn bound_nums(s: *mut c_void, b: *const Bound, name: *const c_char, out: *mut f64, n: usize) -> bool;
    fn bound_text(s: *mut c_void, b: *const Bound, name: *const c_char, out: *mut Text) -> bool;
    fn bound_bool(s: *mut c_void, b: *const Bound, name: *const c_char, out: *mut bool) -> bool;
    fn bound_count(s: *mut c_void, b: *const Bound, name: *const c_char, least: u32, out: *mut u32) -> bool;
    fn star_a_list(s: *mut c_void, v: Val, what: *const c_char, p: *mut *const Val, n: *mut usize) -> bool;
}
static NAMES: Still<[*const c_char; 9]> = Still([c"at".as_ptr(), c"r".as_ptr(), c"seg".as_ptr(), c"cap".as_ptr(), c"mat".as_ptr(), c"size".as_ptr(), c"long".as_ptr(), c"turn".as_ptr(), c"pts".as_ptr()]);
extern "C" fn opts(s: *mut c_void, _: Val, a: *const Val, _: *const Native) -> Val {
    let mut b = Bound { fname: std::ptr::null(), names: std::ptr::null(), n: 0, v: [UNSET; 128], s: std::ptr::null_mut(), read: [0; 2] };
    let (mut at, mut r, mut seg, mut cap, mut mat, mut size, mut long, mut turn, mut p, mut n) = ([0f64; 3], 0.5f64, 12u32, true, text("Steel"), [1f64; 2], 1f64, 0f64, std::ptr::null(), 0usize);
    let ok = unsafe {
        star_bind(s, &mut b, c"opts".as_ptr(), NAMES.0.as_ptr(), 9, 1, *a, *a.add(1)) && bound_nums(s, &b, c"at".as_ptr(), at.as_mut_ptr(), 3) && bound_num(s, &b, c"r".as_ptr(), &mut r)
            && bound_count(s, &b, c"seg".as_ptr(), 3, &mut seg) && bound_bool(s, &b, c"cap".as_ptr(), &mut cap) && bound_text(s, &b, c"mat".as_ptr(), &mut mat) && bound_nums(s, &b, c"size".as_ptr(), size.as_mut_ptr(), 2)
            && bound_num(s, &b, c"long".as_ptr(), &mut long) && bound_num(s, &b, c"turn".as_ptr(), &mut turn)
            && (star_in_bound(&b, c"pts".as_ptr()).kind == 0 || star_a_list(s, star_in_bound(&b, c"pts".as_ptr()), c"opts() `pts`".as_ptr(), &mut p, &mut n))
    };
    if !ok { return WRONG }
    LOG.with(|l| writeln!(l.out.borrow_mut(), "{} {} {} {r} {seg} {cap} {} {} {} {long} {turn} {n}", at[0], at[1], at[2], seen(mat), size[0], size[1])).unwrap();
    NONE
}
static BOTH: Still<[Param; 2]> = Still([Param { name: c"args".as_ptr(), how: 1024 }, Param { name: c"kwargs".as_ptr(), how: 2048 }]);
static OPTS: Still<Native> = Still(Native { name: c"opts".as_ptr(), run: opts, params: BOTH.0.as_ptr(), n: 2, more: std::ptr::null(), of_type: std::ptr::null() });

fn place(text: &str, at: u32) -> String {
    let before = &text[..at as usize];
    format!("{}:{}", before.matches('\n').count() + 1, before.rsplit('\n').next().unwrap_or("").chars().count() + 1)
}

fn in_c(names: &[String], program: &str, most: usize) -> String {
    LOG.with(|l| { l.out.borrow_mut().clear(); l.n.set(0) });
    let mut mem = Mem([0; 128]);
    let c = |s: &str| std::ffi::CString::new(s).unwrap();
    let kept: Vec<_> = names.iter().map(|n| (n.split_once('.').map(|n| (c(n.0), c(n.1))), c(n))).collect();
    let out = unsafe {
        mem_open(&mut mem);
        let rules = StarRules { steps: most, file: c"recipe.star".as_ptr(), ..star_rules() };
        let s = star_open(&mut mem, &rules);
        star_give(s, c"print".as_ptr(), star_native(s, &PRINT.0));
        star_give(s, c"opts".as_ptr(), star_native(s, &OPTS.0));
        star_math(s);
        let mut space: Option<(&std::ffi::CString, Val)> = None;
        for (n, (parts, whole)) in names.iter().zip(&kept) {
            let v = thing(s, n.clone());
            let Some((of, name)) = parts else { star_give(s, whole.as_ptr(), v); continue };
            if space.is_none_or(|x| x.0 != of) { let v = star_space(s, of.as_ptr()); star_give(s, of.as_ptr(), v); space = Some((of, v)) }
            star_give_in(s, space.unwrap().1, name.as_ptr(), v);
        }
        let ok = star_run(s, program.as_ptr().cast(), program.len());
        let mut out = LOG.with(|l| std::mem::take(&mut *l.out.borrow_mut()));
        let w = &*star_wrong(s);
        if ok { out.push_str("ok\n") }
        else if w.at { writeln!(out, "wrong {}-{} {}", place(program, w.from), place(program, w.to), seen(w.why)).unwrap() }
        else { writeln!(out, "wrong - {}", seen(w.why)).unwrap() }
        mem_close(&mut mem);
        out
    };
    THINGS.with(|t| t.borrow_mut().clear());
    out
}

// ------------------------------------------------------------------ the programs

/// Programs put together at random, each of a kind that mostly runs.
struct Make { seed: u32, vars: Vec<(String, char)>, fns: usize, out: String }
impl Make {
    fn next(&mut self, n: u32) -> u32 { self.seed = self.seed.wrapping_mul(1664525).wrapping_add(1013904223); (self.seed >> 8) % n }
    fn one(&mut self, of: &[&str]) -> String { let k = self.next(of.len() as u32); of[k as usize].to_string() }
    fn var(&mut self, kind: char) -> Option<String> {
        let of: Vec<String> = self.vars.iter().filter(|v| v.1 == kind).map(|v| v.0.clone()).collect();
        if of.is_empty() { None } else { let k = self.next(of.len() as u32); Some(of[k as usize].clone()) }
    }
    /// An expression: n number, t text, l list, d dict, b bool. Now and then of another kind than was asked for.
    fn expr(&mut self, kind: char, deep: u32) -> String {
        let kind = if self.next(60) == 0 { ['n', 't', 'l', 'd', 'b'][self.next(5) as usize] } else { kind };
        if self.next(3) == 0 { if let Some(v) = self.var(kind) { return v } }
        let d = deep.saturating_sub(1);
        if deep == 0 {
            return match kind {
                'n' => self.one(&["0", "1", "2", "3", "7", "-1", "10", "255", "1.5", "0.1", "2.0", "-3.25", "1e10", "1e-7", "100000", "2147483647", "9223372036854775807", "1 << 70", "0.30000000000000004"]),
                't' => self.one(&["''", "'a'", "'abc'", "'Hello World'", "'é日'", "'a,b,c'", "' x '", "'%s'", "'{}'", "'12'", "'a\\nb'", "\"it's\""]),
                'l' => self.one(&["[]", "[1]", "[3, 1, 2]", "['a', 'b']", "[[1, 2], [3]]", "[1.5, 2]", "(1, 2, 3)", "range(5)"]),
                'd' => self.one(&["{}", "{'a': 1}", "{1: 'x', 2: 'y'}", "{'k': [1, 2], 'a': 2}"]),
                _ => self.one(&["True", "False", "None", "0", "''"]),
            };
        }
        match kind {
            'n' => match self.next(16) {
                // By small numbers only: a tuple times two thousand million is no trouble to the C, which refuses it, but takes all there is in the Rust.
                0 | 1 => { let by = self.one(&["0", "1", "2", "3", "-1", "2.5", "7"]); format!("({} * {by})", self.expr('n', d)) }
                2..=6 => { let o = self.one(&["+", "-", "/", "//", "%", "&", "|", "^", "<<", ">>", "+", "-"]); format!("({} {o} {})", self.expr('n', d), self.expr('n', d)) }
                7 => format!("len({})", self.expr('l', d)),
                8 => format!("len({})", self.expr('t', d)),
                9 => { let o = self.one(&["-", "~", "+"]); format!("{o}{}", self.expr('n', d)) }
                10 => { let o = self.one(&["int", "float", "abs", "int", "bool"]); format!("{o}({})", self.expr('n', d)) }
                11 => { let o = self.one(&["max", "min"]); format!("{o}({}, {})", self.expr('n', d), self.expr('n', d)) }
                12 => { let o = self.one(&["find", "count", "rfind"]); format!("{}.{o}({})", self.expr('t', d), self.expr('t', d)) }
                13 => format!("({} if {} else {})", self.expr('n', d), self.expr('b', d), self.expr('n', d)),
                14 => { let o = self.one(&["sqrt", "sin", "floor", "fabs", "exp"]); format!("math.{o}({})", self.expr('n', d)) }
                _ => format!("{}.get({}, {})", self.expr('d', d), self.expr('t', d), self.expr('n', d)),
            },
            't' => match self.next(13) {
                0 | 1 => format!("({} + {})", self.expr('t', d), self.expr('t', d)),
                2 => format!("({} * {})", self.expr('t', d), self.next(4)),
                3 | 4 => { let k = ['n', 'l', 'd', 't'][self.next(4) as usize]; let o = self.one(&["str", "repr", "str"]); format!("{o}({})", self.expr(k, d)) }
                5 => { let o = self.one(&["upper", "lower", "title", "strip", "capitalize"]); format!("{}.{o}()", self.expr('t', d)) }
                6 => format!("{}.replace({}, {})", self.expr('t', d), self.expr('t', d), self.expr('t', d)),
                7 => { let (a, b, c) = (self.next(5) as i32 - 2, self.next(7) as i32 - 2, self.one(&["", ":", ":2", ":-1"])); format!("{}[{a}:{b}{c}]", self.expr('t', d)) }
                8 => { let o = self.one(&["%s", "%r", "%s|%%"]); let k = ['n', 'l', 'd'][self.next(3) as usize]; format!("('{o}' % ({},))", self.expr(k, d)) }
                9 => { let o = self.one(&["%d", "%x", "%f", "%e", "%g", "%o", "%X"]); format!("('{o}' % {})", self.expr('n', d)) }
                10 => format!("'{{}}-{{!r}}'.format({}, {})", self.expr('n', d), self.expr('t', d)),
                11 => format!("{}.join([str(q) for q in {}])", self.expr('t', d), self.expr('l', d)),
                _ => format!("({} if {} else {})", self.expr('t', d), self.expr('b', d), self.expr('t', d)),
            },
            'l' => match self.next(13) {
                0 | 1 => format!("[{}, {}, {}]", self.expr('n', d), self.expr('n', d), self.expr('t', d)),
                2 => { let i = self.one(&["", " if q", " if not q"]); format!("[(q, {}) for q in {}{i}]", self.expr('n', d), self.expr('l', d)) }
                3 => { let o = self.one(&["sorted", "list", "reversed", "tuple", "enumerate"]); format!("{o}({})", self.expr('l', d)) }
                4 => format!("range({})", self.next(9)),
                5 => format!("({} + {})", self.expr('l', d), self.expr('l', d)),
                6 => format!("({} * {})", self.expr('l', d), self.next(3)),
                7 => format!("zip({}, {})", self.expr('l', d), self.expr('l', d)),
                8 => { let o = self.one(&["keys", "values", "items"]); format!("{}.{o}()", self.expr('d', d)) }
                9 => format!("{}.split({})", self.expr('t', d), self.expr('t', d)),
                10 => { let (a, b) = (self.next(5) as i32 - 2, self.next(7) as i32 - 2); format!("{}[{a}:{b}]", self.expr('l', d)) }
                11 => { let r = self.one(&["", ", reverse=True"]); format!("sorted({}, key=lambda q: {}{r})", self.expr('l', d), self.one(&["str(q)", "0", "len(str(q))", "q"])) }
                _ => format!("({}, {})", self.expr('l', d), self.expr('d', d)),
            },
            'd' => match self.next(5) {
                0 | 1 => format!("{{{}: {}, {}: {}}}", self.expr('t', d), self.expr('n', d), self.expr('n', d), self.expr('l', d)),
                2 => format!("{{str(q): q for q in {}}}", self.expr('l', d)),
                3 => format!("dict({}, z={})", self.expr('d', d), self.expr('n', d)),
                _ => format!("({} | {})", self.expr('d', d), self.expr('d', d)),
            },
            _ => match self.next(7) {
                0 | 1 => { let o = self.one(&["<", ">", "<=", ">=", "==", "!="]); let k = ['n', 't', 'l', 'n'][self.next(4) as usize]; format!("({} {o} {})", self.expr(k, d), self.expr(k, d)) }
                2 => { let o = self.one(&["in", "not in"]); format!("({} {o} {})", self.expr('n', d), self.expr('l', d)) }
                3 => { let o = self.one(&["and", "or"]); format!("({} {o} {})", self.expr('b', d), self.expr('b', d)) }
                4 => format!("not {}", self.expr('b', d)),
                5 => format!("({} in {})", self.expr('t', d), self.expr('t', d)),
                _ => { let o = self.one(&["any", "all", "bool"]); format!("{o}({})", self.expr('l', d)) }
            },
        }
    }
    fn name(&mut self, kind: char) -> String {
        if self.next(3) == 0 { if let Some(v) = self.var(kind) { return v } }
        let n = format!("{kind}{}", self.vars.len());
        self.vars.push((n.clone(), kind));
        n
    }
    fn lines(&mut self, n: u32, indent: usize, inner: bool, looped: bool) {
        for _ in 0..n {
            let pad = "    ".repeat(indent);
            let k = ['n', 't', 'l', 'd', 'n'][self.next(5) as usize];
            let line = match self.next(if indent > 2 { 9 } else { 14 }) {
                0..=2 => { let e = self.expr(k, 3); let v = self.name(k); format!("{v} = {e}") }
                3 | 4 => format!("print({}, {})", self.expr(k, 2), self.expr('n', 2)),
                5 => match self.var('n') { Some(v) => { let o = self.one(&["+=", "-=", "*= 2 +", "//=", "|="]); format!("{v} {o} {}", if o == "*= 2 +" { "1".into() } else { self.expr('n', 1) }) } None => "pass".into() },
                6 => match self.var('l') { Some(v) => { let o = self.one(&["append", "extend", "insert(0, 1) or list", "remove", "index"]); format!("{v}.{o}({})", self.expr('l', 1)) } None => "pass".into() },
                7 => match self.var('d') { Some(v) => format!("{v}[{}] = {}", self.expr('t', 1), self.expr(k, 1)), None => "pass".into() },
                8 if looped => self.one(&["continue", "break", "pass"]),
                8 if inner => format!("return {}", self.expr(k, 2)),
                8 => "'nothing'".into(),
                9 | 10 => {
                    let (e, v, many) = (self.expr('l', 2), self.name(k), 1 + self.next(3));
                    writeln!(self.out, "{pad}for {v} in {e}:").unwrap();
                    self.lines(many, indent + 1, inner, true);
                    continue;
                }
                11 | 12 => {
                    let (e, many) = (self.expr('b', 2), 1 + self.next(2));
                    writeln!(self.out, "{pad}if {e}:").unwrap();
                    self.lines(many, indent + 1, inner, looped);
                    if self.next(2) == 0 { writeln!(self.out, "{pad}else:").unwrap(); self.lines(1, indent + 1, inner, looped) }
                    continue;
                }
                _ => {
                    self.fns += 1;
                    let (f, before, many) = (format!("f{}", self.fns), self.vars.len(), 1 + self.next(4));
                    let deflt = self.expr('n', 1);
                    writeln!(self.out, "{pad}def {f}(n_a, n_b={deflt}, *l_c, **d_d):").unwrap();
                    self.vars.extend([("n_a".into(), 'n'), ("n_b".into(), 'n'), ("l_c".into(), 'l'), ("d_d".into(), 'd')]);
                    self.lines(many, indent + 1, true, false);
                    self.vars.truncate(before);
                    let a = self.one(&["1", "1, 2", "1, 2, 3, 4", "1, x=5", "n_b=2, n_a=1", "*[1, 2]", "1, **{'n_b': 3}", "", "1, n_a=2"]);
                    format!("print({f}({a}))")
                }
            };
            writeln!(self.out, "{pad}{line}").unwrap();
        }
    }
}
fn made(seed: u32) -> String {
    let mut m = Make { seed: seed.wrapping_mul(2654435761), vars: Vec::new(), fns: 0, out: String::new() };
    for _ in 0..4 { m.next(2); }
    let n = 3 + m.next(9);
    m.lines(n, 0, false, false);
    m.out
}
/// A program with a few letters lost, doubled or changed.
fn spoilt(text: &str, seed: u32) -> String {
    let mut m = Make { seed: seed.wrapping_mul(2654435761), vars: Vec::new(), fns: 0, out: String::new() };
    let mut t: Vec<char> = text.chars().collect();
    for _ in 0..1 + m.next(3) {
        let at = m.next(t.len() as u32) as usize;
        match m.next(4) {
            0 => { t.remove(at); }
            1 => { let c = t[at]; t.insert(at, c) }
            2 => { let to = m.next(t.len() as u32) as usize; t.swap(at, to) }
            _ => t.splice(at..at, m.one(&["(", ")", "]", ":", ",", " ", "\n", "'", "\"", "=", ".", "-", "*", "not ", " in ", " if ", "for ", "0", "x", "#", "\\", "{", "%"]).chars()).for_each(drop),
        }
        if t.is_empty() { t.push('x') }
    }
    t.into_iter().collect()
}

struct Program { name: String, text: String, most: usize }

/// The recipes of the repository: every .star, and what the tests, the sources and docs/ART.md hold between their marks.
fn recipes() -> Vec<Program> {
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let listed = |d: &str, end: &str| { let mut v: Vec<_> = std::fs::read_dir(here.join(d)).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == end)).collect(); v.sort(); v };
    let mut out = Vec::new();
    for p in listed("recipes", "star") { out.push(Program { name: format!("recipes/{}", p.file_name().unwrap().to_string_lossy()), text: std::fs::read_to_string(&p).unwrap(), most: 2_000_000 }) }
    for p in listed("tests", "rs").into_iter().chain(listed("src", "rs")).filter(|p| !p.ends_with("c_star.rs")) {
        let (t, name) = (std::fs::read_to_string(&p).unwrap(), p.file_name().unwrap().to_string_lossy().to_string());
        for (i, s) in t.split("r#\"").skip(1).enumerate() {
            let s = s.split("\"#").next().unwrap();
            if s.contains('(') { out.push(Program { name: format!("{name}#{i}"), text: s.to_string(), most: 200_000 }) }
        }
    }
    let art = std::fs::read_to_string(here.join("../../docs/ART.md")).unwrap();
    for (i, s) in art.split("```").skip(1).step_by(2).enumerate() { out.push(Program { name: format!("ART.md#{i}"), text: s.split_once('\n').map_or("", |s| s.1).to_string(), most: 200_000 }) }
    out
}
fn small() -> Vec<Program> { include_str!("c_star/programs.txt").trim_end_matches('\n').split("\n=====\n").enumerate().map(|(i, t)| Program { name: format!("small#{i}"), text: format!("{t}\n"), most: 100_000 }).collect() }
fn random(n: u32) -> Vec<Program> {
    let written = small();
    (0..n).map(|i| Program { name: format!("made#{i}"), text: made(i), most: 20_000 })
        .chain((0..n).map(|i| { let base = &written[(i as usize * 7) % written.len()].text; Program { name: format!("spoilt#{i}"), text: spoilt(base, i), most: 20_000 } })).collect()
}

/// Whether two answers differ only in the name that is asked after: of several equally near the Rust takes what comes first in a
/// hash table of its own.
fn tied(a: &str, b: &str) -> bool {
    let i = a.bytes().zip(b.bytes()).take_while(|(a, b)| a == b).count();
    a.as_bytes()[..i].rsplit(|c| *c == b'\n').next().is_some_and(|l| String::from_utf8_lossy(l).contains("did you mean `") && !String::from_utf8_lossy(l).contains("; did you mean `"))
}

/// Or in what each counts by itself: the Rust counts a statement again after each call in it, so that its limit of steps comes sooner;
/// and it lets an empty text be walked over where it works that text out beforehand, which the C does only where there is no call in it.
fn counted(rust: &str, c: &str) -> bool {
    let (r, c) = (rust.lines().last().unwrap_or(""), c.lines().last().unwrap_or(""));
    r.contains("statements without finishing") || (c.ends_with("Operation `(iter)` not supported on type `string`") && !r.contains("(iter)"))
}

/// Or only in the place that is told, on the same words: the Rust calls beforehand what it can, such as `range(5)` or `repr('a')`, and what
/// stands beside it is then told at a wider or a narrower place. Three in ten thousand of the programs made at random; more is a mistake.
fn placed(rust: &str, c: &str) -> bool {
    let cut = |t: &str| t.trim_end().rsplit_once("wrong ").and_then(|(before, w)| w.split_once(' ').map(|(_, words)| (before.to_string(), words.to_string())));
    cut(rust).is_some_and(|r| cut(c) == Some(r))
}

/// Runs each through both. `STAR_KEY` writes down the Rust's answers instead, for the C's own test.
fn compare(what: &'static str, all: Vec<Program>) {
    // A deep program needs a deep stack in the Rust: the C counts for itself.
    std::thread::Builder::new().stack_size(256 << 20).spawn(move || {
        let names = names();
        let globals = with_stand_ins(&names);
        if let Ok(key) = std::env::var("STAR_KEY") {
            let list = names.join("\n");
            let mut out = format!("NAMES {}\n{list}", list.len());
            for p in &all { let Some(a) = in_rust(&globals, &p.text, p.most) else { continue }; write!(out, "{} {} {} {}\n{}{a}", p.name, p.text.len(), a.len(), p.most, p.text).unwrap() }
            return std::fs::write(format!("{key}.{what}"), out).unwrap();
        }
        let (mut bad, mut ran, mut ties, mut other, mut elsewhere) = (0, 0, 0, 0, 0);
        for p in &all {
            let c = in_c(&names, &p.text, p.most);
            let Some(r) = in_rust(&globals, &p.text, p.most) else { println!("{}: starlark-rust panics; the C says {}", p.name, c.lines().last().unwrap_or("")); continue };
            if r.ends_with("ok\n") { ran += 1 }
            if r == c { continue }
            if tied(&r, &c) { ties += 1; continue }
            if counted(&r, &c) { other += 1; continue }
            if placed(&r, &c) && (elsewhere + 1) * 1200 <= all.len() { elsewhere += 1; continue }
            bad += 1;
            let d = r.lines().zip(c.lines()).find(|(a, b)| a != b).unwrap_or(("(more)", "(more)"));
            if bad <= 10 { println!("--- {}\n{}\n  rust: {}\n  c:    {}", p.name, p.text.chars().take(400).collect::<String>(), d.0, d.1) }
        }
        println!("{what}: {} the same ({ran} of all ran to their end), {ties} but for which of the names equally near is asked after, {other} for a limit or an empty text, {elsewhere} for the place, {bad} not", all.len() - bad - ties - other - elsewhere);
        assert_eq!(bad, 0, "{bad} of {} programs differ", all.len());
    }).unwrap().join().unwrap();
}

#[test]
fn the_repositorys_recipes_call_the_same_things() { compare("recipes", recipes()) }
#[test]
fn small_programs_come_to_the_same() { compare("small", small()) }
#[test]
fn programs_made_at_random_come_to_the_same() { compare("random", random(std::env::var("STAR_MANY").ok().and_then(|n| n.parse().ok()).unwrap_or(2000))) }

/// Both read, or refuse, each recipe before anything of it runs.
#[test]
fn a_recipe_is_read_before_it_runs() {
    let mut mem = Mem([0; 128]);
    let text = "x = 1\ndef f(a):\n    return a +\n";
    unsafe {
        mem_open(&mut mem);
        let s = star_open(&mut mem, std::ptr::null());
        assert!(!star_reads(s, text.as_ptr().cast(), text.len()));
        let w = &*star_wrong(s);
        assert_eq!((w.wrong, w.line, w.col), (true, 3, 15));
        let fine = "x = [i for i in range(3)]";
        assert!(star_reads(s, fine.as_ptr().cast(), fine.len()));
        mem_close(&mut mem);
    }
}
