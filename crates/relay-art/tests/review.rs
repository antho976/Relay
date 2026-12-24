//! What judges the work: a picture compared, a thing reviewed, a brief that holds an export back,
//! and a snapshot that says what an edit changed.

mod room;

use room::Room;
use relay_art::service::Service;
use serde_json::{json, Value};
use std::path::Path;

fn worktree(tag: &str, files: &[(&str, &str)]) -> Room {
    let d = Room::new(&format!("review-{tag}"));
    std::fs::create_dir_all(d.join("art")).unwrap();
    files.iter().for_each(|(n, t)| std::fs::write(d.join("art").join(n), t).unwrap());
    d
}

fn call(s: &Service, root: &Path, mut req: Value) -> Value {
    req["root"] = json!(root.to_string_lossy());
    s.handle(&req)
}

fn message(a: &Value) -> &str {
    a["error"]["message"].as_str().unwrap_or("")
}

/// The findings of one check.
fn found<'a>(a: &'a Value, check: &str) -> Option<&'a Value> {
    a["findings"].as_array().unwrap_or_else(|| panic!("{a}")).iter().find(|f| f["check"] == check)
}

const GUARD: &str = r#"f = Figure("SK_Guard")
f.human(height=1.8, tris=8000)
plate = solid.ball((.085, .1, .075), seg=24).cut(solid.box((.4, .4, .2), at=(0, 0, -.115)))
f.add(plate, "Gold", at="upperarm_l+.02,0,.03", bone="upperarm_l", both=True)
halo = solid.cyl(.2, .012, rot=(90, 0, 0), seg=48).cut(solid.cyl(.17, .1, rot=(90, 0, 0), seg=48))
f.add(halo, "Gold", at="head+0,.13,.12", bone="head")
f.done()
"#;

#[test]
fn the_spec_holds_a_recipe_that_builds() {
    let text = relay_art::spec::topic("review").unwrap();
    let recipe = text.split("```").nth(1).unwrap().trim_start();
    let root = worktree("spec", &[("guard.star", recipe)]);
    let a = call(&Service::new(Default::default()), &root, json!({"op": "build", "recipe": "art/guard.star"}));
    assert!(a["ok"] == true && a["failed"] == 0, "{a}");
    assert!(text.len() < 7600, "{} characters", text.len());
}

/// Paints a clear picture over a ground that is no one colour, as a sketch has.
fn paint(root: &Path, from: &str, to: &str, ground: impl Fn(f32, f32) -> [f32; 3]) -> (usize, usize) {
    let mut r = png::Decoder::new(std::io::Cursor::new(std::fs::read(root.join(from)).unwrap())).read_info().unwrap();
    let mut b = vec![0; r.output_buffer_size().unwrap()];
    let i = r.next_frame(&mut b).unwrap();
    let (w, h) = (i.width as usize, i.height as usize);
    assert_eq!(i.color_type, png::ColorType::Rgba);
    let step = i.buffer_size() / (w * h) / 4;
    let mut out = Vec::with_capacity(w * h * 3);
    for p in 0..w * h {
        let (x, y) = (p % w, p / w);
        let g = ground(x as f32 / w as f32, y as f32 / h as f32);
        // Brush marks: slow waves and a grain.
        let wave = ((x as f32 * 0.031).sin() * (y as f32 * 0.023 + 1.).cos()) * 0.02 + ((x * 7919 + y * 104_729) % 97) as f32 / 97. * 0.02;
        let a = b[p * 4 * step + 3 * step] as f32 / 255.;
        for (k, g) in g.iter().enumerate() {
            let c = b[p * 4 * step + k * step] as f32 / 255.;
            out.push(((c * a + (g + wave) * (1. - a)).clamp(0., 1.) * 255.) as u8);
        }
    }
    let mut png = Vec::new();
    let mut e = png::Encoder::new(&mut png, w as u32, h as u32);
    e.set_color(png::ColorType::Rgb);
    e.write_header().unwrap().write_image_data(&out).unwrap();
    std::fs::write(root.join(to), png).unwrap();
    (w, h)
}

#[test]
fn a_reference_on_a_painted_ground_gives_its_camera_and_what_is_not_like_it() {
    // The same without its halo, and with smaller plates.
    let poor = GUARD.replace("SK_Guard", "SK_Poor").replace(".085, .1, .075", ".06, .07, .055").replace("f.add(halo", "#f.add(halo");
    let root = worktree("match", &[("guard.star", GUARD), ("poor.star", &poor)]);
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "render", "path": "art/guard.star", "camera": {"turn": 30, "tilt": 8, "lens": 70}, "size": [420, 640], "noise": 0.2, "samples": 24, "light": "product", "out": "ref.png"}));
    assert_eq!(a["ok"], true, "{a}");
    paint(&root, "ref.png", "sketch.png", |u, v| [0.30 + 0.25 * v, 0.34 + 0.1 * v, 0.44 - 0.1 * u]);
    let good = call(&s, &root, json!({"op": "match", "path": "art/guard.star", "reference": "sketch.png"}));
    assert_eq!(good["ok"], true, "{good}");
    let c = &good["camera"];
    assert!((c["turn"].as_f64().unwrap() - 30.).abs() <= 5. && (c["tilt"].as_f64().unwrap() - 8.).abs() <= 5., "{good}");
    assert!(good["score"]["shape"].as_i64().unwrap() >= 85 && good["outline"]["shared"].as_f64().unwrap() > 0.93, "{good}");
    let bad = call(&s, &root, json!({"op": "match", "path": "art/poor.star", "reference": "sketch.png"}));
    let shape = bad["shape"].to_string();
    assert!(shape.contains("the reference has something ") && shape.contains("by head"), "{bad}");
    assert!(shape.contains("plate_"), "{bad}");
    assert!(bad["score"]["shape"].as_i64().unwrap() + 5 < good["score"]["shape"].as_i64().unwrap(), "{bad}");
    // The same ask is the same answer, and one after an edit is compared with it.
    let again = call(&s, &root, json!({"op": "match", "path": "art/poor.star", "reference": "sketch.png"}));
    assert_eq!((&again["camera"], &again["shape"]), (&bad["camera"], &bad["shape"]));
    assert_eq!((&again["score"], &again["id"]), (&bad["score"], &bad["id"]));
    std::fs::write(root.join("art/poor.star"), GUARD.replace("SK_Guard", "SK_Poor")).unwrap();
    let now = call(&s, &root, json!({"op": "match", "path": "art/poor.star", "reference": "sketch.png"}));
    assert!(now["since"]["score"]["shape"].as_i64().unwrap() > 5 && now["since"]["better"].to_string().contains("gone: "), "{now}");
    // Landmarks hold the camera; a wrong one is said with the names there are.
    let l = call(&s, &root, json!({"op": "match", "path": "art/guard.star", "reference": "sketch.png", "landmarks": {"nose_tip": [0.5, 0.1]}}));
    assert!(message(&l).contains("head_top"), "{l}");
    let l = call(&s, &root, json!({"op": "match", "path": "art/guard.star", "reference": "sketch.png", "landmarks": {"chin": [5000, 100]}}));
    assert!(message(&l).contains("outside the reference"), "{l}");
    // A finished picture beside it.
    let p = call(&s, &root, json!({"op": "match", "mine": "ref.png", "reference": "sketch.png"}));
    assert!(p["score"]["all"].as_i64().unwrap() >= 85, "{p}");
    for (req, says) in [(json!({"op": "match", "path": "art/guard.star"}), "reference"), (json!({"op": "match", "reference": "sketch.png"}), "what is yours"), (json!({"op": "match", "path": "art/guard.star", "reference": "art/guard.star"}), "PNG"), (json!({"op": "match", "path": "art/guard.star", "reference": "../x.png"}), "")] {
        let a = call(&s, &root, req);
        assert!(a["ok"] == false && message(&a).contains(says), "{a}");
    }
}

#[test]
fn a_review_finds_what_a_player_would_see() {
    let recipe = r#"a = Asset("SM_Cup")
a.lathe([(0, 0), (.3, 0), (.32, .6), (.3, .6), (.28, .02), (0, .02)], "Clay", seg=48)
a.done()
b = Asset("SM_Panel")
b.span((0, 0, 0), (1, .02, 1), "Pine", bev=0)
b.span((.2, 0, .2), (.8, .02, .8), "Steel", bev=0)
b.done()
c = Asset("SM_Tray")
c.loft([[(-.2, -.2, .1), (-.2, .2, .1), (.2, .2, .1), (.2, -.2, .1)], [(-.15, -.15, 0), (-.15, .15, 0), (.15, .15, 0), (.15, -.15, 0)]], "Steel", cap=(False, True))
c.done()
d = Asset("SM_Stone_Block")
d.box((.4, .3, .2), (0, 0, .1), "Stone", bev=.01)
d.done()
"#;
    let root = worktree("review", &[("bad.star", recipe)]);
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "review", "path": "art/bad.star"}));
    assert_eq!((&a["ok"], &a["done"]), (&json!(true), &json!(false)), "{a}");
    assert_eq!(found(&a, "real_size").unwrap()["of"], "SM_Cup", "{a}");
    let z = found(&a, "z_fight").unwrap();
    assert!(z["of"] == "SM_Panel" && z["sees"].as_str().unwrap().contains("Steel_span"), "{a}");
    assert_eq!(found(&a, "back_faces").unwrap()["of"], "SM_Tray", "{a}");
    assert!(a["findings"].as_array().unwrap().len() <= 10 && root.join(a["path"].as_str().unwrap()).exists());
    // The sound one has nothing of these.
    let a = call(&s, &root, json!({"op": "review", "path": "art/bad.star", "asset": "SM_Stone_Block"}));
    assert_eq!(a["done"], true, "{a}");
    for c in ["real_size", "z_fight", "back_faces", "pivot_off", "shading"] { assert!(found(&a, c).is_none(), "{a}") }
    // What is accepted with a reason stops nothing; a reason that says nothing is refused.
    let a = call(&s, &root, json!({"op": "review", "path": "art/bad.star", "asset": "SM_Cup", "accept": [{"check": "real_size", "why": "a giant's cup in the troll hall"}]}));
    assert!(a["done"] == true && a["accepted"] == 1, "{a}");
    let a = call(&s, &root, json!({"op": "review", "path": "art/bad.star", "platform": "toaster"}));
    assert!(message(&a).contains("mobile, switch, console, pc"), "{a}");
    assert!(message(&call(&s, &root, json!({"op": "review"}))).contains("path"));
}

#[test]
fn plates_that_meet_in_a_clip_are_found_and_those_that_do_not_are_not() {
    let text = |at: &str| format!(r#"f = Figure("SK_Arm")
f.bone("root")
f.bone("a", "root", (0, 0, .2))
f.bone("b", "a", (0, 0, .6))
f.add(solid.box((.1, .1, .3), at=(0, 0, .35), bev=.01), "Steel", bone="a")
f.add(solid.box((.1, .1, .3), at=(0, 0, .80), bev=.01), "Gold", bone="b")
f.add(solid.box((.06, .06, .1), at={at}, bev=.01), "Clay", bone="a")
f.done()
c = f.clip("Bend", seconds=1)
c.key(0, "b", (0, 0, 0))
c.key(1, "b", (0, 95, 0))
"#);
    let root = worktree("clips", &[("near.star", &text("(.2, 0, .6)")), ("far.star", &text("(-.3, 0, .3)"))]);
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "review", "path": "art/near.star"}));
    assert_eq!(a["ok"], true, "{a}");
    let t = found(&a, "through").unwrap_or_else(|| panic!("{a}"));
    assert!(t["sees"].as_str().unwrap().contains("in Bend at"), "{a}");
    let a = call(&s, &root, json!({"op": "review", "path": "art/far.star"}));
    assert!(a["ok"] == true && found(&a, "through").is_none(), "{a}");
    let q = call(&s, &root, json!({"op": "query", "recipe": "art/near.star", "q": {"sweep": ["Gold", "Clay"], "clip": "Bend"}}));
    assert!(q["sweep"][0]["least_mm"].as_f64().unwrap() < -5. && q["sweep"][0]["time"].as_f64().unwrap() > 0.3, "{q}");
    let q = call(&s, &root, json!({"op": "query", "recipe": "art/near.star", "q": {"fit": ["Steel", "Gold"]}}));
    assert!((q["fit"]["min_mm"].as_f64().unwrap() - 150.).abs() < 6., "{q}");
    let q = call(&s, &root, json!({"op": "query", "recipe": "art/near.star", "q": {"fit": ["Steel", "Hat"]}}));
    assert!(message(&q).contains("Steel"), "{q}");
}

#[test]
fn a_plate_half_under_its_robe_is_not_done_and_one_over_it_is() {
    let of = |out: f32| format!(r#"f = Figure("SK_Guard")
f.human(height=1.8, tris=8000)
f.wear("Linen", ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "clavicle"], out=.012)
plate = solid.ball(({}, {}, .17), seg=32).thicken(-.006).cut(solid.box((1, 1, .3), at=(0, 0, .25)))
f.add(plate, "Gold", at="spine_04+0,-.01,.02", bone="spine_04")
f.done()
"#, 0.15 + out, 0.12 + out);
    let root = worktree("buried", &[("in.star", &of(0.)), ("over.star", &of(0.05))]);
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "review", "recipe": "art/in.star"}));
    let f = found(&a, "buried").unwrap_or_else(|| panic!("{a}"));
    assert!(f["part"] == "plate" && a["done"] == false, "{a}");
    let a = call(&s, &root, json!({"op": "review", "recipe": "art/over.star"}));
    assert!(found(&a, "buried").is_none(), "{a}");
}

#[test]
fn a_brief_holds_the_export_until_what_it_asks_for_is_there() {
    let root = worktree("brief", &[("guard.star", GUARD)]);
    let s = Service::new(Default::default());
    let brief = |more: Value| { let mut r = json!({"op": "brief", "path": "art/guard.star", "asset": "SK_Guard"}); more.as_object().unwrap().iter().for_each(|(k, v)| r[k] = v.clone()); call(&s, &root, r) };
    // Nothing asked for is no brief.
    for (set, says) in [(json!({}), "asks for nothing"), (json!({"tris": 9000}), "asks for nothing"), (json!({"must": []}), "must is a list"), (json!({"score": {"all": 70}}), "reference"), (json!({"reference": "no.png"}), "not there"), (json!({"halo": true}), "a brief has no")] {
        let a = brief(json!({"set": set}));
        assert!(a["ok"] == false && message(&a).contains(says), "{a}");
    }
    let a = brief(json!({"set": {"must": ["halo ring behind the head", "a plate on each shoulder", "a sword at the belt"], "tris": 30000}}));
    assert_eq!((&a["ok"], &a["open"]), (&json!(true), &json!(3)), "{a}");
    let export = || call(&s, &root, json!({"op": "export", "recipe": "art/guard.star", "dir": "out"}));
    let a = export();
    assert!(a["ok"] == false && a.to_string().contains("halo ring behind the head"), "{a}");
    assert!(!root.join("out").exists());
    // A proof has to be there, and to be seen.
    let a = brief(json!({"met": {"sword": {"part": "sword"}}}));
    assert!(a["ok"] == false && a.to_string().contains("sword"), "{a}");
    assert!(message(&brief(json!({"met": {"sword": "yes"}}))).contains("a proof is one of"));
    assert!(message(&brief(json!({"met": {"crown": {"part": "halo"}}}))).contains("no must-have"));
    assert_eq!(brief(json!({"met": {"halo": {"part": "halo"}, "plate": {"part": "plate"}}}))["open"], 1);
    assert!(message(&brief(json!({"drop": {"sword": "not needed"}}))).contains("no reason"));
    let a = call(&s, &root, json!({"op": "review", "path": "art/guard.star"}));
    assert!(a["done"] == false && a["brief"]["open"].to_string().contains("sword"), "{a}");
    let a = brief(json!({"drop": {"sword": "the guard became a priest who carries a censer"}}));
    assert!(a["open"] == 0 && a["dropped"][0].as_str().unwrap().contains("priest"), "{a}");
    let a = export();
    assert_eq!(a["ok"], true, "{a}");
    // Taken out of the recipe again, its proof falls.
    std::fs::write(root.join("art/guard.star"), GUARD.replace("f.add(halo", "#f.add(halo")).unwrap();
    let a = export();
    assert!(a["ok"] == false && a.to_string().contains("its proof does not hold"), "{a}");
}

#[test]
fn a_snapshot_says_what_an_edit_changed() {
    let text = "a = Asset('SM_Crate')\na.box((.6, .4, .3), (0, 0, .15), 'Pine')\na.done()\nb = Asset('SM_Lid')\nb.box((.6, .4, .02), (0, 0, .01), 'Pine')\nb.done()\nc = Asset('SM_Peg')\nc.box((.02, .02, .1), (0, 0, .05), 'Pine')\nc.done()\n";
    let root = worktree("snap", &[("box.star", text)]);
    let s = Service::new(Default::default());
    let snap = |more: Value| { let mut r = json!({"op": "snap", "path": "art/box.star"}); more.as_object().unwrap().iter().for_each(|(k, v)| r[k] = v.clone()); call(&s, &root, r) };
    let a = snap(json!({"label": "start"}));
    assert!(a["first"] == true && a["kept"]["things"] == 3, "{a}");
    let a = snap(json!({}));
    assert!(a["same"] == 3 && a["changed"].as_array().unwrap().is_empty() && a["kept"]["id"] == 1, "{a}");
    std::fs::write(root.join("art/box.star"), text.replace("(.6, .4, .02)", "(.7, .4, .02)").replace("(.6, .4, .3)", "(.6, .4, .35)")).unwrap();
    let a = snap(json!({"meant": ["SM_Lid"]}));
    assert_eq!(a["same"], 1, "{a}");
    let c = a["changed"].as_array().unwrap();
    assert!(c[0]["of"] == "SM_Crate" && c[0]["not_meant"] == true && c[0]["change"].as_str().unwrap().contains("30 to 35 cm high"), "{a}");
    assert!(c[1]["of"] == "SM_Lid" && c[1]["change"].as_str().unwrap().contains("60 to 70 cm wide") && c[1].get("not_meant").is_none(), "{a}");
    assert!(root.join(a["path"].as_str().unwrap()).exists());
    assert_eq!(snap(json!({"against": "start", "keep": false}))["changed"].as_array().unwrap().len(), 2);
    assert!(message(&snap(json!({"against": "noon"}))).contains("no snapshot"));
    // Against git, where the folder is in none, or the file not in it.
    assert!(message(&call(&s, &root, json!({"op": "diff", "a": "art/box.star", "b": "HEAD"}))).contains("HEAD"));
    let git = |a: &[&str]| assert!(std::process::Command::new("git").arg("-C").arg(&*root).args(["-c", "user.name=t", "-c", "user.email=t@t", "-c", "commit.gpgsign=false"]).args(a).output().unwrap().status.success(), "{a:?}");
    git(&["init", "-q"]);
    git(&["add", "art"]);
    git(&["commit", "-q", "-m", "x"]);
    std::fs::write(root.join("art/box.star"), text).unwrap();
    let a = call(&s, &root, json!({"op": "diff", "a": "art/box.star", "b": "HEAD"}));
    assert!(a["against"] == "HEAD" && a["changed"].as_array().unwrap().len() == 2, "{a}");
}

#[test]
fn odd_input_is_an_error_that_says_what_to_give_and_never_a_panic() {
    let root = worktree("odd", &[
        ("guard.star", GUARD),
        ("tiny.star", "a = Asset('SM_Speck')\na.box((.0002, .0002, .0002))\na.done()\n"),
        ("huge.star", "a = Asset('SM_Hill')\na.box((9000, 9000, 400))\na.done()\n"),
        ("none.star", "x = 1\n"),
    ]);
    let flat = |w: usize, h: usize, c: [u8; 4]| {
        let mut out = Vec::new();
        let mut e = png::Encoder::new(&mut out, w as u32, h as u32);
        e.set_color(png::ColorType::Rgba);
        e.write_header().unwrap().write_image_data(&c.repeat(w * h)).unwrap();
        out
    };
    std::fs::write(root.join("grey.png"), flat(200, 300, [120, 120, 120, 255])).unwrap();
    std::fs::write(root.join("clear.png"), flat(200, 300, [0, 0, 0, 0])).unwrap();
    std::fs::write(root.join("dot.png"), flat(1, 1, [255, 0, 0, 255])).unwrap();
    std::fs::write(root.join("words.png"), b"not a picture").unwrap();
    let s = Service::new(Default::default());
    let same = |q: Value| {
        let mut r = json!({"op": "match", "recipe": "art/guard.star"});
        q.as_object().unwrap().iter().for_each(|(k, v)| r[k] = v.clone());
        let a = call(&s, &root, r);
        // Refused with words, or answered with a doubt: never a clean answer.
        assert!(a["ok"] == false && message(&a).len() > 15 || a["unsure"].as_array().is_some_and(|u| !u.is_empty()), "{q}: {a}");
    };
    same(json!({}));
    for r in ["grey.png", "clear.png", "dot.png", "words.png", "gone.png", "../../etc/passwd"] { same(json!({"reference": r})) }
    for q in [json!({"box": [0, 0, 0, 0]}), json!({"box": [9]}), json!({"polygon": [[1, 1]]}), json!({"landmarks": {"tail_tip": [0.5, 0.5]}}), json!({"landmarks": {"chin": "up"}}),
        json!({"clip": "Moonwalk"}), json!({"turn": 1e300}), json!({"mask": "dot.png"})] {
        let mut q = q;
        q["reference"] = json!("grey.png");
        same(q);
    }
    for r in ["tiny", "huge"] {
        let a = call(&s, &root, json!({"op": "review", "recipe": format!("art/{r}.star")}));
        assert_eq!(a["ok"], true, "{a}");
        assert!(a["verdict"].is_string(), "{a}");
    }
    let a = call(&s, &root, json!({"op": "review", "recipe": "art/none.star"}));
    assert!(a["ok"] == false && !message(&a).is_empty(), "nothing made is not a pass: {a}");
    let a = call(&s, &root, json!({"op": "review", "recipe": "art/guard.star", "platform": "toaster"}));
    assert!(message(&a).contains("mobile"), "{a}");
    for q in [json!({"fit": ["plate_l"]}), json!({"fit": ["plate_l", "wing"]}), json!({"sweep": ["plate_l", "halo"], "clip": "Fly"}), json!({"see": 4})] {
        let a = call(&s, &root, json!({"op": "query", "recipe": "art/guard.star", "q": q}));
        assert!(a["ok"] == false && message(&a).len() > 15, "{a}");
    }
}

#[test]
fn a_flame_behind_glass_is_seen() {
    let lamp = |glass: &str| format!("l = Asset('SM_Lantern')\nl.box((.12, .12, .02), at=(0, 0, .01), mat='Iron')\nl.box((.1, .1, .16), at=(0, 0, .1), mat='{glass}')\nl.add(solid.ball(.03, at=(0, 0, .1)), 'Flame')\nl.done()\n");
    let root = worktree("lantern", &[("clear.star", &lamp("Glass")), ("shut.star", &lamp("Iron"))]);
    let s = Service::new(Default::default());
    let of = |r: &str| call(&s, &root, json!({"op": "review", "path": r}));
    let a = of("art/clear.star");
    assert!(found(&a, "never_seen").is_none(), "{a}");
    let a = of("art/shut.star");
    assert!(found(&a, "never_seen").is_some(), "{a}");
}
