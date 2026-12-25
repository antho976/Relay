//! Bodies made whole: that they are closed, rigged and alive, and that limbs keep their shape as
//! they bend.

use relay_art::engine::Engine;
use relay_art::rig::helpers::drive;
use relay_art::rig::math::{axis, degrees, inv, norm, qmul, Trs};
use relay_art::tex::{paint::pixels, Kind};
use relay_art::rig::{globals, Clip, Figure};
use relay_mesh::math::{add, cross, dot, len, mul, sub, V3};
use std::sync::Arc;

fn made(text: &str) -> Vec<Arc<Figure>> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().map(|m| m.figure).collect()
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

/// The rest pose with one bone turned, round its own line (0) or so that it goes toward `way`,
/// and the helpers where that puts them.
fn bent(f: &Figure, bone: &str, to: &str, way: Option<V3>, degrees: f32) -> Vec<Trs> {
    let g = globals(&f.joints, &f.rest());
    let (j, k) = (f.joint(bone).unwrap(), f.joint(to).unwrap());
    let line = sub(g[k].t, g[j].t);
    let q = axis(way.map_or(line, |w| cross(line, w)), degrees.to_radians());
    let mut c = Clip { name: String::new(), fps: 30., looped: false, frames: vec![f.rest()], morphs: Vec::new(), notes: Vec::new(), ..Clip::default() };
    c.frames[0][j].r = norm(qmul(f.joints[j].rest.r, qmul(inv(g[j].r), qmul(q, g[j].r))));
    drive(f, &mut c);
    c.frames.remove(0)
}

/// How much of the room the skin round a joint fills at rest it still does in a pose: that skin's
/// volume seen from the joint.
fn kept(f: &Figure, pose: &[Trs], joint: &str, reach: f32) -> f32 {
    let j = f.joint(joint).unwrap();
    let still = globals(&f.joints, &f.rest())[j].t;
    let own: Vec<[u32; 3]> = f.mesh.tris().filter(|t| len(sub(mul(t.iter().fold([0.; 3], |s, v| add(s, f.mesh.positions[*v as usize])), 1. / 3.), still)) < reach).collect();
    assert!(own.len() > 100, "{joint}: {}", own.len());
    let of = |at: &[V3], o: V3| own.iter().map(|t| { let [a, b, c] = t.map(|v| sub(at[v as usize], o)); dot(a, cross(b, c)) / 6. }).sum::<f32>();
    of(&f.posed(pose, &[]), globals(&f.joints, pose)[j].t) / of(&f.mesh.positions, still)
}

const FORE: V3 = [0., -1., 0.];
const UP: V3 = [0., 0., 1.];
type Bend = (&'static str, &'static str, &'static str, Option<V3>, f32, f32);
const BENDS: [Bend; 13] = [
    ("elbow 90", "lowerarm_l", "hand_l", Some(FORE), 90., 0.08),
    ("elbow 130", "lowerarm_l", "hand_l", Some(FORE), 130., 0.08),
    ("palm turned 90", "hand_l", "middle_01_l", None, 90., 0.10),
    ("palm turned 160", "hand_l", "middle_01_l", None, 160., 0.10),
    ("wrist 70", "hand_l", "middle_01_l", Some(UP), 70., 0.06),
    ("arm up 100", "upperarm_l", "lowerarm_l", Some(UP), 100., 0.12),
    ("arm forward 80", "upperarm_l", "lowerarm_l", Some(FORE), 80., 0.12),
    ("arm rolled 80", "upperarm_l", "lowerarm_l", None, 80., 0.12),
    ("knee 90", "calf_l", "foot_l", Some([0., 1., 0.]), 90., 0.10),
    ("knee 130", "calf_l", "foot_l", Some([0., 1., 0.]), 130., 0.10),
    ("hip 90", "thigh_l", "calf_l", Some(FORE), 90., 0.15),
    ("hip back 30", "thigh_l", "calf_l", Some([0., 1., 0.]), 30., 0.15),
    ("thigh rolled 45", "thigh_l", "calf_l", None, 45., 0.15),
];

/// Elbows, knees, wrists, shoulders and hips keep most of what a plain bend takes from them.
#[test]
fn limbs_keep_their_shape() {
    let [plain, one, two] = ["", "f.twist()", "f.twist(count=2)"].map(|t| made(&format!("f = Figure('SK_A')\nf.human(tris=12000)\n{t}\n")).remove(0));
    assert_eq!([&plain, &one, &two].map(|f| f.joints.len()), [56, 56 + 16, 56 + 22]);
    for (name, bone, to, way, by, reach) in BENDS {
        let [a, b, c] = [&plain, &one, &two].map(|f| kept(f, &bent(f, bone, to, way, by), bone, reach));
        println!("{name:16} {a:.3} {b:.3} {c:.3}");
        // Of what was lost at least a quarter is back, and nothing swells. What a second bone in the forearm gives back is
        // further up it than this looks: here it may be a little behind one alone.
        assert!(1. - b < (1. - a).max(0.) * 0.75 + 0.01 && c > b - 0.02 && b < 1.05, "{name}: {a:.3}, {b:.3}, {c:.3}");
    }
    // All the way up the forearm two are the better.
    let [b, c] = [&one, &two].map(|f| kept(f, &bent(f, "hand_l", "middle_01_l", None, 160.), "hand_l", 0.22));
    println!("palm turned 160, all of the forearm: {b:.3} {c:.3}");
    assert!(c > b, "{b:.3}, {c:.3}");
    // At rest they change nothing, and none hangs on more than four bones.
    let still = one.posed(&one.rest(), &[]);
    assert!(still.iter().zip(one.mesh.positions.iter()).all(|(a, b)| len(sub(*a, *b)) < 1e-5));
    assert!(one.skin.iter().all(|h| h.iter().filter(|x| x.1 > 0.).count() <= 4 && (h.iter().map(|x| x.1).sum::<f32>() - 1.).abs() < 1e-4));
}

/// The helpers follow in every clip, move with one taken from another body, and in a body read
/// back from a file.
#[test]
fn helpers_follow_in_clips() {
    let root = std::env::temp_dir().join(format!("relay-art-helpers-{}", std::process::id()));
    std::fs::create_dir_all(&root).unwrap();
    let a = made("f = Figure('SK_A')\nf.human(tris=6000)\nf.twist()\nf.clip('Walk', loop=True).walk(1.3)\nf.clip('Turn', .2).key(.1, 'hand_l', rot=(59.3, 35.9, -59.3))\n").remove(0);
    let g = |f: &Figure, c: &str| { let p = f.clip(c).unwrap().frames[3].clone(); globals(&f.joints, &p) };
    // The palm turned: the bone by the wrist goes round with it, the elbow's does not.
    let turned = |j: &str| degrees(qmul(g(&a, "Turn")[a.joint(j).unwrap()].r, inv(globals(&a.joints, &a.rest())[a.joint(j).unwrap()].r)));
    assert!((turned("lowerarm_twist_01_l") - turned("hand_l")).abs() < 3. && turned("hand_l") > 95. && turned("lowerarm_l") < 0.1, "{} {}", turned("lowerarm_twist_01_l"), turned("hand_l"));
    std::fs::write(root.join("a.glb"), relay_art::rig::glb::write(&a)).unwrap();
    let e = Engine::default();
    let r = e.recipe("t.star", "b = Figure('SK_B')\nb.base('a.glb', clips=False)\nb.twist()\nb.clip('Walk', loop=True).walk(1.3)\nc = Figure('SK_C')\nc.human('goblin', tris=6000)\nc.twist(count=2)\nc.clip('Walk', loop=True).use('a.glb', 'Walk')\n").unwrap();
    let made = e.figures(Some(&root), &r, &[]).unwrap_or_else(|e| panic!("{e}"));
    let (b, c) = (&made[0].figure, &made[1].figure);
    assert_eq!(b.joints.len(), a.joints.len(), "its own helpers are used, not made again");
    let (x, y) = (g(&a, "Walk"), g(b, "Walk"));
    for j in ["lowerarm_twist_01_l", "calf_half_r", "upperarm_twist_01_r", "hand_half_l"] {
        let (p, q) = (x[a.joint(j).unwrap()], y[b.joint(j).unwrap()]);
        // How far the arms hang from the hips goes by the points of the skin there, and a file has those at a seam twice.
        assert!(len(sub(p.t, q.t)) < 2e-3 && degrees(qmul(p.r, inv(q.r))) < 1., "{j}: {p:?} {q:?}");
    }
    // Half way between the thigh and the shin of the body it went to.
    let z = g(c, "Walk");
    let r = |j: &str| qmul(z[c.joint(j).unwrap()].r, inv(globals(&c.joints, &c.rest())[c.joint(j).unwrap()].r));
    let (up, mid, low) = (r("thigh_r"), r("calf_half_r"), r("calf_r"));
    assert!((degrees(qmul(mid, inv(up))) - degrees(qmul(low, inv(up))) / 2.).abs() < 0.5);
    std::fs::remove_dir_all(&root).ok();
}

/// Every kind stands closed and rigged; its face moves, and no lip hangs on to the other.
#[test]
fn every_kind_is_whole() {
    use relay_art::rig::human::{build::KINDS, head::SHAPES};
    let shapes: String = SHAPES.iter().map(|s| format!("f.face('{s}')\n")).collect();
    for (i, kind) in KINDS.iter().enumerate() {
        let face = ["{}", "{'jaw_wide': .5}", "{'lips': 1, 'mouth_wide': 1}", "{'lips': -1, 'mouth_wide': -1, 'jaw_long': 1}"][i % 4];
        let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=16000, face={face})\n{shapes}")).remove(0);
        let found = relay_art::rig::check::check(&f);
        assert!(found.is_empty(), "{kind}: {found:?}");
        let (lo, hi) = f.mesh.bounds().unwrap();
        assert!(lo[2].abs() < 0.005 && (lo[0] + hi[0]).abs() < 1e-4 && (12_000..20_000).contains(&f.mesh.faces()), "{kind}: {lo:?} {hi:?} {}", f.mesh.faces());
        assert_eq!(f.morphs.len(), SHAPES.len());
        let tall = (hi[2] / 1.75).max(1.);
        // The mouth's inside opens as wide as the lips do; skin goes with what is beside it.
        let mouth = f.mats.iter().position(|m| m == "Mouth").unwrap() as u32;
        let skin: Vec<[u32; 3]> = f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|x| *x.1 != mouth).map(|x| x.0).collect();
        for (k, m) in f.morphs.iter().enumerate() {
            let by: Vec<f32> = (0..f.morphs.len()).map(|x| f32::from(x == k)).collect();
            let at = f.posed(&f.rest(), &by);
            assert!(m.moves.len() > 40, "{kind} {}: {}", m.name, m.moves.len());
            for [a, b] in skin.iter().flat_map(|t| [[t[0], t[1]], [t[1], t[2]], [t[2], t[0]]]) {
                let l = |p: &[V3]| len(sub(p[a as usize], p[b as usize]));
                let was = l(&f.mesh.positions);
                assert!(was > 0.012 * tall || l(&at) - was < 0.014 * tall, "{kind} {}: an edge at {:?} to {:?} goes from {was} to {}", m.name, f.mesh.positions[a as usize], f.mesh.positions[b as usize], l(&at));
            }
        }
    }
}

#[test]
fn a_body_is_painted_where_it_is() {
    let f = made("f = Figure('SK_A')\nf.human(tris=8000, masc=.2)\nf.hair('bob')\nf.texture(tex.body(f, skin='#c68a6b', eyes='#2050c0', lips='#c02030'), size=512)\n").remove(0);
    let maps = f.maps.as_ref().unwrap();
    let uv = f.mesh.v2s("uv").unwrap();
    let (side, png) = pixels(maps.get(Kind::Color).unwrap()).unwrap();
    // The place whose colour has most of what is asked for. Hair has a picture of its own, and no place in this one.
    let mat = f.mesh.u32s("mat").unwrap();
    let most = |of: &dyn Fn([f32; 3]) -> f32| {
        (0..f.mesh.faces()).filter(|t| !f.mats[mat[*t] as usize].ends_with("Hair")).map(|t| {
            let c: [usize; 2] = std::array::from_fn(|k| { let x = (0..3).map(|i| uv[t * 3 + i][k]).sum::<f32>() / 3.; (if k == 1 { 1. - x } else { x } * side as f32) as usize });
            (of(png[c[1].min(side - 1) * side + c[0].min(side - 1)].map(f32::from)), f.mesh.positions[f.mesh.face_verts(t)[0] as usize])
        }).max_by(|a, b| a.0.total_cmp(&b.0)).unwrap()
    };
    let (red, lips) = most(&|c| c[0] - c[1].max(c[2]));
    let (blue, iris) = most(&|c| c[2] - c[0]);
    let up = iris[2] - lips[2];
    assert!(red > 60. && blue > 40. && lips[0].abs() < 0.035 && (0.015..0.05).contains(&iris[0].abs()) && (0.04..0.10).contains(&up), "{red} at {lips:?}, {blue} at {iris:?}");
}

#[test]
fn a_painted_body_wears_shorts_and_a_top() {
    for kind in ["human", "child", "dwarf", "goblin", "giant"] {
        let f = made(&format!("f = Figure('SK_U')\nf.human('{kind}', tris=8000)\nf.texture(tex.body(f, under='#10e010', eyes='#502010'), size=512)\n")).remove(0).in_strands();
        let uv = f.mesh.v2s("uv").unwrap();
        let (side, png) = pixels(f.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap();
        let g = globals(&f.joints, &f.rest());
        let at = |n: &str| g[f.joint(n).unwrap()].t;
        let (hip, knee, neck, hand) = (at("thigh_l"), at("calf_l"), at("neck_01"), at("hand_l"));
        // Areas, right and wrong: a triangle smaller than a pixel has none of its own.
        let (mut on, mut off) = ([0.; 2], [0.; 2]);
        let add = |to: &mut [f32; 2], ok: bool, t: usize| to[usize::from(!ok)] += len(f.mesh.face_normal_raw(t));
        for t in 0..f.mesh.faces() {
            let c: [usize; 2] = std::array::from_fn(|k| { let x = (0..3).map(|i| uv[t * 3 + i][k]).sum::<f32>() / 3.; ((if k == 1 { 1. - x } else { x } * side as f32) as usize).min(side - 1) });
            let c = png[c[1] * side + c[0]];
            let green = c[1] > 80 && c[1] as i32 > 2 * c[0].max(c[2]) as i32;
            let p = f.mesh.positions[f.mesh.face_verts(t)[0] as usize];
            let q = [p[0].abs(), p[1], p[2]];
            let tall = neck[2] - hip[2];
            // The whole trunk from the hips to the chest, and nothing of the hands, shins or head.
            if q[0] < hip[0].abs() * 0.9 && q[2] > hip[2] - 0.1 * tall && q[2] < neck[2] - 0.35 * tall {
                add(&mut on, green, t);
            }
            if q[2] < knee[2] || q[2] > neck[2] + 0.2 * tall || len(sub(q, [hand[0].abs(), hand[1], hand[2]])) < 0.2 * tall {
                add(&mut off, !green, t);
            }
        }
        assert!(on[0] > 0. && off[0] > on[0] && on[1] < on[0] * 2e-3 && off[1] < off[0] * 2e-3, "{kind}: covered {on:?}, bare {off:?}");
    }
}

#[test]
fn what_is_wrong_is_said() {
    let head = "f = Figure('SK_X')\nf.human()\n";
    for (text, says) in [
        ("f = Figure('SK_X')\nf.human('gobln')\n", "goblin"),
        ("f = Figure('SK_X')\nf.human(face={'nose': 1})\n", "nose_long"),
        ("f = Figure('SK_X')\nf.skeleton('biped')\nf.human()\n", "comes first"),
        ("f = Figure('SK_X')\nf.skeleton('biped')\nf.hair('bob')\n", "human()"),
        (&format!("{head}f.hair('bobb')\n"), "bob"),
        (&format!("{head}f.face('smil')\n"), "smile"),
        (&format!("{head}f.cap('hand_l', 'index_01_l', .02)\n"), "both=True"),
        (&format!("{head}f.twist(count=9)\n"), "1, 2 or 3"),
        ("f = Figure('SK_X')\nf.human('child')\nf.texture(tex.body(f, top=False))\n", "younger than 18"),
        ("f = Figure('SK_X')\nf.bone('root')\nf.add(solid.box((1, 1, 1)), 'A')\nf.twist()\n", "upperarm_l"),
    ] {
        let e = fault(text);
        assert!(e.contains(says), "{e}\nwanted: {says}");
    }
}

/// How many of its triangles hang on a hand or on a foot, both sides.
fn at_ends(f: &Figure, is: &[&str]) -> usize {
    let on: Vec<bool> = f.skin.iter().map(|w| { let most = w.iter().max_by(|a, b| a.1.total_cmp(&b.1)).unwrap(); is.iter().any(|n| f.joints[most.0 as usize].name.starts_with(n)) }).collect();
    f.mesh.tris().filter(|t| t.iter().all(|v| on[*v as usize])).count()
}

/// Eyes, teeth, lashes and the head are paid for out of the number that was asked for, and what is small keeps hands that close.
#[test]
fn a_figure_keeps_to_its_triangles_and_a_small_one_has_hands() {
    for (tris, hands, feet) in [(6000, 700, 650), (7000, 850, 780), (9000, 1100, 1000), (40000, 7000, 5800)] {
        let f = made(&format!("f = Figure('SK_A')\nf.human(height=1.8, masc=.8, tris={tris})\n")).remove(0);
        let all = f.mesh.tris().count();
        let (h, t) = (at_ends(&f, &["hand_", "thumb", "index", "middle", "ring", "pinky"]), at_ends(&f, &["foot_", "ball_"]));
        eprintln!("{tris}: {all}, hands {h}, feet {t}");
        assert!(all <= tris + tris / 40 && all >= tris - tris / 12, "{tris}: {all}");
        assert!(h >= hands && t >= feet, "{tris}: hands {h}, feet {t}");
    }
}

/// Head, hands, feet and trunk have triangles of their own: another nose moves no point of a finger, a toe or a knee.
#[test]
fn a_change_to_one_part_leaves_the_others_as_they_were() {
    let part = |f: &Figure, is: &[&str], lower: f32| -> std::collections::BTreeSet<[[u32; 3]; 3]> {
        let on: Vec<bool> = f.skin.iter().map(|w| w.iter().filter(|(b, _)| is.iter().any(|n| f.joints[*b as usize].name.starts_with(n))).map(|x| x.1).sum::<f32>() > lower).collect();
        f.mesh.tris().filter(|t| t.iter().all(|v| on[*v as usize])).map(|t| { let mut p = t.map(|v| f.mesh.positions[v as usize].map(f32::to_bits)); p.sort_unstable(); p }).collect()
    };
    let hand = ["thumb", "index", "middle", "ring", "pinky"];
    let toes = ["ball", "bigtoe", "indextoe", "middletoe", "ringtoe", "littletoe"];
    let trunk = ["pelvis", "spine_01", "spine_02", "spine_03", "thigh", "calf"];
    for tris in [12_000, 40_000] {
        let [a, nose] = ["", "face={'nose_long': .8, 'jaw_wide': -.6, 'eye_size': .5}, "].map(|x| made(&format!("f = Figure('SK_A')\nf.human(height=1.8, {x}tris={tris})\nf.done()\n")).remove(0));
        for (what, is) in [("hands", &hand[..]), ("feet", &toes[..]), ("trunk", &trunk[..])] {
            let (x, y) = (part(&a, is, 0.999), part(&nose, is, 0.999));
            assert!(x.len() > 200 && x == y, "{tris}, another nose, {what}: {} of {} are others", x.symmetric_difference(&y).count(), x.len());
        }
        assert_ne!(part(&a, &["head"], 0.999), part(&nose, &["head"], 0.999));
    }
}
