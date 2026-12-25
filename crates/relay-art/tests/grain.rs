//! The fine tiles over a painted set: what the last millimetre of oak, cloth and skin is made of. They
//! are the same everywhere, meet themselves, say what lies where in the set's own picture, run along the
//! grain, and are gone from afar.

mod room;

use relay_art::engine::{Built, Engine};
use relay_art::service::Service;
use relay_art::tex::grain;
use relay_art::tex::{Kind, Maps};
use relay_mesh::math::{add, dot, mul, sub, unit, V3};
use room::Room;
use serde_json::{json, Value};
use std::collections::BTreeMap;
use std::sync::Arc;

fn built(source: &str) -> Arc<Built> {
    let (r, o, _) = Engine::default().build("t.star", source, &[]).unwrap_or_else(|e| panic!("{e}"));
    assert!(r.warnings.is_empty(), "{:?}", r.warnings);
    o[0].built.clone()
}

fn refused(source: &str) -> String {
    Engine::default().build("t.star", source, &[]).map(|_| ()).expect_err("it was built").to_string()
}

/// The tiles a set names, most of it first.
fn named(maps: &Maps) -> Vec<&'static str> {
    let mut n = [0u64; 64];
    for p in grain::pixels(maps.get(Kind::Grain).unwrap()).unwrap().1 {
        n[(p[0] & 63) as usize] += p[3] as u64;
        n[(p[1] & 63) as usize] += 255 - p[3] as u64;
    }
    let mut on: Vec<usize> = (1..64).filter(|i| n[*i] > 255 * 8).collect();
    on.sort_by_key(|i| std::cmp::Reverse(n[*i]));
    on.iter().map(|i| grain::names()[i - 1]).collect()
}

#[test]
fn a_tile_meets_itself_and_adds_nothing_on_the_whole() {
    let side = grain::SIDE;
    for (i, name) in grain::names().iter().enumerate().filter(|(_, n)| **n != "none") {
        let (n, px) = grain::pixels(&grain::tile_png(i as u8 + 1).unwrap()).unwrap();
        assert!(n == side && grain::number(name) == Some(i as u8 + 1), "{name}");
        for c in 0..4 {
            let mean = px.iter().map(|p| p[c] as f64).sum::<f64>() / px.len() as f64;
            assert!((mean - 128.).abs() < 1.2, "{name}: {mean} in {c}, so it changes what it lies on from afar");
        }
        // Over its edge neighbours differ no more than the most any two rows inside do.
        let step = |a: usize, down: bool| (0..side).map(|k| {
            let (p, q) = if down { (px[a * side + k], px[(a + 1) % side * side + k]) } else { (px[k * side + a], px[k * side + (a + 1) % side]) };
            (0..4).map(|c| p[c].abs_diff(q[c]) as u32).sum::<u32>()
        }).sum::<u32>();
        for down in [false, true] {
            let most = (0..side - 1).map(|a| step(a, down)).max().unwrap();
            assert!(step(side - 1, down) <= most + most / 6, "{name} shows its edge: {} beside {most}", step(side - 1, down));
        }
    }
}

#[test]
fn tiles_and_sets_are_the_same_bytes_however_many_draw_them() {
    let on = |n: usize| rayon::ThreadPoolBuilder::new().num_threads(n).build().unwrap().install(|| {
        let set = built("a = Asset('SM_T')\na.box((.3, .2, .1), mat='A', bev=.004)\na.texture(mats={'A': tex.like('iron', rust=.6)}, size=256).done()");
        let maps = set.finished.maps.as_ref().unwrap();
        (["oak", "knit", "rust", "skin"].map(|t| grain::anew(grain::number(t).unwrap()).unwrap()), maps.get(Kind::Grain).unwrap().clone())
    });
    assert!(on(1) == on(4));
}

#[test]
fn coats_bring_their_own_and_words_choose_another() {
    let of = |mat: &str, more: &str| built(&format!("a = Asset('SM_T')\na.box((.3, .2, .1), mat='A', bev=.004)\na.texture(mats={{'A': {mat}}}, size=512{more}).done()"));
    let seen = |mat: &str| named(of(mat, "").finished.maps.as_ref().unwrap());
    assert_eq!(seen("tex.like('leather')")[0], "leather");
    assert_eq!(seen("tex.like('cloth', weave='denim')")[0], "denim");
    let iron = seen("tex.like('iron', rust=.7, age=.6)");
    assert!(iron.contains(&"rust") && iron.contains(&"forged"), "{iron:?}");
    assert!(!seen("tex.like('iron', rust=0, dirt=0)").contains(&"rust"));
    // A brush leaves its hairs on a plank; a steel case was sprayed.
    let (plank, case) = (seen("tex.like('paint', under='wood')"), seen("tex.like('paint', under='steel')"));
    assert!(plank.contains(&"paint") && !plank.contains(&"sprayed") && case[0] == "sprayed" && !case.contains(&"paint"), "{plank:?} {case:?}");
    // A layer of one's own names one, the same half as strong, or none; and all of it can be left out.
    assert_eq!(seen("[tex.layer(color='#444444', grain='brushed')]"), ["brushed"]);
    assert!(of("[tex.layer(color='#444444')]", "").finished.maps.as_ref().unwrap().get(Kind::Grain).is_none(), "nothing asked for one");
    let (whole, half) = (of("tex.like('leather')", ""), of("tex.like('leather')", ", grain=.5"));
    let strength = |b: &Built| b.finished.maps.as_ref().unwrap().grain.unwrap()[1];
    assert!((strength(&half) / strength(&whole) - 0.5).abs() < 1e-3);
    // And what it takes on the card is reckoned: a quarter of a byte for each of the set's pixels.
    let mb = |b: &Built| b.finished.maps.as_ref().unwrap().said.memory_mb;
    assert!((mb(&whole) - 1.1).abs() < 0.01 && (mb(&of("tex.like('leather')", ", grain=False")) - 1.).abs() < 0.01, "{}", mb(&whole));
    assert!(of("tex.like('leather')", ", grain=False").finished.maps.as_ref().unwrap().get(Kind::Grain).is_none());

    let e = refused("a = Asset('SM_T')\na.box((.3, .2, .1), mat='A')\na.texture(mats={'A': [tex.layer(color='#444444', grain='okk')]}).done()");
    assert!(e.contains("t.star:3:") && e.contains("did you mean \"oak\""), "{e}");
    let e = refused("a = Asset('SM_T')\na.box((.3, .2, .1), mat='A')\na.texture(mats={'A': tex.like('wood', kind='oak')}, grain=9).done()");
    assert!(e.contains("t.star:3:") && e.contains("grain"), "{e}");
}

#[test]
fn threads_are_as_large_on_a_small_thing_as_on_a_large_one() {
    for (wide, size, dense) in [(0.2, 512, 1), (0.7, 1024, 1), (0.5, 512, 2)] {
        let b = built(&format!("a = Asset('SM_T')\na.box(({wide}, .01, {wide}), mat='A', bev=0)\na.box((.1, .1, .1), at=(0, .3, 0), mat='B', bev=0)\na.texture(mats={{'A': tex.like('cloth'), 'B': tex.like('leather')}}, size={size}, dense={{'A': {dense}}}).done()"));
        let (maps, m) = (b.finished.maps.as_ref().unwrap(), &b.finished.mesh);
        let ((side, px), uv, all) = (grain::pixels(maps.get(Kind::Grain).unwrap()).unwrap(), m.v2s("uv").unwrap(), maps.grain.unwrap()[0]);
        for f in (0..m.faces()).filter(|f| m.face_area(*f) > 1e-3) {
            let t = [0, 1, 2].map(|c| [uv[f * 3 + c][0], 1. - uv[f * 3 + c][1]]);
            // Metres on the face for the whole picture's side, and what the tiles take it for.
            let flat = ((t[1][0] - t[0][0]) * (t[2][1] - t[0][1]) - (t[1][1] - t[0][1]) * (t[2][0] - t[0][0])).abs() / 2.;
            let own = (m.face_area(f) / flat).sqrt();
            let at = [0, 1].map(|k| ((t[0][k] + t[1][k] + t[2][k]) / 3. * side as f32) as usize);
            let p = px[at[1] * side + at[0]];
            let taken = all / (((p[0] >> 6 << 2 | p[1] >> 6) as f32 - 8.) / 4.).exp2();
            assert!((0.9..1.1).contains(&(taken / own)), "{wide} m, face {f}: laid by {taken} m a side, and it is {own}");
        }
    }
}

/// Along oak, whichever way its pieces were turned to be packed.
#[test]
fn grain_runs_along_the_wood_on_every_piece() {
    let b = built("a = Asset('SM_T')\nfor i in range(7):\n    a.box((.5 - i * .05, .06, .03), at=(0, i * .09, 0), rot=(0, i * 11, i * 24), mat='A', bev=.003)\na.texture(mats={'A': tex.like('wood', kind='oak')}, size=512).done()");
    let (m, maps) = (&b.finished.mesh, b.finished.maps.as_ref().unwrap());
    let (side, px) = grain::pixels(maps.get(Kind::Grain).unwrap()).unwrap();
    let (uv, part) = (m.v2s("uv").unwrap(), m.u32s("part").unwrap());
    // The long way of each plank: the one of its sides' that it goes farthest along.
    let mut long: BTreeMap<u32, V3> = BTreeMap::new();
    let far = |p: u32, way: V3| {
        let on = (0..m.faces()).filter(|f| part[*f] == p).flat_map(|f| m.face_verts(f)).map(|v| dot(m.positions[*v as usize], way)).fold((f32::MAX, f32::MIN), |a, x| (a.0.min(x), a.1.max(x)));
        on.1 - on.0
    };
    for (f, p) in part.iter().copied().enumerate() {
        let n = m.face_normal(f);
        if m.face_area(f) > 2e-4 && long.get(&p).is_none_or(|l| far(p, n) > far(p, *l)) { long.insert(p, n); }
    }
    let mut seen = 0;
    for f in 0..m.faces() {
        let long = long[&part[f]];
        if m.face_area(f) < 2e-4 || dot(m.face_normal(f), long).abs() > 0.5 { continue }
        let (v, t) = ([0, 1, 2].map(|c| m.positions[m.face_verts(f)[c] as usize]), [0, 1, 2].map(|c| [uv[f * 3 + c][0], 1. - uv[f * 3 + c][1]]));
        let mid = [0, 1].map(|k| ((t[0][k] + t[1][k] + t[2][k]) / 3. * side as f32) as usize);
        let turn = px[mid[1] * side + mid[0]][2] as f32 / 254. * std::f32::consts::PI;
        // That way in the picture, on the face.
        let (e, g) = ([t[1][0] - t[0][0], t[1][1] - t[0][1]], [t[2][0] - t[0][0], t[2][1] - t[0][1]]);
        let det = e[0] * g[1] - e[1] * g[0];
        let (c, s) = (turn.cos(), turn.sin());
        let way = unit(add(mul(sub(v[1], v[0]), (c * g[1] - s * g[0]) / det), mul(sub(v[2], v[0]), (s * e[0] - c * e[1]) / det)));
        assert!(dot(way, long).abs() > 0.99, "face {f} of part {}: {way:?} along {long:?}", part[f]);
        seen += 1;
    }
    assert!(seen >= 7 * 4, "{seen} faces looked at");
}

/// The middle of a face, where it looks, which way the grain runs on it, and the tile that lies there.
type Way = (V3, V3, V3, &'static str);

/// The same of each large face, in the model.
fn ways(b: &Built) -> Vec<Way> {
    let (maps, m) = (b.finished.maps.as_ref().unwrap(), &b.finished.mesh);
    let ((side, px), uv) = (grain::pixels(maps.get(Kind::Grain).unwrap()).unwrap(), m.v2s("uv").unwrap());
    (0..m.faces()).filter(|f| m.face_area(*f) > 2e-5).map(|f| {
        let (v, t) = ([0, 1, 2].map(|c| m.positions[m.face_verts(f)[c] as usize]), [0, 1, 2].map(|c| [uv[f * 3 + c][0], 1. - uv[f * 3 + c][1]]));
        let mid = [0, 1].map(|k| ((t[0][k] + t[1][k] + t[2][k]) / 3. * side as f32) as usize);
        let p = px[mid[1] * side + mid[0]];
        let turn = p[2] as f32 / 254. * std::f32::consts::PI;
        let (e, g) = ([t[1][0] - t[0][0], t[1][1] - t[0][1]], [t[2][0] - t[0][0], t[2][1] - t[0][1]]);
        let det = e[0] * g[1] - e[1] * g[0];
        let (c, s) = (turn.cos(), turn.sin());
        let way = unit(add(mul(sub(v[1], v[0]), (c * g[1] - s * g[0]) / det), mul(sub(v[2], v[0]), (s * e[0] - c * e[1]) / det)));
        (add(add(mul(v[0], 1. / 3.), mul(v[1], 1. / 3.)), mul(v[2], 1. / 3.)), m.face_normal(f), way, grain::names()[(if p[3] < 128 { p[1] } else { p[0] } & 63) as usize - 1])
    }).collect()
}

#[test]
fn metal_is_ground_each_solid_its_own_way() {
    // One part of two bars at right angles that do not touch, and a screw's head: a machine went over each by itself.
    let b = built("a = Asset('SM_T')\na.add(solid.box((.3, .02, .02)).join(solid.box((.02, .02, .2), at=(.05, .2, 0)), solid.cyl(.005, .003, at=(0, .1, 0))), 'A')\na.texture(mats={'A': tex.like('steel', kind='blued')}, size=1024).done()");
    let all = ways(&b);
    let mut seen = [0; 2];
    for (at, n, way, tile) in &all {
        // A stain in the blue has its own tile, and no direction.
        if *tile != "machined" { continue }
        let (k, long) = if at[1] < 0.05 { (0, [1., 0., 0.]) } else if at[1] > 0.15 { (1, [0., 0., 1.]) } else { continue };
        if dot(*n, long).abs() > 0.5 { continue }
        assert!(dot(*way, long).abs() > 0.97, "at {at:?} it runs {way:?}, along {long:?}");
        seen[k] += 1;
    }
    assert!(seen[0] >= 4 && seen[1] >= 4, "{seen:?}");
}

const OAK: &str = "a = Asset('SM_T')\na.box((.3, .05, .2), at=(0, 0, .1), mat='A', bev=.004)\na.texture(mats={'A': tex.like('wood', kind='oak')}, size=1024GRAIN).done()";

fn drawn(s: &Service, root: &std::path::Path, from: V3, lens: u32, more: Value) -> Vec<[u8; 3]> {
    let mut ask = json!({"op": "render", "root": root, "path": "t.star", "camera": {"from": from, "to": [0.02, -0.02, 0.1], "lens": lens}, "size": [160, 120], "samples": 48, "light": "studio", "out": "t.png"});
    more.as_object().unwrap().iter().for_each(|(k, v)| ask[k] = v.clone());
    let v = s.handle(&ask);
    assert!(v["ok"] == true, "{v}");
    let mut r = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(root.join("t.png")).unwrap())).read_info().unwrap();
    let mut buf = vec![0; r.output_buffer_size().unwrap()];
    let i = r.next_frame(&mut buf).unwrap();
    let n = i.color_type.samples();
    buf[..i.buffer_size()].chunks(n).map(|p| [p[0], p[1], p[2]]).collect()
}

#[test]
fn it_is_there_close_by_and_gone_from_afar() {
    let d = Room::new("grain-far");
    let mut at = Vec::new();
    for grain in ["", ", grain=False"] {
        std::fs::write(d.join("t.star"), OAK.replace("GRAIN", grain)).unwrap();
        let s = Service::new(Engine::default());
        at.push([drawn(&s, &d, [0.05, -0.2, 0.14], 50, json!({})), drawn(&s, &d, [0.8, -5., 1.2], 85, json!({}))]);
    }
    let apart = |a: &[[u8; 3]], b: &[[u8; 3]]| a.iter().zip(b).map(|(a, b)| (0..3).map(|c| a[c].abs_diff(b[c]) as f64).sum::<f64>() / 3.).sum::<f64>() / a.len() as f64;
    let (near, far) = (apart(&at[0][0], &at[1][0]), apart(&at[0][1], &at[1][1]));
    assert!(near > 2., "close by it changes {near} of 255");
    assert!(far < 0.35, "from 5 m it changes {far} of 255");
}

/// Brushed steel by few samples, cleaned, beside many samples left as they are: its lines are still there.
#[test]
fn cleaning_leaves_the_fine_lines_of_metal() {
    let d = Room::new("grain-clean");
    std::fs::write(d.join("t.star"), OAK.replace("GRAIN", "").replace("tex.like('wood', kind='oak')", "tex.like('steel', rust=0, dirt=0, age=0)")).unwrap();
    let s = Service::new(Engine::default());
    let look = |more: Value| {
        let px: Vec<f32> = drawn(&s, &d, [0.05, -0.2, 0.14], 50, more).iter().map(|p| p.iter().map(|x| *x as f32).sum::<f32>() / 3.).collect();
        // What a pixel is beside the four round it.
        (1..119).flat_map(|y| (1..159).map(move |x| y * 160 + x)).map(|i| px[i] - (px[i - 1] + px[i + 1] + px[i - 160] + px[i + 160]) / 4.).collect::<Vec<f32>>()
    };
    let (few, many) = (look(json!({"samples": 32})), look(json!({"samples": 400, "noise": 0.001, "denoise": false})));
    let kept = few.iter().zip(&many).map(|(a, b)| a * b).sum::<f32>() / many.iter().map(|b| b * b).sum::<f32>();
    assert!(kept > 0.5, "{kept} of the lines is left");
}

#[test]
fn a_file_carries_it_where_others_pass_it_by() {
    let d = Room::new("grain-file");
    std::fs::write(d.join("t.star"), OAK.replace("GRAIN", "")).unwrap();
    let s = Service::new(Engine::default());
    let v = s.handle(&json!({"op": "export", "root": *d, "recipe": "t.star", "dir": "out", "assets": []}));
    assert!(v["ok"] == true, "{v}");
    let glb = std::fs::read(d.join("out/SM_T.glb")).unwrap();
    let long = u32::from_le_bytes(glb[12..16].try_into().unwrap()) as usize;
    let j: Value = serde_json::from_slice(&glb[20..20 + long]).unwrap();
    let said = &j["materials"][0]["extras"]["relay_grain"];
    let image = &j["images"][j["textures"][said["texture"].as_u64().unwrap() as usize]["source"].as_u64().unwrap() as usize];
    assert_eq!(image["name"], "T_T_Grain", "{j}");
    assert!(said["library"] == grain::LIBRARY && said["strength"] == 1.0 && said["metres"].as_f64().unwrap() > 0.2, "{said}");
    // Not in any slot another tool reads.
    let mut plain = j["materials"][0].clone();
    plain.as_object_mut().unwrap().remove("extras");
    assert!(!plain.to_string().contains(&format!("\"index\":{}", said["texture"])), "{plain}");
}

#[test]
fn the_spec_names_every_one() {
    let spec = relay_art::spec::topic("textures").unwrap();
    let left: Vec<&str> = grain::names().into_iter().filter(|n| !spec.split(|c: char| !c.is_ascii_alphanumeric()).any(|w| w == *n)).collect();
    assert!(left.is_empty(), "{left:?}");
}

#[test]
fn an_engine_gets_them_as_one_array() {
    let d = Room::new("grain-array");
    let v = Service::new(Engine::default()).handle(&json!({"op": "grain", "root": *d, "dir": "tiles"}));
    assert!(v["ok"] == true, "{v}");
    let list: Value = serde_json::from_slice(&std::fs::read(d.join("tiles/grain.json")).unwrap()).unwrap();
    let many = list["tiles"].as_array().unwrap().len();
    assert!(many + 1 == grain::names().len() && list["tiles"][0]["name"] == "oak" && list["library"] == grain::LIBRARY, "{list}");
    let dds = std::fs::read(d.join("tiles").join(list["file"].as_str().unwrap())).unwrap();
    let copies: usize = (0..=grain::SIDE.trailing_zeros()).map(|k| (grain::SIDE >> k).pow(2) * 4).sum();
    assert_eq!(dds.len(), 4 + 124 + 20 + many * copies);
    assert!(&dds[..4] == b"DDS " && dds[4 + 124 + 12..][..4] == (many as u32).to_le_bytes());
    // The second tile's first pixel is where a reader looks for it.
    let (_, second) = grain::pixels(&grain::tile_png(2).unwrap()).unwrap();
    assert_eq!(dds[148 + copies..][..4], second[0]);
    let bad = Service::new(Engine::default()).handle(&json!({"op": "grain", "root": *d, "dir": "../out"}));
    assert!(bad["ok"] != true, "{bad}");
}

/// A ball is cut to be laid out, and every piece begins its tiles anew: long lines fade out there, where pores
/// and threads hide the cut. The corners of a box are corners.
#[test]
fn long_lines_fade_where_a_smooth_side_was_cut() {
    let gone = |shape: &str, tile: &str| {
        let b = built(&format!("a = Asset('SM_T')\n{shape}\na.texture(mats={{'A': [tex.layer(color='#777777', grain='{tile}')]}}, size=512).done()"));
        let px = grain::pixels(b.finished.maps.as_ref().unwrap().get(Kind::Grain).unwrap()).unwrap().1;
        px.iter().filter(|p| p[0] & 63 != 0 && p[1] & 63 == 0 && p[3] == 1).count()
    };
    let (ball, plank) = ("a.add(solid.ball(.1, seg=48), 'A')", "a.box((.4, .1, .05), mat='A', bev=0)");
    assert!(gone(ball, "oak") > 60 && gone(ball, "brushed") > 60, "{} and {}", gone(ball, "oak"), gone(ball, "brushed"));
    assert_eq!([gone(ball, "leather"), gone(ball, "linen"), gone(plank, "oak")], [0; 3]);
}
