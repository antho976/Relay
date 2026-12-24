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

/// The advice has the word that thing takes: a plate has no ease=, and more ease= mends no skirt.
#[test]
fn the_advice_is_of_the_thing_it_is_about() {
    use relay_art::rig::advice::{how, room, torn, How};
    let f = figure("f = Figure('SK_A')\nf.human(tris=8000)\nf.wear('Mail', ['spine', 'upperarm'], out=.004)\nf.armor('breastplate', 'Plate')\nf.add(cloth.wear('skirt', on=f, step=.03), 'Wool', swing=False)\nf.add(cloth.wear('shorts', on=f, step=.03), 'Linen')\nf.done()\n");
    assert_eq!(["Mail", "breastplate", "Wool", "Linen", "nothing"].map(|n| how(&f, n)), [How::Skin, How::Plate, How::Skirt, How::Cloth, How::Other]);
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
