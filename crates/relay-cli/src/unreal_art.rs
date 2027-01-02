//! `ue_model` with `art`: an Art recipe, or .glb files and pictures already written, brought into the
//! game in one call, and again after each change without anything in a level losing hold of them.
//!
//! Unreal's own way back in is not safe for a file that holds more than a mesh ([`crate::unreal_sources`]
//! tells of the clips it leaves behind), and it knows a clip by its place in the file's list: with one
//! more clip before it, `reimport_asset` puts the wrong one in (`InterchangeGltfAnimation.cpp`, the uid of
//! a track; `ShouldReimportFactoryNode`). So `unreal_py/import_art.py` says itself which part of the file
//! goes into which asset, and this file says what is in it: names, bones, where they are at three moments
//! of each clip, what each picture is used as, and a digest of each part, so that what did not change is
//! left alone.

use super::*;
use md5::Digest;
use std::collections::{BTreeMap, HashSet};

#[path = "unreal_grown.rs"]
mod grown;
#[path = "unreal_eye.rs"]
mod eye;

const PY_IMPORT_ART: &str = concat!(include_str!("unreal_py/art_body.py"), "\n", include_str!("unreal_py/art_land.py"), "\n", include_str!("unreal_py/art_grown.py"), "\n", include_str!("unreal_py/art_fur.py"), "\n", include_str!("unreal_py/art_groom.py"), "\n", include_str!("unreal_py/art_far.py"), "\n", include_str!("unreal_py/art_eye.py"), "\n", include_str!("unreal_py/art_lit.py"), "\n", include_str!("unreal_py/art_place.py"), "\n", include_str!("unreal_py/art_grain.py"), "\n", include_str!("unreal_py/art_fx_looks.py"), "\n", include_str!("unreal_py/art_fx.py"), "\n", include_str!("unreal_py/art_worn.py"), "\n", include_str!("unreal_py/art_swing.py"), "\n", include_str!("unreal_py/import_art.py"));
/// The most bones of a clip whose place is held against the file, spread over the skeleton.
const LOOKED_AT: usize = 64;
/// Bringing a big character compiles its mesh, its clips and its textures.
const LONGEST: Duration = Duration::from_secs(3600);

type M4 = [[f64; 4]; 4];
/// A node's own place: moved, turned, sized, or all of it as one matrix.
type Own = ([f64; 3], [f64; 4], [f64; 3], Option<M4>);
const ONE: M4 = [[1., 0., 0., 0.], [0., 1., 0., 0.], [0., 0., 1., 0.], [0., 0., 0., 1.]];

/// `a` after `b`, as columns stand in a glTF matrix turned to rows.
fn times(a: &M4, b: &M4) -> M4 {
    std::array::from_fn(|r| std::array::from_fn(|c| (0..4).map(|k| a[r][k] * b[k][c]).sum()))
}

fn placed(t: [f64; 3], q: [f64; 4], s: [f64; 3]) -> M4 {
    let [x, y, z, w] = q;
    let turn = [
        [1. - 2. * (y * y + z * z), 2. * (x * y - z * w), 2. * (x * z + y * w)],
        [2. * (x * y + z * w), 1. - 2. * (x * x + z * z), 2. * (y * z - x * w)],
        [2. * (x * z - y * w), 2. * (y * z + x * w), 1. - 2. * (x * x + y * y)],
    ];
    std::array::from_fn(|r| if r == 3 { ONE[3] } else { std::array::from_fn(|c| if c == 3 { t[r] } else { turn[r][c] * s[c] }) })
}

/// A place in the file, in Unreal's centimetres: metres with Y up and right-handed there, Z up and
/// left-handed here (`InterchangeGltfTranslator.cpp`, `glTFToUE5Matrix`).
fn cm(p: [f64; 3]) -> [f64; 3] { [p[0] * 100., p[2] * 100., p[1] * 100.] }

fn round(value: f64) -> f64 { (value * 100.).round() / 100. }

/// A name as the engine makes an asset's of it.
fn sane(name: &str) -> String { crate::unreal_sources::asset_name(name) }

/// `SK_Man` without what stands for its kind.
fn plain(name: &str) -> &str { ["SKM_", "SK_", "SM_", "M_", "T_"].iter().find_map(|kind| name.strip_prefix(kind)).unwrap_or(name) }

/// A .glb: what it says and the bytes it says it of.
struct Glb { doc: Value, bytes: Vec<u8> }

impl Glb {
    fn read(bytes: &[u8]) -> Option<Glb> {
        if !bytes.starts_with(b"glTF") { return None; }
        let end = 20 + u32::from_le_bytes(bytes.get(12..16)?.try_into().ok()?) as usize;
        Some(Glb { doc: serde_json::from_slice(bytes.get(20..end)?).ok()?, bytes: bytes.get(end + 8..).unwrap_or_default().to_vec() })
    }

    fn list(&self, name: &str) -> &[Value] { self.doc[name].as_array().map_or(&[], Vec::as_slice) }

    fn at<'a>(&'a self, list: &str, index: &Value) -> &'a Value { index.as_u64().and_then(|at| self.list(list).get(at as usize)).unwrap_or(&Value::Null) }

    /// An accessor's rows, whole numbers as the parts of one they stand for.
    fn rows(&self, index: &Value) -> Option<Vec<Vec<f64>>> {
        let of = self.at("accessors", index);
        let view = self.at("bufferViews", &of["bufferView"]);
        let number = |value: &Value| value.as_u64().unwrap_or(0) as usize;
        let kind = of["componentType"].as_u64()?;
        let size = match kind { 5120 | 5121 => 1, 5122 | 5123 => 2, 5125 | 5126 => 4, _ => return None };
        let wide = match of["type"].as_str()? { "SCALAR" => 1, "VEC2" => 2, "VEC3" => 3, "VEC4" => 4, "MAT4" => 16, _ => return None };
        if view.is_null() || number(&view["buffer"]) != 0 || !of["sparse"].is_null() { return None; }
        let step = view["byteStride"].as_u64().map_or(size * wide, |step| step as usize);
        let from = number(&view["byteOffset"]) + number(&of["byteOffset"]);
        (0..number(&of["count"])).map(|row| (0..wide).map(|column| {
            let at = from + row * step + column * size;
            let four = self.bytes.get(at..at + size)?;
            Some(match kind {
                5120 => (four[0] as i8 as f64 / 127.).max(-1.),
                5121 => four[0] as f64 / 255.,
                5122 => (i16::from_le_bytes(four.try_into().ok()?) as f64 / 32767.).max(-1.),
                5123 => u16::from_le_bytes(four.try_into().ok()?) as f64 / 65535.,
                5125 => u32::from_le_bytes(four.try_into().ok()?) as f64,
                _ => f32::from_le_bytes(four.try_into().ok()?) as f64,
            })
        }).collect()).collect()
    }

    /// What is of one material: its corners as they stand, and its triangles.
    fn of(&self, material: usize, stand: &[M4]) -> Option<(Vec<[f64; 3]>, Vec<usize>)> {
        let (mut corners, mut faces) = (Vec::<[f64; 3]>::new(), Vec::<usize>::new());
        for (at, node) in self.list("nodes").iter().enumerate().filter(|(_, node)| !node["mesh"].is_null() && !self.hull(node)) {
            for part in self.at("meshes", &node["mesh"])["primitives"].as_array().into_iter().flatten().filter(|part| part["material"].as_u64() == Some(material as u64)) {
                let (from, rows) = (corners.len(), self.rows(&part["attributes"]["POSITION"])?);
                corners.extend(rows.iter().map(|p| std::array::from_fn::<f64, 3, _>(|n| if node["skin"].is_null() { (0..3).map(|k| stand[at][n][k] * p[k]).sum::<f64>() + stand[at][n][3] } else { p[n] })));
                // `rows` reads whole numbers as parts of one.
                let whole = match self.at("accessors", &part["indices"])["componentType"].as_u64() { Some(5121) => 255., Some(5123) => 65535., _ => 1. };
                match self.rows(&part["indices"]) { Some(order) => faces.extend(order.iter().map(|n| from + (n[0] * whole).round() as usize)), None => faces.extend(from..corners.len()) }
            }
        }
        Some((corners, faces))
    }

    /// How deep what is of one material is to look through, in cm: a ball its width, a pane how thick it is; and how
    /// much of a ball it is, 0 to 1. By how much it holds and how much face it has; None for what holds nothing, as a sheet.
    fn deep(&self, material: usize, stand: &[M4]) -> Option<(f64, f64)> {
        let (corners, faces) = self.of(material, stand)?;
        // The panes of a house are sheets, each with an edge of its own: between them lies the house, and that is not glass.
        let spot = |n: usize| corners.get(n).map(|p| p.map(|x| (x * 1e5).round() as i64));
        let mut sides = std::collections::HashMap::<_, i32>::new();
        for three in faces.as_chunks::<3>().0 { for k in 0..3 { let (a, b) = (spot(three[k]), spot(three[(k + 1) % 3])); if a < b { *sides.entry((a, b)).or_default() += 1 } else { *sides.entry((b, a)).or_default() -= 1 } } }
        if sides.values().filter(|n| **n != 0).count() * 10 > sides.len() { return None }
        let mid: [f64; 3] = std::array::from_fn(|n| corners.iter().map(|p| p[n]).sum::<f64>() / corners.len().max(1) as f64);
        let (mut holds, mut face) = (0., 0.);
        for three in faces.as_chunks::<3>().0 {
            let [a, b, c]: [[f64; 3]; 3] = std::array::from_fn(|n| corners.get(three[n]).map_or([0.; 3], |p| std::array::from_fn(|k| p[k] - mid[k])));
            let (u, v): ([f64; 3], [f64; 3]) = (std::array::from_fn(|k| b[k] - a[k]), std::array::from_fn(|k| c[k] - a[k]));
            let over: [f64; 3] = std::array::from_fn(|k| u[(k + 1) % 3] * v[(k + 2) % 3] - u[(k + 2) % 3] * v[(k + 1) % 3]);
            face += over.iter().map(|x| x * x).sum::<f64>().sqrt() / 2.;
            holds += (0..3).map(|k| a[k] * over[k]).sum::<f64>() / 6.;
        }
        // 1 for a ball, near 0 for a pane: a ball is three times as wide as its inside over its face says, a pane once.
        let ball = (std::f64::consts::PI.cbrt() * (6. * holds.abs()).powf(2. / 3.) / face.max(1e-12)).min(1.);
        Some((holds.abs() / face.max(1e-12) * (2. + 4. * ball) * 100., ball)).filter(|(deep, _)| *deep > 0.01)
    }

    /// Whether anything of one material moves with the wind: 1 in the second of its third UVs is what stands still.
    fn moves(&self, material: usize) -> bool {
        self.list("meshes").iter().flat_map(|mesh| mesh["primitives"].as_array().into_iter().flatten()).filter(|part| part["material"].as_u64() == Some(material as u64))
            .filter_map(|part| self.rows(&part["attributes"]["TEXCOORD_2"])).flatten().any(|row| row.get(1).is_some_and(|much| *much < 1.))
    }

    /// Every node's own place, as the file has it at rest.
    fn rest(&self) -> Vec<Own> {
        fn read<const N: usize>(value: &Value, or: [f64; N]) -> [f64; N] { std::array::from_fn(|n| value[n].as_f64().unwrap_or(or[n])) }
        self.list("nodes").iter().map(|node| {
            let whole = node["matrix"].as_array().map(|m| std::array::from_fn(|r| std::array::from_fn(|c| m.get(c * 4 + r).and_then(Value::as_f64).unwrap_or(0.))));
            (read(&node["translation"], [0.; 3]), read(&node["rotation"], [0., 0., 0., 1.]), read(&node["scale"], [1.; 3]), whole)
        }).collect()
    }

    fn parents(&self) -> Vec<Option<usize>> {
        let mut out = vec![None; self.list("nodes").len()];
        for (at, node) in self.list("nodes").iter().enumerate() {
            for child in node["children"].as_array().into_iter().flatten().filter_map(Value::as_u64) { if let Some(of) = out.get_mut(child as usize) { *of = Some(at); } }
        }
        out
    }

    /// Where every node stands in the scene.
    fn stand(&self, local: &[Own]) -> Vec<M4> {
        let parents = self.parents();
        let own: Vec<M4> = local.iter().map(|(t, q, s, whole)| whole.unwrap_or_else(|| placed(*t, *q, *s))).collect();
        (0..own.len()).map(|at| {
            let (mut out, mut up, mut deep) = (own[at], parents[at], 0);
            while let Some(parent) = up.filter(|_| deep < own.len()) { out = times(&own[parent], &out); up = parents[parent]; deep += 1; }
            out
        }).collect()
    }

    /// Where every node stands `at` seconds into a clip.
    fn posed(&self, clip: &Value, at: f64) -> Option<Vec<M4>> {
        let mut local = self.rest();
        for channel in clip["channels"].as_array()? {
            let sampler = &clip["samplers"][channel["sampler"].as_u64()? as usize];
            let Some(node) = channel["target"]["node"].as_u64().and_then(|node| local.get_mut(node as usize)) else { continue };
            let path = channel["target"]["path"].as_str()?;
            if path == "weights" { continue; }
            let (keys, values) = (self.rows(&sampler["input"])?, self.rows(&sampler["output"])?);
            let how = sampler["interpolation"].as_str().unwrap_or("LINEAR");
            // A spline keeps three values a key: the slope into it, itself, and the slope out.
            let value = |key: usize| if how == "CUBICSPLINE" { values.get(key * 3 + 1) } else { values.get(key) };
            let next = keys.iter().position(|key| key[0] >= at).unwrap_or(keys.len().checked_sub(1)?);
            let (before, after) = (value(next.saturating_sub(1))?, value(next)?);
            let (from, to) = (keys[next.saturating_sub(1)][0], keys[next][0]);
            let part = if to > from { ((at - from) / (to - from)).clamp(0., 1.) } else { 1. };
            let part = if how == "STEP" && part < 1. { 0. } else { part };
            let mut now: Vec<f64> = before.iter().zip(after).map(|(a, b)| a + (b - a) * part).collect();
            if path == "rotation" {
                // The short way round; between keys this close, straight and along the arc are the same to a tenth of a degree.
                let turned = before.iter().zip(after).map(|(a, b)| a * b).sum::<f64>() < 0.;
                now = before.iter().zip(after).map(|(a, b)| a * (1. - part) + if turned { -b } else { *b } * part).collect();
                let long = now.iter().map(|x| x * x).sum::<f64>().sqrt().max(1e-12);
                now.iter_mut().for_each(|x| *x /= long);
            }
            match path {
                "translation" => node.0 = now.try_into().ok()?,
                "rotation" => node.1 = now.try_into().ok()?,
                "scale" => node.2 = now.try_into().ok()?,
                _ => {}
            }
        }
        Some(self.stand(&local))
    }

    /// Whether a node is collision and not seen, by the names the engine goes by.
    fn hull(&self, node: &Value) -> bool {
        ["UCX_", "UBX_", "USP_", "UCP_"].iter().any(|kind| [&node["name"], &self.at("meshes", &node["mesh"])["name"]].into_iter().any(|name| name.as_str().is_some_and(|name| name.starts_with(kind))))
    }

    /// The shapes of the face a clip moves: each with the second it is most in, and how much.
    fn faces(&self, clip: &Value, named: &[String]) -> Vec<Value> {
        let mut out = Vec::new();
        for channel in clip["channels"].as_array().into_iter().flatten().filter(|channel| channel["target"]["path"] == "weights") {
            let sampler = &clip["samplers"][channel["sampler"].as_u64().unwrap_or(u64::MAX) as usize];
            let (Some(keys), Some(values)) = (self.rows(&sampler["input"]), self.rows(&sampler["output"])) else { continue };
            let spline = sampler["interpolation"] == "CUBICSPLINE";
            for (n, name) in named.iter().enumerate() {
                let at = |key: usize| values.get(if spline { (key * 3 + 1) * named.len() + n } else { key * named.len() + n }).map_or(0., |value| value[0]);
                let Some(most) = (0..keys.len()).max_by(|a, b| at(*a).total_cmp(&at(*b))).filter(|key| at(*key) > 0.05) else { continue };
                out.push(json!([name, keys[most][0], round(at(most))]));
            }
        }
        out
    }

    /// The name the engine gives the picture a material uses.
    fn picture(&self, used: &Value) -> Option<String> {
        let texture = self.at("textures", &used["index"]);
        let source = std::iter::once(&texture["source"]).chain(texture["extensions"].as_object().into_iter().flat_map(|all| all.values().map(|one| &one["source"]))).find(|source| !source.is_null())?;
        let image = self.at("images", source);
        [&texture["name"], &image["name"]].into_iter().find_map(|name| name.as_str().filter(|name| !name.is_empty())).map(sane)
    }

    /// The file again, header and all.
    fn whole(&self) -> Vec<u8> {
        let mut doc = self.doc.to_string().into_bytes();
        while !doc.len().is_multiple_of(4) { doc.push(b' '); }
        let size = |n: usize| (n as u32).to_le_bytes();
        [b"glTF".as_slice(), &size(2), &size(28 + doc.len() + self.bytes.len()), &size(doc.len()), b"JSON", &doc, &size(self.bytes.len()), b"BIN\0", &self.bytes].concat()
    }

    /// Parts a coat's strips: one in three stays what it was, the others get a slot of their own, that throws no shadow. Every strip drawn into the
    /// sun's map is the largest part of what a beast costs, and a third of them, each strip whole, throws the same one. {slot of the others: the coat's own}.
    /// `first`: what was parted in the first version, for a farther one; itself it says how much there has to be of them.
    fn part_strips(&mut self, first: Option<&BTreeMap<String, String>>) -> BTreeMap<String, String> {
        let fur: BTreeMap<u64, String> = self.list("materials").iter().enumerate().filter(|(_, m)| m["extras"]["relay"]["strips"].as_f64() > Some(0.) && m["alphaMode"] == "MASK").filter_map(|(at, m)| Some((at as u64, m["name"].as_str()?.to_string()))).collect();
        let worn: Vec<(usize, usize, u64)> = self.list("meshes").iter().enumerate().flat_map(|(mesh, of)| of["primitives"].as_array().into_iter().flatten().enumerate().filter_map(move |(at, part)| Some((mesh, at, part["material"].as_u64()?))))
            .filter(|(_, _, of)| fur.contains_key(of)).collect();
        let triangles: u64 = worn.iter().map(|(mesh, at, _)| self.at("accessors", &self.doc["meshes"][mesh]["primitives"][at]["indices"])["count"].as_u64().unwrap_or(0) / 3).sum();
        // A head of hair is cheap, and seen nearer than any coat.
        if first.is_none() && triangles < 40_000 { return BTreeMap::new(); }
        let (mut out, mut twins) = (BTreeMap::new(), BTreeMap::new());
        for (mesh, at, of) in worn {
            let slot = format!("{}_NoShadow", fur[&of]);
            if first.is_some_and(|first| !first.contains_key(&sane(&slot))) { continue; }
            let part = self.doc["meshes"][mesh]["primitives"][at].clone();
            let order = self.at("accessors", &part["indices"]).clone();
            let view = self.at("bufferViews", &order["bufferView"]);
            let wide = match order["componentType"].as_u64() { Some(5123) => 2, Some(5125) => 4, _ => continue };
            if part.get("mode").is_some_and(|mode| *mode != 4) || !order["sparse"].is_null() || view.is_null() { continue; }
            let number = |value: &Value| value.as_u64().unwrap_or(0) as usize;
            let (from, count) = (number(&view["byteOffset"]) + number(&order["byteOffset"]), number(&order["count"]) / 3 * 3);
            let Some(bytes) = self.bytes.get(from..from + count * wide) else { continue };
            let corners: Vec<usize> = bytes.chunks_exact(wide).map(|one| one.iter().rev().fold(0, |sum, byte| sum << 8 | *byte as usize)).collect();
            // What hangs together by its corners is one strip.
            let mut up: Vec<usize> = (0..=corners.iter().copied().max().unwrap_or(0)).collect();
            fn top(up: &mut [usize], mut n: usize) -> usize { while up[n] != n { up[n] = up[up[n]]; n = up[n]; } n }
            for three in corners.as_chunks::<3>().0 { for two in three.windows(2) { let (a, b) = (top(&mut up, two[0]), top(&mut up, two[1])); up[a.max(b)] = a.min(b); } }
            let (mut throws, mut rest) = (Vec::<u8>::new(), Vec::<u8>::new());
            for (n, three) in bytes.chunks_exact(3 * wide).enumerate() {
                let mixed = (top(&mut up, corners[n * 3]) as u32).wrapping_mul(2_654_435_761);
                if mixed < u32::MAX / 3 { throws.extend(three) } else { rest.extend(three) }
            }
            if throws.is_empty() || rest.is_empty() { continue; }
            let parted = throws.len();
            throws.extend(rest);
            self.bytes[from..from + count * wide].copy_from_slice(&throws);
            let piece = |start: usize, long: usize| { let mut one = order.clone(); (one["byteOffset"], one["count"]) = (json!(number(&order["byteOffset"]) + start), json!(long / wide)); for end in ["min", "max"] { one.as_object_mut().map(|one| one.remove(end)); } one };
            let twin = *twins.entry(of).or_insert_with(|| {
                let mut twin = self.doc["materials"][of as usize].clone();
                twin["name"] = json!(slot);
                self.doc["materials"].as_array_mut().map_or(0, |all| { all.push(twin); all.len() - 1 })
            });
            let mut other = part;
            if let Some(all) = self.doc["accessors"].as_array_mut() {
                all.extend([piece(0, parted), piece(parted, count * wide - parted)]);
                (self.doc["meshes"][mesh]["primitives"][at]["indices"], other["indices"], other["material"]) = (json!(all.len() - 2), json!(all.len() - 1), json!(twin));
            }
            if let Some(all) = self.doc["meshes"][mesh]["primitives"].as_array_mut() { all.push(other); }
            out.insert(sane(&slot), sane(&fur[&of]));
        }
        out
    }

    /// Everything the shape of the mesh is made of, wherever it lies in the file.
    fn shape(&self) -> String {
        let mut hash = md5::Md5::default();
        let mut said = Vec::new();
        for mesh in self.list("meshes") {
            for part in mesh["primitives"].as_array().into_iter().flatten() {
                let mut fields: Vec<(String, &Value)> = part["attributes"].as_object().into_iter().flatten().map(|(name, at)| (name.clone(), at)).collect();
                for (n, target) in part["targets"].as_array().into_iter().flatten().enumerate() { fields.extend(target.as_object().into_iter().flatten().map(|(name, at)| (format!("{n} {name}"), at))); }
                fields.push(("corners".into(), &part["indices"]));
                fields.sort_by(|a, b| a.0.cmp(&b.0));
                for (name, at) in fields {
                    said.push(json!([mesh["name"], name, self.at("materials", &part["material"])["name"]]));
                    for row in self.rows(at).unwrap_or_default() { for value in row { hash.update((value as f32).to_le_bytes()); } }
                }
            }
            said.push(mesh["extras"].clone());
        }
        for skin in self.list("skins") {
            said.push(skin["joints"].as_array().into_iter().flatten().map(|joint| self.at("nodes", joint)["name"].clone()).collect());
            for row in self.rows(&skin["inverseBindMatrices"]).unwrap_or_default() { for value in row { hash.update((value as f32).to_le_bytes()); } }
        }
        let nodes = self.list("nodes");
        said.extend(nodes.iter().map(|node| json!([node["name"], node["translation"], node["rotation"], node["scale"], node["matrix"]])));
        hash.update(Value::Array(said).to_string());
        hash.finalize().iter().map(|byte| format!("{byte:02x}")).collect()
    }
}

/// What a material is that no picture and no colour says: which of Unreal's ways of shading it needs,
/// and the numbers of it. None for a plain one. `deep` is how thick what is of it is, in cm, and how round.
/// `sways` is how far wind takes the tips of what has marks of its own for it.
fn special(material: &Value, deep: impl FnOnce() -> Option<(f64, f64)>, sways: impl FnOnce() -> f64) -> Option<Value> {
    let (more, own, surface) = (&material["extensions"], &material["extras"]["relay"], &material["pbrMetallicRoughness"]);
    let number = |value: &Value, or: f64| (value.as_f64().unwrap_or(or) * 1e4).round() / 1e4;
    let color = |value: &Value, or: f64| -> Vec<f64> { (0..3).map(|n| number(&value[n], or)).collect() };
    let (glass, coat, sheen) = (&more["KHR_materials_transmission"], &more["KHR_materials_clearcoat"], &more["KHR_materials_sheen"]);
    let (through, soft, seen) = (number(&more["KHR_materials_diffuse_transmission"]["diffuseTransmissionFactor"], 0.), number(&own["soft"], 0.), material["alphaMode"].as_str().unwrap_or("OPAQUE"));
    // Of a drawn look: the line round a thing, which no light falls on, and light that falls in steps.
    if own["ink"] == true { return Some(json!({"kind": "Ink"})) }
    if own["bands"].is_number() && seen == "OPAQUE" { return Some(json!({"kind": "Toon", "Steps": number(&own["bands"], 3.)})) }
    // A beast's coat, its layers or its strips: a graph of its own, that no hair of a head has.
    let cut = number(&material["alphaCutoff"], 0.5);
    // Many fish in one mesh, which the material moves: metres and beats a second, as the shader of relay-art's own for Godot has them.
    if own["swims"].is_object() {
        let (of, wide) = (&own["swims"], |n: usize| number(&own["swims"]["out"][n], 0.));
        return Some(json!({"kind": "Shoal", "Beat": number(&of["beat"], 2.), "Waves": number(&of["waves"], 1.), "Snout": wide(0), "Middle": wide(1), "Tail": wide(2), "Wing": number(&of["wing"], 0.),
            "Long": number(&of["long"], 0.3), "Around": number(&of["around"], 0.), "Drift": number(&of["drift"], 0.), "Upright": f64::from(of["up"] == true)}))
    }
    // Strips of hairs side by side by a maker's own numbers (`strands` of relay_art.py), their colours in their pictures as they are meant: finer
    // than a pixel each throws by itself. Cut there as any stuff with holes, the fine ones were gone and the thick ones paper scales.
    if own["strips"].as_f64() > Some(0.) && seen == "MASK" {
        return Some(json!({"kind": "Fur", "Cut": cut, "Strips": 1., "Side": number(&own["strips"], 2048.), "Shine": 0.4, "Dyed": 1., "Bright": 0.73, "Casts": 0.75, "Deeper": 0.92, "Richer": 0., "Uneven": 0., "Loose": 0.95, "Deep": 0.}))
    }
    if own["fur"].is_object() { return Some(json!({"kind": "Fur", "Cut": cut, "Strips": 0., "Shine": 0.1})) }
    Some(if own["hair"].is_object() {
        // Wet hair throws more back and lets less through.
        let (wet, shine) = (number(&own["hair"]["wet"], 0.), number(&own["hair"]["shine"], 1.));
        // How far one hair's roughness is from the next one's, to tell them apart by.
        let apart = number(&json!(2.5 / number(&own["hair"]["rough"], 0.6).max(0.05)), 4.2);
        // A coat's strips lie among its layers, and are lit as those.
        if own["hair"]["coat"] == true {
            let mut coat = json!({"kind": "Fur", "Cut": cut, "Strips": 1., "Side": 2048., "Shine": number(&json!((0.1 * shine + 0.4 * wet).clamp(0., 1.)), 0.1)});
            // One that a maker grew has its colour in its points, and its pictures say only what one hair has more of it than the next.
            // No light goes from hair to hair there, so that shade, and which way each turns, is taken from the pictures; and its colours are as they are meant.
            if own["tint"] == true { (coat["Dyed"], coat["Deep"], coat["Uneven"], coat["Richer"]) = (json!(1.), json!(0.6), json!(0.9), json!(0.)); }
            return Some(coat)
        }
        let open = own["hair"]["open"] == true;
        // Tight curls send light on every way: they are soft, and never dark within as hair that lies is.
        if own["hair"]["coils"] == true { return Some(json!({"kind": "Hair", "Shine": number(&json!((0.08 * shine + 0.4 * wet).clamp(0., 1.)), 0.08), "Through": number(&json!(0.5 - 0.3 * wet), 0.5), "Apart": apart, "Open": if open { 0.2 } else { 0. }, "Deep": 0.5, "Strays": 0.7})) }
        json!({"kind": "Hair", "Richer": 0.5, "Shine": number(&json!((0.04 * shine + 0.5 * wet).clamp(0., 1.)), 0.04), "Through": number(&json!(0.5 - 0.3 * wet), 0.5), "Apart": apart, "Open": if open { 1. } else { 0. }})
    } else if number(&glass["transmissionFactor"], 0.) > 0. {
        // Only one with a depth bends what is behind it. How deep it says is a word for all: the thing itself has it.
        let inside = &more["KHR_materials_volume"];
        let said = number(&inside["thicknessFactor"], 0.) * 100.;
        // The clear front of an eye bends light once, where it goes in: what it says is how deep its iris lies, and the whole ball is no lens.
        let front = material["name"].as_str().is_some_and(|name| name.to_ascii_lowercase().contains("cornea"));
        let (thick, ball) = if front { (said, 0.) } else if said > 0. { deep().unwrap_or((said, 0.)) } else { (0., 0.) };
        // A wall that is bent round, as a lamp's chimney, counts a tenth of a ball and is none: what is behind it would come out in steps.
        let ball = ball * ((ball - 0.2) / 0.3).clamp(0., 1.);
        // Plain window glass, blown or poured: green where it is looked along, and never quite clean. A lens, a gem and water are not.
        let ior = number(&more["KHR_materials_ior"]["ior"], 1.5);
        let plain = (ior - 1.5).abs() < 0.03 && ball < 0.5 && number(&glass["transmissionFactor"], 0.) >= 1. && said > 0.;
        let (edge, dust) = if plain { ([0.50, 0.70, 0.62], 0.02) } else { ([1.; 3], 0.) };
        // Glass coloured by its depth: that colour after so far, more of it further in.
        let far = inside["attenuationDistance"].as_f64().map_or(0., |far| thick / 100. / far.max(1e-6));
        let tint: Vec<f64> = color(&inside["attenuationColor"], 1.).iter().map(|depth| number(&json!(depth.powf(far)), 0.)).collect();
        json!({"kind": "Glass", "Transmission": number(&glass["transmissionFactor"], 0.), "IOR": number(&more["KHR_materials_ior"]["ior"], 1.5), "Thick": round(thick), "Round": round(ball), "Tint": tint, "Edge": edge, "Dust": dust})
    } else if seen == "BLEND" && through == 0. && (0..3).any(|n| material["emissiveFactor"][n].as_f64().unwrap_or(0.) > 0.) {
        // Light that stands in the air, cards of a flame through one another: what each sends is added up, and no lamp falls on it. One looked at along its edge is no thicker for that.
        json!({"kind": "Glow"})
    } else if seen == "BLEND" {
        // What this side throws back is the rest. But the engine lets lamps through from the far side and not the
        // sky: a quarter of `through` more here makes up for it, between too dark by day and too bright by a lamp.
        let mut film = json!({"kind": "Sheer", "Through": through, "Front": number(&json!(1. - 0.75 * through), 1.), "Sheen": color(&sheen["sheenColorFactor"], 0.)});
        // A film of water on stone: the engine mirrors the open sky in what is seen through even under a roof of trees, and it lay there as a white sheet.
        if number(&surface["roughnessFactor"], 1.) < 0.3 { film["Specular"] = json!(0.05) }
        film
    } else if through > 0. && own["marks"] == true && (surface["baseColorTexture"].is_null() || own["leaf"] == true) {
        // Leaves that are cut out as shapes: each its own shade between two, and what of it moves is said point for point.
        json!({"kind": "Plant", "Through": through, "Front": number(&json!(1. - through), 1.), "Other": color(if own["other"].is_array() { &own["other"] } else { &surface["baseColorFactor"] }, 1.), "Sway": sways()})
    } else if through > 0. || soft > 0. && seen == "MASK" {
        json!({"kind": "Leaf", "Through": if through > 0. { through } else { 0.5 }, "Front": number(&json!(1. - through), 1.)})
    } else if soft > 0. {
        json!({"kind": "Skin", "scatter_cm": number(&json!(soft * 100.), 0.), "under": color(if own["under"].is_array() { &own["under"] } else { &surface["baseColorFactor"] }, 1.), "SkinTile": number(&own["soft_on"], 0.)})
    } else if number(&coat["clearcoatFactor"], 0.) > 0. {
        json!({"kind": "Coat", "Coat": number(&coat["clearcoatFactor"], 0.), "CoatRoughness": number(&coat["clearcoatRoughnessFactor"], 0.)})
    } else if color(&sheen["sheenColorFactor"], 0.).iter().any(|c| *c > 0.) {
        json!({"kind": "Cloth", "Sheen": color(&sheen["sheenColorFactor"], 0.)})
    } else {
        return None;
    })
}

/// What a picture is, by how its name ends: `T_Oak_N.png`.
fn role(name: &str) -> Option<&'static str> {
    let end = name.rsplit('_').next().filter(|end| end.len() < name.len())?.to_ascii_lowercase();
    Some(match end.as_str() {
        "bc" | "d" | "c" | "basecolor" | "albedo" | "diffuse" | "color" | "colour" => "color",
        "e" | "emissive" => "glow",
        "n" | "normal" | "nrm" | "nor" => "normal",
        "orm" | "arm" => "orm",
        "grain" => "grain",
        "r" | "m" | "t" | "ao" | "h" | "rough" | "roughness" | "metal" | "metallic" | "height" | "mask" | "masks" | "rma" | "mra" => "linear",
        _ => return None,
    })
}

/// How a socket stands in the engine's axes: its turn (x y z w) and size. None below a node that is itself turned or scaled.
fn socket_stands(nodes: &[Value], at: usize) -> Option<Value> {
    let numbers = |key: &str, or: &[f64]| -> Vec<f64> { or.iter().enumerate().map(|(n, or)| nodes[at][key][n].as_f64().unwrap_or(*or)).collect() };
    let mut under = at;
    for _ in 0..nodes.len() {
        if nodes[under]["matrix"].is_array() { return None }
        let Some(up) = nodes.iter().position(|node| node["children"].as_array().is_some_and(|all| all.iter().any(|one| one.as_u64() == Some(under as u64)))) else { break };
        if ["rotation", "scale"].iter().any(|key| nodes[up][*key].is_array()) { return None }
        under = up;
    }
    let (q, s) = (numbers("rotation", &[0., 0., 0., 1.]), numbers("scale", &[1.; 3]));
    Some(json!({"turn": [-q[0], -q[2], -q[1], q[3]], "scale": [s[0], s[2], s[1]]}))
}

/// A bone's name as the engine makes it: its spaces its own way (`InterchangeHelper.cpp`, SanitizeName).
fn bone(name: &str) -> String { sane(&name.replace(' ', "-")) }

/// The bodies and joints of a figure for the engine's own ragdoll, from the manifest beside its file: the
/// file itself has no words for them.
fn ragdoll(file: &Path) -> Value {
    let manifest = grown::beside(file.parent().unwrap_or(Path::new("")));
    let own = file.file_name().unwrap_or_default().to_string_lossy();
    let mut said = manifest["figures"].as_array().into_iter().flatten().find(|figure| figure["file"] == *own).map_or(Value::Null, |figure| figure["ragdoll"].clone());
    for (list, keys) in [("bodies", &["bone"][..]), ("constraints", &["bone", "on"])] {
        for one in said.get_mut(list).and_then(Value::as_array_mut).into_iter().flatten() { for key in keys { one[*key] = json!(bone(one[*key].as_str().unwrap_or_default())); } }
    }
    for one in said.get_mut("pass").and_then(Value::as_array_mut).into_iter().flatten().filter_map(Value::as_array_mut).flatten() { *one = json!(bone(one.as_str().unwrap_or_default())); }
    said
}

/// The strands of its hair, which the export wrote beside a figure: the file, what is in it and its digest.
fn strands(file: &Path) -> Result<Value> {
    let folder = file.parent().unwrap_or(Path::new(""));
    let own = file.file_name().unwrap_or_default().to_string_lossy();
    let manifest = grown::beside(folder);
    // What a maker's own code wrote (`write` of relay_art.py) has no manifest: a list beside the strands says what is in them.
    let alone = || std::fs::read(folder.join(format!("{}_Groom.json", own.trim_end_matches(".glb")))).ok().and_then(|text| serde_json::from_slice::<Value>(&text).ok());
    let Some(mut said) = manifest["figures"].as_array().into_iter().flatten().find(|figure| figure["file"] == *own).map(|figure| figure["strands"].clone()).or_else(alone).filter(Value::is_object) else { return Ok(Value::Null) };
    let at = folder.join(said["file"].as_str().unwrap_or_default());
    let bytes = std::fs::read(&at).with_context(|| format!("reading {}, the strands of {own}'s hair; export it again", at.display()))?;
    anyhow::ensure!(bytes.starts_with(b"Ogawa\xff"), "{} was not written to its end: export it again. Nothing was imported", at.display());
    let mut digest = md5::Md5::new_with_prefix(&bytes);
    said["file"] = json!(at);
    // The guides of what swings, as a mesh: hair that hangs on other bones is other hair, though none of it lies elsewhere.
    if let Some(own) = said["guides"]["file"].as_str() {
        let at = folder.join(own);
        digest.update(std::fs::read(&at).with_context(|| format!("reading {}, by which the hair swings; export it again", at.display()))?);
        said["guides"]["file"] = json!(at);
    }
    said["md5"] = json!(digest.finalize().iter().map(|byte| format!("{byte:02x}")).collect::<String>());
    Ok(said)
}

/// What swings of it, which `hung(loose=)` of relay_art.py wrote beside it: a coarse mesh and a list of what it hits.
fn swing(file: &Path) -> Result<Value> {
    let list = file.with_file_name(format!("{}_Swing.json", file.file_stem().unwrap_or_default().to_string_lossy()));
    let Ok(text) = std::fs::read(&list) else { return Ok(Value::Null) };
    let mut said: Value = serde_json::from_slice(&text).with_context(|| format!("reading {}, what swings of {}; export it again", list.display(), file.display()))?;
    let at = list.with_file_name(said["file"].as_str().unwrap_or_default());
    let mut digest = md5::Md5::new_with_prefix(&text);
    digest.update(std::fs::read(&at).with_context(|| format!("reading {}, by which it swings; export it again", at.display()))?);
    said["file"] = json!(at);
    said["md5"] = json!(digest.finalize().iter().map(|byte| format!("{byte:02x}")).collect::<String>());
    Ok(said)
}

/// What a .glb holds, as `import_art.py` has to find it in the game afterwards.
fn facts(file: &Path, lods: &[PathBuf]) -> Result<Value> {
    if let Some(why) = crate::unreal_sources::half(file) { bail!("{why}. Nothing was imported"); }
    let bytes = std::fs::read(file).with_context(|| format!("reading {}", file.display()))?;
    let mut glb = Glb::read(&bytes).ok_or_else(|| anyhow!("{} is no .glb that can be read", file.display()))?;
    let unthrown = glb.part_strips(None);
    let stem = file.file_stem().unwrap_or_default().to_string_lossy().into_owned();
    let name = sane(&stem);
    let hex = |hash: md5::Md5| hash.finalize().iter().map(|byte| format!("{byte:02x}")).collect::<String>();
    let parts = crate::unreal_sources::parts(&bytes, &stem).unwrap_or_default();

    let nodes = glb.list("nodes");
    let stand = glb.stand(&glb.rest());
    let skinned = nodes.iter().any(|node| !node["skin"].is_null() && !node["mesh"].is_null());
    let (mut low, mut high, mut triangles, mut slots, mut meshes, mut hulls, mut morphs) = ([f64::MAX; 3], [f64::MIN; 3], 0, Vec::<String>::new(), Vec::new(), 0, Vec::<String>::new());
    for (at, node) in nodes.iter().enumerate().filter(|(_, node)| !node["mesh"].is_null()) {
        if glb.hull(node) { hulls += 1; continue; }
        let mesh = glb.at("meshes", &node["mesh"]);
        meshes.push(sane(mesh["name"].as_str().unwrap_or_default()));
        for part in mesh["primitives"].as_array().into_iter().flatten() {
            let corners = glb.rows(&part["attributes"]["POSITION"]).ok_or_else(|| anyhow!("{}: its corners cannot be read (compressed, or in a file beside it); write it as a plain .glb", file.display()))?;
            for p in &corners {
                let p: [f64; 3] = std::array::from_fn(|n| if node["skin"].is_null() { (0..3).map(|k| stand[at][n][k] * p[k]).sum::<f64>() + stand[at][n][3] } else { p[n] });
                let p = cm(p);
                for n in 0..3 { low[n] = low[n].min(p[n]); high[n] = high[n].max(p[n]); }
            }
            triangles += glb.at("accessors", &part["indices"])["count"].as_u64().unwrap_or(corners.len() as u64) / 3;
            if let Some(slot) = glb.at("materials", &part["material"])["name"].as_str().map(sane).filter(|slot| !slots.contains(slot)) { slots.push(slot); }
        }
        for face in mesh["extras"]["targetNames"].as_array().into_iter().flatten().filter_map(Value::as_str) { if !morphs.iter().any(|had| had == face) { morphs.push(face.into()); } }
    }

    anyhow::ensure!(!meshes.is_empty(), "{} holds no mesh; clips come with the body they are of", file.display());
    // What hangs on one skeleton the engine makes one body of.
    // The strips that stand for real hair are a mesh of their own (`write` of relay_art.py): with what they grow on they are one body too.
    let strips = nodes.iter().filter(|node| !node["mesh"].is_null() && node["extras"]["relay"]["strips"] == true).count();
    let one = strips > 0 && meshes.len() == strips + 1;
    anyhow::ensure!(meshes.len() == 1 || skinned || one, "{} holds {} meshes ({}): give each a file of its own, or where they are parts of one thing that move, a bone each (`bones=` and `joints=` of its mesh, and a clip turns them)", file.display(), meshes.len(), meshes.join(", "));

    let parents = glb.parents();
    let mut joints: Vec<usize> = glb.list("skins").iter().flat_map(|skin| skin["joints"].as_array().into_iter().flatten().filter_map(Value::as_u64)).map(|joint| joint as usize).filter(|joint| *joint < nodes.len()).collect();
    let mut seen = HashSet::new();
    joints.retain(|joint| seen.insert(*joint));
    let called = |at: usize| bone(nodes[at]["name"].as_str().unwrap_or_default());
    let bones: Vec<Value> = joints.iter().map(|joint| json!([called(*joint), parents[*joint].filter(|up| seen.contains(up)).map(called)])).collect();
    let every = joints.len().div_ceil(LOOKED_AT).max(1);
    let looked: Vec<usize> = joints.iter().copied().step_by(every).collect();
    let all = glb.list("animations");
    let mut clips = Vec::new();
    for clip in all.iter().filter(|_| !joints.is_empty()) {
        let said = clip["name"].as_str().unwrap_or_default();
        let times: Vec<Vec<f64>> = clip["samplers"].as_array().into_iter().flatten().filter_map(|sampler| glb.rows(&sampler["input"])).map(|keys| keys.into_iter().map(|key| key[0]).collect()).collect();
        let end = times.iter().flatten().copied().fold(0., f64::max);
        // On a key: between two the engine and the file may round another way.
        let middle = times.iter().max_by_key(|keys| keys.len()).into_iter().flatten().copied().min_by(|a, b| (a - end / 2.).abs().total_cmp(&(b - end / 2.).abs())).unwrap_or(0.);
        let poses: Vec<Value> = [0., middle, end].iter().filter_map(|at| {
            let posed = glb.posed(clip, *at)?;
            Some(json!({"t": at, "at": looked.iter().map(|joint| cm([posed[*joint][0][3], posed[*joint][1][3], posed[*joint][2][3]]).map(round)).collect::<Vec<_>>()}))
        }).collect();
        let part = parts.get(&sane(&if all.len() == 1 { format!("{stem}_Anim") } else { format!("{stem}{said}") }));
        clips.push(json!({"name": sane(said), "asset": clip_asset(&name, said), "engine": sane(&format!("{stem}{said}")), "seconds": end, "loop": clip["extras"]["loop"] == true, "poses": poses, "faces": glb.faces(clip, &morphs), "events": clip["extras"]["events"].as_array().cloned().unwrap_or_default(), "part": part}));
    }

    let manifest = grown::beside(file.parent().unwrap_or(Path::new("")));
    let far = grown::far(&manifest, &stem);
    let mut used: BTreeMap<String, &str> = BTreeMap::new();
    let mut materials = Vec::new();
    // The pictures that have holes where needles have none: at what alpha they end.
    let mut holed: BTreeMap<String, f64> = BTreeMap::new();
    for (at, material) in glb.list("materials").iter().enumerate() {
        let (surface, more) = (&material["pbrMetallicRoughness"], &material["extensions"]);
        let color = glb.picture(&surface["baseColorTexture"]);
        // For viewers that know no tiles one may stand in for the relief: here the material's own is meant.
        let laid = &material["extras"]["relay_grain"];
        let relief = if laid["plain"] == true { &laid["normal"] } else { &material["normalTexture"] };
        let (normal, orm, ao, glow) = (glb.picture(relief), glb.picture(&surface["metallicRoughnessTexture"]), glb.picture(&material["occlusionTexture"]), glb.picture(&material["emissiveTexture"]));
        // How clear a glass is, where that is painted.
        let clear = glb.picture(&more["KHR_materials_transmission"]["transmissionTexture"]);
        for (picture, as_what) in [(&normal, "normal"), (&orm, "orm"), (&ao, "linear"), (&clear, "linear"), (&color, "color"), (&glow, "glow")] { if let Some(picture) = picture { used.entry(picture.clone()).or_insert(as_what); } }
        let number = |value: &Value, or: f64| (value.as_f64().unwrap_or(or) * 1e4).round() / 1e4;
        let glows: Vec<f64> = (0..3).map(|n| number(&material["emissiveFactor"][n], 0.) * number(&more["KHR_materials_emissive_strength"]["emissiveStrength"], 1.)).collect();
        let mut one = json!({
            "name": sane(material["name"].as_str().unwrap_or_default()),
            // One with a name alone says nothing of how it looks: the project's own is meant.
            "bare": !(surface.is_object() && surface.as_object().is_some_and(|has| !has.is_empty()) || normal.is_some() || glow.is_some() || glows.iter().any(|g| *g > 0.)),
            "color": (0..4).map(|n| number(&surface["baseColorFactor"][n], 1.)).collect::<Vec<_>>(),
            "rough": number(&surface["roughnessFactor"], 1.), "metal": number(&surface["metallicFactor"], 1.), "glows": glows,
            // The dark of the corners counts only where it is in the same picture.
            "pictures": {"color": color, "normal": normal, "orm": orm, "glow": glow}, "dark": ao.is_some() && ao == orm,
            "two_sided": material["doubleSided"] == true, "alpha": material["alphaMode"].as_str().unwrap_or("OPAQUE"), "cutoff": number(&material["alphaCutoff"], 0.5),
        });
        // One picture for a whole crowd: the points of each say what colour it is there.
        if material["extras"]["relay"]["tint"] == true { one["dyed"] = json!(true); }
        // Nothing of it moves where its own marks say so of every point, or say nothing.
        let sways = || if glb.moves(at) { grown::sways((high[2] - low[2]).max(0.)) } else { 0. };
        let pictured = material["extras"]["relay"]["leaf"] == true;
        if let Some(special) = grown::laid(&manifest, material["name"].as_str().unwrap_or_default()).or_else(|| special(material, || glb.deep(at, &stand), sways)) { one["special"] = special; }
        if let (Some(clear), "Glass") = (clear, one["special"]["kind"].as_str().unwrap_or_default()) { one["pictures"]["clear"] = json!(clear); }
        // Marks melt into what they lie on and have one side, whatever a file with only their name says.
        if one["special"]["kind"].as_str().is_some_and(|kind| kind.starts_with("Decal")) { (one["alpha"], one["two_sided"], one["pictures"]) = (json!("BLEND"), json!(false), grown::drawn(&manifest, material["name"].as_str().unwrap_or_default())); }
        if far.is_object() {
            // Its pictures lie beside it, so the file says neither that its corners are dark in one nor how bright another glows.
            one["dark"] = json!(true);
            if let Some(glow) = far["glow"].as_f64() { one["glows"] = json!([glow, glow, glow]); }
            if let Some(special) = grown::stands(&far) { one["special"] = special; }
        }
        // Each pixel of its pictures is a square: an old console's.
        if material["extras"]["relay"]["crisp"] == true { one["crisp"] = json!(true) }
        // A leaf's own picture goes into the material that moves leaves in the wind.
        if pictured && one["special"]["kind"] == "Plant" { one["special"]["maps"] = json!({"LeafMap": color, "LeafWay": normal}); }
        if let (true, "MASK", Some(picture)) = (pictured, one["alpha"].as_str().unwrap_or_default(), &color) { holed.insert(picture.clone(), number(&material["alphaCutoff"], 0.5)); }
        // relay-art's own: the picture that says which of its fine tiles lies where.
        let grain = &material["extras"]["relay_grain"];
        if let Some(picture) = glb.picture(&json!({"index": grain["texture"]})) {
            one["grain"] = json!({"picture": picture, "metres": grain["metres"], "strength": grain["strength"], "library": grain["library"]});
            used.entry(picture).or_insert("grain");
            // Laid by `relay-art fine`: on the second set of UVs, in metres, and with tiles of the maker's own.
            // A model with more sets of its own has it on the one after them.
            if let Some(set) = grain["texCoord"].as_u64().filter(|set| *set > 0) {
                (one["grain"]["second"], one["grain"]["rests"]) = (json!(true), json!(grain["rests"] == true));
                if set > 1 { one["grain"]["set"] = json!(set); }
            }
            let own: Vec<Value> = grain["own"].as_array().into_iter().flatten().take(2).filter_map(|tile| Some(json!({"picture": glb.picture(&json!({"index": tile["texture"]}))?, "metres": tile["metres"]}))).collect();
            for tile in &own { used.entry(tile["picture"].as_str().unwrap_or_default().to_string()).or_insert("own_tile"); }
            if !own.is_empty() { one["grain"]["own"] = json!(own); }
        }
        if !skinned && glows.iter().any(|g| *g > 0.) && material["name"].as_str().unwrap_or_default().to_lowercase().contains("flame") {
            // How strong a lamp stands for it. By its face alone it would be a hundredth of a candle: a flame is shown far darker than it burns.
            if let Some((corners, faces)) = glb.of(at, &stand).filter(|(_, faces)| !faces.is_empty()) {
                // All materials share one list of corners: only those its own triangles name are the flame's.
                let corners: Vec<[f64; 3]> = faces.iter().filter_map(|n| corners.get(*n).copied()).collect();
                let end = |low: bool| -> [f64; 3] { std::array::from_fn(|k| corners.iter().map(|p| p[k]).fold(if low { f64::MAX } else { f64::MIN }, |a, b| if low { a.min(b) } else { a.max(b) })) };
                let (lo, hi) = (cm(end(true)), cm(end(false)));
                let (wide, high) = ((hi[0] - lo[0]).max(hi[1] - lo[1]), hi[2] - lo[2]);
                // White at 1 a hand's breadth or three away.
                // Of cards that are seen through each is some three times as bright as all of them come to.
                let shows = if one["special"]["kind"] == "Glow" { 0.3 } else { 1. };
                let candela = shows * glows.iter().copied().fold(0., f64::max) * wide * high * 0.65 * 0.0032;
                one["flame"] = json!({"slot": one["name"], "at": (0..3).map(|k| round((lo[k] + hi[k]) / 2.)).collect::<Vec<_>>(), "wide": round(wide), "high": round(high), "glows": if glow.is_some() { json!([1.0, 0.56, 0.24]) } else { json!(glows) }, "candela": (candela * 1e4).round() / 1e4});
            }
        }
        materials.push(one);
    }
    eye::paired(&glb, &stand, &mut materials);
    // A great coat is deep: light comes through its strips in their own colour, a part of its shine has it too, and the strips that throw a shadow throw all of
    // it. As light as before all the same. Hair combed smooth on a head got darker and redder by it, and keeps its numbers.
    for one in materials.iter_mut().filter(|one| unthrown.values().any(|own| one["name"] == *own)) {
        for (name, value) in [("Bright", 0.69), ("Casts", 1.), ("Through", 0.25), ("Inner", 0.1)] { one["special"][name] = json!(value); }
    }
    // These wear what the rest of their coat wears.
    materials.retain(|one| !unthrown.contains_key(one["name"].as_str().unwrap_or_default()));
    let pictures: Vec<Value> = used.iter().map(|(picture, as_what)| { let mut one = json!({"name": picture, "role": as_what, "part": parts.get(picture)}); if let Some(at) = holed.get(picture) { one["holes"] = json!(at) } one }).collect();

    let mut shape = md5::Md5::new_with_prefix(glb.shape());
    for lod in lods {
        if let Some(why) = crate::unreal_sources::half(lod) { bail!("{why}. Nothing was imported"); }
        let bytes = std::fs::read(lod)?;
        // The engine takes collision out of the first version alone, and draws it in the others.
        let sparser = Glb::read(&bytes).ok_or_else(|| anyhow!("{} is no .glb that can be read", lod.display()))?;
        anyhow::ensure!(!sparser.list("nodes").iter().any(|node| sparser.hull(node)), "{} holds collision pieces (UCX_), and a sparser version may not: they would be drawn. Write it without them; {stem}.glb has them", lod.display());
        shape.update(bytes);
    }
    let sockets: Vec<String> = nodes.iter().filter_map(|node| node["name"].as_str()?.strip_prefix("SOCKET_").map(sane)).collect();
    // The engine lays its own change of axes over each socket's turn, and hands on what hangs there mirrored: how each stands by the file.
    let stands: serde_json::Map<String, Value> = (0..nodes.len()).filter_map(|at| Some((sane(nodes[at]["name"].as_str()?.strip_prefix("SOCKET_")?), socket_stands(nodes, at)?))).collect();
    Ok(json!({
        "file": file, "name": name, "stem": stem, "md5": hex(md5::Md5::new_with_prefix(&bytes)), "kind": if skinned { "skeletal" } else { "static" },
        "size_cm": (0..3).map(|n| round(high[n] - low[n])).collect::<Vec<_>>(), "low_cm": low.map(round),
        "triangles": triangles, "slots": slots, "one": one, "hulls": hulls, "morphs": morphs, "sockets": sockets, "sockets_stand": stands, "part": hex(shape),
        "bones": bones, "looked": looked.iter().map(|joint| called(*joint)).collect::<Vec<_>>(), "clips": clips,
        "pictures": pictures, "materials": materials, "unthrown": unthrown, "lods": lods, "hides": Some(file.with_file_name(format!("{stem}_Hides.png"))).filter(|hides| hides.is_file()), "ragdoll": if skinned { ragdoll(file) } else { Value::Null },
        "strands": if skinned { strands(file)? } else { Value::Null }, "swing": if skinned { swing(file)? } else { Value::Null }, "far": far,
    }))
}

/// What a clip is called in the game: `A_Man_Take`. The engine's `SK_ManTake` says neither where the
/// body's name ends nor that it is a clip, and one that is alone becomes `SK_Man_Anim`, another asset
/// than it is once the file has two.
fn clip_asset(body: &str, clip: &str) -> String { sane(&format!("A_{}_{clip}", plain(body))) }

/// Files and folders as models with their sparser versions, and pictures.
type Sorted = (Vec<(PathBuf, Vec<PathBuf>)>, Vec<PathBuf>);

fn sort(files: &[PathBuf]) -> Result<Sorted> {
    static SPARSER: std::sync::LazyLock<regex::Regex> = std::sync::LazyLock::new(|| regex::Regex::new(r"^(.+)_LOD([1-7])$").unwrap());
    let (mut models, mut pictures) = (BTreeMap::<PathBuf, Vec<PathBuf>>::new(), Vec::new());
    let mut sparser = BTreeMap::new();
    for file in files {
        let kind = file.extension().unwrap_or_default().to_string_lossy().to_ascii_lowercase();
        let stem = file.file_stem().unwrap_or_default().to_string_lossy().into_owned();
        match kind.as_str() {
            // Strands go in with their figure, as their guides do, which are no model by themselves.
            "abc" | "json" if stem.strip_suffix("_Groom").is_some_and(|of| files.contains(&file.with_file_name(format!("{of}.glb")))) => {}
            // What swings, and what it hits, go in with it too.
            "glb" | "json" if stem.strip_suffix("_Swing").is_some_and(|of| files.contains(&file.with_file_name(format!("{of}.glb")))) => {}
            "glb" if stem.strip_suffix("_Guides").is_some_and(|of| files.contains(&file.with_file_name(format!("{of}.glb")))) => {}
            "glb" => match SPARSER.captures(&stem) {
                Some(of) if files.contains(&file.with_file_name(format!("{}.glb", &of[1]))) => { sparser.insert(file.clone(), file.with_file_name(format!("{}.glb", &of[1]))); }
                _ => { models.insert(file.clone(), Vec::new()); }
            },
            // What an outfit hides of its wearer is no texture of it.
            "png" if stem.strip_suffix("_Hides").is_some_and(|of| files.contains(&file.with_file_name(format!("{of}.glb")))) => {}
            "png" | "jpg" | "jpeg" | "tga" | "exr" => pictures.push(file.clone()),
            _ if file.ends_with("manifest.json") => {}
            _ => bail!("{} is neither a .glb nor a picture. An .fbx: art_convert makes a .glb of it, or blender_to_unreal brings it", file.display()),
        }
    }
    for (file, of) in sparser { if let Some(of) = models.get_mut(&of) { of.push(file); } }
    Ok((models.into_iter().collect(), pictures))
}

/// A file named by itself, and its sparser versions that lie beside it: without them a coat by the strand has no strips to give way to.
/// They are written after it: those older than it by more than a minute are of an earlier one.
fn with_sparser(file: &Path) -> Vec<PathBuf> {
    let stem = file.file_stem().unwrap_or_default().to_string_lossy().into_owned();
    let glb = file.extension().is_some_and(|kind| kind.eq_ignore_ascii_case("glb"));
    let late = |file: &Path| std::fs::metadata(file).and_then(|about| about.modified()).ok();
    let beside = (1..=7).map(|n| file.with_file_name(format!("{stem}_LOD{n}.glb"))).take_while(|one| glb && one.exists() && late(one).zip(late(file)).is_none_or(|(one, of)| one + Duration::from_secs(60) >= of));
    std::iter::once(file.to_path_buf()).chain(beside).collect()
}

/// What a recipe's export wrote, by its manifest: the folder may hold what others put there.
/// The picture of a place's sky is large and only a level wants it.
fn written(folder: &Path, only: &[String], place: bool) -> Result<Vec<PathBuf>> {
    let manifest: Value = serde_json::from_slice(&std::fs::read(folder.join("manifest.json")).with_context(|| format!("reading {}/manifest.json", folder.display()))?)?;
    let mut out = Vec::new();
    for (list, name) in [("assets", "asset"), ("figures", "figure")] {
        for made in manifest[list].as_array().into_iter().flatten().filter(|made| only.is_empty() || only.iter().any(|one| made[name] == **one)) {
            out.extend(std::iter::once(made).chain(made["lods"].as_array().into_iter().flatten()).filter_map(|one| one["file"].as_str()).map(|file| folder.join(file)));
        }
    }
    for (name, made) in manifest["textures"].as_object().into_iter().flatten() {
        if only.is_empty() || only.contains(name) || only.iter().any(|one| made["material"].as_str().is_some_and(|of| plain(of) == plain(one))) {
            out.extend(made["files"].as_array().into_iter().flatten().filter_map(Value::as_str).map(|file| folder.join(file)));
        }
    }
    if place { out.extend(manifest["scenes"].as_array().into_iter().flatten().filter_map(|scene| scene["sky"]["file"].as_str()).map(|file| folder.join(file))); }
    for made in manifest["effects"].as_array().into_iter().flatten().filter(|made| only.is_empty() || only.iter().any(|one| made["effect"] == **one)) {
        // Some are of all effects.
        for file in made["pictures"].as_object().into_iter().flatten().filter_map(|(_, file)| file.as_str()).map(|file| folder.join(file)) { if !out.contains(&file) { out.push(file); } }
        // Flakes and drops have no picture: what they are is in the manifest alone.
        let list = folder.join("manifest.json");
        if made["pictures"].as_object().is_none_or(|pictures| pictures.is_empty()) && !out.contains(&list) { out.push(list); }
    }
    Ok(out)
}

/// The land an export wrote for a Landscape beside these files: its heights, a mask for each kind of ground,
/// and where and how large. With what the values themselves come to, for the game's to be held against.
fn lands(files: &[PathBuf]) -> Result<Vec<Value>> {
    let folders: std::collections::BTreeSet<&Path> = files.iter().filter_map(|file| file.parent()).collect();
    let mut out = Vec::new();
    for folder in folders {
        let manifest = grown::beside(folder);
        for land in manifest["landscapes"].as_array().into_iter().flatten() {
            let read = |name: &Value| -> Result<(PathBuf, image::DynamicImage)> {
                let file = folder.join(name.as_str().unwrap_or_default());
                if let Some(why) = crate::unreal_sources::half(&file) { bail!("{why}. Nothing was imported"); }
                let picture = image::open(&file).with_context(|| format!("reading {}", file.display()))?;
                Ok((file, picture))
            };
            let digest = |bytes: &[u8]| md5::Md5::new_with_prefix(bytes).finalize().iter().map(|byte| format!("{byte:02x}")).collect::<String>();
            let (file, heights) = read(&land["file"])?;
            let heights = heights.as_luma16().ok_or_else(|| anyhow!("{} is no picture of 16-bit heights; export the land again", file.display()))?;
            anyhow::ensure!(heights.width() == heights.height(), "{} is {} by {}: a land is square", file.display(), heights.width(), heights.height());
            let raw = digest(&heights.as_raw().iter().flat_map(|height| height.to_le_bytes()).collect::<Vec<_>>());
            let masks = land["masks"].as_object().into_iter().flatten().map(|(name, mask)| {
                let (file, mask) = read(mask)?;
                Ok(json!({"name": name, "file": file, "raw": digest(mask.to_luma8().as_raw())}))
            }).collect::<Result<Vec<_>>>()?;
            out.push(json!({"name": sane(land["landscape"].as_str().unwrap_or_default()), "file": file, "raw": raw, "points": heights.width(), "masks": masks,
                "size_m": land["size_m"], "high_m": land["height_m"], "scale": land["unreal"]["scale"], "at": land["unreal"]["location"]}));
        }
    }
    Ok(out)
}

/// Whether a place is to be stood up, in the open level (true) or in one of its own (its path).
fn asks_place(args: &Value) -> bool { args["place"] == true || args["place"].is_string() }

/// The effects whose pictures are among these files, as the manifest beside them says each; `only` those named, if any is.
fn effects(files: &[PathBuf], only: &[String]) -> Result<Vec<Value>> {
    let folders: std::collections::BTreeSet<&Path> = files.iter().filter_map(|file| file.parent()).collect();
    let mut out = Vec::new();
    for folder in folders {
        let manifest: Value = std::fs::read(folder.join("manifest.json")).ok().and_then(|text| serde_json::from_slice(&text).ok()).unwrap_or(Value::Null);
        for made in manifest["effects"].as_array().into_iter().flatten().filter(|made| only.is_empty() || only.iter().any(|one| made["effect"] == **one)) {
            let pictures: serde_json::Map<String, Value> = made["pictures"].as_object().into_iter().flatten().map(|(what, file)| (what.clone(), json!(folder.join(file.as_str().unwrap_or_default())))).collect();
            if !pictures.values().all(|picture| files.iter().any(|file| json!(file) == *picture)) || pictures.is_empty() && !files.contains(&folder.join("manifest.json")) { continue; }
            for file in files.iter().filter(|file| pictures.values().any(|picture| json!(file) == *picture)) { if let Some(why) = crate::unreal_sources::half(file) { bail!("{why}. Nothing was imported"); } }
            let mut one = made.clone();
            one["effect"] = json!(sane(made["effect"].as_str().unwrap_or_default()));
            one["pictures"] = Value::Object(pictures);
            out.push(one);
        }
    }
    Ok(out)
}

fn texts(value: &Value) -> Vec<String> { value.as_array().into_iter().flatten().filter_map(Value::as_str).map(str::to_string).collect() }

/// Exports a recipe, with its checks: what fails and is not named in `accept` leaves nothing written.
fn export(project: &Project, recipe: &Path, args: &Value) -> Result<(PathBuf, Value)> {
    // relay-art writes inside one worktree: the one that holds both the recipe and the project.
    let root = recipe.ancestors().skip(1).find(|dir| project.root.starts_with(dir) && (dir.join(".git").exists() || *dir == project.root))
        .ok_or_else(|| anyhow!("{} lies outside this project's worktree; export it there with art_export and give the .glb files", recipe.display()))?;
    let folder = project.root.join("Saved/Art").join(recipe.file_stem().unwrap_or_default());
    let mut words = vec!["--root".to_string(), root.display().to_string(), "export".into(), recipe.strip_prefix(root)?.display().to_string(), folder.strip_prefix(root)?.display().to_string()];
    words.extend(texts(&args["assets"]));
    if args["accept"].is_array() { words.extend(["--accept".into(), args["accept"].to_string()]); }
    let output = relay_core::proc::output_with_timeout(&mut crate::art_command(&words), LONGEST).context("running relay-art; install it from the Relay repository with crates/relay-art/c/install.sh")?
        .ok_or_else(|| anyhow!("relay-art was still exporting {} after an hour", recipe.display()))?;
    let said = String::from_utf8_lossy(&output.stdout).trim().to_string();
    if !output.status.success() { bail!("the export stopped, so nothing was imported: {said}{}", String::from_utf8_lossy(&output.stderr).trim()); }
    Ok((folder, serde_json::from_str(&said).unwrap_or(Value::Null)))
}

/// What relay-art wrote into the picture of a painted set's fine tiles: a text of a PNG, `relay_grain`.
fn grain_words(png: &[u8]) -> Option<Value> {
    let mut at = 8;
    while let Some(head) = png.get(at..at + 8) {
        let long = u32::from_be_bytes(head[..4].try_into().ok()?) as usize;
        let body = png.get(at + 8..at + 8 + long)?;
        if &head[4..] == b"tEXt" { if let Some(words) = body.strip_prefix(b"relay_grain\0") { return serde_json::from_slice(words).ok(); } }
        at += long + 12;
    }
    None
}

/// The fine tiles for a project that has none yet, or older ones: what is in them, and the file they are in
/// when the game has to be given it. They are relay-art's, drawn by code, the same for every project.
fn grain(project: &Project, plan: &Value) -> Value {
    let there = project.root.join("Content/Relay/T_ArtGrain.uasset").exists();
    let models = plan["models"].as_array().into_iter().flatten().flat_map(|model| model["materials"].as_array().into_iter().flatten());
    let Some(wanted) = models.chain(plan["pictures"].as_array().into_iter().flatten()).filter_map(|one| one["grain"]["library"].as_u64()).max().or(there.then_some(0)) else { return Value::Null };
    let folder = project.root.join("Saved/Relay/ArtGrain");
    let read = || std::fs::read(folder.join("grain.json")).ok().and_then(|text| serde_json::from_slice::<Value>(&text).ok()).filter(|said| said["library"].as_u64() >= Some(wanted));
    if let Some(mut said) = read().filter(|_| there) {
        said["file"] = Value::Null;
        return said;
    }
    let words = ["--root".to_string(), folder.display().to_string(), "--local".into(), "grain".into(), ".".into()];
    let ran = std::fs::create_dir_all(&folder).and_then(|()| relay_core::proc::output_with_timeout(&mut crate::art_command(&words), Duration::from_secs(300)));
    match (ran, read()) {
        (Ok(Some(ran)), Some(mut said)) if ran.status.success() => {
            for key in ["file", "none"] { said[key] = json!(folder.join(said[key].as_str().unwrap_or_default())); }
            said
        }
        (_, _) => json!({"why": "the fine tiles of the painted materials (scratches, threads, pores) were not made: relay-art is not installed or is older than this file. Install it from the Relay repository (crates/relay-art/c/install.sh) and bring it again with all: true"}),
    }
}

/// The whole of what `import_art.py` is given.
fn plan(files: &[PathBuf], into: &str, args: &Value) -> Result<Value> {
    let (models, mut pictures) = sort(files)?;
    let lands = lands(files)?;
    // Heights and masks are a Landscape's and no textures.
    pictures.retain(|picture| !lands.iter().any(|land| land["file"] == json!(picture) || land["masks"].as_array().into_iter().flatten().any(|mask| mask["file"] == json!(picture))));
    let scenes = grown::scenes(files)?;
    let sky = |picture: &Path| scenes.iter().any(|scene| picture.file_name().is_some_and(|name| scene["sky"]["file"] == *name.to_string_lossy()));
    pictures.retain(|picture| asks_place(args) || !sky(picture));
    // Nor are those an effect is drawn from: its system brings them, each with what it holds.
    let effects = effects(files, &texts(&args["assets"]))?;
    pictures.retain(|picture| !effects.iter().any(|effect| effect["pictures"].as_object().into_iter().flatten().any(|(_, file)| *file == json!(picture))));
    anyhow::ensure!(!models.is_empty() || !pictures.is_empty() || !lands.is_empty() || !effects.is_empty(), "there is nothing to bring: no .glb and no picture");
    let mut models = models.iter().map(|(file, lods)| facts(file, lods)).collect::<Result<Vec<_>>>()?;
    let strewn: HashSet<&str> = scenes.iter().flat_map(|scene| scene["copies"].as_array().into_iter().flatten()).filter_map(|copies| copies["asset"].as_str()).collect();
    for one in &mut models { if one["name"].as_str().is_some_and(|name| strewn.contains(name)) { one["strewn"] = json!(true); } }
    // One that a picture stands for from afar has it for its last LOD, and Nanite draws none.
    let stood: HashSet<String> = models.iter().filter(|one| one["far"]["is"] != "whole").flat_map(|one| one["far"]["of"].as_array().into_iter().flatten()).filter_map(|name| name.as_str().map(str::to_string)).collect();
    for one in &mut models { if one["name"].as_str().is_some_and(|name| stood.contains(name)) { one["stood_for"] = json!(true); } }
    let pictures = pictures.iter().map(|file| {
        if let Some(why) = crate::unreal_sources::half(file) { bail!("{why}. Nothing was imported"); }
        let name = sane(&file.file_stem().unwrap_or_default().to_string_lossy());
        let bytes = std::fs::read(file)?;
        let part: String = md5::Md5::new_with_prefix(&bytes).finalize().iter().map(|byte| format!("{byte:02x}")).collect();
        let role = if sky(file) { Some("sky") } else { role(&name) };
        let grain = (role == Some("grain")).then(|| grain_words(&bytes)).flatten();
        Ok(json!({"file": file, "role": role, "name": name, "part": part, "grain": grain}))
    }).collect::<Result<Vec<_>>>()?;
    let mut names = HashSet::new();
    for one in models.iter().chain(&pictures) { if !names.insert(one["name"].as_str().unwrap_or_default().to_string()) { bail!("two files are called {}: both would become one asset", one["name"]); } }
    Ok(json!({"into": into, "models": models, "pictures": pictures, "lands": lands, "scenes": scenes, "marks": grown::marks(files), "place": args["place"], "effects": effects, "landscape": args["landscape"], "skeleton": args["skeleton"], "on": args["on"], "material": args["material"], "materials": args["materials"], "nanite": args["nanite"], "all": args["all"] == true, "save_anyway": args["save_anyway"] == true}))
}

/// Writes what the engine is to read in place of a file whose strips are parted, into `folder`: the maker's own stays as it is.
fn parted(plan: &mut Value, folder: &Path) -> Result<()> {
    for one in plan["models"].as_array_mut().into_iter().flatten() {
        let unthrown: BTreeMap<String, String> = serde_json::from_value(one["unthrown"].clone()).unwrap_or_default();
        let (Some(file), false) = (one["file"].as_str().map(PathBuf::from), unthrown.is_empty()) else { continue };
        std::fs::create_dir_all(folder)?;
        let write = |from: &Path, first: Option<&BTreeMap<String, String>>| -> Result<PathBuf> {
            let mut glb = Glb::read(&std::fs::read(from)?).ok_or_else(|| anyhow!("{} is no .glb that can be read", from.display()))?;
            glb.part_strips(first);
            let to = folder.join(from.file_name().unwrap_or_default());
            std::fs::write(&to, glb.whole()).with_context(|| format!("writing {}", to.display()))?;
            Ok(to)
        };
        one["reads"] = json!(write(&file, None)?);
        one["lods"] = texts(&one["lods"]).iter().map(|lod| write(Path::new(lod), Some(&unthrown)).map(|to| json!(to))).collect::<Result<Vec<_>>>()?.into();
    }
    Ok(())
}

pub(super) fn bring(project: &Project, args: &Value) -> Result<Value> {
    let asked: Vec<String> = args["art"].as_str().map(|one| vec![one.to_string()]).unwrap_or_else(|| texts(&args["art"]));
    let here = |said: &str| {
        let path = Path::new(said);
        let tried = [path.to_path_buf(), project.root.join(path)];
        tried.iter().find(|path| path.exists()).and_then(|path| path.canonicalize().ok()).ok_or_else(|| anyhow!("{said} is not there; give an Art recipe (.star), .glb files and pictures, or their folder"))
    };
    let paths = asked.iter().map(|said| here(said)).collect::<Result<Vec<_>>>()?;
    let first = paths.first().ok_or_else(|| anyhow!("art is an Art recipe (.star), a .glb, or a list of files"))?;
    let recipe = first.extension().is_some_and(|kind| kind == "star");
    anyhow::ensure!(!recipe || paths.len() == 1, "one recipe a call");

    let key = first.strip_prefix(project.root.canonicalize().unwrap_or_else(|_| project.root.clone())).unwrap_or(first).display().to_string();
    let mut known: Value = std::fs::read(places(project)).ok().and_then(|text| serde_json::from_slice(&text).ok()).filter(Value::is_object).unwrap_or_else(|| json!({}));
    let into = args["into"].as_str().or(known[&key]["into"].as_str()).ok_or_else(|| anyhow!("into is needed the first time: the folder in the game, such as /Game/Characters/Man"))?.trim_end_matches('/').to_string();
    let fine = |text: &str| !text.is_empty() && text.chars().all(|c| c.is_ascii_alphanumeric() || matches!(c, '_' | '-'));
    anyhow::ensure!(into.strip_prefix('/').is_some_and(|rest| rest.split('/').all(fine)), "{into:?} is no content folder; they are written /Game/Characters/Man");
    if let Some(map) = args["place"].as_str() {
        anyhow::ensure!(map.strip_prefix('/').is_some_and(|rest| rest.contains('/') && rest.split('/').all(fine)), "place is true, for the open level, or a level of its own, written /Game/Maps/Vale, and not {map:?}");
    }
    let started = std::time::Instant::now();

    let (files, exported) = if recipe {
        let (folder, said) = export(project, first, args)?;
        (written(&folder, &texts(&args["assets"]), asks_place(args))?, said)
    } else {
        let mut files = Vec::new();
        for path in &paths {
            if !path.is_dir() { files.extend(with_sparser(path)); continue; }
            files.extend(std::fs::read_dir(path)?.flatten().map(|entry| entry.path()).filter(|path| path.extension().is_some_and(|kind| ["glb", "png", "jpg", "tga", "exr"].iter().any(|one| kind.eq_ignore_ascii_case(one))) || path.ends_with("manifest.json")));
        }
        files.sort();
        files.dedup();
        (files, Value::Null)
    };
    let mut plan = plan(&files, &into, args)?;
    plan["grain"] = grain(project, &plan);
    let kept: Vec<PathBuf> = into.strip_prefix("/Game").into_iter().flat_map(|under| plan["models"].as_array().into_iter().chain(plan["pictures"].as_array()).flatten().map(move |one| project.root.join(format!("Content{under}/{}.uasset", one["name"].as_str().unwrap_or_default())))).collect();
    crate::mcp::plugin_gate("ue_model", None, &kept.iter().map(PathBuf::as_path).collect::<Vec<_>>())?;

    let before = crate::unreal_sources::before(&project.root)?;
    let between = project.root.join("Saved/Relay/Parted");
    parted(&mut plan, &between)?;
    let start = log_len(project);
    let log = || cap_lines(log_since(project, start, Some("LogInterchange.*(Error|Warning)|LogPython.*Error|Error:")), 40);
    let told = python_json_tx(&script(PY_IMPORT_ART, &plan), LONGEST, false);
    std::fs::remove_dir_all(&between).ok();
    let mut told = told
        .map_err(|error| if error.is::<Refused>() { error } else { anyhow!("{error:#}\n{}", log().join("\n")) })?;
    let wrong = before.after(&project.root, engine_root(project).ok().as_deref());
    if told["not_saved"].is_null() && !wrong.is_empty() { told["import_problems"] = json!(wrong); }
    if told["ok"] != true { told["import_log"] = json!(log()); }
    if !exported["accepted"].is_null() { told["accepted_problems"] = exported["accepted"].clone(); }
    known[&key] = json!({"into": into});
    std::fs::create_dir_all(project.root.join("Saved/Relay"))?;
    std::fs::write(places(project), serde_json::to_vec_pretty(&known)?)?;
    // Tens of megabytes that the game now has.
    if let Some(file) = plan["grain"]["file"].as_str() { std::fs::remove_file(file).ok(); }
    let shown = told.as_object_mut().and_then(|told| told.remove("show")).unwrap_or_default();
    if told["ok"] == true { if let Some(shown) = show_imported(&shown) { told["on_design"] = shown; } }
    told["seconds"] = json!(started.elapsed().as_secs());
    Ok(told)
}

#[cfg(test)]
#[path = "unreal_art_tests.rs"]
mod tests;
