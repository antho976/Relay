//! What is broken to the eye is found: a web between two legs, a hole in a coat, a seam come open, a piece in the
//! air, a strap that stops short, weights on the other leg. And a body that is whole has none of it said of it.

use relay_art::check::{Finding, Severity};
use relay_art::engine::Engine;
use relay_art::rig::math::Trs;
use relay_art::rig::{broken, Clip, Figure, Joint};
use relay_mesh::math::V3;
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// A body made by hand: pieces with their material, weights and which layer they are.
#[derive(Default)]
struct Made { at: Vec<V3>, tris: Vec<[u32; 3]>, skin: Vec<[(u16, f32); 8]>, mat: Vec<u32>, worn: Vec<u32> }

const BONES: [(&str, Option<usize>, V3); 6] = [("root", None, [0., 0., 0.]), ("pelvis", Some(0), [0., 0., 1.]), ("thigh_l", Some(1), [0.1, 0., 0.]), ("calf_l", Some(2), [0., 0., -0.5]), ("thigh_r", Some(1), [-0.1, 0., 0.]), ("calf_r", Some(4), [0., 0., -0.5])];

impl Made {
    /// A box with `n` faces along each side, its points hung by `on`.
    fn block(&mut self, lo: V3, hi: V3, n: usize, mat: u32, worn: u32, on: &dyn Fn(V3) -> Vec<(u16, f32)>) {
        for (axis, end) in [(0, false), (0, true), (1, false), (1, true), (2, false), (2, true)] {
            let (u, v) = ((axis + 1) % 3, (axis + 2) % 3);
            let from = self.at.len() as u32;
            for j in 0..=n { for i in 0..=n {
                let mut p = [0.; 3];
                (p[axis], p[u], p[v]) = (if end { hi[axis] } else { lo[axis] }, lo[u] + (hi[u] - lo[u]) * i as f32 / n as f32, lo[v] + (hi[v] - lo[v]) * j as f32 / n as f32);
                self.at.push(p);
                let mut h = [(0, 0.); 8];
                on(p).into_iter().zip(&mut h).for_each(|(w, h)| *h = w);
                self.skin.push(h);
            } }
            let id = |i: usize, j: usize| from + (j * (n + 1) + i) as u32;
            for j in 0..n { for i in 0..n {
                let q = [id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)];
                let two = if end { [[q[0], q[1], q[2]], [q[0], q[2], q[3]]] } else { [[q[0], q[2], q[1]], [q[0], q[3], q[2]]] };
                self.tris.extend(two);
                self.mat.extend([mat; 2]);
                self.worn.extend([worn; 2]);
            } }
        }
    }

    /// `pose` moves some bones in the last of its two frames.
    fn figure(self, mats: &[&str], pose: &[(usize, V3)]) -> Figure {
        let joints: Vec<Joint> = BONES.iter().map(|(n, p, t)| Joint { name: n.to_string(), parent: *p, rest: Trs::at(*t) }).collect();
        let rest: Vec<Trs> = joints.iter().map(|j| j.rest).collect();
        let mut end = rest.clone();
        pose.iter().for_each(|(j, by)| (0..3).for_each(|k| end[*j].t[k] += by[k]));
        // The back of a plate, all here lie before a leg, is its inner side.
        let back = |t: &[u32; 3]| { let [a, b, c] = t.map(|v| self.at[v as usize]); (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]) > 1e-9 };
        let plate = self.mat.iter().zip(&self.tris).map(|(m, t)| if !mats[*m as usize].starts_with("Plate") { 0 } else if back(t) { u32::MAX } else { 1 }).collect();
        let mut mesh = Mesh::from_triangles(self.at, &self.tris);
        mesh.set_layer("part", Domain::Face, Data::U32(Arc::new(self.mat.clone())));
        mesh.set_layer("mat", Domain::Face, Data::U32(Arc::new(self.mat)));
        mesh.set_layer("plate", Domain::Face, Data::U32(Arc::new(plate)));
        mesh.set_layer("worn", Domain::Face, Data::U32(Arc::new(self.worn)));
        Figure { name: "SK_T".into(), joints, mesh, skin: self.skin, mats: mats.iter().map(|m| m.to_string()).collect(), clips: vec![Clip { name: "Move".into(), fps: 10., frames: vec![rest, end], ..Default::default() }], ..Default::default() }
    }
}

fn one(bone: u16) -> impl Fn(V3) -> Vec<(u16, f32)> { move |_| vec![(bone, 1.)] }

/// Two legs and a trunk; every test puts something on them.
fn body() -> Made {
    let mut m = Made::default();
    m.block([0.04, -0.06, 0.], [0.16, 0.06, 0.95], 12, 0, 0, &one(2));
    m.block([-0.16, -0.06, 0.], [-0.04, 0.06, 0.95], 12, 0, 0, &one(4));
    m.block([-0.18, -0.08, 0.93], [0.18, 0.08, 1.7], 12, 0, 0, &one(1));
    m
}

fn told(f: &Figure) -> (Vec<Finding>, Vec<Finding>) { let (still, mut moving) = broken::all(f); (still, moving.remove(0)) }

fn of<'a>(found: &'a [Finding], check: &str) -> &'a Finding { found.iter().find(|f| f.check == check).unwrap_or_else(|| panic!("no {check} in {found:?}")) }

#[test]
fn a_body_that_is_whole_is_left_alone() {
    let (still, moving) = told(&body().figure(&["Skin"], &[(2, [0.1, 0., 0.])]));
    assert!(still.is_empty() && moving.is_empty(), "{still:?} {moving:?}");
}

#[test]
fn a_web_from_leg_to_leg_is_seen_as_the_legs_part() {
    let mut m = body();
    m.block([-0.045, -0.01, 0.35], [0.045, 0.01, 0.45], 6, 1, 0, &|p| vec![(if p[0] > 0. { 2 } else { 4 }, 1.)]);
    let (_, moving) = told(&m.figure(&["Skin", "Denim"], &[(2, [0.15, 0., 0.]), (4, [-0.15, 0., 0.])]));
    let t = of(&moving, "torn");
    assert!(t.severity == Severity::Error && t.message.starts_with("Denim is one web") && t.message.contains("at 0.10 s") && t.message.contains("seen from"), "{t:?}");
    assert!(t.of.contains(&"Denim".to_string()), "{t:?}");
}

/// A shin that goes forward through the front of a coat: a patch of it with coat all round.
#[test]
fn a_layer_that_shows_through_another_is_seen() {
    let mut m = body();
    m.block([-0.22, -0.12, 0.2], [0.22, 0.12, 0.95], 24, 1, 2, &one(1));
    let f = m.figure(&["Skin", "Coat"], &[(2, [0., -0.08, 0.])]);
    let (still, moving) = told(&f);
    assert!(still.iter().all(|f| f.check != "shows"), "{still:?}");
    let t = of(&moving, "shows");
    assert!(t.severity == Severity::Error && t.message.starts_with("Skin shows through Coat") && t.of[..2] == ["Coat".to_string(), "Skin".into()], "{t:?}");
    // Its place is where it is then, so that a camera set on it finds it.
    assert!(t.message.contains(", -0.14, "), "{t:?}");
}

/// A plate is a hand wide, and what comes through the middle of it is seen all the same.
#[test]
fn a_thigh_that_bulges_through_a_plate_is_seen() {
    let mut m = body();
    m.block([0.07, -0.07, 0.64], [0.13, -0.06, 0.72], 6, 0, 0, &one(2));
    m.block([0.03, -0.085, 0.6], [0.17, -0.075, 0.76], 10, 1, 0, &one(1));
    let (still, moving) = told(&m.figure(&["Skin", "Plate"], &[(2, [0., -0.02, 0.])]));
    assert!(still.is_empty(), "{still:?}");
    let t = of(&moving, "shows");
    assert!(t.severity == Severity::Error && t.message.starts_with("Skin shows through Plate"), "{t:?}");
}

/// A hole of a hand's breadth between the legs, open to the floor: told of, with its true size, and no error.
#[test]
fn what_only_the_floor_sees_is_a_warning() {
    let mut m = body();
    let keep: Vec<bool> = m.tris.iter().map(|t| !t.iter().all(|v| { let p = m.at[*v as usize]; p[2] == 0.93 && p[0].abs() < 0.031 })).collect();
    let mut k = keep.iter(); m.tris.retain(|_| *k.next().unwrap());
    m.mat.truncate(m.tris.len());
    m.worn.truncate(m.tris.len());
    let (still, _) = told(&m.figure(&["Skin"], &[]));
    let t = of(&still, "torn");
    assert!(keep.contains(&false) && t.severity == Severity::Warning && t.message.contains("seen from below"), "{t:?}");
    let cm2: f32 = t.message.split(" cm2").next().unwrap().rsplit(' ').next().unwrap().parse().unwrap();
    assert!(cm2 > 20., "{t:?}");
}

/// The same with a plate for a thigh. One that slides out whole lies over the other with its own edge, and is no hole in it.
#[test]
fn a_plate_that_bulges_through_another_is_seen_and_one_that_lies_over_it_is_not() {
    let through = |on: &dyn Fn(V3) -> Vec<(u16, f32)>| {
        let mut m = body();
        m.block([0.05, -0.07, 0.62], [0.15, -0.066, 0.74], 24, 2, 0, on);
        m.block([0.03, -0.085, 0.58], [0.17, -0.075, 0.78], 20, 1, 0, &one(1));
        told(&m.figure(&["Skin", "Plate", "Plate2"], &[(2, [0., -0.02, 0.])])).1
    };
    let bulge = through(&|p| vec![(if (p[0] - 0.1).abs() < 0.025 && (p[2] - 0.68).abs() < 0.035 { 2 } else { 1 }, 1.)]);
    let t = of(&bulge, "shows");
    assert!(t.severity == Severity::Error && t.message.starts_with("Plate2 shows through Plate"), "{t:?}");
    let over = through(&one(2));
    assert!(over.iter().all(|f| f.check != "shows"), "{over:?}");
}

/// Between two halves of a plate one looks past an edge at what is covered straight ahead.
#[test]
fn what_is_seen_through_a_slit_comes_through_nothing() {
    let mut m = body();
    m.block([0.0, -0.105, 0.5], [0.09, -0.095, 0.8], 20, 1, 0, &one(2));
    m.block([0.11, -0.105, 0.5], [0.2, -0.095, 0.8], 20, 1, 0, &one(2));
    let (still, moving) = told(&m.figure(&["Skin", "Plate"], &[(2, [0., 0., 0.])]));
    assert!(still.iter().chain(&moving).all(|f| f.check != "shows"), "{still:?} {moving:?}");
}

/// A tuft two millimetres wide is ten times that where its root spreads, and as long as it was; one held at both ends is torn out.
#[test]
fn a_tuft_is_as_long_as_all_of_it() {
    // Which of its points hang on the shin, the others on the thigh; and where the shin goes.
    let fur = |tip: &dyn Fn(V3) -> bool, by: V3| {
        let mut m = body();
        for i in 0..5 { for j in 0..6 {
            let (x, z) = (0.05 + 0.02 * i as f32, 0.5 + 0.06 * j as f32);
            m.block([x, -0.075, z], [x + 0.002, -0.07, z + 0.05], 1, 1, 0, &|p| vec![(if tip([p[0] - x, p[1], p[2] - z]) { 3 } else { 2 }, 1.)]);
        } }
        told(&m.figure(&["Skin", "Fur"], &[(3, by)])).1
    };
    let spread = fur(&|p| p[0] > 0.001, [0.018, 0., 0.]);
    assert!(spread.iter().all(|f| !f.message.starts_with("Fur")), "{spread:?}");
    let torn = fur(&|p| p[2] > 0.02, [0.5, -0.1, 0.]);
    assert!(torn.iter().any(|f| f.check == "torn" && f.severity == Severity::Error && f.message.starts_with("Fur is drawn out")), "{torn:?}");
}

/// Cloth that goes in and out from row to row lies in blades; fur does so whenever it is bent.
#[test]
fn fur_that_bends_is_not_folded_as_cloth_is() {
    let bent = |what: &str| {
        let mut m = body();
        m.block([0.05, -0.08, 0.5], [0.15, -0.07, 0.6], 8, 1, 0, &|p| vec![(if (p[2] * 80.).round() % 2. == 0. { 2 } else { 3 }, 1.)]);
        told(&m.figure(&["Skin", what], &[(3, [0., -0.03, 0.])])).1
    };
    let (wool, fur) = (bent("Wool"), bent("Fur"));
    assert!(wool.iter().any(|f| f.message.starts_with("Wool lies folded in blades")), "{wool:?}");
    assert!(fur.is_empty(), "{fur:?}");
}

#[test]
fn a_seam_that_lay_edge_on_edge_and_parts_is_seen() {
    let mut m = body();
    // Two halves of a jerkin, front and back, that only touch.
    m.block([-0.2, -0.1, 1.2], [0.2, 0., 1.6], 8, 1, 0, &one(1));
    m.block([-0.2, 0., 1.2], [0.2, 0.1, 1.6], 8, 1, 0, &one(0));
    let (still, moving) = told(&m.figure(&["Skin", "Hide"], &[(0, [0., 0.05, 0.]), (1, [0., -0.05, 0.])]));
    assert!(still.is_empty(), "{still:?}");
    let t = of(&moving, "torn");
    assert!(t.message.contains("Hide"), "{t:?}");
}

#[test]
fn a_piece_in_the_air_and_a_strap_that_stops_short_are_told_of() {
    let mut m = body();
    m.block([0.25, -0.2, 1.4], [0.28, -0.17, 1.43], 2, 1, 0, &one(1));
    // It leaves the back and stops ten centimetres off it; the other touches with neither end.
    m.block([-0.01, 0.05, 1.3], [0.01, 0.2, 1.31], 8, 2, 0, &one(1));
    m.block([-0.3, 0.085, 1.5], [0.3, 0.09, 1.52], 8, 3, 0, &one(1));
    let (still, _) = told(&m.figure(&["Skin", "Gold", "Strap", "Sling"], &[]));
    let all: Vec<&str> = still.iter().filter(|f| f.check == "loose").map(|f| f.message.as_str()).collect();
    assert!(still.iter().any(|f| f.severity == Severity::Error && f.message.starts_with("both ends of Sling stop in the air")), "{still:?}");
    assert!(all.len() == 3 && all.iter().any(|m| m.starts_with("a piece of Gold hangs in the air")) && all.iter().any(|m| m.starts_with("an end of Strap stops in the air")), "{still:?}");
}

#[test]
fn weights_on_the_other_leg_are_told_of_with_no_clip() {
    let mut m = body();
    m.block([0.17, -0.06, 0.1], [0.19, 0.06, 0.4], 4, 1, 0, &one(5));
    let mut f = m.figure(&["Skin", "Greave"], &[]);
    f.clips.clear();
    let still = broken::all(&f).0;
    let t = of(&still, "torn");
    assert!(t.severity == Severity::Error && t.message.starts_with("Greave hangs on a bone of the other limb"), "{t:?}");
}

/// The same body, the same words, however many threads look at it.
#[test]
fn what_is_told_does_not_depend_on_the_threads() {
    let mut m = body();
    m.block([-0.22, -0.12, 0.2], [0.22, 0.12, 0.95], 24, 1, 2, &one(1));
    let f = m.figure(&["Skin", "Coat"], &[(2, [0., -0.08, 0.]), (4, [0.02, -0.075, 0.])]);
    let on = |n: usize| rayon::ThreadPoolBuilder::new().num_threads(n).build().unwrap().install(|| format!("{:?}", broken::all(&f)));
    assert_eq!(on(1), on(7));
}

/// A body of the tool's own, walking: silent, and quick.
#[test]
fn a_walking_human_is_whole() {
    let e = Engine::default();
    let r = e.recipe("t.star", "f = Figure('SK_A')\nf.human(tris=12000)\nf.twist()\nf.done()\nf.clip('Walk', loop=True).walk(1.4)\n").unwrap();
    let f = e.figures(None, &r, &[]).unwrap().remove(0).figure;
    let t = std::time::Instant::now();
    let (still, moving) = told(&f);
    assert!(still.is_empty() && moving.is_empty(), "{still:?} {moving:?}");
    assert!(t.elapsed().as_secs_f32() < 5., "{:?}", t.elapsed());
}
