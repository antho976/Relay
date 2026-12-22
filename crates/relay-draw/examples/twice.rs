//! A design drawn twice, as the engine draws it for `design.render`, with how long each took:
//! the second shows what a render keeps from the first (fonts, pictures, models).
//!
//! ```fish
//! cargo run --release -p relay-draw --example twice
//! ```

use relay_bus::ops::design::{GetOut, RenderRequest};
use serde_json::json;
use std::time::Instant;

fn main() {
    let assets = std::env::temp_dir().join(format!("relay-draw-twice-{}", std::process::id()));
    std::fs::create_dir_all(&assets).unwrap();
    // A photo of 1600 × 1200, a model with clips, and words in a script the built-in faces lack.
    let photo = image::RgbaImage::from_fn(1600, 1200, |x, y| image::Rgba([(x % 251) as u8, (y % 241) as u8, ((x * y) % 239) as u8, 255]));
    photo.save(assets.join("0123456789abcdef.png")).unwrap();
    std::fs::write(assets.join("fedcba9876543210.glb"), include_bytes!("../../relay-solid/tests/lid.glb")).unwrap();
    let mut nodes = vec![
        json!({"id": "page-1", "kind": "page", "fill": "#161514"}),
        json!({"id": "home", "kind": "frame", "parent": "page-1", "x": 0, "y": 0, "w": 390, "h": 844, "fill": "#FFFFFF", "layout": "column", "gap": 12, "padding": [24, 24, 24, 24]}),
        json!({"id": "hero", "kind": "image", "parent": "home", "w": 342, "h": 200, "src": "0123456789abcdef.png", "radius": 12}),
        json!({"id": "lid", "kind": "frame", "parent": "home", "w": 342, "h": 240, "model": {"src": "fedcba9876543210.glb", "clip": "Open"}}),
        json!({"id": "jp", "kind": "text", "parent": "home", "text": "ログインして続ける", "font_size": 20}),
    ];
    for i in 0..12 {
        nodes.push(json!({"id": format!("row-{i}"), "kind": "text", "parent": "home", "text": format!("Line {i}: the quick brown fox jumps over the lazy dog"), "font_size": 14, "w_sizing": "fill"}));
    }
    let got = || -> GetOut {
        serde_json::from_value(json!({"design": {"id": 1, "project_id": 1, "session": null, "title": "Twice", "rev": 2, "pages": 1, "nodes": nodes.len(), "created_by": "user", "updated_by": "user",
            "created_at": "", "updated_at": "", "deleted_at": null}, "nodes": nodes, "assets_dir": assets.to_string_lossy()})).unwrap()
    };
    let ask = |frames: Option<u8>| RenderRequest {
        render_id: "r".into(), design_id: 1, page: "page-1".into(), nodes: None, png: true, scale: 2., max_side: 2560, boxes_limit: 50, deadline_unix_ms: i64::MAX,
        at_ms: None, frames, motion_checks: None, by: None,
    };
    for (what, frames) in [("still", None), ("sheet of 6", Some(6))] {
        for round in ["first", "second"] {
            let began = Instant::now();
            let drawn = relay_draw::render(got(), &ask(frames), 0.).unwrap();
            let t = drawn.timings_ms;
            println!("{what:<11} {round:<6} {:7.1} ms   (layout {:6.1}, paint {:6.1}, encode {:6.1})", began.elapsed().as_secs_f64() * 1e3, t.layout, t.paint, t.encode);
        }
    }
    std::fs::remove_dir_all(&assets).unwrap();
}
