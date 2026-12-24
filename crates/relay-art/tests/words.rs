//! A stuff is said with one word, wherever it is said; what the tool adds of itself has a colour or a paint of its
//! own; and glass keeps its colour whatever is set in it.

use relay_art::engine::{Built, Engine};
use relay_art::render::material::by_name;
use relay_art::rig::Figure;
use relay_art::tex::Kind;
use std::sync::Arc;

fn built(source: &str) -> Arc<Built> {
    let (r, o, _) = Engine::default().build("w.star", source, &[]).unwrap_or_else(|e| panic!("{source}: {e}"));
    assert!(r.warnings.is_empty(), "{:?}", r.warnings);
    o[0].built.clone()
}

fn figure(source: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("w.star", source).unwrap_or_else(|e| panic!("{source}: {e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{source}: {e}")).remove(0).figure.clone()
}

fn doc(glb: &[u8]) -> serde_json::Value {
    let n = u32::from_le_bytes(glb[12..16].try_into().unwrap()) as usize;
    serde_json::from_slice(&glb[20..20 + n]).unwrap()
}

fn wrong(source: &str) -> String {
    Engine::default().build("w.star", source, &[]).err().unwrap_or_else(|| panic!("{source} was taken")).to_string()
}

#[test]
fn one_word_does_everywhere() {
    for w in ["velvet", "wool", "felt", "suede", "Leather"] {
        built(&format!(
            "a = Asset('SM_W')\na.add(cloth.rect(.4, .4, fabric='{w}', step=.05, floor=0), 'A')\na.box((.1, .1, .1), mat='B', bev=0)\n\
             a.texture({{'A': tex.like('{w}'), 'B': [tex.layer(color='brown', rough=.8, grain='{w}')]}}, size=64).done()\nmaterial('B', like='{w}')\n"
        ));
    }
    let say = wrong("a = Asset('SM_W')\na.add(cloth.rect(.4, .4, fabric='steel'), 'A').done()\n");
    assert!(say.contains("w.star:2") && say.contains("no cloth"), "{say}");
    let say = wrong("a = Asset('SM_W')\na.box((1, 1, 1), mat='A').texture({'A': tex.like('velwet')}).done()\n");
    assert!(say.contains("velvet"), "{say}");
}

#[test]
fn glass_said_once_is_painted_and_seen_through() {
    let b = built("a = Asset('SM_W')\na.add(solid.ball(.1), 'A').texture({'A': tex.like('glass', color='green')}, size=64).done()\n");
    let m = &doc(&b.glb)["materials"][0];
    assert!(m["pbrMetallicRoughness"]["baseColorTexture"].is_object() && m["extensions"]["KHR_materials_transmission"]["transmissionFactor"] == 1., "{m}");
}

#[test]
fn what_a_house_adds_has_a_colour_of_its_own() {
    let plain = by_name("Qqq").color;
    for n in ["Shingle", "Beams", "Slate", "Clay", "Curtain", "Room", "Soil", "Straw", "Carved", "Inlay", "Mortar"] {
        assert_ne!(by_name(n).color, plain, "{n}");
    }
    let c = by_name("Shingle").color;
    assert!(c[0] > c[2] * 1.5, "shingles are brown: {c:?}");
}

#[test]
fn shoes_paint_what_they_bring() {
    let b = figure("f = Figure('SK_S')\nf.human(tris=8000)\nf.shoes('combat', 'Boot')\nf.texture(tex.body(f) | {'Boot': tex.like('leather')}, size=256)\nf.done()\n");
    let maps = b.maps.as_ref().unwrap();
    assert!(maps.said.unpainted.is_empty(), "{:?}", maps.said.unpainted);
    assert!(maps.get(Kind::Color).is_some());
    // Said by the recipe, it is what the recipe says: chrome buckles stay a material of their own when material() makes them so.
    let own = figure("f = Figure('SK_S')\nf.human(tris=8000)\nf.shoes('combat', 'Boot')\nf.texture(tex.body(f) | {'Boot': tex.like('leather')}, size=256)\nf.done()\nmaterial('Steel', color='#ffffff', rough=.02, metal=1)\n");
    assert_eq!(own.maps.as_ref().unwrap().said.unpainted, ["Steel"]);
}

#[test]
fn light_goes_under_painted_skin_and_not_under_its_clothes() {
    let body = "f = Figure('SK_S')\nf.human(tris=8000)\nf.add(cloth.wear('shorts', on=f, fabric='denim'), 'Shorts')\nf.texture(tex.body(f) | {'Shorts': tex.like('denim')}, size=256)\nf.done()\n";
    let skin = relay_art::tex::grain::number("skin").unwrap();
    let soft = |more: &str| -> Vec<serde_json::Value> { doc(&relay_art::rig::glb::write(&figure(&format!("{body}{more}"))))["materials"].as_array().unwrap().iter().map(|m| m["extras"]["relay"].clone()).collect() };
    // One set for all of it, and it says where the skin is.
    let own = soft("");
    let own: Vec<_> = own.into_iter().filter(|m| m["hair"].is_null()).collect();
    assert!(own.len() == 1 && own[0]["soft"] == 0.0025 && own[0]["soft_on"] == skin, "{own:?}");
    // One that says it is wax or skin has a set to itself, as ever, soft all over.
    let said = soft("material('Skin', like='skin')\n");
    assert!(said.len() > 1 && said.iter().any(|m| m["soft"] == 0.004 && m["soft_on"].is_null()), "{said:?}");
}
