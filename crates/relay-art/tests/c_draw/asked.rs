//! Pictures as they are asked for: `src/render/calls.rs` is read once more, as a part of this test, and finds here a `draw` that draws by both.
use crate::held::{NOW, SAME, TOOK};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::sync::atomic::Ordering::Relaxed;
use std::sync::Mutex;

/// Where the pictures and all they are made of go.
pub struct Room(PathBuf, crate::service::Service);
impl Room {
    pub fn new(name: &str) -> Room {
        let d = Path::new(env!("CARGO_MANIFEST_DIR")).join(format!("target/against/room-draw-{name}"));
        let _ = std::fs::remove_dir_all(&d);
        std::fs::create_dir_all(&d).unwrap();
        for f in std::fs::read_dir("recipes").unwrap() { let f = f.unwrap(); std::fs::copy(f.path(), d.join(f.file_name())).unwrap(); }
        std::fs::write(d.join("a.star"), THINGS).unwrap();
        Room(d, crate::service::Service(relay_art::service::Service::new(Default::default())))
    }
    pub fn ask(&self, more: Value) -> Result<Value, Value> {
        let mut v = json!({"path": "a.star", "size": 40, "samples": 4, "seconds": 600, "fresh": true, "gpu": crate::held::by_card()});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        *NOW.lock().unwrap() = more.to_string();
        // By its own name: the Service this one stands before has a `render` too, whose pictures nobody here sees.
        crate::service::Service::op_render(&self.1, &self.0, &v)
    }
}
static ALONE: Mutex<()> = Mutex::new(());
/// Asks each, and says how much was seen.
fn all(name: &str, asks: Vec<Value>) {
    let _one = ALONE.lock().unwrap_or_else(|e| e.into_inner());
    let r = Room::new(name);
    let only = std::env::var("ONLY").unwrap_or_default();
    let (mut drawn, mut refused, from) = (0, 0, SAME.load(Relaxed));
    for a in asks {
        let what = a.to_string();
        if !what.contains(&only) { continue }
        let (t, was) = (std::time::Instant::now(), SAME.load(Relaxed));
        match r.ask(a) { Ok(_) => drawn += 1, Err(e) => { refused += 1; if std::env::var("SAY").is_ok() || SAME.load(Relaxed) == was { println!("{what}: {}", e["error"]["message"]) } } }
        if t.elapsed().as_secs() > 8 { println!("{what}: {:.0?}", t.elapsed()) }
    }
    println!("{name}: {drawn} asks drawn alike, {refused} refused, {} numbers; seconds, the Rust and the C {:.1?}", SAME.load(Relaxed) - from, std::mem::take(&mut *TOOK.lock().unwrap()));
    if crate::held::by_card() { let [a, b] = &crate::held::WHO; println!("{name}: so far {} by the card, {} by the processor, {} with other last bits", a.load(Relaxed), b.load(Relaxed), crate::held::ODD.load(Relaxed)) }
    assert!(drawn > 0);
}
/// Hair and fur on what has it, still and as it moves; each hair for itself, which no card draws.
pub fn hairs() {
    let of = |r: &str, f: &str| json!({"path": format!("{r}.star"), "of": f, "size": [48, 64], "samples": 3, "draft": true});
    let with = |mut a: Value, more: Value| { a.as_object_mut().unwrap().extend(more.as_object().unwrap().clone()); a };
    all("hairs", vec![of("saint", "SK_Saint"), with(of("saint", "SK_Saint"), json!({"of": {"of": "SK_Saint", "clip": "Stand", "time": 1.6}, "shutter": 0.5, "light": "hero"})), with(of("saint", "SK_Saint"), json!({"exact": true})),
        with(of("saint", "SK_Saint"), json!({"camera": {"on": "head", "near": 0.4}, "floor": "shadow", "meter": 0.5}))]);
}

pub const THINGS: &str = r##"
f = Figure("SK_Arm")
f.bone("root")
f.bone("arm", "root", at=(0, 0, .2))
f.add(solid.box((.1, .1, .4), at=(0, 0, .2)), "Dark", bone="root")
f.add(solid.box((.02, .01, .5), at=(0, 0, .25)), "Steel", at="arm")
f.done()
c = f.clip("Swing", 1)
c.keys("arm", [(0, (0, -80, 0), "linear"), (1, (0, 80, 0), "linear")])
effect("Orb", "orb", at=[0, 0, 1], size=.3)
a = Asset("SM_Block")
a.box((.3, .3, .3), at=(0, 0, .15), mat="Gold")
a.box((.05, .05, .1), at=(0, 0, .35), mat="Wick")
a.done()
b = Asset("SM_Pole")
b.box((.06, .06, 1.2), at=(0, 0, .3), mat="Oak")
b.done()
"##;

pub fn moods() {
    use relay_art::render::{ask::PRESETS, mood::{BEHINDS, MOODS}};
    let mut v: Vec<Value> = PRESETS.iter().map(|p| json!({"of": "SM_Block", "light": p})).collect();
    v.extend(MOODS.iter().map(|p| json!({"of": "SM_Block", "mood": p})));
    v.extend(BEHINDS.iter().map(|p| json!({"of": "SM_Block", "background": {"mood": p}})));
    v.extend(["shadow", "none", "#555555"].iter().map(|p| json!({"of": "SM_Block", "floor": p, "light": "product"})));
    v.push(json!({"of": "SM_Block", "camera": {"tilt": 90, "flat": true}, "relief": true}));
    v.push(json!({"of": "SM_Block", "meter": 1, "light": "night", "glow": true}));
    v.push(json!({"of": "SM_Block", "sheet": {"turns": [0, 90]}, "caustics": true, "mats": {"Gold": {"glass": 1, "rough": 0}}}));
    v.push(json!({"of": [{"of": "SK_Arm", "clip": "Swing", "time": 0.4}], "shutter": 0.5}));
    v.push(json!({"of": [{"of": "SM_Block", "spin": [0, 0, 400], "speed": [2, 0, 0]}, {"of": "SK_Arm", "at": [0.6, 0, 0]}], "shutter": 0.8, "camera": {"fstop": 1.2}}));
    all("moods", v);
}
/// Where the camera stands, sheets, films, sizes, and what is refused.
pub fn options() {
    all("options", vec![
        json!({"of": [{"of": "SM_Block", "at": [1, 0, 0]}, "SM_Pole"], "floor": "#777777"}),
        json!({"of": [{"of": "SM_Block", "at": [1, 0, 0]}, "SM_Pole"], "floor": {"mat": "#777777", "z": -0.1}}),
        json!({"of": "SK_Arm", "camera": {"on": "Steel"}}),
        json!({"of": "SK_Arm", "camera": {"on": "arm", "near": 0.1}}),
        json!({"of": "SK_Arm", "camera": {"on": "arm+0,0,.3"}}),
        json!({"of": "SK_Arm", "camera": {"on": "arn"}}),
        json!({"of": "SK_Arm", "camera": {"on": "nothing at all like it"}}),
        json!({"of": "SK_Arm", "camera": {"on": [0, 0, 0.4], "near": 0.2}}),
        json!({"of": "SK_Arm", "camera": {"to": "Steel", "focus": "Dark", "fstop": 2}}),
        json!({"of": "SM_Block", "camera": {"from": [1, -1, 1], "to": [0, 0, 0], "lens": 35}}),
        json!({"of": "SM_Block", "camera": {"from": [1, -1, 1], "to": [2, -2, 2]}}),
        json!({"of": "SM_Block", "camera": {"across": 9}}),
        json!({"of": "SM_Block", "camera": {"fill": 1.6}, "floor": "shadow"}),
        json!({"of": "SM_Block", "crop": [0.2, 0.1, 0.6, 0.7], "glow": true}),
        json!({"of": "SK_Arm", "sheet": {"clip": "Swing", "frames": 5}, "camera": {"flat": true}}),
        json!({"of": "SK_Arm", "sheet": {"clip": "Swing", "frames": 4, "turns": 3}, "relief": "unreal", "glow": true, "shutter": 0.5}),
        json!({"of": "SK_Arm", "sheet": {"clip": "Swing", "times": [0, 0.25, 0.9]}}),
        json!({"of": "SK_Arm", "sheet": {"clip": "Swing", "times": [0, 2.25]}}),
        json!({"of": "SK_Arm", "sheet": {"clip": "Swing", "frames": 3, "times": "moments"}}),
        json!({"of": "SK_Arm", "sheet": {"clip": "Swung", "frames": 3}}),
        json!({"of": "SM_Block", "sheet": {"clip": "Swung", "frames": 3}}),
        json!({"of": "SM_Block", "sheet": {"frames": 3}}),
        json!({"of": "SM_Block", "sheet": {"turns": 8, "cols": 3, "gap": 2}, "size": 24}),
        json!({"of": {"of": "SK_Arm", "clip": "No"}}),
        json!({"of": "SM_Block", "video": {"seconds": 0.5, "fps": 10}, "size": 32}),
        json!({"of": "SM_Block", "video": {"seconds": 500, "fps": 30}}),
        json!({"of": "SM_Block", "video": {"clip": "Swing"}}),
        json!({"of": "SK_Arm", "video": {"fps": 6}, "shutter": 0.5, "size": 32}),
        json!({"of": "SM_Block", "video": {"seconds": 1, "fps": 5}, "camera": {"spin": 90}, "size": 32, "floor": "#444444", "background": "#223344"}),
        json!({"of": [{"of": "SM_Block", "seen": false}]}),
        json!({"of": [{"of": "SM_Block", "seen": false}, "SM_Pole"], "exposure": -4}),
        json!({"of": "SM_Block", "exposure": 5}),
        json!({"of": "SM_Block", "env": "#8899aa", "background": "env"}),
        json!({"of": "SM_Block", "env": {"top": "#8899aa", "horizon": "#ffeedd", "turn": 40}, "background": "env", "tone": "aces"}),
        json!({"of": "SM_Block", "lights": [{"kind": "spot", "at": [0, -1, 2], "gobo": "leaves"}, {"kind": "sun", "at": [1, 1, 1]}, {"at": [1, -1, 1]}, {"kind": "ball", "at": [0, 0, 1.2], "seen": true}]}),
        json!({"of": "SM_Block", "halo": true, "rays": true, "haze": 0.3, "motes": "dust", "bloom": 0.4}),
        json!({"of": "SM_Block", "halo": {"at": "Wick", "style": "rays"}, "fog": {"much": 0.5}, "motes": {"kind": "embers", "many": 200}, "vignette": 0.5}),
        json!({"of": "SM_Block", "exact": true, "deep": true, "seed": 9}),
    ]);
}
pub fn smokes() {
    let mut v: Vec<Value> = relay_art::fluid::plume::KINDS.iter().map(|p| json!({"of": "SM_Block", "draft": true, "samples": 3, "smoke": {"from": [0, 0, 0.3], "kind": p, "size": 0.6}})).collect();
    v.push(json!({"of": "SM_Block", "draft": true, "smoke": {"from": "Wick", "kind": "steam", "solid": true}}));
    v.push(json!({"of": "SM_Block", "draft": true, "smoke": {"from": [0, 0, 0.1], "kind": "smoke", "solid": true, "size": 0.7}}));
    v.push(json!({"of": "SM_Block", "draft": true, "smoke": {"from": [5, 0, 0.1], "kind": "smoke"}}));
    v.push(json!({"of": {"of": "SM_Block", "speed": [1, 0, 0]}, "draft": true, "smoke": {"from": "Wick", "kind": "incense", "solid": true}, "sheet": {"turns": [0, 90]}, "size": 24}));
    v.push(json!({"of": {"of": "SK_Arm", "clip": "Swing"}, "draft": true, "smoke": {"from": "Steel", "kind": "torch", "solid": true}, "video": {"fps": 4}, "size": 24, "shutter": 0.4}));
    all("smokes", v);
}
pub fn skies() {
    use relay_art::render::sky::{AIRS, KINDS};
    let mut v: Vec<Value> = KINDS.iter().map(|p| json!({"of": "SM_Block", "draft": true, "samples": 3, "sky": p})).collect();
    v.extend(AIRS.iter().map(|p| json!({"of": "SM_Block", "draft": true, "samples": 3, "sky": {"kind": "fair", "air": p}})));
    all("skies", v);
}
pub fn effects() {
    let one = |k: &str| match k { "trail" => json!({"kind": "trail", "on": "Steel"}), k => json!({"kind": k}) };
    let kinds: Vec<&str> = relay_art::fx::ask::KINDS.iter().map(|k| k.0).collect();
    let mut v: Vec<Value> = kinds.iter().enumerate().map(|(i, k)| json!({"of": [{"of": "SK_Arm", "clip": "Swing", "time": 0.5}], "draft": true, "samples": 3, "shutter": if i % 2 == 0 { 0.5 } else { 0. }, "effects": [one(k)]})).collect();
    // By themselves, and on a thing that stands still.
    v.extend(kinds.iter().map(|k| json!({"effects": [one(k)], "of": "Orb", "draft": true, "samples": 3, "size": 32})));
    v.extend(kinds.iter().filter(|k| **k != "trail").map(|k| json!({"effects": [one(k)], "of": "SM_Block", "draft": true, "samples": 3, "size": 32, "shutter": 0.})));
    v.extend(["campfire", "torch", "candle"].iter().map(|k| json!({"effects": [{"kind": "flame", "like": k, "at": "Wick"}], "of": "SM_Block", "draft": true, "samples": 3, "size": 32, "motes": "embers", "smoke": {"from": "Wick", "kind": "smoke"}})));
    v.push(json!({"effects": [{"kind": "trail", "on": "Stel"}], "of": "SK_Arm"}));
    v.push(json!({"effects": [{"kind": "trail"}], "of": "SK_Arm"}));
    v.push(json!({"effects": [{"kind": "aura", "on": "Stel"}], "of": "SK_Arm"}));
    v.push(json!({"effects": [{"kind": "orb", "at": "Stel"}], "of": "SK_Arm"}));
    v.push(json!({"effects": [{"kind": "orb", "loop": 0.7}], "of": "SK_Arm", "sheet": {"clip": "Swing", "frames": 3}, "size": 24}));
    all("effects", v);
}
pub fn recipes() {
    let v = ["saint", "rooms", "brook", "dawn", "dusk", "street", "valley", "wood"].iter().flat_map(|r| {
        let name = match *r { "saint" => vec!["Mist"], "rooms" => vec!["Chairs", "Corner"], "wood" => vec!["floor"], r => vec![r] };
        name.into_iter().map(move |n| json!({"path": format!("{r}.star"), "name": n, "size": [32, 18], "samples": 3, "draft": true}))
    }).collect();
    all("recipes", v);
}
