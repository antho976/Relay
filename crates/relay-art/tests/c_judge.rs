//! What is wrong with a rig and with a clip in C (`c/judge`) beside src/rig's check, neck, names, motion (its measuring) and act's `soon` and
//! `take`, word for word and bit for bit. TIMES=n for how often, ONLY=word for the bodies with that word, RIG=file.star for whose recipe.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod mesh;
#[path = "c_rig/both.rs"]
#[allow(dead_code)]
mod rig;
#[path = "c_motion/both.rs"]
#[allow(dead_code)]
mod motion;
#[allow(unused_imports)]
use rig as rigs;
#[path = "c_dress/both.rs"]
#[allow(dead_code)]
mod both;
#[path = "c_dress/swings.rs"]
#[allow(dead_code)]
mod swings;
#[path = "c_dress/armour.rs"]
#[allow(dead_code)]
mod armour;
#[path = "c_judge/both.rs"]
mod judge;

use motion::Rng;
use relay_art::engine::Engine;
use relay_art::rig::Figure;

pub fn times(n: usize) -> usize { std::env::var("TIMES").map_or(n, |t| t.parse().unwrap()) }
fn recipe(e: &Engine, src: &str) -> relay_art::recipe::Recipe { (*e.recipe("t.star", src).unwrap_or_else(|x| panic!("{src}: {x}"))).clone() }
/// Bodies with what they wear and do, not painted; most of their time is cloth that falls, so they are kept from one run to the next.
fn dressed() -> &'static Vec<(String, Figure)> {
    static ALL: std::sync::OnceLock<Vec<(String, Figure)>> = std::sync::OnceLock::new();
    ALL.get_or_init(|| {
        const CLIPS: &str = "f.done()\nf.clip('Idle', loop=True).idle(1)\nf.clip('Walk', loop=True).walk(1.4)\nf.clip('Cut').strike('slash')\nf.clip('Jump').jump(high=.5)";
        let all = [
            format!("f.human(masc=.9, weight=1.3, tris=8000)\nf.add(cloth.wear('shirt', on=f, step=.025), 'Cotton')\nf.add(cloth.wear('trousers', on=f, step=.025), 'Wool')\nf.shoes('boot', 'Leather')\n{CLIPS}"),
            format!("f.human(masc=.9, height=1.8, tris=8000)\nf.armor(['pauldron', 'poleyn', 'gauntlet', 'breastplate', 'cuisse'], 'Steel')\n{CLIPS}"),
            format!("f.human(tris=5000, masc=0, weight=1.6)\nf.gloves('fitted', 'Glove')\n{CLIPS}\nf.clip('Fall', 2).ragdoll(start=.4)\nf.clip('Stand', 1).key(0, 'upperarm_l', rot=(0, 0, 40))"),
        ];
        let e = Engine::new(relay_art::cache::Cache::new(256 << 20, Some(concat!(env!("CARGO_MANIFEST_DIR"), "/target/against/over-figures").into())));
        let mut out: Vec<(String, Figure)> = Vec::new();
        for a in all {
            let mut r = recipe(&e, &format!("f = Figure('SK_One')\n{a}"));
            r.figures.iter_mut().for_each(|f| f.texture = None);
            for m in e.figures(None, &r, &[]).unwrap_or_else(|x| panic!("{a}: {x}")) { out.push((a.lines().nth(1).unwrap().into(), (*m.figure).clone())) }
        }
        out.extend(motion::bodies().iter().map(|(n, f)| (n.clone(), (**f).clone())));
        out.retain(|(n, _)| std::env::var("ONLY").map_or(true, |o| n.contains(&o)));
        out
    })
}
fn each(seed: u32, least: usize, name: &str, mut one: impl FnMut(&str, &Figure, &mut Rng, &mut judge::Said) -> usize) {
    let (mut r, mut said, mut n) = (Rng(seed), Default::default(), 0);
    for (what, f) in dressed() { n += one(what, f, &mut r, &mut said) }
    println!("{name}: {n} the same, {said:?}");
    assert!(n > least);
}
#[test]
fn figures() { each(71, 50, "figures", |what, f, r, said| judge::figures(what, f, r, times(12), said)) }
#[test]
fn clips() { each(72, 50, "clips", |what, f, r, said| judge::clips(what, f, r, times(1), said)); println!("seconds, Rust and C: {:.1?}", judge::TOOK.lock().unwrap()) }
#[test]
fn tracks() { each(73, 20, "tracks", |what, f, r, said| judge::tracks(what, f, r, times(6), said)) }
#[test]
fn takes() {
    let (mut r, mut said, mut n) = (Rng(74), Default::default(), 0);
    let all = dressed();
    for (i, (a, f)) in all.iter().enumerate() { for k in 0..times(3) { let (b, from) = &all[(i + k * 5 + 1) % all.len()]; n += judge::takes(&format!("{b} on {a}"), f, from, &mut r, &mut said) } }
    println!("takes: {n} the same, {said:?}");
    assert!(n > 50);
}
/// Recipes with their names taken out, as they are and with other names in them.
#[test]
fn names() {
    let (e, mut r, mut said, mut n) = (Engine::default(), Rng(75), Default::default(), 0);
    let mut all = Vec::new();
    for f in ["robots", "saint", "acting", "physics", "flesh"] { all.extend((*e.recipe(&format!("{f}.star"), &std::fs::read_to_string(format!("recipes/{f}.star")).unwrap()).unwrap_or_else(|x| panic!("{f}: {x}"))).clone().figures) }
    all.extend(recipe(&e, "f = Figure('A')\nf.human(tris=8000)\nf.wear('Suit', ['spine'], out=.004)\nf.wear('Chainmail', ['spine'], out=.006)\nf.armor(['pauldron'], 'Steel', trim='Silver')\nf.shoes('shoe', 'Steel')\nf.gloves('fitted', 'Glove', trim='Silver')\nf.helmet('sallet', 'Steel')\nf.add(solid.box((.1, .1, .1)), 'Box', at='head')\nf.panel('Hip', 'White', ['pelvis:.6@50!', 'pelvis:.3@95', 'thigh_l:.2@100', 'thigh_l:.42@70!', 'thigh_l:.15@30'], trim='Gold')\nf.done()\nf.clip('Ease', loop=True).idle(.5)\n").figures);
    for f in &all { n += judge::names(f, &mut r, times(6), &mut said) }
    println!("names: {n} the same, {said:?}");
    assert!(n > 100);
}
/// What is told of stand-ins on made bodies: put together, named, painted.
#[test]
fn told() { each(76, 20, "told", |what, f, r, said| judge::told(what, f, r, times(20), said)) }
/// Clips tried on the body alone.
#[test]
fn soon() {
    let (e, mut n, mut said) = (Engine::default(), 0, Default::default());
    const BENCH: &str = "c.scene({'bench': solid.box((1.2, .45, .46), at=(0, .25, .23))})";
    for (worn, clips) in [
        ("f.wear('Suit', ['spine'], out=.004)", format!("c = f.clip('Sit', .3)\n{BENCH}\nc.go('sit')")),
        ("f.wear('Suit', ['spine'], out=.004)", "c = f.clip('Sit')\nc.scene({'far': solid.box((.2, .2, .2), at=(4, 4, .1))})\nc.go('sit')".into()),
        ("f.wear('Suit', ['spine'], out=.004)", format!("c = f.clip('Cut', .2)\n{BENCH}\nc.strike('slash')")),
        ("f.wear('Suit', ['spine'], out=.004)", format!("c = f.clip('Cut', 4)\n{BENCH}\nc.strike('slash')")),
        ("f.wear('Suit', ['spine'], out=.004)", "f.clip('Cut', .2).strike('slash')".into()),
        ("f.wear('Suit', ['spine'], out=.004)", format!("c = f.clip('Cut')\n{BENCH}\nc.strike('slash')")),
        ("f.wear('Suit', ['spine'], out=.004)", "f.clip('Sit').go('sit')".into()),
        ("f.wear('Suit', ['spine'], out=.004)", "c = f.clip('Sit')\nc.scene({'high': solid.box((1.2, .45, 1.4), at=(0, .25, .7))})\nc.go('sit')".into()),
        ("f.wear('Suit', ['spine'], out=.004)", "c = f.clip('Sit')\nc.scene({'aside': solid.box((.4, .4, .46), at=(.45, .3, .23))})\nc.go('sit')".into()),
        ("", format!("c = f.clip('Sit', .3)\n{BENCH}\nc.go('sit')")),
        ("f.armor(['pauldron'], 'Steel')\nf.shoes('boot', 'Leather')\nf.gloves('fitted', 'Glove')", format!("f.clip('Idle', 1).idle(1)\nc = f.clip('Sit', .3)\n{BENCH}\nc.go('sit')\nd = f.clip('Two', .1)\nd.scene({{'bench': solid.box((1.2, .45, .46), at=(0, .25, .23))}})\nd.idle(1)")),
    ] {
        match e.recipe("t.star", &format!("f = Figure('A')\nf.human(tris=6000)\n{worn}\nf.done()\n{clips}")) {
            Ok(r) => n += judge::soon(&r.figures[0], &mut said),
            Err(x) => println!("{clips}: {x}"),
        }
    }
    println!("soon: {n} the same, {said:?}");
    assert!(said.keys().any(|k| k.starts_with("go(\"sit\")")), "no clip that cannot sit");
    assert!(n > 5);
}
