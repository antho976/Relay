//! What a smith makes: lames that move with the body, a helmet that opens, straps that go round, blades that are
//! ground, scabbards that hang, and fasteners that sit where one thing lies on another.

use relay_art::engine::Engine;
use relay_art::rig::{globals, Figure};
use relay_mesh::math::{add, dot, len, mul, sub, V3};
use relay_mesh::Mesh;
use std::collections::{BTreeSet, HashMap};
use std::sync::Arc;

const MAN: &str = "f = Figure('SK_Man')\nf.human(tris=9000)\n";

fn worn(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{MAN}{text}")).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
}

/// A thing built twice from nothing, the same both times.
fn thing(text: &str) -> Mesh {
    let src = format!("a = Asset('SM_X')\n{text}\na.done(ao=0, collide='none')\n");
    let one = || Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{text}: {e}")).1;
    let (a, b) = (one(), one());
    assert!(a[0].built.glb == b[0].built.glb, "{text}: the same bytes each time");
    a[0].built.finished.mesh.clone()
}

fn fault(text: &str) -> String {
    let src = format!("a = Asset('SM_X')\n{text}\na.done(ao=0)\n");
    Engine::default().build("t.star", &src, &[]).err().unwrap_or_else(|| panic!("{text} should fail")).to_string()
}

fn bone(f: &Figure, name: &str) -> usize { f.joints.iter().position(|j| j.name == name).unwrap_or_else(|| panic!("no bone {name} in {:?}", f.joints.iter().map(|j| &j.name).collect::<Vec<_>>())) }

fn points(m: &Mesh, mat: u32) -> Vec<V3> {
    let mats = m.u32s("mat").unwrap();
    (0..m.faces()).filter(|f| mats[*f] == mat).flat_map(|f| m.face_verts(f).to_vec()).collect::<BTreeSet<u32>>().into_iter().map(|v| m.positions[v as usize]).collect()
}

/// How many separate bodies a material's faces make.
fn bodies(m: &Mesh, mat: u32) -> usize {
    let mats = m.u32s("mat").unwrap();
    m.select_faces(|f| mats[f] == mat).compact().weld(1e-6).report().shells
}

#[test]
fn lames_move_with_the_body_and_the_visor_turns() {
    let f = worn("f.armor('full', 'Steel', trim='Gold')\nf.helmet('armet', 'Steel')\nf.done()\nc = f.clip('Sit', seconds=1)\nfor s in ['l', 'r']:\n  c.key(0, 'thigh_' + s, rot=(0, 0, 0))\n  c.key(1, 'thigh_' + s, rot=(0, -80, 0))\n");
    let c = &f.clips[0];
    let (first, last) = (globals(&f.joints, &c.frames[0]), globals(&f.joints, c.frames.last().unwrap()));
    // Something hangs over the thighs, and it goes out of the way of one that is lifted.
    assert!(!f.hung.is_empty() && !f.slides.is_empty(), "{} hung, {} slide", f.hung.len(), f.slides.len());
    let moved = |j: usize| len(sub(last[j].t, first[j].t)).max({ let (a, b) = (first[j].r, last[j].r); 1. - (0..4).map(|k| a[k] * b[k]).sum::<f32>().abs() });
    let far = (0..f.joints.len()).filter(|j| f.joints[*j].name.starts_with("tasset")).map(moved).fold(0f32, f32::max);
    assert!(far > 0.02, "the tassets stay where they were: {far}");
    bone(&f, "visor");
    // No bare fingers under a gauntlet, and nothing open but what straps close.
    for want in ["glove", "Strap"] { assert!(f.parts.iter().chain(&f.mats).chain(&f.named).any(|p| p.contains(want)), "no {want} in {:?} {:?}", f.parts, f.mats) }
    let without = worn("f.armor('full', 'Steel', straps=False, under=False)\nf.done()");
    assert!(!without.mats.iter().any(|m| m == "Strap"), "{:?}", without.mats);
}

/// With pictures to hold its fine shape a suit comes out in few triangles: as large as it was, moving as it did.
#[test]
fn a_suit_is_light_unless_all_of_it_is_asked_for() {
    let suit = |done: &str| worn(&format!("f.armor(['breastplate', 'gorget', 'faulds', 'tasset', 'fingers'], 'Steel', trim='Gold')\nf.add(forge.scabbard('longsword'), at='pelvis@95')\n\
        f.texture({{m: tex.like('steel') for m in ['Steel', 'Gold', 'Strap', 'Brass', 'Blade', 'Scabbard', 'Grip', 'Wire', 'Thread']}}, size=256)\nf.done({done})\nf.clip('Walk', loop=True).walk(1.3)"));
    let (light, full) = (suit(""), suit("full=True"));
    let of = |f: &Figure, n: &str| { let k = f.parts.iter().position(|p| p == n).unwrap_or_else(|| panic!("no {n} in {:?}", f.parts)) as u32; let part = f.mesh.u32s("part").unwrap(); (0..f.mesh.faces()).filter(|t| part[*t] == k).collect::<Vec<_>>() };
    let ends = |f: &Figure, n: &str| of(f, n).iter().flat_map(|t| f.mesh.face_verts(*t).to_vec()).map(|v| f.mesh.positions[v as usize]).fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
    for n in ["breastplate", "gorget", "faulds", "tasset_l", "fingers_l_index_1", "Scabbard"] {
        let (few, all) = (of(&light, n).len(), of(&full, n).len());
        assert!(few * 4 < all, "{n}: {few} of {all} triangles left");
        let ((a, b), (c, d)) = (ends(&light, n), ends(&full, n));
        assert!((0..3).all(|k| (a[k] - c[k]).abs() < 0.0015 && (b[k] - d[k]).abs() < 0.0015), "{n} goes from {a:?} to {b:?}, not {c:?} to {d:?}");
    }
    // The wire round the grip lies on it, and is in the grip's pictures.
    assert!(of(&light, "Wire").is_empty() && !of(&full, "Wire").is_empty());
    assert!(light.maps.as_ref().unwrap().said.missed.is_some_and(|m| m < 0.02), "{:?}", light.maps.as_ref().unwrap().said.missed);
    for (a, b) in light.clips[0].frames.iter().zip(&full.clips[0].frames).step_by(5) {
        let (a, b) = (globals(&light.joints, a), globals(&full.joints, b));
        for j in 0..light.joints.len() { assert!(len(sub(a[j].t, b[j].t)) < 0.006, "{} is {} m from where it was", light.joints[j].name, len(sub(a[j].t, b[j].t))) }
    }
    let again = suit("");
    assert!(again.mesh.positions == light.mesh.positions && again.maps.as_ref().unwrap().files.iter().zip(&light.maps.as_ref().unwrap().files).all(|(a, b)| a.1 == b.1), "the same bytes each time");
}

/// An ornament's border runs along the edge of a plate, so no plate may lie on itself; and the side it is on is the one that is seen.
#[test]
fn a_plate_lies_flat_without_a_fold_and_a_helmet_is_right_side_out() {
    let f = worn("f.armor(['pauldron', 'couter', 'poleyn'], 'Steel')\nf.helmet('armet', 'Steel')\nf.texture({'Steel': tex.like('steel'), 'Strap': tex.like('leather')}, size=256)\nf.done()");
    let (side, at) = (f.mesh.u32s("plate").unwrap(), f.mesh.v3s(relay_art::ornament::STRIP).unwrap());
    let mut lames: HashMap<u32, Vec<usize>> = HashMap::new();
    (0..f.mesh.faces()).filter(|t| side[*t] != 0 && side[*t] != u32::MAX).for_each(|t| lames.entry(side[t]).or_default().push(t));
    assert!(lames.len() > 20, "{} lames", lames.len());
    for (n, faces) in &lames {
        let mut names: HashMap<[i64; 2], u32> = HashMap::new();
        let mut pts = Vec::new();
        let own: Vec<[u32; 3]> = faces.iter().map(|t| [0, 1, 2].map(|k| { let p = at[t * 3 + k]; *names.entry([p[0], p[1]].map(|x| (x as f64 / 2e-5).round() as i64)).or_insert_with(|| { pts.push([p[0], p[1]]); pts.len() as u32 - 1 }) })).filter(|t| t[0] != t[1] && t[1] != t[2] && t[0] != t[2]).collect();
        assert!(!relay_art::tex::uv::folds(&own, &pts), "lame {n} of {} faces lies on itself", faces.len());
    }
    let (k, part) = (f.parts.iter().position(|p| p == "helmet").unwrap() as u32, f.mesh.u32s("part").unwrap());
    let own: Vec<usize> = lames.values().flatten().copied().filter(|t| part[*t] == k).collect();
    let middle = |t: usize| mul(f.mesh.face_verts(t).iter().fold([0.; 3], |s, v| add(s, f.mesh.positions[*v as usize])), 1. / 3.);
    let heart = mul(own.iter().fold([0.; 3], |s, t| add(s, middle(*t))), 1. / own.len() as f32);
    let (out, all) = own.iter().fold((0f32, 0f32), |(o, a), t| { let w = f.mesh.face_area(*t); (o + if dot(f.mesh.face_normal(*t), sub(middle(*t), heart)) > 0. { w } else { 0. }, a + w) });
    assert!(out > all * 0.9, "{out} of {all} m2 of the skull looks out");
}

#[test]
fn a_prop_with_pictures_is_light_too() {
    let sword = |done: &str| {
        let src = format!("a = Asset('SM_X')\na.add(forge.scabbard(forge.sword('longsword')))\na.texture({{m: tex.like('steel') for m in ['Steel', 'Brass', 'Blade', 'Scabbard', 'Strap', 'Grip', 'Wire', 'Thread']}}, size=256)\na.done({done})\n");
        Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{e}")).1.remove(0)
    };
    let (light, full) = (sword("ao=0"), sword("ao=0, full=True"));
    let (few, all) = (light.built.finished.mesh.faces(), full.built.finished.mesh.faces());
    assert!(few < 12_000 && few * 5 < all, "{few} of {all} triangles");
    let ends = |m: &Mesh| m.bounds().unwrap();
    let ((a, b), (c, d)) = (ends(&light.built.finished.mesh), ends(&full.built.finished.mesh));
    assert!((0..3).all(|k| (a[k] - c[k]).abs() < 0.0015 && (b[k] - d[k]).abs() < 0.0015), "{a:?} to {b:?}, not {c:?} to {d:?}");
    let said = &light.built.finished.maps.as_ref().unwrap().said;
    assert!(said.missed.is_some_and(|m| m < 0.02), "{:?} of its pictures found nothing", said.missed);
}

#[test]
fn a_blade_is_ground_to_an_edge_and_a_point() {
    let m = thing("a.add(forge.sword('arming'))");
    let blade = points(&m, 0);
    let top = blade.iter().map(|p| p[2]).fold(f32::MIN, f32::max);
    let at = |z: f32| -> Vec<V3> { blade.iter().filter(|p| (p[2] - z).abs() < 0.03).copied().collect() };
    let wide = |l: &[V3], k: usize| l.iter().map(|p| p[k]).fold(f32::MIN, f32::max) - l.iter().map(|p| p[k]).fold(f32::MAX, f32::min);
    let low = at(top * 0.3);
    assert!((0.03..0.08).contains(&wide(&low, 0)) && (0.002..0.009).contains(&wide(&low, 1)), "{} by {}", wide(&low, 0), wide(&low, 1));
    // Next to nothing thick where it cuts.
    let side = low.iter().map(|p| p[0]).fold(f32::MIN, f32::max);
    let edge: Vec<V3> = low.iter().filter(|p| p[0] > side - 0.0003).copied().collect();
    assert!(wide(&edge, 1) < 0.0009, "its edge is {} m thick", wide(&edge, 1));
    let tip: Vec<V3> = blade.iter().filter(|p| p[2] > top - 0.0004).copied().collect();
    assert!(wide(&tip, 0) < 0.003, "its point is {} m wide", wide(&tip, 0));
    for (bad, says) in [("forge.sword('armng')", "arming"), ("forge.sword(section='diamnd')", "diamond"), ("forge.sword(long=40)", "long")] { let e = fault(&format!("a.add({bad})")); assert!(e.contains(says) && e.contains("t.star:2"), "{bad}: {e}") }
}

#[test]
fn a_scabbard_hangs_from_the_belt_by_its_own_bone() {
    let f = worn("f.armor('belt', 'Leather')\nf.add(forge.scabbard(forge.sword()), at='pelvis@95')\nf.done()\nc = f.clip('Lean', seconds=1)\nc.key(0, 'pelvis', rot=(0, 0, 0))\nc.key(1, 'pelvis', rot=(0, 25, 0))\n");
    let b = bone(&f, "scabbard");
    let held = f.skin.iter().filter(|h| h.iter().any(|x| x.0 as usize == b && x.1 > 0.5)).count();
    assert!(held > 500, "{held} points on it");
}

#[test]
fn what_is_fastened_has_a_head_in_every_corner_and_the_rest_between() {
    let of = |kind: &str, more: &str| thing(&format!("wood = solid.box((.6, .02, .4))\nband = solid.box((.5, .004, .1), at=(0, -.012, 0))\na.add(wood, 'Wood')\na.add(band, 'Iron')\na.add(forge.fasten(band, wood, '{kind}'{more}), 'Nail')"));
    let m = of("rivets", ", every=.12");
    let heads = bodies(&m, 2);
    assert!((10..=14).contains(&heads), "{heads} rivets");
    let p = points(&m, 2);
    for (x, z) in [(0.25, 0.05), (-0.25, 0.05), (0.25, -0.05), (-0.25, -0.05)] {
        let near = p.iter().map(|q| len([q[0] - x, 0., q[2] - z])).fold(f32::MAX, f32::min);
        assert!((0.002..0.04).contains(&near), "the nearest to a corner is {near} m from it");
    }
    // They stand on the band, not in it and not over it.
    let (lo, hi) = (p.iter().map(|q| q[1]).fold(f32::MAX, f32::min), p.iter().map(|q| q[1]).fold(f32::MIN, f32::max));
    assert!(lo < -0.0145 && lo > -0.022 && hi > -0.0145 && hi < -0.0125, "{lo} to {hi}");
    // A narrow one has a single row.
    let m = thing("wood = solid.box((.6, .02, .4))\nband = solid.box((.5, .004, .02), at=(0, -.012, 0))\na.add(wood, 'Wood')\na.add(forge.fasten(band, wood), 'Nail')");
    assert!(points(&m, 1).iter().all(|q| q[2].abs() < 0.007), "one row");
    for kind in ["nails", "screws", "bolts", "roses", "studs", "stitches"] { assert!(of(kind, "").faces() > 60, "{kind}") }
    let m = thing("wall = solid.box((.4, .02, .4))\npost = solid.cyl(.04, .2, seg=48).move(rot=(90, 0, 0), at=(0, -.10, 0))\na.add(wall, 'Steel')\na.add(post, 'Steel')\na.add(forge.fasten(post, wall, 'weld'), 'Weld')");
    let seam = points(&m, 1);
    assert!(!seam.is_empty() && seam.iter().all(|q| (len([q[0], 0., q[2]]) - 0.04).abs() < 0.01 && q[1] < -0.004 && q[1] > -0.02), "a weld goes round the foot");
    // A lath over two others is nailed where it crosses them, and nowhere between.
    let m = thing("rails = solid.box((.05, .02, .6), at=(-.2, 0, 0)).join(solid.box((.05, .02, .6), at=(.2, 0, 0)))\nlath = solid.box((.6, .02, .05), at=(0, -.02, 0))\na.add(rails, 'Wood')\na.add(lath, 'Wood')\na.add(forge.fasten(lath, rails, 'nails'), 'Iron')");
    let nails = points(&m, 1);
    assert!(!nails.is_empty() && nails.iter().all(|q| (q[0].abs() - 0.2).abs() < 0.03 && q[2].abs() < 0.03), "{} points of nails", nails.len());
    assert!(nails.iter().any(|q| q[0] > 0.) && nails.iter().any(|q| q[0] < 0.), "on both");
}

#[test]
fn what_cannot_be_fastened_is_said() {
    let e = fault("a.add(forge.fasten(solid.box((.1, .01, .1), at=(0, -.05, 0)), solid.box((.2, .02, .2))), 'Iron')");
    assert!(e.contains("mm apart") && e.contains("t.star:2"), "{e}");
    assert!(fault("a.add(forge.fasten(solid.box((90, .01, 90), at=(0, -.015, 0)), solid.box((99, .02, 99)), every=.002), 'Iron')").contains("every="));
    assert!(fault("a.add(forge.hasp(open=40, lock='padlock'))").contains("open"));
    assert!(fault("a.add(forge.hinge('strp'))").contains("strap"));
}

#[test]
fn hinges_hasps_and_handles_have_their_pins() {
    for (what, most) in [("forge.hinge()", 0.3), ("forge.hinge('butt', open=60)", 0.2), ("forge.hinge('leaf')", 0.2), ("forge.hasp()", 0.3), ("forge.hasp(open=50)", 0.3), ("forge.handle()", 0.25), ("forge.handle('ring', open=30)", 0.2), ("forge.handle('bail')", 0.25), ("forge.handle('bar')", 0.25), ("forge.keyhole()", 0.15)] {
        let m = thing(&format!("a.add({what}, mats={{'Iron': 'Black', 'Brass': 'Brass'}})"));
        let (lo, hi) = m.bounds().unwrap();
        assert!((0..3).all(|k| hi[k] - lo[k] < most) && hi[1] < 0.02, "{what}: {lo:?} {hi:?}");
        assert!(m.u32s("mat").unwrap().contains(&1), "{what} has no pin");
        assert!(m.faces() < 16_000, "{what}: {} faces", m.faces());
    }
    // A key goes through the hole: nothing of the plate is behind its round part.
    let m = thing("a.add(forge.keyhole(wide=.06))");
    let hole = (0..m.faces()).filter(|f| { let p: Vec<V3> = m.face_verts(*f).iter().map(|v| m.positions[*v as usize]).collect(); let n = m.face_normal(*f); dot(n, [0., -1., 0.]) > 0.9 && p.iter().all(|q| len([q[0], 0., q[2] - 0.0047]) < 0.004) }).count();
    assert_eq!(hole, 0);
}

#[test]
fn a_band_with_no_nail_in_it_is_named() {
    let said = |more: &str| -> Vec<String> {
        let src = format!("a = Asset('SM_X')\nwood = solid.box((.6, .3, .4))\nband = solid.box((.05, .004, .4), at=(0, -.152, 0))\na.add(wood, 'Oak')\na.add(band, 'Iron')\n{more}a.done()\n");
        let (r, out, _) = Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{e}"));
        let c = relay_art::check::Config::parse("[defaults]\nclose = true\n").unwrap();
        relay_art::check::check(&out[0].built, r.assets.first(), c.rules_for("SM_X")).findings.iter().filter(|f| f.check == "unfastened").map(|f| format!("{} {}", f.message, f.at.as_ref().map_or(0, |a| a.line))).collect()
    };
    let bare = said("");
    assert!(bare.len() == 1 && bare[0].contains("Iron") && bare[0].contains("Oak") && bare[0].ends_with(" 5"), "{bare:?}");
    assert!(said("a.add(forge.fasten(band, wood, 'nails'), 'Iron')\n").is_empty());
}

#[test]
fn what_a_panel_says_is_never_under_its_knob() {
    for kind in ["fluted", "knurled", "pointer", "wing"] {
        let m = thing(&format!("a.add(forge.knob('{kind}', .016, 'VOLUME', scale=(0, 10, 1), reads=3))"));
        let knob = points(&m, 0);
        let far = knob.iter().map(|p| p[0].hypot(p[2])).fold(0f32, f32::max);
        // What is printed on the panel itself, not on the knob.
        let on: Vec<V3> = points(&m, 1).into_iter().filter(|p| p[1] > -0.0005).collect();
        assert!(on.len() > 200 && on.iter().all(|p| p[0].hypot(p[2]) > far * 0.92), "{kind}: something printed is under it");
    }
    let m = thing("a.add(forge.dial(.04, 'MEGACYCLES', scale=(0, 30, 5), reads=12))");
    assert!(points(&m, 2).len() > 300, "strokes and numbers");
    assert!(fault("a.add(forge.dial(.04, scale=(0, 100, 0)))").contains("every"));
    assert!(fault("a.add(forge.dial(.04, scale=(0, 100, 10), reads=130))").contains("scale"));
}

#[test]
fn what_a_belt_carries_hangs_from_it() {
    let f = worn("f.wear('Shirt', ['spine', 'pelvis', 'thigh'], out=.004)\nf.armor('belt', 'Steel')\nf.add(forge.pouch(), at='pelvis@60')\nf.add(forge.quiver(arrows=5), at='pelvis@-100')\nf.done()\n");
    for name in ["pouch", "quiver"] {
        let j = f.joints.iter().position(|j| j.name.starts_with(name)).unwrap_or_else(|| panic!("no bone for the {name}"));
        assert!((0..f.mesh.positions.len()).any(|v| f.skin[v].iter().any(|(b, w)| *b as usize == j && *w > 0.99)), "nothing hangs on {name}");
    }
}

#[test]
fn a_forged_thing_is_whole() {
    // No face turned over against its neighbour, no edge with three faces, no place that is not a number.
    for call in ["sword('arming')", "sword('longsword')", "sword('seax')", "scabbard('longsword', 'none')", "pouch()", "pouch(shut='button')", "flask()", "quiver(arrows=3)", "hinge()", "hasp()", "handle()", "keyhole()", "dial()", "knob()", "switch()"] {
        let m = thing(&format!("a.add(forge.{call})"));
        assert!(m.positions.iter().all(|p| p.iter().all(|x| x.is_finite())), "{call}");
        let r = m.report();
        assert_eq!((r.flipped_edges, r.non_manifold_edges), (0, 0), "{call}");
    }
}
