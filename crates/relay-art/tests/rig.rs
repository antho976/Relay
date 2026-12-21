//! The calls on things that move, over a small body made here: a trunk, two legs and an arm.

use relay_art::rig::math::{axis, qmul, Trs};
use relay_art::rig::{glb, hang, motion, Clip, Figure, Joint};
use relay_art::service::Service;
use relay_mesh::{Data, Domain, Mesh};
use serde_json::{json, Value};
use std::path::PathBuf;
use std::sync::Arc;

/// Boxes on bones: what a body is to a check.
fn body() -> Figure {
    let j = |name: &str, parent, t| Joint { name: name.into(), parent, rest: Trs::at(t) };
    let joints = vec![
        j("root", None, [0.; 3]),
        j("pelvis", Some(0), [0., 0., 1.]),
        j("thigh_l", Some(1), [0.1, 0., 0.]),
        j("calf_l", Some(2), [0., 0., -0.5]),
        j("foot_l", Some(3), [0., 0., -0.45]),
        j("thigh_r", Some(1), [-0.1, 0., 0.]),
        j("calf_r", Some(5), [0., 0., -0.5]),
        j("foot_r", Some(6), [0., 0., -0.45]),
    ];
    let boxes: [(u16, [f32; 3], [f32; 3]); 7] = [(1, [-0.2, -0.12, 1.], [0.2, 0.12, 1.7]), (2, [0.05, -0.05, 0.5], [0.15, 0.05, 0.95]), (5, [-0.15, -0.05, 0.5], [-0.05, 0.05, 0.95]), (3, [0.05, -0.05, 0.05], [0.15, 0.05, 0.5]), (6, [-0.15, -0.05, 0.05], [-0.05, 0.05, 0.5]), (4, [0.05, -0.2, 0.], [0.15, 0.06, 0.05]), (7, [-0.15, -0.2, 0.], [-0.05, 0.06, 0.05])];
    let (mut at, mut tris, mut skin) = (Vec::new(), Vec::new(), Vec::new());
    for (bone, a, b) in boxes {
        let k = at.len() as u32;
        for i in 0..8 {
            at.push([if i & 1 == 0 { a[0] } else { b[0] }, if i & 2 == 0 { a[1] } else { b[1] }, if i & 4 == 0 { a[2] } else { b[2] }]);
            skin.push(hang(vec![(bone, 1.)]));
        }
        for [p, q, r, s] in [[0u32, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]] {
            tris.extend([[k + p, k + q, k + r], [k + p, k + r, k + s]]);
        }
    }
    let mut mesh = Mesh::from_triangles(at, &tris);
    let n = (0..mesh.faces()).flat_map(|f| [mesh.face_normal(f); 3]).collect();
    mesh.set_layer("normal", Domain::Corner, Data::V3(Arc::new(n)));
    mesh.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0.; 2]; mesh.corners()])));
    mesh.set_layer("mat", Domain::Face, Data::U32(Arc::new(vec![0; mesh.faces()])));
    Figure { name: "SK_Body".into(), joints, mesh, skin, mats: vec!["Skin".into()], ..Default::default() }
}

fn clip(f: &Figure, name: &str, n: usize, set: impl Fn(usize, &mut Vec<Trs>)) -> Clip {
    let frames = (0..n).map(|i| { let mut p = f.rest(); set(i, &mut p); p }).collect();
    Clip { name: name.into(), fps: 30., looped: false, frames, morphs: Vec::new(), notes: Vec::new() }
}

fn faults(f: &Figure, c: &Clip) -> Vec<&'static str> {
    motion::measure(f, c).findings.iter().map(|f| f.check).collect()
}

#[test]
fn a_clip_is_measured() {
    let f = body();
    assert_eq!(faults(&f, &clip(&f, "Still", 30, |_, _| {})), Vec::<&str>::new());
    // Both feet drawn half a metre along the floor by the pelvis, and one that sinks.
    let slid = clip(&f, "Push", 31, |i, p| if i > 10 { p[1].t[1] -= 0.02 * (i - 10) as f32 });
    let m = motion::measure(&f, &slid);
    assert!(m.findings.iter().filter(|f| f.check == "slide").count() == 2 && (m.feet[0].slide_cm - 40.).abs() < 3., "{m:?}");
    assert!(faults(&f, &clip(&f, "Sink", 20, |i, p| p[1].t[2] -= 0.005 * i as f32)).contains(&"ground"));
    // A knee thrown the other way half through, and a joint that jumps.
    let knee = |d: f64| axis([1., 0., 0.], d.to_radians() as f32);
    let both = clip(&f, "Kick", 60, |i, p| p[3].r = knee((i as f64 / 9.).sin() * 50.));
    assert!(faults(&f, &both).contains(&"hinge"));
    let jump = clip(&f, "Snap", 30, |i, p| if i > 15 { p[2].r = qmul(knee(40.), p[2].r) });
    assert!(faults(&f, &jump).contains(&"jump"));
    // A walk on the spot, feet going back at 1.2 m/s while they stand, is no slide: it is the speed.
    let walk = clip(&f, "Walk", 41, |i, p| for (leg, off) in [(2, 0), (5, 20)] {
        let k = (i + off) % 40;
        let (y, z) = if k < 20 { (-0.4 + 0.04 * k as f32, 0.) } else { (0.4 - 0.04 * (k - 20) as f32, 0.12) };
        p[leg].t[1] = y;
        p[leg].t[2] = z;
    });
    let m = motion::measure(&f, &walk);
    assert!((m.ground_speed.unwrap() - 1.2).abs() < 0.05 && !m.findings.iter().any(|f| f.check == "slide"), "{m:?}");
}

#[test]
fn a_rig_is_checked() {
    let checks = |f: &Figure| relay_art::rig::check::check(f).iter().map(|f| f.check).collect::<Vec<_>>();
    let f = body();
    assert_eq!(checks(&f), Vec::<&str>::new());
    let mut bad = body();
    bad.joints[5].rest.t[0] = -0.2;
    bad.joints[4].name = "left foot".into();
    bad.joints[2].rest.s = [1.1; 3];
    let c = checks(&bad);
    assert!(c.contains(&"sides") && c.contains(&"name") && c.contains(&"scale"), "{c:?}");
    // Skin on the pelvis held by a foot.
    let mut bad = body();
    (0..8).for_each(|v| bad.skin[v] = hang(vec![(4, 1.)]));
    assert!(checks(&bad).contains(&"weights"));
    let turned = body().turned(180., 1.);
    let left = relay_art::rig::globals(&turned.joints, &turned.rest())[2].t;
    assert!((left[0] + 0.1).abs() < 1e-5 && left[1].abs() < 1e-5, "{left:?}");
}

fn call(s: &Service, root: &std::path::Path, mut req: Value) -> Value {
    req["root"] = json!(root.to_string_lossy());
    s.handle(&req)
}

#[test]
fn files_are_read_filmed_and_converted() {
    let root = std::env::temp_dir().join(format!("relay-art-rig-{}", std::process::id()));
    std::fs::create_dir_all(&root).unwrap();
    let root: PathBuf = root.canonicalize().unwrap();
    let mut f = body();
    let c = clip(&f, "Wave", 31, |i, p| p[2].r = axis([1., 0., 0.], (i as f32).to_radians()));
    f.clips.push(c);
    std::fs::write(root.join("body.glb"), glb::write(&f)).unwrap();
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "check", "path": "body.glb"}));
    assert!(a["bones"] == 8 && a["rig_ok"] == true && a["clips"][0]["clip"] == "Wave", "{a}");
    let a = call(&s, &root, json!({"op": "rig", "path": "body.glb", "clip": "Wave", "bones": ["foot_l"], "times": [0, 1], "contacts": [{"a": "foot_l", "b": "foot_r+0.2,0,0", "within": 0.01}]}));
    assert!(a["track"]["at"][1]["foot_l"][1].as_f64().unwrap().abs() > 0.4 && a["track"]["contacts"][0]["ok"] == false && a["track"]["contacts"][0]["nearest_cm"] == 0., "{a}");
    let a = call(&s, &root, json!({"op": "film", "path": "body.glb", "frames": 4, "paint": "bones", "size": 128}));
    assert_eq!(a["ok"], true, "{a}");
    assert_eq!(&std::fs::read(root.join(a["path"].as_str().unwrap())).unwrap()[1..4], b"PNG");
    let a = call(&s, &root, json!({"op": "convert", "path": "body.glb", "out": "out/small.glb", "scale": 0.5, "turn": 90}));
    assert!(a["ok"] == true && (a["max"][2].as_f64().unwrap() - 0.85).abs() < 1e-3, "{a}");
    for (bad, why) in [(json!({"op": "convert", "path": "body.glb", "out": "../x.glb"}), "outside"), (json!({"op": "rig", "path": "body.glb", "clip": "Wav"}), "Wave"), (json!({"op": "film", "path": "/etc/passwd.glb"}), "outside")] {
        let a = call(&s, &root, bad);
        assert!(a["ok"] == false && a.to_string().contains(why), "{a}");
    }
}
