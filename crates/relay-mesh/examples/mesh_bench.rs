//! Timings for the mesh kernel on a flat grid: `cargo run --release -p relay-mesh --example mesh_bench -- 1000000`.
//! Prints one JSON line per step, best of five runs; scripts/perf/art-bench.fish collects them.

use relay_mesh::{bvh::Bvh, Data, Domain, Mesh};
use std::sync::Arc;
use std::time::Instant;

fn grid(n: u32) -> Mesh {
    let mut pos = Vec::with_capacity(((n + 1) * (n + 1)) as usize);
    for j in 0..=n {
        for i in 0..=n {
            pos.push([i as f32 * 0.01, j as f32 * 0.01, ((i * 7 + j * 3) % 11) as f32 * 1e-3]);
        }
    }
    let mut quads = Vec::with_capacity((n * n * 4) as usize);
    let mut offsets = vec![0u32];
    for j in 0..n {
        for i in 0..n {
            let a = j * (n + 1) + i;
            quads.extend([a, a + 1, a + n + 2, a + n + 1]);
            offsets.push(quads.len() as u32);
        }
    }
    Mesh { positions: Arc::new(pos), face_offsets: Arc::new(offsets), corner_verts: Arc::new(quads), layers: Vec::new() }
}

fn best<T>(f: impl Fn() -> T) -> (f64, T) {
    let mut out = None;
    let mut ms = f64::MAX;
    for _ in 0..5 {
        let t = Instant::now();
        let r = f();
        ms = ms.min(t.elapsed().as_secs_f64() * 1e3);
        out = Some(r);
    }
    (ms, out.unwrap())
}

fn main() {
    let target: u64 = std::env::args().nth(1).and_then(|s| s.parse().ok()).unwrap_or(1_000_000);
    let n = ((target as f64 / 2.).sqrt()).round() as u32;
    let quads = grid(n);
    let (ms, tri) = best(|| quads.triangulate());
    let tris = tri.faces();
    println!("{{\"step\":\"triangulate\",\"triangles\":{tris},\"ms\":{ms:.2}}}");
    let (ms, r) = best(|| tri.report());
    println!("{{\"step\":\"report\",\"triangles\":{tris},\"ms\":{ms:.2},\"open_edges\":{}}}", r.open_edges);
    // A mesh as done() leaves it: split corners (as an exporter writes them) welded back.
    let (ms, w) = best(|| tri.weld(1e-6));
    println!("{{\"step\":\"weld\",\"triangles\":{tris},\"ms\":{ms:.2},\"vertices\":{}}}", w.vertices());
    let (ms, b) = best(|| Bvh::of(&tri));
    println!("{{\"step\":\"bvh_build\",\"triangles\":{tris},\"ms\":{ms:.2},\"bytes\":{}}}", b.bytes());
    let (ms, w) = best(|| b.wide());
    println!("{{\"step\":\"bvh_wide\",\"triangles\":{tris},\"ms\":{ms:.2},\"bytes\":{}}}", w.bytes());
    // An asset's size: what finishing builds once per asset for its occlusion rays.
    let small = grid(115).triangulate();
    let (ms, _) = best(|| Bvh::of(&small).wide());
    println!("{{\"step\":\"bvh_asset\",\"triangles\":{},\"ms\":{ms:.3}}}", small.faces());
    // Memory a triangle with one UV layer, one colour layer and corner normals.
    let mut m = tri.clone();
    let c = m.corners();
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; c])));
    m.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(vec![[0; 4]; c])));
    m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(vec![[0.; 3]; c])));
    println!("{{\"step\":\"bytes_per_triangle\",\"triangles\":{tris},\"bytes\":{:.1}}}", m.bytes() as f64 / tris as f64);
    println!("{{\"step\":\"threads\",\"count\":{}}}", rayon::current_num_threads());
}
