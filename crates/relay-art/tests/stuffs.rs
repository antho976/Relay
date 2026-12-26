//! What makes a ready material read as itself and not as a pattern: water lies level, veins of marble
//! are lines that go somewhere, bricks go round a corner, threads go on from one piece to the next, and a
//! small part keeps its holes round beside a large one.

use relay_art::engine::{Built, Engine};
use relay_art::tex::paint::pixels;
use relay_art::tex::{grain, Kind};
use std::sync::Arc;

fn built(source: &str) -> Arc<Built> {
    let (r, o, _) = Engine::default().build("t.star", source, &[]).unwrap_or_else(|e| panic!("{e}"));
    assert!(r.warnings.is_empty(), "{:?}", r.warnings);
    o[0].built.clone()
}

/// A picture's pixels, three numbers each.
fn picture(b: &Built, kind: Kind) -> (usize, Vec<[u8; 3]>) {
    pixels(b.finished.maps.as_ref().unwrap().get(kind).unwrap()).unwrap()
}

/// One flat square a metre wide, painted.
fn plate(mat: &str) -> Arc<Built> {
    built(&format!("a = Asset('SM_T')\na.box((1, 1, .02), mat='A', bev=0)\na.texture(mats={{'A': {mat}}}, size=512, grain=False).done()"))
}

/// How much its pixels lean on average.
fn lean(b: &Built) -> f64 {
    let (_, n) = picture(b, Kind::Normal);
    n.iter().map(|p| (p[0] as f64 - 128.).hypot(p[1] as f64 - 128.)).sum::<f64>() / n.len() as f64
}

#[test]
fn a_little_rust_is_a_breath_in_the_corners() {
    let rusty = |b: &Built| { let (_, p) = picture(b, Kind::Orm); p.iter().filter(|p| p[2] < 90).count() as f64 / p.len() as f64 };
    let open = |much: f64| rusty(&plate(&format!("tex.like('steel', wear=.25, rust={much})")));
    let (few, much) = (open(0.02), open(0.5));
    assert!(few < 0.002 && much > 0.05, "{few} of an open plate is rust at .02, {much} at .5");
    // A knight's plate, worn and a little dirty, has a stain round its pits and no rust; one that nobody looked after has.
    let round = |look: &str| { let of = |r: &str| rusty(&plate(&format!("tex.like('steel', {look}{r})"))); of("") - of(", rust=0") };
    let (worn, left) = (round("wear=.45, dirt=.4"), round("wear=1, dirt=1, age=.6"));
    assert!(worn < 0.002 && left > 0.02, "{worn} of a worn plate is rust round its pits, {left} of a neglected one");
    // Where water stays there is some of it.
    let step = built("a = Asset('SM_T')\na.box((.3, .3, .02), mat='A', bev=0)\na.box((.12, .12, .05), at=(0, 0, .03), mat='A', bev=0)\na.texture(mats={'A': tex.like('steel', wear=.25, rust=.02)}, size=512, grain=False).done()");
    assert!(rusty(&step) > few && rusty(&step) < 0.03, "{} of a plate with a corner", rusty(&step));
}

/// Blueing is a skin: bright where a hand or a strap goes, and dark on the open plate. Wood goes darker there.
#[test]
fn what_is_handled_is_worn_there_and_as_its_stuff_wears() {
    let made = |mat: &str, used: &str| built(&format!("a = Asset('SM_T')\na.box((1, 1, .02), mat='A', bev=0)\n{used}\na.texture(mats={{'A': {mat}}}, size=512, grain=False).done()"));
    let over = |b: &Built, at: u8| { let (_, p) = picture(b, Kind::Color); p.iter().filter(|p| p[1] > at).count() as f64 / p.len() as f64 };
    let steel = "tex.like('steel', kind='blued', wear=.6, dirt=0, rust=0)";
    let (new, old) = (made(steel, ""), made(steel, "a.used([(-.4, 0, .01), (.4, 0, .01)], r=.12)"));
    // The line is 0.8 of a metre by 0.24: a sixteenth of all that is painted, both sides and more.
    assert!(over(&new, 120) < 0.03 && over(&old, 120) > over(&new, 120) + 0.02, "{} of it is bright, {} where it is used", over(&new, 120), over(&old, 120));
    let mean = |b: &Built| { let (_, p) = picture(b, Kind::Color); p.iter().map(|p| p[1] as f64).sum::<f64>() / p.len() as f64 };
    let wood = "tex.like('wood', kind='walnut', wear=.6)";
    let (new, old) = (made(wood, ""), made(wood, "a.used((0, 0, .01), r=.4)"));
    assert!(mean(&old) < mean(&new) - 1., "{} where hands were, {} where not", mean(&old), mean(&new));
    let fault = |used: &str| Engine::default().build("t.star", &format!("a = Asset('SM_T')\na.box((1, 1, .02), mat='A')\n{used}\na.done()\n"), &[]).err().unwrap().to_string();
    for (used, says) in [("a.used([])", "is a point"), ("a.used((0, 0, 0), r=9)", "2 metres"), ("a.used([(0, 0, 0), (99, 0, 0)], r=.01)", "a larger r")] {
        let e = fault(used);
        assert!(e.contains(says) && e.contains("t.star:3"), "{used}: {e}");
    }
}

#[test]
fn water_lies_level_over_what_it_covers() {
    let bumps = "tex.layer(color='#777777', height=tex.noise('fbm', size=.03) * .004)";
    let dry = plate(&format!("[{bumps}]"));
    let under = plate(&format!("[{bumps}, tex.layer(rough=.05, level=.03)]"));
    assert!(lean(&dry) > 4. && lean(&under) < lean(&dry) * 0.4, "{} dry, {} under water", lean(&dry), lean(&under));
    // And a wet stone has places that shine as water does, and is darker than a dry one.
    let [dry, damp, wet] = ["0", ".5", "1"].map(|n| plate(&format!("tex.like('granite', damp={n})")));
    let shines = |b: &Built| { let (_, p) = picture(b, Kind::Orm); p.iter().filter(|p| p[1] < 26).count() as f64 / p.len() as f64 };
    let bright = |b: &Built| { let (_, p) = picture(b, Kind::Color); p.iter().map(|p| p[1] as f64).sum::<f64>() / p.len() as f64 };
    assert!(shines(&dry) < 0.01 && (0.05..0.75).contains(&shines(&damp)) && shines(&wet) > shines(&damp), "{}, {} and {}", shines(&dry), shines(&damp), shines(&wet));
    assert!(bright(&wet) < bright(&dry) * 0.85, "{} and {}", bright(&dry), bright(&wet));
}

#[test]
fn veins_are_lines_and_come_out_even_on_a_tile() {
    let (_, p) = picture(&plate("[tex.layer(color=tex.ramp(tex.noise('veins', size=.12, warp=.5).step(.9, .98), ['#000000', '#ffffff']))]"), Kind::Color);
    let share = |over: u8| p.iter().filter(|p| p[0] > over).count() as f64 / p.len() as f64;
    // Thin where they are full, with much between them that is none.
    assert!((0.001..0.12).contains(&share(240)) && share(40) < 0.35, "{} full, {} at all", share(240), share(40));

    let (r, ..) = Engine::default().build("t.star", "tex.tile('T_T', [tex.layer(color=tex.ramp(tex.noise('veins', size=.12, warp=.5).step(.9, .98), ['#000000', '#ffffff']))], size=256, metres=1)", &[]).unwrap_or_else(|e| panic!("{e}"));
    let (side, p) = pixels(relay_art::tex::tile(&r.tiles[0]).get(Kind::Color).unwrap()).unwrap();
    let step = |a: usize| (0..side).map(|y| p[y * side + a][0].abs_diff(p[y * side + (a + 1) % side][0]) as u32).sum::<u32>();
    let most = (0..side - 1).map(step).max().unwrap();
    assert!(step(side - 1) <= most + most / 6, "it shows its edge: {} beside {most}", step(side - 1));
}

/// A ball's pieces lie every way in the picture; its threads run up it on all of them.
#[test]
fn threads_go_on_from_piece_to_piece() {
    use relay_mesh::math::{dot, sub, unit, V3};
    let b = built("a = Asset('SM_T')\na.add(solid.ball((.1, .1, .16), seg=48), 'A')\na.texture(mats={'A': tex.like('cloth')}, size=512).done()");
    let (m, maps) = (&b.finished.mesh, b.finished.maps.as_ref().unwrap());
    let ((side, px), uv) = (grain::pixels(maps.get(Kind::Grain).unwrap()).unwrap(), m.v2s("uv").unwrap());
    let (mut along, mut all) = (0f32, 0f32);
    for f in (0..m.faces()).filter(|f| m.face_normal(*f)[2].abs() < 0.5) {
        let t = [0, 1, 2].map(|c| [uv[f * 3 + c][0], uv[f * 3 + c][1]]);
        let v: Vec<V3> = m.face_verts(f).iter().map(|v| m.positions[*v as usize]).collect();
        let at = [0, 1].map(|k| (t[0][k] + t[1][k] + t[2][k]) / 3.);
        let p = px[((1. - at[1]) * side as f32) as usize * side + (at[0] * side as f32) as usize];
        // The thread's way in the picture (down), carried onto the face.
        let (s, c) = (p[2] as f32 * std::f32::consts::PI / 254.).sin_cos();
        let (d, h, way) = ([t[1][0] - t[0][0], t[1][1] - t[0][1]], [t[2][0] - t[0][0], t[2][1] - t[0][1]], [c, -s]);
        let det = d[0] * h[1] - d[1] * h[0];
        let (a, b) = ((way[0] * h[1] - way[1] * h[0]) / det, (d[0] * way[1] - d[1] * way[0]) / det);
        let (e, g) = (sub(v[1], v[0]), sub(v[2], v[0]));
        let on = unit(std::array::from_fn(|k| e[k] * a + g[k] * b));
        let n = m.face_normal(f);
        let up = unit(sub([0., 0., 1.], n.map(|x| x * n[2])));
        let w = m.face_area(f);
        along += dot(on, up).abs() * w;
        all += w;
    }
    assert!(along / all > 0.9, "{}: on some pieces the threads go another way", along / all);
}

/// A small ring beside a large rough block: the ring's hole stays a circle, however few there are for both.
#[test]
fn a_small_part_keeps_its_shape_beside_a_large_one() {
    let b = built("a = Asset('SM_T')\na.add(solid.box((1, 1, 1), at=(0, 0, .5), bev=.01).weather('stone', age=.6), 'A')\na.add(solid.cyl(.05, .02, seg=48).cut(solid.cyl(.03, .1, seg=48)).weather('metal', age=.2), 'B', at=(0, 0, 1.4))\na.done(tris=4000)");
    let m = &b.finished.mesh;
    let mut round = Vec::new();
    for f in 0..m.faces() {
        let v: Vec<_> = m.face_verts(f).iter().map(|v| m.positions[*v as usize]).collect();
        for k in 0..3 {
            let (a, b) = (v[k], v[(k + 1) % 3]);
            // An edge of the hole: how much nearer its middle lies than its ends do.
            if a[2] > 1.2 && [a, b].iter().all(|p| p[0].hypot(p[1]) < 0.034) {
                round.push(1. - ((a[0] + b[0]) / 2.).hypot((a[1] + b[1]) / 2.) / ((a[0].hypot(a[1]) + b[0].hypot(b[1])) / 2.));
            }
        }
    }
    let worst = round.iter().copied().fold(0f32, f32::max);
    assert!(round.len() > 40 && worst < 0.1, "{} edges round the hole, and one cuts off {worst} of it", round.len());
}
