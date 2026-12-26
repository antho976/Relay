//! Cloth: it comes to rest, on things and not in them, is held where it is pinned, is worn by
//! what it is hung on, and is not worked out twice. Coarse, so it is quick.

use relay_art::engine::{Built, Engine};
use relay_art::rig::globals;
use std::sync::Arc;

fn built(src: &str) -> Vec<Arc<Built>> {
    let (_, out, _) = Engine::default().build("t.star", src, &[]).unwrap_or_else(|e| panic!("{src}: {e}"));
    out.into_iter().map(|o| o.built).collect()
}

/// One cloth in an asset of its own.
fn alone(expr: &str) -> Arc<Built> {
    built(&format!("a = Asset('SM_X')\na.add({expr}, 'Wool')\na.done('mesh', ao = 0)\n")).remove(0)
}

fn fault(expr: &str) -> String {
    let src = format!("f = Figure('SK_X')\nf.skeleton('biped', height = 1.8)\na = Asset('SM_X')\na.add({expr}, 'Wool')\na.done('mesh')\n");
    Engine::default().build("t.star", &src, &[]).err().unwrap_or_else(|| panic!("{expr} should fail")).to_string()
}

#[test]
fn a_blanket_comes_to_rest_on_a_box() {
    let b = alone("cloth.rect(1.2, 1.2, fabric = 'wool', step = .03, on = [solid.box((.6, .6, .4), at = (0, 0, .2), bev = .03, seg = 3)], floor = 0)");
    let s = &b.cloth[0].1;
    assert!(s.settled && s.stretch < 4. && s.inside_mm < 1. && s.crossings == 0 && s.findings.is_empty(), "{s:?}");
    // On the box, over its sides, and no lower than the floor.
    let at = &b.finished.mesh.positions;
    let (lo, hi) = at.iter().fold((f32::MAX, f32::MIN), |(l, h), p| (l.min(p[2]), h.max(p[2])));
    assert!((0.4..0.43).contains(&hi) && (-0.001..0.15).contains(&lo), "from {lo} to {hi}");
    let inside = at.iter().filter(|p| p[0].abs() < 0.285 && p[1].abs() < 0.285 && p[2] < 0.385).count();
    assert_eq!(inside, 0, "points inside the box");
    // A sheet with a thickness is closed, and its UVs are the flat cloth in metres.
    assert!(b.report.closed, "{:?}", b.report);
    let uv = b.finished.mesh.v2s("uv").unwrap();
    let wide = uv.iter().fold((f32::MAX, f32::MIN), |(l, h), u| (l.min(u[0]), h.max(u[0])));
    assert!((wide.1 - wide.0 - 1.2).abs() < 0.05, "{wide:?}");
}

#[test]
fn pins_hold_and_slack_sags() {
    let low = |slack: f64| {
        let b = alone(&format!("cloth.rect(1, 1, fabric = 'canvas', pin = 'corners', slack = {slack}, step = .05)"));
        let at = &b.finished.mesh.positions;
        let k = 0.5 / (1. + slack as f32);
        for c in [[-k, -k], [k, -k], [-k, k], [k, k]] {
            let d = at.iter().map(|p| ((p[0] - c[0]).powi(2) + (p[1] - c[1]).powi(2) + p[2].powi(2)).sqrt()).fold(f32::MAX, f32::min);
            assert!(d < 0.004, "a corner is {d} from where it is pinned");
        }
        at.iter().map(|p| p[2]).fold(f32::MAX, f32::min)
    };
    let (tight, loose) = (low(0.), low(0.1));
    assert!(loose < tight - 0.05 && loose > -0.4, "{tight} and {loose}");
}

#[test]
fn a_curtain_hangs_in_folds_and_a_pillow_is_full() {
    let b = alone("cloth.curtain(1.2, 1, span = .6, step = .03)");
    let at = &b.finished.mesh.positions;
    let of = |k: usize| at.iter().fold((f32::MAX, f32::MIN), |(l, h), p| (l.min(p[k]), h.max(p[k])));
    let (x, y, z) = (of(0), of(1), of(2));
    assert!((x.1 - x.0) < 0.85 && (y.1 - y.0) > 0.05 && z.1 < 0.03 && z.0 > -1.05, "{x:?} {y:?} {z:?}");
    // The piping waits for the same cloth as the pillow does; in twelve at once, on few threads,
    // a thread once came to wait for itself.
    let src: String = (0..12).map(|i| format!("p{i} = cloth.pillow(.4, .4, step = .035, seed = {i})\na{i} = Asset('SM_P{i}')\na{i}.add(p{i}, 'Linen')\na{i}.add(p{i}.cord('seam', .004), 'Piping')\na{i}.done(ao = 0)\n")).collect();
    let (send, got) = std::sync::mpsc::channel();
    std::thread::spawn(move || send.send(rayon::ThreadPoolBuilder::new().num_threads(3).build().unwrap().install(|| built(&src))));
    let all = got.recv_timeout(std::time::Duration::from_secs(120)).expect("pillows with piping are made, not waited for");
    assert_eq!(all.len(), 12);
    let r = &all[0];
    assert!(r.report.volume > 0.004 && r.cloth[0].1.settled, "{:?}", r.report);
    assert!(r.finished.collision.iter().all(|c| c.vertices() <= 255), "a hull an engine takes");
}

#[test]
fn it_is_not_worked_out_again() {
    let src = |mat: &str, r: f64| format!("a = Asset('SM_X')\na.add(cloth.rect(.7, .7, step = .03, seed = 77, on = [solid.ball({r}, at = (0, 0, .2))], floor = 0), '{mat}')\na.done('mesh', ao = 0)\n");
    let of = |b: Vec<Arc<Built>>| b[0].cloth[0].1.clone();
    let (a, b, c) = (of(built(&src("Wool", 0.2))), of(built(&src("Linen", 0.2))), of(built(&src("Wool", 0.18))));
    // The time it took is what was measured the one time it fell.
    assert_eq!((a.ms, a.speed_mm), (b.ms, b.speed_mm), "another material is the same cloth");
    assert_ne!((a.ms, a.speed_mm), (c.ms, c.speed_mm), "another ball is not");
}

/// A trunk, a neck, arms and legs.
const MAN: &str = "
f = Figure('SK_Man')
f.skeleton('biped', height = 1.8)
f.egg('pelvis+0,0.01,-0.02', (.165, .115, .12), melt = .05)
f.cap('spine_01', 'spine_03', .115, .125, melt = .05)
f.egg('spine_04+0.055,-0.01,0', (.12, .115, .16), both = True, melt = .06, bone = 'spine_04')
f.cap('neck_01', 'head', .058, .055, melt = .03)
f.egg('head+0,-0.03,0.09', (.075, .095, .12), melt = .02)
f.cap('clavicle_l+0.03,0.01,0', 'upperarm_l', .05, .062, both = True, melt = .05)
f.cap('upperarm_l', 'lowerarm_l', .054, .043, both = True, melt = .03)
f.cap('lowerarm_l', 'hand_l', .044, .028, both = True, melt = .02)
f.cap('thigh_l', 'calf_l', .088, .056, both = True, melt = .04)
f.cap('calf_l', 'foot_l', .056, .036, both = True, melt = .03)
";

#[test]
fn a_shirt_is_worn() {
    let e = Engine::default();
    let make = |more: &str| {
        let r = e.recipe("t.star", &format!("{MAN}{more}f.done()\n")).unwrap_or_else(|e| panic!("{e}"));
        e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}"))[0].figure.clone()
    };
    let bare = make("");
    let f = make("f.add(cloth.wear('tshirt', on = f, step = .014), 'Cotton')\n");
    let s = &f.cloth[0];
    assert!(s.settled && s.inside_mm < 2. && s.stretch < 6., "{s:?}");
    let cotton = f.mats.iter().position(|m| m == "Cotton").unwrap() as u32;
    let mats = f.mesh.u32s("mat").unwrap();
    let of = |on: bool| (0..f.mesh.faces()).filter(|t| (mats[*t] == cotton) == on).count();
    assert!(of(true) > 1000 && of(false) < bare.mesh.faces(), "the skin under it is gone: {} of {}", of(false), bare.mesh.faces());
    // It covers the chest, and its sleeves and trunk go with the bones they are on.
    let at = globals(&f.joints, &f.rest());
    let bone = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap();
    let (arm, hand) = (bone("upperarm_l"), bone("hand_l"));
    let mut on_arm = 0;
    for t in (0..f.mesh.faces()).filter(|t| mats[*t] == cotton) {
        for v in f.mesh.face_verts(t) {
            let (p, h) = (f.mesh.positions[*v as usize], &f.skin[*v as usize]);
            let sum: f32 = h.iter().map(|w| w.1).sum();
            assert!((sum - 1.).abs() < 1e-3, "weights add up to {sum}");
            assert!(h.iter().all(|w| w.0 as usize != hand || w.1 < 0.05), "a short sleeve hangs on no hand");
            if p[0].abs() > at[arm].t[0].abs() + 0.12 {
                on_arm += 1;
                let limb: f32 = h.iter().filter(|w| f.joints[w.0 as usize].name.contains("arm")).map(|w| w.1).sum();
                assert!(limb > 0.8, "a sleeve's point at {p:?} hangs on its arm by {limb}");
            }
        }
    }
    assert!(on_arm > 50, "it has sleeves");
}

#[test]
fn faces_left_out_take_their_weights_along() {
    // Each point left keeps the bones it had, whatever went before it.
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{MAN}f.done()\n")).unwrap();
    let f = e.figures(None, &r, &[]).unwrap()[0].figure.clone();
    let half = f.with_faces(|t| f.mesh.positions[f.mesh.face_verts(t)[0] as usize][2] > 0.9);
    assert!(half.skin.len() == half.mesh.vertices() && half.mesh.faces() < f.mesh.faces());
    let was: std::collections::HashMap<[u32; 3], usize> = f.mesh.positions.iter().enumerate().map(|(i, p)| (p.map(f32::to_bits), i)).collect();
    for (p, s) in half.mesh.positions.iter().zip(&half.skin) {
        assert_eq!(*s, f.skin[was[&p.map(f32::to_bits)]]);
    }
}

#[test]
fn faults_say_what_to_write() {
    for (expr, says) in [
        ("cloth.rect(1, 1, fabric = 'woll', floor = 0)", "wool"),
        ("cloth.rect(1, 1)", "nothing holds this cloth"),
        ("cloth.rect(1, 1, pin = 'topp', step = .05)", "bottom, right, top, left"),
        ("cloth.curtain(1, 1, span = 1)", "folds"),
        ("cloth.wear('jaket', on = f)", "jacket"),
        ("cloth.wear('shirt')", "on=f"),
        ("cloth.rect(1, 1, on = [solid.box((2, 2, 2))], at = (0, 0, 0), step = .05)", "inside"),
        ("cloth.rect(4, 4, floor = 0, step = .004)", "larger step"),
        ("cloth.pillow(.4, .4, step = .04).cord('hem', .004)", "seam"),
        ("cloth.wear('shirt', on = f, pockets = 'chets')", "did you mean chest"),
        ("cloth.wear('shirt', on = f, hood = True)", "hood"),
        ("cloth.wear('trousers', on = f, collar = True)", "no neck"),
        ("cloth.pillow(.4, .4, step = .04).buttons()", "is for a garment"),
        ("cloth.wear('shirt', on = f, lapels = True)", "open front"),
        ("cloth.wear('shirt', on = f, pieces = {'frnt': [(0, 0), (1, 0), (1, 1)]})", "front, back, sleeve, hood"),
        ("cloth.wear('shirt', on = f, pieces = {'front': [(0, 0), (1, 0)]})", "three points"),
    ] {
        let e = fault(expr);
        assert!(e.contains(says), "{expr}: {e}");
    }
}

#[test]
fn skin_stays_under_a_shirt_that_walks_and_is_found_when_it_does_not() {
    use relay_art::rig::poke::pokes;
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{MAN}f.add(cloth.wear('tshirt', on = f, step = .014), 'Cotton')\nf.done()\nw = f.clip('Walk', loop = True)\nw.walk(1.4)\n")).unwrap();
    let mut f = (*e.figures(None, &r, &[]).unwrap()[0].figure).clone();
    let all = pokes(&f, &f.clips[0]);
    assert!(all.iter().all(|p| p.cm2 < 25.), "{all:?}");
    // Hung on the hips alone, the shirt stays where it is as the shoulders turn and the arms swing.
    let hips = f.joint("pelvis").unwrap() as u16;
    let worn = f.mesh.u32s("worn").unwrap().to_vec();
    for (t, _) in worn.iter().enumerate().filter(|w| *w.1 > 0) {
        for v in f.mesh.face_verts(t) {
            f.skin[*v as usize] = relay_art::rig::hang(vec![(hips, 1.)]);
        }
    }
    let all = pokes(&f, &f.clips[0]);
    assert!(all[0].garment == "Cotton" && all[0].cm2 > 40. && all[0].mm > 10., "{all:?}");
    assert!(relay_art::rig::motion::measure(&f, &f.clips[0]).findings.iter().any(|x| x.check == "poke"));
}

/// How many of a figure's bones are the body's.
fn own_bones(f: &relay_art::rig::Figure) -> usize {
    f.joints.iter().filter(|j| !f.chains.iter().any(|c| c.bones.contains(&j.name))).count()
}

#[test]
fn what_swings_goes_on_bones_of_its_own_and_its_loop_meets() {
    let e = Engine::default();
    let made = |src: &str| e.recipe("t.star", &format!("{MAN}{src}w = f.clip('Walk', loop = True)\nw.walk(1.4)\n")).and_then(|r| e.figures(None, &r, &[]).map(|mut f| f.remove(0)));
    let tail = "f.add(solid.tube([(0, 0, 0), (0, .06, -.1), (0, .07, -.25)], .025), 'Hair', at = 'head+0,.09,.12', swing = True)\n";
    let f = made(&format!("f.add(cloth.wear('skirt', on = f, step = .016), 'Cotton', swing = True)\n{tail}f.done(lods = [.5])\n")).unwrap();
    let said = |n: &str| f.figure.swung.iter().position(|s| s.of == n).unwrap();
    let (skirt, hair) = (&f.figure.swung[said("skirt")], &f.figure.swung[said("hair")]);
    assert!(skirt.off_mm[0] < 7. && skirt.swings_mm > 60. && skirt.loop_mm < 6. && hair.swings_mm > 15., "{:?}", f.figure.swung);
    for f in [&f.figure, &f.lods[0]] {
        assert_eq!(f.joints.len(), own_bones(f) + skirt.bones + hair.bones);
        assert!(f.skin.iter().all(|h| (h.iter().map(|w| w.1).sum::<f32>() - 1.).abs() < 1e-3 && h.iter().all(|w| (w.0 as usize) < f.joints.len())));
        let of = f.mesh.u32s("swing").unwrap();
        let own = |k: u32, name: &str| (0..f.mesh.faces()).filter(|t| of[*t] == k).flat_map(|t| f.mesh.face_verts(t).to_vec()).filter(|v| f.joints[f.skin[*v as usize][0].0 as usize].name.starts_with(name)).count();
        assert!(own(said("skirt") as u32 + 1, "skirt_") > 100 && own(said("hair") as u32 + 1, "hair_") > 20, "nothing hangs on the new bones");
    }
    let c = &f.figure.clips[0];
    assert!(c.frames.iter().all(|p| p.len() == f.figure.joints.len()));
    let (a, b) = (f.figure.posed(&c.frames[0], &[]), f.figure.posed(c.frames.last().unwrap(), &[]));
    let of = f.figure.mesh.u32s("swing").unwrap();
    let apart = (0..f.figure.mesh.faces()).filter(|t| of[*t] > 0).flat_map(|t| f.figure.mesh.face_verts(t).to_vec()).map(|v| (0..3).filter(|k| *k != 1).map(|k| (a[v as usize][k] - b[v as usize][k]).abs()).fold(0., f32::max)).fold(0., f32::max);
    assert!(apart < 0.002, "a loop's end is {apart} from its start");
    // Each chain hangs from the body and goes on from bone to bone.
    for c in &f.figure.chains {
        let j: Vec<_> = c.bones.iter().map(|b| f.figure.joint(b).unwrap()).collect();
        assert_eq!(f.figure.joints[f.figure.joints[j[0]].parent.unwrap()].name, c.parent);
        assert!(j.windows(2).all(|w| f.figure.joints[w[1]].parent == Some(w[0])));
    }
    let limbs = relay_art::rig::swing::limbs(&f.figure);
    assert!(limbs.iter().any(|l| l.bone == "thigh_l" && (0.04..0.12).contains(&l.radius)), "{limbs:?}");
    // A skirt swings without being told; one that is told not to has none of it.
    let still = made("f.add(cloth.wear('skirt', on = f, step = .016), 'Cotton', swing = False)\nf.done()\n").unwrap();
    assert!(still.figure.joints.len() == own_bones(&f.figure) && still.figure.swung.is_empty() && still.figure.mesh.u32s("swing").is_none());
    let short = made("f.add(cloth.wear('shorts', on = f, step = .014), 'Cotton', swing = True)\nf.done()\n").err().unwrap().to_string();
    assert!(short.contains("go with the legs"), "{short}");
}

#[test]
fn an_edit_swings_only_what_it_touches_again_and_comes_out_as_if_all_were_new() {
    let src = |gem: &str, step: &str, nod: &str| format!("{MAN}f.add(cloth.rect(.3, .5, at = (0, -.2, .8), rot = (90, 0, 0), pin = 'top', step = .03, time = .3), 'Linen', bone = 'pelvis', swing = True)\nf.add(solid.ball({gem}), 'Gold', at = 'head+0,0,.2', bone = 'head')\nf.done()\nw = f.clip('Walk', loop = True)\nw.walk({step})\nn = f.clip('Nod', loop = True, seconds = 1)\nn.key(0, 'pelvis', rot = (0, 0, 0))\nn.key(.5, 'pelvis', rot = ({nod}, 0, 0))\nn.key(1, 'pelvis', rot = (0, 0, 0))\n");
    let of = |e: &Engine, src: &str| e.recipe("t.star", src).and_then(|r| e.figures(None, &r, &[]).map(|mut f| f.remove(0).figure)).unwrap_or_else(|x| panic!("{src}: {x}"));
    let e = Engine::default();
    let same = |src: &str, what: &str| {
        let (kept, new) = (of(&e, src), of(&Engine::default(), src));
        assert!(kept.clips == new.clips && kept.skin == new.skin && kept.joints.len() == new.joints.len(), "{what}: kept and new differ");
    };
    let made = |src: &str| { let was = e.swings.made(); of(&e, src); e.swings.made() - was };
    assert_eq!(made(&src(".01", "1.4", "8")), 2);
    assert_eq!(made(&src(".013", "1.4", "8")), 0, "a gem on the head is nothing to a cloth at the hips");
    same(&src(".013", "1.4", "8"), "another gem");
    assert_eq!(made(&src(".01", "1.4", "10")), 1, "only the clip that changed");
    same(&src(".01", "1.4", "10"), "another nod");
}

#[test]
fn a_cloth_held_all_over_is_said_and_one_cut_to_an_outline_hangs_by_its_top() {
    let e = Engine::default();
    let made = |cloth: &str| e.recipe("t.star", &format!("{MAN}f.add({cloth}, 'Linen', bone = 'pelvis', swing = True)\nf.done()\nw = f.clip('Walk', loop = True)\nw.walk(1.4)\n")).and_then(|r| e.figures(None, &r, &[]).map(|mut f| f.remove(0)));
    // So low that both its lines are all of it: nothing hangs, which once was a crash.
    let all = made("cloth.rect(.3, .02, lay = lambda u, v: (u - .15, -.2, .98 + v), pin = ['top', 'bottom'], time = .3)").err().unwrap().to_string();
    assert!(all.contains("held all over"), "{all}");
    let f = made("cloth.sheet([(-.14, 0), (.14, 0), (.1, -.6), (0, -.7), (-.1, -.6)], pin = 'top', step = .03, at = (0, -.2, 1), rot = (90, 0, 0), time = .5)").unwrap();
    let s = &f.figure.swung[0];
    assert!(s.off_mm[0] < 8. && s.bones > 2, "{s:?}");
}

#[test]
fn details_are_sewn_on_without_falling_again() {
    let e = Engine::default();
    let made = |src: &str| {
        let r = e.recipe("t.star", &format!("{MAN}{src}f.done()\nw = f.clip('Walk', loop = True)\nw.walk(1.4)\n")).unwrap_or_else(|e| panic!("{src}: {e}"));
        e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{src}: {e}"))[0].figure.clone()
    };
    // The triangles of the wool alone.
    let wool = |f: &relay_art::rig::Figure| {
        let (k, mats) = (f.mats.iter().position(|m| m == "Wool").unwrap() as u32, f.mesh.u32s("mat").unwrap());
        f.with_faces(|t| mats[t] == k).mesh
    };
    let wear = |more: &str| format!("c = cloth.wear('jacket', on = f, step = .016{more})\nf.add(c, 'Wool', bone = 'body')\n");
    let plain = made(&wear(", plain = True"));
    let was = wool(&plain);
    let tree = relay_mesh::bvh::Bvh::of(&was);
    for more in ["collar = True", "cuffs = True", "placket = True", "pockets = 'chest', flaps = True", "pockets = ['hip', 'back']", "band = True", "hood = 'down'", "collar = True, lapels = True"] {
        let f = made(&wear(&format!(", plain = True, {more}")));
        let now = wool(&f);
        // How much of it stands out from the plain one, on its outer side.
        let out = now.positions.iter().filter(|p| tree.nearest(**p, 0.3).is_some_and(|(d, q, t)| {
            let [a, b, c] = tree.triangles()[t as usize];
            let (u, v) = (relay_mesh::math::sub(b, a), relay_mesh::math::sub(c, a));
            d > 0.0012 && relay_mesh::math::dot(relay_mesh::math::cross(u, v), relay_mesh::math::sub(**p, q)) > 0.
        })).count();
        assert!(out > 60, "{more}: {out} points stand out of the garment");
        assert!(f.skin.iter().all(|h| (h.iter().map(|w| w.1).sum::<f32>() - 1.).abs() < 1e-3), "{more}: weights that are not one in all");
        // The same fall as before; with lapels the front is cut to a V, and falls as that.
        if !more.contains("lapels") { assert_eq!((f.cloth[0].points, f.cloth[0].ms), (plain.cloth[0].points, plain.cloth[0].ms)) }
    }
    // A hood up goes over the head, and leaves the face.
    let up = made(&wear(", hood = 'up'"));
    let head = globals(&up.joints, &up.rest())[up.joint("head").unwrap()].t;
    let high = |m: &relay_mesh::Mesh| m.positions.iter().map(|p| p[2]).fold(f32::MIN, f32::max);
    assert!(high(&wool(&up)) > head[2] + 0.2 && high(&was) < head[2], "a hood goes over the head");
    let face = up.mesh.positions.iter().zip(&up.skin).filter(|(p, _)| p[1] < -0.09 && (p[2] - head[2] - 0.09).abs() < 0.03 && p[0].abs() < 0.03).count();
    assert!(face > 0, "the face shows");
}

#[test]
fn buttons_and_a_belt_go_where_their_garment_swings() {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{MAN}c = cloth.wear('coat', on = f, step = .018, placket = True)\nf.add(c, 'Wool', swing = True)\nf.add(c.buttons(5), 'Brass')\nf.add(c.belt(), 'Leather')\nf.done()\nw = f.clip('Walk', loop = True)\nw.walk(1.6)\n")).unwrap();
    let f = e.figures(None, &r, &[]).unwrap()[0].figure.clone();
    assert_eq!(f.swung.len(), 1, "one garment swings");
    let mats = f.mesh.u32s("mat").unwrap();
    let points = |mat: &str| -> Vec<usize> {
        let k = f.mats.iter().position(|m| m == mat).unwrap() as u32;
        let mut v: Vec<usize> = (0..f.mesh.faces()).filter(|t| mats[*t] == k).flat_map(|t| f.mesh.face_verts(t)).map(|v| *v as usize).collect();
        v.sort_unstable();
        v.dedup();
        v
    };
    let (wool, brass, belt) = (points("Wool"), points("Brass"), points("Leather"));
    let near = |at: &[[f32; 3]], v: usize| wool.iter().map(|w| (0..3).map(|k| (at[v][k] - at[*w][k]).powi(2)).sum::<f32>()).fold(f32::MAX, f32::min).sqrt();
    for p in f.clips[0].frames.iter().step_by(7) {
        let at = f.posed(p, &[]);
        for v in brass.iter().chain(&belt).step_by(5) {
            // The belt goes over the gap of an open front too.
            assert!(near(&at, *v) < 0.05, "a button or the belt is {} from the coat", near(&at, *v));
        }
        // A strip down one edge of an open coat does not reach over to the other.
        for t in f.mesh.tris().zip(mats).filter(|t| f.mats[*t.1 as usize] == "Wool").map(|t| t.0) {
            let long = |at: &[[f32; 3]]| (0..3).map(|k| relay_mesh::math::len(relay_mesh::math::sub(at[t[k] as usize], at[t[(k + 1) % 3] as usize]))).fold(0., f32::max);
            let (was, now) = (long(&f.mesh.positions), long(&at));
            assert!(now < was + 0.06, "a triangle of the coat goes from {was} to {now} long");
        }
    }
}

#[test]
fn a_zip_goes_down_the_front_and_pieces_take_the_shape_drawn() {
    let e = Engine::default();
    let made = |src: &str| {
        let r = e.recipe("t.star", &format!("{MAN}{src}f.done()\n")).unwrap_or_else(|e| panic!("{src}: {e}"));
        e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{src}: {e}"))[0].figure.clone()
    };
    let of = |f: &relay_art::rig::Figure, mat: &str| {
        let (k, mats) = (f.mats.iter().position(|m| m == mat).unwrap() as u32, f.mesh.u32s("mat").unwrap());
        f.with_faces(|t| mats[t] == k).mesh
    };
    // Down the middle of a closed shirt, on it, from near the neck most of the way down.
    let f = made("s = cloth.wear('tshirt', on = f, step = .016)\nf.add(s, 'Cotton', bone = 'body')\nf.add(s.zip(), 'Brass')\n");
    let (shirt, zip) = (of(&f, "Cotton"), of(&f, "Brass"));
    let tree = relay_mesh::bvh::Bvh::of(&shirt);
    assert!(zip.positions.iter().all(|p| tree.nearest(*p, 0.05).is_some_and(|n| n.0 < 0.012)), "the zip lies on the shirt");
    assert!(zip.positions.iter().all(|p| p[0].abs() < 0.05 && p[1] < 0.), "down the middle of its front");
    let (lo, hi) = zip.positions.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[2]), b.max(p[2])));
    assert!(hi - lo > 0.3, "from top to bottom: {lo} to {hi}");
    // A shirt drawn short ends higher, one drawn wide at the hem is wider there.
    let low = |m: &relay_mesh::Mesh| m.positions.iter().map(|p| p[2]).fold(f32::MAX, f32::min);
    let plain = of(&made("f.add(cloth.wear('tshirt', on = f, step = .016), 'Cotton', bone = 'body')\n"), "Cotton");
    let short = of(&made("p = [(0, 0), (.5, 0), (.5, .42), (0, .42)]\nf.add(cloth.wear('tshirt', on = f, step = .016, pieces = {'front': p, 'back': p}), 'Cotton', bone = 'body')\n"), "Cotton");
    assert!(low(&short) > low(&plain) + 0.04, "drawn short: hem at {} and not {}", low(&short), low(&plain));
}

#[test]
fn a_cape_over_a_shirt_stays_on_the_shoulders() {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{MAN}f.add(cloth.wear('tshirt', on = f, step = .014), 'Cotton')\nf.add(cloth.rect(.4, .7, pin = 'top', step = .03, at = (0, .2, 1.1), rot = (90, 0, 0)), 'Red', bone = 'body', swing = True)\nf.done()\nw = f.clip('Bend', .5)\nw.pose(0, {{}})\nw.pose(.4, {{'spine_01': (45, 0, 0)}})\n")).unwrap();
    let f = e.figures(None, &r, &[]).unwrap()[0].figure.clone();
    let red = f.mats.iter().position(|m| m == "Red").unwrap() as u32;
    let mats = f.mesh.u32s("mat").unwrap();
    let mut top: Vec<usize> = (0..f.mesh.faces()).filter(|t| mats[*t] == red).flat_map(|t| f.mesh.face_verts(t)).map(|v| *v as usize).collect();
    let high = top.iter().map(|v| f.mesh.positions[*v][2]).fold(f32::MIN, f32::max);
    top.retain(|v| f.mesh.positions[*v][2] > high - 0.004);
    let c = &f.clips[0];
    let at = f.posed(c.frames.last().unwrap(), &[]);
    let moved = top.iter().map(|v| (0..3).map(|k| (at[*v][k] - f.mesh.positions[*v][k]).powi(2)).sum::<f32>().sqrt()).fold(f32::MAX, f32::min);
    assert!(moved > 0.1, "the cape's top stayed {moved} from where it was as the back bent");
}

/// [`MAN`] as another program would leave it, to go under a head of its own: nothing of him past
/// `ends`, open there, and with no bone called one of `gone`. Garments put on it, each on its own.
fn ending(ends: &[[[f32; 3]; 2]], gone: &[&str], garments: &[&str]) -> Vec<Result<Arc<relay_art::rig::Figure>, String>> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{MAN}f.done()\n")).unwrap();
    let whole = e.figures(None, &r, &[]).unwrap()[0].figure.clone();
    let mut f = (*whole).clone();
    let past = |p: [f32; 3]| ends.iter().any(|[at, way]| (0..3).map(|k| (p[k] - at[k]) * way[k]).sum::<f32>() > 0. && (0..3).all(|k| (p[k] - at[k]).abs() < 0.3));
    let m = whole.mesh.select_faces(|t| whole.mesh.face_verts(t).iter().all(|v| !past(whole.mesh.positions[*v as usize])));
    f.skin = m.positions.iter().map(|p| whole.skin[whole.mesh.positions.iter().position(|q| q == p).unwrap()]).collect();
    f.mesh = m;
    f.joints.iter_mut().filter(|j| gone.contains(&j.name.as_str())).for_each(|j| j.name = format!("extra_{}", j.name.len()));
    let root = std::env::temp_dir().join(format!("relay-art-ends-{}-{:?}", std::process::id(), std::thread::current().id()));
    std::fs::create_dir_all(&root).unwrap();
    std::fs::write(root.join("body.glb"), relay_art::rig::glb::write(&f)).unwrap();
    let out = garments.iter().map(|g| {
        let e = Engine::default();
        let r = e.recipe("t.star", &format!("f = Figure('SK_Man')\nf.base('body.glb')\nf.add({g}, 'Cotton')\nf.done()\n")).map_err(|e| e.to_string())?;
        Ok(e.figures(Some(&root), &r, &[]).map_err(|e| e.to_string())?[0].figure.clone())
    }).collect();
    std::fs::remove_dir_all(&root).unwrap();
    out
}

/// How far out a garment's left and right sleeves go, and from where to where it goes up.
/// The cloth is whole, and as good on one side as on the other.
fn reach(f: &relay_art::rig::Figure, what: &str) -> ([f32; 2], [f32; 2]) {
    let s = &f.cloth[0];
    assert!(s.settled && s.inside_mm < 2. && s.stretch < 6., "{what}: {s:?}");
    let cotton = f.mats.iter().position(|m| m == "Cotton").unwrap() as u32;
    let mats = f.mesh.u32s("mat").unwrap();
    let at = (0..f.mesh.faces()).filter(|t| mats[*t] == cotton).flat_map(|t| f.mesh.face_verts(t)).map(|v| f.mesh.positions[*v as usize]);
    at.fold(([0.; 2], [f32::MAX, f32::MIN]), |(o, z), p| ([o[0].max(p[0]), o[1].max(-p[0])], [z[0].min(p[2]), z[1].max(p[2])]))
}

/// His neck cut off halfway up, and everything over his shoulders.
const NECK: [[f32; 3]; 2] = [[0., 0., 1.53], [0., 0., 1.]];
const OPEN: [[f32; 3]; 2] = [[0., 0., 1.46], [0., -0.3, 1.]];

#[test]
fn a_garment_ends_where_a_body_with_no_head_does() {
    let shirt = "cloth.wear('shirt', on = f, step = .016, sleeve = .52, plain = True)";
    let high = "cloth.wear('shirt', on = f, step = .016, sleeve = .52, plain = True, neck = .75, ease = .016)";
    let jacket = "cloth.wear('jacket', on = f, step = .016, collar = True)";
    let wrist = |s: f32| [[s * 0.51, 0., 1.09], [s * 0.7, 0., -0.7]];
    let bones = ["head", "neck_01", "neck_02"];
    let all = [(vec![NECK], &[][..], vec![shirt, high]), (vec![OPEN], &[], vec![shirt, high, jacket]), (vec![OPEN], &bones, vec![shirt]), (vec![OPEN, wrist(1.), wrist(-1.)], &[], vec![jacket])];
    for (ends, gone, garments) in all {
        let top = if ends[0] == NECK { 1.53 } else { 1.5 };
        for (g, f) in garments.iter().zip(ending(&ends, gone, &garments)) {
            let what = format!("{g} on what ends at {ends:?}, without {gone:?}");
            let f = f.unwrap_or_else(|e| panic!("{what}: {e}"));
            let (out, z) = reach(&f, &what);
            // A sleeve to the elbow, or to where the arm ends.
            let far = if g.contains(".52") { 0.38..0.47 } else { 0.5..0.6 };
            assert!(out.iter().all(|o| far.contains(o)) && (out[0] - out[1]).abs() < 0.02, "{what}: its sleeves go {out:?} out");
            let collar = if g.contains("collar") { 0.05 } else { 0. };
            assert!((1.4..top + collar).contains(&z[1]) && (0.77..0.92).contains(&z[0]), "{what}: from {z:?}");
        }
    }
}

/// A garment on a figure drawn here.
fn drawn(man: &str, wear: &str) -> Result<Arc<relay_art::rig::Figure>, String> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{man}f.add({wear}, 'Cotton')\nf.done()\n")).map_err(|e| e.to_string())?;
    Ok(e.figures(None, &r, &[]).map_err(|e| e.to_string())?[0].figure.clone())
}

#[test]
fn a_neck_may_end_closed_or_not_be_there() {
    let head = "f.egg('head+0,-0.03,0.09', (.075, .095, .12), melt = .02)\n";
    let neck = "f.cap('neck_01', 'head', .058, .055, melt = .03)\n";
    assert!(MAN.contains(head) && MAN.contains(neck));
    let stump = MAN.replace(head, "").replace(neck, "f.cap('neck_01', 'neck_02', .058, .055, melt = .03)\n");
    let none = MAN.replace(head, "").replace(neck, "");
    for (man, more) in [(&stump, "neck = .75"), (&none, "neck = .1"), (&none, "open = .03, collar = True")] {
        let what = format!("{more}, on {man}");
        let f = drawn(man, &format!("cloth.wear('shirt', on = f, step = .016, sleeve = .52, {more})")).unwrap_or_else(|e| panic!("{what}: {e}"));
        let (out, z) = reach(&f, &what);
        assert!((out[0] - out[1]).abs() < 0.02 && z[1] > 1.4, "{what}: {out:?} {z:?}");
        if more.contains("collar") {
            // All the way round, not on the longer half of a neckline with a notch in its back.
            let cotton = f.mats.iter().position(|m| m == "Cotton").unwrap() as u32;
            let mats = f.mesh.u32s("mat").unwrap();
            let high = |s: f32| (0..f.mesh.faces()).filter(|t| mats[*t] == cotton).flat_map(|t| f.mesh.face_verts(t)).map(|v| f.mesh.positions[*v as usize]).filter(|p| p[0] * s > 0.02 && p[1] > 0.).map(|p| p[2]).fold(f32::MIN, f32::max);
            assert!((high(1.) - high(-1.)).abs() < 0.015, "a collar on one side: {} and {}", high(1.), high(-1.));
        }
    }
    // Where there is nothing to cut at, it says what to give.
    let sticks = none.replace("(.12, .115, .16)", "(.01, .01, .01)").replace(".115, .125, melt", ".012, .012, melt").replace("(.165, .115, .12)", "(.02, .02, .02)").replace("'upperarm_l', .05, .062", "'upperarm_l', .012, .012");
    let e = drawn(&sticks, "cloth.wear('shirt', on = f, step = .016)").expect_err("sticks have no neck");
    assert!(e.contains("no neck") && e.contains("cuts=[(\"neck\", (x, y, z)"), "{e}");
}

#[test]
fn a_cut_said_is_instead_of_that_one_only() {
    let wear = |man: &str, more: &str| { let f = drawn(man, &format!("cloth.wear('shirt', on = f, {more})")).unwrap_or_else(|e| panic!("{more}: {e}")); reach(&f, more) };
    let (out, z) = wear(MAN, "step = .016, sleeve = .52");
    // The neck: both sleeves and the hem stay.
    let (o, y) = wear(MAN, "step = .016, sleeve = .52, cuts = [('neck', (0, 0, 1.42), (0, -.3, 1))]");
    assert!(o.iter().zip(out).all(|(a, b)| (a - b).abs() < 0.02) && (y[0] - z[0]).abs() < 0.02 && y[1] < z[1] - 0.03, "{o:?} {y:?} and {out:?} {z:?}");
    // One cuff, longer than the kind's: the other, the neck and the hem stay.
    let (o, y) = wear(MAN, "step = .016, sleeve = .33, cuts = [('cuff', 'hand_r', (-.7, 0, -.7))]");
    assert!(o[0] < 0.39 && o[1] > 0.5 && (y[1] - z[1]).abs() < 0.02, "{o:?} {y:?}");
    // On one so small that both cuffs are near each other, each is instead of its own.
    let doll = "f = Figure('SK_Doll')\nf.skeleton('biped', height = .45)\nf.cap('pelvis', 'spine_04', .035, .035, melt = .01)\nf.cap('neck_01', 'head', .016, .015, melt = .01)\nf.egg('head+0,0,.025', (.02, .025, .03), melt = .01)\nf.cap('spine_04+.02,0,.01', 'upperarm_l', .018, .018, both = True, melt = .01)\nf.cap('upperarm_l', 'lowerarm_l', .016, .013, both = True, melt = .01)\nf.cap('lowerarm_l', 'hand_l', .013, .01, both = True, melt = .005)\nf.cap('thigh_l', 'calf_l', .022, .016, both = True, melt = .01)\nf.cap('calf_l', 'foot_l', .016, .011, both = True, melt = .01)\n";
    let (o, _) = wear(doll, "step = .006, ease = .004, cuts = [('cuff', 'lowerarm_l', (.7, 0, -.7)), ('cuff', 'lowerarm_r', (-.7, 0, -.7))]");
    assert!(o.iter().all(|o| (0.08..0.125).contains(o)) && (o[0] - o[1]).abs() < 0.01, "a doll's sleeves go {o:?} out");
}

#[test]
fn a_scarf_does_not_fall_again_for_a_change_out_of_its_reach() {
    let e = Engine::default();
    let scarf = |chest: f64, shin: f64| {
        let src = format!("f = Figure('SK_Man')\nf.human(tris = 9000)\nf.wear('Vest', ['spine', 'clavicle'], out = {chest})\nf.wear('Socks', ['calf', 'foot', 'ball'], out = {shin})\nf.add(cloth.scarf(on = f, h = .3, step = .014), 'Wool')\nf.done()\n");
        let r = e.recipe("t.star", &src).unwrap_or_else(|e| panic!("{e}"));
        let fall = r.figures[0].parts.iter().find_map(|p| relay_art::cloth::fall_of(&p.part.shape)).expect("a scarf");
        relay_art::cloth::fallen(fall, &Default::default()).unwrap_or_else(|e| panic!("{e}"))
    };
    let first = scarf(0.004, 0.004);
    assert!(first.said.settled && first.said.inside_mm < 1., "{:?}", first.said);
    assert!(Arc::ptr_eq(&first, &scarf(0.004, 0.009)), "thicker socks are nothing to a scarf");
    assert!(!Arc::ptr_eq(&first, &scarf(0.009, 0.004)), "a thicker vest is");
}

/// A cord goes along any line drawn on a cloth as it was cut, wherever the cloth fell.
#[test]
fn a_cord_goes_along_a_line_drawn_on_the_cloth() {
    let src = |line: &str| format!("c = cloth.rect(.6, .6, on=[solid.box((.3, .3, .3), at=(0, 0, .15))], at=(0, 0, .5), step=.03)\na = Asset('SM_X')\na.add(c, 'Cloth')\na.add(c.cord({line}, .004), 'Gold')\na.done(ao=0, collide='none')\n");
    let e = relay_art::engine::Engine::default();
    let out = e.build("t.star", &src("[(-.25, -.2), (0, .05), (.25, .2)]"), &[]).unwrap_or_else(|e| panic!("{e}")).1;
    let m = &out[0].built.finished;
    let gold = m.mats.iter().position(|m| m == "Gold").unwrap() as u32;
    let mat = m.mesh.u32s("mat").unwrap();
    let of = |k: bool| -> Vec<[f32; 3]> { (0..m.mesh.faces()).filter(|t| (mat[*t] == gold) == k).flat_map(|t| m.mesh.face_verts(t).iter().map(|v| m.mesh.positions[*v as usize])).collect() };
    let (cord, cloth) = (of(true), of(false));
    // To its triangles, for where it is flat they are far larger than the cord is thick.
    let part = |t: &[[f32; 3]], u: f32, v: f32| -> [f32; 3] { std::array::from_fn(|k| t[0][k] * (1. - u - v) + t[1][k] * u + t[2][k] * v) };
    let over: Vec<[f32; 3]> = cloth.chunks(3).flat_map(|t| (0..=24).flat_map(move |i| (0..=24 - i).map(move |j| part(t, i as f32 / 24., j as f32 / 24.)))).collect();
    let far = |p: &[f32; 3]| over.iter().map(|q| (0..3).map(|k| (p[k] - q[k]).powi(2)).sum::<f32>()).fold(f32::MAX, f32::min).sqrt();
    assert!(cord.len() > 300);
    let most = cord.iter().map(far).fold(0., f32::max);
    assert!(most < 0.014, "it lies on the cloth, not {:.1} mm off", most * 1e3);
    // Over the box in the middle, down its sides at both ends.
    let high = |x: bool| cord.iter().filter(|p| if x { p[0].abs() < 0.05 } else { p[0].abs() > 0.15 }).map(|p| p[2]).fold(f32::MIN, f32::max);
    assert!(high(true) > 0.29, "{}", high(true));
    let bad = e.build("t.star", &src("[(2, 2), (3, 3)]"), &[]).err().expect("beside the cloth").to_string();
    assert!(bad.contains("beside the cloth"), "{bad}");
}

/// A sheet cut to an outline has an uneven grid: hung by its top it is no more stretched than one woven square.
#[test]
fn a_sheet_that_only_hangs_is_not_called_stretched() {
    let said = |c: &str| alone(c).cloth[0].1.clone();
    let sheet = said("cloth.sheet([(-.2, 0), (.2, 0), (.2, 1), (-.2, 1)], pin='top', step=.03, lay=lambda u, v: (u, 0, v))");
    assert!(sheet.stretch < 3. && sheet.findings.is_empty(), "{} % {:?}", sheet.stretch, sheet.findings);
    // What is held too far apart still is.
    let pulled = said("cloth.sheet([(-.2, 0), (.2, 0), (.2, 1), (-.2, 1)], pin=['top'] + [(-.2 + i * .04, 0) for i in range(11)], step=.03, lay=lambda u, v: (u, 0, v * 1.1))");
    assert!(pulled.stretch > 6. && pulled.stretch < 30. && !pulled.findings.is_empty(), "all of it gives, and no one row tears: {} %", pulled.stretch);
}

/// Only what is in its reach is looked at, but a wall as wide as a hall is still a solid, and not a sheet with a hole in it.
#[test]
fn hung_cloth_stays_out_of_a_solid_far_larger_than_it() {
    let make = |wall: &str, more: &str| {
        let e = Engine::default();
        let r = e.recipe("t.star", &format!("f = Figure('SK_A')\nf.human(tris=6000)\nf.add(cloth.cape(1.2, on=[f, solid.box({wall})]{more}), 'Wool', bone='auto')\nf.done()\n")).unwrap_or_else(|e| panic!("{e}"));
        e.figures(None, &r, &[]).map(|f| f[0].figure.clone()).map_err(|e| e.to_string())
    };
    // Hung in it, that is said of a large one as of a small one.
    for wall in ["(1.2, .5, .5), at=(0, .55, .25)", "(6, 3, .5), at=(0, 1.8, .25)"] { assert!(make(wall, "").is_err_and(|e| e.contains("inside what it falls on")), "{wall}") }
    // Blown against a wall it lies on that.
    let f = make("(6, .6, 4), at=(0, .85, 1.5)", ", wind=(0, 9, 0)").unwrap();
    let wool = f.mats.iter().position(|m| m == "Wool").unwrap() as u32;
    let mat = f.mesh.u32s("mat").unwrap();
    let far = (0..f.mesh.faces()).filter(|t| mat[*t] == wool).flat_map(|t| f.mesh.face_verts(t).iter().map(|v| f.mesh.positions[*v as usize][1]).collect::<Vec<_>>()).fold(f32::MIN, f32::max);
    assert!((0.5..0.553).contains(&far), "it reaches {far}, and the wall is at 0.55");
}

#[test]
fn a_cord_over_a_hole_is_said() {
    let bad = |line: &str| fault(&format!("cloth.sheet([(-.3, 0), (.3, 0), (.3, .6), (-.3, .6)], [[(-.1, .2), (.1, .2), (.1, .4), (-.1, .4)]], pin='top', step=.03, lay=lambda u, v: (u, 0, v)).cord({line}, .004)"));
    assert!(bad("[(-.25, .3), (.25, .3)]").contains("draw it in pieces"), "{}", bad("[(-.25, .3), (.25, .3)]"));
}

/// A line of three points that hangs down beside a wall, and how far any of them went from where it hangs.
fn hangs(care: bool, wall: &[Vec<[f32; 3]>], tris: &[[u32; 3]], gap: f64) -> f64 {
    use relay_art::cloth::{solve, sway};
    let at = [[0f32, 0., 0.], [0., 0., -0.1], [0., 0., -0.2]];
    let tie = |i: u32| solve::Tie { v: [i, i + 1], rest: 0.1, k: 1e6 };
    let body = solve::Body { ties: vec![tie(0), tie(1)], mass: vec![0.05; 3], ..Default::default() };
    let moments: Vec<sway::Moment> = wall.iter().map(|w| sway::Moment { stiff: at.to_vec(), wall: w.clone(), down: [0.; 3] }).collect();
    let mut x: Vec<solve::V> = at.iter().map(|p| p.map(|x| x as f64)).collect();
    let mut v = vec![[0.; 3]; 3];
    let l = sway::Loose { body: &body, free: &[0., 0.15, 0.3], over: &[None; 3], back: 0., spring: 40., gap: &[gap; 3], wall: tris, stands: &[], wind: [0.; 3], air: 1.5, blow: 1., floor: None, care, rate: 120., steps: 5 };
    let went = sway::sway(&l, &mut x, &mut v, &moments.iter().collect::<Vec<_>>());
    went.iter().flatten().zip(at.iter().cycle()).map(|(p, a)| solve::len(solve::sub(*p, a.map(|x| x as f64)))).fold(0., f64::max)
}

#[test]
fn a_lock_that_was_in_a_jaw_is_put_outside_of_it_not_thrown_out() {
    // A wall that stands still 13 mm past the lock's tip, as a jaw is once the tip went round its corner.
    let at = |x: f32| vec![[x, -1., -0.25], [x, 1., -0.25], [x, 1., -0.15], [x, -1., -0.15]];
    let wall: Vec<_> = (0..120).map(|_| at(0.013)).collect();
    let far = hangs(false, &wall, &[[0, 1, 2], [0, 2, 3]], 0.002);
    assert!(far > 0.012 && far < 0.03, "the lock went {:.0} mm for a wall 15 mm in", far * 1e3);
}

#[test]
fn a_lock_off_the_corner_of_a_collar_is_outside_of_it() {
    // An edge that points at the lock's middle from 23 mm off, a little to one side: it is under the plane of one of the two faces that
    // meet there, and nearer to where they look together than its gap, but outside and further off than that.
    let tris = [[0, 2, 1], [2, 3, 1], [0, 1, 4], [4, 1, 5], [2, 4, 5], [2, 5, 3], [0, 4, 2], [1, 3, 5]];
    for (care, side) in [(false, 0.014), (true, 0.014), (true, -0.014)] {
        let edge = vec![[-0.018, side, -0.16], [-0.018, side, -0.04], [-0.12, side + 0.02, -0.16], [-0.12, side + 0.02, -0.04], [-0.12, side - 0.02, -0.16], [-0.12, side - 0.02, -0.04]];
        let far = hangs(care, &vec![edge; 120], &tris, 0.02);
        assert!(far < 0.001, "care {care}: an edge that never came near sent the lock {:.0} mm", far * 1e3);
    }
}

#[test]
fn a_lock_that_swings_far_more_than_the_others_is_an_error() {
    use relay_art::check::Severity;
    let line = |by: [f32; 2]| relay_art::rig::swing::Said { of: "bob".into(), bones: 2, off_mm: [0.; 2], on_limbs_mm: None, swings_mm: 0., loop_mm: 0., line: Some((0.2, by.to_vec())), ms: 0. };
    let f = |odd: f32| relay_art::rig::Figure { swung: vec![line([0.05, 0.2]), line([0.06, 0.22]), line([0.06, 0.21]), line([odd, 0.24])], ..Default::default() };
    let told = relay_art::rig::swing::wild(&f(0.298), 0);
    assert!(told.len() == 1 && told[0].severity == Severity::Error && told[0].message.contains("298 mm"), "{told:?}");
    assert!(relay_art::rig::swing::wild(&f(0.15), 0)[0].severity == Severity::Warning);
    // A run throws all of it: no lock is by itself there.
    assert!(relay_art::rig::swing::wild(&f(0.298), 1).is_empty() && relay_art::rig::swing::wild(&f(0.08), 0).is_empty());
    // One made by an earlier run comes off the disk, where what swung is kept as JSON: it is told of all the same.
    let kept = relay_art::rig::Figure { swung: serde_json::from_str(&serde_json::to_string(&f(0.298).swung).unwrap()).unwrap(), ..Default::default() };
    assert_eq!(relay_art::rig::swing::wild(&kept, 0).len(), 1);
}
