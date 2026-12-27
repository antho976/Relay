//! What things are made of, by the C and by the Rust: materials by a name, of a file, and with what an ask says laid over them.
use crate::c::{self, Bits, List, Mem, P};
use crate::parts::{self, Keep, Luck};
use crate::read::*;
use relay_art::render::ask::{MatAsk, Sources};
use relay_art::render::material::{by_name, of_look, to_hex, Holes, Material, Picture};
use relay_art::rig::Look;
use serde_json::{json, Map, Value};
use std::ffi::{c_char, CStr, CString};
use std::sync::Arc;

type Name = *const c_char;
#[repr(C)] #[derive(Clone, Copy)] struct Mat { mat: c::Material, guessed: bool }
#[repr(C)] struct Image { p: *const u8, n: usize }
#[repr(C)] struct CLook { materials: *const CJson, textures: *const CJson, images: List<Image> }
#[repr(C)] struct Kit { m: *mut Mem, shelf: *mut Shelf, coats: [u64; 4], threads: u32 }
#[repr(C, align(16))] struct Shelf([u64; 1024]);
#[repr(C)] struct Tile { maps: [*const c::Picture; 4], metres: f32, grain: c::GrainAt }
#[repr(C)] struct From<'a> { of: *const Files<'a>, picture: extern "C" fn(*const Files, Name, *mut *const c::Picture, *mut Name) -> bool, tile: extern "C" fn(*const Files, Name, *mut Tile, *mut Name) -> bool }
#[allow(improper_ctypes)]
extern "C" {
    fn grain_open(s: *mut Shelf);
    fn look_by_name(m: *mut Mem, n: Name) -> Mat;
    fn look_named(n: Name, out: *mut [f32; 3]) -> bool;
    fn look_hex(c: c::V3_, out: *mut [u8; 8]);
    fn look_kit(k: *mut Kit, m: *mut Mem, s: *mut Shelf, threads: u32);
    fn look_of(k: *const Kit, l: *const CLook, names: *const Name, n: usize, notes: *mut List<Name>) -> List<Mat>;
    fn look_onto(m: *mut Mem, a: *const CMat, was: *const Mat, from: *const From, out: *mut Mat, why: *mut Name) -> bool;
    fn ask_mat(s: *mut Star, v: *const CJson, what: Text) -> CMat;
}
fn text(p: Name) -> String { unsafe { CStr::from_ptr(p) }.to_str().unwrap().to_string() }

/// All a material says, its pictures by what is on them and its fine tiles by what they add here and there.
struct All<'a>(&'a c::Material);
impl Bits for All<'_> {
    fn bits(&self, to: &mut Vec<u64>) {
        let a = self.0;
        for l in [&a.color_map, &a.orm_map, &a.normal_map, &a.emit_map] {
            if l.of.is_null() { 0u8.bits(to); continue }
            let p = unsafe { &*l.of };
            (p.wide, p.high, l.by).bits(to);
            for x in unsafe { std::slice::from_raw_parts(p.px, p.wide * p.high * 4) } { x.bits(to) }
        }
        a.grain.of.is_null().bits(to);
        if !a.grain.of.is_null() {
            a.grain.by.bits(to);
            for i in 0..60 {
                let (uv, mut g) = (c::V2_([i as f32 * 0.137, i as f32 * 0.071 - 1.]), c::GrainAdds::default());
                a.grain.at.unwrap()(a.grain.of, uv, 0.0001, i as u8 % 53, &mut g).bits(to);
                (g.lean, g.tone, g.rough, g.share).bits(to);
                a.grain.number.unwrap()(a.grain.of, uv).bits(to);
            }
        }
        (a.color, a.alpha, a.holes, a.cut, a.metal, a.rough, a.bump, a.emit).bits(to);
        (a.coat, a.coat_rough, a.glass, a.ior, a.shine, a.thin, a.absorb, a.dye).bits(to);
        (a.soft, a.soft_on, a.over, a.sheen, a.other, a.wear, a.dirt, a.tint).bits(to);
        (a.table.is_null(), a.cover.is_null(), a.water.is_null(), a.hair, a.layered, a.burns).bits(to);
        if a.hair { (a.strips.dense, a.strips.shine, a.strips.wet, a.strips.thin, a.strips.kind).bits(to) }
    }
}
fn alike(rust: &Material, c: &Mat, what: &dyn Fn() -> String) {
    let mut k = Keep::default();
    assert_eq!(rust.name, text(c.mat.name), "{}", what());
    assert_eq!(rust.guessed, c.guessed, "{}", what());
    c::same(what, &All(&parts::material(rust, &mut k)), &All(&c.mat));
}

const NAMES: &[&str] = &["M_Gold_Trim", "BlackSteel", "rosegold-red", "GlassFrosted", "Window Glass", "sea_water", "RedPlastic", "Skin", "Head", "DarkSkin", "\u{212a}nit wool", "O\u{130}l paint", "Türe", "", "violet", "Wick", "SHINGLE", "mushroomcap", "mushroom", "Hair", "lens", "titanium", "tireRubber", "brass_bLue"];
pub fn names() {
    let (mut m, mut r) = (Mem::new(), Luck(5));
    let src = std::fs::read_to_string(concat!(env!("CARGO_MANIFEST_DIR"), "/src/render/material.rs")).unwrap();
    let mut words: Vec<String> = src.split("(\"").skip(1).filter_map(|s| s.split('"').next()).filter(|w| w.chars().all(char::is_alphanumeric)).map(str::to_string).collect();
    words.extend(NAMES.iter().map(|s| s.to_string()));
    let mut n = 0;
    for i in 0..60_000 {
        let name = if i < words.len() { words[i].clone() } else { let mut s = String::new(); for _ in 0..1 + r.of(3) { let w = &words[r.of(words.len())]; s += &if r.odd(3) { w.to_uppercase() } else { w.clone() }; s += ["", "_", "-", " ", "."][r.of(5)] } s };
        let own = CString::new(name.clone()).unwrap();
        alike(&by_name(&name), &unsafe { look_by_name(&mut *m, own.as_ptr()) }, &|| name.clone());
        let (a, mut b) = (relay_art::render::material::named(&name), [0.; 3]);
        assert_eq!(a.is_some(), unsafe { look_named(own.as_ptr(), &mut b) }, "{name}");
        n += 1;
    }
    for _ in 0..200_000 { let (c, mut o) = (r.v3(1.2), [0u8; 8]); unsafe { look_hex(c::V3_(c), &mut o) }; assert_eq!(to_hex(c).as_bytes(), &o[..7]) }
    println!("{n} names");
}

fn png(r: &mut Luck) -> Vec<u8> {
    let (w, h) = (1 + r.of(18) as u32, 1 + r.of(18) as u32);
    let (kind, n) = [(png::ColorType::Rgba, 4), (png::ColorType::Rgb, 3), (png::ColorType::Grayscale, 1), (png::ColorType::GrayscaleAlpha, 2)][r.of(4)];
    let deep = r.odd(3);
    let px: Vec<u8> = (0..w as usize * h as usize * n * if deep { 2 } else { 1 }).map(|_| r.next() as u8).collect();
    let mut out = Vec::new();
    let mut e = png::Encoder::new(&mut out, w, h);
    e.set_color(kind);
    e.set_depth(if deep { png::BitDepth::Sixteen } else { png::BitDepth::Eight });
    e.write_header().unwrap().write_image_data(&px).unwrap();
    out
}
fn webp(r: &mut Luck) -> Vec<u8> {
    let (w, h) = (1 + r.of(40), 1 + r.of(40));
    let (kind, n) = [(image_webp::ColorType::Rgba8, 4), (image_webp::ColorType::Rgb8, 3), (image_webp::ColorType::L8, 1)][r.of(3)];
    let px: Vec<u8> = (0..w * h * n).map(|i| if r.odd(3) { r.next() as u8 } else { (i / 7) as u8 }).collect();
    let mut out = Vec::new();
    image_webp::WebPEncoder::new(&mut out).encode(&px, w as u32, h as u32, kind).unwrap();
    out
}
fn number(r: &mut Luck) -> Value { match r.of(9) { 0 => json!("a"), 1 => json!(null), 2 => json!(r.of(4)), 3 => json!(-(r.of(4) as i64)), _ => json!((r.by(-0.3, 1.6) * 1000.).round() / 1000.) } }
fn some(r: &mut Luck, n: usize) -> Value { let n = if r.odd(9) { r.of(6) } else { n }; Value::Array((0..n).map(|_| number(r)).collect()) }
fn tex(r: &mut Luck, n: usize) -> Value {
    let mut t = json!({"index": r.of(n + 2)});
    if r.odd(3) { t["extensions"] = json!({"KHR_texture_transform": {"offset": some(r, 2), "scale": some(r, 2), "rotation": number(r)}}) }
    if r.odd(2) { t["scale"] = number(r) }
    if r.odd(15) { t = number(r) }
    t
}
fn file_mat(r: &mut Luck, n: usize) -> Value {
    if r.odd(6) { return [json!({"name": "a", "doubleSided": true}), json!({}), json!(null), json!(5), json!({"extras": {"relay": {"soft": 1}}})][r.of(5)].clone() }
    let (mut m, mut p, mut x, mut said) = (Map::new(), Map::new(), Map::new(), Map::new());
    if r.odd(2) { p.insert("baseColorFactor".into(), some(r, 4)); }
    if r.odd(2) { p.insert("baseColorTexture".into(), tex(r, n)); }
    if r.odd(2) { p.insert("metallicFactor".into(), number(r)); }
    if r.odd(2) { p.insert("roughnessFactor".into(), number(r)); }
    if r.odd(2) { p.insert("metallicRoughnessTexture".into(), tex(r, n)); }
    m.insert("pbrMetallicRoughness".into(), Value::Object(p));
    if r.odd(2) { m.insert("normalTexture".into(), tex(r, n)); }
    if r.odd(2) { m.insert("emissiveTexture".into(), tex(r, n)); }
    if r.odd(2) { m.insert("emissiveFactor".into(), some(r, 3)); }
    if r.odd(2) { m.insert("alphaMode".into(), json!(["MASK", "BLEND", "OPAQUE"][r.of(3)])); }
    if r.odd(3) { m.insert("alphaCutoff".into(), number(r)); }
    for (k, all) in [("KHR_materials_emissive_strength", &["emissiveStrength"][..]), ("KHR_materials_clearcoat", &["clearcoatFactor", "clearcoatRoughnessFactor"]), ("KHR_materials_transmission", &["transmissionFactor"]), ("KHR_materials_ior", &["ior"]), ("KHR_materials_specular", &["specularFactor"]), ("KHR_materials_volume", &["thicknessFactor", "attenuationDistance"]), ("KHR_materials_diffuse_transmission", &["diffuseTransmissionFactor"])] {
        if !r.odd(3) { continue }
        let mut o = Map::new();
        for a in all { if !r.odd(4) { o.insert((*a).into(), number(r)); } }
        if k.ends_with("volume") && r.odd(2) { o.insert("attenuationColor".into(), some(r, 3)); }
        x.insert(k.into(), Value::Object(o));
    }
    if r.odd(3) { x.insert("KHR_materials_sheen".into(), json!({"sheenColorFactor": some(r, 3)})); }
    m.insert("extensions".into(), Value::Object(x));
    if r.odd(2) { said.insert("soft".into(), if r.odd(2) { json!(0.0025) } else { number(r) }); }
    if r.odd(2) { said.insert("soft_on".into(), json!(r.of(90))); }
    if r.odd(3) { said.insert("other".into(), some(r, 3)); }
    if r.odd(5) { said.insert("fur".into(), json!({})); }
    if r.odd(3) { said.insert("hair".into(), if r.odd(2) { json!({"coat": true}) } else { json!({"dense": number(r), "shine": number(r), "wet": number(r), "thin": number(r), "coat": false}) }); }
    let mut e = Map::new();
    if r.odd(2) { e.insert("relay".into(), Value::Object(said)); }
    if r.odd(2) { e.insert("relay_grain".into(), json!({"library": 8 + r.of(4), "texture": r.of(n + 1), "metres": 0.5, "strength": number(r)})); }
    m.insert("extras".into(), Value::Object(e));
    Value::Object(m)
}
fn c_json(m: &mut Mem, v: &Value) -> Box<CJson> {
    let t: &'static str = Box::leak(v.to_string().into_boxed_str());
    let (mut out, mut w): (Box<CJson>, JsonWrong) = unsafe { (Box::new(std::mem::zeroed()), std::mem::zeroed()) };
    assert!(unsafe { json_read(m, t.as_ptr(), t.len(), &mut *out, &mut w) }, "{t}");
    out
}
pub fn files() {
    let (mut r, mut shelf, mut n, mut told, mut grained) = (Luck(11), Box::new(Shelf([0; 1024])), 0, 0, 0);
    unsafe { grain_open(&mut *shelf) };
    for _ in 0..6000 {
        let mut m = Mem::new();
        let images: Vec<(String, String, Vec<u8>)> = (0..1 + r.of(6)).map(|_| {
            let mut b = match r.of(5) { 0 => webp(&mut r), 1 => relay_art::tex::paint::png(&(0..32 * 32).flat_map(|_| { let a = 1 + r.of(52) as u8; [a, 1 + r.of(52) as u8, r.next() as u8, r.next() as u8] }).collect::<Vec<u8>>(), 32, png::ColorType::Rgba), _ => png(&mut r) };
            if r.odd(20) { b = b"GIF89a".to_vec() }
            (String::new(), String::new(), b)
        }).collect();
        let textures: Vec<Value> = (0..r.of(7)).map(|_| { let i = r.of(images.len() + 1); match r.of(9) { 0 => json!({}), 1 => json!({"extensions": {"EXT_texture_webp": {"source": i}}}), _ => json!({"source": i}) } }).collect();
        let names: Vec<String> = (0..1 + r.of(4)).map(|_| if r.odd(3) { "Head" } else { NAMES[r.of(NAMES.len())] }.to_string()).collect();
        let look = Look { materials: (0..r.of(names.len() + 1)).map(|_| file_mat(&mut r, textures.len())).collect(), textures, images, ..Default::default() };
        let mut notes = Vec::new();
        let a = of_look(&look, &names, &mut notes);
        let (mats, texs) = (c_json(&mut m, &json!(look.materials)), c_json(&mut m, &json!(look.textures)));
        let of: Vec<Image> = look.images.iter().map(|i| Image { p: i.2.as_ptr(), n: i.2.len() }).collect();
        let l = CLook { materials: &*mats, textures: &*texs, images: List { p: of.as_ptr().cast_mut(), n: of.len(), cap: of.len() } };
        let own: Vec<CString> = names.iter().map(|n| CString::new(n.as_str()).unwrap()).collect();
        let p: Vec<Name> = own.iter().map(|n| n.as_ptr()).collect();
        let (mut said, mut kit): (List<Name>, Kit) = (List::default(), unsafe { std::mem::zeroed() });
        let b = unsafe { look_kit(&mut kit, &mut *m, &mut *shelf, 2); look_of(&kit, &l, p.as_ptr(), p.len(), &mut said) };
        assert_eq!(a.len(), b.n);
        assert_eq!(notes, said.get().iter().map(|n| text(*n)).collect::<Vec<_>>());
        for (a, b) in a.iter().zip(b.get()) { alike(a, b, &|| format!("{} of {:?}", a.name, look.materials)); n += 1; grained += a.grain.is_some() as usize }
        told += notes.len();
    }
    println!("{n} materials of files, {grained} with fine tiles, {told} notes");
}

struct Files<'a> { pictures: &'a [(c::Picture, Arc<Picture>)], tile: &'a relay_art::render::ask::Tiled }
extern "C" fn picture(f: *const Files, name: Name, out: *mut *const c::Picture, why: *mut Name) -> bool {
    match text(name).parse::<usize>().ok().and_then(|i| unsafe { &*f }.pictures.get(i)) { Some(p) => { unsafe { *out = &p.0 }; true } None => { unsafe { *why = c"no such picture".as_ptr() }; false } }
}
extern "C" fn tile(f: *const Files, name: Name, out: *mut Tile, why: *mut Name) -> bool {
    if text(name) != "T_A" { unsafe { *why = c"no such tile".as_ptr() }; return false }
    let f = unsafe { &*f };
    let mut k = Keep::default();
    let g = parts::material(&Material { grain: f.tile.2.clone().map(|g| (g, 1.)), ..Default::default() }, &mut k).grain;
    unsafe { *out = Tile { maps: f.tile.0.each_ref().map(|p| p.as_ref().map_or(std::ptr::null(), |p| &f.pictures.iter().find(|q| Arc::ptr_eq(&q.1, p)).unwrap().0 as *const _)), metres: f.tile.1, grain: g } }
    true
}
pub fn onto() {
    let mut r = Luck(23);
    let grain: Vec<_> = (0..3).map(|_| parts::some_grain(&mut r)).collect();
    let (mut n, mut bad) = (0, 0);
    for _ in 0..40_000 {
        let mut m = Mem::new();
        let all: Vec<(c::Picture, Arc<Picture>)> = (0..4).map(|_| { let p = parts::some_picture(&mut r); let (wide, high, px) = p.whole(); (c::Picture { wide, high, px: px.as_ptr() }, p.clone()) }).collect();
        let tiled = (std::array::from_fn(|i| (!r.odd(3)).then(|| all[i].1.clone())), r.by(0., 3.), r.odd(2).then(|| grain[r.of(3)].clone()));
        let files = Files { pictures: &all, tile: &tiled };
        let mut o = Map::new();
        for _ in 0..r.of(9) {
            let k = ["like", "color", "rough", "metal", "coat", "coat_rough", "glass", "ior", "depth", "thin", "emit", "power", "soft", "sheer", "sheen", "shine", "alpha", "wear", "dirt", "color_map", "normal_map", "orm_map", "emit_map", "tile", "uvscale"][r.of(25)];
            o.insert(k.into(), match k { "like" => json!(NAMES[r.of(NAMES.len())]), "color" | "emit" | "wear" | "dirt" => json!([r.part(), r.part(), r.part()]), "thin" => json!(r.odd(2)), "tile" => json!(if r.odd(9) { "T_B" } else { "T_A" }), "ior" => json!(r.by(1., 4.)), k if k.ends_with("map") => json!(r.of(5).to_string()), _ => json!(r.part()) });
        }
        let v = Value::Object(o);
        let s = unsafe { star_open(&mut *m, std::ptr::null()) };
        let j = c_json(&mut m, &v);
        let ask = unsafe { ask_mat(s, &*j, Text { p: "m".as_ptr(), n: 1 }) };
        let rust: MatAsk = mat(&ask);
        let mut was = if r.odd(3) { by_name(NAMES[r.of(NAMES.len())]) } else { parts::some_material(&mut r, &grain) };
        if was.name.is_empty() { was.name = "x".into() }
        let picture_ = |p: &str| p.parse::<usize>().ok().and_then(|i| all.get(i)).map(|p| p.1.clone()).ok_or("no such picture".to_string());
        let tile_ = |p: &str| if p == "T_A" { Ok(tiled.clone()) } else { Err("no such tile".to_string()) };
        let a = rust.onto(&was, &Sources { picture: &picture_, tile: &tile_ });
        let mut k = Keep::default();
        let c_was = Mat { mat: parts::material(&was, &mut k), guessed: was.guessed };
        let (mut out, mut why): (Mat, Name) = unsafe { (std::mem::zeroed(), std::ptr::null()) };
        let good = unsafe { look_onto(&mut *m, &ask, &c_was, &From { of: &files, picture, tile }, &mut out, &mut why) };
        match a { Ok(a) => { assert!(good); alike(&a, &out, &|| format!("{v} onto {:?} {:?}", was.name, matches!(was.holes, Holes::Cut(_)))); n += 1 } Err(e) => { assert_eq!((good, e), (false, text(why))); bad += 1 } }
    }
    println!("{n} asks laid over a material, {bad} that could not be");
}
#[allow(dead_code)] fn unused(_: P) {}
