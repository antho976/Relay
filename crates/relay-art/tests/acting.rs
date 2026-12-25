//! Hands that hold what they are told to, and bodies that act: what a game and an animator would hold them to.

use relay_art::check::Severity;
use relay_art::engine::Engine;
use relay_art::rig::acting::{BLOCKS, DODGES, FALLS, GESTURES, STRIKES};
use relay_art::rig::motion::measure;
use relay_art::rig::{globals, Clip, Figure};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, mul, cross, dot, len, sub, unit, V3};
use std::sync::Arc;

const SWORD: &str = r#"
f = Figure("SK_A")
f.human(masc=.8, muscle=.6, tris=6000)
f.socket("grip_r", "hand_r")
f.add(solid.cyl(.014, .2).join(solid.box((.03, .2, .03), at=(0, 0, .1))).join(solid.box((.02, .05, .85), at=(0, 0, .52))), "Steel", at="grip_r")
f.grip("hand_r")
f.done()
"#;
const BARE: &str = "f = Figure('SK_A')\nf.human(masc=.8, tris=6000)\nf.done()\n";

fn figures(text: &str) -> Vec<Arc<Figure>> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().map(|m| m.figure).collect()
}
fn one(text: &str) -> Arc<Figure> { figures(text).remove(0) }
fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}
fn clip<'a>(f: &'a Figure, name: &str) -> &'a Clip { f.clips.iter().find(|c| c.name == name).unwrap() }
fn bone(f: &Figure, name: &str) -> usize { f.joints.iter().position(|j| j.name == name).unwrap() }
fn at(f: &Figure, c: &Clip, t: f32, name: &str) -> V3 { globals(&f.joints, &c.at(t))[bone(f, name)].t }
fn hit(c: &Clip) -> f32 { let e = c.events.iter().find(|e| e.name == "hit").unwrap(); e.t + 0.03 }

/// The surface of what hangs on a bone, in a pose.
fn thing(f: &Figure, pose: &[relay_art::rig::math::Trs], on: &str) -> Bvh {
    let (p, j) = (f.posed(pose, &[]), bone(f, on) as u16);
    let tris = f.mesh.corner_verts.chunks(3).filter(|c| c.iter().all(|v| f.skin[*v as usize][0].0 as usize == j as usize)).map(|c| [0, 1, 2].map(|i| p[c[i] as usize])).collect();
    Bvh::new(tris)
}

/// How near the skin of each finger comes to a thing, and how deep any of it goes in.
fn fingers(f: &Figure, pose: &[relay_art::rig::math::Trs], side: &str, on: &str) -> (Vec<f32>, f32) {
    let (p, b) = (f.posed(pose, &[]), thing(f, pose, on));
    let mut deep = 0f32;
    let near = ["thumb", "index", "middle", "ring", "pinky"].iter().map(|n| {
        let of = |j: usize| { let x = &f.joints[j].name; x.starts_with(n) && x.ends_with(side) };
        p.iter().zip(&f.skin).filter(|(_, h)| of(h[0].0 as usize) && h[0].1 > 0.6).filter_map(|(p, _)| {
            let (d, at, t) = b.nearest(*p, 0.2)?;
            let [x, y, z] = b.triangles()[t as usize];
            let out = unit(cross(sub(y, x), sub(z, x)));
            let way = sub(*p, at);
            // Inside, straight under a face and not off an edge.
            if dot(way, out) < -0.9 * d { deep = deep.max(d) }
            Some(d)
        }).fold(1f32, f32::min)
    }).collect();
    (near, deep)
}

#[test]
fn what_is_in_a_slim_handle_is_known_however_it_lies() {
    use relay_art::rig::math::{axis, norm, qmul, turn};
    let (n, round, half) = (48u32, 0.014f32, 0.1f32);
    let at = |i: u32, z: f32| { let a = i as f32 / n as f32 * std::f32::consts::TAU; [round * a.cos(), round * a.sin(), z] };
    let mut pts: Vec<V3> = (0..n).flat_map(|i| [at(i, -half), at(i, half)]).collect();
    pts.extend([[0., 0., -half], [0., 0., half]]);
    let tris: Vec<[u32; 3]> = (0..n).flat_map(|i| { let (a, b) = (2 * i, 2 * ((i + 1) % n)); [[a, b, b + 1], [a, b + 1, a + 1], [2 * n, b, a], [2 * n + 1, a + 1, b + 1]] }).collect();
    for k in 0..60 {
        let q = norm(qmul(axis([1., 0., 0.], k as f32 * 0.7), axis([0., 0.6, 0.8], k as f32 * 1.19)));
        let t = relay_art::rig::grip::Thing::new(&relay_mesh::Mesh::from_triangles(pts.iter().map(|p| turn(q, *p)).collect(), &tris)).unwrap();
        for i in 0..24 {
            let (a, z) = (i as f32 * 0.55, -0.05 + i as f32 * 0.004);
            for (r, want) in [(0.010, -0.004), (0.018, 0.004)] {
                let d = t.far(turn(q, [r * a.cos(), r * a.sin(), z]), 0.03).unwrap();
                assert!((d - want).abs() < 2e-4, "turned {k}: {r} from its middle is told to be {d} off its face");
            }
        }
    }
}

#[test]
fn a_hand_closes_on_what_it_holds_and_keeps_it() {
    let f = one(&format!("{SWORD}f.clip('Idle', loop=True).idle(2)\nf.clip('Walk', loop=True).walk(1.4)\nf.clip('Cut').strike('slash')\n"));
    let c = clip(&f, "Idle");
    let (near, deep) = fingers(&f, &c.frames[0], "_r", "grip_r");
    // The thumb may lie on the finger beside it.
    assert!(near[0] < 0.012 && near[1..].iter().all(|d| *d < 0.003), "a finger floats: {near:?}");
    assert!(deep < 0.0025, "a finger is {deep} m in it");
    // The same hold in every clip, and it goes with the hand.
    let hold = |c: &Clip, i: usize| { let g = globals(&f.joints, &c.frames[i]); g[bone(&f, "grip_r")].from(&g[bone(&f, "hand_r")]).t };
    let was = hold(c, 0);
    for c in &f.clips { for i in 0..c.frames.len() { assert!(len(sub(hold(c, i), was)) < 1e-4, "{} {i}", c.name) } }
}

#[test]
fn a_cup_is_taken_carried_and_put_down() {
    let f = one(&format!(r#"{BARE}
c = f.clip("Cup")
c.scene({{"table": solid.box((1.1, .5, .04), at=(0, -.62, .78)), "cup": solid.cyl(.036, .1, at=(-.14, -.55, .85))}})
c.grip("hand_r", "cup", start=.8, end=2.4, to=[(1.5, (-.05, -.42, 1.2)), (2.2, (.05, -.55, .85))])
"#));
    let c = clip(&f, "Cup");
    assert!(measure(&f, c).findings.is_empty(), "{:?}", measure(&f, c).findings);
    let hand = |t: f32| at(&f, c, t, "hand_r");
    // It rises with the cup, and is well away again at the end.
    assert!(hand(1.5)[2] > hand(0.85)[2] + 0.25 && len(sub(hand(c.length()), hand(2.2))) > 0.1);
    let away = |name: &str| c.events.iter().any(|e| e.name == name);
    assert!(away("hold_cup"), "{:?}", c.events);
}

#[test]
fn two_hands_stay_on_one_sword() {
    let f = one(r#"
f = Figure("SK_A")
f.human(masc=.8, muscle=.6, tris=6000)
f.socket("grip_r", "hand_r")
f.add(solid.cyl(.015, .34).join(solid.box((.02, .05, 1.0), at=(0, 0, .68))), "Steel", at="grip_r")
f.grip("hand_r")
f.grip("hand_l", "grip_r")
f.done()
f.clip("Idle", loop=True).idle(2)
f.clip("Cut").strike("slash")
"#);
    for c in &f.clips {
        for i in (0..c.frames.len()).step_by(6) {
            let (near, _) = fingers(&f, &c.frames[i], "_l", "grip_r");
            assert!(near.iter().filter(|d| **d < 0.012).count() >= 4, "{} {i}: {near:?}", c.name);
        }
    }
}

#[test]
fn a_blow_hits_the_place_it_is_told() {
    let places: [V3; 5] = [[0., -1.2, 1.2], [0., -1.8, 1.5], [0.3, -1.4, 1.0], [-0.3, -1.5, 1.3], [0., -1.5, 0.7]];
    let mut text = String::from(SWORD);
    let kinds = ["slash", "backhand", "overhead", "thrust", "rising"];
    for k in kinds { for (i, p) in places.iter().enumerate() { text += &format!("f.clip('{k}{i}').strike('{k}', at=({}, {}, {}))\n", p[0], p[1], p[2]) } }
    let f = one(&text);
    for k in kinds { for (i, p) in places.iter().enumerate() {
        let c = clip(&f, &format!("{k}{i}"));
        let (from, to) = (((hit(c) - 0.07) * c.fps) as usize, ((hit(c) + 0.07) * c.fps) as usize);
        // Between frames too: the point of a blade goes half a metre in one.
        let near = (from * 12..to * 12).map(|q| thing(&f, &c.at(q as f32 / 12. / c.fps), "grip_r").nearest(*p, 2.).unwrap().0).fold(9f32, f32::min);
        assert!(near < 0.065, "{k} at {p:?} passes {near} m from it");
        let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| x.severity == Severity::Error).collect();
        assert!(bad.is_empty(), "{k} at {p:?}: {bad:?}");
    } }
}

#[test]
fn every_act_is_clean() {
    let mut text = String::from(BARE);
    let mut n = 0;
    for (call, kinds) in [("strike", &STRIKES[..]), ("block", &BLOCKS), ("dodge", &DODGES), ("fall", &FALLS), ("gesture", &GESTURES)] {
        for k in kinds { text += &format!("f.clip('{call}_{k}').{call}('{k}')\n"); n += 1 }
    }
    let f = one(&text);
    assert_eq!(f.clips.len(), n);
    let mut warned = Vec::new();
    for c in &f.clips {
        let found = measure(&f, c).findings;
        assert!(found.iter().all(|x| x.severity != Severity::Error), "{}: {found:?}", c.name);
        warned.extend(found.into_iter().map(|x| format!("{}: {}", c.name, x.message)));
    }
    assert!(warned.len() <= 2, "{warned:?}");
}

#[test]
fn an_act_begins_with_the_feet_where_the_clip_before_it_left_them() {
    let f = one("f = Figure('SK_A')\nf.human(masc=.8, tris=7000)\nf.done()\nf.clip('WalkJab').walk(1.3, cycles=2, start=True, stop=True).strike('jab')\nf.clip('WalkWave').walk(1.3, cycles=2, start=True, stop=True).gesture('wave')\n");
    for c in &f.clips {
        let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| ["slide", "ground"].contains(&x.check)).collect();
        assert!(bad.is_empty(), "{}: {bad:?}", c.name);
    }
}

#[test]
fn an_idle_loops_and_no_two_are_alike() {
    let text = format!("{BARE}f.clip('A', loop=True).idle(4, seed=1)\nf.clip('B', loop=True).idle(4, seed=2)\nf.clip('C', loop=True).idle(4, seed=1)\n");
    let f = one(&text);
    let (a, b, c) = (clip(&f, "A"), clip(&f, "B"), clip(&f, "C"));
    let off = |x: &Clip, i: usize, y: &Clip, j: usize| globals(&f.joints, &x.frames[i]).iter().zip(&globals(&f.joints, &y.frames[j])).map(|(a, b)| len(sub(a.t, b.t))).fold(0f32, f32::max);
    assert!(off(a, 0, a, a.frames.len() - 1) < 1e-3);
    assert_eq!(a.frames, c.frames);
    assert!((0..a.frames.len()).map(|i| off(a, i, b, i)).fold(0f32, f32::max) > 0.01);
    // It is alive: no two frames in a row are the same, and its feet are.
    assert!((1..a.frames.len()).all(|i| off(a, i - 1, a, i) > 1e-6));
    // On one thread as on many.
    let alone = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| one(&text));
    assert!(alone.clips.iter().zip(&f.clips).all(|(a, b)| a.frames == b.frames));
}

#[test]
fn a_jump_falls_as_things_fall() {
    let f = one(&format!("{BARE}f.clip('Jump').jump(high=.6)\n"));
    let c = clip(&f, "Jump");
    let when = |n: &str| c.events.iter().find(|e| e.name == n).unwrap().t;
    let (up, down) = (when("takeoff"), when("land"));
    assert!(((down - up) as f64 - 2. * (2f64 * 0.6 / 9.81).sqrt()).abs() < 0.03, "{up} {down}");
    let z = |t: f32| at(&f, c, t, "pelvis")[2];
    let (t, h) = ((up + down) / 2., 0.12);
    let pull = (z(t - h) - 2. * z(t) + z(t + h)) / (h * h);
    assert!((-13. ..-7.).contains(&pull), "{pull}");
}

#[test]
fn a_set_is_in_step_and_says_how_fast_each_goes() {
    let f = one(&format!("{BARE}f.locomotion(walk=1.4, run=4, ways=4)\n"));
    let (_, at) = &f.blend[0];
    let names: Vec<&str> = f.clips.iter().map(|c| c.name.as_str()).collect();
    assert!(["Idle", "Walk", "Run", "Walk_L", "Run_B", "Walk_Start", "Run_Stop", "Turn_L90", "Jump_Start", "Jump_Loop", "Jump_Land"].iter().all(|n| names.contains(n)), "{names:?}");
    for s in at.iter().filter(|s| s.speed > 0.) {
        let c = clip(&f, &s.clip);
        let steps = relay_art::rig::watch::events(&f, c);
        let first = steps.iter().filter(|e| e.name == "footstep").min_by(|a, b| a.t.total_cmp(&b.t)).unwrap();
        assert!(first.t < 0.05 && first.bone.as_deref() == Some("foot_l"), "{}: {first:?}", s.clip);
        let own = measure(&f, c).ground_speed.unwrap_or_else(|| panic!("{} goes nowhere", s.clip));
        assert!((own - s.speed as f32).abs() < 0.12 * own, "{} {own} {}", s.clip, s.speed);
    }
    for c in &f.clips { let bad = measure(&f, c).findings; assert!(bad.is_empty(), "{}: {bad:?}", c.name) }
}

#[test]
fn what_an_eye_would_see_is_said() {
    let f = one(&format!(r#"{BARE}
f.clip("Guard", loop=True).idle(2)
f.clip("Good").strike("punch")
f.clip("Bad", .6).keys("upperarm_r", [(0, (0, 0, 0)), (.25, (0, 0, 0)), (.33, (-80, 0, 0)), (.6, (-80, 0, 0))])
f.clip("Walk", loop=True).walk(1.4)
f.clip("Run", loop=True).walk(4)
f.clip("Jog", loop=True).blend("Walk", "Run", .5)
f.clip("Stop").strike("punch").beat(stop=.1)
f.clip("Led").strike("slash").then("Guard")
"#));
    let says = |n: &str| measure(&f, clip(&f, n)).findings.iter().map(|x| x.check).collect::<Vec<_>>();
    for n in ["Good", "Jog", "Stop", "Led"] { assert!(says(n).is_empty(), "{n}: {:?}", says(n)) }
    let bad = says("Bad");
    assert!(bad.iter().any(|c| ["anticipation", "weight", "line"].contains(c)), "{bad:?}");
    // A stop at the hit makes it longer by as much, and the hit is where it was.
    let (a, b) = (clip(&f, "Good"), clip(&f, "Stop"));
    assert!((b.length() - a.length() - 0.092).abs() < 0.05 && (hit(a) - hit(b)).abs() < 0.03);
}

/// A blade goes through a leg between its two ends, where it has no corner.
#[test]
fn a_blade_through_a_leg_is_said() {
    let f = one(&format!("{SWORD}f.clip('Through', 1).keys('hand_r', [(0, (0, 0, 100)), (1, (0, 0, 100))])\nf.clip('Off', 1).keys('hand_r', [(0, (0, 0, 0)), (1, (0, 0, 0))])\n"));
    let says = |n: &str| measure(&f, clip(&f, n)).findings.iter().filter(|x| x.check == "held").map(|x| x.message.clone()).collect::<Vec<_>>();
    assert!(says("Through").iter().any(|m| m.contains("thigh") || m.contains("pelvis")), "{:?}", says("Through"));
    assert!(says("Off").is_empty(), "{:?}", says("Off"));
}

#[test]
fn a_wolf_bites_and_a_person_does_not() {
    let wolf = r#"
f = Figure("SK_Wolf")
f.skeleton("quadruped", tail=4)
f.cap("pelvis", "spine_02", .10, .12)
f.cap("spine_02", "neck_01", .13, .09)
f.cap("neck_01", "head", .075, .065)
f.egg("head+0,-.06,0", (.06, .12, .06))
f.cap("foreleg_upper_l", "foreleg_lower_l", .05, .035, both=True)
f.cap("foreleg_lower_l", "forefoot_l", .035, .025, both=True)
f.cap("forefoot_l", "foretoe_l", .028, .026, both=True)
f.cap("thigh_l", "calf_l", .07, .04, both=True)
f.cap("calf_l", "foot_l", .04, .025, both=True)
f.cap("foot_l", "ball_l", .028, .026, both=True)
f.grow(cell=.02, tris=3000)
f.done()
"#;
    let f = one(&format!("{wolf}f.clip('Idle', loop=True).idle(3)\nf.clip('Bite').strike('bite')\nf.clip('Gallop', loop=True).walk(8)\nf.clip('Howl').gesture('howl')\n"));
    for c in &f.clips { let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| x.severity == Severity::Error).collect(); assert!(bad.is_empty(), "{}: {bad:?}", c.name) }
    assert!(fault(&format!("{wolf}f.clip('A').strike('thrust')\n")).contains("two legs"));
    assert!(fault(&format!("{BARE}f.clip('A').strike('bite')\n")).contains("four legs"));
}

#[test]
fn odd_things_are_errors_that_say_what_to_do_or_work() {
    for (text, says) in [
        (format!("{BARE}f.clip('A').strike('slosh')\n"), "slash"),
        (format!("{BARE}f.clip('A').gesture('wav')\n"), "wave"),
        (format!("{BARE}f.clip('A').strike('slash', at=(0, float('nan'), 1))\n"), ""),
        (format!("{BARE}f.clip('A').jump(high=float('nan'))\n"), ""),
        (format!("{BARE}f.clip('A').idle(-3)\n"), ""),
        (format!("{BARE}f.clip('A').grip('hand_r', 'cup', start=1)\n"), "cup"),
        (format!("{BARE}f.clip('A').blend('B', 'C', .5)\n"), "B"),
        ("f = Figure('SK_A')\nf.human(tris=6000)\nf.grip('hand_r')\nf.done()\n".into(), "hand_r"),
        ("f = Figure('SK_A')\nf.human(tris=6000)\nf.hand('hand_r', 'fits')\nf.done()\n".into(), "fist"),
        ("f = Figure('SK_X')\nf.bone('root')\nf.clip('A').idle(2)\n".into(), "thigh_l"),
    ] {
        let e = fault(&text);
        assert!(e.contains(says) && !e.contains("fault in relay-art"), "{e}\nwanted: {says}");
    }
    // Far off, underfoot, hardly any time, a mouse and a giant.
    for h in ["1.7", ".35", "9"] {
        let f = one(&format!("f = Figure('SK_A')\nf.human(height={h}, tris=4000)\nf.done()\nf.clip('A').strike('punch', at=(0, -500, 1))\nf.clip('B').strike('slash', at=(0, 0, 0))\nf.clip('C').strike('kick', at=(0, -.01, 90))\nf.clip('D').idle(.05)\nf.clip('E').jump(high=.001)\nf.clip('F').dodge('roll', far=0)\nf.clip('G').hurt('left', power=9)\n"));
        for c in &f.clips { assert!(c.frames.iter().flatten().all(|t| t.t.iter().chain(&t.r).all(|x| x.is_finite())), "{h} {}", c.name) }
    }
}

/// Square metres of silk out behind her weigh nothing: she does not fall over for a veil.
#[test]
fn a_veil_in_the_wind_does_not_pull_her_over() {
    let said = |more: &str| {
        let f = one(&format!("f = Figure(\"SK_A\")\nf.human(tris=6000)\n{more}f.done()\nf.clip(\"Stand\", loop=True).idle(3)\n"));
        measure(&f, &f.clips[0]).findings.into_iter().filter(|x| x.check == "balance").map(|x| x.message).collect::<Vec<_>>()
    };
    let sheet = |t: f64| format!("f.add(solid.box((2, {t}, 1.6), at=(0, .9, .9)), \"Veil\", bone=\"spine_05\")\n");
    assert!(said(&sheet(0.0015)).is_empty(), "{:?}", said(&sheet(0.0015)));
    assert!(!said(&sheet(0.3)).is_empty(), "and a wall on her back does pull her over");
}

/// The lames of a gauntlet's fingers have bones under the hand, as a socket is: the sword is held and not they, and a thing that no
/// finger reaches is refused.
#[test]
fn a_gauntlet_closes_on_the_sword_and_not_on_itself() {
    let of = |at: &str| {
        let e = Engine::default();
        let src = format!("f = Figure('SK_A')\nf.human(tris=6000)\nf.armor(['gauntlet', 'fingers'], 'Steel')\nf.socket('grip_r', 'hand_r')\nf.add(solid.cyl(.014, .5), 'Hilt', at='grip_r')\nf.grip('hand_r'{at})\nf.done()\n");
        let r = e.recipe("t.star", &src).unwrap_or_else(|e| panic!("{e}"));
        e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
    };
    let wrong = |f: &Figure| { let mut out = Vec::new(); relay_art::rig::holds::check(f, &mut out); out };
    let f = of("");
    let on = f.holds[0].on.as_ref().unwrap();
    assert_eq!(on.name, "grip_r");
    assert!(on.grip.missed(1.).is_none() && wrong(&f).is_empty(), "{:?}", wrong(&f).iter().map(|w| &w.message).collect::<Vec<_>>());
    // Its glove touches the hilt, and it lies in the hand as the figure is made.
    let of_mat = |m: &str| { let k = f.mats.iter().position(|x| x == m).unwrap() as u32; let mats = f.mesh.u32s("mat").unwrap(); (0..f.mesh.faces()).filter(|t| mats[*t] == k).flat_map(|t| f.mesh.face_verts(t).iter().map(|v| f.mesh.positions[*v as usize]).collect::<Vec<_>>()).collect::<Vec<_>>() };
    let hilt = of_mat("Hilt");
    let wrist = globals(&f.joints, &f.rest())[bone(&f, "hand_r")].t;
    let half = |far: bool| { let own: Vec<&V3> = hilt.iter().filter(|p| (len(sub(**p, hilt[0])) > 0.25) == far).collect(); mul(own.iter().fold([0.; 3], |s, p| add(s, **p)), 1. / own.len() as f32) };
    let (a, b) = (half(false), half(true));
    let x = dot(sub(wrist, a), sub(b, a)) / dot(sub(b, a), sub(b, a));
    assert!((0.2..0.8).contains(&x) && len(sub(add(a, mul(sub(b, a), x)), wrist)) < 0.11, "it is beside the hand");
    // A place past its end is taken for its end, and held there.
    let far = of(", at=(0, 0, .6)");
    assert!(far.holds[0].on.as_ref().unwrap().grip.missed(1.).is_none(), "{:?}", wrong(&far).iter().map(|w| &w.message).collect::<Vec<_>>());
    // What no digit comes near is not held, and that is an error.
    let mut off = relay_art::rig::Figure::clone(&f);
    let mut hold = relay_art::rig::holds::Hold::clone(&off.holds[0]);
    hold.on.as_mut().unwrap().grip.off.iter_mut().for_each(|o| *o = Some([0.03, 0.]));
    off.holds[0] = std::sync::Arc::new(hold);
    let said = wrong(&off);
    assert!(said.iter().any(|w| w.message.contains("holds nothing") && matches!(w.severity, relay_art::check::Severity::Error)), "{:?}", said.iter().map(|w| &w.message).collect::<Vec<_>>());
}

/// A sword is put on a socket by its guard, which is its origin, and is gripped below that: in a fist, bare or in a gauntlet, none of
/// which is in the guard.
#[test]
fn a_sword_is_held_by_its_handle() {
    let e = Engine::default();
    for (kind, worn) in [("longsword", ""), ("dagger", ""), ("arming", "f.armor(['gauntlet', 'fingers'], 'Steel')\n")] {
        let r = e.recipe("t.star", &format!("f = Figure('SK_A')\nf.human(tris=6000)\n{worn}f.socket('grip_r', 'hand_r')\nf.add(forge.sword('{kind}'), at='grip_r')\nf.grip('hand_r')\nf.done()\n")).unwrap_or_else(|e| panic!("{e}"));
        let f = e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure;
        let on = f.holds[0].on.as_ref().unwrap();
        assert_eq!(on.grip.kind, relay_art::rig::grip::Kind::Power, "{kind}");
        assert!(on.grip.wrong(1.).is_none(), "{kind}: {:?}", on.grip.wrong(1.));
        let (rest, g) = (globals(&f.joints, &f.rest()), globals(&f.joints, &relay_art::rig::holds::standing(&f)));
        let (socket, hand) = (bone(&f, "grip_r"), bone(&f, "hand_r"));
        let own = |v: u32| f.skin[v as usize][0].0 as usize;
        let sword: Vec<[[f32; 3]; 3]> = f.mesh.tris().filter(|t| own(t[0]) == socket).map(|t| t.map(|v| f.mesh.positions[v as usize])).collect();
        let sword = relay_art::rig::grip::Thing::new(&relay_mesh::Mesh::from_triangles(sword.concat(), &(0..sword.len() as u32).map(|t| [t * 3, t * 3 + 1, t * 3 + 2]).collect::<Vec<_>>())).unwrap();
        let back = rest[socket].then(&relay_art::rig::math::Trs::HERE.from(&g[socket]));
        let to: Vec<_> = g.iter().zip(&rest).map(|(g, r)| back.then(&g.then(&relay_art::rig::math::Trs::HERE.from(r)))).collect();
        let deep = (0..f.mesh.vertices() as u32).filter(|v| own(*v) != socket && relay_art::rig::motion::under(&f, own(*v), hand))
            .map(|v| f.skin[v as usize].iter().filter(|h| h.1 > 0.).fold([0f32; 3], |s, h| add(s, mul(to[h.0 as usize].point(f.mesh.positions[v as usize]), h.1))))
            .filter_map(|p| sword.far(p, 0.02)).fold(f32::MAX, f32::min);
        assert!((-0.003..0.002).contains(&deep), "{kind}: the hand is {:.1} mm off it", deep * 1000.);
    }
}

/// A plate on the glove is worn, not held: the hand closes on what is at its socket.
#[test]
fn a_plate_on_the_hand_is_not_what_it_holds() {
    let src = |plate: &str| format!("f = Figure('SK_A')\nf.human(tris=6000)\nf.socket('grip_r', 'hand_r')\n{plate}f.add(solid.cyl(.014, .5), 'Steel', at='grip_r')\nf.grip('hand_r')\nf.done()\n");
    let of = |s: String| { let e = Engine::default(); let r = e.recipe("t.star", &s).unwrap_or_else(|e| panic!("{e}")); e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure };
    let (bare, worn) = (of(src("")), of(src("f.add(solid.box((.05, .06, .004)), 'White', at='hand_r:.42@90', bone='hand_r')\n")));
    let name = |f: &relay_art::rig::Figure| f.holds[0].on.as_ref().unwrap().name.clone();
    assert_eq!(name(&bare), name(&worn));
    assert_eq!(name(&worn), "grip_r");
}

#[test]
fn who_pushes_or_pulls_heaves_with_all_its_weight_while_its_hands_stay() {
    let f = one(&format!("{BARE}f.clip('push').gesture('push', hold=2)\nf.clip('pull').gesture('pull', hold=2)\n"));
    for n in ["push", "pull"] {
        let c = clip(&f, n);
        let e = c.events.iter().find(|e| e.name == n).unwrap();
        let (a, b) = (((e.t + 0.1) * c.fps) as usize, ((e.t + 1.9) * c.fps) as usize);
        let of = |j: &str| -> Vec<V3> { let j = f.joints.iter().position(|x| x.name == j).unwrap(); c.frames[a..b].iter().map(|p| globals(&f.joints, p)[j].t).collect() };
        for h in ["hand_l", "hand_r"] {
            let at = of(h);
            let far = at.iter().map(|p| len(sub(*p, at[0]))).fold(0f32, f32::max);
            assert!(far < 0.035, "{n}: {h} goes {far} m while it has hold");
        }
        let y: Vec<f32> = of("spine_05").iter().map(|p| p[1]).collect();
        let wide = y.iter().copied().fold(f32::MIN, f32::max) - y.iter().copied().fold(f32::MAX, f32::min);
        assert!(wide > 0.05, "{n}: its chest goes {wide} m, that is no heave");
        let turns = y.windows(3).filter(|w| (w[1] - w[0]) * (w[2] - w[1]) < 0.).count();
        assert!(turns >= 4, "{n}: it heaves {turns} times half");
    }
}

#[test]
fn a_crate_is_lifted_by_the_legs_with_both_hands_and_carried_on() {
    let f = one(&format!("{BARE}f.clip('Lift').gesture('lift')\nf.clip('Carry').walk(1.1, stance='carry', kg=15, start='Lift')\nf.clip('Down').gesture('set_down', start='Lift')\n"));
    let c = clip(&f, "Lift");
    let grab: Vec<_> = c.events.iter().filter(|e| e.name == "grab").collect();
    assert_eq!(grab.len(), 2, "one for each hand");
    let wide = |c: &Clip, t: f32| len(sub(at(&f, c, t, "hand_l"), at(&f, c, t, "hand_r")));
    let (t0, end) = (grab[0].t + 0.03, c.length());
    let own = wide(c, t0);
    let mut high = at(&f, c, t0, "hand_l")[2];
    assert!(high < 0.35, "it takes hold {high} m up, not on the floor");
    let mut t = t0;
    while t < end {
        let (w, h) = (wide(c, t), at(&f, c, t, "hand_l")[2]);
        assert!((w - own).abs() < 0.035, "its hands are {w} m apart at {t} s, and were {own}: no crate gives so");
        assert!(h > high - 0.03, "the crate sinks again at {t} s: {h} after {high}");
        high = high.max(h);
        t += 1. / 30.;
    }
    assert!(high > 0.8, "carried at {high} m");
    // Halfway up in time the hips have done more of their way than the chest has turned: legs first.
    let share = |of: &dyn Fn(f32) -> f32, t: f32| (of(t) - of(t0)) / (of(end) - of(t0));
    let hips = |t: f32| at(&f, c, t, "pelvis")[2];
    let bent = |t: f32| { let v = sub(at(&f, c, t, "neck_01"), at(&f, c, t, "pelvis")); (-v[1]).atan2(v[2]) };
    let mid = t0 + 0.42 * (end - t0);
    assert!(share(&hips, mid) > share(&bent, mid) - 0.05, "its back lifts before its legs: {} of the hips, {} of the back", share(&hips, mid), share(&bent, mid));
    for n in ["Lift", "Carry", "Down"] {
        let bad: Vec<_> = measure(&f, clip(&f, n)).findings.into_iter().filter(|x| ["jump", "slide", "ground", "balance"].contains(&x.check)).collect();
        assert!(bad.is_empty(), "{n}: {bad:?}");
    }
    let d = clip(&f, "Down");
    let let_go = d.events.iter().find(|e| e.name == "release").unwrap().t;
    assert!(at(&f, d, let_go, "hand_l")[2] < 0.35);
}

/// However high it jumps its feet hang under its hips.
#[test]
fn feet_hang_under_a_high_jump() {
    let f = one(&format!("{BARE}f.clip('Far').jump(high=.8, far=1)\nf.clip('Up').jump(high=1.2)\n"));
    let of = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap();
    for n in ["Far", "Up"] {
        let c = clip(&f, n);
        let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| x.severity == Severity::Error).map(|x| x.message).collect();
        assert!(bad.is_empty(), "{n}: {bad:?}");
        for p in &c.frames {
            let g = globals(&f.joints, p);
            for k in ["foot_l", "foot_r"] { assert!(g[of("pelvis")].t[2] - g[of(k)].t[2] > 0.35, "{n}: {k} at {:.2} m, the hips at {:.2} m", g[of(k)].t[2], g[of("pelvis")].t[2]) }
        }
    }
}

/// A cut goes on past what it hits: hips, chest and hand one after the other, the point round to the far side and behind it, held
/// there for a moment, and slower back than it went.
#[test]
fn a_cut_is_wound_up_goes_through_and_is_held() {
    let f = one(&format!("{SWORD}f.clip('Cut').strike('slash')\nf.clip('Back').strike('backhand')\n"));
    let point = |c: &Clip, t: f32| {
        let p = c.at(t);
        let tree = thing(&f, &p, "grip_r");
        let hand = globals(&f.joints, &p)[bone(&f, "hand_r")].t;
        tree.triangles().iter().flatten().copied().max_by(|a, b| len(sub(*a, hand)).total_cmp(&len(sub(*b, hand)))).unwrap()
    };
    for (n, side) in [("Cut", 1f32), ("Back", -1.)] {
        let c = clip(&f, n);
        let hit = hit(c);
        let turned = |t: f32, on: &str| { let g = globals(&f.joints, &c.at(t)); let b = |x: &str| g[bone(&f, x)].t; let v = if on == "hips" { sub(b("thigh_l"), b("thigh_r")) } else { sub(b("upperarm_l"), b("upperarm_r")) }; v[1].atan2(v[0]).to_degrees() * side };
        // The hips are nearer to where they go than the shoulders are, as the blow starts.
        let share = |on: &str, t: f32| { let (a, z) = (turned(hit - 0.30, on), turned(hit + 0.15, on)); (turned(t, on) - a) / (z - a) };
        assert!((turned(hit + 0.15, "chest") - turned(hit - 0.30, "chest")).abs() > 70., "{n}: its shoulders turn {} to {}", turned(hit - 0.30, "chest"), turned(hit + 0.15, "chest"));
        assert!(share("hips", hit - 0.12) > share("chest", hit - 0.12), "{n}: hips {} and shoulders {}", share("hips", hit - 0.12), share("chest", hit - 0.12));
        // The point is well round on the far side after, and still there a moment later.
        for t in [hit + 0.20, hit + 0.40] { let p = point(c, t); assert!(p[0] * side > 0.65, "{n}: {:.2} s after the hit the point is at {p:?}", t - hit) }
        let fast = |a: f32, b: f32| (0..8).map(|i| { let at = |k: i32| a + (b - a) * k as f32 / 8.; len(sub(point(c, at(i + 1)), point(c, at(i)))) }).sum::<f32>() / (b - a);
        let (cut, held, back) = (fast(hit - 0.10, hit + 0.05), fast(hit + 0.22, hit + 0.38), fast(hit + 0.5, hit + 1.1));
        assert!(held < cut * 0.25 && back < cut * 0.4, "{n}: the point goes {cut} m/s in the cut, {held} held and {back} on its way back");
    }
}

/// A hand told how to be is so in what it acts: an act's own fingers were laid over it, and a fist stood open.
#[test]
fn a_hand_told_to_be_a_fist_is_one_as_it_stands() {
    let bends = |told: &str| -> f32 {
        let f = one(&format!("f = Figure('SK_A')\nf.human(tris=6000)\n{told}f.done()\nf.clip('Idle', loop=True).idle(1)\n"));
        let g = globals(&f.joints, &clip(&f, "Idle").at(0.5));
        let at = |n: &str| g[bone(&f, n)].t;
        len(sub(at("middle_03_l"), at("hand_l")))
    };
    let (open, fist) = (bends(""), bends("f.hand('hand_l', 'fist')\n"));
    assert!(fist < 0.75 * open, "{fist} of {open}");
}

/// One blow into another that is wound up on the other side of the head: the arm goes there, and is at no frame thrown there.
#[test]
fn no_arm_jumps_between_two_blows() {
    let f = one(&format!("{SWORD}f.clip('BO').strike('backhand').strike('overhead')\nf.clip('OB').strike('overhead').strike('backhand')\nf.clip('SO').strike('slash').strike('overhead')\n"));
    for n in ["BO", "OB", "SO"] {
        let c = f.clip(n).unwrap();
        for bone in ["lowerarm_r", "upperarm_r"] {
            let j = f.joint(bone).unwrap();
            let (worst, at) = c.frames.windows(2).enumerate().map(|(i, w)| (relay_art::rig::math::degrees(relay_art::rig::math::qmul(relay_art::rig::math::inv(w[0][j].r), w[1][j].r)) * c.fps / 30., i)).fold((0f32, 0), |m, x| if x.0 > m.0 { x } else { m });
            assert!(worst < 36., "{n}: {bone} turns {worst} degrees in a thirtieth of a second at {} s", at as f32 / c.fps);
        }
    }
}
