//! Copies, sweeps, ropes, chains, faces, melting and mending: sound meshes of the size they should be,
//! the same every time, and an answer that says what to do where one cannot be made.

use relay_art::engine::Engine;
use relay_mesh::Report;

fn built(expr: &str, done: &str) -> (Report, usize, Vec<usize>) {
    let src = format!("a = Asset('SM_X')\na.add({expr}, 'Wood')\na.done(ao = 0, {done})\n");
    let (_, out, _) = Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{expr}: {e}"));
    let again = Engine::default().build("t.star", &src, &[]).unwrap().1;
    assert!(out[0].built.glb == again[0].built.glb, "{expr}: the same bytes each time");
    let b = &out[0].built;
    (b.report.clone(), b.finished.collision.len(), b.lods.iter().map(|l| l.0).collect())
}

fn made(expr: &str) -> Report { built(expr, "collide = 'none'").0 }

fn fault(expr: &str) -> String {
    let src = format!("a = Asset('SM_X')\na.add({expr}, 'Wood')\na.done()\n");
    Engine::default().build("t.star", &src, &[]).err().unwrap_or_else(|| panic!("{expr} should fail")).to_string()
}

fn size(r: &Report) -> [f64; 3] { std::array::from_fn(|k| (r.bbox_max[k] - r.bbox_min[k]) as f64) }

fn near(got: f64, want: f64, by: f64, what: &str) {
    assert!((got - want).abs() <= want.abs() * by + 1e-9, "{what}: {got}, wanted {want}");
}

#[test]
fn copies_stand_where_they_should() {
    let r = made("solid.box((.1, .1, .1)).array(5, (.2, 0, 0))");
    assert!(r.closed && r.shells == 5, "{r:?}");
    near(size(&r)[0], 0.9, 1e-5, "five in a row");
    let r = made("solid.box((.1, .1, .1)).array((3, 4, 2), (.2, .3, .5))");
    assert_eq!(r.shells, 24);
    let r = made("solid.box((.1, .1, .1)).around(6, r = 1)");
    assert_eq!(r.shells, 6);
    near(size(&r)[0], 2.1, 1e-4, "round");
    let r = made("solid.box((.02, .02, .3), at = (0, 0, .15)).along([(0, 0, 0), (2, 0, 0)], n = 11)");
    assert_eq!(r.shells, 11);
    near(size(&r)[0], 2.02, 1e-3, "from end to end");
    let r = made("solid.box((1, .2, .2), at = (.3, 0, 0)).mirror('x', weld = True)");
    assert!(r.closed && r.shells == 1);
    near(r.volume, 1.6 * 0.04, 1e-3, "both halves as one");
}

#[test]
fn what_is_strewn_lies_on_the_ground_and_not_in_one_another() {
    let r = made("solid.scatter([solid.box((.1, .1, .1), at = (0, 0, .05))], on = solid.box((4, 4, .1), at = (0, 0, -.05)), n = 60, slope = (0, 30), scale = (1, 1))");
    assert!(r.shells > 40 && r.shells <= 60, "{}", r.shells);
    assert!(r.bbox_min[2] > -0.02 && r.bbox_max[2] < 0.12, "{r:?}");
}

#[test]
fn sweeps_ropes_and_chains() {
    let r = made("solid.sweep('square', [(0, 0, 0), (1, 0, 0)], size = .1)");
    assert!(r.closed);
    near(r.volume, 0.01, 1e-3, "a bar");
    let cone = made("solid.sweep('round', path.even([(0, 0, 0), (0, 0, 1)], n = 20), size = .2, scale = lambda t: 1 - t, seg = 64)");
    near(cone.volume, std::f64::consts::PI * 0.01 / 3., 0.02, "a cone");
    let rope = made("solid.rope([(0, 0, 0), (0, 0, 1)], r = .02)");
    assert!(rope.closed && rope.shells == 3);
    let long = made("solid.rope([(0, 0, 0), (0, 0, 40)], r = .02)");
    assert!(long.triangles < rope.triangles * 40, "a long rope is plainer: {} and {}", long.triangles, rope.triangles);
    // Links are each their own, and each goes through the next: the hull of one holds a part of its neighbour.
    let chain = made("solid.chain(path.hang((-.5, 0, 0), (.5, 0, 0), slack = .2), wire = .01)");
    assert!(chain.closed && chain.shells > 20);
    near(size(&chain)[0], 1.0, 0.06, "hung between its two ends");
    assert!(made("solid.spring(.02, .1, turns = 6)").closed && made("solid.bolt(.01, .05, thread = .03)").closed && made("solid.nut(.01)").closed);
}

#[test]
fn a_chains_links_do_not_cut_into_each_other() {
    // As one body it is as large as its links together: nothing of one is inside another.
    let apart = made("solid.chain([(0, 0, 0), (.3, 0, 0)], wire = .01, seg = 8)");
    let one = made("solid.box((.001, .001, .001), at = (0, 0, 1)).join(solid.chain([(0, 0, 0), (.3, 0, 0)], wire = .01, seg = 8))");
    near(one.volume - 1e-9, apart.volume, 1e-3, "links as one body");
}

#[test]
fn parts_have_the_size_they_are_called_for() {
    let g = made("solid.gear(20, .01, t = .02)");
    assert!(g.closed);
    near(size(&g)[0], 0.2 + 0.02, 0.02, "a gear's outside is its pitch circle and a tooth's head each side");
    let t = made("solid.text('HI', .1, t = .02)");
    assert!(t.closed && t.shells == 2);
    near(size(&t)[1], 0.1, 0.05, "a capital's height");
    let s = made("solid.svg('M0 0H10V20H0ZM2 2V18H8V2Z', .2, t = .01)");
    assert!(s.closed && s.genus == Some(1), "a hole stays a hole: {s:?}");
    assert!(made("solid.grille(.4, .3, .03)").genus.unwrap_or(0) > 20);
    assert!(fault("solid.text('', .1)").contains("text"));
}

#[test]
fn faces_worked_on() {
    let r = made("solid.box((1, 1, 1)).inset(.1, .1, side = 'top')");
    assert!(r.closed);
    near(r.volume, 1. - 0.8 * 0.8 * 0.1, 0.01, "a panel sunk in");
    let r = made("solid.box((1, 1, 1)).extrude(.5, side = 'top')");
    near(r.volume, 1.5, 1e-3, "drawn up");
    let r = made("solid.box((1, 1, 1)).grooves(at = 0, w = .05, deep = .02)");
    assert!(r.closed && r.volume < 1.);
    let studs = made("solid.box((.5, .3, .02)).rivets(.05, r = .005, side = 'top', inset = .02)");
    assert!(studs.shells >= 20 && studs.bbox_min[2] > 0., "{studs:?}");
}

#[test]
fn form_and_skin() {
    let two = "solid.ball(.2, seg = 48).blend(solid.ball(.2, at = (.3, 0, 0), seg = 48), r = .1)";
    let r = made(two);
    assert!(r.closed && r.shells == 1);
    let apart = made("solid.ball(.2, seg = 48).join(solid.ball(.2, at = (.3, 0, 0), seg = 48))");
    assert!(r.volume > apart.volume * 1.01, "the melt fills the crease");
    // Edges far from the melt are where they were.
    let b = made("solid.box((.4, .3, .2)).blend(solid.cyl(.05, .4), r = .04)");
    near(size(&b)[0], 0.4, 1e-3, "a melted box is as wide");
    near(made("solid.box((.4, .3, .2)).offset(.02)").bbox_max[0] as f64, 0.22, 0.01, "grown");
    let r = made("solid.box((.4, .3, .2)).remesh(.05)");
    assert!(r.closed);
    near(r.volume, 0.024, 1e-4, "remeshed, it is the same box");
    let wrapped = made("solid.box((.2, .2, .01)).dense(.02).wrap(solid.ball(.3, seg = 48), way = (0, 0, -1), offset = .002)");
    assert!(wrapped.bbox_max[2] > 0.3 && wrapped.bbox_min[2] > 0.2, "{wrapped:?}");
    let bent = made("solid.box((1, .04, .1)).follow(path.circle(.2), closed = True)");
    near(size(&bent)[0], 0.44, 0.03, "round in a ring");
}

#[test]
fn junk_is_mended_and_set_to_size() {
    // A box with a side gone and another turned over.
    let junk = "solid.mesh([(0,0,0),(1,0,0),(1,1,0),(0,1,0),(0,0,1),(1,0,1),(1,1,1),(0,1,1)], [(0,2,1),(0,3,2),(0,1,5),(0,5,4),(1,6,2),(1,6,5),(2,3,7),(2,7,6),(3,0,4),(3,4,7)])";
    let r = made(&format!("{junk}.mend()"));
    assert!(r.closed, "{r:?}");
    near(r.volume, 1., 1e-4, "whole again");
    let r = made(&format!("{junk}.mend().fit(height = 2, pivot = 'base')"));
    near(size(&r)[2], 2., 1e-5, "as high as was asked");
    assert!(r.bbox_min[2].abs() < 1e-5 && (r.bbox_min[0] + r.bbox_max[0]).abs() < 1e-5);
}

#[test]
fn collision_and_sparser_versions_by_themselves() {
    let l = "solid.box((1, .2, .2)).join(solid.box((.2, 1, .2), at = (.4, .4, 0)))";
    assert_eq!(built(l, "collide = 'box'").1, 1);
    assert_eq!(built(l, "collide = 'capsule'").1, 1);
    let n = built(l, "collide = 'convex', hulls = 4").1;
    assert!((2..=4).contains(&n), "an L is at least two: {n}");
    let lods = built("solid.ball(.5, seg = 96)", "collide = 'none', lods = 'auto'").2;
    assert!(lods.len() >= 2 && lods.windows(2).all(|w| w[1] < w[0]), "{lods:?}");
    assert!(built("solid.box((1, 1, 1))", "collide = 'none', lods = 'auto'").2.is_empty(), "a box has nothing to lose");
}

#[test]
fn odd_input_is_answered_in_words() {
    for (bad, says) in [
        ("solid.box((1, 1, 1)).array(0, (1, 0, 0))", ""),
        ("solid.box((1, 1, 1)).around(-3)", ""),
        ("solid.rope([(0, 0, 0)], .01)", ""),
        ("solid.rope([(0, 0, 0), (0, 0, 0)], .01)", "differ"),
        ("solid.sweep('sqare', [(0, 0, 0), (1, 0, 0)], .1)", "square"),
        ("solid.sweep('square', [(0, 0, 0), (1, 0, 0)], size = 0)", ""),
        ("solid.chain([(0, 0, 0), (1, 0, 0)], wire = .01, length = .02)", "longer"),
        ("solid.gear(2, .01, t = .02)", ""),
        ("solid.svg('hello', 1, t = .01)", ""),
        ("solid.spring(.02, float('nan'), turns = 6)", ""),
        ("solid.box((1, 1, 1)).inset(5, .1)", ""),
        ("solid.box((1, 1, 1)).aray(3, (1, 0, 0))", "array"),
        ("solid.sheet([(0, 0), (1, 0), (1, 1)], [], .1).blend(r = -1)", ""),
        ("solid.surface(lambda u, v: (u, v, 0)).remesh(voxel = .05)", "thicken"),
    ] {
        let e = fault(bad);
        assert!(e.contains(says) && !e.contains("panick"), "{bad}: {e}");
    }
}

/// Every example in the topic, and the recipe it names, build with nothing wrong.
#[test]
fn the_topics_example_builds() {
    let doc = relay_art::spec::topic("modelling").unwrap();
    let src = doc.split("```\n").nth(1).unwrap().trim_end_matches("```");
    let (_, out, _) = Engine::default().build("t.star", src, &[]).unwrap_or_else(|e| panic!("{e}"));
    assert!(out[0].built.report.triangles > 500);
    // All but its stone, whose pictures take a while to paint.
    let all = include_str!("../recipes/modelling.star");
    let (recipe, out, _) = Engine::default().build("modelling.star", all, &["SM_RopeBridge", "SM_Hatch", "SM_GearTrain", "SM_ChainLamp", "SM_Horn"].map(String::from)).unwrap_or_else(|e| panic!("{e}"));
    for o in &out {
        let bad: Vec<String> = relay_art::check::check(&o.built, recipe.assets.iter().find(|a| a.name == o.name), relay_art::check::Config::default().rules_for(&o.name)).findings.iter().filter(|f| f.severity == relay_art::check::Severity::Error).map(|f| f.message.clone()).collect();
        assert!(bad.is_empty(), "{}: {bad:?}", o.name);
    }
}

/// A loop that adds one thing after another is as good as one call: it neither nests them nor runs out of stack.
#[test]
fn a_thousand_things_are_added_in_a_loop() {
    let src = "s = solid.ball(.01, seg=6)\nfor i in range(1500):\n    s = s.add(solid.ball(.01, at=(i * .03, 0, 0), seg=6))\na = Asset('SM_X')\na.add(s, 'Wood')\na.done(ao=0, collide='none')\n";
    let one = "a = Asset('SM_X')\na.add(solid.ball(.01, seg=6).add(*[solid.ball(.01, at=(i * .03, 0, 0), seg=6) for i in range(1500)]), 'Wood')\na.done(ao=0, collide='none')\n";
    let of = |s: &str| Engine::default().build("t.star", s, &[]).unwrap_or_else(|e| panic!("{e}")).1;
    assert!(of(src)[0].built.glb == of(one)[0].built.glb, "one by one and all at once are the same thing");
}
