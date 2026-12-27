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
                n += fitted::moves(&what, &mesh, &mut r);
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
