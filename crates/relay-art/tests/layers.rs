//! What is worn over something else stays over it: a shirt in a coat, hair in a hat, a hand beside a skirt; and what hangs by
//! straps or lies on shoulders is really worn.

use relay_art::cloth::{fallen, fall_of};
use relay_art::engine::Engine;
use relay_art::rig::look::{sides, Worn};
use relay_art::rig::Figure;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{cross, dot, sub, unit, V3};
use std::sync::Arc;

const BODY: &str = "f = Figure('SK_One')\nf.human(masc=.2, height=1.72, tris=8000)\n";

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
}

fn faces(f: &Figure, mat: &str) -> Vec<[u32; 3]> {
    let own = f.mesh.u32s("mat").unwrap();
    f.mesh.tris().zip(own).filter(|(_, m)| f.mats[**m as usize] == mat).map(|x| x.0).collect()
}

fn corners(f: &Figure, at: &[V3], mat: &str) -> Vec<[V3; 3]> { faces(f, mat).iter().map(|t| t.map(|v| at[v as usize])).collect() }

#[test]
fn an_open_front_is_not_drawn_over_its_sleeves() {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{BODY}f.add(cloth.wear('coat', on=f, open=.12, fit='loose', folds=0), 'Wool')\nf.done()")).unwrap_or_else(|e| panic!("{e}"));
    let p = fallen(fall_of(&r.figures[0].parts[0].part.shape).expect("cloth"), &Default::default()).unwrap().pattern.clone();
    let arm: std::collections::HashSet<u32> = p.arms.iter().copied().collect();
    let n = |t: &[u32; 3]| { let [a, b, c] = t.map(|v| p.at[v as usize].map(|x| x as f32)); unit(cross(sub(b, a), sub(c, a))) };
    let mut sides: std::collections::HashMap<[u32; 2], Vec<usize>> = Default::default();
    for (i, t) in p.tris.iter().enumerate() { for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); sides.entry([a.min(b), a.max(b)]).or_default().push(i) } }
    let sleeve = |i: usize| p.tris[i].iter().all(|v| arm.contains(v));
    let top = p.arms.iter().map(|v| p.at[*v as usize][2]).fold(f64::MIN, f64::max);
    let seam: Vec<&Vec<usize>> = sides.iter().filter(|(e, t)| t.len() == 2 && sleeve(t[0]) != sleeve(t[1]) && p.at[e[0] as usize][2] > top - 0.09).map(|x| x.1).collect();
    assert!(seam.len() > 20, "{} sides of the seams over the shoulders", seam.len());
    let folded = seam.iter().filter(|t| dot(n(&p.tris[t[0]]), n(&p.tris[t[1]])) < -0.1).count();
    assert!(folded * 20 <= seam.len(), "{folded} of {} are folded back on themselves", seam.len());
}

#[test]
fn a_shirt_stays_in_its_coat_at_rest_and_in_a_stance() {
    let f = made(&format!("{BODY}f.add(cloth.wear('shirt', on=f), 'Linen')\nf.add(cloth.wear('coat', on=f, open=.12, fit='loose'), 'Wool')\nf.done()\nf.clip('Idle', loop=True).idle(2, stance='hips')"));
    let w = Worn::new(&f).expect("it wears something");
    let pose = f.posed(&f.clips[0].frames[f.clips[0].frames.len() / 2], &[]);
    for (at, what) in [(&f.mesh.positions[..], "as it is made"), (&pose[..], "with its hands on its hips")] {
        let most = sides().iter().flat_map(|s| w.from(at, s).through).map(|p| p.area * 1e4).fold(0., f32::max);
        assert!(most < 2., "{most:.1} cm2 of the shirt shows through the coat {what}");
    }
}

#[test]
fn hair_ends_in_the_hat_that_is_on_it() {
    let f = made(&format!("{BODY}f.hat('brimmed', 'Felt', brim=.09, tilt=6)\nf.hair('wavy', 'auburn', cut='neck')\nf.done()"));
    let g = &f.grooms[0];
    let hat = Bvh::new(corners(&f, &f.mesh.positions, "Felt"));
    let s = g.strands(&g.posed(None, g.points()), 7);
    // Into its lining is under it still: through both of its sides is out.
    let through = s.at.chunks(s.n).filter(|l| l.windows(2).filter(|w| hat.segment_hits(w[0], w[1]).is_some()).count() > 1 && hat.nearest(l[s.n - 1], 1.).is_some_and(|(_, q, t)| { let [a, b, c] = hat.triangles()[t as usize]; dot(sub(l[s.n - 1], q), cross(sub(b, a), sub(c, a))) > 0. })).count();
    let all = s.at.len() / s.n;
    assert!(all > 1000 && through * 200 <= all, "{through} of {all} hairs go through the hat");
    // And there is hair below it still, as low as the neck.
    let chin = f.joints.iter().position(|j| j.name == "head").map(|j| relay_art::rig::globals(&f.joints, &f.rest())[j].t[2]).unwrap();
    let long = s.at.chunks(s.n).filter(|l| l[s.n - 1][2] < chin).count();
    assert!(long * 4 > all, "{long} of {all} hairs come out under it");
}

#[test]
fn hands_hang_beside_a_skirt_and_not_in_it() {
    let f = made(&format!("{BODY}f.add(cloth.wear('dress', on=f, sleeve=.9, leg=.9, skirt=.45), 'Wool')\nf.done()\nf.clip('Idle', loop=True).idle(2, stance='relaxed')"));
    let c = &f.clips[0];
    let at = f.posed(&c.frames[c.frames.len() / 2], &[]);
    // Its outer side alone, for between that and its lining is in it too, and not the cuff a hand comes out of.
    let sleeve = |t: &[u32; 3]| t.iter().any(|v| f.skin[*v as usize].iter().any(|h| h.1 > 0.1 && ["arm", "hand"].iter().any(|n| f.joints[h.0 as usize].name.contains(n))));
    let worn = f.mesh.u32s("worn").unwrap();
    let skirt = Bvh::new(f.mesh.tris().zip(worn).filter(|(t, w)| **w > 0 && *w % 2 == 0 && !sleeve(t)).map(|x| x.0.map(|v| at[v as usize])).collect());
    let round = relay_mesh::Winding::new(skirt.triangles().to_vec());
    let hands: Vec<bool> = f.joints.iter().map(|j| ["index", "middle", "ring", "pinky"].iter().any(|n| j.name.starts_with(n))).collect();
    let (mut all, mut inside, mut deep) = (0, 0, 0f32);
    for (p, h) in at.iter().zip(&f.skin) {
        if !hands[h[0].0 as usize] { continue }
        all += 1;
// By all of it round the place: beside the crest of a fold the nearest face may look any way.
        inside += usize::from(skirt.nearest(*p, 0.3).is_some_and(|(d, ..)| { deep = deep.max(if round.inside(*p) { d } else { 0. }); d > 0.007 }) && round.inside(*p));
    }
    assert!(all > 100 && inside * 50 <= all, "{inside} of {all} places of the fingers are in the skirt, {:.0} mm at most", deep * 1e3);
}

#[test]
fn an_apron_hangs_from_the_neck_and_is_tied_behind() {
    let f = made(&format!("{BODY}f.add(cloth.wear('shirt', on=f), 'Linen')\nf.add(cloth.wear('apron', on=f), 'Apron')\nf.done()"));
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let bone = |n: &str| g[f.joints.iter().position(|j| j.name == n).unwrap()].t;
    let (neck, hips) = (bone("neck_01"), bone("pelvis"));
    let at: Vec<V3> = faces(&f, "Apron").iter().flatten().map(|v| f.mesh.positions[*v as usize]).collect();
    let any = |what: &str, on: &dyn Fn(&V3) -> bool| assert!(at.iter().any(on), "no {what}");
    any("strap behind the neck", &|p| p[1] > neck[1] + 0.02 && p[2] > neck[2] - 0.05 && p[0].abs() < 0.03);
    for s in [1., -1.] { any("strap over a shoulder", &|p| p[0] * s > 0.03 && p[2] > neck[2] - 0.06) }
    any("bow at the back", &|p| p[1] > hips[1] + 0.05 && p[2] > hips[2] && p[0].abs() < 0.05);
    any("skirt to the knee", &|p| p[1] < hips[1] && p[2] < 0.62);
    // The strap lies on what is there: no more than a finger off it.
    let under = Bvh::new(f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|(_, m)| f.mats[**m as usize] != "Apron").map(|x| x.0.map(|v| f.mesh.positions[v as usize])).collect());
    let off = at.iter().filter(|p| p[2] > neck[2] - 0.12).map(|p| under.nearest(*p, 1.).unwrap().0).fold(0., f32::max);
    // Taut from the chest to the shoulder it goes straight over the hollow above a collarbone.
    assert!(off < 0.03, "the strap stands {:.0} mm off the neck", off * 1e3);
}

#[test]
fn a_shawl_goes_round_the_shoulders_and_crosses_in_front() {
    let f = made(&format!("{BODY}f.add(cloth.wear('shawl', on=f), 'Wool')\nf.done()"));
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let bone = |n: &str| g[f.joints.iter().position(|j| j.name == n).unwrap()].t;
    let (neck, arm) = (bone("neck_01"), bone("upperarm_l"));
    let wool = Bvh::new(corners(&f, &f.mesh.positions, "Wool"));
    for x in [arm[0], -arm[0]] { assert!(wool.ray([x, arm[1], arm[2] + 0.3], [0., 0., -1.], 0.5).is_some(), "a shoulder is bare") }
    assert!(wool.ray([0., 1., neck[2] - 0.2], [0., -1., 0.], 2.).is_some(), "the back is bare");
    // On the breast there are two layers, one over the other: two sheets have four sides.
    let (mut o, mut met) = ([0., -1., neck[2] - 0.24], 0);
    while let Some(h) = wool.ray(o, [0., 1., 0.], 0.98 - (o[1] + 1.)) { met += 1; o[1] += h.t + 1e-4; if o[1] > -0.02 { break } }
    assert!(met >= 4, "its ends do not cross: {met} sides are met");
}

#[test]
fn a_shirt_is_buttoned_at_the_throat() {
    let f = made(&format!("{BODY}f.add(cloth.wear('shirt', on=f), 'Linen')\nf.done()"));
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let neck = g[f.joints.iter().position(|j| j.name == "neck_01").unwrap()].t;
    let linen = Bvh::new(corners(&f, &f.mesh.positions, "Linen"));
    // Looked at from before it there is cloth all the way up its middle, to the foot of the neck.
    let low = (0..20).map(|i| neck[2] - 0.1 + i as f32 * 0.004).filter(|z| linen.ray([0., -1., *z], [0., 1., 0.], 1. + neck[1]).is_none()).fold(f32::MAX, f32::min);
    assert!(low > neck[2] - 0.045, "it gapes from {:.0} mm under the neck on", (neck[2] - low) * 1e3);
}

#[test]
fn a_shawl_over_a_dress_that_swings_keeps_its_outer_side() {
    let wear = "f.add(cloth.wear('dress', on=f, sleeve=.9, leg=.9), 'Wool')\nf.add(cloth.wear('shawl', on=f), 'Shawl')\nf.done()";
    let count = |clip: &str| { let f = made(&format!("{BODY}{wear}{clip}")); let w = f.mesh.u32s("worn").unwrap(); let own = f.mesh.u32s("mat").unwrap(); w.iter().zip(own).filter(|(w, m)| **w % 2 == 0 && f.mats[**m as usize] == "Shawl").count() };
    let (still, moves) = (count(""), count("\nf.clip('Idle', loop=True).idle(2, stance='relaxed')"));
    assert!(moves * 20 >= still * 19, "of {still} faces of it {moves} are left once it moves");
}
