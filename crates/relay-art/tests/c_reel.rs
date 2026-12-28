//! Strips of a clip's frames in C (`c/reel`) beside `src/rig/film.rs`, byte for byte. TIMES=n for how often.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod mesh;
#[path = "c_rig/both.rs"]
#[allow(dead_code)]
mod rig;
#[path = "c_motion/both.rs"]
#[allow(dead_code)]
mod motion;
#[path = "c_act/both.rs"]
#[allow(dead_code)]
mod act;
#[path = "c_reel/both.rs"]
mod both;

use motion::Rng;
use relay_art::rig::Figure;

pub fn times(n: usize) -> usize { std::env::var("TIMES").map_or(n, |t| t.parse().unwrap()) }
/// Bodies in clips that go somewhere, stand on something, carry something, and one with materials of its own.
fn acting() -> &'static Vec<(String, Figure)> {
    static ALL: std::sync::OnceLock<Vec<(String, Figure)>> = std::sync::OnceLock::new();
    ALL.get_or_init(|| {
        let e = relay_art::engine::Engine::default();
        let mut out = Vec::new();
        for (n, t) in [
            ("a face", "f.human(tris=5000)\nf.eyes()\nf.wear('Suit', ['spine', 'pelvis', 'thigh'], out=.004)\nf.done()\nf.clip('Walk', loop=True).walk(1.4)\nf.clip('Say', 1).say('Hold the gate!')\nf.clip('Jump').jump(high=.4)\nf.clip('Mantle').climb('mantle', high=.8)\nc = f.clip('Sit', 1.2)\nc.scene({'bench': solid.box((1.2, .45, .46), at=(0, .25, .23)), 'cup': solid.cyl(.04, .1, at=(.2, -.35, .95))})\nc.key(0, 'thigh_l', rot=(-70, 0, 0))"),
            ("a sword", "f.human(tris=4000)\nf.add(forge.sword(), at='hand_r')\nf.done()\nf.clip('Cut').strike('slash')"),
        ] {
            match e.recipe("t.star", &format!("f = Figure('SK_One')\n{t}")) {
                Ok(r) => for m in e.figures(None, &r, &[]).unwrap_or_else(|x| panic!("{n}: {x}")) { out.push((n.to_string(), (*m.figure).clone())) },
                Err(x) => println!("{n}: {x}"),
            }
        }
        let r = e.recipe("robots.star", &std::fs::read_to_string("recipes/robots.star").unwrap()).unwrap();
        out.push(("robot".into(), (*e.figures(None, &r, &[]).unwrap().remove(0).figure).clone()));
        out
    })
}
#[test]
fn sights() { let n = both::sights(&mut Rng(71), times(5000)); println!("sights: {n} the same") }
#[test]
fn strips() {
    let (mut r, mut said, mut n) = (Rng(72), Default::default(), 0);
    for (what, f) in acting() { n += both::strips(what, f, &mut r, times(60), &mut said) }
    println!("strips: {n} pixels the same, {said:?}; seconds, Rust and C: {:.1?}", both::TOOK.lock().unwrap());
    assert!(n > 100_000);
}
/// The picture alone, of triangles made up.
#[test]
fn slivers() { let n = both::slivers(&mut Rng(73), times(40)); println!("slivers: {n} pixels the same"); assert!(n > 100_000) }
