//! Sculpting: bodies stay closed and whole, marks are where the work was and go where the body
//! goes, the light mesh keeps the shape and its pictures the detail.

use relay_art::engine::Engine;
use relay_art::sculpt::net::{thin, Net};
use relay_art::shapes::shape_mesh;
use relay_art::tex::{paint::pixels, Kind};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit};
use relay_mesh::Mesh;

fn try_made(expr: &str) -> Result<Mesh, String> {
    let r = relay_art::eval("t.star", &format!("a = Asset('SM_X')\na.add({expr}, 'A')\na.done()\n")).map_err(|e| e.to_string())?;
    shape_mesh(&r.assets[0].parts[0].shape, &Default::default())
}

fn made(expr: &str) -> Mesh {
    try_made(expr).unwrap_or_else(|e| panic!("{expr}: {e}"))
}

fn mean(m: &Mesh, mark: &str) -> f32 {
    m.f32s(&format!("mark:{mark}")).map_or(0., |v| v.iter().sum::<f32>() / v.len() as f32)
}

/// How many edges go through a face that is none of theirs.
fn crossings(m: &Mesh) -> usize {
    let tree = Bvh::of(m);
    let mut n = 0;
    for f in 0..m.faces() {
        let v = m.face_verts(f);
        for k in 0..3 {
            let (a, b) = (m.positions[v[k] as usize], m.positions[v[(k + 1) % 3] as usize]);
            let d = sub(b, a);
            // A little short of its ends, which its own neighbours hold.
            let Some(h) = tree.segment_hits(add(a, mul(d, 0.02)), add(a, mul(d, 0.98))) else { continue };
            let w = m.face_verts(h.tri as usize);
            if !v.iter().any(|x| w.contains(x)) {
                n += 1;
            }
        }
    }
    n
}

const ALL: [&str; 12] = [
    "solid.box((1, .5, .5)).weather('stone', seed=5, fine=.012)",
    "solid.box((1.2, .2, .05)).weather('wood', age=.9, fine=.006)",
    "solid.box((.6, .05, .008)).weather('metal', age=1, fine=.0015)",
    "solid.lathe([(0, 0), (.1, 0), (.13, .12), (.09, .25), (.08, .25), (.12, .12), (.09, .01), (0, .01)], seg=48).weather('clay', fine=.0025)",
    "solid.box((.4, .3, .2)).cut(solid.box((.3, .2, .3))).worn(.02).chips(12, .04, fine=.005)",
    "solid.box((1, .2, .05)).snap((.3, 0, 0), (1, .2, 0), grain='x', fine=.005)",
    "solid.cyl(.05, .3, seg=48).snap((0, 0, .1), (0, .2, 1), fine=.002)",
    "solid.cyl(.03, .15, seg=64).drips(pool=.02, fine=.0012)",
    "solid.ball(.2, seg=48).chips(8).pits().dents().cracks(fine=.004)",
    "solid.box((.5, .5, .5)).tooled(fine=.006)",
    "solid.box((.3, .3, .3)).push((tex.noise('fbm', .1) - .5) * .06, fine=.004)",
    "solid.tube([(0, 0, 0), (0, .3, 0), (.2, .4, .2)], .03, seg=24, bend=.1).worn(.01).pits(fine=.003)",
];

#[test]
fn every_tool_leaves_a_closed_body_that_does_not_cross_itself() {
    for e in ALL {
        let m = made(e);
        let r = m.report();
        assert!(r.closed && r.non_manifold_edges == 0 && r.flipped_edges == 0 && r.inside_out_shells == 0 && r.shells == 1, "{e}: {r:?}");
        let n = crossings(&m);
        assert!(n * 4000 <= m.faces(), "{e}: {n} crossings in {} faces", m.faces());
        // And so does what the game gets of it.
        let low = thin(&m, 4000, false);
        let r = low.report();
        assert!(r.closed && r.non_manifold_edges == 0 && r.triangles <= 4200, "{e} thinned: {r:?}");
    }
}

#[test]
fn the_same_every_time() {
    for e in &ALL[..8] {
        let (a, b) = (made(e), rayon::ThreadPoolBuilder::new().num_threads(3).build().unwrap().install(|| made(e)));
        assert!(a == b, "{e}");
    }
}

#[test]
fn it_takes_off_what_it_says_and_no_more() {
    let v = |e: &str| made(e).report().volume;
    let plain = 0.125;
    let worn = v("solid.box((.5, .5, .5)).worn(.03, uneven=0, fine=.005)");
    // Twelve edges, each short of (4 - pi) / 4 r^2 a metre.
    let lost = 6. * 0.2146 * 0.03 * 0.03;
    assert!((plain - worn) > lost * 0.6 && (plain - worn) < lost * 1.5, "{} of {lost}", plain - worn);
    let half = v("solid.box((.5, .5, .5)).snap((0, 0, 0), (1, 0, 0), fine=.006)");
    assert!((half - plain / 2.).abs() < 0.01, "{half}");
    // Flat where nothing was done: a side's middle is where it was.
    let m = made("solid.box((.5, .5, .5)).worn(.02, fine=.006)");
    let off = m.positions.iter().filter(|p| p[0].abs() < 0.2 && p[1].abs() < 0.2 && p[2] > 0.2).map(|p| (p[2] - 0.25).abs()).fold(0., f32::max);
    assert!(off < 2e-5, "{off}");
}

#[test]
fn marks_are_where_the_work_was_and_stay() {
    let m = made("solid.box((.5, .5, .5)).chips(6, .06, seed=2, fine=.006)");
    let b = m.f32s("mark:broken").unwrap();
    let on_side = |p: &[f32; 3]| p.iter().any(|x| (x.abs() - 0.25).abs() < 1e-3);
    for (p, b) in m.positions.iter().zip(b) {
        assert!(if *b > 0.9 { !on_side(p) || p.iter().filter(|x| x.abs() > 0.23).count() > 1 } else { *b > 0.02 || on_side(p) }, "{p:?} {b}");
    }
    let e = "solid.box((.4, .4, .4)).mark('low', tex.axis('z').step(0, .1), fine=.02)";
    let half = |m: &Mesh, turn: usize| { let v = m.f32s("mark:low").unwrap_or_else(|| panic!("lost")); m.positions.iter().zip(v).all(|(p, v)| if p[turn] > 0.11 { *v > 0.95 } else if p[turn] < -0.01 { *v < 0.05 } else { true }) };
    assert!(half(&made(e), 2));
    for (then, turn) in [(".cut(solid.box((.1, .1, 1)))", 2), (".join(solid.box((.1, .1, .1), at=(.2, 0, -.1)))", 2), (".dense(.01)", 2), (".fewer(tris=300)", 2), (".move(rot=(0, 90, 0))", 0), (".smooth()", 2), (".worn(.02)", 2), (".thicken(.02)", 2)] {
        assert!(half(&made(&format!("{e}{then}")), turn), "{then}");
    }
    let m = made("solid.cyl(.03, .15, seg=64).drips(pool=.02, fine=.0015)");
    let r = m.f32s("mark:run").unwrap();
    assert!(m.positions.iter().zip(r).filter(|(p, _)| p[0].hypot(p[1]) > 0.034).all(|(_, r)| *r > 0.8));
    assert!(mean(&m, "run") > 0.2 && mean(&m, "run") < 0.95);
    // The puddle lies on the ground and nowhere under it.
    assert!(m.bounds().unwrap().0[2] > -0.0755, "{:?}", m.bounds());
}

#[test]
fn a_blade_keeps_its_edge() {
    let m = made("solid.box((.05, .004, .5)).weather('metal', age=.6, seed=3)");
    let (lo, hi) = m.bounds().unwrap();
    assert!(hi[0] - lo[0] > 0.0495 && hi[2] - lo[2] > 0.499, "{lo:?} {hi:?}");
    // Bitten in places, by a millimetre or so.
    let mut rows = vec![0f32; 250];
    m.positions.iter().for_each(|p| { let r = &mut rows[((p[2] + 0.25) * 499.) as usize]; *r = r.max(p[0]) });
    let deep = rows[2..248].iter().filter(|x| **x < 0.0245).count();
    assert!((3..120).contains(&deep), "{deep}");
}

#[test]
fn thinned_it_keeps_its_outline() {
    let m = made("solid.box((1, .5, .5)).weather('stone', seed=5, fine=.006)");
    let low = thin(&m, 8000, true);
    let tree = Bvh::of(&low);
    let far = m.positions.iter().step_by(7).map(|p| tree.nearest(*p, 1.).unwrap().0).fold(0., f32::max);
    assert!(low.faces() <= 8000 && far < 0.02, "{far}");
    let n = Net::bare(&low);
    let ways = n.normals(&n.round());
    let folded = n.tris.iter().filter(|t| { let [a, b, c] = t.map(|v| n.p[v as usize]); let f = unit(cross(sub(b, a), sub(c, a))); t.iter().any(|v| dot(f, ways[*v as usize]) < 0.) }).count();
    assert!(folded < 5, "{folded} folded");
}

fn built(src: &str) -> std::sync::Arc<relay_art::engine::Built> {
    let (_, out, _) = Engine::default().build("t.star", src, &[]).unwrap_or_else(|e| panic!("{e}"));
    out[0].built.clone()
}

#[test]
fn baked_without_being_asked() {
    // One flat side carries a groove no light mesh has points for.
    let src = |fine: &str| format!("a = Asset('SM_X')\ng = tex.stamp((0, 0, .1), .1, 'square', soft=.004)\na.add(solid.box((.4, .4, .2)).push(-.004 * g, low=g, fine={fine}), 'A')\na.texture({{'A': tex.layer(color=tex.ramp(tex.mark('low'), ['#808080', '#ff0000']), rough=.5)}}, size=512).done(tris=300)\n");
    let b = built(&src(".002"));
    let f = &b.finished;
    assert!(f.mesh.faces() <= 320, "{}", f.mesh.faces());
    let maps = f.maps.as_ref().unwrap();
    assert!(maps.said.missed.unwrap() < 0.002, "{:?}", maps.said);
    let (n, color) = pixels(maps.get(Kind::Color).unwrap()).unwrap();
    let (_, normal) = pixels(maps.get(Kind::Normal).unwrap()).unwrap();
    // The mark is in the colour, a hundredth of a square metre of .64.
    let red = color.iter().filter(|p| p[0] > 200 && p[1] < 60).count() as f32 / (n * n) as f32 / maps.said.coverage;
    assert!((red - 0.0156).abs() < 0.004, "{red}");
    // And the groove's four walls in the normals: tilted four ways, flat elsewhere.
    let tilted = |k: usize, up: bool| normal.iter().filter(|p| if up { p[k] > 170 } else { p[k] < 86 }).count();
    assert!([(0, true), (0, false), (1, true), (1, false)].iter().all(|(k, up)| tilted(*k, *up) > 40), "{:?}", [(0, true), (0, false), (1, true), (1, false)].map(|(k, up)| tilted(k, up)));
    let flat = normal.iter().filter(|p| p[2] > 250).count();
    assert!(flat as f32 > 0.7 * (n * n) as f32, "{flat}");
}

#[test]
fn how_many_triangles_is_what_was_asked() {
    let tris = |then: &str, done: &str| built(&format!("a = Asset('SM_X')\na.add(solid.box((1, .5, .5)).weather('stone', fine=.01){then}, 'A')\na.done({done})\n")).finished.mesh.faces();
    assert!(tris("", "tris=3000") <= 3100 && (18_000..20_100).contains(&tris("", "tris=20000")));
    assert!(tris(".fewer(tris=1500)", "") <= 1600);
    let own = tris("", "");
    assert!((5_000..45_000).contains(&own), "{own}");
}

#[test]
fn sizes_and_words_that_cannot_be_are_said() {
    let bad = |e: &str| try_made(e).err().unwrap_or_else(|| panic!("{e} should fail"));
    assert!(bad("solid.box((1, 1, 1)).weather('ston')").contains("stone"));
    assert!(bad("solid.box((1, 1, 1)).push(tex.raised(.01, .001))").contains("tex.edge"));
    assert!(bad("solid.box((1, 1, 1)).mark('dirty', 1)").contains("broken"));
    assert!(bad("solid.box((1, 1, 1)).worn(.01, fine=.0002)").contains("fits"));
    assert!(bad("solid.surface(lambda u, v: (u, v, 0)).worn(.01)").contains("thicken"));
    assert!(bad("solid.box((1, 1, 1)).snap((0, 0, 0), (0, 0, 0))").contains("way"));
    assert!(bad("solid.box((1, 1, 1)).snap((5, 0, 0), (-1, 0, 0), fine=.02)").contains("nothing is left"));
    assert!(len([1., 0., 0.]) == 1.);
}

#[test]
fn what_a_figure_holds_is_light_and_baked() {
    let src = "f = Figure('SK_X')\nf.bone('root')\nf.bone('hinge', 'root', at=(-.4, 0, 0))\nf.add(solid.box((.8, .05, 1.2), at=(0, 0, .6)).weather('wood', fine=.004), 'Oak', bone='hinge')\nf.texture({'Oak': tex.layer(color=tex.ramp(tex.mark('low'), ['#c0c0c0', '#000000']))}, size=512).done()\n";
    let e = Engine::default();
    let r = e.recipe("t.star", src).unwrap();
    let f = e.figures(None, &r, &[]).unwrap().remove(0).figure;
    assert!(f.mesh.faces() <= 12_500, "{}", f.mesh.faces());
    let maps = f.maps.as_ref().unwrap();
    assert!(maps.said.missed.is_some_and(|m| m < 0.01), "{:?}", maps.said);
    let (_, normal) = pixels(maps.get(Kind::Normal).unwrap()).unwrap();
    assert!(normal.iter().filter(|p| p[0].abs_diff(128) > 12).count() > 5_000);
}

#[test]
fn a_large_piece_laid_flat_keeps_its_shape() {
    // Thousands of faces in one piece drift while they are fitted: none may come out squeezed to nothing.
    let b = built("a = Asset('SM_X')\na.add(solid.cyl(.15, .4, seg=128).weather('clay', age=.4, seed=6, fine=.004), 'A')\na.texture({'A': tex.like('clay')}, size=256).done(tris=30000)\n");
    let said = &b.finished.maps.as_ref().unwrap().said;
    assert!(said.worst_stretch < 1.4 && said.pieces < 200, "{said:?}");
}
