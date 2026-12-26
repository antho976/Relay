//! Whole places: copies without number, a view put together from parts, what grows by rule, rock as
//! large as a hill, stuffs laid on by how a surface faces, a sky with weather.

use relay_art::engine::Engine;
use relay_art::render::crowd::Twin;
use relay_art::render::eye::View;
use relay_art::render::light::{Light, World};
use relay_art::render::material::Material;
use relay_art::render::scene::{Scene, Thing};
use relay_art::render::shoot::{shoot, Film, Shot};
use relay_art::render::trace::Rules;
use relay_art::service::Service;
use relay_mesh::math::{Xf, V3};
use relay_mesh::Mesh;
use room::Room;
use serde_json::json;

mod room;

/// A rough lump with a leaning top, so that no side of it is like another.
fn lump() -> Mesh {
    Mesh::from_triangles(vec![[-0.5, -0.5, 0.], [0.5, -0.4, 0.], [0.45, 0.5, 0.], [-0.4, 0.5, 0.], [0.3, 0.1, 1.2]], &[[0, 2, 1], [0, 3, 2], [0, 1, 4], [1, 2, 4], [2, 3, 4], [3, 0, 4]])
}

fn places(n: usize) -> Vec<Xf> {
    (0..n).map(|i| {
        let u = |k: f64| ((i as f64 + 0.5) * k).fract();
        Xf::at_rot([(u(0.754_877) - 0.5) * 9., (u(0.569_84) - 0.5) * 9., 0.], [u(0.31) * 20., 0., u(0.618) * 360.]).then_after(&Xf::scale([0.5 + u(0.17); 3]))
    }).collect()
}

fn taken(scene: &Scene, points: &[V3]) -> Film { looked(scene, points, 32) }

fn looked(scene: &Scene, points: &[V3], samples: u32) -> Film {
    let eye = View { tilt: 25., ..Default::default() }.fit([64, 48], points.iter().copied(), [0.; 3], 6.);
    shoot(scene, &eye, &Shot { size: [64, 48], samples, noise: 0., until: None, seed: 1, rules: Rules { depth: 6, caustics: false, clamp: 1e6, world: true, behind: [0.5; 3] }, exposure: 1., clean: false })
}

#[test]
fn copies_look_as_the_same_things_put_one_by_one() {
    let (m, floor) = (lump(), Mesh::from_triangles(vec![[-9., -9., 0.], [9., -9., 0.], [9., 9., 0.], [-9., 9., 0.]], &[[0, 1, 2], [0, 2, 3]]));
    let mats = [Material { color: [0.7, 0.4, 0.2], rough: 0.7, ..Default::default() }.ready()];
    let ground = [Material { color: [0.4; 3], rough: 1., ..Default::default() }.ready()];
    let at = places(60);
    let light = || vec![Light::sun([0.5, -1., 0.8], 3., [3.; 3])];
    let base = Thing { mesh: &floor, mats: &ground, xf: Xf::IDENTITY, seen: true, subject: false, many: &[] };
    let put = |xf: Xf, many: &'static [Twin]| Thing { mesh: &m, mats: &mats, xf, seen: true, subject: true, many };
    let mut apart = vec![base];
    apart.extend(at.iter().map(|x| put(*x, &[])));
    let one = Scene::new(&apart, light(), World::even([0.4; 3]).into(), None);
    let twins: &'static [Twin] = Box::leak(at.iter().map(Twin::of).collect::<Vec<_>>().into_boxed_slice());
    let base = Thing { mesh: &floor, mats: &ground, xf: Xf::IDENTITY, seen: true, subject: false, many: &[] };
    let many = Scene::new(&[base, put(Xf::IDENTITY, twins)], light(), World::even([0.4; 3]).into(), None);
    let points: Vec<V3> = at.iter().flat_map(|x| m.positions.iter().map(|p| x.point(*p))).collect();
    let (a, b) = (taken(&one, &points), taken(&many, &points));
    let far = a.light.iter().zip(&b.light).map(|(a, b)| (0..3).map(|k| (a[k] - b[k]).abs()).fold(0., f32::max)).collect::<Vec<_>>();
    assert!(far.iter().sum::<f32>() / (far.len() as f32) < 0.004, "{} off on the whole", far.iter().sum::<f32>() / far.len() as f32);
    assert!(a.subject.iter().sum::<f32>() > 300. && (a.subject.iter().sum::<f32>() - b.subject.iter().sum::<f32>()).abs() < 2.);
    // And on one thread as on all of them.
    let alone = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| taken(&many, &points));
    assert!(alone.light == b.light, "the same picture whatever draws it");
}

#[test]
fn a_street_of_lamps_on_copies_gives_the_light_of_all_of_them_and_no_specks() {
    let (m, floor) = (lump(), Mesh::from_triangles(vec![[-9., -9., 0.], [9., -9., 0.], [9., 9., 0.], [-9., 9., 0.]], &[[0, 1, 2], [0, 2, 3]]));
    let ground = [Material { color: [0.4; 3], rough: 1., shine: 0., ..Default::default() }.ready()];
    let lit = [Material { color: [0.; 3], shine: 0., emit: [60., 40., 20.], ..Default::default() }.ready()];
    let out = [Material { color: [0.; 3], shine: 0., ..Default::default() }.ready()];
    let twins: Vec<Twin> = (0..60).map(|i| Twin::of(&Xf::at_rot([(i % 10) as f64 * 1.6 - 7.2, (i / 10) as f64 * 2.4 - 6., 0.8], [0.; 3]).then_after(&Xf::scale([0.08; 3])))).collect();
    let base = || Thing { mesh: &floor, mats: &ground, xf: Xf::IDENTITY, seen: true, subject: true, many: &[] };
    let points: Vec<V3> = vec![[-8., -8., 0.], [8., 8., 1.]];
    let many = Scene::new(&[base(), Thing { mesh: &m, mats: &lit, xf: Xf::IDENTITY, seen: true, subject: true, many: &twins }], Vec::new(), World::even([0.; 3]).into(), None);
    // A dozen at a time, the rest out: so few are each looked at from everywhere. Light adds up, so the five are the sixty.
    let some: Vec<Scene> = (0..5).map(|some| {
        let mut things = vec![base()];
        things.extend(twins.iter().enumerate().map(|(i, t)| Thing { mesh: &m, mats: if i / 12 == some { &lit } else { &out }, xf: t.place(), seen: true, subject: true, many: &[] }));
        Scene::new(&things, Vec::new(), World::even([0.; 3]).into(), None)
    }).collect();
    let both = |samples: u32| -> Vec<(f32, f32)> {
        let all = looked(&many, &points, samples);
        let mut sum = vec![0f32; all.light.len()];
        for s in &some { sum.iter_mut().zip(&looked(s, &points, samples).light).for_each(|(s, l)| *s += l[0]) }
        // What is of the floor; a lamp itself is bright, and its edge falls elsewhere in every picture.
        all.light.iter().map(|a| a[0]).zip(sum).filter(|x| x.0.max(x.1) > 0. && x.1 < 2.).collect()
    };
    let far = |f: &[(f32, f32)]| { let (a, b) = f.iter().fold((0., 0.), |s, x| (s.0 + x.0, s.1 + x.1)); a / b - 1. };
    let quick = both(32);
    let specks = quick.iter().filter(|x| x.0 > x.1 * 2. + 0.05).count();
    assert!(quick.len() > 800 && specks < 8, "{specks} specks on {} points", quick.len());
    // Were light missing or there twice, more samples would not bring the two together.
    let sure = both(1024);
    println!("off by {:.4} with 32 samples, {:.4} with 1024", far(&quick), far(&sure));
    assert!(far(&quick).abs() < 0.03 && far(&sure).abs() < 0.004, "{} off by 32 samples and {} by 1024", far(&quick), far(&sure));
}

#[test]
fn a_hundred_thousand_take_little_more_room_than_one() {
    let (m, mats) = (lump(), [Material::default().ready()]);
    let twins: Vec<Twin> = places(100_000).iter().map(Twin::of).collect();
    let scene = Scene::new(&[Thing { mesh: &m, mats: &mats, xf: Xf::IDENTITY, seen: true, subject: true, many: &twins }], Vec::new(), World::even([1.; 3]).into(), None);
    assert!(scene.bytes() < 100_000 * 200, "{}", scene.bytes());
}

#[test]
fn a_copy_has_its_own_tint() {
    let (m, mats) = (lump(), [Material { color: [0.5; 3], shine: 0., ..Default::default() }.ready()]);
    let two = [Twin { tint: [255, 0, 0, 255], ..Twin::of(&Xf::translate([-1.2, 0., 0.])) }, Twin { tint: [0, 0, 255, 255], ..Twin::of(&Xf::translate([1.2, 0., 0.])) }];
    let scene = Scene::new(&[Thing { mesh: &m, mats: &mats, xf: Xf::IDENTITY, seen: true, subject: true, many: &two }], Vec::new(), World::even([1.; 3]).into(), None);
    let f = taken(&scene, &[[-2., -1., 0.], [2., 1., 1.4]]);
    let of = |left: bool| (0..f.light.len()).filter(|i| f.subject[*i] > 0.99 && (i % 64 < 32) == left).map(|i| f.color[i]).fold([0.; 3], |a, c| [a[0] + c[0], a[1] + c[1], a[2] + c[2]]);
    let (red, blue) = (of(true), of(false));
    assert!(red[0] > 1. && red[2] < 0.2 * red[0] && blue[2] > 1. && blue[0] < 0.2 * blue[2], "{red:?} {blue:?}");
}

fn massif(call: &str) -> std::sync::Arc<relay_art::engine::Built> {
    let src = format!("a = Asset('SM_X')\na.add(world.rock({call}), 'Rock')\na.done(ao = 0, collide = 'none')\n");
    Engine::default().build("s.star", &src, &[]).unwrap_or_else(|e| panic!("{call}: {e}")).1[0].built.clone()
}

fn fault(src: &str) -> String {
    Engine::default().build("s.star", src, &[]).err().unwrap_or_else(|| panic!("{src} should fail")).to_string()
}

#[test]
fn rock_as_large_as_a_hill_is_sound_and_the_same_each_time() {
    for k in ["tower", "pillar", "spire", "wall", "butte", "arch", "columns", "splinters", "plateau", "mount"] {
        let b = massif(&format!("60, '{k}', seed = 2, fine = 48"));
        let r = &b.report;
        assert!(r.flipped_edges == 0 && r.open_edges == 0, "{k}: {r:?}");
        assert!((40. ..70.).contains(&r.bbox_max[2]) && r.bbox_min[2] < -0.5, "{k} is as high as it was told and goes on under the ground: {:?} {:?}", r.bbox_min, r.bbox_max);
    }
    // Thinned, this one had a fold pinched off that faced inward.
    assert_eq!(massif("45, 'tower', seed = 3").report.inside_out_shells, 0);
    let of = || massif("60, 'tower', seed = 5, fine = 40").glb.clone();
    assert!(rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(of) == of(), "the same bytes on one thread as on all");
}

/// How much of a mesh's skin leans out over what is under it, as a share of its steep sides.
fn hangs(m: &Mesh) -> f64 {
    let (mut over, mut side) = (0., 0.);
    for f in 0..m.faces() {
        let n = m.face_normal_raw(f);
        let a = (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt() as f64;
        if a > 0. && m.positions[m.face_verts(f)[0] as usize][2] > 4. && n[2].abs() as f64 / a < 0.9 { side += a; if (n[2] as f64) / a < -0.25 { over += a } }
    }
    over / side
}

#[test]
fn a_tower_overhangs_stands_in_what_fell_and_takes_a_room() {
    let b = massif("60, 'tower', seed = 1, fine = 80");
    assert!(hangs(&b.finished.mesh) > 0.04, "{}", hangs(&b.finished.mesh));
    let wide = |m: &Mesh, from: f32, to: f32| m.positions.iter().filter(|p| (from..to).contains(&p[2])).map(|p| p[0].abs()).fold(0., f32::max);
    let (heap, none) = (massif("60, 'tower', seed = 1, fine = 60, scree = .3"), massif("60, 'tower', seed = 1, fine = 60, scree = 0"));
    assert!(wide(&heap.finished.mesh, 0., 1.5) > wide(&none.finished.mesh, 0., 1.5) * 1.3);
    // A room of 8 by 12 by 6 m at its front: nothing of the rock is left where it was cut.
    let cut = massif("60, 'tower', seed = 1, fine = 80, hollow = {'width': 8, 'height': 12, 'depth': 6}");
    let floor = |b: &relay_art::engine::Built| b.finished.mesh.positions.iter().filter(|p| p[0].abs() < 3. && (-0.6..0.6).contains(&p[2])).count();
    assert!(floor(&cut) > floor(&b) + 20, "it has a level floor: {} against {}", floor(&cut), floor(&b));
}

#[test]
fn what_cannot_be_is_refused_in_words() {
    let rock = |call: &str| fault(&format!("a = Asset('SM_X')\na.add(world.rock({call}), 'Rock')\na.done()\n"));
    assert!(rock("90000, 'tower'").contains("3000 metres"), "{}", rock("90000, 'tower'"));
    assert!(rock("60, 'towr'").contains("did you mean \"tower\""), "{}", rock("60, 'towr'"));
    assert!(rock("2, 'crag', beds = 1").contains("large as a hill"), "{}", rock("2, 'crag', beds = 1"));
    assert!(rock("60, 'tower', hollow = {'wide': 3}").contains("width"), "{}", rock("60, 'tower', hollow = {'wide': 3}"));
    assert!(fault("tex.cover('Rock', 'mosy cliff')").contains("mossy cliff"), "{}", fault("tex.cover('Rock', 'mosy cliff')"));
    let place = |line: &str| fault(&format!("a = Asset('SM_L')\na.box((40, 40, 1), at = (0, 0, -.5), mat = 'Land')\na.done()\np = world.place(a, eye = (0, -9), look = (0, 0))\n{line}\n"));
    assert!(place("p.strew(a, n = 1e9)").contains("million"), "{}", place("p.strew(a, n = 1e9)"));
    assert!(place("p.sky('cumulos')").contains("cumulus"), "{}", place("p.sky('cumulos')"));
}

/// One picture of a recipe, as its bytes four a pixel, with what was said of it.
fn picture(room: &std::path::Path, s: &Service, src: &str, more: serde_json::Value) -> (Vec<u8>, serde_json::Value) {
    std::fs::write(room.join("p.star"), src).unwrap();
    let mut v = json!({"op": "render", "root": room, "path": "p.star", "size": [96, 54], "samples": 6});
    more.as_object().unwrap().iter().for_each(|(k, x)| v[k] = x.clone());
    let a = s.handle(&v);
    assert_eq!(a["ok"], true, "{a}");
    let mut r = png::Decoder::new(std::io::Cursor::new(std::fs::read(room.join(a["path"].as_str().unwrap())).unwrap())).read_info().unwrap();
    let mut b = vec![0; r.output_buffer_size().unwrap()];
    let i = r.next_frame(&mut b).unwrap();
    (b.chunks(i.color_type.samples()).flat_map(|c| [c[0], c[1], c[2], *c.get(3).unwrap_or(&255)]).collect(), a)
}

/// The mean colour of part of a picture, its corners as shares.
fn mean(px: &[u8], [x0, y0, x1, y1]: [f32; 4]) -> [f32; 3] {
    let (mut s, mut n) = ([0f32; 3], 0f32);
    for y in (y0 * 54.) as usize..(y1 * 54.) as usize { for x in (x0 * 96.) as usize..(x1 * 96.) as usize { for k in 0..3 { s[k] += px[(y * 96 + x) * 4 + k] as f32 } n += 1. } }
    s.map(|v| v / n)
}

#[test]
fn a_cover_lies_by_how_a_surface_faces() {
    let (room, s) = (Room::new("cover"), Service::new(Default::default()));
    // A block seen from above its front: its top is green, its front is rock; the same line with no green is rock all over.
    let of = |cover: &str| format!("tex.cover('Rock', 'mossy cliff'{cover}, size = 256)\na = Asset('SM_B')\na.box((6, 6, 6), at = (0, 0, 3), mat = 'Rock')\na.done()\n");
    let look = json!({"camera": {"turn": 0, "tilt": 45}, "light": "none", "env": "#ffffff"});
    let (px, _) = picture(&room, &s, &of(""), look.clone());
    let green = |c: [f32; 3]| c[1] / (c[0] + c[2]).max(1.) * 2.;
    let (top, front) = (green(mean(&px, [0.42, 0.22, 0.58, 0.38])), green(mean(&px, [0.42, 0.62, 0.58, 0.78])));
    assert!(top > front + 0.15, "the top is green, {top}, the front is not, {front}");
    let (px, _) = picture(&room, &s, &of(", green = 0"), look);
    let bare = green(mean(&px, [0.42, 0.22, 0.58, 0.38]));
    assert!((bare - front).abs() < 0.12, "{bare} {front}");
}

#[test]
fn a_place_has_what_was_strewn_by_its_rules_under_its_sky() {
    let (room, s) = (Room::new("place"), Service::new(Default::default()));
    let src = "a = Asset('SM_L')\na.box((90, 90, 1), at = (0, 0, -.5), mat = 'Land')\na.done()\nb = Asset('SM_B')\nb.box((.4, .4, 1), at = (0, 0, .5), mat = 'Red')\nb.done()\nmaterial('Red', color = '#ff2010')\nt = Asset('SM_T')\nt.box((8, 8, 9), at = (0, 0, 4.5), mat = 'Grey')\nt.done()\np = world.place(a, eye = (0, -40), look = (0, 0), up = 6, lens = 24)\np.put(t, at = (0, 0))\np.strew(b, n = 400, off = {t: 6})\np.sky('fair', sun = (120, 40), air = 'clear')\n";
    let (px, _) = picture(&room, &s, src, json!({}));
    let (again, _) = picture(&room, &Service::new(Default::default()), src, json!({}));
    assert!(px == again, "the same place is the same picture");
    let (top, low) = (mean(&px, [0., 0., 1., 0.12]), mean(&px, [0., 0.75, 1., 1.]));
    assert!(top[2] > top[0] + 12., "the sky is blue: {top:?}, over {low:?}");
    // Every copy stands off the block by what was asked.
    let e = Engine::default();
    let (r, _, _) = e.build("p.star", src, &[]).unwrap();
    let l = e.level(None, &r).unwrap();
    let red = l.strewn.iter().find(|s| s.mesh == "SM_B").unwrap();
    assert!((200..=400).contains(&red.twins.len()), "{}", red.twins.len());
    for x in red.twins.iter() { let p = x.xf.map(|r| r[3]); assert!((p[0].abs().max(p[1].abs())) > 6. && p[2].abs() < 0.01, "{p:?}") }
}

#[test]
fn the_eye_opens_where_little_light_is() {
    let (room, s) = (Room::new("meter"), Service::new(Default::default()));
    // The same grey floor in the open, under a roof with one side open, and in the shade between two cliffs under half a picture of sky.
    let of = |more: &str| format!("a = Asset('SM_L')\na.box((60, 60, 1), at = (0, 0, -.5), mat = 'Grey')\na.done()\nmaterial('Grey', color = '#5a5a5a')\np = world.place(a, eye = (0, -10), look = (0, 20))\np.sky('clear', sun = (80, 35), air = False)\n{more}");
    // It stands apart from the ground, or the eye would stand on it.
    let roof = "b = Asset('SM_R')\nb.box((40, 40, 1), at = (0, 0, 5), mat = 'Grey')\nb.box((1, 40, 5), at = (-15, 0, 2.5), mat = 'Grey')\nb.box((1, 40, 5), at = (15, 0, 2.5), mat = 'Grey')\nb.done()\np.put(b, at = (0, 0), z = 0)\n";
    let gorge = "b = Asset('SM_R')\nb.box((2, 60, 13), at = (9, 0, 6.5), mat = 'Grey')\nb.box((2, 60, 5), at = (-14, 0, 2.5), mat = 'Grey')\nb.done()\np.put(b, at = (0, 0), z = 0)\n";
    let look = |more: &str, meter: f32| {
        let (px, a) = picture(&room, &s, &of(more), json!({"meter": meter}));
        (mean(&px, [0.4, 0.75, 0.6, 1.])[1], mean(&px, [0.4, 0., 0.5, 0.15])[1], a["metered"].as_f64())
    };
    let ((open, _, a), (under, _, b), (shade, sky, c)) = (look("", 1.), look(roof, 1.), look(gorge, 0.7));
    let ((still, _, none), (dark, _, _)) = (look(roof, 0.), look(gorge, 0.));
    println!("the floor {open} {a:?} in the open; {under} {b:?} under the roof, {still} with an eye that does not open; {shade} {c:?} between cliffs, {dark}, their sky {sky}");
    assert!(none.is_none() && b.unwrap() > a.unwrap() + 1., "{a:?} in the open, {b:?} under the roof, {none:?}");
    assert!(under > still * 1.25 && under < open * 1.6, "{open} in the open, {under} under the roof, {still} with an eye that does not open");
    assert!(shade > dark * 1.25 && shade > open * 0.45 && sky < 247., "{shade} between cliffs, {dark} as it was, {open} in the open; its sky {sky}");
}

#[test]
fn a_sky_has_its_sun_where_it_was_told_and_clouds_with_a_lit_side() {
    use relay_art::render::sky::{SkyAsk, Weather};
    let at = |v: serde_json::Value| Weather::new(&SkyAsk::read(&v).unwrap());
    let sum = |c: V3| c[0] + c[1] + c[2];
    let w = at(json!({"kind": "clear", "sun": [30, 20]}));
    let way = SkyAsk::read(&json!({"kind": "clear", "sun": [30, 20]})).unwrap().way();
    assert!(sum(w.open(way)) > 2. * sum(w.open([-way[0], -way[1], way[2]])), "it is brightest near the sun");
    for k in relay_art::render::sky::KINDS {
        let map = at(json!({"kind": k})).round(48, false);
        assert!(map.iter().flatten().all(|x| x.is_finite() && *x >= 0.) && map.iter().any(|c| sum(*c) > 0.), "{k}");
        let one = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| at(json!({"kind": k})).round(48, false));
        assert!(one == map, "{k} is the same on one thread");
    }
}

#[test]
fn a_tree_is_what_its_words_say() {
    let tree = |call: &str| {
        let src = format!("a = Asset('SM_T')\na.add(world.tree({call}))\na.done(ao = 0, collide = 'none')\n");
        let (r, out, _) = Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{call}: {e}"));
        (r, out[0].built.clone())
    };
    // How wide it is over some heights, as shares of all of it.
    let wide = |b: &relay_art::engine::Built, from: f32, to: f32| { let h = b.report.bbox_max[2]; b.finished.mesh.positions.iter().filter(|p| (from * h..to * h).contains(&p[2])).map(|p| p[0].hypot(p[1])).fold(0., f32::max) };
    let (_, u) = tree("'umbrella', height = 6, leaves = .3, roots = 0");
    assert!(wide(&u, 0.3, 0.4) < 0.35 * wide(&u, 0.72, 0.9), "bare below, wide on top: {} {}", wide(&u, 0.3, 0.4), wide(&u, 0.72, 0.9));
    let (_, c) = tree("'oak', height = 6, leaves = .3, crown = 'cone'");
    assert!(wide(&c, 0.15, 0.3) > 2. * wide(&c, 0.75, 0.9), "a cone is wide at its foot: {} {}", wide(&c, 0.15, 0.3), wide(&c, 0.75, 0.9));
    let (_, r) = tree("'oak', height = 6, leaves = .1, roots = .5, width = 2");
    assert!(wide(&r, 0., 0.02) > 1.2, "its roots run over the ground: {}", wide(&r, 0., 0.02));
    // Leaves nothing was said of let light through, each its own shade, and the file says so.
    let (r, b) = tree("'oak', height = 3, leaves = .1");
    let s = r.assets[0].stuffs.iter().find(|s| s.name == "Leaves").expect("a stuff of their own");
    assert!(s.through > 0. && s.other.is_some());
    assert!(String::from_utf8_lossy(&b.glb).contains("KHR_materials_diffuse_transmission"));
    assert!(fault("a = Asset('SM_T')\na.add(world.tree('spruce', twist = 1))\na.done()").contains("one way only"));
    assert!(fault("a = Asset('SM_T')\na.add(world.tree('oak', crown = 'umbrela'))\na.done()").contains("umbrella"));
}

#[test]
fn what_hangs_hangs_and_what_lies_lies() {
    let plant = |call: &str| Engine::default().build("t.star", &format!("a = Asset('SM_P')\na.add(world.plant({call}))\na.done(ao = 0, collide = 'none')\n"), &[]).unwrap_or_else(|e| panic!("{call}: {e}")).1[0].built.report.clone();
    for k in ["vines", "rootfall"] { let r = plant(&format!("'{k}', height = 2")); assert!(r.bbox_min[2] < -1.2 && r.bbox_max[2] < 0.3, "{k}: {r:?}") }
    let (m, f) = (plant("'moss'"), plant("'flowers'"));
    assert!(m.bbox_max[2] < 0.12 && m.bbox_min[2] > -0.05 && f.bbox_max[2] < 0.35, "{m:?} {f:?}");
}

/// How high the land is over (or under) each point of its water, straight up and down.
fn depths(land: &Mesh, top: &Mesh) -> Vec<f32> {
    use relay_mesh::bvh::Bvh;
    let t = land.triangulate();
    let tree = Bvh::new(t.corner_verts.as_chunks::<3>().0.iter().map(|t| t.map(|i| land.positions[i as usize])).collect());
    top.positions.iter().filter_map(|p| tree.ray([p[0], p[1], 500.], [0., 0., -1.], 1000.).map(|h| p[2] - (500. - h.t))).collect()
}

const VALE: &str = "v = world.terrain(160, 30, 'valley', seed = 4, streams = [{'at': [(20, 66), (12, 40), (0, 0), (10, -70)], 'width': 5}], pools = [(-40, 20, 9)], paths = [[(-60, -60), (-20, -40), (-30, 60)]])\na = Asset('SM_L')\na.add(v, 'Land')\na.done(ao = 0, collide = 'none')\nw = Asset('SM_W')\nw.add(world.water(v))\nw.done(ao = 0, collide = 'none')\n";

#[test]
fn water_lies_in_its_bed_and_only_goes_down() {
    let make = || { let (_, o, _) = Engine::default().build("s.star", VALE, &[]).unwrap(); (o[0].built.clone(), o[1].built.clone()) };
    let (land, top) = make();
    let l = &land.finished.mesh;
    // The stones that lie in it have undersides, and are no water.
    let of = |names: &[&str]| { let (m, s) = (top.finished.mesh.u32s("mat").unwrap(), &top.finished.mats); top.finished.mesh.select_faces(|f| names.contains(&s[m[f] as usize].as_str())) };
    let (sheet, wet) = (of(&["Water"]), of(&["Water", "Falls"]));
    let (w, under) = (&wet, (0..sheet.faces()).filter(|f| { let p = std::array::from_fn::<V3, 3, _>(|k| sheet.positions[sheet.corner_verts[f * 3 + k] as usize]); relay_mesh::math::unit(relay_mesh::math::cross(relay_mesh::math::sub(p[1], p[0]), relay_mesh::math::sub(p[2], p[0])))[2] < -0.2 }).count());
    let over = depths(l, &sheet);
    let share = |f: &dyn Fn(f32) -> bool| over.iter().filter(|x| f(**x)).count() as f32 / over.len() as f32;
    // Its edges run a little into the banks; the rest is over the bed, and nowhere on a dam.
    assert!(share(&|x| x > 0.) > 0.6, "{} of it is over its bed", share(&|x| x > 0.));
    assert!(share(&|x| x > 6.) < 0.02, "{} of it hangs in the air", share(&|x| x > 6.));
    // The stream springs high and ends low, and where it falls it is white and fast.
    let color = w.rgba8s("color").expect("water says how white and how fast it is");
    let (mut steep, mut flat) = ((0f32, 0), (0f32, 0));
    for f in 0..w.faces() {
        let p = std::array::from_fn::<V3, 3, _>(|k| w.positions[w.corner_verts[f * 3 + k] as usize]);
        let n = relay_mesh::math::unit(relay_mesh::math::cross(relay_mesh::math::sub(p[1], p[0]), relay_mesh::math::sub(p[2], p[0])));
        let into = if n[2].abs() < 0.5 { &mut steep } else if n[2] > 0.99 { &mut flat } else { continue };
        *into = (into.0 + (0..3).map(|k| color[f * 3 + k][0] as f32).sum::<f32>() / 3., into.1 + 1);
    }
    assert!(under * 100 < sheet.faces(), "{under} of {} faces look down", sheet.faces());
    // Clear water goes over the lip under the white sheets that hang there, so not all that is steep is white.
    let (white, still) = (steep.0 / steep.1 as f32, flat.0 / flat.1 as f32);
    assert!(steep.1 > 20 && white > 100. && still < 40. && white > still * 4., "{steep:?} {flat:?}");
    // The land says where it is wet and where it is trodden, in the file too.
    let c = l.rgba8s("color").unwrap();
    assert!(c.iter().any(|c| c[2] > 200) && c.iter().any(|c| c[3] > 100) && c.iter().all(|c| c[3] <= 128), "wet in B, trodden in A");
    assert!(String::from_utf8_lossy(&top.glb).contains("TEXCOORD_2") && !String::from_utf8_lossy(&top.glb).contains("COLOR_0"));
    assert!(rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| { let (a, b) = make(); a.glb == land.glb && b.glb == top.glb }), "the same bytes on one thread as on all");
}

#[test]
fn a_stream_falls_between_stones_that_came_with_it() {
    let make = |more: &str| Engine::default().build("s.star", &VALE.replace("'width': 5", &format!("'width': 5, 'falls': 5{more}")), &[]).unwrap();
    let (r, o, _) = make("");
    let done = &o[1].built.finished;
    let of = |n: &str| { let (m, s) = (done.mesh.u32s("mat").unwrap().to_vec(), done.mats.iter().position(|m| m == n).unwrap_or_else(|| panic!("no {n}: {:?}", done.mats)) as u32); done.mesh.select_faces(|f| m[f] == s) };
    let (water, falls, stone) = (of("Water"), of("Falls"), of("Stone"));
    // What nobody said anything of is a stream's own rock.
    assert!(r.covers.iter().any(|c| c.name == "Stone") && stone.faces() > 5000, "{} faces of stone", stone.faces());
    // White water is nowhere above the stream it came from: no peak stands over a lip.
    let used: Vec<V3> = falls.corner_verts.iter().step_by(7).map(|v| falls.positions[*v as usize]).collect();
    assert!(used.len() > 500);
    for p in &used {
        let near = water.positions.iter().filter(|q| (q[0] - p[0]).hypot(q[1] - p[1]) < 4.).map(|q| q[2]).fold(f32::MIN, f32::max);
        assert!(p[2] < near + 0.12, "white water at {p:?}, and the highest about it is at {near}");
    }
    // It comes down as water does, not in folds: all but straight down only at its end.
    let steep = |m: &relay_mesh::Mesh| (0..m.faces()).filter(|f| { let p = std::array::from_fn::<V3, 3, _>(|k| m.positions[m.corner_verts[f * 3 + k] as usize]); relay_mesh::math::unit(relay_mesh::math::cross(relay_mesh::math::sub(p[1], p[0]), relay_mesh::math::sub(p[2], p[0])))[2].abs() < 0.03 }).count() as f32 / m.faces() as f32;
    assert!(steep(&falls) < 0.4, "{} of it hangs like a board", steep(&falls));
    let (_, bare, _) = make(", 'stones': 0");
    assert!(bare[1].built.report.triangles + stone.faces() / 2 < o[1].built.report.triangles, "stones=0 has none");
}

#[test]
fn falls_come_down_the_rock_and_terraces_hold_their_water() {
    let src = "r = world.rock(40, 'tower', seed = 3, fine = 60)\na = Asset('SM_R')\na.add(r, 'Rock')\na.done(ao = 0, collide = 'none', tris = 20000)\nf = Asset('SM_F')\nf.add(world.falls(on = r, face = 20, width = 4))\nf.done(ao = 0, collide = 'none')\nt = Asset('SM_T')\nt.add(world.terraces(12, 3, 10, size = 3))\nt.done(ao = 0, collide = 'none')\n";
    let (_, o, _) = Engine::default().build("s.star", src, &[]).unwrap();
    let (rock, falls, steps) = (&o[0].built.finished.mesh, &o[1].built.report, &o[2].built.finished);
    let high = rock.bounds().unwrap().1[2];
    assert!(falls.bbox_max[2] > high * 0.6 && falls.bbox_min[2] < 1.5, "from high up it to its foot: {:?} on a rock of {high}", (falls.bbox_min, falls.bbox_max));
    // To the side it was told: 20 degrees round from -y.
    let mid: V3 = std::array::from_fn(|k| (falls.bbox_min[k] + falls.bbox_max[k]) / 2.);
    let way = mid[0].atan2(-mid[1]).to_degrees();
    assert!((way - 20.).abs() < 25., "{way}");
    // Every pool has water that lies level under its brim, over its floor.
    let slot = |n: &str| steps.mats.iter().position(|m| m == n).unwrap() as u32;
    let of = |n: &str| { let (m, s) = (steps.mesh.u32s("mat").unwrap().to_vec(), slot(n)); steps.mesh.select_faces(|f| m[f] == s) };
    let deep = depths(&of("Stone"), &of("Water"));
    assert!(deep.iter().filter(|d| **d > 0.).count() as f32 > deep.len() as f32 * 0.8, "water over stone");
}

#[test]
fn water_that_cannot_be_is_refused_in_words() {
    let land = |more: &str| fault(&format!("a = Asset('SM_L')\na.add(world.terrain(100, 20, 'valley', {more}), 'Land')\na.done()\n"));
    assert!(land("streams = [(900, 0)]").contains("off the land"), "{}", land("streams = [(900, 0)]"));
    assert!(land("streams = [{'at': [(0, 0), (10, 40)], 'width': .1}]").contains("too narrow"), "{}", land("streams = [{'at': [(0, 0), (10, 40)], 'width': .1}]"));
    let dry = fault("v = world.terrain(100, 20, 'valley')\na = Asset('SM_W')\na.add(world.water(v))\na.done()\n");
    assert!(dry.contains("streams="), "{dry}");
    assert!(fault("tex.water('Water', like = 'turqoise')").contains("turquoise"), "{}", fault("tex.water('Water', like = 'turqoise')"));
}

#[test]
fn a_place_strews_by_its_water_and_has_spray_at_its_falls() {
    let src = format!("{VALE}b = Asset('SM_B')\nb.box((.4, .4, .4), at = (0, 0, .2), mat = 'Grey')\nb.done()\np = world.place(a, eye = (0, -70), look = (0, 0))\np.put(w)\np.strew(b, n = 300, near = ('water', 3), off = ('water', .5))\np.mist((-40, 20), r = 8)\n");
    let e = Engine::default();
    let (r, _, _) = e.build("p.star", &src, &[]).unwrap();
    let l = e.level(None, &r).unwrap();
    let w = l.placed.iter().find(|p| p.mesh == "SM_W").unwrap();
    assert_eq!(w.at, [0.; 3], "a land's water lies where the land does");
    assert!(l.spray.len() > 1 && l.spray.iter().any(|s| (s.0[0] + 40.).abs() < 1e-3), "{:?}", l.spray);
    let near = &l.strewn[0].twins;
    assert!(near.len() > 60, "{}", near.len());
}

/// The bodies of a mesh that are closed and right side out, and those that are not.
fn sound(m: &Mesh) -> (usize, usize) {
    let r = m.report();
    (r.open_edges, r.triangles)
}

#[test]
fn carved_stone_is_closed_whatever_its_size_and_the_same_each_time() {
    let src = "a = Asset('SM_P')\na.add(world.portal(30), mats = {'Light': 'Lamp'})\na.done(ao = 0, collide = 'none')\nw = Asset('SM_W')\nw.add(world.window(6, lights = 6, wall = 1))\nw.done(ao = 0, collide = 'none')\nt = Asset('SM_T')\nt.add(world.temple(9, roof = True))\nt.done(ao = 0, collide = 'none')\nf = Asset('SM_F')\nf.add(world.paving(9, 7, kind = 'squares', drains = 2))\nf.done(ao = 0, collide = 'none')\n";
    let make = || Engine::default().build("s.star", src, &[]).unwrap().1;
    let all = make();
    for o in &all {
        let (open, n) = sound(&o.built.finished.mesh);
        assert_eq!(open, 0, "{} has open edges", o.name);
        assert!(n < 200_000, "{} has {n}", o.name);
    }
    let size = |i: usize| { let r = &all[i].built.report; (r.bbox_max[0] - r.bbox_min[0], r.bbox_max[2] - r.bbox_min[2]) };
    assert!((size(0).1 - 30.).abs() < 2.5 && size(0).0 < 30., "{:?}", size(0));
    assert!((size(1).1 - 7.).abs() < 0.6, "six metres of window and one of wall: {:?}", size(1));
    let again = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(make);
    assert!(all.iter().zip(&again).all(|(a, b)| a.built.glb == b.built.glb), "the same bytes on one thread as on all");
}

#[test]
fn a_ruin_has_lost_its_top_and_what_fell_lies_about_it() {
    let src = |gone: f64, more: &str| format!("a = Asset('SM_R')\na.add(world.ruin(world.kit({{'Stone': solid.box((10, 2, 12), at = (0, 0, 6)), 'Trim': solid.box((10.4, 2.4, .5), at = (0, 0, 11.8))}}), gone = {gone}{more}))\na.done(ao = 0, collide = 'none')\n");
    let make = |s: &str| { let mut o = Engine::default().build("s.star", s, &[]).unwrap().1; o.remove(0).built };
    let (some, most) = (make(&src(0.3, "")), make(&src(0.7, "")));
    // How much stands over a height, as area.
    let over = |b: &relay_art::engine::Built, z: f32| { let m = &b.finished.mesh; (0..m.faces()).filter(|f| m.face_verts(*f).iter().all(|v| m.positions[*v as usize][2] > z)).map(|f| { let p: Vec<V3> = m.face_verts(f).iter().map(|v| m.positions[*v as usize]).collect(); relay_mesh::math::len(relay_mesh::math::cross(relay_mesh::math::sub(p[1], p[0]), relay_mesh::math::sub(p[2], p[0]))) / 2. }).sum::<f32>() };
    assert!(over(&some, 6.) > over(&most, 6.) * 1.5 + 1., "{} {}", over(&some, 6.), over(&most, 6.));
    // Rubble beside it, on the ground, and none where none is asked for.
    let beside = |b: &relay_art::engine::Built| b.finished.mesh.positions.iter().filter(|p| p[1].abs() > 1.8 && p[2] < 2.).count();
    assert!(beside(&most) > 200, "{}", beside(&most));
    let bare = make(&src(0.7, ", rubble = 0"));
    assert!(beside(&bare) == 0, "{}", beside(&bare));
    // Nothing gone: it only leans and sinks.
    let whole = make(&src(0., ", tilt = 10, sunk = 2, bites = 0"));
    let (lo, hi) = whole.finished.mesh.bounds().unwrap();
    assert!(lo[2] < -2. && hi[2] > 9. && hi[2] < 11., "{lo:?} {hi:?}");
    assert_eq!(whole.report.triangles, 24);
    assert!(make(&src(0.3, "")).glb == some.glb, "the same ruin each time");
}

#[test]
fn stonework_that_cannot_be_is_refused_in_words() {
    let one = |x: &str| fault(&format!("a = Asset('SM_A')\na.add({x})\na.done()\n"));
    assert!(one("world.portal(10, width = 100)").contains("times"), "{}", one("world.portal(10, width = 100)"));
    assert!(one("world.paving(900, slab = .2)").contains("at most 60000"), "{}", one("world.paving(900, slab = .2)"));
    assert!(one("world.ruin(3)").contains("solid"), "{}", one("world.ruin(3)"));
    assert!(one("world.ruin(world.arch(2, 3), gone = 1.5)").contains("gone"), "{}", one("world.ruin(world.arch(2, 3), gone = 1.5)"));
}

#[test]
fn a_door_stands_in_the_room_that_was_cut_for_it() {
    let src = "g = world.portal(12, open = True)\nr = world.rock(60, 'tower', seed = 3, fine = 70, hollow = g)\na = Asset('SM_R')\na.add(r, 'Rock')\na.done(ao = 0, collide = 'none')\nb = Asset('SM_G')\nb.add(g)\nb.done(ao = 0, collide = 'none')\nl = Asset('SM_L')\nl.box((200, 200, 1), at = (0, 0, -.5), mat = 'Land')\nl.done()\np = world.place(l, eye = (0, -80), look = (0, 0))\np.put(a, at = (10, 5), yaw = 30)\np.put(b, into = a)\n";
    let e = Engine::default();
    let (r, o, _) = e.build("p.star", src, &[]).unwrap();
    let l = e.level(None, &r).unwrap();
    let of = |n: &str| { let p = l.placed.iter().find(|p| p.mesh == n).unwrap(); (Xf::at_rot(p.at, p.rot), &o.iter().find(|x| x.name == n).unwrap().built.finished.mesh) };
    let ((rock, stone), (gate, door)) = (of("SM_R"), of("SM_G"));
    // Turned as the rock is, and what is seen from before it is the door: no rock lies between.
    let tree = relay_mesh::bvh::Bvh::new(stone.tris().map(|t| t.map(|v| rock.point(stone.positions[v as usize]))).collect()).wide();
    let (lo, hi) = door.bounds().unwrap();
    let ahead = { let (a, b) = (gate.point([0.; 3]), gate.point([0., -1., 0.])); [b[0] - a[0], b[1] - a[1], 0.] };
    assert!((ahead[0] - 0.5).abs() < 0.02 && (ahead[1] + 0.866).abs() < 0.02, "{ahead:?}");
    let mut hid = 0;
    for i in 0..60 {
        let (u, v) = ((i as f32 * 0.618).fract() * 0.8 + 0.1, (i as f32 * 0.755).fract() * 0.55 + 0.05);
        let p = gate.point([lo[0] + (hi[0] - lo[0]) * u, lo[1], lo[2] + (hi[2] - lo[2]) * v]);
        if tree.first(p, ahead, 200., |_| true).is_some() { hid += 1 }
    }
    assert!(hid < 3, "{hid} of 60 places of its face have rock before them");
    let (r, _, _) = e.build("q.star", &src.replace("into = a", "into = l"), &[]).unwrap();
    let said = e.level(None, &r).err().unwrap().to_string();
    assert!(said.contains("hollow"), "{said}");
}

#[test]
fn a_castle_is_its_height_and_the_same_each_time_and_no_forest_of_towers_is_built() {
    let src = "a = Asset('SM_C')\na.add(world.castle(60, towers = 9, seed = 2))\na.done(ao = 0, collide = 'none')\nt = Asset('SM_T')\nt.add(world.tower(30, seed = 4))\nt.done(ao = 0, collide = 'none')\nq = Asset('SM_Q')\nq.add(world.aqueduct(90, seed = 1))\nq.done(ao = 0, collide = 'none')\n";
    let make = || Engine::default().build("s.star", src, &[]).unwrap().1;
    let all = make();
    let high = |i: usize| all[i].built.report.bbox_max[2];
    assert!((high(0) - 60.).abs() < 3. && (high(1) - 30.).abs() < 1.5, "{} {}", high(0), high(1));
    let q = &all[2].built.report;
    assert!((q.bbox_max[0] - q.bbox_min[0] - 90.).abs() < 6., "{q:?}");
    for o in &all { assert!(o.built.report.triangles < 520_000 && o.built.report.open_edges == 0, "{}: {:?}", o.name, o.built.report) }
    let again = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(make);
    assert!(all.iter().zip(&again).all(|(a, b)| a.built.glb == b.built.glb), "the same bytes on one thread as on all");
    let one = |x: &str| fault(&format!("a = Asset('SM_A')\na.add({x})\na.done()\n"));
    for (x, word) in [("world.castle(60, towers = 100000)", "towers"), ("world.tower(1e9)", "height"), ("world.aqueduct(1e9)", "length"), ("world.castle(on = 3)", "on"), ("world.castle(60, width = 60, on = world.rock(70, 'spire', seed = 4, fine = 48))", "broader rock")] {
        assert!(one(x).contains(word), "{x}: {}", one(x));
    }
    // On a rock its yards lie up on it and its walls go down the flanks, wherever the rock has its top.
    let on = "k = world.rock(60, 'butte', seed = 6, fine = 60)\na = Asset('SM_K')\na.add(k, 'Rock')\na.done(ao = 0, collide = 'none')\nc = Asset('SM_C')\nc.add(world.castle(40, towers = 9, on = k, seed = 2))\nc.done(ao = 0, collide = 'none')\n";
    let o = Engine::default().build("o.star", on, &[]).unwrap().1;
    let (k, c) = (&o[0].built.report, &o[1].built.report);
    assert!(c.bbox_max[2] > k.bbox_max[2] + 34. && c.bbox_max[2] < k.bbox_max[2] + 41. && c.bbox_min[2] > 0., "{:?} on {:?}", (c.bbox_min, c.bbox_max), (k.bbox_min, k.bbox_max));
    assert!((0..2).all(|i| c.bbox_min[i] > k.bbox_min[i] && c.bbox_max[i] < k.bbox_max[i]), "inside the rock's plan");
}

#[test]
fn a_view_of_a_place_from_elsewhere_stands_on_its_ground_in_thick_grass() {
    let (room, s) = (Room::new("place-near"), Service::new(Default::default()));
    let src = "l = Asset('SM_L')\nl.add(world.terrain(160, 40, 'hills', seed = 2), 'Land')\nl.done(ao = 0, collide = 'none')\nb = Asset('SM_B')\nb.box((.3, .3, .6), at = (0, 0, .3), mat = 'Red')\nb.done()\nmaterial('Red', color = '#ff1008', rough = 1)\nc = Asset('SM_C')\nc.box((1, 1, 3), at = (0, 0, 1.5), mat = 'Grey')\nc.done()\np = world.place(l, eye = (0, -75), look = (0, 75))\np.put(c, at = (30, 60))\np.strew(b, per_m2 = 3, thin = 6, far = (0, 40))\np.sky('clear', sun = (150, 50))\nrender('v', size = (96, 64), samples = 8)\n";
    // Far from the place's own eye, and the camera asked for lies under the hill's foot.
    let (px, said) = picture(&room, &s, src, json!({"camera": {"from": [30., 48., -90.], "to": [30., 60., 1.]}}));
    assert!(said.to_string().contains("under the ground"), "{said}");
    let red = |px: &[u8]| px.chunks(4).filter(|c| c[0] as i32 > c[1] as i32 * 2 && c[0] > 40).count();
    assert!(red(&px) > 60, "{} red pixels of what is strewn within 40 m of the eye", red(&px));
    let (on, _) = picture(&room, &s, src, json!({"camera": {"on": "SM_C", "near": 5, "tilt": 6}}));
    let (map, _) = picture(&room, &s, src, json!({"camera": {"from": [30., 48.], "to": [30., 60.], "up": 2.}}));
    assert!(red(&on) > 60 && red(&map) > 60, "{} {}", red(&on), red(&map));
    // Each camera of a list has it, and one with a name alone is the place's own eye.
    let all = s.handle(&json!({"op": "render", "root": &*room, "path": "p.star", "out": "v.png", "camera": [{"name": "own"}, {"name": "far", "from": [30., 48.], "to": [30., 60.], "up": 2.}]}));
    assert!(all["ok"] == true, "{all}");
    for v in ["own", "far"] {
        let mut r = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(room.join(format!("v.{v}.png"))).unwrap())).read_info().unwrap();
        let mut px = vec![0; r.output_buffer_size().unwrap()];
        r.next_frame(&mut px).unwrap();
        let each = r.info().color_type.samples();
        let n = px.chunks(each).filter(|c| c[0] as i32 > c[1] as i32 * 2 && c[0] > 40).count();
        assert!(n > 30, "{v}: {n} red pixels");
    }
}

#[test]
fn a_place_goes_out_whole_and_twice_the_same() {
    let (room, s) = (Room::new("place-out"), Service::new(Default::default()));
    let src = |more: &str| format!("tex.cover('Land', 'valley', size = 256)\ntex.water('Water', like = 'turquoise')\n{VALE}b = Asset('SM_B')\nb.add(world.plant('grass', seed = 1))\nb.done(ao = 0, collide = 'none')\np = world.place(a, eye = (0, -70), look = (0, 0), lens = 18)\np.put(w)\np.put(b, at = (10, 40), yaw = 30, size = 1)\np.sky('fair', sun = (120, 40), air = 'valley')\n{more}");
    let out = |s: &Service, text: &str| {
        std::fs::write(room.join("my_vale.star"), text).unwrap();
        let a = s.handle(&json!({"op": "export", "root": &*room, "recipe": "my_vale.star", "dir": "out"}));
        assert!(a["ok"] == true, "{a}");
        a
    };
    let all = || {
        let mut v: Vec<_> = std::fs::read_dir(room.join("out")).unwrap().map(|e| e.unwrap()).map(|e| (e.file_name().into_string().unwrap(), std::fs::read(e.path()).unwrap())).collect();
        v.sort();
        v
    };
    let strewn = src("p.strew(b, n = 50, near = ('water', 6), tint = .3)\n");
    let a = out(&s, &strewn);
    let first = all();
    assert_eq!((a["scene"]["name"].as_str(), a["scene"]["puts"].as_u64()), (Some("MyVale"), Some(3)), "{a}");
    let m: serde_json::Value = serde_json::from_slice(&first.iter().find(|f| f.0 == "manifest.json").unwrap().1).unwrap();
    let scene = &m["scenes"][0];
    // Each copy is ten numbers; it stands within the land, and its tint is near 1.
    let file = &first.iter().find(|f| f.0 == "MyVale_SM_B.copies").unwrap().1;
    let n = scene["copies"][0]["n"].as_u64().unwrap() as usize;
    let rows: Vec<f32> = file.as_chunks::<4>().0.iter().map(|b| f32::from_le_bytes(*b)).collect();
    assert!(n > 20 && rows.len() == n * 10, "{n} {}", rows.len());
    for r in rows.chunks(10) {
        let turn: f32 = r[3..7].iter().map(|x| x * x).sum();
        assert!(r[0].abs() <= 8000. && r[1].abs() <= 8000. && (turn - 1.).abs() < 1e-4 && r[7] > 0.1 && (0.4..=1.).contains(&r[8]) && (0.7..1.3).contains(&r[9]), "{r:?}");
    }
    assert!((scene["eye"]["fov"].as_f64().unwrap() - 90.).abs() < 0.01 && scene["eye"]["location"][1] == 7000., "{}", scene["eye"]);
    assert!(scene["sky"]["fog"]["density"].as_f64().unwrap() > 0. && m["covers"][0]["name"] == "Land" && m["waters"][0]["name"] == "Water", "{scene}");
    // The way the sun shines goes down, and from the left of a view north: its light goes east... seen from above, clockwise 120 from north.
    let (w, h, sky) = relay_art::render::exr::read(&first.iter().find(|f| f.0 == "T_MyVale_Sky.exr").unwrap().1).unwrap();
    assert_eq!((w, h), (4096, 2048));
    let way = |k: usize| scene["sky"]["sun"]["way"][k].as_f64().unwrap();
    // The sky is brightest round its sun: where the picture has it is where the light comes from, in the engine's own ways.
    let to = [-way(0), -way(1), -way(2)];
    let at = [((to[0]).atan2(-to[1]) / std::f64::consts::TAU + 0.5).rem_euclid(1.), to[2].acos() / std::f64::consts::PI];
    let light = |u: f64, v: f64| { let c = sky[((v * h as f64) as usize).min(h - 1) * w + ((u.rem_euclid(1.) * w as f64) as usize).min(w - 1)]; c[0] + c[1] + c[2] };
    assert!(light(at[0], at[1]) > 1.5 * light(at[0] + 0.5, at[1]) && light(at[0], at[1]) > light(-at[0], at[1]), "{} {}", light(at[0], at[1]), light(at[0] + 0.5, at[1]));
    // What a cover reads of a mesh comes back out of its file.
    let land = &first.iter().find(|f| f.0 == "SM_L.glb").unwrap().1;
    let mesh = relay_art::rig::glb::read(land, "SM_L.glb").unwrap();
    assert!(String::from_utf8_lossy(land).contains("TEXCOORD_2") && mesh.mesh.layers.iter().any(|l| l.name == "color" && matches!(&l.data, relay_mesh::Data::Rgba8(c) if c.iter().any(|c| c[2] > 200 && c[3] < 140) && c.iter().any(|c| c[3] > 100))), "{:?}", mesh.mesh.layers.iter().map(|l| &l.name).collect::<Vec<_>>());
    // Again, by another process so to say: the same bytes, and the sky is not even written anew.
    out(&Service::new(Default::default()), &strewn);
    assert!(first == all(), "the same recipe is the same files");
    // What the recipe has no more is gone with the next export.
    let a = out(&s, &src(""));
    assert!(a["removed"].as_array().unwrap().iter().any(|f| f == "MyVale_SM_B.copies") && !room.join("out/MyVale_SM_B.copies").exists(), "{a}");
    // Godot is told what it does not get.
    let a = s.handle(&json!({"op": "export", "root": &*room, "recipe": "my_vale.star", "dir": "godot", "engine": "godot"}));
    assert!(a["notes"].to_string().contains("goes to Unreal only"), "{a}");
}

/// A place on turf, as short as one is written.
const LAWN: &str = "tex.cover('Land', 'valley')\nl = Asset('SM_L')\nl.add(world.terrain(120, 4, 'hills', seed = 2, tris = 40000), 'Land')\nl.done()\nw = Asset('SM_Wall')\nw.add(world.ruin(world.window(4), seed = 3))\nw.done()\np = world.place(l, eye = (0, -20), look = (0, 20)WILD)\np.put(w, at = (0, -6))\n";

#[test]
fn before_the_eye_the_ground_is_grown_over_by_itself() {
    let lay = |more: &str| {
        let e = Engine::default();
        let (r, o, _) = e.build("p.star", &LAWN.replace("WILD", more), &[]).unwrap_or_else(|e| panic!("{e}"));
        let names: Vec<String> = r.assets.iter().map(|a| a.name.clone()).collect();
        let n = r.place.as_ref().unwrap().items.len();
        (names, n, o.len(), r)
    };
    let (names, n, _, r) = lay("");
    for want in ["SM_NearSward1", "SM_NearStone1", "SM_NearBlock1_Wall", "SM_NearMoss"] { assert!(names.iter().any(|n| n == want), "no {want}: {names:?}") }
    // Grass, stones small and large, herbs, ferns, twigs and bushes; blocks, crumbs and moss at the ruin's foot; and about every stone the earth
    // heaped against it, with grass, small stones and herbs in it. Its bark and carving are painted as they are.
    assert_eq!(n, 16, "one put, eight strewn before the eye, three by the wall, four about each stone");
    assert!(r.covers.iter().any(|c| c.name == "Carved"), "what was carved has its stone by itself");
    let (names, n, ..) = lay(", wild = 0");
    assert!(n == 1 && !names.iter().any(|n| n.starts_with("SM_Near")), "wild=0 leaves the ground bare: {names:?}");
    assert!(fault(&LAWN.replace("WILD", ", wild = 9")).contains("wild"));
}

const STREET: &str = "l = Asset('SM_L')\nl.add(solid.box((90, 90, 1), at = (0, 0, -.5)), 'Ground')\nl.done()\nh = Asset('SM_H')\nh.add(world.house('plaster', seed = 1))\nh.done()\np = world.place(l, eye = (0, -4), look = (0, 30))\np.row([h], [(0, -10), (0, 22)], wide = 7)\n";

#[test]
fn a_street_of_houses_has_a_kerb_and_an_end() {
    let text = STREET;
    let count = |text: &str| { let r = relay_art::eval("p.star", text).unwrap_or_else(|e| panic!("{e}")); (r.assets.iter().filter(|a| a.name.starts_with("SM_NearKerb")).count(), r.place.unwrap().items.len()) };
    // The houses, kerbs on both sides, ropes over it, goods by the walls, bins, sacks and boards between them, and the houses across its end.
    assert_eq!(count(text), (5, 6));
    // Something put there is its end; what stands by a wall then is the recipe's own to say.
    assert_eq!(count(&format!("{text}p.put(h, at = (0, 34))\n")), (5, 4));
}

#[test]
fn a_rock_has_the_triangles_done_asks() {
    let faces = |done: &str| Engine::default().build("r.star", &format!("a = Asset('SM_R')\na.add(world.rock(2, 'crag'), 'Rock')\na.done({done})\n"), &[]).unwrap().1[0].built.finished.mesh.faces();
    let (own, few) = (faces(""), faces("tris = 1500"));
    assert!(own > 4000 && (1200..=1650).contains(&few), "{own} by itself, {few} of 1500 asked");
}

/// Nobody who wrote one line for a house, or none for a kerb, can mend how the tool made it: a finding there is noise.
#[test]
fn what_the_tool_built_itself_is_not_the_recipes_fault() {
    let text = format!("{STREET}g = Asset('SM_Goods')\ng.add(world.goods(3, seed = 2))\ng.done()\n");
    let (r, out, _) = Engine::default().build("p.star", &text, &[]).unwrap();
    assert!(out.iter().any(|o| o.name.starts_with("SM_NearKerb")) && out.iter().any(|o| o.name == "SM_H"));
    let cfg = relay_art::check::Config::default();
    let told: Vec<String> = out.iter().filter(|o| o.name != "SM_L").flat_map(|o| {
        let c = relay_art::check::check(&o.built, r.assets.iter().find(|a| a.name == o.name), cfg.rules_for(&o.name));
        c.findings.iter().map(|f| format!("{}: {} {}", o.name, f.check, f.message)).collect::<Vec<_>>()
    }).collect();
    assert!(told.is_empty(), "{told:#?}");
}

#[test]
fn a_stone_lies_in_the_ground_with_earth_about_it() {
    let text = "tex.cover('Land', 'valley')\nl = Asset('SM_L')\nl.add(world.terrain(120, 4, 'hills', seed = 2, tris = 40000), 'Land')\nl.done()\nb = Asset('SM_Boulder')\nb.add(world.rock(2, 'boulder', seed = 4), 'Rock')\nb.done()\np = world.place(l, eye = (0, -20), look = (0, 20))\np.strew(b, n = 12, keep = 6, far = (4, 30))\n";
    let e = Engine::default();
    let (r, o, _) = e.build("p.star", text, &[]).unwrap_or_else(|e| panic!("{e}"));
    let built = |name: &str| o.iter().find(|a| a.name == name).map(|a| a.built.clone());
    let laid = relay_art::place::lay(r.place.as_ref().unwrap(), &r, &|n: &str| built(n)).unwrap();
    let of = |n: &str| laid.strewn.iter().filter(|s| s.mesh == n).flat_map(|s| s.twins.iter()).collect::<Vec<_>>();
    let land = built("SM_L").unwrap();
    let ground = |x: f32, y: f32| land.finished.mesh.positions.iter().map(|p| ((p[0] - x).hypot(p[1] - y), p[2])).min_by(|a, b| a.0.total_cmp(&b.0)).unwrap().1;
    let stones = of("SM_Boulder");
    assert!(stones.len() >= 6);
    for s in &stones { assert!(s.xf[2][3] < ground(s.xf[0][3], s.xf[1][3]) - 0.15, "a boulder of two metres stands on the ground at {:?}", s.xf) }
    let heaps = of("SM_NearHeap");
    let bare = stones.iter().filter(|s| !heaps.iter().any(|h| (h.xf[0][3] - s.xf[0][3]).hypot(h.xf[1][3] - s.xf[1][3]) < 1.)).count();
    assert!(bare * 4 <= stones.len(), "{bare} of {} have no earth about them", stones.len());
}

#[test]
fn water_runs_over_steps() {
    let (_, o, _) = Engine::default().build("p.star", "s = world.stairs('stone', height = 1.6, width = 4, run = 3.6, steps = 8)\na = Asset('SM_S')\na.add(s)\na.done()\nw = Asset('SM_W')\nw.add(world.water(s, width = 2.4).solid('Water'), 'Water')\nw.done(collide = 'none')\n", &[]).unwrap_or_else(|e| panic!("{e}"));
    let w = &o[1].built.report;
    assert!(w.bbox_max[2] > 1.6 && w.bbox_max[2] < 1.72 && w.bbox_min[2] > -0.2, "{w:?}");
    assert!(w.bbox_max[0] - w.bbox_min[0] < 2.8 && w.bbox_min[1] < -0.5, "{w:?}");
    assert!(fault("l = world.terrain(100, 4, 'hills', streams = [(0, 0)])\nworld.water(l, width = 2)\n").contains("width"));
}

#[test]
fn a_brook_beside_steps_comes_down_over_them() {
    let e = Engine::default();
    let at = |x: i32| {
        let r = e.recipe("p.star", &format!("l = Asset('SM_L')\nl.add(world.terrain(80, 2, 'hills', seed = 3, streams = [{{'at': [(6, 40), (6, -40)], 'width': 2}}]), 'Land')\nl.done()\ns = Asset('SM_S')\ns.add(world.stairs('stone', height = 1, width = 5, run = 2.6, steps = 6))\ns.done()\np = world.place(l, eye = (0, -12), look = (0, 0))\np.put(s, at = ({x}, 0))\n")).unwrap_or_else(|e| panic!("{e}"));
        let l = e.level(None, &r).unwrap_or_else(|e| panic!("{e}"));
        let one = |n: &str| l.placed.iter().find(|p| p.mesh == n).map(|p| p.at);
        (one("SM_NearRun"), one("SM_S"))
    };
    let (run, steps) = at(0);
    assert!(run.is_some() && run == steps, "{run:?} {steps:?}");
    assert_eq!(at(-25).0, None);
}

#[test]
fn a_hill_does_not_keep_a_low_sun_from_all_of_the_land() {
    let e = Engine::default();
    let sun = |sky: &str| {
        let r = e.recipe("p.star", &format!("l = Asset('SM_L')\nl.add(world.terrain(400, 2, 'hills', seed = 3), 'Land')\nl.done()\nm = Asset('SM_M')\nm.add(world.terrain(500, 300, 'mountains', seed = 9), 'Peak')\nm.done()\np = world.place(l, eye = (0, -150), look = (0, 0), wild = 0)\np.put(m, at = (0, 420), z = -10)\np.sky('dawn', {sky})\n")).unwrap_or_else(|e| panic!("{e}"));
        e.level(None, &r).unwrap_or_else(|e| panic!("{e}")).sun
    };
    let went = sun("sun = (0, 5)").expect("it stood behind the mountain");
    assert!(went[0].abs() > 5. || went[1] > 5., "{went:?}");
    assert_eq!(sun("sun = (0, 5), hold = True"), None);
    assert_eq!(sun("sun = (180, 10)"), None);
}

/// What an asset's file says of one of its materials.
fn said(b: &relay_art::engine::Built, mat: &str) -> serde_json::Value {
    let n = u32::from_le_bytes(b.glb[12..16].try_into().unwrap()) as usize;
    let v: serde_json::Value = serde_json::from_slice(&b.glb[20..20 + n]).unwrap();
    v["materials"].as_array().unwrap().iter().find(|m| m["name"].as_str().is_some_and(|n| n.ends_with(mat))).unwrap_or_else(|| panic!("no {mat} in {v}")).clone()
}

#[test]
fn needles_and_ivy_are_pictures_light_comes_through() {
    let (r, o, _) = Engine::default().build("p.star", "a = Asset('SM_F')\na.add(world.tree('spruce', height = 9, seed = 2))\na.done(collide = 'none', ao = 0)\nw = solid.box((4, .4, 3), at = (0, 0, 1.5))\ni = Asset('SM_I')\ni.add(world.ivy(on = w, height = 2.5, width = 2), mats = {'Leaves': 'Ivy'})\ni.done(collide = 'none', ao = 0)\n", &[]).unwrap_or_else(|e| panic!("{e}"));
    for (b, name, cut) in [(&o[0].built, "Leaves", true), (&o[1].built, "Ivy", false)] {
        let m = said(b, name);
        assert!(m["pbrMetallicRoughness"]["baseColorTexture"].is_object() && m["normalTexture"].is_object(), "{name} has its picture: {m}");
        assert_eq!(m["alphaMode"] == "MASK", cut, "only needles have light between them: {m}");
        assert!(m["doubleSided"] == true && m["extensions"]["KHR_materials_diffuse_transmission"].is_object(), "{m}");
    }
    assert!(r.assets.len() == 2);
}

#[test]
fn conifers_differ_and_are_cheap_from_afar() {
    let tree = |seed: u32| Engine::default().build("t.star", &format!("a = Asset('SM_T')\na.add(world.tree('spruce', height = 18, seed = {seed}))\na.done(lods = 'auto', collide = 'none', ao = 0)\n"), &[]).unwrap_or_else(|e| panic!("{e}")).1[0].built.clone();
    let all: Vec<_> = (1..5).map(tree).collect();
    // How far out the lowest green is, and how wide it is: no two the same.
    let wide: Vec<f32> = all.iter().map(|b| b.report.bbox_max[0] - b.report.bbox_min[0]).collect();
    let (lo, hi) = wide.iter().fold((f32::MAX, 0f32), |a, w| (a.0.min(*w), a.1.max(*w)));
    assert!(hi > lo * 1.12, "{wide:?}");
    for b in &all {
        let n: Vec<usize> = std::iter::once(b.finished.mesh.triangles()).chain(b.lods.iter().map(|l| l.0)).collect();
        assert!(n.len() > 2 && n.windows(2).all(|w| w[1] < w[0]) && n[n.len() - 1] * 12 < n[0], "{n:?}");
    }
}

#[test]
fn joints_come_from_the_stones_or_from_their_picture_and_never_from_both() {
    let r = Engine::default().recipe("p.star", "tex.cover('Stone', 'mossy masonry')\ntex.cover('Flat', 'mossy masonry')\na = Asset('SM_A')\na.add(world.wall('ashlar', length = 3, height = 2, seed = 3))\na.add(world.column('doric', height = 3, width = .6).move(at = (5, 0, 0)))\na.done()\nb = Asset('SM_B')\nb.box((3, 1, 2), at = (0, 0, 1), mat = 'Flat')\nb.done()\n").unwrap_or_else(|e| panic!("{e}"));
    let laid = |m: &str| r.covers.iter().find(|c| c.name == m).unwrap().coats.iter().map(|c| c.tile.clone()).collect::<Vec<_>>();
    assert!(laid("Stone").iter().all(|t| !t.contains("Masonry")), "{:?}", laid("Stone"));
    assert!(laid("Flat").iter().any(|t| t.contains("Masonry")), "a plain box has no joints but those: {:?}", laid("Flat"));
}

#[test]
fn a_fall_down_steps_stays_on_them_and_wets_the_stone() {
    let steps = "s = world.stairs('stone', height = 1.5, width = 4, run = 3.6, steps = 7)\na = Asset('SM_S')\na.add(s)\na.done()\n";
    let run = |call: &str| Engine::default().build("p.star", &format!("{steps}w = Asset('SM_W')\nw.add(world.falls(on = s{call}))\nw.done(collide = 'none')\n"), &[]).unwrap_or_else(|e| panic!("{call}: {e}")).1[1].built.clone();
    let (w, pool) = (run(", height = 1.5"), run(", pool = .2, width = 2"));
    // It was thrown 37 m out.
    assert!(w.report.bbox_min[1] > -2. && w.report.bbox_max[1] < 3.8, "{:?}", w.report);
    assert!(pool.report.bbox_min[1] < -1.2 && pool.report.bbox_min[1] > -3.2, "its foam lies on the pool before them: {:?}", pool.report);
    assert_eq!(said(&w, "Wet")["alphaMode"], "BLEND");
    assert!(fault(&format!("{steps}world.falls(on = s, height = 4)\n")).contains("as high as they are"));
    assert!(fault(&format!("{steps}world.falls(on = s, top = .5)\n")).contains("top"));
}

#[test]
fn a_floor_takes_a_tile_of_the_recipe_by_its_name() {
    let (room, s) = (Room::new("floor"), Service::new(Default::default()));
    let src = "tex.tile('T_Slab', tex.like('brick', color = '#a01808'), metres = 1, size = 256)\na = Asset('SM_B')\na.box((.2, .2, .2), at = (0, 0, .1), mat = 'Grey')\na.done()\n";
    let look = |floor: serde_json::Value| picture(&room, &s, src, json!({"floor": floor, "camera": {"turn": 20, "tilt": 40}})).0;
    let (by, said) = (look(json!("T_Slab")), look(json!({"mat": {"tile": "T_Slab"}})));
    let c = mean(&by, [0.1, 0.7, 0.9, 1.]);
    assert!(by == said && c[0] > c[2] * 1.4, "{c:?}");
    let a = s.handle(&json!({"op": "render", "root": &*room, "path": "p.star", "size": [96, 54], "floor": "T_Slob"}));
    assert!(a["ok"] == false && a.to_string().contains("T_Slab"), "{a}");
}

#[test]
fn clumps_leave_clearings_and_trees_end_below_the_peaks() {
    let e = Engine::default();
    let r = e.recipe("p.star", "l = Asset('SM_L')\nl.add(world.terrain(900, 300, 'mountains', seed = 4, res = 257), 'Land')\nl.done(tris = 40000)\nt = Asset('SM_T')\nt.add(world.tree('spruce', height = 12))\nt.done(collide = 'none')\np = world.place(l, eye = (0, -400), look = (0, 0), wild = 0)\np.strew(t, n = 6000, slope = (0, 60), clump = .8, patch = 60, keep = 3, seed = 2)\np.sky('dawn')\n").unwrap_or_else(|e| panic!("{e}"));
    let l = e.level(None, &r).unwrap();
    let at: Vec<[f32; 3]> = l.strewn.iter().find(|s| s.mesh == "SM_T").unwrap().twins.iter().map(|t| t.xf.map(|r| r[3])).collect();
    assert!(at.len() > 500, "{}", at.len());
    let top = at.iter().map(|p| p[2]).fold(f32::MIN, f32::max);
    assert!(top < 230., "the highest stands at {top} of 300 m");
    // Squares of 30 m that hold many, and many that hold none.
    let mut n = std::collections::HashMap::<(i32, i32), usize>::new();
    for p in &at { *n.entry(((p[0] / 30.).floor() as i32, (p[1] / 30.).floor() as i32)).or_default() += 1 }
    let mut n: Vec<usize> = n.into_values().collect();
    n.sort();
    assert!(n[n.len() * 9 / 10] > 4 * n[n.len() / 4].max(1), "{n:?}");
    // Among mountains there are more of them behind.
    assert_eq!(r.place.as_ref().unwrap().sky.as_ref().unwrap()["ranges"], 1.);
}

/// What lies near by itself brings a stuff called Water too: a brook of the recipe is still a stream's water, not bare glass.
#[test]
fn a_brook_by_steps_keeps_its_own_water() {
    let r = relay_art::eval("p.star", r#"
vale = world.terrain(140, 9, "hills", seed=5, pads=[(0, 2, 13)], streams=[{"at": [(0, -2.4), (.6, -8), (-3, -22), (-2, -60)], "width": 2.6, "depth": .35, "falls": 2, "stones": 1}])
tex.cover("Land", "forest")
land = Asset("SM_Land"); land.add(vale, "Land"); land.done()
brook = Asset("SM_Brook"); brook.add(world.water(vale)); brook.done(collide="none")
steps = Asset("SM_Steps"); steps.add(world.stairs("stone", height=1.5, width=3.4, run=3.6, steps=7)); steps.done()
p = world.place(land, eye=(3, -14), look=(0, 0, 4.2))
p.put(brook)
p.put(steps, at=(-1.7, -2.6))
"#).unwrap_or_else(|e| panic!("{e}"));
    assert!(r.assets.iter().any(|a| a.name == "SM_NearRun"), "water comes down the steps");
    assert!(r.waters.iter().any(|w| w.name == "Water"), "{:?}", r.waters.iter().map(|w| &w.name).collect::<Vec<_>>());
}

/// Slabs that stand off a slope are told before anybody looks, and not when they lie on it.
#[test]
fn a_slab_that_hovers_is_told() {
    let told = |more: &str| {
        let e = Engine::default();
        let (r, _, _) = e.build("p.star", &format!("tex.cover('Land', 'valley')\nl = Asset('SM_L')\nl.add(world.terrain(120, 26, 'hills', seed = 2, tris = 40000), 'Land')\nl.done()\ns = Asset('SM_Slab')\ns.add(solid.box((1.2, 1.2, .08)), 'Clay')\ns.done()\np = world.place(l, eye = (0, -10), look = (0, 20), wild = 0)\np.strew(s, per_m2 = .2, far = (0, 28), slope = (22, 60), seed = 3, {more})\n"), &[]).unwrap_or_else(|e| panic!("{e}"));
        e.level(None, &r).unwrap().said.iter().any(|n| n["note"].as_str().is_some_and(|n| n.contains("SM_Slab") && n.contains("hang")))
    };
    assert!(told("tilt = 0") && !told("tilt = 1"));
}
