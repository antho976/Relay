//! Effects with a shape: the same second is the same picture on any number of threads, a loop meets itself, they light
//! what is near and are seen in what mirrors, they go with what they are on, and odd asks are answered with the fix.

use relay_art::fx::ask::KINDS;
use relay_art::render::gpu;
use relay_art::service::Service;
use serde_json::{json, Value};
use std::path::Path;

mod room;

struct Set(room::Room, Service);

/// A thing with a bone that a clip swings about, with a blade on it, and a floor.
const RECIPE: &str = r##"
f = Figure("SK_Arm")
f.bone("root")
f.bone("arm", "root", at=(0, 0, .2))
f.add(solid.box((.1, .1, .4), at=(0, 0, .2)), "Dark", bone="root")
f.add(solid.box((.02, .01, .5), at=(0, 0, .25)), "Steel", at="arm")
f.done()
c = f.clip("Swing", 1)
c.keys("arm", [(0, (0, -80, 0), "linear"), (1, (0, 80, 0), "linear")])
effect("Orb", "orb", at=[0, 0, 1], size=.3)
"##;

impl Set {
    fn new(name: &str) -> Set {
        let r = room::Room::new(&format!("fx-{name}"));
        std::fs::write(r.join("a.star"), RECIPE).unwrap();
        Set(r, Service::new(Default::default()))
    }

    fn ask(&self, more: Value) -> Value {
        let mut v = json!({"op": "render", "root": &*self.0 as &Path, "path": "a.star", "size": 72, "samples": 8, "seconds": 60, "fresh": true});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        self.1.handle(&v)
    }

    fn png(&self, name: &str, more: Value) -> Vec<u8> {
        let mut v = json!({"out": name});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        let a = self.ask(v);
        assert_eq!(a["ok"], true, "{a}");
        std::fs::read(self.0.join(name)).unwrap()
    }

    /// Its pixels: colour and how much is there, 0 to 1.
    fn pixels(&self, name: &str, more: Value) -> Vec<[f32; 4]> {
        self.png(name, more);
        let mut r = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(self.0.join(name)).unwrap())).read_info().unwrap();
        let mut b = vec![0; r.output_buffer_size().unwrap()];
        r.next_frame(&mut b).unwrap();
        let n = r.info().color_type.samples();
        b.chunks(n).map(|p| [p[0] as f32 / 255., p[1] as f32 / 255., p[2] as f32 / 255., if n > 3 { p[3] as f32 / 255. } else { 1. }]).collect()
    }
}

/// An ask that shows this kind and nothing it does not need.
fn one(kind: &str) -> Value {
    let mut e = json!({"kind": kind});
    let more = match kind {
        "orb" | "ring" | "shield" => json!({"at": [0, 0, 0.5], "size": 0.5}),
        "beam" | "lightning" => json!({"at": [-0.4, 0, 0.8], "to": [0.4, 0, 0.1]}),
        "stream" => json!({"path": [[-0.4, 0, 0.9], [0, 0, 0.5], [0.3, 0, 0]]}),
        "trail" => json!({"on": "Steel"}),
        "aura" => json!({"on": "SK_Arm"}),
        "flame" => json!({"at": [0, 0, 0], "size": 0.8}),
        "splash" => json!({"at": [0, 0, 0], "size": 1, "loop": 2}),
        "explosion" => json!({"at": [0, 0, 0], "size": 1, "loop": 4, "sparks": 0.3, "many": 0.3}),
        "water" => json!({"path": [[-0.4, 0, 0.9], [0, 0, 0.5], [0.3, 0, 0]]}),
        "leaves" | "petals" | "feathers" | "ash" | "snow" | "rain" | "dust" => json!({"loop": 4, "many": 3}),
        k => panic!("say how {k} is shown"),
    };
    e.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
    let mut v = json!({"light": "none", "background": "#000000", "effects": [e]});
    if ["leaves", "petals", "feathers", "ash", "snow", "rain", "dust", "splash", "water", "explosion"].contains(&kind) {
        // They are lit and give no light, and so is the smoke that is left of what burst.
        v["light"] = json!("studio");
    }
    if matches!(kind, "trail" | "aura") {
        v["of"] = json!({"of": "SK_Arm", "clip": "Swing", "time": 0.5});
    }
    v
}

fn with(mut v: Value, option: &str, to: Value) -> Value {
    v["effects"][0][option] = to;
    v
}

fn bright(p: &[[f32; 4]]) -> f32 {
    p.iter().map(|p| p[0].max(p[1]).max(p[2])).sum::<f32>() / p.len() as f32
}

#[test]
fn the_same_second_is_the_same_picture_and_a_loop_meets_itself() {
    let r = Set::new("same");
    let few = rayon::ThreadPoolBuilder::new().num_threads(3).build().unwrap();
    for (kind, _) in KINDS {
        let at = |t: f32| with(one(kind), "time", json!(t));
        let a = r.png("a.png", at(0.7));
        assert!(bright(&r.pixels("a.png", at(0.7))) > 0.01, "{kind} is not there");
        assert!(a == few.install(|| r.png("b.png", at(0.7))), "{kind} on 3 threads");
        assert!(a == r.png("b.png", at(4.7)), "{kind} is not as it was after its loop");
        assert!(a != r.png("b.png", at(1.9)) || *kind == "trail", "{kind} does not move");
        assert!(a != r.png("b.png", with(at(0.7), "seed", json!(9))), "{kind} is the same with another seed");
    }
}

/// The graphics card draws every kind, as the processor does (`gpu.rs` holds them to each other); without a card the answer says why.
#[test]
fn who_drew_them_is_said_and_why() {
    let r = Set::new("card");
    let hoped = gpu::name().map_or_else(|none| format!("processor: {none}"), |_| gpu::CARD.to_string());
    for kind in ["orb", "beam", "flame", "shield", "snow", "leaves", "water"] {
        let mut v = one(kind);
        v["out"] = json!("a.png");
        assert_eq!(r.ask(v)["drawn_by"], hoped, "{kind}");
    }
}

/// One in the dark is what is seen of the floor under it, more with more light and not at all with none.
#[test]
fn it_lights_what_is_near() {
    let r = Set::new("light");
    let under = |light: f32| {
        let p = r.pixels("l.png", json!({"of": "SK_Arm", "light": "none", "background": "#000000", "floor": {"mat": "#808080"}, "tone": "plain", "samples": 32, "bloom": 0,
            "effects": [{"kind": "orb", "at": [0.6, 0, 0.4], "size": 0.2, "color": "blood", "light": light, "sparks": 0, "wisps": 0}], "camera": {"from": [0.6, -2, 0.7], "to": [0.6, 0, 0], "lens": 92}}));
        // The lowest quarter: the floor before it.
        let low = &p[p.len() * 3 / 4..];
        [0, 1].map(|k| low.iter().map(|p| p[k]).sum::<f32>() / low.len() as f32)
    };
    let (none, some, more) = (under(0.), under(1.), under(3.));
    assert!(none[0] < 0.005, "{none:?}");
    assert!(some[0] > 0.08 && some[1] < some[0] * 0.5, "red light on grey is red: {some:?}");
    assert!(more[0] > some[0] * 1.3, "{more:?}, {some:?}");
}

#[test]
fn it_is_seen_in_a_mirror() {
    let r = Set::new("mirror");
    std::fs::write(r.0.join("a.star"), "a = Asset('SM_Glass')\na.add(solid.box((2, .02, 2), at=(0, 0, 1)), 'Chrome')\na.done()\n").unwrap();
    // The orb is behind the camera: all there is of it is in the mirror.
    let p = r.pixels("m.png", json!({"of": "SM_Glass", "light": "none", "background": "#000000", "tone": "plain", "mats": {"Chrome": {"color": "#ffffff", "metal": 1, "rough": 0}},
        "effects": [{"kind": "orb", "at": [0, -3, 1], "size": 0.5, "light": 0}], "camera": {"from": [0, -2, 1], "to": [0, 0, 1], "lens": 67}}));
    let mid = p[36 * 72 + 36];
    let side = p[36 * 72 + 2];
    assert!(mid[0] > 0.4 && side[0] < 0.1, "{mid:?} in its middle, {side:?} at its side");
}

/// A flame has no edge: across it light comes and goes little by little; it is blue at its foot, brightest in its body
/// and dimmer to its tip.
#[test]
fn a_flame_fades_at_its_edge() {
    let r = Set::new("flame");
    let shot = |more: Value| {
        let mut e = json!({"kind": "flame", "at": [0, 0, 0], "size": 0.8, "light": 0});
        e.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        r.pixels("f.png", json!({"of": {"of": "SK_Arm", "seen": false}, "effects": [e], "light": "none", "background": "#000000", "bloom": 0, "tone": "plain", "camera": {"from": [0, -4, 0.4], "to": [0, 0, 0.4], "lens": 102}}))
    };
    let at = |p: &[[f32; 4]], x: usize, y: usize| p[y * 72 + x];
    let p = shot(json!({"glow": 0.08}));
    let line: Vec<f32> = (0..72).map(|x| at(&p, x, 38)[0]).collect();
    let most = line.iter().fold(0f32, |a, b| a.max(*b));
    assert!(most > 0.2 && most < 0.95 && line[0] < 0.01 && line[71] < 0.01, "{line:?}");
    assert!(line.windows(2).all(|w| (w[1] - w[0]).abs() < most * 0.45), "it has an edge: {line:?}");
    let up: Vec<[f32; 4]> = (0..72).map(|y| (28..44).map(|x| at(&p, x, y)).max_by(|a, b| a[0].total_cmp(&b[0])).unwrap()).collect();
    let foot = (0..72).rev().find(|y| up[*y][2] > 0.05).unwrap();
    assert!(up[foot][2] > up[foot][0], "its foot is blue: {:?}", up[foot]);
    let body = up.iter().map(|p| p[0]).fold(0f32, f32::max);
    let tip = (0..72).find(|y| up[*y][0] > 0.05).unwrap();
    assert!(up[tip + 3][0] < body * 0.6 && up[tip + 3][2] < up[tip + 3][0] * 0.5, "its tip is dim and red: {:?} of {body}", up[tip + 3]);
    // Wind leans it, and smoke hides what is behind.
    let side = |p: &[[f32; 4]]| { let all: f32 = p.iter().map(|p| p[0]).sum(); p.iter().enumerate().map(|(i, p)| (i % 72) as f32 * p[0]).sum::<f32>() / all };
    for like in ["candle", "torch"] {
        let (still, blown) = (side(&shot(json!({"like": like, "sparks": 0}))), side(&shot(json!({"like": like, "sparks": 0, "wind": [3, 0, 0]}))));
        assert!(blown > still + 2., "{like}: {still} and {blown}");
    }
}

/// What burns at its tip left the wick a moment ago, where that was then.
#[test]
fn a_flame_that_is_carried_trails() {
    let r = Set::new("carried");
    let mid = |speed: f32| {
        let p = r.pixels("c.png", json!({"of": {"of": "SK_Arm", "speed": [speed, 0, 0], "seen": false}, "light": "none", "background": "#000000", "bloom": 0, "tone": "plain", "camera": {"from": [0, -4, 0.4], "to": [0, 0, 0.4], "lens": 102},
            "effects": [{"kind": "flame", "at": "root", "size": 0.6, "light": 0}]}));
        let row: Vec<f32> = (0..72).map(|x| (30..34).map(|y| p[y * 72 + x][0]).sum()).collect();
        row.iter().enumerate().map(|(x, k)| x as f32 * k).sum::<f32>() / row.iter().sum::<f32>()
    };
    let (still, goes) = (mid(0.), mid(2.));
    assert!(goes < still - 3., "{still} and {goes}");
}

/// Its place is told by what a part is made of, painted or not; and untold it is on the wick.
#[test]
fn a_flame_stands_on_a_painted_wick() {
    let r = Set::new("wick");
    std::fs::write(r.0.join("a.star"), "a = Asset('SM_Lamp')\na.add(solid.box((.4, .4, .1), at=(0, 0, .05)), 'Brass')\na.add(solid.box((.02, .02, .1), at=(-.3, 0, .15)), 'Wick')\na.add(solid.box((.02, .02, .8), at=(.3, 0, .4)), 'Pole')\na.texture({'Brass': tex.like('brass'), 'Wick': tex.like('cloth'), 'Pole': tex.like('steel')}, size=64)\na.done()\n").unwrap();
    for at in [json!("Wick"), json!(null)] {
        let mut e = json!({"kind": "flame", "size": 0.3, "light": 0});
        if !at.is_null() { e["at"] = at }
        let p = r.pixels("w.png", json!({"of": "SM_Lamp", "light": "none", "background": "#000000", "bloom": 0, "tone": "plain", "camera": {"from": [0, -4, 0.4], "to": [0, 0, 0.4], "lens": 102}, "effects": [e]}));
        let (x, y) = p.iter().enumerate().max_by(|a, b| a.1[0].total_cmp(&b.1[0])).map(|(i, _)| (i % 72, i / 72)).unwrap();
        assert!((17..29).contains(&x) && (28..46).contains(&y), "{x}, {y}: {e}");
    }
}

/// What the game gets of them: pictures and numbers, by the manifest, the same each time.
#[test]
fn an_export_brings_effects_to_the_game() {
    let r = Set::new("export");
    std::fs::write(r.0.join("a.star"), "effect('Orb', 'orb', color='#3080ff', size=.4)\neffect('Lit', 'flame', like='torch', at='Rag')\n").unwrap();
    let go = |out: &str| {
        let a = r.1.handle(&json!({"op": "export", "root": &*r.0 as &Path, "recipe": "a.star", "dir": out}));
        assert_eq!((&a["ok"], &a["effects"]), (&json!(true), &json!(["Orb", "Lit"])), "{a}");
        let read = |f: &str| std::fs::read(r.0.join(out).join(f)).unwrap();
        (serde_json::from_slice::<Value>(&read("manifest.json")).unwrap(), ["T_FX_Skin.png", "T_FX_Flow.png", "T_FX_Lit_Film.png"].map(read))
    };
    let ((m, files), (_, again)) = (go("one"), go("two"));
    assert!(files == again);
    let [orb, lit] = [0, 1].map(|i| &m["effects"][i]);
    assert_eq!((&orb["kind"], &orb["size_m"], &orb["pictures"]["Skin"]), (&json!("orb"), &json!(0.4), &json!("T_FX_Skin.png")));
    assert!(orb["color"][2].as_f64() > orb["color"][0].as_f64(), "{orb}");
    assert_eq!((&lit["like"], &lit["on"], &lit["pictures"]["Film"]), (&json!("torch"), &json!(["Rag"]), &json!("T_FX_Lit_Film.png")));
}

/// A trail is behind a blade that is named by what it is made of, and only where it moves.
#[test]
fn a_trail_goes_with_the_blade() {
    let r = Set::new("trail");
    let shot = |clip: bool, seconds: f32| {
        let of = if clip { json!({"of": "SK_Arm", "clip": "Swing", "time": 0.5}) } else { json!("SK_Arm") };
        r.pixels("t.png", json!({"of": of, "light": "none", "background": "#000000", "bloom": 0, "camera": {"from": [0, -4, 0.4], "to": [0, 0, 0.4], "lens": 102}, "effects": [{"kind": "trail", "on": "Steel", "sparks": 0, "light": 0, "seconds": seconds}]}))
    };
    let half = |p: &[[f32; 4]], right: bool| p.iter().enumerate().filter(|(i, _)| (i % 72 > 38) == right && (i % 72 < 34 || right)).map(|(_, p)| p[0]).sum::<f32>();
    let (still, moves, long) = (shot(false, 0.25), shot(true, 0.25), shot(true, 0.5));
    assert!(bright(&still) < 0.002, "nothing moves: {}", bright(&still));
    // It goes over from the one side to the other, seen from before.
    let (a, b) = (half(&moves, false), half(&moves, true));
    assert!(a.max(b) > 20. * a.min(b).max(0.05), "{a} and {b}: behind it and not before");
    assert!(half(&long, a < b) > a.max(b) * 1.2, "longer when it is to last longer");
}

/// A blade that is painted is found as well: its file has but one material for all of the figure.
#[test]
fn a_painted_blade_has_its_name() {
    let r = Set::new("painted");
    std::fs::write(r.0.join("a.star"), RECIPE.replace("f.done()\n", "f.texture({'Dark': tex.like('iron'), 'Steel': tex.like('steel')}, size=256)\nf.done()\n")).unwrap();
    let p = r.pixels("t.png", json!({"of": {"of": "SK_Arm", "clip": "Swing", "time": 0.5}, "light": "none", "background": "#000000", "camera": {"from": [0, -4, 0.4], "to": [0, 0, 0.4], "lens": 102}, "effects": [{"kind": "trail", "on": "Steel"}]}));
    assert!(bright(&p) > 0.004, "{}", bright(&p));
}

/// An explosion lights what is near, burns before it smokes, and is over.
#[test]
fn an_explosion_burns_smokes_and_is_over() {
    let r = Set::new("blast");
    let at = |time: f32| {
        // A still begins at its best moment.
        let v = json!({"of": "SK_Arm", "light": "none", "background": "#000000", "floor": {"mat": "#808080"}, "tone": "plain", "bloom": 0, "effects": [{"kind": "explosion", "at": [0, 1.5, 0], "size": 1.5, "loop": 6, "time": time}], "camera": {"from": [0, -5, 1], "to": [0, 1, 0.6], "lens": 50}});
        let p = r.pixels("b.png", v);
        [0, 2].map(|k| p.iter().map(|p| p[k]).sum::<f32>() / p.len() as f32)
    };
    let (best, late, over) = (at(0.), at(1.2), at(4.));
    assert!(best[0] > 0.05 && best[0] > best[1] * 1.6, "it burns: {best:?}");
    assert!(best[0] > late[0] * 2. && over[0] < 0.004, "{best:?}, {late:?}, {over:?}");
    // It lights what is near as brightly as is said: its own look is its `glow`.
    let floor = |light: f32| {
        let p = r.pixels("l.png", json!({"of": "SK_Arm", "light": "none", "background": "#000000", "floor": {"mat": "#808080"}, "tone": "plain", "bloom": 0, "effects": [{"kind": "explosion", "at": [0, 1.5, 0], "size": 1.5, "light": light, "dust": 0, "sparks": 0, "many": 0}], "camera": {"from": [0, -5, 1], "to": [0, 1, 0.6], "lens": 50}}));
        p[72 * 62..].iter().map(|p| p[0]).sum::<f32>()
    };
    let (none, usual, more) = (floor(0.), floor(1.), floor(3.));
    assert!(usual > none * 1.2 && more > usual * 1.3, "{none}, {usual}, {more}");
}

/// A campfire that is put on a thing by its name burns down among its logs, and its coals lie on the ground: they hung in the
/// air at the logs' tips, for the thing's own bone has its name.
#[test]
fn a_campfire_burns_among_its_logs() {
    let r = Set::new("logs");
    std::fs::write(r.0.join("a.star"), "a = Asset('SM_Logs')\na.add(solid.box((.05, .05, .5), at=(.45, 0, .25)), 'Log')\na.done()\n").unwrap();
    // How high the middle of all that burns is, in pixels from above.
    let foot = |at: Value| {
        let mut e = json!({"kind": "flame", "like": "campfire", "size": 0.9, "sparks": 0, "light": 0, "smoke": 0});
        if !at.is_null() { e["at"] = at }
        let p = r.pixels("c.png", json!({"of": "SM_Logs", "light": "none", "background": "#000000", "tone": "plain", "bloom": 0, "effects": [e], "camera": {"from": [0.45, -4, 0.6], "to": [0.45, 0, 0.6], "lens": 60}}));
        p.iter().enumerate().filter(|(_, p)| p[0] > 0.3).map(|(i, _)| i / 72).max().unwrap()
    };
    let (told, untold) = (foot(json!("SM_Logs")), foot(Value::Null));
    assert!(told.abs_diff(untold) <= 1, "{told} and {untold} of 72 lines down");
}

/// Nothing is seen through the heart of a fire, and its tips are deep red.
#[test]
fn a_fire_hides_what_is_behind_its_heart() {
    let r = Set::new("heart");
    let shot = |back: &str| r.pixels("h.png", json!({"of": {"of": "SK_Arm", "seen": false}, "effects": [{"kind": "flame", "like": "campfire", "at": [0, 0, 0], "size": 1, "sparks": 0, "light": 0, "smoke": 0}], "light": "none", "background": back, "bloom": 0, "tone": "plain", "camera": {"from": [0, -4, 0.5], "to": [0, 0, 0.5], "lens": 80}}));
    let (dark, pale) = (shot("#000000"), shot("#4060ff"));
    // By how much of the ground's blue gets through, over its heart and over all it stands before.
    let through = |x: usize, y: usize| pale[y * 72 + x][2] - dark[y * 72 + x][2];
    let heart: f32 = (44..52).flat_map(|y| (33..39).map(move |x| (x, y))).map(|(x, y)| through(x, y)).sum::<f32>() / 48.;
    assert!(heart < 0.08, "so much is seen through it: {heart}");
    let tip = (0..72 * 72).find(|i| dark[*i][0] > 0.12).unwrap();
    assert!(dark[tip][1] < dark[tip][0] * 0.55 && dark[tip][2] < dark[tip][0] * 0.3, "its tip is red: {:?}", dark[tip]);
}

/// A drum that blows up is no wall round its own fire, and a wall beside it still is one.
#[test]
fn what_it_goes_off_in_does_not_keep_it() {
    let r = Set::new("drum");
    std::fs::write(r.0.join("a.star"), "a = Asset('SM_Drum')\na.add(solid.cyl(.3, .9, at=(0, 0, .45)), 'Dark')\na.done()\n").unwrap();
    // What is seen over the drum, where only its fire can be.
    let p = r.pixels("d.png", json!({"of": "SM_Drum", "light": "none", "background": "#000000", "tone": "plain", "bloom": 0, "effects": [{"kind": "explosion", "at": [0, 0, 0.3], "size": 3, "sparks": 0, "many": 0, "dust": 0}],
        "camera": {"from": [0, -9, 1.6], "to": [0, 0, 1.6], "lens": 40}}));
    let over = &p[72 * 20..72 * 34];
    let burns = over.iter().filter(|p| p[0] > 0.3).count();
    assert!(burns > 150, "{burns} places of {} burn", over.len());
}

/// A picture of an effect beside a thing is not told that the thing is not in it.
#[test]
fn a_picture_may_be_of_the_effect() {
    let r = Set::new("of");
    let of = |fx: Value| r.ask(json!({"of": "SK_Arm", "effects": fx, "out": "o.png", "camera": {"from": [3, -2, 0.7], "to": [3, 0, 0.5], "lens": 60}}))["findings"].to_string();
    assert!(of(json!([])).contains("not in the picture"));
    assert!(!of(json!([{"kind": "orb", "at": [3, 0, 0.5]}])).contains("not in the picture"));
}

/// What goes by while the lens is open is drawn out along its way, and no brighter or dimmer as a whole.
#[test]
fn the_shutter_draws_it_out() {
    let r = Set::new("shutter");
    let shot = |shutter: f32| {
        let mut v = json!({"of": {"of": "SK_Arm", "speed": [4, 0, 0], "seen": false}, "light": "none", "background": "#000000", "bloom": 0, "tone": "plain", "camera": {"from": [0, -4, 0.4], "to": [0, 0, 0.4], "lens": 102},
            "effects": [{"kind": "orb", "at": "root", "off": [0, 0, 0.4], "size": 0.2, "sparks": 0, "wisps": 0, "rings": 0, "light": 0, "glow": 0.3}]});
        if shutter > 0. { v["shutter"] = json!(shutter) }
        r.pixels("s.png", v)
    };
    let (sharp, blurred) = (shot(0.), shot(1.));
    let wide = |p: &[[f32; 4]]| (0..72).filter(|x| (0..72).any(|y| p[y * 72 + x][0] > 0.12)).count();
    let sum = |p: &[[f32; 4]]| p.iter().map(|p| p[0].powf(2.2)).sum::<f32>();
    assert!(wide(&blurred) > wide(&sharp) + 3, "{} and {} wide", wide(&sharp), wide(&blurred));
    assert!((sum(&blurred) / sum(&sharp) - 1.).abs() < 0.2, "{} and {} in all", sum(&sharp), sum(&blurred));
}

#[test]
fn an_effect_alone_is_looked_at_by_its_name() {
    let r = Set::new("alone");
    let a = r.ask(json!({"of": "Orb", "out": "o.png"}));
    assert_eq!((&a["ok"], a["findings"].as_array().map(Vec::len)), (&json!(true), Some(0)), "{a}");
    assert!(a["subject"]["covers"].as_f64().unwrap() > 10., "{a}");
    let a = r.ask(json!({"effects": {"kind": "orb", "glow": 20, "at": [0, 0, 1], "size": 0.3}, "of": "Orb", "out": "o.png"}));
    assert!(a["findings"][0].as_str().is_some_and(|f| f.contains("too bright to read") && f.contains("glow")), "{a}");
}

#[test]
fn odd_asks_are_answered_with_what_to_say() {
    let r = Set::new("odd");
    let bad = |v: Value| { let a = r.ask(json!({"effects": v, "of": "SK_Arm"})); assert_eq!(a["ok"], false, "{a}"); a["error"]["message"].as_str().unwrap().to_string() };
    for (ask, says) in [
        (json!({"kind": "orbb"}), "did you mean \"orb\""),
        (json!({"at": [0, 0, 1]}), "needs its `kind`: orb, beam"),
        (json!({"kind": "orb", "colour": "fire"}), "color"),
        (json!({"kind": "orb", "color": "frist"}), "did you mean \"frost\""),
        (json!({"kind": "orb", "mood": "angry"}), "calm, alive, wild"),
        (json!({"kind": "orb", "size": 0}), "size"),
        (json!({"kind": "orb", "sparks": 1e9}), "sparks"),
        (json!({"kind": "orb", "twist": 2}), "twist"),
        (json!({"kind": "beam", "at": [0, 0, 1]}), "say `to` too"),
        (json!({"kind": "beam", "path": [[0, 0, 1]]}), "2 to 64 places"),
        (json!({"kind": "beam", "at": [0, 0, 1], "to": "hand"}), "nothing in the picture is named \"hand\""),
        (json!({"kind": "trail"}), "on=\"Steel\""),
        (json!({"kind": "flame", "like": "tarch"}), "did you mean \"torch\""),
        (json!({"kind": "flame", "wind": [200, 0, 0]}), "metres a second"),
        (json!({"kind": "orb", "like": "torch"}), "like"),
        (json!({"kind": "trail", "on": "Steal"}), "\"Steal\""),
        (json!("Obr"), "did you mean \"Orb\""),
        (json!(vec![json!({"kind": "orb"}); 40]), "24 effects at most"),
    ] {
        let said = bad(ask.clone());
        assert!(said.contains(says), "{ask}: {said}");
    }
    // In a recipe, by its line.
    std::fs::write(r.0.join("a.star"), "a = 1\neffect('Orb', 'orb', wisp=2)\n").unwrap();
    let a = r.ask(json!({"of": "Orb"}));
    assert_eq!((&a["error"]["at"]["line"], a["error"]["message"].as_str().unwrap().contains("wisps")), (&json!(2), true), "{a}");
}

/// What an agent copies out of `art_spec` works as it stands.
#[test]
fn what_the_spec_shows_works() {
    let r = Set::new("spec");
    let text = relay_art::spec::topic("effects").unwrap();
    std::fs::write(r.0.join("a.star"), text.split("```").nth(1).unwrap()).unwrap();
    for of in ["Orb", "Tie", "Fall", "Lit"] {
        let a = r.ask(json!({"of": of}));
        assert_eq!(a["ok"], true, "{a}");
    }
    for (name, _) in KINDS.iter().map(|k| (k.0, 0)).chain(relay_art::fx::ask::COLORS.iter().map(|c| (c.0, 0))).chain(relay_art::fx::ask::MOODS.iter().map(|m| (m.0, 0))).chain(relay_art::fx::flame::LIKES.iter().map(|l| (l.name, 0))) {
        assert!(text.contains(name), "the topic says nothing of {name}");
    }
}

/// An effect is looked at by its name in the calls that look at things and at clips; what a clip's end cuts off is said.
#[test]
fn a_quick_look_and_what_does_not_meet() {
    let s = Set::new("look");
    let call = |more: Value| {
        let mut v = json!({"root": &*s.0 as &Path});
        v[if ["film", "render"].iter().any(|op| more["op"] == *op) { "path" } else { "recipe" }] = json!("a.star");
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        s.1.handle(&v)
    };
    let a = call(json!({"op": "view", "asset": "Orb", "size": 128}));
    assert!(a["ok"] == true && a["cells"]["frames"] == 4 && a["cells"]["loop"] == true && a["loop_s"] == 4. && a["in_a_game"]["particles"].as_f64().unwrap() > 50., "{a}");
    let a = call(json!({"op": "film", "figure": "Orb", "size": 64, "frames": 6}));
    assert!(a["ok"] == true && a["cells"]["frames"] == 6 && a["cells"]["fps"] == 1.5, "{a}");
    // Its clip is a second long, so it meets no four of the orb's.
    std::fs::write(s.0.join("b.star"), RECIPE.replace("f.clip(\"Swing\", 1)", "f.clip(\"Swing\", 1, loop=True)").replace("(1, (0, 80, 0), \"linear\")", "(1, (0, -80, 0), \"linear\")") + "effect(\"Much\", \"orb\", at=[0, 0, 1], wisps=4)\n").unwrap();
    let sheet = |fx: Value| { let a = call(json!({"op": "render", "path": "b.star", "of": "SK_Arm", "size": 32, "samples": 1, "sheet": {"frames": 2, "clip": "Swing"}, "effects": [fx], "fresh": true})); assert_eq!(a["ok"], true, "{a}"); a["notes"].to_string() };
    assert!(sheet(json!({"kind": "orb", "at": [0, 0, 1]})).contains("loop=1"), "{}", sheet(json!({"kind": "orb", "at": [0, 0, 1]})));
    assert!(!sheet(json!({"kind": "orb", "at": [0, 0, 1], "loop": 0.5})).contains("comes round"));
    let a = call(json!({"op": "check", "recipe": "b.star"}));
    assert!(a["effects"].to_string().contains("fx_overdraw") && a["effects"].to_string().contains("Much") && !a["effects"].to_string().contains("\"Orb\""), "{a}");
}
