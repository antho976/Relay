//! The mesh in C (`c/mesh`) beside `crates/relay-mesh`, on made up meshes and on what the repository's recipes make: bit for bit.
//! How long each takes: `cargo test --release --test c_mesh speed -- --ignored --nocapture`.

#[path = "c_mesh/both.rs"]
mod both;

use relay_art::engine::Engine;
use relay_mesh::Mesh;

#[test]
fn made_up_meshes() {
    let n = both::quick(&both::made_up(), 600);
    assert!(n > 500_000, "{n} answers held against each other");
}

#[test]
fn outlines_with_holes() {
    assert!(both::outlines(5000) > 200_000);
}

#[test]
fn the_middle_one_of_many() {
    both::selections();
}

#[test]
fn large_ones_on_many_threads() {
    both::large();
}

/// Every part as it is made, with faces of any size, and every asset and figure as it leaves.
#[test]
fn what_the_recipes_make() {
    // The C is in relay-art's own library; the engine is what brings it in.
    let e = Engine::default();
    let (mut meshes, mut faces, mut n) = (0, 0, 0);
    let mut look = |name: String, m: &Mesh| {
        let (threads, t) = ([1, 8][meshes % 2], std::time::Instant::now());
        n += both::mesh_ops(&name, m, threads);
        // Of the largest every eighth: a tree is held against another by its writing, which is slow.
        if m.faces() < 20_000 || m.faces() < 250_000 && meshes % 8 == 0 { n += both::trees(&name, &both::tris_of(m), threads, 60); }
        if t.elapsed().as_secs() > 5 { println!("{name}: {} faces, {:.0} s", m.faces(), t.elapsed().as_secs_f64()); }
        (meshes, faces) = (meshes + 1, faces + m.faces());
    };
    for file in ["home.star", "modelling.star", "sculpt.star", "physics.star", "robots.star"] {
        let text = std::fs::read_to_string(format!("recipes/{file}")).expect("a recipe");
        let t = std::time::Instant::now();
        // Unpainted: it is the shapes that are asked about, and painting them takes minutes.
        let mut r = (*e.recipe(file, &text).unwrap_or_else(|e| panic!("{file}: {e}"))).clone();
        for a in &mut r.assets { a.texture = None; }
        for f in &mut r.figures { f.texture = None; }
        let out = e.make(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}"));
        println!("{file}: {} made in {:.0} s", out.len(), t.elapsed().as_secs_f64());
        for a in r.assets.iter().filter(|a| a.done.is_some()) {
            // A part that wants a file is seen in its asset below.
            for (i, m) in relay_art::build::part_meshes(a, &Default::default()).unwrap_or_default().iter().enumerate() { look(format!("{file}, {} part {i}", a.name), m); }
        }
        for o in &out {
            look(format!("{file}, {}", o.name), &o.built.finished.mesh);
            for m in &o.built.finished.collision { look(format!("{file}, {}'s collision", o.name), m); }
        }
        for f in e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}")) { look(format!("{file}, {}", f.figure.name), &f.figure.mesh); }
    }
    println!("{meshes} meshes of {faces} faces, {n} answers held against each other");
    assert!(meshes > 200, "{meshes}");
}

#[test]
#[ignore = "a measurement"]
fn speed() {
    both::speed();
}
