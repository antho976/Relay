//! `.glb` and `.stl` files as triangles. What a `.glb` moves (bones, shapes between two) is read
//! as it stands at rest; its materials are their colour and its picture. Meshes packed with
//! Draco or meshopt are refused with what to do about it.

use crate::mesh::{pack, Place};
use crate::{add, cross, dot, sub, unit, V3};
use serde_json::Value;
use std::collections::HashMap;

/// Most triangles a file is drawn with.
const MAX_FACES: usize = 1_000_000;
/// A texture is kept no wider than this.
const TEXTURE_SIDE: usize = 1024;
const MAX_NESTED: usize = 64;
/// Faces of an `.stl` that meet at less than this are one curved surface: the cosine.
const CREASE: f32 = 0.82;
const PLAIN: [u8; 4] = [0xC9, 0xCD, 0xD3, 255];

/// Reads a picture's bytes (PNG or JPEG): its width, height and RGBA.
pub type Decode<'a> = &'a dyn Fn(&[u8]) -> Option<(u32, u32, Vec<u8>)>;

#[derive(Default)]
pub struct File {
    pub(crate) at: Vec<V3>,
    pub(crate) facing: Vec<[i16; 3]>,
    pub(crate) color: Vec<[u8; 4]>,
    pub(crate) uv: Vec<[f32; 2]>,
    pub(crate) corners: Vec<[u32; 3]>,
    pub(crate) pieces: Vec<FilePiece>,
    pub(crate) textures: Vec<Texture>,
}

pub(crate) struct FilePiece {
    pub name: String,
    pub open: bool,
    pub texture: Option<u16>,
    /// Its triangles end before this one.
    pub until: usize,
}

/// A picture on a surface, with a half-size copy of each for where it is seen small.
pub(crate) struct Texture {
    levels: Vec<(usize, usize, Vec<[u8; 4]>)>,
}

impl Texture {
    fn new(wide: usize, high: usize, rgba: &[u8]) -> Option<Texture> {
        if wide == 0 || high == 0 || rgba.len() < wide * high * 4 {
            return None;
        }
        let mut levels = vec![(wide, high, rgba[..wide * high * 4].as_chunks::<4>().0.to_vec())];
        while let Some((w, h, from)) = levels.last().filter(|(w, h, _)| *w > 1 || *h > 1) {
            let (nw, nh) = ((w / 2).max(1), (h / 2).max(1));
            let half = (0..nw * nh).map(|i| {
                let (x, y) = (i % nw * 2, i / nw * 2);
                let four = [(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)].map(|(x, y)| from[y.min(h - 1) * w + x.min(w - 1)]);
                std::array::from_fn(|k| (four.iter().map(|p| u32::from(p[k])).sum::<u32>() / 4) as u8)
            }).collect();
            levels.push((nw, nh, half));
        }
        // The first is let go once it is wider than a model is ever looked at.
        let keep = levels.iter().position(|(w, h, _)| *w.max(h) <= TEXTURE_SIDE).unwrap_or(0);
        levels.drain(..keep);
        Some(Texture { levels })
    }

    pub fn bytes(&self) -> usize {
        self.levels.iter().map(|(_, _, p)| p.len() * 4).sum()
    }

    /// Which of its copies to look at where a pixel covers this share of it.
    pub fn level(&self, share: f32) -> usize {
        let places = share * (self.levels[0].0 * self.levels[0].1) as f32;
        ((places.max(1.).log2() * 0.5).round() as usize).min(self.levels.len() - 1)
    }

    /// Its colour at `uv`, each 0 to 255.
    pub fn color(&self, uv: [f32; 2], level: usize) -> [f32; 3] {
        let (w, h, from) = &self.levels[level];
        let on = |n: f32, side: usize| {
            let at = (n - crate::floor(n) as f32) * side as f32 - 0.5;
            let low = crate::floor(at);
            // From half a place before the first to half a place past the last, which is the first.
            let (here, next) = (if low < 0 { side - 1 } else { (low as usize).min(side - 1) }, (low + 1) as usize);
            (here, if next >= side { 0 } else { next }, at - low as f32)
        };
        let ((x0, x1, fx), (y0, y1, fy)) = (on(uv[0], *w), on(uv[1], *h));
        let four = [(x0, y0, (1. - fx) * (1. - fy)), (x1, y0, fx * (1. - fy)), (x0, y1, (1. - fx) * fy), (x1, y1, fx * fy)];
        std::array::from_fn(|k| four.iter().map(|(x, y, by)| f32::from(from[y * w + x][k]) * by).sum())
    }
}

/// Reads a stored file by what it starts with.
pub fn read(bytes: &[u8], decode: Decode) -> Result<File, String> {
    let file = if bytes.starts_with(b"glTF") { glb(bytes, decode)? } else { stl(bytes)? };
    if file.corners.is_empty() {
        return Err("the file has no triangles".into());
    }
    Ok(file)
}

fn too_many(count: usize) -> Result<(), String> {
    if count > MAX_FACES {
        return Err(format!("the file has more than {MAX_FACES} triangles; export it with fewer (Blender's Decimate, or a level of detail)"));
    }
    Ok(())
}

// --- .stl -----------------------------------------------------------------------------------

fn stl(bytes: &[u8]) -> Result<File, String> {
    // Z is up in an .stl: what a printer lays down.
    let up = |[x, y, z]: V3| [x, z, -y];
    let count = bytes.get(80..84).map_or(0, |n| u32::from_le_bytes([n[0], n[1], n[2], n[3]]) as usize);
    let mut at: Vec<V3> = Vec::new();
    if bytes.len() >= 84 && bytes.len() - 84 == count * 50 {
        too_many(count)?;
        at.reserve(count * 3);
        for face in bytes[84..].as_chunks::<50>().0 {
            for corner in face[12..48].as_chunks::<12>().0 {
                at.push(up(std::array::from_fn(|k| f32::from_le_bytes([corner[k * 4], corner[k * 4 + 1], corner[k * 4 + 2], corner[k * 4 + 3]]))));
            }
        }
    } else {
        let text = std::str::from_utf8(bytes).ok().filter(|text| text.trim_start().starts_with("solid")).ok_or("the file is no .glb and no .stl")?;
        let mut words = text.split_ascii_whitespace();
        while let Some(word) = words.next() {
            if word == "vertex" {
                let mut next = || words.next().and_then(|n| n.parse::<f32>().ok()).ok_or("the .stl has a corner that is no three numbers");
                at.push(up([next()?, next()?, next()?]));
                too_many(at.len() / 3)?;
            }
        }
        at.truncate(at.len() / 3 * 3);
    }
    if at.iter().flatten().any(|n| !n.is_finite()) {
        return Err("the .stl has a corner that is no number".into());
    }
    let facing = smoothed(&at);
    let faces = at.len() / 3;
    Ok(File {
        color: vec![PLAIN; at.len()],
        corners: (0..faces as u32).map(|i| [i * 3, i * 3 + 1, i * 3 + 2]).collect(),
        pieces: vec![FilePiece { name: "stl".into(), open: true, texture: None, until: faces }],
        at, facing, ..File::default()
    })
}

/// The direction of each corner of loose triangles: that of the faces it meets that bend gently.
fn smoothed(at: &[V3]) -> Vec<[i16; 3]> {
    let flat: Vec<V3> = at.as_chunks::<3>().0.iter().map(|p| cross(sub(p[1], p[0]), sub(p[2], p[0]))).collect();
    let ways: Vec<V3> = flat.iter().map(|n| unit(*n)).collect();
    let mut order: Vec<u32> = (0..at.len() as u32).collect();
    let key = |i: u32| at[i as usize].map(f32::to_bits);
    order.sort_unstable_by_key(|i| key(*i));
    let mut out = vec![[0i16; 3]; at.len()];
    for here in order.chunk_by(|a, b| key(*a) == key(*b)) {
        for i in here {
            let way = ways[*i as usize / 3];
            // A corner hundreds of faces share is a fan: the nearest few say enough.
            let sum = here.iter().take(64).map(|j| *j as usize / 3).filter(|j| dot(ways[*j], way) > CREASE).fold(flat[*i as usize / 3], |sum, j| add(sum, flat[j]));
            out[*i as usize] = pack(if dot(sum, sum) > 0. { sum } else { way });
        }
    }
    out
}

// --- .glb -----------------------------------------------------------------------------------

struct Glb<'a> {
    json: Value,
    bin: &'a [u8],
    decode: Decode<'a>,
    out: File,
    /// The texture of each picture of the file already read.
    textures: HashMap<usize, Option<u16>>,
}

fn glb(bytes: &[u8], decode: Decode) -> Result<File, String> {
    let word = |at: usize| bytes.get(at..at + 4).map(|n| u32::from_le_bytes([n[0], n[1], n[2], n[3]]) as usize);
    if word(4) != Some(2) {
        return Err("the .glb is not of version 2".into());
    }
    let (mut at, mut json, mut bin) = (12, None, &[][..]);
    while let (Some(long), Some(kind)) = (word(at), word(at + 4)) {
        let held = bytes.get(at + 8..).and_then(|rest| rest.get(..long)).ok_or("the .glb is cut short")?;
        match kind {
            0x4E4F_534A => json = Some(serde_json::from_slice::<Value>(held).map_err(|e| format!("the .glb cannot be read: {e}"))?),
            0x004E_4942 => bin = held,
            _ => {}
        }
        at += 8 + long;
    }
    let json = json.ok_or("the .glb is cut short")?;
    for packed in json["extensionsRequired"].as_array().into_iter().flatten().filter_map(Value::as_str) {
        if matches!(packed, "KHR_draco_mesh_compression" | "EXT_meshopt_compression" | "KHR_meshopt_compression") {
            return Err(format!("the .glb's meshes are packed ({packed}); export it without mesh compression"));
        }
    }
    let mut file = Glb { json, bin, decode, out: File::default(), textures: HashMap::new() };
    let scene = file.json["scene"].as_u64().unwrap_or(0) as usize;
    let roots = list(&file.json["scenes"][scene]["nodes"]);
    if roots.is_empty() {
        // No scene said: every mesh where it was made.
        for mesh in 0..file.json["meshes"].as_array().map_or(0, Vec::len) {
            file.mesh(mesh, &Place::HERE)?;
        }
    }
    for node in roots {
        file.node(node, &Place::HERE, 0)?;
    }
    if !file.out.uv.is_empty() {
        file.out.uv.resize(file.out.at.len(), [0.; 2]);
    }
    Ok(file.out)
}

fn list(value: &Value) -> Vec<usize> {
    value.as_array().into_iter().flatten().filter_map(Value::as_u64).map(|n| n as usize).collect()
}

fn floats<const N: usize>(value: &Value) -> Option<[f32; N]> {
    let list = value.as_array().filter(|list| list.len() >= N)?;
    let mut out = [0.; N];
    for (out, n) in out.iter_mut().zip(list) {
        *out = n.as_f64()? as f32;
    }
    Some(out)
}

fn local(node: &Value) -> Place {
    if let Some(m) = floats::<16>(&node["matrix"]) {
        return Place { x: [m[0], m[1], m[2]], y: [m[4], m[5], m[6]], z: [m[8], m[9], m[10]], by: [m[12], m[13], m[14]] };
    }
    let [x, y, z, w] = floats(&node["rotation"]).unwrap_or([0., 0., 0., 1.]);
    let [sx, sy, sz] = floats(&node["scale"]).unwrap_or([1.; 3]);
    Place {
        x: [(1. - 2. * (y * y + z * z)) * sx, 2. * (x * y + z * w) * sx, 2. * (x * z - y * w) * sx],
        y: [2. * (x * y - z * w) * sy, (1. - 2. * (x * x + z * z)) * sy, 2. * (y * z + x * w) * sy],
        z: [2. * (x * z + y * w) * sz, 2. * (y * z - x * w) * sz, (1. - 2. * (x * x + y * y)) * sz],
        by: floats(&node["translation"]).unwrap_or([0.; 3]),
    }
}

fn to_srgb(n: f32) -> u8 {
    let n = n.clamp(0., 1.);
    ((if n <= 0.003_130_8 { n * 12.92 } else { 1.055 * n.powf(1. / 2.4) - 0.055 }) * 255. + 0.5) as u8
}

impl Glb<'_> {
    fn node(&mut self, at: usize, within: &Place, depth: usize) -> Result<(), String> {
        let node = &self.json["nodes"][at];
        if node.is_null() || depth > MAX_NESTED {
            return Ok(());
        }
        let place = within.after(&local(node));
        let (mesh, children) = (node["mesh"].as_u64(), list(&node["children"]));
        if let Some(mesh) = mesh {
            self.mesh(mesh as usize, &place)?;
        }
        for child in children {
            self.node(child, &place, depth + 1)?;
        }
        Ok(())
    }

    fn mesh(&mut self, at: usize, place: &Place) -> Result<(), String> {
        let mesh = self.json["meshes"][at].clone();
        let name = mesh["name"].as_str().map_or_else(|| format!("mesh {}", at + 1), String::from);
        for part in mesh["primitives"].as_array().into_iter().flatten() {
            let mode = part["mode"].as_u64().unwrap_or(4);
            if (4..=6).contains(&mode) {
                self.part(part, mode, &name, place)?;
            }
        }
        Ok(())
    }

    fn part(&mut self, part: &Value, mode: u64, name: &str, place: &Place) -> Result<(), String> {
        let with = &part["attributes"];
        let Some(points) = self.numbers(&with["POSITION"], 3)? else { return Ok(()) };
        let count = points.len() / 3;
        let order: Vec<u32> = match self.numbers(&part["indices"], 1)? {
            Some(order) => order.into_iter().map(|n| n as u32).collect(),
            None => (0..count as u32).collect(),
        };
        if order.iter().any(|i| *i as usize >= count) || points.iter().any(|n| !n.is_finite()) {
            return Err(format!("the .glb's mesh {name:?} points at corners it does not have"));
        }
        let mut faces: Vec<[u32; 3]> = match mode {
            4 => order.as_chunks::<3>().0.to_vec(),
            5 => order.windows(3).enumerate().map(|(i, w)| if i % 2 == 0 { [w[0], w[1], w[2]] } else { [w[1], w[0], w[2]] }).collect(),
            _ => order.windows(2).skip(1).map(|w| [order[0], w[0], w[1]]).collect(),
        };
        too_many(self.out.corners.len() + faces.len())?;
        let (turn, inside_out) = place.faces();
        let at: Vec<V3> = points.as_chunks::<3>().0.iter().map(|p| place.point(*p)).collect();
        if inside_out {
            faces.iter_mut().for_each(|f| f.swap(1, 2));
        }
        let given = self.numbers(&with["NORMAL"], 3)?.filter(|n| n.len() == points.len());
        let facing: Vec<[i16; 3]> = match given {
            Some(n) => n.as_chunks::<3>().0.iter().map(|n| pack(turn.point(*n))).collect(),
            None => {
                let mut sum = vec![[0f32; 3]; count];
                for face in &faces {
                    let [a, b, c] = face.map(|i| at[i as usize]);
                    let flat = cross(sub(b, a), sub(c, a));
                    face.iter().for_each(|i| sum[*i as usize] = add(sum[*i as usize], flat));
                }
                sum.into_iter().map(pack).collect()
            }
        };
        let material = part["material"].as_u64().map(|i| self.json["materials"][i as usize].clone()).unwrap_or_default();
        // Older exports say a surface's colour and picture under this name.
        let gloss = &material["extensions"]["KHR_materials_pbrSpecularGlossiness"];
        let look = &material["pbrMetallicRoughness"];
        let base: [f32; 4] = floats(&look["baseColorFactor"]).or_else(|| floats(&gloss["diffuseFactor"])).unwrap_or([1.; 4]);
        let picture = if look["baseColorTexture"].is_object() { &look["baseColorTexture"] } else { &gloss["diffuseTexture"] };
        let mut texture = None;
        if let Some(source) = picture["index"].as_u64().map(|i| i as usize) {
            texture = self.texture(source);
        }
        let set = picture["extensions"]["KHR_texture_transform"]["texCoord"].as_u64().or(picture["texCoord"].as_u64()).unwrap_or(0);
        let uv = if texture.is_some() { self.numbers(&with[format!("TEXCOORD_{set}")], 2)?.filter(|uv| uv.len() == count * 2) } else { None };
        if uv.is_none() {
            texture = None;
        }
        let shades = self.numbers(&with["COLOR_0"], 0)?.filter(|c| c.len() == count * 3 || c.len() == count * 4);
        let wide = shades.as_ref().map_or(0, |c| c.len() / count.max(1));
        let bare = material.is_null() && shades.is_none();

        let from = self.out.at.len() as u32;
        self.out.at.extend(at);
        self.out.facing.extend(facing);
        self.out.color.extend((0..count).map(|i| match &shades {
            _ if bare => PLAIN,
            Some(c) => { let c = &c[i * wide..]; [to_srgb(base[0] * c[0]), to_srgb(base[1] * c[1]), to_srgb(base[2] * c[2]), 255] }
            None => [to_srgb(base[0]), to_srgb(base[1]), to_srgb(base[2]), 255],
        }));
        if let Some(uv) = uv {
            let moved = &picture["extensions"]["KHR_texture_transform"];
            let (scale, by): ([f32; 2], [f32; 2]) = (floats(&moved["scale"]).unwrap_or([1.; 2]), floats(&moved["offset"]).unwrap_or([0.; 2]));
            self.out.uv.resize(from as usize, [0.; 2]);
            self.out.uv.extend(uv.as_chunks::<2>().0.iter().map(|p| { let p = [p[0] * scale[0] + by[0], p[1] * scale[1] + by[1]]; if p[0].is_finite() && p[1].is_finite() { p } else { [0.; 2] } }));
        }
        self.out.corners.extend(faces.into_iter().map(|f| f.map(|i| from + i)));
        let until = self.out.corners.len();
        if self.out.pieces.len() < usize::from(u16::MAX) / 2 {
            self.out.pieces.push(FilePiece { name: name.into(), open: material["doubleSided"] == true, texture, until });
        } else if let Some(last) = self.out.pieces.last_mut() {
            last.until = until;
        }
        Ok(())
    }

    fn texture(&mut self, at: usize) -> Option<u16> {
        let said = &self.json["textures"][at];
        let image = said["source"].as_u64().or(said["extensions"]["EXT_texture_webp"]["source"].as_u64())? as usize;
        if let Some(read) = self.textures.get(&image) {
            return *read;
        }
        let made = self.view(self.json["images"][image]["bufferView"].as_u64()).and_then(|(bytes, _)| (self.decode)(bytes)).and_then(|(w, h, rgba)| Texture::new(w as usize, h as usize, &rgba));
        let read = made.map(|made| {
            self.out.textures.push(made);
            (self.out.textures.len() - 1) as u16
        });
        self.textures.insert(image, read);
        read
    }

    /// A view's bytes and how far apart what it holds stands.
    fn view(&self, at: Option<u64>) -> Option<(&[u8], usize)> {
        let view = &self.json["bufferViews"][at? as usize];
        let (from, long) = (view["byteOffset"].as_u64().unwrap_or(0) as usize, view["byteLength"].as_u64()? as usize);
        Some((self.bin.get(from..from.checked_add(long)?)?, view["byteStride"].as_u64().unwrap_or(0) as usize))
    }

    /// An accessor's numbers in a row, `None` when nothing names one. `each`: how many one of
    /// its things is, 0 for as many as it says.
    fn numbers(&self, at: &Value, each: usize) -> Result<Option<Vec<f32>>, String> {
        let Some(at) = at.as_u64() else { return Ok(None) };
        let said = &self.json["accessors"][at as usize];
        let has = match said["type"].as_str() { Some("SCALAR") => 1, Some("VEC2") => 2, Some("VEC3") => 3, Some("VEC4") => 4, _ => 0 };
        let count = said["count"].as_u64().unwrap_or(0) as usize;
        if has == 0 || (each != 0 && each != has) {
            return Err("the .glb says its corners in a way it should not".into());
        }
        if count > MAX_FACES * 3 {
            too_many(count)?;
        }
        let Some(view) = said["bufferView"].as_u64() else {
            return if said["sparse"].is_object() { Err("the .glb says its corners as changes to none (sparse), which is not read".into()) } else { Ok(Some(vec![0.; count * has])) };
        };
        let wide = match said["componentType"].as_u64() { Some(5120 | 5121) => 1, Some(5122 | 5123) => 2, Some(5125 | 5126) => 4, _ => return Err("the .glb has numbers of an unknown kind".into()) };
        let whole = said["normalized"] == true;
        let short = || String::from("the .glb is cut short");
        let (bytes, apart) = self.view(Some(view)).ok_or_else(short)?;
        let apart = if apart == 0 { wide * has } else { apart };
        let bytes = bytes.get(said["byteOffset"].as_u64().unwrap_or(0) as usize..).ok_or_else(short)?;
        if count > 0 && (count - 1).saturating_mul(apart).saturating_add(wide * has) > bytes.len() {
            return Err(short());
        }
        let kind = said["componentType"].as_u64().unwrap_or(0);
        let mut out = Vec::with_capacity(count * has);
        for i in 0..count {
            for k in 0..has {
                let b = &bytes[i * apart + k * wide..];
                out.push(match kind {
                    5120 => f32::from(b[0] as i8) / if whole { 127. } else { 1. },
                    5121 => f32::from(b[0]) / if whole { 255. } else { 1. },
                    5122 => f32::from(i16::from_le_bytes([b[0], b[1]])) / if whole { 32767. } else { 1. },
                    5123 => f32::from(u16::from_le_bytes([b[0], b[1]])) / if whole { 65535. } else { 1. },
                    // Whole up to 16 million, more corners than a file is read with.
                    5125 => u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as f32,
                    _ => f32::from_le_bytes([b[0], b[1], b[2], b[3]]),
                });
            }
        }
        Ok(Some(out))
    }
}

#[cfg(test)]
pub(crate) mod tests {
    use super::*;
    use serde_json::json;

    /// A square in the z = 0 plane, its picture two pixels: red on the left, blue on the right.
    pub(crate) fn square() -> Vec<u8> {
        let mut bin = Vec::new();
        for n in [0f32, 0., 0., 1., 0., 0., 1., 1., 0., 0., 1., 0.] { bin.extend(n.to_le_bytes()); }
        for n in [0f32, 1., 1., 1., 1., 0., 0., 0.] { bin.extend(n.to_le_bytes()); }
        for n in [0u16, 1, 2, 0, 2, 3] { bin.extend(n.to_le_bytes()); }
        bin.extend([1, 2, 3, 4]);
        let json = json!({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
            "nodes": [{"translation": [10, 0, 0], "children": [1]}, {"mesh": 0, "scale": [2, 2, 2]}],
            "meshes": [{"name": "card", "primitives": [{"attributes": {"POSITION": 0, "TEXCOORD_0": 1}, "indices": 2, "material": 0}]}],
            "materials": [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}], "textures": [{"source": 0}], "images": [{"bufferView": 3, "mimeType": "image/png"}],
            "accessors": [{"bufferView": 0, "componentType": 5126, "count": 4, "type": "VEC3"}, {"bufferView": 1, "componentType": 5126, "count": 4, "type": "VEC2"}, {"bufferView": 2, "componentType": 5123, "count": 6, "type": "SCALAR"}],
            "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": 48}, {"buffer": 0, "byteOffset": 48, "byteLength": 32}, {"buffer": 0, "byteOffset": 80, "byteLength": 12}, {"buffer": 0, "byteOffset": 92, "byteLength": 4}]});
        let mut text = json.to_string().into_bytes();
        while !text.len().is_multiple_of(4) { text.push(b' '); }
        let mut out = b"glTF".to_vec();
        for n in [2, (28 + text.len() + bin.len()) as u32, text.len() as u32, 0x4E4F_534A] { out.extend(n.to_le_bytes()); }
        out.extend(text);
        for n in [bin.len() as u32, 0x004E_4942] { out.extend(n.to_le_bytes()); }
        out.extend(bin);
        out
    }

    pub(crate) fn two(_: &[u8]) -> Option<(u32, u32, Vec<u8>)> {
        Some((2, 1, vec![255, 0, 0, 255, 0, 0, 255, 255]))
    }

    #[test]
    fn a_glb_is_read_where_its_nodes_put_it() {
        let file = read(&square(), &two).unwrap();
        assert_eq!((file.corners.len(), file.at[2]), (2, [12., 2., 0.]));
        assert_eq!((file.facing[0], file.pieces[0].name.as_str(), file.pieces[0].texture), ([0, 0, 32767], "card", Some(0)));
        // Cut short anywhere it is refused, never read past its end.
        let whole = square();
        for end in 0..whole.len() {
            assert!(read(&whole[..end], &two).is_err(), "{end}");
        }
    }

    #[test]
    fn an_stl_is_read_both_ways_and_stood_up() {
        let text = "solid a\nfacet normal 0 0 1\nouter loop\nvertex 0 0 5\nvertex 1 0 5\nvertex 0 1 5\nendloop\nendfacet\nendsolid a";
        let file = read(text.as_bytes(), &two).unwrap();
        assert_eq!((file.at[0], file.facing[0]), ([0., 5., 0.], [0, 32767, 0]));
        let mut bytes = vec![0u8; 84];
        bytes[80] = 1;
        for n in [0f32, 0., 1., 0., 0., 5., 1., 0., 5., 0., 1., 5.] { bytes.extend(n.to_le_bytes()); }
        bytes.extend([0, 0]);
        assert_eq!(read(&bytes, &two).unwrap().at, file.at);
        assert!(read(b"not a model", &two).is_err());
        assert!(read(b"solid nothing", &two).is_err());
    }
}
