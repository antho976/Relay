//! Hair and fur in C (`c/groom`) beside `src/groom`: bit for bit, on the bodies of the repository's recipes and tests and on made-up ones.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rig;
#[path = "c_human/both.rs"]
mod both;
#[path = "c_human/skins.rs"]
mod skins;
#[path = "c_human/heads.rs"]
mod heads;
#[path = "c_groom/both.rs"]
mod hair;
#[path = "c_groom/grown.rs"]
mod grown;

use rig::Rng;

#[test]
fn styles_and_words() { let n = grown::styles(&mut Rng(1)); println!("{n} answers"); assert!(n > 50_000) }

const PEOPLE: [&str; 1] = ["f.human(tris=9000)"];

#[test]
fn every_kind_on_heads() {
    let mut n = 0;
    for p in PEOPLE {
        let bodies = hair::bodies(&format!("f = Figure('H')\n{p}\nf.done()\n"));
        n += grown::head(&bodies[0], &mut Rng(2));
        for kind in grown::kinds() {
            let r = relay_art::engine::Engine::default().recipe("t.star", &format!("f = Figure('H')\nf.human(tris=9000, brows=False)\nf.groom('{kind}'{})\nf.done()\n", if kind == "fur" { ", on='Skin', length=.02, thick=.1" } else { "" }));
            let Ok(r) = r else { println!("{kind}: no"); continue };
            n += grown::grown(&bodies[0], &r.figures[0].grooms, true);
        }
    }
    println!("{n} answers, {:?} s", grown::TOOK.lock().unwrap());
    assert!(n > 10_000_000);
}
