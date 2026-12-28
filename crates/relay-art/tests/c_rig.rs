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

/// What no recipe has: bodies in high heels that kneel, soles that hardly go by, a buckle a hair too far off, a morph that hardly turns a face.
#[test]
fn just_beside_the_limits() {
    let (e, mut r) = (Engine::default(), both::Rng(4));
    let f = figures(&e, "physics.star").into_iter().find(|f| f.name == "SK_Acolyte").expect("the acolyte");
    let mut n = 0;
    for i in 0..14 {
        let mut a = (*f).clone();
        // Down on its knees, a little more each frame, and gone back over the floor by a speed of its own.
        let mut c = a.clips[0].clone();
        let (rest, hips) = (a.rest(), a.joint("pelvis").expect("hips"));
        let tall = 0.0135 * i as f32;
        c.frames = (0..24).map(|k| { let mut p = rest.clone(); p[hips].t[2] -= k as f32 * tall / 6.; for j in ["foot_l", "foot_r"] { let j = a.joint(j).unwrap(); p[j].t[2] += (k % 4) as f32 * 0.0029 * (1. + i as f32 * 0.02); p[j].t[1] += k as f32 * 0.01 } p }).collect();
        (c.looped, c.fps, c.morphs) = (i % 2 == 0, 30., Vec::new());
        c.name = format!("kneel {i}");
        // One piece off from the rest by about what is still worn.
        let tris: Vec<[u32; 3]> = a.mesh.tris().chain([[0, 1, 2]]).collect();
        let (mut at, n0) = (a.mesh.positions.to_vec(), a.mesh.vertices() as u32);
        let (lo, hi) = a.mesh.bounds().unwrap();
        let top = (0..at.len()).max_by(|x, y| at[*x][2].total_cmp(&at[*y][2])).unwrap();
        let (p, off) = (at[top], (hi[2] - lo[2]) * (0.010 + 0.0015 * i as f32));
        at.extend([[p[0], p[1], p[2] + off], [p[0] + 0.02, p[1], p[2] + off + 0.01], [p[0], p[1] + 0.02, p[2] + off + 0.01]]);
        let last = tris.len() - 1;
        let mut tris = tris;
        tris[last] = [n0, n0 + 1, n0 + 2];
        let mut mesh = relay_mesh::Mesh::from_triangles(at, &tris);
        let k = a.parts.len().max(1) as u32;
        mesh.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new((0..tris.len()).map(|t| if t == last { k } else { 0 }).collect())));
        mesh.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(std::sync::Arc::new(vec![[0., 0., 1.]; tris.len() * 3])));
        a.mesh = mesh;
        a.parts.resize(k as usize, String::new());
        a.parts.push("feather".into());
        a.skin.extend([relay_art::rig::hang(vec![(0, 1.)]); 3]);
        a.morphs = (0..4).map(|m| relay_art::rig::Morph { name: format!("m{m}"), moves: (0..a.skin.len() as u32).step_by(3 + m).map(|v| (v, r.v().map(|x| x * 0.00004 * (i * i) as f32))).collect() }).collect();
        a.driven.clear();
        a.clips = vec![c];
        let mut b = a.clone();
        (b.pitch, b.high) = ([35., 0., 50.][i % 3], 0.07);
        n += both::figure(&format!("beside {i}"), &a, &mut r, false);
        // Another height, so that it is no clip of the same bones.
        b.joints.iter_mut().for_each(|j| j.rest.t = j.rest.t.map(|x| x * 1.1));
        n += both::moved(&format!("beside {i} in heels"), &a, &b, &[], 5);
    }
    assert!(n > 100_000, "{n}");
}

/// A person with a tail of a hundred bones, each named as one of the back.
#[test]
fn a_back_of_many_bones() {
    let e = Engine::default();
    let mut f = (*figures(&e, "physics.star").into_iter().find(|f| f.name == "SK_Acolyte").expect("the acolyte")).clone();
    let mut up = f.joint("pelvis").expect("hips");
    let mut rest = f.joints[up].rest;
    rest.t = [0., 0.01, 0.];
    for i in 10..110 {
        f.joints.push(relay_art::rig::Joint { name: format!("spine_{i}"), parent: Some(up), rest: rest });
        up = f.joints.len() - 1;
    }
    f.clips.clear();
    assert!(both::bends("a long back", &f) > 0);
}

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

/// THREADS=1 RAYON_NUM_THREADS=1 for one thread alone.
#[test]
#[ignore = "a measuring, not a test"]
fn how_fast() {
    let threads = std::env::var("THREADS").ok().and_then(|x| x.parse().ok()).unwrap_or(6);
    let all = figures(&Engine::default(), "acting.star");
    both::times(all.iter().filter(|f| !f.clips.is_empty()).max_by_key(|f| f.mesh.faces()).expect("one that moves"), threads);
}

#[test]
fn what_hardly_leans() { let (yes, no) = both::hardly_leaning(&mut both::Rng(5), 2000); assert!(yes > 5000 && no > 5000, "{yes} lean, {no} do not") }
