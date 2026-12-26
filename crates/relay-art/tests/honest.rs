//! Where the tool once misled whoever used it: an option that did nothing without a word, a result that made no
//! sense, a word that came late or pointed the wrong way. One test for each, small.

mod room;

use relay_art::engine::Engine;
use relay_art::rig::Figure;
use relay_art::service::Service;
use room::Room;
use serde_json::{json, Value};
use std::sync::Arc;

/// What is wrong with a recipe, by its text alone.
fn told(text: &str) -> String {
    relay_art::eval("t.star", text).err().unwrap_or_else(|| panic!("should not be taken: {text}")).to_string()
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.make(None, &r, &[]).and_then(|_| e.figures(None, &r, &[]).map(|_| ()))).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

fn figure(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
}

fn mesh(line: &str) -> relay_mesh::Mesh {
    let r = relay_art::eval("t.star", &format!("a = Asset('SM_A')\n{line}\na.done()\n")).unwrap_or_else(|e| panic!("{e}"));
    relay_art::build_asset(&r.assets[0]).mesh
}

fn size(m: &relay_mesh::Mesh) -> [f32; 3] {
    let (lo, hi) = m.bounds().unwrap();
    std::array::from_fn(|k| hi[k] - lo[k])
}

fn call(s: &Service, room: &Room, mut req: Value) -> Value {
    req["root"] = json!(room.to_string_lossy());
    s.handle(&req)
}

fn message(v: &Value) -> String { format!("{} {}", v["error"]["message"].as_str().unwrap_or_else(|| panic!("{v}")), v["error"]["fix"].as_str().unwrap_or("")) }

// ---- options

/// What is right is not refused: each recipe of ours is taken by its text.
#[test]
fn no_recipe_of_ours_is_refused() {
    let dir = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("recipes");
    let mut n = 0;
    for f in std::fs::read_dir(dir).unwrap().map(|f| f.unwrap().path()).filter(|f| f.extension().is_some_and(|e| e == "star")) {
        let name = f.file_name().unwrap().to_string_lossy().into_owned();
        if let Err(e) = relay_art::eval(&name, &std::fs::read_to_string(&f).unwrap()) { panic!("{e}") }
        n += 1;
    }
    assert!(n > 5);
}

#[test]
fn an_option_that_does_nothing_is_an_error_where_it_stands() {
    let e = told("sq = [(0, 0), (1, 0), (1, 1), (0, 1)]\na = Asset('SM_A')\na.add(solid.sweep(sq, [(0, 0, 0), (0, 0, 1)],\n    size=.01), 'Oak')\n");
    assert!(e.contains("t.star:4:5") && e.contains("solid.sweep() `size` does nothing here") && e.contains("scale=.01"), "{e}");
    let named = mesh("a.add(solid.sweep('square', [(0, 0, 0), (0, 0, 1)], size=.01), 'Oak')");
    assert!((size(&named)[0] - 0.01).abs() < 1e-4, "{:?}", size(&named));
}

#[test]
fn a_call_says_which_of_its_options_it_does_not_have() {
    let (s, room) = (Service::new(Default::default()), Room::new("honest-call"));
    std::fs::write(room.join("a.star"), "a = Asset('SM_A')\na.box((1, 1, 1), 'Oak')\na.done()\n").unwrap();
    let e = message(&call(&s, &room, json!({"op": "film", "path": "a.star", "camera": "front"})));
    assert!(e.contains("film has no option `camera`") && e.contains("render"), "{e}");
    let e = message(&call(&s, &room, json!({"op": "build", "recipe": "a.star", "asets": ["SM_A"]})));
    assert!(e.contains("did you mean `assets`"), "{e}");
}

#[test]
fn what_python_has_and_a_recipe_has_not_is_said() {
    for (text, says) in [("x = 2 ** 3\n", "math.pow"), ("while True:\n    pass\n", "for i in range"), ("import math\n", "nothing is imported"), ("f(raise=.1)\n", "cannot name an option"), ("class A:\n    pass\n", "struct(")] {
        let e = told(text);
        assert!(e.contains(says), "{text}: {e}");
    }
    let r = relay_art::eval("t.star", "a = Asset('SM_A')\na.box((1, 1, math.pow(2, 3)), mat='Gold')\ntex.engrave(along=[(0, 0, 0), (.1, .1, 0)], border=['line'], rise=.001)\n");
    assert!(r.is_ok(), "{:?}", r.err().map(|e| e.to_string()));
}

// ---- shapes

#[test]
fn a_lattice_given_metres_is_not_built() {
    let e = fault("a = Asset('SM_A')\na.add(solid.box((.2, .2, .2)).lattice(lambda x, y, z: (0, 0, x)), 'Oak')\na.done()\n");
    assert!(e.contains("run from 0 to 1") && e.contains("t.star:2"), "{e}");
    let ok = mesh("a.add(solid.box((.2, .2, .2)).lattice(lambda x, y, z: (0, 0, .05 * x)), 'Oak')");
    assert!((size(&ok)[2] - 0.25).abs() < 0.01, "{:?}", size(&ok));
}

/// A strap over a box lies flat on it, though its line starts a hair off straight up.
#[test]
fn a_line_that_starts_upwards_does_not_turn_its_section_over() {
    let m = mesh("a.add(solid.sweep('square', [(-.2, .002, 0), (-.2, 0, .1), (0, 0, .15), (.2, 0, .1), (.2, .002, 0)], size=(.04, .002)), 'Oak')");
    let [x, y, _] = size(&m);
    assert!((y - 0.04).abs() < 0.006, "{x} by {y}: its breadth is across the box");
}

#[test]
fn a_shape_that_stays_open_is_said_by_its_profile() {
    let cut = |prof: &str| format!("a = Asset('SM_A')\na.add(solid.box((1, 1, 1)).cut(solid.lathe({prof})), 'Oak')\na.done()\n");
    let e = told(&cut("[(.2, -.6), (.2, .6)]"));
    assert!(e.contains("left open at (0.2, -0.6)") && e.contains("on the axis"), "{e}");
    assert!(relay_art::eval("t.star", &cut("[(0, -.6), (.2, -.6), (.2, .6), (0, .6)]")).is_ok());
    assert!(relay_art::eval("t.star", &cut("[(.2, -.1), (.3, -.1), (.3, .1), (.2, .1), (.2, -.1)]")).is_ok());
}

#[test]
fn grooves_say_their_axis_and_where_there_is_room() {
    let e = fault("a = Asset('SM_A')\na.add(solid.box((.6, .1, .004)).grooves(axis='z', at=[.3], w=.01, deep=.002), 'Oak')\na.done()\n");
    assert!(e.contains("at=[0.3]") && e.contains("along z") && e.contains("axis=\"x\"?"), "{e}");
}

#[test]
fn a_belt_on_no_garment_says_what_is_one() {
    let e = told("a = Asset('SM_A')\na.add(cloth.rect(.4, .4, floor=0).belt(), 'Oak')\n");
    assert!(e.contains("cloth.wear") && e.contains("strap round the waist"), "{e}");
}

// ---- bodies

#[test]
fn a_fine_body_leaves_its_hair_its_locks() {
    let locks = |tris: u32| {
        let f = figure(&format!("f = Figure('SK_A')\nf.human(tris={tris})\nf.hair('short', solid=True, tris=4000)\nf.done()"));
        let (mat, part) = (f.mesh.u32s("mat").unwrap(), f.mats.iter().position(|m| m == "Hair").unwrap() as u32);
        mat.iter().filter(|m| **m == part).count()
    };
    let (few, many) = (locks(9000), locks(60000));
    assert!(many as f32 > 0.8 * few as f32, "{few} faces of hair on a body of 9000, {many} on one of 60000");
}

#[test]
fn the_material_of_one_lump_is_not_that_of_all() {
    let f = figure("f = Figure('SK_A')\nf.bone('root')\nf.bone('head', 'root', at=(0, 0, .5))\nf.egg('root+0,0,.3', (.2, .2, .3))\nf.egg('head+0,-.2,0', .03, mat='Eye', melt=.005)\nf.grow(tris=2000)\nf.done()");
    let eye = f.mats.iter().position(|m| m == "Eye").unwrap() as u32;
    let own = f.mesh.u32s("mat").unwrap();
    let share = own.iter().filter(|m| **m == eye).count() as f32 / own.len() as f32;
    assert!(share > 0. && share < 0.3, "{share} of it is Eye");
}

#[test]
fn what_is_larger_than_its_body_is_not_put_on_it() {
    let e = fault("f = Figure('SK_A')\nf.human(tris=6000)\nf.add(solid.box((9, 9, 1)), 'Hair', bone='head')\nf.done()");
    assert!(e.contains("9.00 by 9.00") && e.contains("in metres") && e.contains("t.star:3"), "{e}");
}

/// A greave of the right leg has nothing under it on the left one, however near that stands.
#[test]
fn a_plate_covers_its_own_limb_alone() {
    let f = figure("f = Figure('SK_A')\nf.human(tris=9000, weight=1)\nf.plate('cuisse_r', 'Steel')\nf.done()");
    let bare = figure("f = Figure('SK_A')\nf.human(tris=9000, weight=1)\nf.done()");
    let left = |f: &Figure| {
        let own: Vec<bool> = f.joints.iter().map(|j| j.name.starts_with("thigh") && j.name.ends_with("_l")).collect();
        let plate = f.mesh.u32s("plate").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; f.mesh.faces()]);
        (0..f.mesh.faces()).filter(|t| plate[*t] == 0 && f.mesh.face_verts(*t).iter().all(|v| own[f.skin[*v as usize][0].0 as usize])).count()
    };
    assert_eq!(left(&f), left(&bare), "the left thigh is whole");
}

#[test]
fn a_glove_on_the_hand_is_on_its_fingers() {
    let f = figure("f = Figure('SK_A')\nf.human(tris=9000)\nf.wear('Leather', ['hand'])\nf.done()");
    let glove = f.mats.iter().position(|m| m == "Leather").unwrap() as u32;
    let mat = f.mesh.u32s("mat").unwrap();
    let finger = f.joints.iter().position(|j| j.name == "index_02_l").unwrap() as u16;
    let on = (0..f.mesh.faces()).filter(|t| mat[*t] == glove && f.mesh.face_verts(*t).iter().any(|v| f.skin[*v as usize][0].0 == finger)).count();
    assert!(on > 10, "{on} faces of the glove on a finger");
}

/// The painted top showed at the collar of a real shirt; one that is not grown keeps it all the same.
#[test]
fn a_shirt_put_on_takes_the_place_of_the_painted_top() {
    let r = |age: u32, wear: &str, top: &str| format!("{:?}", relay_art::eval("t.star", &format!("f = Figure('SK_A')\nf.human(age={age}, tris=6000)\n{wear}f.texture(tex.body(f{top}), size=256)\nf.done()\n")).unwrap_or_else(|e| panic!("{e}")).figures[0].texture);
    let shirt = "f.add(cloth.wear('shirt', on=f), 'Linen')\n";
    let spans = |s: String| s.split("span").next().unwrap_or("").to_string();
    assert_eq!(spans(r(30, shirt, "")), spans(r(30, shirt, ", top=False")));
    assert_ne!(spans(r(30, "", "")), spans(r(30, "", ", top=False")));
    assert_ne!(spans(r(30, "f.add(cloth.wear('coat', on=f), 'Wool')\n", "")), spans(r(30, shirt, "")), "a coat is open in front");
    assert_eq!(spans(r(12, shirt, "")), spans(r(12, shirt, ", top=True")));
}

/// Two holes that share a point tore a visor into shards.
#[test]
fn holes_of_a_visor_are_cut_or_refused() {
    let of = |holes: &str| format!("f = Figure('SK_A')\nf.human(tris=9000)\nf.plate('mask', 'Steel', holes={holes})\nf.done()");
    let f = figure(&of("[(-.35, .6, .12, .05), (.35, .6, .12, .05)]"));
    let whole = figure("f = Figure('SK_A')\nf.human(tris=9000)\nf.plate('mask', 'Steel')\nf.done()");
    // No face of it is drawn out: a shard is as long as the visor is wide.
    let longest = |f: &Figure| {
        let part = f.parts.iter().position(|p| p == "mask").unwrap() as u32;
        let own = f.mesh.u32s("part").unwrap();
        (0..f.mesh.faces()).filter(|t| own[*t] == part).flat_map(|t| { let v: Vec<_> = f.mesh.face_verts(t).iter().map(|v| f.mesh.positions[*v as usize]).collect(); (0..v.len()).map(|i| relay_mesh::math::len(relay_mesh::math::sub(v[i], v[(i + 1) % v.len()]))).collect::<Vec<_>>() }).fold(0., f32::max)
    };
    assert!(longest(&f) < 2.5 * longest(&whole), "{} beside {}", longest(&f), longest(&whole));
    let e = fault(&of("[(-.02, .6, .03, .03), (.02, .6, .03, .03)]"));
    assert!(e.contains("run into each other") && e.contains("one larger hole"), "{e}");
}

#[test]
fn a_plate_of_ones_own_says_only_what_it_lacks() {
    let e = told("f = Figure('SK_A')\nf.human(tris=6000)\nf.plate('mine', 'Steel', along=['lowerarm_l', 'hand_l'], over=['lowerarm_l'])\n");
    assert!(e.contains("lacks hold=") && !e.contains("along= (") && !e.contains("over= ("), "{e}");
}

// ---- checks

fn findings(text: &str, toml: &str) -> Vec<(String, String)> {
    let (s, room) = (Service::new(Default::default()), Room::new(&format!("honest-check-{}", text.len())));
    std::fs::write(room.join("a.star"), text).unwrap();
    std::fs::write(room.join("art.toml"), toml).unwrap();
    let a = call(&s, &room, json!({"op": "check", "recipe": "a.star"}));
    fn all(v: &Value, out: &mut Vec<(String, String)>) {
        match v {
            Value::Object(o) => {
                if let (Some(c), Some(m)) = (o.get("check").and_then(Value::as_str), o.get("message").and_then(Value::as_str)) { out.push((c.into(), format!("{m} | {}", o.get("fix").and_then(Value::as_str).unwrap_or("")))) }
                o.values().for_each(|v| all(v, out));
            }
            Value::Array(a) => a.iter().for_each(|v| all(v, out)),
            _ => {}
        }
    }
    let mut out = Vec::new();
    all(&a, &mut out);
    out
}

#[test]
fn a_ball_turned_fine_is_not_coarse_for_its_foot() {
    let ball = |seg: u32| format!("a = Asset('SM_A')\na.lathe([(0, 0), (.1, 0), (.12, .02), (.1, .04), (.04, .05)] + [(.2 * math.cos(t * math.pi / 40), .25 + .2 * math.sin(t * math.pi / 40)) for t in range(-19, 20)] + [(0, .45)], 'Gold', seg={seg})\na.done()\n");
    let coarse = |seg| findings(&ball(seg), "").into_iter().filter(|f| f.0 == "coarse").collect::<Vec<_>>();
    assert!(coarse(128).is_empty(), "{:?}", coarse(128));
    let few = coarse(8);
    assert!(few.iter().any(|f| f.1.contains(", at (")), "{few:?}");
}

#[test]
fn too_many_triangles_says_which_parts_and_how() {
    let f = findings("a = Asset('SM_A')\na.box((1, 1, .1), mat='Oak')\na.lathe([(0, 0)] + [(.3, .01 * i) for i in range(60)] + [(0, .6)], 'Gold', seg=128)\na.done()\n", "[defaults]\nbudget = 2000\n");
    let b = f.iter().find(|f| f.0 == "budget").unwrap_or_else(|| panic!("{f:?}"));
    assert!(b.1.contains("lathe at line 3") && b.1.contains("seg=64, not 128") && b.1.contains("nothing here is sculpted"), "{b:?}");
}

#[test]
fn glass_wants_no_paint_and_thread_is_told_its_line() {
    let f = findings("a = Asset('SM_A')\na.box((.2, .2, .2), mat='Oak')\na.box((.1, .1, .1), mat='Glass', at=(0, 0, .2))\na.box((.1, .1, .1), mat='CreamThread', at=(.2, 0, .05))\na.texture({'Oak': tex.like('wood')}, size=256)\na.done()\n", "");
    let u: Vec<_> = f.iter().filter(|f| f.0 == "unpainted").collect();
    assert!(u.len() == 1 && !u[0].1.contains("Glass") && u[0].1.contains("\"CreamThread\": tex.like(\"cloth\""), "{f:?}");
}

/// Said from the bare body, before all it wears is made.
#[test]
fn a_clip_too_short_for_its_moves_is_said_first() {
    let t = "f = Figure('SK_A')\nf.human(tris=20000)\nf.add(cloth.wear('shirt', on=f), 'Linen')\nf.add(cloth.wear('trousers', on=f), 'Linen')\nf.done()\nf.clip('Strike', .4).strike()\n";
    let e = Engine::default();
    let r = e.recipe("t.star", t).unwrap();
    let files = Default::default();
    let said = relay_art::rig::act::soon(&r.figures[0], &files).unwrap_err().to_string();
    assert!(said.contains("its acts take") && said.contains("0.40 s long") && said.contains("t.star:6"), "{said}");
    let r = e.recipe("t.star", &t.replace(", .4)", ")")).unwrap();
    assert!(relay_art::rig::act::soon(&r.figures[0], &files).is_ok());
}

/// A skirt hung on the legs' own bones tears in the first step, and nobody wants that: six rounds went on "more ease=".
#[test]
fn a_skirt_swings_unless_it_is_told_not_to() {
    let swings = |line: &str| {
        let r = relay_art::eval("t.star", &format!("f = Figure('SK_A')\nf.human(tris=8000)\nc = cloth.wear({line}\nf.done()\n")).unwrap_or_else(|e| panic!("{e}"));
        r.figures[0].parts.iter().map(|p| p.swing.is_some()).collect::<Vec<_>>()
    };
    for kind in ["skirt", "dress", "coat"] { assert_eq!(swings(&format!("'{kind}', on=f)\nf.add(c, 'Wool')")), [true], "{kind}") }
    assert_eq!(swings("'dress', on=f)\nf.add(c, 'Wool', swing=False)"), [false]);
    // Its buttons are on it, and trousers are two legs.
    assert_eq!(swings("'coat', on=f)\nf.add(c, 'Wool'); f.add(c.buttons(4), 'Brass')"), [true, false]);
    assert_eq!(swings("'trousers', on=f)\nf.add(c, 'Wool')"), [false]);
}

/// Trouser legs that touch are no skirt, and a coat that is open in front goes round both legs all the same.
#[test]
fn trousers_and_an_open_coat_are_told_apart() {
    use relay_art::rig::advice::{how, How};
    let f = figure("f = Figure('SK_A')\nf.human(tris=8000)\nf.add(cloth.wear('trousers', on=f, step=.03), 'Denim')\nf.add(cloth.wear('coat', on=f, step=.03), 'Felt', swing=False)\nf.done()\n");
    assert_eq!(["Denim", "Felt"].map(|n| how(&f, n)), [How::Cloth, How::Skirt]);
}

/// The advice has the word that thing takes: a plate has no ease=, and more ease= mends no skirt.
#[test]
fn the_advice_is_of_the_thing_it_is_about() {
    use relay_art::rig::advice::{how, room, torn, How};
    let f = figure("f = Figure('SK_A')\nf.human(tris=8000)\nf.wear('Mail', ['spine', 'upperarm'], out=.004)\nf.armor('breastplate', 'Plate')\nf.add(cloth.wear('shorts', on=f, step=.03), 'Linen')\nf.done()\n");
    assert_eq!(["Mail", "breastplate", "Linen", "nothing"].map(|n| how(&f, n)), [How::Skin, How::Plate, How::Cloth, How::Other]);
    // By itself: under the shorts put on over it nothing of it but its waist is ever seen, and the rest is cut away.
    let g = figure("f = Figure('SK_A')\nf.human(tris=8000)\nf.add(cloth.wear('skirt', on=f, step=.03), 'Wool', swing=False)\nf.done()\n");
    assert_eq!(how(&g, "Wool"), How::Skirt);
    let plate = room(How::Plate, "breastplate");
    assert!(plate.contains("out=") && plate.contains("breastplate") && !plate.contains("ease="), "{plate}");
    assert!(torn(How::Skirt, false).contains("swing=True") && !torn(How::Skirt, false).contains("ease="));
    // Nor is what the recipe has done already asked of it.
    assert!(torn(How::Skin, false).contains("twist") && !torn(How::Skin, true).contains("twist"));
}

/// Lames are bones of the tool's own: that those of a closed hand are not where the open one's are is no fault of the recipe.
#[test]
fn armour_on_a_hand_that_holds_something_is_no_crooked_body() {
    let f = figure("f = Figure('SK_A')\nf.human(tris=8000)\nf.armor(['gauntlet', 'fingers'], 'Plate')\nf.socket('grip_r', 'hand_r')\nf.add(solid.cyl(.014, .3), 'Wood', at='grip_r')\nf.grip('hand_r')\nf.done()\n");
    let said: Vec<_> = relay_art::rig::check::check(&f).into_iter().filter(|x| x.check == "sides").map(|x| x.message).collect();
    assert!(said.is_empty(), "{said:?}");
}

/// The nearest letters are not the nearest sense.
#[test]
fn a_word_others_use_is_answered_with_ours() {
    let t = "a = Asset('SM_A')\na.box((1, 1, 1), at=(0, 0, .5), mat='Wood')\na.done()\n";
    let e = told(&format!("{t}render('x', of={{'of': 'SM_A', 't': .8}})\n"));
    assert!(e.contains("`time`") && !e.contains("did you mean `at`"), "{e}");
    let e = told("f = Figure('SK_W')\nf.beast('wolf')\nf.texture(tex.body(f) | {'Fur': tex.like('fur')})\nf.done()\n");
    assert!(e.contains("tex.body(f)") && e.contains("groom"), "{e}");
}

// ---- what the second maker met

#[test]
fn a_name_of_a_kind_or_a_cloth_is_answered_with_what_paints_it() {
    let birch = told("tex.like('birch')\n");
    assert!(birch.contains("tex.like(\"bark\", kind=\"birch\")"), "{birch}");
    let fill = told("tex.engrave(fill='acanthus')\n");
    assert!(fill.contains("family=\"acanthus\"") && fill.contains("filigree"), "{fill}");
    for ok in ["tex.like('linen')\n", "tex.engrave(metal='steel')\n", "world.house(age=.3)\n"] { relay_art::eval("t.star", ok).unwrap_or_else(|e| panic!("{ok}: {e}")); }
}

/// The very words the spec has for a place, in a recipe's own render().
#[test]
fn a_recipe_may_say_a_camera_that_stands_on_the_ground() {
    let t = |camera: &str| format!("render('x', camera={camera})\n");
    for ok in ["{'from': (10, -330), 'to': (0, 0), 'up': 1.7}", "[{'from': (10, -330), 'to': (0, 0), 'up': 1.7, 'name': 'a'}, 'front']"] {
        relay_art::eval("t.star", &t(ok)).unwrap_or_else(|e| panic!("{ok}: {e}"));
    }
    // What is wrong beside it is still said, and so is a place without a ground.
    assert!(told(&t("{'from': (10, -330), 'lens': 'long'}")).contains("lens"));
    let (s, room) = (Service::new(Default::default()), Room::new("honest-ground"));
    std::fs::write(room.join("a.star"), "a = Asset('SM_A')\na.box((1, 1, 1), at=(0, 0, .5), mat='Oak')\na.done()\n").unwrap();
    let e = message(&call(&s, &room, json!({"op": "render", "path": "a.star", "camera": {"from": [3, -3], "to": [0, 0]}, "size": 64})));
    assert!(e.contains("stands on the ground of a place()"), "{e}");
}

/// Over an open palm is over it, whichever way the hand is turned.
#[test]
fn a_place_off_a_bone_can_be_upright() {
    use relay_art::rig::{globals, motion::place};
    let f = figure("f = Figure('SK_A')\nf.human(tris=8000)\nf.done()\nc = f.clip('Up', .5)\nc.keys('lowerarm_l', [(0, (0, 0, 80))])\nc.keys('hand_l', [(0, (90, 40, 0))])\n");
    let (rest, now) = (globals(&f.joints, &f.rest()), globals(&f.joints, &f.clips[0].at(0.)));
    let at = |s: &str| place(&f, &now, &rest, s).unwrap();
    let (hand, turned, up) = (at("hand_l"), at("hand_l+0,0,.15"), at("hand_l^0,0,.15"));
    assert!((up[2] - hand[2] - 0.15).abs() < 1e-5 && (up[0] - hand[0]).abs() < 1e-5, "{hand:?} {up:?}");
    assert!((turned[2] - hand[2] - 0.15).abs() > 0.02, "{hand:?} {turned:?}");
    let e = told("f = Figure('SK_A')\nf.human(tris=8000)\nf.add(solid.ball(.02), 'Gold', at='hand_l^0,0,.1')\nf.done()\nf.clip('A', 1).reach('hand_r', 'hand_l^0,.1')\n");
    assert!(e.contains("after ^ go three numbers"), "{e}");
}

/// A question that finds nothing says why, and one of a wide land is not stopped at 100 metres.
#[test]
fn a_question_with_no_answer_says_why() {
    let (s, room) = (Service::new(Default::default()), Room::new("honest-ask"));
    std::fs::write(room.join("a.star"), "a = Asset('SM_Hill')\na.add(solid.box((900, 900, 40), at=(0, 0, 20)), 'Rock')\na.done()\n").unwrap();
    std::fs::write(room.join("b.star"), "f = Figure('SK_B')\nf.human(tris=8000)\nf.done()\n").unwrap();
    let ask = |r: &str, q: Value| call(&s, &room, json!({"op": "query", "recipe": r, "q": q}));
    assert_eq!(ask("a.star", json!({"ray": {"from": [5, 5, 1000], "dir": [0, 0, -1]}}))["ray"]["point"][2], 40.0);
    assert_eq!(ask("a.star", json!({"height": [100, -300]}))["height"], 40.0);
    let v = ask("a.star", json!({"height": [1000, 0]}));
    assert!(v["height"].is_null() && v["why"].as_str().unwrap().contains("450"), "{v}");
    let v = ask("a.star", json!({"at": [0, 0, 43]}));
    assert!(v["at"].is_null() && v["why"].as_str().unwrap().contains("3.0 metres off") || v["why"].as_str().unwrap().contains("3 metres off"), "{v}");
    let v = call(&s, &room, json!({"op": "where", "recipe": "b.star", "point": [0, 0, 1]}));
    assert!(v["where"].is_null() && v["why"].as_str().unwrap().contains("SK_B is a figure"), "{v}");
}

/// Jowls on an ogre stopped the whole body with a word about rims, at the line above.
#[test]
fn a_heavy_ogre_has_a_neck() {
    let f = figure("f = Figure('SK_O')\nf.human('ogre', weight=.75, tris=20000)\nf.fat(['belly', 'chins', 'jowls'], much=.8)\nf.done()\n");
    assert!(f.mesh.faces() > 10_000);
}

/// What is looked at closely was asked for, and is not "cut"; a tree's roots do not lift the rest off the floor.
#[test]
fn a_picture_says_only_what_is_wrong_with_it() {
    let (s, room) = (Service::new(Default::default()), Room::new("honest-look"));
    std::fs::write(room.join("a.star"), "a = Asset('SM_Crate')\na.box((1, 1, 1), at=(0, 0, .5), mat='Oak')\na.done()\nb = Asset('SM_Post')\nb.box((.1, .1, 2), at=(0, 0, .6), mat='Oak')\nb.done()\n").unwrap();
    let draw = |more: Value| { let mut v = json!({"op": "render", "path": "a.star", "of": ["SM_Crate"], "size": 96, "samples": 4}); more.as_object().unwrap().iter().for_each(|(k, x)| v[k] = x.clone()); let v = call(&s, &room, v); assert_eq!(v["ok"], true, "{v}"); v };
    let cut = |v: &Value| v["findings"].to_string().contains("is cut by");
    assert!(!cut(&draw(json!({"camera": {"from": [0, -2, 0.5], "to": [0, 0, 0.5], "across": 0.4}}))));
    assert!(cut(&draw(json!({"camera": {"from": [0, -5, 0.5], "to": [0.9, 0, 0.5], "lens": 60}}))));
    let v = draw(json!({"of": [{"of": "SM_Crate"}, {"of": "SM_Post", "at": [1.5, 0, 0]}], "floor": "shadow"}));
    assert!(v["notes"].to_string().contains("SM_Post goes 0.40 m under it"), "{v}");
}

/// It lay now on one side of the blade and now on the other, and nobody said so.
#[test]
fn a_band_that_runs_inside_a_blade_is_told() {
    let notes = |y: f64| {
        let t = format!("a = Asset('SM_A')\na.add(forge.sword('arming').solid('Blade'), 'Blade')\na.texture({{'Blade': tex.like('steel').add(tex.engrave(along=[(-.004, {y}, .08), (-.003, {y}, .54)], border=['vine'], wide=.02))}}, size=256)\na.done()\n");
        let e = Engine::default();
        let r = e.recipe("t.star", &t).unwrap();
        serde_json::to_string(&e.make(None, &r, &[]).unwrap()[0].built.finished.maps.as_ref().unwrap().said).unwrap()
    };
    assert!(!notes(-0.01).contains("runs through the inside"));
    let v = notes(0.);
    assert!(v.contains("runs through the inside"), "{v}");
}

/// Palm up is up, on either hand and from however the arm brought it.
#[test]
fn a_palm_looks_where_it_is_told() {
    use relay_art::rig::{globals, math::{inv, qmul, turn}, palm::{held, way, Held, FINGERS, PALMS}, parts::palm};
    use relay_mesh::math::dot;
    let f = figure("f = Figure('SK_A')\nf.human(tris=8000)\nf.done()\nc = f.clip('Up', .5)\nc.keys('lowerarm_l', [(0, (0, 30, 80))], both=True)\n");
    let (rest, now) = (globals(&f.joints, &f.rest()), globals(&f.joints, &f.clips[0].at(0.)));
    for (hand, left) in [("hand_l", true), ("hand_r", false)] {
        let j = f.joint(hand).unwrap();
        let tip = f.joint(&hand.replace("hand", "middle_03")).unwrap();
        let (out, ahead) = (palm(&f, &rest, j).unwrap(), relay_mesh::math::unit(relay_mesh::math::sub(rest[tip].t, rest[j].t)));
        for p in PALMS {
            let to = way(p, &PALMS, left).unwrap();
            let look = |q| turn(qmul(q, inv(rest[j].r)), out);
            let q = held(&f, &rest, &now[j], j, &Held { palm: Some(to), fingers: None }).unwrap();
            assert!(dot(look(q), to.map(|x| x as f32)) > 0.999, "{hand} {p}");
            for w in FINGERS {
                let at = way(w, &FINGERS, left).unwrap();
                let q = held(&f, &rest, &now[j], j, &Held { palm: Some(to), fingers: Some(at) });
                if at.iter().zip(to).map(|(a, b)| a * b).sum::<f64>().abs() > 0.5 { assert!(q.unwrap_err().contains("cannot point"), "{p} {w}"); continue }
                let q = q.unwrap();
                assert!(dot(look(q), to.map(|x| x as f32)) > 0.999, "{hand} {p} {w}");
                assert!(dot(turn(qmul(q, inv(rest[j].r)), ahead), at.map(|x| x as f32)) > 0.8, "{hand} {p} {w}");
            }
        }
    }
    let foot = f.joint("foot_l").unwrap();
    assert!(held(&f, &rest, &now[foot], foot, &Held { palm: Some([0., 0., 1.]), fingers: None }).unwrap_err().contains("rot="));
}

/// In a recipe it is a word of reach(), and one that says the turn twice or a word it does not know is told so.
#[test]
fn a_reach_turns_the_palm() {
    use relay_art::rig::{globals, math::{inv, qmul, turn}, parts::palm};
    let reach = |how: &str| format!("f = Figure('SK_A')\nf.human(tris=8000)\nf.done()\nf.clip('Hold', 1).reach('hand_l', (.25, -.35, 1.3), {how})\n");
    let f = figure(&reach("palm='up'"));
    let (rest, now) = (globals(&f.joints, &f.rest()), globals(&f.joints, &f.clips[0].at(0.5)));
    let j = f.joint("hand_l").unwrap();
    let up = turn(qmul(now[j].r, inv(rest[j].r)), palm(&f, &rest, j).unwrap());
    assert!(up[2] > 0.98, "{up:?}");
    let e = told(&reach("palm='sky'"));
    assert!(["\"up\"", "\"down\"", "\"in\"", "\"front\"", "sky"].iter().all(|w| e.contains(w)), "{e}");
    assert!(told(&reach("palm='up', rot=(0, 0, 90)")).contains("take one of them"));
}

// ---- what a figure is put together from

/// A character's triangles are counted as a prop's are, and one word makes them fewer: painted or not, far versions with it.
#[test]
fn a_figure_is_held_to_its_triangles() {
    let room = Room::new("honest-count");
    let s = Service::new(Engine::default());
    std::fs::write(room.join("art.toml"), "[[class]]\nname = \"people\"\nmatch = [\"SK_*\"]\nbudget = 9000\n").unwrap();
    let recipe = |done: &str| format!("f = Figure('SK_A')\nf.human(tris=8000)\nf.add(solid.ball(.05, seg=48), 'Iron', at=(0, -.15, 1.2), bone='spine_03')\nf.texture({{'Skin': tex.like('skin')}}, size=256)\nf.done({done})\n");
    let build = |done: &str| {
        std::fs::write(room.join("a.star"), recipe(done)).unwrap();
        call(&s, &room, json!({"op": "build", "recipe": "a.star"}))["figures"][0].clone()
    };
    let v = build("");
    let n = v["tris"].as_u64().unwrap_or_else(|| panic!("{v}"));
    let f = v["findings"].as_array().unwrap().iter().find(|f| f["check"] == "budget").unwrap_or_else(|| panic!("no word on {n} triangles: {v}"));
    assert!(n > 9000 && f["severity"] == "warning" && f["message"].as_str().unwrap().contains("Iron") && f["fix"].as_str().unwrap().contains("tris=9000"), "{f}");
    let v = build("tris=6000, lods=[.5]");
    let n = v["tris"].as_u64().unwrap();
    assert!((4000..=6000).contains(&n) && v["texture"].is_object(), "{v}");
    assert!((n / 3..=n / 2 + n / 50).contains(&v["lods"][0].as_u64().unwrap()), "{v}");
    assert!(!v["findings"].to_string().contains("budget"), "{v}");
    assert!(told("f = Figure('SK_A')\nf.human()\nf.done(tris=3)\n").contains("such as 60000"));
}

/// A part beside a body is told as one beside a prop is; what rests on it, runs through it or lies in it is not.
#[test]
fn a_part_that_touches_nothing_is_told() {
    let floats = |parts: &str| {
        let f = figure(&format!("f = Figure('SK_F')\nf.bone('root')\nf.egg((0, 0, .3), .3, bone='root')\nf.grow(.05)\n{parts}f.done()\n"));
        relay_art::rig::check::check(&f).into_iter().filter(|f| f.check == "floats").map(|f| f.message).collect::<Vec<_>>()
    };
    let far = floats("f.add(solid.box((.2, .2, .2), at=(2, 0, 2)), 'Iron', bone='root')\n");
    assert!(far.len() == 1 && far[0].starts_with("Iron floats 2"), "{far:?}");
    // Two that hold each other and nothing else are two that float.
    assert_eq!(floats("f.add(solid.box((.2, .2, .2), at=(2, 0, 2)), 'Iron', bone='root')\nf.add(solid.box((.2, .2, .2), at=(2, 0, 2.2)), 'Gold', bone='root')\n").len(), 2);
    let sound = "f.add(solid.box((.2, .2, .2), at=(0, 0, .69)), 'Iron', bone='root')\nf.add(solid.box((.1, .1, 1), at=(0, 0, 1.2)), 'Wood', bone='root')\n\
        f.add(solid.box((3, .02, .02), at=(0, 0, .3)), 'Steel', bone='root')\nf.add(solid.ball(.02, at=(0, 0, .3)), 'Core', bone='root')\n";
    assert_eq!(floats(sound), Vec::<String>::new());
}
