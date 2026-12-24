//! Clips that ask more of a body than keys do: a whole body that reaches with its feet still and
//! its weight over them. What is asserted is measured here from the skin, not by the tool's own checks.

use relay_art::engine::Engine;
use relay_art::rig::clean::{clean, Clean};
use relay_art::rig::math::{axis, norm, qmul};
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
/// and turns it by `rate` degrees to its left, a second. `edge`: how many frames a foot takes to land or leave.
fn slip(f: &Figure, c: &Clip, speed: f32, rate: f32, edge: usize) -> (f32, f32) {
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
        for w in down.windows(2 * edge + 1).filter(|w| w.iter().all(Option::is_some)) {
            worst = worst.max(w[edge].unwrap_or(0.));
        }
        assert!(down.iter().flatten().count() * 6 > down.len(), "{} hardly stands", c.name);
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
        let (worst, low) = slip(&f, get(name), m.ground_speed.unwrap(), rate, 1);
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
        let (worst, low) = slip(&f, c, 0., 0., 1);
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
        (r#"f.clip("A").walk(1.3, cycles = 3, travel = True).clean(drift = True)"#, "means to stay"),
        (r#"f.clip("A", 1).clean(loop = (2, 3))"#, "does not fit"),
        (r#"f.clip("A", 1).clean(thin = 5)"#, "a millimetre"),
    ] {
        let s = say(t);
        assert!(s.contains(says), "{t}: {s}");
    }
}

/// Numbers that look like chance and are the same each run, spread as a marker's noise is, about 0 and 1 wide.
struct Chance(u64);

impl Chance {
    fn next(&mut self) -> f32 {
        (0..12).map(|_| { self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407); (self.0 >> 40) as f32 / (1u64 << 24) as f32 }).sum::<f32>() - 6.
    }

    fn turn(&mut self, degrees: f32) -> [f32; 4] {
        let h = degrees.to_radians() / 2.;
        let v: [f32; 3] = std::array::from_fn(|_| self.next() * h);
        let l = (1. + v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt();
        [v[0] / l, v[1] / l, v[2] / l, 1. / l]
    }
}

/// How far bones are from where they truly are, on the whole and at worst, in metres.
fn miss(f: &Figure, a: &Clip, b: &Clip) -> (f32, f32) {
    let mut all = Vec::new();
    for (p, q) in a.frames.iter().zip(&b.frames) {
        let (g, h) = (globals(&f.joints, p), globals(&f.joints, q));
        all.extend(g.iter().zip(&h).map(|(x, y)| len(sub(x.t, y.t))));
    }
    ((all.iter().map(|d| d * d).sum::<f32>() / all.len() as f32).sqrt(), all.iter().copied().fold(0., f32::max))
}

#[test]
fn spoiled_motion_is_cleaned_to_near_what_it_was() {
    let f = made(None, r#"
f.clip("Walk").walk(1.3, cycles = 4, travel = True, start = True, stop = True)
h = f.clip("Hit", 2)
h.pose(0, {"upperarm_l": (0, 38, 0)}, both = True)
h.keys("upperarm_r", [(0, (0, -38, 0)), (.9, (0, -38, 0)), (1.0, (-85, 0, 0), "stop"), (1.3, (0, -38, 0))])
h.plant()
f.clip("Run").walk(4, cycles = 3, travel = True)
"#);
    let how = Clean { pops: true, jitter: 1., feet: true, drift: false, cycle: None, thin: None };
    let j = |n: &str| f.joint(n).unwrap();
    for name in ["Walk", "Hit", "Run"] {
        let truth = f.clip(name).unwrap();
        // What is clean stays as it is, a millimetre or so here and there.
        let mut c = truth.clone();
        clean(&f, &mut c, &how).unwrap();
        let (all, worst) = miss(&f, &c, truth);
        assert!(all < 1.5e-3 && worst < 0.02, "{name}, clean before: {all} {worst}");
        assert_eq!(c.did.last().unwrap()["clean"]["pops"]["mended"], 0);

        // Every bone shakes by half a degree, the body wanders under its feet, two bones leap for a
        // frame or two, a forearm is turned over for half a second.
        let (mut c, mut chance) = (truth.clone(), Chance(9));
        for (i, p) in c.frames.iter_mut().enumerate() {
            p.iter_mut().skip(1).for_each(|t| t.r = norm(qmul(t.r, chance.turn(0.5))));
            p[1].t = add(p[1].t, std::array::from_fn(|k| chance.next() * 0.001 + if k == 0 { 0.03 * (i as f32 * 0.07).sin() } else { 0. }));
            for (bone, at, by) in [("upperarm_l", 12..13, 50.), ("spine_02", 20..22, -25.), ("lowerarm_l", 25..40, 180.)] {
                if at.contains(&i) {
                    p[j(bone)].r = norm(qmul(p[j(bone)].r, axis([0.3, 0.2, 1.], f32::to_radians(by))));
                }
            }
        }
        let spoiled = c.clone();
        clean(&f, &mut c, &how).unwrap();
        let ((was, _), (all, worst)) = (miss(&f, &spoiled, truth), miss(&f, &c, truth));
        // Two of the three centimetres it wandered are still there: nothing says it did not.
        assert!(all < was * 0.62 && worst < 0.08, "{name}: {was} to {all}, {worst} at worst");
        assert!(!measure(&f, &spoiled).ok && measure(&f, &c).ok, "{name}: {:?}", measure(&f, &c).findings);
        let did = &c.did.last().unwrap()["clean"];
        assert_eq!((did["pops"]["mended"].as_u64(), did["pops"]["turned_back"].as_u64()), (Some(2), Some(1)), "{name}: {did}");
        assert!(did["jitter"]["shake_mm"][1].as_f64() < did["jitter"]["shake_mm"][0].as_f64().map(|x| x * 0.66), "{name}: {did}");
        let (slips, low) = slip(&f, &c, 0., 0., 3);
        assert!(slips < 2e-3 && low > -3e-3, "{name}: slips {slips}, {low}");
        if name == "Hit" {
            // The blow is as sharp as it was.
            let fast = |c: &Clip| c.frames.windows(2).map(|p| len(sub(globals(&f.joints, &p[0])[j("hand_r")].t, globals(&f.joints, &p[1])[j("hand_r")].t))).fold(0., f32::max);
            assert!(fast(&c) > fast(truth) * 0.9, "{} of {}", fast(&c), fast(truth));
        }
    }
}

#[test]
fn a_loop_is_cut_out_and_keys_are_left_out() {
    let f = made(None, r#"
f.clip("Take").walk(1.3, cycles = 5, travel = True, start = True, stop = True)
l = f.clip("Loop")
l.use(clip = "Take")
l.clean(loop = (.7, 1.3))
w = f.clip("Wander", 2)
w.keys("pelvis", [(0, (0, 0, 0)), (2, (0, 0, 12), "linear")])
w.keys("spine_03", [(0, (0, 0, 0)), (.5, (9, 0, 0)), (1, (0, 0, 0)), (1.5, (9, 0, 0)), (2, (0, 0, 0))])
s = f.clip("Stays")
s.use(clip = "Wander")
s.clean(drift = True, feet = False)
t = f.clip("Thin")
t.use(clip = "Take")
t.clean(jitter = 0, pops = False, feet = False, thin = .002)
"#);
    // One cycle of the walk, on the spot, at the speed it went.
    let (c, m) = (f.clip("Loop").unwrap(), measure(&f, f.clip("Loop").unwrap()));
    let cycle = (measure(&f, f.clip("Take").unwrap()).did[0]["steps"]["cycle_s"].as_f64().unwrap()) as f32;
    assert!(m.ok && c.looped && (c.length() - cycle).abs() < 0.05, "{} of {cycle}: {:?}", c.length(), m.findings);
    assert!((m.ground_speed.unwrap() - 1.3).abs() < 0.05, "{:?}", m.ground_speed);
    assert!(slip(&f, c, m.ground_speed.unwrap(), 0., 2).0 < 2e-3);
    // The wander is gone, the nodding is not.
    let (a, b) = (f.clip("Wander").unwrap(), f.clip("Stays").unwrap());
    let at = |c: &Clip, b: &str, i: usize| globals(&f.joints, &c.frames[i])[f.joint(b).unwrap()].t;
    let goes = |c: &Clip, b: &str, i: usize| len(sub(at(c, b, i), at(c, b, 0)));
    assert!(goes(a, "hand_l", 60) > 0.08 && goes(b, "hand_l", 60) < 2e-3 && goes(b, "head", 15) > 0.03, "{} {} {}", goes(a, "hand_l", 60), goes(b, "hand_l", 60), goes(b, "head", 15));
    // Fewer keys in the file, and read back it is where it was, to what was asked.
    let (a, b) = (f.clip("Take").unwrap(), f.clip("Thin").unwrap());
    let only = |n: &str| { let mut g = (*f).clone(); g.clips.retain(|c| c.name == n); relay_art::rig::glb::write(&g) };
    let (full, thin) = (only("Take"), only("Thin"));
    let keys: Vec<f64> = b.did.last().unwrap()["clean"]["thin"]["keys"].as_array().unwrap().iter().map(|k| k.as_f64().unwrap()).collect();
    assert!(keys[1] < keys[0] * 0.7 && thin.len() + 5000 < full.len(), "{keys:?}, {} of {} bytes", thin.len(), full.len());
    let back = relay_art::rig::glb::read(&thin, "SK_One").unwrap();
    let d = back.clip("Thin").unwrap();
    assert_eq!((d.fps, d.frames.len()), (a.fps, a.frames.len()));
    assert!(miss(&f, a, b).1 <= 2e-3, "{}", miss(&f, a, b).1);
    for (p, q) in b.frames.iter().zip(&d.frames) {
        let (g, h) = (globals(&f.joints, p), globals(&back.joints, q));
        for (j, x) in f.joints.iter().zip(&g) {
            let off = len(sub(x.t, h[back.joint(&j.name).unwrap()].t));
            assert!(off < 2e-4, "{} is {off} off", j.name);
        }
    }
}

fn said(f: &Figure, clip: &str) -> Vec<(&'static str, String)> {
    measure(f, f.clip(clip).unwrap()).findings.into_iter().map(|x| (x.check, x.message)).collect()
}

#[test]
fn what_one_would_see_watching_is_said() {
    let f = made(None, r#"
f.add(solid.box((.03, .03, .9), at = (0, 0, -.45)), "Steel", at = "hand_r")
i = f.clip("Idle", 2)
i.pose(0, {"upperarm_l": (0, 38, 0)}, both = True)
i.keys("spine_03", [(0, (0, 0, 0)), (1, (3, 0, 2)), (2, (0, 0, 0))])
f.clip("Statue", 2)
l = f.clip("Lean", 1.5)
l.pose(.5, {"spine_01": (-60, 0, 0), "spine_03": (-30, 0, 0), "upperarm_l": (-90, 0, 0), "upperarm_r": (-90, 0, 0)})
g = f.clip("Grab", 1.4)
g.use(clip = "Idle")
g.reach("hand_r", (-.2, -.35, 1.2), start = .2, end = 1.2, fade = .2)
g.expect("hand_r", near = (-.2, -.35, 1.2), start = .45, end = 1.0, within = .01)
g.expect("foot_l", still = True)
g.expect("hand_l", near = (.5, -.5, 1.5), start = .5)
g.expect("head", above = 2)
f.clip("Walk", loop = True).walk(1.2)
"#);
    assert_eq!(said(&f, "Idle"), vec![]);
    assert!(matches!(&said(&f, "Statue")[..], [("lifeless", _)]), "{:?}", said(&f, "Statue"));
    assert!(said(&f, "Lean").iter().any(|(c, m)| *c == "balance" && m.contains("behind")), "{:?}", said(&f, "Lean"));
    // Two of four held: the hand reaches its place and the foot stays; the other two are said.
    let g = said(&f, "Grab");
    assert_eq!(g.iter().filter(|x| x.0 == "expect").count(), 2, "{g:?}");
    assert!(g.iter().any(|(_, m)| m.starts_with("hand_l")) && g.iter().any(|(_, m)| m.starts_with("head")), "{g:?}");
    // The bar in the right hand swings through the thigh as the arms swing.
    assert!(said(&f, "Walk").iter().any(|(c, m)| *c == "held" && m.contains("thigh")), "{:?}", said(&f, "Walk"));
}

#[test]
fn what_is_held_behind_open_cloth_is_not_said_to_be_inside() {
    // A sheet with one side hangs in front of the legs and faces away from them. By which way the
    // nearest face looks, all between it and the leg is behind it, so inside; the cup hangs in air.
    let sheet = "f.add(solid.mesh([(-.35, -.3, .3), (.35, -.3, .3), (.35, -.3, 1.3), (-.35, -.3, 1.3)], [(0, 1, 2), (0, 2, 3)]).dense(.08), 'Front', bone = 'auto')\n";
    let held = |at: &str| {
        let f = made(None, &format!("{sheet}f.add(solid.box((.05, .05, .05)), 'Cup', bone = 'hand_r', at = '{at}')\nc = f.clip('Still pose', 1)\n"));
        said(&f, "Still pose").into_iter().filter(|x| x.0 == "held").collect::<Vec<_>>()
    };
    for at in ["thigh_r+0,-.2,-.2", "thigh_r+-.1,-.2,-.1", "thigh_r+0,-.26,-.2"] {
        assert!(held(at).is_empty(), "{at}: {:?}", held(at));
    }
    let leg = held("thigh_r+0,0,-.2");
    assert!(leg.iter().any(|x| x.1.contains("into the body near thigh_r")), "{leg:?}");
}
