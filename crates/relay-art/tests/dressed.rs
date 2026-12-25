//! What dresses a figure up: hats on its own head, blades and feathers in the round, hung things, a suit of two tones.

use relay_art::engine::Engine;
use relay_art::rig::Figure;
use relay_art::tex::{paint::pixels, Kind};
use relay_mesh::math::{len, sub, V3};
use relay_mesh::Mesh;
use std::sync::Arc;

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

fn head(tall: f64, more: &str) -> String { format!("f = Figure('SK_One')\nf.human(masc=.4, height={tall}, tris=6000)\n{more}\nf.done()") }

/// The points of a material, and what bone holds each most.
fn of(f: &Figure, mat: &str) -> Vec<(V3, String)> {
    let mats = f.mesh.u32s("mat").unwrap();
    let mut v: Vec<u32> = (0..f.mesh.faces()).filter(|t| f.mats[mats[*t] as usize] == mat).flat_map(|t| f.mesh.face_verts(t).to_vec()).collect();
    v.sort_unstable();
    v.dedup();
    v.into_iter().map(|v| { let s = f.skin[v as usize].iter().max_by(|a, b| a.1.total_cmp(&b.1)).unwrap(); (f.mesh.positions[v as usize], f.joints[s.0 as usize].name.clone()) }).collect()
}

fn box_of(p: &[(V3, String)]) -> [V3; 2] { p.iter().fold([[f32::MAX; 3], [f32::MIN; 3]], |b, p| [0, 1].map(|s| std::array::from_fn(|k| if s == 0 { b[0][k].min(p.0[k]) } else { b[1][k].max(p.0[k]) }))) }

#[test]
fn a_hat_sits_on_the_head_it_is_put_on() {
    for (kind, tall) in [("toque", 1.9), ("brimmed", 1.2), ("beanie", 1.7), ("crown", 1.7), ("circlet", 1.6)] {
        let f = made(&head(tall, &format!("f.hat('{kind}', 'Felt', trim='Band')")));
        let hat = of(&f, "Felt");
        assert!(hat.len() > 60 && hat.iter().all(|p| p.1 == "head"), "{kind}: {} points", hat.len());
        let [lo, hi] = box_of(&hat);
        let top = f.mesh.positions.iter().map(|p| p[2]).fold(0f32, f32::max);
        let k = tall as f32 / 1.8;
        // Round the brow, over the eyes, its middle over the head's, as wide as that is or wider.
        assert!(lo[2] > tall as f32 * 0.9 && hi[2] <= top + 1e-4, "{kind}: from {lo:.3?} to {hi:.3?} on {tall} m");
        assert!((lo[0] + hi[0]).abs() < 0.012 * k && hi[0] - lo[0] > 0.12 * k, "{kind}: from {lo:.3?} to {hi:.3?}");
    }
    let said = |more: &str| fault(&head(1.8, more));
    assert!(said("f.hat('toqe', 'Felt')").contains("toque"));
    assert!(said("f.hat('beanie', 'Felt', brim=.1)").contains("beanie"));
    assert!(said("f.hat('toque', 'Felt', swags=900)").contains("24"));
    assert!(said("f.hat('toque')").contains("mat"));
}

#[test]
fn what_is_on_a_hat_goes_with_the_hat() {
    let f = made(&head(1.8, "f.hat('toque', 'Felt', beads='Gold', swags=6, front=forge.ornament('crest', size=.12), sides=forge.tassel(), mats={'Thread': 'Red'})"));
    let ([lo, hi], crest, red) = (box_of(&of(&f, "Felt")), of(&f, "Metal"), of(&f, "Red"));
    // The crest stands before it, a tassel hangs at each side below its edge, the beads go round.
    let [a, b] = box_of(&crest);
    assert!(b[1] < lo[1] + 0.05 && a[1] < lo[1] && (a[0] + b[0]).abs() < 0.01, "{a:?} {b:?} on {lo:?} {hi:?}");
    for s in [-1f32, 1.] {
        let one: Vec<_> = red.iter().filter(|p| p.0[0] * s > 0.).cloned().collect();
        let [a, _] = box_of(&one);
        assert!(one.len() > 40 && a[2] < lo[2] - 0.02 && one.iter().all(|p| p.1 == "head"), "{} points from {:.3} m under {:.3}", one.len(), a[2], lo[2]);
    }
    assert!(!of(&f, "Gold").is_empty());
}

#[test]
fn a_blade_a_cluster_and_a_wing_are_whole_and_the_same_each_time() {
    let one = |call: &str| -> Mesh {
        let e = || Engine::default().build("t.star", &format!("a = Asset('SM_X')\na.add(forge.{call})\na.done(ao=0, collide='none')\n"), &[]).unwrap_or_else(|e| panic!("{call}: {e}")).1;
        let (a, b) = (e(), e());
        assert!(a[0].built.glb == b[0].built.glb, "{call}: the same bytes each time");
        a[0].built.finished.mesh.clone()
    };
    for call in ["blade('horn')", "blade('leaf', turn=40)", "blade('feather', lift=30)", "ornament('crest', gem='round')", "ornament('horns')", "ornament('flames', many=3)", "wing(many=5, rows=2)", "tassel()", "medallion(chains=2)"] {
        let m = one(call);
        assert!(m.faces() > 50 && m.positions.iter().flatten().all(|x| x.is_finite()), "{call}");
        let r = m.report();
        assert_eq!((r.flipped_edges, r.non_manifold_edges), (0, 0), "{call}");
    }
    // A pair is one and its mirror image.
    let m = one("wing(many=4, pair=True)");
    let near = |p: V3| m.positions.iter().map(|q| len(sub(*q, p))).fold(f32::MAX, f32::min);
    assert!(m.positions.iter().step_by(37).all(|p| near([-p[0], p[1], p[2]]) < 1e-4));
    let bad = |call: &str| Engine::default().build("t.star", &format!("a = Asset('SM_X')\na.add(forge.{call})\na.done()\n"), &[]).err().unwrap_or_else(|| panic!("{call} should fail")).to_string();
    assert!(bad("wing(many=4000)").contains("40 feathers"));
    assert!(bad("ornament('crst')").contains("crest"));
    assert!(bad("blade(spine=[(0, 0, 0), (0, 0, .1)], long=.2)").contains("leave one"));
    assert!(bad("medallion(chains=99)").contains("at most 9"));
}

#[test]
fn a_suit_is_light_and_dark_where_it_is_said_and_the_same_on_both_sides() {
    let text = |suit: &str| format!("f = Figure('SK_One')\nf.human(masc=0, height=1.7, tris=6000)\nf.wear('Suit', ['neck_01:.6', 'spine', 'pelvis', 'clavicle', 'upperarm', 'lowerarm', 'thigh', 'calf:.92'], out=.002)\nf.texture({{'Suit': {suit}}}, size=512)\nf.done()");
    let f = made(&text("tex.suit(f, light='#ffffff', dark='#101010', wear=0)"));
    let (wide, png) = pixels(f.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap();
    let uv = f.mesh.v2s("uv").unwrap();
    let k = 1.7 / 1.75;
    // The shade of the picture where one looks at the suit from before or behind.
    let shade = |x: f32, z: f32, back: bool| -> u8 {
        let mid = |t: usize| -> V3 { let v = f.mesh.face_verts(t); std::array::from_fn(|k| (0..3).map(|i| f.mesh.positions[v[i] as usize][k]).sum::<f32>() / 3.) };
        let out = |t: usize| mid(t)[1] * if back { 1. } else { -1. };
        let t = (0..f.mesh.faces()).filter(|t| { let m = mid(*t); (m[0] - x * k).hypot(m[2] - z * k) < 0.02 }).max_by(|a, b| out(*a).total_cmp(&out(*b))).expect("it is there");
        let at: [f32; 2] = std::array::from_fn(|i| (0..3).map(|c| uv[t * 3 + c][i]).sum::<f32>() / 3.);
        let i = (((1. - at[1]) * wide as f32) as usize).min(wide - 1) * wide + ((at[0] * wide as f32) as usize).min(wide - 1);
        png[i][1]
    };
    for (what, x, z, back, light) in [("the breastbone", 0., 1.3, false, true), ("the belly", 0., 1.1, false, true), ("a thigh", 0.1, 0.75, false, false), ("a shin", 0.115, 0.3, false, true), ("behind a thigh", 0.1, 0.72, true, false), ("between the shoulders", 0., 1.36, true, true)] {
        for s in [-1f32, 1.] {
            let got = shade(x * s, z, back);
            assert!(if light { got > 150 } else { got < 90 }, "{what}, side {s}: {got} of 255");
        }
    }
    assert!(fault(&text("tex.suit(f, light_on='chst')")).contains("chest"));
    assert!(fault(&text("tex.suit(f, like='rubbr')")).contains("rubber"));
}

#[test]
fn a_strap_goes_round_what_is_worn_and_with_it() {
    let f = made(&head(1.8, "f.add(cloth.wear('trousers', on=f, plain=True, tris=6000), 'Denim')\nf.strap('thigh:.3', 'Leather', w=.03)\nf.strap('throat', 'Velvet', w=.014, buckle=False, sewn=False)\nf.strap(['clavicle_l:.5@0', 'spine_03@0', 'spine_01@-60'], 'Sash', sewn=False)"));
    let hide = of(&f, "Leather");
    // One on each leg, round it, lying on the cloth.
    let cloth = relay_mesh::bvh::Bvh::new({ let mats = f.mesh.u32s("mat").unwrap(); f.mesh.tris().enumerate().filter(|(t, _)| f.mats[mats[*t] as usize] == "Denim").map(|(_, t)| t.map(|v| f.mesh.positions[v as usize])).collect() });
    for s in [-1f32, 1.] {
        let one: Vec<_> = hide.iter().filter(|p| p.0[0] * s > 0.).cloned().collect();
        let [a, b] = box_of(&one);
        assert!((0.12..0.26).contains(&(b[0] - a[0])) && (0.12..0.29).contains(&(b[1] - a[1])) && b[2] - a[2] < 0.1, "from {a:.3?} to {b:.3?}");
        assert!(one.iter().all(|p| p.1.starts_with("thigh")), "it goes with the leg");
        let off = one.iter().map(|p| cloth.nearest(p.0, 0.2).map_or(0.2, |n| n.0)).sum::<f32>() / one.len() as f32;
        assert!(off < 0.015, "{off} m off the cloth");
    }
    // Buckles before, a little to the outer side; stitches; a choker on the neck and not on the shoulders; ends of a sash riveted.
    let metal = of(&f, "Metal");
    assert!(metal.iter().any(|p| p.0[2] < 0.85 && p.0[1] < -0.04 && p.0[0] > 0.08) && !of(&f, "Thread").is_empty());
    let [a, b] = box_of(&of(&f, "Velvet"));
    assert!(b[0] - a[0] < 0.17 && (a[0] + b[0]).abs() < 0.01, "a choker from {a:.3?} to {b:.3?}");
    assert!(!of(&f, "Sash").is_empty());
    let said = |more: &str| fault(&head(1.8, more));
    assert!(said("f.strap('thigh:.3', 'Leather', w=3)").contains("from 0.006 to 0.12"));
    assert!(said("f.strap('thihg:.3', 'Leather')").contains("thi"));
    assert!(said("f.strap('waist')").contains("mat"));
}

/// A kilt's hem in rags: longer here than there, and higher than one cut straight, but whole and never torn to the waist.
#[test]
fn a_torn_hem_hangs_in_rags() {
    let kilt = |more: &str| {
        let f = made(&head(1.8, &format!("k = cloth.wear('kilt', on=f{more}, step=.02)\nf.add(k, 'Hide')\nf.add(k.belt(), 'Strap')")));
        assert!(!of(&f, "Strap").is_empty(), "it has a belt");
        // The lowest of it, each eighth of the way round.
        let p: Vec<V3> = of(&f, "Hide").into_iter().map(|p| p.0).collect();
        let low: Vec<f32> = (0..24).map(|k| p.iter().filter(|p| ((p[1].atan2(p[0]) / std::f32::consts::TAU + 0.5) * 24.) as usize % 24 == k).map(|p| p[2]).fold(f32::MAX, f32::min)).collect();
        let top = p.iter().map(|p| p[2]).fold(f32::MIN, f32::max);
        (low.iter().copied().fold(f32::MAX, f32::min), low.iter().copied().fold(f32::MIN, f32::max), top)
    };
    let (whole, torn) = (kilt(""), kilt(", torn=.8"));
    assert!(torn.1 - torn.0 > whole.1 - whole.0 + 0.03, "straight {whole:?}, torn {torn:?}");
    assert!(torn.1 < torn.2 - 0.15, "torn to the waist: {torn:?}");
    assert!(fault(&head(1.8, "f.add(cloth.wear('kilt', on=f, torn=3), 'Hide')")).contains("torn"));
}

#[test]
fn a_smiths_leather_from_the_chest_is_tied_on_and_other_words_name_the_same_cut() {
    let worn = |call: &str| of(&made(&head(1.8, &format!("f.add({call}, 'Cloth')"))), "Cloth");
    // Behind the back at the waist there is a band, where a hung piece of linen has nothing.
    let behind = |p: &[(V3, String)]| p.iter().filter(|p| p.0[1] > 0.05 && (0.95..1.2).contains(&p.0[2])).count();
    assert!(behind(&worn("cloth.tabard(1., on=f, top='chest', fabric='leather')")) > 40);
    assert_eq!(behind(&worn("cloth.tabard(1., on=f, top='chest', fabric='linen')")), 0);
    let [a, b] = ["vest", "waistcoat"].map(|k| worn(&format!("cloth.wear('{k}', on=f, fabric='wool')")));
    assert!(!a.is_empty() && a == b);
}
