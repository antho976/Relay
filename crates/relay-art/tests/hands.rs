//! A hand beside a ruler: as wide and as thick as people's, in one piece at every size, and closed to a fist in which
//! skin lies on skin.

use relay_art::engine::Engine;
use relay_art::rig::Figure;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use std::sync::Arc;

const DIGITS: [&str; 5] = ["thumb", "index", "middle", "ring", "pinky"];

fn made(text: &str) -> Vec<Arc<Figure>> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().map(|m| m.figure).collect()
}

/// What of a point is held by the bones whose names begin so.
fn by(f: &Figure, v: usize, is: &[&str]) -> f32 {
    f.skin[v].iter().filter(|(j, _)| is.iter().any(|n| f.joints[*j as usize].name.starts_with(n))).map(|x| x.1).sum()
}

fn place(f: &Figure, n: &str) -> V3 {
    relay_art::rig::globals(&f.joints, &f.rest())[f.joint(n).unwrap()].t
}

/// The left hand's triangles.
fn left(f: &Figure) -> Vec<[u32; 3]> {
    f.mesh.tris().filter(|t| t.iter().all(|v| f.mesh.positions[*v as usize][0] > 0. && by(f, *v as usize, &["hand", "thumb", "index", "middle", "ring", "pinky"]) > 0.9)).collect()
}

/// How wide and how deep it is where a plane cuts it, in mm: `keep`, whose points count.
fn cut(f: &Figure, tris: &[[u32; 3]], at: V3, way: V3, side: V3, keep: &dyn Fn(usize) -> bool) -> [f32; 2] {
    let (side, p) = (unit(sub(side, mul(way, dot(side, way)))), &f.mesh.positions);
    let up = cross(way, side);
    let mut b = [[f32::MAX, f32::MIN]; 2];
    for t in tris.iter().filter(|t| t.iter().all(|v| keep(*v as usize))) {
        for k in 0..3 {
            let (a, c) = (sub(p[t[k] as usize], at), sub(p[t[(k + 1) % 3] as usize], at));
            let (x, y) = (dot(a, way), dot(c, way));
            if x * y < 0. {
                let q = add(a, mul(sub(c, a), x / (x - y)));
                for (b, w) in b.iter_mut().zip([side, up]) { let d = dot(q, w) * 1e3; *b = [b[0].min(d), b[1].max(d)] }
            }
        }
    }
    b.map(|b| b[1] - b[0])
}

/// Hands of grown people as they are measured: over the knuckles, at the joints of the forefinger, and from the wrist's crease to the middle finger's end.
#[test]
fn a_hand_has_the_measures_of_one() {
    for (masc, tall, wide, joint, long) in [(1, 1.78, 83.0..92.0, 19.5..23.5, 180.0..200.0), (0, 1.65, 73.0..81.5, 16.5..20.0, 163.0..184.0)] {
        let f = made(&format!("f = Figure('SK_A')\nf.human(height={tall}, masc={masc})\n")).remove(0);
        let tris = left(&f);
        let (w, m, i, l) = (place(&f, "hand_l"), place(&f, "middle_01_l"), place(&f, "index_01_l"), place(&f, "pinky_01_l"));
        let (ahead, side) = (unit(sub(m, w)), sub(l, i));
        let over = cut(&f, &tris, add(w, mul(sub(m, w), 0.93)), ahead, side, &|v| by(&f, v, &["thumb"]) < 0.3);
        let (a, b) = (place(&f, "index_02_l"), place(&f, "index_03_l"));
        let at = cut(&f, &tris, a, unit(sub(b, i)), side, &|v| by(&f, v, &["index"]) > 0.6);
        let end = f.mesh.positions.iter().enumerate().filter(|(v, _)| by(&f, *v, &["middle_03_l"]) > 0.5).map(|(_, p)| dot(sub(*p, w), ahead)).fold(0f32, f32::max) * 1e3;
        eprintln!("masc {masc}: over the knuckles {over:?}, the forefinger's joint {at:?}, long {end}");
        assert!(wide.contains(&over[0]) && (24.0..34.0).contains(&over[1]), "masc {masc}: {over:?} over the knuckles");
        assert!(joint.contains(&at[0]) && at[1] < at[0] && at[1] > 0.72 * at[0], "masc {masc}: {at:?} at the forefinger's joint");
        assert!(long.contains(&end), "masc {masc}: {end} long");
    }
}

/// Few triangles or many, thin or fat, old or a child's: no face of a hand is a splinter, and none is turned over against the next.
/// (A finger of very few has three sides, 120 degrees from each to the next.)
#[test]
fn a_hand_is_one_clean_skin() {
    for like in ["tris=6000", "tris=20000", "tris=60000, masc=0", "tris=30000, weight=1.3", "tris=30000, age=80, weight=.2", "height=1.2, age=7"] {
        let f = made(&format!("f = Figure('SK_A')\nf.human({}{like})\n", if like.contains("height") { "" } else { "height=1.8, " })).remove(0);
        let tris = left(&f);
        let at = |t: &[u32; 3]| t.map(|v| f.mesh.positions[v as usize]);
        let mut edges = std::collections::HashMap::new();
        for t in &tris {
            let [a, b, c] = at(t);
            let n = cross(sub(b, a), sub(c, a));
            let long = [len(sub(b, a)), len(sub(c, b)), len(sub(a, c))].into_iter().fold(0f32, f32::max);
            assert!(long * long < 40. * len(n), "{like}: a splinter at {a:?}");
            for k in 0..3 {
                let e = [t[k], t[(k + 1) % 3]].map(|v| f.mesh.positions[v as usize].map(f32::to_bits));
                if let Some(o) = edges.insert(if e[0] < e[1] { e } else { [e[1], e[0]] }, unit(n)) { assert!(dot(o, unit(n)) > -0.75, "{like}: turned over at {a:?}") }
            }
        }
    }
}

/// In a fist the fingers' ends lie in the palm and the thumb's on the fore and middle finger: neither stands off what it touches nor is in it.
#[test]
fn a_fist_is_skin_on_skin() {
    for masc in [1, 0] {
        let f = made(&format!("f = Figure('SK_A')\nf.human(height=1.75, masc={masc})\nf.done()\nf.clip('H', seconds=.2).hand('hand_l', 'fist', start=0, end=.2, fade=.01)\n")).remove(0);
        let c = &f.clips[0];
        let p: Vec<V3> = f.posed(&c.frames[c.frames.len() / 2], &[]);
        let tris = left(&f);
        // How far off `on` the nearest of a digit's last bone is, in mm; below 0 in it.
        let off = |n: &str, on: &[&str]| -> f32 {
            let its: Vec<[V3; 3]> = tris.iter().filter(|t| t.iter().all(|v| by(&f, *v as usize, on) > 0.6)).map(|t| t.map(|v| p[v as usize])).collect();
            let tree = Bvh::new(its.clone());
            (0..p.len()).filter(|v| f.mesh.positions[*v][0] > 0. && by(&f, *v, &[&format!("{n}_03_l")]) > 0.8).filter_map(|v| tree.nearest(p[v], 0.05).map(|(d, q, t)| {
                let [a, b, c] = its[t as usize];
                1e3 * if dot(sub(p[v], q), cross(sub(b, a), sub(c, a))) < 0. { -d } else { d }
            })).fold(f32::MAX, f32::min)
        };
        for n in &DIGITS[1..] {
            let d = off(n, &["hand_l", "thumb_01"]);
            eprintln!("masc {masc}: {n} {d} off the palm");
            assert!((-3.5..2.5).contains(&d), "masc {masc}: {n} {d} mm off the palm");
        }
        let d = off("thumb", &["index_02", "middle_02"]);
        eprintln!("masc {masc}: thumb {d}");
        assert!((-3.5..2.5).contains(&d), "masc {masc}: the thumb {d} mm off the fingers");
    }
}
