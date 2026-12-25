//! What an export for Godot has beside its models, so that nothing there is left to set by hand.
//!
//! Godot 4.7's importer reads shapes, bones, clips and plain materials of a .glb, and nothing of glass, a coat, a nap
//! or light under the skin, nor what happens in a clip, a socket, a ragdoll. Four ways to give it the rest:
//! - `_subresources` with `use_external` in the .glb.import: materials only, and by a path from the project's top,
//!   which an export does not know (the folder may be copied anywhere).
//! - An addon with a GLTFDocumentExtension: an addon is turned on by hand, in each project.
//! - A scene (.tscn) that wraps each model: the model itself, which is what one drags into a level, stays wrong.
//! - A script that runs after the import (EditorScenePostImport), named in the .glb.import: what is taken here. Godot
//!   reads a path without res:// from the model's own folder, runs the script at each import, cold or not, and turns
//!   nothing on.
//!
//! So beside `SM_Shrine.glb` lie `SM_Shrine.glb.import` (only its first lines: Godot writes the rest), its materials
//! as `.tres`, and `relay_art_import.gd`, which puts them on. The materials are files and not made by the script,
//! for a file is what one changes in Godot: a changed one is known by its hash in the manifest and left as it is,
//! here as in what `ue_model` does in Unreal. What only the script can make (sockets, a ragdoll, events) it reads
//! from the .glb's own `extras`.

use crate::physics::flesh;
use crate::render::material::{by_name, to_srgb};
use crate::rig::{globals, math, Figure};
use crate::tex::stuff::{is_said, Stuff, THROUGH};
use crate::tex::{bare, Kind, Maps, Out};
use relay_mesh::math::V3;
use serde_json::{json, Map, Value};
use std::collections::{BTreeMap, BTreeSet, HashMap};
use std::path::Path;

pub const IMPORT: &str = "relay_art_import.gd";
const EVENTS: &str = "relay_art_events.gd";
const CLOTH: &str = "relay_art_cloth.gdshader";
/// What each of them is, for every export the same.
const OURS: [(&str, &str); 3] = [(IMPORT, include_str!("godot/relay_art_import.gd")), (EVENTS, include_str!("godot/relay_art_events.gd")), (CLOTH, include_str!("godot/relay_art_cloth.gdshader"))];

fn mark(b: &[u8]) -> String {
    blake3::hash(b).to_hex()[..16].to_string()
}

fn r(x: f64) -> f64 {
    let y = (x * 1e4).round() / 1e4;
    if y == 0. { 0. } else { y }
}

// ------------------------------------------------------------------ materials

/// The pictures a material wears, by the names of their files, and how many metres one goes over.
#[derive(Debug, Clone, Default)]
pub struct Worn {
    files: Vec<(Kind, String)>,
    metres: Option<f64>,
}

impl Worn {
    pub fn of(stem: &str, m: &Maps, metres: Option<f64>) -> Worn {
        let end = if m.out == Out::Dds { "dds" } else { "png" };
        Worn { files: m.files.iter().filter_map(|(k, _)| Some((*k, format!("{stem}_{}.{end}", match k { Kind::Color => "BC", Kind::Normal => "N", Kind::Orm => "ORM", Kind::Glow => "E", _ => return None })))).collect(), metres }
    }
}

/// A resource as Godot writes one: what kind, the files it is made of, and its properties.
struct Res {
    kind: &'static str,
    files: Vec<(&'static str, String)>,
    lines: Vec<String>,
}

impl Res {
    fn set(&mut self, k: &str, v: impl std::fmt::Display) {
        self.lines.push(format!("{k} = {v}"));
    }

    fn file(&mut self, k: &str, kind: &'static str, path: &str) {
        let i = self.files.iter().position(|f| f.1 == path).unwrap_or_else(|| { self.files.push((kind, path.to_string())); self.files.len() - 1 });
        self.set(k, format!("ExtResource(\"{}\")", i + 1));
    }

    fn text(self) -> String {
        let mut t = format!("[gd_resource type=\"{}\" format=3]\n\n", self.kind);
        for (i, (kind, path)) in self.files.iter().enumerate() {
            t += &format!("[ext_resource type=\"{kind}\" path=\"{path}\" id=\"{}\"]\n", i + 1);
        }
        if !self.files.is_empty() { t.push('\n') }
        t + "[resource]\n" + &self.lines.join("\n") + "\n"
    }
}

/// Our colours are light; Godot's in a resource are as seen.
fn color(c: [f64; 3], a: f64) -> String {
    let [x, y, z] = c.map(|x| r(to_srgb(x.clamp(0., 1.) as f32) as f64));
    format!("Color({x}, {y}, {z}, {})", r(a))
}

fn three(v: &Value) -> Option<[f64; 3]> {
    let a = v.as_array()?;
    Some([a.first()?.as_f64()?, a.get(1)?.as_f64()?, a.get(2)?.as_f64()?])
}

/// What a slot of a model is, as a Godot material: `m` as the .glb has it, `worn` its pictures. None is for one Godot
/// had better read itself: it came with a file made elsewhere, and what this crate knows of it is in the .glb.
fn material(m: &Value, worn: Option<&Worn>) -> Option<String> {
    let name = m["name"].as_str()?;
    let m = &if is_said(m) || worn.is_some() {
        m.clone()
    } else if m["pbrMetallicRoughness"].is_object() || m["extensions"].is_object() {
        return None;
    } else {
        // Only a name: what this crate's own pictures show for it.
        let g = by_name(name);
        let mut m = m.clone();
        let some = |x: f32| (x > 0.).then_some(x as f64);
        Stuff { name: name.into(), color: Some(g.color.map(|x| x as f64)), rough: Some(g.rough as f64), metal: Some(g.metal as f64), glass: g.glass as f64, ior: some(g.glass).map(|_| g.ior as f64), soft: g.soft as f64, two_sided: m["doubleSided"].as_bool(), ..Default::default() }.onto(&mut m);
        m
    };
    let ext = |k: &str| &m["extensions"][format!("KHR_materials_{k}")];
    let num = |v: &Value, or: f64| v.as_f64().unwrap_or(or);
    let own = &m["extras"]["relay"];
    let picture = |k: Kind| worn.and_then(|w| w.files.iter().find(|f| f.0 == k)).map(|f| f.1.as_str());
    let pbr = &m["pbrMetallicRoughness"];
    let base = three(&pbr["baseColorFactor"]).filter(|_| picture(Kind::Color).is_none()).unwrap_or([1.; 3]);
    let there = if m["alphaMode"] == "BLEND" { num(&pbr["baseColorFactor"][3], 1.) } else { 1. };
    let (glass, soft, sheen) = (num(&ext("transmission")["transmissionFactor"], 0.), if own["soft_on"].is_null() { num(&own["soft"], 0.) } else { 0. }, three(&ext("sheen")["sheenColorFactor"]));
    let coat = num(&ext("clearcoat")["clearcoatFactor"], 0.);
    let cut = (m["alphaMode"] == "MASK").then(|| num(&m["alphaCutoff"], 0.5));
    let glow = three(&m["emissiveFactor"]).filter(|c| c.iter().any(|x| *x > 0.)).or(picture(Kind::Glow).map(|_| [1.; 3]));
    let power = num(&ext("emissive_strength")["emissiveStrength"], 1.);
    // One picture goes over so many metres, and a UV over one.
    let scale = worn.and_then(|w| w.metres).map(|x| r(1. / x));
    if let Some(sheen) = sheen.filter(|_| there == 1. && glass == 0. && soft == 0. && coat == 0. && cut.is_none()) {
        // Cloth with a nap, and nothing else that a small shader would have to do again.
        let mut out = Res { kind: "ShaderMaterial", files: Vec::new(), lines: Vec::new() };
        out.set("resource_name", format!("{name:?}"));
        out.file("shader", "Shader", CLOTH);
        out.set("shader_parameter/albedo", color(base, 1.));
        for (k, at) in [(Kind::Color, "albedo_texture"), (Kind::Orm, "orm_texture"), (Kind::Normal, "normal_texture"), (Kind::Glow, "emission_texture")] {
            if let Some(p) = picture(k) { out.file(&format!("shader_parameter/{at}"), "Texture2D", p) }
        }
        let painted = picture(Kind::Orm).is_some();
        out.set("shader_parameter/roughness", r(if painted { 1. } else { num(&pbr["roughnessFactor"], 1.) }));
        out.set("shader_parameter/metallic", r(if painted { 1. } else { num(&pbr["metallicFactor"], 0.) }));
        out.set("shader_parameter/sheen", color(sheen, 1.));
        out.set("shader_parameter/sheen_roughness", r(num(&ext("sheen")["sheenRoughnessFactor"], 0.4)));
        if let Some(c) = glow {
            if picture(Kind::Glow).is_none() { out.set("shader_parameter/emission", color(c, 1.)) }
            out.set("shader_parameter/emission_energy", r(power));
        }
        if let Some(s) = scale { out.set("shader_parameter/uv1_scale", format!("Vector3({s}, {s}, {s})")) }
        return Some(out.text());
    }
    let mut out = Res { kind: if picture(Kind::Orm).is_some() { "ORMMaterial3D" } else { "StandardMaterial3D" }, files: Vec::new(), lines: Vec::new() };
    out.set("resource_name", format!("{name:?}"));
    if glass > 0. {
        // Drawn over what is behind it, which it bends. Its alpha is how much it hides, and Godot does not tint what
        // is seen through: so much of its own colour is laid on that white paper behind it has the glass's colour.
        let v = ext("volume");
        let deep = v["attenuationDistance"].as_f64().map(|d| num(&v["thicknessFactor"], 0.01) / d.max(1e-6));
        let through = match (three(&v["attenuationColor"]), deep) { (Some(c), Some(d)) => c.map(|x| x.max(1e-4).powf(d)), _ => base };
        let a = if picture(Kind::Color).is_some() { 0.25 } else { (1. - through.iter().fold(1., |a: f64, b| a.min(*b))).clamp(0.06, 0.75) };
        out.set("transparency", 1);
        out.set("albedo_color", color(through.map(|t| ((t - (1. - a)) / a).clamp(0., 1.)), a));
        out.set("refraction_enabled", true);
        out.set("refraction_scale", r((num(&ext("ior")["ior"], 1.5) - 1.) * 0.1));
    } else if there < 1. {
        // Denser cloth is in the depth picture too, and so in shadow; one mostly seen through casts none.
        out.set("transparency", if there < 0.5 { 1 } else { 4 });
        out.set("albedo_color", color(base, there));
    } else {
        if let Some(c) = cut {
            out.set("transparency", 2);
            out.set("alpha_scissor_threshold", r(c));
        }
        if picture(Kind::Color).is_none() { out.set("albedo_color", color(base, 1.)) }
    }
    if m["doubleSided"] == true { out.set("cull_mode", 2) }
    if let Some(p) = picture(Kind::Color) { out.file("albedo_texture", "Texture2D", p) }
    if let Some(p) = picture(Kind::Orm) {
        // Occlusion in red, roughness in green, metal in blue: what an ORMMaterial3D takes them for.
        out.set("ao_enabled", true);
        out.file("orm_texture", "Texture2D", p);
    } else {
        out.set("metallic", r(num(&pbr["metallicFactor"], 0.)));
        out.set("roughness", r(num(&pbr["roughnessFactor"], 1.)));
    }
    if let Some(i) = ext("ior")["ior"].as_f64() {
        // Godot's 0.5 is what an index of 1.5 throws back.
        out.set("metallic_specular", r(((i - 1.) / (i + 1.)).abs() / 0.4));
    }
    if let Some(p) = picture(Kind::Normal) {
        out.set("normal_enabled", true);
        out.file("normal_texture", "Texture2D", p);
    }
    if let Some(c) = glow {
        out.set("emission_enabled", true);
        match picture(Kind::Glow) { Some(p) => out.file("emission_texture", "Texture2D", p), None => out.set("emission", color(c, 1.)) }
        out.set("emission_energy_multiplier", r(power));
    }
    if coat > 0. {
        out.set("clearcoat_enabled", true);
        out.set("clearcoat", r(coat));
        out.set("clearcoat_roughness", r(num(&ext("clearcoat")["clearcoatRoughnessFactor"], 0.)));
    }
    if let Some(s) = sheen {
        // A nap on what is seen through or soft: its rim, which is bright in shadow too, so little of it. Godot's is
        // three times what white cloth in full light is.
        out.set("rim_enabled", true);
        out.set("rim", r(s.iter().fold(0., |a: f64, b| a.max(*b)) * 0.2));
        out.set("rim_tint", 0.5);
    }
    if there < 1. || soft > 0. && cut.is_some() {
        // Light that falls on the back of a sheet, a veil's or a leaf's. Its colour goes on after.
        out.set("backlight_enabled", true);
        out.set("backlight", color([THROUGH; 3], 1.));
    } else if soft > 0. {
        // Godot's spreads light over a share of the picture and not over metres: this is right for a thing the height
        // of a face or a candle, seen from under a metre.
        let under = three(&own["under"]).unwrap_or([1.; 3]);
        out.set("subsurf_scatter_enabled", true);
        out.set("subsurf_scatter_strength", r((soft * 40.).min(1.)));
        if under[0] > under[1] * 1.4 && under[1] >= under[2] { out.set("subsurf_scatter_skin_mode", true) }
        // What is thin lets light through from behind: a third of it is left after three times as far as it wanders.
        let most = under.iter().fold(1e-3, |a: f64, b| a.max(*b));
        out.set("subsurf_scatter_transmittance_enabled", true);
        out.set("subsurf_scatter_transmittance_color", color(under.map(|x| x / most), 1.));
        out.set("subsurf_scatter_transmittance_depth", r(soft * 25.));
    }
    if let Some(s) = scale {
        out.set("uv1_scale", format!("Vector3({s}, {s}, {s})"));
        // Floors and walls go off into the distance.
        out.set("texture_filter", 5);
    }
    Some(out.text())
}

// ------------------------------------------------------------------ a body

/// The turn from Z up to Y up, as `y_up` turns a point.
const UP: math::Q = [-std::f32::consts::FRAC_1_SQRT_2, 0., 0., std::f32::consts::FRAC_1_SQRT_2];

/// A capsule between two points of a bone's space, Z up, as Godot has one: its middle, the turn that lays its Y along
/// it, and its radius and whole height.
fn capsule(from: V3, to: V3, radius: f64) -> Value {
    let (a, b) = (crate::gltf::y_up(from), crate::gltf::y_up(to));
    let d: V3 = std::array::from_fn(|k| b[k] - a[k]);
    let long = d.iter().map(|x| x * x).sum::<f32>().sqrt();
    let turn = if long > 1e-6 { math::between([0., 1., 0.], d.map(|x| x / long)) } else { [0., 0., 0., 1.] };
    json!({"at": a.iter().zip(b).map(|(a, b)| r((a + b) as f64 / 2.)).collect::<Vec<_>>(), "turn": turn.map(|x| r(x as f64)), "capsule": [r(radius), r(long as f64 + radius * 2.)]})
}

fn with(mut v: Value, more: Value) -> Value {
    if let (Some(a), Value::Object(b)) = (v.as_object_mut(), more) { a.extend(b) }
    v
}

/// The bone a game moves the whole body by, when a clip does: a root that carries nothing itself.
fn root_motion(f: &Figure) -> Option<&str> {
    let i = f.joints.iter().position(|j| j.parent.is_none())?;
    if crate::rig::moved::plain(&f.joints[i].name) != "root" || f.skin.iter().any(|h| h.iter().any(|(b, w)| *b as usize == i && *w > 0.)) { return None }
    let goes = |c: &crate::rig::Clip| c.frames.iter().any(|p| p[i].t.iter().zip(c.frames[0][i].t).any(|(a, b)| (a - b).abs() > 1e-3) || math::degrees(math::qmul(math::inv(c.frames[0][i].r), p[i].r)) > 0.1);
    f.clips.iter().any(goes).then_some(f.joints[i].name.as_str())
}

/// What the script makes on a figure's bones, in Godot's own axes, metres and degrees.
fn body(f: &Figure, sockets: &[&str]) -> Map<String, Value> {
    let mut out = Map::new();
    if let Some(n) = root_motion(f) { out.insert("root_motion".into(), json!(n)); }
    if !sockets.is_empty() { out.insert("sockets".into(), json!(sockets)); }
    let rest = globals(&f.joints, &f.rest());
    if !f.chains.is_empty() {
        let tail = |c: &crate::rig::swing::Chain| c.bones.last().and_then(|b| f.joint(b)).map_or(0.05, |j| r((f.joints[j].rest.t.iter().map(|x| x * x).sum::<f32>() as f64).sqrt()));
        let within = |bone: usize, p: V3| math::turn(math::inv(rest[bone].r), std::array::from_fn(|k| p[k] - rest[bone].t[k]));
        out.insert("swing".into(), json!({
            "chains": f.chains.iter().map(|c| json!({"bones": c.bones, "tail": tail(c), "radius": r(c.radius as f64)})).collect::<Vec<_>>(),
            "body": crate::rig::swing::limbs(f).iter().filter_map(|l| f.joint(&l.bone).map(|b| with(json!({"bone": l.bone}), capsule(within(b, l.from), within(b, l.to), l.radius as f64)))).collect::<Vec<_>>(),
        }));
    }
    // One whose clips are all falls already has none to give.
    if let Some(s) = flesh::said(f).filter(|_| !f.clips.iter().any(|c| c.physics.whole())) {
        let v3 = |v: [f64; 3]| v.map(|x| x as f32);
        out.insert("ragdoll".into(), json!(s.bodies.iter().map(|b| {
            let mut v = match (b.from, b.to, b.radius, b.at, b.half) {
                (Some(from), Some(to), Some(radius), ..) => capsule(v3(from), v3(to), radius),
                (.., Some(at), Some(half)) => json!({"at": crate::gltf::y_up(v3(at)).map(|x| r(x as f64)), "turn": [0, 0, 0, 1], "box": ([half[0], half[2], half[1]].map(|x| r(x * 2.)))}),
                _ => json!({"at": [0, 0, 0], "turn": [0, 0, 0, 1], "capsule": [0.03, 0.06]}),
            };
            (v["bone"], v["mass"]) = (json!(b.bone), json!(b.mass_kg));
            if let Some(j) = s.constraints.iter().find(|j| j.bone == b.bone) {
                v["joint"] = json!({"turn": math::qmul(UP, j.frame.map(|x| x as f32)).map(|x| r(x as f64)), "limits": [j.bend, j.side, j.twist]});
            }
            v
        }).collect::<Vec<_>>()));
    }
    out
}

/// A blend space as a file: where each clip lies by how fast it goes to the right and ahead, in metres a second (only
/// ahead, when no clip goes any other way).
fn blend(f: &Figure, all: &[crate::rig::set::Sample]) -> String {
    let at = |s: &crate::rig::set::Sample| { let a = s.direction.to_radians(); [r(s.speed * a.sin()), r(s.speed * a.cos())] };
    let long = |s: &crate::rig::set::Sample| f.clips.iter().find(|c| c.name == s.clip).map_or(1., |c| c.length() as f64);
    // Straight back is said twice, at both ends of the way round, and is one place here.
    let mut some: Vec<&crate::rig::set::Sample> = Vec::new();
    for s in all { if !some.iter().any(|o| o.clip == s.clip) { some.push(s) } }
    let flat = some.iter().all(|s| s.direction == 0.);
    // Godot keeps clips in step by giving each one round of the same time. Standing lasts as long as many steps, and
    // blended so a slow walk would creep: so each that goes has as many steps in its round as standing lasts.
    let still = some.iter().filter(|s| s.speed == 0.).map(|s| long(s)).fold(0., f64::max);
    let going: Vec<f64> = some.iter().filter(|s| s.speed > 0. && f.clips.iter().any(|c| c.name == s.clip && c.looped)).map(|s| long(s)).collect();
    let slowest = going.iter().copied().fold(0., f64::max);
    let steps = if still > 0. && slowest > 0. { (still / slowest).round().max(1.) } else { 1. };
    let mut t = format!("[gd_resource type=\"AnimationNodeBlendSpace{}D\" format=3]\n", if flat { 1 } else { 2 });
    for (i, s) in some.iter().enumerate() {
        t += &format!("\n[sub_resource type=\"AnimationNodeAnimation\" id=\"{}\"]\nanimation = &{:?}\n", i + 1, s.clip);
        if steps > 1. && s.speed > 0. {
            t += &format!("use_custom_timeline = true\ntimeline_length = {}\nstretch_time_scale = false\nstart_offset = 0.0\nloop_mode = 1\n", (long(s) * steps * 1e6).round() / 1e6);
        }
    }
    let most = |k: usize| some.iter().map(|s| at(s)[k].abs()).fold(0., f64::max).max(0.1);
    t += "\n[resource]\n";
    t += &if flat { format!("min_space = 0.0\nmax_space = {:?}\nvalue_label = \"ahead\"\n", most(1)) } else { format!("min_space = Vector2({0}, {1})\nmax_space = Vector2({2}, {3})\nx_label = \"right\"\ny_label = \"ahead\"\n", -most(0), -most(1), most(0), most(1)) };
    t += "sync_mode = 2\n";
    for (i, s) in some.iter().enumerate() {
        let [x, y] = at(s);
        t += &format!("blend_point_{i}/node = SubResource(\"{}\")\nblend_point_{i}/pos = {}\nblend_point_{i}/name = &{:?}\n", i + 1, if flat { format!("{y:?}") } else { format!("Vector2({x}, {y})") }, s.clip);
    }
    t
}

// ------------------------------------------------------------------ the file

/// A model's .glb as Godot's importer wants it, which reads names: a hull is a convex collision shape and not a thing
/// to see, and the clips in `loops` go round. Its pictures that lie beside it (`beside`) are named and not held twice,
/// and `said` is for [`IMPORT`].
fn glb(glb: &[u8], loops: &[&str], beside: &BTreeSet<String>, said: Map<String, Value>) -> Vec<u8> {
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
    let mut gone = BTreeSet::new();
    for i in doc.get_mut("images").and_then(Value::as_array_mut).into_iter().flatten() {
        let Some(file) = i["name"].as_str().map(|n| format!("{n}.png")).filter(|f| beside.contains(f)) else { continue };
        if let Some(v) = i["bufferView"].as_u64() {
            gone.insert(v as usize);
            *i = json!({"name": i["name"], "uri": file});
        }
    }
    doc["extras"]["relay"] = Value::Object(said);
    let mut rest = glb[20 + n..].to_vec();
    if !gone.is_empty() && rest.len() > 8 { rest = lighter(&mut doc, &rest[8..], &gone) }
    let mut text = doc.to_string().into_bytes();
    text.resize(text.len().next_multiple_of(4), b' ');
    let mut out = Vec::with_capacity(20 + text.len() + rest.len());
    out.extend_from_slice(&glb[..8]);
    out.extend_from_slice(&((20 + text.len() + rest.len()) as u32).to_le_bytes());
    out.extend_from_slice(&(text.len() as u32).to_le_bytes());
    out.extend_from_slice(&glb[16..20]);
    out.extend_from_slice(&text);
    out.extend_from_slice(&rest);
    out
}

/// The numbers of a file without the views in `gone`: what is left moves up, and is told so.
fn lighter(doc: &mut Value, bin: &[u8], gone: &BTreeSet<usize>) -> Vec<u8> {
    let views = doc["bufferViews"].as_array().cloned().unwrap_or_default();
    let (mut kept, mut to, mut data) = (Vec::new(), HashMap::new(), Vec::new());
    for (i, mut v) in views.into_iter().enumerate().filter(|(i, _)| !gone.contains(i)) {
        let (at, long) = (v["byteOffset"].as_u64().unwrap_or(0) as usize, v["byteLength"].as_u64().unwrap_or(0) as usize);
        data.resize(usize::next_multiple_of(data.len(), 4), 0);
        v["byteOffset"] = json!(data.len());
        data.extend_from_slice(bin.get(at..at + long).unwrap_or(&[]));
        to.insert(i as u64, kept.len());
        kept.push(v);
    }
    // Views are named by accessors, by what is sparse in them, and by the pictures that stay.
    fn renamed(v: &mut Value, to: &HashMap<u64, usize>) {
        match v {
            Value::Object(o) => for (k, x) in o { if k == "bufferView" { if let Some(n) = x.as_u64().and_then(|i| to.get(&i)) { *x = json!(n) } } else { renamed(x, to) } },
            Value::Array(a) => a.iter_mut().for_each(|x| renamed(x, to)),
            _ => {}
        }
    }
    for k in ["accessors", "images"] { if let Some(v) = doc.get_mut(k) { renamed(v, &to) } }
    data.resize(data.len().next_multiple_of(4), 0);
    doc["bufferViews"] = json!(kept);
    doc["buffers"][0]["byteLength"] = json!(data.len());
    let mut out = Vec::with_capacity(8 + data.len());
    out.extend_from_slice(&(data.len() as u32).to_le_bytes());
    out.extend_from_slice(b"BIN\0");
    out.extend(data);
    out
}

fn materials(glb: &[u8]) -> Vec<Value> {
    let text = glb.get(12..16).and_then(|b| glb.get(20..20 + u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as usize));
    text.and_then(|t| serde_json::from_slice::<Value>(t).ok()).and_then(|mut d| match d["materials"].take() { Value::Array(a) => Some(a), _ => None }).unwrap_or_default()
}

// ------------------------------------------------------------------ the folder

/// A file's name and what is in it.
type Written = (String, Vec<u8>);

/// A file this crate made in the folder at some time.
#[derive(Clone)]
struct Made {
    mark: String,
    /// The recipes that use it.
    by: Vec<String>,
    /// It is what a slot's name alone says: anything that knows better goes over it.
    guess: bool,
}

/// What one export writes beside its models, and what of it a person has changed.
pub struct Kit<'a> {
    dir: &'a Path,
    recipe: &'a str,
    before: BTreeMap<String, Made>,
    /// By model, what file each slot had last time: names stay as they were.
    had: Value,
    fresh: BTreeMap<String, (Vec<u8>, bool)>,
    tiles: Vec<(String, Worn)>,
    /// How many models this export writes.
    pub models: usize,
    pub kept: Vec<String>,
    pub notes: Vec<String>,
}

/// A model that is written: its files, what it wears, and the body it has.
pub struct Model<'a> {
    pub name: &'a str,
    pub glb: Vec<u8>,
    /// Its sparser versions, by the names of their files.
    pub lods: Vec<(String, Vec<u8>)>,
    pub maps: Option<&'a Maps>,
    /// Of a broken piece: the whole, whose pictures it wears.
    pub whole: Option<&'a str>,
    pub figure: Option<(&'a Figure, Vec<&'a str>)>,
}

impl<'a> Kit<'a> {
    pub fn new(dir: &'a Path, recipe: &'a str) -> Kit<'a> {
        let m = std::fs::read(dir.join("manifest.json")).ok().and_then(|b| serde_json::from_slice::<Value>(&b).ok()).unwrap_or_default();
        let before = m["beside"].as_object().into_iter().flatten().map(|(k, v)| (k.clone(), Made {
            mark: v["made"].as_str().unwrap_or("").into(),
            by: v["by"].as_array().into_iter().flatten().filter_map(|x| x.as_str().map(str::to_string)).collect(),
            guess: v["guess"] == true,
        })).collect();
        let mut had = json!({});
        for (list, key) in [("assets", "asset"), ("figures", "figure")] {
            for e in m[list].as_array().into_iter().flatten() {
                if let Some(n) = e[key].as_str() { had[n] = e["wears"].clone() }
            }
        }
        Kit { dir, recipe, before, had, fresh: BTreeMap::new(), tiles: Vec::new(), models: 0, kept: Vec::new(), notes: Vec::new() }
    }

    /// A repeating picture as a material of its own, for walls and floors and for every slot of that name.
    pub fn tile(&mut self, name: &str, maps: &Maps, metres: f64) {
        let slot = name.strip_prefix("T_").unwrap_or(name).to_string();
        let worn = Worn::of(name, maps, Some(metres));
        if let Some(t) = material(&json!({"name": slot}), Some(&worn)) { self.put(&slot, &slot, t, false); }
        self.tiles.push((slot, worn));
    }

    /// Takes a text under a slot's name, or under a longer one where another has that name and is not the same.
    fn put(&mut self, slot: &str, model: &str, text: String, guess: bool) -> String {
        let safe: String = slot.chars().map(|c| if c.is_alphanumeric() || matches!(c, '_' | '-' | '.' | ' ') { c } else { '_' }).collect();
        let (first, second) = (format!("{safe}.tres"), format!("{safe}_{}.tres", bare(model)));
        let had = self.had[model][slot].as_str().filter(|h| **h == second).map(str::to_string);
        for name in had.into_iter().chain([first, second.clone()]) {
            match self.fresh.get(&name) {
                Some((b, _)) if b == text.as_bytes() => return name,
                Some(_) => continue,
                None => {}
            }
            // Another recipe's in the same folder: what has only a name wears it, and what has more goes beside it.
            if let Some(m) = self.before.get(&name).filter(|m| m.mark != mark(text.as_bytes()) && !m.guess && m.by.iter().any(|b| b != self.recipe)) {
                if guess && m.by.iter().all(|b| b != self.recipe) && self.dir.join(&name).is_file() { return name }
                if m.by.iter().all(|b| b != self.recipe) { continue }
            }
            self.fresh.insert(name.clone(), (text.into_bytes(), guess));
            return name;
        }
        self.fresh.insert(second.clone(), (text.into_bytes(), guess));
        second
    }

    /// A model's files as Godot takes them whole, and what its slots wear: `(its .glb and its sparser ones, slot by slot)`.
    pub fn model(&mut self, m: &Model) -> (Vec<Written>, Value) {
        self.models += 1;
        let mut wears = Map::new();
        for x in materials(&m.glb) {
            let Some(slot) = x["name"].as_str() else { continue };
            // What the whole is painted with comes with the whole.
            if let Some(file) = m.whole.and_then(|w| self.had[w][slot].as_str()).map(str::to_string) {
                wears.insert(slot.into(), json!(file));
                continue;
            }
            let own = m.maps.and_then(|x| x.of(slot)).map(|x| Worn::of(&format!("T_{}", bare(&x.material)), x, None));
            let worn = own.or_else(|| self.tiles.iter().find(|t| t.0 == slot || t.0 == bare(slot)).map(|t| t.1.clone()));
            if let Some(text) = material(&x, worn.as_ref()) {
                let guess = worn.is_none() && !is_said(&x);
                wears.insert(slot.into(), json!(self.put(slot, m.name, text, guess)));
            }
        }
        self.had[m.name] = json!(wears);
        let mut said = m.figure.as_ref().map_or_else(Map::new, |(f, sockets)| body(f, sockets));
        let mut fps = None;
        if let Some((f, _)) = &m.figure {
            let spaces: Vec<Value> = f.blend.iter().map(|(name, all)| {
                let file = format!("{}_{name}Locomotion.tres", f.name);
                self.fresh.insert(file.clone(), (blend(f, all).into_bytes(), false));
                json!({"name": format!("{name}Locomotion"), "file": file})
            }).collect();
            if !spaces.is_empty() { said.insert("blend_spaces".into(), json!(spaces)); }
            fps = f.clips.iter().map(|c| c.fps as f64).reduce(f64::max);
        }
        // A script that is new makes the file new, and Godot imports what is new again.
        let mut worn = Map::new();
        worn.insert("materials".into(), json!(wears));
        worn.insert("script".into(), json!(mark(OURS.map(|o| o.1).concat().as_bytes())));
        said.extend(worn.clone());
        let beside: BTreeSet<String> = m.maps.into_iter().flat_map(|x| x.all()).flat_map(|x| Worn::of(&format!("T_{}", bare(&x.material)), x, None).files).map(|f| f.1).collect();
        let loops: Vec<&str> = m.figure.iter().flat_map(|(f, _)| &f.clips).filter(|c| c.looped).map(|c| c.name.as_str()).collect();
        // A sparser version of a body has no clips: it is a skin for the same bones, and only wears what it wears.
        let files: Vec<(String, Vec<u8>)> = std::iter::once((format!("{}.glb", m.name), glb(&m.glb, &loops, &beside, said)))
            .chain(m.lods.iter().map(|l| (l.0.clone(), glb(&l.1, &loops, &beside, worn.clone())))).collect();
        for (n, _) in &files { self.told(n, fps) }
        (files, json!(wears))
    }

    /// How Godot is to import a file: said where it was never imported. What a person set there stays.
    fn told(&mut self, file: &str, fps: Option<f64>) {
        let name = format!("{file}.import");
        let Ok(text) = std::fs::read_to_string(self.dir.join(&name)) else {
            // Its root keeps its name, a figure's clips their own frames, and what moves is not lit as a wall.
            let body = fps.map_or(String::new(), |f| format!("animation/fps={}\nmeshes/light_baking=3\n", r(f)));
            let text = format!("[remap]\n\nimporter=\"scene\"\n\n[params]\n\nimport_script/path=\"{IMPORT}\"\ngltf/naming_version=2\n{body}");
            self.fresh.insert(name, (text.into_bytes(), false));
            return;
        };
        if !text.contains("importer=\"scene\"") { return }
        let line = text.lines().find(|l| l.starts_with("import_script/path="));
        let ours = format!("import_script/path=\"{IMPORT}\"");
        let new = match line {
            Some("import_script/path=\"\"") => {
                // Imported before there was a script for it, by what Godot does when it is told nothing.
                let text = text.replacen("import_script/path=\"\"", &ours, 1);
                fps.map_or(text.clone(), |f| text.replacen("animation/fps=30\n", &format!("animation/fps={}\n", r(f)), 1).replacen("meshes/light_baking=1\n", "meshes/light_baking=3\n", 1))
            }
            None if text.contains("[params]\n") => text.replacen("[params]\n", &format!("[params]\n\n{ours}\n"), 1),
            Some(l) if !l.contains(IMPORT) => {
                self.notes.push(format!("{file} has an import script of its own, so ours does not run: begin it with `extends \"{IMPORT}\"`, and _post_import with `super(scene)`"));
                return;
            }
            _ => return,
        };
        self.fresh.insert(name, (new.into_bytes(), false));
    }

    /// How a picture is imported: packed for the card in the better way, with smaller copies, from the first time on.
    /// Left to itself Godot holds it unpacked until someone looks at it in the editor.
    pub fn picture(&mut self, file: &str) {
        if !file.ends_with(".png") || self.dir.join(format!("{file}.import")).exists() { return }
        let normal = if file.ends_with("_N.png") { "compress/normal_map=1\n" } else { "" };
        self.fresh.insert(format!("{file}.import"), (format!("[remap]\n\nimporter=\"texture\"\n\n[params]\n\ncompress/mode=2\ncompress/high_quality=true\n{normal}mipmaps/generate=true\ndetect_3d/compress_to=0\n").into_bytes(), false));
    }

    /// What is to be written, with what a person changed left out, and the manifest's list of it. `whole`: all that the
    /// recipe makes is in this export, so what it made before and not now goes, unless it was changed.
    pub fn done(&mut self, whole: bool) -> (Vec<Written>, Vec<String>, Value) {
        let text = |b: &[u8], w: &str| b.windows(w.len()).any(|x| x == w.as_bytes());
        for (name, body) in OURS {
            let used = match name {
                CLOTH => self.fresh.iter().any(|(n, f)| n.ends_with(".tres") && text(&f.0, CLOTH)),
                _ => self.models > 0,
            };
            if used { self.fresh.insert(name.into(), (body.as_bytes().to_vec(), false)); }
        }
        let mut all = std::mem::take(&mut self.before);
        let mut gone = Vec::new();
        for (name, m) in all.iter_mut().filter(|(n, _)| whole && !self.fresh.contains_key(*n)) {
            m.by.retain(|b| b != self.recipe);
            if m.by.is_empty() {
                match std::fs::read(self.dir.join(name)) {
                    Ok(b) if mark(&b) == m.mark => gone.push(name.clone()),
                    Ok(_) => self.kept.push(name.clone()),
                    Err(_) => {}
                }
            }
        }
        all.retain(|_, m| !m.by.is_empty());
        let mut write = Vec::new();
        for (name, (bytes, guess)) in std::mem::take(&mut self.fresh) {
            // Godot writes these itself from here on: they are not ours to know again.
            if name.ends_with(".import") {
                write.push((name, bytes));
                continue;
            }
            let new = mark(&bytes);
            let old = all.remove(&name);
            let mut by = old.as_ref().map(|m| m.by.clone()).unwrap_or_default();
            if !by.iter().any(|b| b == self.recipe) { by.push(self.recipe.into()) }
            let there = std::fs::read(self.dir.join(&name)).ok().map(|b| mark(&b));
            let changed = there.as_ref().is_some_and(|t| *t != new && old.as_ref().is_none_or(|m| m.mark != *t));
            // Its mark stays the one last written, so that a change taken back is ours again.
            let mark = if changed { self.kept.push(name.clone()); old.map_or(new, |m| m.mark) } else { new };
            if there.as_ref() != Some(&mark) && !changed { write.push((name.clone(), bytes)) }
            all.insert(name, Made { mark, by, guess });
        }
        self.kept.sort();
        let list = all.iter().map(|(k, m)| {
            let mut v = json!({"made": m.mark, "by": m.by});
            if m.guess { v["guess"] = json!(true) }
            (k.clone(), v)
        }).collect::<Map<_, _>>();
        (write, gone, Value::Object(list))
    }
}

/// The Godot project a folder is in, from the worktree's top down.
pub fn project<'a>(root: &Path, dir: &'a Path) -> Option<&'a Path> {
    dir.ancestors().take_while(|d| d.starts_with(root)).find(|d| d.join("project.godot").is_file())
}
