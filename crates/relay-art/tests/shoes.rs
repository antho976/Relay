//! Shoes and gloves made on the body that wears them: closed, on the floor, and with nothing of the
//! foot or the hand to be seen through them however it moves.

use relay_art::engine::Engine;
use relay_art::rig::math::{axis, inv, norm, qmul};
use relay_art::rig::motion::measure;
use relay_art::rig::{globals, Clip, Figure};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use std::collections::HashMap;
use std::sync::Arc;

const SHOES: [&str; 6] = ["ankle", "riding", "combat", "shoe", "turnshoe", "sandal"];
const HEELED: [&str; 6] = ["pump", "bootie", "dress_boot", "thigh_boot", "wedge", "heeled_sandal"];
const GLOVES: [&str; 5] = ["fitted", "fingerless", "work", "gauntlet", "mitten"];
const MOVES: &str = "f.clip('Walk', loop=True).walk(1.4)\nf.clip('Run', loop=True).walk(4)\nf.clip('Crouch', loop=True).walk(1, crouch=.25)\n";

fn figure(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}\n{text}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}\n{text}")).remove(0).figure.clone()
}
fn body(who: &str, on: &str, clips: &str) -> Arc<Figure> { figure(&format!("f = Figure('SK_A')\nf.human({who}tris=8000)\n{on}\nf.done()\n{clips}")) }
fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}
fn clip<'a>(f: &'a Figure, name: &str) -> &'a Clip { f.clips.iter().find(|c| c.name == name).unwrap() }
fn bone(f: &Figure, name: &str) -> usize { f.joints.iter().position(|j| j.name == name).unwrap_or_else(|| panic!("no {name}")) }

/// The faces of the part of this name, by its points.
fn part(f: &Figure, name: &str) -> Vec<[u32; 3]> {
    let k = f.parts.iter().position(|p| p == name).unwrap_or_else(|| panic!("no part {name}: {:?}", f.parts)) as u32;
    let of = f.mesh.u32s("part").unwrap();
    f.mesh.tris().enumerate().filter(|(t, _)| of[*t] == k).map(|(_, v)| v).collect()
}
/// Those of a shoe's or a glove's outer side.
fn outside(f: &Figure, name: &str) -> Vec<[u32; 3]> {
    let (k, of, worn) = (f.parts.iter().position(|p| p == name).unwrap() as u32, f.mesh.u32s("part").unwrap(), f.mesh.u32s("worn").unwrap());
    f.mesh.tris().enumerate().filter(|(t, _)| of[*t] == k && worn[*t] % 2 == 0).map(|(_, v)| v).collect()
}
/// Those of the body itself, its skin.
fn skin(f: &Figure) -> Vec<[u32; 3]> { let of = f.mesh.u32s("part").unwrap(); f.mesh.tris().enumerate().filter(|(t, _)| of[*t] == 0).map(|(_, v)| v).collect() }
fn faces(tris: &[[u32; 3]], at: &[V3]) -> Vec<[V3; 3]> { tris.iter().map(|t| t.map(|v| at[v as usize])).collect() }
fn low(tris: &[[u32; 3]], at: &[V3]) -> f32 { tris.iter().flatten().map(|v| at[*v as usize][2]).fold(f32::MAX, f32::min) }

/// Sides of the largest piece of it that belong to one face only, by where their ends are: a rim, or a hole.
fn open(f: &Figure, tris: &[[u32; 3]]) -> Vec<[V3; 2]> {
    let key = |v: u32| f.mesh.positions[v as usize].map(|x| (x * 1e5).round() as i32);
    let mut ids: HashMap<[i32; 3], usize> = HashMap::new();
    let tris: Vec<[usize; 3]> = tris.iter().map(|t| t.map(|v| { let n = ids.len(); *ids.entry(key(v)).or_insert(n) })).filter(|t| t[0] != t[1] && t[1] != t[2] && t[0] != t[2]).collect();
    let mut at = vec![[0.; 3]; ids.len()];
    ids.iter().for_each(|(k, i)| at[*i] = k.map(|x| x as f32 * 1e-5));
    let mut up: Vec<usize> = (0..ids.len()).collect();
    fn root(up: &mut [usize], mut i: usize) -> usize { while up[i] != i { up[i] = up[up[i]]; i = up[i] } i }
    for t in &tris { for i in 1..3 { let (a, b) = (root(&mut up, t[0]), root(&mut up, t[i])); up[a] = b } }
    let mut many: HashMap<usize, usize> = HashMap::new();
    for t in &tris { *many.entry(root(&mut up, t[0])).or_default() += 1 }
    let most = many.into_iter().max_by_key(|x| x.1).unwrap().0;
    let mut sides: HashMap<[usize; 2], u32> = HashMap::new();
    for t in tris.iter().filter(|t| root(&mut up, t[0]) == most) { for i in 0..3 { let (a, b) = (t[i], t[(i + 1) % 3]); *sides.entry([a.min(b), a.max(b)]).or_default() += 1 } }
    sides.into_iter().filter(|(_, n)| *n == 1).map(|(e, _)| e.map(|i| at[i])).collect()
}

/// The most that the skin near a shoe or a glove is outside of it with nothing over it, in a pose.
fn bare(skin: &[[u32; 3]], outer: &Bvh, all: &Bvh, near: &[bool], at: &[V3]) -> f32 {
    skin.iter().filter(|t| t.iter().all(|v| near[*v as usize])).map(|t| {
        let [a, b, c] = t.map(|v| at[v as usize]);
        let (p, n) = (mul(add(add(a, b), c), 1. / 3.), unit(cross(sub(b, a), sub(c, a))));
        // What shows is skin that has the outside of the shoe right behind it: it came out through it.
        if all.ray(add(p, mul(n, 1e-4)), n, 0.03).is_some() { return 0. }
        outer.ray(p, mul(n, -1.), 0.012).map_or(0., |h| { let [a, b, c] = outer.triangles()[h.tri as usize]; if dot(n, unit(cross(sub(b, a), sub(c, a)))) > 0.5 { h.t } else { 0. } })
    }).fold(0., f32::max)
}

#[test]
fn every_kind_stands_flat_on_the_floor_and_hides_the_foot() {
    for kind in SHOES {
        let f = body("", &format!("f.shoes('{kind}', 'Leather')"), "");
        for side in ["l", "r"] {
            let own = part(&f, &format!("{}_{side}", names(&f, side)));
            let at = &f.mesh.positions;
            assert!(low(&own, at).abs() < 5e-4, "{kind}_{side} stands at {}", low(&own, at));
            // It rests on an area, not on a point.
            let flat: f32 = faces(&own, at).iter().filter(|t| t.iter().all(|p| p[2] < 0.0015)).map(|[a, b, c]| len(cross(sub(*b, *a), sub(*c, *a))) / 2.).sum();
            assert!(flat > 0.0025, "{kind}_{side} rests on {} cm2", flat * 1e4);
            // Of the bare foot nothing is left but where a sandal shows it.
            let (sole, ball) = (low(&own, at) + f.lift, globals(&f.joints, &f.rest())[bone(&f, &format!("ball_{side}"))].t);
            let toes = faces(&skin(&f), at).iter().filter(|t| t.iter().all(|p| p[2] < sole + 0.05 && p[1] < ball[1] && (p[0] > 0.) == (side == "l"))).count();
            if kind != "sandal" { assert_eq!(toes, 0, "{kind}_{side}: {toes} faces of its toes are left") } else { assert!(toes > 20, "a sandal hides the toes") }
        }
        assert!(low(&f.mesh.tris().collect::<Vec<_>>(), &f.mesh.positions) > -5e-4, "{kind}: something is under the floor");
    }
}

/// What the part of a shoe or a glove on this side is called.
fn names(f: &Figure, side: &str) -> String {
    f.parts.iter().find_map(|p| p.strip_suffix(&format!("_{side}"))).unwrap_or_else(|| panic!("{:?}", f.parts)).to_string()
}

#[test]
fn an_upper_is_one_closed_skin_with_a_toe_box() {
    for kind in ["ankle", "riding", "combat", "shoe", "turnshoe"] {
        let f = body("", &format!("f.shoes('{kind}', 'Leather', stitch=False)"), "");
        let own = part(&f, &format!("{}_l", names(&f, "l")));
        // Open nowhere but at its top and where the sole is.
        let foot = globals(&f.joints, &f.rest())[bone(&f, "foot_l")].t;
        let holes: Vec<_> = open(&f, &own).into_iter().filter(|[a, b]| { let z = (a[2] + b[2]) / 2.; z > f.lift + 0.02 && z < foot[2] - 0.035 }).collect();
        assert!(holes.is_empty(), "{kind}: {} open sides, one at {:?}", holes.len(), holes[0]);
        // Across the toes its top is one rounded line, with no valleys as between five toes.
        let ball = globals(&f.joints, &f.rest())[bone(&f, "ball_l")].t;
        let tree = Bvh::new(faces(&own, &f.mesh.positions));
        let y = ball[1] - 0.035;
        let tops: Vec<f32> = (-9..=9).filter_map(|i| tree.ray([ball[0] + i as f32 * 0.003, y, 0.3], [0., 0., -1.], 0.3).map(|h| 0.3 - h.t)).collect();
        let turns = tops.windows(3).filter(|w| w[1] < w[0] - 3e-4 && w[1] < w[2] - 3e-4).count();
        assert!(tops.len() > 14 && turns == 0, "{kind}: {turns} valleys in {tops:?}");
    }
}

#[test]
fn soles_stay_on_the_floor_and_nothing_comes_through_as_it_moves() {
    for kind in SHOES {
        let f = body("", &format!("f.shoes('{kind}', 'Leather')"), MOVES);
        let name = names(&f, "l");
        let own = [part(&f, &format!("{name}_l")), part(&f, &format!("{name}_r"))];
        let hide = skin(&f);
        for c in &f.clips {
            let said = measure(&f, c).findings;
            assert!(said.is_empty(), "{kind} {}: {said:?}", c.name);
            let mut lowest = Vec::new();
            for i in (0..c.frames.len()).step_by(3) {
                let at = f.posed(&c.frames[i], &[]);
                let z = own.iter().map(|o| low(o, &at)).fold(f32::MAX, f32::min);
                assert!(z > -0.012, "{kind} {} {i}: {z} m under the floor", c.name);
                lowest.push(z);
                // Between two bare toes the bed of a sandal is seen under them.
                for (o, side) in own.iter().zip(["_l", "_r"]) {
                    let near: Vec<bool> = f.skin.iter().map(|h| { let n = &f.joints[h[0].0 as usize].name; n.ends_with(side) && ["foot", "ball", "calf"].iter().any(|b| n.starts_with(b) && (*b != "ball" || kind != "sandal")) }).collect();
                    let outer: Vec<[u32; 3]> = outside(&f, &format!("{name}{side}"));
                    let out = bare(&hide, &Bvh::new(faces(&outer, &at)), &Bvh::new(faces(o, &at)), &near, &at);
                    assert!(out < 0.002, "{kind} {} {i}: skin is {out} m out of it", c.name);
                }
            }
            // One of the two is on the floor all the time in a walk.
            if c.name == "Walk" { assert!(lowest.iter().all(|z| *z < 0.012), "{kind}: it floats: {lowest:?}") }
        }
    }
}

#[test]
fn the_right_one_is_the_left_one_mirrored() {
    for on in ["f.shoes('combat', 'Leather')", "f.shoes('sandal', 'Leather')", "f.shoes('heeled_sandal', 'Leather')", "f.gloves('work', 'Leather')", "f.gloves('mitten', 'Leather')"] {
        let f = body("", on, "");
        let name = names(&f, "l");
        let (l, r) = (part(&f, &format!("{name}_l")), part(&f, &format!("{name}_r")));
        assert_eq!(l.len(), r.len(), "{on}");
        let tree = Bvh::new(faces(&r, &f.mesh.positions));
        let off = l.iter().flatten().map(|v| { let p = f.mesh.positions[*v as usize]; tree.nearest([-p[0], p[1], p[2]], 0.1).map_or(0.1, |h| h.0) }).fold(0f32, f32::max);
        assert!(off < 0.0015, "{on}: {off} m apart");
    }
}

#[test]
fn they_fit_bodies_of_every_size() {
    for who in ["height=1.2, ", "height=1.55, masc=0, ", "height=2.0, muscle=.9, ", "weight=1., ", "weight=0., masc=0, "] {
        for kind in ["riding", "shoe"] {
            let f = body(who, &format!("f.shoes('{kind}', 'Leather')\nf.gloves('fitted', 'Leather')"), "f.clip('Walk', loop=True).walk(1.2)\n");
            for side in ["l", "r"] {
                let own: Vec<_> = f.parts.iter().filter(|p| p.ends_with(&format!("_{side}"))).map(|p| (p.clone(), part(&f, p))).collect();
                assert_eq!(own.len(), 2, "{who}{:?}", f.parts);
                let shoe = own.iter().map(|o| low(&o.1, &f.mesh.positions)).fold(f32::MAX, f32::min);
                assert!(shoe.abs() < 5e-4, "{who}{kind}: {shoe}");
            }
            let bad = measure(&f, clip(&f, "Walk")).findings;
            assert!(bad.is_empty(), "{who}{kind}: {bad:?}");
        }
    }
}

#[test]
fn a_body_stands_higher_by_its_soles_and_its_root_does_not() {
    let (bare, shod) = (body("", "", MOVES), body("", "f.shoes('combat', 'Leather')", MOVES));
    let up = |name: &str| globals(&shod.joints, &shod.rest())[bone(&shod, name)].t[2] - globals(&bare.joints, &bare.rest())[bone(&bare, name)].t[2];
    assert!(shod.lift > 0.015 && (up("head") - shod.lift).abs() < 1e-4 && (up("foot_l") - shod.lift).abs() < 1e-4, "{} {}", shod.lift, up("head"));
    assert!(up("root").abs() < 1e-6);
    // It walks as fast as it did.
    let v = |f: &Figure| measure(f, clip(f, "Walk")).ground_speed.unwrap();
    assert!((v(&bare) - v(&shod)).abs() < 0.08, "{} {}", v(&bare), v(&shod));
    assert_eq!(body("", "f.shoes('combat', 'Leather', lift=0)", "").lift, 0.);
}

#[test]
fn a_set_of_clips_is_clean_in_boots() {
    let f = body("masc=.8, ", "f.shoes('ankle', 'Leather')", "f.locomotion(walk=1.4, run=4)\n");
    for c in &f.clips { let bad = measure(&f, c).findings; assert!(bad.is_empty(), "{}: {bad:?}", c.name) }
}

#[test]
fn trousers_go_into_a_boot_and_over_a_shoe() {
    let on = |kind: &str| body("", &format!("f.add(cloth.wear('trousers', on=f), 'Denim')\nf.shoes('{kind}', 'Leather')"), "");
    let legs = |f: &Figure| low(&part(f, "Denim"), &f.mesh.positions);
    let (boot, shoe) = (on("riding"), on("shoe"));
    assert!(legs(&boot) > legs(&shoe) + 0.06, "in a boot they end at {}, over a shoe at {}", legs(&boot), legs(&shoe));
}

#[test]
fn a_gloved_hand_holds_as_a_bare_one_does() {
    let made = |on: &str| body("masc=.8, ", &format!(r#"f.shoes("combat", "Leather")
{on}
f.socket("grip_r", "hand_r")
f.add(solid.cyl(.015, .34).join(solid.box((.02, .05, 1.0), at=(0, 0, .68))), "Steel", at="grip_r")
f.grip("hand_r")
f.grip("hand_l", "grip_r")"#), "f.clip('Idle', loop=True).idle(2)\nf.clip('Cut').strike('slash')\n");
    let said = |f: &Figure, c: &Clip| measure(f, c).findings.into_iter().map(|x| x.check.to_string()).collect::<Vec<_>>();
    let bare = made("");
    for kind in GLOVES {
        let f = made(&format!("f.gloves('{kind}', 'Leather')"));
        let (steel, name) = (part(&f, "Steel"), f.parts.iter().find(|p| p.contains("glove") || p.contains("gauntlet") || p.contains("mitten")).unwrap().rsplit_once('_').unwrap().0.to_string());
        for c in &f.clips {
            let was = said(&bare, clip(&bare, &c.name));
            let new: Vec<_> = said(&f, c).into_iter().filter(|x| !was.contains(x)).collect();
            assert!(new.is_empty(), "{kind} {}: {new:?}", c.name);
            for i in (0..c.frames.len()).step_by(10) {
                let at = f.posed(&c.frames[i], &[]);
                let tree = Bvh::new(faces(&steel, &at));
                for side in ["l", "r"] {
                    let near = part(&f, &format!("{name}_{side}")).iter().flatten().filter(|v| tree.nearest(at[**v as usize], 0.004).is_some()).count();
                    assert!(near > 12, "{kind} {} {i}: hand_{side} holds nothing", c.name);
                }
            }
        }
    }
}

#[test]
fn a_glove_covers_the_hand_in_a_fist() {
    for kind in ["fitted", "mitten", "gauntlet"] {
        let f = body("", &format!("f.gloves('{kind}', 'Leather')\nf.hand('hand_l', 'fist')"), "f.clip('Idle', loop=True).idle(1)\n");
        let at = f.posed(&clip(&f, "Idle").frames[0], &[]);
        let fingers = skin(&f).iter().filter(|t| t.iter().all(|v| { let n = &f.joints[f.skin[*v as usize][0].0 as usize].name; ["index", "middle", "ring", "pinky", "thumb"].iter().any(|b| n.starts_with(b)) })).count();
        assert_eq!(fingers, 0, "{kind}: {fingers} faces of its fingers are left");
        assert!(at.iter().flatten().all(|x| x.is_finite()));
    }
    let f = body("", "f.gloves('fingerless', 'Leather')", "");
    let tips = skin(&f).iter().filter(|t| t.iter().all(|v| f.joints[f.skin[*v as usize][0].0 as usize].name.starts_with("middle_03"))).count();
    assert!(tips > 10, "fingerless gloves hide the tips");
}

#[test]
fn a_word_that_is_wrong_is_answered_with_what_may_be_said() {
    let on = |call: &str| fault(&format!("f = Figure('SK_A')\nf.human(tris=6000)\nf.{call}\nf.done()\n"));
    for (call, says) in [
        ("shoes('ankel', 'Leather')", vec!["ankle", "riding", "sandal"]),
        ("shoes('ankle', 'Leather', toe='round-ish')", vec!["toe", "pointed", "square"]),
        ("shoes('ankle', 'Leather', heel=3)", vec!["heel", "0.24"]),
        ("shoes('ankle', 'Leather', lacing=True)", vec!["lacing", "laces"]),
        ("shoes('ankle', 'Leather', mats={'soul': 'Rubber'})", vec!["soul", "sole"]),
        ("shoes('sandal', 'Leather', heel=.05)", vec!["heel", "sole"]),
        ("shoes('sandal', 'Leather', heel=.09)", vec!["heeled_sandal"]),
        ("shoes('heeled_sandal', 'Leather', laces=True)", vec!["laces", "heeled_sandal", "straps"]),
        ("shoes('heeled_sandal', 'Leather', heel=.02)", vec!["heel", "sandal"]),
        ("shoes('pump', 'Leather', shape='stileto')", vec!["shape", "stiletto", "wedge"]),
        ("shoes('ankle', 'Leather', shape='stiletto')", vec!["shape", "high heel", "heel="]),
        ("shoes('pump', 'Leather', heel=.23)", vec!["heel", "platform"]),
        ("shoes('pump', 'Leather', lift=.05)", vec!["lift", "platform"]),
        ("shoes('pump', 'Leather', laces=True)", vec!["laces", "pump"]),
        ("shoes('sandal', 'Leather', straps=40)", vec!["straps", "6"]),
        ("shoes('ankle', 'Leather')\nf.shoes('shoe', 'Leather')", vec!["shoes on already"]),
        ("gloves('fited', 'Leather')", vec!["fitted", "mitten"]),
        ("gloves('fitted', 'Leather', fingers=2)", vec!["fingers"]),
    ] {
        let e = on(call);
        assert!(says.iter().all(|s| e.contains(s)), "{call}: {e}");
        assert!(e.contains("t.star:"), "{call} does not say where: {e}");
    }
    // A body with no hands or feet to put them on.
    let none = |call: &str| fault(&format!("f = Figure('SK_A')\nf.bone('root', None, (0, 0, 0))\nf.add(solid.box((1, 1, 1)), 'Steel', bone='root')\nf.{call}\nf.done()\n"));
    for call in ["shoes('ankle', 'Leather')", "gloves('fitted', 'Leather')"] { assert!(none(call).contains(call.split('(').next().unwrap()), "{}", none(call)) }
}

#[test]
fn odd_measures_break_nothing() {
    for on in [
        "f.shoes('riding', 'Leather', high=.95, cuff=.25, slouch=1, loose=.06, straps=6)", "f.shoes('shoe', 'Leather', high=-.08, sole=.002, heel=.002, long=0)",
        "f.shoes('combat', 'Leather', sole=.12, heel=.14, toe='pointed', long=.15, straps=4)", "f.shoes('sandal', 'Leather', straps=0)", "f.shoes('sandal', 'Leather', straps=6, high=.9, sole=.06)",
        "f.shoes('turnshoe', 'Leather', laces=True, cuff=.2, cap=True, lugs=True, fine=.3)",
        "f.shoes('pump', 'Leather', heel=.05, toe='round')", "f.shoes('pump', 'Leather', heel=.12, high=.1, long=.05)", "f.shoes('thigh_boot', 'Leather', high=1.7, heel=.15, platform=.05)", "f.shoes('riding', 'Leather', heel=.12, shape='wedge', slouch=.8, cuff=.1)", "f.shoes('wedge', 'Leather', platform=.09, heel=.16, fine=.3)",
        "f.shoes('heeled_sandal', 'Leather', straps=0)", "f.shoes('heeled_sandal', 'Leather', straps=6, high=.9, heel=.14, platform=.04)", "f.shoes('heeled_sandal', 'Leather', shape='wedge', heel=.06, fine=.3)",
        "f.gloves('fitted', 'Leather', cuff=.3, flare=.12, thick=.02, fingers=.2, straps=3, pads=True)", "f.gloves('mitten', 'Leather', fingers=.4, cuff=.01, fine=.3)", "f.gloves('gauntlet', 'Leather', thick=.0005, flare=0)",
    ] {
        let f = body("", on, "");
        assert!(f.mesh.positions.iter().flatten().all(|x| x.is_finite() && x.abs() < 3.), "{on}");
        assert!(f.skin.iter().all(|h| (h.iter().map(|x| x.1).sum::<f32>() - 1.).abs() < 1e-3), "{on}");
    }
}

/// The lowest of these faces' points ahead of, or behind, a place along the foot; the figure faces -y.
fn lowest(tris: &[[u32; 3]], at: &[V3], ahead: bool, y: f32) -> f32 {
    tris.iter().flatten().map(|v| at[*v as usize]).filter(|p| (p[1] < y) == ahead).map(|p| p[2]).fold(f32::MAX, f32::min)
}

#[test]
fn a_high_heel_stands_the_foot_up_and_turns_no_bone() {
    let bare = body("masc=.1, ", "", "");
    let mut steep = Vec::new();
    for on in HEELED.map(|k| format!("f.shoes('{k}', 'Leather')")).into_iter().chain(["f.shoes('combat', 'Leather', heel=.10, platform=.02)".into(), "f.shoes('ankle', 'Leather', heel=.09)".into()]) {
        let f = body("masc=.1, ", &on, "");
        let g = globals(&f.joints, &f.rest());
        let was = globals(&bare.joints, &bare.rest());
        for side in ["l", "r"] {
            let own = part(&f, &format!("{}_{side}", names(&f, side)));
            let (foot, ball) = (bone(&f, &format!("foot_{side}")), bone(&f, &format!("ball_{side}")));
            // It stands on its heel and under its ball at once.
            for ahead in [true, false] { let z = lowest(&own, &f.mesh.positions, ahead, g[foot].t[1]); assert!(z.abs() < 0.001, "{on}: {} is at {z}", if ahead { "its sole" } else { "its heel" }) }
            // The ankle is far higher over the ball than it was, and is not turned.
            let (high, low) = (g[foot].t[2] - g[ball].t[2], was[foot].t[2] - was[ball].t[2]);
            assert!(high > low + 0.025, "{on}: the ankle is {high} over the ball, and {low} barefoot");
            assert!(g[foot].r.iter().zip(was[foot].r).all(|(a, b)| (a - b).abs() < 1e-5), "{on} turns a bone");
        }
        assert!(f.pitch > 15. && f.pitch < 62. && f.high > 0.03 && (g[bone(&f, "head")].t[2] - was[bone(&bare, "head")].t[2] - f.high).abs() < 1e-3, "{on}: {} {}", f.pitch, f.high);
        steep.push(f.pitch);
    }
    // A higher heel stands steeper, a platform under the ball takes it back.
    let at = |more: &str| body("masc=.1, ", &format!("f.shoes('pump', 'Leather', {more})"), "").pitch;
    assert!(at("heel=.06") < at("heel=.09") && at("heel=.09") < at("heel=.12") && at("heel=.12, platform=.04") < at("heel=.12") - 5., "{steep:?}");
    for kind in SHOES { assert_eq!(body("", &format!("f.shoes('{kind}', 'Leather')"), "").pitch, 0., "{kind} is no high heel") }
}

#[test]
fn a_heeled_body_walks_and_acts_with_nothing_amiss() {
    for kind in HEELED {
        let f = body("masc=.1, ", &format!("f.shoes('{kind}', 'Leather')"), &format!("{MOVES}f.clip('Turn').walk(1.3, turn=60)\nf.clip('Idle', loop=True).idle(2)\nf.clip('Slash').strike('slash')\nk = f.clip('Kneel')\nk.go('kneel')\nk.go('stand')\n"));
        let name = names(&f, "l");
        let own = [part(&f, &format!("{name}_l")), part(&f, &format!("{name}_r"))];
        for c in &f.clips {
            let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| ["slide", "ground", "touch", "jump", "balance", "hinge"].contains(&x.check)).collect();
            assert!(bad.is_empty(), "{kind} {}: {bad:?}", c.name);
            for i in (0..c.frames.len()).step_by(3) {
                let at = f.posed(&c.frames[i], &[]);
                let z = own.iter().map(|o| low(o, &at)).fold(f32::MAX, f32::min);
                assert!(z > -0.012, "{kind} {} {i}: {z} m under the floor", c.name);
                if ["Walk", "Idle", "Turn"].contains(&c.name.as_str()) { assert!(z < 0.012, "{kind} {} {i}: it floats {z} m up", c.name) }
            }
        }
    }
    // Shorter steps than barefoot, at the same speed.
    let long = |on: &str| { let f = body("masc=.1, ", on, "f.clip('Walk', loop=True).walk(1.3)\n"); clip(&f, "Walk").length() };
    assert!(long("f.shoes('pump', 'Leather')") < long("") * 0.95);
}

#[test]
fn clips_go_from_bare_feet_to_heels_and_back() {
    let dir = std::env::temp_dir().join(format!("relay-art-heels-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let clips = "f.clip('Walk', loop=True).walk(1.4)\nk = f.clip('Kneel')\nk.go('kneel')\nk.go('stand')\n";
    for (name, on) in [("bare", ""), ("heels", "f.shoes('pump', 'Leather')")] { std::fs::write(dir.join(format!("{name}.glb")), relay_art::rig::glb::write(&body("height=1.8, ", on, clips))).unwrap() }
    for (from, on) in [("bare", "f.shoes('pump', 'Leather')"), ("heels", ""), ("heels", "f.shoes('bootie', 'Leather')")] {
        let e = Engine::default();
        let r = e.recipe("t.star", &format!("f = Figure('SK_A')\nf.human(tris=8000, height=1.66)\n{on}\nf.done()\nf.clip('Walk', loop=True).use('{from}.glb', 'Walk')\nf.clip('Kneel').use('{from}.glb', 'Kneel')\n")).unwrap();
        let f = e.figures(Some(&dir), &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure.clone();
        for c in &f.clips {
            let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| ["ground", "touch", "balance", "slide"].contains(&x.check)).collect();
            assert!(bad.is_empty(), "{from} to {on:?}, {}: {bad:?}", c.name);
        }
    }
    // A file keeps that it stands in heels, and takes no second pair.
    let e = Engine::default();
    let r = e.recipe("t.star", "f = Figure('SK_A')\nf.base('heels.glb')\nf.shoes('ankle', 'Leather')\nf.done()\n").unwrap();
    let said = e.figures(Some(&dir), &r, &[]).err().map(|e| e.to_string()).unwrap_or_default();
    assert!(said.contains("high heels already"), "{said}");
    std::fs::remove_dir_all(&dir).ok();
}

/// A body of a few bars and no more: its feet are one bar each, or an egg, or have claws that reach under the floor.
fn grown(foot: &str, on: &str) -> Arc<Figure> {
    figure(&format!("f = Figure('SK_A')\nf.skeleton('biped', height=1.8)\nf.cap('pelvis', 'spine_05', .12, .12, melt=.04)\nf.cap('neck_01', 'head', .055, .05)\nf.cap('clavicle_l', 'upperarm_l', .05, .055, both=True)\nf.cap('upperarm_l', 'lowerarm_l', .05, .04, both=True)\nf.cap('lowerarm_l', 'hand_l', .04, .03, both=True)\nf.cap('thigh_l', 'calf_l', .08, .055, both=True)\nf.cap('calf_l', 'foot_l', .05, .035, both=True)\n{foot}\nf.grow(cell=.012, tris=6000)\n{on}\nf.done()\nf.clip('Walk', loop=True).walk(1.2)\nf.clip('Low', loop=True).walk(.8, crouch=.25)\n"))
}

#[test]
fn a_shoe_hangs_on_its_own_leg_and_stands_on_the_floor_on_any_body() {
    let longest = |f: &Figure| skin(f).iter().map(|t| { let p = t.map(|v| f.mesh.positions[v as usize]); len(sub(p[0], p[1])).max(len(sub(p[1], p[2]))).max(len(sub(p[2], p[0]))) }).fold(0f32, f32::max);
    let made = |who: &str, kind: &str| (format!("{who} {kind}"), body(&format!("'{who}', "), &format!("f.shoes('{kind}', 'Leather')"), "f.clip('Walk', loop=True).walk(1.2)\n"), longest(&body(&format!("'{who}', "), "", "")));
    let feet = [("bar", "f.cap('foot_l+0,.03,-.04', 'ball_l+0,-.04,.01', .033, .03, both=True)"), ("egg", "f.egg('foot_l+0,-.06,-.05', (.045, .13, .038), both=True)"), ("claw", "f.cap('foot_l+0,.04,-.05', 'ball_l', .036, .04, both=True)\nf.cap('ball_l', 'ball_l+0,-.09,-.02', .018, .01, melt=.006, both=True)")];
    let all = ["goblin", "dwarf", "giant", "child", "toon"].into_iter().flat_map(|w| ["sandal", "thigh_boot", "pump", "heeled_sandal"].map(|k| made(w, k)))
        .chain(feet.into_iter().flat_map(|(n, foot)| ["sandal", "bootie", "thigh_boot"].map(|k| (format!("grown {n} {k}"), grown(foot, &format!("f.shoes('{k}', 'Leather')")), longest(&grown(foot, ""))))));
    for (what, f, was) in all {
        for (side, other) in [("_l", "_r"), ("_r", "_l")] {
            let own = part(&f, &format!("{}{side}", names(&f, &side[1..])));
            let z = low(&own, &f.mesh.positions);
            assert!(z.abs() < 0.0015, "{what}{side} stands at {z}");
            // Where thighs meet the skin hangs a little on both, and the edge of a boot with it.
            let astray = own.iter().flatten().filter(|v| f.skin[**v as usize].iter().any(|(j, w)| { let n = &f.joints[*j as usize].name; *w > if n.starts_with("thigh") { 0.1 } else { 0.02 } && (n.ends_with(other) || ["hand", "index", "middle", "ring", "pinky", "thumb"].iter().any(|b| n.starts_with(b))) })).count();
            assert_eq!(astray, 0, "{what}{side}: points of it hang on the other leg or on a hand");
        }
        // Nor does a boot draw in the hand that hangs beside it.
        assert!(longest(&f) < was + 0.03, "{what}: a face of its skin is {} m long, barefoot none is over {was}", longest(&f));
        for c in &f.clips { let bad: Vec<_> = measure(&f, c).findings.into_iter().filter(|x| ["slide", "ground", "hinge", "jump"].contains(&x.check)).collect(); assert!(bad.is_empty(), "{what} {}: {bad:?}", c.name);
            // A leg of few long faces has points enough at the edge of a boot to bend with it.
            let out = relay_art::rig::poke::pokes(&f, c);
            assert!(out.is_empty(), "{what} {}: {out:?}", c.name);
        }
    }
}

#[test]
fn a_zip_runs_whole_from_the_ankle_to_the_top() {
    for kind in ["bootie", "dress_boot", "thigh_boot"] {
        let f = body("masc=.1, ", &format!("f.shoes('{kind}', 'Leather', mats={{'metal': 'Brass'}})"), "");
        let (k, of) = (f.mats.iter().position(|m| m == "Brass").unwrap() as u32, f.mesh.u32s("mat").unwrap());
        // How high each face of its metal on the left leg reaches, one after another with nothing between them.
        let mut spans: Vec<[f32; 2]> = f.mesh.tris().enumerate().filter(|(t, v)| of[*t] == k && f.mesh.positions[v[0] as usize][0] > 0.).map(|(_, v)| { let z = v.map(|v| f.mesh.positions[v as usize][2]); [z[0].min(z[1]).min(z[2]), z[0].max(z[1]).max(z[2])] }).collect();
        spans.sort_unstable_by(|a, b| a[0].total_cmp(&b[0]));
        let mut top = spans[0][1];
        for [a, b] in &spans { assert!(*a < top + 0.002, "{kind}: its zip stops at {top} and goes on at {a}"); top = top.max(*b) }
        let edge = part(&f, &format!("{}_l", names(&f, "l"))).iter().flatten().map(|v| f.mesh.positions[*v as usize][2]).fold(0f32, f32::max);
        assert!(top > edge - 0.03, "{kind}: its zip ends at {top}, its leather at {edge}");
    }
}

/// Findings of these checks in every clip of a figure.
fn told(f: &Figure, checks: &[&str]) -> Vec<String> {
    f.clips.iter().flat_map(|c| measure(f, c).findings.into_iter().filter(|x| checks.contains(&x.check)).map(move |x| format!("{}: {} {}", c.name, x.check, x.message))).collect()
}

#[test]
fn a_heeled_sandal_shows_the_foot_it_stands_up() {
    for who in ["", "masc=.1, ", "'goblin', ", "'dwarf', "] {
        let f = body(who, "f.shoes('heeled_sandal', 'Leather')", "f.clip('Walk', loop=True).walk(1.2)\n");
        let g = globals(&f.joints, &f.rest());
        for (side, sign) in [("l", 1f32), ("r", -1.)] {
            let own = part(&f, &format!("{}_{side}", names(&f, side)));
            let (foot, ball) = (g[bone(&f, &format!("foot_{side}"))].t, g[bone(&f, &format!("ball_{side}"))].t);
            // Bare at the toes and at the heel, and nothing of it is left out.
            let hide: Vec<[V3; 3]> = faces(&skin(&f), &f.mesh.positions).into_iter().filter(|t| t.iter().all(|p| p[0] * sign > 0.)).collect();
            let (toes, heel) = (hide.iter().filter(|t| t.iter().all(|p| p[1] < ball[1] - 0.01 && p[2] < ball[2] + 0.05)).count(), hide.iter().filter(|t| t.iter().all(|p| p[1] > foot[1] && p[2] < foot[2])).count());
            assert!(toes > 20 && heel > 5, "{who}{side}: {toes} faces of its toes and {heel} of its heel are seen");
            // Leather over the toes and round the ankle, none on the instep between them.
            let at = |y: [f32; 2], z: [f32; 2]| own.iter().flatten().map(|v| f.mesh.positions[*v as usize]).filter(|p| (y[0]..y[1]).contains(&p[1]) && (z[0]..z[1]).contains(&p[2])).count();
            assert!(at([ball[1] - 0.05, ball[1] + 0.02], [ball[2] + 0.005, ball[2] + 0.06]) > 20, "{who}{side}: no strap over the toes");
            assert!(at([foot[1] - 0.06, foot[1] + 0.06], [foot[2] - 0.01, foot[2] + 0.06]) > 20, "{who}{side}: no strap round the ankle");
            // The sole of the foot lies on its bed, not in it, as it walks too.
            let near: Vec<bool> = f.skin.iter().map(|h| { let n = &f.joints[h[0].0 as usize].name; n.ends_with(&format!("_{side}")) && n.starts_with("foot") }).collect();
            let c = clip(&f, "Walk");
            for i in (0..c.frames.len()).step_by(4) {
                let at = f.posed(&c.frames[i], &[]);
                let tree = Bvh::new(faces(&own, &at));
                let out = bare(&skin(&f), &Bvh::new(faces(&outside(&f, &format!("{}_{side}", names(&f, side))), &at)), &tree, &near, &at);
                assert!(out < 0.002, "{who}{side} {i}: skin is {out} m out of it");
            }
        }
    }
}

#[test]
fn it_sits_back_on_its_heels_and_stays_over_what_carries_it() {
    for who in ["masc=.1, ", "'elf', masc=.1, weight=.3, ", "'giant', masc=.1, weight=.3, ", "'giant', masc=.5, weight=1, ", "'dwarf', masc=.1, weight=.3, "] {
        // It stays there a while; not a giant or a dwarf, whose insteps are so thick that the soles over them are not seen to carry.
        let clips = format!("k = f.clip('Heels')\nk.go('heels'{})\nk.go('stand')\n", if who.starts_with('\'') && !who.contains("elf") { "" } else { ", hold=1" });
        for on in ["", "f.shoes('pump', 'Leather')"].into_iter().skip(usize::from(who.contains("dwarf"))) {
            let bad = told(&body(who, on, &clips), &["balance", "jump"]);
            assert!(bad.is_empty(), "{who}{on}: {bad:?}");
        }
    }
}

#[test]
fn no_hand_jumps_as_a_body_lets_itself_down() {
    let clips = "k = f.clip('Lie')\nk.go('lie')\nk.go('stand')\n";
    for (who, on) in [("'elf', masc=.1, weight=.3, ", ""), ("'elf', masc=.1, weight=.3, ", "f.shoes('pump', 'Leather')"), ("height=.8, masc=.1, ", "f.shoes('pump', 'Leather')"), ("height=1.66, masc=.1, ", ""), ("height=1.7, legs=1.15, masc=.1, ", ""), ("height=1.7, legs=.88, masc=.3, ", "")] {
        let bad = told(&body(who, on, clips), &["jump", "balance"]);
        assert!(bad.is_empty(), "{who}{on}: {bad:?}");
    }
}

#[test]
fn what_comes_through_is_told_by_the_size_of_the_body() {
    use relay_art::rig::poke::pokes;
    // Half a metre tall, its other leg is nearer to a boot than a person's skin is to a sleeve: that is nothing come through.
    for who in ["height=.54, masc=.1, ", "height=.54, ", "'goblin', height=.54, "] {
        let bad = told(&body(who, "f.shoes('thigh_boot', 'Leather')", "f.clip('Walk', loop=True).walk(.4)\nk = f.clip('Kneel')\nk.go('kneel')\nk.go('stand')\n"), &["poke"]);
        assert!(bad.is_empty(), "{who}: {bad:?}");
    }
    // And what does is found on it as on a person: trousers that hang on the hips alone, with legs that walk out of them.
    for (tall, speed) in [(1.8, 1.4), (0.54, 0.4)] {
        // With the skin of its legs left on, which is cut away under trousers: of a shin that is not there nothing but a rim at the ankle comes out.
        let mut f = (*body(&format!("height={tall}, masc=.1, "), "f.add(cloth.wear('trousers', on=f), 'Denim', hide=False)", &format!("f.clip('Walk', loop=True).walk({speed})\n"))).clone();
        let hips = bone(&f, "pelvis") as u16;
        let own: Vec<u32> = part(&f, "Denim").into_iter().flatten().collect();
        own.iter().for_each(|v| f.skin[*v as usize] = relay_art::rig::hang(vec![(hips, 1.)]));
        // Its legs go out of them a degree a frame, one ahead and one behind: of a walk's frames the few that are looked at may miss it.
        let g = globals(&f.joints, &f.rest());
        let legs = [("thigh_l", -1f32), ("thigh_r", 1.)].map(|(n, s)| (bone(&f, n), s));
        let swung = |i: usize| { let mut p = f.rest(); for (j, s) in legs { p[j].r = norm(qmul(inv(g[f.joints[j].parent.unwrap()].r), qmul(axis([1., 0., 0.], (s * i as f32).to_radians()), g[j].r))) } p };
        let frames = (0..=30).map(swung).collect();
        f.clips[0].frames = frames;
        let (all, k) = (pokes(&f, &f.clips[0]), tall / 1.8);
        assert!(all.first().is_some_and(|p| p.garment == "Denim" && p.mm > 20. * k && p.cm2 > 200. * k * k), "{tall}: {all:?}");
        assert!(!told(&f, &["poke"]).is_empty(), "{tall}");
    }
}

#[test]
fn a_hem_over_a_shoe_goes_with_the_ankle_in_a_kneel() {
    // Not a giant: of so few triangles, what is over its hips shows through close trousers in a kneel.
    for (who, on) in [("masc=.8, ", "pump"), ("'elf', ", "pump"), ("masc=.9, height=1.9, ", "shoe")] {
        let f = body(who, &format!("f.add(cloth.wear('trousers', on=f), 'Denim')\nf.shoes('{on}', 'Leather')"), "k = f.clip('Kneel')\nk.go('kneel')\nk.go('stand')\n");
        let bad = told(&f, &["poke"]);
        assert!(bad.is_empty(), "{who}{on}: {bad:?}");
    }
}

#[test]
fn a_body_that_lies_down_is_refused_close_shoes_and_told_why() {
    let legs = |s: &str, x: f32| format!("f.bone('thigh_{s}', 'pelvis', at=({x},.95,.3))\nf.bone('calf_{s}', 'thigh_{s}', at=({x},.5,.3))\nf.bone('foot_{s}', 'calf_{s}', at=({x},.08,.3))\nf.bone('ball_{s}', 'foot_{s}', at=({x},-.05,.3))\nf.cap('thigh_{s}', 'calf_{s}', .08, .055)\nf.cap('calf_{s}', 'foot_{s}', .055, .04)\nf.cap('foot_{s}', 'ball_{s}', .04, .03)\n");
    for kind in ["pump", "thigh_boot", "ankle"] {
        let e = fault(&format!("f = Figure('SK_A')\nf.bone('pelvis', at=(0,1.0,.3))\nf.bone('head', 'pelvis', at=(0,1.6,.3))\n{}{}f.cap('pelvis', 'head', .13, .1, melt=.04)\nf.grow(cell=.012, tris=20000)\nf.shoes('{kind}', 'Leather')\nf.done()\n", legs("l", 0.1), legs("r", -0.1)));
        assert!(e.contains("does not stand up") && e.contains("lay it down in a clip"), "{kind}: {e}");
    }
}

#[test]
fn a_shape_of_a_base_moves_the_points_put_in_for_a_boot_too() {
    use relay_art::rig::Morph;
    let dir = std::env::temp_dir().join(format!("relay-art-shapes-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let mut was = (*grown("f.cap('foot_l+0,.03,-.04', 'ball_l+0,-.04,.01', .033, .03, both=True)", "")).clone();
    // All of it to one side: then a point that stays behind tears its faces.
    was.morphs = vec![Morph { name: "aside".into(), moves: (0..was.mesh.vertices() as u32).map(|v| (v, [0.02, 0., 0.])).collect() }];
    std::fs::write(dir.join("base.glb"), relay_art::rig::glb::write(&was)).unwrap();
    // The body's own points, by what they are of.
    let points = |f: &Figure| { let (k, of) = (f.mats.iter().position(|m| m == "Skin").unwrap() as u32, f.mesh.u32s("mat").unwrap()); let mut v: Vec<u32> = f.mesh.tris().enumerate().filter(|(t, _)| of[*t] == k).flat_map(|(_, v)| v).collect(); v.sort_unstable(); v.dedup(); v };
    let e = Engine::default();
    let r = e.recipe("t.star", "f = Figure('SK_A')\nf.base('base.glb')\nf.shoes('thigh_boot', 'Leather', hide=False)\nf.done()\n").unwrap();
    let f = e.figures(Some(&dir), &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure.clone();
    std::fs::remove_dir_all(&dir).ok();
    assert!(points(&f).len() > points(&was).len() + 50, "nothing was put in: {} and {}", points(&f).len(), points(&was).len());
    let by: HashMap<u32, V3> = f.morphs.iter().find(|m| m.name == "aside").unwrap().moves.iter().copied().collect();
    let still = points(&f).into_iter().filter(|v| by.get(v).is_none_or(|d| (d[0] - 0.02).abs() > 1e-4)).count();
    assert_eq!(still, 0, "{still} of {} points of its skin stay where they are", points(&f).len());
}
