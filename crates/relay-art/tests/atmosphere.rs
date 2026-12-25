//! Air and effects: a cloud neither makes light nor loses it, air that is not there changes nothing,
//! the same ask is the same bytes on any number of threads, and odd asks are answered and not a crash.

use relay_art::effect::Ask;
use relay_art::service::Service;
use serde_json::{json, Value};
use std::path::PathBuf;

struct Room(PathBuf, Service);

impl Room {
    fn new(name: &str) -> Room {
        let root = std::env::temp_dir().join(format!("relay-art-air-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&root).unwrap();
        std::fs::write(root.join("a.star"), "a = Asset(\"SM_Ball\")\na.lathe([(0, 0), (.3, .1), (.4, .4), (.3, .7), (0, .8)], \"White\", seg=24)\na.done()\n").unwrap();
        Room(root, Service::new(Default::default()))
    }

    fn ask(&self, op: &str, more: Value) -> Value {
        let mut v = json!({"op": op, "root": self.0});
        if op == "render" {
            v["path"] = json!("a.star");
        }
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        self.1.handle(&v)
    }

    fn pixels(&self, name: &str) -> (Vec<u8>, u32) {
        let mut r = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(self.0.join(name)).unwrap())).read_info().unwrap();
        let mut b = vec![0; r.output_buffer_size().unwrap()];
        r.next_frame(&mut b).unwrap();
        (b, r.info().width)
    }

    fn picture(&self, name: &str, more: Value) -> Vec<u8> {
        let mut v = json!({"out": name, "size": 96, "samples": 32, "seconds": 60, "fresh": true});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        let a = self.ask("render", v);
        assert_eq!(a["ok"], true, "{a}");
        std::fs::read(self.0.join(name)).unwrap()
    }
}

impl Drop for Room {
    fn drop(&mut self) {
        std::fs::remove_dir_all(&self.0).ok();
    }
}

/// White smoke in even white light is not seen: it throws on all that it takes.
#[test]
fn white_smoke_in_white_light_stays_white() {
    let r = Room::new("white");
    let even = json!({"env": [1, 1, 1], "background": "env", "tone": "plain", "exposure": -1, "bits": 8});
    let with = |more: Value| { let mut v = even.clone(); v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone()); v };
    r.picture("bare.png", with(json!({"mats": {"*": "#ffffff"}})));
    let (bare, _) = r.pixels("bare.png");
    for (name, more) in [("haze", json!({"haze": {"much": 0.8, "color": [1, 1, 1], "uneven": 0}})), ("smoke", json!({"smoke": {"from": [0.0, -0.6, 0.0], "kind": "smoke", "size": 1.2, "color": [1, 1, 1], "much": 2}}))] {
        let mut v = with(more);
        v["mats"] = json!({"*": "#ffffff"});
        r.picture("air.png", v);
        let (air, _) = r.pixels("air.png");
        let far = bare.iter().zip(&air).map(|(a, b)| a.abs_diff(*b)).max().unwrap();
        let mean = bare.iter().zip(&air).map(|(a, b)| *b as f32 - *a as f32).sum::<f32>() / air.len() as f32;
        println!("{name}: {mean:.2} in the mean, {far} at most");
        assert!(mean.abs() < 3. && far < 26, "{name} is {mean:.2} off in the mean and {far} at most, of 255");
    }
}

#[test]
fn no_air_is_no_change_and_same_is_same() {
    let r = Room::new("same");
    let plain = r.picture("a.png", json!({}));
    assert_eq!(plain, r.picture("b.png", json!({"haze": 0, "smoke": [], "motes": [], "halo": false, "rays": false, "vignette": 0})), "air that is not there");
    let full = json!({"mood": "saint", "smoke": {"from": "SM_Ball", "kind": "fire"}, "size": 64, "samples": 8});
    let a = r.picture("c.png", full.clone());
    let few = rayon::ThreadPoolBuilder::new().num_threads(3).build().unwrap();
    assert_eq!(a, few.install(|| r.picture("d.png", full)), "on 3 threads");
    assert_ne!(a, plain);
}

/// What stands by smoke is in its way, unless told not to be; what is far off changes nothing.
#[test]
fn smoke_goes_round_the_things_of_a_picture() {
    let r = Room::new("round");
    std::fs::write(r.0.join("b.star"), "a = Asset(\"SM_Ball\")\na.lathe([(0, 0), (.3, .1), (.4, .4), (.3, .7), (0, .8)], \"White\", seg=24)\na.done()\nb = Asset(\"SM_Slab\")\nb.add(solid.box((3, 3, .05)), \"White\")\nb.done()\n").unwrap();
    let ask = |at: Value, solid: bool, more: Value| {
        let mut v = json!({"path": "b.star", "of": [{"of": "SM_Slab", "at": at}], "camera": {"from": [0, -4, 0.6], "to": [0, 0, 0.6]}, "smoke": {"from": [0, 0, 0], "size": 1.2, "solid": solid}, "env": [1, 1, 1], "draft": true});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        v
    };
    let far = json!([0, 0, 30]);
    assert_eq!(r.picture("a.png", ask(far.clone(), true, json!({}))), r.picture("b.png", ask(far, false, json!({}))), "nothing near");
    let above = json!([0, 0, 0.5]);
    r.picture("on.png", ask(above.clone(), true, json!({"background": "clear"})));
    r.picture("off.png", ask(above, false, json!({"background": "clear"})));
    // Over the slab there is none; without, it goes on through it.
    let high = |name: &str| { let (p, w) = r.pixels(name); let w = w as usize; p.as_chunks::<4>().0[..w * w * 45 / 100].iter().map(|c| c[3] as f32).sum::<f32>() / (w * w) as f32 };
    assert!(high("on.png") < 0.1 && high("off.png") > 0.3, "{} {}", high("on.png"), high("off.png"));
    // From inside of it there is no way out, which is said.
    let a = r.ask("render", ask(json!([0, 0, 0]), true, json!({"of": [{"of": "SM_Slab", "at": [0, 0, 0], "scale": 80}], "size": 32, "samples": 2, "out": "in.png"})));
    assert!(a["notes"].to_string().contains("no air above"), "{a}");
    // Through a film, while it moves.
    let a = r.ask("render", ask(json!([-2.5, 0, 0.5]), true, json!({"of": [{"of": "SM_Slab", "at": [-2.5, 0, 0.5], "speed": [4, 0, 0]}], "size": 48, "samples": 2, "video": {"seconds": 0.3, "turn": 0}, "out": "f.mp4"})));
    assert_eq!(a["ok"], true, "{a}");
}

/// Haze takes its far colour far behind what is sharp and keeps its own before it; a mood is as it was.
#[test]
fn haze_turns_to_its_colour_far_off() {
    let r = Room::new("far");
    let at = |far: Value| json!({"of": [{"of": "SM_Ball", "at": [0, 0, 0]}], "camera": {"from": [0, -4, 0.4], "to": [0, 0, 0.4]}, "env": [1, 1, 1], "background": "#000000", "tone": "plain", "haze": {"much": 0.7, "reach": 20, "color": [1, 1, 1], "uneven": 0, "far": far}});
    // The picture's corner, where there is haze alone, and the middle of the ball, with next to none before it.
    let two = |name: &str, far: Value| { r.picture(name, at(far)); let (p, w) = r.pixels(name); let n = p.len() / (w * w) as usize; [2 * w + 2, w * w / 2 + w / 2].map(|i| [p[i as usize * n], p[i as usize * n + 2]].map(|x| x as f32)) };
    let ([own, ball], [far, same], [red, _]) = (two("own.png", json!(false)), two("blue.png", json!(true)), two("red.png", json!("#ff2000")));
    assert!((own[0] - own[1]).abs() < 4., "white haze is white: {own:?}");
    assert!(far[1] > far[0] * 1.15 && red[0] > red[1] * 1.2, "{far:?} {red:?}");
    assert!((ball[0] - same[0]).abs() < 8. && (ball[1] - same[1]).abs() < 8., "{ball:?} {same:?}");
}

#[test]
fn an_effect_is_a_full_sheet_with_what_an_engine_needs() {
    let r = Room::new("sheet");
    let ask = json!({"kind": "fire", "size": 256, "frames": 13, "out": "fx/T_Fire.png"});
    let a = r.ask("effect", ask.clone());
    assert_eq!(a["ok"], true, "{a}");
    let j: Value = serde_json::from_slice(&std::fs::read(r.0.join("fx/T_Fire.json")).unwrap()).unwrap();
    let n = |k: &str| j[k].as_u64().unwrap();
    assert!(n("frames") == n("cols") * n("rows") && n("cols").is_power_of_two() && n("rows").is_power_of_two() && a["findings"][0].as_str().unwrap().contains("not 13"), "{a}");
    assert_eq!(j["unreal"]["SubImages"], json!([n("cols"), n("rows")]));
    let (p, wide) = r.pixels("fx/T_Fire.png");
    let high = p.len() as u32 / 4 / wide;
    assert!(wide.is_power_of_two() && high.is_power_of_two() && wide.max(high) == 256);
    // No frame is empty, and none is a full card.
    let (cw, ch) = (wide / n("cols") as u32, high / n("rows") as u32);
    for f in 0..n("frames") as u32 {
        let (x, y) = (f % n("cols") as u32 * cw, f / n("cols") as u32 * ch);
        let there: u32 = (0..ch).flat_map(|j| (0..cw).map(move |i| (i, j))).map(|(i, j)| p[(((y + j) * wide + x + i) * 4 + 3) as usize] as u32).sum();
        let share = there as f32 / 255. / (cw * ch) as f32;
        assert!((0.01..0.8).contains(&share), "frame {f} is {share:.2} there");
    }
    for end in ["_6P", "_6N", "_MV"] {
        assert_eq!(r.pixels(&format!("fx/T_Fire{end}.png")).1, wide);
    }
    // Its last frame leads into its first as any frame into the next.
    let cell = |f: u32| -> Vec<i32> { let (x, y) = (f % n("cols") as u32 * cw, f / n("cols") as u32 * ch); (0..ch).flat_map(|j| (0..cw).map(move |i| (i, j))).map(|(i, j)| p[(((y + j) * wide + x + i) * 4 + 3) as usize] as i32).collect() };
    let far = |a: u32, b: u32| -> i32 { cell(a).iter().zip(cell(b)).map(|(a, b)| (a - b).abs()).sum() };
    let last = n("frames") as u32 - 1;
    let step = (0..last).map(|f| far(f, f + 1)).max().unwrap();
    assert!(far(last, 0) <= step * 3 / 2, "the seam is {} and a step at most {step}", far(last, 0));
    let first = std::fs::read(r.0.join("fx/T_Fire_6P.png")).unwrap();
    let few = rayon::ThreadPoolBuilder::new().num_threads(2).build().unwrap();
    few.install(|| r.ask("effect", ask));
    assert_eq!(first, std::fs::read(r.0.join("fx/T_Fire_6P.png")).unwrap());
}

#[test]
fn odd_asks_are_answered() {
    let r = Room::new("odd");
    for (more, says) in [
        (json!({"mood": "saintly"}), "saint"),
        (json!({"smoke": "SM_Bal"}), "SM_Ball"),
        (json!({"smoke": {"from": "SM_Ball", "kind": "smok"}}), "smoke"),
        (json!({"smoke": [0, 0]}), "place"),
        (json!({"haze": 3}), "0 to 1"),
        (json!({"fog": {"much": -1}}), "much"),
        (json!({"motes": {"kind": "ember"}}), "embers"),
        (json!({"halo": {"stile": "ring"}}), "style"),
        (json!({"rays": "windw"}), "window"),
        (json!({"grade": "wram"}), "warm"),
        (json!({"video": true, "sheet": {"turns": 4}}), "sheet"),
        (json!({"out": "a.gif"}), ".mp4"),
    ] {
        let a = r.ask("render", more.clone());
        let e = a["error"].to_string();
        assert!(a["ok"] == false && e.contains(says), "{more}: {a}\nwanted: {says}");
    }
    for (more, says) in [(json!({"kind": "fier"}), "fire"), (json!({"kind": "fire", "size": 1000}), "1024"), (json!({"kind": "fire", "cols": 3}), "power of two"), (json!({"kind": "fire", "out": "../x.png"}), ""), (json!({"kind": "fire", "size": 128, "frames": 256}), "fewer frames")] {
        let a = r.ask("effect", more.clone());
        assert!(a["ok"] == false && a["error"].to_string().contains(says), "{more}: {a}");
    }
    // Tiny, far off and so thick that nothing comes through.
    for v in [json!({"smoke": {"from": [0, 0, 0], "size": 0.0002, "much": 50}}), json!({"smoke": {"from": [5000, 0, 0], "kind": "explosion", "time": 0}}), json!({"haze": {"much": 1, "reach": 0.001}, "motes": {"many": 0}, "size": [16, 9]}), json!({"halo": {"r": 0.00002}, "fog": {"low": 0.0001}})] {
        r.picture("odd.png", v);
    }
    assert!(Ask::read(&json!({"kind": "smoke", "wind": 1})).is_ok());
}

/// A film is written with ffmpeg or without it, and a strip to look at beside it.
#[test]
fn a_film_is_written() {
    let r = Room::new("film");
    let a = r.ask("render", json!({"of": "SM_Ball", "size": 48, "samples": 4, "background": "#202020", "video": {"seconds": 0.5, "fps": 8}, "out": "ball.mp4"}));
    assert!(a["ok"] == true && a["frames"] == 4, "{a}");
    assert!(std::fs::metadata(r.0.join(a["path"].as_str().unwrap())).unwrap().len() > 200);
    assert!(r.pixels(a["preview"].as_str().unwrap()).1 >= 48);
    std::fs::write(r.0.join("w.star"), "f = Figure(\"SK_W\")\nf.human(tris=4000)\nf.clip(\"Walk\", loop=True).walk(1.4)\n").unwrap();
    let a = r.ask("film", json!({"path": "w.star", "clip": "Walk", "video": true, "size": 96}));
    let (wide, high) = (a["width"].as_u64().unwrap(), a["height"].as_u64().unwrap());
    // Eight in two rows, each a whole frame: a body is higher than it is wide.
    assert!(a["ok"] == true && a["frames"].as_u64().unwrap() > 20 && wide / 4 < high / 2, "{a}");
}

/// What an agent copies out of `art_spec` works as it stands.
#[test]
fn what_the_spec_shows_works() {
    let r = Room::new("spec");
    let text = relay_art::spec::topic("atmosphere").unwrap();
    std::fs::write(r.0.join("a.star"), text.split("```").nth(1).unwrap()).unwrap();
    let a = r.ask("render", json!({"name": "Saint", "size": [72, 100], "samples": 8}));
    assert_eq!(a["ok"], true, "{a}");
    let d = r.ask("render", json!({"name": "Saint", "draft": true, "samples": 2}));
    assert_eq!((&d["width"], &d["height"]), (&json!(360), &json!(512)), "a draft is small, whatever size the recipe says: {d}");
    for kind in relay_art::render::mood::MOODS.iter().chain(relay_art::fluid::plume::KINDS).chain(relay_art::render::mood::BEHINDS) {
        assert!(text.contains(kind), "the topic says nothing of {kind}");
    }
}

#[test]
fn a_draft_paints_small_and_leaves_the_rest_alone() {
    let r = Room::new("paint");
    std::fs::write(r.0.join("a.star"), "a = Asset('SM_Ball')\na.add(solid.ball(.2), 'Gold')\na.texture({'Gold': tex.like('gold', wear=.3)}, size=2048)\na.done()\n").unwrap();
    let kept = || r.ask("stats", json!({}))["assets"]["bytes"].as_u64().unwrap();
    let ask = |v: Value| { let v = r.ask("render", v); assert!(v["ok"] == true, "{v}"); v };
    ask(json!({"of": "SM_Ball", "draft": true, "samples": 2}));
    let small = kept();
    ask(json!({"of": "SM_Ball", "size": 64, "samples": 2}));
    let whole = kept() - small;
    assert!(small > 0 && whole > small * 2, "{small} bytes for the draft's, {whole} for the whole one's");
    // What is painted whole already is shown as it is.
    ask(json!({"of": "SM_Ball", "draft": true, "samples": 3}));
    assert_eq!(kept(), small + whole);
}

/// Whoever saved another shape has a draft of it to look at, marked as one, till the finished picture takes its place; and
/// that one is to the byte what it is where no draft was made.
#[test]
fn another_shape_is_seen_as_a_draft_first() {
    let text = |r: f32, wear: f32| format!("a = Asset('SM_Ball')\na.add(solid.ball({r}), 'Gold')\na.texture({{'Gold': tex.like('gold', wear={wear})}}, size=2048)\na.done()\n");
    let shot = |r: &Room, more: Value| { let mut v = json!({"of": "SM_Ball", "size": 64}); v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone()); let v = r.ask("render", v); assert!(v["ok"] == true, "{v}"); let b = std::fs::read(r.0.join(v["path"].as_str().unwrap())).unwrap(); (v, b) };
    let (a, b) = (Room::new("soon"), Room::new("soon-not"));
    for r in [&a, &b] { std::fs::write(r.0.join("a.star"), text(0.2, 0.3)).unwrap() }
    let ((said, one), (plain, two)) = (shot(&a, json!({})), shot(&b, json!({"draft": false})));
    assert!(said["draft_after_s"].is_number() && plain["draft_after_s"].is_null(), "{said} {plain}");
    assert!(one == two, "the draft shows in the finished picture");
    // Another colour is there as soon as a draft of it would be.
    std::fs::write(a.0.join("a.star"), text(0.2, 0.5)).unwrap();
    assert!(shot(&a, json!({})).0["draft_after_s"].is_null());
    std::fs::write(a.0.join("a.star"), text(0.25, 0.5)).unwrap();
    assert!(shot(&a, json!({})).0["draft_after_s"].is_number());
    // The same again is the one that was finished.
    assert_eq!(shot(&a, json!({})).0["cached"], true);
}

/// Embers are as large as suits what is looked at: a cliff far behind it does not make them beams.
#[test]
fn a_cliff_behind_leaves_the_sparks_small() {
    let r = Room::new("cliff");
    std::fs::write(r.0.join("b.star"), "b = Asset(\"SM_Cliff\")\nb.add(solid.box((9, .2, 9)), \"Black\")\nb.done()\n").unwrap();
    let lit = |name: &str, motes: &str| {
        r.picture(name, json!({
            "of": [{"of": "SM_Ball"}, {"of": "b.star", "at": [0, 6, 0]}], "light": "none", "lights": [], "background": "#000000", "bloom": 0, "motes": {"kind": motes, "size": 1},
            "camera": {"from": [0, -3, 0.4], "to": [0, 0, 0.4], "lens": 85}, "tone": "plain", "bits": 8,
        }));
        let (b, w) = r.pixels(name);
        let n = b.len() / (w * w) as usize;
        b.chunks(n).filter(|p| p[0] > 40).count() as f32 / (w * w) as f32
    };
    for kind in ["sparks", "embers"] {
        let much = lit("m.png", kind);
        assert!((0.0005..0.06).contains(&much), "{kind} cover {much} of the picture");
    }
}

/// Two cells of a sheet at the same moment, and one before the other, are each given the smoke of their time.
#[test]
fn a_sheet_may_ask_for_a_moment_twice() {
    let r = Room::new("twice");
    let a = r.ask("render", json!({"out": "t.png", "size": 32, "samples": 2, "seconds": 60, "fresh": true, "smoke": {"from": [0.0, -0.6, 0.0], "kind": "smoke", "size": 0.6}, "sheet": {"turns": [0, 0]}}));
    assert_eq!(a["ok"], true, "{a}");
}
