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
    for a in &recipe.assets {
        let (ms, m) = best(runs, || relay_art::build::assemble(a));
        println!("{{\"step\":\"assemble\",\"asset\":{:?},\"parts\":{},\"triangles\":{},\"ms\":{ms:.3}}}", a.name, a.parts.len(), m.mesh.triangles());
    }
}
