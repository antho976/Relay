//! What a recipe asks of hair (`c/call/hair.c`) beside src/star_groom.rs: calls with good, odd and wrong options in both, and what they wrote down
//! or said was wrong. Bound as tests/c_flesh.rs does it.
use relay_art as art;
use art::recipe::FigureRecipe;
use art::starlib::bind;
use art::star_groom;
use starlark::environment::{GlobalsBuilder, Module};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::syntax::AstModule;
use starlark::values::{tuple::UnpackTuple, Value};
use starlark_map::small_map::SmallMap;
use std::cell::RefCell;
use std::ffi::{c_char, c_void, CStr};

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
#[repr(C, align(16))] struct Mem([u8; 128]);
type S = *mut c_void;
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
    fn recipe_way_RGroomRecipes() -> *const Way;
    fn recipe_way_RD3Opt() -> *const Way;
    fn call_hair_named(b: *mut Bound);
    fn call_hair_said(b: *mut Bound) -> [u64; 4];
    fn call_hair(b: *mut Bound, at: Span) -> List<u8>;
    fn call_groom(out: *mut u8, b: *mut Bound, at: Span, known: *const c_char, furred: bool);
    fn call_coat(s: S, f: *mut u8, g: *const c_void);
    fn call_coat_usual(s: S, f: *mut u8);
    static call_GROOM: [*const c_char; 39];
    static call_HAIR: [*const c_char; 40];
}
const NONE: Val = Val { kind: 2, x: 0 };
fn string(t: Text) -> String { if t.n == 0 { String::new() } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(t.p, t.n) }).unwrap().into() } }
fn word(p: *const c_char) -> String { unsafe { CStr::from_ptr(p) }.to_str().unwrap().into() }
fn told(m: *mut Mem, way: *const Way, of: *const c_void) -> String { string(unsafe { recipe_debug(m, way, of) }) }

struct Run { m: *mut Mem, f: *mut u8, grooms: usize, furred: bool, said: Vec<String> }
thread_local!(static RUN: RefCell<Option<Run>> = const { RefCell::new(None) });
extern "C" fn called(s: S, _: Val, a: *const Val, of: *const Native) -> Val {
    let hair = word(unsafe { (*of).name }) == "hair";
    let mut b: Bound = unsafe { std::mem::zeroed() };
    unsafe {
        let mut good = if hair { star_bind(s, &mut b, (*of).name, call_HAIR.as_ptr(), 40, 1, *a, *a.add(1)) } else { star_bind(s, &mut b, (*of).name, call_GROOM.as_ptr(), 39, 0, *a, *a.add(1)) };
        if good {
            RUN.with_borrow_mut(|run| {
                let run = run.as_mut().unwrap();
                let at = Span { file: Text { p: b"recipe.star".as_ptr(), n: 11 }, line: 0, col: 0 };
                if hair {
                    call_hair_named(&mut b);
                    let c = call_hair_said(&mut b);
                    if star_failed(s) { return }
                    let l = call_hair(&mut b, at);
                    if star_failed(s) { return }
                    run.said.push(told(run.m, recipe_way_RD3Opt(), c.as_ptr().cast()));
                    run.said.push(told(run.m, recipe_way_RGroomRecipes(), (&raw const l).cast()));
                } else {
                    let mut g = [0u64; 128];
                    call_groom(g.as_mut_ptr().cast(), &mut b, at, std::ptr::null(), run.furred);
                    if star_failed(s) { return }
                    let l = List { p: g.as_mut_ptr().cast::<u8>(), n: 1, cap: 1 };
                    run.said.push(told(run.m, recipe_way_RGroomRecipes(), (&raw const l).cast()));
                    if run.furred { call_coat(s, run.f, g.as_ptr().cast()) }
                }
            });
            good = !star_failed(s);
        }
        star_unbind(&mut b);
        if good { NONE } else { Val { kind: 1, x: 0 } }
    }
}

fn in_c(text: &str, f: &FigureRecipe) -> Result<Vec<String>, String> {
    let mut mem = Mem([0; 128]);
    let m: *mut Mem = &mut mem;
    let way = unsafe { &*recipe_way_RFigureRecipe() };
    let mut fig = vec![0u64; way.size.div_ceil(8) + 1];
    let fig = fig.as_mut_ptr().cast::<u8>();
    let parts = unsafe { std::slice::from_raw_parts(way.parts, way.n) };
    let part = |n: &str| parts.iter().find(|p| word(p.name) == n).unwrap_or_else(|| panic!("no {n}"));
    unsafe {
        mem_open(m);
        for (n, t) in [("beast", format!("{:?}", f.beast)), ("grooms", format!("{:?}", f.grooms))] {
            let t = Box::leak(t.into_boxed_str());
            let p = part(n);
            assert!(recipe_read(m, (p.of)(), Text { p: t.as_ptr(), n: t.len() }, fig.add(p.at).cast()), "the C cannot read {t}")
        }
        let mut rules = star_rules();
        rules.file = c"recipe.star".as_ptr();
        let s = star_open(m, &rules);
        let mut store = vec![0u64; 4096];
        store[0] = m as u64;
        store[1] = b"recipe.star".as_ptr() as u64;
        store[2] = 11;
        star_keep(s, store.as_mut_ptr().cast());
        let params = [Param { name: c"args".as_ptr(), how: 1024 }, Param { name: c"kwargs".as_ptr(), how: 2048 }];
        let natives: Vec<Native> = [c"hair", c"groom"].iter().map(|n| Native { name: n.as_ptr(), run: called, params: params.as_ptr(), n: 2, more: std::ptr::null(), of_type: std::ptr::null() }).collect();
        for (n, x) in [c"hair", c"groom"].iter().zip(&natives) { star_give(s, n.as_ptr(), star_native(s, x)) }
        RUN.set(Some(Run { m, f: fig, grooms: 0, furred: f.beast.is_some(), said: Vec::new() }));
        let good = star_run(s, text.as_ptr(), text.len());
        let mut said = RUN.take().unwrap().said;
        let (mut call, mut option, mut at) = (std::ptr::null(), std::ptr::null(), 0);
        let why = string((*star_wrong(s)).why);
        let out = if (good || why.starts_with(art::STOPPED)) && star_unread(s, &mut call, &mut option, &mut at) { Err(format!("{}() `{}` does nothing here", word(call), word(option))) }
            else if !good { Err(why.lines().next().unwrap_or_default().trim().to_string()) }
            else {
                call_coat_usual(s, fig);
                for n in ["beast", "grooms"] { let p = part(n); said.push(told(m, (p.of)(), fig.add(p.at).cast())) }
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


thread_local!(static ON: RefCell<(FigureRecipe, Vec<String>)> = RefCell::new((FigureRecipe::default(), Vec::new())));
#[starlark_module]
fn own(b: &mut GlobalsBuilder) {
    fn hair<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<bool> {
        let mut b = bind("hair", star_groom::OF_HAIR, 1, &args.items, &kwargs)?;
        star_groom::named(&mut b);
        let c = star_groom::said(&b, eval.heap())?;
        let l = star_groom::hair(&b, eval.heap(), Default::default())?;
        ON.with_borrow_mut(|s| s.1.extend([format!("{c:?}"), format!("{l:?}")]));
        Ok(true)
    }
    fn groom<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<bool> {
        let b = bind("groom", star_groom::N, 0, &args.items, &kwargs)?;
        let furred = ON.with_borrow(|s| s.0.beast.is_some());
        let g = star_groom::groom(&b, eval.heap(), Default::default(), None, furred)?;
        ON.with_borrow_mut(|s| { s.1.push(format!("{:?}", [&g])); if furred { star_groom::coat(&mut s.0, g) } });
        Ok(true)
    }
}
fn in_rust(text: &str, f: &FigureRecipe) -> Result<Vec<String>, String> {
    ON.set((f.clone(), Vec::new()));
    let ast = AstModule::parse("recipe.star", text.to_owned(), &art::dialect()).unwrap_or_else(|e| panic!("{text}: {e}"));
    let store = art::starlib::Store { file: "recipe.star".to_string(), ..Default::default() };
    let globals = GlobalsBuilder::standard().with(own).build();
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
    let (mut f, mut said) = ON.take();
    star_groom::usual(&mut f);
    said.extend([format!("{:?}", f.beast), format!("{:?}", f.grooms)]);
    Ok(said.iter().map(|t| bare(t)).collect())
}

struct Rng(u64);
impl Rng {
    fn next(&mut self) -> u64 { self.0 = self.0.wrapping_add(0x9e37_79b9_7f4a_7c15); let mut z = self.0; z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9); z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb); z ^ (z >> 31) }
    fn below(&mut self, n: usize) -> usize { (self.next() % n as u64) as usize }
    fn pick<'a>(&mut self, v: &[&'a str]) -> &'a str { v[self.below(v.len())] }
}
fn value(d: &mut Rng, n: &str) -> String {
    if d.below(70) == 0 { return d.pick(&["None", "3", "'word'", "[1, 2]", "['a', 2]", "True", "False", "-1", "1e9", "[]", "''", "\"a 'q' \\n\"", "0.5"]).into() }
    let kinds: Vec<&str> = art::groom::style::HAIR.iter().chain(&art::groom::style::OTHER).copied().collect();
    let words: Vec<String> = art::groom::words::WORDS.iter().map(|w| format!("'{}'", w.0)).chain(["'#8a5a30'", "'brown'", "' Dark  Brown '", "'salt and pepper'", "(.2, .3, .4)", "[0, 1, .5]", "'nocolour'", "(1, 2, 3)", "3", "'#zz'", "' #8a5a30'", "(.1, .2)", "'white'", "'Hair'", "'HAIR'", "'Wig'", "'Øre'", "'wig'"].map(String::from)).collect();
    match n {
        "kind" | "style" => if d.below(12) == 0 { d.pick(&["'bald'", "'lng'", "'zzz'", "''", "'Long'", "'brow'"]).into() } else { format!("'{}'", d.pick(&kinds)) },
        "color" | "tip" | "root" => words[d.below(words.len())].clone(),
        "streaks" | "glow" => match d.below(6) { 0 => words[d.below(words.len())].clone(), 1 => d.pick(&["('red', 2)", "('red', 51)", "('red',)", "('red', 'a')", "('zzz', .5)", "('red', -.1, 3)"]).into(), _ => format!("({}, {})", words[d.below(words.len())], d.pick(&["0", ".2", "1", ".123"])) },
        "length" | "high" | "knot" => d.pick(&[".05", ".1", ".3333", "0", "1", "-.03", "3", "21"]).into(),
        "long" => d.pick(&["1", ".2", ".77", "3", "3.1", "0"]).into(),
        "cut" => d.pick(&["'ear'", "'jaw'", "'chin'", "'neck'", "'shoulder'", "'chest'", "'nek'", "'zzz'", "False", "True", ".1", ".25", "6"]).into(),
        "fringe" => d.pick(&["True", "False", ".5", "1", "2", "0"]).into(),
        "where" => d.pick(&["'top'", "'nape'", "['left', 'back']", "'tp'", "'zzz'", "['top', 3]", "[]"]).into(),
        "on" | "mat" => d.pick(&["'Collar'", "'Hair'", "'M\"x'"]).into(),
        "lines" => d.pick(&["[[(0, -.1, 1.7), (.05, -.12, 1.5)]]", "[[(0, -.1, 1.7), (.05, -.12, 1.5), (0, 0, 0)], [[0, 0, 1], [0, 1, 1]]]", "[[(0, 0, 0)]]", "[]", "[(0, 0, 0)]", "[[(0, 0), (1, 1)]]"]).into(),
        "way" | "wind" => d.pick(&["(3, 0, 0)", "(1.5, -2.25, .1)", "(60, 1, 0)", "(100, 0.5, 1e-9)", "(1, 2)", "0"]).into(),
        "float" => d.pick(&["True", "False"]).into(),
        "swing" => d.pick(&["True", "False", ".5", "0", "2", "2.1"]).into(),
        "bones" | "seed" => d.pick(&["1", "2", "7", "0", "63", "65", "2.5", "4096"]).into(),
        "tris" => d.pick(&["400", "49", "50", "200000", "200001", "1234.7"]).into(),
        "thick" => d.pick(&["1", ".5", ".02", "4", "1.7", "4.1", ".01", ".333"]).into(),
        "part" => d.pick(&["0", "-1", "1", ".3", "1.5"]).into(),
        "shine" => d.pick(&["0", "1", "3", ".7", "3.2"]).into(),
        "solid" => "False".into(),
        _ => d.pick(&["0", "1", ".3", ".55", "0.123456789", "1.0", "1.01", "-.1", ".2", ".9"]).into(),
    }
}
/// What was read of a call, on a person, a wolf, a horse and a dragon; how many were good and how many wrong.
pub fn same(many: usize) -> [usize; 2] {
    let (mut d, mut n) = (Rng(5), [0; 2]);
    let beasts = ["", "wolf", "horse", "dragon", "horse"].map(|k| if k.is_empty() { FigureRecipe::default() } else { FigureRecipe { beast: art::rig::beast::build::BeastRecipe::of(k).map(Into::into), ..Default::default() } });
    for i in 0..many {
        let mut f = beasts[i % 5].clone();
        // Some that are there already.
        if i % 3 == 0 { star_groom::usual(&mut f) }
        let hair = f.beast.is_none() && i % 2 == 0;
        let (call, names) = if hair { ("hair", star_groom::OF_HAIR) } else { ("groom", star_groom::N) };
        let much = 1 + d.below(6);
        let by_place = d.below(3);
        let mut out: Vec<String> = Vec::new();
        for (i, n) in names.iter().enumerate() {
            if !(if i == 0 { d.below(25) > 0 } else { d.below(names.len()) < much }) || *n == "solid" { continue }
            let v = if i == 0 && f.beast.is_some() && d.below(3) > 0 { d.pick(&["'fur'", "'mane'"]).into() } else { value(&mut d, n) };
            out.push(if out.len() == i && i <= by_place { v } else { format!("{n}={v}") });
        }
        if d.below(80) == 0 { out.push("colour='red'".into()) }
        let mut text = format!("{call}({})\n", out.join(", "));
        if i % 7 == 0 { text += &text.clone() }
        let (a, c) = (in_rust(&text, &f), in_c(&text, &f));
        if std::env::var("SAY").is_ok() { if let Err(e) = &a { println!("    {}", e.chars().take(110).collect::<String>()) } }
        n[a.is_err() as usize] += 1;
        assert_eq!(a, c, "on {:?}: {text}", f.beast.map(|b| b.kind));
    }
    n
}
