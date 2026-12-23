use relay_art::check::{check, Config};
use relay_art::engine::Engine;
use relay_art::query::{self, Item};
use relay_mesh::math::Xf;

const HOME: &str = include_str!("../recipes/home.star");

#[test]
fn home_passes_the_default_rules() {
    let e = Engine::default();
    let (recipe, out, _) = e.build("home.star", HOME, &[]).unwrap();
    let cfg = Config::default();
    for o in &out {
        let a = recipe.assets.iter().find(|a| a.name == o.name);
        let c = check(&o.built, a, cfg.rules_for(&o.name));
        assert!(c.ok, "{}", serde_json::to_string(&c).unwrap());
    }
}

const FAULTS: &str = r#"
a = Asset("SM_Flipped")
a.lathe([(0, 0), (.02, 0), (.02, .03), (0, .03)], "Steel", inside = True)
a.done()
b = Asset("SM_Heavy")
for i in range(80):
    b.lathe([(0, 0), (.02, 0), (.02, .03), (0, .03)], "Steel", at = (i * .05, 0, 0), seg = 64)
b.done()
c = Asset("SM_Open")
c.tube([(0, 0, 0), (0, 0, .2)], .01, "Steel", cap = False)
c.done()
d = Asset("Lamp")
d.box((10, .1, .1), mat = "Steel")
d.done("boxes")
f = Asset("SM_Floaty")
f.box((.1, .1, .1), (0, 0, .3), "Steel")
f.done()
"#;

const RULES: &str = r#"
[defaults]
budget = 20000
collision = "required"
[[class]]
name = "prop"
match = ["SM_*"]
closed = true
pivot = "base"
size_max = [1, 1, 1]
"#;

#[test]
fn each_seeded_fault_is_found() {
    let e = Engine::default();
    let (recipe, out, _) = e.build("faults.star", FAULTS, &[]).unwrap();
    let cfg = Config::parse(RULES).unwrap();
    let found = |name: &str| -> Vec<&'static str> {
        let o = out.iter().find(|o| o.name == name).unwrap();
        let c = check(&o.built, recipe.assets.iter().find(|a| a.name == name), cfg.rules_for(name));
        assert!(!c.ok, "{name} should fail");
        c.findings.iter().map(|f| f.check).collect()
    };
    assert!(found("SM_Flipped").contains(&"inside_out"));
    let heavy = found("SM_Heavy");
    assert!(heavy.contains(&"budget") && heavy.contains(&"size"), "{heavy:?}");
    assert!(found("SM_Open").contains(&"open"));
    let lamp = found("Lamp");
    assert!(lamp.contains(&"name") && lamp.contains(&"collision"), "{lamp:?}");
    assert!(found("SM_Floaty").contains(&"pivot"));
}

const SCENE: &str = r#"
t = Asset("SM_Table")
t.box((1.0, .6, .04), (0, 0, .73), "Walnut", bev = .002)
for x in (-.45, .45):
    for y in (-.25, .25):
        t.box((.04, .04, .71), (x, y, .355), "Walnut")
t.done()
b = Asset("SM_Bottle")
b.lathe([(0, 0), (.035, 0), (.035, .2), (.012, .24), (.012, .3), (0, .3)], "Glass", seg = 24)
b.done()
"#;

#[test]
fn queries_measure_instead_of_looking() {
    let e = Engine::default();
    let (recipe, out, _) = e.build("scene.star", SCENE, &[]).unwrap();
    let get = |n: &str| out.iter().find(|o| o.name == n).unwrap().built.clone();
    let ra = |n: &str| recipe.assets.iter().find(|a| a.name == n);
    let table = Item::new("table", &get("SM_Table"), ra("SM_Table"), &Xf::IDENTITY, None);
    let on = Item::new("on", &get("SM_Bottle"), ra("SM_Bottle"), &Xf::translate([0., 0., 0.75]), None);
    let above = Item::new("above", &get("SM_Bottle"), ra("SM_Bottle"), &Xf::translate([0.2, 0., 0.77]), None);
    let through = Item::new("through", &get("SM_Bottle"), ra("SM_Bottle"), &Xf::translate([-0.2, 0., 0.70]), None);
    let bb = query::bbox(&table);
    assert_eq!(bb.max[2], 0.75);
    assert_eq!(query::clearance(&on, &table, 0.01).kind, "touching");
    let c = query::clearance(&above, &table, 0.05);
    assert_eq!(c.kind, "near");
    assert!((c.distance - 0.02).abs() < 1e-3, "{c:?}");
    let c = query::clearance(&through, &table, 0.01);
    assert_eq!(c.kind, "intersecting");
    assert!(c.b_line.is_some() || c.a_line.is_some());
    // Stood on a surface that is not perfectly flat, by a hair in it: that is touching.
    let hair = Item::new("hair", &get("SM_Bottle"), ra("SM_Bottle"), &Xf::translate([0.2, 0., 0.7497]), None);
    let c = query::clearance(&hair, &table, 0.01);
    assert!(c.kind == "touching" && c.deep.is_some_and(|d| (d - 0.0003).abs() < 1e-4), "{c:?}");
    let s = query::section(&table, 0.5);
    assert_eq!(s.min.unwrap(), [-0.47, -0.27]);
    let items = [table, above];
    let h = query::ray(&items, [0.3, 0.1, 2.], [0., 0., -1.], 5.).unwrap();
    assert_eq!(h.asset, "SM_Table");
    assert!((h.point[2] - 0.75).abs() < 1e-3);
    assert_eq!(h.line.as_ref().unwrap().line, 3, "the top's box() line");
    let w = query::at(&items, [0.45, 0.25, 0.3], 0.1).unwrap();
    assert_eq!(w.line.as_ref().unwrap().line, 6, "a leg's box() line");
    let floating = query::layout(&items, None, 0.002, &|_| false);
    assert_eq!(floating.len(), 1, "{floating:?}");
    assert_eq!(floating[0].kind, "floating");
    assert!(floating[0].message.contains("20 mm"), "{}", floating[0].message);
}

#[test]
fn a_glb_from_elsewhere_is_checked_too() {
    let e = Engine::default();
    let (_, out, _) = e.build("home.star", HOME, &["SM_Knob".into()]).unwrap();
    let f = relay_art::gltf::import(&out[0].built.glb, "x").unwrap();
    assert_eq!(f.name, "SM_Knob");
    assert_eq!(f.collision.len(), 1);
    assert!(f.mesh.v2s("uv").is_some() && f.mesh.rgba8s("color").is_some());
    let report = f.mesh.weld(1e-6).report();
    let built = std::sync::Arc::new(relay_art::engine::Built { key: [0; 32], glb: Vec::new(), report, finished: f, lods: Vec::new(), pieces: Vec::new(), cloth: Vec::new(), stuffs: Vec::new(), looks: Vec::new() });
    let c = check(&built, None, Config::default().rules_for("SM_Knob"));
    assert!(c.ok, "{}", serde_json::to_string(&c).unwrap());
}

#[test]
fn a_part_that_floats_is_said() {
    let e = relay_art::engine::Engine::default();
    let build = |src: &str| e.build("t.star", src, &[]).unwrap_or_else(|e| panic!("{e}")).1.remove(0).built;
    let on = build("a = Asset('SM_Shelf')\na.box((.6, .3, .02), mat = 'Oak')\na.box((.1, .1, .1), mat = 'Oak', at = (0, 0, .06))\na.done()");
    assert!(on.looks.is_empty(), "{:?}", on.looks);
    let off = build("a = Asset('SM_Shelf')\na.box((.6, .3, .02), mat = 'Oak')\na.box((.1, .1, .1), mat = 'Oak', at = (0, 0, .2))\na.done()");
    assert!(off.looks.iter().any(|l| l.check == "floats" && l.message.contains("14 cm")), "{:?}", off.looks);
}

#[test]
fn a_wall_with_many_corners_collides_on_its_own_faces() {
    // 33 windows give the wall more corners than lines a grid may have: the boxes go on its faces
    // all the same, not on an even grid that leaves them up to half a cell in front or behind.
    let e = relay_art::engine::Engine::default();
    let holes: Vec<String> = (0..33).map(|i| { let y = -1.9 + 0.12 * i as f64; format!("[({y:.2}, 1.0), ({:.2}, 1.0), ({:.2}, 1.3), ({y:.2}, 1.3)]", y + 0.06, y + 0.06) }).collect();
    let src = format!("a = Asset('SM_Wall')\na.box((4, .2, 2.6), at = (0, 2, 1.3), mat = 'Wall')\na.sheet([(-2, 0), (2, 0), (2, 2.6), (-2, 2.6)], [{}], .2, 'Wall', at = (-2.1, 0, 0), rot = (90, 0, 90))\na.done(\"mesh\")", holes.join(", "));
    let built = e.build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{e}")).1.remove(0).built;
    let f = &built.finished;
    let (lo, hi) = f.mesh.bounds().unwrap();
    let wall: Vec<_> = f.collision.iter().map(|c| c.bounds().unwrap()).filter(|(a, z)| (a[0] + z[0]) / 2. < lo[0] + 0.3).collect();
    assert!(wall.len() > 1, "{}", wall.len());
    // Each box's faces along the wall lie on a window's side or the wall's end (within the bevel).
    let mut sides: Vec<f32> = vec![lo[1], hi[1], 1.9, 2.1];
    (0..33).for_each(|i| sides.extend([-1.9 + 0.12 * i as f32, -1.84 + 0.12 * i as f32]));
    for (a, z) in &wall {
        for y in [a[1], z[1]] {
            assert!(sides.iter().any(|s| (y - s).abs() < 0.002), "a box's face at y {y} is on no window's side");
        }
        assert!(a[0] >= lo[0] - 1e-4 && z[0] <= lo[0] + 0.2 + 1e-4);
    }
}

#[test]
fn a_room_collides_in_pieces_with_its_doorway_open() {
    let e = relay_art::engine::Engine::default();
    let room = |done: &str| format!("a = Asset('SM_Room')\na.box((4, .2, 2.6), at = (0, -2, 1.3), mat = 'Wall')\na.box((4, .2, 2.6), at = (0, 2, 1.3), mat = 'Wall')\na.box((.2, 4, 2.6), at = (2, 0, 1.3), mat = 'Wall')\na.sheet([(-2, 0), (-.45, 0), (-.45, 2.1), (.45, 2.1), (.45, 0), (2, 0), (2, 2.6), (-2, 2.6)], [], .2, 'Wall', at = (-2.1, 0, 0), rot = (90, 0, 90))\na.done({done})");
    let built = |src: &str| e.build("t.star", src, &[]).unwrap_or_else(|e| panic!("{e}")).1.remove(0).built;
    let pieces = built(&room("\"mesh\""));
    let f = &pieces.finished;
    assert!(f.collision.len() >= 4, "{}", f.collision.len());
    // In the room, and in the doorway, nothing; in a wall, something.
    let blocked = |p: [f32; 3]| f.collision.iter().any(|c| { let (lo, hi) = c.bounds().unwrap(); (0..3).all(|k| lo[k] - 1e-4 <= p[k] && p[k] <= hi[k] + 1e-4) });
    let x = f.mesh.bounds().unwrap().0[0] + 0.1;
    assert!(!blocked([0., 0., 1.]) && !blocked([x, 0., 1.]) && blocked([x, 1.5, 1.]) && blocked([0., 2., 1.]), "{x}");
    let rules = relay_art::check::Rules::default();
    assert!(relay_art::check::check(&pieces, None, &rules).findings.iter().all(|x| x.check != "collision"));
    let sealed = relay_art::check::check(&built(&room("collide = \"hull\"")), None, &rules);
    assert!(sealed.findings.iter().any(|x| x.check == "collision" && x.message.contains("can't go into it")), "{:?}", sealed.findings);
}

#[test]
fn what_looks_unfinished_is_said() {
    let e = relay_art::engine::Engine::default();
    let said = |body: &str, rules: &str| -> Vec<&'static str> {
        let (r, out, _) = e.build("t.star", &format!("a = Asset('SM_X')\n{body}\n"), &[]).unwrap_or_else(|e| panic!("{e}"));
        let cfg = relay_art::check::Config::parse(rules).unwrap();
        relay_art::check::check(&out[0].built, r.assets.first(), cfg.rules_for("SM_X")).findings.iter().map(|f| f.check).filter(|c| ["coarse", "untouched", "unbaked"].contains(c)).collect()
    };
    let candle = |seg: u32, then: &str| format!("a.lathe([(0, 0), (.031, 0), (.031, .2), (0, .2)], 'Wax', seg={seg})\n{then}a.done()");
    assert_eq!(said(&candle(14, ""), ""), ["coarse"]);
    assert!(said(&candle(72, ""), "").is_empty());
    assert!(said(&candle(14, ""), "[defaults]\nclose = false\n").is_empty());
    let block = |more: &str, paint: &str| format!("a.add(solid.box((1, .5, .5)){more}, 'Stone')\n{paint}a.done()");
    let paint = "a.texture({'Stone': tex.like('limestone')}, size=256)\n";
    assert!(said(&block("", ""), "").is_empty());
    assert_eq!(said(&block("", ""), "[defaults]\nclose = true\n"), ["untouched", "unbaked"]);
    assert_eq!(said(&block("", paint), ""), ["untouched"]);
    assert_eq!(said(&block(".weather('stone', fine=.02)", ""), ""), ["unbaked"]);
    assert!(said(&block(".weather('stone', fine=.02)", paint), "").is_empty());
}
