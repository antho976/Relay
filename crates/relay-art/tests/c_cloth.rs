//! Cloth in C (`c/cloth`) beside `src/cloth`: patterns, walls, fits, folds and what is worn, on made up ones and on what the repository's
//! recipes make: bit for bit. THREADS=8 for the C on so many.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
#[allow(dead_code)]
mod rigs;
#[path = "c_cloth/both.rs"]
#[allow(dead_code)]
mod both;

#[path = "c_cloth/garments.rs"]
#[allow(dead_code)]
mod garments;

#[path = "c_cloth/folded.rs"]
mod folded;
#[path = "c_cloth/moving.rs"]
mod moving;

use relay_art::engine::Engine;
use relay_art::rig::{globals, Figure};
use rigs::Rng;

#[test]
fn patterns() { let n = both::cuts(&mut Rng(1), 60); println!("{n} numbers"); assert!(n > 100_000) }
#[test]
fn folds_to_spare() { let n = both::slacks(&mut Rng(2), 40); println!("{n} numbers"); assert!(n > 100_000) }
#[test]
fn through_itself() { let n = both::tangled(&mut Rng(3), 24); println!("{n} numbers"); assert!(n > 100_000) }

/// The figures of a recipe, unpainted.
fn figures(e: &Engine, file: &str) -> Vec<std::sync::Arc<Figure>> {
    let text = std::fs::read_to_string(format!("recipes/{file}")).expect("a recipe");
    let mut r = (*e.recipe(file, &text).unwrap_or_else(|e| panic!("{file}: {e}"))).clone();
    for f in &mut r.figures { f.texture = None }
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}")).into_iter().map(|m| m.figure).collect()
}

/// What bodies are to cloth, and how it is cut to them.
#[test]
fn bodies() {
    let (e, mut r, mut n) = (Engine::default(), Rng(4), 0);
    for file in std::env::var("CLOTH").unwrap_or("acting.star,physics.star".into()).split(',') {
        for f in figures(&e, file) {
            let g = globals(&f.joints, &f.rest());
            let names: Vec<String> = f.joints.iter().map(|j| relay_art::rig::moved::plain(&j.name)).collect();
            let bone = |n: &str| names.iter().position(|x| x == n).map(|i| relay_art::cloth::solve::wide(g[i].t));
            let limb = |of: [&str; 3]| -> Vec<[[f64; 3]; 3]> { ["l", "r"].iter().filter_map(|s| Some([bone(&format!("{}_{s}", of[0]))?, bone(&format!("{}_{s}", of[1]))?, bone(&format!("{}_{s}", of[2]))?])).collect() };
            let what = format!("{file}, {}", f.name);
            n += both::wall(&what, &f.mesh, &mut r, 3000);
            n += both::fits(&what, &f.mesh, &limb(["upperarm", "lowerarm", "hand"]), &limb(["thigh", "calf", "foot"]), &mut r);
        }
    }
    println!("{n} answers");
    assert!(n > 10_000);
}

/// Bodies clothes are cut to: grown, broad and slight, a child, one with arms down.
const BODIES: [&str; 4] = ["f.human(masc=.3, height=1.75, tris=8000)", "f.human(masc=1, height=1.9, tris=8000)", "f.human(masc=0, height=1.6, tris=6000)", "f.human(masc=.5, height=1.2, tris=6000)"];
/// All that is worn, hung and wound, with every word it can be given.
const GARMENTS: &[&str] = &[
    "cloth.wear('shirt', on=f, step=.02)", "cloth.wear('shirt', on=f, step=.016, sleeve=.52, plain=True)", "cloth.wear('shirt', on=f, step=.02, fit='baggy', folds=2)", "cloth.wear('shirt', on=f, step=.02, fit='tight')",
    "cloth.wear('tshirt', on=f, step=.018)", "cloth.wear('tshirt', on=f, step=.018, neck=.8, ease=.02)", "cloth.wear('jacket', on=f, step=.02)", "cloth.wear('jacket', on=f, step=.02, hood='up')",
    "cloth.wear('coat', on=f, step=.022, open=.12, fit='loose')", "cloth.wear('coat', on=f, step=.022, torn=.04)", "cloth.wear('vest', on=f, step=.018)", "cloth.wear('dress', on=f, step=.02)", "cloth.wear('dress', on=f, step=.022, sleeve=.9, leg=.9, skirt=.45)",
    "cloth.wear('trousers', on=f, step=.018)", "cloth.wear('trousers', on=f, step=.02, fit='loose')", "cloth.wear('shorts', on=f, step=.018)", "cloth.wear('skirt', on=f, step=.02)", "cloth.wear('kilt', on=f, step=.02, torn=.03)", "cloth.wear('cowl', on=f, step=.022)", "cloth.wear('cowl', on=f, step=.022, torn=.05)",
    "cloth.wear('tshirt', on=f, step=.018, pieces={'front': [(0, 0), (.5, 0), (.45, .6), (.05, .6)], 'sleeve': [(0, 0), (.4, 0), (.4, .2), (0, .2)]})", "cloth.wear('tshirt', on=f, step=.02, cuts=[('hem', (0, 0, 1.0), (0, .1, -1))])", "cloth.wear('shirt', on=f, step=.02, cuts=[('cuff', 'lowerarm_l', (1, 0, 0))])",
    "cloth.wear('apron', on=f)", "cloth.wear('shawl', on=f)", "cloth.wear('neckcloth', on=f)", "cloth.wear('neckerchief', on=f)",
    "cloth.hang(.42, along=['upperarm_l:.5+0,-.06,0', 'upperarm_l:.1', 'spine_05@150', 'neck_01@180', 'spine_05@-150', 'upperarm_r:.1', 'upperarm_r:.5+0,-.06,0'], on=f, w=1.5, fabric='wool')",
    "cloth.hang(.4, along=['head+0,-.12,.05', 'spine_03+0,-.1,0'], on=f, step=.03)",
    "cloth.hang(.9, along=['clavicle_l:.6', 'neck_01@180', 'clavicle_r:.6'], on=f, step=.03)", "cloth.scarf(on=f, h=.3, step=.02)", "cloth.scarf(on=f, h=.2, step=.02, folds=2)",
];
/// GARMENTS=coat,hood for those with one of these words in them; BODY=2 for one body.
fn garment(all: usize, each: fn(&str, &relay_art::recipe::Fall) -> usize) {
    let only = |k: &str| std::env::var(k).ok();
    let (e, mut n, mut bad) = (Engine::default(), 0, Vec::new());
    for (b, body) in BODIES.iter().enumerate().take(all) {
        if only("BODY").is_some_and(|x| x != b.to_string()) { continue }
        for g in GARMENTS {
            if only("GARMENTS").is_some_and(|x| !x.split(',').any(|x| g.contains(x))) { continue }
            let text = format!("f = Figure('SK_One')\n{body}\nf.add({g}, 'Cotton')\nf.done()");
            let r = match e.recipe("t.star", &text) { Ok(r) => r, Err(x) => { bad.push(format!("{g}: {x}")); continue } };
            let f = relay_art::cloth::fall_of(&r.figures[0].parts[0].part.shape).expect("cloth");
            let from = std::time::Instant::now();
            let what = format!("{g} on {b}");
            let Ok(k) = std::panic::catch_unwind(|| each(&what, f)) else { bad.push(what); continue };
            println!("{b} {g}: {k} the same, {:.1} s", from.elapsed().as_secs_f32());
            n += k;
        }
    }
    assert!(bad.is_empty(), "{bad:#?}");
    assert!(n > 1000 || only("GARMENTS").is_some());
}
/// Each cut and laid on its body, before it falls.
#[test]
fn laid() { garment(4, garments::cut) }
/// And until it lies still.
#[test]
fn fallen() {
    garment(1, garments::fell);
    let [r, c] = garments::times();
    println!("Rust {r:.1} s, C {c:.1} s");
}
/// Cloth on things: every cut that is no garment, laid, pinned, blown and turned every way a recipe can.
#[test]
fn dropped() {
    const THINGS: &[&str] = &[
        "cloth.rect(.8, .6, on=[b], step=.02)", "cloth.rect(.8, .6, on=[b, c], step=.02, rumple=1, seed=4, floor=0)", "cloth.rect(1, 1, on=[b], step=.012, fabric='silk')", "cloth.rect(.6, .6, floor=0, at=(0, 0, .3), rot=(30, 10, 0), step=.02)", "cloth.rect(.6, .9, pin='top', step=.02, wind=(0, 3, 0), time=1)",
        "cloth.rect(.6, .9, pin='corners', step=.02, slack=.1)", "cloth.rect(.6, .9, pin=[(0, 0), (.3, .9)], step=.025)", "cloth.rect(.6, .9, pin=[(0, 0, 0), 'left'], step=.025)", "cloth.rect(.6, .4, pin='hem', step=.025, lay=lambda u, v: (u, v * .3, 1 + .1 * math.sin(v * 9)))", "cloth.rect(.8, .6, on=[b], step=.02, m=xf(at=(0, 0, .5)))",
        "cloth.rect(1.2, 1.2, on=[b], step=.02, lay=lambda u, v: (u - .6, v - .6, .45 + .02 * math.sin(u * 20)))", "cloth.rect(.5, .5, on=[b], at=(0, 0, .1), step=.02)", "cloth.rect(.5, .5, pin='nothing', step=.02)", "cloth.rect(.8, .6, on=[b], step=.02, layers=False, friction=0, stiff=9, heavy=3)",
        "cloth.sheet([(0, 0), (1, 0), (1, 1), (.3, .8)], on=[b], step=.02)", "cloth.sheet([(0, 0), (1, 0), (1, 1), (0, 1)], holes=[[(.4, .4), (.6, .4), (.6, .6), (.4, .6)]], on=[b], step=.02)", "cloth.sheet([(0, 0), (.6, 0), (.5, .7), (.1, .7)], pin='top', step=.02, lay=lambda u, v: (u, .1 * v, v))", "cloth.sheet([(0, 0), (1, 1), (1, 0), (0, 1)], on=[b], step=.02)",
        "cloth.curtain(1.4, 1, step=.025)", "cloth.curtain(1.4, 1, span=.5, folds=5, step=.025, floor=-.9)", "cloth.pillow(.5, .4, step=.02)", "cloth.pillow(.5, .4, step=.02, fill=1, pucker=.3, on=[b])", "cloth.cushion(.5, .5, .1, step=.02)", "cloth.cushion(.5, .4, .1, r=.1, fill=.6, pucker=.1, step=.02, on=[b], floor=0)", "cloth.pillow(.02, .02, step=.05)",
    ];
    let only = |k: &str| std::env::var(k).ok();
    let (e, mut n, mut bad) = (Engine::default(), 0, Vec::new());
    for g in THINGS {
        if only("GARMENTS").is_some_and(|x| !g.contains(&x)) { continue }
        let text = format!("b = solid.box((.4, .4, .4), at=(0, 0, .2), bev=.01)\nc = solid.ball(.2, at=(.3, 0, .2))\na = Asset('SM_One')\na.add({g}, 'Cotton')\na.done()");
        let r = match e.recipe("t.star", &text) { Ok(r) => r, Err(x) => { println!("{g}: {x}"); continue } };
        let f = relay_art::cloth::fall_of(&r.assets[0].parts[0].shape).expect("cloth");
        match std::panic::catch_unwind(|| garments::fell(g, f)) { Ok(k) => { println!("{g}: {k} the same"); n += k } Err(_) => bad.push(*g) }
    }
    let [r, c] = garments::times();
    println!("{n} the same, Rust {r:.1} s, C {c:.1} s");
    assert!(bad.is_empty(), "{bad:#?}");
}
/// What is made of each once it lies: coarse, and with everything that can go on it.
#[test]
fn made() {
    const WORN: &[&str] = &["'coat', open=.12", "'coat'", "'shirt'", "'shirt', sleeve='rolled'", "'jacket', hood='down'", "'tshirt'", "'vest'", "'dress'", "'trousers'", "'shorts'", "'skirt'", "'kilt'", "'cowl'", "'apron'", "'shawl'", "'neckcloth'", "'neckerchief'",
        "skirt(on=f)", "skirt(.3, on=f, folds='box')", "skirt(on=f, folds='gathered', tiers=2)", "frill('neck', on=f)", "band('upperarm:.5', on=f)", "puff(on=f)", "band(['spine_05@0', 'spine_03@10', 'pelvis@20'], on=f, h=.028)"];
    let only = |k: &str| std::env::var(k).ok();
    let (e, mut n, mut bad) = (Engine::default(), 0, Vec::new());
    for g in WORN {
        if only("GARMENTS").is_some_and(|x| !x.split(',').any(|x| g.contains(x))) { continue }
        let body = BODIES[only("BODY").map_or(0, |b| b.parse().unwrap())];
        let call = if g.starts_with('\'') { format!("wear({g}, on=f, step=.028, time=.4)") } else { g.to_string() };
        let text = format!("f = Figure('SK_One')\n{body}\nf.add(cloth.{call}, 'Cotton')\nf.done()");
        let r = e.recipe("t.star", &text).unwrap_or_else(|x| panic!("{g}: {x}"));
        let relay_art::recipe::Shape::Solid(s) = &r.figures[0].parts[0].part.shape else { panic!() };
        let relay_art::recipe::Solid::Cloth(c) = s.as_ref() else { panic!() };
        match std::panic::catch_unwind(|| garments::made(g, c)) { Ok(k) => { println!("{g}: {k} faces the same"); n += k } Err(_) => bad.push(*g) }
    }
    let [r, c] = garments::times();
    println!("Rust {r:.1} s, C {c:.1} s, {n} faces");
    assert!(bad.is_empty(), "{bad:?}");
}
/// What comes out over a waistband.
#[test]
fn loosened() { garment(1, garments::loosened) }
/// Garments of the Rust's on bodies that step and sit, ropes on a thigh, and points kept clear of a wall that moves.
#[test]
fn sways() {
    let (e, mut n, mut t, mut r) = (Engine::default(), 0, [0.; 2], Rng(9));
    for g in ["'skirt'", "'coat'", "'dress'"] {
        if std::env::var("GARMENTS").is_ok_and(|x| !g.contains(&x)) { continue }
        let text = format!("f = Figure('SK_One')\n{}\nf.add(cloth.wear({g}, on=f, step=.03, time=.3), 'Cotton')\nf.done()", BODIES[0]);
        let made = e.recipe("t.star", &text).unwrap();
        let f = relay_art::cloth::fall_of(&made.figures[0].parts[0].part.shape).expect("cloth");
        let relay_art::recipe::Cut::Wear(w) = &f.cut else { panic!() };
        let body = relay_art::cloth::wear::laid(w, &Default::default()).unwrap().unwrap();
        let g3 = globals(&body.joints, &body.rest());
        let hip = body.joints.iter().position(|j| relay_art::rig::moved::plain(&j.name) == "thigh_l").map(|i| g3[i].t[2]).unwrap();
        let p = relay_art::cloth::fallen(f, &Default::default()).unwrap();
        n += moving::sways(g, &p.pattern, &f.fabric, f.step, &body.mesh.triangulate(), hip, &mut r, &mut t);
    }
    println!("{n} places, Rust {:.2} s, C {:.2} s", t[0], t[1]);
    assert!(n > 100_000);
}

/// Cloth sewn in folds: every fold, hem and place, tiers, heads, bands, puffs and frills on garments.
const SEWN: &[&str] = &[
    "cloth.skirt(on=f)", "cloth.skirt(.6, on=f, folds='box')", "cloth.skirt(.5, on=f, folds='inverted', uneven=1)", "cloth.skirt(.3, on=f, folds='accordion', floor=.5)", "cloth.skirt(1.05, on=f, folds='gathered', flare=1.2)", "cloth.skirt(1.1, on=f, folds='draped', train=.5, slant=.1)",
    "cloth.skirt(.5, on=f, folds='flounce', tiers=4, lap=.5, seed=7)", "cloth.skirt(.5, on=f, folds='flat', slant=-.2)", "cloth.skirt(.5, on=f, folds='knife', tiers=3, cut='scallops', points=20, deep=.03)", "cloth.skirt(.5, on=f, wide=.0004)", "cloth.skirt(.5, on=f, folds='gathered', full=6)",
    "cloth.frill('neck', on=f)", "cloth.frill('neck', on=f, up=True, h=.07, folds='box')", "cloth.frill('neck', on=f, folds='flat', h=.03)", "cloth.frill('cuff', on=f, head=.01, tiers=2)", "cloth.frill('thigh:.3', on=f, h=.1, band=.01, seed=3)", "cloth.frill('thigh:.3', on=f, h=.1, up=True, cut='points')", "cloth.frill('waist', on=f, h=.12, stand=80, uneven=1)",
    "cloth.frill(['spine_05@0', 'spine_03@10', 'pelvis@20'], on=f, h=.05)", "cloth.frill(['neck_01+0,-.1,0', 'spine_03+0,-.2,0', 'pelvis+0,-.2,0'], on=f, h=.05, folds='knife', slant=.02, tiers=2)", "cloth.band('upperarm:.5', on=f, h=.04)", "cloth.band('waist', on=f, h=.05, out=.01)", "cloth.drape('waist', on=f, h=.7, tiers=3)", "cloth.drape('upperarm:.2', on=f, h=.3, cut='scallops', points=5)",
    "cloth.puff(on=f)", "cloth.puff(on=f, bulge=.12, full=3, seed=5)", "cloth.puff(along='thigh:.2', to='thigh:.8', on=f, folds='draped')", "cloth.puff(along='upperarm:.3', to='upperarm:.31', on=f)", "cloth.puff(along='waist', to='thigh:.5', on=f)", "cloth.puff(along='upperarm:.2', to='upperarm:.6', on=f, folds='flat')", "cloth.puff(along='upperarm:.2', to='lowerarm:.4', on=f, folds='knife')",
    "cloth.wear('tshirt', on=f, step=.03, time=.3).frill('hem', h=.08)", "cloth.wear('tshirt', on=f, step=.03, time=.3).frill('cuff', h=.05, folds='knife')", "cloth.wear('tshirt', on=f, step=.03, time=.3).frill('neck', h=.03, folds='box', tiers=2)", "cloth.wear('tshirt', on=f, step=.03, time=.3).frill('nowhere')", "cloth.wear('coat', on=f, step=.035, time=.3).frill('front', h=.04)",
];
#[test]
fn sewn() {
    let only = |k: &str| std::env::var(k).ok();
    let (e, mut n, mut bad, mut t) = (Engine::default(), 0, Vec::new(), [0.; 2]);
    for (b, body) in BODIES.iter().enumerate() {
        if only("BODY").is_some_and(|x| x != b.to_string()) { continue }
        for g in SEWN {
            if only("GARMENTS").is_some_and(|x| !x.split(';').any(|x| g.contains(x))) { continue }
            let text = format!("f = Figure('SK_One')\n{body}\nf.add({g}, 'Cotton')\nf.done()");
            let r = match e.recipe("t.star", &text) { Ok(r) => r, Err(x) => { bad.push(format!("{g}: {x}")); continue } };
            let f = relay_art::cloth::fall_of(&r.figures[0].parts[0].part.shape).expect("cloth");
            let what = format!("{g} on {b}");
            let Ok(k) = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| folded::sewn(&what, f, &mut t))) else { bad.push(what); continue };
            println!("{b} {g}: {k} the same");
            n += k;
        }
    }
    println!("{n} the same, Rust {:.1} s, C {:.1} s", t[0], t[1]);
    assert!(bad.is_empty(), "{bad:#?}");
}
