//! What is asked.
use crate::*;

const PROPS: &str = r##"
stone = tex.tile("T_Slab", tex.like("stone"), metres = 1, size = 128)
moss = tex.tile("T_Moss", tex.like("moss"), metres = .5, size = 128)
effect("Orb", "orb", at=[0, 0, 1], size=.3)
effect("Fire", "flame", like="candle", at="Wick", size=.1)
a = Asset("SM_Block")
a.add(solid.box((.3, .3, .3), at=(0, 0, .15)), "Gold")
a.add(solid.box((.05, .05, .1), at=(0, 0, .35)), "Wick")
a.done()
b = Asset("SM_Pole")
b.add(solid.box((.06, .06, 1.2), at=(0, 0, .3)), "Oak")
b.done()
s = Asset("SM_Floor")
s.add(solid.box((1, 1, .1), at=(0, 0, -.05)), "Slab")
s.done()
p = Asset("SM_Cup")
p.add(solid.box((.1, .1, .12), at=(0, 0, .06)).bevel(.005), "Tin")
p.texture({"Tin": tex.like("steel")}, size = 128)
p.done()
w = Asset("SM_Bare")
w.add(solid.box((1, 1, 1)), "Oak")
render("near", of="SM_Block", size=[60, 40], samples=4, camera={"on": "Wick", "near": .2})
render("both", of=["SM_Block", {"of": "SM_Cup", "at": [.4, 0, 0]}], size=[900, 600], samples=2)
"##;
const ONE: &str = r##"
a = Asset("SM_Lone")
a.add(solid.ball(.2, at=(0, 0, .2)), "Glass")
a.done()
render("it", of="SM_Lone", size=40, samples=3)
"##;
const LEVEL: &str = r##"
a = Asset("SM_Post")
a.add(solid.box((.1, .1, 1), at=(0, 0, .5)), "Oak")
a.done()
put("SM_Post", at=(0, 0, 0))
put("SM_Post", at=(1, 0, 0), rot=(0, 10, 30))
"##;
const NONE: &str = "x = 1\n";
const WRONG: &str = "a = Asset(\"SM_X\")\na.bax((1, 1, 1))\n";
const FX: &str = "effect(\"Orb\", \"orb\", size=.3)\neffect(\"Ring\", \"ring\")\n";
/// Bodies with bones for `view`: painted, and one with no pictures.
const BODY: &str = r#"
t = Asset("SM_Burst")
t.box((.4, .4, .4), (0, 0, .2), "Oak")
t.texture({"Oak": tex.like("wood")}, size=64)
t.done(shatter=shatter(3))
w = Figure("SK_Worm")
w.bone("root", at=(0, 0, 0))
w.bone("a", parent="root", at=(0, 0, .3))
w.bone("b", parent="a", at=(0, 0, .8))
w.cap("a", "b", .12)
w.add(solid.box((.2, .2, .1), bev=.01), "Hat", at="b")
w.texture({"Skin": tex.like("leather"), "Hat": tex.like("iron")}, size=128)
w.done()
w.clip("Nod", .5).key(.25, "b", rot=(30, 0, 0))
b = Figure("SK_Bare")
b.bone("root", at=(0, 0, 0))
b.bone("a", parent="root", at=(0, 0, .3))
b.cap("root", "a", .12)
b.done()
"#;
pub fn files() -> [(&'static str, &'static str); 7] { [("body.star", BODY), ("a.star", PROPS), ("one.star", ONE), ("level.star", LEVEL), ("none.star", NONE), ("wrong.star", WRONG), ("fx.star", FX)] }

fn with(base: &Value, more: Value) -> Value { let mut v = base.clone(); v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone()); v }
pub fn renders(f: Call) {
    let mut t = Two::new("render", &files());
    t.both(|d| {
        // Pictures and files of other makers beside the recipes.
        let px: Vec<[u8; 4]> = (0..64 * 48u32).map(|i| [(i % 64 * 4) as u8, (i / 64 * 5) as u8, 90, if i % 7 == 0 { 100 } else { 255 }]).collect();
        let mut b = Vec::new();
        let mut e = png::Encoder::new(&mut b, 64, 48);
        e.set_color(png::ColorType::Rgba); e.set_depth(png::BitDepth::Eight);
        e.write_header().unwrap().write_image_data(px.as_flattened()).unwrap();
        std::fs::write(d.join("photo.png"), &b).unwrap();
        std::fs::write(d.join("small.png"), &b[..60]).unwrap();
        std::fs::write(d.join("bad.glb"), b"glTF and nothing more of it is here").unwrap();
        std::fs::create_dir_all(d.join("sub")).unwrap(); std::fs::create_dir_all(d.join("isdir.png")).unwrap();
        std::fs::write(d.join("sub/one.star"), ONE).unwrap();
    });
    let s = json!({"path": "a.star", "size": 40, "samples": 3, "seconds": 600, "fresh": true, "gpu": false});
    let mut v: Vec<Value> = [
        json!({"of": "SM_Block"}), json!({"of": "SM_Pole", "draft": true}), json!({"of": "SM_Floor"}), json!({"of": "SM_Floor", "draft": true}), json!({"of": "SM_Cup"}), json!({"of": "SM_Cup", "draft": true, "name": "my cup/of tin."}),
        json!({"of": ["SM_Block", "SM_Cup", {"of": "SM_Block", "at": [1, 0, 0]}], "mats": {"*": {"rough": 0.9}, "Gold": "copper"}}),
        json!({"of": {"of": "SM_Block", "mats": {"Wick": "#ff2200"}}}), json!({"of": {"of": "SM_Block", "mats": {"Wik": "#ff2200"}}}), json!({"of": "SM_Block", "mats": {"Tin": "#ff2200"}}), json!({"of": "SM_Block", "mats": {"zzzzzz": "#ff2200"}}),
        json!({"of": "SM_Block", "mats": {"Gold": {"tile": "T_Slab", "uvscale": 2}}}), json!({"of": "SM_Block", "mats": {"Gold": {"tile": "T_Slob"}}}), json!({"of": "SM_Block", "mats": {"Gold": {"tile": "qqqqqqqqq"}}}),
        json!({"of": "SM_Block", "mats": {"Gold": {"color_map": "photo.png"}}}), json!({"of": "SM_Block", "mats": {"Gold": {"color_map": "none.png"}}}), json!({"of": "SM_Block", "mats": {"Gold": {"color_map": "small.png"}}}), json!({"of": "SM_Block", "mats": {"Gold": {"color_map": "../x.png"}}}),
        json!({"of": {"of": "SM_Pole", "rest": true}}), json!({"of": {"of": "SM_Pole", "rot": [20, 0, 0]}}), json!({"of": {"of": "SM_Pole", "rot": [20, 0, 0], "at": [0, 0, 1]}, "floor": {"z": 0.2}}), json!({"of": {"of": "SM_Block", "rot": [90, 0, 10]}}), json!({"of": {"of": "SM_Pole", "rot": [30, 40, 0], "rest": true, "at": [0.2, 0.1, 0]}}),
        json!({"of": "SM_Block", "floor": "T_Slab"}), json!({"of": "SM_Block", "floor": {"mat": "T_Moss"}}), json!({"of": "SM_Block", "floor": "T_None"}), json!({"of": "SM_Block", "floor": "marble"}), json!({"of": "SM_Block", "floor": "none"}),
        json!({"of": "SM_Block", "sizes": [32, 20, 90], "relief": "godot", "glow": true, "deep": true}), json!({"of": "SM_Block", "sizes": [16], "size": [50, 30], "relief": "unreal"}),
        json!({"of": "SM_Block", "crop": [0.2, 0.1, 0.6, 0.7], "beside": "photo.png"}), json!({"of": "SM_Block", "beside": "photo.png"}), json!({"of": "SM_Block", "beside": "small.png"}), json!({"of": "SM_Block", "beside": "gone.png"}),
        json!({"of": "SM_Block", "sheet": {"turns": 4}, "size": 24}), json!({"of": "SM_Block", "sheet": {"turns": 4}, "size": 24, "out": "out/deep/er.png", "relief": true}), json!({"of": "SM_Block", "video": {"seconds": 0.5, "fps": 12}, "size": 32}), json!({"of": "SM_Block", "video": {"seconds": 0.4, "fps": 7.5}, "size": [34, 21], "out": "x/film.webm", "background": "#334455"}),
        json!({"of": "SM_Block", "out": "/etc/x.png"}), json!({"of": "SM_Block", "out": "../x.png"}), json!({"of": "SM_Block", "out": "a/../../x.png"}), json!({"of": "SM_Block", "out": "nofolder/../x.png"}), json!({"of": "SM_Block", "out": "deep/a.b.png"}), json!({"of": "SM_Block", "out": "photo.png/x.png"}), json!({"of": "SM_Block", "out": "isdir.png"}),
        json!({"of": "SM_Block", "cameras": {"left": {"turn": 90}, "right": "right", "top": "top"}}), json!({"of": "SM_Block", "cameras": {"a": "front", "b": {"on": "Wick", "near": 0.1}}, "out": "views/it.png", "size": [60, 30], "name": "it"}),
        json!({"of": "SM_Blok"}), json!({"of": "nothing"}), json!({"of": "SM_Bare"}), json!({"of": "T_Slab"}), json!({"of": "SM_Block_S01"}), json!({"of": "SM_Block", "camera": {"on": "Wik"}}), json!({"of": "SM_Block", "camera": {"to": "hhhhhh"}}), json!({"of": "SM_Cup", "camera": {"on": "Tim"}}),
        json!({"of": "SM_Block", "sheet": {"clip": "Run", "frames": 3}}), json!({"of": "SM_Block", "video": {"clip": "Run"}}), json!({"of": {"of": "SM_Block", "clip": "Run"}}),
        json!({"of": "Orb"}), json!({"of": ["SM_Block", "Fire"]}), json!({"of": "SM_Block", "effects": ["Orb", {"kind": "beam"}]}), json!({"of": "SM_Block", "effects": ["Orbs"]}), json!({"of": "SM_Block", "effects": ["wwwwwww"]}), json!({"effects": [{"kind": "ring"}]}), json!({"effects": [{"kind": "ring"}], "name": "ring"}),
        json!({"of": "one.star"}), json!({"of": "level.star"}), json!({"of": {"of": "level.star", "figure": "SM_Post"}}), json!({"of": {"of": "level.star", "figure": "SM_Pist"}}), json!({"of": "none.star"}), json!({"of": "a.star"}), json!({"of": "wrong.star"}), json!({"of": "gone.star"}), json!({"of": ["sub/one.star", "SM_Block"], "size": 30}),
        json!({"of": "bad.glb"}), json!({"of": "gone.glb"}), json!({"of": "SM_Block", "size": 4}), json!({"of": "SM_Block", "sise": 4}), json!({"of": 3}), json!({"of": "SM_Block", "light": "nolight"}), json!({"of": "SM_Block", "samples": "many"}),
        json!({"of": "SM_Block", "env": "photo.png"}), json!({"of": "SM_Block", "env": "gone.hdr"}), json!({"of": "SM_Block", "sky": "dawn"}), json!({"of": "SM_Block", "sky": "fair", "draft": true}),
    ].into_iter().map(|m| with(&s, m)).collect();
    let g = json!({"seconds": 600, "gpu": false, "fresh": true});
    v.extend([
        json!({}), json!({"path": 3}), json!({"path": "a.star"}), json!({"path": "a.star", "name": "near"}), json!({"path": "a.star", "name": "nears"}), json!({"path": "a.star", "name": "uuuuuu"}), json!({"path": "a.star", "name": "both", "draft": true}), json!({"path": "a.star", "name": "near", "size": 30, "light": "night"}), json!({"path": "a.star", "name": "other", "of": "SM_Pole", "size": 30}),
        json!({"path": "one.star"}), json!({"recipe": "one.star", "draft": true}), json!({"path": "level.star", "size": 40, "samples": 2}), json!({"path": "none.star"}), json!({"path": "none.star", "name": "x"}), json!({"path": "wrong.star"}), json!({"path": "gone.star"}), json!({"path": "sub"}), json!({"path": "../a.star"}), json!({"path": "photo.png"}), json!({"path": "bad.glb"}), json!({"path": "fx.star"}), json!({"path": "fx.star", "of": "Orb", "size": 30}), json!({"path": "fx.star", "effects": ["Ring"], "size": 30}), json!({"path": "sub/../one.star", "size": 20}), json!({"path": "sub/one.star", "size": 20}),
        json!({"path": "a.star", "of": "SM_Cup", "camera": {"on": "Tin"}, "size": 40}), json!({"path": "a.star", "of": "SM_Cup", "camera": {"on": "Tn"}, "size": 40}), json!({"path": "a.star", "of": ["Orb"], "light": "none", "background": "#0a0a0d", "sheet": {"frames": 4, "cols": 2}, "size": 64, "samples": 6}), json!({"path": "fx.star", "of": ["Ring"], "light": "none", "background": "#0a0a0d", "sheet": {"frames": 4, "cols": 2}, "size": 50, "samples": 6}),
    ].into_iter().map(|m| with(&g, m)));
    for a in &v { t.ask("render", f, a) }
    // Files of its own, as an export leaves them.
    let e = relay_art::engine::Engine::default();
    for (name, texts) in [("SM_Block", PROPS), ("SM_Cup", PROPS), ("SM_Lone", ONE)] { let (_, o, _) = e.build("a.star", texts, &[name.into()]).unwrap(); t.both(|d| std::fs::write(d.join(format!("{name}.v1.GLB")), &o[0].built.glb).unwrap()) }
    for a in [json!({"path": "SM_Block.v1.GLB"}), json!({"path": "SM_Cup.v1.GLB", "draft": true}), json!({"path": "SM_Lone.v1.GLB", "of": ["SM_Lone.v1.GLB", {"of": "SM_Block.v1.GLB", "at": [0.5, 0, 0]}]}), json!({"path": "a.star", "of": ["SM_Cup.v1.GLB", "SM_Block"]}), json!({"path": "SM_Block.v1.GLB", "of": "SM_Block"}), json!({"path": "SM_Block.v1.GLB", "mats": {"Gold": {"tile": "T_Slab"}}}), json!({"path": "SM_Block.v1.GLB", "effects": ["Orb"]})] { t.ask("render", f, &with(&json!({"size": 36, "samples": 3, "seconds": 600, "gpu": false, "fresh": true}), a)) }
    t.done("render");
}
/// Asked again it is not drawn again, by either; and is where a file of it is gone.
pub fn repeated(f: Call) {
    let t = Two::new("again", &files());
    let q = json!({"path": "one.star", "size": 24, "samples": 2, "gpu": false});
    let ask = |more: Value| t.tool.call(f, &t.c, &with(&q, more), 2);
    assert!(ask(json!({})).get("cached").is_none());
    assert_eq!(ask(json!({}))["cached"], true);
    assert!(ask(json!({"seed": 3})).get("cached").is_none());
    assert!(ask(json!({})).get("cached").is_none(), "the last alone is kept, as the Rust has it");
    std::fs::remove_file(t.c.join(".relay-art/renders/it.png")).unwrap();
    assert!(ask(json!({})).get("cached").is_none());
    assert_eq!(ask(json!({}))["cached"], true);
    std::fs::write(t.c.join("one.star"), ONE.replace(".2)", ".21)")).unwrap();
    assert!(ask(json!({})).get("cached").is_none());
    assert!(ask(json!({"fresh": true})).get("cached").is_none());
}
/// `effect`: smoke and fire as sheets; and what is refused.
pub fn smokes(f: Call) {
    let mut t = Two::new("effect", &files());
    let s = json!({"size": 128, "frames": 4});
    for m in [json!({}), json!({"kind": "fire"}), json!({"kind": "dust", "normal": true}), json!({"kind": "torch", "video": true, "fps": 12}), json!({"kind": "explosion", "video": true}), json!({"kind": "steam", "sixway": false, "vectors": false}), json!({"kind": "magic", "out": "fx/a.b.png"}), json!({"kind": "smoke", "frames": 3, "cols": 2, "wind": 0.6, "speed": 2.5}), json!({"kind": "smoke", "out": "x.png.png"}),
        json!({"kind": "smok"}), json!({"kind": "smoke", "out": "../a.png"}), json!({"kind": "smoke", "out": "a.jpg"}), json!({"kind": "smoke", "frames": 200}), json!({"kind": "smoke", "size": 200}), json!({"kind": "smoke", "cols": 3}), json!({"kind": 5}), json!({"kind": "smoke", "sped": 1}), json!({"kind": "smoke", "speed": 0.1}), json!({"kind": "smoke", "color": "nothing"}), json!({"kind": "smoke", "out": "a.star/b.png"})] { t.ask("effect", f, &with(&s, m)) }
    t.done("effect");
}
/// `view`: tiles, effects, and what is refused.
pub fn views(f: Call) {
    let mut t = Two::new("view", &files());
    let s = json!({"recipe": "a.star", "asset": "T_Slab", "size": 200});
    for m in [json!({}), json!({"overlay": "clay"}), json!({"overlay": "maps"}), json!({"overlay": "normal"}), json!({"overlay": "glow"}), json!({"overlay": "uv"}), json!({"overlay": "height"}), json!({"overlay": "wear"}), json!({"overlay": "checker", "views": "sheet"}), json!({"views": "side"}), json!({"turn": 20, "tilt": 60, "zoom": 2}), json!({"at": [0.1, 0, 0], "zoom": 3}), json!({"size": 10, "inline": true}), json!({"asset": "T_Moss", "turn": 400}),
        json!({"asset": "SM_Cup", "overlay": "materials"}), json!({"asset": "SM_Cup", "overlay": "wear", "views": "sheet", "inline": true}), json!({"asset": "SM_Cup", "overlay": "parts", "turn": 100}),
        json!({"asset": "Orb", "size": 128}), json!({"asset": "Fire", "size": 128, "turn": 30, "tilt": 5}), json!({"recipe": "fx.star", "asset": "Ring", "size": 100}),
        json!({"overlay": "wer"}), json!({"overlay": 3}), json!({"overlay": null}), json!({"views": null}), json!({"views": "back"}), json!({"asset": "T_Slob"}), json!({"asset": "qqqqqqqqq"}), json!({"asset": "SM_Bare"}), json!({"asset": 3}), json!({"recipe": 4}), json!({"recipe": "gone.star"}), json!({"recipe": "wrong.star"}), json!({"recipe": "none.star"}), json!({"recipe": "../a.star"}), json!({"at": [1, 2]}), json!({"at": ["x", 0, 0]})] { t.ask("view", f, &with(&s, m)) }
    // What texture() painted, on an asset, on one piece of what was burst and on a figure, each by every overlay there is.
    for (r, n) in [("a.star", "SM_Cup"), ("a.star", "SM_Block"), ("a.star", "SM_Block_S01"), ("a.star", "SM_Pole"), ("body.star", "SK_Worm"), ("body.star", "SK_Bare"), ("body.star", "SM_Burst"), ("body.star", "SM_Burst_S01")] {
        let s = json!({"recipe": r, "asset": n, "size": 160});
        for o in ["materials", "wear", "dirt", "parts", "textured", "clay", "checker", "uv", "maps", "color", "normal", "orm", "ao", "rough", "metal", "height", "edge", "glow"] { t.ask("view", f, &with(&s, json!({"overlay": o}))) }
        for m in [json!({}), json!({"views": "front"}), json!({"turn": 30, "tilt": -5, "zoom": 2}), json!({"at": [0, 0, 0.1], "zoom": 4, "inline": true})] { t.ask("view", f, &with(&s, m)) }
    }
    t.done("view");
}
/// The repository's own recipes: every `render(..)` of each, small, and a few of its assets on their own. What the C cannot make yet says so.
/// RECIPE=wood.star: only that one, as all of them in one process take more than 8 GB.
pub fn recipes(f: Call) {
    let all: Vec<(String, String)> = std::fs::read_dir("recipes").unwrap().filter_map(|x| { let p = x.unwrap().path(); let n = p.file_name()?.to_str()?.to_string(); (n.ends_with(".star") && std::env::var("RECIPE").map_or(true, |r| r == n)).then(|| (n, std::fs::read_to_string(&p).unwrap())) }).collect();
    let mut t = Two::new("recipes", &all.iter().map(|x| (x.0.as_str(), x.1.as_str())).collect::<Vec<_>>());
    let (e, mut not) = (relay_art::engine::Engine::default(), Vec::new());
    for (name, text) in &all {
        let probe = t.tool.call(f, &t.c, &json!({"path": name, "name": "no such render", "of": "no such thing"}), 3);
        let why = probe["error"]["message"].as_str().unwrap_or("").to_string();
        if why.contains("not in C yet") { not.push(format!("{name}: {why}")); continue }
        let Ok(r) = e.recipe(name, text) else { continue };
        for x in &r.renders { t.ask("render", f, &json!({"path": name, "name": x.name, "size": [48, 27], "samples": 2, "seconds": 600, "gpu": false, "draft": true})) }
        for a in r.assets.iter().filter(|a| a.done.is_some()).step_by(3).take(4) { t.ask("render", f, &json!({"path": name, "of": a.name, "size": 40, "samples": 2, "seconds": 600, "gpu": false, "draft": true})) }
        // One of figures alone: the first two of them.
        if r.renders.is_empty() && !r.assets.iter().any(|a| a.done.is_some()) { for x in r.figures.iter().take(2) { t.ask("render", f, &json!({"path": name, "of": x.name, "size": 40, "samples": 2, "seconds": 600, "gpu": false, "draft": true})) } }
    }
    println!("not yet: {not:#?}");
    t.done("recipes");
}
/// What a recipe's own `render(..)` says is read as it runs, a place on the map as one in the air.
pub fn worded(f: Call) {
    let says = ["light=\"night\"", "light=\"nigth\"", "size=0", "camera={\"from\": [3, 2], \"up\": 1.7, \"to\": [0, 0]}", "camera={\"from\": [3], \"up\": 1.7}", "camera=[{\"name\": \"a\", \"from\": [3, 2], \"up\": 2}, {\"name\": \"b\", \"turn\": 20}]", "camera=[{\"name\": \"a b\"}]",
        "camera={\"up\": 2}", "camera=\"left\"", "zzz=1", "mats={\"Oak\": {\"rough\": 7}}", "mats={\"Oak\": 3}", "samples=\"many\"", "camera={\"focus\": [1, 2], \"fstop\": 2}", "camera={\"focus\": [1, 2, 3, 4]}", "sheet={\"frames\": 0}", "times=[0, .5]", "background=\"#12\"", "exposure=None"];
    let texts: Vec<(String, String)> = says.iter().enumerate().map(|(i, s)| (format!("w{i}.star"), format!("a = Asset(\"SM_A\")\na.box((1, 1, 1), mat=\"Oak\")\na.done()\nrender(\"x\", of=\"SM_A\", {s})\nrender(\"{}\", of=a)\n", if i % 4 == 0 { "x" } else { "y" }))).collect();
    let mut t = Two::new("worded", &texts.iter().map(|x| (x.0.as_str(), x.1.as_str())).collect::<Vec<_>>());
    for (n, _) in &texts { t.ask("render", f, &json!({"path": n, "name": "y", "size": 24, "samples": 1})) }
    t.done("worded");
}
