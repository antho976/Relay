//! Clothes as they are cut and worn over each other: how they fit, what a camera sees of what is under them, and what comes apart.

use relay_art::cloth::{fallen, fall_of};
use relay_art::engine::Engine;
use relay_art::rig::look::{sides, Worn};
use relay_art::rig::{hide, tear, Figure};
use std::sync::Arc;

const BODY: &str = "f = Figure('SK_One')\nf.human(masc=.3, height=1.75, tris=8000)\n";

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

/// How a garment fell, by itself.
fn fell(wear: &str) -> relay_art::cloth::pattern::Pattern {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{BODY}f.add({wear}, 'Cotton')\nf.done()")).unwrap_or_else(|e| panic!("{wear}: {e}"));
    fallen(fall_of(&r.figures[0].parts[0].part.shape).expect("cloth"), &Default::default()).unwrap_or_else(|e| panic!("{wear}: {e}")).pattern.clone()
}

/// How wide a cuff is, and how far out its middle.
fn cuff(p: &relay_art::cloth::pattern::Pattern) -> (f64, f64) {
    let l: Vec<[f64; 3]> = p.lines.iter().filter(|l| l.0 == "cuff").flat_map(|l| &l.1).map(|v| p.at[*v as usize]).filter(|p| p[0] > 0.).collect();
    let m: [f64; 3] = std::array::from_fn(|k| l.iter().map(|p| p[k]).sum::<f64>() / l.len() as f64);
    (l.iter().map(|p| (0..3).map(|k| (p[k] - m[k]).powi(2)).sum::<f64>().sqrt()).sum::<f64>() / l.len() as f64, m[0])
}

#[test]
fn a_word_says_how_it_is_cut_and_its_cuffs_stay_at_the_wrist() {
    let (tight, baggy) = (fell("cloth.wear('shirt', on=f, step=.014, fit='tight')"), fell("cloth.wear('shirt', on=f, step=.014, fit='baggy')"));
    let ((a, x), (b, y)) = (cuff(&tight), cuff(&baggy));
    assert!(b > a + 0.015, "a baggy cuff is wider: {a:.3} and {b:.3} m");
    // The cloth it has to spare lies in folds up the arm and not over the hand: the wrist is .55 out.
    assert!((0.5..0.56).contains(&x) && (0.5..0.56).contains(&y), "{x:.3} {y:.3}");
    assert!(fault(&format!("{BODY}f.add(cloth.wear('shirt', on=f, fit='lose'), 'Cotton')\nf.done()")).contains("loose"));
    assert!(fault(&format!("{BODY}f.add(cloth.wear('skirt', on=f, fit='loose'), 'Cotton')\nf.done()")).contains("hangs by its own"));
    assert!(fault(&format!("{BODY}f.add(cloth.wear('skirt', on=f, folds=2), 'Cotton')\nf.done()")).contains("hangs by its own"));
}

#[test]
fn a_garment_lies_within_the_one_over_it() {
    let f = made(&format!("{BODY}f.add(cloth.wear('shirt', on=f, step=.014, tris=9000), 'Linen')\nf.add(cloth.wear('trousers', on=f, step=.014, tris=9000), 'Denim')\nf.add(cloth.wear('coat', on=f, step=.016, tris=9000), 'Coat')\nf.done()"));
    let w = Worn::new(&f).expect("it wears something");
    let mats = f.mesh.u32s("mat").unwrap();
    let seen: Vec<(f32, &str, [f32; 3])> = sides().iter().flat_map(|s| w.from(&f.mesh.positions, s).through).map(|p| (p.area * 1e4, f.mats[mats[p.worst as usize] as usize].as_str(), f.mesh.positions[f.mesh.face_verts(p.worst as usize)[0] as usize])).collect();
    assert!(seen.iter().all(|a| a.0 < 1.), "nothing shows through what is over it as it is made: {seen:.2?} cm2");
}

#[test]
fn what_comes_through_and_what_comes_apart_is_found_and_a_walk_does_neither() {
    let f = made(&format!("{BODY}f.add(cloth.wear('shirt', on=f, step=.014, tris=9000), 'Cotton')\nf.done()\nf.clip('Walk', loop=True).walk(1.4)"));
    let c = &f.clips[0];
    let bad = |f: &Figure| (relay_art::rig::poke::pokes(f, c).iter().map(|p| p.cm2).fold(0., f32::max), tear::tears(f, c).iter().map(|t| t.cm2).fold(0., f32::max));
    let (poke, torn) = bad(&f);
    assert!(poke < 3. && torn < 6., "as it is worn: {poke} cm2 through, {torn} cm2 torn: {:?}", tear::tears(&f, c));
    // A sleeve that lets go of its arm parts from what it is sewn to.
    let mut g = (*f).clone();
    let (worn, spine) = (f.mesh.u32s("worn").unwrap().to_vec(), f.joint("pelvis").unwrap() as u16);
    let far: Vec<u32> = f.mesh.tris().zip(&worn).filter(|(_, w)| **w > 0).flat_map(|(t, _)| t).filter(|v| f.mesh.positions[*v as usize][0] > 0.3).collect();
    far.iter().for_each(|v| { let mut h = [(0, 0.); 8]; h[0] = (spine, 1.); g.skin[*v as usize] = h });
    let (_, torn) = bad(&g);
    assert!(torn > 6., "a sleeve that stays behind: {torn} cm2 torn");
}

#[test]
fn what_only_ever_comes_through_is_cut_away_and_what_shows_stays() {
    let f = made(&format!("{BODY}f.add(cloth.wear('tshirt', on=f, step=.014, tris=9000), 'Cotton')\nf.done()\nf.clip('Walk', loop=True).walk(1.4)"));
    // It has gone already.
    assert!(hide::never(&f, &f.clips).len() < 40);
    let (worn, tris): (Vec<u32>, Vec<[u32; 3]>) = (f.mesh.u32s("worn").unwrap().to_vec(), f.mesh.tris().collect());
    // The bare arm under the sleeve and the neck over the collar are there.
    let skin = |lo: [f32; 2], hi: [f32; 2]| tris.iter().zip(&worn).filter(|(t, w)| **w == 0 && { let p = f.mesh.positions[t[0] as usize]; p[0] > lo[0] && p[0] < hi[0] && p[2] > lo[1] && p[2] < hi[1] }).count();
    assert!(skin([0.33, 0.9], [0.6, 1.3]) > 150 && skin([-0.1, 1.5], [0.1, 1.6]) > 40);
}

#[test]
fn trousers_and_shorts_hold_together_at_the_fork_in_a_kneel() {
    for wear in ["'trousers', on=f, wide=.92", "'shorts', on=f"] {
        let f = made(&format!("f = Figure('SK_One')\nf.human(masc=.7, height=1.78, tris=8000)\nf.add(cloth.wear({wear}), 'Denim')\nf.done()\nf.clip('Kneel').go('kneel')"));
        let torn: f32 = tear::tears(&f, &f.clips[0]).iter().map(|t| t.cm2).sum();
        // It was 35 cm2 of the trousers and 42 of the shorts, when each thread at the fork went by the leg it was nearer to.
        assert!(torn < 6., "{wear}: one sees {torn} cm2 of cloth drawn out to three times its length");
    }
}

#[test]
fn a_long_sleeve_is_long_whatever_the_garment_has_of_itself() {
    let far = |more: &str| fell(&format!("cloth.wear('dress', on=f, step=.016{more})")).at.iter().map(|p| p[0]).fold(0., f64::max);
    let (own, long, most) = (far(""), far(", sleeve='long'"), far(", sleeve=.95"));
    assert!(long > own + 0.1 && (long - most).abs() < 0.02, "its own {own:.2}, long {long:.2}, .95 {most:.2} m out");
}

#[test]
fn trousers_over_mail_on_the_hips_reach_the_boots_and_each_leg_keeps_its_own_bones() {
    let f = made("f = Figure('SK_One')\nf.human(masc=1, height=1.84, tris=8000)\nf.wear('Mail', ['pelvis', 'spine'], out=.006)\nf.add(cloth.wear('trousers', on=f, fabric='canvas', step=.016), 'Canvas')\nf.armor(['poleyn_r'], 'Plate')\nf.done()");
    let k = f.mats.iter().position(|m| m == "Canvas").expect("trousers") as u32;
    let mat = f.mesh.u32s("mat").expect("mat");
    let own: Vec<usize> = (0..mat.len()).filter(|t| mat[*t] == k).flat_map(|t| [0, 1, 2].map(|c| f.mesh.corner_verts[t * 3 + c] as usize)).collect();
    let low = own.iter().map(|v| f.mesh.positions[*v][2]).fold(f32::MAX, f32::min);
    assert!(low < 0.35, "shorts: they end {low:.2} m up");
    let wrong = own.iter().filter(|v| f.mesh.positions[**v][2] < 0.6 && f.skin[**v].iter().any(|(j, w)| { let n = &f.joints[*j as usize].name; *w > 0.25 && (n.starts_with("calf") || n.starts_with("thigh")) && n.ends_with("_l") != (f.mesh.positions[**v][0] > 0.) && f.mesh.positions[**v][0].abs() > 0.05 })).count();
    assert!(wrong == 0, "{wrong} corners hang on the other leg");
}

#[test]
fn a_neckcloth_goes_on_over_a_shirt() {
    let f = made(&format!("{BODY}f.add(cloth.wear('shirt', on=f, fabric='linen'), 'Linen')\nf.add(cloth.wear('neckcloth', on=f, fabric='linen'), 'Cravat')\nf.done()"));
    assert!(f.mats.iter().any(|m| m == "Cravat"));
}
