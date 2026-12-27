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
