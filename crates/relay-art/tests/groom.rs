//! Hair as strands: that it grows where it should, keeps out of what is under it, is cut where it is said, is the
//! same each time, and goes with its head.

use relay_art::engine::Engine;
use relay_art::groom::{Groom, Strands};
use relay_art::rig::Figure;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{dot, len, sub, V3};
use std::sync::Arc;

mod room;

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

fn all(g: &Groom, of: usize) -> Strands { g.strands(&g.posed(None, g.points()), of) }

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
        // Kept as guides it is smaller than its lines, and long hair many times so; what is cut to the skin is all roots.
        let share = s.at.len() as f32 * 12. / g.bytes() as f32;
        assert!(share > if g.style.long > 25. { 2.5 } else if kind == "buzz" { 0.9 } else { 1. }, "{kind}: {share}");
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
    let hat = "f.add(solid.ball(.115).cut(solid.box((.4, .4, .2), at=(0, 0, -.1))).cut(solid.ball(.111)), \"Felt\", at=\"head+0,-.02,.145\", bone=\"head\")";
    let high = |f: &Figure| { let s = all(&f.grooms[0], 10); s.at.iter().map(|p| p[2]).fold(f32::MIN, f32::max) };
    let (bare, under) = (head("f.groom(\"bob\", thick=.3)"), head(&format!("f.groom(\"bob\", thick=.3)\n{hat}")));
    assert!(high(&under) < high(&bare) + 0.001, "{} {}", high(&under), high(&bare));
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
        ("f.hair(\"long\", solid=True)\nf.groom(\"long\")", "instead of"),
        ("f.hair(\"long\", long=9)", "length="),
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

#[test]
fn a_figure_comes_with_lods_and_its_strips_say_how_open_each_place_is() {
    let made = |done: &str, more: &str| {
        let e = Engine::default();
        let r = e.recipe("t.star", &format!("f = Figure(\"H\")\nf.human(tris=9000, brows=False)\nf.groom(\"long\", \"#6b4a2c\", thick=.4, length=.35, tris=9000)\n{more}f.done({done})\n")).unwrap();
        e.figures(None, &r, &[]).unwrap().remove(0)
    };
    let m = made("", "");
    assert!(m.lods.len() == 2 && made("lods=[]", "").lods.is_empty(), "{}", m.lods.len());
    // The hair is made again for each, fewer strips of it every time, and it covers the head as well.
    let faces: Vec<usize> = std::iter::once(&m.figure).chain(&m.lods).map(|f| of_mat(f, "M_H_Hair").len()).collect();
    assert!(faces[1] * 10 < faces[0] * 7 && faces[2] * 10 < faces[1] * 7, "{faces:?}");
    // In the file every point of the hair says it, near nothing by the scalp and near all of the light outside.
    let glb = relay_art::rig::glb::write(&m.figure);
    let n = u32::from_le_bytes(glb[12..16].try_into().unwrap()) as usize;
    let (j, bin): (serde_json::Value, &[u8]) = (serde_json::from_slice(&glb[20..20 + n]).unwrap(), &glb[28 + n..]);
    let k = j["materials"].as_array().unwrap().iter().position(|m| m["name"] == "M_H_Hair").unwrap();
    assert_eq!(j["materials"][k]["extras"]["relay"]["hair"]["open"], true);
    let p = j["meshes"].as_array().unwrap().iter().flat_map(|m| m["primitives"].as_array().unwrap()).find(|p| p["material"] == k).unwrap();
    let a = &j["accessors"][p["attributes"]["TEXCOORD_1"].as_u64().expect("no second uv") as usize];
    let v = &j["bufferViews"][a["bufferView"].as_u64().unwrap() as usize];
    let (from, step) = ((v["byteOffset"].as_u64().unwrap_or(0) + a["byteOffset"].as_u64().unwrap_or(0)) as usize, v["byteStride"].as_u64().unwrap_or(8) as usize);
    let mut open: Vec<f32> = (0..a["count"].as_u64().unwrap() as usize).map(|i| f32::from_le_bytes(bin[from + i * step..][..4].try_into().unwrap())).collect();
    open.sort_by(f32::total_cmp);
    assert!(open[0] >= 0. && open[open.len() - 1] <= 1. && open[open.len() / 10] < 0.5 && open[open.len() * 9 / 10] > 0.6, "{} {} {}", open[0], open[open.len() / 10], open[open.len() * 9 / 10]);
}

#[test]
fn hair_by_its_old_name_is_strands_in_the_colour_of_the_paint() {
    let of = |x: &str| figures(&format!("f = Figure(\"H\")\nf.human(tris=9000)\n{x}\nf.done()\n")).remove(0);
    let kinds = |f: &Figure| f.grooms.iter().map(|g| g.kind.clone()).collect::<Vec<_>>();
    let f = of("f.hair(\"short\", thick=.2, beard=.4)\nf.texture(tex.body(f, hair=\"#8a2a10\", stubble=.4), size=256)");
    assert_eq!(kinds(&f), ["short", "beard", "brows", "lashes", "stubble"]);
    let red = f.grooms[0].look.color;
    assert!(red[0] > 0.2 && red[0] > 5. * red[1], "{red:?}");
    assert_eq!(f.grooms[1].look.color, red);
    assert_eq!(f.hairy, ["M_H_Hair"], "one material, one picture");
    // Bald is no hair, and a face has its brows and lashes yet; the last hair() counts.
    assert_eq!(kinds(&of("f.hair(\"short\", thick=.2)\nf.hair(\"bald\")")), ["brows", "lashes"]);
    // Thick locks as plain mesh are there where they are asked for.
    let f = of("f.hair(\"short\", solid=True)");
    assert!(f.grooms.is_empty() && !of_mat(&f, "Hair").is_empty(), "{:?} {:?}", kinds(&f), f.mats);
}

/// The colour hair() says is the hair's, whatever paints the body and in whichever order, and the paint's too.
#[test]
fn a_colour_said_of_it_is_what_it_has() {
    let e = Engine::default();
    let made = |text: &str| e.recipe("t.star", &format!("f = Figure(\"H\")\nf.human(tris=9000)\n{text}\nf.done()\n")).unwrap_or_else(|e| panic!("{text}: {e}")).figures[0].clone();
    let hex = |h: &str| relay_art::tex::mats::hex(h).unwrap().map(|x| x as f32);
    for (word, is) in [("white", "#dedbd5"), ("#ffffff", "#ffffff"), ("ginger", "#a75c32"), ("platinum", "#ddd0b6"), ("auburn", "#673323"), ("red", "#8f4224"), ("blue", "#33538c")] {
        for text in [format!("f.hair(\"long\", \"{word}\")\nf.texture(tex.body(f))"), format!("f.texture(tex.body(f))\nf.hair(\"long\", \"{word}\")"), format!("f.hair(\"long\", \"{word}\", beard=.5)")] {
            let r = made(&text);
            let all = relay_art::groom::all_of(&r);
            for g in all.iter().filter(|g| ["long", "beard"].contains(&g.kind.as_str())) { assert_eq!((g.look.color, g.mat.as_str()), (hex(is), "Hair"), "{text}: {}", g.kind) }
        }
        // What paints it has the same: a scalp between white hairs is no brown one's, and thick locks are nothing but paint.
        for solid in ["", ", solid=True"] {
            let r = made(&format!("f.hair(\"short\", \"{word}\"{solid})\nf.texture(tex.body(f))"));
            let tone = r.texture.as_ref().unwrap().mats.iter().find(|m| m.0 == "Hair").unwrap().1.tone().unwrap().map(|x| x as f32);
            assert!(tone.iter().zip(hex(is)).all(|(a, b)| (a - b).abs() < 0.35 * b.max(0.05)), "{word}{solid}: {tone:?} for {:?}", hex(is));
        }
    }
    // Dark hair with much white in it, not grey hair.
    let r = made("f.hair(\"short\", \"salt and pepper\")\nf.texture(tex.body(f))");
    assert!(r.grooms[0].look.gray > 0.3 && r.grooms[0].look.color[1] < 0.08, "{:?}", r.grooms[0].look);
    // A material's name is no colour, as it was before.
    assert_eq!(made("f.hair(\"short\", \"Hair\")").grooms[0].mat, "Hair");
    assert_eq!(made("f.hair(\"short\", \"Fell\")").grooms[0].mat, "Fell");
    let e = fault("f = Figure(\"H\")\nf.human(tris=9000)\nf.hair(\"short\", \"gingre\")\nf.done()\n");
    assert!(e.contains("t.star:3") && e.contains("ginger"), "{e}");
    let e = fault("f = Figure(\"H\")\nf.human(tris=9000)\nf.texture(tex.body(f))\nf.hair(\"short\", \"red\", solid=True)\nf.done()\n");
    assert!(e.contains("before texture()"), "{e}");
}

#[test]
fn what_hangs_of_it_swings_in_clips_and_stays_out_of_the_body() {
    let of = |x: &str| head(&format!("f.hair({x}, thick=.2)\nf.clip(\"Run\", loop=True).walk(4)"));
    let still = of("\"ponytail\", swing=False");
    assert!(still.chains.is_empty());
    for kind in ["ponytail", "long", "braids"] {
        let f = of(&format!("\"{kind}\""));
        assert!(!f.chains.is_empty() && f.joints.len() < still.joints.len() + 42, "{kind}: {} chains, {} joints", f.chains.len(), f.joints.len());
        let c = f.clips.iter().find(|c| c.name == "Run").unwrap();
        assert!(c.frames.iter().all(|p| p.len() == f.joints.len()));
        let head = f.joints.iter().position(|j| j.name == "head").unwrap();
        let (g, bare) = (&f.grooms[0], f.bare.as_ref().unwrap());
        let under = Figure { joints: f.joints.clone(), ..(**bare).clone() };
        let ends = |at: &[V3]| at.chunks_exact(g.points()).map(|p| p[g.points() - 1]).collect::<Vec<_>>();
        let (mut most, mut through, mut n) = (0f32, 0, 0);
        for pose in &c.frames {
            let by = f.moves(pose);
            let at = g.posed(Some(&by), g.points()).points().to_vec();
            // Against where it would be were it stiff on the head.
            let stiff: Vec<V3> = ends(g.posed(None, g.points()).points()).iter().map(|p| by[head].point(*p)).collect();
            most = most.max(ends(&at).iter().zip(&stiff).map(|(a, b)| len(sub(*a, *b))).sum::<f32>() / stiff.len() as f32);
            let skin = under.posed(pose, &[]);
            let skin = Bvh::new(bare.mesh.tris().map(|t| t.map(|v| skin[v as usize])).collect());
            for p in at.iter().step_by(7) {
                n += 1;
                if let Some((d, q, t)) = skin.nearest(*p, 0.05) {
                    let [a, b, c] = skin.triangles()[t as usize];
                    if d > 0.012 && dot(sub(*p, q), relay_mesh::math::cross(sub(b, a), sub(c, a))) < 0. { through += 1 }
                }
            }
        }
        assert!(most > 0.03, "{kind} goes {most} m");
        assert!((through as f32) < n as f32 * 0.02, "{kind}: {through} of {n} points are over a cm in the body");
    }
}

#[test]
fn it_is_on_the_same_bones_when_the_figure_comes_from_its_file() {
    let f = head("f.hair(\"ponytail\", thick=.2)\nf.clip(\"Run\", loop=True).walk(4)");
    let read = relay_art::groom::kept(Figure::read(&relay_art::rig::glb::write(&f.in_strands()), "H").unwrap(), &f, f.grooms.clone());
    let at = |f: &Figure| { let c = f.clips.iter().find(|c| c.name == "Run").unwrap(); f.strands(Some(&f.moves(&c.frames[5])), 200).remove(0).at };
    let far = at(&f).iter().zip(&at(&read)).map(|(a, b)| len(sub(*a, *b))).fold(0., f32::max);
    assert!(far < 1e-3, "{far}");
}

#[test]
fn wind_plays_with_it_and_a_loop_ends_as_it_began() {
    let f = head("f.hair(\"long\", thick=.2, wind=(5, 0, 0))\nf.clip(\"Stand\", seconds=2, loop=True).pose(0, {\"head\": (0, 0, 0)}).pose(2, {\"head\": (0, 0, 0)})");
    let c = f.clips.iter().find(|c| c.name == "Stand").unwrap();
    let g = &f.grooms[0];
    let at = |k: usize| g.posed(Some(&f.moves(&c.frames[k])), g.points()).points().to_vec();
    let far = |a: &[V3], b: &[V3]| a.iter().zip(b).map(|(a, b)| len(sub(*a, *b))).fold(0., f32::max);
    let last = c.frames.len() - 1;
    assert!(far(&at(0), &at(last / 4)).max(far(&at(0), &at(last / 2))) > 0.02);
    assert!(far(&at(0), &at(last)) < 0.004, "{}", far(&at(0), &at(last)));
}

#[test]
fn lashes_go_with_the_lid() {
    let f = head("f.face(\"blink\")\nf.clip(\"Blink\", 1).face(\"blink\", [(0, 0), (.5, 1), (1, 1)])");
    let c = f.clips.iter().find(|c| c.name == "Blink").unwrap();
    let g = f.grooms.iter().find(|g| g.kind == "lashes").unwrap();
    let last = c.frames.len() - 1;
    let low = |k: usize| g.posed_with(Some(&f.moves(&c.frames[k])), &c.morphs[k], g.points()).points().iter().map(|p| p[2]).sum::<f32>() / (g.points() * g.free.len()) as f32;
    assert!(low(0) - low(last) > 0.002, "{} {}", low(0), low(last));
    // And the strips a game has of them: they are moved by the same shape.
    let had = f.in_strands().mesh.vertices() as u32;
    assert!(f.morphs.iter().any(|m| m.moves.iter().any(|(v, d)| *v >= had && len(*d) > 0.002)));
}

#[test]
fn a_body_without_a_head_has_no_brows_and_is_refused_hair() {
    let of = |x: &str| format!("f = Figure(\"H\")\nf.human(tris=9000, without=\"head\")\n{x}\nf.done()\n");
    assert!(figures(&of("f.texture(tex.body(f, stubble=.5), size=256)"))[0].grooms.is_empty());
    let e = fault(&of("f.hair(\"short\")"));
    assert!(e.contains("t.star:3") && e.contains("without one"), "{e}");
}

/// Near, a picture has its strands; from afar, where none shows, the strips a game has, which the graphics card can draw.
#[test]
fn a_picture_shows_strands_where_it_is_near_enough() {
    let s = relay_art::service::Service::new(Default::default());
    let root = room::Room::new("far-hair");
    std::fs::write(root.join("a.star"), "f = Figure(\"H\")\nf.human(tris=9000)\nf.hair(\"short\", thick=.2)\nf.done()\n").unwrap();
    let strands = |of: serde_json::Value, camera: serde_json::Value| {
        let v = s.handle(&serde_json::json!({"op": "render", "root": &*root, "path": "a.star", "of": of, "camera": camera, "size": 160, "samples": 1, "gpu": false}));
        assert_eq!(v["ok"], true, "{v}");
        assert_eq!(v["hair"].as_str().is_some_and(|l| l.contains("cards=True")), v["strands"].is_u64(), "that a game has strips is said where strands are drawn, and there alone: {v}");
        v["strands"].as_u64()
    };
    let (near, front) = (serde_json::json!({"on": "head", "near": 0.08}), serde_json::json!("front"));
    assert!(strands("H".into(), near.clone()).is_some_and(|n| n > 5000));
    assert_eq!(strands("H".into(), front.clone()), None);
    assert!(strands(serde_json::json!([{"of": "H", "cards": false}]), front).is_some());
    assert_eq!(strands(serde_json::json!([{"of": "H", "cards": true}]), near), None);
}

/// Beside a figure with hair its export has the strands, no more than a game can hold and wider for it, and none beside a bald one.
#[test]
fn an_export_has_the_strands_for_unreal() {
    let s = relay_art::service::Service::new(Default::default());
    let root = room::Room::new("strands-out");
    std::fs::write(root.join("a.star"), "f = Figure(\"SK_H\")\nf.human(tris=9000)\nf.hair(\"short\", \"black\")\nf.done()\ng = Figure(\"SK_B\")\ng.beast(\"horse\", tris=8000)\ng.done()\n").unwrap();
    let v = s.handle(&serde_json::json!({"op": "export", "root": &*root, "recipe": "a.star", "dir": "out"}));
    assert_eq!(v["ok"], true, "{v}");
    let m: serde_json::Value = serde_json::from_slice(&std::fs::read(root.join("out/manifest.json")).unwrap()).unwrap();
    let of = |n: &str| m["figures"].as_array().unwrap().iter().find(|f| f["figure"] == n).unwrap()["strands"].clone();
    let (h, file) = (of("SK_H"), std::fs::read(root.join("out/SK_H_Groom.abc")).unwrap());
    assert!(file.starts_with(b"Ogawa\xff") && h["file"] == "SK_H_Groom.abc" && of("SK_B").is_null() && !root.join("out/SK_B_Groom.abc").exists(), "{h}");
    let kinds: Vec<&str> = h["groups"].as_array().unwrap().iter().map(|g| g["kind"].as_str().unwrap()).collect();
    let (hair, brows) = (&h["groups"][0], &h["groups"][1]);
    assert!(kinds == ["short", "brows", "lashes"] && hair["strands"] == 50_000 && hair["of"].as_u64() > Some(60_000) && brows["strands"] == brows["of"], "{h}");
    assert!(h["guides"].is_null() && !root.join("out/SK_H_Guides.glb").exists(), "a crop swings by nothing: {h}");
    assert!((h["mb"].as_f64().unwrap() - file.len() as f64 / 1e6).abs() < 0.1 && file.len() < 30_000_000, "{} bytes", file.len());
}

/// What a game gets looks as the strands do from the same place: as light, of the same colour, over as much of the picture.
#[test]
fn strips_are_as_light_as_the_strands_they_stand_for() {
    let s = relay_art::service::Service::new(Default::default());
    let root = room::Room::new("strips-light");
    let one = |name: &str, hair: &str| format!("f = Figure(\"{name}\")\nf.human(tris=9000)\n{hair}\nf.done()\n");
    std::fs::write(root.join("a.star"), one("Bald", "") + &one("Long", "f.hair(\"long\", \"blonde\", wisps=0)") + &one("Curls", "f.hair(\"curly\", \"brown\", wisps=0)")).unwrap();
    let drawn = |of: &str, cards: bool| -> Vec<[f32; 3]> {
        let v = s.handle(&serde_json::json!({"op": "render", "root": &*root, "path": "a.star", "of": [{"of": of, "cards": cards}], "camera": {"on": "head", "near": 0.3, "turn": 25}, "size": 130, "samples": 24, "gpu": false, "out": "t.png", "tone": "plain"}));
        assert_eq!(v["ok"], true, "{v}");
        let mut r = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(root.join("t.png")).unwrap())).read_info().unwrap();
        let mut px = vec![0; r.output_buffer_size().unwrap()];
        let i = r.next_frame(&mut px).unwrap();
        px[..i.buffer_size()].chunks_exact(i.color_type.samples()).map(|p| std::array::from_fn(|k| (p[k] as f32 / 255.).powf(2.2))).collect()
    };
    let bald = drawn("Bald", false);
    for of in ["Long", "Curls"] {
        let [a, b] = [false, true].map(|cards| drawn(of, cards));
        let on = |x: &[[f32; 3]]| -> Vec<bool> { x.iter().zip(&bald).map(|(x, z)| (0..3).any(|k| (x[k] - z[k]).abs() > 0.02)).collect() };
        let (p, q) = (on(&a), on(&b));
        let cover = q.iter().filter(|x| **x).count() as f32 / p.iter().filter(|x| **x).count() as f32;
        let mean = |x: &[[f32; 3]]| -> [f32; 3] { std::array::from_fn(|k| x.iter().zip(p.iter().zip(&q)).filter(|(_, (p, q))| **p && **q).map(|(x, _)| x[k]).sum::<f32>()) };
        let (m, n) = (mean(&a), mean(&b));
        let each: [f32; 3] = std::array::from_fn(|k| n[k] / m[k]);
        eprintln!("{of}: {each:?} of the strands' light, {cover} of their place");
        assert!(each.iter().all(|x| (0.85..1.15).contains(x)) && (0.92..1.12).contains(&cover), "{of}: {each:?} of the strands' light, {cover} of their place");
    }
}

#[test]
fn a_colour_may_be_a_word_for_hair() {
    let color = |c: &str| head(&format!("f.groom(\"bob\", {c}, thick=.1)")).grooms.iter().find(|g| g.kind == "bob").unwrap().look.color;
    assert_eq!(color("\"dark blonde\""), color("\"#987653\""));
    assert_eq!(color("\"Dark-Blond\""), color("\"dark blonde\""));
    assert!(color("\"platinum\"")[1] > color("\"brown\"")[1]);
    let said = fault("f = Figure(\"H\")\nf.human()\nf.groom(\"bob\", \"mustard\")\nf.done()\n");
    assert!(said.contains("strawberry") && said.contains("mustard"), "{said}");
}

#[test]
fn hair_that_hangs_in_the_face_ends_in_few() {
    let f = head("f.hair(\"ponytail\", thick=.5, wisps=.2)");
    let g = f.grooms.iter().find(|g| g.kind == "ponytail").unwrap();
    let long: Vec<f32> = g.roots.iter().filter(|r| g.side[r.by[0] as usize] >= relay_art::groom::comb::WISP).map(|r| r.long).collect();
    assert!(long.len() > 40, "{}", long.len());
    let (lo, hi) = long.iter().fold((f32::MAX, 0f32), |a, x| (a.0.min(*x), a.1.max(*x)));
    assert!(lo < 0.55 * hi, "{lo} {hi}");
}

/// Long hair falls down the back, and a part of it before each shoulder; its parting is no groove.
#[test]
fn long_hair_falls_behind_and_before_the_shoulders() {
    for cut in ["long", "wavy"] {
        let f = head(&format!("f.hair(\"{cut}\")"));
        let g = f.grooms.iter().find(|g| g.kind == cut).unwrap();
        let s = g.strands(&g.posed(None, g.points()), 40);
        let neck = f.rest()[f.joints.iter().position(|j| j.name.ends_with("head")).unwrap()].t[1];
        let ends: Vec<V3> = s.at.chunks_exact(s.n).filter(|p| p[0][2] - p[s.n - 1][2] > 0.25).map(|p| p[s.n - 1]).collect();
        let share = |on: &dyn Fn(&V3) -> bool| ends.iter().filter(|p| on(p)).count() as f32 / ends.len() as f32;
        let back = share(&|p| p[1] > neck);
        let (left, right) = (share(&|p| p[1] < neck && p[0] > 0.), share(&|p| p[1] < neck && p[0] < 0.));
        assert!((0.5..0.9).contains(&back) && left > 0.05 && right > 0.05, "{cut}: {back} behind, {left} and {right} before");
    }
}

/// What is drawn back goes over an ear, not through it: none of it is seen in its hollow.
#[test]
fn hair_drawn_back_goes_over_the_ears() {
    for cut in ["braid", "ponytail", "slick"] {
        let f = head(&format!("f.hair(\"{cut}\", wisps=0)"));
        let mark = |k: &str| f.mesh.f32s(&format!("mark:face.{k}")).unwrap();
        let (z, ear) = (mark("z"), mark("ear"));
        let own = (0..f.mesh.positions.len()).filter(|i| z[*i] > -19. && ear[*i] > 0.5).map(|i| f.mesh.positions[i]);
        let (lo, hi) = own.fold(([f32::MAX; 3], [f32::MIN; 3]), |(lo, hi): (V3, V3), p| { let p = [p[0].abs(), p[1], p[2]]; (std::array::from_fn(|k| lo[k].min(p[k])), std::array::from_fn(|k: usize| hi[k].max(p[k]))) });
        let g = f.grooms.iter().find(|g| g.kind == cut).unwrap();
        let s = g.strands(&g.posed(None, g.points()), 10);
        let within = |p: &V3| p[0].abs() > lo[0] && (lo[1] + 0.006..hi[1] - 0.006).contains(&p[1]) && (lo[2]..hi[2] - 0.008).contains(&p[2]);
        let through: Vec<&[V3]> = s.at.chunks_exact(s.n).filter(|p| p.iter().any(within)).collect();
        // Where on the ear a place is, 0 to 1: out of the head, back, up.
        let on = |p: &V3| -> V3 { std::array::from_fn(|k| (((if k == 0 { p[0].abs() } else { p[k] }) - lo[k]) / (hi[k] - lo[k]) * 100.).round() / 100.) };
        let some: Vec<[V3; 2]> = through.iter().step_by((through.len() / 6).max(1)).map(|p| [on(&p[0]), on(p.iter().find(|p| within(p)).unwrap())]).collect();
        assert!((through.len() as f32) < 0.004 * s.which.len() as f32, "{cut}: {} of {} hairs go through an ear, some of them from and at {some:?}", through.len(), s.which.len());
    }
}

/// The hairline and a beard's edge thin out over a finger's width, and a beard goes up to the lower lip.
#[test]
fn hair_and_beard_thin_out_at_their_edges() {
    let f = head("f.hair(\"short\", beard=.6)");
    let up = |v: V3| len(v);
    let g = f.grooms.iter().find(|g| g.kind == "short").unwrap();
    // Down the middle of the forehead: roots a finger's width behind the first of them, and by them.
    let near: Vec<f32> = g.roots.iter().filter(|r| r.at[0].abs() < 1.5 * g.cm && r.at[1] < f.rest()[f.joints.iter().position(|j| j.name.ends_with("head")).unwrap()].t[1]).map(|r| r.at[2]).collect();
    let mut low = near.clone();
    low.sort_by(f32::total_cmp);
    let first = low[low.len() / 100];
    let band = |a: f32| near.iter().filter(|z| (first + a * g.cm..first + (a + 0.5) * g.cm).contains(*z)).count() as f32;
    assert!(band(0.) < 0.75 * band(1.8), "{} at the edge, {} behind it", band(0.), band(1.8));
    let b = f.grooms.iter().find(|g| g.kind == "beard").unwrap();
    let lens: Vec<f32> = b.guides.chunks_exact(b.n).map(|p| p.windows(2).map(|w| up(sub(w[1], w[0]))).sum::<f32>() / b.cm).collect();
    let (least, most) = lens.iter().fold((f32::MAX, 0f32), |a, x| (a.0.min(*x), a.1.max(*x)));
    assert!(least < 0.35 * most, "from {least} to {most} cm");
}

/// No comb leaves every lock as large as the next.
#[test]
fn locks_are_of_many_sizes() {
    for cut in ["wavy", "short", "curly"] {
        let f = head(&format!("f.hair(\"{cut}\")"));
        let g = f.grooms.iter().find(|g| g.kind == cut).unwrap();
        let mut n = vec![0f32; g.locks[0].len()];
        g.roots.iter().for_each(|r| n[r.lock[0] as usize] += 1.);
        n.retain(|x| *x > 0.);
        n.sort_by(f32::total_cmp);
        let (small, large) = (n[n.len() / 10], n[n.len() * 9 / 10]);
        assert!(large > 2.5 * small, "{cut}: a tenth have under {small} hairs, a tenth over {large}");
    }
}

/// A wild coat's hairs are pale at the root and dark at the tip, each in its own colour.
#[test]
fn a_coat_is_banded_in_its_own_colours() {
    let f = figures("f = Figure(\"B\")\nf.beast(\"wolf\", tris=8000)\nf.texture(tex.body(f), size=256)\nf.done()\n").remove(0);
    let g = f.grooms.iter().find(|g| g.kind == "fur").expect("fur");
    let of = |c: V3| 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
    assert!(!g.tones.is_empty());
    for i in (0..g.roots.len() as u32).step_by(g.roots.len() / 200) {
        let (root, mid, tip) = (of(g.look.at(g.tint(i), 0.05).0), of(g.look.at(g.tint(i), 0.5).0), of(g.look.at(g.tint(i), 0.95).0));
        assert!(root > mid * 1.03 && tip < mid * 0.85 || mid > 0.6 || mid < 0.006, "{root} {mid} {tip}");
    }
}

/// Lines of bones side by side turn as one head of hair: what lies between two keeps its length in every moment of a clip.
#[test]
fn hair_between_two_lines_is_not_drawn_together() {
    let f = head("f.hair(\"wavy\", thick=.2)\nf.clip(\"Cut\").strike(\"slash\")");
    let g = &f.grooms[0];
    let c = f.clips.iter().find(|c| c.name == "Cut").unwrap();
    let long = |at: &[V3]| at.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
    let (mut short, mut n) = (0, 0);
    for pose in c.frames.iter().step_by(4) {
        let by = f.moves(pose);
        for (line, hang) in g.guides.chunks_exact(g.n).zip(g.hang.chunks_exact(g.n)) {
            let at: Vec<V3> = line.iter().zip(hang).map(|(p, h)| h.iter().fold([0.; 3], |a, (j, w)| { let q = by[*j as usize].point(*p); std::array::from_fn(|k| a[k] + q[k] * w) })).collect();
            n += 1;
            if long(&at) < 0.75 * long(line) { short += 1 }
        }
    }
    assert!((short as f32) < 0.04 * n as f32, "{short} of {n} guides are a quarter shorter than they were made");
}

/// Long hair goes to Unreal with its guides: among its strands, and as a mesh on the bones it swings by.
#[test]
fn what_swings_has_its_guides_in_the_export() {
    let s = relay_art::service::Service::new(Default::default());
    let root = room::Room::new("guides-out");
    std::fs::write(root.join("a.star"), "f = Figure(\"SK_H\")\nf.human(tris=9000)\nf.hair(\"wavy\")\nf.done()\nf.clip(\"Walk\", loop=True).walk(1.4)\n").unwrap();
    let v = s.handle(&serde_json::json!({"op": "export", "root": &*root, "recipe": "a.star", "dir": "out"}));
    assert_eq!(v["ok"], true, "{v}");
    let m: serde_json::Value = serde_json::from_slice(&std::fs::read(root.join("out/manifest.json")).unwrap()).unwrap();
    let h = &m["figures"][0]["strands"];
    let (n, of) = (h["groups"][0]["guides"].as_u64().unwrap(), Figure::read(&std::fs::read(root.join("out/SK_H_Guides.glb")).unwrap(), "G").unwrap());
    let whole = Figure::read(&std::fs::read(root.join("out/SK_H.glb")).unwrap(), "H").unwrap();
    assert!(n > 100 && h["groups"][1]["guides"] == 0 && h["guides"]["file"] == "SK_H_Guides.glb", "{h}");
    assert_eq!(of.joints.iter().map(|j| &j.name).collect::<Vec<_>>(), whole.joints.iter().map(|j| &j.name).collect::<Vec<_>>(), "a weight says its bone by its place");
    let swings = of.skin.iter().filter(|h| h.iter().any(|(j, w)| *w > 0.3 && of.joints[*j as usize].name.starts_with("wavy"))).count();
    assert!(swings * 2 > of.skin.len(), "{swings} of {} points swing", of.skin.len());
    assert!(h["mb"].as_f64().unwrap() < 42., "wavy hair to the chest was 55 MB: {h}");
}
