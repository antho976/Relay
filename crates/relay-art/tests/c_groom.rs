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

fn made(texts: &str) -> Option<std::sync::Arc<relay_art::recipe::Recipe>> { relay_art::engine::Engine::default().recipe("t.star", texts).ok() }
fn many(n: usize) -> usize { std::env::var("MANY").ok().and_then(|x| x.parse().ok()).unwrap_or(n) }

/// Every kind there is, as it usually is, on the usual body.
#[test]
fn every_kind_on_a_head() {
    let mut n = 0;
    let bodies = hair::bodies("f = Figure('H')\nf.human(tris=9000)\nf.done()\n");
    n += grown::head(&bodies[0], &mut Rng(2));
    for kind in grown::kinds() {
        let Some(r) = made(&format!("f = Figure('H')\nf.human(tris=9000, brows=False)\nf.groom('{kind}'{})\nf.done()\n", if kind == "fur" { ", on='Skin', length=.02, thick=.1" } else { "" })) else { println!("{kind}: no"); continue };
        n += grown::grown(&bodies[0], &r.figures[0].grooms, true);
    }
    println!("{n} answers, {:?} s", grown::TOOK.lock().unwrap());
    assert!(n > 10_000_000);
}

const HAT: &str = "f.add(solid.ball(.115).cut(solid.box((.4, .4, .2), at=(0, 0, -.1))).cut(solid.ball(.111)), \"Felt\", at=\"head+0,-.02,.145\", bone=\"head\")";
const FUR: &str = "for i in range(3): f.add(solid.box((.2, .2, .1)), \"Coat\", at=(0, 0, 1.2 + .3 * i), bone=\"head\")";
/// People of every kind with what they wear, and hair with all its words said some way.
#[test]
fn made_up_hair_on_people() {
    let (mut r, mut n, mut some) = (Rng(3), 0, 0);
    let people = ["f.human(tris=9000)", "f.human(masc=.1, age=70, tris=12000)", "f.human('dwarf', tris=9000)", "f.human('toon', tris=9000)", "f.human('orc', tris=8000)", "f.human('child', tris=9000)", "f.human('elf', tris=9000, brows=False)", "f.human(without=['head'], tris=9000)", "f.human('troll', tris=9000)", "f.human('giant', tris=9000)", "f.human('goblin', tris=7000)", "f.human('ogre', tris=7000)"];
    for i in 0..many(12) {
        let body = people[i % people.len()];
        let worn = [HAT, "f.wear('Suit', ['neck_01:.6', 'spine', 'pelvis', 'clavicle', 'upperarm'], out=.012)", "", FUR, "f.face('smile', 'blink')"][i % 5];
        let Some(_) = made(&format!("f = Figure('H')\n{body}\n{worn}\nf.done()\n")) else { println!("no: {body} {worn}"); continue };
        let bodies = hair::bodies(&format!("f = Figure('H')\n{body}\n{worn}\nf.done()\n"));
        n += grown::head(&bodies[0], &mut r);
        let kinds = grown::kinds();
        for _ in 0..12 {
            let k = r.below(kinds.len() - 1);
            let kind = if r.f() < 0.15 { "fur" } else { &kinds[k] };
            let call = grown::made_up(&mut r, kind, if kind == "fur" { if worn == FUR { ", on='Coat', length=.02, thick=1" } else { ", on='Skin', length=.05, thick=.1" } } else { "" });
            let Some(x) = made(&format!("f = Figure('H')\n{body}\n{call}\nf.done()\n")) else { println!("no: {call}"); continue };
            println!("{call}");
            n += grown::all_of_c(&call, &x.figures[0]) + grown::grown(&bodies[0], &x.figures[0].grooms, true);
            some += 1;
        }
        n += grown::grown(&bodies[0], &grown::all_of(&bodies[0]), true);
    }
    println!("{n} answers of {some} grooms, {:?} s", grown::TOOK.lock().unwrap());
    assert!(n > 10_000_000 && some > 50);
}

/// Fur and manes on beasts of every kind.
#[test]
fn fur_on_beasts() {
    let (mut n, mut r) = (0, Rng(4));
    for (i, k) in relay_art::rig::beast::kinds::KINDS.iter().enumerate().take(many(99)) {
        let body = format!("f.beast('{}', tris=9000)", k.name);
        let bodies = hair::bodies(&format!("f = Figure('H')\n{body}\n{}f.done()\n", if i % 2 == 0 { "f.face('ears_back')\n" } else { "" }));
        for (j, what) in ["fur", "mane", "fur"].into_iter().enumerate() {
            let call = if j < 2 { format!("f.groom('{what}', thick=.2)") } else { grown::made_up(&mut r, what, "") };
            let Some(x) = made(&format!("f = Figure('H')\n{body}\n{call}\nf.done()\n")) else { println!("no: {body} {call}"); continue };
            println!("{} {call}", k.name);
            n += grown::all_of_c(&call, &x.figures[0]) + grown::grown(&bodies[0], &x.figures[0].grooms, true);
        }
    }
    println!("{n} answers, {:?} s", grown::TOOK.lock().unwrap());
    assert!(n > 10_000_000);
}
