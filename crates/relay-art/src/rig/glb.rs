//! Figures in and out of `.glb`: skins of up to eight bones a point, clips, morphs, and the
//! file's own materials and pictures carried through. glTF is Y up; a figure is Z up.

use super::math::Trs;
use super::{Clip, Figure, Look, Morph, Raw, RawClip, RawMesh, RawNode};
use crate::gltf::{pack, y_up, Buf};
use relay_mesh::math::{Xf, V3};
use serde_json::{json, Value};
use std::collections::HashMap;

fn z_up(p: &[f32]) -> V3 {
    [p[0], -p[2], p[1]]
}

/// glTF's space to the figure's.
const UP: Xf = Xf([[1., 0., 0., 0.], [0., 0., -1., 0.], [0., 1., 0., 0.]]);
const DOWN: Xf = Xf([[1., 0., 0., 0.], [0., 0., 1., 0.], [0., -1., 0., 0.]]);

/// A matrix of glTF's space as the same matrix of the figure's.
fn turned(m: &Xf) -> Xf {
    UP.then_after(m).then_after(&DOWN)
}

struct File<'a> {
    doc: Value,
    bin: &'a [u8],
}

impl File<'_> {
    fn view(&self, i: usize) -> Result<&[u8], String> {
        let v = &self.doc["bufferViews"][i];
        if v["buffer"].as_u64() != Some(0) || self.doc["buffers"][0]["uri"].is_string() {
            return Err("its numbers are in another file: export it as one .glb".into());
        }
        let off = v["byteOffset"].as_u64().unwrap_or(0) as usize;
        let len = v["byteLength"].as_u64().ok_or("a view with no length")? as usize;
        self.bin.get(off..off.saturating_add(len)).ok_or_else(|| "cut short".into())
    }

    /// An accessor's numbers, and how many go together.
    fn floats(&self, i: &Value) -> Result<(Vec<f32>, usize), String> {
        let a = &self.doc["accessors"][i.as_u64().ok_or("no accessor")? as usize];
        let n = match a["type"].as_str() { Some("SCALAR") => 1, Some("VEC2") => 2, Some("VEC3") => 3, Some("VEC4") => 4, Some("MAT4") => 16, _ => return Err("an accessor of a kind not read".into()) };
        let count = a["count"].as_u64().unwrap_or(0) as usize;
        if count > 50_000_000 / n {
            return Err("too many numbers".into());
        }
        let norm = a["normalized"] == true;
        let get = |bytes: &[u8], kind: u64, off: usize, stride: usize, count: usize, n: usize| -> Result<Vec<f32>, String> {
            let width = match kind { 5120 | 5121 => 1, 5122 | 5123 => 2, 5125 | 5126 => 4, k => return Err(format!("numbers of kind {k}")) };
            let stride = if stride == 0 { n * width } else { stride };
            let mut out = Vec::with_capacity(count * n);
            for e in 0..count {
                for k in 0..n {
                    let at = off + e * stride + k * width;
                    let b = bytes.get(at..at + width).ok_or("cut short")?;
                    out.push(match kind {
                        5120 => { let x = b[0] as i8 as f32; if norm { (x / 127.).max(-1.) } else { x } }
                        5121 => b[0] as f32 / if norm { 255. } else { 1. },
                        5122 => { let x = i16::from_le_bytes([b[0], b[1]]) as f32; if norm { (x / 32767.).max(-1.) } else { x } }
                        5123 => u16::from_le_bytes([b[0], b[1]]) as f32 / if norm { 65535. } else { 1. },
                        5125 => u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as f32,
                        _ => f32::from_le_bytes([b[0], b[1], b[2], b[3]]),
                    });
                }
            }
            Ok(out)
        };
        let kind = a["componentType"].as_u64().unwrap_or(0);
        let mut out = match a["bufferView"].as_u64() {
            Some(v) => get(self.view(v as usize)?, kind, a["byteOffset"].as_u64().unwrap_or(0) as usize, self.doc["bufferViews"][v as usize]["byteStride"].as_u64().unwrap_or(0) as usize, count, n)?,
            None => vec![0.; count * n],
        };
        if let Some(s) = a.get("sparse") {
            let c = s["count"].as_u64().unwrap_or(0) as usize;
            let part = |p: &Value, kind: u64, n: usize| get(self.view(p["bufferView"].as_u64().ok_or("sparse")? as usize)?, kind, p["byteOffset"].as_u64().unwrap_or(0) as usize, 0, c, n);
            let at = part(&s["indices"], s["indices"]["componentType"].as_u64().unwrap_or(0), 1)?;
            let values = part(&s["values"], kind, n)?;
            for (i, v) in at.iter().zip(values.chunks(n)) {
                out.get_mut(*i as usize * n..(*i as usize + 1) * n).ok_or("sparse out of range")?.copy_from_slice(v);
            }
        }
        Ok((out, n))
    }

    /// Whole numbers past 2^24 do not fit an f32: indices are read on their own.
    fn indices(&self, i: &Value) -> Result<Vec<u32>, String> {
        let a = &self.doc["accessors"][i.as_u64().ok_or("no accessor")? as usize];
        if a["componentType"].as_u64() != Some(5125) {
            return Ok(self.floats(i)?.0.into_iter().map(|x| x as u32).collect());
        }
        let v = a["bufferView"].as_u64().ok_or("indices with no numbers")? as usize;
        let off = a["byteOffset"].as_u64().unwrap_or(0) as usize;
        let count = a["count"].as_u64().unwrap_or(0) as usize;
        let b = self.view(v)?.get(off..off.saturating_add(count.saturating_mul(4))).ok_or("cut short")?;
        Ok(b.chunks(4).map(|b| u32::from_le_bytes([b[0], b[1], b[2], b[3]])).collect())
    }
}

fn numbers<const N: usize>(v: &Value, or: [f32; N]) -> [f32; N] {
    v.as_array().filter(|a| a.len() == N).map_or(or, |a| std::array::from_fn(|k| a[k].as_f64().unwrap_or(0.) as f32))
}

fn matrix(m: &[f32]) -> Xf {
    Xf(std::array::from_fn(|r| std::array::from_fn(|c| m[c * 4 + r] as f64)))
}

struct Track {
    node: usize,
    /// 0 move, 1 turn, 2 size, 3 morphs.
    what: u8,
    /// Steps, a line, a curve.
    how: u8,
    times: Vec<f32>,
    values: Vec<f32>,
    /// Numbers a key.
    n: usize,
}

impl Track {
    fn at(&self, t: f32) -> Vec<f32> {
        let n = self.n;
        let value = |k: usize, part: usize| -> &[f32] {
            let i = if self.how == 2 { (k * 3 + part) * n } else { k * n };
            &self.values[i..i + n]
        };
        let last = self.times.len() - 1;
        let j = self.times.partition_point(|x| *x <= t);
        if j == 0 || j > last {
            return value(if j == 0 { 0 } else { last }, 1).to_vec();
        }
        let (i, long) = (j - 1, self.times[j] - self.times[j - 1]);
        let s = if long > 0. { (t - self.times[i]) / long } else { 0. };
        let (a, b) = (value(i, 1), value(j, 1));
        match self.how {
            0 => a.to_vec(),
            2 => {
                let (out, into) = (value(i, 2), value(j, 0));
                let (s2, s3) = (s * s, s * s * s);
                (0..n).map(|k| (2. * s3 - 3. * s2 + 1.) * a[k] + (s3 - 2. * s2 + s) * long * out[k] + (3. * s2 - 2. * s3) * b[k] + (s3 - s2) * long * into[k]).collect()
            }
            _ if self.what == 1 => super::math::slerp([a[0], a[1], a[2], a[3]], [b[0], b[1], b[2], b[3]], s).to_vec(),
            _ => (0..n).map(|k| a[k] + (b[k] - a[k]) * s).collect(),
        }
    }
}

const MOST_FRAMES: usize = 18_000;

pub fn read(bytes: &[u8], name: &str) -> Result<Figure, String> {
    if bytes.len() < 20 || &bytes[..4] != b"glTF" {
        return Err("not a .glb".into());
    }
    let long = u32::from_le_bytes([bytes[12], bytes[13], bytes[14], bytes[15]]) as usize;
    let doc: Value = serde_json::from_slice(bytes.get(20..20usize.saturating_add(long)).ok_or("cut short")?).map_err(|e| e.to_string())?;
    if let Some(x) = doc["extensionsRequired"].as_array().and_then(|a| a.iter().filter_map(Value::as_str).find(|x| x.contains("draco") || x.contains("meshopt"))) {
        return Err(format!("it is packed with {x}: export it without mesh compression"));
    }
    let f = File { bin: bytes.get(28 + long..).unwrap_or(&[]), doc };
    let doc = &f.doc;
    let list = |k: &str| doc[k].as_array().map(Vec::as_slice).unwrap_or(&[]);
    let mut raw = Raw::default();
    // The file lists nodes in any order; here each comes after what it hangs on.
    let nodes = list("nodes");
    let mut up = vec![None; nodes.len()];
    for (i, n) in nodes.iter().enumerate() {
        for c in n["children"].as_array().into_iter().flatten().filter_map(Value::as_u64) {
            *up.get_mut(c as usize).ok_or("a node hangs a node it has not")? = Some(i);
        }
    }
    let mut order: Vec<usize> = (0..nodes.len()).filter(|&i| up[i].is_none()).collect();
    let mut k = 0;
    while k < order.len() {
        order.extend(nodes[order[k]]["children"].as_array().into_iter().flatten().filter_map(Value::as_u64).map(|c| c as usize));
        k += 1;
        if order.len() > nodes.len() {
            return Err("its nodes hang in a ring".into());
        }
    }
    let mut place = vec![0usize; nodes.len()];
    order.iter().enumerate().for_each(|(k, &i)| place[i] = k);
    let local: Vec<Trs> = order.iter().map(|&i| {
        let n = &nodes[i];
        match n["matrix"].as_array() {
            Some(_) => Trs::of(&matrix(&numbers::<16>(&n["matrix"], [0.; 16]))),
            None => Trs { t: numbers(&n["translation"], [0.; 3]), r: numbers(&n["rotation"], [0., 0., 0., 1.]), s: numbers(&n["scale"], [1.; 3]) },
        }
    }).collect();
    let worlds = |local: &[Trs]| -> Vec<Xf> {
        let mut w: Vec<Xf> = Vec::with_capacity(local.len());
        for (k, l) in local.iter().enumerate() {
            w.push(up[order[k]].map_or(l.xf(), |p| w[place[p]].then_after(&l.xf())));
        }
        w
    };
    let stand = worlds(&local);
    for (k, &i) in order.iter().enumerate() {
        let name = nodes[i]["name"].as_str().map_or_else(|| format!("node_{i}"), str::to_string);
        raw.nodes.push(RawNode { name, parent: up[i].map(|p| place[p]), world: turned(&stand[k]), bind: None, joint: false });
    }
    for m in list("materials") {
        raw.mats.push(m["name"].as_str().unwrap_or("Material").to_string());
    }
    raw.look = Look { materials: list("materials").to_vec(), textures: list("textures").to_vec(), samplers: list("samplers").to_vec(), images: Vec::new() };
    let mut away = false;
    for im in list("images") {
        match im["bufferView"].as_u64() {
            Some(v) => raw.look.images.push((im["mimeType"].as_str().unwrap_or("image/png").into(), im["name"].as_str().unwrap_or("").into(), f.view(v as usize)?.to_vec())),
            // Ours for Godot, whose pictures lie beside it.
            None if doc["asset"]["generator"] == "relay-art" => away = true,
            None => return Err("its pictures are in other files: export it as one .glb".into()),
        }
    }
    if away {
        raw.notes.push("its pictures lie beside it and are not read: art_export for Unreal writes them into the .glb".into());
        (raw.look.textures, raw.look.images) = (Vec::new(), Vec::new());
        for m in &mut raw.look.materials {
            let Some(m) = m.as_object_mut() else { continue };
            m.retain(|k, _| !k.ends_with("Texture"));
            if let Some(p) = m.get_mut("pbrMetallicRoughness").and_then(Value::as_object_mut) { p.retain(|k, _| !k.ends_with("Texture")) }
        }
    }
    // The skins: where each bone was, and where that puts the mesh.
    let mut skins: Vec<(Vec<usize>, Xf)> = Vec::new();
    for s in list("skins") {
        let joints: Vec<usize> = s["joints"].as_array().into_iter().flatten().filter_map(Value::as_u64).map(|j| place.get(j as usize).copied().ok_or("a skin of a bone it has not")).collect::<Result<_, _>>()?;
        let back: Vec<Xf> = if s["inverseBindMatrices"].is_null() { vec![Xf::IDENTITY; joints.len()] } else { f.floats(&s["inverseBindMatrices"])?.0.chunks(16).map(matrix).collect() };
        if back.len() < joints.len() || joints.is_empty() {
            return Err("a skin without its bones' places".into());
        }
        // From the bone nearest the root: the one least likely to have been posed.
        let first = (0..joints.len()).min_by_key(|&j| joints[j]).unwrap_or(0);
        let known = joints.iter().zip(&back).find_map(|(j, b)| raw.nodes[*j].bind.map(|w| w.then_after(&turned(b))));
        let put = known.unwrap_or_else(|| turned(&stand[joints[first]].then_after(&back[first])));
        for (j, b) in joints.iter().zip(&back) {
            raw.nodes[*j].joint = true;
            raw.nodes[*j].bind.get_or_insert(put.then_after(&super::math::invert(&turned(b))));
        }
        skins.push((joints, put));
    }
    let mut morph_names: HashMap<usize, Vec<String>> = HashMap::new();
    for (k, &i) in order.iter().enumerate() {
        let Some(mi) = nodes[i]["mesh"].as_u64() else { continue };
        let mesh = &doc["meshes"][mi as usize];
        if mesh["name"].as_str().or(nodes[i]["name"].as_str()).is_some_and(|n| n.starts_with("UCX_")) {
            continue;
        }
        let skin = nodes[i]["skin"].as_u64().and_then(|s| skins.get(s as usize));
        let put = skin.map_or_else(|| turned(&stand[k]), |s| s.1);
        let turn = put.normal_matrix();
        let mirrored = put.determinant() < 0.;
        for prim in mesh["primitives"].as_array().into_iter().flatten() {
            if !matches!(prim["mode"].as_u64(), None | Some(4)) {
                raw.notes.push("lines or strips in the file were left out".into());
                continue;
            }
            let at = &prim["attributes"];
            let pos: Vec<V3> = f.floats(&at["POSITION"])?.0.chunks(3).map(|p| put.point(z_up(p))).collect();
            let idx = if prim["indices"].is_null() { (0..pos.len() as u32).collect() } else { f.indices(&prim["indices"])? };
            if idx.iter().any(|i| *i as usize >= pos.len()) {
                return Err("a face of a point it has not".into());
            }
            let opt = |k: &str| -> Result<Option<(Vec<f32>, usize)>, String> { if at[k].is_null() { Ok(None) } else { f.floats(&at[k]).map(Some) } };
            let marks = || -> Result<Option<(Vec<f32>, usize)>, String> {
                let own = prim["material"].as_u64().is_some_and(|m| f.doc["materials"][m as usize]["extras"]["relay"]["marks"] == true);
                let [Some((a, 2)), Some((b, 2))] = [opt(crate::tex::stuff::MARKS[0])?, opt(crate::tex::stuff::MARKS[1])?] else { return Ok(None) };
                Ok(own.then(|| (a.chunks(2).zip(b.chunks(2)).flat_map(|(a, b)| [a[0], a[1], b[0], b[1]]).collect(), 4)))
            };
            let (nrm, tex, col) = (opt("NORMAL")?, opt("TEXCOORD_0")?, match opt("COLOR_0")? { None => marks()?, c => c });
            let mut out = RawMesh { node: k, ..Default::default() };
            if let Some((joints, _)) = skin {
                let mut of = vec![Vec::new(); pos.len()];
                for set in 0..4 {
                    let (Some((j, _)), Some((w, _))) = (opt(&format!("JOINTS_{set}"))?, opt(&format!("WEIGHTS_{set}"))?) else { break };
                    for (v, (j, w)) in j.chunks(4).zip(w.chunks(4)).enumerate().take(pos.len()) {
                        for (j, w) in j.iter().zip(w) {
                            if *w > 0. {
                                of[v].push((*joints.get(*j as usize).ok_or("a point on a bone its skin has not")?, *w));
                            }
                        }
                    }
                }
                out.skin = Some(of);
            }
            for t in idx.as_chunks::<3>().0 {
                let t = if mirrored { [t[0], t[2], t[1]] } else { [t[0], t[1], t[2]] };
                out.tris.push(t);
                out.mat.push(prim["material"].as_u64().unwrap_or(0) as u32);
                for i in t.map(|i| i as usize) {
                    if let Some((n, _)) = &nrm {
                        let n = z_up(&n[i * 3..i * 3 + 3]);
                        out.normal.push(relay_mesh::math::unit(std::array::from_fn(|r| (0..3).map(|c| turn[r][c] * n[c] as f64).sum::<f64>() as f32)));
                    }
                    if let Some((t, _)) = &tex {
                        out.uv.push([t[i * 2], 1. - t[i * 2 + 1]]);
                    }
                    if let Some((c, n)) = &col {
                        out.color.push(std::array::from_fn(|k| if k < *n { (c[i * n + k].clamp(0., 1.) * 255. + 0.5) as u8 } else { 255 }));
                    }
                }
            }
            let linear = Xf(std::array::from_fn(|r| [put.0[r][0], put.0[r][1], put.0[r][2], 0.]));
            let names = morph_names.entry(k).or_default();
            for (m, target) in prim["targets"].as_array().into_iter().flatten().enumerate() {
                let name = mesh["extras"]["targetNames"][m].as_str().map_or_else(|| format!("morph_{m}"), str::to_string);
                if names.len() <= m {
                    names.push(name.clone());
                }
                let moves = if target["POSITION"].is_null() { Vec::new() } else {
                    f.floats(&target["POSITION"])?.0.chunks(3).enumerate().map(|(v, d)| (v as u32, linear.point(z_up(d)))).filter(|(_, d)| relay_mesh::math::len(*d) > 1e-7).collect()
                };
                out.morphs.push(Morph { name, moves });
            }
            out.at = pos;
            raw.meshes.push(out);
        }
    }
    let mut moved = false;
    for (a, anim) in list("animations").iter().enumerate() {
        let mut tracks = Vec::new();
        for ch in anim["channels"].as_array().into_iter().flatten() {
            let Some(node) = ch["target"]["node"].as_u64().and_then(|n| place.get(n as usize).copied()) else { continue };
            let what = match ch["target"]["path"].as_str() { Some("translation") => 0, Some("rotation") => 1, Some("scale") => 2, Some("weights") => 3, _ => continue };
            let s = &anim["samplers"][ch["sampler"].as_u64().unwrap_or(0) as usize];
            let how = match s["interpolation"].as_str() { Some("STEP") => 0, Some("CUBICSPLINE") => 2, _ => 1 };
            let (times, values) = (f.floats(&s["input"])?.0, f.floats(&s["output"])?.0);
            if times.is_empty() {
                continue;
            }
            let n = values.len() / times.len() / if how == 2 { 3 } else { 1 };
            if n == 0 || (what < 3 && n != [3, 4, 3][what as usize]) {
                return Err("a clip with fewer numbers than keys".into());
            }
            tracks.push(Track { node, what, how, times, values, n });
        }
        let end = tracks.iter().filter_map(|t| t.times.last()).fold(0f32, |a, b| a.max(*b));
        let begin = tracks.iter().filter_map(|t| t.times.first()).fold(f32::MAX, |a, b| a.min(*b)).min(end);
        if tracks.is_empty() {
            continue;
        }
        // Its own rate, where its keys are evenly set.
        let step = tracks.iter().filter(|t| t.times.len() > 2).map(|t| (t.times[t.times.len() - 1] - t.times[0]) / (t.times.len() - 1) as f32).fold(f32::MAX, f32::min);
        let fps = [24f32, 25., 30., 48., 50., 60.].into_iter().find(|r| (step * r - 1.).abs() < 0.02).unwrap_or(30.);
        let fps = anim["extras"]["fps"].as_f64().map(|r| r as f32).filter(|r| (1. ..=240.).contains(r)).unwrap_or(fps);
        let count = (((end - begin) * fps).round() as usize + 1).min(MOST_FRAMES);
        for t in tracks.iter().filter(|t| t.what < 3) {
            // With no skin, what a clip moves is a bone.
            if skins.is_empty() {
                raw.nodes[t.node].joint = true;
                moved = true;
            }
        }
        let mut frames = Vec::with_capacity(count);
        let mut morphs: Vec<(String, Vec<f32>)> = Vec::new();
        for i in 0..count {
            let time = begin + i as f32 / fps;
            let mut l = local.clone();
            for t in &tracks {
                let v = t.at(time);
                match t.what {
                    0 => l[t.node].t = [v[0], v[1], v[2]],
                    1 => l[t.node].r = super::math::norm([v[0], v[1], v[2], v[3]]),
                    2 => l[t.node].s = [v[0], v[1], v[2]],
                    _ => for (name, x) in morph_names.get(&t.node).into_iter().flatten().zip(v) {
                        match morphs.iter_mut().find(|(n, _)| n == name) {
                            Some((_, w)) => w.resize(i + 1, x),
                            None => morphs.push((name.clone(), vec![x; i + 1])),
                        }
                    },
                }
            }
            frames.push(worlds(&l).iter().map(turned).collect());
        }
        raw.clips.push(RawClip { name: anim["name"].as_str().map_or_else(|| format!("Clip_{a}"), str::to_string), fps, worlds: frames, morphs });
    }
    if moved {
        for k in raw.meshes.iter().map(|m| m.node).collect::<Vec<_>>() {
            raw.nodes[k].joint = true;
        }
    }
    let told: Vec<(&str, Vec<super::acting::Event>)> = list("animations").iter().filter_map(|a| Some((a["name"].as_str()?, serde_json::from_value(a["extras"]["events"].clone()).ok()?))).collect();
    let heels = &doc["asset"]["extras"]["heels"];
    let mut f = raw.figure(name)?;
    if let (Some(d), Some(h)) = (heels["degrees"].as_f64(), heels["lift"].as_f64()) { (f.pitch, f.high) = ((d as f32).clamp(0., 90.), h as f32) }
    // Which of its materials are strips of hair, said where they were made.
    f.hairy = f.mats.iter().filter(|n| f.look.materials.iter().any(|m| m["name"].as_str() == Some(n.as_str()) && (m["extras"]["relay"]["hair"].is_object() || crate::groom::pelt::is_pelt(m)))).cloned().collect();
    for (clip, told) in told { if let Some(c) = f.clips.iter_mut().find(|c| c.name == clip) { c.events = told } }
    Ok(f)
}

/// The figure as a `.glb`: one skinned mesh, its bones, every clip. The same figure gives the
/// same bytes.
pub fn write(f: &Figure) -> Vec<u8> {
    write_with(f, true)
}

/// With `skinned` off, only what a clip needs: the bones and their movement.
pub fn write_with(f: &Figure, skinned: bool) -> Vec<u8> {
    let mut buf = Buf { bin: Vec::new(), views: Vec::new(), accessors: Vec::new() };
    let m = &f.mesh;
    let has_mesh = skinned && m.faces() > 0;
    let mut nodes = Vec::new();
    let mut meshes = Vec::new();
    let first = usize::from(has_mesh);
    if has_mesh {
        let (normals, uvs, colors, mats) = (m.v3s("normal"), m.v2s("uv"), m.rgba8s("color"), m.u32s("mat"));
        let mut key_of = HashMap::with_capacity(m.corners());
        // Tangents and a second UV of one that is painted.
        let (tangents, second) = (m.v3s("tangent").zip(m.f32s("tangent_w")), m.v2s("uv2"));
        let more = |c: usize| -> [f32; 6] {
            let n = normals.map_or([0., 0., 1.], |n| n[c]);
            let (t, u) = (tangents.map_or([0.; 4], |(t, w)| { let t = y_up(crate::gltf::tangent(t[c], n)); [t[0], t[1], t[2], if w[c] < 0. { -1. } else { 1. }] }), second.map_or([0.; 2], |u| u[c]));
            [t[0], t[1], t[2], t[3], u[0], u[1]]
        };
        type Vert = (u32, V3, [f32; 2], [u8; 4], [f32; 6]);
        let mut verts: Vec<Vert> = Vec::new();
        let corner: Vec<u32> = (0..m.corners()).map(|c| {
            let v = (m.corner_verts[c], normals.map_or([0., 0., 1.], |n| n[c]), uvs.map_or([0.; 2], |u| u[c]), colors.map_or([255; 4], |k| k[c]), more(c));
            *key_of.entry((v.0, v.1.map(f32::to_bits), v.2.map(f32::to_bits), v.3, v.4.map(f32::to_bits))).or_insert_with(|| {
                verts.push(v);
                verts.len() as u32 - 1
            })
        }).collect();
        let pos: Vec<f32> = verts.iter().flat_map(|v| y_up(m.positions[v.0 as usize])).collect();
        let nrm: Vec<f32> = verts.iter().flat_map(|v| y_up(v.1)).collect();
        let tex: Vec<f32> = verts.iter().flat_map(|v| [v.2[0], 1. - v.2[1]]).collect();
        let mut attrs = json!({"POSITION": buf.floats(&pos, "VEC3", true), "NORMAL": buf.floats(&nrm, "VEC3", false), "TEXCOORD_0": buf.floats(&tex, "VEC2", false)});
        if colors.is_some() {
            attrs["COLOR_0"] = json!(buf.colors(&verts.iter().map(|v| v.3).collect::<Vec<_>>()));
        }
        if tangents.is_some() {
            attrs["TANGENT"] = json!(buf.floats(&verts.iter().flat_map(|v| v.4[..4].to_vec()).collect::<Vec<_>>(), "VEC4", false));
        }
        if second.is_some() {
            attrs["TEXCOORD_1"] = json!(buf.floats(&verts.iter().flat_map(|v| [v.4[4], 1. - v.4[5]]).collect::<Vec<_>>(), "VEC2", false));
        }
        // Of hair how deep it lies in the rest goes along as one more pair of UVs, as what else a point says does.
        let open = colors.filter(|_| f.look.materials.iter().any(|m| m["extras"]["relay"]["hair"]["open"] == true)).map(|_| buf.floats(&verts.iter().flat_map(|v| [v.3[0] as f32 / 255., 0.]).collect::<Vec<_>>(), "VEC2", false));
        let most = f.skin.iter().map(|h| h.iter().filter(|(_, w)| *w > 0.).count()).max().unwrap_or(1);
        for set in 0..most.div_ceil(4) {
            let joints: Vec<u8> = verts.iter().flat_map(|v| (0..4).flat_map(move |k| f.skin[v.0 as usize][set * 4 + k].0.to_le_bytes())).collect();
            let weights: Vec<f32> = verts.iter().flat_map(|v| (0..4).map(move |k| f.skin[v.0 as usize][set * 4 + k].1)).collect();
            let view = buf.push(&joints, Some(34962));
            buf.accessors.push(json!({"bufferView": view, "componentType": 5123, "count": verts.len(), "type": "VEC4"}));
            attrs[format!("JOINTS_{set}")] = json!(buf.accessors.len() - 1);
            attrs[format!("WEIGHTS_{set}")] = json!(buf.floats(&weights, "VEC4", false));
        }
        let targets: Vec<Value> = f.morphs.iter().map(|morph| {
            let by: HashMap<u32, V3> = morph.moves.iter().copied().collect();
            let d: Vec<f32> = verts.iter().flat_map(|v| y_up(by.get(&v.0).copied().unwrap_or([0.; 3]))).collect();
            json!({"POSITION": buf.floats(&d, "VEC3", true)})
        }).collect();
        let mut primitives = Vec::new();
        for s in 0..f.mats.len().max(1) as u32 {
            let idx: Vec<u32> = (0..m.faces()).filter(|&t| mats.map_or(0, |x| x[t]) == s).flat_map(|t| corner[t * 3..t * 3 + 3].iter().copied()).collect();
            if idx.is_empty() {
                continue;
            }
            let mut attrs = attrs.clone();
            // As in an asset: the vertex colour would be multiplied into the picture.
            if f.maps.as_ref().zip(f.mats.get(s as usize)).and_then(|(x, m)| x.of(m)).is_some_and(|x| x.out.within()) && !f.look.materials.get(s as usize).is_some_and(crate::groom::pelt::is_pelt) {
                attrs.as_object_mut().map(|a| a.remove("COLOR_0"));
            }
            if let Some(o) = open.filter(|_| f.look.materials.get(s as usize).is_some_and(|m| m["extras"]["relay"]["hair"]["open"] == true)) { attrs["TEXCOORD_1"] = json!(o) }
            let mut p = json!({"attributes": attrs, "indices": buf.indices(&idx, verts.len()), "material": s});
            if !targets.is_empty() {
                p["targets"] = json!(targets);
            }
            primitives.push(p);
        }
        let mut mesh = json!({"name": f.name, "primitives": primitives});
        if !targets.is_empty() {
            mesh["weights"] = json!(vec![0; targets.len()]);
            mesh["extras"] = json!({"targetNames": f.morphs.iter().map(|m| &m.name).collect::<Vec<_>>()});
        }
        meshes.push(mesh);
        nodes.push(json!({"name": f.name, "mesh": 0, "skin": 0}));
    }
    for (i, j) in f.joints.iter().enumerate() {
        let kids: Vec<usize> = (0..f.joints.len()).filter(|&k| f.joints[k].parent == Some(i)).map(|k| k + first).collect();
        let mut n = json!({"name": j.name, "translation": y_up(j.rest.t), "rotation": quat_up(j.rest.r)});
        if j.rest.s != [1.; 3] {
            n["scale"] = json!(size_up(j.rest.s));
        }
        if !kids.is_empty() {
            n["children"] = json!(kids);
        }
        nodes.push(n);
    }
    let rest = super::globals(&f.joints, &f.rest());
    let back: Vec<f32> = rest.iter().flat_map(|g| {
        let m = DOWN.then_after(&super::math::invert(&g.xf())).then_after(&UP);
        (0..16).map(move |k| { let (c, r) = (k / 4, k % 4); if r == 3 { if c == 3 { 1. } else { 0. } } else { m.0[r][c] as f32 } })
    }).collect();
    let mut doc = json!({"asset": {"version": "2.0", "generator": "relay-art"}, "scene": 0});
    let owed = super::taken::owed(f);
    if !owed.is_empty() { doc["asset"]["copyright"] = json!(format!("Movement made from recordings: {}", owed.join("; "))) }
    // For whoever takes its clips: the feet are turned down and the body is up by its heels.
    if f.pitch != 0. { doc["asset"]["extras"] = json!({"heels": {"degrees": f.pitch, "lift": f.high}}) }
    if has_mesh {
        let view = buf.push(&back.iter().flat_map(|x| x.to_le_bytes()).collect::<Vec<_>>(), None);
        buf.accessors.push(json!({"bufferView": view, "componentType": 5126, "count": f.joints.len(), "type": "MAT4"}));
        let root = f.joints.iter().position(|j| j.parent.is_none()).unwrap_or(0) + first;
        doc["skins"] = json!([{"joints": (first..first + f.joints.len()).collect::<Vec<_>>(), "inverseBindMatrices": buf.accessors.len() - 1, "skeleton": root}]);
        doc["materials"] = json!(if f.look.materials.len() == f.mats.len() { f.look.materials.clone() } else { f.mats.iter().map(|m| json!({"name": m})).collect() });
        let mut images: Vec<Value> = f.look.images.iter().map(|(kind, name, bytes)| json!({"mimeType": kind, "name": name, "bufferView": buf.push(bytes, None)})).collect();
        let mut textures = f.look.textures.clone();
        for (x, s) in f.maps.iter().flat_map(|x| x.all()).filter_map(|x| Some((x, f.mats.iter().position(|m| *m == x.material)?))) {
            let (mat, own) = x.put(&mut buf, textures.len());
            doc["materials"][s] = crate::tex::stuff::over(&doc["materials"][s], mat);
            textures.extend((0..own.len()).map(|i| json!({"source": images.len() + i})));
            images.extend(own);
        }
        if !images.is_empty() {
            doc["images"] = json!(images);
            doc["textures"] = json!(textures);
            if !f.look.samplers.is_empty() {
                doc["samplers"] = json!(f.look.samplers);
            }
        }
    }
    let clips: Vec<Value> = f.clips.iter().filter(|c| !c.frames.is_empty()).map(|c| clip(f, c, first, has_mesh, &mut buf)).collect();
    if !clips.is_empty() {
        doc["animations"] = json!(clips);
    }
    let mut roots: Vec<usize> = (0..first).collect();
    roots.extend(f.joints.iter().enumerate().filter(|(_, j)| j.parent.is_none()).map(|(i, _)| i + first));
    doc["scenes"] = json!([{"nodes": roots}]);
    doc["nodes"] = json!(nodes);
    if !meshes.is_empty() {
        doc["meshes"] = json!(meshes);
        crate::tex::stuff::uncoloured(&mut doc, &mut buf.accessors, &mut buf.views);
        crate::tex::stuff::listed(&mut doc);
    }
    pack(doc, buf)
}

fn quat_up(q: [f32; 4]) -> [f32; 4] {
    [q[0], q[2], -q[1], q[3]]
}

fn size_up(s: V3) -> V3 {
    [s[0], s[2], s[1]]
}

/// A clip's channels: only what leaves its rest, and one that never changes in two keys.
fn clip(f: &Figure, c: &Clip, first: usize, has_mesh: bool, buf: &mut Buf) -> Value {
    let scalar = |buf: &mut Buf, d: &[f32]| {
        let view = buf.push(&d.iter().flat_map(|x| x.to_le_bytes()).collect::<Vec<_>>(), None);
        let (lo, hi) = d.iter().fold((f32::MAX, f32::MIN), |(a, b), x| (a.min(*x), b.max(*x)));
        buf.accessors.push(json!({"bufferView": view, "componentType": 5126, "count": d.len(), "type": "SCALAR", "min": [lo], "max": [hi]}));
        buf.accessors.len() - 1
    };
    let keys = |buf: &mut Buf, d: &[f32], kind: &str| {
        let i = buf.floats(d, kind, false);
        // Numbers of a clip are not of a vertex.
        let v = buf.accessors[i]["bufferView"].as_u64().unwrap_or(0) as usize;
        if let Some(o) = buf.views[v].as_object_mut() {
            o.remove("target");
        }
        i
    };
    let times: Vec<f32> = (0..c.frames.len()).map(|i| i as f32 / c.fps).collect();
    let all = scalar(buf, &times);
    // Of thinned channels, only the frames that say something; those that share them share their times.
    let mut fewer: Vec<(Vec<usize>, usize)> = Vec::new();
    let mut few = |buf: &mut Buf, d: Vec<f32>, wide: usize| -> (Vec<f32>, usize) {
        if !c.thin {
            return (d, all);
        }
        let keep = told(&d, wide);
        let at = fewer.iter().find(|(k, _)| *k == keep).map(|k| k.1).unwrap_or_else(|| {
            let i = scalar(buf, &keep.iter().map(|k| times[*k]).collect::<Vec<_>>());
            fewer.push((keep.clone(), i));
            i
        });
        (keep.iter().flat_map(|k| d[k * wide..(k + 1) * wide].to_vec()).collect(), at)
    };
    let ends = scalar(buf, &[0., c.length()]);
    let (mut samplers, mut channels) = (Vec::new(), Vec::new());
    let mut put = |node: usize, path: &str, input: usize, output: usize| {
        channels.push(json!({"sampler": samplers.len(), "target": {"node": node, "path": path}}));
        samplers.push(json!({"input": input, "output": output, "interpolation": "LINEAR"}));
    };
    for (j, joint) in f.joints.iter().enumerate() {
        let track = |get: &dyn Fn(&Trs) -> Vec<f32>| -> Option<(Vec<f32>, bool)> {
            let rows: Vec<Vec<f32>> = c.frames.iter().map(|p| get(&p[j])).collect();
            let same = |a: &[f32], b: &[f32]| a.iter().zip(b).all(|(x, y)| (x - y).abs() < 1e-6);
            let still = rows.iter().all(|r| same(r, &rows[0]));
            // The first bone always has its keys, so a clip keeps its length and is never empty.
            if still && same(&rows[0], &get(&joint.rest)) && j > 0 {
                return None;
            }
            Some(if still { ([rows[0].clone(), rows[0].clone()].concat(), true) } else { (rows.concat(), false) })
        };
        if let Some((d, still)) = track(&|t| y_up(t.t).to_vec()) {
            let (d, at) = if still { (d, ends) } else { few(buf, d, 3) };
            let o = keys(buf, &d, "VEC3");
            put(j + first, "translation", at, o);
        }
        let mut last = [0f32; 4];
        let rows: Vec<[f32; 4]> = c.frames.iter().map(|p| {
            let q = quat_up(p[j].r);
            let q = if q.iter().zip(last).map(|(a, b)| a * b).sum::<f32>() < 0. { q.map(|x| -x) } else { q };
            last = q;
            q
        }).collect();
        let still = rows.iter().all(|r| r.iter().zip(rows[0]).all(|(a, b)| (a - b).abs() < 1e-6));
        let r0 = quat_up(joint.rest.r);
        if !(still && r0.iter().zip(rows[0]).map(|(a, b)| a * b).sum::<f32>().abs() > 1. - 1e-7) {
            let (d, at) = if still { ([rows[0], rows[0]].concat(), ends) } else { few(buf, rows.concat(), 4) };
            let o = keys(buf, &d, "VEC4");
            put(j + first, "rotation", at, o);
        }
        if c.frames.iter().any(|p| p[j].s.iter().zip(joint.rest.s).any(|(a, b)| (a - b).abs() > 1e-4)) {
            let o = keys(buf, &c.frames.iter().flat_map(|p| size_up(p[j].s)).collect::<Vec<_>>(), "VEC3");
            put(j + first, "scale", all, o);
        }
    }
    if has_mesh && !f.morphs.is_empty() && c.morphs.len() == c.frames.len() {
        let o = scalar(buf, &c.morphs.concat());
        put(0, "weights", all, o);
    }
    let mut v = json!({"name": c.name, "samplers": samplers, "channels": channels});
    if c.thin {
        // Not to be told from its keys any more.
        v["extras"] = json!({"fps": c.fps});
    }
    // Feet that land, blows that hit, cues: with the clip itself, for whoever brings it into a game.
    let told = super::watch::events(f, c);
    if !told.is_empty() { v["extras"]["events"] = json!(told); }
    v
}

/// The rows of a channel that must be said: the rest lie on the way from one said to the next.
fn told(d: &[f32], wide: usize) -> Vec<usize> {
    let n = d.len() / wide;
    let row = |i: usize| &d[i * wide..(i + 1) * wide];
    let on = |a: usize, b: usize, k: usize| {
        let x = (k - a) as f32 / (b - a) as f32;
        if wide == 4 {
            let q = |i: usize| -> [f32; 4] { std::array::from_fn(|k| row(i)[k]) };
            super::math::slerp(q(a), q(b), x).iter().zip(row(k)).all(|(p, q)| (p - q).abs() < 4e-6)
        } else {
            row(a).iter().zip(row(b)).zip(row(k)).all(|((p, q), r)| (p + (q - p) * x - r).abs() < 2e-6 + r.abs() * 1e-6)
        }
    };
    let mut keep = vec![0];
    for b in 2..n {
        let a = keep[keep.len() - 1];
        if !(a + 1..b).all(|k| on(a, b, k)) {
            keep.push(b - 1);
        }
    }
    if n > 1 {
        keep.push(n - 1);
    }
    keep
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::rig::math::euler;
    use crate::rig::{hang, Joint};
    use relay_mesh::Mesh;

    pub fn arm() -> Figure {
        let joint = |name: &str, parent, t| Joint { name: name.into(), parent, rest: Trs { t, r: euler([5., 20., -30.]), s: [1.; 3] } };
        let mut f = Figure { name: "SK_Arm".into(), joints: vec![joint("root", None, [0.; 3]), joint("upper", Some(0), [0., 0.1, 1.]), joint("lower", Some(1), [0.3, 0., 0.])], mats: vec!["Skin".into()], ..Default::default() };
        f.mesh = Mesh::from_triangles(vec![[0., 0., 1.], [0.5, 0., 1.], [0.5, 0.3, 1.2], [0.1, 0.2, 0.4]], &[[0, 1, 2], [0, 2, 3]]);
        f.skin = vec![hang(vec![(1, 1.)]), hang(vec![(1, 0.3), (2, 0.7)]), hang(vec![(2, 1.)]), hang((0..3).map(|j| (j, 1. + j as f32)).collect())];
        f.morphs = vec![Morph { name: "Flex".into(), moves: vec![(2, [0., 0.1, 0.05])] }];
        let mut frames = Vec::new();
        for i in 0..16 {
            let mut p = f.rest();
            p[1].r = euler([i as f64 * 6., 10., 0.]);
            p[2].t[0] += i as f32 * 0.01;
            frames.push(p);
        }
        f.clips.push(Clip { name: "Wave".into(), fps: 30., looped: false, morphs: (0..16).map(|i| vec![i as f32 / 15.]).collect(), frames, ..Clip::default() });
        f
    }

    #[test]
    fn a_figure_comes_back_as_it_was_written() {
        let f = arm();
        let bytes = write(&f);
        assert_eq!(bytes, write(&f), "the same figure, the same bytes");
        let g = read(&bytes, "SK_Arm").unwrap();
        assert_eq!(g.joints.iter().map(|j| (j.name.clone(), j.parent)).collect::<Vec<_>>(), f.joints.iter().map(|j| (j.name.clone(), j.parent)).collect::<Vec<_>>());
        assert_eq!((g.clips.len(), g.clips[0].frames.len(), g.clips[0].fps), (1, 16, 30.));
        assert!((g.clips[0].morphs[15][0] - 1.).abs() < 1e-6 && g.morphs[0].name == "Flex");
        // Every corner lands in the same place in every pose.
        for t in [0., 0.21, 0.5] {
            let (c, d) = (&f.clips[0], &g.clips[0]);
            let (a, b) = (f.posed(&c.at(t), &c.morphs[(t * 30.) as usize]), g.posed(&d.at(t), &d.morphs[(t * 30.) as usize]));
            for (x, y) in f.mesh.corner_verts.iter().zip(g.mesh.corner_verts.iter()) {
                let (p, q) = (a[*x as usize], b[*y as usize]);
                assert!((0..3).all(|k| (p[k] - q[k]).abs() < 1e-4), "{p:?} {q:?}");
            }
        }
        // A clip alone: the bones, no mesh.
        let only = read(&write_with(&f, false), "x").unwrap();
        assert_eq!((only.mesh.faces(), only.joints.len(), only.clips[0].frames.len()), (0, 3, 16));
    }

    #[test]
    fn a_broken_file_is_an_error_and_not_a_crash() {
        let whole = write(&arm());
        for cut in [0, 4, 19, 30, whole.len() / 2, whole.len() - 40] {
            assert!(Figure::read(&whole[..cut], "x").is_err(), "cut at {cut}");
        }
    }
}
