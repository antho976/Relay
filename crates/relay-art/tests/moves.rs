//! Moves that are neither a walk nor a blow: along the floor, up a rope, behind something heavy, and what a body does from however it stands.

use relay_art::check::Severity;
use relay_art::engine::Engine;
use relay_art::rig::math::Trs;
use relay_art::rig::motion::measure;
use relay_art::rig::{globals, Clip, Figure};
use relay_mesh::math::{len, sub, V3};
use std::sync::Arc;

fn one(body: &str, text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("f = Figure('SK_A')\nf.human({body}, tris=6000)\nf.done()\n{text}")).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure
}
fn clip<'a>(f: &'a Figure, name: &str) -> &'a Clip { f.clips.iter().find(|c| c.name == name).unwrap() }
fn bone(f: &Figure, name: &str) -> usize { f.joints.iter().position(|j| j.name == name).unwrap() }
fn at(f: &Figure, p: &[Trs], name: &str) -> V3 { globals(&f.joints, p)[bone(f, name)].t }
fn errors(f: &Figure, name: &str) -> Vec<String> { measure(f, clip(f, name)).findings.into_iter().filter(|x| x.severity == Severity::Error).map(|x| x.message).collect() }

#[test]
fn it_crawls_on_its_belly_and_stays_down() {
    let f = one("masc=.8", "c = f.clip('Low')\nc.go('lie')\nc.go('belly', speed=.3, cycles=2)\n");
    assert!(errors(&f, "Low").is_empty(), "{:?}", errors(&f, "Low"));
    let c = clip(&f, "Low");
    let hips: Vec<V3> = c.frames.iter().map(|p| at(&f, p, "pelvis")).collect();
    let down = hips.iter().position(|p| p[2] < 0.2).expect("it never lies down");
    let far = hips[c.frames.len() - 1][1] - hips[down][1];
    assert!((-1.6..-0.7).contains(&far), "it goes {far} m");
    for p in &c.frames[down + 8..] {
        assert!(at(&f, p, "pelvis")[2] < 0.24 && at(&f, p, "spine_05")[2] < 0.40 && at(&f, p, "head")[2] < 0.55, "it stays under half a metre");
    }
    // A knee is drawn up out to its side, first the one and then the other.
    for (k, s) in [("l", 1.), ("r", -1.)] { let most = c.frames.iter().skip((4.8 * c.fps) as usize).map(|p| s * (at(&f, p, &format!("calf_{k}"))[0] - at(&f, p, &format!("thigh_{k}"))[0])).fold(0f32, f32::max); assert!(most > 0.26, "its knee goes {most} m out") }
}

#[test]
fn it_climbs_a_rope_round_and_round() {
    let f = one("masc=.8", "f.clip('Up', loop=True).climb('rope')\nf.clip('Down', loop=True).climb('rope', way='down')\n");
    for n in ["Up", "Down"] {
        assert!(errors(&f, n).is_empty(), "{n}: {:?}", errors(&f, n));
        let c = clip(&f, n);
        let (a, z) = (&c.frames[0], &c.frames[c.frames.len() - 1]);
        // As it began, but for how far a game takes it up.
        assert!(len(sub(sub(at(&f, a, "hand_l"), at(&f, a, "pelvis")), sub(at(&f, z, "hand_l"), at(&f, z, "pelvis")))) < 0.01, "{n} meets");
        // A hand is always on it, by the rope and not beside it.
        for (i, p) in c.frames.iter().enumerate() {
            let off = |j: &str| { let v = at(&f, p, j); v[0].abs() };
            assert!(off("hand_l").min(off("hand_r")) < 0.09, "{n}: at {i} no hand is by the rope");
        }
    }
    let e = Engine::default();
    let r = e.recipe("t.star", "f = Figure('SK_A')\nf.human(tris=4000)\nf.done()\nf.clip('A').climb('rope')").unwrap();
    let said = e.figures(None, &r, &[]).err().map(|e| e.to_string()).unwrap_or_default();
    assert!(said.contains("loop=True"), "{said}");
}

#[test]
fn it_climbs_a_cliff_by_its_holds() {
    let f = one("masc=.8", "f.clip('Up', loop=True).climb('cliff')\nf.clip('Down', loop=True).climb('cliff', way='down', seed=3)\n");
    for n in ["Up", "Down"] {
        assert!(errors(&f, n).is_empty(), "{n}: {:?}", errors(&f, n));
        let c = clip(&f, n);
        // Three of its four limbs hold at any time; what holds goes down past it as evenly as it goes up.
        let goes = c.roam.goes[2] / c.length();
        for i in 1..c.frames.len() - 1 {
            let still = ["hand_l", "hand_r", "ball_l", "ball_r"].iter().filter(|k| { let v = sub(at(&f, &c.frames[i + 1], k), at(&f, &c.frames[i - 1], k)); len([v[0], v[1], v[2] + goes * 2. / c.fps]) < 0.012 }).count();
            assert!(still >= 3, "{n}: {still} limbs hold at {i}");
        }
    }
}

#[test]
fn it_pushes_wades_and_balances() {
    let f = one("masc=.8", "f.clip('Walk', loop=True).walk(.7)\nf.clip('Push', loop=True).walk(.6, style='pushing')\nf.clip('Wade', loop=True).walk(.7, style='wading')\nf.clip('Beam', loop=True).walk(.6, style='balancing')\nf.clip('Load', loop=True).walk(1.1, stance='shoulder')\n");
    for n in ["Push", "Wade", "Beam", "Load"] { assert!(errors(&f, n).is_empty(), "{n}: {:?}", errors(&f, n)) }
    // Its hands stay at what it pushes: ahead of it, side by side, and hardly move against its hips.
    let c = clip(&f, "Push");
    for k in ["hand_l", "hand_r"] {
        let v: Vec<V3> = c.frames.iter().map(|p| sub(at(&f, p, k), at(&f, p, "pelvis"))).collect();
        assert!(v.iter().all(|v| v[1] < -0.55), "{k} is ahead");
        assert!(v.iter().map(|a| len(sub(*a, v[0]))).fold(0f32, f32::max) < 0.10, "{k} swings");
    }
    // One foot before the other on one line, and not through each other.
    let c = clip(&f, "Beam");
    let flat = |k: &str| -> Vec<f32> { c.frames.iter().map(|p| at(&f, p, k)).filter(|p| p[2] < 0.115).map(|p| p[0]).collect() };
    for k in ["foot_l", "foot_r"] { let v = flat(k); assert!(v.iter().sum::<f32>().abs() / (v.len() as f32) < 0.05, "{k} is beside the beam") }
    assert!(c.frames.iter().all(|p| { let (a, b) = (at(&f, p, "calf_l"), at(&f, p, "calf_r")); (a[1] - b[1]).abs() > 0.08 || (a[0] - b[0]).abs() > 0.075 }), "its shins go through each other");
    // Feet lifted out of the water.
    let high = |n: &str| clip(&f, n).frames.iter().map(|p| at(&f, p, "foot_l")[2]).fold(0f32, f32::max);
    assert!(high("Wade") > high("Walk") + 0.03, "{} {}", high("Wade"), high("Walk"));
}

#[test]
fn it_does_things_from_however_it_stands() {
    let f = one("masc=.8", "f.clip('Idle', loop=True).idle(3)\nf.clip('Fists', loop=True).idle(3, stance='fists')\nf.clip('Roll').dodge('roll', start='Idle')\nf.clip('Hurt').hurt('front', start='Fists')\nf.clip('Shot').gesture('shoot', start='Idle')\nf.clip('Cheer').gesture('cheer', start='Idle')\n");
    let arm = |p: &[Trs], k: &str| at(&f, p, &format!("hand_{k}"))[2] - at(&f, p, &format!("upperarm_{k}"))[2];
    // A roll from an idle does not put its fists up first, and ends as it began; a hit taken in a guard ends in it.
    let c = clip(&f, "Roll");
    assert!(c.frames[..(0.3 * c.fps) as usize].iter().all(|p| arm(p, "r") < -0.15), "it puts its fists up to roll");
    assert!(arm(c.frames.last().unwrap(), "r") < -0.45);
    assert!(arm(clip(&f, "Hurt").frames.last().unwrap(), "r") > -0.15);
    // A shot is fired from an aim, though it stood at its ease.
    let c = clip(&f, "Shot");
    let t = c.events.iter().find(|e| e.name == "shot").unwrap().t;
    assert!(arm(&c.frames[(t * c.fps).round() as usize], "r") > -0.12, "it shoots from the hip");
    // Both arms up, and never the same.
    let c = clip(&f, "Cheer");
    let odd = c.frames.iter().map(|p| (arm(p, "l") - arm(p, "r")).abs()).fold(0f32, f32::max);
    assert!(odd > 0.04, "its arms are twins: {odd}");
}

#[test]
fn hands_lie_flat_on_the_floor_and_off_a_wide_body() {
    for (body, clips) in [("height=1.75, weight=1., masc=.8", ["kneel", "lie"]), ("kind='dwarf', weight=1., masc=.9", ["kneel", "lie"])] {
        let f = one(body, &clips.iter().map(|k| format!("f.clip('{k}').go('{k}', hold=.4)\n")).collect::<String>());
        for k in clips {
            let bad: Vec<String> = measure(&f, clip(&f, k)).findings.into_iter().filter(|x| ["touch", "clip"].contains(&x.check)).map(|x| x.message).collect();
            assert!(bad.is_empty(), "{body} {k}: {bad:?}");
        }
    }
}

#[test]
fn nobody_sits_down_with_two_sides_alike() {
    let f = one("masc=.8", "f.clip('Sit').go('sit', hold=.4).go('stand')\nc = f.clip('Chair')\nc.scene({'bench': solid.box((1.2, .42, .45), at=(0, .46, .225))})\nc.go('sit', hold=.4).go('stand')\n");
    for n in ["Sit", "Chair"] {
        assert!(errors(&f, n).is_empty(), "{n}: {:?}", errors(&f, n));
        let c = clip(&f, n);
        // One hand is well ahead of the other on its way, both down and up again.
        let odd: Vec<f32> = c.frames.iter().map(|p| { let hips = at(&f, p, "pelvis"); (len(sub(at(&f, p, "hand_l"), hips)) - len(sub(at(&f, p, "hand_r"), hips))).abs() }).collect();
        let half = odd.len() / 2;
        let most = |v: &[f32]| v.iter().copied().fold(0f32, f32::max);
        assert!(most(&odd[..half]) > 0.05 && most(&odd[half..]) > 0.05, "{n}: its hands are twins, {} and {} m at most", most(&odd[..half]), most(&odd[half..]));
        // Its weight goes over one leg, and it does not stop dead where it has come down.
        let side = most(&c.frames.iter().map(|p| (at(&f, p, "pelvis")[0]).abs()).collect::<Vec<_>>());
        assert!(side > 0.015, "{n}: its hips go straight down, {side} m aside at most");
    }
}

/// A loop of crawling is only that: its end meets its start, on its spot, as far under it as it was told to go.
#[test]
fn a_crawl_goes_round_in_a_loop() {
    let f = one("masc=.8", "f.clip('Fours', loop=True).go('crawl', speed=.5, cycles=2)\nf.clip('Low', loop=True).go('belly', speed=.3, cycles=1)\n");
    for (name, speed) in [("Fours", 0.5), ("Low", 0.3)] {
        assert!(errors(&f, name).is_empty(), "{name}: {:?}", errors(&f, name));
        let c = clip(&f, name);
        let goes = c.roam.goes;
        assert!((-goes[1] / c.length() - speed).abs() < 0.12 * speed && goes[0].abs() < 0.02, "{name}: {goes:?} in {} s", c.length());
        let hips: Vec<V3> = c.frames.iter().map(|p| at(&f, p, "pelvis")).collect();
        assert!(hips.iter().all(|h| h[0].hypot(h[1]) < 0.15 && h[2] < 0.75), "{name}: it stays on its spot, and down");
        assert!(len(sub(hips[0], hips[hips.len() - 1])) < 1e-4, "{name}");
    }
}
