//! One limit for all that is kept between calls (`keep.rs`), on a real engine. One test alone in this file: the stores it
//! empties are the whole program's.

use relay_art::engine::Engine;
use relay_art::keep::{next, within, Calls};

fn horse(eyes: &str) -> String {
    format!("f = Figure('SK_A')\nf.beast('horse', tris=7000)\nf.clip('Walk', loop=True).walk(1.3)\nf.texture(tex.body(f, coat='bay', eyes='{eyes}'), size=256)\nf.done()\n")
}

const CHEST: &str = "a = Asset('SM_B')\na.box((.6, .4, .4), (0, 0, .2), 'Wood', bev=.01)\na.texture({'Wood': tex.like('wood')}, size=256)\na.done()\n";

#[test]
fn the_last_recipe_stays_whole_and_what_went_is_made_again_the_same() {
    let e = Engine::default();
    let mut calls = Calls::default();
    // Every figure and asset of a recipe as the file it is written to, and whether all of it was still there.
    let mut call = |name: &str, text: &str| -> (Vec<Vec<u8>>, bool) {
        let from = next();
        let (r, out, _) = e.build(name, text, &[]).unwrap();
        let figures = e.figures(None, &r, &[]).unwrap();
        let files = figures.iter().map(|m| relay_art::rig::glb::write(&m.figure)).chain(out.iter().map(|o| o.built.glb.clone())).collect();
        let had = figures.iter().all(|m| m.cached) && out.iter().all(|o| o.cached);
        // A limit of nothing at all: what is in hand stays all the same.
        let hand = calls.after(name, from);
        within(0, &calls.steps(hand));
        (files, had)
    };
    let dark = horse("#70482f");
    let (first, had) = call("a.star", &dark);
    assert!(!had && !first[0].is_empty());
    assert!(call("a.star", &dark).1, "asked again it is there");
    // Another recipe takes its place, and is there itself.
    let (chest, _) = call("b.star", CHEST);
    assert!(call("b.star", CHEST).1);
    // The first horse, once others have had its place, is made again to the same bytes.
    for eyes in ["#d9a889", "#8a5a3c", "#c68a6b"] { assert!(call("a.star", &horse(eyes)).0 != first) }
    let (back, had) = call("a.star", &dark);
    assert!(!had && back == first);
    // And where work goes back and forth neither pushes the other out.
    let (again, _) = call("b.star", CHEST);
    assert!(again == chest);
    for _ in 0..3 {
        assert!(call("a.star", &dark).1 && call("b.star", CHEST).1, "two in turn stay");
    }
}
