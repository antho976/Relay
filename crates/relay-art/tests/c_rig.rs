//! Skeletons, skins and clips in C (`c/rig`) beside `src/rig`, on made up ones and on what the repository's recipes make: bit for bit.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod both;

use relay_art::engine::Engine;
use relay_art::rig::Figure;

#[test]
fn turns_and_shares() { assert!(both::sums(&mut both::Rng(1)) > 100_000) }

#[test]
fn names_and_templates() { assert!(both::words(&mut both::Rng(2)) > 10_000) }

/// The figures of a recipe, unpainted.
fn figures(e: &Engine, file: &str) -> Vec<std::sync::Arc<Figure>> {
    let text = std::fs::read_to_string(format!("recipes/{file}")).expect("a recipe");
    let mut r = (*e.recipe(file, &text).unwrap_or_else(|e| panic!("{file}: {e}"))).clone();
    for f in &mut r.figures { f.texture = None }
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}")).into_iter().map(|m| m.figure).collect()
}

/// RIG=acting.star,home.star for others than these.
#[test]
fn what_the_recipes_make() {
    let (e, mut r, mut n) = (Engine::default(), both::Rng(3), 0);
    let files = std::env::var("RIG").unwrap_or("acting.star,physics.star,robots.star,modelling.star,sculpt.star".into());
    let mut last: Option<std::sync::Arc<Figure>> = None;
    for file in files.split(',') {
        let t = std::time::Instant::now();
        let all = figures(&e, file);
        println!("{file}: {} figures in {:.0} s", all.len(), t.elapsed().as_secs_f64());
        for f in all {
            let t = std::time::Instant::now();
            let what = format!("{file}, {}", f.name);
            n += both::figure(&what, &f, &mut r, f.mesh.faces() > 60_000);
            n += both::mounted(&what, &f, &mut r, 200);
            if let Some(o) = &last { n += both::moved(&format!("{what} on {}", o.name), &f, o, &[], 5); 
                // In high heels, by pairs of their own.
                let mut g = (*f).clone();
                (g.pitch, g.high) = ([35., 0., 50.][n % 3], 0.07);
                let map: Vec<_> = if n % 2 == 0 { Vec::new() } else { o.joints.iter().zip(&f.joints).step_by(2).map(|(a, b)| (a.name.clone(), b.name.clone())).collect() };
                n += both::moved(&format!("{} on {what}", o.name), o, &g, &map, 5);
            }
            println!("{what}: {} bones, {} faces, {} clips, {:.1} s", f.joints.len(), f.mesh.faces(), f.clips.len(), t.elapsed().as_secs_f64());
            last = Some(f);
        }
    }
    println!("{n} answers");
    assert!(n > 100_000);
}
