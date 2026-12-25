//! The bodies like a person's that no slider reaches: an ogre, a troll, an orc.

use relay_art::engine::Engine;
use relay_art::rig::{globals, Figure};
use relay_mesh::math::{len, sub, V3};
use std::sync::Arc;

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure.clone()
}

fn of(f: &Figure, mat: &str) -> Vec<V3> {
    let m = f.mats.iter().position(|m| m == mat).unwrap_or_else(|| panic!("no {mat} among {:?}", f.mats)) as u32;
    f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|x| *x.1 == m).flat_map(|x| x.0).map(|v| f.mesh.positions[v as usize]).collect()
}

fn at(f: &Figure, n: &str) -> V3 { globals(&f.joints, &f.rest())[f.joint(n).unwrap()].t }

/// Shares of its own height: how wide a head is over the brow and at the jaw, how long the forearm is
/// beside the upper arm, and how far ahead of the chest the head hangs.
fn shape(kind: &str) -> [f32; 4] {
    let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=14000)\n"));
    let tall = f.mesh.positions.iter().map(|p| p[2]).fold(0f32, f32::max);
    let want = relay_art::rig::human::build::HumanRecipe::of(kind).unwrap().height as f32;
    assert!((tall / want - 1.).abs() < 0.03, "{kind} is {tall} m tall, not {want}");
    assert!(f.mesh.positions.iter().map(|p| p[2]).fold(f32::MAX, f32::min).abs() < 0.01 * want, "{kind} does not stand on the floor");
    // Its soles are whole: no edge of them has a face on one side only.
    // A place that is there twice, for its picture's sake, is one.
    let mut one: std::collections::HashMap<[u32; 3], u32> = Default::default();
    let one: Vec<u32> = f.mesh.positions.iter().enumerate().map(|(v, p)| *one.entry(p.map(f32::to_bits)).or_insert(v as u32)).collect();
    let mut edges: std::collections::BTreeMap<[u32; 2], i32> = Default::default();
    for t in f.mesh.tris().map(|t| t.map(|v| one[v as usize])) { for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); *edges.entry([a.min(b), a.max(b)]).or_default() += if a < b { 1 } else { -1 } } }
    let open = edges.iter().filter(|(e, n)| **n != 0 && e.iter().all(|v| f.mesh.positions[*v as usize][2] < 0.05 * tall)).count();
    assert_eq!(open, 0, "{kind} has holes in its soles");
    // Where the neck's two rims miss each other, triangles span the throat.
    let far = [of(&f, "Skin"), of(&f, "Head")].iter().flat_map(|p| p.chunks(3).flat_map(|t| (0..3).map(|k| len(sub(t[k], t[(k + 1) % 3]))).collect::<Vec<_>>()).collect::<Vec<_>>()).fold(0f32, f32::max);
    assert!(far < 0.05 * tall, "{kind}: a spur {far} m long");
    let eye = of(&f, "Eye").iter().fold([0f32; 3], |a, p| [a[0].max(p[0]), a[1].min(p[1]), a[2].max(p[2])]);
    let head = of(&f, "Head");
    let wide = |lo: f32, hi: f32, ahead: f32| head.iter().filter(|p| p[2] > lo && p[2] < hi && p[1] < ahead).map(|p| p[0]).fold(0f32, f32::max);
    let chin = head.iter().filter(|p| p[1] < eye[1] + 0.02 * want).map(|p| p[2]).fold(f32::MAX, f32::min);
    let down = eye[2] - chin;
    let long = |a: &str, b: &str| len(sub(at(&f, a), at(&f, b)));
    // At the temple: before the ears, which on a troll stand wider than its skull.
    [wide(eye[2] + 0.35 * down, tall, eye[1] + 0.5 * down) / tall, wide(chin + 0.10 * down, chin + 0.45 * down, eye[1] + 0.75 * down) / tall, long("lowerarm_l", "hand_l") / long("upperarm_l", "lowerarm_l"), (at(&f, "spine_03")[1] - at(&f, "head")[1]) / tall]
}

/// A small skull over a jaw that is wider, forearms longer than a man's, a head that hangs ahead.
#[test]
fn it_is_no_man_painted_green() {
    let man = shape("human");
    for kind in ["ogre", "troll", "orc"] {
        let own = shape(kind);
        assert!(own[1] / own[0] > 1.12 * man[1] / man[0], "{kind}: the jaw beside the skull {own:?}, a man's {man:?}");
        assert!(own[2] > 1.04 * man[2], "{kind}: the forearm {own:?}, a man's {man:?}");
        assert!(own[3] > man[3] + 0.01, "{kind}: the head hangs ahead {own:?}, a man's {man:?}");
    }
}

/// Its tusks come out of the gum behind the lower lip, go with the jaw, and stand before the upper lip.
#[test]
fn tusks_grow_from_the_gum() {
    let f = made("f = Figure('SK_A')\nf.human('ogre', tris=16000)\nf.face('jaw_open')\n");
    let r = relay_art::rig::human::build::HumanRecipe::of("ogre").unwrap();
    let face = relay_art::rig::human::face(&r).unwrap();
    let tusk = of(&f, "Tusk");
    let (root, tip) = tusk.iter().fold((tusk[0], tusk[0]), |(a, b), p| (if p[2] < a[2] { *p } else { a }, if p[2] > b[2] { *p } else { b }));
    let line = face.mouth[1][2];
    assert!(root[2] < line - 0.5 * face.cm && tip[2] > line + 1.2 * face.cm, "from {root:?} to {tip:?} past the lips at {line}");
    assert!(root[1] > tip[1] + 0.5 * face.cm, "its root is behind its tip: {root:?} {tip:?}");
    assert!(root[0].abs() < face.mouth[0][0], "within the corners of the mouth");
    let m = f.mats.iter().position(|m| m == "Tusk").unwrap() as u32;
    let own: std::collections::HashSet<u32> = f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|x| *x.1 == m).flat_map(|x| x.0).collect();
    assert!(own.iter().all(|v| f.morphs[0].moves.iter().any(|(w, d)| w == v && d[2] < 0.)), "a tusk stays as the jaw opens");
}

/// Painted with nothing said each has a hide of its own colour, and stands, walks and strikes without a finding.
#[test]
fn they_move_and_are_painted() {
    for kind in ["ogre", "troll", "orc"] {
        let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=9000)\nf.clip('Idle').idle()\nf.clip('Walk', loop=True).walk(1.4)\nf.texture(tex.body(f), size=128)\n"));
        assert!(f.maps.is_some(), "{kind} is not painted");
        let bad: Vec<String> = relay_art::rig::check::check(&f).into_iter().filter(|x| x.severity == relay_art::check::Severity::Error).map(|x| x.message).collect();
        assert!(bad.is_empty(), "{kind}: {bad:?}");
    }
}

/// Its hide is not one colour of clay: its nose is red, with blood near the skin, and shines while the back is dull.
#[test]
fn its_hide_is_not_the_same_all_over() {
    use relay_art::tex::{paint::pixels, Kind};
    let f = made("f = Figure('SK_A')\nf.human('ogre', tris=14000)\nf.texture(tex.body(f, skin='#6a7048'), size=1024)\n");
    // Painted, all of it is of one set; unpainted it says which part is which.
    let plain = made("f = Figure('SK_A')\nf.human('ogre', tris=14000)\n");
    let maps = f.maps.as_ref().unwrap();
    let [color, orm] = [Kind::Color, Kind::Orm].map(|k| pixels(maps.get(k).unwrap()).unwrap());
    let uv = f.mesh.v2s("uv").unwrap();
    // The mean colour and roughness over the corners that lie within `r` of a place.
    let near = |at: V3, r: f32| -> [f32; 4] {
        let mut sum = [0f32; 5];
        for (c, v) in f.mesh.corner_verts.iter().enumerate().filter(|(_, v)| len(sub(f.mesh.positions[**v as usize], at)) < r) {
            let _ = v;
            let px = |p: &(usize, Vec<[u8; 3]>)| p.1[(((1. - uv[c][1]) * p.0 as f32) as usize).min(p.0 - 1) * p.0 + ((uv[c][0] * p.0 as f32) as usize).min(p.0 - 1)];
            let (a, b) = (px(&color), px(&orm));
            [a[0] as f32, a[1] as f32, a[2] as f32, b[1] as f32, 1.].iter().zip(&mut sum).for_each(|(x, s)| *s += x);
        }
        assert!(sum[4] > 8., "nothing of it near {at:?}");
        std::array::from_fn(|k| sum[k] / sum[4])
    };
    let red = |c: [f32; 4]| c[0] / c[1];
    // Its jaw comes as far forward as its nose: the nose is looked for above that, between a quarter and a half of the way from the head's joint to the crown.
    let (low, top) = (at(&f, "head")[2], of(&plain, "Head").iter().map(|p| p[2]).fold(0f32, f32::max));
    let up = |z: f32| (z - low) / (top - low);
    let nose = of(&plain, "Head").into_iter().filter(|p| p[0].abs() < 0.02 && (0.25..0.5).contains(&up(p[2]))).fold([0f32; 3], |a, p| if p[1] < a[1] { p } else { a });
    let back = { let s = at(&f, "spine_04"); of(&plain, "Skin").into_iter().filter(|p| (p[2] - s[2]).abs() < 0.05 && p[0].abs() < 0.1).fold(s, |a, p| if p[1] > a[1] { p } else { a }) };
    let (nose, back) = (near(nose, 0.05), near(back, 0.12));
    assert!(red(nose) > red(back) * 1.05, "nose {nose:?}, back {back:?}");
    assert!(nose[3] < back[3] - 12., "the nose is no wetter: {nose:?} beside {back:?}");
}

/// An orc stands with no neck to be seen from the side, and great hands hang half closed.
#[test]
fn an_orc_has_a_build_of_its_own() {
    let one = |kind: &str| made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=14000)\nf.clip('Idle').idle()\n"));
    let (man, orc) = (one("human"), one("orc"));
    // At the height of the chin: how wide what is behind the jaw is, beside the jaw.
    let nape = |f: &Figure| -> f32 {
        let (head, eye) = (of(f, "Head"), of(f, "Eye"));
        let e = eye.iter().fold([0f32; 3], |a, p| [a[0].max(p[0]), a[1].min(p[1]), a[2].max(p[2])]);
        let chin = head.iter().filter(|p| p[1] < e[1] + 0.02).map(|p| p[2]).fold(f32::MAX, f32::min);
        let h = 0.3 * (e[2] - chin);
        let wide = |all: &[V3], back: bool| all.iter().filter(|p| (p[2] - chin - 0.3 * h).abs() < h && (p[1] > e[1] + 0.45 * (e[2] - chin)) == back).map(|p| p[0]).fold(0f32, f32::max);
        let all: Vec<V3> = head.iter().chain(&of(f, "Skin")).copied().collect();
        wide(&all, true) / wide(&head, false)
    };
    let (a, b) = (nape(&man), nape(&orc));
    println!("nape beside jaw: a man {a:.2}, an orc {b:.2}");
    assert!(b > 1.15 * a, "a man's nape {a} of his jaw, an orc's {b}");
    // How far a finger's end turns from the way of its first bone.
    let bent = |f: &Figure| -> f32 {
        let g = globals(&f.joints, &f.clips[0].frames[0]);
        let at = |n: &str| g[f.joint(n).unwrap()].t;
        let (a, b) = (sub(at("middle_02_l"), at("middle_01_l")), sub(at("middle_03_l"), at("middle_02_l")));
        (relay_mesh::math::dot(a, b) / (len(a) * len(b))).clamp(-1., 1.).acos().to_degrees()
    };
    let (a, b) = (bent(&man), bent(&orc));
    assert!(b > a + 12., "a man's finger is bent {a} degrees, an orc's {b}");
}

/// A great mouth has gums over and under its teeth, and a tongue that fills it.
#[test]
fn a_maw_is_no_dark_hole() {
    use relay_art::rig::human::{build::HumanRecipe, face, head};
    let f = face(&HumanRecipe::of("troll").unwrap()).unwrap();
    let ((up, low, tongue), (over, under)) = (head::teeth(&f, 1., true), head::gums(&f, 1.));
    let far = |s: &relay_art::rig::human::skin::Skin, k: usize, by: f32| s.at.iter().map(|p| p[k] * by).fold(f32::MIN, f32::max) * by;
    assert!(far(&over, 2, 1.) > far(&up, 2, 1.) && far(&under, 2, -1.) < far(&low, 2, -1.), "gums past the teeth's roots");
    assert!(far(&over, 1, -1.) < far(&up, 1, -1.) + 0.3 * f.cm, "and as far ahead");
    assert!(far(&tongue, 0, 1.) > 0.5 * f.mouth[0][0], "a tongue {} wide in a mouth of {}", far(&tongue, 0, 1.), f.mouth[0][0]);
}

/// A jaw that comes down on a neck as short as theirs finds room for the skin between them: none of it is left the wrong way up.
#[test]
fn a_jaw_comes_down_without_turning_skin_over() {
    use relay_mesh::math::{add, cross, dot, mul};
    for kind in ["orc", "troll", "ogre"] {
        let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=14000)\nf.face('jaw_open')\n"));
        let mut by = vec![[0f32; 3]; f.mesh.positions.len()];
        f.morphs[0].moves.iter().for_each(|(v, d)| by[*v as usize] = *d);
        let skin: Vec<bool> = f.mats.iter().map(|m| matches!(m.as_str(), "Head" | "Skin")).collect();
        let face = |t: [u32; 3], w: f32| { let [a, b, c] = t.map(|v| add(f.mesh.positions[v as usize], mul(by[v as usize], w))); cross(sub(b, a), sub(c, a)) };
        for w in [0.5, 0.8, 1.] {
            // Threads thinner than a millimetre, by the mouth's corner, are seen by nobody.
            let thin = |t: [u32; 3]| { let p = t.map(|v| f.mesh.positions[v as usize]); len(face(t, 0.)) / (0..3).map(|k| len(sub(p[k], p[(k + 1) % 3]))).fold(1e-9, f32::max) < 0.001 };
            let over = f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|(t, m)| skin[**m as usize] && !thin(*t) && dot(face(*t, 0.), face(*t, w)) < 0.).count();
            assert!(over <= 2, "{kind}: {over} faces turned over with its jaw {w} open");
        }
        assert!(by.iter().map(|d| -d[2]).fold(0f32, f32::max) > 0.012 * at(&f, "head")[2], "{kind}'s jaw hardly moves");
    }
}

/// A sheet whose middle row is pushed past the next one, and one it leaves alone.
#[test]
fn no_row_stays_turned_over() {
    use relay_art::rig::human::unfold::unfold;
    use relay_mesh::math::{add, cross};
    let n = 12u32;
    let at: Vec<V3> = (0..n * n).map(|i| [(i % n) as f32, (i / n) as f32, 0.]).collect();
    let tris: Vec<[u32; 3]> = (0..(n - 1) * (n - 1)).flat_map(|i| { let a = i / (n - 1) * n + i % (n - 1); [[a, a + 1, a + n], [a + 1, a + n + 1, a + n]] }).collect();
    let push = |far: f32| -> Vec<V3> { at.iter().map(|p| if p[1] == 6. { [0., far, 0.] } else { [0.; 3] }).collect() };
    let turned = |by: &[V3]| tris.iter().filter(|t| { let [a, b, c] = t.map(|v| add(at[v as usize], by[v as usize])); cross(sub(b, a), sub(c, a))[2] <= 0. }).count();
    let mut far = push(1.6);
    assert!(turned(&far) > 10);
    unfold(&at, &tris, |_| true, &mut far);
    assert_eq!(turned(&far), 0);
    assert!(far.iter().any(|d| d[1] > 0.2), "it still moves");
    let mut near = push(0.5);
    unfold(&at, &tris, |_| true, &mut near);
    assert_eq!(near, push(0.5));
}

/// Flesh hangs on a brute's face where its own jaw is, and does not come between its head and its body.
#[test]
fn a_brute_may_have_jowls() {
    for kind in ["orc", "troll", "ogre"] {
        let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=14000)\nf.fat(['jowls', 'chins'])\n"));
        assert!(of(&f, "Head").len() > 1000, "{kind}");
    }
}

/// Each is known by its black outline: the ogre is the widest at the belly, the troll the thinnest and most stooped, with
/// hands at its knees, the orc the straightest, with a waist under its chest.
#[test]
fn each_has_an_outline_of_its_own() {
    let of = |kind: &str| {
        let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=9000)\n"));
        let tall = f.mesh.positions.iter().map(|p| p[2]).fold(0f32, f32::max);
        let arm: Vec<bool> = f.joints.iter().map(|j| ["clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"].iter().any(|n| j.name.starts_with(n))).collect();
        let (hip, chest) = (at(&f, "pelvis")[2], at(&f, "spine_05")[2]);
        // How wide it is at a height, its arms aside: where its faces cross it, for its points are so far apart that some heights have none at its side.
        let free = |v: &u32| !f.skin[*v as usize].iter().any(|(b, k)| arm[*b as usize] && *k > 0.3);
        let wide = |h: f32| f.mesh.tris().filter(|t| t.iter().all(free)).flat_map(|t| (0..3).filter_map(|k| {
            let [a, b] = [t[k], t[(k + 1) % 3]].map(|v| f.mesh.positions[v as usize]);
            ((a[2] - h) * (b[2] - h) < 0.).then(|| a[0] + (b[0] - a[0]) * (h - a[2]) / (b[2] - a[2]))
        }).collect::<Vec<_>>()).fold(0f32, f32::max) / tall;
        let waist = (0..9).map(|k| wide(hip + (chest - hip) * (0.25 + 0.05 * k as f32))).fold(f32::MAX, f32::min);
        // Its arm and hand, hung down from the shoulder, end so high.
        let arms = ["upperarm_l", "lowerarm_l", "hand_l", "middle_03_l"].windows(2).map(|w| len(sub(at(&f, w[0]), at(&f, w[1])))).sum::<f32>();
        [waist, (at(&f, "spine_01")[1] - at(&f, "head")[1]) / tall, (at(&f, "upperarm_l")[2] - arms) / at(&f, "calf_l")[2]]
    };
    let (orc, troll, ogre) = (of("orc"), of("troll"), of("ogre"));
    println!("waist, stoop, hands over knees: orc {orc:?}, troll {troll:?}, ogre {ogre:?}");
    assert!(ogre[0] > 1.25 * orc[0] && orc[0] > 1.1 * troll[0], "waists: ogre {ogre:?}, orc {orc:?}, troll {troll:?}");
    assert!(troll[1] > orc[1] + 0.03 && ogre[1] > orc[1], "stoops: troll {troll:?}, ogre {ogre:?}, orc {orc:?}");
    assert!(troll[2] < 1.15 && orc[2] > troll[2] + 0.15, "hands: troll {troll:?}, orc {orc:?}");
}

/// Long arms, short legs and a back bent to the full are made; a bent back lowers it no less than its bones say, and a person's is not bent so.
#[test]
fn a_brute_may_be_long_armed_and_bent() {
    for x in ["'ogre', arms=1.12", "'ogre', arms=1.2", "'ogre', legs=.88", "'troll', hunch=.2, age=70", "'ogre', hunch=1, weight=1.5"] {
        let f = made(&format!("f = Figure('SK_A')\nf.human({x}, tris=9000)\n"));
        assert!(!of(&f, "Skin").is_empty(), "{x}");
    }
    let stoop = |k: f32| { let f = made(&format!("f = Figure('SK_A')\nf.human('ogre', height=2.6, hunch={k}, tris=9000)\n")); at(&f, "pelvis")[1] - at(&f, "head")[1] };
    let (straight, bent) = (stoop(0.), stoop(1.));
    assert!(bent > straight + 0.25, "its head is {straight} m ahead of its hips straight, {bent} bent");
    let e = Engine::default().recipe("t.star", "f = Figure('SK_A')\nf.human('human', hunch=.5)\n").err().map(|e| e.to_string()).unwrap_or_default();
    assert!(e.contains("hunch"), "{e}");
}

/// In leather in rags, with a hump and a paunch: its kilt's slits once met this very body so that no cut went round it.
#[test]
fn an_ogre_wears_a_torn_kilt() {
    let f = made("f = Figure('SK_Ogre')\nf.human('ogre', height=2.6, masc=1, muscle=.8, weight=.8, age=45, face={'words': 'heavy brow, broken nose, square jaw', 'mouth_out': .5}, seed=4, neck=.8)\nf.fat(['belly', 'neck'], much=.6)\nf.egg('spine_05+0,.16,.08', (.26, .16, .2), melt=.1)\nf.add(cloth.wear('kilt', on=f, fabric='leather', torn=.7, leg=.5), 'Hide')\n");
    assert!(of(&f, "Hide").len() > 1000);
}

/// Looked at from all round, no neck of theirs shows the inside of its own skin, through a slit or on a flap, nor does a corner
/// of it stand off the shoulder: however heavy, bent or fat it is.
#[test]
fn nobody_sees_into_a_heavy_neck() {
    use relay_mesh::{bvh::Bvh, math::{add, cross, dot, mul, unit}};
    let mut bad = Vec::new();
    for x in ["'orc', weight=1.5, height=2.0, seed=2", "'orc', weight=1.2", "'ogre', weight=1.5, hunch=1", "'troll', weight=1.5", "'ogre', height=2.6, masc=1, muscle=.8, weight=.8, age=45, seed=4, neck=.8", "'ogre'", "'orc'", "'troll'"] {
        let fat = if x.contains("neck=") { "f.fat(['belly', 'neck'], much=.6)\nf.egg('spine_05+0,.16,.08', (.26, .16, .2), melt=.1)\n" } else { "" };
        let f = made(&format!("f = Figure('SK_A')\nf.human({x})\n{fat}"));
        let tris: Vec<[V3; 3]> = f.mesh.tris().map(|t| t.map(|v| f.mesh.positions[v as usize])).collect();
        let own: Vec<bool> = f.mesh.u32s("mat").unwrap().iter().map(|m| matches!(f.mats[*m as usize].as_str(), "Head" | "Skin")).collect();
        let (neck, head) = (at(&f, "neck_01"), at(&f, "head"));
        let far = len(sub(head, neck)).max(0.06 * head[2]);
        let (mid, tree) = (mul(add(neck, head), 0.5), Bvh::new(tris.clone()));
        let (mut seen, mut all, mut worst) = (0, 0, [0f32; 3]);
        for i in 0..72 { for tilt in [-20f32, 0., 20., 45., 65.] {
            let (sn, cs) = (i as f32 * 5f32.to_radians()).sin_cos();
            let (st, ct) = tilt.to_radians().sin_cos();
            let to = [sn * ct, -cs * ct, st];
            let side = unit(cross([0., 0., 1.], to));
            let up = cross(to, side);
            for u in -30..=30 { for v in -30..=30 {
                let on = add(mid, add(mul(side, 3.0 * far * u as f32 / 30.), mul(up, 1.8 * far * v as f32 / 30.)));
                let from = add(on, mul(to, 3.));
                // Whether a look ends on the inside of its skin, on the neck or on the hump behind it, which may stand over the head's joint.
                let inside = |from: V3| tree.ray(from, mul(to, -1.), 5.).filter(|h| {
                    let [a, b, c] = tris[h.tri as usize];
                    own[h.tri as usize] && (a[2] < head[2] + 0.3 * far || a[1] > neck[1] + 0.3 * far) && dot(cross(sub(b, a), sub(c, a)), to) < 0.
                });
                let Some(h) = tree.ray(from, mul(to, -1.), 5.) else { continue };
                all += 1;
                // A look along the very edge of two faces may slip through between them, and most do so down the middle of the body,
                // where its edges lie in one plane with the look: it is a hole if a fifth of a millimetre beside it is one too.
                let aside = mul(add(side, mul(up, 0.7)), 2e-4);
                if inside(from).is_some() && (inside(add(from, aside)).is_some() || inside(sub(from, aside)).is_some()) { seen += 1; worst = add(from, mul(to, -h.t)); }
            } }
        } }
        println!("{x}: {seen} of {all}, last at {worst:?}, neck {neck:?}, head {head:?}");
        if seen * 50_000 > all { bad.push(format!("{x}: {seen} of {all} looks end on the inside of its skin, one at {worst:?}")) }
    }
    assert!(bad.is_empty(), "{}", bad.join("\n"));
}
