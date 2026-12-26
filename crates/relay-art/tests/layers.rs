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
    // And there is hair below it still, as low as the chin: 2 cm over the joint the head turns on, by the measures hair is cut by.
    let chin = f.joints.iter().position(|j| j.name == "head").map(|j| relay_art::rig::globals(&f.joints, &f.rest())[j].t[2] + 0.021).unwrap();
    let long = s.at.chunks(s.n).filter(|l| l[s.n - 1][2] < chin).count();
    assert!(long * 4 > all, "{long} of {all} hairs come out under it");
}

#[test]
fn hair_is_as_long_as_it_was_cut() {
    // Shortened by its locks' own lengths and layered over the cut as well, half of a neck's length ended over the chin.
    let ends = |more: &str| {
        let f = made(&format!("{BODY}f.hair('wavy', 'auburn', cut='neck'{more})\nf.done()"));
        let s = f.grooms[0].strands(&f.grooms[0].posed(None, f.grooms[0].points()), 7);
        let mut z: Vec<f32> = s.at.chunks(s.n).map(|l| l[s.n - 1][2]).collect();
        z.sort_by(f32::total_cmp);
        z
    };
    let (line, z) = (ends(", layers=0"), ends(""));
    let (line, half, low) = (line[line.len() / 2], z[z.len() / 2], z[z.len() / 20]);
    assert!(half - line < 0.025 && half > line && (low - line).abs() < 0.01, "cut at {line:.3} m, half of it ends over {half:.3} and a twentieth under {low:.3}");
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

#[test]
fn trousers_go_into_the_boots_whatever_was_put_on_between() {
    let legs = |lines: &str| { let f = made(&format!("{BODY}{lines}f.done()")); let low = corners(&f, &f.mesh.positions, "Twill").iter().flatten().map(|p| p[2]).fold(f32::MAX, f32::min); (low, f.notes.clone()) };
    let (trousers, shirt) = ("f.add(cloth.wear('trousers', on=f), 'Twill')\n", "f.add(cloth.wear('shirt', on=f), 'Linen')\n");
    let boots = "f.shoes('riding', 'Boot', tuck=True)\n";
    let free = legs(trousers).0;
    for order in [format!("{boots}{shirt}{trousers}"), format!("{trousers}{shirt}{boots}")] {
        let (low, notes) = legs(&order);
        assert!(low > free + 0.12, "they end at {low:.2} m, and with no boots at {free:.2}: {order}");
        assert!(!notes.iter().any(|n| n.contains("tuck=True")), "{notes:?}");
    }
    let (_, notes) = legs(&format!("{boots}{shirt}"));
    assert!(notes.iter().any(|n| n.contains("nothing to take in")), "there are no trousers, and nothing says so: {notes:?}");
}

#[test]
fn a_sheet_hung_behind_the_back_for_a_shawl_is_worn_as_one() {
    // It was only told of, and tore on the arms all the same: a line from one arm behind the neck to the other means a shawl.
    let hung = "f.add(cloth.hang(.42, along=['upperarm_l:.5+0,-.06,0', 'upperarm_l:.1', 'spine_05@150', 'neck_01@180', 'spine_05@-150', 'upperarm_r:.1', 'upperarm_r:.5+0,-.06,0'], on=f, w=1.5, fabric='wool'), 'Shawl')\n";
    let f = made(&format!("{BODY}f.add(cloth.wear('shirt', on=f), 'Linen')\n{hung}f.done()\nf.clip('Idle', loop=True).idle(2, stance='relaxed')"));
    let said: Vec<_> = f.cloth.iter().flat_map(|s| &s.findings).map(|f| f.message.clone()).filter(|f| f.contains("cloth.hang()")).collect();
    assert!(said.is_empty(), "{said:?}");
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let neck = g[f.joints.iter().position(|j| j.name == "neck_01").unwrap()].t;
    let wool = Bvh::new(corners(&f, &f.mesh.positions, "Shawl"));
    assert!(wool.ray([0., -1., neck[2] - 0.22], [0., 1., 0.], 1.).is_some(), "nothing of it is before the breast");
}

#[test]
fn an_officers_coat_brings_what_tells_who_wears_it() {
    let f = made(&format!("{BODY}f.add(cloth.wear('shirt', on=f), 'Linen')\nf.add(cloth.wear(\"officer's coat\", on=f), 'Coat')\nf.done()"));
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let bone = |n: &str| g[f.joints.iter().position(|j| j.name == n).unwrap()].t;
    for m in ["Coat", "Wool_7c2a24_a88a4e", "Braid_a88a4e", "Silk_641f28", "Leather_2e1d14", "Brass"] { assert!(!faces(&f, m).is_empty(), "no {m} in {:?}", f.mats) }
    // Lace on both shoulders; the sash round the waist and not the arms.
    let braid = corners(&f, &f.mesh.positions, "Braid_a88a4e");
    for n in ["upperarm_l", "upperarm_r"] { assert!(braid.iter().flatten().any(|p| (p[0] - bone(n)[0]).abs() < 0.04 && p[2] > bone(n)[2]), "nothing on {n}") }
    let wide = corners(&f, &f.mesh.positions, "Silk_641f28").iter().flatten().map(|p| p[0].abs()).fold(0., f32::max);
    assert!(wide < bone("lowerarm_l")[0].abs() + 0.05, "the sash is {wide:.2} m to a side");
    assert!(f.mesh.faces() < 120_000, "{} triangles", f.mesh.faces());
    // A plain coat has none of it, and metal buttons in two rows bring lace of their own metal.
    let plain = made(&format!("{BODY}c = cloth.wear('coat', on=f)\nf.add(c, 'Coat')\nf.add(c.buttons(n=4), 'Horn')\nf.done()"));
    assert!(plain.mats.iter().all(|m| !m.contains("laced") && !m.contains("Braid")), "{:?}", plain.mats);
    let two = made(&format!("{BODY}c = cloth.wear('coat', on=f)\nf.add(c, 'Coat')\nf.add(c.buttons(n=7), 'Brass')\nf.done()"));
    assert!(two.mats.iter().any(|m| m == "Coat_laced_a4884f"), "{:?}", two.mats);
}

#[test]
fn a_coat_has_holes_for_its_buttons() {
    // Of horn: six of brass make it a uniform, whose collar, cuffs and lapels are laced and no more of the coat's own stuff.
    let coat = |more: &str| faces(&made(&format!("{BODY}c = cloth.wear('coat', on=f, open=.12)\nf.add(c, 'Wool'){more}\nf.done()")), "Wool").len();
    let (none, six) = (coat(""), coat("; f.add(c.buttons(n=6, r=.01), 'Horn')"));
    assert!(six > none + 6 * 100, "{none} faces of the coat with no buttons, {six} with six");
}

#[test]
fn a_garment_lies_in_folds_and_its_hem_in_waves() {
    let e = Engine::default();
    // How far its points stand off the mean of all those round them, over a hand's breadth of the back; and the hem off a plain round. Those
    // round one at the edge of that breadth lie beyond it too, or a plain back that slopes would count as uneven all along the edge. Cloth
    // falls by luck, so it is three bodies' and not one's.
    const BODIES: [&str; 3] = [BODY, "f = Figure('SK_One')\nf.human(height=1.75, tris=9000)\n", "f = Figure('SK_One')\nf.human(height=1.70, masc=.1, tris=9000)\n"];
    let on = |body: &str, kind: &str, folds: f64| {
        let r = e.recipe("t.star", &format!("{body}f.add(cloth.wear({kind}, on=f, folds={folds}), 'Wool')\nf.done()")).unwrap_or_else(|e| panic!("{e}"));
        let p = fallen(fall_of(&r.figures[0].parts[0].part.shape).expect("cloth"), &Default::default()).unwrap().pattern.clone();
        let (lo, hi) = p.at.iter().fold((f64::MAX, f64::MIN), |a, q| (a.0.min(q[2]), a.1.max(q[2])));
        let rough = |of: &dyn Fn(&[f64; 3], f64) -> bool, more: f64| {
            let [own, all]: [Vec<&[f64; 3]>; 2] = [0., more].map(|m| p.at.iter().filter(|q| of(q, m)).collect());
            let off = own.iter().map(|q| { let (n, s) = all.iter().filter(|o| (0..3).map(|k| (o[k] - q[k]).powi(2)).sum::<f64>() < 0.05 * 0.05).fold((0., 0.), |a, o| (a.0 + 1., a.1 + o[0].hypot(o[1]))); (q[0].hypot(q[1]) - s / n).powi(2) }).sum::<f64>();
            (off / own.len() as f64).sqrt() * 1e3
        };
        (rough(&|q, m| q[1] > 0.03 - m && q[0].abs() < 0.13 + m && q[2] < hi - 0.12 + m && q[2] > hi - 0.55 - m, 0.05), rough(&|q, _| q[2] < lo + 0.06, 0.))
    };
    let of = |kind: &str, folds: f64| BODIES.iter().map(|b| on(b, kind, folds)).fold((0., 0.), |a, x| (a.0 + x.0 / 3., a.1 + x.1 / 3.));
    for (kind, trunk, hem) in [("'coat', fabric='wool', leg=.6", 1.7, 1.35), ("'shirt', fabric='linen'", 1.25, 1.1)] {
        let (plain, folded) = (of(kind, 0.), of(kind, 1.));
        assert!(folded.0 > plain.0 * trunk && folded.1 > plain.1 * hem, "{kind}: its back is uneven by {:.1} mm with folds and {:.1} without, its hem by {:.1} and {:.1}", folded.0, plain.0, folded.1, plain.1);
    }
}

#[test]
fn a_sleeve_out_of_a_vest_has_no_hole_beside_it() {
    let sleeve = |more: &str| { let f = made(&format!("{BODY}f.add(cloth.wear('shirt', on=f, sleeve=.7), 'Linen')\n{more}f.done()")); let arm = f.joints.iter().position(|j| j.name == "upperarm_l").map(|j| relay_art::rig::globals(&f.joints, &f.rest())[j].t).unwrap(); corners(&f, &f.mesh.positions, "Linen").iter().filter(|t| t[0][0] > arm[0] + 0.05).map(|[a, b, c]| { let n = cross(sub(*b, *a), sub(*c, *a)); dot(n, n).sqrt() / 2. }).sum::<f32>() };
    let (alone, under) = (sleeve(""), sleeve("f.add(cloth.wear('vest', on=f, fabric='suede'), 'Suede')\n"));
    assert!(under > alone * 0.97, "of {:.0} cm2 of the sleeve {:.0} are left under a vest", alone * 1e4, under * 1e4);
}

#[test]
fn nothing_of_an_arm_shows_through_the_sleeve_beside_a_vest() {
    for (body, fall) in [("masc=1, height=1.80, muscle=.6, weight=.5, age=48", "linen"), ("masc=.2, height=1.72, tris=8000", "cotton")] {
        let f = made(&format!("f = Figure('SK_One')\nf.human({body})\nf.add(cloth.wear('shirt', on=f, fabric='{fall}', sleeve=.7, cuffs=.05), 'Linen')\nf.add(cloth.wear('trousers', on=f, fabric='wool'), 'Wool')\nf.add(cloth.wear('vest', on=f, fabric='suede'), 'Suede')\nf.done()"));
        let g = relay_art::rig::globals(&f.joints, &f.rest());
        let bone = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap();
        let own = f.mesh.u32s("mat").unwrap();
        // From the arm's inner side straight out one looks through the armhole at the chest, with the shirt round both: that is not bare. The
        // vest is, and nothing at all.
        let [shirt, rest] = [true, false].map(|of| Bvh::new(f.mesh.tris().zip(own).filter(|(_, m)| (f.mats[**m as usize] != "Suede") == of).map(|(t, _)| t.map(|v| f.mesh.positions[v as usize])).collect()));
        for side in ["l", "r"] {
            let (a, b) = (g[bone(&format!("upperarm_{side}"))].t, g[bone(&format!("lowerarm_{side}"))].t);
            let along = |p: V3| dot(sub(p, a), sub(b, a)) / dot(sub(b, a), sub(b, a));
            // Skin from under the armpit to the elbow with no shirt straight over it: the vest had drawn the sleeve in through the arm, 80 cm2 of it.
            let bare: f32 = f.mesh.tris().zip(own).filter(|(_, m)| !["Linen", "Suede"].contains(&f.mats[**m as usize].as_str())).map(|(t, _)| t.map(|v| f.mesh.positions[v as usize])).filter(|[p, q, r]| {
                let c: V3 = std::array::from_fn(|k| (p[k] + q[k] + r[k]) / 3.);
                let near: V3 = std::array::from_fn(|k| a[k] + (b[k] - a[k]) * along(c));
                (0.32..0.9).contains(&along(c)) && relay_mesh::math::len(sub(c, near)) < 0.09 && { let up = unit(cross(sub(*q, *p), sub(*r, *p))); let at = std::array::from_fn(|k| c[k] + up[k] * 2e-5); shirt.ray(at, up, 0.12).is_none_or(|h| rest.ray(at, up, 0.12).is_some_and(|v| v.t < h.t)) }
            }).map(|[p, q, r]| relay_mesh::math::len(cross(sub(q, p), sub(r, p))) / 2.).sum();
            assert!(bare < 2e-4, "{:.1} cm2 of the upper arm {side} are bare beside a vest", bare * 1e4);
        }
    }
}
