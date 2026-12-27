//! Clothes on a body in C (`c/dress`) beside `src/rig`: what each garment hangs on, one over the other, bit for bit.
//! GARMENTS=coat,shirt for the outfits with one of these words, BODY=2 for one body, THREADS=8 for the C on so many.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod mesh;
#[path = "c_rig/both.rs"]
#[allow(dead_code)]
mod rigs;
#[path = "c_dress/both.rs"]
mod both;
#[path = "c_dress/fitted.rs"]
mod fitted;
#[path = "c_dress/pressed.rs"]
mod pressed;
#[path = "c_dress/cut.rs"]
mod cut;
#[path = "c_dress/moves.rs"]
mod moves;
#[path = "c_dress/swings.rs"]
mod swings;
#[path = "c_dress/armour.rs"]
mod armour;

use relay_art::engine::Engine;
use relay_art::rig::Figure;
use rigs::Rng;

const BODIES: [&str; 4] = ["f.human(masc=.3, height=1.75, tris=8000)", "f.human(masc=1, height=1.9, tris=8000)", "f.human(masc=0, height=1.6, tris=6000)", "f.human(masc=.5, height=1.2, tris=6000)"];
/// What is worn together, the undermost first.
const OUTFITS: &[&[&str]] = &[
    &["wear('shirt', on=f, step=.022)", "wear('trousers', on=f, step=.022)", "wear('vest', on=f, step=.022)", "wear('coat', on=f, step=.026, open=.12)", "scarf(on=f, h=.2, step=.025)"],
    &["wear('tshirt', on=f, step=.02)", "wear('shorts', on=f, step=.02)", "wear('jacket', on=f, step=.024, hood='down')", "band(['spine_05@0', 'spine_03@10', 'pelvis@20'], on=f, h=.028)"],
    &["wear('dress', on=f, step=.024)", "wear('apron', on=f)", "wear('shawl', on=f)", "puff(on=f)"],
    &["skirt(on=f)", "frill('neck', on=f)", "wear('neckcloth', on=f)", "band('upperarm:.5', on=f)"],
    &["wear('kilt', on=f, step=.022)", "wear('cowl', on=f, step=.024)", "wear('shirt', on=f, step=.022, sleeve='rolled')", "skirt(on=f, folds='gathered', tiers=2)"],
    &["wear('skirt', on=f, step=.022)", "wear('trousers', on=f, step=.022, fit='loose')", "wear('neckerchief', on=f)", "wear('dress', on=f, step=.024, sleeve=.9, leg=.9, skirt=.45)"],
];
fn only(k: &str) -> Option<String> { std::env::var(k).ok() }
fn body(e: &Engine, of: &str) -> Figure {
    let r = e.recipe("t.star", &format!("f = Figure('SK_One')\n{of}\nf.done()")).unwrap_or_else(|x| panic!("{of}: {x}"));
    let mut r = (*r).clone();
    r.figures[0].texture = None;
    (*e.figures(None, &r, &[]).unwrap_or_else(|x| panic!("{of}: {x}")).remove(0).figure).clone()
}
#[test]
fn wishes() { let n = both::wishes(&mut Rng(1), 4000); println!("{n} shares"); assert!(n > 50_000) }
#[test]
fn shares() { let n = both::shares(&mut Rng(2), &body(&Engine::default(), BODIES[0]), 20_000); println!("{n} shares"); assert!(n > 100_000) }

/// What shoes and gloves are put together with.
#[test]
fn trims() { let n = fitted::trims(&mut Rng(4), 1500); println!("{n} points and faces"); assert!(n > 1_000_000) }
#[test]
fn limbs() { let n = fitted::limbs(&mut Rng(5), 400); println!("{n} answers"); assert!(n > 100_000) }

fn outfits(step: &str, bodies: std::ops::Range<usize>) {
    let (e, mut r, mut n, mut many, mut times, mut bad) = (Engine::default(), Rng(3), 0, 0, [0.; 2], Vec::new());
    let files = Default::default();
    for b in bodies {
        if only("BODY").is_some_and(|x| x != b.to_string()) { continue }
        let f = body(&e, BODIES[b]);
        for (o, all) in OUTFITS.iter().enumerate() {
            if only("GARMENTS").is_some_and(|x| !x.split(',').any(|x| all.iter().any(|g| g.contains(x)))) { continue }
            // All that is worn so far, as make.rs has it: one mesh, with which of them each face is.
            let mut worn: Vec<(String, relay_mesh::Mesh, relay_art::cloth::Sewn)> = Vec::new();
            let (mut on, mut skin, mut part) = (relay_mesh::Mesh::default(), Vec::new(), Vec::new());
            for (i, g) in all.iter().enumerate() {
                let what = format!("{g} on {b}");
                let text = format!("f = Figure('SK_One')\n{}\nf.add(cloth.{g}, 'Cotton')\nf.done()", BODIES[b]);
                let recipe = e.recipe("t.star", &text).unwrap_or_else(|x| panic!("{what}: {x}"));
                let s = &recipe.figures[0].parts[0].part.shape;
                let (mesh, sewn) = (relay_art::shapes::shape_mesh(s, &files).unwrap(), relay_art::cloth::sewn(s, &files));
                n += fitted::moves(&what, &mesh, &mut r) + moves::gaps(&what, &sewn);
                let under = relay_art::rig::make::bare_skin(&f, &on, &skin, (0, 0..0), &|_| true);
                let quick = (o + b) % 2 == 1;
                if step == "pressed" {
                    let from = on.vertices() as u32;
                    let mut tris: Vec<[u32; 3]> = on.tris().collect();
                    tris.extend(mesh.tris().map(|t| t.map(|v| v + from)));
                    part.resize(tris.len(), i as u32);
                    on = relay_mesh::Mesh::from_triangles(on.positions.iter().chain(mesh.positions.iter()).copied().collect(), &tris);
                    on.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new(part.clone())));
                    skin.resize(on.vertices(), relay_art::rig::hang(vec![(0, 1.)]));
                    worn.push((g.split(',').next().unwrap().to_string(), mesh, sewn));
                    if i + 1 < all.len() { continue }
                    let what = format!("{} on {b}", worn.iter().map(|w| w.0.clone()).collect::<Vec<_>>().join(", "));
                    let under = relay_art::rig::make::bare_skin(&f, &on, &skin, (0, 0..0), &|_| true);
                    match std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| pressed::outfit(&what, &worn, &f, &under, &mut r))) { Ok(k) => { println!("{what}: {k} the same"); n += k; many += 1 } Err(_) => bad.push(what) }
                    continue;
                }
                let Ok((k, w)) = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| both::hung(&what, &mesh, &sewn, &under, &f, quick, &mut r, &mut times))) else { bad.push(what); continue };
                println!("{what}: {k} shares the same{}{}, Rust {:.1} s, C {:.1} s so far", if sewn.ride.is_some() { ", rides" } else { "" }, if sewn.strap { ", a strap" } else { "" }, times[0], times[1]);
                (n, many) = (n + k, many + 1);
                let mut tris: Vec<[u32; 3]> = on.tris().collect();
                let from = on.vertices() as u32;
                tris.extend(mesh.tris().map(|t| t.map(|v| v + from)));
                part.resize(tris.len(), i as u32);
                skin.extend(w.into_iter().map(relay_art::rig::hang));
                on = relay_mesh::Mesh::from_triangles(on.positions.iter().chain(mesh.positions.iter()).copied().collect(), &tris);
                on.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new(part.clone())));
            }
        }
    }
    println!("{many} garments, {n} shares the same, Rust {:.1} s, C {:.1} s", times[0], times[1]);
    assert!(bad.is_empty(), "{bad:#?}");
    assert!(n > 1000);
}
/// Outfits, one over the other, on a body.
#[test]
fn worn() { outfits("worn", 0..1) }
/// And on the others.
#[test]
fn worn_by_others() { outfits("worn", 1..4) }
/// Each pressed to lie within those over it, a belt and plates.
#[test]
fn pressed_in() { outfits("pressed", 0..4) }

/// Clothes cut from the skin: those of the repository's recipes and tests, and others.
#[test]
fn cut_from_the_skin() {
    const SUIT: &str = "['spine', 'pelvis', 'clavicle', 'upperarm', 'lowerarm', 'thigh', 'calf']";
    let all = [
        format!("f.wear('Suit', {SUIT}, out=.005)"), format!("f.wear('Suit', {SUIT}, out=.005, folds=1)"), format!("f.wear('Suit', {SUIT}, out=.005, folds=1, fine=0)"),
        format!("f.wear('Suit', {SUIT}, out=.005, folds=.4, pulls=f.line(['spine_04:.5@60', 'spine_04:.3@20', 'spine_03:.8@5']))"),
        "f.wear('Top', ['spine'], out=.005, folds=.4, pulls=f.line(['calf_l:.2@0', 'calf_l:.6@0']))".into(), "f.wear('Glove', ['hand', 'lowerarm:.3'], out=.002)".into(),
        "f.wear('Pad', ['spine', 'clavicle', 'upperarm:.6'], out=.03)".into(), "f.wear('Sleeve', ['upperarm:.8', 'lowerarm'], out=.004, folds=2, seams=f.line(['upperarm_l:.2@0', 'upperarm_l:.9@10', 'lowerarm_l:.8@20'], both=True))".into(),
        "f.wear('Hood', ['head', 'neck'], out=.006, folds=.7)".into(), "f.wear('Sock', ['foot', 'ball', 'calf:.99'], out=.002, folds=1)".into(),
    ];
    let (e, mut r, mut n, mut many, mut times) = (Engine::default(), Rng(6), 0, 0, [0.; 2]);
    for (b, of) in BODIES.iter().enumerate() {
        if only("BODY").is_some_and(|x| x != b.to_string()) { continue }
        let f = body(&e, of);
        n += cut::names(&f, &mut r, 3000);
        for (i, g) in all.iter().enumerate() {
            if b > 0 && i % 3 != b - 1 { continue }
            let what = format!("{g} on {b}");
            let recipe = e.recipe("t.star", &format!("f = Figure('SK_One')\n{of}\n{g}\nf.done()")).unwrap_or_else(|x| panic!("{what}: {x}"));
            let k = cut::garment(&what, &recipe.figures[0].clothes[0], &f, &mut r, &mut times);
            println!("{what}: {k} the same, Rust {:.1} s, C {:.1} s so far", times[0], times[1]);
            (n, many) = (n + k, many + 1);
        }
    }
    println!("{many} garments, {n} the same");
    assert!(n > 100_000);
}
/// The suit of recipes/saint.star on her own body.
#[test]
fn a_saints_suit() {
    let e = Engine::default();
    let text = std::fs::read_to_string(concat!(env!("CARGO_MANIFEST_DIR"), "/recipes/saint.star")).unwrap();
    let recipe = e.recipe("saint.star", &text).unwrap();
    let f = body(&e, "f.human(height=1.78, masc=0, muscle=.4, weight=.25, shoulders=.84, hips=.86, head=.8, neck=.3, arms=1.05, legs=1.09, tris=20000)");
    let (mut n, mut times) = (0, [0.; 2]);
    for w in &recipe.figures[0].clothes { n += cut::garment(&w.mat, w, &f, &mut Rng(7), &mut times) }
    println!("{} garments, {n} the same, Rust {:.1} s, C {:.1} s", recipe.figures[0].clothes.len(), times[0], times[1]);
    assert!(n > 100_000);
}
/// Dressed figures whole, as they move.
#[test]
fn as_they_move() {
    const CLIPS: &str = "f.done()\nf.clip('Idle', loop=True).idle(1)\nf.clip('Walk', loop=True).walk(1.4)\nf.clip('Cut').strike('slash')\nf.clip('Jump').jump(high=.5)";
    let all = [
        "f.human(masc=.9, weight=1.3, tris=8000)\nf.add(cloth.wear('shirt', on=f, step=.025), 'Cotton')\nf.add(cloth.wear('trousers', on=f, step=.025), 'Wool')\nf.shoes('boot', 'Leather')",
        "f.human(masc=0, height=1.65, tris=8000)\nf.add(cloth.wear('dress', on=f, step=.026), 'Cotton')\nf.shoes('pump', 'Leather')\nf.gloves('fitted', 'Glove')",
        "f.human(masc=.6, tris=8000)\nf.armor(['pauldron', 'poleyn', 'gauntlet', 'breastplate'], 'Steel')\nf.shoes('derby', 'Leather')",
        "f.human(masc=.3, tris=6000)\nf.add(cloth.skirt(on=f), 'Cotton')",
    ];
    let (e, mut r, mut n) = (Engine::default(), Rng(8), 0);
    for (i, of) in all.iter().enumerate() {
        if only("BODY").is_some_and(|x| x != i.to_string()) { continue }
        let recipe = e.recipe("t.star", &format!("f = Figure('SK_One')\n{of}\n{CLIPS}")).unwrap_or_else(|x| panic!("{of}: {x}"));
        let mut recipe = (*recipe).clone();
        recipe.figures[0].texture = None;
        let f = e.figures(None, &recipe, &[]).unwrap_or_else(|x| panic!("{of}: {x}")).remove(0).figure;
        let k = moves::dressed(of, &f, &mut r);
        println!("{i}: {k} the same");
        n += k;
    }
    println!("{n} the same");
    assert!(n > 10_000);
}

/// What swings on a body, each on the one before it, gone through a few clips: a garment, with `!` one that swings, `bone!` one that is hung
/// from that bone, `rope` a tail of hair. SWINGS=2 for one of them.
const SWINGS: &[(&str, &[&str], &[&str], bool)] = &[
    (BODIES[2], &["!skirt(on=f)"], &["Walk"], true),
    (BODIES[0], &["wear('trousers', on=f, step=.03)", "!wear('coat', on=f, step=.034, open=.12)", "rope"], &["Idle", "Walk"], true),
    (BODIES[2], &["!wear('dress', on=f, step=.034)"], &["Sit"], true),
    (BODIES[0], &["spine_05!cape(1.1, on=f, step=.04)", "rope"], &["Slash", "Walk"], false),
    ("f.human(masc=.9, height=3.1, tris=6000)", &["!wear('kilt', on=f, step=.05)", "spine_05!cape(1.6, on=f, step=.07)"], &["Walk", "Jump"], true),
    (BODIES[2], &["!skirt(on=f, folds='box')"], &["Sit", "Walk"], false),
    (BODIES[1], &["!wear('skirt', on=f, step=.035)", "!wear('coat', on=f, step=.04)"], &["Walk"], true),
    // Three locks of one head of hair, the last let swing much further than the others: it is held closer and gone through again.
    (BODIES[2], &["rope -.06 .1", "rope 0 .1", "rope .06 1.4"], &["Slash"], false),
];
fn on_clips(e: &Engine, of: &str, clips: &[&str]) -> Figure {
    let r = e.recipe("t.star", &format!("f = Figure('SK_One')\n{of}\nf.done()\nf.clip('Idle', loop=True).idle(1)\nf.clip('Walk', loop=True).walk(1.4)\nf.clip('Slash').strike('slash')\nf.clip('Jump').jump(high=.5)")).unwrap_or_else(|x| panic!("{of}: {x}"));
    let mut r = (*r).clone();
    r.figures[0].texture = None;
    let mut f = (*e.figures(None, &r, &[]).unwrap_or_else(|x| panic!("{of}: {x}")).remove(0).figure).clone();
    let all = std::mem::take(&mut f.clips);
    let find = |n: &str| all.iter().find(|c| c.name == n).unwrap().clone();
    f.clips = clips.iter().map(|n| if *n == "Sit" { swings::sits(&f, &find("Idle"), clips.len() == 1) } else { find(n) }).collect();
    f
}
fn swung(some: std::ops::Range<usize>) {
    let (e, files) = (Engine::default(), Default::default());
    let (mut n, mut r, mut times) = (0, Rng(11), [0.; 2]);
    for (i, (of, worn, clips, quick)) in SWINGS.iter().enumerate() {
        if !some.contains(&i) || only("SWINGS").is_some_and(|x| x != i.to_string()) { continue }
        let f = on_clips(&e, of, clips);
        let mut on = swings::On::new(&f);
        let mut k = 0;
        for (j, g) in worn.iter().enumerate() {
            let sw = relay_art::recipe::Swing { amount: [1., 0.6, 1.4][j % 3], bones: [0, 24, 0][(i + j) % 3] };
            if let Some(at_) = g.strip_prefix("rope") {
                // How far to the side of the middle, and how much it swings, where they are said.
                let said: Vec<f32> = at_.split_whitespace().map(|x| x.parse().unwrap()).collect();
                let (side, sw) = (said.first().copied().unwrap_or(0.), relay_art::recipe::Swing { amount: said.get(1).copied().map_or(sw.amount, f64::from), ..sw });
                let h = f.joints.iter().position(|j| j.name == "head").unwrap();
                let at = relay_art::rig::globals(&f.joints, &f.rest())[h].t;
                let line: Vec<_> = (0..9).map(|k| [at[0] + side, at[1] + 0.11 + 0.012 * k as f32, at[2] + 0.1 - 0.045 * k as f32]).collect();
                let tube = format!("f = Figure('SK_One')\n{of}\nf.add(solid.tube({line:?}, .022), 'Hair', bone='head')\nf.done()");
                let recipe = e.recipe("t.star", &tube).unwrap_or_else(|x| panic!("{tube}: {x}"));
                let mesh = relay_art::shapes::shape_mesh(&recipe.figures[0].parts[0].part.shape, &files).unwrap();
                k += on.rope("hair", &mesh, sw, h as u16, at);
                continue;
            }
            let (how, g) = g.split_once('!').map_or((None, *g), |(b, g)| (Some(b), g));
            let recipe = e.recipe("t.star", &format!("f = Figure('SK_One')\n{of}\nf.add(cloth.{g}, 'Cotton')\nf.done()")).unwrap_or_else(|x| panic!("{g}: {x}"));
            let s = &recipe.figures[0].parts[0].part.shape;
            let bone = how.filter(|b| !b.is_empty()).map(|b| f.joints.iter().position(|j| j.name == b).unwrap() as u16);
            k += on.wear(g, &relay_art::shapes::shape_mesh(s, &files).unwrap(), &relay_art::cloth::sewn(s, &files), how.map(|_| sw), bone);
        }
        println!("{i}: {k} the same before it moves");
        k += swings::odds(&mut r, &on, 200);
        let whole = on.whole();
        let (a, put, ..) = on.swing(&format!("{i}"), &whole, *quick, &mut times);
        println!("{i}: {a} the same as it swings, Rust {:.1} s, C {:.1} s so far", times[0], times[1]);
        let t = put.mesh.faces();
        let b = swings::fewer(&format!("{i}"), &put, &[t / 2, t / 12, t * 2]);
        println!("{i}: {b} the same with fewer faces");
        n += k + a + b;
    }
    println!("{n} the same, Rust {:.1} s, C {:.1} s", times[0], times[1]);
    assert!(n > 10_000);
}
#[test]
fn swung_a() { swung(0..3) }
#[test]
fn swung_b() { swung(3..5) }
#[test]
fn swung_c() { swung(5..7) }
#[test]
fn swung_d() { swung(7..8) }
/// A skirt the legs throw up, by a little more each time: when it counts as thrown, and is gone through again, is told by its lowest points.
/// From 1.49 to 1.50 it is thrown by its lowest 0.15 and not by its lowest 0.16.
#[test]
fn thrown() {
    let (e, files) = (Engine::default(), Default::default());
    let (f, mut n, mut times) = (on_clips(&e, BODIES[2], &["Idle"]), 0, [0.; 2]);
    let recipe = e.recipe("t.star", &format!("f = Figure('SK_One')\n{}\nf.add(cloth.skirt(on=f, h=.4, tris=500), 'Cotton')\nf.done()", BODIES[2])).unwrap();
    let s = &recipe.figures[0].parts[0].part.shape;
    let (mesh, sewn) = (relay_art::shapes::shape_mesh(s, &files).unwrap(), relay_art::cloth::sewn(s, &files));
    let mut on = swings::On::new(&f);
    on.wear("skirt", &mesh, &sewn, Some(relay_art::recipe::Swing { amount: 1., bones: 0 }), None);
    let whole = on.whole();
    let of = |k: &str, or: f32| only(k).and_then(|x| x.parse().ok()).unwrap_or(or);
    let (from, step, many) = (of("FROM", 1.48), of("STEP", 0.006), of("MANY", 6.) as usize);
    for i in 0..many {
        let mut w = whole.clone();
        w.clips = vec![swings::lifted(&f, &f.clips[0], from + step * i as f32)];
        n += on.swing(&format!("legs up by {:.3}", from + step * i as f32), &w, true, &mut times).0;
    }
    println!("{many} skirts thrown, {n} the same, Rust {:.1} s, C {:.1} s", times[0], times[1]);
    assert!(n > 10_000);
}
/// Bones and weights fitted to made-up cloth.
#[test]
fn followed() { let n = swings::fits(&mut Rng(12), 400); println!("{n} shares the same"); assert!(n > 100_000) }
const ARMED: &[&str] = &[
    "f.human(masc=.9, tris=6000)\nf.armor(['pauldron', 'poleyn', 'gauntlet', 'breastplate', 'faulds', 'tasset', 'sabaton', 'cuisse', 'greave'], 'Steel')",
    "f.human(masc=.2, height=1.6, tris=6000)\nf.armor(['backplate', 'breastplate', 'gorget', 'rerebrace', 'vambrace', 'couter', 'tasset', 'faulds', 'helm'], 'Steel')",
    "f.human(masc=.6, tris=6000)\nf.shoes('boot', 'Leather')\nf.plate('sabaton', 'Steel', lames=6)\nf.plate('pauldron', 'Steel', lames=4)\nf.plate('belt', 'Leather')\nf.plate('tasset', 'Steel', lames=3)",
];
/// Armour's own bones, as they are put in and as a body moves.
#[test]
fn armed() {
    let (e, mut r, mut n, mut times) = (Engine::default(), Rng(13), 0, [0.; 2]);
    for (i, of) in ARMED.iter().enumerate() {
        if only("BODY").is_some_and(|x| x != i.to_string()) { continue }
        let text = format!("f = Figure('SK_One')\n{of}\nf.done()\nf.clip('Walk', loop=True).walk(1.4)\nf.clip('Cut').strike('slash')\nf.clip('Jump').jump(high=.5)");
        let recipe = e.recipe("t.star", &text).unwrap_or_else(|x| panic!("{of}: {x}"));
        let mut recipe = (*recipe).clone();
        recipe.figures[0].texture = None;
        let k = armour::put_on(&format!("{i}"), &recipe.figures[0], &body(&e, of.lines().next().unwrap()), &mut r);
        println!("{i}: {k} the same as they are put on");
        let f = e.figures(None, &recipe, &[]).unwrap_or_else(|x| panic!("{of}: {x}")).remove(0).figure;
        assert!(!f.slides.is_empty() && !f.hung.is_empty());
        let j = armour::moved(&format!("{i}"), &f, &mut r, &mut times);
        println!("{i}: {j} the same as they move, {} lames, {} that hang, Rust {:.1} s, C {:.1} s so far", f.slides.len(), f.hung.len(), times[0], times[1]);
        n += k + j;
    }
    println!("{n} the same");
    assert!(n > 10_000);
}
const SUITS: &[&str] = &[
    "f.human(masc=.9, tris=6000)\nf.armor(['pauldron', 'poleyn', 'gauntlet', 'breastplate', 'faulds', 'tasset', 'sabaton', 'cuisse', 'greave'], 'Steel', straps=2, strap='Leather')",
    "f.human(masc=.2, height=1.6, tris=6000)\nf.armor(['breastplate', 'backplate', 'gorget', 'rerebrace', 'pauldron', 'vambrace', 'couter', 'faulds', 'tasset', 'helm'], 'Steel', trim='Brass', straps=2, strap='Leather')",
    "f.human(masc=.6, height=2.1, tris=6000)\nf.armor(['breastplate', 'backplate', 'plackart', 'gorget', 'poleyn', 'sabaton', 'pauldron', 'gauntlet'], 'Steel', flutes=5, border=.008, step=.0008, straps=1, strap='Leather')",
];
/// Every plate and its straps on bare skin and over clothes; those with other numbers; and the words of a place.
#[test]
fn plates() {
    let (e, mut r, mut n, mut times) = (Engine::default(), Rng(17), 0, [0.; 2]);
    for (i, of) in SUITS.iter().enumerate() {
        if only("BODY").is_some_and(|x| x != i.to_string()) { continue }
        let recipe = e.recipe("t.star", &format!("f = Figure('SK_One')\n{of}\nf.done()")).unwrap_or_else(|x| panic!("{of}: {x}"));
        let f = body(&e, of.lines().next().unwrap());
        n += armour::places(&f, &mut r, 4000);
        let all = &recipe.figures[0].plates;
        // A shirt as it falls and as it is drawn in: here the same skin further out.
        let out = |by: f32| { let up = relay_art::rig::smooth_normals(&f.mesh); let mut w = f.clone(); w.mesh.positions = std::sync::Arc::new(f.mesh.positions.iter().zip(&up).map(|(p, u)| relay_mesh::math::add(*p, relay_mesh::math::mul(*u, by))).collect()); w };
        let (wide, close) = ([None, Some(out(0.012))], [None, Some(out(0.004))]);
        for few in [false, true] {
            let worn: [&[Option<Figure>]; 2] = if few { [&wide, &close] } else { [&[], &[]] };
            let mut l = all.clone();
            if few { l.iter_mut().for_each(|p| p.after = 2) }
            let k = armour::plated(&format!("{i} {few}"), &l, &f, &[&f], worn, few, &mut times);
            println!("{i}: {} plates, {k} the same, Rust {:.1} s, C {:.1} s so far", l.len(), times[0], times[1]);
            n += k;
        }
        // Plates that look at the other leg, which leaves them hardly any room beside where they face.
        for p in all.iter().filter(|p| p.along.iter().any(|x| x.starts_with("thigh") || x.starts_with("calf"))) {
            for (t, face, arc) in [(0, [-1., 0., 0.], 250.), (1, [1., 0., 0.], 250.), (2, [-1., -0.4, 0.], 330.), (3, [1., -0.4, 0.], 330.)] {
                n += armour::plated(&format!("{i}, {} turned {t}", p.name), &[relay_art::recipe::PlateRecipe { face, arc, ..p.clone() }], &f, &[&f], [&[], &[]], true, &mut times);
            }
        }
        for t in 0..std::env::var("ODD").ok().and_then(|x| x.parse().ok()).unwrap_or(25) {
            let p = armour::odd(&all[r.below(all.len())], &mut r);
            n += armour::plated(&format!("{i}, odd {t}"), &[p], &f, &[&f], [&[], &[]], t % 3 == 0, &mut times);
        }
        println!("{i}: odd ones too, {n} so far");
    }
    println!("{n} the same");
    assert!(n > 100_000);
}
const SITS: &[&str] = &[
    "f.human(masc=.8, tris=6000)\nf.add(cloth.wear('coat', on=f, step=.03), 'Wool', swing=.5)\nf.add(cloth.wear('trousers', on=f, step=.026), 'Linen')",
    "f.human(masc=.1, height=1.65, tris=6000)\nf.add(cloth.wear('dress', on=f, step=.03), 'Wool')\nf.armor(['faulds', 'tasset', 'poleyn', 'cuisse', 'pauldron'], 'Steel')",
    "f.human(masc=.5, height=1.9, tris=6000)\nf.add(cloth.wear('shirt', on=f, step=.03), 'Linen')\nf.add(cloth.wear('shorts', on=f, step=.026), 'Wool')",
];
/// Hands that rest on thighs, over what is worn there; and what clothes need once their clips are there.
#[test]
fn laid_and_mended() {
    let (e, mut r, mut n, mut times) = (Engine::default(), Rng(19), 0, [0.; 2]);
    for (i, of) in SITS.iter().enumerate() {
        if only("BODY").is_some_and(|x| x != i.to_string()) { continue }
        let text = format!("f = Figure('SK_One')\n{of}\nf.done()\ns = f.clip('Sit')\ns.go('sit', on=.45, hold=.4)\nk = f.clip('Kneel')\nk.go('heels')\nf.clip('Walk', loop=True).walk(1.4)");
        let mut recipe = (*e.recipe("t.star", &text).unwrap_or_else(|x| panic!("{of}: {x}"))).clone();
        recipe.figures[0].texture = None;
        let f = e.figures(None, &recipe, &[]).unwrap_or_else(|x| panic!("{of}: {x}")).remove(0).figure;
        let k = armour::laps(&format!("{i}"), &f, &mut r, &mut times);
        println!("{i}: {k} bones put the same, Rust {:.1} s, C {:.1} s so far", times[0], times[1]);
        let mut bare = (*f).clone();
        // As it was before it was mended.
        let own: Vec<usize> = (0..bare.morphs.len()).filter(|i| !bare.morphs[*i].name.starts_with(relay_art::rig::mend::NAME)).collect();
        bare.clips.iter_mut().for_each(|c| c.morphs.iter_mut().for_each(|a| *a = own.iter().filter_map(|i| a.get(*i).copied()).collect()));
        bare.morphs.retain(|m| !m.name.starts_with(relay_art::rig::mend::NAME));
        let lods: Vec<Figure> = [3, 8].iter().filter_map(|k| bare.fewer(bare.mesh.faces() / k).ok()).collect();
        n += k + armour::mended(&format!("{i}"), &bare, &lods);
    }
    println!("{n} the same");
    assert!(n > 10_000);
}
