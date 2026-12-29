//! What an export says of a whole place besides its files (relay-art's `manifest.json`): materials that are laid on by
//! rule, water, and the place itself with its copies, its sky and its fog. `unreal_py/art_grown.py` builds the
//! materials, `unreal_py/art_place.py` stands the place up; this file reads and names what they are given.

use super::*;

/// The manifest beside a file; Null where there is none.
pub(super) fn beside(folder: &Path) -> Value {
    std::fs::read(folder.join("manifest.json")).ok().and_then(|text| serde_json::from_slice(&text).ok()).unwrap_or(Value::Null)
}

fn near(value: &Value, or: f64) -> f64 { (value.as_f64().unwrap_or(or) * 1e4).round() / 1e4 }

fn color(value: &Value) -> Vec<f64> { (0..3).map(|n| near(&value[n], 0.)).collect() }

/// The parameters of a cover's or a water's own material, by its name in the manifest, as M_Art_Cover, M_Art_Water
/// and M_Art_Falls have them; None for any other material.
pub(super) fn laid(manifest: &Value, name: &str) -> Option<Value> {
    let of = |list: &str| manifest[list].as_array().into_iter().flatten().find(|one| one["name"] == name);
    if let Some((_, sheet)) = manifest["textures"].as_object().into_iter().flatten().find(|(called, one)| one["marks"].is_object() && mark(called) == name) { return Some(decal(sheet)); }
    if let Some(cover) = of("covers") {
        let mut out = json!({
            "kind": "Cover", "Along": f64::from(u8::from(cover["along"] == true)), "Bands": near(&cover["bands"], 0.), "Band": near(&cover["band"], 6.), "Streaks": near(&cover["streaks"], 0.), "Stain": color(&cover["stain"]),
            "Uneven": near(&cover["uneven"], 0.), "Wear": near(&cover["wear"], 0.), "Dirt": near(&cover["dirt"], 0.), "Wet": near(&cover["wet"], 0.), "WetOn": f64::from(u8::from(cover["wet"].is_number())),
            "Seed": near(&cover["seed"], 1.), "Rain": near(&cover["rain"], 0.),
        });
        let mut maps = serde_json::Map::new();
        for (at, name) in ["Base", "Over1", "Over2", "Over3"].iter().enumerate() {
            let coat = &cover["coats"][at];
            let Some(tile) = coat["tile"].as_str() else {
                // One that is left from an earlier import of it lies there no more.
                out[format!("{name}Metres")] = json!(0.);
                continue;
            };
            let mut say = |what: &str, value: Value| out[format!("{name}{what}")] = value;
            say("Metres", json!(near(&coat["metres"], 1.)));
            say("Mean", json!(color(&coat["mean"])));
            say("Dry", json!(near(&coat["dry"], 0.)));
            say("Far", json!(near(&coat["far"], 0.)));
            if at > 0 {
                for (what, value) in [("From", near(&coat["up"][0], 0.)), ("To", near(&coat["up"][1], 1.)), ("Share", near(&coat["share"], 1.)), ("Patch", near(&coat["patch"], 6.)), ("Ragged", near(&coat["ragged"], 0.5)),
                    ("Low", near(&coat["low"], 0.)), ("Bed", near(&coat["bed"], 0.)), ("Path", near(&coat["path"], 0.)), ("Below", near(&coat["height"][0], 0.)), ("Above", near(&coat["height"][1], 0.))] { say(what, json!(value)); }
            }
            for kind in ["BC", "N", "ORM"] { maps.insert(format!("{name}{kind}"), json!(sane(&format!("{tile}_{kind}")))); }
        }
        out["maps"] = Value::Object(maps);
        return Some(out);
    }
    let water = of("waters")?;
    let number = |key: &str, or: f64| water[key].as_f64().unwrap_or(or);
    let map = |key: &str, kind: &str| json!(sane(&format!("{}_{kind}", water[key].as_str().unwrap_or_default())));
    let mut out = json!({"Ripple": near(&water["ripple"], 1.), "Foam": near(&water["foam"], 1.), "Speed": near(&water["speed"], 1.6), "WhiteMetres": near(&water["metres"][1], 2.5)});
    if water["falls"] == true {
        out["kind"] = json!("Falls");
        out["maps"] = json!({"White": map("white", "BC"), "WhiteN": map("white", "N")});
        return Some(out);
    }
    out["kind"] = json!("Water");
    out["RippleMetres"] = json!(near(&water["metres"][0], 4.));
    out["maps"] = json!({"White": map("white", "BC"), "Ripples": map("ripples", "N")});
    // What white light is after `clear` metres, and how much light the water sends back itself (render/water.rs), as
    // what one centimetre takes and what it turns aside.
    let (clear, cloudy) = (number("clear", 1.).max(0.01), number("murk", 0.) * 1.1 / number("clear", 1.).max(0.01) / 100.);
    let fine = |x: f64| (x * 1e7).round() / 1e7;
    let of = |n: usize| water["color"][n].as_f64().unwrap_or(0.7).clamp(0.005, 1.);
    out["Absorb"] = json!((0..3).map(|n| fine(-of(n).ln() / (clear * 100.) + (1. - of(n).powf(0.7) * 0.85) * cloudy)).collect::<Vec<_>>());
    out["Scatter"] = json!((0..3).map(|n| fine(of(n).powf(0.7) * 0.85 * cloudy)).collect::<Vec<_>>());
    Some(out)
}

/// A sheet of marks is called `T_Rust`, and its material Marks_Rust: a wall may be of Rust.
fn mark(sheet: &str) -> String { format!("Marks_{}", sheet.strip_prefix("T_").unwrap_or(sheet)) }

/// What M_Art_Decal is given for a sheet: all of it. Only one with a picture of its light is of the material that has a pass more for that.
fn decal(sheet: &Value) -> Value {
    let glows = sheet["files"].as_array().into_iter().flatten().filter_map(Value::as_str).any(|file| file.contains("_E."));
    json!({"kind": if glows { "DecalGlow" } else { "Decal" }, "Cell": [0., 0., 1., 1.]})
}

/// The pictures of a sheet of marks by what each is, of the material of that name; Null for any other.
pub(super) fn drawn(manifest: &Value, name: &str) -> Value {
    let Some((_, sheet)) = manifest["textures"].as_object().into_iter().flatten().find(|(called, one)| one["marks"].is_object() && mark(called) == name) else { return Value::Null };
    let of = |end: &str| sheet["files"].as_array().into_iter().flatten().filter_map(Value::as_str).filter_map(|file| file.rsplit_once('.')).find(|(stem, _)| stem.ends_with(end)).map(|(stem, _)| sane(stem));
    json!({"color": of("_BC"), "normal": of("_N"), "orm": of("_ORM"), "glow": of("_E")})
}

/// The sheets of marks whose pictures are among these files, with where each of their marks is: left, top, width and height, as a share of the sheet.
pub(super) fn marks(files: &[PathBuf]) -> Vec<Value> {
    let folders: std::collections::BTreeSet<&Path> = files.iter().filter_map(|file| file.parent()).collect();
    let mut out = Vec::new();
    for folder in folders {
        let manifest = beside(folder);
        for (name, sheet) in manifest["textures"].as_object().into_iter().flatten() {
            if !sheet["marks"].is_object() || !sheet["files"].as_array().into_iter().flatten().filter_map(Value::as_str).any(|file| files.contains(&folder.join(file))) { continue; }
            let cells: Vec<Value> = sheet["marks"]["cells"].as_array().into_iter().flatten()
                .map(|cell| { let at = |n: usize| cell[n].as_f64().unwrap_or(0.); json!([near(&cell[0], 0.), near(&cell[1], 0.), near(&json!(at(2) - at(0)), 1.), near(&json!(at(3) - at(1)), 1.)]) }).collect();
            out.push(json!({"name": sane(&mark(name)), "special": decal(sheet), "pictures": drawn(&manifest, &mark(name)), "cells": cells}));
        }
    }
    out
}

/// What an asset stands for that is far away, and from where on, as `unreal_py/art_far.py` reads it; Null for any other.
pub(super) fn far(manifest: &Value, asset: &str) -> Value {
    let mut said = manifest["assets"].as_array().into_iter().flatten().find(|one| one["asset"] == asset).map_or(Value::Null, |one| one["far"].clone());
    for one in said.get_mut("of").and_then(Value::as_array_mut).into_iter().flatten() { if let Some(name) = one.as_str() { *one = json!(sane(name)); } }
    said
}

/// The parameters of M_Art_Far or M_Art_Turn for a picture that stands for a thing; None for a mesh, whose material is as others are.
pub(super) fn stands(far: &Value) -> Option<Value> {
    let through = near(&far["through"], 0.);
    let fine = |value: &Value| (value.as_f64().unwrap_or(0.) * 1e6).round() / 1e6;
    // What lies deep in a crown mirrors no sky.
    let mut out = json!({"Mid": color(&far["mid"]), "Reach": fine(&far["reach"]), "Views": near(&far["views"], 12.), "Cell": fine(&far["cell"][0]), "Through": through, "Shine": near(&json!(0.5 * (1. - 2.3 * through)), 0.5), "Glow": near(&far["glow"], 0.)});
    match far["is"].as_str()? {
        "impostor" => { out["kind"] = json!("Far"); out["AllRound"] = json!(f64::from(u8::from(far["all"] == true))); }
        "turning" => {
            out["kind"] = json!("Turn");
            for (key, value) in [("Frames", near(&far["frames"], 1.)), ("Wide", near(&far["wide"], 1.)), ("CellHigh", fine(&far["cell"][1])), ("Seconds", fine(&far["seconds"])), ("High", fine(&far["high"])), ("Tilt", (near(&far["tilt"], 0.).to_radians() * 1e6).round() / 1e6)] { out[key] = json!(value); }
        }
        _ => return None,
    }
    Some(out)
}

/// The places whose manifests lie beside these files, as `art_place.py` stands them up.
pub(super) fn scenes(files: &[PathBuf]) -> Result<Vec<Value>> {
    let folders: std::collections::BTreeSet<&Path> = files.iter().filter_map(|file| file.parent()).collect();
    let mut out = Vec::new();
    for folder in folders {
        let manifest = beside(folder);
        for scene in manifest["scenes"].as_array().into_iter().flatten() {
            let mut one = scene.clone();
            for copies in one["copies"].as_array_mut().into_iter().flatten() {
                let file = folder.join(copies["file"].as_str().unwrap_or_default());
                let bytes = std::fs::read(&file).with_context(|| format!("reading {}; export the whole recipe again, without assets", file.display()))?;
                anyhow::ensure!(copies["n"].as_u64() == Some(bytes.len() as u64 / 40) && bytes.len() % 40 == 0, "{} is not whole: {} bytes for {} copies of 40; export the recipe again", file.display(), bytes.len(), copies["n"]);
                copies["md5"] = json!(md5::Md5::new_with_prefix(&bytes).finalize().iter().map(|byte| format!("{byte:02x}")).collect::<String>());
                copies["asset"] = json!(sane(copies["asset"].as_str().unwrap_or_default()));
                copies["file"] = json!(file);
            }
            one["land"] = json!(sane(scene["land"].as_str().unwrap_or_default()));
            let whose = |entry: &Value| entry["recipe"].as_str().or(manifest["recipe"].as_str()).unwrap_or_default().to_string();
            one["puts"] = manifest["placed"].as_array().into_iter().flatten().filter(|put| whose(put) == whose(scene) && put["unreal"].is_object())
                .map(|put| json!({"asset": sane(put["asset"].as_str().unwrap_or_default()), "location": put["unreal"]["location"], "quat": put["unreal"]["quat"]})).collect();
            out.push(one);
        }
    }
    Ok(out)
}

/// How far wind carries the tips of a plant so many centimetres high: a blade a good part of itself, a tree's leaves a
/// hand's width. In steps, so that plants of nearly one height share a material.
pub(super) fn sways(high: f64) -> f64 { (12. * (1. - (-high / 60.).exp())).round() }
