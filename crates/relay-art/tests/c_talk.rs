//! A face that acts in C (`c/talk`) beside `src/rig/face.rs`, bit for bit. TIMES=n for how often.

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
#[path = "c_talk/both.rs"]
mod both;

use motion::Rng;
use relay_art::rig::Figure;

pub fn times(n: usize) -> usize { std::env::var("TIMES").map_or(n, |t| t.parse().unwrap()) }
/// Bodies with a face and without one, and one whose eyes are balls of a mesh.
fn faces() -> &'static Vec<(&'static str, Figure)> {
    static ALL: std::sync::OnceLock<Vec<(&str, Figure)>> = std::sync::OnceLock::new();
    ALL.get_or_init(|| {
        let e = relay_art::engine::Engine::default();
        [("a face", "f.human(tris=6000)\nf.eyes()\nf.done()"), ("no face", "f.human(tris=5000)\nf.done()"), ("no eyes", "f.human(tris=5000)\nf.face('jaw_open', [('head+0,-.1,.02', .05, (0, 0, -.02))])\nf.done()"), ("a woman", "f.human(tris=6000, masc=0, height=1.6)\nf.eyes()\nf.done()")]
            .into_iter().filter_map(|(n, t)| { let r = e.recipe("t.star", &format!("f = Figure('SK_One')\n{t}")).map_err(|x| println!("{n}: {x}")).ok()?; Some((n, (*e.figures(None, &r, &[]).unwrap_or_else(|x| panic!("{n}: {x}")).remove(0).figure).clone())) }).collect()
    })
}
#[test]
fn sounds() { let n = both::sounds(&mut Rng(61), times(20_000)); println!("sounds: {n} the same"); assert!(n > 10_000) }
#[test]
fn acts() {
    let (mut r, mut said, mut n) = (Rng(62), Default::default(), 0);
    for (what, f) in faces() { n += both::acts(what, f, &mut r, times(400), &mut said) }
    println!("acts: {n} the same, {said:?}");
    assert!(n > 500);
}
#[test]
fn lives() {
    let (mut r, mut said, mut n) = (Rng(63), Default::default(), 0);
    for (what, f) in faces() { n += both::lives(what, f, &mut r, times(150), &mut said) }
    println!("lives: {n} the same, {said:?}");
    assert!(n > 300);
}
#[test]
fn eyes() {
    let (mut r, mut said, mut n) = (Rng(64), Default::default(), 0);
    for (what, f) in faces() { n += both::eyes(what, f, &mut r, times(60), &mut said) }
    println!("eyes: {n} the same, {said:?}");
    assert!(n > 60);
}
