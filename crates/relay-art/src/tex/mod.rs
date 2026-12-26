//! Textures by code (docs/ART.md, "Textures"): a finished model is laid out flat ([`uv`]), a
//! detailed one is read onto it ([`bake`]), and layers of paint said in the recipe ([`field`],
//! [`mats`]) become the three pictures a game wants: colour, normal, and occlusion with roughness
//! and metal. No Blender and no painting program.

pub mod again;
pub mod stuff;
pub mod cover;
pub mod nature;
pub mod bake;
pub mod bc;
pub mod check;
pub mod courses;
pub mod field;
pub mod grain;
pub mod leafage;
pub mod hide;
pub mod mats;
pub mod noise;
pub mod orn;
pub mod pack;
pub mod paint;
pub mod planks;
pub mod scan;
pub mod shot;
pub mod rim;
pub mod sewn;
pub mod shelf;
pub mod skin;
pub mod visage;
pub mod tone;
pub mod uv;
pub mod water;
pub mod way;
pub mod words;

use crate::cache::Key;
use crate::finish::Finished;
use crate::recipe::{AssetRecipe, Part, Shape, Solid, Span};
use field::Field;
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use serde_json::{json, Value};
use rayon::prelude::*;
use std::sync::{Arc, Mutex};
use std::time::Instant;

/// A colour in linear light.
pub type Rgb = [f64; 3];

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Paint {
    One(Rgb),
    /// Along the colours, evenly spread, as the field goes from 0 to 1.
    Ramp(Field, Vec<Rgb>),
    /// A real one, scanned ([`scan`]), so many times its true size.
    Scan { of: &'static str, tint: scan::Tint, scale: f64 },
}

/// One coat: what it says nothing of stays as it was under it.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Layer {
    pub color: Option<Paint>,
    pub rough: Option<Field>,
    pub metal: Option<Field>,
    /// Metres it stands out.
    pub height: Option<Field>,
    /// The height under it is brought to the middle of what is so many metres round it, as water lies: 0 for not.
    #[serde(skip_serializing_if = "nought")]
    pub level: f64,
    pub mask: Option<Field>,
    /// How much of the height under it this one hides, 0 to 1: paint fills, dust does not.
    pub fill: f64,
    pub glow: Option<Paint>,
    /// Darkens or tints what is under it rather than hiding it.
    pub multiply: bool,
    /// How much of the material is there at all, 0 to 1: lace, leaves, torn cloth.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub alpha: Option<Field>,
    /// The fine tile that is its last millimetre ([`grain::number`]), and how many times its true size.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub grain: Option<(u8, f64)>,
    /// Which way the hairs of a pile lie, along the part's three ways, as how far they lean the surface with them (1 is half a right
    /// angle): each stroke of a hand over velvet turns another shade from every side. No height says that: a slope ends somewhere.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub lean: Option<Box<[Field; 3]>>,
    /// What the material is besides its paint, for one that is hardly a paint: glass, velvet ([`stuff::KINDS`]).
    #[serde(skip_serializing_if = "Option::is_none")]
    pub like: Option<String>,
}

impl Layer {
    pub fn fields(&self) -> impl Iterator<Item = &Field> {
        fn of(p: &Option<Paint>) -> Option<&Field> {
            match p { Some(Paint::Ramp(f, _)) => Some(f), _ => None }
        }
        [self.rough.as_ref(), self.metal.as_ref(), self.height.as_ref(), self.mask.as_ref(), of(&self.color), of(&self.glow), self.alpha.as_ref()].into_iter().flatten().chain(self.lean.iter().flat_map(|l| l.iter()))
    }

    fn fields_mut(&mut self) -> impl Iterator<Item = &mut Field> {
        let of = [&mut self.color, &mut self.glow].into_iter().filter_map(|p| match p { Some(Paint::Ramp(f, _)) => Some(f), _ => None });
        [&mut self.rough, &mut self.metal, &mut self.height, &mut self.mask, &mut self.alpha].into_iter().flatten().chain(of).chain(self.lean.iter_mut().flat_map(|l| l.iter_mut()))
    }

    /// Painted whole, with no tile to draw its finest part.
    pub fn whole(&mut self) {
        self.grain = None;
        self.fields_mut().for_each(|f| f.patterns(&mut |p| p.fine = false));
    }

    /// Rubbed where `by` says, as its stuff is ([`Field::used`]).
    pub fn used(&mut self, by: &Field) { self.fields_mut().for_each(|f| f.used(by)) }

    fn beside(&mut self, metal: &[u32]) { self.fields_mut().for_each(|f| f.beside(metal)) }
}

fn nought(x: &f64) -> bool {
    *x == 0.
}

#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Mat {
    pub layers: Vec<Layer>,
}

impl Mat {
    /// What colour it is, more or less: that of its first coat.
    pub fn tone(&self) -> Option<Rgb> {
        self.layers.iter().find_map(|l| l.color.as_ref()).map(|c| match c { Paint::One(c) => *c, Paint::Ramp(_, c) => c[c.len() / 2], Paint::Scan { of, tint, .. } => tint.plain(of) })
    }
}

/// Which way green points in the normal map written as a file: down for Unreal, up for Godot.
/// Inside a `.glb` it is always up, as glTF has it; both engines read that right.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, serde::Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Green {
    Unreal,
    Godot,
}

/// Where the pictures go.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, serde::Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Out {
    Glb,
    Png,
    /// Beside it, the normal map in 16 bits a channel.
    Png16,
    Both,
    /// Beside it, packed as a graphics card holds them, with their smaller copies ([`bc`]).
    Dds,
}

impl Out {
    /// In the model's own file.
    pub fn within(self) -> bool {
        matches!(self, Out::Glb | Out::Both)
    }

    /// Whether the normal map is made in 16 bits: packed, it holds more than eight.
    fn deep(self) -> bool {
        matches!(self, Out::Png16 | Out::Dds)
    }

    fn png(&self) -> bool {
        *self == Out::Png
    }
}

/// `a.texture(...)`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Texture {
    pub mats: Vec<(String, Mat)>,
    /// Coats over every material.
    pub over: Vec<Layer>,
    pub size: u32,
    /// No size was said: a sculpted model's is chosen by how much of it there is.
    #[serde(skip)]
    pub auto: bool,
    /// For a draft: no larger than this, unless it is painted whole already.
    #[serde(skip)]
    pub quick: Option<u32>,
    /// It is on a model that is for a quick look: what it asks of the shape is found on smaller pictures.
    #[serde(skip)]
    pub rough: bool,
    /// For a picture so many pixels long that shows all of it: no larger than can be seen there ([`Texture::enough`]).
    #[serde(skip)]
    pub shown: Option<u32>,
    pub margin: u32,
    /// The game's mesh is made without bevels and lumps, which are baked into the normal map.
    pub light: bool,
    /// It was said not to be: the muscles of `human()` are then as fine as its triangles.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub plain: bool,
    /// More to bake from: laid over whatever they touch, not in the game's mesh.
    pub high: Vec<Part>,
    pub cage: Option<f64>,
    /// How many times the usual pixels a metre a material gets.
    pub dense: Vec<(String, f64)>,
    /// Use the UVs the parts have.
    pub keep: bool,
    /// How strong the fine tiles are over it, 1 as they are and 0 for none.
    pub grain: f64,
    pub green: Green,
    pub out: Out,
    pub lightmap: bool,
    /// Materials with pictures and a material of their own, apart from the rest: a head from its body.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub sets: Vec<Set>,
    #[serde(skip)]
    pub span: Span,
}

impl Texture {
    /// The same on small pictures, for a draft that asked for it; none when it is as small as that.
    pub fn small(&self) -> Option<Texture> {
        let most = self.quick?;
        let sets: Vec<Set> = self.sets.iter().map(|s| Set { size: s.size.min(most), margin: s.margin.min(4), ..s.clone() }).collect();
        (self.size > most || self.auto || sets != self.sets).then(|| Texture { size: self.size.min(most), auto: false, quick: None, margin: self.margin.min(4), sets, ..self.clone() })
    }
}

/// Lace a centimetre wide sewn along the edge of a cuff or a lapel is ragged in the pixels a whole coat has: it gets so many times
/// finer ones where nothing is said of it.
const LACED: f64 = 2.2;

impl Texture {
    /// How many times finer than the rest a material is laid.
    fn dense_of(&self, name: &str) -> f64 {
        let laced = || { let p: Vec<&str> = name.split('_').collect(); p.len() > 2 && (p[p.len() - 2] == "laced" || p.len() == 3 && p[1..].iter().all(|c| c.len() == 6 && c.bytes().all(|b| b.is_ascii_hexdigit()))) };
        self.dense.iter().find(|d| d.0 == name).map_or_else(|| if laced() { LACED } else { 1. }, |d| d.1)
    }

    /// The same on the smallest pictures that hold a pixel for each of a picture `shown` long with all of `m` in it; none
    /// where that is no smaller. A pose may be more compact than it stands here, and a turn shows it from nearer: so a quarter more.
    pub fn enough(&self, m: &Mesh, names: &[String]) -> Option<Texture> {
        let (lo, hi) = m.bounds()?;
        let long = (0..3).map(|k| hi[k] - lo[k]).fold(0f32, f32::max) as f64;
        // What is laid finer (an eye, five times) takes room from the rest, which is what must still have its pixel; so must what
        // is laid coarser, if there is enough of it to be seen.
        let (close, seen, mat) = (m.u32s(uv::CLOSE), m.f32s(uv::SEEN), m.u32s("mat"));
        let (mut each, mut all) = (vec![0f64; names.len()], 0f64);
        let times: Vec<f64> = names.iter().map(|n| self.dense_of(n)).collect();
        for f in 0..m.faces() {
            let (a, k) = (m.face_area(f) as f64, mat.map_or(0, |s| s[f] as usize));
            let t = times.get(k).copied().unwrap_or(1.) * close.map_or(1., |c| uv::FINER[(c[f] as usize).min(3)] as f64) * seen.map_or(1., |s| s[f] as f64);
            if let Some(e) = each.get_mut(k) { *e += a }
            all += a * t * t;
        }
        let some: f64 = each.iter().sum::<f64>() / 20.;
        let least = each.iter().zip(&times).filter(|e| *e.0 > some).map(|e| *e.1).fold(1., f64::min);
        let need = self.shown? as f64 * 1.25 / long.max(1e-6) * (all / 0.62).sqrt() / least;
        let most = [1024u32, 2048].into_iter().find(|s| *s as f64 >= need).filter(|_| !self.auto)?;
        Texture { quick: Some(most), shown: None, ..self.clone() }.small()
    }
}

/// Some of a model's materials, painted on a picture of their own.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Set {
    pub name: String,
    pub mats: Vec<String>,
    pub size: u32,
    pub margin: u32,
}

/// A repeating picture: `tex.tile(...)`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Tile {
    pub name: String,
    pub size: u32,
    pub metres: f64,
    pub layers: Vec<Layer>,
    pub green: Green,
    #[serde(skip_serializing_if = "Out::png")]
    pub out: Out,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Serialize, serde::Deserialize)]
pub enum Kind {
    Color,
    /// Green up.
    Normal,
    /// Red occlusion, green roughness, blue metal.
    Orm,
    Glow,
    /// For looking at only: the painted height, black low.
    Height,
    /// For looking at only: how near an edge.
    Edge,
    /// Which fine tile lies where, and how: a quarter of the others' side ([`grain`]).
    Grain,
}

/// The pictures of one model, as PNG files, and what is said of them.
#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct Maps {
    pub size: u32,
    pub material: String,
    pub green: Green,
    pub out: Out,
    pub files: Vec<(Kind, Arc<Vec<u8>>)>,
    #[serde(with = "crate::shelf::as_json")] pub said: Said,
    /// Metres the picture goes across, and how strong the fine tiles are, where it has them.
    pub grain: Option<[f32; 2]>,
    /// The model's other sets, each with its material; they have none here themselves.
    pub others: Vec<Arc<Maps>>,
}

impl Maps {
    /// This set and the others.
    pub fn all(&self) -> impl Iterator<Item = &Maps> {
        std::iter::once(self).chain(self.others.iter().map(|m| &**m))
    }

    /// The set a material is painted with.
    pub fn of(&self, material: &str) -> Option<&Maps> {
        self.all().find(|m| m.material == material)
    }

    pub fn get(&self, k: Kind) -> Option<&Arc<Vec<u8>>> {
        self.files.iter().find(|f| f.0 == k).map(|f| &f.1)
    }

    /// Whether its colour picture says where it is not there.
    pub fn has_holes(&self) -> bool {
        self.get(Kind::Color).is_some_and(|b| b.get(25) == Some(&6))
    }

    pub fn bytes(&self) -> usize {
        self.all().flat_map(|m| &m.files).map(|f| f.1.len()).sum()
    }

    /// The files to write beside a model: their names' ends and bytes, green turned as asked. Godot
    /// reads only green up, so for it nothing is asked.
    pub fn beside(&self, godot: bool) -> Vec<(String, Arc<Vec<u8>>)> {
        let down = self.green == Green::Unreal && !godot;
        self.files.iter().filter_map(|(k, b)| {
            let (end, of) = match k {
                Kind::Color => ("BC", bc::Of::Color),
                Kind::Normal => ("N", bc::Of::Normal),
                Kind::Orm => ("ORM", bc::Of::Data),
                Kind::Glow => ("E", bc::Of::Color),
                // Numbers of tiles: no packing, and no smaller copies.
                Kind::Grain if !godot => return self.grain.map(|[metres, strength]| ("Grain.png".into(), Arc::new(grain::file(b, metres, strength)))),
                Kind::Height | Kind::Edge | Kind::Grain => return None,
            };
            if self.out == Out::Dds {
                let mut px = paint::fine_pixels(b);
                if *k == Kind::Normal && down {
                    px.iter_mut().for_each(|p| p[1] = 255. - p[1]);
                }
                return Some((format!("{end}.dds"), Arc::new(bc::dds(px, self.size as usize, of))));
            }
            Some((format!("{end}.png"), if *k == Kind::Normal && down { Arc::new(paint::green_down(b)) } else { b.clone() }))
        }).collect()
    }
}

/// What an agent is told of a texture.
#[derive(Debug, Clone, Default, Serialize, serde::Deserialize)]
#[serde(default)]
pub struct Said {
    pub size: u32,
    pub pieces: usize,
    /// Share of the picture that is on the model.
    pub coverage: f32,
    pub stretch: f32,
    pub worst_stretch: f32,
    pub px_per_m: f32,
    #[serde(skip_serializing_if = "none")]
    pub overlaps: usize,
    /// Share of the picture's pixels whose ray found nothing of the detailed model.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub missed: Option<f32>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub cage: Option<f32>,
    /// Pieces, corners outside the picture, and materials with no paint.
    #[serde(skip_serializing_if = "none")]
    pub outside: usize,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub unpainted: Vec<String>,
    /// The colour's middle, 0 to 1 as seen.
    pub mean: f32,
    /// Shares of it that are black, and white.
    pub dark: f32,
    pub light: f32,
    /// What the pictures take on a graphics card, packed as engines pack them, with their smaller copies.
    pub memory_mb: f32,
    pub uv_ms: f32,
    pub bake_ms: f32,
    pub paint_ms: f32,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub notes: Vec<String>,
}

fn none(n: &usize) -> bool {
    *n == 0
}

/// What was found out of a model before any paint: a change of colour alone starts from here.
pub struct Baked {
    pub layout: uv::Layout,
    pub tangent: Vec<[f32; 4]>,
    pub faces: Vec<u32>,
    /// How far off the detailed model was looked for, when there is one.
    pub cage: Option<f32>,
    pub hits: Vec<bake::Under>,
    pub missed: f32,
    probes: Mutex<field::Probes>,
}

/// What of it lies on the disk: without the detailed mesh, which its faces are of, and with no more of its pixels than are on the model.
#[derive(serde::Serialize, serde::Deserialize)]
struct Lain {
    layout: uv::Layout,
    tangent: Vec<[f32; 4]>,
    faces: Vec<u32>,
    hits: Option<Vec<bake::Under>>,
    missed: f32,
    cage: Option<f32>,
}

impl Baked {
    fn lain(&self) -> Lain {
        let hits = self.cage.map(|_| self.hits.iter().zip(&self.faces).filter(|x| *x.1 != u32::MAX).map(|x| *x.0).collect());
        Lain { layout: self.layout.clone(), tangent: self.tangent.clone(), faces: self.faces.clone(), hits, missed: self.missed, cage: self.cage }
    }

    fn of(l: Lain) -> Option<Baked> {
        let mut some = l.hits.iter().flatten();
        let hits = if l.hits.is_some() { l.faces.iter().map(|f| if *f == u32::MAX { Some(bake::MISS) } else { some.next().copied() }).collect::<Option<Vec<_>>>()? } else { Vec::new() };
        Some(Baked { layout: l.layout, tangent: l.tangent, faces: l.faces, cage: l.cage, hits, missed: l.missed, probes: Mutex::default() })
    }

    fn bytes(&self) -> usize {
        self.faces.len() * 4 + self.hits.len() * std::mem::size_of::<bake::Under>() + self.layout.uv.len() * 36 + self.faces.len() * 4
    }
}

/// The last few bakes, by the shapes they were made from; and the noise their last paintings
/// worked out (`field::Worked`), by bake and pattern, in a budget of its own: losing some costs
/// only the time to work it out again, never a bake. And the last paintings, for the next to start from; and the last detailed model.
pub struct Kept(Mutex<crate::cache::Lru<Baked>>, Mutex<crate::cache::Lru<field::Worked>>, Mutex<crate::cache::Lru<again::Painted>>, Mutex<crate::cache::Lru<bake::High>>);

impl Default for Kept {
    fn default() -> Kept {
        // 384 MB holds every pattern of three 2048 px models (textures.star); RELAY_ART_NOISE_MB sets it.
        let noise = std::env::var("RELAY_ART_NOISE_MB").ok().and_then(|v| v.parse::<usize>().ok()).unwrap_or(384);
        Kept(Mutex::new(crate::cache::Lru::new(300 << 20)), Mutex::new(crate::cache::Lru::new(noise << 20)), Mutex::new(crate::cache::Lru::new(320 << 20)), Mutex::new(crate::cache::Lru::new(1)))
    }
}

/// The same asset with nothing on it a normal map can show: no bevels, no smoothing, no lumps.
pub fn lighter(asset: &AssetRecipe) -> AssetRecipe {
    let mut a = asset.clone();
    a.parts.iter_mut().for_each(|p| p.shape = plainer(&p.shape));
    a
}

pub fn plainer(s: &Shape) -> Shape {
    match s {
        Shape::Box { size, .. } => Shape::Box { size: *size, bev: 0., seg: 1 },
        Shape::Sheet { outer, holes, t, seg, .. } => Shape::Sheet { outer: outer.clone(), holes: holes.clone(), t: *t, bev: 0., seg: *seg },
        Shape::Solid(s) => match &**s {
            Solid::Bevel { of, .. } | Solid::Rough { of, .. } | Solid::Dense { of, .. } => plainer(of),
            Solid::Moved { of, xf } => Shape::Solid(Box::new(Solid::Moved { of: plainer(of), xf: *xf })),
            Solid::Mix { of, how, with } => Shape::Solid(Box::new(Solid::Mix { of: plainer(of), how: how.clone(), with: with.iter().map(plainer).collect() })),
            Solid::Warp { of, how, amount, axis, from, to } => Shape::Solid(Box::new(Solid::Warp { of: match of { Shape::Solid(d) if matches!(**d, Solid::Dense { .. }) => of.clone(), _ => plainer(of) }, how: how.clone(), amount: *amount, axis: *axis, from: *from, to: *to })),
            _ => Shape::Solid(s.clone()),
        },
        _ => s.clone(),
    }
}

fn hash_mesh(h: &mut blake3::Hasher, m: &Mesh) {
    fn bytes<const N: usize>(h: &mut blake3::Hasher, v: impl Iterator<Item = [u8; N]>) {
        let mut buf = Vec::with_capacity(1 << 16);
        for b in v {
            buf.extend_from_slice(&b);
            if buf.len() >= (1 << 16) - 64 {
                h.update(&buf);
                buf.clear();
            }
        }
        h.update(&buf);
    }
    bytes(h, m.positions.iter().flatten().map(|x| x.to_le_bytes()));
    bytes(h, m.corner_verts.iter().map(|x| x.to_le_bytes()));
    bytes(h, m.v3s("normal").into_iter().flatten().flatten().map(|x| x.to_le_bytes()));
    bytes(h, m.v2s("uv").into_iter().flatten().flatten().map(|x| x.to_le_bytes()));
    bytes(h, m.v3s(crate::ornament::STRIP).into_iter().flatten().flatten().map(|x| x.to_le_bytes()));
    for l in ["mat", "part", uv::CLOSE] {
        bytes(h, m.u32s(l).into_iter().flatten().map(|x| x.to_le_bytes()));
        h.update(&[7]);
    }
    bytes(h, m.f32s(uv::SEEN).into_iter().flatten().map(|x| x.to_le_bytes()));
    // The detailed mesh is kept with its marks on it.
    for l in m.layers.iter().filter(|l| l.name.starts_with("mark:")) {
        h.update(l.name.as_bytes());
        bytes(h, m.f32s(&l.name).into_iter().flatten().map(|x| x.to_le_bytes()));
    }
}

fn ms(t: Instant) -> f32 {
    (t.elapsed().as_secs_f32() * 1e4).round() / 10.
}

impl Maps {
    /// Puts the pictures in a `.glb`: its material, whole, with what it points at added to the
    /// buffer. `at`: how many images the file has already.
    pub(crate) fn put(&self, buf: &mut crate::gltf::Buf, at: usize) -> (Value, Vec<Value>) {
        let mut mat = crate::gltf::plain_material(&self.material);
        let mut images = Vec::new();
        if !self.out.within() {
            return (mat, images);
        }
        let mut image = |k: Kind, end: &str| -> Option<Value> {
            let bytes = self.get(k)?;
            images.push(json!({"mimeType": "image/png", "name": format!("T_{}_{end}", bare(&self.material)), "bufferView": buf.push(bytes, None)}));
            Some(json!({"index": at + images.len() - 1}))
        };
        let (color, normal, orm) = (image(Kind::Color, "BC"), image(Kind::Normal, "N"), image(Kind::Orm, "ORM"));
        mat["pbrMetallicRoughness"] = json!({"baseColorTexture": color, "metallicRoughnessTexture": orm.clone()});
        mat["normalTexture"] = json!(normal);
        mat["occlusionTexture"] = json!(orm);
        if let Some(glow) = image(Kind::Glow, "E") {
            mat["emissiveTexture"] = glow;
            mat["emissiveFactor"] = json!([1., 1., 1.]);
        }
        if self.has_holes() {
            (mat["alphaMode"], mat["doubleSided"]) = (json!("MASK"), json!(true));
        }
        // No part of a glTF material: other tools pass over it.
        if let Some(([metres, strength], p)) = self.grain.zip(image(Kind::Grain, "Grain")) {
            mat["extras"]["relay_grain"] = grain::words(metres, strength);
            mat["extras"]["relay_grain"]["texture"] = p["index"].clone();
        }
        (mat, images)
    }
}

/// `SM_Axe` is painted with `M_Axe`.
pub fn bare(name: &str) -> &str {
    name.split_once('_').filter(|(p, _)| matches!(*p, "SM" | "SK" | "S" | "M")).map_or(name, |(_, n)| n)
}

/// The detailed model a game's one is painted from, made ready once however many sets ask for it.
struct Detail<'a> {
    from: High<'a>,
    /// The parts that are the game's own come first, so many of them.
    own: u32,
    ready: Option<Arc<bake::High>>,
}

/// The detailed model and its material names, or what makes it when it is needed: not for pictures that are kept.
pub enum High<'a> {
    Made(Mesh, Vec<String>),
    /// By all it is made from.
    Later(crate::cache::Key, &'a mut dyn FnMut() -> Result<(Mesh, Vec<String>), String>),
}

/// The paint of a picture; and what makes it with all that is found on the mesh, when it is needed, if `t` has that by name alone.
pub struct Paints<'a> {
    pub t: &'a Texture,
    pub real: Option<&'a mut dyn FnMut() -> Result<Texture, String>>,
}

impl Detail<'_> {
    fn key(&self) -> crate::cache::Key {
        match &self.from {
            High::Later(k, _) => *k,
            High::Made(m, names) => { let mut h = blake3::Hasher::new(); h.update(names.join("\n").as_bytes()); shelf::hash(&mut h, m); *h.finalize().as_bytes() }
        }
    }

    fn made(&mut self) -> Result<(&Mesh, &Vec<String>), String> {
        if let High::Later(_, make) = &mut self.from { let (m, n) = make()?; self.from = High::Made(m, n) }
        let High::Made(m, n) = &self.from else { unreachable!("just made") };
        Ok((m, n))
    }
}

/// One set laid out, baked and painted: which faces are its, and what goes on their corners.
struct Laid {
    on: Vec<bool>,
    uv: Vec<[f32; 2]>,
    tangent: Vec<[f32; 4]>,
    maps: Maps,
}

/// Bytes a pixel takes while it is painted: its face, its hit and heights, what was worked out of patterns, and its four pictures.
const PIXEL: usize = 80;
/// Sets that take more than this together are painted one after the other.
const LARGE: usize = 1 << 30;

/// Lays `f` out, bakes `high` onto it and paints it. `high`: the detailed mesh with the same parts
/// first (`own` of them) and its material names; `f.mats` must be the first of those. `shade`: how
/// far off a thing still darkens a place, in metres.
pub fn apply(f: &mut Finished, high: Option<(Mesh, Vec<String>)>, own: u32, t: &Texture, shade: f64, kept: &Kept) -> Result<(), String> {
    applied(f, high.map(|(m, n)| High::Made(m, n)), own, Paints { t, real: None }, shade, kept)
}

/// [`apply`], with a detailed mesh that may not be made yet.
pub fn applied(f: &mut Finished, high: Option<High>, own: u32, Paints { t, real }: Paints, shade: f64, kept: &Kept) -> Result<(), String> {
    let mut detail = high.map(|from| Detail { from, own, ready: None });
    // Which set each material of the model is in: 0 for the model's own, then those with a name.
    let whose: Vec<Option<usize>> = f.mats.iter().map(|n| t.sets.iter().position(|s| s.mats.contains(n)).map(|i| i + 1).or_else(|| t.mats.iter().any(|m| m.0 == *n).then_some(0))).collect();
    let slot = f.mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; f.mesh.faces()]);
    let worn: Vec<bool> = (0..=t.sets.len()).map(|k| slot.iter().any(|s| whose.get(*s as usize) == Some(&Some(k)))).collect();
    if !worn.contains(&true) {
        return Err(format!("texture() paints {}, and no part of {} is of those: its materials are {}", t.mats.iter().map(|m| m.0.as_str()).collect::<Vec<_>>().join(", "), f.name, f.mats.join(", ")));
    }
    if let Some((_, s)) = worn[1..].iter().zip(&t.sets).find(|(w, _)| !**w) {
        return Err(format!("texture() set {:?} is of {}, and no part of {} is of those: its materials are {}", s.name, s.mats.join(", "), f.name, f.mats.join(", ")));
    }
    // The model's own material first, so the biggest draw comes first.
    let ask = |k: usize, t: &Texture| {
        let on: Vec<bool> = slot.iter().map(|s| whose.get(*s as usize) == Some(&Some(k))).collect();
        let (name, size, margin) = match k { 0 => (format!("M_{}", bare(&f.name)), t.size, t.margin), k => { let s = &t.sets[k - 1]; (format!("M_{}_{}", bare(&f.name), s.name), s.size, s.margin) } };
        (on, name, Texture { size, margin, ..t.clone() })
    };
    // All at once, but for those of a detailed model: they take turns with it.
    let sets: Vec<usize> = (0..worn.len()).filter(|k| worn[*k]).collect();
    let from = detail.as_ref().filter(|_| shelf::on()).map(|d| (d.key(), d.own));
    let mut done: Vec<(usize, Option<Key>, Option<Laid>)> = sets.into_par_iter().map(|k| {
        let (on, name, t) = ask(k, t);
        let key = shelf::on().then(|| shelf::of(f, from, &slot, &on, &t, shade));
        let there = key.as_ref().and_then(|k| shelf::read(k, &t, f.mesh.corners())).map(|p| Laid { on, uv: p.uv, tangent: p.tangent, maps: Maps { material: name, ..p.maps } });
        (k, key, there)
    }).collect();
    if done.iter().any(|d| d.2.is_none()) {
        // What painting them takes: one at a time where all at once would be too much, and after another call's where both would.
        let takes: Vec<usize> = done.iter().filter(|d| d.2.is_none()).map(|d| { let s = ask(d.0, t).2.size as usize; s * s * PIXEL }).collect();
        let (all, one_by_one) = (takes.iter().sum::<usize>(), detail.is_some() || takes.iter().sum::<usize>() > LARGE);
        let most = if one_by_one { takes.iter().copied().max().unwrap_or(0) } else { all };
        let _turn = crate::mem::turn(most);
        crate::mem::make_room(most / 2 * 3);
        let real = real.map(|r| r()).transpose()?;
        let t = real.as_ref().unwrap_or(t);
        let one = |(k, key, there): (usize, Option<Key>, Option<Laid>), detail: &mut Option<Detail>| -> Result<_, String> {
            if there.is_some() { return Ok((k, key, there)) }
            let (on, name, t) = ask(k, t);
            let mut one = lay(f, detail, &slot, on, &t, shade, kept)?;
            if let Some(k) = &key { shelf::write(k, &one.uv, &one.tangent, &one.maps) }
            one.maps.material = name;
            Ok((k, key, Some(one)))
        };
        done = if one_by_one { done.into_iter().map(|d| one(d, &mut detail)).collect::<Result<_, _>>()? } else { done.into_par_iter().map(|d| one(d, &mut None)).collect::<Result<_, _>>()? };
    }
    let mut done: Vec<(usize, Laid)> = done.into_iter().filter_map(|(k, _, l)| Some((k, l?))).collect();
    done[0].1.maps.said.unpainted = f.mats.iter().zip(&whose).filter(|p| p.1.is_none()).map(|p| p.0.clone()).collect();
    for note in done.iter_mut().flat_map(|d| &mut d.1.maps.said.notes).filter(|n| n.contains('\u{2}')) {
        f.mats.iter().enumerate().for_each(|(i, m)| *note = note.replace(&stands(i), m));
        // What the fine make alone is of has no name here.
        while let Some((a, b)) = note.find('\u{2}').and_then(|a| Some((a, a + 1 + note[a + 1..].find('\u{2}')?))) { note.replace_range(a..=b, "its high=") }
    }
    let mut mats: Vec<String> = done.iter().map(|d| d.1.maps.material.clone()).collect();
    let to: Vec<u32> = f.mats.iter().zip(&whose).map(|(n, w)| match w {
        Some(k) => done.iter().position(|d| d.0 == *k).unwrap_or(0) as u32,
        None => { mats.push(n.clone()); mats.len() as u32 - 1 }
    }).collect();
    f.mats = mats;
    let m = &mut f.mesh;
    m.set_layer("mat", Domain::Face, Data::U32(Arc::new(slot.iter().map(|s| to.get(*s as usize).copied().unwrap_or(0)).collect())));
    if t.lightmap {
        let all = vec![true; m.faces()];
        let second = uv::unwrap(m, &all, uv::Ask { size: 256, margin: 2 }, &vec![1.; m.faces()]);
        m.set_layer("uv2", Domain::Corner, Data::V2(Arc::new(second.uv)));
    }
    let mut uv = m.v2s("uv").map(<[[f32; 2]]>::to_vec).unwrap_or_else(|| vec![[0.; 2]; m.corners()]);
    let mut tangent = done[0].1.tangent.clone();
    for (_, one) in &done {
        for c in (0..m.corners()).filter(|c| one.on[c / 3]) {
            (uv[c], tangent[c]) = (one.uv[c], one.tangent[c]);
        }
    }
    m.set_layer("tangent", Domain::Corner, Data::V3(Arc::new(tangent.iter().map(|t| [t[0], t[1], t[2]]).collect())));
    m.set_layer("tangent_w", Domain::Corner, Data::F32(Arc::new(tangent.iter().map(|t| t[3]).collect())));
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    let mut maps = done.into_iter().map(|d| d.1.maps);
    let first = maps.next().expect("some set is worn");
    f.maps = Some(Arc::new(Maps { others: maps.map(Arc::new).collect(), ..first }));
    Ok(())
}

/// A texture with its size chosen for a model seen close: 1,000 pixels a metre for a block of stone, more for what is held.
pub fn sized(t: &Texture, m: &Mesh) -> Texture {
    let area: f64 = (0..m.faces()).map(|f| m.face_area(f) as f64).sum();
    let dense = 1000. * (2.4 / area.max(1e-6)).powf(0.36).clamp(0.8, 5.);
    let side = (area * dense * dense / 0.62).sqrt();
    let size = [1024u32, 2048].into_iter().find(|s| side < *s as f64 * 1.1).unwrap_or(4096);
    Texture { size, margin: if t.margin == (t.size / 256).max(2) { (size / 256).max(2) } else { t.margin }, sets: t.sets.clone(), ..t.clone() }
}

/// Stands for the name of a material in what is said of a painting.
fn stands(slot: usize) -> String { format!("\u{2}{slot}\u{2}") }

/// The faces `on` of a model laid out, baked and painted on one picture of the size `t` says.
fn lay(f: &Finished, detail: &mut Option<Detail>, slot: &[u32], on: Vec<bool>, t: &Texture, shade: f64, kept: &Kept) -> Result<Laid, String> {
    let _now = crate::jobs::doing(|| format!("paints {} at {} px", f.name, t.size));
    let mut clock = crate::now::clock("paint");
    let start = Instant::now();
    let names = match detail { Some(d) => d.made()?.1.clone(), None => f.mats.clone() };
    // What this picture is of: no rays and no patterns for the paint of what is in another set. A
    // detailed model may show any of its own through.
    let mut here = vec![detail.is_some(); names.len()];
    on.iter().zip(slot).filter(|x| *x.0).for_each(|(_, s)| if let Some(h) = here.get_mut(*s as usize) { *h = true });
    let painted: Vec<&(String, Mat)> = t.mats.iter().filter(|(n, _)| names.iter().zip(&here).any(|(x, h)| *h && x == n)).collect();
    // Which of them are metal, for what lies beside it: wood goes dark round iron.
    let metal: Vec<u32> = names.iter().enumerate().filter(|(i, n)| here[*i] && painted.iter().any(|(m, l)| m == *n && matches!(l.layers.first().and_then(|l| l.metal.as_ref()), Some(Field::Num(x)) if *x > 0.9))).map(|(i, _)| i as u32).collect();
    let told: Vec<(String, Mat)> = painted.iter().map(|m| { let mut m = (*m).clone(); m.1.layers.iter_mut().for_each(|l| l.beside(&metal)); m }).collect();
    let painted: Vec<&(String, Mat)> = told.iter().collect();
    let mat_of = |n: &str| painted.iter().find(|m| m.0 == n).map(|m| &m.1);
    let mut h = blake3::Hasher::new();
    // Nothing of it goes by what its materials are called, but how dense each is.
    let dense: Vec<f32> = names.iter().map(|n| t.dense_of(n) as f32).collect();
    h.update(serde_json::to_string(&(&t.size, &t.margin, &t.cage, &dense, &t.keep)).unwrap_or_default().as_bytes());
    if t.rough { h.update(b"rough"); }
    h.update(&on.iter().map(|b| *b as u8).collect::<Vec<_>>());
    hash_mesh(&mut h, &f.mesh);
    if let Some(d) = detail {
        h.update(b"high").update(&d.own.to_le_bytes());
        hash_mesh(&mut h, d.made()?.0);
    }
    let key = *h.finalize().as_bytes();
    clock.at("the detailed mesh, keys");
    let found = kept.0.lock().unwrap_or_else(|e| e.into_inner()).get(&key);
    let (mut uv_ms, mut bake_ms) = (0., 0.);
    let baked = match found {
        Some(b) => b,
        None => 'baked: {
            let had = shelf::disk().and_then(|d| crate::shelf::thing::<Lain>(&d, "baked", &key)).filter(|l| l.hits.is_some() == detail.is_some());
            if let Some(l) = had {
                clock.at("layout and hits read");
                if let Some(b) = Baked::of(l) {
                    let b = Arc::new(b);
                    kept.0.lock().unwrap_or_else(|e| e.into_inner()).put(key, b.clone(), b.bytes());
                    break 'baked b;
                }
            }
            // A lock's keyhole on a chest is looked at from as near as any of it, and has a hundredth of the picture: what there is little of is
            // laid finer, which costs the rest next to nothing. Where the recipe says how fine anything is, it said all of it.
            let mut dense = dense;
            if t.dense.is_empty() && !t.rough && names.len() > 1 {
                let mut each = vec![0f32; names.len()];
                for (i, s) in slot.iter().enumerate().filter(|(i, _)| on.get(*i) == Some(&true)) { if let Some(e) = each.get_mut(*s as usize) { *e += f.mesh.face_area(i) } }
                let all: f32 = each.iter().sum();
                dense.iter_mut().zip(&each).for_each(|(d, e)| *d *= if *e < all * 0.015 { 1.9 } else if *e < all * 0.05 { 1.5 } else { 1. });
            }
            let dense: Vec<f32> = slot.iter().map(|s| dense.get(*s as usize).copied().unwrap_or(1.)).collect();
            let mut layout = if t.keep { uv::kept(&f.mesh, &on, t.size)? } else if t.rough {
                // Its pieces are put on a coarser square, which wastes a little of it.
                let mut l = uv::unwrap(&f.mesh, &on, uv::Ask { size: 256, margin: 1 }, &dense);
                l.said.density *= t.size as f32 / 256.;
                l
            } else { uv::unwrap(&f.mesh, &on, uv::Ask { size: t.size, margin: t.margin }, &dense) };
            let tangent = bake::tangents(&f.mesh, &layout.uv);
            uv_ms = ms(start);
            clock.at("layout");
            let at = Instant::now();
            let (faces, twice) = bake::raster(&layout, t.size as usize, 2);
            layout.said.overlaps = twice;
            let high = match detail {
                Some(d) => {
                    if d.ready.is_none() { d.ready = Some(Arc::new(bake::High::new(d.made()?.0.clone(), d.own, &f.mesh, t.cage.map(|c| c as f32)))) }
                    d.ready.clone()
                }
                None => None,
            };
            clock.at("the detailed mesh made ready");
            let (hits, missed) = match &high {
                Some(h) => bake::under(&bake::Model::new(&f.mesh, &layout, &tangent), h, &faces, t.size as usize),
                None => (Vec::new(), 0.),
            };
            bake_ms = ms(at);
            clock.at("hits");
            let b = Arc::new(Baked { layout, tangent, faces, cage: high.as_ref().map(|h| h.cage), hits, missed, probes: Mutex::default() });
            kept.0.lock().unwrap_or_else(|e| e.into_inner()).put(key, b.clone(), b.bytes());
            if let Some(d) = shelf::disk().filter(|_| crate::shelf::long(start)) {
                let b = b.clone();
                crate::shelf::later(move || crate::shelf::put_thing(&d, "baked", &key, &b.lain()));
            }
            b
        }
    };
    // It is as large as all the rest: kept for the last model alone, and made ready again for another.
    let high = match detail {
        Some(d) => {
            if d.ready.is_none() { d.ready = kept.3.lock().unwrap_or_else(|e| e.into_inner()).get(&key) }
            if d.ready.is_none() { d.ready = Some(Arc::new(bake::High::new(d.made()?.0.clone(), d.own, &f.mesh, baked.cage))) }
            if let Some(h) = &d.ready { kept.3.lock().unwrap_or_else(|e| e.into_inner()).put(key, h.clone(), h.bytes()) }
            d.ready.clone()
        }
        None => None,
    };
    let model = bake::Model::new(&f.mesh, &baked.layout, &baked.tangent);
    // What the paint asks of the shape, and how much sky each place sees, for the red of ORM.
    let shade = Field::Ao(shade);
    let mut wanted = vec![shade.clone()];
    let layers = painted.iter().flat_map(|m| &m.1.layers).chain(&t.over);
    for l in layers {
        for x in l.fields() {
            x.each(&mut |x| if matches!(x, Field::Ao(_) | Field::Edge(_) | Field::Cavity(_) | Field::Thin(_) | Field::Proud(_) | Field::Beside { .. }) && !matches!(x, Field::Beside { of, .. } if of.is_empty()) && !wanted.contains(x) { wanted.push(x.clone()) });
        }
    }
    let at = Instant::now();
    let have = std::mem::take(&mut *baked.probes.lock().unwrap_or_else(|e| e.into_inner()));
    let mut have = have;
    // Each on the disk by itself: another paint may ask for one more, or for less.
    let probe_key = |f: &Field| *blake3::Hasher::new().update(&key).update(serde_json::to_string(f).unwrap_or_default().as_bytes()).finalize().as_bytes();
    if let Some(d) = shelf::disk() {
        let more: Vec<_> = wanted.par_iter().filter(|w| !have.iter().any(|(f, _)| f == *w)).filter_map(|w| Some((w.clone(), crate::shelf::thing::<field::Small>(&d, "probes", &probe_key(w))?))).collect();
        have.extend(more);
    }
    let missing: Vec<Field> = wanted.iter().filter(|w| !have.iter().any(|(f, _)| f == *w)).cloned().collect();
    let mut probes = have;
    let new = bake::probes(&model, high.as_deref(), &missing, match t.size { _ if t.rough => 256, 4096 => 1536, n => (n as usize / 2).max(256) });
    if let Some(d) = shelf::disk().filter(|_| crate::shelf::long(at)) {
        let new = new.iter().map(|(f, s)| (probe_key(f), s.clone())).collect::<Vec<_>>();
        crate::shelf::later(move || new.iter().for_each(|(k, s)| crate::shelf::put_thing(&d, "probes", k, s)));
    }
    probes.extend(new);
    probes.retain(|(f, _)| wanted.contains(f));
    bake_ms += ms(at);
    clock.at("probes");
    // The patterns this painting runs, with what an earlier one worked out of them on this bake.
    let noise_key = |p: &field::Pattern| *blake3::Hasher::new().update(&key).update(serde_json::to_string(p).unwrap_or_default().as_bytes()).finalize().as_bytes();
    // Each is a number a pixel: of a 4096 px picture only the first ten are kept, or they would take more than all else.
    let most = (640 << 20).min(crate::mem::left().unwrap_or(usize::MAX) / 6) / (t.size as usize * t.size as usize * 4).max(1);
    let mut worked: Vec<(field::Pattern, Arc<field::Worked>)> = Vec::new();
    {
        let mut noise = kept.1.lock().unwrap_or_else(|e| e.into_inner());
        for l in painted.iter().flat_map(|m| &m.1.layers).chain(&t.over) {
            for x in l.fields() {
                x.each(&mut |x| {
                    if let Field::Noise(p) = x {
                        if worked.len() < most && !worked.iter().any(|(q, _)| q == p) {
                            let w = noise.get(&noise_key(p)).unwrap_or_else(|| Arc::new(field::Worked::new(t.size as usize)));
                            worked.push((p.clone(), w));
                        }
                    }
                });
            }
        }
    }
    let at = Instant::now();
    let last = kept.2.lock().unwrap_or_else(|e| e.into_inner()).get(&key).or_else(|| again::Painted::read(&shelf::disk()?, &key, &baked.faces).map(Arc::new));
    clock.at("the last painting");
    let ask = paint::Ask {
        model: &model,
        high: high.as_deref(),
        faces: &baked.faces,
        hits: &baked.hits,
        side: t.size as usize,
        margin: t.margin.max(4) as usize,
        // What is said of them is kept with the pictures, which go by no names: they are put in where it is read.
        names: (0..names.len()).map(stands).collect(),
        layers: names.iter().map(|n| mat_of(n).map(|m| m.layers.iter().collect())).collect(),
        over: t.over.iter().collect(),
        shade: Some(shade),
        tile: None,
        deep: t.out.deep(),
        worked,
        grain: (t.grain > 0.).then_some(baked.layout.said.density),
        last,
    };
    let done = paint::paint(&ask, probes);
    clock.at("the paint itself");
    if let Some(p) = done.painted {
        let bytes = p.bytes();
        let p = Arc::new(p);
        kept.2.lock().unwrap_or_else(|e| e.into_inner()).put(key, p.clone(), bytes);
        if let Some(d) = shelf::disk().filter(|_| crate::shelf::long(at)) { crate::shelf::later(move || p.write(&d, &key)) }
    }
    *baked.probes.lock().unwrap_or_else(|e| e.into_inner()) = done.probes;
    {
        let mut noise = kept.1.lock().unwrap_or_else(|e| e.into_inner());
        for (p, w) in ask.worked {
            let bytes = w.bytes();
            noise.put(noise_key(&p), w, bytes);
        }
    }
    let s = &baked.layout.said;
    let said = Said {
        size: t.size,
        pieces: s.pieces,
        coverage: round(s.coverage, 1e3),
        stretch: round(s.stretch, 1e3),
        worst_stretch: round(s.worst, 1e3),
        px_per_m: s.density.round(),
        overlaps: s.overlaps,
        missed: high.is_some().then(|| round(baked.missed, 1e4)),
        cage: high.as_ref().map(|h| round(h.cage, 1e5)),
        outside: baked.layout.uv.iter().zip(baked.layout.piece.iter().flat_map(|p| [*p; 3])).filter(|(u, p)| *p != u32::MAX && u.iter().any(|x| !(-1e-4..=1.0001).contains(x))).count(),
        unpainted: Vec::new(),
        mean: round(done.mean, 1e3),
        dark: round(done.dark, 1e3),
        light: round(done.light, 1e3),
        memory_mb: memory(t.size, done.files.iter().filter(|f| matches!(f.0, Kind::Color | Kind::Normal | Kind::Orm | Kind::Glow)).count(), done.files.iter().any(|f| f.0 == Kind::Grain)),
        uv_ms,
        bake_ms: round(bake_ms, 10.),
        paint_ms: ms(at),
        notes: done.notes,
    };
    let grain = done.files.iter().any(|f| f.0 == Kind::Grain).then(|| [t.size as f32 / baked.layout.said.density.max(1e-6), t.grain as f32]);
    let maps = Maps { size: t.size, material: String::new(), green: t.green, out: t.out, files: done.files, said, grain, others: Vec::new() };
    Ok(Laid { on, uv: baked.layout.uv.clone(), tangent: baked.tangent.clone(), maps })
}

/// Megabytes on the card: a byte a pixel each (BC7 and BC5), and a third more for the smaller copies. The picture that
/// says which fine tile lies where has a quarter of the side, four bytes a pixel and no copies.
fn memory(size: u32, maps: usize, grain: bool) -> f32 {
    round((size as f32).powi(2) * (maps as f32 * 4. / 3. + if grain { 0.25 } else { 0. }) / (1 << 20) as f32, 10.)
}

fn round(x: f32, by: f32) -> f32 {
    (x * by).round() / by
}

/// The patterns both the heights and the colours of some coats ask for: worth keeping from the one to the other.
fn twice(layers: &[Layer]) -> Vec<field::Pattern> {
    let of = |fields: Vec<&Field>| { let mut out: Vec<field::Pattern> = Vec::new(); fields.iter().for_each(|f| f.each(&mut |x| if let Field::Noise(p) = x { if !out.contains(p) { out.push(p.clone()) } })); out };
    let tall = of(layers.iter().filter(|l| l.height.is_some()).flat_map(|l| l.height.iter().chain(&l.mask)).collect());
    let mut rest = of(layers.iter().flat_map(|l| { let own = Layer { height: None, ..l.clone() }; own.fields().cloned().collect::<Vec<_>>() }).collect::<Vec<_>>().iter().collect());
    rest.retain(|p| tall.contains(p));
    rest
}

/// A repeating picture made.
pub fn tile(t: &Tile) -> Maps {
    let at = Instant::now();
    let m = t.metres as f32;
    let mut mesh = Mesh::from_triangles(vec![[0., 0., 0.], [m, 0., 0.], [m, m, 0.], [0., m, 0.]], &[[0, 1, 2], [0, 2, 3]]);
    let uv = vec![[0., 0.], [1., 0.], [1., 1.], [0., 0.], [1., 1.], [0., 1.]];
    mesh.set_layer("normal", Domain::Corner, Data::V3(Arc::new(vec![[0., 0., 1.]; 6])));
    let layout = uv::Layout { flat: uv.iter().map(|u: &[f32; 2]| u.map(|x| x * m)).collect(), uv, piece: vec![0, 0], said: Default::default() };
    let tangent = vec![[1., 0., 0., 1.]; 6];
    let (faces, _) = bake::raster(&layout, t.size as usize, 0);
    let model = bake::Model::new(&mesh, &layout, &tangent);
    let mut layers: Vec<Layer> = t.layers.iter().map(paint::flat_layer).collect();
    // A small one holds its last millimetre itself.
    let fine = m / t.size as f32 > 4e-4;
    if !fine { layers.iter_mut().for_each(Layer::whole) }
    let worked = twice(&layers).into_iter().map(|p| (p, Arc::new(field::Worked::new(t.size as usize)))).collect();
    let ask = paint::Ask { model: &model, high: None, faces: &faces, hits: &[], side: t.size as usize, margin: 0, names: vec![t.name.clone()], layers: vec![Some(layers.iter().collect())], over: Vec::new(), shade: None, tile: Some(m), deep: t.out.deep(), worked, grain: fine.then_some(t.size as f32 / m), last: None };
    let done = paint::paint(&ask, Vec::new());
    let maps = done.files.iter().filter(|f| matches!(f.0, Kind::Color | Kind::Normal | Kind::Orm | Kind::Glow)).count();
    let said = Said { size: t.size, pieces: 1, coverage: 1., stretch: 1., worst_stretch: 1., px_per_m: (t.size as f32 / m).round(), mean: round(done.mean, 1e3), dark: round(done.dark, 1e3), light: round(done.light, 1e3), memory_mb: memory(t.size, maps, done.files.iter().any(|f| f.0 == Kind::Grain)), paint_ms: ms(at), notes: done.notes, ..Default::default() };
    let grain = done.files.iter().any(|f| f.0 == Kind::Grain).then_some([m, 1.]);
    Maps { size: t.size, material: t.name.clone(), green: t.green, out: t.out, files: done.files, said, grain, others: Vec::new() }
}
