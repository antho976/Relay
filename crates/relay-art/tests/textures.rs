//! Textures by code: laid out without overlaps, baked the right way round, painted, written into
//! the file, and checked. Small pictures, so the suite stays quick.

mod room;

use room::Room;
use relay_art::engine::{Built, Engine};
use relay_art::service::Service;
use relay_art::tex::paint::pixels;
use relay_art::tex::{bake, uv, Kind};
use relay_mesh::math::{add, cross, dot, mul, unit, V3};
use relay_mesh::Mesh;
use serde_json::{json, Value};
use std::sync::Arc;

fn built(source: &str) -> Arc<Built> {
    let (r, o, _) = Engine::default().build("t.star", source, &[]).unwrap_or_else(|e| panic!("{e}"));
    assert!(r.warnings.is_empty(), "{:?}", r.warnings);
    o[0].built.clone()
}

fn root(name: &str, recipe: &str) -> Room {
    let d = Room::new(&format!("tex-{name}"));
    std::fs::write(d.join("t.star"), recipe).unwrap();
    d
}

fn ask(s: &Service, root: &std::path::Path, mut q: Value) -> Value {
    q["root"] = json!(root);
    q["recipe"] = json!("t.star");
    s.handle(&q)
}

/// The way the normal map says the model faces, for every used pixel: its place, face and direction.
fn read_normals(b: &Built) -> Vec<(V3, V3, V3)> {
    let f = &b.finished;
    let (m, maps) = (&f.mesh, f.maps.as_ref().unwrap());
    let (side, n) = pixels(maps.get(Kind::Normal).unwrap()).unwrap();
    let (uvs, nor, tan, w) = (m.v2s("uv").unwrap(), m.v3s("normal").unwrap(), m.v3s("tangent").unwrap(), m.f32s("tangent_w").unwrap());
    let mut out = Vec::new();
    for t in 0..m.faces() {
        let v = m.face_verts(t);
        for (a, b) in [(0.33f32, 0.33f32), (0.02, 0.49), (0.49, 0.02), (0.49, 0.49), (0.1, 0.1), (0.8, 0.1), (0.1, 0.8)] {
            let k = [1. - a - b, a, b];
            let mix = |x: &[V3]| -> V3 { std::array::from_fn(|i| x[t * 3][i] * k[0] + x[t * 3 + 1][i] * k[1] + x[t * 3 + 2][i] * k[2]) };
            let p: V3 = std::array::from_fn(|i| (0..3).map(|c| m.positions[v[c] as usize][i] * k[c]).sum());
            let u: [f32; 2] = std::array::from_fn(|i| (0..3).map(|c| uvs[t * 3 + c][i] * k[c]).sum());
            let px = n[((1. - u[1]) * side as f32) as usize * side + (u[0] * side as f32) as usize].map(|x| x as f32 / 127.5 - 1.);
            let (nn, tt) = (mix(nor), mix(tan));
            out.push((p, m.face_normal(t), unit(add(add(mul(tt, px[0]), mul(mul(cross(nn, tt), w[t * 3]), px[1])), mul(nn, px[2])))));
        }
    }
    out
}

fn sound(m: &Mesh, l: &uv::Layout, what: &str) {
    assert!(l.uv.iter().flatten().all(|x| (0. ..=1.).contains(x)), "{what}: outside the picture");
    assert!(l.piece.iter().all(|p| *p != u32::MAX) && l.uv.len() == m.corners(), "{what}: faces left out");
    assert_eq!(bake::raster(l, 1024, 0).1, 0, "{what}: pieces lie over each other");
    assert!(l.said.stretch < 1.1 && l.said.worst < 1.5, "{what}: {:?}", l.said);
    assert!(l.said.coverage > 0.35, "{what}: {:?}", l.said);
}

#[test]
fn every_shape_is_laid_out_flat() {
    let shapes = [
        ("box", "a.box((1, .5, .2), mat='A', bev=.01)"),
        ("planks", "for i in range(9):\n    a.box((.8, .06, .02), at=(0, i * .07, 0), mat='A', bev=.004, seg=3)"),
        ("ball", "a.lathe([(0, -1), (.4, -.9), (.7, -.7), (.9, -.4), (1, 0), (.9, .4), (.7, .7), (.4, .9), (0, 1)], 'A', seg=24)"),
        ("pipe", "a.tube([(0, 0, 0), (0, 0, 1), (1, 0, 1), (1, 1, 1)], .1, 'A', bend=.3)"),
        ("plate", "a.sheet(rr(1, .6, .1), [rr(.3, .2, .05)], .02, 'A')"),
        ("cut", "a.add(solid.box((1, 1, 1)).cut(solid.cyl(.3, 2)).bevel(.03), 'A')"),
    ];
    for (name, s) in shapes {
        let b = built(&format!("a = Asset('SM_T')\n{s}\na.done()"));
        let m = &b.finished.mesh;
        let ask = uv::Ask { size: 512, margin: 4, quick: false };
        let l = uv::unwrap(m, &vec![true; m.faces()], ask, &vec![1.; m.faces()]);
        sound(m, &l, name);
        assert_eq!(l.uv, uv::unwrap(m, &vec![true; m.faces()], ask, &vec![1.; m.faces()]).uv, "{name}: not the same twice");
    }
}

#[test]
fn a_flat_thing_with_plain_paint_has_a_flat_normal_map() {
    let b = built("a = Asset('SM_T')\na.box((.4, .3, .2), mat='A', bev=0)\na.texture(mats={'A': tex.layer(color='#808080', rough=.5)}, size=128).done()");
    let maps = b.finished.maps.as_ref().unwrap();
    for (k, want) in [(Kind::Normal, [128, 128, 255]), (Kind::Color, [128; 3])] {
        assert!(pixels(maps.get(k).unwrap()).unwrap().1.iter().all(|p| *p == want), "{k:?}");
    }
    let orm = pixels(maps.get(Kind::Orm).unwrap()).unwrap().1;
    assert!(orm.iter().all(|p| p[0] > 250 && p[1] == 128 && p[2] == 0));
}

#[test]
fn bevels_are_baked_onto_a_light_box_and_lean_outward() {
    let b = built("a = Asset('SM_T')\na.box((.4, .4, .4), mat='A', bev=.04, seg=4)\na.texture(mats={'A': tex.layer(color='#808080')}, size=512, light=True).done()");
    assert_eq!(b.finished.mesh.faces(), 12);
    let said = &b.finished.maps.as_ref().unwrap().said;
    assert!(said.missed.unwrap() < 0.01, "{said:?}");
    let (mut near, mut flat) = (0, 0);
    for (p, face, n) in read_normals(&b) {
        // Past the bevel each side is as it was; on it, it leans the way the nearest edge lies.
        let axis = (0..3).find(|k| face[*k].abs() > 0.9).unwrap();
        let side: Vec<usize> = (0..3).filter(|k| *k != axis).collect();
        if side.iter().all(|k| p[*k].abs() < 0.15) {
            assert!(dot(n, face) > 0.995, "{p:?} {n:?}");
            flat += 1;
        }
        for k in side {
            if p[k].abs() > 0.185 {
                assert!(n[k] * p[k].signum() > 0.2, "{p:?} faces {n:?}");
                near += 1;
            }
        }
    }
    assert!(near > 10 && flat > 10, "{near} {flat}");
}

#[test]
fn painted_height_leans_away_from_its_top() {
    // A ridge along Y on the top of a slab: it falls off to either side of x = 0.
    let b = built("a = Asset('SM_T')\na.box((.4, .4, .1), mat='A', bev=0)\na.texture(mats={'A': tex.layer(color='#808080', height=tex.axis('x').curve([(-.2, 0), (0, .05), (.2, 0)]))}, size=256).done()");
    let mut seen = 0;
    for (p, face, n) in read_normals(&b) {
        if face[2] > 0.9 && p[0].abs() > 0.03 && p[0].abs() < 0.17 {
            let want = unit([0.25 * p[0].signum(), 0., 1.]);
            assert!(dot(n, want) > 0.995, "{p:?}: {n:?}, not {want:?}");
            seen += 1;
        }
    }
    assert!(seen > 3);
}

#[test]
fn a_part_laid_on_is_baked_and_not_kept() {
    let recipe = |cage: &str| format!("a = Asset('SM_T')\na.box((.4, .4, .1), mat='A', bev=0)\na.texture(mats={{'A': tex.layer(color='#808080'), 'B': tex.layer(color='#ff0000')}}, high=[(solid.box((.1, .1, .02)).move(at=(0, 0, .055)), 'B')], size=256{cage}).done()");
    let b = built(&recipe(""));
    assert_eq!((b.finished.mesh.faces(), b.finished.mats.len()), (12, 1));
    let red = pixels(b.finished.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap().1.iter().filter(|p| **p == [255, 0, 0]).count();
    let all = b.finished.maps.as_ref().unwrap().said.px_per_m.powi(2) * 0.01;
    assert!((red as f32 / all - 1.).abs() < 0.15, "{red} of {all}");
}

#[test]
fn rays_that_find_nothing_are_told_of() {
    let b = built("a = Asset('SM_T')\na.box((.4, .4, .4), mat='A', bev=.08, seg=4)\na.texture(mats={'A': tex.layer(color='#808080')}, size=256, light=True, cage=.001).done()");
    let c = relay_art::check::check(&b, None, &Default::default());
    assert!(c.findings.iter().any(|f| f.check == "bake_miss"), "{:?}", c.findings);
}

#[test]
fn a_mark_on_the_shape_is_read_where_it_is() {
    use relay_mesh::{Data, Domain};
    let src = "a = Asset('SM_T')\na.box((.4, .4, .4), mat='A', bev=0)\na.texture(mats={'A': [tex.layer(color='#000000'), tex.layer(color='#ff0000', mask=tex.mark('broken'))]}, size=128).done()";
    let recipe = relay_art::eval("t.star", src).unwrap();
    let t = recipe.assets[0].texture.clone().unwrap();
    // Marked on the detailed mesh, on the light one, and nowhere; `shift`: how the mark falls from 1 to 0.
    let reds = |on_high: bool, on_low: bool| -> Vec<(f32, u8)> {
        let mut f = relay_art::build_asset(&relay_art::recipe::AssetRecipe { texture: None, ..recipe.assets[0].clone() });
        let mark = |m: &mut Mesh| { let v: Vec<f32> = m.positions.iter().map(|p| p[2] / 0.4 + 0.5).collect(); m.set_layer("mark:broken", Domain::Point, Data::F32(Arc::new(v))) };
        let mut high = f.mesh.clone();
        if on_high { mark(&mut high) }
        if on_low { mark(&mut f.mesh) }
        let high = on_high.then(|| (high, f.mats.clone()));
        relay_art::tex::apply(&mut f, high, 1, &t, 0.1, &Default::default()).unwrap();
        let (n, px) = pixels(f.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap();
        let uv = f.mesh.v2s("uv").unwrap();
        (0..f.mesh.faces()).map(|t| {
            let mid = |k: usize| (0..3).map(|c| uv[t * 3 + c][k]).sum::<f32>() / 3.;
            let z = (0..3).map(|c| f.mesh.positions[f.mesh.face_verts(t)[c] as usize][2]).sum::<f32>() / 3.;
            (z / 0.4 + 0.5, px[((1. - mid(1)) * n as f32) as usize * n + (mid(0) * n as f32) as usize][0])
        }).collect()
    };
    for (high, low) in [(true, false), (false, true)] {
        for (z, red) in reds(high, low) {
            assert!((relay_art::tex::paint::seen(z) * 255. - red as f32).abs() < 6., "{high} {low}: {red} at {z}");
        }
    }
    assert!(reds(false, false).iter().all(|r| r.1 == 0));
    let e = relay_art::eval("t.star", "tex.mark('broke')").unwrap_err().to_string();
    assert!(e.contains("broken"), "{e}");
}

#[test]
fn ready_materials_use_the_marks_of_the_shape() {
    use relay_mesh::{Data, Domain};
    let paint = |stuff: &str, mark: Option<&str>| -> (f64, f64) {
        let r = relay_art::eval("t.star", &format!("a = Asset('SM_T')\na.box((.4, .4, .4), mat='A', bev=0)\na.texture(mats={{'A': '{stuff}'}}, size=256).done()")).unwrap();
        let mut f = relay_art::build_asset(&relay_art::recipe::AssetRecipe { texture: None, ..r.assets[0].clone() });
        if let Some(m) = mark {
            let n = f.mesh.vertices();
            f.mesh.set_layer(&format!("mark:{m}"), Domain::Point, Data::F32(Arc::new(vec![1.; n])));
        }
        relay_art::tex::apply(&mut f, None, 1, r.assets[0].texture.as_ref().unwrap(), 0.1, &Default::default()).unwrap();
        let mean = |k: Kind, c: usize| { let p = pixels(f.maps.as_ref().unwrap().get(k).unwrap()).unwrap().1; p.iter().map(|p| p[c] as f64).sum::<f64>() / p.len() as f64 };
        (mean(Kind::Color, 1), mean(Kind::Orm, 1))
    };
    for stuff in ["stone", "granite", "clay"] {
        let (plain, broken, edge, low) = (paint(stuff, None), paint(stuff, Some("broken")), paint(stuff, Some("edge")), paint(stuff, Some("low")));
        assert!(broken.0 > plain.0 + 1. && broken.1 > plain.1, "{stuff}: a fresh break is paler and rougher: {plain:?} {broken:?}");
        assert!(edge.0 > plain.0 + 2., "{stuff}: a rubbed edge is pale: {plain:?} {edge:?}");
        assert!(low.0 < plain.0 - 8. && low.1 > plain.1, "{stuff}: dirt lies in what is low: {plain:?} {low:?}");
    }
    let (plain, run) = (paint("wax", None), paint("wax", Some("run")));
    assert!(run.1 < plain.1 - 3., "wax that ran is smooth: {plain:?} {run:?}");
}

/// A plate of armour was beaten to its shape, so its steel shows the hammer with nothing said; a machined block does not.
#[test]
fn steel_that_was_beaten_shows_the_hammer() {
    let leans = |mat: &str, mark: bool| -> f64 {
        use relay_mesh::{Data, Domain};
        let r = relay_art::eval("t.star", &format!("a = Asset('SM_T')\na.box((.3, .3, .3), mat='A', bev=0)\na.texture(mats={{'A': {mat}}}, size=512).done()")).unwrap();
        let mut f = relay_art::build_asset(&relay_art::recipe::AssetRecipe { texture: None, ..r.assets[0].clone() });
        if mark { let n = f.mesh.vertices(); f.mesh.set_layer("mark:beaten", Domain::Point, Data::F32(Arc::new(vec![1.; n]))) }
        relay_art::tex::apply(&mut f, None, 1, r.assets[0].texture.as_ref().unwrap(), 0.1, &Default::default()).unwrap();
        let p = pixels(f.maps.as_ref().unwrap().get(Kind::Normal).unwrap()).unwrap().1;
        (p.iter().map(|p| (p[0] as f64 / 127.5 - 1.).powi(2) + (p[1] as f64 / 127.5 - 1.).powi(2)).sum::<f64>() / p.len() as f64).sqrt().to_degrees()
    };
    let (block, plate, said) = (leans("'steel'", false), leans("'steel'", true), leans("tex.like('steel', 'plate')", false));
    assert!(plate > block * 2. && plate > 0.9, "it leans {plate} degrees beaten and {block} not");
    assert!((plate - said).abs() < 0.05, "marked {plate}, said {said}");
}

/// A little rust is where water stays, not strewn over the open sides.
#[test]
fn a_little_rust_is_in_the_corners() {
    let r = relay_art::eval("t.star", "a = Asset('SM_T')\na.add(solid.box((.4, .4, .03), at=(0, 0, .015)).add(solid.box((.4, .03, .2), at=(0, .185, .1))), 'A')\na.texture(mats={'A': tex.like('steel', wear=0, dirt=0, age=0, rust=.12)}, size=512).done()").unwrap();
    let mut f = relay_art::build_asset(&relay_art::recipe::AssetRecipe { texture: None, ..r.assets[0].clone() });
    relay_art::tex::apply(&mut f, None, 1, r.assets[0].texture.as_ref().unwrap(), 0.1, &Default::default()).unwrap();
    let (n, px) = pixels(f.maps.as_ref().unwrap().get(Kind::Orm).unwrap()).unwrap();
    let uv = f.mesh.v2s("uv").unwrap();
    // How much of the floor is no metal any more, near the wall and far from it.
    let (mut near, mut far) = ((0., 0.), (0., 0.));
    for t in 0..f.mesh.faces() {
        let v = f.mesh.face_verts(t);
        let p = [0, 1, 2].map(|c| f.mesh.positions[v[c] as usize]);
        if p.iter().any(|p| (p[2] - 0.03).abs() > 1e-4) { continue }
        for i in 0..60 { for j in 0..60 - i {
            let h = [(i as f32 + 0.3) / 60., (j as f32 + 0.3) / 60.];
            let h = [h[0], h[1], 1. - h[0] - h[1]];
            let at = |k: usize| (0..3).map(|c| uv[t * 3 + c][k] * h[c]).sum::<f32>();
            let y = (0..3).map(|c| p[c][1] * h[c]).sum::<f32>();
            let rust = 1. - px[((1. - at(1)) * n as f32) as usize * n + (at(0) * n as f32) as usize][2] as f64 / 255.;
            let to = if y > 0.15 { &mut near } else if y < 0.05 { &mut far } else { continue };
            *to = (to.0 + rust, to.1 + 1.);
        } }
    }
    let (near, far) = (near.0 / near.1, far.0 / far.1);
    assert!(near > 0.01 && near > far * 4., "rusted near the wall {near}, in the open {far}");
}

/// What is dark on plain skin is small: a mole of a finger's width reads as dirt on every face.
#[test]
fn a_mole_is_a_few_millimetres_wide() {
    let r = relay_art::eval("t.star", "a = Asset('SM_T')\na.box((.4, .4, .02), mat='A', bev=0)\na.texture(mats={'A': tex.like('skin', dirt=0)}, size=1024).done()").unwrap();
    let mut f = relay_art::build_asset(&relay_art::recipe::AssetRecipe { texture: None, ..r.assets[0].clone() });
    relay_art::tex::apply(&mut f, None, 1, r.assets[0].texture.as_ref().unwrap(), 0.1, &Default::default()).unwrap();
    let (n, px) = pixels(f.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap();
    let uv = f.mesh.v2s("uv").unwrap();
    // The top, a place each millimetre.
    const SIDE: usize = 400;
    let mut green = vec![1f32; SIDE * SIDE];
    for t in 0..f.mesh.faces() {
        let v = f.mesh.face_verts(t);
        let p = [0, 1, 2].map(|c| f.mesh.positions[v[c] as usize]);
        if f.mesh.face_normal(t)[2] < 0.9 { continue }
        let whole = cross([p[1][0] - p[0][0], p[1][1] - p[0][1], 0.], [p[2][0] - p[0][0], p[2][1] - p[0][1], 0.])[2];
        for (i, g) in green.iter_mut().enumerate() {
            let q = [(i % SIDE) as f32 / 1000. - 0.1995, (i / SIDE) as f32 / 1000. - 0.1995];
            let part = |a: usize, b: usize| ((p[a][0] - q[0]) * (p[b][1] - q[1]) - (p[a][1] - q[1]) * (p[b][0] - q[0])) / whole;
            let h = [part(1, 2), part(2, 0), part(0, 1)];
            if h.iter().any(|h| *h < 0.) { continue }
            let at = |k: usize| (0..3).map(|c| uv[t * 3 + c][k] * h[c]).sum::<f32>();
            *g = (px[((1. - at(1)) * n as f32) as usize * n + (at(0) * n as f32) as usize][1] as f32 / 255.).powf(2.2);
        }
    }
    let mut sorted = green.clone();
    sorted.sort_by(f32::total_cmp);
    let mut dark: Vec<bool> = green.iter().map(|g| *g < sorted[SIDE * SIDE / 2] * 0.6).collect();
    let (mut moles, mut widest) = (0, 0);
    for i in 0..SIDE * SIDE {
        if !dark[i] { continue }
        let (mut todo, mut lo, mut hi) = (vec![i], [SIDE; 2], [0; 2]);
        while let Some(k) = todo.pop() {
            if !std::mem::take(&mut dark[k]) { continue }
            let at = [k % SIDE, k / SIDE];
            (0..2).for_each(|c| (lo[c], hi[c]) = (lo[c].min(at[c]), hi[c].max(at[c])));
            if at[0] > 0 { todo.push(k - 1) }
            if at[0] + 1 < SIDE { todo.push(k + 1) }
            if at[1] > 0 { todo.push(k - SIDE) }
            if at[1] + 1 < SIDE { todo.push(k + SIDE) }
        }
        (moles, widest) = (moles + 1, widest.max(hi[0] - lo[0] + 1).max(hi[1] - lo[1] + 1));
    }
    assert!(moles > 0 && moles < 40, "{moles} dark places on 40 by 40 cm");
    assert!(widest <= 8, "a dark place {widest} mm wide");
}

const PAINTED: &str = "a = Asset('SM_T')\na.box((.4, .3, .2), mat='Wood', bev=.01)\na.lathe([(.05, 0), (.05, .3), (0, .3)], 'Steel', at=(0, 0, .1))\na.texture(mats={'Wood': tex.like('wood', color='COLOR'), 'Steel': 'steel'}, size=128, out='both', lightmap=True).done()";

#[test]
fn the_file_holds_its_pictures_and_tangents() {
    let b = built(&PAINTED.replace("COLOR", "#8a6040"));
    let glb = &b.glb;
    let n = u32::from_le_bytes(glb[12..16].try_into().unwrap()) as usize;
    let doc: Value = serde_json::from_slice(&glb[20..20 + n]).unwrap();
    let at = &doc["meshes"][0]["primitives"][0]["attributes"];
    assert!(at["TANGENT"].is_u64() && at["TEXCOORD_1"].is_u64() && at["COLOR_0"].is_null(), "{at}");
    let m = &doc["materials"][0];
    assert_eq!((m["name"].as_str(), doc["materials"].as_array().unwrap().len(), doc["images"].as_array().unwrap().len()), (Some("M_T"), 1, 4), "colour, normal, shine and which fine tile lies where");
    assert_eq!(m["occlusionTexture"]["index"], m["pbrMetallicRoughness"]["metallicRoughnessTexture"]["index"]);
    assert_eq!(relay_art::tex::check::sizes(glb).iter().map(|s| (s.1, s.2)).collect::<Vec<_>>(), [(128, 128), (128, 128), (128, 128), (32, 32)]);
    assert_eq!(built(&PAINTED.replace("COLOR", "#8a6040")).glb, *glb, "same recipe, other bytes");
}

#[test]
fn another_colour_paints_again_and_bakes_nothing() {
    let e = Engine::default();
    let one = e.build("t.star", &PAINTED.replace("COLOR", "#8a6040"), &[]).unwrap().1[0].built.finished.maps.clone().unwrap();
    let two = e.build("t.star", &PAINTED.replace("COLOR", "#406080"), &[]).unwrap().1[0].built.finished.maps.clone().unwrap();
    assert!(one.said.uv_ms > 0. && two.said.uv_ms == 0., "{:?}", two.said);
    assert_eq!(one.get(Kind::Normal), two.get(Kind::Normal));
    assert_ne!(one.get(Kind::Color), two.get(Kind::Color));
    // And as if made from nothing.
    assert_eq!(built(&PAINTED.replace("COLOR", "#406080")).finished.maps.as_ref().unwrap().get(Kind::Color), two.get(Kind::Color));
}

#[test]
fn a_painting_from_kept_noise_is_the_painting_from_nothing() {
    // Each colour after the first paints from the noise the one before worked out; every file has
    // to be the bytes a fresh engine writes for it, maps and all.
    let e = Engine::default();
    for c in ["#8a6040", "#406080", "#a03020", "#8a6040"] {
        let src = PAINTED.replace("COLOR", c);
        let kept = e.build("t.star", &src, &[]).unwrap().1[0].built.clone();
        let fresh = built(&src);
        assert_eq!(kept.glb, fresh.glb, "{c}");
        let (k, f) = (kept.finished.maps.as_ref().unwrap(), fresh.finished.maps.as_ref().unwrap());
        for kind in [Kind::Color, Kind::Normal, Kind::Orm] {
            assert_eq!(k.get(kind), f.get(kind), "{c} {kind:?}");
        }
    }
}

#[test]
fn a_tile_meets_itself() {
    let (r, ..) = Engine::default().build("t.star", "brick = tex.noise('bricks', .1)\ntex.tile('T_Wall', [tex.like('stone'), tex.layer(color='#803020', height=brick.step(.004, .012) * .004)], size=256, metres=.6)\ntex.tile('T_Cloth', tex.like('cloth', weave='twill'), size=256, metres=.05)\nfor n in ['marble', 'wood', 'granite', 'steel', 'plaster', 'brick']:\n    tex.tile('T_' + n, n, size=256, metres=.6)\ntex.tile('T_Own', tex.layer(color=tex.ramp(tex.noise('fbm', .2, rough=.7, warp=.5), ['#202020', '#d0c0a0']), height=tex.noise('grit', .02) * .001), size=256, metres=.3)", &[]).unwrap();
    for t in &r.tiles {
        let maps = relay_art::tex::tile(t);
        for k in [Kind::Color, Kind::Normal, Kind::Orm] {
            let (n, p) = pixels(maps.get(k).unwrap()).unwrap();
            let apart = |a: usize, b: usize, down: bool| -> f64 { (0..n).map(|i| { let at = |x: usize| if down { p[x * n + i] } else { p[i * n + x] }; (0..3).map(|c| (at(a)[c] as f64 - at(b)[c] as f64).abs()).sum::<f64>() }).sum::<f64>() / n as f64 };
            for down in [false, true] {
                let inside = (0..n - 1).map(|x| apart(x, x + 1, down)).fold(0., f64::max);
                assert!(apart(n - 1, 0, down) <= inside * 1.05 + 1., "{} {k:?}: {} against {inside} inside", t.name, apart(n - 1, 0, down));
            }
        }
    }
}

#[test]
fn what_is_wrong_is_said() {
    let of = |s: &str| -> Vec<String> { let b = built(s); relay_art::check::check(&b, None, &Default::default()).findings.iter().map(|f| f.check.to_string()).collect() };
    let has = |v: &[String], c: &str| v.iter().any(|x| x == c);
    let black = of("a = Asset('SM_T')\na.box((.4, .3, .2), mat='A')\na.box((.1, .1, .1), at=(1, 0, 0), mat='B')\na.texture(mats={'A': tex.layer(color='#020202')}, size=64).done()");
    assert!(has(&black, "black") && has(&black, "unpainted"), "{black:?}");
    // Two pipes wrapped the same way share one place of the picture.
    let kept = of("a = Asset('SM_T')\nfor x in (0, 1):\n    a.lathe([(.1, 0), (.1, .3)], 'A', at=(x, 0, 0), uv='wrap', offset=False)\na.texture(mats={'A': 'steel'}, uv='keep', size=64).done()");
    assert!(has(&kept, "uv_overlap") && has(&kept, "texels"), "{kept:?}");
    let e = Engine::default().build("t.star", "a = Asset('SM_T')\na.box((3, 3, 3), mat='A')\na.texture(mats={'A': 'steel'}, uv='keep').done()", &[]).map(|_| ()).unwrap_err();
    assert!(e.to_string().contains("outside the picture"), "{e}");
    for (s, want) in [
        ("tex.like('steal')", "did you mean \"steel\""),
        ("tex.layer(colour='#fff')", "did you mean `color`"),
        ("tex.layer(color='redd')", "#8a6b4f"),
        ("tex.layer(height=2)", "in metres"),
        ("tex.noise('fbn', .1)", "did you mean \"fbm\""),
        ("tex.stamp((0, 0, 0), .1, 'sheild')", "did you mean \"shield\""),
        ("1 - tex.edge()", "field"),
        ("tex.like('stone', kind='granit')", "granite"),
        ("tex.like('steel', kind='oak')", "polished, plate"),
        ("tex.like('brass', kind='oak')", "stone and wood"),
        ("tex.noise('fbm', .1, rough=2)", ".75 stone"),
        ("Asset('SM_A').texture(mats={'A': 'steel'}, size=1000)", "512 or 1024"),
    ] {
        let e = relay_art::eval("t.star", s).unwrap_err().to_string();
        assert!(e.contains(want), "{s}: {e}");
    }
    let r = relay_art::eval("t.star", "a = Asset('SM_T')\na.box((1, 1, 1), mat='Steel')\na.texture(mats={'Stel': 'steel', 'Steel': 'steel'}).done()").unwrap();
    assert!(r.warnings[0].fix.contains("Steel"), "{:?}", r.warnings);
}

#[test]
fn the_calls_show_and_write_pictures() {
    let recipe = format!("{}\ntex.tile('T_Rock', 'stone', size=64)", PAINTED.replace("COLOR", "#8a6040"));
    let d = root("calls", &recipe);
    let s = Service::new(Engine::default());
    let v = ask(&s, &d, json!({"op": "build"}));
    assert!(v["assets"][0]["texture"]["coverage"].as_f64().unwrap() > 0.3 && v["tiles"][0]["tile"] == "T_Rock", "{v}");
    for (asset, show) in [("SM_T", Value::Null), ("SM_T", json!("uv")), ("SM_T", json!("maps")), ("SM_T", json!("rough")), ("SM_T", json!("checker")), ("T_Rock", Value::Null)] {
        let v = ask(&s, &d, json!({"op": "view", "asset": asset, "overlay": show, "size": 128}));
        assert!(v["ok"] == true && d.join(v["path"].as_str().unwrap()).exists(), "{asset} {show}: {v}");
    }
    assert!(ask(&s, &d, json!({"op": "view", "asset": "SM_T", "overlay": "glow"}))["error"]["message"].as_str().unwrap().contains("no glow"));
    let v = ask(&s, &d, json!({"op": "export", "dir": "out"}));
    assert_eq!(v["ok"], true, "{v}");
    for f in ["T_T_BC.png", "T_T_N.png", "T_T_ORM.png", "T_Rock_BC.png", "T_Rock_N.png", "SM_T.glb"] {
        assert!(d.join("out").join(f).exists(), "{f}: {v}");
    }
    // Beside the model green points down, as Unreal has it; in the .glb up.
    let beside = pixels(&std::fs::read(d.join("out/T_T_N.png")).unwrap()).unwrap().1;
    let inside = built(&PAINTED.replace("COLOR", "#8a6040")).finished.maps.as_ref().unwrap().get(Kind::Normal).map(|b| pixels(b).unwrap().1).unwrap();
    assert!(beside.iter().zip(&inside).all(|(a, b)| a[0] == b[0] && a[1] == 255 - b[1] && a[2] == b[2]));
    let m: Value = serde_json::from_slice(&std::fs::read(d.join("out/manifest.json")).unwrap()).unwrap();
    assert_eq!(m["textures"]["T_Rock"]["size"], 64);
}

#[test]
fn pictures_are_packed_for_the_card_when_asked() {
    let with = |out: &str| format!("{}\ntex.tile('T_Rock', 'stone', size=64, out='{out}')", PAINTED.replace("COLOR", "#8a6040").replace("'both'", &format!("'{out}'")));
    let mut normals = Vec::new();
    for (out, end) in [("dds", "dds"), ("png16", "png")] {
        let d = root(out, &with(out));
        let s = Service::new(Engine::default());
        let v = ask(&s, &d, json!({"op": "export", "dir": "out"}));
        assert_eq!(v["ok"], true, "{v}");
        let read = |f: &str| std::fs::read(d.join(format!("out/{f}.{end}"))).unwrap_or_else(|_| panic!("{f}.{end}: {v}"));
        for (f, side, format) in [("T_T_BC", 128u32, 99u32), ("T_T_N", 128, 83), ("T_T_ORM", 128, 98), ("T_Rock_BC", 64, 99), ("T_Rock_N", 64, 83)] {
            let b = read(f);
            if out == "dds" {
                let word = |i: usize| u32::from_le_bytes(b[i * 4..][..4].try_into().unwrap());
                assert_eq!((&b[..4], word(3), word(7), word(32)), (&b"DDS "[..], side, side.ilog2() + 1, format), "{f}");
            } else {
                assert_eq!(b[24], if f.ends_with("_N") { 16 } else { 8 }, "{f}: bits a channel");
            }
        }
        // None of them in the model's own file.
        assert!(std::fs::metadata(d.join("out/SM_T.glb")).unwrap().len() < 100_000);
        if out == "png16" {
            normals = pixels(&read("T_T_N")).unwrap().1;
        }
        // To look at, they are there all the same.
        let v = ask(&s, &d, json!({"op": "view", "asset": "SM_T", "overlay": "maps", "size": 128}));
        assert_eq!(v["ok"], true, "{v}");
    }
    // In 16 bits it is the same normal map as in 8, green down too.
    let eight = built(&PAINTED.replace("COLOR", "#8a6040")).finished.maps.as_ref().unwrap().get(Kind::Normal).map(|b| pixels(b).unwrap().1).unwrap();
    assert!(normals.iter().zip(&eight).all(|(a, b)| a[0].abs_diff(b[0]) < 2 && a[1].abs_diff(255 - b[1]) < 2 && a[2].abs_diff(b[2]) < 2));
}

#[test]
fn a_figure_is_painted_and_keeps_its_bones() {
    let d = root("figure", "f = Figure('SK_T')\nf.skeleton('biped')\nf.cap('pelvis', 'spine_03', .12, mat='Shirt')\nf.cap('neck_01', 'head', .07, mat='Skin')\nf.grow(tris=600)\nf.texture(mats={'Shirt': 'cloth', 'Skin': 'skin'}, size=128, light=True)\nf.done(lods=[.5])");
    let s = Service::new(Engine::default());
    let v = ask(&s, &d, json!({"op": "build"}));
    let f = &v["figures"][0];
    assert!(f["materials"] == json!(["M_T"]) && f["texture"]["missed"].as_f64().is_some_and(|m| m < 0.05), "{v}");
    let v = ask(&s, &d, json!({"op": "view", "asset": "SK_T", "size": 128}));
    assert_eq!(v["ok"], true, "{v}");
    let v = ask(&s, &d, json!({"op": "export", "dir": "out"}));
    let glb = std::fs::read(d.join("out/SK_T.glb")).unwrap_or_else(|e| panic!("{e}: {v}"));
    assert_eq!(relay_art::tex::check::sizes(&glb).len(), 4);
    let back = relay_art::rig::Figure::read(&glb, "SK_T").unwrap();
    assert!(back.joints.len() > 20 && back.mesh.faces() > 100);
}

#[test]
fn what_the_spec_shows_works() {
    let text = relay_art::spec::topic("textures").unwrap();
    let from = text.find("a.texture({\"Blade\"").unwrap();
    let example = &text[from..from + text[from..].find(".done()").unwrap() + 7];
    built(&format!("a = Asset('SM_X')\na.box((.01, .04, .8), at=(0, 0, .5), mat='Blade')\na.box((.03, .04, .2), at=(0, 0, .05), mat='Grip')\n{}", example.replace("1024", "128")));
    let from = text.find("n = tex.noise\n").unwrap();
    let bell = &text[from..from + text[from..].find("\n]\n").unwrap() + 3];
    built(&format!("{bell}\na = Asset('SM_Y')\na.lathe([(0, 0), (.1, 0), (.06, .12), (0, .14)], 'Bell')\na.texture({{'Bell': old_bell}}, size=128).done()"));
    // Every ready material and pattern it names is there.
    for (from, to, make) in [("  steel iron", "(stone", "tex.like('NAME')"), ("    smooth fbm", " (run", "tex.noise('NAME', .01)")] {
        let list = &text[text.find(from).unwrap()..];
        for name in list[..list.find(to).unwrap()].split(|c: char| !c.is_alphabetic()).filter(|w| w.len() > 3 && !["under", "steel\"", "along", "each", "part", "grain"].contains(w)) {
            relay_art::eval("t.star", &make.replace("NAME", name)).unwrap_or_else(|e| panic!("{name}: {e}"));
        }
    }
}

#[test]
fn broken_pieces_and_sparser_versions_wear_the_same_pictures() {
    let b = built("a = Asset('SM_P')\na.add(solid.box((.4, .3, .3), bev = .02).cut(solid.cyl(.05, 1, rot = (0, 90, 0))), 'Pine', inside = 'Cut')\na.texture({'Pine': 'wood', 'Cut': tex.like('wood', color = '#d8b98a')}, size = 256).done(lods = [.5], shatter = shatter(4))\n");
    let whole = &b.finished.mesh;
    let uv = whole.v2s("uv").unwrap();
    // Where a point on the whole lies in the pictures.
    let place = |p: V3, n: V3| -> Option<[f32; 2]> {
        (0..whole.faces()).filter(|&f| dot(unit(whole.face_normal_raw(f)), n) > 0.999).find_map(|f| {
            let [a, b, c] = [0, 1, 2].map(|k| whole.positions[whole.face_verts(f)[k] as usize]);
            let m = whole.face_normal_raw(f);
            let sub = relay_mesh::math::sub;
            if dot(sub(p, a), unit(m)).abs() > 1e-4 {
                return None;
            }
            let w = [(b, c), (c, a), (a, b)].map(|(x, y)| dot(cross(sub(y, x), sub(p, x)), m));
            let all: f32 = w.iter().sum();
            let w = w.map(|x| x / all);
            w.iter().all(|x| *x > -1e-3).then(|| std::array::from_fn(|i| (0..3).map(|k| uv[f * 3 + k][i] * w[k]).sum()))
        })
    };
    assert_eq!(b.pieces.len(), 4);
    let mut seen = 0;
    for (piece, at) in &b.pieces {
        let (m, mats) = (&piece.finished.mesh, &piece.finished.mats);
        assert_eq!(mats, &["M_P", "Fracture"]);
        assert!(m.rgba8s("color").unwrap().iter().all(|c| *c == [255; 4]), "shade is in the pictures already");
        let (own, slot) = (m.v2s("uv").unwrap(), m.u32s("mat").unwrap());
        for f in (0..m.faces()).filter(|&f| slot[f] == 0) {
            let n = m.face_normal_raw(f);
            if dot(n, n) < 1e-12 {
                continue;
            }
            let mid = mul((0..3).fold([0.; 3], |s, k| add(s, m.positions[m.face_verts(f)[k] as usize])), 1. / 3.);
            let has: [f32; 2] = std::array::from_fn(|i| (0..3).map(|k| own[f * 3 + k][i]).sum::<f32>() / 3.);
            let Some(want) = place(add(mid, *at), unit(n)) else { panic!("{} has a painted face that is not on the whole", piece.finished.name) };
            assert!((0..2).all(|i| (has[i] - want[i]).abs() < 0.004), "{}: {has:?} and not {want:?}", piece.finished.name);
            seen += 1;
        }
    }
    assert!(seen > 40, "{seen}");
    assert!(relay_art::gltf::read_glb(&b.lods[0].1).unwrap().v2s("uv").is_some());
}

#[test]
fn a_painted_piece_is_not_measured_in_metres() {
    let d = root("texel", "a = Asset('SM_P')\na.box((.4, .3, .3), mat='Pine')\na.box((.1, .1, .2), at=(0, 0, .25), mat='Glass', uvscale=9)\na.texture({'Pine': 'wood'}, size=128).done(shatter=shatter(3))\n");
    let s = Service::new(Engine::default());
    let texels = |v: &Value| -> Vec<String> {
        v["assets"].as_array().unwrap_or_else(|| panic!("{v}")).iter().flat_map(|a| a["findings"].as_array().into_iter().flatten()).filter(|f| f["check"] == "texel").map(|f| f["message"].as_str().unwrap().to_string()).collect()
    };
    let v = ask(&s, &d, json!({"op": "build"}));
    assert_eq!(v["assets"].as_array().unwrap().len(), 4, "{v}");
    // What is not painted still is, on the whole and on its pieces.
    let found = texels(&v);
    assert!(found.len() >= 2 && found.iter().all(|m| m.starts_with("Glass")), "{found:?}");
    // The same of the file it is written to, which holds its pictures.
    ask(&s, &d, json!({"op": "export", "dir": "out"}));
    let v = ask(&s, &d, json!({"op": "check", "path": "out/SM_P.glb"}));
    let found = texels(&v);
    assert!(found.len() == 1 && found[0].starts_with("Glass"), "{v}");
}

const SETS: &str = "a = Asset('SM_T')\na.box((.4, .3, .2), mat='Wall', bev=.01)\na.box((.1, .1, .3), at=(0, 0, .2), mat='Trim', bev=.01)\na.box((.1, .1, .1), at=(0, .1, .2), mat='Glass')\na.texture(mats={'Wall': tex.layer(color='#c02020'), 'Trim': tex.layer(color='#2020c0')}, sets={'Trim': {'mats': ['Trim'], 'size': 128}}, size=256, light=True, out='both').done(lods=[.5], shatter=shatter(3))";

#[test]
fn a_model_wears_several_sets() {
    let b = Engine::default().build("t.star", SETS, &[]).unwrap().1[0].built.clone();
    let f = &b.finished;
    assert_eq!(f.mats, ["M_T", "M_T_Trim", "Glass"]);
    let maps = f.maps.as_ref().unwrap();
    assert_eq!((maps.size, maps.others.len(), maps.others[0].size), (256, 1, 128));
    assert_eq!((&maps.said.unpainted[..], maps.others[0].said.unpainted.len()), (&["Glass".to_string()][..], 0));
    // Each face reads its own colour from its own picture.
    let (uv, slot) = (f.mesh.v2s("uv").unwrap(), f.mesh.u32s("mat").unwrap());
    let mut seen = [0; 2];
    for t in (0..f.mesh.faces()).filter(|t| slot[*t] < 2) {
        let s = slot[t] as usize;
        let (n, p) = pixels(maps.of(&f.mats[s]).unwrap().get(Kind::Color).unwrap()).unwrap();
        let u: [f32; 2] = std::array::from_fn(|k| (0..3).map(|c| uv[t * 3 + c][k]).sum::<f32>() / 3.);
        let c = p[((1. - u[1]) * n as f32) as usize * n + (u[0] * n as f32) as usize];
        assert!(if s == 0 { c[0] > 180 && c[2] < 60 } else { c[2] > 180 && c[0] < 60 }, "face {t} of set {s}: {c:?}");
        seen[s] += 1;
    }
    assert!(seen.iter().all(|n| *n >= 12), "{seen:?}");
    // In the file, each material with its three pictures.
    let doc = |glb: &[u8]| -> Value { let n = u32::from_le_bytes(glb[12..16].try_into().unwrap()) as usize; serde_json::from_slice(&glb[20..20 + n]).unwrap() };
    let d = doc(&b.glb);
    let picture = |m: usize, of: &str| d["images"][d["textures"][d["materials"][m][of]["index"].as_u64().unwrap() as usize]["source"].as_u64().unwrap() as usize]["name"].clone();
    assert_eq!((picture(0, "normalTexture"), picture(1, "normalTexture")), (json!("T_T_N"), json!("T_T_Trim_N")));
    assert_eq!(relay_art::tex::check::sizes(&b.glb).iter().map(|s| s.1).collect::<Vec<_>>(), [256, 256, 256, 128, 128, 128]);
    // Sparser versions and broken pieces by the same names.
    let names = |glb: &[u8]| doc(glb)["materials"].as_array().unwrap().iter().map(|m| m["name"].as_str().unwrap().to_string()).collect::<Vec<_>>();
    assert_eq!(names(&b.lods[0].1), ["M_T", "M_T_Trim", "Glass"]);
    assert_eq!(names(&b.pieces[0].0.glb), ["M_T", "M_T_Trim", "Glass", "Fracture"]);

    // Beside the model, in views and in a render.
    let d = root("sets", SETS);
    let s = Service::new(Engine::default());
    let v = ask(&s, &d, json!({"op": "export", "dir": "out"}));
    for n in ["T_T_BC.png", "T_T_Trim_ORM.png", "T_T_Trim_N.png"] {
        assert!(d.join("out").join(n).exists(), "{n}: {v}");
    }
    for (show, panes) in [("uv", 2), ("maps", 6), ("rough", 2)] {
        let v = ask(&s, &d, json!({"op": "view", "asset": "SM_T", "overlay": show, "size": 256}));
        assert_eq!(v["panes"].as_array().unwrap().len(), panes, "{v}");
    }
    assert_eq!(ask(&s, &d, json!({"op": "view", "asset": "SM_T", "size": 128}))["ok"], true);
    let v = s.handle(&json!({"op": "render", "root": &*d, "path": "t.star", "of": "SM_T", "camera": "front", "light": "none", "env": "#ffffff", "size": 64, "samples": 8}));
    let (n, p) = pixels(&std::fs::read(d.join(v["path"].as_str().unwrap_or_else(|| panic!("{v}")))).unwrap()).unwrap();
    assert!(p.iter().any(|c| c[0] > 120 && c[2] < 60) && p.iter().any(|c| c[2] > 120 && c[0] < 60), "{n}: both colours are drawn");
    let v = ask(&s, &d, json!({"op": "build"}));
    assert_eq!((v["assets"][0]["texture"]["sets"]["M_T_Trim"]["size"].as_u64(), v["assets"][0]["texture"]["memory_mb_all"].as_f64()), (Some(128), Some(0.4)), "{v}");
}

#[test]
fn a_set_that_cannot_be_is_said() {
    let of = |sets: &str| -> String { format!("{}", Engine::default().build("t.star", &format!("a = Asset('SM_T')\na.box((1, 1, 1), mat='Wall')\na.texture(mats={{'Wall': 'steel', 'Trim': 'wood'}}, size=64, sets={sets}).done()"), &[]).map(|_| ()).unwrap_err()) };
    for (sets, want) in [
        ("{'Head': ['Wal']}", "did you mean \"Wall\"?"),
        ("{'Head': ['Trim']}", "no part of SM_T is of those"),
        ("{'A': ['Wall'], 'B': 'Wall'}", "a material is in one"),
        ("{'A b': ['Wall']}", "letters, digits and _"),
        ("{'A': {'mats': ['Wall'], 'size': 100}}", "power of two"),
        ("{'A': {'mats': ['Wall'], 'side': 64}}", "no `side`"),
    ] {
        let e = of(sets);
        assert!(e.contains(want), "{sets}: {e}");
    }
    // All of it in sets: no material is left with nothing.
    let b = built("a = Asset('SM_T')\na.box((1, 1, 1), mat='Wall')\na.texture(mats={'Wall': 'steel'}, size=64, sets={'Body': 'Wall'}).done()");
    assert_eq!(b.finished.mats, ["M_T_Body"]);
}

#[test]
fn a_plate_full_of_holes_is_one_piece() {
    // Slit from hole to hole to lie flat, both sides of every slit on one another: that is not lying over itself.
    let b = built("a = Asset('SM_T')\na.add(solid.grille(.098, .088, .0075, .0016, .002, how='round'), 'S')\na.texture({'S': [tex.layer(color='#808080')]}, size=512)\na.done()");
    let m = &b.finished.mesh;
    let uv = m.v2s("uv").unwrap();
    // The triangles of its front, joined over the edges whose two sides lie at one place of the picture.
    let front: Vec<usize> = (0..m.faces()).filter(|f| m.face_normal(*f)[2] > 0.99).collect();
    let mut owner: Vec<usize> = (0..front.len()).collect();
    fn top(o: &[usize], mut x: usize) -> usize { while o[x] != x { x = o[x] } x }
    let mut seen = std::collections::HashMap::new();
    for (i, f) in front.iter().enumerate() {
        for k in 0..3 {
            let end = |k: usize| { let c = f * 3 + k % 3; (m.corner_verts[c], uv[c].map(|x| (x * 1e5).round() as i32)) };
            let (a, b) = (end(k), end(k + 1));
            if let Some(j) = seen.insert((a.min(b), a.max(b)), i) { let (x, y) = (top(&owner, i), top(&owner, j)); owner[x.max(y)] = x.min(y) }
        }
    }
    let pieces = (0..front.len()).filter(|i| owner[*i] == *i).count();
    assert!(front.len() > 1000 && pieces == 1, "{pieces} pieces of {} triangles", front.len());
}

#[test]
fn a_flat_plate_reads_flat_however_thin_its_triangles_are() {
    // From hole to hole they are a tenth of a pixel high: what is read beside one is read there, not at its far end.
    let b = built("a = Asset('SM_T')\na.add(solid.grille(.098, .088, .0075, .0016, .002, how='round'), 'S')\na.add(solid.box((.02, .02, .01), at=(.08, 0, .005), bev=.002).dents(.01, .0004), 'S')\na.texture({'S': [tex.layer(color='#808080')]}, size=1024)\na.done()");
    let m = &b.finished.mesh;
    let front = |f: usize| m.face_normal(f)[2] > 0.99 && m.face_verts(f).iter().all(|v| m.positions[*v as usize][0] < 0.055);
    let mut rim: Vec<V3> = (0..m.faces()).filter(|f| front(*f)).flat_map(|f| m.face_verts(f).to_vec()).map(|v| m.positions[v as usize]).collect();
    rim.sort_by(|a, b| a[0].total_cmp(&b[0]).then(a[1].total_cmp(&b[1])));
    rim.dedup();
    let (mut seen, mut lean) = (0, 0);
    for (p, face, way) in read_normals(&b) {
        if face[2] < 0.99 || p[0] > 0.055 || rim.iter().any(|r| (r[0] - p[0]).hypot(r[1] - p[1]) < 5e-4) { continue }
        seen += 1;
        lean += usize::from(way[2] < 0.99);
    }
    assert!(seen > 500 && lean == 0, "{lean} of {seen} lean");
}
