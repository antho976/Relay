//! Pictures as they are asked for, by the card: `src/render/draw.rs` and `calls.rs` are read once more, as parts of this test (c_gpu.rs), and
//! what they give the card is drawn by the C too. As tests/c_render/asked.rs does for the processor.
use crate::both::{BY_HAND, DRAWN, LATE, NOW, REFUSED, WHOLE};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::sync::atomic::Ordering::Relaxed;

/// Where the pictures and all they are made of go.
struct Room(PathBuf, crate::service::Service);
impl Room {
    fn new(name: &str) -> Room {
        let d = Path::new(env!("CARGO_MANIFEST_DIR")).join(format!("target/against/gpu-room-{name}"));
        let _ = std::fs::remove_dir_all(&d);
        std::fs::create_dir_all(&d).unwrap();
        for f in std::fs::read_dir("recipes").unwrap() { let f = f.unwrap(); std::fs::copy(f.path(), d.join(f.file_name())).unwrap(); }
        std::fs::write(d.join("a.star"), THINGS).unwrap();
        Room(d, crate::service::Service(rust::service::Service::new(Default::default())))
    }
    fn ask(&self, more: Value) {
        let mut v = json!({"path": "a.star", "size": 64, "samples": 6, "seconds": 600, "fresh": true, "gpu": true});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        *NOW.lock().unwrap() = more.to_string();
        let before = DRAWN.load(Relaxed);
        // By its own name: the Service this one stands before has a `render` too, whose pictures nobody here sees.
        let a = crate::service::Service::op_render(&self.1, &self.0, &v);
        if let Err(e) = a { panic!("{more}: {e}") }
        assert!(DRAWN.load(Relaxed) > before, "{more}: drawn, and not by a card");
    }
}
fn all(name: &str, asks: Vec<Value>) {
    let r = Room::new(name);
    let was = (DRAWN.load(Relaxed), REFUSED.load(Relaxed), BY_HAND.load(Relaxed), WHOLE.load(Relaxed), LATE.load(Relaxed));
    let only = std::env::var("ONLY").unwrap_or_default();
    for a in asks { if a.to_string().contains(&only) { let t = std::time::Instant::now(); let what = a.to_string(); r.ask(a); if t.elapsed().as_secs() > 5 { println!("{what}: {:.0?}", t.elapsed()) } } }
    println!("{name}: {} pictures asked of the card, {} of them refused by both, {} drawn by the processor; {} of them the same in every layer and number, {} with no time left", DRAWN.load(Relaxed) - was.0, REFUSED.load(Relaxed) - was.1, BY_HAND.load(Relaxed) - was.2, WHOLE.load(Relaxed) - was.3, LATE.load(Relaxed) - was.4);
}

const THINGS: &str = r##"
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
a.done()
"##;

pub fn moods() {
    use rust::render::{ask::PRESETS, mood::{BEHINDS, MOODS}};
    let mut v: Vec<Value> = PRESETS.iter().map(|p| json!({"of": "SM_Block", "light": p})).collect();
    v.extend(MOODS.iter().map(|p| json!({"of": "SM_Block", "mood": p})));
    v.extend(BEHINDS.iter().map(|p| json!({"of": "SM_Block", "background": {"mood": p}})));
    v.extend(rust::fluid::plume::KINDS.iter().map(|p| json!({"of": "SM_Block", "draft": true, "samples": 4, "smoke": {"from": [0, 0, 0.3], "kind": p, "size": 0.6}})));
    v.extend(["shadow", "none", "#555555"].iter().map(|p| json!({"of": "SM_Block", "floor": p, "light": "product"})));
    v.push(json!({"of": "SM_Block", "camera": {"tilt": 90, "flat": true}, "relief": true}));
    v.push(json!({"of": "SM_Block", "meter": 1, "light": "night"}));
    v.push(json!({"of": "SM_Block", "sheet": {"turns": [0, 90]}, "caustics": true, "mats": {"Gold": {"glass": 1, "rough": 0}}}));
    v.push(json!({"of": [{"of": "SK_Arm", "clip": "Swing", "time": 0.4}], "shutter": 0.5}));
    v.push(json!({"of": [{"of": "SM_Block", "spin": [0, 0, 400], "speed": [2, 0, 0]}, {"of": "SK_Arm", "at": [0.6, 0, 0]}], "shutter": 0.8, "camera": {"fstop": 1.2}}));
    all("moods", v);
}
pub fn skies() {
    use rust::render::sky::{AIRS, KINDS};
    let mut v: Vec<Value> = KINDS.iter().map(|p| json!({"of": "SM_Block", "draft": true, "samples": 4, "sky": p})).collect();
    v.extend(AIRS.iter().map(|p| json!({"of": "SM_Block", "draft": true, "samples": 4, "sky": {"kind": "fair", "air": p}})));
    all("skies", v);
}
pub fn effects() {
    let v = rust::fx::ask::KINDS.iter().enumerate().map(|(i, k)| json!({"of": [{"of": "SK_Arm", "clip": "Swing", "time": 0.5}], "draft": true, "samples": 4, "shutter": if i % 2 == 0 { 0.5 } else { 0. }, "effects": [match k.0 { "trail" => json!({"kind": "trail", "on": "Steel"}), k => json!({"kind": k}) }]})).collect();
    all("effects", v);
}
pub fn recipes() {
    let v = ["saint", "rooms", "brook", "dawn", "dusk", "street", "valley", "wood"].iter().flat_map(|r| {
        let name = match *r { "saint" => vec!["Mist"], "rooms" => vec!["Chairs", "Corner"], "wood" => vec!["floor"], r => vec![r] };
        name.into_iter().map(move |n| json!({"path": format!("{r}.star"), "name": n, "size": [96, 54], "samples": 4, "draft": true}))
    }).collect();
    all("recipes", v);
}
/// A strip of a clip and films, whose pictures each go to the card.
pub fn films() {
    all("films", vec![
        json!({"of": "SK_Arm", "sheet": {"frames": 4, "clip": "Swing"}, "shutter": 0.5}),
        json!({"of": "SK_Arm", "video": {"fps": 6, "clip": "Swing"}, "size": [64, 36], "samples": 4, "out": "arm.mp4"}),
        json!({"of": "SM_Block", "video": {"seconds": 1, "fps": 6}, "size": [64, 36], "samples": 4, "effects": [{"kind": "flame", "at": [0.5, 0, 0]}], "out": "flame.mp4"}),
        json!({"of": "SM_Block", "video": {"seconds": 0.5, "fps": 6}, "size": [64, 36], "samples": 4, "sky": {"kind": "fair", "air": "misty"}, "out": "sky.mp4"}),
    ]);
}
/// No time left: what has to be drawn all the same.
pub fn late() {
    all("late", vec![
        json!({"of": "SM_Block", "seconds": 0.05, "samples": 256, "noise": 0.0001}),
        json!({"of": "SM_Block", "seconds": 0.05, "samples": 256, "noise": 0.0001, "sky": "fair", "size": [128, 72]}),
        json!({"of": [{"of": "SK_Arm", "clip": "Swing", "time": 0.4}], "seconds": 0.05, "samples": 256, "noise": 0.0001, "shutter": 0.5, "effects": [{"kind": "orb"}]}),
    ]);
}
