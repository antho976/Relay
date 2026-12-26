//! Flesh, skin and what grows on them: that fat hangs in real folds and stays whole as it moves.

use relay_art::engine::Engine;
use relay_art::rig::{globals, Figure};
use relay_mesh::math::{len, sub, V3};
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

fn volume(f: &Figure) -> f32 {
    f.mesh.tris().map(|t| { let [a, b, c] = t.map(|v| f.mesh.positions[v as usize]); relay_mesh::math::dot(a, relay_mesh::math::cross(b, c)) / 6. }).sum()
}

/// How far out in front the skin is, on the middle line at a height; -1 between the legs.
fn front(b: &relay_mesh::bvh::Bvh, z: f32) -> f32 {
    b.ray([0.004, -2., z], [0., 1., 0.], 4.).map_or(-1., |h| 2. - h.t)
}

/// How many times longer than at rest the most stretched edges are in a clip's frame, all but one in a thousand.
fn stretch(f: &Figure, clip: usize, at: usize) -> f32 {
    let p: Vec<V3> = f.posed(&f.clips[clip].frames[at], &[]);
    let mut by: Vec<f32> = f.mesh.tris().flat_map(|t| (0..3).map(move |k| (t[k] as usize, t[(k + 1) % 3] as usize))).map(|(a, b)| len(sub(p[a], p[b])) / len(sub(f.mesh.positions[a], f.mesh.positions[b])).max(1e-3)).collect();
    by.sort_by(f32::total_cmp);
    by[by.len() - by.len() / 1000 - 1]
}

// Its face the same on both sides, which one is not by itself.
const FAT: &str = "f = Figure('SK_A')\nf.human(height=1.8, masc=1, tris=14000, face={'uneven': -1})\nf.fat('all', much=1, sag=.6)\nf.done()\nf.clip('Walk').walk(1)\nb = f.clip('Bend', 1)\nb.keys('spine_02', [(0, (0, 0, 0)), (1, (30, 0, 0))])\nb.keys('thigh_l', [(0, (0, 0, 0)), (1, (-60, 0, 0))])\n";

#[test]
fn fat_hangs_in_folds_and_holds_together() {
    let f = made(FAT).remove(0);
    let thin = made("f = Figure('SK_A')\nf.human(height=1.8, masc=1, tris=14000)\n").remove(0);
    let (a, b) = (volume(&thin), volume(&f));
    assert!(b > a * 1.6 && b < a * 4., "{a} {b}");
    // The apron stands well out over what is under it, and there is a chin under the chin.
    let hip = globals(&f.joints, &f.rest())[f.joint("thigh_l").unwrap()].t[2];
    let skin = relay_mesh::bvh::Bvh::of(&f.mesh);
    let out = (0..40).map(|i| front(&skin, hip - 0.34 + 0.01 * i as f32)).collect::<Vec<_>>();
    let step = out.windows(4).map(|w| w[3] - w[0]).fold(0., f32::max);
    assert!(step > 0.08, "no shelf under the belly: {out:?}");
    // Left and right are one another's mirror, and nothing stretches to strings as it walks or bends.
    // Its brows and lashes are strips of hair, which grow as they like.
    let own = f.in_strands();
    let n = own.mesh.positions.iter().filter(|p| p[0] > 1e-4).count();
    assert_eq!(n, own.mesh.positions.iter().filter(|p| p[0] < -1e-4).count());
    for (clip, at, most) in [(0, 8, 2.6), (1, 29, 4.)] {
        let s = stretch(&f, clip, at);
        assert!(s < most, "clip {clip}: {s}");
    }
    // Its arms hang clear of it.
    let m = relay_art::rig::motion::measure(&f, &f.clips[0]);
    assert!(m.findings.iter().all(|x| x.check != "clip"), "{:?}", m.findings.iter().map(|x| &x.message).collect::<Vec<_>>());
}

#[test]
fn weight_goes_on_past_one_and_places_are_told() {
    let v: Vec<f32> = made("a = Figure('SK_A')\na.human(tris=8000, weight=1)\nb = Figure('SK_B')\nb.human(tris=8000, weight=1.5)\nc = Figure('SK_C')\nc.human(tris=8000)\nc.fat(['belly', 'chins'], much=.6, folds=3)\nc.fat('spine_04:.5@150', wide=.12)\nc.fat('hump', much=1)\n").iter().map(|f| volume(f)).collect();
    assert!(v[1] > v[0] * 1.15, "{v:?}");
    let e = |t: &str| fault(&format!("f = Figure('SK_A')\n{t}"));
    assert!(e("f.human()\nf.fat('bely')").contains("did you mean \"belly\""));
    assert!(e("f.human()\nf.fat(much=5)").contains("from 0 to 2"));
    assert!(e("f.human()\nf.fat('belly', folds=90)").contains("1 to 5"));
    assert!(e("f.human()\nf.fat('spine_03:.5@90', wide=4)").contains("in metres"));
    assert!(e("f.human()\nf.fat('spine_03:.5@90', both=False)").contains("mirror"));
    assert!(e("f.skeleton('biped')\nf.fat()").contains("human()"));
    assert!(e("f.human(weight=3)").contains("from 0 to 2"));
}

#[test]
fn the_same_fat_is_the_same_bytes() {
    let [a, b] = [0, 1].map(|_| made(FAT).remove(0));
    assert!(a.mesh.positions == b.mesh.positions && a.skin == b.skin);
}

/// The colour and the normal picture of a figure's first material.
fn pictures(f: &Figure) -> [Vec<[u8; 3]>; 2] {
    let m = f.maps.as_ref().expect("painted");
    [relay_art::tex::Kind::Color, relay_art::tex::Kind::Normal].map(|k| relay_art::tex::paint::pixels(m.get(k).expect("a picture")).unwrap().1)
}

fn apart(a: &[[u8; 3]], b: &[[u8; 3]]) -> f64 {
    a.iter().zip(b).filter(|(a, b)| (0..3).any(|k| a[k].abs_diff(b[k]) > 6)).count() as f64 / a.len() as f64
}

#[test]
fn skin_has_lines_by_age_and_what_a_call_puts_on_it() {
    let of = |more: &str| pictures(&made(&format!("f = Figure('SK_A')\nf.human(tris=9000)\n{more}f.texture(tex.body(f, top=False), size=1024)\n"))[0]);
    let none = of("f.skin(pores=0, wrinkles=0, veins=0)\n");
    let (young, old) = (of(""), of("f.skin(age=80)\n"));
    assert_eq!(young, of(""), "the same recipe, the same bytes");
    let lined = [&young, &old].map(|p| apart(&p[1], &none[1]));
    // Of the whole picture, ground between its pieces too: how closely those lie is a share of this.
    assert!(lined[0] > 0.008 && lined[1] > lined[0] * 1.6, "{lined:?}");
    // One scar is a small share of the picture and nothing else moves.
    let scar = apart(&of("f.skin('scar', at='spine_04:.5@0', long=.12, size=.008)\n")[0], &young[0]);
    assert!(scar > 1e-4 && scar < 0.01, "{scar}");
    let warts = apart(&of("f.skin('warts', at='back', much=1)\n")[1], &young[1]);
    // The head is laid out finer and has the most of the picture: the back is a small part of it.
    assert!(warts > 0.0006, "{warts}");
}

#[test]
fn skin_goes_on_a_grown_body_too_and_says_what_is_wrong() {
    let grown = "f = Figure('SK_B')\nf.skeleton('biped', height=1.5)\nf.cap('spine_01', 'spine_05', .14, .16)\nf.cap('spine_05', 'head', .07, .06)\nf.egg('head+0,0,.1', (.09, .1, .12))\nfor s in ['l', 'r']:\n    f.cap('thigh_' + s, 'calf_' + s, .08, .06)\n    f.cap('calf_' + s, 'foot_' + s, .055, .04)\n    f.cap('upperarm_' + s, 'lowerarm_' + s, .05, .04)\nf.grow(tris=5000)\n";
    let of = |more: &str| pictures(&made(&format!("{grown}{more}f.texture({{'Skin': tex.like('skin')}}, size=512)\n"))[0]);
    let (bare, worn) = (of(""), of("f.skin('wrinkles', at=['knees', 'neck'], much=1)\nf.skin('sores', at='spine_03:.5@10', reach=.1, much=1)\n"));
    assert!(apart(&bare[1], &worn[1]) > 0.0008 && apart(&bare[0], &worn[0]) > 0.0006, "{} {}", apart(&bare[1], &worn[1]), apart(&bare[0], &worn[0]));
    let e = |t: &str| fault(&format!("f = Figure('SK_A')\nf.human(tris=6000)\n{t}\nf.texture(tex.body(f), size=256)"));
    assert!(e("f.skin('wart')").contains("did you mean \"warts\""));
    assert!(e("f.skin('warts', at='hand')").contains("did you mean \"hands\""));
    assert!(e("f.skin('scar')").contains("at one place"));
    assert!(e("f.skin(much=1)").contains("needs a kind"));
    assert!(e("f.skin('warts', size=30)").contains("in metres"));
    let far = e("f.skin('scar', at='spine_9:.5@0')");
    assert!(far.contains("t.star:3") && far.contains("no bone named"), "{far}");
}

/// Edges with a face on one side alone, by their points' places.
fn open_edges(f: &Figure, is: &dyn Fn(usize) -> bool) -> usize {
    let at = |v: u32| f.mesh.positions[v as usize].map(f32::to_bits);
    let mut n: std::collections::HashMap<_, i32> = std::collections::HashMap::new();
    for (_, t) in f.mesh.tris().enumerate().filter(|(i, _)| is(*i)) {
        for k in 0..3 { let (a, b) = (at(t[k]), at(t[(k + 1) % 3])); if a != b { *n.entry((a.min(b), a.max(b))).or_default() += if a < b { 1 } else { -1 } } }
    }
    n.values().filter(|x| **x != 0).count()
}

const MAW: &str = "f = Figure('SK_M')\nf.human(height=1.9, muscle=.6, weight=.35, age=70, tris=9000, without='trunk')\nf.egg('pelvis+0,-.02,.36', (.31, .26, .40), bone='spine_02', melt=.12)\n";

#[test]
fn a_mouth_on_legs_is_whole_and_walks() {
    let f = made(&format!("{MAW}f.maw('spine_03:.35@0', teeth=30)\nf.eye('spine_03:.9@70', size=.05)\nf.horn('spine_02:.5@180', 'spike', to='spine_03:2@180', many=4)\nf.done()\nf.clip('Walk').walk(1)")).remove(0);
    assert!(f.joint("head").is_none() && f.joint("clavicle_l").is_none() && f.joint("calf_r").is_some(), "{:?}", f.joints.iter().map(|j| &j.name).collect::<Vec<_>>());
    let (mat, part) = (f.mesh.u32s("mat").unwrap(), f.mesh.u32s("part").unwrap());
    let of = |n: &str| f.mats.iter().position(|m| m == n).unwrap_or_else(|| panic!("no {n} in {:?}", f.mats)) as u32;
    // The skin, its lip, its gums and its throat are one closed thing: an edge is open nowhere but at the eye's lids and teeth's collars, which lie in or on others.
    let maw = part[mat.iter().position(|m| *m == of("Flesh")).unwrap()];
    assert!(open_edges(&f, &|i| part[i] == 0 || part[i] == maw) < 1400);
    let count = |n: &str| mat.iter().filter(|m| **m == of(n)).count();
    assert!(count("Fang") > 1500 && count("Flesh") > 1500 && count("Eyeball") > 100 && count("Horn") > 200);
    // As wide as it is, and a throat that comes out nowhere.
    let skin = relay_mesh::bvh::Bvh::new(f.mesh.tris().enumerate().filter(|(i, _)| part[*i] == 0).map(|(_, t)| t.map(|v| f.mesh.positions[v as usize])).collect());
    let gum: Vec<V3> = f.mesh.tris().enumerate().filter(|(i, _)| mat[*i] == of("Flesh") && part[*i] == maw).map(|(_, t)| f.mesh.positions[t[0] as usize]).collect();
    let wide = gum.iter().fold([0f32; 2], |b, p| [b[0].min(p[0]), b[1].max(p[0])]);
    assert!(wide[1] - wide[0] > 0.42, "{wide:?}");
    assert!(gum.iter().filter(|p| p[1] > 0.).all(|p| skin.ray(*p, [0., 1., 0.], 1.).is_some()));
    // No tooth leaves its gum: each goes with one place of the skin.
    let m = relay_art::rig::motion::measure(&f, &f.clips[0]);
    assert!(m.findings.is_empty(), "{:?}", m.findings.iter().map(|x| &x.message).collect::<Vec<_>>());
    let s = stretch(&f, 0, 8);
    assert!(s < 2.5, "{s}");
}

#[test]
fn grafts_say_what_does_not_fit() {
    let e = |t: &str| fault(&format!("{MAW}{t}"));
    let much = e("f.maw('spine_03:.35@0', wide=1.4)");
    assert!(much.contains("t.star:4") && much.contains("does not fit"), "{much}");
    assert!(e("f.maw('spine_03')").contains("is a place on the skin"));
    assert!(e("f.maw('spine_03:.35@0', wide=.3, high=.3, deep=2)").contains("come out at the back"));
    assert!(e("f.maw('spine_03:.35@0', teeth=4000)").contains("up to 120"));
    assert!(e("f.horn('spine_03:.35@0', 'hron')").contains("did you mean \"horn\""));
    assert!(e("f.horn('spine_03:.35@0', many=3)").contains("to="));
    assert!(e("f.horn('spine_03:.35@0', long=.02, thick=.2)").contains("warts"));
    assert!(e("f.eye('neck_01:.35@0')").contains("neck_01"));
    assert!(fault("f = Figure('SK_M')\nf.maw('spine_03:.35@0')").contains("needs a body"));
    assert!(fault("f = Figure('SK_M')\nf.human(without=['hed'])").contains("without head, arms, trunk"));
}

#[test]
fn a_man_can_have_claws_horns_and_no_head() {
    let f = made("f = Figure('SK_M')\nf.human(tris=9000, without=['head'])\nf.horn('hands', 'claw')\nf.horn('feet', 'claw')\nf.horn('spine_05:.2@0', long=.2, bend=300, both=False)\nf.done()").remove(0);
    let (mat, part) = (f.mesh.u32s("mat").unwrap(), f.mesh.u32s("part").unwrap());
    let horn = f.mats.iter().position(|m| m == "Horn").unwrap() as u32;
    let mut parts: Vec<u32> = (0..mat.len()).filter(|i| mat[*i] == horn).map(|i| part[i]).collect();
    parts.sort();
    parts.dedup();
    assert_eq!(parts.len(), 21);
    assert!(f.joint("hand_l").is_some() && f.joint("neck_01").is_none());
}

#[test]
fn horns_stand_on_a_head_of_any_size_by_a_word() {
    for tall in [1.1, 2.4] {
        let with = |more: &str| made(&format!("f = Figure('SK_M')\nf.human(height={tall}, tris=9000)\n{more}f.done()")).remove(0);
        let (f, bare) = (with("f.horn('temples', long=.1)\n"), with(""));
        let horn = f.mats.iter().position(|m| m == "Horn").unwrap() as u32;
        let own: Vec<usize> = f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|x| *x.1 == horn).flat_map(|x| x.0).map(|v| v as usize).collect();
        assert!(own.iter().any(|v| f.mesh.positions[*v][0] > 0.) && own.iter().any(|v| f.mesh.positions[*v][0] < 0.), "a pair, not asked for");
        // Over the eyes, on the skull, and the face is as it was.
        let eye = bare.mats.iter().position(|m| m == "Eye").unwrap() as u32;
        let eyes: Vec<f32> = bare.mesh.tris().zip(bare.mesh.u32s("mat").unwrap()).filter(|x| *x.1 == eye).flat_map(|x| x.0).map(|v| bare.mesh.positions[v as usize][2]).collect();
        let (mid, low) = (eyes.iter().sum::<f32>() / eyes.len() as f32, own.iter().map(|v| f.mesh.positions[*v][2]).fold(f32::MAX, f32::min));
        assert!(low > mid, "{tall}: from {low}, the eyes at {mid}");
    }
    assert!(fault("f = Figure('SK_M')\nf.human(tris=6000)\nf.horn('ears')\nf.done()").contains("\"temples\""));
}

#[test]
fn blood_and_dirt_lie_where_they_are_put() {
    let body = "f = Figure('SK_A')\nf.human(tris=6000)\n";
    let of = |more: &str| pictures(&made(&format!("{body}{more}f.texture(tex.body(f), size=512)\n"))[0]);
    let bare = of("");
    let spatter = "f.stain('blood', at='chest', much=1)\n";
    let blood = of(spatter);
    assert_eq!(blood, of(spatter), "the same recipe, the same bytes");
    let red = |p: &[[u8; 3]]| p.iter().filter(|c| c[0] > 60 && c[1] < c[0] / 4 && c[2] < c[0] / 4).count();
    // A drop is a pixel or two wide in a picture this small, and how many there are goes by how the skin is laid out.
    assert!(red(&bare[0]) == 0 && red(&blood[0]) > 5, "{} {}", red(&blood[0]), red(&bare[0]));
    let share = apart(&blood[0], &bare[0]);
    assert!(share < 0.06, "it stays on the chest: {share}");
    // More is more, and any colour goes.
    assert!(apart(&of("f.stain('soaked', at='chest', much=.9)\n")[0], &bare[0]) > share);
    assert!(red(&of("f.stain('blood', at='chest', much=1, color='#3a7a22')\n")[0]) < red(&bare[0]) + 40);
    // The dead are grey all over, and mud lies on the feet alone, which have twice the pixels a metre of the rest.
    assert!(apart(&of("f.stain('dead', much=1)\n")[0], &bare[0]) > 0.2);
    let mud = apart(&of("f.stain('mud')\n")[0], &bare[0]);
    assert!(mud > 0.05 && mud < 0.33, "{mud}");
    let e = |t: &str| fault(&format!("{body}{t}\nf.texture(tex.body(f), size=256)"));
    assert!(e("f.stain('blod', at='chest')").contains("did you mean \"blood\""));
    assert!(e("f.stain('blood')").contains("needs a place"));
    assert!(e("f.stain('blood', at='chset')").contains("did you mean \"chest\""));
    assert!(e("f.stain('blood', at='chest', size=900)").contains("0.2 to 8"));
    assert!(e("f.stain('wet', color='#aa0000')").contains("no color of its own"));
}

/// How far each point of a figure stands from another's skin.
fn off(a: &Figure, b: &Figure) -> Vec<f32> {
    let t = relay_mesh::bvh::Bvh::of(&b.mesh);
    a.mesh.positions.iter().map(|p| t.nearest(*p, 1.).map_or(1., |h| h.0)).collect()
}

#[test]
fn bone_grows_out_of_skin_in_stiff_plates() {
    let body = "f = Figure('SK_A')\nf.human(height=2.2, tris=9000, without=['head'])\n";
    let pose = "f.done()\nb = f.clip('Bend', 1)\nb.keys('lowerarm_l', [(0, (0, 0, 0)), (1, (-100, 0, 0))])\n";
    let bare = made(&format!("{body}f.done()\n")).remove(0);
    let text = format!("{body}f.crust(['forearms', 'spine_05:.4@180'], much=.8, spikes=.4)\n{pose}");
    let f = made(&text).remove(0);
    assert_eq!(f.mesh.positions, made(&text)[0].mesh.positions, "the same recipe, the same bytes");
    // It stands out where it was put and there only, and is marked for its paint.
    let (out, mark) = (off(&f, &bare), f.mesh.f32s("mark:crust").unwrap().to_vec());
    let plate = f.mesh.f32s("mark:plate").unwrap();
    let (thick, skin) = (0.011 * 2.2 / 1.8, |v: usize| f.mesh.positions[v][2] < 1.0);
    assert!(out.iter().any(|x| *x > 0.5 * thick));
    assert!((0..out.len()).filter(|v| skin(*v) && f.mesh.positions[*v][0].abs() < 0.3).all(|v| out[v] < 0.004 && mark[v] == 0.), "the legs are as they were");
    assert!(f.mats.iter().any(|m| m == "Bone"), "it has spikes: {:?}", f.mats);
    assert!(!made(&format!("{body}f.crust('forearms', spikes=0)\nf.done()\n"))[0].mats.iter().any(|m| m == "Bone"));
    // A plate stays as it is as the elbow bends, which skin there does not. The ring at a spike's end is of edges under a millimetre: those as if of one.
    let p = f.posed(f.clips[0].frames.last().unwrap(), &[]);
    let worst = f.mesh.tris().flat_map(|t| (0..3).map(move |k| (t[k] as usize, t[(k + 1) % 3] as usize)))
        .filter(|(a, b)| mark[*a] > 0.97 && mark[*b] > 0.97 && plate[*a] == plate[*b]).map(|(a, b)| { let (now, was) = (len(sub(p[a], p[b])), len(sub(f.mesh.positions[a], f.mesh.positions[b]))); (now - was).abs() / was.max(1e-3) }).fold(0f32, f32::max);
    assert!(worst < 0.25, "a plate is stretched by {worst}");
    // Its paint is there with no word said of it.
    let pale = |more: &str| pictures(&made(&format!("{body}{more}f.texture(tex.body(f), size=512)\n"))[0])[0].iter().filter(|c| c[0] > 110 && c[0].abs_diff(c[1]) < 26 && c[2] < c[1]).count();
    let (with, without) = (pale("f.crust('forearms', much=.8)\n"), pale(""));
    assert!(with > without + 1500, "{with} {without}");
}

#[test]
fn a_crust_says_what_does_not_fit() {
    let of = |x: &str| fault(&format!("f = Figure('SK_A')\nf.human(tris=6000)\nf.crust({x})\nf.done()\n"));
    assert!(of("'sholders'").contains("did you mean \"shoulders\""));
    assert!(of("'shoulders', 'plate'").contains("did you mean \"plates\""));
    assert!(of("'shoulders', size=.001").contains("as fine as sand"));
    assert!(of("'shoulders', size=.03, thick=.1").contains("spikes="));
    assert!(of("").contains("`at`"), "{}", of(""));
}

/// A shape is in the skin however small it is beside the rest; one too thin for the grid is named, with the bone it is on.
#[test]
fn no_grown_shape_is_lost_in_silence() {
    let body = |more: &str, cell: f32| format!("f = Figure('SK_A')\nf.bone('root')\nf.bone('arm', 'root', at=(1, 0, .3))\nf.egg((0, 0, .3), .3, bone='root')\n{more}\nf.grow({cell})\nf.done()\n");
    let f = made(&body("f.egg((1.2, 0, .3), .03, bone='arm')", 0.02)).remove(0);
    assert!(f.mesh.positions.iter().any(|p| p[0] > 1.2), "the small one is there");
    assert!(f.notes.is_empty(), "{:?}", f.notes);
    let e = fault(&body("f.cap((.6, 0, .3), (1.2, 0, .3), .003, bone='arm')", 0.02));
    assert!(e.contains("arm") && e.contains("6.0 mm") && e.contains("grow(0.0039)"), "{e}");
    // What lies within another shape is not missed.
    made(&body("f.cap((-.1, 0, .3), (.1, 0, .3), .003, bone='arm')", 0.02));
}

/// The line between two stuffs is as round as the shapes that make it, not steps of the grid.
#[test]
fn two_stuffs_meet_in_a_smooth_line() {
    let f = made("f = Figure('SK_A')\nf.bone('root')\nf.egg((0, 0, .3), .3, bone='root', mat='Skin')\nf.egg((0, -.27, .3), .1, bone='root', mat='Eye', melt=.002)\nf.grow(.03, tris=0)\nf.done()\n").remove(0);
    let eye = f.mats.iter().position(|m| m == "Eye").unwrap() as u32;
    let mat = f.mesh.u32s("mat").unwrap();
    let mut of: std::collections::BTreeMap<u32, [bool; 2]> = Default::default();
    for (t, m) in f.mesh.tris().zip(mat) { for v in t { of.entry(v).or_default()[usize::from(*m == eye)] = true } }
    let far: Vec<f32> = of.iter().filter(|x| *x.1 == [true; 2]).map(|(v, _)| { let p = f.mesh.positions[*v as usize]; p[0].hypot(p[2] - 0.3) }).collect();
    let (lo, hi) = far.iter().fold((f32::MAX, 0f32), |a, x| (a.0.min(*x), a.1.max(*x)));
    assert!(far.len() > 12 && hi - lo < 0.006, "{} places from {lo} to {hi} m from its middle", far.len());
}

/// A horn, a maw or an eye on a person leaves their face where it was: its paint goes by that.
#[test]
fn a_horn_leaves_the_face_its_paint() {
    use relay_art::tex::visage::LAYERS;
    let of = |more: &str| made(&format!("f = Figure('SK_A')\nf.human(tris=14000)\n{more}\nf.done()\n")).remove(0);
    let (plain, horned) = (of(""), of("f.horn('temples', 'horn')"));
    let on = |f: &Figure| f.mesh.f32s(LAYERS[2]).map_or(0, |z| z.iter().filter(|z| **z > -19.).count());
    assert!(on(&plain) > 1000 && on(&horned) > on(&plain) * 9 / 10, "{} of {}", on(&horned), on(&plain));
}

/// The two nets of a head and its body lie on each other all round, with no flap drawn in to where they meet, whatever hangs there.
#[test]
fn a_head_and_its_body_meet_whatever_hangs_there() {
    use relay_art::rig::neck::{seam, wrong};
    let all = [("'ogre', height=2.6, weight=.75, muscle=.8, tris=60000", "['belly', 'chest'], much=.6, sag=.5"), ("'ogre'", "['chins', 'jowls', 'neck']"), ("'ogre', masc=0", "'chins', much=.4"), ("'troll'", "'jowls'"), ("'orc', weight=1.5", "['shoulders', 'neck']"),
        ("masc=1", "['chins', 'jowls', 'neck'], much=1.8, sag=1"), ("masc=0, weight=1.4", "'chins'"), ("age=8, height=1.3", "['jowls', 'neck']"), ("'goblin'", "'chins'"), ("'dwarf', weight=1.7", "'neck'")];
    for (who, fat) in all {
        let tris = if who.contains("tris") { "" } else { ", tris=20000" };
        let f = made(&format!("f = Figure('SK_A')\nf.human({who}{tris})\nf.fat({fat})\nf.done()\n")).remove(0);
        let s = seam(&f, "Head", "Skin").unwrap();
        assert!(s.long > 0.2 && s.apart.0 == 0., "{who} {fat}: {s:?}");
        assert!(wrong(&f).is_none(), "{who} {fat}: {:?}", wrong(&f));
    }
}

/// The two creatures a few lines make, as `recipes/flesh.star` has them: they stand and walk, and nothing is found wrong with them.
#[test]
fn a_drowned_glutton_and_a_mouth_on_legs_walk_and_pass_the_checks() {
    use relay_art::rig::{check::check, motion::measure};
    // As they are but for their pictures, which take a minute.
    let text: String = include_str!("../recipes/flesh.star").lines().filter(|l| !l.contains(".texture(")).map(|l| format!("{l}\n")).collect();
    let all = made(&text);
    assert_eq!(all.iter().map(|f| f.name.as_str()).collect::<Vec<_>>(), ["SK_Glutton", "SK_Gnash"]);
    for f in &all {
        // How they look, too: no roll at a nape turns its back. That they have no paint here is known.
        let bad: Vec<String> = check(f).into_iter().chain(f.clips.iter().flat_map(|c| measure(f, c).findings)).chain(relay_art::rig::broken::all(f).0).filter(|x| x.check != "skin").map(|x| format!("{}: {}", x.check, x.message)).collect();
        assert!(bad.is_empty() && f.clips.len() == 2, "{}: {bad:?}", f.name);
    }
    // No head, no arms, and thirty teeth round one mouth.
    assert!(all[1].joint("head").is_none() && all[1].joint("hand_l").is_none() && all[1].joint("ball_l").is_some());
}

#[test]
fn a_named_place_gets_its_mark_and_kinds_may_be_a_list() {
    let of = |x: &str| pictures(&made(&format!("f = Figure('SK_A')\nf.human(tris=6000)\n{x}f.done()\nf.texture(tex.body(f), size=512)\n"))[0]);
    let bare = of("");
    // So few to a square metre that a place as small as a palm would mostly have none.
    let bruise = apart(&of("f.skin('bruises', at='thigh_l:.5@0', reach=.05)\n")[0], &bare[0]);
    assert!(bruise > 0.0002, "{bruise}");
    let (list, each) = (of("f.skin(['warts', 'moles'], at='back', much=1)\n"), of("f.skin('warts', at='back', much=1)\nf.skin('moles', at='back', much=1)\n"));
    assert!(list == each, "a list is so many calls");
    let there = apart(&list[1], &bare[1]);
    assert!(there > 0.0001, "{there}");
    // With no paint nothing of it is there, which is said.
    let said = |x: &str| relay_art::rig::check::check(&made(&format!("f = Figure('SK_A')\nf.human(tris=6000)\n{x}f.done()\n"))[0]).iter().filter(|f| f.check == "skin").count();
    assert_eq!([said(""), said("f.stain('mud', at='feet')\n")], [0, 1]);
}
