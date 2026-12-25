//! What a stranger ran into who made sixty things from the spec alone, each held here by the shortest recipe that showed it.

mod room;

use relay_art::check::{check, AssetCheck, Config};
use relay_art::engine::{Engine, Outcome};
use relay_art::recipe::Recipe;
use relay_art::service::Service;
use relay_mesh::math::{add, V3};
use relay_mesh::Mesh;
use room::Room;
use serde_json::{json, Value};
use std::sync::Arc;

fn built(src: &str) -> (Arc<Recipe>, Vec<Outcome>) {
    let (r, out, _) = Engine::default().build("t.star", src, &[]).unwrap_or_else(|e| panic!("{e}\n{src}"));
    (r, out)
}

/// The one asset of a recipe, and what the checks say of it.
fn one(src: &str) -> (Outcome, AssetCheck) {
    let (r, out) = built(src);
    let c = check(&out[0].built, r.assets.first(), Config::default().rules_for(&out[0].name));
    (out[0].clone(), c)
}

fn with(solid: &str) -> (Outcome, AssetCheck) { one(&format!("a = Asset('SM_X')\na.add({solid}, 'Steel')\na.done()\n")) }

fn size(o: &Outcome) -> V3 { let (lo, hi) = o.built.finished.mesh.bounds().unwrap(); std::array::from_fn(|k| hi[k] - lo[k]) }

fn found<'a>(c: &'a AssetCheck, name: &str) -> Vec<&'a str> { c.findings.iter().filter(|f| f.check == name).map(|f| f.message.as_str()).collect() }

/// Whether a point is in any of the convex pieces a game collides with.
fn blocked(hulls: &[Mesh], p: V3) -> bool {
    hulls.iter().any(|h| h.tris().all(|t| {
        let [a, b, c] = t.map(|v| h.positions[v as usize]);
        let n = relay_mesh::math::cross(relay_mesh::math::sub(b, a), relay_mesh::math::sub(c, a));
        relay_mesh::math::dot(n, relay_mesh::math::sub(p, a)) <= 1e-6
    }))
}

fn ask(src: &str, req: Value) -> Value {
    let d = Room::new(&format!("mended-{:?}", std::thread::current().id()).replace(['(', ')'], ""));
    std::fs::write(d.join("t.star"), src).unwrap();
    let mut req = req;
    (req["root"], req["recipe"]) = (json!(d.to_str().unwrap()), json!("t.star"));
    Service::new(Engine::default()).handle(&req)
}

/// 1. One hull round a wall walled its doorway up.
#[test]
fn a_doorway_can_be_walked_through() {
    let (o, c) = one("a = Asset('SM_DoorWall')\na.add(world.wall('ashlar', length=4, height=3, door=True))\na.done()\n");
    let hulls = &o.built.finished.collision;
    assert!(c.ok && hulls.len() > 1, "{:?}", c.findings);
    for z in [0.3, 1., 1.7] { for x in [-0.25, 0., 0.25] { assert!(!blocked(hulls, [2. + x, 0.2, z]), "shut at {x}, {z}") } }
    for p in [[0.6, 0.2, 1.], [3.4, 0.2, 1.], [2., 0.2, 2.7]] { assert!(blocked(hulls, p), "the wall is open at {p:?}") }
    let (o, c) = one("a = Asset('SM_Arch')\na.add(world.arch(2.4, 3))\na.done()\n");
    assert!(c.ok && !blocked(&o.built.finished.collision, [1.2, 0., 1.]) && blocked(&o.built.finished.collision, [0.15, 0., 1.]), "{:?}", c.findings);
}

/// Of a door cut by hand, or where one hull was asked for, it is said.
#[test]
fn a_doorway_one_hull_shuts_is_said() {
    let shut = |how: &str| one(&format!("a = Asset('SM_Wall')\na.add(solid.box((4, .3, 3), at=(0, 0, 1.5)).cut(solid.box((1, 1, 2.1), at=(0, 0, 1.05))), 'Plaster')\na.done({how})\n")).1;
    let c = shut("");
    assert!(!c.ok && found(&c, "collision")[0].contains("1.0 m wide and 2.1 m high"), "{:?}", c.findings);
    assert!(shut("'mesh'").ok && shut("'convex'").ok);
    let c = one("a = Asset('SM_W')\na.add(world.wall('brick', length=4, height=3, door=True))\na.done('hull')\n").1;
    assert!(found(&c, "collision").iter().any(|m| m.contains("shuts the way")), "{:?}", c.findings);
    // A window is no way through, nor is the room under a table.
    for s in ["solid.box((4, .3, 3), at=(0, 0, 1.5)).cut(solid.box((1, 1, 1.2), at=(0, 0, 1.6)))", "solid.box((2, 1, .1), at=(0, 0, 1)).join(solid.box((.1, 1, 1), at=(-.95, 0, .5)), solid.box((.1, 1, 1), at=(.95, 0, .5)))"] {
        let c = with(s).1;
        assert!(c.ok, "{s}: {:?}", c.findings);
    }
}

/// 5. The inner wall of a hollow faces inward, and is right to.
#[test]
fn what_is_hollow_passes() {
    // Each with how much is in it at the most: far less than in a full one.
    for (s, most) in [("solid.box((1, 1, 1)).thicken(.03)", 0.17), ("solid.cyl(.5, 1).thicken(.03)", 0.4), ("solid.ball(.5).thicken(.03)", 0.1), ("solid.box((1, 1, 1)).cut(solid.ball(.3))", 0.9), ("solid.cyl(1.5, 3).thicken(.1)", 12.)] {
        let (o, c) = with(s);
        assert!(c.ok && found(&c, "inside_out").is_empty(), "{s}: {:?}", c.findings);
        assert!((most * 0.5..most).contains(&o.built.report.volume), "{s}: {}", o.built.report.volume);
    }
    // What is turned over is said as ever, inside another thing too.
    let c = one("a = Asset('SM_X')\na.box((1, 1, 1), mat='Wood')\na.lathe([(0, 0), (.02, 0), (.02, .03), (0, .03)], 'Steel', inside=True)\na.done()\n").1;
    assert_eq!(found(&c, "inside_out"), ["1 closed pieces face inward"]);
}

/// 11. What a game breaks breaks: the nails of these are open where they are sunk in.
#[test]
fn barrel_crate_chest_and_bucket_break() {
    for what in ["barrel", "crate", "chest", "bucket"] {
        let broken = |n: usize| built(&format!("a = Asset('SM_P')\na.add(world.prop('{what}'))\na.done(shatter=shatter({n}))\n")).1.remove(0).built;
        let whole = broken(8);
        assert_eq!(whole.pieces.len(), 8, "{what}");
        assert!(whole.pieces.iter().all(|p| p.0.report.open_edges == 0 && p.0.report.volume > 0.), "{what}");
        // There is as much of it in eight pieces as in three, and it reaches as far as it did.
        let sum = |b: &relay_art::engine::Built| -> f64 { b.pieces.iter().map(|p| p.0.report.volume).sum() };
        let (eight, three) = (sum(&whole), sum(&broken(3)));
        assert!((eight - three).abs() < three * 0.02, "{what}: {eight} and {three}");
        let far = whole.pieces.iter().flat_map(|p| p.0.finished.mesh.positions.iter().map(|q| q[2] + p.1[2]).collect::<Vec<_>>()).fold(f32::MIN, f32::max);
        assert!((far - whole.finished.mesh.bounds().unwrap().1[2]).abs() < 1e-3, "{what}: {far}");
        assert_eq!(whole.pieces[0].0.finished.mats, ["Wood", "Iron", "Fracture"]);
    }
    // A pipe that is open is still told to be closed.
    let e = Engine::default().build("t.star", "a = Asset('SM_P')\na.tube([(0, 0, 0), (0, 0, 1)], .1, 'Steel', cap=False)\na.done(shatter=shatter(4))\n", &[]).err().unwrap();
    assert!(e.message.contains("not closed"), "{e}");
}

/// The broken faces are of what broke, not white.
#[test]
fn broken_faces_have_the_colour_of_what_broke() {
    let fracture = |src: &str| -> Value {
        let (_, out) = built(src);
        let glb = &out[0].built.pieces[0].0.glb;
        let n = u32::from_le_bytes(glb[12..16].try_into().unwrap()) as usize;
        let doc: Value = serde_json::from_slice(&glb[20..20 + n]).unwrap();
        doc["materials"].as_array().unwrap().iter().find(|m| m["name"] == "Fracture").unwrap()["pbrMetallicRoughness"]["baseColorFactor"].clone()
    };
    let part = |c: &Value, k: usize| c[k].as_f64().unwrap_or_else(|| panic!("{c}"));
    let c = fracture("a = Asset('SM_X')\na.box((1, 1, 1), mat='Wood')\na.done(shatter=shatter(3))\n");
    assert!(part(&c, 0) < 0.7 && part(&c, 0) > part(&c, 2) * 1.3, "{c}");
    let c = fracture("a = Asset('SM_X')\na.box((1, 1, 1), mat='Wall')\na.texture({'Wall': tex.layer(color='#c02020')}, size=128)\na.done(shatter=shatter(3))\n");
    assert!(part(&c, 0) > part(&c, 1) * 5., "{c}");
    let c = fracture("a = Asset('SM_X')\na.box((1, 1, 1), mat='Wood')\na.done(shatter=shatter(3))\nmaterial('Fracture', color='#00ff00')\n");
    assert!(part(&c, 1) > 0.9 && part(&c, 0) < 0.1, "{c}");
}

/// 12. A plain box has only corners to bend: it gets the points between them.
#[test]
fn a_plain_box_bends() {
    let (o, c) = with("solid.box((1, .3, .05)).bend(90)");
    let r = &o.built.report;
    assert!(c.ok && r.closed && (100..1000).contains(&r.triangles), "{r:?}");
    // A quarter circle one metre long, of radius 2 / pi: as wide as it is high, and all of it that far from its middle.
    let far = std::f32::consts::FRAC_2_PI;
    let s = size(&o);
    assert!((s[0] - far).abs() < 0.03 && (s[2] - far).abs() < 0.03, "{s:?}");
    let off = o.built.finished.mesh.positions.iter().map(|p| ((p[0] + 0.5).hypot(p[2] - far) - far).abs()).fold(0., f32::max);
    assert!(off < 0.0255, "{off}");
    assert!((r.volume - 0.015).abs() < 1e-4, "{}", r.volume);
    // A crown from a band with long rails, a twist, a part of it alone, and the same bytes each time.
    for s in ["solid.box((1, .02, .1)).bend(360)", "solid.box((.1, .1, 1)).twist(180)", "solid.box((1, .1, .1)).bend(60, start=0, end=.2)", "solid.openwork((1.2, .1), .004, tris=6000).bend(300)"] {
        let (a, b) = (with(s).0, with(s).0);
        assert!(a.built.report.closed && a.built.report.genus == Some(s.contains("360") as i64) && a.built.glb == b.built.glb, "{s}: {:?}", a.built.report);
        let long = a.built.finished.mesh.tris().flat_map(|t| [(t[0], t[1]), (t[1], t[2])]).map(|(p, q)| { let m = &a.built.finished.mesh.positions; relay_mesh::math::len(relay_mesh::math::sub(m[p as usize], m[q as usize])) }).fold(0., f32::max);
        assert!(s.contains("start") || long < 0.4, "{s}: an edge {long} long goes straight through the bend");
    }
    // One that had enough keeps its own.
    let (a, b) = (with("solid.box((1, .3, .05)).dense(.05)").0, with("solid.box((1, .3, .05)).dense(.05).bend(90)").0);
    assert_eq!(a.built.report.triangles, b.built.report.triangles);
}

/// 13. A path that comes round is a ring.
#[test]
fn a_ring_has_no_gap() {
    for s in ["solid.tube(path.circle(.34), .03)", "solid.tube([(math.cos(math.radians(a)) * .34, 0, math.sin(math.radians(a)) * .34) for a in range(0, 360, 10)], .03)", "solid.sweep('round', path.circle(.34), size=.06)", "solid.tube(path.spline([(.3, 0, 0), (0, .2, 0), (-.3, 0, 0), (0, -.2, 0)], 40, closed=True), .03)"] {
        let o = with(s).0;
        let r = &o.built.report;
        assert!(r.closed && r.genus == Some(1), "{s}: {r:?}");
    }
    assert_eq!(with("solid.rope(path.circle(.34), .02)").0.built.report.open_edges, 0);
    // What is left open by its shape or by a word stays so.
    for s in ["solid.tube(path.circle(.34), .03, closed=False)", "solid.tube(path.arc(.34, 0, 300), .03)", "solid.tube(path.helix(.3, .5, 3), .03)", "solid.tube([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)], .03)", "solid.tube(path.circle(.34), lambda t: .01 + .02 * t)"] {
        let r = with(s).0.built.report.clone();
        assert!(r.closed && r.genus == Some(0), "{s}: {r:?}");
    }
}

/// 14. A taper is about the shape's own middle, wherever that was put.
#[test]
fn a_taper_does_not_shear_what_was_placed() {
    let (a, b) = (with("solid.box((.15, .26, .05), at=(0, .18, .9)).taper(.4, axis='y')").0, with("solid.box((.15, .26, .05)).taper(.4, axis='y')").0);
    assert!((size(&a)[2] - 0.05).abs() < 1e-5, "{:?}", size(&a));
    let at = |o: &Outcome, by: V3| { let mut p: Vec<[i32; 3]> = o.built.finished.mesh.positions.iter().map(|p| add(*p, by).map(|x| (x * 1e4).round() as i32)).collect(); p.sort_unstable(); p };
    assert_eq!(at(&a, [0., -0.18, -0.9]), at(&b, [0.; 3]));
}

/// 28. greeble() takes its arguments in the order the spec has them.
#[test]
fn greeble_goes_by_the_spec() {
    let spec = relay_art::spec::topic("modelling").unwrap();
    assert!(spec.contains("s.greeble(size, side, share, seed)"));
    let (a, b) = (with("solid.box((1, 1, .1)).greeble(.2, 'top', .5, 3)").0, with("solid.box((1, 1, .1)).greeble(.2, side='top', share=.5, seed=3)").0);
    assert!(a.built.glb == b.built.glb);
}

/// 29. A path is an outline where one is drawn.
#[test]
fn a_flat_path_is_an_outline() {
    let area = |r: f64| std::f64::consts::PI * r * r;
    let v = |s: &str| with(s).0.built.report.volume;
    assert!((v("solid.sheet(path.circle(.3), [], .05, bev=0)") - area(0.3) * 0.05).abs() < 2e-4);
    assert!((v("solid.sheet(path.circle(.3), [path.circle(.1)], .05, bev=0)") - (area(0.3) - area(0.1)) * 0.05).abs() < 2e-4);
    assert!(v("solid.lathe(path.spline([(0, 0), (.1, .05), (.06, .3), (0, .35)], 24))") > 0.002);
    assert!((v("solid.sweep(path.circle(.05), [(0, 0, 0), (0, 0, 1)])") - area(0.05)).abs() < 1e-4);
    let e = Engine::default().build("t.star", "a = Asset('SM_X')\na.add(solid.sheet(path.circle(.3, at=(0, 0, 1)), [], .05), 'Wood')\n", &[]).err().unwrap();
    assert!(e.message.contains("lies flat") && e.at.line == 2, "{e}");
}

/// 36. What is built may be as high as what the tool builds; one too large is told how to say so.
#[test]
fn a_lighthouse_may_be_as_high_as_it_is() {
    let of = |high: f64| one(&format!("a = Asset('SM_Lighthouse')\na.add(solid.cyl(3, {high}), 'Paint')\na.done()\n")).1;
    let c = of(21.);
    assert!(c.ok && found(&c, "size").len() == 1, "{:?}", c.findings);
    let c = of(300.);
    let f = c.findings.iter().find(|f| f.check == "size").unwrap();
    assert!(!c.ok && f.fix.contains("[[class]]") && f.fix.contains("SM_Lighthouse"), "{f:?}");
    // What the fix says to write is what mends it.
    let toml = f.fix.split("art.toml: ").nth(1).unwrap().replace("]] ", "]]\n").replace("\", match", "\"\nmatch").replace("], size", "]\nsize");
    let cfg = Config::parse(&toml).unwrap_or_else(|e| panic!("{e}: {toml}"));
    assert!(cfg.rules_for("SM_Lighthouse").size_max[2] >= 300.);
    // A class that says how large its things are holds them to it.
    let (r, out) = built("a = Asset('SM_L')\na.add(solid.cyl(3, 21), 'Paint')\na.done()\n");
    let cfg = Config::parse("[defaults]\nsize_max = [50, 50, 20.5]\n").unwrap();
    assert!(!check(&out[0].built, r.assets.first(), cfg.rules_for("SM_L")).ok);
}

/// 38. Every mistake at once, those only the body can tell of too.
#[test]
fn all_mistakes_are_told_at_once() {
    let v = ask("f = Figure('SK_X'); f.human('ogre', without=['head'])\nf.maw('spine_03:.35@0', teeth=26)\nf.eye('spine_05:.3@30', size=.07)\nf.horn('spine_05:.8@180', 'spike', many=5)\nf.done()\n", json!({"op": "build"}));
    assert_eq!(v["error"]["at"]["line"], 4, "{v}");
    let also: Vec<(u64, &str)> = v["also"].as_array().unwrap_or_else(|| panic!("{v}")).iter().map(|e| (e["at"]["line"].as_u64().unwrap(), e["message"].as_str().unwrap())).collect();
    assert!(also.len() == 1 && also[0].0 == 3 && also[0].1.contains("skin"), "{also:?}");
    // Those of the text: each where it stands, and none that only follow from another.
    let v = ask("a = Asset('SM_A')\nb = solid.box((1, 1, 0))\na.add(b, 'Wood')\na.add(solid.cyl(.1, 1).bend(500), 'Wood')\nfor i in range(3):\n    a.add(solid.bal(1), 'Wood')\na.done()\nf = Figure('SK_B')\nf.human('ogree')\nf.hair('short')\nf.done()\n", json!({"op": "build"}));
    let lines: Vec<u64> = std::iter::once(&v["error"]).chain(v["also"].as_array().unwrap_or_else(|| panic!("{v}"))).map(|e| e["at"]["line"].as_u64().unwrap()).collect();
    assert_eq!(lines, [2, 4, 6, 9], "{v}");
    // Two parts that read well and cannot be made.
    let v = ask("a = Asset('SM_A')\na.add(solid.box((1, 1, 1)).cut(solid.box((2, 2, 2))), 'Wood')\na.add(solid.box((1, 1, 1)).keep(solid.box((1, 1, 1), at=(3, 0, 0))), 'Wood')\na.done()\n", json!({"op": "build"}));
    assert_eq!(v["also"].as_array().map(Vec::len), Some(1), "{v}");
    // An option with no say is one of them, a second on its line too.
    let v = ask("a = Asset('SM_A')\nq = 1; a.add(solid.sweep([(0, 0), (.1, 0), (0, .1)], [(0, 0, 0), (0, 0, 1)], size=.01), 'Wood')\na.add(solid.cyl(.1, 1).bend(500), 'Wood')\na.done()\n", json!({"op": "build"}));
    assert!(v["error"]["message"].as_str().unwrap().contains("does nothing here") && v["also"].as_array().map(Vec::len) == Some(1) && v["also"][0]["at"]["line"] == 3, "{v}");
    // One alone is answered as ever.
    let v = ask("a = Asset('SM_A')\na.box((1, 1, 0))\na.done()\n", json!({"op": "build"}));
    assert!(v["error"]["at"]["line"] == 2 && v.get("also").is_none(), "{v}");
}

/// 39. The first page names every topic there is.
#[test]
fn the_first_page_names_every_topic() {
    let page = Service::new(Engine::default()).handle(&json!({"op": "spec"}))["text"].as_str().unwrap().to_string();
    assert!(!page.contains("{topics}"));
    for t in relay_art::spec::TOPICS.replace(" or ", ", ").split(", ") { assert!(page.contains(t.trim()), "{t}") }
    for t in ["materials", "covers", "water", "places", "sky", "effects"] { assert!(page.contains(&format!("{t} (")), "{t}") }
    assert!(page.len() / 4 < 1500, "{} characters", page.len());
}

/// The smaller things.
#[test]
fn noon_is_the_day_and_not_the_moon() {
    let e = |light: &str| Engine::default().build("t.star", &format!("a = Asset('SM_N')\na.box((1, 1, 1))\na.done()\nrender('N', of='SM_N', light='{light}')\n"), &[]).err().unwrap().message;
    let m = e("noon");
    assert!(m.contains("did you mean `day`?") && m.contains("studio") && m.contains("sunset"), "{m}");
    assert!(e("mooon").contains("`moon`") && !e("qwerty").contains("did you mean"));
}

#[test]
fn mirror_says_what_it_gives() {
    let spec = relay_art::spec::topic("solids").unwrap();
    assert!(spec.contains(".mirror(\"x\", weld=True)"));
    let half = "solid.box((.5, 1, 1), at=(.25, 0, 0))";
    let (one, both) = (with(&format!("{half}.mirror('x')")).0, with(&format!("{half}.mirror('x', weld=True)")).0);
    assert!((one.built.report.volume - 0.5).abs() < 1e-4 && (both.built.report.volume - 1.).abs() < 1e-4);
}

/// What the tool itself chose is not found fault with.
#[test]
fn its_own_sides_are_enough() {
    for s in ["solid.ball(.5)", "solid.ball(.06)", "solid.ball(.05)", "solid.cyl(.5, 1)", "solid.lathe([(0, 0), (.5, 0), (.5, 1), (0, 1)])", "solid.tube([(0, 0, 0), (0, 0, 1)], .05)", "solid.tube([(0, 0, 0), (0, 0, 1)], .3)", "solid.tube(path.circle(.34), .03)", "solid.sweep('round', [(0, 0, 0), (0, 0, 1)], size=.1)"] {
        let c = with(s).1;
        assert!(found(&c, "coarse").is_empty(), "{s}: {:?}", c.findings);
    }
    assert_eq!(found(&with("solid.ball(.5, seg=12)").1, "coarse").len(), 1);
}

#[test]
fn a_bevel_wider_than_its_box_is_said() {
    let e = Engine::default().build("t.star", "a = Asset('SM_X')\na.add(solid.box((1, 1, 1)).bevel(.8), 'Steel')\na.done()\n", &[]).err().unwrap();
    assert!(e.message.contains("bevel(0.8)") && e.message.contains("0.5") && e.at.line == 2, "{e}");
    assert!(with("solid.box((1, 1, 1)).bevel(.3)").1.ok);
}

/// A clip that is led over to a loop ends where the loop begins, not one whole turn of it later.
#[test]
fn a_blow_led_over_to_a_guard_is_not_half_idle() {
    let r = relay_art::eval("t.star", "f = Figure('SK_J')\nf.human(tris=6000)\nf.done()\nf.clip('Guard', loop=True).idle(4, stance='sword')\nf.clip('Combo').strike('slash').then('Guard')\nf.clip('Blow').strike('slash')\nf.clip('Long').strike('slash').then('Guard', whole=True)\n").unwrap();
    let f = Engine::default().figures(None, &r, &[]).unwrap().remove(0).figure;
    let clip = |n: &str| f.clip(n).unwrap();
    let more = clip("Combo").length() - clip("Blow").length();
    assert!((0. ..1.3).contains(&more) && clip("Long").length() - clip("Combo").length() > 3., "{more}");
    let (end, begin) = (clip("Combo").frames.last().unwrap(), &clip("Guard").frames[0]);
    let hand = f.joint("lowerarm_r").unwrap();
    let same: f32 = end[hand].r.iter().zip(&begin[hand].r).map(|(a, b)| a * b).sum();
    assert!(same.abs() > 0.999, "it ends in the pose the loop begins with: {same}");
}

/// A picture of a recipe as rows of red, green and blue, 96 across and `high` high.
fn picture(of: &str, src: &str, high: usize, ask: Value) -> Vec<[u8; 3]> {
    let d = Room::new(&format!("mended-{of}"));
    std::fs::write(d.join("t.star"), src).unwrap();
    let mut req = json!({"op": "render", "root": d.to_str().unwrap(), "path": "t.star", "size": [96, high], "samples": 4, "out": "p.png"});
    ask.as_object().unwrap().iter().for_each(|(k, v)| req[k] = v.clone());
    let v = Service::new(Engine::default()).handle(&req);
    assert_eq!(v["ok"], true, "{v}");
    let mut r = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(d.join("p.png")).unwrap())).read_info().unwrap();
    let mut p = vec![0; r.output_buffer_size().unwrap()];
    let info = r.next_frame(&mut p).unwrap();
    p.chunks_exact(info.line_size / 96).map(|c| [c[0], c[1], c[2]]).collect()
}

/// 33. A close-up of a head has all of the head in it.
#[test]
fn a_head_is_looked_at_in_its_middle() {
    let p = picture("head", "f = Figure('SK_Head'); f.human(tris=8000)\nf.done()\n", 96, json!({"camera": {"on": "head", "near": 0.16, "turn": 0, "tilt": 0}, "background": "#00ff00", "light": "studio"}));
    // How much of a row is not the green behind her.
    let row = |y: usize| p[y * 96..][..96].iter().filter(|c| !(c[1] > 200 && c[0] < 120 && c[2] < 120)).count();
    let top = (0..96).find(|y| row(*y) > 4).unwrap();
    // The crown is in it, with a little over it, and there is head on both sides of the middle.
    assert!((2..22).contains(&top), "her crown is at row {top} of 96");
    assert!(row(48) > 25 && row(48) < 80, "{}", row(48));
}

/// Snow is rose in the last light, not dark red, and what falls of it is seen.
#[test]
fn snow_at_dusk() {
    let src = "g = Asset('SM_G')\ng.box((60, 60, 1), at=(0, 0, -.5), mat='Snow')\ng.done()\nmaterial('Snow', color='#eef2f6', rough=.8)\np = world.place(g, eye=(0, -20), look=(0, 10), up=2)\np.sky('dusk')\n";
    let bare = picture("dusk", src, 54, json!({}));
    let sum = bare[40 * 96..50 * 96].iter().fold([0f32; 3], |s, c| std::array::from_fn(|k| s[k] + (c[k] as f32 / 255.).powf(2.2) / 960.));
    assert!(sum[0] > sum[1] && sum[0] < sum[1] * 2.9, "{sum:?}");
    assert!(sum[1] > 0.11, "{sum:?}");
    let falls = picture("snowfall", src, 54, json!({"effects": [{"kind": "snow"}]}));
    let seen = bare[..15 * 96].iter().zip(&falls).filter(|(a, b)| (0..3).any(|k| a[k].abs_diff(b[k]) > 24)).count();
    assert!(seen > 60, "{seen} of 1440 points of the sky have a flake before them");
}
