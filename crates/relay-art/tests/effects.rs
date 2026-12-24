//! Effects with a shape: the same second is the same picture on any number of threads, a loop meets itself, they light
//! what is near and are seen in what mirrors, they go with what they are on, and odd asks are answered with the fix.

use relay_art::fx::ask::KINDS;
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
        k => panic!("say how {k} is shown"),
    };
    e.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
    let mut v = json!({"light": "none", "background": "#000000", "effects": [e]});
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
    for of in ["Orb", "Tie", "Fall"] {
        let a = r.ask(json!({"of": of}));
        assert_eq!(a["ok"], true, "{a}");
    }
    for (name, _) in KINDS.iter().map(|k| (k.0, 0)).chain(relay_art::fx::ask::COLORS.iter().map(|c| (c.0, 0))).chain(relay_art::fx::ask::MOODS.iter().map(|m| (m.0, 0))) {
        assert!(text.contains(name), "the topic says nothing of {name}");
    }
}
