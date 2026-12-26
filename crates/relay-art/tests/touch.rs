//! Bodies that go down on something and get up again: knees, hands and seats on the surface, by the
//! skin, not by the tool's own checks; things that stand in a clip; cloth that lies over a knee.

use relay_art::engine::Engine;
use relay_art::rig::math::{euler, norm, qmul};
use relay_art::rig::motion::measure;
use relay_art::rig::{globals, Clip, Figure};
use relay_mesh::math::{len, sub, V3};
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

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{BODY}{text}")).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    match e.recipe("t.star", &format!("{BODY}{text}")) {
        Err(e) => e.to_string(),
        Ok(r) => match e.figures(None, &r, &[]) { Err(e) => e.to_string(), Ok(_) => panic!("it built") },
    }
}

/// The points of the skin held mostly by these bones.
fn on(f: &Figure, bones: &[&str]) -> Vec<usize> {
    (0..f.skin.len()).filter(|v| bones.contains(&f.joints[f.skin[*v][0].0 as usize].name.as_str())).collect()
}

/// The lowest of those points at each frame, and which.
fn low(f: &Figure, c: &Clip, of: &[usize]) -> Vec<(f32, V3)> {
    c.frames.iter().map(|p| { let at = f.posed(p, &[]); of.iter().map(|v| (at[*v][2], at[*v])).min_by(|a, b| a.0.total_cmp(&b.0)).unwrap() }).collect()
}

fn errors(f: &Figure, clip: &str) -> Vec<String> {
    measure(f, f.clip(clip).unwrap()).findings.into_iter().filter(|x| x.severity == relay_art::check::Severity::Error).map(|x| format!("{}: {}", x.check, x.message)).collect()
}

/// The furthest any joint turns in a frame, in degrees a frame at thirty a second.
fn leap(f: &Figure, c: &Clip) -> f32 {
    let (mut most, mut who) = (0f32, String::new());
    for (i, w) in c.frames.windows(2).enumerate() { for (j, (a, b)) in w[0].iter().zip(&w[1]).enumerate() {
        let d = relay_art::rig::math::degrees(qmul(relay_art::rig::math::inv(a.r), b.r));
        if d > most { (most, who) = (d, format!("{} at {i}", f.joints[j].name)) }
    } }
    println!("{who}");
    most
}

#[test]
fn it_kneels_and_rises_on_its_own_skin() {
    let f = made("c = f.clip('Kneel')\nc.go('kneel', hold=.6)\nc.go('stand')\ng = f.clip('Knight')\ng.go('kneel', knees=1, knee='l', hold=.4)\n");
    let c = f.clip("Kneel").unwrap();
    assert!(errors(&f, "Kneel").is_empty(), "{:?}", errors(&f, "Kneel"));
    // Down at 2.3 s and for 0.6 s: both knees on the floor to the millimetre, and there to stay.
    for side in ["_l", "_r"] {
        let knee = low(&f, c, &on(&f, &[&format!("calf{side}"), &format!("thigh{side}")]));
        for (z, at) in &knee[(2.35 * c.fps) as usize..(2.85 * c.fps) as usize] { assert!(z.abs() < 0.003, "{side} {at:?}") }
        assert!(knee[0].0 > 0.05 && knee[c.frames.len() - 1].0 > 0.05);
    }
    // Never through the floor with anything, and nothing leaps.
    let all: Vec<usize> = (0..f.skin.len()).collect();
    let worst = low(&f, c, &all).into_iter().map(|x| x.0).fold(f32::MAX, f32::min);
    assert!(worst > -0.008, "{worst}");
    assert!(leap(&f, c) < 27., "{}", leap(&f, c));
    // It ends as it began, standing: the head as high.
    let head = |i: usize| globals(&f.joints, &c.frames[i])[f.joint("head").unwrap()].t[2];
    assert!((head(0) - head(c.frames.len() - 1)).abs() < 0.01 && head((2.5 * c.fps) as usize) < head(0) - 0.35);
    // No bone longer than it is.
    for p in &c.frames { for (j, b) in f.joints.iter().enumerate().skip(2) { assert!((len(p[j].t) - len(b.rest.t)).abs() < 1e-4, "{}", b.name) } }
    // On one knee, the one it is told: the other's foot flat before it.
    let k = f.clip("Knight").unwrap();
    let end = k.frames.len() - 1;
    let (l, r) = (low(&f, k, &on(&f, &["calf_l", "thigh_l"]))[end].0, low(&f, k, &on(&f, &["calf_r", "thigh_r"]))[end].0);
    assert!(l.abs() < 0.003 && r > 0.05, "{l} {r}");
}

#[test]
fn it_sits_on_what_is_there_lies_down_and_crawls() {
    let f = made("
s = f.clip('Sit')
s.scene({'bench': solid.box((1, .4, .45), at=(0, .45, .225))})
s.go('sit', hold=.5)
s.go('stand')
h = f.clip('High')
h.go('sit', on=.5, hold=.3)
l = f.clip('Lie')
l.go('lie', hold=.4)
c = f.clip('Crawl')
c.go('fours')
c.go('crawl', speed=.5, cycles=2)
b = f.clip('Back')
b.go('lie', back=True, hold=.3)
");
    for c in ["Sit", "High", "Lie", "Crawl"] { assert!(errors(&f, c).is_empty(), "{c}: {:?}", errors(&f, c)) }
    // On the bench, not in it: the lowest of the seat over it is its top, but for what a seat gives.
    let c = f.clip("Sit").unwrap();
    let at = f.posed(&c.frames[(2.3 * c.fps) as usize], &[]);
    let seat = on(&f, &["pelvis", "thigh_l", "thigh_r"]).iter().map(|v| at[*v]).filter(|p| p[0].abs() < 0.5 && p[1] > 0.26 && p[1] < 0.64).map(|p| p[2]).fold(f32::MAX, f32::min);
    assert!((seat - 0.45).abs() < 0.006, "{seat}");
    assert_eq!(c.stage.things.len(), 1);
    assert_eq!(f.clip("High").unwrap().stage.things.len(), 1);
    // What it stands among is in no file.
    let g = Figure::read(&relay_art::rig::glb::write(&f), "x").unwrap();
    assert_eq!(g.mesh.faces(), f.mesh.faces());
    // Flat on its front, and on its back: the head by the floor.
    for (clip, high) in [("Lie", 0.25), ("Back", 0.25)] {
        let c = f.clip(clip).unwrap();
        let g = globals(&f.joints, &c.frames[c.frames.len() - 1]);
        assert!(g[f.joint("head").unwrap()].t[2] < high && g[f.joint("pelvis").unwrap()].t[2] < high, "{clip}");
    }
    // It got as far as it said.
    let c = f.clip("Crawl").unwrap();
    let hips = |i: usize| globals(&f.joints, &c.frames[i])[f.joint("pelvis").unwrap()].t[1];
    let d = hips(c.frames.len() - 1) - hips((3.3 * c.fps) as usize);
    assert!((-1.4..-0.5).contains(&d), "{d}");
}

#[test]
fn a_body_of_any_size_takes_its_time() {
    let text = |tall: f32| format!("g = Figure('SK_G')\ng.human(kind='human', height={tall}, tris=6000)\nc = g.clip('Kneel')\nc.go('kneel', hold=.4)\nc.go('stand')\n");
    let e = Engine::default();
    let long: Vec<f32> = [1.8, 5.2].iter().map(|t| {
        let r = e.recipe("t.star", &text(*t)).unwrap();
        let f = e.figures(None, &r, &[]).unwrap().remove(0).figure;
        assert!(errors(&f, "Kneel").is_empty(), "{t}: {:?}", errors(&f, "Kneel"));
        f.clip("Kneel").unwrap().length()
    }).collect();
    assert!(long[1] > long[0] * 1.5, "{long:?}");
}

#[test]
fn motion_brought_in_is_put_on_the_floor() {
    // A clip that kneels right, spoiled as another body's is: 3.5 cm too high, sliding, hands and all.
    let f = made("c = f.clip('Kneel')\nc.go('kneel', hold=1)\n");
    let mut c = f.clip("Kneel").unwrap().clone();
    let good = c.clone();
    let hips = f.joint("pelvis").unwrap();
    for (i, p) in c.frames.iter_mut().enumerate() {
        p[hips].t[2] += 0.035;
        p[hips].t[0] += 0.0007 * i as f32;
        p[f.joint("thigh_l").unwrap()].r = norm(qmul(euler([4., 0., 0.]), p[f.joint("thigh_l").unwrap()].r));
    }
    let bad = measure(&f, &c);
    assert!(bad.findings.iter().any(|f| f.check == "touch"), "{:?}", bad.findings);
    let ask = relay_art::rig::touch::Touch { parts: &[], start: 0., end: c.length(), fade: 0.25, held: Vec::new() };
    relay_art::rig::touch::touch(&f, &mut c, &ask).unwrap();
    let n = c.frames.len();
    let calves = [on(&f, &["calf_l", "thigh_l"]), on(&f, &["calf_r", "thigh_r"])];
    for knee in calves.map(|v| low(&f, &c, &v)) {
        for (z, at) in &knee[n - 25..] { assert!(z.abs() < 0.003, "{at:?}") }
        let (a, b) = (knee[n - 25].1, knee[n - 1].1);
        assert!(len(sub(a, b)) < 0.02, "{a:?} {b:?}");
    }
    assert!(!measure(&f, &c).findings.iter().any(|f| f.check == "touch" || f.check == "slide"), "{:?}", measure(&f, &c).findings);
    // As little changed as may be: no joint of the end far from what was right.
    let turned = c.frames[n - 1].iter().zip(&good.frames[n - 1]).map(|(a, b)| relay_art::rig::math::degrees(qmul(relay_art::rig::math::inv(a.r), b.r))).fold(0f32, f32::max);
    assert!(turned < 25., "{turned}");
    assert!(c.did.iter().any(|d| d["touch"].as_array().is_some_and(|t| t.iter().any(|t| t["part"] == "knee_l"))));
}

#[test]
fn a_hand_is_laid_on_a_table_and_goes_over_its_edge() {
    let f = made("
c = f.clip('Lay', 2)
c.scene({'altar': solid.box((1.4, .6, .95), at=(0, -.58, .475))})
c.pose(0, {'upperarm_l': (0, 38, 0)}, both=True)
c.reach('hand_l', (.2, -.45, .97), pole=(.7, .5, .8), start=.2, fade=.6, body=True)
r = f.clip('Laid', 2)
r.scene({'altar': solid.box((1.4, .6, .95), at=(0, -.58, .475))})
r.use(clip='Lay')
r.touch(['hand_l'], start=1)
");
    let hand = on(&f, &["hand_l"]);
    let inside = |p: V3| p[0].abs() < 0.7 && p[1] > -0.88 && p[1] < -0.28 && p[2] < 0.95;
    let deep = |c: &Clip| c.frames.iter().map(|p| { let at = f.posed(p, &[]); hand.iter().map(|v| at[*v]).filter(|p| inside(*p)).map(|p| (0.95 - p[2]).min(-0.28 - p[1])).fold(0f32, f32::max) }).fold(0f32, f32::max);
    assert!(deep(f.clip("Lay").unwrap()) < 0.012, "{}", deep(f.clip("Lay").unwrap()));
    let c = f.clip("Laid").unwrap();
    let at = f.posed(&c.frames[c.frames.len() - 1], &[]);
    let least = hand.iter().map(|v| at[*v][2]).fold(f32::MAX, f32::min);
    assert!((least - 0.95).abs() < 0.004, "{least}");
}

#[test]
fn a_skirt_lies_over_the_knee_that_comes_up() {
    let e = Engine::default();
    let r = e.recipe("t.star", "
f = Figure('SK_D')
f.human(kind='human', height=1.7, masc=0, tris=7000)
f.add(cloth.wear('dress', on=f, fabric='wool', wide=1.25, leg=.75, sleeve=.5, tris=6000), 'Dress', swing=True)
c = f.clip('Kneel')
c.go('kneel', knees=1, hold=.4)
").unwrap();
    let f = e.figures(None, &r, &[]).unwrap().remove(0).figure;
    assert!(!measure(&f, f.clip("Kneel").unwrap()).findings.iter().any(|x| x.check == "poke" && x.severity == relay_art::check::Severity::Error), "{:?}", measure(&f, f.clip("Kneel").unwrap()).findings);
    let c = f.clip("Kneel").unwrap();
    let swing = f.mesh.u32s("swing").unwrap();
    let cloth: Vec<usize> = { let mut v: Vec<usize> = (0..f.mesh.faces()).filter(|t| swing[*t] > 0).flat_map(|t| f.mesh.face_verts(t).iter().map(|v| *v as usize).collect::<Vec<_>>()).collect(); v.sort_unstable(); v.dedup(); v };
    let i = c.frames.len() - 1;
    let at = f.posed(&c.frames[i], &c.morphs.get(i).cloned().unwrap_or_default());
    // It lies on the floor and not under it, and there is cloth above the thigh that is up.
    let under = cloth.iter().map(|v| at[*v][2]).fold(f32::MAX, f32::min);
    assert!(under > -0.05, "{under}");
    let g = globals(&f.joints, &c.frames[i]);
    let (a, b) = (g[f.joint("thigh_l").unwrap()].t, g[f.joint("calf_l").unwrap()].t);
    let mid: V3 = std::array::from_fn(|k| (a[k] + b[k]) / 2.);
    assert!(cloth.iter().any(|v| { let d = sub(at[*v], mid); d[2] > 0.05 && d[0].abs() < 0.05 && d[1].abs() < 0.05 }), "nothing over the thigh at {mid:?}");
    assert!(f.swung[0].on_limbs_mm.is_some() && f.swung[0].bones <= 60);
}

#[test]
fn what_cannot_be_is_said() {
    assert!(fault("c = f.clip('A')\nc.go('knel')\n").contains("kneel"));
    assert!(fault("c = f.clip('A', .5)\nc.go('kneel')\n").contains("its moves take"));
    assert!(fault("c = f.clip('A', 1)\nc.touch(['tail'])\n").contains("knee_l"));
    assert!(fault("c = f.clip('A')\nc.go('sit', on=1.4)\n").contains("seat"));
}

#[test]
fn a_shin_called_leg_or_shin_scales_the_way_alike() {
    // The same take under another's names, whose `Leg` is a thigh: the hips come down by the legs' length all the same.
    let f = made("c = f.clip('Kneel')\nc.go('kneel', hold=.3)\n");
    let mut other = (*f).clone();
    for j in &mut other.joints {
        j.name = match j.name.as_str() { "pelvis" => "Hips".into(), "thigh_l" => "LeftLeg".into(), "calf_l" => "LeftShin".into(), "foot_l" => "LeftFoot".into(), "thigh_r" => "RightLeg".into(), "calf_r" => "RightShin".into(), "foot_r" => "RightFoot".into(), n => n.into() };
    }
    let map: Vec<(String, String)> = [("Hips", "pelvis"), ("LeftLeg", "thigh_l"), ("LeftShin", "calf_l"), ("LeftFoot", "foot_l"), ("RightLeg", "thigh_r"), ("RightShin", "calf_r"), ("RightFoot", "foot_r")].map(|(a, b)| (a.to_string(), b.to_string())).to_vec();
    let c = f.clip("Kneel").unwrap();
    let got = relay_art::rig::moved::onto(&other, c, &f, c.fps, &map).unwrap();
    let hips = f.joint("pelvis").unwrap();
    let i = c.frames.len() - 1;
    let (a, b) = (globals(&f.joints, &c.frames[i])[hips].t, globals(&f.joints, &got.frames[i])[hips].t);
    assert!(len(sub(a, b)) < 0.01, "{a:?} {b:?}");
}

/// Down with the trunk ahead and up in another way than it went down; feet that stand, stand; and a seat that is not just where
/// its hips would be is stepped to, or said to be out of reach.
#[test]
fn it_lowers_its_weight_onto_a_seat_and_gets_up_in_its_own_way() {
    let sit = |bench: &str| format!("s = f.clip('Sit')\ns.scene({{'log': {bench}}})\ns.go('sit', hold=1)\ns.go('stand')\n");
    let f = made(&sit("solid.box((1.1, .4, .45), at=(0, .42, .225))"));
    let c = f.clip("Sit").unwrap();
    assert!(errors(&f, "Sit").is_empty(), "{:?}", errors(&f, "Sit"));
    let g: Vec<_> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    let j = |n: &str| f.joint(n).unwrap();
    let (hips, neck) = (j("pelvis"), j("neck_01"));
    let high: Vec<f32> = g.iter().map(|g| g[hips].t[2]).collect();
    let low = high.iter().copied().fold(f32::MAX, f32::min);
    let lean = |i: usize| { let d = sub(g[i][neck].t, g[i][hips].t); (-d[1]).atan2(d[2]).to_degrees() };
    // It lands with the trunk well ahead of its hips, and sits upright a while after.
    let lands = high.iter().position(|z| *z < low + 0.012).unwrap();
    let leaves = high.iter().rposition(|z| *z < low + 0.012).unwrap();
    assert!(lean(lands) > 25., "it lands leaning {}", lean(lands));
    assert!(lean((lands + leaves) / 2) < 16., "it sits leaning {}", lean((lands + leaves) / 2));
    // The trunk is thrown ahead before the hips leave, further than it was on the way down.
    assert!(lean(leaves) > lean(lands) + 2., "{} and {}", lean(leaves), lean(lands));
    // The rise is no sitting down played backwards.
    let n = lands.min(c.frames.len() - 1 - leaves);
    let off = (0..n).map(|i| len(sub(sub(g[lands - i][j("hand_r")].t, g[lands - i][hips].t), sub(g[leaves + i][j("hand_r")].t, g[leaves + i][hips].t)))).fold(0f32, f32::max);
    assert!(off > 0.15, "its right hand goes the same way to {off} m");
    // A foot that stands does not slide.
    for foot in ["foot_l", "foot_r"] {
        let slid = g.windows(2).filter(|w| w[0][j(foot)].t[2] < g[0][j(foot)].t[2] + 0.002 && w[1][j(foot)].t[2] < g[0][j(foot)].t[2] + 0.002).map(|w| { let d = sub(w[1][j(foot)].t, w[0][j(foot)].t); d[0].hypot(d[1]) }).fold(0f32, f32::max);
        assert!(slid < 0.004, "{foot} slides {slid} m in a frame");
    }
    // One further back than its hips would be, and one nearer: on it all the same.
    for at in [0.62, 0.34] {
        let f = made(&sit(&format!("solid.cyl(.21, 1.6, seg=24).move(rot=(0, 90, 0), at=(0, {at}, .21))")));
        assert!(errors(&f, "Sit").is_empty(), "{at}: {:?}", errors(&f, "Sit"));
        let c = f.clip("Sit").unwrap();
        let g = globals(&f.joints, &c.frames[(2.6 * c.fps) as usize]);
        let (hips, head) = (g[j("pelvis")].t, g[j("head")].t);
        assert!((hips[1] - at).abs() < 0.14 && hips[2] > 0.44 && head[2] > hips[2] + 0.45, "log at {at}: its hips at {hips:?}, the head at {head:?}");
    }
    let e = fault(&sit("solid.box((.4, .4, .45), at=(.9, .42, .225))"));
    assert!(e.contains("not behind it") && e.contains("log"), "{e}");
}

/// Hands on a lap lie on the coat as it fell open, and neither in the air where it hung nor thrown up by its lining.
#[test]
fn hands_lie_on_a_coat_as_it_fell() {
    let e = Engine::default();
    let r = e.recipe("t.star", "f = Figure('SK_C')\nf.human(height=1.74, masc=0, tris=9000)\nt = cloth.wear('trousers', on=f, fabric='wool', fit='slim')\nf.add(t, 'Breeches')\nco = cloth.wear(\"naval officer's coat\", on=f, leg=.62, fit='slim', belted=False, sash=False)\nf.add(co, 'Coat', swing=True)\ns = f.clip('Sit')\ns.scene({'bench': solid.box((1.3, .4, .46), at=(0, .42, .23))})\ns.go('sit', hold=1.2)\ns.go('stand')\n").unwrap();
    let f = e.figures(None, &r, &[]).unwrap().remove(0).figure;
    assert!(!f.chains.is_empty(), "nothing swings");
    let c = f.clip("Sit").unwrap();
    let j = |n: &str| f.joint(n).unwrap();
    let low = c.frames.iter().map(|p| globals(&f.joints, p)[j("pelvis")].t[2]).fold(f32::MAX, f32::min);
    let on: Vec<usize> = (0..c.frames.len()).filter(|i| globals(&f.joints, &c.frames[*i])[j("pelvis")].t[2] < low + 0.012).collect();
    let i = on[on.len() * 6 / 10];
    let g = globals(&f.joints, &c.frames[i]);
    let at = f.posed(&c.frames[i], &[]);
    let most = |v: usize| f.joints[f.skin[v].iter().max_by(|a, b| a.1.total_cmp(&b.1)).unwrap().0 as usize].name.clone();
    for k in ["_l", "_r"] {
        let hand: Vec<V3> = (0..at.len()).filter(|v| most(*v) == format!("hand{k}")).map(|v| at[v]).collect();
        let arm = |n: &str| ["hand", "lowerarm", "upperarm", "clavicle", "index", "middle", "ring", "pinky", "thumb", "spine", "neck", "head"].iter().any(|a| n.starts_with(a));
        let under = relay_mesh::bvh::Bvh::new(f.mesh.tris().filter(|t| t.iter().all(|v| !arm(&most(*v as usize)))).map(|t| t.map(|v| at[v as usize])).collect());
        let gap = hand.iter().filter_map(|p| under.nearest(*p, 0.3)).map(|x| x.0).fold(9f32, f32::min);
        let over = g[j(&format!("hand{k}"))].t[2] - g[j(&format!("thigh{k}"))].t[2];
        assert!(gap < 0.015 && over < 0.22, "hand{k} is {gap} m off its lap, {over} m over the hip");
    }
}
