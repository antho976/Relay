//! What a picture is asked of: several cameras on one scene, a sheet of given times or of the moments that matter,
//! a film where it is told, and a name that is not there refused at once.

mod room;

use relay_art::service::Service;
use room::Room;
use serde_json::{json, Value};

fn call(s: &Service, room: &Room, mut req: Value) -> Value {
    req["root"] = json!(room.to_string_lossy());
    s.handle(&req)
}

fn message(v: &Value) -> String { format!("{} {}", v["error"]["message"].as_str().unwrap_or_else(|| panic!("{v}")), v["error"]["fix"].as_str().unwrap_or("")) }

#[test]
fn a_picture_of_what_is_not_there_is_refused_before_anything_is_built() {
    let (s, room) = (Service::new(Default::default()), Room::new("takes-early"));
    std::fs::write(room.join("a.star"), "a = Asset('SM_A')\na.box((1, 1, 1), mat='Brass')\na.done()\nf = Figure('SK_B')\nf.human(tris=60000)\nf.clip('Walk', loop=True).walk(1.2)\nf.done()\n").unwrap();
    let ask = |more: Value| { let mut r = json!({"op": "render", "path": "a.star", "size": 64, "samples": 1}); more.as_object().unwrap().iter().for_each(|(k, v)| r[k] = v.clone()); message(&call(&s, &room, r)) };
    let t = std::time::Instant::now();
    let e = ask(json!({"of": "SM_A", "camera": {"on": "Bras"}}));
    assert!(e.contains("Brass"), "{e}");
    let e = ask(json!({"of": "SK_C"}));
    assert!(e.contains("SK_B"), "{e}");
    assert!(ask(json!({"of": {"of": "SK_B", "clip": "Wlk"}})).contains("Walk"));
    assert!(ask(json!({"of": [{"figure": "SK_B"}]})).contains("only says which one of a file"));
    assert!(t.elapsed().as_secs_f32() < 1., "{:?}: nothing was built for it", t.elapsed());
}

#[test]
fn several_cameras_take_a_picture_each_of_one_scene() {
    let (s, room) = (Service::new(Default::default()), Room::new("takes-cameras"));
    std::fs::write(room.join("a.star"), "a = Asset('SM_A')\na.box((1, 1, 1), mat='Gold')\na.done()\n").unwrap();
    let a = call(&s, &room, json!({"op": "render", "path": "a.star", "of": "SM_A", "size": 48, "samples": 2, "floor": {"color": "#8899aa"}, "out": "p.png",
        "camera": ["front", {"name": "near", "turn": 40, "fill": 0.5}]}));
    assert_eq!(a["ok"], true, "{a}");
    for n in ["p.front.png", "p.near.png"] { assert!(room.join(n).is_file(), "{n}: {a}") }
    let front = std::fs::read(room.join("p.front.png")).unwrap();
    assert_ne!(front, std::fs::read(room.join("p.near.png")).unwrap());
    let one = call(&s, &room, json!({"op": "render", "path": "a.star", "of": "SM_A", "size": 48, "samples": 2, "floor": {"color": "#8899aa"}, "out": "one.png", "camera": "front"}));
    assert_eq!(one["ok"], true, "{one}");
    assert_eq!(std::fs::read(room.join("one.png")).unwrap(), front, "the same picture as that camera takes alone");
}

const MOVES: &str = "f = Figure('SK_A')\nf.human(tris=6000)\nf.clip('Strike').strike(at=(0, -.6, 1.2), seconds=1.2)\nf.done()\n";

#[test]
fn a_sheet_takes_moments_and_given_times() {
    let (s, room) = (Service::new(Default::default()), Room::new("takes-sheet"));
    std::fs::write(room.join("a.star"), MOVES).unwrap();
    let ask = |sheet: Value| call(&s, &room, json!({"op": "render", "path": "a.star", "of": "SK_A", "size": 48, "samples": 1, "out": "p.png", "sheet": sheet}));
    let times = |a: &Value| -> Vec<f64> { assert_eq!(a["ok"], true, "{a}"); a["cells"]["times"].as_array().unwrap_or_else(|| panic!("{a}")).iter().filter_map(Value::as_f64).collect() };
    let given = times(&ask(json!({"times": [0, 0.6, 1.0]})));
    assert_eq!(given.len(), 3, "{given:?}");
    assert!((given[1] - 0.6).abs() < 0.02, "{given:?}");
    let own = times(&ask(json!({"times": "moments", "frames": 5})));
    let rig = call(&s, &room, json!({"op": "rig", "path": "a.star", "clip": "Strike"}));
    let mut lands = Vec::new();
    fn events(v: &Value, out: &mut Vec<f64>) {
        match v {
            Value::Object(o) => { if let Some(e) = o.get("events").and_then(Value::as_array) { out.extend(e.iter().filter_map(|e| e["time"].as_f64().or(e["t"].as_f64()).or(e[0].as_f64()))) } o.values().for_each(|v| events(v, out)) }
            Value::Array(a) => a.iter().for_each(|v| events(v, out)),
            _ => {}
        }
    }
    events(&rig, &mut lands);
    assert!(!lands.is_empty(), "{rig}");
    assert!(own[0] == 0. && own.len() >= 3 && own.len() <= 5 && lands.iter().any(|l| own.iter().any(|t| (t - l).abs() < 0.05)), "where it lands, {lands:?}, is in {own:?}");
    assert!(message(&ask(json!({"times": [9]}))).contains("s long"));
}

#[test]
fn film_writes_where_it_is_told() {
    let (s, room) = (Service::new(Default::default()), Room::new("takes-film"));
    std::fs::write(room.join("a.star"), MOVES).unwrap();
    let a = call(&s, &room, json!({"op": "film", "path": "a.star", "clip": "Strike", "frames": 2, "out": "see/strike.png"}));
    assert_eq!((a["ok"].as_bool(), a["path"].as_str()), (Some(true), Some("see/strike.png")), "{a}");
    assert!(room.join("see/strike.png").is_file());
}
