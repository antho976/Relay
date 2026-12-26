//! Works named in one word: whole, the same each time, seated on what they stand on; and the checks that tell where parts do not fit.

use relay_art::engine::Engine;
use relay_mesh::Mesh;

fn thing(text: &str) -> Mesh {
    let src = format!("a = Asset('SM_X')\n{text}\na.done(ao=0, collide='none')\n");
    let one = || Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{text}: {e}")).1;
    let (a, b) = (one(), one());
    assert!(a[0].built.glb == b[0].built.glb, "{text}: the same bytes each time");
    a[0].built.finished.mesh.clone()
}

/// What a check says of a recipe, with the line it is said of.
fn said(check: &str, text: &str) -> Vec<String> {
    let src = format!("a = Asset('SM_X')\n{text}\na.done(ao=0, collide='none')\n");
    let (r, out, _) = Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{e}"));
    let c = relay_art::check::Config::parse("[defaults]\nclose = true\n").unwrap();
    relay_art::check::check(&out[0].built, r.assets.first(), c.rules_for("SM_X")).findings.iter().filter(|f| f.check == check).map(|f| format!("{} {}", f.message, f.at.as_ref().map_or(0, |a| a.line))).collect()
}

const WORDS: [&str; 15] = ["carving('panel')", "carving('crest')", "carving('rosette')", "carving('drop')", "carving('frieze')", "carving('corner')", "carving('leaf')", "burner()", "burner(flame=0)", "cage()", "typebars()", "column('twist')", "column('fluted')", "clock(name='HALL')", "handle('leather')"];

#[test]
fn works_are_light_right_side_out_and_the_same_each_time() {
    for w in WORDS {
        let m = thing(&format!("a.add(forge.{w})"));
        let r = m.weld(1e-6).report();
        assert!((60..200_000).contains(&m.faces()), "{w}: {} triangles", m.faces());
        assert_eq!(r.flipped_edges, 0, "{w} has faces turned over against each other");
        assert!(r.volume > 0., "{w} is inside out: {}", r.volume);
    }
}

#[test]
fn a_column_bears_on_what_is_under_and_over_it() {
    for k in ["round", "vase", "twist", "fluted"] {
        let (lo, hi) = thing(&format!("a.add(forge.column('{k}', high=.2, r=.012))")).bounds().unwrap();
        assert!(lo[2].abs() < 3e-4 && (hi[2] - 0.2).abs() < 1e-5, "{k}: {} to {}", lo[2], hi[2]);
        assert!((hi[0] - 0.012 * 1.42).abs() < 1e-4, "{k}: its block is {} to a side", hi[0]);
    }
}

#[test]
fn a_clock_tells_the_time_it_is_given() {
    let tip = |t: &str| -> [f32; 2] {
        let m = thing(&format!("a.add(forge.clock(r=.1, time={t}).solid('Needle'), 'Steel')"));
        let p = m.positions.iter().max_by(|a, b| a[0].hypot(a[2]).total_cmp(&b[0].hypot(b[2]))).unwrap();
        [p[0], p[2]]
    };
    let (three, noon) = (tip("(4, 15)"), tip("(12, 0)"));
    assert!(three[0] > 0.07 && three[1].abs() < 0.003, "a quarter past: {three:?}");
    assert!(noon[1] > 0.07 && noon[0].abs() < 0.003, "noon: {noon:?}");
    let src = "a = Asset('SM_X')\na.add(forge.clock(time=(10, 75)))\na.done()\n";
    assert!(Engine::default().build("t.star", src, &[]).is_err());
}

#[test]
fn a_screw_under_a_dial_is_told_with_its_line() {
    let of = |x: f64| said("buried", &format!("board = solid.box((.4, .02, .3), at=(0, .01, 0))\nplate = solid.box((.3, .004, .2), at=(0, -.002, 0))\na.add(board, 'Oak')\na.add(plate, 'Steel')\na.add(forge.fasten(plate, board, 'screws', r=.004, inset=.012), 'Steel')\na.add(forge.dial(.03, scale=(0, 10, 1)).move(at=({x}, -.004, .06)))"));
    let over = of(0.118);
    assert!(over.len() == 1 && over[0].contains("Case") && over[0].ends_with(" 6"), "{over:?}");
    // Between two of them there is room.
    assert_eq!(of(0.035), Vec::<String>::new());
}

#[test]
fn a_hollow_nobody_sees_is_called_one() {
    let hid = said("inside_out", "a.add(solid.box((.2, .2, .2)).cut(solid.box((.05, .05, .05))), 'Steel')");
    assert!(hid.len() == 1 && hid[0].contains("hollow") && hid[0].ends_with(" 2"), "{hid:?}");
}

#[test]
fn a_flat_spline_is_an_outline() {
    let m = thing("a.add(solid.sheet(path.spline([(0, 0), (.1, 0), (.1, .1), (0, .1)], 30, closed=True), [], .01), 'Steel')");
    assert_eq!(m.weld(1e-6).report().open_edges, 0);
}
