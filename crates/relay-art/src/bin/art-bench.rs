//! Times a recipe end to end, step by step: `cargo run --release -p relay-art --bin art-bench -- recipes/home.star [runs]`.
//! One JSON line per step and asset, the best of `runs` (default 5).

use std::time::Instant;

fn best<T>(runs: usize, f: impl Fn() -> T) -> (f64, T) {
    let mut out = None;
    let mut ms = f64::MAX;
    for _ in 0..runs.max(1) {
        let t = Instant::now();
        let r = f();
        ms = ms.min(t.elapsed().as_secs_f64() * 1e3);
        out = Some(r);
    }
    (ms, out.unwrap())
}

fn main() {
    let mut args = std::env::args().skip(1);
    let path = args.next().unwrap_or_else(|| "crates/relay-art/recipes/home.star".into());
    let runs: usize = args.next().and_then(|s| s.parse().ok()).unwrap_or(5);
    let src = std::fs::read_to_string(&path).unwrap_or_else(|e| panic!("{path}: {e}"));
    let (ms, recipe) = best(runs, || relay_art::eval(&path, &src).expect("recipe"));
    println!("{{\"step\":\"eval\",\"recipe\":{path:?},\"assets\":{},\"ms\":{ms:.3}}}", recipe.assets.len());
    let (ms, _) = best(runs, || recipe.assets.iter().map(|a| relay_art::build::assemble(a).mesh.triangles()).sum::<usize>());
    println!("{{\"step\":\"assemble_all\",\"ms\":{ms:.3}}}");
    let (ms, _) = best(runs, || {
        use rayon::prelude::*;
        recipe.assets.par_iter().map(|a| relay_art::gltf::write_glb(&relay_art::build_asset(a)).len()).sum::<usize>()
    });
    println!("{{\"step\":\"build_finish_write_all\",\"assets\":{},\"ms\":{ms:.3}}}", recipe.assets.len());
    for a in &recipe.assets {
        let (ms, m) = best(runs, || relay_art::build::assemble(a));
        let (fin_ms, f) = best(runs, || relay_art::build_asset(a));
        let (glb_ms, glb) = best(runs, || relay_art::gltf::write_glb(&f));
        let t = &f.timings;
        println!(
            "{{\"step\":\"asset\",\"asset\":{:?},\"parts\":{},\"triangles\":{},\"vertices\":{},\"assemble_ms\":{ms:.3},\"finish_total_ms\":{fin_ms:.3},\"weld_ms\":{:.3},\"normals_ms\":{:.3},\"ao_ms\":{:.3},\"collision_ms\":{:.3},\"glb_ms\":{glb_ms:.3},\"glb_bytes\":{}}}",
            a.name, a.parts.len(), m.mesh.triangles(), f.mesh.vertices(), t.weld_ms, t.normals_ms, t.ao_ms, t.collision_ms, glb.len()
        );
    }
}
