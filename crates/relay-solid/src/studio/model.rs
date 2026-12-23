//! A `.glb` read with all a game would draw of it: its materials with their pictures, metal and
//! roughness, its parts by name, its bones, and the shapes its face is blended between.

use super::marks;
use crate::file::{self, FAR_UV};
use crate::rig::{Clip, Hangs, Rig};
use crate::{add, cross, dot, mul, share, sub, unit, V3};
use serde_json::Value;
use std::collections::HashMap;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Mutex;

/// The widest a picture on a surface is kept.
const PICTURE_SIDE: usize = 2048;
/// The part of what is of no part: the person beside the model.
pub(super) const NONE: u16 = u16::MAX;

/// Reads a picture's bytes (PNG or JPEG) from any thread: its width, height and RGBA.
pub type Decode<'a> = &'a (dyn Fn(&[u8]) -> Option<(u32, u32, Vec<u8>)> + Sync);

/// Something of a model a person can point at: a part of a recipe, or a mesh of a file.
#[derive(Debug, Clone, PartialEq)]
pub struct Part {
    pub name: String,
    /// Where it was made, for whoever is told of it: "line 14". Empty when the file does not say.
    pub from: String,
    pub material: String,
    /// Where what it is a part of was put, when several stand side by side: a point less this is
    /// one of that model's own.
    pub put: V3,
    pub triangles: usize,
    /// Its room as it stands.
    pub low: V3,
    pub high: V3,
}

/// What is said under a model.
#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct Numbers {
    pub triangles: usize,
    pub corners: usize,
    pub materials: usize,
    pub bones: usize,
}

/// How a surface takes light.
#[derive(Clone)]
pub(super) struct Look {
    pub base: V3,
    pub alpha: f32,
    pub metal: f32,
    pub rough: f32,
    pub glow: V3,
    pub coat: f32,
    pub coat_rough: f32,
    pub soft: V3,
    pub color: Option<u16>,
    /// Shut in, rough, metal.
    pub worn: Option<u16>,
    pub shut: Option<u16>,
    pub bumps: Option<u16>,
    pub steep: f32,
    pub glows: Option<u16>,
    pub open: bool,
    /// Seen through, over what is behind it.
    pub clear: bool,
    /// A hole where its picture is less opaque than this.
    pub cut: Option<f32>,
}

/// A picture, and half-size copies of it down to one place.
pub(super) struct Picture {
    levels: Vec<(usize, usize, Vec<[u8; 4]>)>,
}

impl Picture {
    fn new((wide, high, rgba): (u32, u32, Vec<u8>)) -> Option<Picture> {
        let (wide, high) = (wide as usize, high as usize);
        if wide == 0 || high == 0 || rgba.len() < wide * high * 4 {
            return None;
        }
        let mut levels = vec![(wide, high, rgba[..wide * high * 4].as_chunks::<4>().0.to_vec())];
        while let Some((w, h, from)) = levels.last().filter(|(w, h, _)| *w > 1 || *h > 1) {
            let (nw, nh) = ((w / 2).max(1), (h / 2).max(1));
            let mut half = Vec::with_capacity(nw * nh);
            for y in 0..nh {
                let (upper, lower) = (&from[(y * 2).min(h - 1) * w..][..*w], &from[(y * 2 + 1).min(h - 1) * w..][..*w]);
                for x in 0..nw {
                    let (x0, x1) = ((x * 2).min(w - 1), (x * 2 + 1).min(w - 1));
                    half.push(std::array::from_fn(|k| ((u16::from(upper[x0][k]) + u16::from(upper[x1][k]) + u16::from(lower[x0][k]) + u16::from(lower[x1][k]) + 2) / 4) as u8));
                }
            }
            levels.push((nw, nh, half));
        }
        let keep = levels.iter().position(|(w, h, _)| *w.max(h) <= PICTURE_SIDE).unwrap_or(0);
        levels.drain(..keep);
        Some(Picture { levels })
    }

    fn bytes(&self) -> usize {
        self.levels.iter().map(|(_, _, held)| held.len() * 4).sum()
    }

    /// What it shows at `uv`, 0 to 1 each. `apart`: how much of the whole picture a pixel covers.
    #[inline(always)]
    pub fn at(&self, uv: [f32; 2], apart: f32) -> [f32; 4] {
        let places = apart * self.levels[0].0.max(self.levels[0].1) as f32;
        // The half of the exponent's bits: log2 to a tenth, which is all a copy is picked by.
        let level = if places > 1.42 { (((places.to_bits() >> 23) as i32 - 127) + i32::from(places.to_bits() & 0x7F_FFFF > 0x35_04F3)).max(0) as usize } else { 0 };
        let (w, h, held) = &self.levels[level.min(self.levels.len() - 1)];
        let on = |n: f32, side: usize| {
            let at = (n - crate::floor(n) as f32) * side as f32 - 0.5;
            let low = crate::floor(at);
            (if low < 0 { side - 1 } else { (low as usize).min(side - 1) }, if low + 1 >= side as i32 { 0 } else { (low + 1) as usize }, at - low as f32)
        };
        let ((x0, x1, fx), (y0, y1, fy)) = (on(uv[0], *w), on(uv[1], *h));
        let (a, b, c, d) = (held[y0 * w + x0], held[y0 * w + x1], held[y1 * w + x0], held[y1 * w + x1]);
        let by = [(1. - fx) * (1. - fy) / 255., fx * (1. - fy) / 255., (1. - fx) * fy / 255., fx * fy / 255.];
        std::array::from_fn(|k| f32::from(a[k]) * by[0] + f32::from(b[k]) * by[1] + f32::from(c[k]) * by[2] + f32::from(d[k]) * by[3])
    }
}

/// A colour as a picture holds it, as light.
#[inline(always)]
pub(super) fn light(n: f32) -> f32 {
    n * (n * (n * 0.305_306_01 + 0.682_171_1) + 0.012_522_878)
}

/// What a face is blended towards: how far each corner that moves goes.
struct Shape(Vec<(u32, V3)>);

/// How much of each shape a clip shows, over its time.
struct Blend {
    clip: usize,
    /// The first of its mesh's shapes, and how many.
    first: usize,
    count: usize,
    times: Vec<f32>,
    values: Vec<f32>,
}

/// A bone as the skeleton is drawn.
pub(super) struct Joint {
    pub name: String,
    pub bone: usize,
    pub parent: Option<usize>,
}

/// A place on a model that stays on it as it moves.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Spot {
    pub(super) face: u32,
    pub(super) by: V3,
}

pub struct Model {
    /// No two read are the same.
    pub(super) id: u64,
    pub(super) at: Vec<V3>,
    pub(super) facing: Vec<V3>,
    /// Which way a picture's bumps lean, and to which side; empty when nothing here has any.
    pub(super) along: Vec<[f32; 4]>,
    pub(super) uv: Vec<[f32; 2]>,
    /// Empty when no corner has a colour of its own.
    pub(super) shade: Vec<[u8; 4]>,
    pub(super) faces: Vec<[u32; 3]>,
    /// How much of a picture a square metre of each triangle holds, its root.
    pub(super) spread: Vec<f32>,
    pub(super) part: Vec<u16>,
    pub(super) look: Vec<u16>,
    pub(super) looks: Vec<Look>,
    pub(super) pictures: Vec<Picture>,
    parts: Vec<Part>,
    pub(super) rig: Option<Rig>,
    shapes: Vec<Shape>,
    blends: Vec<Blend>,
    pub(super) joints: Vec<Joint>,
    /// The first triangle of the person who stands beside it for its size.
    pub(super) person: usize,
    numbers: Numbers,
    pub(super) low: V3,
    pub(super) high: V3,
}

/// The corners of a model as it stands at one time.
#[derive(Default)]
pub(super) struct Stand {
    pub at: Vec<V3>,
    pub facing: Vec<V3>,
    pub along: Vec<V3>,
    /// Where each of the model's joints is.
    pub joints: Vec<V3>,
    moved: Vec<V3>,
}

fn text(value: &Value) -> String {
    value.as_str().unwrap_or_default().to_string()
}

impl Model {
    /// Reads a `.glb`. `decode` reads a picture's bytes, several at once.
    pub fn read(bytes: &[u8], decode: Decode) -> Result<Model, String> {
        if !bytes.starts_with(b"glTF") {
            return Model::plain(file::read(bytes, &|_| None)?);
        }
        let (glb, mut out, bones) = file::bare(bytes)?;
        if out.corners.is_empty() {
            return Err("the file has no triangles".into());
        }
        let json = &glb.json;
        let many = out.at.len();
        let (mut uv, mut along, mut shade) = (vec![[0f32; 2]; many], Vec::new(), Vec::new());
        let mut used = HashMap::<usize, u16>::new();
        let mut pictures: Vec<usize> = Vec::new();
        let (mut looks, mut looked) = (Vec::new(), HashMap::<Option<usize>, u16>::new());
        let (mut parts, mut named) = (Vec::<Part>::new(), HashMap::<(usize, u64), u16>::new());
        let (mut part, mut look) = (Vec::with_capacity(out.corners.len()), Vec::with_capacity(out.corners.len()));
        let mut shapes: Vec<Shape> = Vec::new();
        let mut shaped: HashMap<usize, (usize, usize)> = HashMap::new();
        let said = &json["asset"]["extras"]["parts"];
        let mut start = 0;
        let mut kept = Vec::new();
        for piece in &out.pieces {
            // What a game bumps into (Unreal's names for it) is no part of what is seen.
            if ["UCX_", "UBX_", "USP_", "UCP_"].iter().any(|kind| piece.name.starts_with(kind)) {
                start = piece.until;
                continue;
            }
            kept.extend_from_slice(&out.corners[start..piece.until]);
            let surface = &json["meshes"][piece.of.0]["primitives"][piece.of.1];
            let with = &surface["attributes"];
            let count = glb.json["accessors"][with["POSITION"].as_u64().unwrap_or(0) as usize]["count"].as_u64().unwrap_or(0) as usize;
            let here = piece.from..(piece.from + count).min(many);
            let material = surface["material"].as_u64().map(|i| i as usize);
            let index = match looked.get(&material) {
                Some(index) => *index,
                None => {
                    let made = read_look(json, material, &mut |texture| {
                        let said = &json["textures"][texture];
                        let image = said["source"].as_u64().or(said["extensions"]["EXT_texture_webp"]["source"].as_u64())? as usize;
                        Some(*used.entry(image).or_insert_with(|| { pictures.push(image); (pictures.len() - 1) as u16 }))
                    });
                    looks.push(made);
                    looked.insert(material, (looks.len() - 1) as u16);
                    (looks.len() - 1) as u16
                }
            };
            if let Some(held) = glb.numbers(&with["TEXCOORD_0"], 2)?.filter(|held| held.len() == count * 2) {
                let moved = &json["materials"][material.unwrap_or(usize::MAX)]["pbrMetallicRoughness"]["baseColorTexture"]["extensions"]["KHR_texture_transform"];
                let (scale, by): ([f32; 2], [f32; 2]) = (file::floats(&moved["scale"]).unwrap_or([1.; 2]), file::floats(&moved["offset"]).unwrap_or([0.; 2]));
                for (to, p) in uv[here.clone()].iter_mut().zip(held.as_chunks::<2>().0) {
                    let p = [p[0] * scale[0] + by[0], p[1] * scale[1] + by[1]];
                    *to = if p[0].abs() <= FAR_UV && p[1].abs() <= FAR_UV { p } else { [0.; 2] };
                }
            }
            if looks[usize::from(index)].bumps.is_some() {
                if let Some(held) = glb.numbers(&with["TANGENT"], 4)?.filter(|held| held.len() == count * 4 && held.iter().all(|n| n.is_finite())) {
                    along.resize(many, [0f32; 4]);
                    along[here.clone()].copy_from_slice(&held.as_chunks::<4>().0[..here.len()]);
                }
            }
            if let Some(held) = glb.numbers(&with["COLOR_0"], 0)?.filter(|held| held.len() == count * 3 || held.len() == count * 4) {
                let wide = held.len() / count.max(1);
                shade.resize(many, [255u8; 4]);
                for (to, c) in shade[here.clone()].iter_mut().zip(held.chunks(wide)) {
                    *to = std::array::from_fn(|k| c.get(k).map_or(255, |n| (n.clamp(0., 1.) * 255. + 0.5) as u8));
                }
            }
            let targets = surface["targets"].as_array().map_or(&[][..], Vec::as_slice);
            if !targets.is_empty() && out.rig.is_some() && targets.len() <= 512 {
                let (first, held) = *shaped.entry(piece.of.0).or_insert_with(|| {
                    let first = shapes.len();
                    shapes.extend(targets.iter().map(|_| Shape(Vec::new())));
                    (first, targets.len())
                });
                for (i, target) in targets.iter().enumerate().take(held) {
                    let Some(moves) = glb.numbers(&target["POSITION"], 3)?.filter(|moves| moves.len() == count * 3) else { continue };
                    shapes[first + i].0.extend(moves.as_chunks::<3>().0.iter().enumerate().filter(|(_, by)| by.iter().any(|n| n.abs() > 1e-7 && n.is_finite())).map(|(c, by)| ((piece.from + c) as u32, *by)));
                }
            }
            // The parts of a surface, as whoever wrote the file says: so many triangles of each.
            let material_name = text(&json["materials"][material.unwrap_or(usize::MAX)]["name"]);
            let mut left = piece.until - start;
            let runs = surface["extras"]["parts"].as_array().map_or(&[][..], Vec::as_slice);
            let mut put = |of: Option<u64>, count: usize, parts: &mut Vec<Part>| {
                let key = of.map_or((piece.of.0 + 1, material.map_or(0, |m| m as u64 + 1)), |of| (0, of));
                let index = *named.entry(key).or_insert_with(|| {
                    let one = of.map_or(&Value::Null, |of| &said[of as usize]);
                    let name = one["name"].as_str().map_or_else(|| if json["meshes"][piece.of.0]["primitives"].as_array().is_some_and(|all| all.len() > 1) && !material_name.is_empty() { material_name.clone() } else { piece.name.clone() }, String::from);
                    if parts.len() >= usize::from(NONE) - 1 {
                        return (parts.len() - 1) as u16;
                    }
                    parts.push(Part { name, from: text(&one["from"]), material: material_name.clone(), put: file::floats(&one["at"]).unwrap_or([0.; 3]), triangles: 0, low: [f32::MAX; 3], high: [f32::MIN; 3] });
                    (parts.len() - 1) as u16
                });
                part.extend(std::iter::repeat_n(index, count));
            };
            for run in runs {
                let (Some(of), Some(count)) = (run[0].as_u64(), run[1].as_u64()) else { continue };
                let count = (count as usize).min(left);
                left -= count;
                put(Some(of).filter(|of| said[*of as usize].is_object()), count, &mut parts);
            }
            if left > 0 {
                put(None, left, &mut parts);
            }
            look.extend(std::iter::repeat_n(index, piece.until - start));
            start = piece.until;
        }
        if kept.is_empty() {
            return Err("the file has nothing in it but collision".into());
        }
        out.corners = kept;
        let held: Vec<Mutex<Option<Picture>>> = pictures.iter().map(|_| Mutex::new(None)).collect();
        let stored: Vec<Option<&[u8]>> = pictures.iter().map(|image| glb.view_of(&json["images"][*image])).collect();
        share(stored.into_iter().zip(&held).collect(), || (), |_, (stored, held)| {
            let made = stored.and_then(decode).and_then(Picture::new);
            *held.lock().unwrap() = made;
        });
        // One that cannot be read is no picture at all, not a black one.
        let mut place = vec![None; held.len()];
        let mut read = Vec::new();
        for (i, held) in held.into_iter().enumerate() {
            if let Some(made) = held.into_inner().unwrap() {
                place[i] = Some(read.len() as u16);
                read.push(made);
            }
        }
        for look in &mut looks {
            for of in [&mut look.color, &mut look.worn, &mut look.shut, &mut look.bumps, &mut look.glows] {
                *of = of.and_then(|i| place[usize::from(i)]);
            }
        }
        let rig = out.rig.take();
        let blends = blends(&glb, &rig, &shaped)?;
        let mut names: Vec<String> = vec![String::new(); rig.as_ref().map_or(0, |rig| rig.bones.len())];
        for (node, bone) in &bones {
            if let Some(name) = names.get_mut(usize::from(*bone)) {
                *name = text(&json["nodes"][*node]["name"]);
            }
        }
        Model::whole(Read { at: out.at, facing: out.facing, faces: out.corners, uv, along, shade, part, look, looks, pictures: read, parts, rig, shapes, blends, names })
    }

    /// An `.stl`: one part, no picture.
    fn plain(file: file::File) -> Result<Model, String> {
        let count = file.corners.len();
        let part = Part { name: file.pieces.first().map(|piece| piece.name.clone()).unwrap_or_default(), from: String::new(), material: String::new(), put: [0.; 3], triangles: 0, low: [f32::MAX; 3], high: [f32::MIN; 3] };
        let uv = vec![[0.; 2]; file.at.len()];
        Model::whole(Read { at: file.at, facing: file.facing, faces: file.corners, uv, along: Vec::new(), shade: Vec::new(), part: vec![0; count], look: vec![0; count], looks: vec![read_look(&Value::Null, None, &mut |_| None)], pictures: Vec::new(), parts: vec![part], rig: None, shapes: Vec::new(), blends: Vec::new(), names: Vec::new() })
    }

    fn whole(mut read: Read) -> Result<Model, String> {
        read.thinned();
        let Read { mut at, facing, mut faces, mut uv, mut along, mut shade, mut part, mut look, mut looks, pictures, mut parts, rig, shapes, blends, names } = read;
        let mut facing: Vec<V3> = facing.into_iter().map(|n| unit(n.map(f32::from))).collect();
        let (mut low, mut high) = ([f32::MAX; 3], [f32::MIN; 3]);
        for (face, of) in faces.iter().zip(&part) {
            let part = &mut parts[usize::from(*of)];
            part.triangles += 1;
            for p in face.map(|i| at[i as usize]) {
                for k in 0..3 {
                    (part.low[k], part.high[k]) = (part.low[k].min(p[k]), part.high[k].max(p[k]));
                    (low[k], high[k]) = (low[k].min(p[k]), high[k].max(p[k]));
                }
            }
        }
        let joints = joints(rig.as_ref(), &names);
        let numbers = Numbers { triangles: faces.len(), corners: at.len(), materials: looks.len(), bones: joints.len() };
        // The person who stands beside it, a step to its left, on the same floor.
        let person = faces.len();
        let (person_at, person_faces) = marks::person();
        let by = [low[0] - 0.55, low[1], (low[2] + high[2]) / 2.];
        let from = at.len() as u32;
        at.extend(person_at.iter().map(|(p, _)| add(*p, by)));
        facing.extend(person_at.iter().map(|(_, n)| *n));
        uv.resize(at.len(), [0.; 2]);
        if !along.is_empty() { along.resize(at.len(), [0.; 4]); }
        if !shade.is_empty() { shade.resize(at.len(), [255; 4]); }
        faces.extend(person_faces.iter().map(|f| f.map(|i| i + from)));
        looks.push(Look { base: [0.20, 0.22, 0.26], rough: 0.85, ..read_look(&Value::Null, None, &mut |_| None) });
        part.resize(faces.len(), NONE);
        look.resize(faces.len(), (looks.len() - 1) as u16);
        let spread = faces.iter().map(|f| {
            let ([a, b, c], [p, q, r]) = (f.map(|i| at[i as usize]), f.map(|i| uv[i as usize]));
            let flat = cross(sub(b, a), sub(c, a));
            let room = dot(flat, flat).sqrt();
            let held = ((q[0] - p[0]) * (r[1] - p[1]) - (r[0] - p[0]) * (q[1] - p[1])).abs();
            if room > 1e-14 { (held / room).sqrt().min(1e6) } else { 0. }
        }).collect();
        static NEXT: AtomicU64 = AtomicU64::new(1);
        Ok(Model { id: NEXT.fetch_add(1, Ordering::Relaxed), at, facing, along, uv, shade, faces, spread, part, look, looks, pictures, parts, rig, shapes, blends, joints, person, numbers, low, high })
    }

    pub fn parts(&self) -> &[Part] {
        &self.parts
    }

    pub fn clips(&self) -> &[Clip] {
        self.rig.as_ref().map_or(&[], |rig| &rig.clips)
    }

    pub fn numbers(&self) -> Numbers {
        self.numbers
    }

    /// The room it takes as it stands: metres, y up.
    pub fn bounds(&self) -> (V3, V3) {
        (self.low, self.high)
    }

    pub fn has_bones(&self) -> bool {
        !self.joints.is_empty()
    }

    /// The names of its bones, each after the one it hangs on.
    pub fn bones(&self) -> impl Iterator<Item = &str> {
        self.joints.iter().map(|joint| joint.name.as_str())
    }

    /// The middle of what a bone carries as the file stands, where an eye off `toward` it sees that:
    /// a hand's is on the hilt or the thumb before its palm. Where the bone is, when it carries nothing.
    pub fn bone(&self, name: &str, toward: V3) -> Option<V3> {
        let bone = self.joints.iter().find(|joint| joint.name == name)?.bone;
        let rig = self.rig.as_ref()?;
        let (mut on, mut start) = (vec![false; self.at.len()], 0);
        for (hangs, end) in &rig.runs {
            for (i, on) in on.iter_mut().enumerate().take(*end).skip(start) {
                *on = match hangs {
                    Hangs::Bone(one) => usize::from(*one) == bone,
                    Hangs::Skin(skin, first) => {
                        let (joints, weights) = (rig.joints[first + i - start], rig.weights[first + i - start]);
                        joints.into_iter().zip(weights).any(|(joint, weight)| weight > 0.5 && rig.skins[usize::from(*skin)].joints.get(usize::from(joint)).is_some_and(|one| usize::from(*one) == bone))
                    }
                };
            }
            start = *end;
        }
        // By area, not by corners: a small round knob has more of them than the door it is on.
        let (mut sum, mut room) = ([0f32; 3], 0f32);
        let carried = || self.faces[..self.person].iter().filter(|face| face.iter().all(|i| on[*i as usize])).map(|face| face.map(|i| self.at[i as usize]));
        for [a, b, c] in carried() {
            let across = cross(sub(b, a), sub(c, a));
            let area = dot(across, across).sqrt();
            if area.is_finite() {
                (sum, room) = (add(sum, mul(add(add(a, b), c), area / 3.)), room + area);
            }
        }
        if room <= 0. {
            return rig.pose(&Clip::still(), 0.).bones.get(bone).map(|bone| bone.by);
        }
        // The middle of a head is in it, nearest to its teeth: out from there to what is seen.
        let middle = mul(sum, 1. / room);
        let met = |[a, b, c]: [V3; 3]| {
            let (ab, ac, off) = (sub(b, a), sub(c, a), sub(middle, a));
            let across = cross(toward, ac);
            let det = dot(ab, across);
            let down = cross(off, ab);
            let (u, v, far) = (dot(off, across) / det, dot(toward, down) / det, dot(ac, down) / det);
            (det.abs() > 1e-14 && u >= 0. && v >= 0. && u + v <= 1. && far > 0.).then_some(far)
        };
        let own = carried().filter_map(met).fold(0., f32::max);
        // What stands well before it is another thing.
        let most = own + (room * 0.5).sqrt() * 0.5;
        let far = self.faces[..self.person].iter().filter_map(|face| met(face.map(|i| self.at[i as usize]))).filter(|far| *far <= most).fold(own, f32::max);
        Some(add(middle, mul(toward, far)))
    }

    /// What it holds in memory.
    pub fn bytes(&self) -> usize {
        self.at.len() * 24 + self.along.len() * 16 + self.uv.len() * 8 + self.shade.len() * 4 + self.faces.len() * 20
            + self.pictures.iter().map(Picture::bytes).sum::<usize>() + self.rig.as_ref().map_or(0, Rig::bytes) + self.shapes.iter().map(|shape| shape.0.len() * 16).sum::<usize>()
    }

    /// The nearest place on it to `point`, as it stands.
    pub fn spot(&self, point: V3) -> Option<Spot> {
        self.spot_on(point, None)
    }

    /// The nearest place to `point` on all of it, or on one part.
    fn spot_on(&self, point: V3, part: Option<usize>) -> Option<Spot> {
        let mut best: Option<(f32, Spot)> = None;
        for (i, face) in self.faces[..self.person].iter().enumerate().filter(|(i, _)| part.is_none_or(|part| usize::from(self.part[*i]) == part)) {
            let [a, b, c] = face.map(|i| self.at[i as usize]);
            let by = nearest(point, a, b, c);
            let off = sub(add(add(mul(a, by[0]), mul(b, by[1])), mul(c, by[2])), point);
            let far = dot(off, off);
            if far.is_finite() && best.as_ref().is_none_or(|(least, _)| far < *least) {
                best = Some((far, Spot { face: i as u32, by }));
            }
        }
        best.map(|(_, spot)| spot)
    }

    /// The middle of a part, on its surface.
    pub fn spot_of(&self, part: usize) -> Option<Spot> {
        let of = self.parts.get(part).filter(|part| part.triangles > 0)?;
        self.spot_on(mul(add(of.low, of.high), 0.5), Some(part))
    }

    pub fn part_of(&self, spot: Spot) -> Option<usize> {
        self.part.get(spot.face as usize).filter(|part| **part != NONE).map(|part| usize::from(*part))
    }

    /// Where a spot is on the model as it stands at no time of any clip.
    pub fn place(&self, spot: Spot) -> V3 {
        on(&self.at, self.faces[spot.face as usize], spot.by)
    }

    /// Puts it as it is at a time of a clip; with none, as the file stands.
    pub(super) fn stand(&self, pose: Option<(usize, f32)>, out: &mut Stand) {
        let many = self.at.len();
        out.at.resize(many, [0.; 3]);
        out.facing.resize(many, [0.; 3]);
        out.along.resize(self.along.len(), [0.; 3]);
        let still = Clip::still();
        let Some((rig, clip, time)) = self.rig.as_ref().and_then(|rig| Some((rig, rig.clips.get(pose?.0)?, pose?.1))) else {
            out.at.copy_from_slice(&self.at);
            out.facing.copy_from_slice(&self.facing);
            out.along.iter_mut().zip(&self.along).for_each(|(to, from)| *to = [from[0], from[1], from[2]]);
            out.joints = self.rig.as_ref().map(|rig| rig.pose(&still, 0.)).map_or(Vec::new(), |pose| self.joints.iter().map(|joint| pose.bones[joint.bone].by).collect());
            return;
        };
        let posed = rig.pose(clip, time);
        out.joints = self.joints.iter().map(|joint| posed.bones[joint.bone].by).collect();
        // The shapes a face is blended between move it before its bones do.
        out.moved.clear();
        for blend in self.blends.iter().filter(|blend| Some(blend.clip) == pose.map(|(clip, _)| clip)) {
            for (i, by) in blend.at(time).enumerate().filter(|(_, by)| by.abs() > 1e-4) {
                if out.moved.is_empty() {
                    out.moved.extend_from_slice(&rig.at);
                }
                for (corner, moves) in &self.shapes[blend.first + i].0 {
                    out.moved[*corner as usize] = add(out.moved[*corner as usize], mul(*moves, by));
                }
            }
        }
        let from = if out.moved.is_empty() { &rig.at } else { &out.moved };
        // The person beside it, whom no bone moves.
        let own = rig.at.len();
        out.at[own..].copy_from_slice(&self.at[own..]);
        out.facing[own..].copy_from_slice(&self.facing[own..]);
        let chunk = own.div_ceil(crate::threads()).max(2048);
        let leaning = !self.along.is_empty();
        let mut leans = out.along.chunks_mut(chunk);
        let jobs: Vec<_> = out.at[..own].chunks_mut(chunk).zip(out.facing[..own].chunks_mut(chunk)).enumerate().map(|(i, (at, facing))| (i, at, facing, leans.next().unwrap_or_default())).collect();
        share(jobs, || (), |_, (part, at, facing, along)| {
            let (first, until) = (part * chunk, part * chunk + at.len());
            let mut start = 0;
            for (hangs, end) in &rig.runs {
                let whole = match hangs { Hangs::Bone(bone) => Some(posed.bones[usize::from(*bone)]), Hangs::Skin(..) => None };
                for i in start.max(first)..(*end).min(until) {
                    let by = whole.unwrap_or_else(|| rig.moved(&posed, *hangs, start, i));
                    at[i - first] = by.point(from[i]);
                    let turn = by.faces().0;
                    facing[i - first] = unit(turn.point(rig.facing[i].map(f32::from)));
                    if leaning {
                        let [x, y, z, _] = self.along[i];
                        along[i - first] = add(add(mul(by.x, x), mul(by.y, y)), mul(by.z, z));
                    }
                }
                start = *end;
            }
        });
    }
}

/// The place `by` says of a triangle.
pub(super) fn on(at: &[V3], face: [u32; 3], by: V3) -> V3 {
    let [a, b, c] = face.map(|i| at[i as usize]);
    add(add(mul(a, by[0]), mul(b, by[1])), mul(c, by[2]))
}

/// The nearest place of a triangle to `p`, by its corners.
fn nearest(p: V3, a: V3, b: V3, c: V3) -> V3 {
    let (ab, ac, ap) = (sub(b, a), sub(c, a), sub(p, a));
    let (d1, d2) = (dot(ab, ap), dot(ac, ap));
    if d1 <= 0. && d2 <= 0. { return [1., 0., 0.]; }
    let bp = sub(p, b);
    let (d3, d4) = (dot(ab, bp), dot(ac, bp));
    if d3 >= 0. && d4 <= d3 { return [0., 1., 0.]; }
    let vc = d1 * d4 - d3 * d2;
    if vc <= 0. && d1 >= 0. && d3 <= 0. { let v = d1 / (d1 - d3); return [1. - v, v, 0.]; }
    let cp = sub(p, c);
    let (d5, d6) = (dot(ab, cp), dot(ac, cp));
    if d6 >= 0. && d5 <= d6 { return [0., 0., 1.]; }
    let vb = d5 * d2 - d1 * d6;
    if vb <= 0. && d2 >= 0. && d6 <= 0. { let w = d2 / (d2 - d6); return [1. - w, 0., w]; }
    let va = d3 * d6 - d5 * d4;
    if va <= 0. && d4 - d3 >= 0. && d5 - d6 >= 0. { let w = (d4 - d3) / ((d4 - d3) + (d5 - d6)); return [0., 1. - w, w]; }
    let all = va + vb + vc;
    if all.abs() < 1e-20 { return [1., 0., 0.]; }
    [va / all, vb / all, vc / all]
}

struct Read {
    at: Vec<V3>,
    facing: Vec<[i16; 3]>,
    faces: Vec<[u32; 3]>,
    uv: Vec<[f32; 2]>,
    along: Vec<[f32; 4]>,
    shade: Vec<[u8; 4]>,
    part: Vec<u16>,
    look: Vec<u16>,
    looks: Vec<Look>,
    pictures: Vec<Picture>,
    parts: Vec<Part>,
    rig: Option<Rig>,
    shapes: Vec<Shape>,
    blends: Vec<Blend>,
    names: Vec<String>,
}

impl Read {
    /// Lets go the corners no triangle has: a file may give each of a figure's surfaces the
    /// corners of all of them.
    fn thinned(&mut self) {
        let mut used = vec![false; self.at.len()];
        self.faces.iter().flatten().for_each(|i| used[*i as usize] = true);
        if used.iter().all(|used| *used) {
            return;
        }
        let mut to = vec![u32::MAX; used.len()];
        to.iter_mut().zip(&used).filter(|(_, used)| **used).enumerate().for_each(|(i, (to, _))| *to = i as u32);
        fn keep<T>(all: &mut Vec<T>, used: &[bool]) {
            if all.len() == used.len() {
                let mut used = used.iter();
                all.retain(|_| *used.next().unwrap_or(&false));
            }
        }
        keep(&mut self.at, &used);
        keep(&mut self.facing, &used);
        keep(&mut self.uv, &used);
        keep(&mut self.along, &used);
        keep(&mut self.shade, &used);
        self.faces.iter_mut().flatten().for_each(|i| *i = to[*i as usize]);
        for shape in &mut self.shapes {
            shape.0.retain_mut(|(corner, _)| { *corner = to[*corner as usize]; *corner != u32::MAX });
        }
        if let Some(rig) = &mut self.rig {
            keep(&mut rig.at, &used);
            keep(&mut rig.facing, &used);
            // What the corners of skins hang on is in a list of its own, run after run.
            let mut skinned = Vec::with_capacity(rig.joints.len());
            let (mut start, mut held, mut kept) = (0, 0, 0);
            for (hangs, end) in &mut rig.runs {
                let here = &used[start..*end];
                if let Hangs::Skin(_, first) = hangs {
                    skinned.resize(*first, false);
                    skinned.extend_from_slice(here);
                    *first = held;
                    held += here.iter().filter(|used| **used).count();
                }
                start = *end;
                kept += here.iter().filter(|used| **used).count();
                *end = kept;
            }
            skinned.resize(rig.joints.len(), false);
            keep(&mut rig.joints, &skinned);
            keep(&mut rig.weights, &skinned);
        }
    }
}

impl Blend {
    /// How much of each shape shows at a time.
    fn at(&self, time: f32) -> impl Iterator<Item = f32> + '_ {
        let next = self.times.partition_point(|t| *t <= time).min(self.times.len() - 1);
        let key = next.saturating_sub(1);
        let share = ((time - self.times[key]) / (self.times[next] - self.times[key]).max(1e-9)).clamp(0., 1.);
        (0..self.count).map(move |i| { let (a, b) = (self.values[key * self.count + i], self.values[next * self.count + i]); a + (b - a) * share })
    }
}

/// How much of a face's shapes each clip shows: the channels `rig` leaves out.
fn blends(glb: &file::Glb, rig: &Option<Rig>, shaped: &HashMap<usize, (usize, usize)>) -> Result<Vec<Blend>, String> {
    let mut out = Vec::new();
    let Some(rig) = rig.as_ref().filter(|_| !shaped.is_empty()) else { return Ok(out) };
    for said in glb.json["animations"].as_array().into_iter().flatten() {
        let Some(clip) = rig.clips.iter().position(|clip| Some(clip.name.as_str()) == said["name"].as_str()) else { continue };
        for channel in said["channels"].as_array().into_iter().flatten().filter(|channel| channel["target"]["path"] == "weights") {
            let mesh = &glb.json["nodes"][channel["target"]["node"].as_u64().unwrap_or(u64::MAX) as usize]["mesh"];
            let Some((first, count)) = mesh.as_u64().and_then(|mesh| shaped.get(&(mesh as usize)).copied()) else { continue };
            let how = &said["samplers"][channel["sampler"].as_u64().unwrap_or(0) as usize];
            let (Some(times), Some(values)) = (glb.numbers(&how["input"], 1)?, glb.numbers(&how["output"], 1)?) else { continue };
            if !times.is_empty() && values.len() == times.len() * count && how["interpolation"] != "CUBICSPLINE" {
                out.push(Blend { clip, first, count, times, values });
            }
        }
    }
    Ok(out)
}

/// The bones of the skins, each after the one it hangs on.
fn joints(rig: Option<&Rig>, names: &[String]) -> Vec<Joint> {
    let Some(rig) = rig else { return Vec::new() };
    let mut of: Vec<usize> = rig.skins.iter().flat_map(|skin| skin.joints.iter().map(|joint| usize::from(*joint))).collect();
    of.sort_unstable();
    of.dedup();
    of.iter().map(|bone| Joint { name: names.get(*bone).cloned().unwrap_or_default(), bone: *bone, parent: rig.bones[*bone].parent.and_then(|up| of.binary_search(&usize::from(up)).ok()) }).collect()
}

fn read_look(json: &Value, at: Option<usize>, picture: &mut dyn FnMut(usize) -> Option<u16>) -> Look {
    let said = at.map_or(&Value::Null, |at| &json["materials"][at]);
    let (more, metal) = (&said["extensions"], &said["pbrMetallicRoughness"]);
    // Older exports say a surface's colour and picture under this name.
    let gloss = &more["KHR_materials_pbrSpecularGlossiness"];
    let number = |value: &Value, or: f32| value.as_f64().map_or(or, |n| n as f32);
    let mut texture = |value: &Value| value["index"].as_u64().and_then(|i| picture(i as usize));
    // A material that says nothing of itself is plain clay, not the white metal the format means.
    let bare = said.is_null() || (metal.is_null() && gloss.is_null());
    let base: [f32; 4] = file::floats(&metal["baseColorFactor"]).or_else(|| file::floats(&gloss["diffuseFactor"])).unwrap_or(if bare { [0.58, 0.59, 0.61, 1.] } else { [1.; 4] });
    let coat = &more["KHR_materials_clearcoat"];
    let through = number(&more["KHR_materials_transmission"]["transmissionFactor"], 0.).clamp(0., 1.);
    let mode = said["alphaMode"].as_str().unwrap_or("OPAQUE");
    let strong = number(&more["KHR_materials_emissive_strength"]["emissiveStrength"], 1.).clamp(0., 1000.);
    let glow: V3 = file::floats(&said["emissiveFactor"]).unwrap_or([0.; 3]);
    let worn = texture(&metal["metallicRoughnessTexture"]);
    Look {
        base: [base[0], base[1], base[2]].map(|n| n.clamp(0., 1.)),
        alpha: base[3].clamp(0., 1.) * (1. - 0.85 * through),
        metal: number(&metal["metallicFactor"], if bare || !gloss.is_null() { 0. } else { 1. }).clamp(0., 1.),
        rough: if gloss.is_null() { number(&metal["roughnessFactor"], if bare { 0.6 } else { 1. }) } else { 1. - number(&gloss["glossinessFactor"], 1.) }.clamp(0., 1.),
        glow: mul(glow.map(|n| n.clamp(0., 1.)), strong),
        coat: number(&coat["clearcoatFactor"], 0.).clamp(0., 1.),
        coat_rough: number(&coat["clearcoatRoughnessFactor"], 0.).clamp(0., 1.),
        soft: file::floats::<3>(&more["KHR_materials_sheen"]["sheenColorFactor"]).unwrap_or([0.; 3]).map(|n| n.clamp(0., 1.)),
        color: texture(&metal["baseColorTexture"]).or_else(|| texture(&gloss["diffuseTexture"])),
        worn,
        shut: texture(&said["occlusionTexture"]),
        bumps: texture(&said["normalTexture"]),
        steep: number(&said["normalTexture"]["scale"], 1.).clamp(-8., 8.),
        glows: texture(&said["emissiveTexture"]),
        open: said["doubleSided"] == true || said.is_null(),
        clear: mode == "BLEND" || through > 0.,
        cut: (mode == "MASK").then(|| number(&said["alphaCutoff"], 0.5)),
    }
}
