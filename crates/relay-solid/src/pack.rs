//! `.glb` files written: a mesh and the clips that were exported apart from it as one file with
//! only what is drawn here in it, and a design's model as a file a game takes.

use crate::file::open;
use crate::mesh::Mesh;
use crate::V3;
use serde_json::{json, Map, Value};
use std::collections::{BTreeMap, HashMap};

/// A file being put together: its numbers, and what says where each are.
#[derive(Default)]
struct Out {
    bin: Vec<u8>,
    views: Vec<Value>,
    accessors: Vec<Value>,
}

impl Out {
    fn view(&mut self, bytes: &[u8], stride: usize) -> usize {
        self.bin.resize(self.bin.len().next_multiple_of(4), 0);
        let mut view = json!({"buffer": 0, "byteOffset": self.bin.len(), "byteLength": bytes.len()});
        if stride > 0 {
            view["byteStride"] = json!(stride);
        }
        self.bin.extend(bytes);
        self.views.push(view);
        self.views.len() - 1
    }

    fn floats(&mut self, kind: &str, each: usize, numbers: &[f32]) -> usize {
        let bytes: Vec<u8> = numbers.iter().flat_map(|n| n.to_le_bytes()).collect();
        let view = self.view(&bytes, 0);
        // The reach of each is asked of corners and times, and allowed of anything.
        let end = |pick: fn(f32, f32) -> f32, from: f32| (0..each).map(|k| numbers.iter().skip(k).step_by(each).copied().fold(from, pick)).collect::<Vec<_>>();
        self.accessors.push(json!({"bufferView": view, "componentType": 5126, "count": numbers.len() / each, "type": kind, "min": end(f32::min, f32::MAX), "max": end(f32::max, f32::MIN)}));
        self.accessors.len() - 1
    }

    fn file(self, mut json: Value) -> Vec<u8> {
        let mut bin = self.bin;
        bin.resize(bin.len().next_multiple_of(4), 0);
        json["asset"] = json!({"version": "2.0", "generator": "Relay"});
        (json["bufferViews"], json["accessors"], json["buffers"]) = (json!(self.views), json!(self.accessors), json!([{"byteLength": bin.len()}]));
        let mut text = json.to_string().into_bytes();
        text.resize(text.len().next_multiple_of(4), b' ');
        let mut out = b"glTF".to_vec();
        for n in [2, (28 + text.len() + bin.len()) as u32, text.len() as u32, 0x4E4F_534A] {
            out.extend(n.to_le_bytes());
        }
        out.extend(text);
        for n in [bin.len() as u32, 0x004E_4942] {
            out.extend(n.to_le_bytes());
        }
        out.extend(bin);
        out
    }
}

/// `mesh`, a `.glb`, with the movement of each of `clips` in it under the name given: a `.glb`
/// each, whose bones are called as the mesh's are. What [`crate::read`] makes nothing of is left
/// out (how rough and how bumpy a surface is), which is most of a game's file.
pub fn join(mesh: &[u8], clips: &[(String, Vec<u8>)]) -> Result<Vec<u8>, String> {
    let from = open(mesh, &|_| None)?;
    let (mut out, mut moved) = (Out::default(), HashMap::new());
    let mut take = |out: &mut Out, at: &Value| -> Result<Option<usize>, String> {
        let Some(at) = at.as_u64() else { return Ok(None) };
        if let Some(had) = moved.get(&at) {
            return Ok(Some(*had));
        }
        let mut says = from.json["accessors"][at as usize].clone();
        if let Some(view) = says["bufferView"].as_u64() {
            let (bytes, stride) = from.view(Some(view)).ok_or("the .glb is cut short")?;
            says["bufferView"] = json!(out.view(bytes, stride));
        }
        out.accessors.push(says);
        moved.insert(at, out.accessors.len() - 1);
        Ok(Some(out.accessors.len() - 1))
    };
    let (mut materials, mut textures, mut images) = (Vec::new(), Vec::new(), Vec::new());
    let (mut sets, mut moves, mut webp) = (Vec::new(), false, false);
    for material in from.json["materials"].as_array().into_iter().flatten() {
        let look = &material["pbrMetallicRoughness"];
        // Older exports say a surface's colour and picture under this name, as `read` takes them;
        // they are written the way of today.
        let gloss = &material["extensions"]["KHR_materials_pbrSpecularGlossiness"];
        let mut kept = Map::new();
        for field in ["name", "doubleSided", "alphaMode"] {
            if !material[field].is_null() {
                kept.insert(field.into(), material[field].clone());
            }
        }
        let mut plain = json!({"metallicFactor": 0});
        if let Some(base) = [&look["baseColorFactor"], &gloss["diffuseFactor"]].into_iter().find(|base| base.is_array()) {
            plain["baseColorFactor"] = base.clone();
        }
        let picture = if look["baseColorTexture"].is_object() { &look["baseColorTexture"] } else { &gloss["diffuseTexture"] };
        // A WebP picture is the source of its extension's name, which a reader has to know.
        let texture = picture["index"].as_u64().map(|at| &from.json["textures"][at as usize]);
        let source = texture.and_then(|said| said["source"].as_u64().map(|at| (at, false)).or_else(|| Some((said["extensions"]["EXT_texture_webp"]["source"].as_u64()?, true))));
        let image = source.map(|(at, webp)| (&from.json["images"][at as usize], webp));
        if let Some(((image, own), (bytes, _))) = image.and_then(|image| Some((image, from.view(image.0["bufferView"].as_u64())?))) {
            images.push(json!({"mimeType": image["mimeType"], "bufferView": out.view(bytes, 0)}));
            let own = own || image["mimeType"] == "image/webp";
            webp |= own;
            textures.push(if own { json!({"extensions": {"EXT_texture_webp": {"source": images.len() - 1}}}) } else { json!({"source": images.len() - 1}) });
            let mut picture = picture.clone();
            picture["index"] = json!(textures.len() - 1);
            moves |= picture["extensions"]["KHR_texture_transform"].is_object();
            plain["baseColorTexture"] = picture;
        }
        sets.push(picture["extensions"]["KHR_texture_transform"]["texCoord"].as_u64().or(picture["texCoord"].as_u64()).unwrap_or(0));
        kept.insert("pbrMetallicRoughness".into(), plain);
        materials.push(Value::Object(kept));
    }
    let mut meshes = Vec::new();
    for mesh in from.json["meshes"].as_array().into_iter().flatten() {
        let mut parts = Vec::new();
        for part in mesh["primitives"].as_array().into_iter().flatten() {
            let set = part["material"].as_u64().and_then(|at| sets.get(at as usize)).copied().unwrap_or(0);
            let picture = format!("TEXCOORD_{set}");
            let mut with = Map::new();
            for name in ["POSITION", "NORMAL", picture.as_str(), "COLOR_0", "JOINTS_0", "JOINTS_1", "WEIGHTS_0", "WEIGHTS_1"] {
                if let Some(at) = take(&mut out, &part["attributes"][name])? {
                    with.insert(name.into(), json!(at));
                }
            }
            let mut kept = json!({"attributes": with});
            if let Some(at) = take(&mut out, &part["indices"])? {
                kept["indices"] = json!(at);
            }
            for field in ["material", "mode"] {
                if !part[field].is_null() {
                    kept[field] = part[field].clone();
                }
            }
            parts.push(kept);
        }
        let mut kept = json!({"primitives": parts});
        if mesh["name"].is_string() {
            kept["name"] = mesh["name"].clone();
        }
        meshes.push(kept);
    }
    let mut skins = Vec::new();
    for skin in from.json["skins"].as_array().into_iter().flatten() {
        let mut skin = skin.clone();
        if let Some(at) = take(&mut out, &skin["inverseBindMatrices"])? {
            skin["inverseBindMatrices"] = json!(at);
        }
        skins.push(skin);
    }
    let bones: HashMap<&str, usize> = from.json["nodes"].as_array().into_iter().flatten().enumerate().filter_map(|(at, node)| Some((node["name"].as_str()?, at))).collect();
    let mut animations = Vec::new();
    for (name, clip) in clips {
        let clip = open(clip, &|_| None).map_err(|why| format!("the clip {name:?}: {why}"))?;
        let (mut samplers, mut channels, mut times, mut known) = (Vec::new(), Vec::new(), HashMap::new(), false);
        for said in clip.json["animations"].as_array().into_iter().flatten() {
            for channel in said["channels"].as_array().into_iter().flatten() {
                let node = channel["target"]["node"].as_u64().and_then(|node| clip.json["nodes"][node as usize]["name"].as_str());
                let (Some(node), Some(path)) = (node.and_then(|node| bones.get(node)), channel["target"]["path"].as_str()) else { continue };
                known = true;
                let (kind, each, rest) = match path { "rotation" => ("VEC4", 4, vec![0., 0., 0., 1.]), "scale" => ("VEC3", 3, vec![1.; 3]), "translation" => ("VEC3", 3, vec![0.; 3]), _ => continue };
                let how = &said["samplers"][channel["sampler"].as_u64().unwrap_or(0) as usize];
                let (Some(at), Some(values)) = (clip.numbers(&how["input"], 1)?, clip.numbers(&how["output"], each)?) else { continue };
                // A bone that does not move says where it is at the start and the end, and nothing
                // when that is where the mesh has it.
                let still = how["interpolation"] != "CUBICSPLINE" && at.len() > 1 && values.len() >= each && values.chunks(each).all(|value| value.iter().zip(&values).all(|(a, b)| (a - b).abs() < 1e-6));
                let own: Vec<f32> = from.json["nodes"][*node][path].as_array().map(|n| n.iter().filter_map(Value::as_f64).map(|n| n as f32).collect()).unwrap_or(rest);
                if still && own.len() == each && values.iter().zip(&own).all(|(a, b)| (a - b).abs() < 1e-5) {
                    continue;
                }
                let (at, values) = if still { (vec![at[0], at[at.len() - 1]], [&values[..each], &values[..each]].concat()) } else { (at, values) };
                let key: Vec<u32> = at.iter().map(|n| n.to_bits()).collect();
                let input = *times.entry(key).or_insert_with(|| out.floats("SCALAR", 1, &at));
                let mut sampler = json!({"input": input, "output": out.floats(kind, each, &values)});
                if how["interpolation"].is_string() {
                    sampler["interpolation"] = how["interpolation"].clone();
                }
                samplers.push(sampler);
                channels.push(json!({"sampler": samplers.len() - 1, "target": {"node": node, "path": path}}));
            }
        }
        if !known {
            return Err(format!("the clip {name:?} moves none of this model's bones"));
        }
        if !channels.is_empty() {
            animations.push(json!({"name": name, "samplers": samplers, "channels": channels}));
        }
    }
    let mut json = json!({"scene": from.json["scene"], "scenes": from.json["scenes"]});
    let nodes: Vec<Value> = from.json["nodes"].as_array().into_iter().flatten().map(|node| { let mut node = node.clone(); if let Some(node) = node.as_object_mut() { node.remove("extensions"); node.remove("camera"); } node }).collect();
    for (name, held) in [("nodes", nodes), ("meshes", meshes), ("skins", skins), ("materials", materials), ("textures", textures), ("images", images), ("animations", animations)] {
        if !held.is_empty() {
            json[name] = json!(held);
        }
    }
    if json["scene"].is_null() {
        json["scene"] = json!(0);
    }
    let used: Vec<&str> = [("KHR_texture_transform", moves), ("EXT_texture_webp", webp)].into_iter().filter(|(_, used)| *used).map(|(name, _)| name).collect();
    if !used.is_empty() {
        json["extensionsUsed"] = json!(used);
    }
    if webp {
        json["extensionsRequired"] = json!(["EXT_texture_webp"]);
    }
    Ok(out.file(json))
}

/// A drawn model as a `.glb` called `name`, one mesh with a material for each of its colours.
/// `unit`: how many metres one of its units is, as a `.glb` is in metres. Its front, which is +z
/// here, is put to +x, where a game engine has an object's front. With it each material's name
/// and its colour, linear.
pub fn write(mesh: &Mesh, name: &str, unit: f32) -> (Vec<u8>, Vec<(String, [f32; 3])>) {
    let mut out = Out::default();
    // The triangles of each colour, and the first part that has it, which is what it is called by.
    let mut by: BTreeMap<[u8; 4], (u16, Vec<[u32; 3]>)> = BTreeMap::new();
    for (corners, piece) in mesh.made.corners.iter().zip(&mesh.made.piece) {
        let piece = &mesh.made.pieces[usize::from(*piece)];
        let held = by.entry(mesh.made.color[corners[0] as usize]).or_insert((piece.part, Vec::new()));
        held.0 = held.0.min(piece.part);
        held.1.push(*corners);
        if piece.open {
            held.1.push([corners[0], corners[2], corners[1]]);
        }
    }
    let mut colors: Vec<_> = by.into_iter().collect();
    colors.sort_by_key(|(_, (part, _))| *part);
    let linear = |n: u8| { let n = f32::from(n) / 255.; if n <= 0.04045 { n / 12.92 } else { ((n + 0.055) / 1.055).powf(2.4) } };
    let front = |[x, y, z]: V3| [z, y, -x];
    let (mut parts, mut materials) = (Vec::new(), Vec::new());
    let mut told: Vec<(String, [f32; 3])> = Vec::new();
    for (color, (part, faces)) in colors {
        let (mut at, mut facing, mut order, mut had) = (Vec::new(), Vec::new(), Vec::new(), HashMap::new());
        for (side, face) in faces.iter().enumerate() {
            // A sheet's back is corners of its own, that face the other way.
            let back = side > 0 && faces[side - 1] == [face[0], face[2], face[1]];
            for corner in face {
                order.push(*had.entry((*corner, back)).or_insert_with(|| {
                    at.extend(front(mesh.at[*corner as usize]).map(|n| n * unit));
                    facing.extend(front(mesh.facing[*corner as usize].map(f32::from)).map(|n| n / if back { -32767. } else { 32767. }));
                    (at.len() / 3 - 1) as u32
                }));
            }
        }
        let bytes: Vec<u8> = order.iter().flat_map(|n: &u32| n.to_le_bytes()).collect();
        let view = out.view(&bytes, 0);
        out.accessors.push(json!({"bufferView": view, "componentType": 5125, "count": order.len(), "type": "SCALAR"}));
        let indices = out.accessors.len() - 1;
        parts.push(json!({"attributes": {"POSITION": out.floats("VEC3", 3, &at), "NORMAL": out.floats("VEC3", 3, &facing)}, "indices": indices, "material": materials.len()}));
        let called = mesh.part(part).map_or("part", |part| part.id.as_deref().unwrap_or(&part.name));
        let tint = [linear(color[0]), linear(color[1]), linear(color[2]), 1.];
        let called: String = format!("M_{name}_{called}").chars().map(|c| if c.is_ascii_alphanumeric() || c == '-' { c } else { '_' }).collect();
        // Two colours of one group are two materials.
        let called = (1..).map(|n| if n == 1 { called.clone() } else { format!("{called}_{n}") }).find(|called| !told.iter().any(|(had, _)| had == called)).unwrap_or_default();
        told.push((called.clone(), [tint[0], tint[1], tint[2]]));
        materials.push(json!({"name": called, "pbrMetallicRoughness": {"baseColorFactor": tint, "metallicFactor": 0, "roughnessFactor": 0.7}}));
    }
    let file = out.file(json!({"scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": name, "mesh": 0}], "meshes": [{"name": name, "primitives": parts}], "materials": materials}));
    (file, told)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::file::tests::{square, two};
    use crate::rig::tests::{figure, lid};
    use crate::{draw, read, Shot, Sight};
    use relay_bus::design::model::Model;

    fn mesh(bytes: &[u8]) -> Mesh {
        Mesh::new(&Model::default(), Some(read(bytes, &two).unwrap()))
    }

    #[test]
    fn a_clip_exported_apart_moves_the_mesh_it_was_made_for() {
        let half = std::f32::consts::FRAC_1_SQRT_2;
        let whole = lid("LINEAR", &[0., 0., 0., 1., 0., 0., half, half]);
        let of = open(&whole, &two).unwrap();
        let mut json = of.json.clone();
        // The same file with no clip, its hinge and its lid called by name; and the clip alone,
        // in which the lid is another node.
        json.as_object_mut().unwrap().remove("animations");
        json["nodes"][0]["name"] = json!("hinge");
        let again = |json: Value| { let mut out = Out { bin: of.view(Some(0)).unwrap().0.to_vec(), ..Out::default() }; out.bin.extend(of.view(Some(1)).unwrap().0); out.bin.extend(of.view(Some(2)).unwrap().0); (out.views, out.accessors) = (json["bufferViews"].as_array().unwrap().clone(), json["accessors"].as_array().unwrap().clone()); out.file(json) };
        let still = again(json);
        let mut json = of.json.clone();
        json["nodes"] = json!([{"name": "lid"}, {"name": "other"}]);
        json["animations"][0]["channels"][0]["target"]["node"] = json!(0);
        let clip = again(json);
        assert!(mesh(&still).clips().is_empty());
        let joined = mesh(&join(&still, &[("Open".into(), clip.clone()), ("Again".into(), clip)]).unwrap());
        assert_eq!(joined.clips().iter().map(|clip| (clip.name.as_str(), clip.length)).collect::<Vec<_>>(), [("Open", 2.), ("Again", 2.)]);
        assert_eq!(joined.posed(0, 1.).at, mesh(&whole).posed(0, 1.).at);
        assert!(join(&still, &[("Walk".into(), figure(1.))]).unwrap_err().contains("none of this model's bones"));
        // A figure whose own file has clips keeps its skin.
        assert!(read(&join(&figure(1.), &[]).unwrap(), &two).is_ok());
    }

    #[test]
    fn a_files_picture_is_kept_and_the_rest_of_its_look_is_not() {
        let joined = join(&square(), &[]).unwrap();
        let (was, now) = (mesh(&square()), mesh(&joined));
        let shot = Shot { size: [80., 80.], part: [0, 0, 80, 80], sight: Sight::Front, lit: None, bgra: false };
        assert!(draw(&was, &shot).pixels == draw(&now, &shot).pixels);
    }

    #[test]
    fn an_older_exports_colour_and_a_webp_picture_are_kept() {
        let square = square();
        let of = open(&square, &two).unwrap();
        let mut json = of.json.clone();
        json["materials"] = json!([{"extensions": {"KHR_materials_pbrSpecularGlossiness": {"diffuseFactor": [1, 0.5, 0.5, 1], "diffuseTexture": {"index": 0}}}}]);
        json["textures"] = json!([{"extensions": {"EXT_texture_webp": {"source": 0}}}]);
        json["images"][0]["mimeType"] = json!("image/webp");
        let mut out = Out { bin: (0..4).flat_map(|at| of.view(Some(at)).unwrap().0.to_vec()).collect(), ..Out::default() };
        (out.views, out.accessors) = (json["bufferViews"].as_array().unwrap().clone(), json["accessors"].as_array().unwrap().clone());
        let older = out.file(json);
        let joined = join(&older, &[]).unwrap();
        let (was, now) = (mesh(&older), mesh(&joined));
        assert_eq!((was.made.textures.len(), now.made.textures.len()), (1, 1), "its picture is read, and kept");
        let shot = Shot { size: [80., 80.], part: [0, 0, 80, 80], sight: Sight::Front, lit: None, bgra: false };
        assert!(draw(&was, &shot).pixels == draw(&now, &shot).pixels);
        let said = open(&joined, &two).unwrap().json;
        assert_eq!((&said["extensionsRequired"], &said["materials"][0]["pbrMetallicRoughness"]["baseColorFactor"]), (&json!(["EXT_texture_webp"]), &json!([1, 0.5, 0.5, 1])));
    }

    #[test]
    fn a_drawn_model_is_written_to_its_size_with_a_material_for_each_colour() {
        let model: Model = serde_json::from_value(json!({"parts": [{"shape": "box", "id": "seat", "size": [40, 4, 50], "at": [0, 45, 10], "color": "#8B5A2B"},
            {"shape": "cylinder", "id": "leg", "size": [4, 45, 4], "at": [16, 0, 16], "mirror": "xz", "color": "#222"}, {"shape": "lathe", "points": [[3, 49], [4, 60]], "color": "#222"}, {"shape": "group", "id": "a.b", "parts": [{"shape": "sphere", "size": [1, 1, 1], "at": [0, 49, 0], "color": "#111"}, {"shape": "sphere", "size": [1, 1, 1], "at": [0, 49, 0], "color": "#333"}]}]})).unwrap();
        let drawn = Mesh::new(&model, None);
        let (bytes, colors) = write(&drawn, "Stool", 0.01);
        assert!(colors.len() == 4 && colors[0].0 == "M_Stool_seat" && (colors[0].1[0] - 0.258).abs() < 1e-3);
        let said = open(&bytes, &two).unwrap().json;
        assert_eq!(said["materials"].as_array().unwrap().iter().map(|m| m["name"].as_str().unwrap()).collect::<Vec<_>>(), ["M_Stool_seat", "M_Stool_leg", "M_Stool_a_b", "M_Stool_a_b_2"]);
        let back = mesh(&bytes);
        // Its front, at 35 of its units along z, is at +x.
        let (low, high) = back.bounds();
        assert!(low.iter().zip([-18., 0., -20.]).chain(high.iter().zip([35., 60., 20.])).all(|(a, b)| (a * 100. - b).abs() < 1e-3), "{low:?} {high:?}");
        // The open cup has its inside; every other triangle is there once.
        let cup = drawn.made.piece.iter().filter(|piece| drawn.made.pieces[usize::from(**piece)].open).count();
        assert!(cup > 0 && back.faces() == drawn.faces() + cup);
    }
}
