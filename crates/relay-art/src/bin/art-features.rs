//! Times what the Home recipe does not: textures, solids, cloth, bodies and their clips, and a
//! finished picture, each with a new engine and an empty disk cache every run, and a painted
//! model's warm rebuild and one colour changed.
//! `cargo run --release --bin art-features -- [runs] [case]`, one JSON line a case: `first_ms` is
//! the first run, cold; `again_ms` the best of the rest, which may use what the process keeps
//! (cloth, bodies). `scripts/perf/art-bench.fish` runs it after the Home steps.

use relay_art::engine::Engine;
use relay_art::service::Service;
use serde_json::json;
use std::path::PathBuf;
use std::time::Instant;

const MAN: &str = "
f = Figure('SK_Man')
f.skeleton('biped', height = 1.8)
f.egg('pelvis+0,0.01,-0.02', (.165, .115, .12), melt = .05)
f.cap('spine_01', 'spine_03', .115, .125, melt = .05)
f.egg('spine_04+0.055,-0.01,0', (.12, .115, .16), both = True, melt = .06, bone = 'spine_04')
f.cap('neck_01', 'head', .058, .055, melt = .03)
f.egg('head+0,-0.03,0.09', (.075, .095, .12), melt = .02)
f.cap('clavicle_l+0.03,0.01,0', 'upperarm_l', .05, .062, both = True, melt = .05)
f.cap('upperarm_l', 'lowerarm_l', .054, .043, both = True, melt = .03)
f.cap('lowerarm_l', 'hand_l', .044, .028, both = True, melt = .02)
f.cap('thigh_l', 'calf_l', .088, .056, both = True, melt = .04)
f.cap('calf_l', 'foot_l', .056, .036, both = True, melt = .03)
";

const SOLID: &str = "
a = Asset('SM_Plate')
a.add(solid.box((1, 1, .2)).cut(solid.cyl(.2, 1, seg = 48)).bevel(.03, seg = 3), 'Clay')
a.done(shatter = shatter(12, seed = 2), lods = [.5, .25])
";

const BLANKET: &str = "
a = Asset('SM_Blanket')
a.add(cloth.rect(1.2, 1.2, fabric = 'wool', step = .02, on = [solid.box((.6, .6, .4), at = (0, 0, .2), bev = .03, seg = 3)], floor = 0), 'Wool')
a.done('mesh', ao = 0)
";

const WALK: &str = "
f.grow(cell = .018, tris = 4000)
f.clip('Walk', loop = True).walk(1.3)
f.clip('Run', loop = True).walk(4.5)
";

const CUP: &str = r##"
a = Asset("SM_Cup")
a.box((.1, .1, .1), at=(0, 0, .05), mat="Gold", bev=.01)
a.box((.04, .04, .12), at=(.08, 0, .06), mat="RedPlastic", bev=.004)
a.done(ao=0)
render("Hero", of="SM_Cup", light="icon", size=256, floor="shadow")
"##;

/// A folder of its own, and the disk cache pointed into it, for one cold run.
fn fresh(tag: &str, n: usize) -> PathBuf {
    let d = std::env::temp_dir().join(format!("relay-art-features-{tag}-{}-{n}", std::process::id()));
    let _ = std::fs::remove_dir_all(&d);
    std::fs::create_dir_all(d.join("cache")).unwrap();
    std::env::set_var("XDG_CACHE_HOME", d.join("cache"));
    d
}

/// Runs `f` `runs` times; prints the first run (cold: nothing of it kept yet, in memory or on
/// disk) and the best of the rest (what this process keeps between builds is then used).
fn best(tag: &str, runs: usize, mut f: impl FnMut(&PathBuf) -> usize) {
    if std::env::args().nth(2).is_some_and(|only| !tag.contains(&only)) {
        return;
    }
    let (mut first, mut ms, mut size) = (0f64, f64::MAX, 0);
    for n in 0..runs.max(1) {
        let d = fresh(tag, n);
        let t = Instant::now();
        size = f(&d);
        let took = t.elapsed().as_secs_f64() * 1e3;
        if n == 0 {
            first = took;
        } else {
            ms = ms.min(took);
        }
        let _ = std::fs::remove_dir_all(&d);
    }
    let again = if ms < f64::MAX { format!(",\"again_ms\":{ms:.1}") } else { String::new() };
    println!("{{\"feature\":{tag:?},\"first_ms\":{first:.1}{again},\"triangles\":{size}}}");
}

fn build(src: &str) -> usize {
    let (_, out, _) = Engine::default().build("f.star", src, &[]).unwrap_or_else(|e| panic!("{e}"));
    out.iter().map(|o| o.built.finished.mesh.triangles()).sum()
}

fn figures(src: &str) -> usize {
    let e = Engine::default();
    let r = e.recipe("f.star", src).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).iter().map(|m| m.figure.mesh.triangles()).sum()
}

fn main() {
    let runs: usize = std::env::args().nth(1).and_then(|s| s.parse().ok()).unwrap_or(3);
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let textures = std::fs::read_to_string(root.join("recipes/textures.star")).expect("textures.star");
    best("textures_star", runs, |_| build(&textures));
    // An agent's loop: the same recipe again, and again with one colour changed.
    let engine = Engine::default();
    let warm = |src: &str| engine.build("f.star", src, &[]).unwrap_or_else(|e| panic!("{e}")).1.iter().map(|o| o.built.finished.mesh.triangles()).sum::<usize>();
    let wanted = |tag: &str| std::env::args().nth(2).is_none_or(|only| tag.contains(&only));
    if wanted("textures_star_warm") || wanted("textures_star_one_colour") {
        warm(&textures);
    }
    let mut n = 0;
    best("textures_star_warm", runs, |_| warm(&textures));
    best("textures_star_one_colour", runs, |_| {
        n += 1;
        warm(&textures.replacen("#b98d5a", &format!("#b98d{:02x}", 0x10 + n), 1))
    });
    best("solid_cut_bevel_shatter_lods", runs, |_| build(SOLID));
    best("cloth_blanket_on_box", runs, |_| build(BLANKET));
    best("figure_grow_walk_run", runs, |_| figures(&format!("{MAN}{WALK}f.done()\n")));
    best("cloth_tshirt_worn", runs, |_| figures(&format!("{MAN}f.add(cloth.wear('tshirt', on = f, step = .014), 'Cotton')\nf.done()\n")));
    best("render_icon_256", runs, |d| {
        std::fs::write(d.join("a.star"), CUP).unwrap();
        let v = Service::new(Engine::default()).handle(&json!({"op": "render", "root": d, "path": "a.star", "name": "Hero"}));
        assert_eq!(v["ok"], true, "{v}");
        v["width"].as_u64().unwrap_or(0) as usize
    });
}
