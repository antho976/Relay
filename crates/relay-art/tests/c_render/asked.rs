//! Pictures as they are asked for. `src/render/draw.rs` and `calls.rs` are read once more, as parts of this test (`c_render.rs`), and
//! find here a scene that is the C's as well, and a `develop` that holds the two against each other wherever a picture is drawn.
use crate::c::same_said;
use crate::scenes::{both, Both};
use relay_art::render::eye::Eye;
use relay_art::render::light::{Light, World};
use relay_art::render::scene::{Catch, Scene as Rust, Thing};
use relay_art::render::shoot::{Film, Shot};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicUsize, Ordering::Relaxed};
use std::sync::{Arc, Mutex};

impl std::ops::Deref for Both { type Target = Rust; fn deref(&self) -> &Rust { &self.rust } }
impl std::ops::DerefMut for Both { fn deref_mut(&mut self) -> &mut Rust { &mut self.rust } }
impl Both {
    pub fn over(moments: &[&[Thing]], least: f32, lights: Vec<Light>, world: Arc<World>, catch: Option<Catch>) -> Both {
        let mut b = both(moments, least, lights, world, catch, 4);
        b.compare(&now());
        b
    }
}
static NOW: Mutex<String> = Mutex::new(String::new());
static DRAWN: AtomicUsize = AtomicUsize::new(0);
/// What was seen in the scenes: hair, glows, air, a sky, a view, things that go about, crowds, pools.
static MET: [AtomicUsize; 8] = [const { AtomicUsize::new(0) }; 8];
/// Seconds of each part, the Rust's three and the C's.
pub static TOOK: Mutex<[f64; 6]> = Mutex::new([0.; 6]);
fn now() -> String { NOW.lock().unwrap().clone() }

pub fn develop(scene: &Both, eye: &Eye, shot: &Shot, glow: bool) -> Film {
    let what = format!("{} at {:?}", now(), shot.size);
    // Nobody else holds it: draw.rs makes one for each picture and asks for that picture alone.
    #[allow(invalid_reference_casting)]
    let b = unsafe { &mut *(scene as *const Both).cast_mut() };
    b.hand_in();
    if let Some(h) = &b.rust.hair { b.c.hair = crate::hairs::real(&what, h, &mut b.keep, &mut b.mem) }
    let r = &b.rust;
    for (n, is) in MET.iter().zip([r.hair.is_some(), r.glows.is_some(), r.air.is_some(), r.plate.is_some(), r.wide.is_some(), r.goes.is_some(), !r.crowd.put.is_empty(), r.pool.is_some()]) { n.fetch_add(is as usize, Relaxed); }
    let n = DRAWN.fetch_add(1, Relaxed);
    let pool = b.rust.pool.as_ref().map(|p| (p.mid, p.reach));
    let quiet = Shot { until: None, ..*shot };
    let took = b.picture(&what, eye, &quiet, pool, if n % 2 == 0 { 8 } else { 1 });
    TOOK.lock().unwrap().iter_mut().zip(took).for_each(|(a, b)| *a += b);
    b.paths(&what, eye, &shot.rules, 300, n as u64);
    if n % 8 == 0 { b.relief(&what, eye, [40, 40], [0.5, 4.]) }
    same_said();
    relay_art::render::shoot::develop(&b.rust, eye, &quiet, glow)
}

/// Where the pictures and all they are made of go.
pub struct Room(PathBuf, crate::service::Service);
impl Room {
    pub fn new(name: &str) -> Room {
        let d = Path::new(env!("CARGO_MANIFEST_DIR")).join(format!("target/against/room-{name}"));
        let _ = std::fs::remove_dir_all(&d);
        std::fs::create_dir_all(&d).unwrap();
        for f in std::fs::read_dir("recipes").unwrap() { let f = f.unwrap(); std::fs::copy(f.path(), d.join(f.file_name())).unwrap(); }
        std::fs::write(d.join("a.star"), THINGS).unwrap();
        Room(d, crate::service::Service(relay_art::service::Service::new(Default::default())))
    }
    pub fn ask(&self, more: Value) -> Value {
        let mut v = json!({"path": "a.star", "size": 48, "samples": 6, "seconds": 600, "fresh": true, "gpu": false});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        *NOW.lock().unwrap() = more.to_string();
        // By its own name: the Service this one stands before has a `render` too, whose pictures nobody here sees.
        let before = DRAWN.load(Relaxed);
        let a = crate::service::Service::op_render(&self.1, &self.0, &v);
        assert!(a.is_err() || DRAWN.load(Relaxed) > before, "{more}: drawn, and not here");
        match a { Ok(v) => v, Err(e) => panic!("{more}: {e}") }
    }
}
/// One test at a time says what is asked now.
static ALONE: Mutex<()> = Mutex::new(());
/// Asks each, and says how much was seen.
fn all(name: &str, asks: Vec<Value>) {
    let _one = ALONE.lock().unwrap_or_else(|e| e.into_inner());
    let r = Room::new(name);
    let only = std::env::var("ONLY").unwrap_or_default();
    for a in asks { if a.to_string().contains(&only) { let t = std::time::Instant::now(); let what = a.to_string(); r.ask(a); if t.elapsed().as_secs() > 5 { println!("{what}: {:.0?}", t.elapsed()) } } }
    let met: Vec<usize> = MET.iter().map(|m| m.swap(0, Relaxed)).collect();
    let drawn = DRAWN.swap(0, Relaxed);
    assert!(drawn > 0, "{name}: nothing was drawn, so nothing was held against anything");
    println!("{name}: {} pictures: with hair {}, glows {}, air {}, a sky {}, a view {}, on their way {}, crowds {}, pools {}; seconds {:.2?}", drawn, met[0], met[1], met[2], met[3], met[4], met[5], met[6], met[7], std::mem::take(&mut *TOOK.lock().unwrap()));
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
    use relay_art::render::{ask::PRESETS, mood::{BEHINDS, MOODS}};
    let mut v: Vec<Value> = PRESETS.iter().map(|p| json!({"of": "SM_Block", "light": p})).collect();
    v.extend(MOODS.iter().map(|p| json!({"of": "SM_Block", "mood": p})));
    v.extend(BEHINDS.iter().map(|p| json!({"of": "SM_Block", "background": {"mood": p}})));
    v.extend(relay_art::fluid::plume::KINDS.iter().map(|p| json!({"of": "SM_Block", "draft": true, "samples": 3, "smoke": {"from": [0, 0, 0.3], "kind": p, "size": 0.6}})));
    v.extend(["shadow", "none", "#555555"].iter().map(|p| json!({"of": "SM_Block", "floor": p, "light": "product"})));
    v.push(json!({"of": "SM_Block", "camera": {"tilt": 90, "flat": true}, "relief": true}));
    v.push(json!({"of": "SM_Block", "meter": 1, "light": "night"}));
    v.push(json!({"of": "SM_Block", "sheet": {"turns": [0, 90]}, "caustics": true, "mats": {"Gold": {"glass": 1, "rough": 0}}}));
    v.push(json!({"of": [{"of": "SK_Arm", "clip": "Swing", "time": 0.4}], "shutter": 0.5}));
    v.push(json!({"of": [{"of": "SM_Block", "spin": [0, 0, 400], "speed": [2, 0, 0]}, {"of": "SK_Arm", "at": [0.6, 0, 0]}], "shutter": 0.8, "camera": {"fstop": 1.2}}));
    all("moods", v);
}
pub fn skies() {
    use relay_art::render::sky::{AIRS, KINDS};
    let mut v: Vec<Value> = KINDS.iter().map(|p| json!({"of": "SM_Block", "draft": true, "samples": 3, "sky": p})).collect();
    v.extend(AIRS.iter().map(|p| json!({"of": "SM_Block", "draft": true, "samples": 3, "sky": {"kind": "fair", "air": p}})));
    all("skies", v);
}
pub fn effects() {
    let v = relay_art::fx::ask::KINDS.iter().enumerate().map(|(i, k)| json!({"of": [{"of": "SK_Arm", "clip": "Swing", "time": 0.5}], "draft": true, "samples": 3, "shutter": if i % 2 == 0 { 0.5 } else { 0. }, "effects": [match k.0 { "trail" => json!({"kind": "trail", "on": "Steel"}), k => json!({"kind": k}) }]})).collect();
    all("effects", v);
}
pub fn recipes() {
    let v = ["saint", "rooms", "brook", "dawn", "dusk", "street", "valley", "wood"].iter().flat_map(|r| {
        let name = match *r { "saint" => vec!["Mist"], "rooms" => vec!["Chairs", "Corner"], "wood" => vec!["floor"], r => vec![r] };
        name.into_iter().map(move |n| json!({"path": format!("{r}.star"), "name": n, "size": [64, 36], "samples": 4, "draft": true}))
    }).collect();
    all("recipes", v);
}
