//! Hair as strands: that it grows where it should, keeps out of what is under it, is cut where it is said, is the
//! same each time, and goes with its head.

use relay_art::engine::Engine;
use relay_art::groom::{Groom, Strands};
use relay_art::rig::Figure;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{dot, len, sub, V3};
use std::sync::Arc;

fn figures(text: &str) -> Vec<Arc<Figure>> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().map(|m| m.figure).collect()
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

/// A person with some of the hair a head has, enough to see how it lies.
fn head(what: &str) -> Arc<Figure> {
    figures(&format!("f = Figure(\"H\")\nf.human(tris=9000)\n{what}\nf.done()\n")).remove(0)
}

fn all(g: &Groom, of: usize) -> Strands { g.strands(&g.posed(None, &[], g.points()), of) }

/// The share of points of its strands, past their roots, that are deeper than a millimetre in the body.
fn within(f: &Figure, g: &Groom) -> f32 {
    let skin = Bvh::of(&f.bare.as_ref().unwrap().mesh);
    let s = all(g, 40);
    let (mut bad, mut n) = (0, 0);
    for p in s.at.chunks_exact(s.n).flat_map(|s| &s[3..]) {
        n += 1;
        if let Some((d, q, t)) = skin.nearest(*p, 0.02) {
            let [a, b, c] = skin.triangles()[t as usize];
            let up = relay_mesh::math::cross(sub(b, a), sub(c, a));
            if d > 0.001 && dot(sub(*p, q), up) < 0. { bad += 1 }
        }
    }
    bad as f32 / n.max(1) as f32
}

#[test]
fn each_kind_grows_on_a_head_and_not_through_it() {
    for kind in ["buzz", "tousled", "slick", "bob", "long", "ringlets", "ponytail", "braid", "dreads", "cornrows"] {
        let f = head(&format!("f.groom(\"{kind}\", thick=.3)"));
        let g = &f.grooms[0];
        assert!(g.roots.len() > 5_000, "{kind}: {}", g.roots.len());
        let s = all(g, 1);
        assert!(s.at.iter().flatten().all(|x| x.is_finite()), "{kind}");
        let bad = within(&f, g);
        assert!(bad < 0.02, "{kind}: {bad} of it is in the body");
        // Kept as guides it is smaller than its lines, and long hair many times so.
        let share = s.at.len() as f32 * 12. / g.bytes() as f32;
        assert!(share > if g.style.long > 25. { 2.5 } else { 1. }, "{kind}: {share}");
    }
}

#[test]
fn the_same_words_make_the_same_hair() {
    let text = "f.groom(\"ringlets\", \"#b08a55\", thick=.3, wind=(2, 0, 0))";
    let (a, b, c) = (head(text), head(text), head(&text.replace("thick=.3", "thick=.3, seed=2")));
    assert_eq!(a.grooms[0], b.grooms[0]);
    let (x, y) = (all(&a.grooms[0], 1), all(&b.grooms[0], 1));
    assert!(x.at.iter().flatten().zip(y.at.iter().flatten()).all(|(a, b)| a.to_bits() == b.to_bits()));
    assert_ne!(a.grooms[0], c.grooms[0]);
    // A few of them are where they are among all.
    let few = all(&a.grooms[0], 7);
    assert_eq!(few.at[..few.n], x.at[..x.n]);
    assert_eq!(few.at[few.n..few.n * 2], x.at[x.n * 7..x.n * 8]);
}

#[test]
fn a_blunt_cut_ends_level_and_long_hair_does_not() {
    let ends = |f: &Figure| -> Vec<f32> { let s = all(&f.grooms[0], 20); let mut z: Vec<f32> = s.at.chunks_exact(s.n).map(|p| p[s.n - 1][2]).collect(); z.sort_by(f32::total_cmp); z };
    let (bob, long) = (ends(&head("f.groom(\"bob\", thick=.3)")), ends(&head("f.groom(\"long\", thick=.3)")));
    let wide = |z: &[f32]| z[z.len() * 8 / 10] - z[z.len() / 10];
    assert!(wide(&bob) < 0.012, "{}", wide(&bob));
    assert!(wide(&long) > 0.05, "{}", wide(&long));
}

#[test]
fn wind_takes_it_along() {
    let mid = |f: &Figure| { let s = all(&f.grooms[0], 20); let e: Vec<V3> = s.at.chunks_exact(s.n).map(|p| p[s.n - 1]).collect(); e.iter().map(|p| p[0]).sum::<f32>() / e.len() as f32 };
    let (still, blown) = (mid(&head("f.groom(\"long\", thick=.2)")), mid(&head("f.groom(\"long\", thick=.2, wind=(12, 0, 0))")));
    assert!(blown > still + 0.15, "{still} {blown}");
}

#[test]
fn a_hat_presses_on_it() {
    let hat = "f.add(solid.ball(.115).cut(solid.box((.4, .4, .2), at=(0, 0, -.1))).cut(solid.ball(.111)), \"Felt\", at=\"head+0,-.005,.03\", bone=\"head\")";
    let high = |f: &Figure| { let s = all(&f.grooms[0], 10); s.at.iter().map(|p| p[2]).fold(f32::MIN, f32::max) };
    let (bare, under) = (head("f.groom(\"bob\", thick=.3)"), head(&format!("f.groom(\"bob\", thick=.3)\n{hat}")));
    assert!(high(&under) < high(&bare) + 0.001);
    assert!(under.grooms[0].roof.iter().any(|r| *r < 0.03), "it knows of no hat");
}

#[test]
fn it_goes_with_the_head() {
    let f = head("f.groom(\"bob\", thick=.2)\nf.clip(\"Nod\", seconds=1).pose(0, {\"head\": (0, 0, 0)}).pose(.4, {\"head\": (30, 0, 0)})");
    let Some(c) = f.clips.iter().find(|c| c.name == "Nod") else { panic!("no clip") };
    let moves = f.moves(&c.frames[10]);
    let (a, b) = (f.strands(None, 50).remove(0), f.strands(Some(&moves), 50).remove(0));
    let far = a.at.iter().zip(&b.at).map(|(a, b)| len(sub(*a, *b))).fold(0., f32::max);
    assert!(far > 0.03, "{far}");
    // Long as before: it is turned, not drawn out.
    let long = |s: &Strands| s.at.chunks_exact(s.n).flat_map(|p| p.windows(2)).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
    assert!((long(&a) / long(&b) - 1.).abs() < 0.05, "{} {}", long(&a), long(&b));
}

#[test]
fn faults_say_what_to_do() {
    let on = |x: &str| fault(&format!("f = Figure(\"H\")\nf.human(tris=9000)\n{x}\nf.done()\n"));
    for (x, says) in [
        ("f.groom(\"ringlet\")", "did you mean \"ringlets\"?"),
        ("f.groom(\"long\", cut=\"chine\")", "did you mean \"chin\"?"),
        ("f.groom(\"fur\")", "on="),
        ("f.groom(\"fur\", on=\"Coat\")", "has no such material"),
        ("f.groom(\"long\", knot=.1)", "tied"),
        ("f.hair(\"long\")\nf.groom(\"long\")", "instead of"),
    ] {
        let e = on(x);
        assert!(e.contains(says) && (e.contains("t.star:3") || e.contains("t.star:4")), "{x}: {e}");
    }
    // Hair by the million is refused before any is made.
    let e = on("for i in range(3): f.add(solid.box((2, 2, 2)), \"Coat\", at=(0, 0, 1 + i), bone=\"head\")\nf.groom(\"fur\", on=\"Coat\", length=.01, thick=4)");
    assert!(e.contains("more than a figure is given") || e.contains("too large a skin"), "{e}");
}

/// The faces of one material, as the corners of each.
fn of_mat(f: &Figure, m: &str) -> Vec<[V3; 3]> {
    let k = f.mats.iter().position(|n| n == m).unwrap_or_else(|| panic!("no {m} in {:?}", f.mats)) as u32;
    let mats = f.mesh.u32s("mat").unwrap();
    f.mesh.tris().zip(mats).filter(|(_, n)| **n == k).map(|(t, _)| t.map(|v| f.mesh.positions[v as usize])).collect()
}

#[test]
fn a_game_has_it_as_strips_that_lie_where_the_strands_do() {
    let e = Engine::default();
    let text = "f = Figure(\"H\")\nf.human(tris=9000, brows=False)\nf.groom(\"long\", \"#6b4a2c\", thick=.4, length=.35, tris=9000)\nf.done(lods=[.4])\n";
    let made = || { let r = e.recipe("t.star", text).unwrap(); e.figures(None, &r, &[]).unwrap().remove(0) };
    let m = made();
    let (f, low) = (&m.figure, &m.lods[0]);
    let strips = of_mat(f, "M_H_Hair");
    // The cap besides.
    assert!((5_000..13_000).contains(&strips.len()), "{}", strips.len());
    let few = of_mat(low, "M_H_Hair").len();
    assert!(few * 10 < strips.len() * 7, "{few} of {}", strips.len());
    assert_eq!(f.skin.len(), f.mesh.vertices());
    let s = all(&f.grooms[0], 60);
    let near = relay_mesh::bvh::Bvh::new(strips.clone());
    let far = s.at.iter().filter(|p| near.nearest(**p, 0.012).is_none()).count();
    assert!(far * 20 < s.at.len(), "{far} of {} points of strands are more than a cm off every strip", s.at.len());
    // In the file: cut out, seen from both sides, no metal, with its pictures, and said to be hair.
    let glb = relay_art::rig::glb::write(f);
    let n = u32::from_le_bytes(glb[12..16].try_into().unwrap()) as usize;
    let j: serde_json::Value = serde_json::from_slice(&glb[20..20 + n]).unwrap();
    let hair = j["materials"].as_array().unwrap().iter().find(|m| m["name"] == "M_H_Hair").unwrap();
    assert_eq!((hair["alphaMode"].as_str(), hair["doubleSided"].as_bool(), hair["pbrMetallicRoughness"]["metallicFactor"].as_f64()), (Some("MASK"), Some(true), Some(0.)), "{hair}");
    assert!(hair["extras"]["relay"]["hair"].is_object() && hair["pbrMetallicRoughness"]["baseColorTexture"].is_object(), "{hair}");
    // Where strands are drawn, these are left out.
    assert_eq!(f.in_strands().mesh.faces() + strips.len(), f.mesh.faces());
    // The same each time.
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap();
    assert_eq!(relay_art::rig::glb::write(&e.figures(None, &r, &[]).unwrap()[0].figure), glb);
}
