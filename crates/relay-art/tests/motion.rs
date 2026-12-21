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

/// The most what stands of any foot goes over the ground in a frame, in metres, and the lowest any is:
/// the lowest of its skin, taken where the game would have it that moves the body on by `speed` ahead
/// and turns it by `rate` degrees to its left, a second.
fn slip(f: &Figure, c: &Clip, speed: f32, rate: f32) -> (f32, f32) {
    let (at, w) = (skin(f, c), rate.to_radians());
    let (mut worst, mut low) = (0f32, 0f32);
    for side in ["l", "r"] {
        let foot = on(f, &[&format!("foot_{side}"), &format!("ball_{side}")]);
        let down: Vec<Option<f32>> = at.windows(2).map(|p| {
            let v = foot.iter().copied().min_by(|a, b| (p[0][*a][2] + p[1][*a][2]).total_cmp(&(p[0][*b][2] + p[1][*b][2]))).unwrap();
            let (a, b) = (p[0][v], p[1][v]);
            low = low.min(a[2]);
            let mid = mul(add(a, b), 0.5);
            // A place on the ground goes back past a body that goes ahead (-Y), and round it the other way.
            let ground = [w * mid[1] / c.fps, (speed - w * mid[0]) / c.fps];
            (a[2].max(b[2]) < 0.004).then(|| (b[0] - a[0] - ground[0]).hypot(b[1] - a[1] - ground[1]))
        }).collect();
        // The frame a foot comes down or leaves in is a step.
        for i in 1..down.len().saturating_sub(1) {
            if let [Some(_), Some(d), Some(_)] = down[i - 1..=i + 1] {
                worst = worst.max(d);
            }
        }
        assert!(down.iter().flatten().count() * 4 > down.len(), "{} hardly stands", c.name);
    }
    (worst, low)
}

const ROUND: &str = r#"
i = f.clip("Idle", 1, loop = True)
i.pose(0, {"upperarm_l": (0, 38, 0)}, both = True)
f.clip("Walk", loop = True).walk(1.3)
f.clip("Curve", loop = True).walk(1.3, turn = 60)
f.clip("Run", loop = True).walk(4, turn = -35)
f.clip("Path").walk(1.3, path = [(0, -2), (1.5, -4)], start = "Idle", stop = "Idle")
f.clip("Round").walk(1.3, cycles = 3, turn = 90, travel = True)
f.clip("Start").walk(1.3, start = "Idle")
f.clip("Turn").turn(-90, stand = "Idle")
"#;

#[test]
fn steps_round_a_curve_hold_the_ground() {
    let f = made(None, ROUND);
    let get = |n: &str| f.clip(n).unwrap();
    // On the spot: what the tool says to move and turn the body by is what its feet hold still at.
    for (name, speed, side) in [("Curve", 1.3, 1f32), ("Run", 4., -1.)] {
        let m = measure(&f, get(name));
        let rate = m.turn_rate.expect(name);
        assert!((m.ground_speed.unwrap() - speed).abs() < 0.02 * speed && rate * side > 30., "{name}: {:?} {rate}", m.ground_speed);
        let turns = rate * get(name).length();
        assert!((turns - if side > 0. { 60. } else { -35. }).abs() < 1., "{name} turns {turns}");
        let (worst, low) = slip(&f, get(name), m.ground_speed.unwrap(), rate);
        assert!(worst < 2e-3 && low > -3e-3, "{name}: slips {worst}, {low}");
        // It leans into the curve, about as far as its speed asks.
        let (top, foot) = (place(&f, name, "spine_05", 0), place(&f, name, "root", 0));
        let lean = (top[0] - foot[0]).atan2(top[2]).to_degrees();
        let asked = (speed * rate.to_radians() / 9.81).atan().to_degrees();
        assert!((lean - asked).abs() < asked.abs() * 0.35 + 1.5, "{name} leans {lean}, not {asked}");
    }
    // Over the ground: the feet stay where they are, and the root goes where it is led.
    for (name, to, turned) in [("Path", Some([1.5, -4.]), None), ("Round", None, Some(90.)), ("Start", None, None), ("Turn", Some([0., 0.]), Some(-90.))] {
        let c = get(name);
        let (worst, low) = slip(&f, c, 0., 0.);
        assert!(worst < 2e-3 && low > -4e-3, "{name}: slips {worst}, {low}");
        let m = measure(&f, c);
        assert!(m.findings.is_empty(), "{name}: {:?}", m.findings);
        if let Some(to) = to {
            assert!((m.travel[0] - to[0]).hypot(m.travel[1] - to[1]) < 0.03, "{name} ends at {:?}", m.travel);
        }
        if let Some(d) = turned {
            assert!((m.root_turns.unwrap() - d).abs() < 0.5, "{name} turns {:?}", m.root_turns);
        }
    }
    // One clip leads to the next: standing, starting, walking on.
    let off = |a: &str, b: &str| {
        let (a, b) = (get(a).frames.last().unwrap(), &get(b).frames[0]);
        (1..a.len()).map(|j| { let d: f32 = (0..4).map(|k| a[j].r[k] * b[j].r[k]).sum(); 2. * d.abs().min(1.).acos().to_degrees() }).fold(0., f32::max)
    };
    assert!(off("Idle", "Start") < 1. && off("Start", "Walk") < 3. && off("Path", "Idle") < 1. && off("Turn", "Idle") < 1., "{} {} {} {}", off("Idle", "Start"), off("Start", "Walk"), off("Path", "Idle"), off("Turn", "Idle"));
}

#[test]
fn a_heading_is_given_to_the_root() {
    let f = made(None, r#"
f.clip("Turn").turn(120)
a = f.clip("Body", 1)
a.keys("pelvis", [(0, (0, 0, 0)), (1, (0, 0, 90))])
b = f.clip("Root", 1)
b.use(clip = "Body")
b.root_motion(turn = True)
c = f.clip("Still", 1)
c.use(clip = "Body")
c.in_place(turn = True)
"#);
    let turn = |n: &str| measure(&f, f.clip(n).unwrap()).root_turns.unwrap_or(0.);
    assert!((turn("Root") - 90.).abs() < 4. && turn("Still") == 0. && turn("Body") == 0., "{} {}", turn("Root"), turn("Still"));
    // The body is where it was: only what carries it is not. Taken out, it faces ahead throughout.
    for i in [0, 10, 20, 30] {
        let [a, b, c] = ["Body", "Root", "Still"].map(|n| place(&f, n, "hand_l", i));
        assert!(len(sub(a, b)) < 1e-4, "{a:?} {b:?}");
        assert!(c[1].abs() < 0.12 && c[0] > 0.2, "{c:?}");
    }
}

#[test]
fn steps_that_cannot_be_are_said_to() {
    let e = Engine::default();
    let say = |t: &str| e.recipe("t.star", &format!("{BODY}{t}")).map_err(|e| e.to_string()).and_then(|r| e.figures(None, &r, &[]).map_err(|e| e.to_string())).err().unwrap_or_default();
    for (t, says) in [
        (r#"f.clip("A").walk(1.3, turn = 200)"#, "degrees while a foot stands"),
        (r#"f.clip("A").walk(1.3, path = [(0, -1)], cycles = 2)"#, "leave out `cycles`"),
        (r#"f.clip("A").walk(1.3, path = [])"#, "path"),
        (r#"f.clip("A").walk(1.3, start = "Idl")"#, "Idl"),
        (r#"f.clip("A").turn(0)"#, "1 to 720"),
    ] {
        let s = say(t);
        assert!(s.contains(says), "{t}: {s}");
    }
}
