//! Clips that ask more of a body than keys do: a whole body that reaches with its feet still and
//! its weight over them. What is asserted is measured here from the skin, not by the tool's own checks.

use relay_art::engine::Engine;
use relay_art::rig::motion::measure;
use relay_art::rig::{globals, Clip, Figure};
use relay_mesh::math::{add, cross, dot, len, mul, sub, V3};
use std::path::Path;
use std::sync::Arc;

const BODY: &str = r#"
f = Figure("SK_One")
f.skeleton("biped", fingers = False)
f.cap("pelvis", "spine_03", .11, .12, melt = .04)
f.cap("spine_03", "spine_05", .13, .11, melt = .04)
f.cap("neck_01", "head", .055, .05)
f.egg("head+0,-.01,.1", (.08, .1, .12))
f.cap("clavicle_l", "upperarm_l", .05, .055, both = True)
f.cap("upperarm_l", "lowerarm_l", .05, .04, both = True)
f.cap("lowerarm_l", "hand_l", .04, .03, both = True)
f.egg("hand_l+.04,0,-.04", .045, both = True)
f.cap("thigh_l", "calf_l", .08, .055, both = True)
f.cap("calf_l", "foot_l", .05, .035, both = True)
f.cap("foot_l+0,.03,-.04", "ball_l+0,-.04,.01", .033, .03, both = True)
f.grow(cell = .02, tris = 3000)
"#;

fn made(root: Option<&Path>, text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{BODY}{text}")).unwrap_or_else(|e| panic!("{e}"));
    e.figures(root, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure
}

fn skin(f: &Figure, c: &Clip) -> Vec<Vec<V3>> {
    c.frames.iter().map(|p| f.posed(p, &[])).collect()
}

/// The points of the skin that hang mostly on these bones.
fn on(f: &Figure, bones: &[&str]) -> Vec<usize> {
    (0..f.skin.len()).filter(|v| f.skin[*v].iter().filter(|(j, _)| bones.contains(&f.joints[*j as usize].name.as_str())).map(|x| x.1).sum::<f32>() > 0.95).collect()
}

/// The middle of what a closed skin holds.
fn middle(f: &Figure, at: &[V3]) -> V3 {
    let (mut sum, mut all) = ([0f32; 3], 0f32);
    for t in 0..f.mesh.faces() {
        let [a, b, c] = std::array::from_fn(|k| at[f.mesh.face_verts(t)[k] as usize]);
        let v = dot(a, cross(b, c));
        (sum, all) = (add(sum, mul(add(add(a, b), c), v / 4.)), all + v);
    }
    mul(sum, 1. / all)
}

fn place(f: &Figure, c: &str, b: &str, i: usize) -> V3 {
    globals(&f.joints, &f.clip(c).unwrap().frames[i])[f.joint(b).unwrap()].t
}

#[test]
fn a_whole_body_reaches_with_its_feet_still_and_its_weight_over_them() {
    let f = made(None, r#"
i = f.clip("Idle", 1.4)
i.pose(0, {"upperarm_l": (0, 38, 0)}, both = True)
def one(name, at, **k):
    c = f.clip(name, 1.4)
    c.use(clip = "Idle")
    c.reach("hand_r", at, start = .2, end = 1.3, fade = .45, **k)
    return c
one("Near", (-.2, -.35, 1.2), body = True)
one("Arm", (-.2, -.35, 1.2), body = False)
one("Low", (-.2, -.42, .12), body = True)
one("Far", (-.2, -.9, 1.2), body = True)
b = one("Box", (-.17, -.42, .25), body = True)
b.reach("hand_l", (.17, -.42, .25), start = .2, end = 1.3, fade = .45, body = True)
r = f.clip("Rail", 1.4)
r.use(clip = "Idle")
r.reach("hand_l", (.4, -.1, 1.0))
r.reach("hand_r", (-.4, -.7, .7), start = .2, end = 1.3, fade = .45, body = True)
k = f.clip("Kick", 1.6)
k.use(clip = "Idle")
k.reach("foot_r", (-.12, -.6, .5), start = .4, end = 1.2, fade = .4, body = True)
one("Never", (-.2, -3, 1.2), body = True)
"#);
    let feet = on(&f, &["foot_l", "foot_r", "ball_l", "ball_r"]);
    for (name, places) in [("Low", vec![("hand_r", [-0.2, -0.42, 0.12])]), ("Far", vec![("hand_r", [-0.2, -0.9, 1.2])]), ("Box", vec![("hand_r", [-0.17, -0.42, 0.25]), ("hand_l", [0.17, -0.42, 0.25])]), ("Rail", vec![("hand_r", [-0.4, -0.7, 0.7]), ("hand_l", [0.4, -0.1, 1.0])]), ("Never", vec![])] {
        let c = f.clip(name).unwrap();
        for (b, to) in places {
            let off = len(sub(place(&f, name, b, 24), to));
            assert!(off < 2e-3, "{name}: {b} is {off} m off");
        }
        let at = skin(&f, c);
        // The toes hold; a heel may come up.
        let ball = f.joint("ball_l").unwrap();
        for (i, p) in c.frames.iter().enumerate() {
            let off = len(sub(globals(&f.joints, p)[ball].t, globals(&f.joints, &c.frames[0])[ball].t));
            assert!(off < 5e-3, "{name}: the toes move {off} m by frame {i}");
        }
        let sole: Vec<V3> = feet.iter().map(|v| at[0][*v]).filter(|p| p[2] < 0.025).collect();
        let (lo, hi) = sole.iter().fold(([9f32; 2], [-9f32; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
        for (i, a) in at.iter().enumerate() {
            let m = middle(&f, a);
            assert!((0..2).all(|k| m[k] > lo[k] && m[k] < hi[k]), "{name}: its weight is at {m:?} in frame {i}, its feet from {lo:?} to {hi:?}");
        }
        let m = measure(&f, c);
        assert!(m.ok, "{name}: {:?}", m.findings);
        assert!(m.did[0]["balance_cm"].as_f64().unwrap() > 0., "{name}: {:?}", m.did);
        assert_eq!(m.findings.iter().any(|f| f.check == "reach"), name == "Never");
    }
    // What an arm can reach alone moves nothing but the arm.
    let (a, b) = (f.clip("Near").unwrap(), f.clip("Idle").unwrap());
    let arm: Vec<usize> = ["upperarm_r", "lowerarm_r", "hand_r"].iter().map(|b| f.joint(b).unwrap()).collect();
    assert!(a.frames.iter().zip(&b.frames).all(|(p, q)| (0..p.len()).all(|j| arm.contains(&j) || p[j] == q[j])));
    assert!(len(sub(place(&f, "Near", "hand_r", 24), place(&f, "Arm", "hand_r", 24))) < 1e-3);
    // A foot is lifted once the weight is off it, over the one that stays.
    let c = f.clip("Kick").unwrap();
    let left = on(&f, &["foot_l", "ball_l"]);
    let at = skin(&f, c);
    let (lo, hi) = left.iter().map(|v| at[0][*v][0]).fold((9f32, -9f32), |(l, h), x| (l.min(x), h.max(x)));
    for (i, a) in at.iter().enumerate().filter(|(i, _)| place(&f, "Kick", "foot_r", *i)[2] > place(&f, "Kick", "foot_r", 0)[2] + 0.03) {
        let m = middle(&f, a);
        assert!(m[0] > lo - 0.012 && m[0] < hi + 0.012, "kicking, its weight is at {} in frame {i}, its foot from {lo} to {hi}", m[0]);
    }
    assert!(len(sub(place(&f, "Kick", "foot_r", 24), [-0.12, -0.6, 0.5])) < 2e-3);
}

#[test]
fn a_place_near_the_end_of_an_arm_is_reached() {
    let f = made(None, r#"
s = f.at("upperarm_r")
for i, d in enumerate([.46, .48, .49, .50]):
    f.clip("D%d" % i, 1).reach("hand_r", (s[0], s[1] - d, s[2]), start = .1, end = .9, fade = .3)
"#);
    let s = globals(&f.joints, &f.rest())[f.joint("upperarm_r").unwrap()].t;
    for (i, d) in [0.46, 0.48, 0.49, 0.50].iter().enumerate() {
        let off = len(sub(place(&f, &format!("D{i}"), "hand_r", 15), [s[0], s[1] - d, s[2]]));
        assert!(off < 1e-3, "{off} m short at {d} m");
    }
}
