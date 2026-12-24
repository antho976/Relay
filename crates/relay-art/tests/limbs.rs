//! Hands and feet seen close: skin that bends without tearing, fingers that are held by their own
//! bones, toes with gaps between them, nails, and more of the pictures than the rest of the body.

use relay_art::engine::Engine;
use relay_art::rig::Figure;
use relay_mesh::math::{cross, dot, len, sub, unit, V3};
use std::sync::Arc;

fn made(text: &str) -> Vec<Arc<Figure>> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().map(|m| m.figure).collect()
}

/// What of a point is held by the bones whose names begin so.
fn by(f: &Figure, v: usize, is: &[&str]) -> f32 {
    f.skin[v].iter().filter(|(j, _)| is.iter().any(|n| f.joints[*j as usize].name.starts_with(n))).map(|x| x.1).sum()
}

#[test]
fn a_hand_closes_and_opens_without_tearing() {
    let f = made("f = Figure('SK_A')\nf.human(height=1.8)\nf.done()\nfor n in ['fist', 'spread', 'point', 'flat']: f.clip('H_' + n, seconds=.2).hand('hand_l', n, start=0, end=.2, fade=.01)\n").remove(0);
    let hand: Vec<[u32; 3]> = f.mesh.tris().filter(|t| t.iter().all(|v| f.mesh.positions[*v as usize][0] > 0. && by(&f, *v as usize, &["hand", "thumb", "index", "middle", "ring", "pinky"]) > 0.9)).collect();
    assert!(hand.len() > 3000, "{}", hand.len());
    for c in &f.clips {
        let p: Vec<V3> = f.posed(&c.frames[c.frames.len() / 2], &[]);
        let at = |t: &[u32; 3], p: &[V3]| t.map(|v| p[v as usize]);
        let normal = |[a, b, c]: [V3; 3]| cross(sub(b, a), sub(c, a));
        // No edge is drawn out to a string, and no face is a splinter that was none.
        let mut long: Vec<f32> = hand.iter().flat_map(|t| { let (a, b) = (at(t, &p), at(t, &f.mesh.positions)); (0..3).map(move |k| len(sub(a[k], a[(k + 1) % 3])) / len(sub(b[k], b[(k + 1) % 3]))) }).collect();
        long.sort_by(f32::total_cmp);
        assert!(long[long.len() - long.len() / 500 - 1] < 2.6 && long[long.len() - 1] < 6., "{}: {} {}", c.name, long[long.len() - long.len() / 500 - 1], long[long.len() - 1]);
        // Faces beside each other look about the same way: skin folded through itself looks back.
        let mut edges = std::collections::HashMap::new();
        let mut folded = 0;
        for t in &hand {
            let n = unit(normal(at(t, &p)));
            for k in 0..3 {
                let e = (t[k].min(t[(k + 1) % 3]), t[k].max(t[(k + 1) % 3]));
                if let Some(o) = edges.insert(e, n) { folded += usize::from(dot(o, n) < -0.75) }
            }
        }
        assert!(folded * 250 < hand.len(), "{}: {folded} of {}", c.name, hand.len());
    }
}

#[test]
fn a_finger_is_held_by_its_own_bones() {
    let f = made("f = Figure('SK_A')\nf.human(height=1.8)\nf.done()\n").remove(0);
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    for n in ["thumb", "index", "middle", "ring", "pinky"] {
        let j = f.joint(&format!("{n}_03_l")).unwrap();
        let at = g[j].t;
        let near: Vec<usize> = (0..f.mesh.vertices()).filter(|v| len(sub(f.mesh.positions[*v], at)) < 0.03 && f.skin[*v].iter().any(|(b, w)| *b as usize == j && *w > 0.6)).collect();
        assert!(near.len() > 60, "{n}: {}", near.len());
        assert!(near.iter().all(|v| by(&f, *v, &[n]) > 0.98), "{n}: {:?}", near.iter().map(|v| by(&f, *v, &[n])).fold(1f32, f32::min));
    }
}

#[test]
fn toes_are_apart_and_have_nails() {
    let f = made("f = Figure('SK_A')\nf.human(height=1.8)\nf.done()\nf.texture(tex.body(f), size=1024)\n").remove(0);
    let ball = relay_art::rig::globals(&f.joints, &f.rest())[f.joint("ball_l").unwrap()].t;
    // Along the line the toes end on, seen from above: over five of them and down between.
    let skin = relay_mesh::bvh::Bvh::of(&f.mesh);
    let most = (0..14).map(|i| {
        let high: Vec<f32> = (0..160).filter_map(|n| { let t = n as f32 / 159.; skin.ray([ball[0] - 0.047 + 0.1 * t, ball[1] - 0.074 + 0.06 * t + 0.003 * i as f32, 0.1], [0., 0., -1.], 0.12).map(|h| 0.1 - h.t) }).collect();
        // A top counts once the skin has gone down over a millimetre from the last.
        let (mut n, mut up, mut last) = (0, true, 0f32);
        for h in high { if up { if h > last { last = h } else if h < last - 0.0013 { n += 1; up = false; last = h } } else if h < last { last = h } else if h > last + 0.0013 { up = true; last = h } }
        n
    }).max().unwrap();
    assert!(most >= 5, "{most}");
    // Hands and feet have more pixels a metre than the shins.
    let uv = f.mesh.v2s("uv").unwrap();
    let fine = |is: &[&str]| -> f32 {
        let (mut a, mut b) = (0f32, 0f32);
        for (t, v) in f.mesh.tris().enumerate().filter(|(_, v)| v.iter().all(|v| by(&f, *v as usize, is) > 0.95)) {
            let u = [0, 1, 2].map(|k| uv[t * 3 + k]);
            a += ((u[1][0] - u[0][0]) * (u[2][1] - u[0][1]) - (u[1][1] - u[0][1]) * (u[2][0] - u[0][0])).abs();
            let p = v.map(|v| f.mesh.positions[v as usize]);
            b += len(cross(sub(p[1], p[0]), sub(p[2], p[0])));
        }
        (a / b).sqrt()
    };
    let (hand, foot, shin) = (fine(&["hand", "middle"]), fine(&["foot", "ball"]), fine(&["calf"]));
    assert!(hand > shin * 1.7 && foot > shin * 1.7, "{hand} {foot} {shin}");
}

/// Measured as feet are: breadth of ball, waist and heel against its length, and an arch that a finger goes under. And the largest
/// on the shortest leg has its whole heel.
#[test]
fn a_foot_has_the_measures_of_one_and_no_hole() {
    for who in ["", "masc=0.1, height=1.66, ", "'goblin', ", "'dwarf', "] {
        let f = made(&format!("f = Figure('SK_A')\nf.human({who}tris=16000)\nf.done()\n")).remove(0);
        let g = relay_art::rig::globals(&f.joints, &f.rest());
        let (ankle, ball) = (g[f.joint("foot_l").unwrap()].t, g[f.joint("ball_l").unwrap()].t);
        let on: Vec<usize> = (0..f.mesh.faces()).filter(|t| f.mesh.face_verts(*t).iter().all(|v| { let p = f.mesh.positions[*v as usize]; p[0] > 0. && p[2] < ankle[2] })).collect();
        let mut edges = std::collections::BTreeMap::new();
        for t in &on { let v = f.mesh.face_verts(*t); for k in 0..3 { let (a, b) = (v[k], v[(k + 1) % 3]); *edges.entry((a.min(b), a.max(b))).or_insert(0) += 1 } }
        let low = |v: u32| f.mesh.positions[v as usize][2] < 0.6 * ankle[2];
        assert!(!edges.iter().any(|((a, b), n)| *n == 1 && low(*a) && low(*b)), "{who}: a hole");
        if who.contains('\'') { continue }
        let points: Vec<V3> = on.iter().flat_map(|t| f.mesh.face_verts(*t).to_vec()).map(|v| f.mesh.positions[v as usize]).collect();
        let (toe, heel) = points.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[1]), b.max(p[1])));
        let long = heel - toe;
        let wide = |share: f32| { let (a, b) = points.iter().filter(|p| ((heel - p[1]) / long - share).abs() < 0.05).fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[0]), b.max(p[0]))); (b - a) / long };
        let (at_ball, at_heel) = ([0.62, 0.67, 0.72].map(wide).into_iter().fold(0., f32::max), wide(0.14));
        assert!((0.35..0.42).contains(&at_ball) && (0.23..0.30).contains(&at_heel), "{who}: ball {at_ball}, heel {at_heel}");
        // Under the inner side, between heel and ball.
        let arch = points.iter().filter(|p| ((heel - p[1]) / long - 0.42).abs() < 0.04 && p[0] < ball[0] - 0.02).map(|p| p[2]).fold(f32::MAX, f32::min);
        assert!(arch > 0.007, "{who}: {arch}");
    }
}

/// Where a limb meets the trunk its skin runs over from the one to the other: no face between the two takes the whole of a swing.
#[test]
fn an_armpit_and_a_groin_are_not_drawn_out() {
    let f = made("f = Figure('SK_A')\nf.human(tris=12000)\nf.done()\nc = f.clip('Up', 1)\nc.key(1, 'upperarm_l', rot=(0, -80, 0))\nc.key(1, 'upperarm_r', rot=(0, 80, 0))\nc = f.clip('Lap', 1)\nc.key(1, 'thigh_l', rot=(-75, 0, 0))\nc.key(1, 'thigh_r', rot=(-75, 0, 0))\n").remove(0);
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    for (clip, bone, round) in [("Up", "upperarm_l", 0.16), ("Lap", "thigh_l", 0.18)] {
        let c = f.clip(clip).unwrap();
        let p = f.posed(c.frames.last().unwrap(), &[]);
        let at = g[f.joint(bone).unwrap()].t;
        let mut long: Vec<f32> = f.mesh.tris().filter(|t| len(sub(f.mesh.positions[t[0] as usize], at)) < round)
            .flat_map(|t| (0..3).map(move |k| (t[k] as usize, t[(k + 1) % 3] as usize)))
            .map(|(a, b)| (a, b, len(sub(f.mesh.positions[a], f.mesh.positions[b])))).filter(|e| e.2 > 0.004).map(|(a, b, l)| len(sub(p[a], p[b])) / l).collect();
        long.sort_by(f32::total_cmp);
        println!("{clip}: {:.2} at most, {:.2} but for one in a hundred, of {}", long[long.len() - 1], long[long.len() * 99 / 100], long.len());
        assert!(long[long.len() - 1] < 3.4 && long[long.len() * 99 / 100] < 2.6, "{clip}: {} {}", long[long.len() - 1], long[long.len() * 99 / 100]);
    }
}
