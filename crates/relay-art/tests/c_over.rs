//! What lies over a body and what comes through it in C (`c/over`) beside `src/rig`: panel, cover, rings, look, poke, cross, pend, advice and
//! broken, bit for bit.
//! TIMES=n for how often each made-up thing is asked, ONLY=word for the figures with that word.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod mesh;
#[path = "c_rig/both.rs"]
#[allow(dead_code)]
mod rig;
#[path = "c_motion/both.rs"]
#[allow(dead_code)]
mod motion;
#[path = "c_over/both.rs"]
mod both;

use motion::Rng;
use relay_art::engine::Engine;
use relay_art::rig::Figure;

pub fn times(n: usize) -> usize { std::env::var("TIMES").map_or(n, |t| t.parse().unwrap()) }
fn only(what: &str) -> bool { std::env::var("ONLY").is_ok_and(|o| !what.contains(&o)) }
const MAN: &str = "f.human(masc=.9, height=1.8, tris=8000)";
const WOMAN: &str = "f.human(masc=0, height=1.65, tris=6000)";
/// The bodies of a recipe as one builds them, not painted.
fn made(e: &Engine, src: &str) -> Vec<Figure> {
    let r = e.recipe("t.star", src).unwrap_or_else(|x| panic!("{src}: {x}"));
    let mut r = (*r).clone();
    r.figures.iter_mut().for_each(|f| f.texture = None);
    e.figures(None, &r, &[]).unwrap_or_else(|x| panic!("{src}: {x}")).into_iter().map(|f| (*f.figure).clone()).collect()
}
fn one(e: &Engine, of: &str) -> Figure { made(e, &format!("f = Figure('SK_One')\n{of}")).remove(0) }

/// Panels and cords of the recipes and tests, and others, on two bodies, on nothing and on what is worn.
#[test]
fn panels() {
    let (e, mut r, mut n, mut said) = (Engine::default(), Rng(41), 0, Default::default());
    let lines = [
        "f.panel('Bodice', 'White', ['spine_05:.1@0', 'spine_04:.7@38!', 'spine_03:.5@44', 'spine_02:.4@40!', 'spine_02:.2@0', 'spine_02:.4@-40!', 'spine_03:.5@-44', 'spine_04:.7@-38!'], trim='Gold', layers=2, step=.02)",
        "f.panel('Hip', 'White', ['pelvis:.6@50!', 'pelvis:.3@95', 'thigh_l:.2@100', 'thigh_l:.42@70!', 'thigh_l:.15@30'], trim='Gold', both=True)",
        "f.cord('Gold', ['spine_04@30', 'spine_02@34', 'pelvis@30'], wide=.004)", "f.cord('Red', f.ring('upperarm_l:.6', both=True), wide=.02)",
        "f.panel('Band', 'White', f.ring('lowerarm_l:.5') + f.ring('lowerarm_l:.8'), rim=.004)", "f.panel('Bad', 'White', f.ring('lowerarm_l:.5') + f.ring('thigh_l:.8'))",
        "f.panel('Thin', 'White', ['spine_04:.5@0', 'spine_04:.4@10', 'spine_04:.3@0'], rim=.03, inset=.02)", "f.panel('Stiff', 'White', ['pelvis:.6@0', 'pelvis:.3@35', 'pelvis:-.2@0', 'pelvis:.3@-35'], stiff=1, thick=.006, fine=.004)",
    ];
    for of in [MAN, WOMAN] {
        let f = one(&e, &format!("{of}\nf.done()"));
        for l in lines {
            let recipe = e.recipe("t.star", &format!("f = Figure('SK_One')\n{of}\n{l}\nf.done()")).unwrap_or_else(|x| panic!("{l}: {x}"));
            for p in &recipe.figures[0].panels { n += both::panel(l, p, &f, &mut r, times(3), &mut said) }
        }
    }
    let recipe = e.recipe("saint.star", &std::fs::read_to_string("recipes/saint.star").unwrap()).unwrap();
    let f = one(&e, "f.human(height=1.78, masc=0, muscle=.4, weight=.25, shoulders=.84, hips=.86, head=.8, neck=.3, arms=1.05, legs=1.09, tris=20000)\nf.done()");
    for p in recipe.figures[0].panels.iter().filter(|p| p.on.is_none()) { n += both::panel(&format!("saint {}", p.name), p, &f, &mut r, 1, &mut said) }
    println!("panels: {n} the same, {said:?}");
    assert!(n > 100_000);
}
/// Dressed bodies: what is seen of them, what comes through, what falls and hangs.
fn dressed() -> &'static Vec<(String, Figure)> {
    static ALL: std::sync::OnceLock<Vec<(String, Figure)>> = std::sync::OnceLock::new();
    ALL.get_or_init(|| {
        const CLIPS: &str = "f.done()\nf.clip('Idle', loop=True).idle(1)\nf.clip('Walk', loop=True).walk(1.4)\nf.clip('Cut').strike('slash')\nf.clip('Jump').jump(high=.5)";
        const SIT: &str = "f.done()\nc = f.clip('Sit', 1.2)\nc.scene({'bench': solid.box((1.2, .45, .46), at=(0, .25, .23))})\nc.key(0, 'thigh_l', rot=(-70, 0, 0))\nc.key(0, 'thigh_r', rot=(-60, 0, 0))\nc.key(1, 'pelvis', rot=(10, 0, 30))\nf.clip('Run', loop=True).walk(4)";
        let shawl = "f.add(cloth.hang(.42, along=['upperarm_l:.5+0,-.06,0', 'upperarm_l:.1', 'spine_05@150', 'neck_01@180', 'spine_05@-150', 'upperarm_r:.1', 'upperarm_r:.5+0,-.06,0'], on=f, w=1.5, step=.03), 'Wool')";
        let all = [
            format!("f.human(masc=.9, weight=1.3, tris=8000)\nf.add(cloth.wear('shirt', on=f, step=.025), 'Cotton')\nf.add(cloth.wear('trousers', on=f, step=.025), 'Wool')\nf.shoes('boot', 'Leather')\n{CLIPS}"),
            format!("{WOMAN}\nf.add(cloth.wear('dress', on=f, step=.026), 'Cotton')\nf.add(cloth.wear('shawl', on=f), 'Wool')\nf.gloves('fitted', 'Glove')\n{CLIPS}"),
            format!("{MAN}\nf.armor(['pauldron', 'poleyn', 'gauntlet', 'breastplate', 'cuisse'], 'Steel')\n{CLIPS}"),
            format!("{MAN}\nf.wear('Suit', ['spine', 'pelvis', 'clavicle', 'upperarm', 'lowerarm', 'thigh'], out=.006)\nf.armor('belt', 'Leather')\nf.add(forge.scabbard(forge.sword()), at='pelvis@95')\nf.add(forge.pouch(), at='pelvis@-60')\nf.add(forge.flask(), at='pelvis@150')\n{SIT}"),
            format!("f.human(masc=.6, height=1.1, tris=5000)\nf.wear('Suit', ['spine', 'pelvis', 'thigh'], out=.004)\n{shawl}\n{CLIPS}"),
            format!("{MAN}\nf.add(cloth.wear('coat', on=f, step=.03, open=.12), 'Wool')\nf.add(cloth.cape(1.1, on=f), 'Wool')\n{SIT}"),
        ];
        // Kept from one run to the next: most of their time is cloth that falls.
        let e = Engine::new(relay_art::cache::Cache::new(256 << 20, Some(concat!(env!("CARGO_MANIFEST_DIR"), "/target/against/over-figures").into())));
        all.into_iter().filter(|a| !only(a)).map(|a| { let f = one(&e, &a); (a, f) }).collect()
    })
}
#[test]
fn covers() {
    let (mut r, mut said, mut n) = (Rng(42), Default::default(), 0);
    for (what, f) in dressed() { n += both::covers(what, f, &mut r, times(2), &mut said) }
    println!("covers: {n} the same, {said:?}");
    assert!(n > 10_000);
}
#[test]
fn straps() {
    let (mut r, mut said, mut n) = (Rng(43), Default::default(), 0);
    for (what, f) in dressed() { n += both::straps(what, f, &mut r, times(3), &mut said) }
    println!("straps: {n} the same, {said:?}");
    assert!(n > 10_000);
}
#[test]
fn rings() {
    let (e, mut r, mut n) = (Engine::default(), Rng(44), both::names(&mut Rng(1)));
    let f = one(&e, &format!("{MAN}\nf.done()"));
    for w in ["f.wear('Mail', ['spine', 'pelvis', 'upperarm:.6'], out=.005)", "f.wear('Mail', ['head', 'neck'], out=.012)", "f.wear('Mail', ['thigh_l:.5'], out=.003, soft=0)"] {
        let g = e.recipe("t.star", &format!("f = Figure('SK_One')\n{MAN}\n{w}\nf.done()")).unwrap_or_else(|x| panic!("{w}: {x}"));
        n += both::rings(w, &g.figures[0].clothes[0], &f, &mut r, times(4));
    }
    println!("rings: {n} the same");
    assert!(n > 10_000);
}
#[test]
fn looks() {
    let (mut r, mut said, mut n) = (Rng(45), Default::default(), 0);
    for (what, f) in dressed() { n += both::looks(what, f, &mut r, times(3), &mut said) }
    println!("looks: {n} the same, {said:?}");
    assert!(n > 10_000);
}
#[test]
fn pokes() {
    let (mut r, mut said, mut n) = (Rng(46), Default::default(), 0);
    for (what, f) in dressed() { n += both::pokes(what, f, &mut r, times(2), &mut said) }
    println!("pokes: {n} the same, {said:?}");
    assert!(n > 10);
}
#[test]
fn crossings() {
    let (mut r, mut said, mut n) = (Rng(47), Default::default(), both::shawls(&mut Rng(2), times(4000)));
    for (what, f) in dressed() { n += both::crossings(what, f, &mut r, times(2), &mut said) }
    println!("crossings: {n} the same, {said:?}");
    assert!(n > 1000);
}
#[test]
fn hangs() {
    let (mut r, mut said, mut n) = (Rng(48), Default::default(), 0);
    for (what, f) in dressed() { n += both::hangs(what, f, &mut r, times(2), &mut said) }
    let on: Vec<_> = dressed().iter().filter_map(|(what, f)| Some((format!("one on another: {what}"), both::hung_on(f)?))).collect();
    for (what, f) in &on { n += both::hangs(what, f, &mut r, times(3), &mut said) }
    assert!(!on.is_empty(), "nothing hangs on another");
    println!("hangs: {n} the same, {said:?}");
    assert!(n > 100);
}
#[test]
fn breaks() {
    let (mut r, mut said, mut n) = (Rng(49), Default::default(), 0);
    for (what, f) in dressed() { n += both::breaks(what, f, &mut r, times(2), &mut said) }
    println!("breaks: {n} the same, {said:?}");
    assert!(n > 10_000);
}
/// Findings put with others, and in their order.
#[test]
fn joins() { println!("joins: {} the same", both::joins(&mut Rng(50), times(3000))) }
