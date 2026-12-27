//! Recipes to forge by: the repository's own, those its sources and docs quote, and made-up calls with every word they take.

use relay_art as art;
use relay_art::forge::{blade, fit};
use starlark::environment::Module;
use starlark::eval::Evaluator;
use starlark::syntax::AstModule;

const FILE: &str = "recipe.star";

/// What a recipe says, before it is settled.
pub fn run(source: &str) -> Result<art::Recipe, String> {
    let ast = AstModule::parse(FILE, source.to_owned(), &art::dialect()).map_err(|e| e.to_string())?;
    let store = art::starlib::Store { file: FILE.to_string(), ..Default::default() };
    let globals = art::globals();
    art::unread::forget();
    Module::with_temp_heap(|module| {
        let mut ev = Evaluator::new(&module);
        let _ = ev.set_max_callstack_size(200);
        ev.before_stmt_for_dap(starlark::eval::BeforeStmtFunc::from_dyn(Box::new(art::Limit::new())));
        ev.extra = Some(&store);
        ev.eval_module(ast, &globals).map(|_| ()).map_err(|e| e.to_string())
    })?;
    Ok(store.recipe.into_inner())
}

fn files(d: &str, end: &str) -> Vec<std::path::PathBuf> {
    fn walk(d: &std::path::Path, out: &mut Vec<std::path::PathBuf>) { for f in std::fs::read_dir(d).unwrap().flatten() { let p = f.path(); if p.is_dir() { walk(&p, out) } else { out.push(p) } } }
    let mut v = vec![]; walk(&std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join(d), &mut v);
    v.retain(|p| p.extension().is_some_and(|e| e == end) && !p.file_name().unwrap().to_string_lossy().starts_with("c_")); v.sort(); v
}
/// What is in plain quotes in a Rust source.
fn quotes(t: &str) -> Vec<String> {
    let (b, mut i, mut out) = (t.as_bytes(), 0, vec![]);
    while i < b.len() {
        match b[i] {
            b'/' if b[i..].starts_with(b"//") => while i < b.len() && b[i] != b'\n' { i += 1 },
            b'\'' if b.get(i + 2) == Some(&b'\'') => i += 3,
            b'\'' if b.get(i + 1) == Some(&b'\\') => i += 4,
            b'r' if b[i..].starts_with(b"r#\"") => i += 3 + t[i + 3..].find("\"#").unwrap_or(0) + 2,
            b'"' => {
                let mut s = Vec::new(); i += 1;
                while i < b.len() && b[i] != b'"' {
                    if b[i] == b'\\' && i + 1 < b.len() { i += 2; match b[i - 1] { b'n' => s.push(b'\n'), b't' => s.push(b'\t'), b'\n' => while i < b.len() && b[i].is_ascii_whitespace() { i += 1 }, c => s.push(c) } } else { s.push(b[i]); i += 1 }
                }
                i += 1; out.push(String::from_utf8_lossy(&s).replace("{{", "{").replace("}}", "}"));
            }
            _ => i += 1,
        }
    }
    out
}

/// Every whole call of forge in a text, by itself.
fn calls(t: &str) -> Vec<String> {
    t.match_indices("forge.").filter_map(|(i, _)| {
        let (mut deep, mut open) = (0, false);
        for (j, c) in t[i..].char_indices() { match c { '(' | '[' => { deep += 1; open = true } ')' | ']' => { deep -= 1; if deep == 0 { return Some(t[i..=i + j].to_string()) } } _ if !open && !(c.is_alphanumeric() || c == '.' || c == '_') => return None, _ => {} } }
        None
    }).collect()
}

pub fn recipes() -> Vec<(String, String)> {
    let mut out = vec![];
    let name = |p: &std::path::Path| p.file_name().unwrap().to_string_lossy().to_string();
    for p in files("recipes", "star") { out.push((name(&p), std::fs::read_to_string(&p).unwrap())) }
    for p in files("tests", "rs").into_iter().chain(files("src", "rs")) {
        let t = std::fs::read_to_string(&p).unwrap();
        for (i, s) in t.split("r#\"").skip(1).enumerate() { let s = s.split("\"#").next().unwrap(); if s.contains('(') { out.push((format!("{}#{i}", name(&p)), s.to_string())) } }
        for (i, s) in quotes(&t).into_iter().enumerate() {
            let s = s.replace("{kind}", "round");
            if !s.contains("forge.") { continue }
            out.push((format!("{}\"{i}", name(&p)), s.clone()));
            for l in calls(&s) { out.push((format!("{}\"{i}'", name(&p)), format!("a = Asset(\"SM_Q\")\ns = solid.box((1, 1, 1))\na.add({l})\n"))) }
        }
    }
    let art = std::fs::read_to_string(std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../docs/ART.md")).unwrap();
    for (i, s) in art.split("```").skip(1).step_by(2).enumerate() { out.push((format!("ART.md#{i}"), s.split_once('\n').map_or("", |s| s.1).to_string())) }
    let art = calls(&art).into_iter().map(|l| ("ART.md".to_string(), format!("a = Asset(\"SM_Q\")\na.add({l})\n"))); out.extend(art);
    out
}

/// What a call takes: something of these as the recipe writes it, a word of these, a number, a whole number, or a few numbers.
#[derive(Clone, Copy)]
pub enum Arg { Of(&'static [&'static str]), Word(&'static [&'static str]), Num(f64, f64), Int(u32, u32), Row(&'static [(f64, f64)]) }
use Arg::*;
const YES: Arg = Of(&["True", "False"]);
const HEADS: Arg = Word(fit::HEADS);
const FONT: Arg = Of(&["\"serif\"", "\"sans\""]);
const NAME: Arg = Of(&["\"\"", "\"   \"", "\"PRESSURE\"", "\"Å & o\"", "\"Volume 10%\"", "\"a very long name for it, 40 letters o\""]);
const SCALE: Arg = Of(&["(0, 100, 10)", "(0, 1, 0.1)", "(-5, 5, 1)", "(0.125, 7.3, 0.37)", "(500, 1600, 100)", "(0, 10, 0.25)", "(-1, 1, 0.3333)", "(0, 0.01, 0.002)"]);
type Call = (&'static str, &'static [&'static str], &'static [(&'static str, Arg)]);
/// Each call, what it is given first, and what else it takes, about its usual size.
pub const CALLS: &[Call] = &[
    ("sword", &["\"arming\"", "\"longsword\"", "\"greatsword\"", "\"falchion\"", "\"sabre\"", "\"rapier\"", "\"dagger\"", "\"seax\""], &[("long", Num(0.15, 1.3)), ("wide", Num(0.01, 0.12)), ("thick", Num(0.002, 0.012)), ("section", Word(blade::SECTIONS)), ("taper", Num(0.1, 1.6)), ("point", Num(0.01, 0.2)), ("fuller", Num(0., 0.95)), ("curve", Num(-0.3, 0.3)), ("ground", Num(0.0005, 0.03)), ("guard", Word(blade::GUARDS)), ("across", Num(0.02, 0.4)), ("lean", Num(-0.08, 0.08)), ("grip", Num(0.05, 0.4)), ("wrap", Word(blade::WRAPS)), ("pommel", Word(blade::POMMELS)), ("knob", Num(0.008, 0.08))]),
    ("scabbard", &["\"arming\"", "\"longsword\"", "\"greatsword\"", "\"falchion\"", "\"sabre\"", "\"rapier\"", "\"dagger\"", "\"seax\"", "forge.sword(\"sabre\", wrap=\"wire\", curve=0.2)", "forge.sword(\"arming\", taper=0.4, long=0.5)"], &[("hang", Of(&["\"hanger\"", "\"frog\"", "\"none\""])), ("tilt", Num(-80., 80.)), ("belt", Num(0.01, 0.2)), ("drop", Num(0., 0.5)), ("holds", YES)]),
    ("pouch", &[""], &[("wide", Num(0.03, 0.3)), ("tall", Num(0.03, 0.4)), ("deep", Num(0.008, 0.1)), ("shut", Of(&["\"buckle\"", "\"button\"", "\"none\""])), ("belt", Num(0.01, 0.2))]),
    ("flask", &[""], &[("r", Num(0.015, 0.1)), ("tall", Num(0.05, 0.3)), ("belt", Num(0.01, 0.2))]),
    ("quiver", &[""], &[("arrows", Int(0, 30)), ("long", Num(0.2, 1.2)), ("r", Num(0.02, 0.2)), ("tilt", Num(-80., 80.)), ("belt", Num(0.01, 0.2)), ("seed", Int(0, 4000000))]),
    ("boards", &["(1, 0.8)", "(0.4, 0.9)", "(2.2, 0.31)"], &[("thick", Num(0.003, 0.08)), ("many", Int(1, 7)), ("along", Of(&["\"x\"", "\"z\""])), ("gap", Num(0., 0.02)), ("battens", Int(0, 4)), ("worn", Num(0., 1.)), ("broken", Num(0., 1.)), ("head", HEADS), ("seed", Int(0, 4000000))]),
    ("chest", &[""], &[("size", Row(&[(0.2, 1.4), (0.15, 0.8), (0.1, 0.7)])), ("lid", Of(&["\"round\"", "\"flat\""])), ("rise", Num(0.05, 0.3)), ("bands", Int(0, 5)), ("lock", Of(&["\"padlock\"", "\"pin\"", "\"key\"", "\"none\""])), ("handles", YES), ("open", Num(0., 180.)), ("only", Of(&["\"all\"", "\"body\"", "\"lid\""])), ("boards", Int(1, 6)), ("thick", Num(0.004, 0.04)), ("worn", Num(0., 1.)), ("broken", Num(0., 1.)), ("head", HEADS), ("seed", Int(0, 4000000))]),
    ("chimney", &["\"onion\"", "\"tube\"", "\"globe\""], &[("r", Num(0.01, 0.2)), ("high", Num(0.05, 0.6)), ("thick", Num(0.0006, 0.004)), ("prongs", Int(0, 12)), ("cap", YES)]),
    ("burner", &[""], &[("r", Num(0.005, 0.2)), ("flame", Num(0., 0.2)), ("knob", Num(0.03, 0.3))]),
    ("cage", &[""], &[("r", Num(0.02, 0.4)), ("high", Num(0.05, 0.8)), ("bars", Int(2, 24)), ("rings", Int(0, 6)), ("foot", Num(0.01, 0.2)), ("top", Num(0.01, 0.2)), ("wire", Num(0.0004, 0.01))]),
    ("typebars", &[""], &[("r", Num(0.02, 0.3)), ("many", Int(8, 60))]),
    ("column", &["\"round\"", "\"vase\"", "\"twist\"", "\"fluted\""], &[("high", Num(0.02, 4.)), ("r", Num(0.005, 0.2))]),
    ("hinge", &["\"strap\"", "\"butt\"", "\"leaf\""], &[("long", Num(0.008, 0.8)), ("wide", Num(0.005, 0.2)), ("thick", Num(0.0004, 0.01)), ("open", Num(0., 180.)), ("knuckles", Int(3, 9)), ("head", HEADS)]),
    ("hasp", &[""], &[("long", Num(0.02, 0.4)), ("wide", Num(0.008, 0.2)), ("lock", Of(&["\"padlock\"", "\"pin\"", "\"none\""])), ("open", Num(0., 170.)), ("thick", Num(0.0004, 0.01)), ("head", HEADS)]),
    ("handle", &["\"drop\"", "\"ring\"", "\"bail\"", "\"bar\"", "\"leather\""], &[("wide", Num(0.015, 0.6)), ("bar", Num(0.0006, 0.03)), ("open", Num(0., 180.)), ("head", HEADS)]),
    ("keyhole", &[""], &[("wide", Num(0.008, 0.4)), ("tall", Num(0.01, 0.6)), ("thick", Num(0.0003, 0.01)), ("head", HEADS)]),
    ("dial", &[""], &[("r", Num(0.005, 0.4)), ("name", NAME), ("scale", SCALE), ("minor", Int(1, 12)), ("sweep", Num(40., 340.)), ("deep", Num(0.002, 0.1)), ("font", FONT)]),
    ("clock", &[""], &[("r", Num(0.008, 0.5)), ("time", Row(&[(0., 24.), (0., 59.)])), ("numbers", Of(&["\"roman\"", "\"plain\""])), ("name", NAME), ("deep", Num(0.002, 0.1)), ("font", FONT)]),
    ("knob", &["\"fluted\"", "\"knurled\"", "\"pointer\"", "\"wing\""], &[("r", Num(0.002, 0.1)), ("name", NAME), ("scale", SCALE), ("minor", Int(1, 12)), ("sweep", Num(40., 340.)), ("high", Num(0.002, 0.1)), ("font", FONT)]),
    ("switch", &["", "\"MAINS\""], &[("up", YES), ("r", Num(0.001, 0.05)), ("font", FONT)]),
    ("nameplate", &["\"SIGNAL CORPS\\nR-1043\"", "\"x\"", "\"One\\n\\nthree lines, the last long\""], &[("wide", Num(0.02, 0.4)), ("tall", Num(0.01, 0.2)), ("head", HEADS), ("font", FONT)]),
    ("strap", &["[(0, 0, 0), (0.3, 0, 0.1), (0.5, 0.1, 0)]", "[(0, 0, 0), (0, 0, 0.4)]", "[(0.2, 0, 0), (0, 0.2, 0), (-0.2, 0, 0), (0, -0.2, 0.05), (0.19, -0.02, 0.05)]"], &[("wide", Num(0.004, 0.08)), ("thick", Num(0.0004, 0.01)), ("ends", Of(&["\"loops\"", "\"rivets\"", "\"plain\""])), ("ring", Num(0.0005, 0.02)), ("buckle", Num(0.12, 0.88)), ("out", Row(&[(-1., 1.), (-1., 1.), (-1., 1.)])), ("sewn", YES), ("sag", Num(0., 0.2)), ("of", Of(&["\"leather\"", "\"webbing\""]))]),
    ("blade", &["\"horn\"", "\"thorn\"", "\"leaf\"", "\"flame\"", "\"sickle\"", "\"feather\"", "\"crescent\"", "\"spike\""], &[("long", Num(0.01, 2.)), ("turn", Num(-360., 360.)), ("bend", Num(-720., 720.)), ("lift", Num(-120., 180.)), ("twist", Num(-720., 720.)), ("barbs", Int(0, 9)), ("at", Row(&[(-1., 1.), (-1., 1.), (-1., 1.)])), ("mirror", YES), ("fine", Num(0.3, 2.))]),
    ("blade", &["\"leaf\", outline=[(-0.02, 0), (0.02, 0), (0.05, 0.1), (0.03, 0.1), (0, 0.2), (-0.03, 0.08)]", "\"feather\", spine=[(0, 0, 0), (0.1, 0.1, 0.02), (0.1, 0.3, 0.1)]", "\"horn\", spine=[(0, 0, 0), (0, 0.2, 0)], outline=[(-0.05, -0.01), (0.04, 0), (0.05, 0.12), (0, 0.21), (-0.03, 0.08)]"], &[("twist", Num(-90., 90.)), ("barbs", Int(0, 5)), ("mirror", YES), ("fine", Num(0.3, 2.))]),
    ("ornament", &["\"crest\"", "\"wings\"", "\"wing\"", "\"horns\"", "\"pauldron\"", "\"clasp\"", "\"thorns\"", "\"flames\"", "\"star\"", "\"crescent\""], &[("size", Num(0.01, 2.)), ("gem", Of(&["\"oval\"", "\"round\"", "\"drop\"", "\"kite\"", "\"none\""])), ("many", Int(1, 16)), ("lift", Num(-60., 90.)), ("high", Num(0.2, 4.)), ("fine", Num(0.3, 2.))]),
    ("wing", &[""], &[("long", Num(0.02, 4.)), ("many", Int(3, 40)), ("rows", Int(1, 4)), ("open", Num(0., 1.)), ("of", Of(&["\"feather\"", "\"sickle\""])), ("pair", YES), ("high", Num(0.2, 4.)), ("fine", Num(0.3, 2.))]),
    ("tassel", &[""], &[("size", Num(0.01, 2.)), ("fine", Num(0.3, 2.))]),
    ("medallion", &[""], &[("size", Num(0.01, 1.)), ("chains", Int(0, 9)), ("drop", Num(0.02, 0.08)), ("crescent", YES), ("gem", Of(&["\"oval\"", "\"round\"", "\"drop\"", "\"kite\"", "\"none\""])), ("fine", Num(0.3, 2.))]),
    ("carving", &["\"panel\"", "\"crest\"", "\"rosette\"", "\"drop\"", "\"frieze\"", "\"leaf\"", "\"corner\""], &[("size", Num(0.01, 3.)), ("high", Num(0.01, 0.1)), ("back", Num(0.0002, 0.01)), ("fine", Num(0.3, 1.5))]),
];

struct Lot(u64);
impl Lot {
    fn next(&mut self) -> u64 { self.0 = self.0.wrapping_add(0x9e37_79b9_7f4a_7c15); let mut z = self.0; z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9); z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb); z ^ (z >> 31) }
    fn f(&mut self) -> f64 { (self.next() >> 11) as f64 / (1u64 << 53) as f64 }
    fn word(&mut self, a: Arg) -> String {
        match a {
            Of(w) => w[self.next() as usize % w.len()].to_string(),
            Word(w) => format!("{:?}", w[self.next() as usize % w.len()]),
            // Small ones as often as large ones; and its ends now and then.
            Num(a, b) => { let k = self.f(); let v = match self.next() % 12 { 0 => a, 1 => b, _ => a + (b - a) * k * k }; format!("{v:?}") }
            Int(a, b) => (a + (self.next() % u64::from(b - a + 1)) as u32).to_string(),
            Row(r) => format!("({})", r.iter().map(|&(a, b)| self.word(Num(a, b))).collect::<Vec<_>>().join(", ")),
        }
    }
}

/// So many of each call as run: first each of its words with all else as it comes, then a few of its arguments at a time.
pub fn made_up(many: usize) -> Vec<(String, String)> {
    let mut out = vec![];
    for (c, (name, firsts, args)) in CALLS.iter().enumerate() {
        let of = |first: &str, l: Vec<String>| format!("a = Asset(\"SM_M\")\na.add(forge.{name}({}))\n", std::iter::once(first.to_string()).filter(|f| !f.is_empty()).chain(l).collect::<Vec<_>>().join(", "));
        for f in *firsts {
            out.push(of(f, vec![]));
            for (n, a) in *args { match a { Of(w) => for x in *w { out.push(of(f, vec![format!("{n}={x}")])) }, Word(w) => for x in *w { out.push(of(f, vec![format!("{n}={x:?}")])) }, _ => {} } }
        }
        let (mut r, mut ran) = (Lot(c as u64 * 977 + 5), 0);
        for _ in 0..many * 12 {
            if ran >= many { break }
            let f = firsts[r.next() as usize % firsts.len()];
            let share = [0.15, 0.35, 0.7][r.next() as usize % 3];
            let l = args.iter().filter_map(|(n, a)| (r.f() < share).then(|| format!("{n}={}", r.word(*a)))).collect();
            let s = of(f, l);
            if run(&s).is_ok() { ran += 1; out.push(s) }
        }
    }
    // The weapons say themselves what they may be told.
    for (c, t) in art::forge::arms::TABLES.iter().enumerate() {
        let of = |kind: &str, l: Vec<String>| format!("a = Asset(\"SM_M\")\na.add(forge.{}({}))\n", t.weapon, std::iter::once(format!("{kind:?}")).chain(l).collect::<Vec<_>>().join(", "));
        let mut r = Lot(c as u64 * 311 + 9);
        for s in t.sorts {
            for d in art::forge::arms::DRESS { out.push(of(s.name, vec![format!("dress={d:?}")])); }
            for (n, all) in t.words { for w in *all { out.push(of(s.name, vec![format!("{n}={w:?}"), format!("dress={:?}", art::forge::arms::DRESS[r.next() as usize % 3])])) } }
        }
        for _ in 0..many {
            let share = [0.15, 0.35, 0.7][r.next() as usize % 3];
            let mut l: Vec<String> = t.nums.iter().filter_map(|(n, lo, hi)| (r.f() < share).then(|| format!("{n}={}", r.word(Num(*lo, *hi))))).collect();
            l.extend(t.words.iter().filter_map(|(n, w)| (r.f() < share).then(|| format!("{n}={}", r.word(Word(w))))));
            l.push(format!("dress={:?}", art::forge::arms::DRESS[r.next() as usize % 3]));
            if r.next() % 3 == 0 { l.push(format!("detail={}", r.word(Num(0.1, 1.6)))) }
            out.push(of(t.sorts[r.next() as usize % t.sorts.len()].name, l));
        }
    }
    out.extend(guns(many));
    out.into_iter().map(|s| (s.lines().nth(1).unwrap().to_string(), s)).collect()
}

/// Every kind of gun with each word it can be given, some with several, whole and as a figure of one part a joint.
fn guns(many: usize) -> Vec<String> {
    use art::forge::{gun, gun_fit};
    let mut out = vec![];
    let word = |n: &str, w: &str| format!("{n}={w:?}");
    for (c, k) in gun::KINDS.iter().enumerate() {
        let whole = |l: &[String]| format!("a = Asset(\"SM_M\")\na.add(forge.gun({}))\n", std::iter::once(format!("{k:?}")).chain(l.iter().cloned()).collect::<Vec<_>>().join(", "));
        let moving = |l: &[String]| format!("f = Figure(\"SK_M\")\nf.gun({})\n", std::iter::once(format!("{k:?}")).chain(l.iter().cloned()).collect::<Vec<_>>().join(", "));
        let own = [("length", gun::LENGTHS), ("barrel", gun::barrels(k)), ("stock", gun::stocks(k)), ("grip", gun::GRIPS)];
        for d in gun::DETAILS { out.push(whole(&[word("detail", d)])); out.push(moving(&[word("detail", d)])) }
        for (n, all) in own { for w in all { out.push(whole(&[word(n, w)])) } }
        for w in gun_fit::takes(k) { out.push(whole(&[word("fit", w)])); out.push(moving(&[word("fit", w), word("detail", "low")])) }
        for w in gun::FINISHES { out.push(moving(&[word("finish", w), word("detail", "low")])) }
        let mut r = Lot(c as u64 * 613 + 21);
        for _ in 0..many / 4 {
            let mut l: Vec<String> = own.iter().map(|(n, all)| word(n, all[r.next() as usize % all.len()])).collect();
            let mut fit: Vec<&str> = gun_fit::takes(k).iter().copied().filter(|_| r.next() % 2 == 0).collect();
            for (p, q) in [("scope", "reddot"), ("foregrip", "bipod")] { if fit.contains(&p) { fit.retain(|f| *f != q) } }
            l.push(word("finish", gun::FINISHES[r.next() as usize % gun::FINISHES.len()])); l.push(format!("wear={:?}", if r.next() % 5 == 0 { 0. } else { r.f() })); l.push(format!("seed={}", r.next() % 100000));
            l.push(format!("fit={fit:?}")); l.push(word("detail", gun::DETAILS[r.next() as usize % 3]));
            out.push(if r.next() % 3 == 0 { moving(&l) } else { whole(&l) });
        }
    }
    out
}

/// One thing held to another: what lies on what, and lines between places on a thing.
pub fn joints(many: usize) -> Vec<(String, String)> {
    const PAIRS: &[(&str, &str)] = &[
        ("solid.box((.05, .004, .4), at=(.25, -.227, .2), bev=.001)", "solid.box((.8, .45, .4), at=(0, 0, .2), bev=.004)"),
        ("solid.box((.3, .02, .06), at=(0, -.02, 0))", "solid.box((.06, .02, .3), at=(-.1, 0, 0)).add(solid.box((.06, .02, .3), at=(.09, 0, 0)))"),
        ("solid.cyl(.08, .006, at=(0, 0, .103))", "solid.box((.4, .3, .1), at=(0, 0, .05))"),
        ("solid.box((.2, .12, .006), at=(0, 0, .103), bev=.002).cut(solid.cyl(.03, .05, at=(.02, 0, .1)))", "solid.box((.4, .3, .1), at=(0, 0, .05))"),
        ("solid.cyl(.02, .2, at=(0, 0, .15))", "solid.box((.4, .3, .1), at=(0, 0, .05))"),
        ("solid.box((.1, .1, .1), at=(.1, 0, .13)).move(rot=(20, 30, 0))", "solid.box((.4, .3, .1), at=(0, 0, .05))"),
        ("solid.ball(.06, at=(0, 0, .12))", "solid.box((.4, .3, .1), at=(0, 0, .05))"),
        ("solid.box((.1, .1, .004), at=(0, 0, .3))", "solid.box((.4, .3, .1), at=(0, 0, .05))"),
        ("solid.box((.3, .003, .02), at=(0, -.0515, 0))", "solid.cyl(.05, .6, at=(0, 0, 0))"),
        ("forge.boards((.4, .3), many=3)", "solid.box((.4, .1, .3), at=(0, .075, .15))"),
    ];
    const ON: &[&str] = &["solid.box((.4, .3, .1), at=(0, 0, .05), bev=.01)", "solid.ball(.12, at=(0, 0, 0))", "solid.cyl(.1, .1, at=(0, 0, .05))", "solid.box((.1, .1, .1), at=(-.15, 0, .05)).add(solid.box((.1, .1, .1), at=(.15, 0, .05)))"];
    const LINES: &[&str] = &["[(-.15, 0, .1), (-.1, 0, .2), (.1, 0, .2), (.15, 0, .1)]", "[(-.12, .02, .12), (0, 0, .3), (.12, -.02, .13)]", "[(-.1, 0, .05), (-.12, 0, .2), (0, .03, .26), (.1, 0, .2), (.09, 0, .04)]", "[(-.2, -.1, .11), (.2, .1, .11)]", "[(0, 0, .5), (0, .1, .6)]", "[(-.1, 0, .12), (.0, 0, .13)]"];
    let mut out = vec![];
    let text = |s: String| (s.clone(), format!("a = Asset(\"SM_M\")\na.add({s}{})\n", if s.starts_with("forge.fasten") { ", \"M\"" } else { "" }));
    for (a, b) in PAIRS { for k in art::forge::fasten::KINDS { out.push(text(format!("forge.fasten({a}, {b}, {k:?})"))) } }
    for on in ON { for l in LINES {
        for e in art::forge::tie::ENDS { out.push(text(format!("forge.wire({l}, {on}, ends={e:?})"))) }
        out.push(text(format!("forge.strap({l}, on={on})")));
    } }
    let mut r = Lot(77);
    let pick = |r: &mut Lot, l: &[&'static str]| l[r.next() as usize % l.len()];
    for _ in 0..many * 12 {
        let (a, b) = PAIRS[r.next() as usize % PAIRS.len()];
        let mut s = format!("forge.fasten({a}, {b}, {:?}", art::forge::fasten::KINDS[r.next() as usize % 8]);
        for (n, lo, hi) in [("every", 0.006, 0.2), ("r", 0.0005, 0.02), ("inset", 0.0005, 0.05)] { if r.next() % 3 == 0 { s += &format!(", {n}={}", r.word(Num(lo, hi))) } }
        if r.next() % 9 == 0 { s += &format!(", at=[{}, {}]", r.word(Row(&[(-0.2, 0.2), (-0.2, 0.2), (0., 0.3)])), r.word(Row(&[(-0.2, 0.2), (-0.2, 0.2), (0., 0.3)]))) }
        out.push(text(s + ")"));
        let line = format!("[{}, {}, {}]", r.word(Row(&[(-0.22, -0.05), (-0.12, 0.12), (0.05, 0.16)])), r.word(Row(&[(-0.1, 0.1), (-0.1, 0.1), (0.15, 0.4)])), r.word(Row(&[(0.05, 0.22), (-0.12, 0.12), (0.05, 0.16)])));
        let on = pick(&mut r, ON);
        let mut s = format!("forge.wire({line}, {on}, r={}, ends={:?}", r.word(Num(0.0005, 0.007)), art::forge::tie::ENDS[r.next() as usize % 4]);
        if r.next() % 3 == 0 { s += &format!(", sag={}", r.word(Num(0., 0.1))) }
        out.push(text(s + ")"));
        let mut s = format!("forge.strap({line}, on={on}, wide={}", r.word(Num(0.006, 0.08)));
        for (n, a) in [("thick", Num(0.0006, 0.006)), ("ring", Num(0.0005, 0.01)), ("buckle", Num(0.12, 0.88)), ("sewn", YES), ("of", Of(&["\"leather\"", "\"webbing\""])), ("sag", Num(0., 0.1))] { if r.next() % 3 == 0 { s += &format!(", {n}={}", r.word(a)) } }
        out.push(text(s + ")"));
    }
    out
}
