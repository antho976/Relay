//! How long a call to the resident daemon takes, warm: `art-latency <worktree> <recipe> <asset> [runs]`.
//! Starts the daemon if none answers (that first call is reported apart), then times each call
//! `runs` times (default 50) and prints the median and the 95th percentile, one JSON line each.

use relay_art::daemon::Client;
use serde_json::{json, Value};
use std::time::Instant;

fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    if a.len() < 3 {
        eprintln!("art-latency <worktree> <recipe> <asset> [runs]");
        std::process::exit(2);
    }
    let root = std::path::Path::new(&a[0]).canonicalize().expect("worktree").to_string_lossy().to_string();
    let (recipe, asset) = (a[1].clone(), a[2].clone());
    let runs: usize = a.get(3).and_then(|s| s.parse().ok()).unwrap_or(50);
    let t = Instant::now();
    let mut c = Client::connect().expect("daemon");
    c.call(json!({"op": "ping"})).expect("ping");
    println!("{}", json!({"call": "connect_and_first_ping", "ms": t.elapsed().as_secs_f64() * 1e3}));
    let calls: Vec<(&str, Value)> = vec![
        ("ping", json!({"op": "ping"})),
        ("build_one_warm", json!({"op": "build", "root": root, "recipe": recipe, "assets": [asset]})),
        ("build_all_warm", json!({"op": "build", "root": root, "recipe": recipe})),
        ("query_bbox", json!({"op": "query", "root": root, "recipe": recipe, "q": {"bbox": asset}})),
        ("where", json!({"op": "where", "root": root, "recipe": recipe, "point": [1.0, 0.3, 0.9]})),
        ("query_layout", json!({"op": "query", "root": root, "recipe": recipe, "q": {"layout": true}})),
        ("view_sheet_768", json!({"op": "view", "root": root, "recipe": recipe, "asset": asset, "size": 768})),
    ];
    for (name, req) in calls {
        // One call to warm what it needs, then the timed ones.
        let first = c.call(req.clone()).expect("call");
        if first.get("error").is_some_and(|e| !e.is_null()) {
            println!("{}", json!({"call": name, "error": first["error"]}));
            continue;
        }
        let mut ms: Vec<f64> = (0..runs)
            .map(|_| {
                let t = Instant::now();
                c.call(req.clone()).expect("call");
                t.elapsed().as_secs_f64() * 1e3
            })
            .collect();
        ms.sort_by(f64::total_cmp);
        let q = |p: f64| ms[((ms.len() - 1) as f64 * p).round() as usize];
        println!("{}", json!({"call": name, "runs": runs, "median_ms": (q(0.5) * 1000.).round() / 1000., "p95_ms": (q(0.95) * 1000.).round() / 1000.}));
    }
}
