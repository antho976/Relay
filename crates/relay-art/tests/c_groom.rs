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
#[path = "c_groom/strips.rs"]
mod strips;
#[path = "c_groom/calls.rs"]
mod calls;
#[path = "c_groom/sways.rs"]
mod sways;
#[path = "c_groom/nears.rs"]
mod nears;
#[path = "c_groom/spent.rs"]
mod spent;

use rig::Rng;

#[test]
fn styles_and_words() { let n = grown::styles(&mut Rng(1)); println!("{n} answers"); assert!(n > 50_000) }

fn made(texts: &str) -> Option<std::sync::Arc<relay_art::recipe::Recipe>> { relay_art::engine::Engine::default().recipe("t.star", texts).ok() }
fn from() -> usize { std::env::var("FROM").ok().and_then(|x| x.parse().ok()).unwrap_or(0) }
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
        let worn = [HAT, "f.wear('Suit', ['neck_01:.6', 'spine', 'pelvis', 'clavicle', 'upperarm'], out=.012)", "", FUR, "f.face('smile')\nf.face('blink')"][i % 5];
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

/// What a recipe's grooms are, by the Rust, and its body.
type Haired = (std::sync::Arc<relay_art::rig::Figure>, Vec<std::sync::Arc<relay_art::groom::Groom>>);
fn rust_grooms(text: &str) -> Option<Haired> {
    let b = hair::may_be(text).map_err(|e| println!("no: {e}")).ok()?.remove(0);
    let r = b.recipe.figures[0].clone();
    let g = grown::all_of(&b).iter().filter_map(|g| relay_art::groom::make::grow(g, &b.f, &b.bare, r.human.as_deref(), r.beast.as_deref()).ok()).map(std::sync::Arc::new).collect();
    Some((b.f, g))
}
/// Strips for a game of every kind of hair.
#[test]
fn strips_of_every_kind() {
    let mut n = 0;
    for (i, kind) in grown::kinds().iter().enumerate().skip(from()).take(many(99)) {
        if kind == "fur" { continue }
        let Some((body, grooms)) = rust_grooms(&format!("f = Figure('H')\nf.human(tris=9000{})\nf.face('smile')\nf.face('blink')\nf.groom('{kind}')\nf.done()\n", if i % 4 == 0 { "" } else { ", brows=False" })) else { continue };
        for g in &grooms { n += strips::steps(&format!("{kind}: {}", g.kind), g) }
        println!("{kind}: steps {n}");
        n += strips::file(kind, &body, &grooms, if i % 4 == 3 { 1 } else { 6 });
        n += strips::whole(kind, &body, &grooms, &[0.4, 0.1], None, if i % 6 == 5 { 1 } else { 6 });
    }
    println!("{n} answers, {:?} s", strips::TOOK.lock().unwrap());
    assert!(n > 10_000_000);
}
/// The coats and manes of beasts: layers of their skin, and strips over it.
#[test]
fn coats_for_a_game() {
    let (mut n, mut r) = (0, Rng(5));
    for (i, k) in relay_art::rig::beast::kinds::KINDS.iter().enumerate().skip(from()).take(many(99)) {
        let call = [", length=.05", "", ", tris=9000", ", length=.012, curl=.5"][i % 4];
        let text = format!("f = Figure('H')\nf.beast('{}', tris=9000)\nf.face('ears_back')\nf.groom('fur', thick=.15{call})\nf.done()\n", k.name);
        let Some((body, grooms)) = rust_grooms(&text) else { continue };
        if i % 5 == 0 { for g in &grooms { n += strips::steps(&format!("{}: {}", k.name, g.kind), g) } }
        // Some in colours of their own, as a painted one has them.
        let painted: Vec<_> = grooms.iter().map(|g| { let mut g = (**g).clone(); if i % 3 != 1 { g.tones = g.roots.iter().map(|x| [0.1 + 0.5 * (x.at[1] * 3.).sin().abs(), 0.2 + 0.1 * r.f(), 0.08]).collect() } std::sync::Arc::new(g) }).collect();
        n += strips::file(k.name, &body, &painted, if i % 4 == 3 { 1 } else { 6 });
        n += strips::whole(k.name, &body, &painted, &[0.5, 0.2, 0.05], (i % 3 == 0).then_some(60_000), if i % 6 == 5 { 1 } else { 6 });
    }
    println!("{n} answers, {:?} s", strips::TOOK.lock().unwrap());
    assert!(n > 10_000_000);
}
/// Calls of groom() with any words, some with others of the same material, for few and many triangles.
#[test]
fn strips_made_up() {
    let (mut n, mut r, mut some) = (0, Rng(6), 0);
    let kinds = grown::kinds();
    for i in 0..many(30) {
        let k = kinds[r.below(kinds.len() - 1)].clone();
        let tris = ["", ", tris=400", ", tris=9000", "", ", tris=60000"][i % 5];
        let calls = [grown::made_up(&mut r, &k, tris), if i % 3 == 0 { grown::made_up(&mut r, "beard", ", mat='Hair'") } else { String::new() }].join("\n");
        let text = format!("f = Figure('H')\nf.human({})\n{}{calls}\nf.done()\n", ["tris=9000", "'dwarf', tris=9000", "masc=.1, tris=9000"][i % 3], ["", "f.face('smile')\n"][i % 2]);
        println!("{calls}");
        let Some((body, grooms)) = rust_grooms(&text) else { continue };
        if i % 6 == 1 { for g in &grooms { n += strips::steps(&g.kind, g) } }
        n += strips::file(&k, &body, &grooms, if i % 4 == 3 { 1 } else { 6 });
        n += strips::whole(&k, &body, &grooms, [&[0.5, 0.25, 0.1][..], &[], &[0.01]][i % 3], [None, Some(20_000), Some(3000)][i % 3], if i % 6 == 5 { 1 } else { 6 });
        some += 1;
    }
    println!("{n} answers of {some}, {:?} s", strips::TOOK.lock().unwrap());
    assert!(n > 10_000_000 && some > 15);
}
/// Long hair of every kind in clips, with a hat, a shirt, in the wind.
#[test]
fn hair_that_swings() {
    let mut n = 0;
    for (i, (kind, more, clip)) in [("long", "", "walk(1.2)"), ("ponytail", ", bones=9", "walk(2)"), ("braids", ", wind=(3, 0, 0)", "walk(1.1)"), ("wavy", ", float=True", "idle()"), ("dreads", "", "walk(2)"), ("bob", "", "walk(1.2)"), ("pigtails", ", swing=.5", "walk(1)"), ("buzz", "", "walk(1)")].into_iter().enumerate().skip(from()).take(many(99)) {
        let worn = ["", HAT, "f.wear('Suit', ['neck_01:.6', 'spine', 'pelvis', 'clavicle', 'upperarm'], out=.012)"][i % 3];
        let text = format!("f = Figure('H')\nf.human(tris=9000)\n{worn}\nf.groom('{kind}', thick=.1{more})\nf.clip('Walk', loop=True).{clip}\nf.clip('Nod', loop=False).idle()\nf.done()\n");
        let b = hair::bodies(&text).remove(0);
        let r = b.recipe.figures[0].clone();
        let mut f = (*b.f).clone();
        f.grooms = grown::all_of(&b).iter().filter_map(|g| relay_art::groom::make::grow(g, &b.f, &b.bare, r.human.as_deref(), None).ok()).map(std::sync::Arc::new).collect();
        // Its own bones as they were before any of its hair swung.
        let from = b.f.joints.iter().position(|j| j.name.contains("groom") || j.name.starts_with(kind)).unwrap_or(f.joints.len());
        f.joints.truncate(from);
        for c in &mut f.clips { for p in &mut c.frames { p.truncate(from) } }
        f.bare = Some(b.bare.clone());
        n += sways::compare(kind, &f);
    }
    println!("{n} answers");
    assert!(n > 100_000);
}
/// `groom()` and `hair()` as a recipe says them, and what is told of wrong ones.
#[test]
fn calls_of_hair_say_the_same() {
    let n = calls::same(std::env::var("MANY").map_or(6000, |x| x.parse().unwrap()));
    println!("{} good, {} wrong", n[0], n[1]);
    assert!(n[0] > 1500 && n[1] > 1500);
}

/// Hair that is there: known again under other clothes, on a figure read from its file, handed to a picture and a paint.
#[test]
fn hair_that_is_there() {
    let mut n = nears::pictures(&mut Rng(9));
    let faces = "f.face('smile')\nf.face('blink')\n";
    for (i, (body, a, c)) in [("f.human(tris=9000)", "f.plate('poleyn', 'Steel', out=.004)\n", "f.plate('poleyn', 'Steel', out=.006)\n"), ("f.human('dwarf', tris=9000)", "", "f.helmet('sallet', 'Steel')\n"), ("f.human(masc=0, tris=9000)", faces, faces), ("f.human(tris=9000)", HAT, "")].into_iter().enumerate().take(many(9)) {
        let of = |worn: &str| hair::bodies(&format!("f = Figure('H')\n{body}\n{worn}\nf.done()\n")).remove(0);
        let (one, other) = (of(a), of(c));
        let r = made(&format!("f = Figure('H')\n{body}\nf.groom('{}', thick=.1)\nf.groom('beard', thick=.1, look=[.3, .2, .1])\nf.done()\n", ["crop", "braid", "long", "afro"][i])).or_else(|| made(&format!("f = Figure('H')\n{body}\nf.groom('crop', thick=.1)\nf.done()\n"))).unwrap();
        let all = relay_art::groom::all_of(&r.figures[0]);
        println!("{body}: {} grooms", all.len());
        n += nears::known(&one, &other, &all);
    }
    println!("{n} answers");
    assert!(n > 100_000);
}

/// Not a comparison: the time and memory of one of the two, by itself.
#[test]
fn time_and_memory() {
    let Ok(kinds) = std::env::var("KIND") else { return };
    let body = hair::bodies("f = Figure('H')\nf.human(tris=9000, brows=False)\nf.done()\n").remove(0);
    grown::lore();
    for kind in kinds.split(' ') {
        let r = made(&format!("f = Figure('H')\nf.human(tris=9000, brows=False)\nf.groom('{kind}')\nf.done()\n")).unwrap();
        for who in ["rust", "c"] { spent::one(&body, &r.figures[0].grooms[0], who) }
    }
}
/// All the hair the repository's tests ask for, on the usual person; and all of its figures with what grows on them by itself.
#[test]
fn hair_of_the_repository() {
    let mut calls = std::collections::BTreeSet::new();
    for dir in ["tests", "src", "src/rig", "src/groom", "src/render", "src/review", "src/tex"] {
        for file in std::fs::read_dir(dir).unwrap().flatten().filter(|f| f.path().extension().is_some_and(|x| x == "rs") && !f.file_name().to_string_lossy().starts_with("c_")) {
            let text = std::fs::read_to_string(file.path()).unwrap().replace("{{", "\u{1}").replace("}}", "\u{2}");
            for (at, _) in text.match_indices("f.groom('").chain(text.match_indices("f.hair('")) {
                let mut deep = 0;
                let Some(end) = text[at..].char_indices().find(|(_, c)| { deep += (*c == '(') as i32 - (*c == ')') as i32; *c == ')' && deep == 0 }) else { continue };
                let call = &text[at..at + end.0 + 1];
                if !call.contains(['{', '"', '\\', '\n']) { calls.insert(call.replace('\u{1}', "{").replace('\u{2}', "}")); }
            }
        }
    }
    let body = hair::bodies("f = Figure('H')\nf.human(tris=9000, brows=False)\nf.done()\n").remove(0);
    let (mut n, mut some) = (0, 0);
    for c in &calls {
        let Some(x) = made(&format!("f = Figure('H')\nf.human(tris=9000, brows=False)\n{c}\nf.done()\n")) else { println!("no: {c}"); continue };
        let all = relay_art::groom::all_of(&x.figures[0]);
        n += grown::grown(&body, &all, true);
        some += all.len();
    }
    for file in ["recipes/saint.star", "tests/c_motion/bodies.star"] {
        let e = relay_art::engine::Engine::default();
        let whole = e.recipe(file, &std::fs::read_to_string(file).unwrap()).unwrap_or_else(|x| panic!("{x}"));
        let mut own = (*whole).clone();
        for f in &mut own.figures { f.shoes.clear(); f.gloves.clear(); f.clothes.clear(); f.grooms.clear(); f.texture = None }
        for made in e.figures(None, &std::sync::Arc::new(own), &[]).unwrap_or_else(|x| panic!("{x}")) {
            let mut f = made.figure.in_strands();
            let bare = f.bare.clone().unwrap_or_else(|| { let mut b = f.clone(); b.grooms = Vec::new(); std::sync::Arc::new(b) });
            f.grooms = Vec::new();
            let all = relay_art::groom::all_of(whole.figures.iter().find(|x| x.name == f.name).unwrap());
            println!("{file}: {}, {} grooms", f.name, all.len());
            n += grown::grown(&hair::Body { what: f.name.clone(), recipe: whole.clone(), f: std::sync::Arc::new(f), bare }, &all, true);
            some += all.len();
        }
    }
    println!("{n} answers of {some} grooms from {} calls", calls.len());
    assert!(some > 15);
}
