//! A finished asset as a binary glTF 2.0 (.glb) that UE5 imports through Interchange: one
//! primitive a material slot, positions, normals, TEXCOORD_0 and COLOR_0 (linear, as kit.py's
//! FBX), its collision as sibling meshes named UCX_<name>_NN. Same asset, same bytes: no
//! timestamps, keys in a fixed order, vertices in order of first use.
//!
//! Axes: recipes are Z up in metres; glTF is Y up, so (x, y, z) is written (x, z, -y), and V is
//! flipped (glTF's UV origin is top left), as Blender's glTF exporter does.

use crate::finish::Finished;
use relay_mesh::math::V3;
use relay_mesh::Mesh;
use serde_json::{json, Value};

/// What the vertex colour shows in a picture of the asset.
#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Serialize, serde::Deserialize, Default)]
#[serde(rename_all = "lowercase")]
pub enum Overlay {
    /// Each material its own flat colour.
    #[default]
    Materials,
    /// Worn faces light, the rest dark (the R channel).
    Wear,
    /// Dirt from ambient occlusion (the G channel).
    Dirt,
    /// Each part its own colour: which recipe line made what.
    Parts,
}

/// What makes a written vertex: position, normal and UV bits, colour; tangent and second UV of a painted one.
type Corner = (u32, [u32; 3], [u32; 2], [u8; 4], [u32; 6]);

pub(crate) fn y_up(p: V3) -> V3 {
    [p[0], p[2], -p[1]]
}

/// A tangent as glTF wants it: of unit length. Where a triangle's UVs have
/// no area there is no tangent to find; any direction across the normal is then as good, and the
/// file stays valid (a validator refuses a tangent of length 0).
pub(crate) fn tangent(t: V3, n: V3) -> V3 {
    let len = |v: V3| (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt();
    // One that was found is kept to the bit: the normal map was baked against it.
    let l = len(t);
    if (l - 1.).abs() < 1e-3 {
        return t;
    }
    if l > 1e-6 && l.is_finite() {
        return t.map(|x| x / l);
    }
    // The axis least like the normal, made square to it.
    let a = if n[0].abs() < 0.9 { [1., 0., 0.] } else { [0., 1., 0.] };
    let d = a[0] * n[0] + a[1] * n[1] + a[2] * n[2];
    let v = [a[0] - n[0] * d, a[1] - n[1] * d, a[2] - n[2] * d];
    let l = len(v).max(1e-12);
    v.map(|x| x / l)
}

pub(crate) struct Buf {
    pub bin: Vec<u8>,
    pub views: Vec<Value>,
    pub accessors: Vec<Value>,
}

impl Buf {
    pub fn push(&mut self, bytes: &[u8], target: Option<u32>) -> usize {
        while !self.bin.len().is_multiple_of(4) {
            self.bin.push(0);
        }
        let mut v = json!({"buffer": 0, "byteOffset": self.bin.len(), "byteLength": bytes.len()});
        if let Some(t) = target {
            v["target"] = json!(t);
        }
        self.bin.extend_from_slice(bytes);
        self.views.push(v);
        self.views.len() - 1
    }

    pub fn floats(&mut self, data: &[f32], kind: &str, minmax: bool) -> usize {
        let n = match kind { "VEC2" => 2, "VEC3" => 3, _ => 4 };
        let bytes: Vec<u8> = data.iter().flat_map(|f| f.to_le_bytes()).collect();
        let view = self.push(&bytes, Some(34962));
        let mut a = json!({"bufferView": view, "componentType": 5126, "count": data.len() / n, "type": kind});
        if minmax && !data.is_empty() {
            let lo: Vec<f32> = (0..n).map(|k| data.iter().skip(k).step_by(n).cloned().fold(f32::MAX, f32::min)).collect();
            let hi: Vec<f32> = (0..n).map(|k| data.iter().skip(k).step_by(n).cloned().fold(f32::MIN, f32::max)).collect();
            a["min"] = json!(lo);
            a["max"] = json!(hi);
        }
        self.accessors.push(a);
        self.accessors.len() - 1
    }

    pub fn colors(&mut self, data: &[[u8; 4]]) -> usize {
        let bytes: Vec<u8> = data.iter().flatten().copied().collect();
        let view = self.push(&bytes, Some(34962));
        self.accessors.push(json!({"bufferView": view, "componentType": 5121, "normalized": true, "count": data.len(), "type": "VEC4"}));
        self.accessors.len() - 1
    }

    pub fn indices(&mut self, idx: &[u32], vertices: usize) -> usize {
        let (bytes, kind): (Vec<u8>, u32) = if vertices <= u16::MAX as usize {
            (idx.iter().flat_map(|&i| (i as u16).to_le_bytes()).collect(), 5123)
        } else {
            (idx.iter().flat_map(|i| i.to_le_bytes()).collect(), 5125)
        };
        let view = self.push(&bytes, Some(34963));
        self.accessors.push(json!({"bufferView": view, "componentType": kind, "count": idx.len(), "type": "SCALAR"}));
        self.accessors.len() - 1
    }
}

/// A stable colour for a name or number: what a material or part is drawn in.
pub fn palette(seed: u64) -> [f32; 3] {
    let h = (seed.wrapping_mul(0x9E37_79B9_7F4A_7C15) >> 40) as f32 / (1u64 << 24) as f32;
    // HSV with fixed saturation and value, so every colour reads on grey.
    let (s, v) = (0.45, 0.85);
    let i = (h * 6.).floor();
    let f = h * 6. - i;
    let (p, q, t) = (v * (1. - s), v * (1. - s * f), v * (1. - s * (1. - f)));
    match i as i32 % 6 {
        0 => [v, t, p],
        1 => [q, v, p],
        2 => [p, v, t],
        3 => [p, q, v],
        4 => [t, p, v],
        _ => [v, p, q],
    }
}

/// The finished asset as a .glb for the game.
pub fn write_glb(f: &Finished) -> Vec<u8> {
    write(f, None)
}

/// The same asset drawn for a picture: flat colours by material, or a channel or the parts.
pub fn write_preview(f: &Finished, overlay: Overlay) -> Vec<u8> {
    write(f, Some(overlay))
}

fn write(f: &Finished, preview: Option<Overlay>) -> Vec<u8> {
    let m = &f.mesh;
    let normals = m.v3s("normal");
    let uvs = m.v2s("uv");
    let colors = m.rgba8s("color");
    let mats = m.u32s("mat");
    let parts = m.u32s("part");
    // A painted model's own: a picture for looking at does without.
    let maps = f.maps.as_ref().filter(|_| preview.is_none());
    let tangents = m.v3s("tangent").zip(m.f32s("tangent_w")).filter(|_| preview.is_none());
    let second = m.v2s("uv2").filter(|_| preview.is_none());
    let (mut tan, mut tex2) = (Vec::new(), Vec::new());
    let mut buf = Buf { bin: Vec::new(), views: Vec::new(), accessors: Vec::new() };
    // One vertex a distinct (position, normal, uv, colour) corner. The corners of one position are
    // few, so each position keeps a chain of the vertices made from it, and a corner is compared
    // with those alone: no hashing, and the same vertices in the same order as a map gave.
    let mut head = vec![u32::MAX; m.positions.len()];
    let (mut chain, mut made): (Vec<u32>, Vec<Corner>) = (Vec::with_capacity(m.corners()), Vec::with_capacity(m.corners()));
    let (mut pos, mut nrm, mut tex, mut col) = (Vec::new(), Vec::new(), Vec::new(), Vec::new());
    let mut corner_vertex = Vec::with_capacity(m.corners());
    for c in 0..m.corners() {
        let v = m.corner_verts[c];
        let n = normals.map_or([0.; 3], |n| n[c]);
        let uv = uvs.map_or([0.; 2], |u| u[c]);
        let face = c / 3;
        let color = match preview {
            None => colors.map_or([255; 4], |k| k[c]),
            Some(Overlay::Materials) => [255; 4],
            Some(Overlay::Wear) => {
                let r = colors.map_or(0, |k| k[c][0]);
                [r.max(40), r.max(40), r.max(40), 255]
            }
            Some(Overlay::Dirt) => {
                let g = 255 - colors.map_or(0, |k| k[c][1]);
                [g, g, g, 255]
            }
            Some(Overlay::Parts) => {
                let p = palette(parts.map_or(0, |p| p[face]) as u64 + 1);
                [(p[0] * 255.) as u8, (p[1] * 255.) as u8, (p[2] * 255.) as u8, 255]
            }
        };
        let (t, u2) = (tangents.map_or([0.; 4], |(t, w)| { let t = y_up(tangent(t[c], n)); [t[0], t[1], t[2], if w[c] < 0. { -1. } else { 1. }] }), second.map_or([0.; 2], |u| u[c]));
        let key = (v, n.map(f32::to_bits), uv.map(f32::to_bits), color, [t[0], t[1], t[2], t[3], u2[0], u2[1]].map(f32::to_bits));
        let mut id = head[v as usize];
        while id != u32::MAX && made[id as usize] != key {
            id = chain[id as usize];
        }
        if id == u32::MAX {
            id = made.len() as u32;
            chain.push(head[v as usize]);
            head[v as usize] = id;
            made.push(key);
            pos.extend(y_up(m.positions[v as usize]));
            nrm.extend(y_up(n));
            tex.extend([uv[0], 1. - uv[1]]);
            col.push(color);
            if tangents.is_some() { tan.extend(t); }
            if second.is_some() { tex2.extend([u2[0], 1. - u2[1]]); }
        }
        corner_vertex.push(id);
    }
    let count = pos.len() / 3;
    let pa = buf.floats(&pos, "VEC3", true);
    let na = buf.floats(&nrm, "VEC3", false);
    let ta = buf.floats(&tex, "VEC2", false);
    let ca = buf.colors(&col);
    let extra = [("TANGENT", tangents.map(|_| buf.floats(&tan, "VEC4", false))), ("TEXCOORD_1", second.map(|_| buf.floats(&tex2, "VEC2", false)))];
    // glTF multiplies a picture by the vertex colour, and ours holds wear and dirt: not on what is painted.
    let bare = |s: u32| maps.zip(f.mats.get(s as usize)).and_then(|(x, m)| x.of(m)).is_some_and(|x| x.out.within());
    let slots = f.mats.len().max(1);
    let mut primitives = Vec::new();
    for s in 0..slots as u32 {
        let idx: Vec<u32> = (0..m.faces()).filter(|&t| mats.map_or(0, |x| x[t]) == s).flat_map(|t| corner_vertex[t * 3..t * 3 + 3].iter().copied()).collect();
        if idx.is_empty() {
            continue;
        }
        let ia = buf.indices(&idx, count);
        let mut attrs = json!({"POSITION": pa, "NORMAL": na, "TEXCOORD_0": ta});
        if preview != Some(Overlay::Materials) && !bare(s) {
            attrs["COLOR_0"] = json!(ca);
        }
        for (name, a) in &extra {
            if let Some(a) = a { attrs[*name] = json!(a); }
        }
        primitives.push(json!({"attributes": attrs, "indices": ia, "material": s}));
    }
    let mut images = Vec::new();
    let materials: Vec<Value> = (0..slots)
        .map(|s| {
            let name = f.mats.get(s).cloned().unwrap_or_else(|| "Default".into());
            let mut mat = plain_material(&name);
            if let Some(x) = maps.and_then(|x| x.of(&name)) {
                let own;
                (mat, own) = x.put(&mut buf, images.len());
                images.extend(own);
            }
            if let Some(o) = preview {
                let base = if o == Overlay::Materials { palette(crate::seed_of(&name)) } else { [1.; 3] };
                mat["pbrMetallicRoughness"] = json!({"baseColorFactor": [base[0], base[1], base[2], 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.8});
            }
            mat
        })
        .collect();
    let mut meshes = vec![json!({"name": f.name, "primitives": primitives})];
    let mut nodes = vec![json!({"name": f.name, "mesh": 0})];
    if preview.is_none() {
        for (i, c) in f.collision.iter().enumerate() {
            let p: Vec<f32> = c.positions.iter().flat_map(|p| y_up(*p)).collect();
            let a = buf.floats(&p, "VEC3", true);
            let idx: Vec<u32> = c.corner_verts.to_vec();
            let ia = buf.indices(&idx, c.vertices());
            let name = format!("UCX_{}_{i:02}", f.name);
            // The model's first material, which it already has: an importer warns of a primitive with
            // none, and a collision mesh makes no section of its own. Its textures want UVs, all zero.
            let mut prim = json!({"attributes": {"POSITION": a}, "indices": ia});
            if let Some(first) = materials.first() {
                prim["material"] = json!(0);
                if first.to_string().contains("Texture\"") {
                    prim["attributes"]["TEXCOORD_0"] = json!(buf.floats(&vec![0.; 2 * c.vertices()], "VEC2", false));
                }
            }
            meshes.push(json!({"name": name, "primitives": [prim]}));
            nodes.push(json!({"name": name, "mesh": meshes.len() - 1}));
        }
    }
    let mut doc = json!({
        "asset": {"version": "2.0", "generator": "relay-art"},
        "scene": 0,
        "scenes": [{"nodes": (0..nodes.len()).collect::<Vec<_>>()}],
        "nodes": nodes,
        "meshes": meshes,
        "materials": materials,
    });
    if !images.is_empty() {
        doc["textures"] = json!((0..images.len()).map(|i| json!({"source": i})).collect::<Vec<_>>());
        doc["images"] = json!(images);
    }
    pack(doc, buf)
}

/// A document and its numbers as the bytes of a .glb.
pub(crate) fn pack(mut doc: Value, mut buf: Buf) -> Vec<u8> {
    while !buf.bin.len().is_multiple_of(4) {
        buf.bin.push(0);
    }
    doc["accessors"] = json!(buf.accessors);
    doc["bufferViews"] = json!(buf.views);
    doc["buffers"] = json!([{"byteLength": buf.bin.len()}]);
    let mut text = serde_json::to_vec(&doc).expect("json");
    while !text.len().is_multiple_of(4) {
        text.push(b' ');
    }
    let total = 12 + 8 + text.len() + 8 + buf.bin.len();
    let mut out = Vec::with_capacity(total);
    out.extend_from_slice(b"glTF");
    out.extend_from_slice(&2u32.to_le_bytes());
    out.extend_from_slice(&(total as u32).to_le_bytes());
    out.extend_from_slice(&(text.len() as u32).to_le_bytes());
    out.extend_from_slice(b"JSON");
    out.extend_from_slice(&text);
    out.extend_from_slice(&(buf.bin.len() as u32).to_le_bytes());
    out.extend_from_slice(b"BIN\0");
    out.extend_from_slice(&buf.bin);
    out
}

/// Reads back the triangles of a .glb's first mesh (all its primitives), Z up again.
pub fn read_glb(bytes: &[u8]) -> Result<Mesh, String> {
    import(bytes, "file").map(|f| f.mesh)
}

/// The same file as Godot's importer wants it, which reads names: a hull is a convex collision
/// shape and not a thing to see, and the clips in `loops` go round.
pub fn for_godot(glb: &[u8], loops: &[&str]) -> Vec<u8> {
    let word = |at: usize| glb.get(at..at + 4).map(|b| u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as usize);
    let Some((n, mut doc)) = word(12).and_then(|n| Some((n, serde_json::from_slice::<Value>(glb.get(20..20 + n)?).ok()?))) else { return glb.to_vec() };
    // `get_mut`, not indexing: indexing a missing key writes `null` there, which glTF refuses.
    for kind in ["nodes", "meshes"] {
        for x in doc.get_mut(kind).and_then(Value::as_array_mut).into_iter().flatten() {
            if let Some(hull) = x["name"].as_str().and_then(|n| n.strip_prefix("UCX_")).map(|n| format!("{n}-convcolonly")) {
                x["name"] = json!(hull);
            }
        }
    }
    for a in doc.get_mut("animations").and_then(Value::as_array_mut).into_iter().flatten() {
        if let Some(name) = a["name"].as_str().filter(|n| loops.contains(n)).map(|n| format!("{n}-loop")) {
            a["name"] = json!(name);
        }
    }
    let mut text = doc.to_string().into_bytes();
    text.resize(text.len().next_multiple_of(4), b' ');
    let rest = &glb[20 + n..];
    let mut out = Vec::with_capacity(20 + text.len() + rest.len());
    out.extend_from_slice(&glb[..8]);
    out.extend_from_slice(&((20 + text.len() + rest.len()) as u32).to_le_bytes());
    out.extend_from_slice(&(text.len() as u32).to_le_bytes());
    out.extend_from_slice(&glb[16..20]);
    out.extend_from_slice(&text);
    out.extend_from_slice(rest);
    out
}

/// A .glb this tool did not make, as a finished asset: the first mesh not named UCX_ with its
/// normals, UVs, colours and material slots where the file has them, and the UCX_ meshes as its
/// collision. For checking files made elsewhere.
pub fn import(bytes: &[u8], name: &str) -> Result<Finished, String> {
    if bytes.len() < 20 || &bytes[0..4] != b"glTF" {
        return Err("not a .glb".into());
    }
    let jlen = u32::from_le_bytes(bytes[12..16].try_into().unwrap()) as usize;
    let doc: Value = serde_json::from_slice(bytes.get(20..20 + jlen).ok_or("cut short")?).map_err(|e| e.to_string())?;
    let bin = bytes.get(20 + jlen + 8..).unwrap_or(&[]);
    let acc = |i: &Value| -> Result<(Vec<f32>, usize), String> {
        let a = &doc["accessors"][i.as_u64().ok_or("accessor")? as usize];
        let v = &doc["bufferViews"][a["bufferView"].as_u64().ok_or("view")? as usize];
        let off = v["byteOffset"].as_u64().unwrap_or(0) as usize + a["byteOffset"].as_u64().unwrap_or(0) as usize;
        let count = a["count"].as_u64().ok_or("count")? as usize;
        let n = match a["type"].as_str() { Some("SCALAR") => 1, Some("VEC2") => 2, Some("VEC3") => 3, Some("VEC4") => 4, _ => return Err("type".into()) };
        let kind = a["componentType"].as_u64().unwrap_or(0);
        let norm = a["normalized"] == true;
        let width = match kind { 5121 => 1, 5123 => 2, 5125 | 5126 => 4, _ => return Err(format!("component type {kind}")) };
        let stride = v["byteStride"].as_u64().map_or(n * width, |s| s as usize);
        let mut out = Vec::with_capacity(count * n);
        for e in 0..count {
            for k in 0..n {
                let at = off + e * stride + k * width;
                let b = bin.get(at..at + width).ok_or("out of range")?;
                out.push(match kind {
                    5121 => b[0] as f32 / if norm { 255. } else { 1. },
                    5123 => u16::from_le_bytes([b[0], b[1]]) as f32 / if norm { 65535. } else { 1. },
                    5125 => u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as f32,
                    _ => f32::from_le_bytes([b[0], b[1], b[2], b[3]]),
                });
            }
        }
        Ok((out, n))
    };
    let z_up = |q: &[f32]| -> V3 { [q[0], -q[2], q[1]] };
    let meshes = doc["meshes"].as_array().ok_or("no meshes")?;
    let mesh_name = |m: &Value| m["name"].as_str().unwrap_or("").to_string();
    let mut main: Option<Mesh> = None;
    let mut collision = Vec::new();
    let mut slots: Vec<String> = Vec::new();
    for m in meshes {
        let ucx = mesh_name(m).starts_with("UCX_");
        if !ucx && main.is_some() {
            continue;
        }
        let mut whole = Mesh::new();
        let (mut normals, mut uvs, mut colors, mut mats) = (Vec::new(), Vec::new(), Vec::new(), Vec::new());
        let (mut has_n, mut has_uv, mut has_c) = (true, true, true);
        for prim in m["primitives"].as_array().ok_or("no primitives")? {
            let at = &prim["attributes"];
            let (p, _) = acc(&at["POSITION"])?;
            let pos: Vec<V3> = p.as_chunks::<3>().0.iter().map(|q| z_up(q)).collect();
            let idx: Vec<u32> = if prim["indices"].is_null() { (0..pos.len() as u32).collect() } else { acc(&prim["indices"])?.0.into_iter().map(|x| x as u32).collect() };
            let n = if at["NORMAL"].is_null() { has_n = false; None } else { Some(acc(&at["NORMAL"])?.0) };
            let t = if at["TEXCOORD_0"].is_null() { has_uv = false; None } else { Some(acc(&at["TEXCOORD_0"])?.0) };
            let c = if at["COLOR_0"].is_null() { has_c = false; None } else { Some(acc(&at["COLOR_0"])?) };
            let slot = prim["material"].as_u64().map(|i| doc["materials"][i as usize]["name"].as_str().unwrap_or("").to_string()).unwrap_or_default();
            let s = match slots.iter().position(|x| *x == slot) {
                Some(s) => s,
                None => {
                    slots.push(slot);
                    slots.len() - 1
                }
            } as u32;
            for &i in &idx {
                let i = i as usize;
                if let Some(n) = &n { normals.push(z_up(&n[i * 3..i * 3 + 3])); }
                if let Some(t) = &t { uvs.push([t[i * 2], 1. - t[i * 2 + 1]]); }
                if let Some((c, w)) = &c { colors.push(std::array::from_fn(|k| if k < *w { (c[i * w + k] * 255. + 0.5) as u8 } else { 255 })); }
            }
            mats.extend(std::iter::repeat_n(s, idx.len() / 3));
            whole.append(&Mesh::from_triangles(pos, idx.as_chunks::<3>().0));
        }
        if ucx {
            collision.push(whole.weld(0.));
            continue;
        }
        use relay_mesh::{Data, Domain};
        use std::sync::Arc;
        if has_n && normals.len() == whole.corners() { whole.set_layer("normal", Domain::Corner, Data::V3(Arc::new(normals))); }
        if has_uv && uvs.len() == whole.corners() { whole.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uvs))); }
        if has_c && colors.len() == whole.corners() { whole.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(colors))); }
        whole.set_layer("mat", Domain::Face, Data::U32(Arc::new(mats)));
        main = Some(whole);
    }
    let mesh = main.ok_or("no mesh")?;
    let name = meshes.iter().map(mesh_name).find(|n| !n.starts_with("UCX_") && !n.is_empty()).unwrap_or_else(|| name.to_string());
    let worn = doc["materials"].as_array().into_iter().flatten().filter(|m| !m["pbrMetallicRoughness"]["baseColorTexture"].is_null() || crate::tex::stuff::is_said(m)).filter_map(|m| m["name"].as_str().map(str::to_string)).collect();
    Ok(Finished { name, mesh, mats: slots, collision, timings: Default::default(), notes: Vec::new(), maps: None, worn })
}

/// A material by its name alone; the game gives it its look.
pub fn plain_material(name: &str) -> Value {
    // A leaf is one sheet, seen from both its sides.
    if ["leaves", "leaf", "grass", "fern", "reed"].iter().any(|w| name.to_lowercase().contains(w)) { return json!({"name": name, "doubleSided": true}) }
    json!({"name": name})
}
