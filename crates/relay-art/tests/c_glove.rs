//! Gloves in C (`c/glove`) beside `src/rig/glove.rs`: bit for bit, on the bodies of the repository's recipes and tests and on made-up ones.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rigs;
#[path = "c_shoe/both.rs"]
mod both;

use relay_art::engine::Engine;
use relay_art::recipe::GlovesRecipe;
use relay_art::rig::{glove, Figure};
use rigs::Rng;
use std::sync::Arc;

fn figure(text: &str) -> Result<Arc<Figure>, String> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).map_err(|e| e.to_string())?;
    Ok(e.figures(None, &r, &[]).map_err(|e| e.to_string())?.remove(0).figure.clone())
}
fn person(who: &str) -> Result<Arc<Figure>, String> { figure(&format!("f = Figure('SK_A')\nf.human({who}tris=8000)\nf.done()\n")) }
fn said(call: &str) -> Option<GlovesRecipe> { Engine::default().recipe("t.star", &format!("f = Figure('SK_A')\nf.human(tris=8000)\nf.gloves({call})\nf.done()\n")).ok().map(|r| r.figures[0].gloves[0].clone()) }
fn many(n: usize) -> usize { std::env::var("MANY").ok().and_then(|x| x.parse().ok()).unwrap_or(n) }
fn seed(n: u32) -> Rng { Rng(std::env::var("SEED").ok().and_then(|x| x.parse().ok()).unwrap_or(n)) }

#[repr(C)] struct CKind { name: rigs::Text, also: [rigs::Text; 3], thick: f32, cuff: f32, flare: f32, fingers: f32, end: u32, mitt: bool, pads: bool, straps: u32 }      // c: GloveKind
extern "C" { static glove_KINDS: [CKind; 5]; }
#[test]
fn the_kinds_and_their_measures() {
    use rigs::{fs, text};
    let kinds = unsafe { &*&raw const glove_KINDS };
    assert_eq!(glove::KINDS.len(), kinds.len());
    for (a, c) in glove::KINDS.iter().zip(kinds) {
        let also: Vec<String> = c.also.iter().filter(|x| !x.is_null()).map(|x| text(*x)).collect();
        assert_eq!((a.name, a.also.iter().map(|x| x.to_string()).collect::<Vec<_>>()), (&*text(c.name), also));
        assert_eq!((fs(&[a.thick, a.cuff, a.flare, a.fingers]), a.end as u32, a.mitt, a.pads, a.straps), (fs(&[c.thick, c.cuff, c.flare, c.fingers]), c.end, c.mitt, c.pads, c.straps), "{}", a.name);
    }
}
#[test]
fn every_kind_on_people() {
    let people = ["", "'dwarf', ", "'child', ", "'giant', ", "'orc', ", "'elf', ", "masc=0, ", "'toon', ", "'troll', ", "'goblin', "];
    let (mut n, mut r, mut no) = (0, seed(1), 0);
    for who in people.iter().take(many(99)) {
        let f = person(who).unwrap();
        for k in glove::KINDS {
            let one = said(&format!("'{}', 'Leather'", k.name)).unwrap();
            match both::hands(&format!("{} on {who:?}", k.name), &one, &f, &mut r) { Ok(x) => n += x, Err(e) => { no += 1; println!("{} on {who:?}: {e}", k.name) } }
        }
    }
    println!("{n} answers, {no} refused, {:?} s", both::TOOK.lock().unwrap());
    assert!(n > 1_000_000);
}
/// Each of its words said some way.
fn made_up(r: &mut Rng) -> String {
    let mut s = format!("'{}', 'Leather'", glove::KINDS[r.below(5)].name);
    for (name, lo, hi, much) in [("cuff", 0.01, 0.28, 0.4), ("flare", 0., 0.06, 0.3), ("thick", 0.0005, 0.006, 0.3), ("fingers", 0.2, 1., 0.5), ("fine", 0.3, 2., 0.4)] { if r.f() < much { s += &format!(", {name}={:.4}", lo + (hi - lo) * r.f()) } }
    for name in ["pads", "stitch", "tuck", "hide"] { if r.f() < 0.35 { s += &format!(", {name}={}", ["True", "False"][r.below(2)]) } }
    if r.f() < 0.4 { s += &format!(", straps={}", r.below(4)) }
    if r.f() < 0.3 { s += ", trim='Suede'" }
    if r.f() < 0.3 { s += ", mats={'lining': 'Wool', 'metal': 'Gold', 'thread': 'RedThread'}" }
    s
}
#[test]
fn made_up_gloves() {
    let people = ["", "masc=.1, ", "'dwarf', ", "'child', ", "'giant', ", "'ogre', ", "age=80, ", "without=['head'], "];
    let (mut n, mut r, mut some, mut no) = (0, seed(2), 0, 0);
    for i in 0..many(8) {
        let who = people[i % people.len()];
        let Ok(f) = person(who) else { println!("no: {who}"); continue };
        for _ in 0..12 {
            let call = made_up(&mut r);
            let Some(one) = said(&call) else { println!("no: {call}"); continue };
            match both::hands(&format!("{call} on {who:?}"), &one, &f, &mut r) { Ok(x) => { n += x; some += 1 } Err(_) => no += 1 }
        }
    }
    // A body with no fingers says so.
    if let Ok(f) = figure("f = Figure('SK_B')\nf.skeleton()\nf.muscle('Skin', [('hand_l', .05, .04), ('hand_r', .05, .04)])\nf.done()\n") { println!("{:?}", both::hands("no fingers", &said("'work', 'Leather'").unwrap(), &f, &mut r)) }
    println!("{n} answers of {some} pairs, {no} refused, {:?} s", both::TOOK.lock().unwrap());
    assert!(some > 10);
}
/// One pair that is said from outside.
#[test]
fn one_that_is_asked_for() {
    let Ok(all) = std::env::var("CALL") else { return };
    let f = person(&std::env::var("WHO").unwrap_or_default()).unwrap();
    for call in all.split(';') {
        let done = std::panic::catch_unwind(|| both::hands(call, &said(call).expect("no such pair"), &f, &mut seed(3)));
        println!("{call}: {:?}", done.map_err(|_| "differs"));
        println!("so far {:?} s", both::TOOK.lock().unwrap());
    }
}
