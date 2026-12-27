//! What a recipe says, read by the C (c/recipe, c/call on c/star) and by the Rust: the finished description must be the same, word for
//! word as `{:?}` prints it and byte for byte as JSON, and what is wrong must be told at the same place in the same words.
//!
//! A call whose C is still to come ends a recipe there with "not in C yet"; such recipes are counted, and named with RECIPE_WANTS=1.
//! `RECIPE_NAMES=<file>` writes c/call/names.h, the names a recipe can call.

use relay_art as art;
use starlark::docs::{DocItem, DocType};
use starlark::environment::Module;
use starlark::eval::Evaluator;
use starlark::syntax::AstModule;
use std::collections::BTreeMap;
use std::ffi::{c_char, c_void};

type Said = (art::Recipe, Vec<art::tex::stuff::Stuff>);
const FILE: &str = "recipe.star";

/// `eval` up to where its text has run: what comes after settles the recipe, and is held apart.
fn in_rust(source: &str) -> Result<Said, art::RecipeError> {
    let ast = AstModule::parse(FILE, source.to_owned(), &art::dialect()).map_err(|e| { let mut e = art::error(FILE, e); e.fix = art::words::python(source, &e.at).or(e.fix); e })?;
    let store = art::starlib::Store { file: FILE.to_string(), ..Default::default() };
    let globals = art::globals();
    art::unread::forget();
    let result = Module::with_temp_heap(|module| {
        let mut ev = Evaluator::new(&module);
        let _ = ev.set_max_callstack_size(200);
        ev.before_stmt_for_dap(starlark::eval::BeforeStmtFunc::from_dyn(Box::new(art::Limit::new())));
        ev.extra = Some(&store);
        ev.eval_module(ast, &globals).map(|_| ())
    });
    let stopped = result.as_ref().is_err_and(|e| e.without_diagnostic().to_string().starts_with(art::STOPPED));
    if result.is_ok() || stopped {
        if let Some(e) = art::unread::error(FILE, source, store.ran.borrow_mut().make_contiguous()) { return Err(e) }
    }
    result.map_err(|e| art::error(FILE, e))?;
    Ok((store.recipe.into_inner(), store.stuffs.into_inner()))
}

// ------------------------------------------------------------------ c/call (call.h)

#[repr(C)] #[derive(Clone, Copy)] struct Text { p: *const c_char, n: usize }
#[repr(C)] struct StarRules { steps: usize, seconds: f64, bytes: usize, calls: u32, deep: u32, nest: u32, stack: usize, file: *const c_char }
#[repr(C)] struct Span { file: Text, line: u32, col: u32 }
#[repr(C)] struct Wrong { at: Span, message: Text, fixed: bool, fix: Text }
#[repr(C)] struct Way { name: *const c_char, is: u32, how: u32, size: usize, n: usize, v: usize, parts: *const c_void, of: *const c_void }
#[repr(C, align(16))] struct Mem([u8; 128]);
extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn star_rules() -> StarRules;
    fn call_run(m: *mut Mem, rules: *const StarRules, text: *const c_char, n: usize, help: *const c_void, said: *mut c_void, wrong: *mut Wrong) -> bool;
    fn recipe_debug(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn call_json_text(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn recipe_way_RRecipe() -> *const Way;
    fn recipe_way_RStuffs() -> *const Way;
}
fn text<'a>(t: Text) -> &'a str { if t.n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(t.p.cast(), t.n) }).expect("good UTF-8 from C") } }

/// What each says of a recipe: {:?}, JSON, {:?} of its stuffs and their JSON; or what is wrong.
type Told = Result<[String; 4], (u32, u32, String, String, Option<String>)>;
fn rust(source: &str) -> Told {
    match in_rust(source) {
        Ok((r, s)) => Ok([format!("{r:?}"), serde_json::to_string(&r).unwrap(), format!("{s:?}"), serde_json::to_string(&s).unwrap()]),
        Err(e) => Err((e.at.line, e.at.col, e.at.file, e.message, e.fix)),
    }
}
fn c(source: &str) -> Told {
    let mut mem = Mem([0; 128]);
    unsafe {
        mem_open(&mut mem);
        let rules = StarRules { file: c"recipe.star".as_ptr(), ..star_rules() };
        let (all, stuffs) = (recipe_way_RRecipe(), recipe_way_RStuffs());
        let mut said = vec![0u128; 8 + ((*all).size + (*stuffs).size) / 16];
        let at: *mut u8 = said.as_mut_ptr().cast();
        let mut wrong: Wrong = std::mem::zeroed();
        let ok = call_run(&mut mem, &rules, source.as_ptr().cast(), source.len(), std::ptr::null(), at.cast(), &mut wrong);
        let out = if ok {
            let (r, s) = (at.add(24).cast(), at.add(24 + (*all).size).cast());
            Ok([recipe_debug(&mut mem, all, r), call_json_text(&mut mem, all, r), recipe_debug(&mut mem, stuffs, s), call_json_text(&mut mem, stuffs, s)].map(|t| text(t).to_string()))
        } else {
            Err((wrong.at.line, wrong.at.col, text(wrong.at.file).to_string(), text(wrong.message).to_string(), wrong.fixed.then(|| text(wrong.fix).to_string())))
        };
        mem_close(&mut mem);
        out
    }
}

/// None: the same. Else where they part, or what the C has not yet.
fn apart(source: &str) -> Option<String> {
    let c = c(source);
    if let Err(e) = &c { if let Some(i) = e.3.find("not in C yet: ") { return Some(e.3[i..].to_string()) } }
    let rust = rust(source);
    if c == rust { return None }
    Some(match (&rust, &c) {
        (Ok(a), Ok(b)) => { let k = (0..4).find(|k| a[*k] != b[*k]).unwrap(); part(["said", "said, as JSON", "stuffs", "stuffs, as JSON"][k], &a[k], &b[k]) }
        (Err(a), Err(b)) => {
            // Of several names equally near the Rust takes what comes first in a hash table of its own.
            let cut = |m: &str| m.split("did you mean").next().unwrap().to_string();
            if a.3 != b.3 && a.3.contains("did you mean") && cut(&a.3) == cut(&b.3) && (a.0, a.1) == (b.0, b.1) && a.3.len().abs_diff(b.3.len()) < 12 { return None }
            format!("both wrong\n  Rust {a:?}\n  C    {b:?}")
        }
        (Ok(_), Err(b)) => format!("only the C is wrong: {b:?}"),
        (Err(a), Ok(_)) => format!("only the Rust is wrong: {a:?}"),
    })
}
fn part(what: &str, a: &str, b: &str) -> String {
    let at = a.bytes().zip(b.bytes()).take_while(|x| x.0 == x.1).count();
    let show = |s: &str| { let (mut f, mut t) = (at.saturating_sub(120).min(s.len()), (at + 100).min(s.len())); while !s.is_char_boundary(f) { f -= 1 } while !s.is_char_boundary(t) { t -= 1 } s[f..t].to_string() };
    format!("{what}, at {at}\n  Rust ..{}\n  C    ..{}", show(a), show(b))
}

// ------------------------------------------------------------------ all of a set of recipes

fn deep<T: Send + 'static>(f: impl FnOnce() -> T + Send + 'static) -> T { std::thread::Builder::new().stack_size(256 << 20).spawn(f).unwrap().join().unwrap() }
fn hold(all: Vec<(String, String)>, what: &str) {
    let many = all.len();
    let (all, next) = (std::sync::Arc::new(all), std::sync::Arc::new(std::sync::atomic::AtomicUsize::new(0)));
    let (mut later, mut bad) = (BTreeMap::<String, usize>::new(), Vec::new());
    let hands: Vec<_> = (0..2).map(|_| { let (all, next) = (all.clone(), next.clone()); std::thread::Builder::new().stack_size(256 << 20).spawn(move || {
        let (mut later, mut bad) = (Vec::new(), Vec::new());
        loop {
            let Some((name, source)) = all.get(next.fetch_add(1, std::sync::atomic::Ordering::Relaxed)) else { return (later, bad) };
            if std::env::var("RECIPE_SAY").is_ok() { eprintln!("{name}") }
            match apart(source) { None => {} Some(w) if w.starts_with("not in C yet: ") => later.push(w[14..].to_string()), Some(w) => bad.push(format!("{name}: {w}")) }
        }
    }).unwrap() }).collect();
    for h in hands { let (l, b) = h.join().unwrap(); for l in l { *later.entry(l).or_default() += 1 } bad.extend(b) }
    let left: usize = later.values().sum();
    println!("{what}: {many}, the same {}, not in C yet {left}, apart {}", many - left - bad.len(), bad.len());
    if std::env::var("RECIPE_WANTS").is_ok() { let mut l: Vec<_> = later.into_iter().collect(); l.sort_by_key(|x| std::cmp::Reverse(x.1)); println!("  wanted: {}", l.iter().map(|x| format!("{} {}", x.0, x.1)).collect::<Vec<_>>().join(", ")) }
    bad.sort();
    assert!(bad.is_empty(), "{} apart, such as\n{}", bad.len(), bad.iter().take(std::env::var("RECIPE_SHOW").ok().and_then(|n| n.parse().ok()).unwrap_or(12)).cloned().collect::<Vec<_>>().join("\n"));
}

fn recipes() -> Vec<(String, String)> {
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let listed = |d: &str, end: &str| { let mut v: Vec<_> = std::fs::read_dir(here.join(d)).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == end)).collect(); v.sort(); v };
    let mut out = Vec::new();
    for p in listed("recipes", "star") { out.push((format!("recipes/{}", p.file_name().unwrap().to_string_lossy()), std::fs::read_to_string(&p).unwrap())) }
    for p in listed("tests", "rs").into_iter().chain(listed("src", "rs")).filter(|p| !p.file_name().unwrap().to_string_lossy().starts_with("c_")) {
        let (t, name) = (std::fs::read_to_string(&p).unwrap(), p.file_name().unwrap().to_string_lossy().to_string());
        for (i, s) in t.split("r#\"").skip(1).enumerate() { let s = s.split("\"#").next().unwrap(); if s.contains('(') { out.push((format!("{name}#{i}"), s.to_string())) } }
    }
    let art = std::fs::read_to_string(here.join("../../docs/ART.md")).unwrap();
    for (i, s) in art.split("```").skip(1).step_by(2).enumerate() { out.push((format!("ART.md#{i}"), s.split_once('\n').map_or("", |s| s.1).to_string())) }
    out
}

#[test]
fn recipes_say_the_same() { hold(recipes(), "recipes") }

#[test]
fn written_ones_say_the_same() {
    let all = include_str!("c_recipe/written.txt").trim_end_matches('\n').split("\n=====\n").enumerate().map(|(i, t)| (format!("written#{i}"), format!("{t}\n"))).collect();
    hold(all, "written");
}

// ------------------------------------------------------------------ the names there are

fn names() -> String {
    let all = &art::words::words();
    let list = |n: &[String]| n.iter().map(|x| format!("\"{x}\"")).collect::<Vec<_>>().join(", ");
    let mut out = "// The names a recipe can call, as the Rust's own list has them. Written by tests/c_recipe.rs (RECIPE_NAMES=): not to be changed by hand.\n".to_string();
    let (mut spaces, mut kinds) = (String::new(), String::new());
    for (k, n) in &all.spaces { out += &format!("static const char *const IN_{k}[] = {{{}}};\n", list(n)); spaces += &format!("{{\"{k}\", IN_{k}, {}}}, ", n.len()) }
    for (k, n) in &all.kinds { out += &format!("static const char *const ON_{k}[] = {{{}}};\n", list(n)); kinds += &format!("{{\"{k}\", ON_{k}, {}}}, ", n.len()) }
    let own = starlark::environment::GlobalsBuilder::extended_by(&[starlark::environment::LibraryExtension::StructType, starlark::environment::LibraryExtension::Json, starlark::environment::LibraryExtension::Map,
        starlark::environment::LibraryExtension::Filter, starlark::environment::LibraryExtension::Partial]).build().documentation();
    let alone: Vec<String> = art::globals().documentation().members.into_iter().filter(|(n, d)| !matches!(d, DocItem::Module(_)) && n != "pi" && (!own.members.contains_key(n) || n == "print")).map(|x| x.0).collect();
    out += &format!("static const char *const BY_ITSELF[] = {{{}}};\n", list(&alone));
    // Kinds that no mistake lists, for what the C has not of them yet.
    out + &format!("const CallNames call_SPACES[] = {{{spaces}}};\nconst CallNames call_KINDS[] = {{{kinds}}};\nconst CallNames call_ALONE = {{\"\", BY_ITSELF, {}}};\nconst size_t call_N_SPACES = {}, call_N_KINDS = {};\n", alone.len(), all.spaces.len(), all.kinds.len())
}
#[test]
fn the_names_are_the_rusts() {
    let names = deep(names);
    if let Ok(p) = std::env::var("RECIPE_NAMES") { std::fs::write(p, &names).unwrap(); return }
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    assert!(std::fs::read_to_string(here.join("c/call/names.h")).unwrap() == names, "RECIPE_NAMES=c/call/names.h writes them anew");
    let _ = DocType::from_starlark_value::<art::star_solid::SolidValue>;
}
