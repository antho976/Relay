//! What a stranger's plain line gives: paint that is smooth, wood under it that is dry, velvet without threads, planks of which
//! no two are alike, round nails, and letters in the middle of their keys.

use relay_art::engine::{Built, Engine};
use relay_art::tex::paint::{light, pixels};
use relay_art::tex::Kind;
use relay_mesh::math::{len, sub, V3};
use relay_mesh::Mesh;
use std::sync::Arc;

fn built(text: &str) -> Arc<Built> {
    let (_, o, _) = Engine::default().build("t.star", text, &[]).unwrap_or_else(|e| panic!("{e}"));
    o[0].built.clone()
}

fn thing(what: &str) -> Mesh { built(&format!("a = Asset('SM_X')\n{what}\na.done(ao=0, collide='none')")).finished.mesh.clone() }

type Place = ([f32; 3], f32, f32, f32);

/// Linear colours, roughness and metal, and how far the painted surface leans off its own, of every place that is painted.
fn painted(like: &str, shape: &str, size: u32) -> Vec<Place> { painted_on(like, shape, size, 0.) }

/// The same, of its faces that are more than a share of the whole.
fn painted_on(like: &str, shape: &str, size: u32, share: f32) -> Vec<Place> {
    let b = built(&format!("a = Asset('SM_X')\na.add({shape}, 'A')\na.texture({{'A': {like}}}, size={size})\na.done(ao=0, collide='none')"));
    let maps = b.finished.maps.as_ref().unwrap();
    let [c, o, n] = [Kind::Color, Kind::Orm, Kind::Normal].map(|k| pixels(maps.get(k).unwrap()).unwrap());
    let m = &b.finished.mesh;
    let uv = m.v2s("uv").unwrap();
    let mut out = Vec::new();
    let area = |t: usize| { let [a, b, c] = [0, 1, 2].map(|k| m.positions[m.face_verts(t)[k] as usize]); len(relay_mesh::math::cross(sub(b, a), sub(c, a))) };
    let all: f32 = (0..m.faces()).map(area).sum();
    for t in (0..m.faces()).filter(|t| area(*t) >= all * share) {
        for i in 1..20 {
            for j in 1..(20 - i) {
                let k = [i as f32 / 20., j as f32 / 20., (20 - i - j) as f32 / 20.];
                let u: [f32; 2] = std::array::from_fn(|a| (0..3).map(|c| uv[t * 3 + c][a] * k[c]).sum());
                let at = |side: usize| ((1. - u[1]) * side as f32) as usize * side + (u[0] * side as f32) as usize;
                let (c, o, n) = (c.1[at(c.0)], o.1[at(o.0)], n.1[at(n.0)].map(|x| f32::from(x) / 127.5 - 1.));
                out.push((c.map(|x| light(f64::from(x) / 255.) as f32), f32::from(o[1]) / 255., f32::from(o[2]) / 255., n[0].hypot(n[1])));
            }
        }
    }
    out
}

const SLAB: &str = "solid.box((.3, .02, .3), bev=.004)";

fn mid(mut l: Vec<f32>, k: f32) -> f32 { l.sort_by(f32::total_cmp); l[((l.len() - 1) as f32 * k) as usize] }

#[test]
fn enamel_is_smooth() {
    let l = painted("tex.like('lacquer', color='#0d0d0e', wear=0, dirt=0)", SLAB, 1024);
    let lean = mid(l.iter().map(|x| x.3).collect(), 0.9);
    // Hammered foil leans by a tenth and more.
    assert!(lean < 0.03, "nine tenths of it lean less than {lean}");
}

/// Used, on a thin plate, which is all near an edge: it is dull at its corners and shines everywhere else.
#[test]
fn used_enamel_on_a_thin_plate_is_no_tin() {
    let l = painted_on("tex.like('lacquer', color='#0d0d0e', wear=.35, dirt=.3)", "solid.box((.2, .003, .06), bev=.0005)", 1024, 0.1);
    let rough: Vec<f32> = l.iter().map(|x| x.1).collect();
    let (half, most) = (mid(rough.clone(), 0.5), mid(rough, 0.85));
    assert!(half < 0.2 && most - half < 0.03, "half of it is as rough as {half}, the next third up to {most}");
}

#[test]
fn wood_under_paint_is_dry_and_grey() {
    let l = painted("tex.like('paint', under='wood', color='#2f6f73', wear=.9, dirt=0)", SLAB, 1024);
    let bare: Vec<_> = l.iter().filter(|x| x.0[0] > x.0[2] * 1.05).collect();
    assert!(bare.len() * 200 > l.len(), "{} of {} places are bare", bare.len(), l.len());
    let of = |k: &dyn Fn(&&Place) -> f32| mid(bare.iter().map(k).collect(), 0.5);
    let (rough, metal, warm) = (of(&|x| x.1), of(&|x| x.2), of(&|x| x.0[0] / x.0[2].max(1e-4)));
    assert!(rough > 0.75 && metal < 0.05, "rough {rough}, metal {metal}");
    // Varnished or copper it is three times as red as blue.
    assert!(warm < 2.6, "{warm} times as red as blue");
}

#[test]
fn velvet_shows_no_thread_and_its_face_is_dark() {
    let l = painted("tex.like('velvet', color='#6d0f1e', wear=0, dirt=0)", SLAB, 1024);
    let red = mid(l.iter().map(|x| x.0[0]).collect(), 0.5);
    let asked = light(f64::from(0x6d) / 255.) as f32;
    assert!(red > asked * 0.4 && red < asked * 1.15, "{red} for {asked}");
    // Its pile lies over, a hand's breadth one way and the next another: that is a lean, and no thread. A thread leans otherwise a pixel or two on.
    let b = built(&format!("a = Asset('SM_X')\na.add({SLAB}, 'A')\na.texture({{'A': tex.like('velvet', color='#6d0f1e', wear=0, dirt=0)}}, size=1024)\na.done(ao=0, collide='none')"));
    let (side, n) = pixels(b.finished.maps.as_ref().unwrap().get(Kind::Normal).unwrap()).unwrap();
    let on = (side / 4..side * 3 / 4).flat_map(|y| (side / 4..side * 3 / 4).map(move |x| y * side + x));
    let step = mid(on.map(|k| { let d = |i: usize| (f32::from(n[k][i]) - f32::from(n[k + 2][i])) / 127.5; d(0).hypot(d(1)) }).collect(), 0.5);
    assert!(step < 0.03, "it leans otherwise by {step} two pixels on, as threads do");
}

#[test]
fn a_letter_alone_has_its_middle_where_it_is_put() {
    let tall = |t: &str| { let (lo, hi) = thing(&format!("a.add(solid.text({t}, size=.01, t=.001), 'Ink')")).bounds().unwrap(); [lo[1], hi[1]] };
    let [a, b] = tall("'E', font='sans'").map(|x| x * 1000.);
    assert!((a + b).abs() < 0.3, "from {a} to {b} mm");
    assert!(tall("'EH'")[0].abs() < 0.0003 && tall("'EH', mid=True")[0] < -0.004, "words stand on their line unless told not to");
}

fn findings(what: &str, check: &str) -> Vec<String> {
    let (r, out, _) = Engine::default().build("t.star", &format!("a = Asset('SM_X')\n{what}\na.done(ao=0, collide='none')"), &[]).unwrap_or_else(|e| panic!("{e}"));
    let c = relay_art::check::Config::parse("[defaults]\nclose = true\n").unwrap();
    relay_art::check::check(&out[0].built, r.assets.first(), c.rules_for("SM_X")).findings.iter().filter(|f| f.check == check).map(|f| f.message.clone()).collect()
}

#[test]
fn letters_off_their_keys_and_a_ribbon_to_nowhere_are_named() {
    let keys = |mid: &str| format!("for i in range(5):\n    a.add(solid.cyl(.007, .004, at=(i * .02, 0, 0), seg=32), 'Key')\n    a.add(solid.text('ABCDE'[i], size=.0075, t=.0004, font='sans', mid={mid}).move(at=(i * .02, 0, .0019)), 'Letter')");
    let off = findings(&keys("False"), "off_centre");
    assert!(off.len() == 1 && off[0].contains("Letter") && off[0].contains("Key") && off[0].contains("5 such"), "{off:?}");
    assert!(findings(&keys("True"), "off_centre").is_empty());
    let tape = |long: f32| format!("a.add(solid.cyl(.02, .01, at=(0, 0, 0), seg=48), 'Spool')\na.add(solid.cyl(.02, .01, at=(.2, 0, 0), seg=48), 'Spool')\na.add(solid.box(({long}, .0005, .007), at=({long} / 2, 0, 0)), 'Ribbon')");
    let loose = findings(&tape(0.1), "loose_end");
    assert!(loose.len() == 1 && loose[0].contains("mid-air"), "{loose:?}");
    assert!(findings(&tape(0.2), "loose_end").is_empty());
}

/// The widths of a chest's front boards, and the heads of its nails.
#[test]
fn no_two_planks_are_alike_and_nails_are_round() {
    let m = thing("a.add(forge.boards((.9, 1.2), along='x', seed=2))");
    let part = m.u32s("part").unwrap();
    let mut wide: Vec<f32> = Vec::new();
    for k in 0..=*part.iter().max().unwrap() {
        let l: Vec<V3> = (0..m.faces()).filter(|f| part[*f] == k).flat_map(|f| m.face_verts(f).to_vec()).map(|v| m.positions[v as usize]).collect();
        if l.is_empty() { continue }
        let (lo, hi) = l.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|i| a[i].min(p[i])), std::array::from_fn(|i| b[i].max(p[i]))));
        if hi[0] - lo[0] > 0.8 { wide.push(hi[2] - lo[2]) }
    }
    let (a, b) = wide.iter().fold((f32::MAX, 0f32), |(a, b), x| (a.min(*x), b.max(*x)));
    assert!(wide.len() > 4 && b > a * 1.18, "{wide:?}");
    // A head from above: as far out on every side, near enough.
    let m = thing("board = solid.box((.2, .2, .02))\nplate = solid.box((.1, .1, .003), at=(0, 0, .0115))\na.add(board, 'Oak')\na.add(forge.fasten(plate, board, 'nails', r=.006), 'Iron')");
    let top = m.positions.iter().map(|p| p[2]).fold(f32::MIN, f32::max);
    let tip = *m.positions.iter().max_by(|a, b| a[2].total_cmp(&b[2])).unwrap();
    let near: Vec<V3> = m.positions.iter().filter(|p| len(sub([p[0], p[1], 0.], [tip[0], tip[1], 0.])) < 0.012 && p[2] > 0.0132).copied().collect();
    let c = [0, 1].map(|k| near.iter().map(|p| p[k]).sum::<f32>() / near.len() as f32);
    let mut out = [0f32; 12];
    for p in &near { let (x, y) = (p[0] - c[0], p[1] - c[1]); let k = ((y.atan2(x) / std::f32::consts::TAU + 0.5) * 12.) as usize % 12; out[k] = out[k].max(x.hypot(y)) }
    let (a, b) = out.iter().fold((f32::MAX, 0f32), |(a, b), x| (a.min(*x), b.max(*x)));
    assert!(near.len() > 60 && a > b * 0.72 && top > 0.0145, "{} points, from {a} to {b} out", near.len());
}

/// The plate under a shut hasp is let in flush: its heads would come out through the tongue. Open, they are seen.
#[test]
fn no_head_comes_out_through_the_hasp() {
    let of = |open: u32| thing(&format!("a.add(forge.hasp(.12, open={open}, lock='none'))")).positions.len();
    assert!(of(90) > of(0) + 300, "{} points open, {} shut", of(90), of(0));
}

/// Blood let run over sculpted stone is seen: the stone the game gets has few faces, and none of them covers a thin run.
#[test]
fn what_runs_over_sculpted_stone_is_not_covered_by_it() {
    let m = built("a = Asset('SM_X')\na.add(solid.box((.8, .5, .5), at=(0, 0, .25), bev=.01).cut(solid.cyl(.15, .1, at=(0, 0, .5), seg=64)).weather('stone', age=.6, seed=3), 'Stone')\na.spill('Blood', at=(0, 0, .6), runs=7, wide=.03, long=.9, seed=2)\na.done(ao=0, collide='none', tris=6000)").finished.mesh.clone();
    let part = m.u32s("part").unwrap().to_vec();
    let stone = relay_mesh::bvh::Bvh::of(&m.select_faces(|f| part[f] == 0));
    let (mut all, mut under) = (0f32, 0f32);
    for f in (0..m.faces()).filter(|f| part[*f] == 1) {
        let v: Vec<V3> = m.face_verts(f).iter().map(|v| m.positions[*v as usize]).collect();
        let n = relay_mesh::math::cross(sub(v[1], v[0]), sub(v[2], v[0]));
        let l = len(n);
        if l < 1e-12 { continue }
        let n = n.map(|x| x / l);
        let at: V3 = std::array::from_fn(|k| (v[0][k] + v[1][k] + v[2][k]) / 3. + n[k] * 2e-4);
        all += l;
        if stone.meets(at, n, 0.004) { under += l }
    }
    println!("{under} of {all}");
    assert!(all > 1e-3 && under < 0.09 * all, "{under} of {all} is under the stone");
}
