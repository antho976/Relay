//! Movement in C (`c/motion`) beside `src/rig`: bit for bit.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rig;
#[path = "c_motion/both.rs"]
mod both;

use both::Rng;
use relay_art::engine::Engine;
use relay_art::rig::Figure;
use std::sync::{Arc, OnceLock};

/// Bodies of every kind, each made by the Rust: a few of the recipes', and some said here.
fn bodies() -> &'static Vec<(String, Arc<Figure>)> {
    static ALL: OnceLock<Vec<(String, Arc<Figure>)>> = OnceLock::new();
    ALL.get_or_init(|| {
        let e = Engine::default();
        let mut out = Vec::new();
        let mut take = |file: &str, text: &str| {
            let t = std::time::Instant::now();
            let mut r = (*e.recipe(file, text).unwrap_or_else(|e| panic!("{file}: {e}"))).clone();
            for f in &mut r.figures { f.texture = None }
            for m in e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}")) { out.push((format!("{file}, {}", m.figure.name), m.figure)) }
            println!("{file} in {:.1} s", t.elapsed().as_secs_f64());
        };
        take("made.star", BODIES);
        for f in std::env::var("RIG").unwrap_or("robots.star".into()).split(',').filter(|f| !f.is_empty()) { take(f, &std::fs::read_to_string(format!("recipes/{f}")).expect("a recipe")) }
        out
    })
}
const BODIES: &str = include_str!("c_motion/bodies.star");

#[test]
fn keys_and_words() { let r = &mut Rng(1); println!("{}", both::keyed(r, 4000) + both::manners(r) + both::hand_words(r)) }
#[test]
fn recordings() { println!("{}", both::recordings(&mut Rng(2))) }
#[test]
fn lames() { println!("{}", both::slips(&mut Rng(3), 200)) }
#[test]
fn limbs_and_hands() {
    let (mut n, mut r) = (0, Rng(4));
    for (what, f) in bodies() { n += both::limbs(what, f, &mut r) + both::hands(what, f, &mut r) }
    println!("{n}");
}

#[test]
fn walks() {
    let mut r = Rng(5);
    let times = std::env::var("TIMES").map_or(24, |t| t.parse().unwrap());
    for (what, f) in bodies() { println!("{what}: walks, refused, frames {:?}", both::walks(what, f, &mut r, times)) }
}

#[test]
fn grounds() { println!("{}", both::grounds(&bodies()[0].1, &mut Rng(6), 150)) }
#[test]
fn feet() { let mut r = Rng(7); for (what, f) in bodies() { println!("{what}: {}", both::feet(what, f, &mut r, 6)) } }

#[test]
fn turns() {
    let mut r = Rng(8);
    let times = std::env::var("TIMES").map_or(20, |t| t.parse().unwrap());
    for (what, f) in bodies() { println!("{what}: turns, refused, frames {:?}", both::turns(what, f, &mut r, times)) }
}

#[test]
fn loose() { let mut r = Rng(9); for (what, f) in bodies() { println!("{what}: {}", both::loose(what, f, &mut r, 40)) } }

#[test]
fn dice() { println!("{}", both::dice(&mut Rng(10))) }
#[test]
fn polish() { let mut r = Rng(11); for (what, f) in bodies() { println!("{what}: done, refused, frames {:?}", both::polishes(what, f, &mut r, 48)) } }
#[test]
fn touch() { let mut r = Rng(12); for (what, f) in bodies() { let t = std::time::Instant::now(); println!("{what}: laid, refused, findings, places {:?} in {:.1} s", both::touches(what, f, &mut r, std::env::var("TIMES").map_or(10, |t| t.parse().unwrap())), t.elapsed().as_secs_f64()) } }
#[test]
fn senses() { let (mut r, mut said) = (Rng(13), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::senses(what, f, &mut r, std::env::var("TIMES").map_or(30, |t| t.parse().unwrap()), &mut said)) } println!("{said:?}") }
#[test]
fn cleans() { let (mut r, mut said) = (Rng(14), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::cleans(what, f, &mut r, std::env::var("TIMES").map_or(30, |t| t.parse().unwrap()), &mut said)) } println!("{said:?}") }
