use super::*;
use serde_json::{json, Value};

/// A `.glb` of `json` over numbers, each accessor's put in, in turn.
fn file(mut json: Value, numbers: &[(&str, &[f32])]) -> Vec<u8> {
    let mut bin: Vec<u8> = Vec::new();
    let (mut views, mut says) = (Vec::new(), Vec::new());
    for (kind, held) in numbers {
        let each = match *kind { "SCALAR" => 1, "VEC2" => 2, "VEC3" => 3, "VEC4" => 4, _ => 16 };
        views.push(json!({"buffer": 0, "byteOffset": bin.len(), "byteLength": held.len() * 4}));
        says.push(json!({"bufferView": says.len(), "componentType": 5126, "count": held.len() / each, "type": kind}));
        held.iter().for_each(|n| bin.extend(n.to_le_bytes()));
    }
    (json["bufferViews"], json["accessors"]) = (json!(views), json!(says));
    let mut text = json.to_string().into_bytes();
    while !text.len().is_multiple_of(4) { text.push(b' '); }
    let mut out = b"glTF".to_vec();
    for n in [2, (28 + text.len() + bin.len()) as u32, text.len() as u32, 0x4E4F_534A] { out.extend(n.to_le_bytes()); }
    out.extend(text);
    for n in [bin.len() as u32, 0x004E_4942] { out.extend(n.to_le_bytes()); }
    out.extend(bin);
    out
}

/// The twelve triangles of a box, two metres a side, at `x`.
fn cube(x: f32) -> Vec<f32> {
    let sides: [([f32; 3], [f32; 3], [f32; 3]); 6] = [
        ([0., 0., 1.], [1., 0., 0.], [0., 1., 0.]), ([0., 0., -1.], [-1., 0., 0.], [0., 1., 0.]), ([1., 0., 0.], [0., 0., -1.], [0., 1., 0.]),
        ([-1., 0., 0.], [0., 0., 1.], [0., 1., 0.]), ([0., 1., 0.], [1., 0., 0.], [0., 0., -1.]), ([0., -1., 0.], [1., 0., 0.], [0., 0., 1.]),
    ];
    let mut out = Vec::new();
    for (n, u, v) in sides {
        for (a, b) in [(-1., -1.), (1., -1.), (1., 1.), (-1., -1.), (1., 1.), (-1., 1.)] {
            out.extend((0..3).map(|k| n[k] + u[k] * a + v[k] * b + if k == 0 { x } else { 0. }));
        }
    }
    out
}

/// Two boxes side by side, one of gold and one white, whose file says its parts; and what a game
/// bumps into, which is no part of it.
fn boxes() -> Vec<u8> {
    let (left, right, wall) = (cube(-1.5), cube(1.5), cube(9.));
    let look = |name: &str, base: [f32; 4], metal: f32| json!({"name": name, "pbrMetallicRoughness": {"baseColorFactor": base, "metallicFactor": metal, "roughnessFactor": 0.4}});
    file(json!({"asset": {"version": "2.0", "extras": {"parts": [{"name": "lid", "from": "line 4"}, {"name": "band", "from": "line 9"}, {"name": "body", "from": "line 12"}]}},
        "scenes": [{"nodes": [0, 1]}], "nodes": [{"mesh": 0}, {"mesh": 1}],
        "meshes": [{"name": "SM_Pair", "primitives": [
            {"attributes": {"POSITION": 0}, "material": 0, "extras": {"parts": [[1, 4], [0, 8]]}},
            {"attributes": {"POSITION": 1}, "material": 1, "extras": {"parts": [[2, 12]]}}]},
            {"name": "UCX_SM_Pair_00", "primitives": [{"attributes": {"POSITION": 2}}]}],
        "materials": [look("Gold", [1., 0.72, 0.3, 1.], 1.), look("White", [0.8, 0.8, 0.8, 1.], 0.)]}),
        &[("VEC3", &left), ("VEC3", &right), ("VEC3", &wall)])
}

fn read(bytes: &[u8]) -> Model {
    Model::read(bytes, &|_| None).unwrap()
}

/// The middle colour of a square of a picture, red first.
fn color(seen: &Seen, x: f32, y: f32) -> [i32; 3] {
    let (x, y) = ((x * seen.width as f32) as usize, (y * seen.height as f32) as usize);
    let at = (y * seen.width as usize + x) * 4;
    [2, 1, 0].map(|k| i32::from(seen.pixels[at + k]))
}

fn front(model: &Model, studio: &mut Studio, wide: u32, high: u32) -> View {
    let mut view = View::new(Eye { turn: 0., tilt: 0., far: 1., at: [0.; 3], flat: false });
    view.eye = studio.fit(model, &view, wide, high);
    view
}

#[test]
fn a_file_is_read_with_its_parts_and_without_what_a_game_bumps_into() {
    let model = read(&boxes());
    let parts: Vec<_> = model.parts().iter().map(|part| (part.name.as_str(), part.from.as_str(), part.material.as_str(), part.triangles)).collect();
    assert_eq!(parts, [("band", "line 9", "Gold", 4), ("lid", "line 4", "Gold", 8), ("body", "line 12", "White", 12)]);
    assert_eq!((model.numbers().triangles, model.numbers().materials), (24, 2));
    assert_eq!(model.bounds(), ([-2.5, -1., -1.], [2.5, 1., 1.]));
    assert!(Model::read(b"glTF....", &|_| None).is_err() && Model::read(b"", &|_| None).is_err());
}

#[test]
fn gold_is_gold_white_is_white_and_a_quick_picture_is_near_the_refined_one() {
    let (model, mut studio) = (read(&boxes()), Studio::new());
    let view = front(&model, &mut studio, 320, 200);
    let quick = studio.quick(&model, &view, 320, 200);
    assert_eq!((quick.width, quick.height, quick.pixels.len()), (320, 200, 320 * 200 * 4));
    for _ in 0..ENOUGH { studio.refine(&model, &view, 320, 200); }
    assert_eq!(studio.refine(&model, &view, 320, 200), ENOUGH);
    let fine = studio.picture(&model).unwrap();
    for seen in [&quick, &fine] {
        let (gold, white, dark) = (color(seen, 0.3, 0.5), color(seen, 0.7, 0.5), color(seen, 0.02, 0.05));
        assert!(gold[0] > gold[2] + 40 && gold[0] >= gold[1], "{gold:?}");
        assert!(white.iter().all(|n| *n > 150) && (white[0] - white[2]).abs() < 25, "{white:?}");
        assert!(dark.iter().all(|n| (10..40).contains(n)), "{dark:?}");
    }
    let apart: u64 = quick.pixels.iter().zip(&fine.pixels).map(|(a, b)| u64::from(a.abs_diff(*b))).sum();
    assert!(apart / (quick.pixels.len() as u64) < 6, "{}", apart as f64 / quick.pixels.len() as f64);
}

#[test]
fn a_part_is_found_under_a_point_hidden_and_followed() {
    let (model, mut studio) = (read(&boxes()), Studio::new());
    let mut view = front(&model, &mut studio, 300, 200);
    let hit = studio.pick(&model, &view, 300, 200, 210., 100.).unwrap();
    assert_eq!(model.parts()[hit.part].name, "body");
    assert!((hit.at[2] - 1.).abs() < 1e-4 && hit.at[0] > 0.5, "{hit:?}");
    assert!(studio.pick(&model, &view, 300, 200, 2., 2.).is_none());
    // Followed, it is where it was found; behind the box it is not seen.
    let back = model.spot([1.5, 0., -1.]).unwrap();
    view.pins = vec![hit.spot, back];
    let seen = studio.quick(&model, &view, 300, 200);
    let pins: Vec<Pin> = seen.pins.into_iter().map(Option::unwrap).collect();
    assert!((pins[0].x - 210.).abs() < 0.1 && (pins[0].y - 100.).abs() < 0.1 && pins[0].seen, "{pins:?}");
    assert!(!pins[1].seen);
    let white = studio.quick(&model, &view, 300, 200);
    view.hidden = vec![false, false, true];
    assert!(studio.pick(&model, &view, 300, 200, 210., 100.).is_none());
    let gone = studio.quick(&model, &view, 300, 200);
    assert!(color(&white, 0.7, 0.5)[0] > 150 && color(&gone, 0.7, 0.5)[0] < 80);
    assert!(!gone.pins[0].unwrap().seen, "what it is on is hidden");
    assert_eq!(model.part_of(model.spot_of(2).unwrap()), Some(2));
}

#[test]
fn a_studio_draws_one_model_after_another_as_a_new_one_would() {
    let lone = read(&file(json!({"asset": {"version": "2.0"}, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}], "meshes": [{"primitives": [{"attributes": {"POSITION": 0}}]}]}), &[("VEC3", &cube(0.)[..18])]));
    let (pair, mut used, mut new) = (read(&boxes()), Studio::new(), Studio::new());
    let small = front(&lone, &mut used, 90, 60);
    used.quick(&lone, &small, 90, 60);
    let view = front(&pair, &mut used, 90, 60);
    for studio in [&mut used, &mut new] { studio.refine(&pair, &view, 90, 60); }
    assert_eq!(used.picture(&pair).unwrap().pixels, new.picture(&pair).unwrap().pixels);
    assert_eq!(used.quick(&pair, &view, 90, 60).pixels, new.quick(&pair, &view, 90, 60).pixels);
    used.quick(&lone, &small, 90, 60);
}

#[test]
fn no_size_and_no_eye_breaks_it() {
    let (model, mut studio) = (read(&boxes()), Studio::new());
    let mut view = front(&model, &mut studio, 64, 64);
    (view.grid, view.person, view.picked) = (true, true, Some(1));
    for (wide, high) in [(0, 0), (1, 1), (3, 500), (65, 33)] {
        let seen = studio.quick(&model, &view, wide, high);
        assert_eq!(seen.pixels.len(), (wide.max(1) * high.max(1) * 4) as usize);
        studio.refine(&model, &view, wide, high);
        assert!(studio.picture(&model).is_some());
    }
    let fits = view.eye;
    // Inside it, on a face of it, under the floor, endlessly far, and nowhere.
    for eye in [Eye { far: 0.01, at: [1.5, 0., 0.], ..fits }, Eye { far: 0., at: [1.5, 0., 1.], ..fits }, Eye { tilt: -80., ..fits }, Eye { far: 1e30, ..fits }, Eye { far: f32::NAN, ..fits }, Eye { turn: f32::INFINITY, ..fits }, Eye { flat: true, ..fits }, Eye { tilt: 90., flat: true, ..fits }] {
        view.eye = eye;
        for mode in [Mode::Lit, Mode::Wire, Mode::Bones, Mode::Checker] {
            view.mode = mode;
            studio.quick(&model, &view, 70, 50);
            studio.refine(&model, &view, 70, 50);
            studio.pick(&model, &view, 70, 50, 35., 25.);
        }
    }
}

#[test]
fn half_a_picture_is_half_of_the_whole() {
    let (model, mut studio) = (read(&boxes()), Studio::new());
    let mut view = front(&model, &mut studio, 640, 100);
    let whole = studio.quick(&model, &view, 640, 100);
    view.across = [0., 0.5];
    let half = studio.quick(&model, &view, 640, 100);
    for y in 0..100 {
        let row = y * 640 * 4;
        assert_eq!(whole.pixels[row..row + 320 * 4], half.pixels[row..row + 320 * 4]);
    }
    assert_eq!(color(&half, 0.9, 0.5), [0, 0, 0]);
}

#[test]
fn a_face_is_blended_between_its_shapes_as_a_clip_says() {
    let card = [0., 0., 0., 2., 0., 0., 0., 1., 0.];
    let bytes = file(json!({"asset": {"version": "2.0"}, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": "head"}],
        "meshes": [{"name": "face", "primitives": [{"attributes": {"POSITION": 0}, "targets": [{"POSITION": 1}, {"POSITION": 2}]}]}],
        "animations": [{"name": "Blink", "samplers": [{"input": 3, "output": 4}, {"input": 3, "output": 5}],
            "channels": [{"sampler": 0, "target": {"node": 0, "path": "weights"}}, {"sampler": 1, "target": {"node": 0, "path": "translation"}}]}]}),
        &[("VEC3", &card), ("VEC3", &[0., 0., 1., 0., 0., 0., 0., 0., 0.]), ("VEC3", &[0., 0., 0., 0., 4., 0., 0., 0., 0.]), ("SCALAR", &[0., 1.]), ("SCALAR", &[0., 0., 1., 0.5]), ("VEC3", &[0., 0., 0., 0., 0., 0.])]);
    let (model, mut studio) = (read(&bytes), Studio::new());
    let mut view = front(&model, &mut studio, 40, 40);
    let flat = studio.room(&model, &view);
    assert_eq!(flat.1[2], 0.);
    view.pose = Some((0, 1.));
    let blended = studio.room(&model, &view);
    assert!((blended.1[2] - 1.).abs() < 1e-5 && (blended.1[1] - 2.).abs() < 1e-5, "{blended:?}");
}
