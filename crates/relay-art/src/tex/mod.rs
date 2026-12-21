//! Textures by code (docs/ART.md, "Textures"): a finished model is laid out flat ([`uv`]), a
//! detailed one is read onto it ([`bake`]), and layers of paint said in the recipe ([`field`],
//! [`mats`]) become the three pictures a game wants: colour, normal, and occlusion with roughness
//! and metal. No Blender and no painting program.

pub mod bake;
pub mod check;
pub mod field;
pub mod mats;
pub mod noise;
pub mod pack;
pub mod paint;
pub mod shot;
pub mod uv;

use crate::finish::Finished;
use crate::recipe::{AssetRecipe, Part, Shape, Solid, Span};
use field::Field;
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use serde_json::{json, Value};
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
}

/// One coat: what it says nothing of stays as it was under it.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Layer {
    pub color: Option<Paint>,
    pub rough: Option<Field>,
    pub metal: Option<Field>,
    /// Metres it stands out.
    pub height: Option<Field>,
    pub mask: Option<Field>,
    /// How much of the height under it this one hides, 0 to 1: paint fills, dust does not.
    pub fill: f64,
    pub glow: Option<Paint>,
    /// Darkens or tints what is under it rather than hiding it.
    pub multiply: bool,
}

impl Layer {
    pub fn fields(&self) -> impl Iterator<Item = &Field> {
        fn of(p: &Option<Paint>) -> Option<&Field> {
            match p { Some(Paint::Ramp(f, _)) => Some(f), _ => None }
        }
        [self.rough.as_ref(), self.metal.as_ref(), self.height.as_ref(), self.mask.as_ref(), of(&self.color), of(&self.glow)].into_iter().flatten()
    }
}

#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Mat {
    pub layers: Vec<Layer>,
}

/// Which way green points in the normal map written as a file: down for Unreal, up for Godot.
/// Inside a `.glb` it is always up, as glTF has it; both engines read that right.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Green {
    Unreal,
    Godot,
}

/// Where the pictures go.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Out {
    Glb,
    Png,
    Both,
}

/// `a.texture(...)`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Texture {
    pub mats: Vec<(String, Mat)>,
    /// Coats over every material.
    pub over: Vec<Layer>,
    pub size: u32,
    pub margin: u32,
    /// The game's mesh is made without bevels and lumps, which are baked into the normal map.
    pub light: bool,
    /// More to bake from: laid over whatever they touch, not in the game's mesh.
    pub high: Vec<Part>,
    pub cage: Option<f64>,
    /// How many times the usual pixels a metre a material gets.
    pub dense: Vec<(String, f64)>,
    /// Use the UVs the parts have.
    pub keep: bool,
    pub green: Green,
    pub out: Out,
    pub lightmap: bool,
    #[serde(skip)]
    pub span: Span,
}

/// A repeating picture: `tex.tile(...)`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Tile {
    pub name: String,
    pub size: u32,
    pub metres: f64,
    pub layers: Vec<Layer>,
    pub green: Green,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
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
}

/// The pictures of one model, as PNG files, and what is said of them.
#[derive(Debug, Clone)]
pub struct Maps {
    pub size: u32,
    pub material: String,
    pub green: Green,
    pub out: Out,
    pub files: Vec<(Kind, Arc<Vec<u8>>)>,
    pub said: Said,
}

impl Maps {
    pub fn get(&self, k: Kind) -> Option<&Arc<Vec<u8>>> {
        self.files.iter().find(|f| f.0 == k).map(|f| &f.1)
    }

    pub fn bytes(&self) -> usize {
        self.files.iter().map(|f| f.1.len()).sum()
    }

    /// The files to write beside a model: their names' ends and bytes, green turned as asked.
    pub fn beside(&self) -> Vec<(&'static str, Arc<Vec<u8>>)> {
        self.files.iter().filter_map(|(k, b)| Some(match k {
            Kind::Color => ("BC", b.clone()),
            Kind::Normal if self.green == Green::Unreal => ("N", Arc::new(paint::green_down(b))),
            Kind::Normal => ("N", b.clone()),
            Kind::Orm => ("ORM", b.clone()),
            Kind::Glow => ("E", b.clone()),
            Kind::Height | Kind::Edge => return None,
        })).collect()
    }
}

/// What an agent is told of a texture.
#[derive(Debug, Clone, Default, Serialize)]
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
    pub high: Option<bake::High>,
    pub hits: Vec<bake::Under>,
    pub missed: f32,
    probes: Mutex<field::Probes>,
}

impl Baked {
    fn bytes(&self) -> usize {
        self.faces.len() * 4 + self.hits.len() * std::mem::size_of::<bake::Under>() + self.layout.uv.len() * 36 + self.high.as_ref().map_or(0, |h| h.mesh.bytes() * 2) + self.faces.len() * 4
    }
}

/// The last few bakes, by the shapes they were made from.
pub struct Kept(Mutex<crate::cache::Lru<Baked>>);

impl Default for Kept {
    fn default() -> Kept {
        Kept(Mutex::new(crate::cache::Lru::new(300 << 20)))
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
    for l in ["mat", "part"] {
        bytes(h, m.u32s(l).into_iter().flatten().map(|x| x.to_le_bytes()));
        h.update(&[7]);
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
        if self.out == Out::Png {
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
        (mat, images)
    }
}

/// `SM_Axe` is painted with `M_Axe`.
pub fn bare(name: &str) -> &str {
    name.split_once('_').filter(|(p, _)| matches!(*p, "SM" | "SK" | "S" | "M")).map_or(name, |(_, n)| n)
}

/// Lays `f` out, bakes `high` onto it and paints it. `high`: the detailed mesh with the same parts
/// first (`own` of them) and its material names; `f.mats` must be the first of those. `shade`: how
/// far off a thing still darkens a place, in metres.
pub fn apply(f: &mut Finished, high: Option<(Mesh, Vec<String>)>, own: u32, t: &Texture, shade: f64, kept: &Kept) -> Result<(), String> {
    let start = Instant::now();
    let names = high.as_ref().map_or(&f.mats, |h| &h.1).clone();
    let mat_of = |n: &str| t.mats.iter().find(|m| m.0 == n).map(|m| &m.1);
    let slot = f.mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; f.mesh.faces()]);
    let painted: Vec<bool> = f.mats.iter().map(|n| mat_of(n).is_some()).collect();
    let on: Vec<bool> = slot.iter().map(|s| painted.get(*s as usize).copied().unwrap_or(false)).collect();
    if !on.contains(&true) {
        return Err(format!("texture() paints {}, and no part of {} is of those: its materials are {}", t.mats.iter().map(|m| m.0.as_str()).collect::<Vec<_>>().join(", "), f.name, f.mats.join(", ")));
    }
    let mut h = blake3::Hasher::new();
    h.update(serde_json::to_string(&(&t.size, &t.margin, &t.cage, &t.dense, &t.keep, &names)).unwrap_or_default().as_bytes());
    h.update(&on.iter().map(|b| *b as u8).collect::<Vec<_>>());
    hash_mesh(&mut h, &f.mesh);
    if let Some((m, _)) = &high {
        h.update(b"high");
        hash_mesh(&mut h, m);
    }
    let key = *h.finalize().as_bytes();
    let found = kept.0.lock().unwrap_or_else(|e| e.into_inner()).get(&key);
    let (mut uv_ms, mut bake_ms) = (0., 0.);
    let baked = match found {
        Some(b) => b,
        None => {
            let dense: Vec<f32> = names.iter().map(|n| t.dense.iter().find(|d| d.0 == *n).map_or(1., |d| d.1 as f32)).collect();
            let dense: Vec<f32> = slot.iter().map(|s| dense.get(*s as usize).copied().unwrap_or(1.)).collect();
            let mut layout = if t.keep { uv::kept(&f.mesh, &on, t.size)? } else { uv::unwrap(&f.mesh, &on, uv::Ask { size: t.size, margin: t.margin }, &dense) };
            let tangent = bake::tangents(&f.mesh, &layout.uv);
            uv_ms = ms(start);
            let at = Instant::now();
            let (faces, twice) = bake::raster(&layout, t.size as usize, 2);
            layout.said.overlaps = twice;
            let high = high.map(|(m, _)| bake::High::new(m, own, &f.mesh, t.cage.map(|c| c as f32)));
            let (hits, missed) = match &high {
                Some(h) => bake::under(&bake::Model::new(&f.mesh, &layout, &tangent), h, &faces, t.size as usize),
                None => (Vec::new(), 0.),
            };
            bake_ms = ms(at);
            let b = Arc::new(Baked { layout, tangent, faces, high, hits, missed, probes: Mutex::default() });
            kept.0.lock().unwrap_or_else(|e| e.into_inner()).put(key, b.clone(), b.bytes());
            b
        }
    };
    let model = bake::Model::new(&f.mesh, &baked.layout, &baked.tangent);
    // What the paint asks of the shape, and how much sky each place sees, for the red of ORM.
    let shade = Field::Ao(shade);
    let mut wanted = vec![shade.clone()];
    let layers = t.mats.iter().filter(|(n, _)| names.contains(n)).flat_map(|m| &m.1.layers).chain(&t.over);
    for l in layers {
        for x in l.fields() {
            x.each(&mut |x| if matches!(x, Field::Ao(_) | Field::Edge(_) | Field::Cavity(_) | Field::Thin(_)) && !wanted.contains(x) { wanted.push(x.clone()) });
        }
    }
    let at = Instant::now();
    let have = std::mem::take(&mut *baked.probes.lock().unwrap_or_else(|e| e.into_inner()));
    let missing: Vec<Field> = wanted.iter().filter(|w| !have.iter().any(|(f, _)| f == *w)).cloned().collect();
    let mut probes = have;
    probes.extend(bake::probes(&model, baked.high.as_ref(), &missing, match t.size { 4096 => 1536, n => (n as usize / 2).max(256) }));
    probes.retain(|(f, _)| wanted.contains(f));
    bake_ms += ms(at);
    let at = Instant::now();
    let ask = paint::Ask {
        model: &model,
        high: baked.high.as_ref(),
        faces: &baked.faces,
        hits: &baked.hits,
        side: t.size as usize,
        margin: t.margin.max(4) as usize,
        layers: names.iter().map(|n| mat_of(n).map(|m| m.layers.iter().collect())).collect(),
        over: t.over.iter().collect(),
        shade: Some(shade),
        tile: None,
    };
    let done = paint::paint(&ask, probes);
    *baked.probes.lock().unwrap_or_else(|e| e.into_inner()) = done.probes;
    let s = &baked.layout.said;
    let said = Said {
        size: t.size,
        pieces: s.pieces,
        coverage: round(s.coverage, 1e3),
        stretch: round(s.stretch, 1e3),
        worst_stretch: round(s.worst, 1e3),
        px_per_m: s.density.round(),
        overlaps: s.overlaps,
        missed: baked.high.is_some().then(|| round(baked.missed, 1e4)),
        cage: baked.high.as_ref().map(|h| round(h.cage, 1e5)),
        outside: baked.layout.uv.iter().zip(baked.layout.piece.iter().flat_map(|p| [*p; 3])).filter(|(u, p)| *p != u32::MAX && u.iter().any(|x| !(-1e-4..=1.0001).contains(x))).count(),
        unpainted: f.mats.iter().zip(&painted).filter(|p| !p.1).map(|p| p.0.clone()).collect(),
        mean: round(done.mean, 1e3),
        dark: round(done.dark, 1e3),
        light: round(done.light, 1e3),
        memory_mb: memory(t.size, done.files.iter().filter(|f| matches!(f.0, Kind::Color | Kind::Normal | Kind::Orm | Kind::Glow)).count()),
        uv_ms,
        bake_ms: round(bake_ms, 10.),
        paint_ms: ms(at),
        notes: done.notes,
    };
    // One material for all that was painted, first in the list so the biggest draw comes first.
    let material = format!("M_{}", bare(&f.name));
    let mut mats = vec![material.clone()];
    let to: Vec<u32> = f.mats.iter().zip(&painted).map(|(n, p)| if *p { 0 } else { mats.push(n.clone()); mats.len() as u32 - 1 }).collect();
    f.mats = mats;
    let m = &mut f.mesh;
    m.set_layer("mat", Domain::Face, Data::U32(Arc::new(slot.iter().map(|s| to.get(*s as usize).copied().unwrap_or(0)).collect())));
    if t.lightmap {
        let all = vec![true; m.faces()];
        let second = uv::unwrap(m, &all, uv::Ask { size: 256, margin: 2 }, &vec![1.; m.faces()]);
        m.set_layer("uv2", Domain::Corner, Data::V2(Arc::new(second.uv)));
    }
    let old = m.v2s("uv").map(<[[f32; 2]]>::to_vec).unwrap_or_else(|| vec![[0.; 2]; m.corners()]);
    let uv: Vec<[f32; 2]> = old.iter().enumerate().map(|(c, o)| if on[c / 3] { baked.layout.uv[c] } else { *o }).collect();
    m.set_layer("tangent", Domain::Corner, Data::V3(Arc::new(baked.tangent.iter().map(|t| [t[0], t[1], t[2]]).collect())));
    m.set_layer("tangent_w", Domain::Corner, Data::F32(Arc::new(baked.tangent.iter().map(|t| t[3]).collect())));
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    f.maps = Some(Arc::new(Maps { size: t.size, material, green: t.green, out: t.out, files: done.files, said }));
    Ok(())
}

/// Megabytes on the card: a byte a pixel each (BC7 and BC5), and a third more for the smaller copies.
fn memory(size: u32, maps: usize) -> f32 {
    round((size as f32).powi(2) * maps as f32 * 4. / 3. / (1 << 20) as f32, 10.)
}

fn round(x: f32, by: f32) -> f32 {
    (x * by).round() / by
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
    let layers: Vec<Layer> = t.layers.iter().map(paint::flat_layer).collect();
    let ask = paint::Ask { model: &model, high: None, faces: &faces, hits: &[], side: t.size as usize, margin: 0, layers: vec![Some(layers.iter().collect())], over: Vec::new(), shade: None, tile: Some(m) };
    let done = paint::paint(&ask, Vec::new());
    let maps = done.files.iter().filter(|f| matches!(f.0, Kind::Color | Kind::Normal | Kind::Orm | Kind::Glow)).count();
    let said = Said { size: t.size, pieces: 1, coverage: 1., stretch: 1., worst_stretch: 1., px_per_m: (t.size as f32 / m).round(), mean: round(done.mean, 1e3), dark: round(done.dark, 1e3), light: round(done.light, 1e3), memory_mb: memory(t.size, maps), paint_ms: ms(at), notes: done.notes, ..Default::default() };
    Maps { size: t.size, material: t.name.clone(), green: t.green, out: Out::Png, files: done.files, said }
}
