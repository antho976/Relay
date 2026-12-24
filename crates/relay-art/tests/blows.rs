//! Blows held to what an animator would: led by the hips, a cut one can see, a blade that never goes through its own wearer, and an end
//! that comes to rest and is never frozen.

use relay_art::engine::Engine;
use relay_art::rig::acting::STRIKES;
use relay_art::rig::math::{inv, qmul, Trs, Q};
use relay_art::rig::{globals, Clip, Figure};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use std::sync::Arc;

const SWORD: &str = r#"
f = Figure("SK_A")
f.human(masc=.8, muscle=.6, tris=6000)
f.socket("grip_r", "hand_r")
f.add(solid.cyl(.014, .2).join(solid.box((.03, .2, .03), at=(0, 0, .1))).join(solid.box((.02, .05, .85), at=(0, 0, .52))), "Steel", at="grip_r")
f.grip("hand_r")
f.done()
f.clip("Guard", loop=True).stance("sword").idle(3)
"#;
const ARMED: [&str; 5] = ["slash", "backhand", "overhead", "thrust", "rising"];

fn one(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure
}
fn clip<'a>(f: &'a Figure, name: &str) -> &'a Clip { f.clips.iter().find(|c| c.name == name).unwrap() }
fn bone(f: &Figure, name: &str) -> usize { f.joints.iter().position(|j| j.name == name).unwrap() }
fn hit(c: &Clip) -> usize { (c.events.iter().find(|e| e.name == "hit").unwrap().t * c.fps).round() as usize }
fn degrees(a: Q, b: Q) -> f32 { let q = qmul(a, inv(b)); 2. * q[3].abs().clamp(0., 1.).acos().to_degrees() }
/// How far a pose is from another: the most any bone went, in metres and in turned hand's breadths.
fn moved(f: &Figure, a: &[Trs], b: &[Trs]) -> f32 { globals(&f.joints, a).iter().zip(globals(&f.joints, b)).map(|(a, b)| len(sub(a.t, b.t)) + 0.1 * degrees(a.r, b.r).to_radians()).fold(0., f32::max) }

/// How much of a skin is round a point: all of it when it is inside, none when it is not.
fn around(tris: &[[V3; 3]], p: V3) -> f32 {
    tris.iter().map(|t| {
        let [a, b, c] = t.map(|v| sub(v, p));
        let (x, y, z) = (len(a), len(b), len(c));
        2. * dot(a, cross(b, c)).atan2(x * y * z + dot(a, b) * z + dot(b, c) * x + dot(c, a) * y)
    }).sum::<f32>() / (4. * std::f32::consts::PI)
}

/// How deep the blade goes into the body: all of it but the arm that holds it.
fn sunk(f: &Figure, pose: &[Trs]) -> f32 {
    let at = f.posed(pose, &[]);
    let arm: Vec<bool> = (0..f.joints.len()).map(|j| { let mut j = Some(j); while let Some(i) = j { if f.joints[i].name == "clavicle_r" { return true } j = f.joints[i].parent } false }).collect();
    let body = Bvh::new(f.mesh.corner_verts.chunks(3).filter(|c| c.iter().all(|v| !arm[f.skin[*v as usize][0].0 as usize])).map(|c| [0, 1, 2].map(|i| at[c[i] as usize])).collect());
    // What the hand has, by its own points: the end furthest from most of them is its point, the one furthest from that its handle's end.
    let own: Vec<V3> = (0..at.len()).filter(|v| f.joints[f.skin[*v][0].0 as usize].name == "grip_r").map(|v| at[v]).collect();
    let off = |p: V3| *own.iter().max_by(|a, b| len(sub(**a, p)).total_cmp(&len(sub(**b, p)))).unwrap();
    let tip = off(mul(own.iter().fold([0.; 3], |a, b| add(a, *b)), 1. / own.len() as f32));
    let end = off(tip);
    (10..=40).map(|i| add(end, mul(sub(tip, end), i as f32 / 40.))).filter_map(|p| {
        let d = body.nearest(p, 0.3)?.0;
        (around(body.triangles(), p) > 0.5).then_some(d)
    }).fold(0., f32::max)
}

#[test]
fn a_blade_never_goes_through_its_own_wearer() {
    let mut text = SWORD.to_string();
    for k in ARMED { text += &format!("f.clip('{k}').strike('{k}', start='Guard').then('Guard')\n"); }
    let f = one(&text);
    let mut bad = Vec::new();
    for k in ARMED {
        let c = clip(&f, k);
        for i in 0..c.frames.len() { let d = sunk(&f, &c.frames[i]); if d > 0.012 { bad.push(format!("{k} at {:.2} s: {:.0} mm", i as f32 / c.fps, d * 1000.)) } }
    }
    assert!(bad.is_empty(), "{bad:#?}");
}

#[test]
fn a_cut_starts_in_the_hips_and_is_seen() {
    let mut text = SWORD.to_string();
    for k in ["slash", "backhand", "overhead"] { text += &format!("f.clip('{k}').strike('{k}', start='Guard')\n"); }
    let f = one(&text);
    for k in ["slash", "backhand", "overhead"] {
        let c = clip(&f, k);
        let g: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
        let hit = hit(c);
        // When each is at its quickest, about the blow.
        let peak = |j: &str| { let j = bone(&f, j); (hit.saturating_sub(9)..(hit + 7).min(g.len() - 1)).max_by(|a, b| degrees(g[a + 1][j].r, g[*a][j].r).total_cmp(&degrees(g[b + 1][j].r, g[*b][j].r))).unwrap() };
        let (hips, chest, hand) = (peak("pelvis"), peak("spine_05"), peak("hand_r"));
        assert!(hips <= chest && chest <= hand && hips < hand, "{k}: hips at {hips}, chest at {chest}, hand at {hand}");
        // The hips go into it: a hand's breadth ahead and more.
        let far = g[hit][bone(&f, "pelvis")].t[1] - g[hit - 7][bone(&f, "pelvis")].t[1];
        assert!(far < -0.10, "{k}: the hips go {far} m");
        // The point sweeps a wide arc, in pictures enough to see: none of them half of it.
        let tip: Vec<V3> = g.iter().map(|g| { let (h, s) = (g[bone(&f, "hand_r")].t, g[bone(&f, "grip_r")]); add(h, mul(unit(sub(s.point([0., 0., 1.]), s.t)), 0.9)) }).collect();
        let way: Vec<f32> = (0..tip.len() - 1).map(|i| len(sub(tip[i + 1], tip[i]))).collect();
        let quick = way.iter().copied().fold(0f32, f32::max);
        let at = way.iter().position(|w| *w == quick).unwrap();
        let cut = way[at..].iter().take_while(|w| **w > quick * 0.35).count() + way[..at].iter().rev().take_while(|w| **w > quick * 0.35).count();
        assert!((4..=9).contains(&cut), "{k}: {cut} pictures of the cut");
        assert!(quick * c.fps > 11., "{k}: the point goes {} m a second", quick * c.fps);
    }
}

#[test]
fn a_blow_ends_at_rest_and_is_never_frozen() {
    let mut text = SWORD.to_string();
    for k in STRIKES { text += &format!("f.clip('{k}').strike('{k}', start='Guard').then('Guard')\n"); }
    let f = one(&text);
    let guard = &clip(&f, "Guard").frames[0];
    for k in STRIKES {
        let c = clip(&f, k);
        let n = c.frames.len();
        assert!((0.6..=2.3).contains(&c.length()), "{k} takes {} s", c.length());
        for i in 0..n - 1 { let d = moved(&f, &c.frames[i], &c.frames[i + 1]); assert!(d > 1e-4, "{k}: pictures {i} and {} of {n} are the same", i + 1) }
        // It slows down into its guard, and is that at its end, wherever it stands by then.
        let step = |i: usize| moved(&f, &c.frames[i], &c.frames[i + 1]);
        assert!(step(n - 2) < 0.012, "{k}: its last picture jumps {} m", step(n - 2));
        for (j, (a, b)) in c.frames[n - 1].iter().zip(guard).enumerate().skip(2) { assert!(degrees(a.r, b.r) < 4., "{k}: {} ends {} degrees off its guard", f.joints[j].name, degrees(a.r, b.r)) }
    }
}

#[test]
fn a_blade_of_a_few_points_by_a_finely_wound_handle_is_a_sword_still() {
    let f = one(r#"
f = Figure("SK_A")
f.human(masc=.8, tris=6000)
f.socket("grip_r", "hand_r")
f.add(solid.box((.02, .05, .7), at=(0, 0, .42)), "Steel", at="grip_r")
f.add(solid.cyl(.0135, .13, seg=24).add(solid.rope(path.helix(.0135, .11, 14), r=.0012).move(at=(0, 0, -.055))), "Wire", at="grip_r")
f.grip("hand_r")
f.done()
f.clip("Cut").strike("slash")
"#);
    // It strikes from a sword's guard and goes home to it, not to a pair of fists.
    let c = clip(&f, "Cut");
    for p in [&c.frames[0], c.frames.last().unwrap()] {
        let g = globals(&f.joints, p);
        let (l, r, chin) = (g[bone(&f, "hand_l")].t[2], g[bone(&f, "hand_r")].t[2], g[bone(&f, "head")].t[2]);
        assert!(r < chin - 0.25 && l < chin - 0.2, "its hands are at {l} and {r}, its head at {chin}");
    }
}
