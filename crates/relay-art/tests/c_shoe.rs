//! Shoes in C (`c/shoe`) beside `src/rig/shoe`: bit for bit, on the bodies of the repository's recipes and tests and on made-up ones.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rigs;
#[path = "c_shoe/both.rs"]
mod both;
#[path = "c_shoe/steps.rs"]
mod steps;

use relay_art::engine::Engine;
use relay_art::recipe::ShoesRecipe;
use relay_art::rig::{shoe, Figure};
use rigs::Rng;
use std::sync::Arc;

fn figure(text: &str) -> Result<Arc<Figure>, String> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).map_err(|e| e.to_string())?;
    Ok(e.figures(None, &r, &[]).map_err(|e| e.to_string())?.remove(0).figure.clone())
}
fn person(who: &str) -> Arc<Figure> { figure(&format!("f = Figure('SK_A')\nf.human({who}tris=8000)\nf.done()\n")).unwrap_or_else(|e| panic!("{who}: {e}")) }
fn said(call: &str) -> Option<ShoesRecipe> { Engine::default().recipe("t.star", &format!("f = Figure('SK_A')\nf.human(tris=8000)\nf.shoes({call})\nf.done()\n")).ok().map(|r| r.figures[0].shoes[0].clone()) }
fn many(n: usize) -> usize { std::env::var("MANY").ok().and_then(|x| x.parse().ok()).unwrap_or(n) }
fn seed(n: u32) -> Rng { Rng(std::env::var("SEED").ok().and_then(|x| x.parse().ok()).unwrap_or(n)) }

#[repr(C)] struct CKind { name: rigs::Text, also: [rigs::Text; 3], high: f32, sole: f32, heel: f32, toe: rigs::Text, room: [f32; 2], loose: f32, slouch: f32, welt: f32, laces: bool, straps: u32, cap: bool, lugs: bool, cut: u32, shape: u32, platform: f32, slim: f32, of: [rigs::Text; 3] }      // c: ShoeKind
extern "C" { static shoe_KINDS: [CKind; 12]; static shoe_SHAPES: [rigs::Text; 5]; static shoe_TOES: [rigs::Text; 4]; }
#[test]
fn the_kinds_and_their_measures() {
    use rigs::{fs, text};
    let (kinds, shapes, toes) = unsafe { (&*&raw const shoe_KINDS, &*&raw const shoe_SHAPES, &*&raw const shoe_TOES) };
    assert_eq!((shoe::KINDS.len(), shoe::SHAPES.len(), shoe::TOES.len()), (12, 5, 4));
    for (a, c) in shoe::KINDS.iter().zip(kinds) {
        let also: Vec<String> = c.also.iter().filter(|x| !x.is_null()).map(|x| text(*x)).collect();
        assert_eq!((a.name, a.also.iter().map(|x| x.to_string()).collect::<Vec<_>>(), a.toe), (&*text(c.name), also, &*text(c.toe)));
        assert_eq!(fs(&[a.high, a.sole, a.heel, a.room[0], a.room[1], a.loose, a.slouch, a.welt, a.heeled.platform, a.heeled.slim]), fs(&[c.high, c.sole, c.heel, c.room[0], c.room[1], c.loose, c.slouch, c.welt, c.platform, c.slim]), "{}", a.name);
        assert_eq!((a.laces, a.straps, a.cap, a.lugs, a.cut as u32, a.heeled.shape as u32), (c.laces, c.straps, c.cap, c.lugs, c.cut, c.shape), "{}", a.name);
        assert_eq!(a.of.map(String::from), c.of.map(text), "{}", a.name);
    }
    for (a, c) in shoe::SHAPES.iter().zip(shapes) { assert_eq!(a.0, text(*c)) }
    for (a, c) in shoe::TOES.iter().zip(toes) { assert_eq!(*a, text(*c)) }
}

/// Those of tests/shoes.rs and the saint's, on the bodies they are on there, and every kind on every body.
#[test]
fn every_kind_on_people() {
    let people = ["", "'dwarf', ", "'child', ", "'giant', ", "'orc', ", "'elf', ", "masc=0, ", "'toon', ", "'troll', ", "'goblin', "];
    let (mut n, mut r, mut no) = (0, seed(1), 0);
    for who in people.iter().take(many(99)) {
        let f = person(who);
        for k in shoe::KINDS {
            let one = said(&format!("'{}', 'Leather'", k.name)).unwrap();
            match both::pair(&format!("{} on {who:?}", k.name), &one, &f, &mut r) { Ok(x) => n += x, Err(e) => { no += 1; println!("{} on {who:?}: {e}", k.name) } }
        }
    }
    for k in shoe::KINDS { for who in ["", "'giant', "] { n += steps::last(k.name, &said(&format!("'{}', 'Leather', slouch={}", k.name, if k.court() || k.open() { "0." } else { ".5" }).replace(", slouch=0.", "")).unwrap(), &person(who), &mut r).unwrap() } }
    println!("{n} answers, {no} refused, {:?} s", both::TOOK.lock().unwrap());
    assert!(n > 1_000_000);
}

/// Each of its words said some way.
fn made_up(r: &mut Rng) -> String {
    let k = &shoe::KINDS[r.below(12)];
    let mut s = format!("'{}', 'Leather'", k.name);
    let mut real = |r: &mut Rng, name: &str, lo: f32, hi: f32, much: f32| if r.f() < much { s += &format!(", {name}={:.4}", lo + (hi - lo) * r.f()) };
    real(r, "high", -0.05, 1.6, 0.4);
    real(r, "sole", 0.003, 0.05, 0.3);
    real(r, "heel", 0.004, 0.16, 0.3);
    real(r, "platform", 0., 0.06, 0.2);
    real(r, "long", 0., 0.06, 0.2);
    real(r, "loose", 0., 0.04, 0.2);
    real(r, "slouch", 0., 1., 0.2);
    real(r, "cuff", 0., 0.15, 0.2);
    real(r, "lift", 0., 0.05, 0.1);
    real(r, "fine", 0.3, 2., 0.4);
    for (name, one) in [("laces", 0.3), ("cap", 0.4), ("lugs", 0.4), ("stitch", 0.3), ("tuck", 0.2), ("hide", 0.2)] { if r.f() < one { s += &format!(", {name}={}", ["True", "False"][r.below(2)]) } }
    if r.f() < 0.4 { s += &format!(", straps={}", r.below(7)) }
    if r.f() < 0.5 { s += &format!(", toe='{}'", shoe::TOES[r.below(4)]) }
    if r.f() < 0.3 { s += &format!(", shape='{}'", shoe::SHAPES[r.below(5)].0) }
    if r.f() < 0.3 { s += ", trim='Suede'" }
    if r.f() < 0.3 { s += ", mats={'sole': 'Rubber', 'lining': 'Wool', 'lace': 'Cord', 'metal': 'Gold', 'thread': 'RedThread'}" }
    if r.f() < 0.2 { s += ", mats={'heel': 'Oak'}" }
    s
}
#[test]
fn made_up_shoes() {
    let people = ["", "masc=.1, ", "'dwarf', ", "'child', ", "'giant', ", "'ogre', ", "age=80, fat=.8, "];
    let (mut n, mut r, mut some, mut no) = (0, seed(2), 0, 0);
    for i in 0..many(7) {
        let who = people[i % people.len()];
        let Ok(f) = figure(&format!("f = Figure('SK_A')\nf.human({who}tris=8000)\nf.done()\n")) else { println!("no: {who}"); continue };
        for _ in 0..40 {
            let call = made_up(&mut r);
            let Some(one) = said(&call) else { continue };
            match both::pair(&format!("{call} on {who:?}"), &one, &f, &mut r) { Ok(x) => { n += x; some += 1 } Err(_) => no += 1 }
        }
    }
    println!("{n} answers of {some} pairs, {no} refused, {:?} s", both::TOOK.lock().unwrap());
    assert!(some > 10);
}
/// One pair that is said from outside: CALL="'riding', 'Leather'" WHO="'dwarf', ".
#[test]
fn one_that_is_asked_for() {
    let Ok(all) = std::env::var("CALL") else { return };
    let f = person(&std::env::var("WHO").unwrap_or_default());
    for call in all.split(';') {
        println!("{:?}", steps::last(call, &said(call).unwrap(), &f, &mut seed(4)));
        let done = std::panic::catch_unwind(|| both::pair(call, &said(call).expect("no such pair"), &f, &mut seed(3)));
        println!("{call}: {:?}", done.map_err(|_| "differs"));
        println!("so far {:?} s", both::TOOK.lock().unwrap());
    }
}
/// Every pair a recipe or a test of the repository asks for, gloves too, on its own body or the usual one.
#[test]
fn those_of_the_repository() {
    let (mut n, mut some, mut no, mut r) = (0, 0, 0, seed(5));
    let mut calls = std::collections::BTreeSet::new();
    for dir in ["tests", "src", "src/rig", "src/rig/shoe", "src/groom"] {
        for file in std::fs::read_dir(dir).unwrap().flatten().filter(|f| f.path().extension().is_some_and(|x| x == "rs") && !f.file_name().to_string_lossy().starts_with("c_")) {
            let text = std::fs::read_to_string(file.path()).unwrap().replace("{{", "\u{1}").replace("}}", "\u{2}");
            for word in ["f.shoes('", "f.gloves('"] {
                for (at, _) in text.match_indices(word) {
                    let Some(end) = text[at..].find(')') else { continue };
                    let call = text[at..at + end + 1].to_string();
                    if !call.contains(['{', '"', '\\']) { calls.insert(call.replace('\u{1}', "{").replace('\u{2}', "}")); }
                }
            }
        }
    }
    let f = person("");
    let mut told = |a: Result<usize, String>| match a { Ok(x) => { n += x; some += 1 } Err(e) => { no += 1; println!("refused: {e}") } };
    for c in &calls {
        let Ok(x) = Engine::default().recipe("t.star", &format!("f = Figure('SK_A')\nf.human(tris=8000)\n{c}\nf.done()\n")) else { println!("no: {c}"); continue };
        for s in &x.figures[0].shoes { told(both::pair(c, s, &f, &mut r)) }
        for g in &x.figures[0].gloves { told(both::hands(c, g, &f, &mut r)) }
    }
    for file in ["recipes/saint.star", "tests/c_motion/bodies.star"] {
        let e = Engine::default();
        let whole = e.recipe(file, &std::fs::read_to_string(file).unwrap()).unwrap_or_else(|x| panic!("{x}"));
        let mut own = (*whole).clone();
        own.figures.retain(|f| !f.shoes.is_empty() || !f.gloves.is_empty());
        for f in &mut own.figures { f.shoes.clear(); f.gloves.clear(); f.clothes.clear(); f.grooms.clear(); f.texture = None; }
        for made in e.figures(None, &Arc::new(own), &[]).unwrap_or_else(|x| panic!("{x}")) {
            let from = whole.figures.iter().find(|x| x.name == made.figure.name).unwrap();
            println!("{file}: {}", from.name);
            for s in &from.shoes { told(both::pair(&from.name, s, &made.figure, &mut r)) }
            for g in &from.gloves { told(both::hands(&from.name, g, &made.figure, &mut r)) }
        }
    }
    println!("{n} answers of {some} pairs from {} calls, {no} refused", calls.len());
    assert!(some > 25);
}
