//! What things are made of: a glTF material with its pictures, what an ask says of it, or, for a
//! material that is only a name, a good guess from that name.

use super::surface::{GlassTable, Surface};
use crate::rig::Look;
use relay_mesh::math::{each, V3};
use serde_json::Value;
use std::sync::Arc;

/// A picture on a surface, eight bits a channel.
#[derive(Debug)]
pub struct Picture {
    wide: usize,
    high: usize,
    rgba: Vec<u8>,
}

fn linear() -> &'static [f32; 256] {
    static T: std::sync::OnceLock<[f32; 256]> = std::sync::OnceLock::new();
    T.get_or_init(|| std::array::from_fn(|i| to_linear(i as f32 / 255.)))
}

pub fn to_linear(c: f32) -> f32 {
    if c <= 0.04045 { c / 12.92 } else { ((c + 0.055) / 1.055).powf(2.4) }
}

pub fn to_srgb(c: f32) -> f32 {
    if c <= 0.003_130_8 { c * 12.92 } else { 1.055 * c.powf(1. / 2.4) - 0.055 }
}

impl Picture {
    pub fn read(bytes: &[u8]) -> Result<Picture, String> {
        if bytes.starts_with(&[0xff, 0xd8]) {
            use zune_jpeg::zune_core::{bytestream::ZCursor, colorspace::ColorSpace, options::DecoderOptions};
            let mut d = zune_jpeg::JpegDecoder::new_with_options(ZCursor::new(bytes), DecoderOptions::default().jpeg_set_out_colorspace(ColorSpace::RGBA));
            let rgba = d.decode().map_err(|e| format!("a broken JPEG: {e:?}"))?;
            let (wide, high) = d.dimensions().ok_or("a JPEG of no size")?;
            return Ok(Picture { wide, high, rgba });
        }
        if bytes.starts_with(b"RIFF") && bytes.get(8..12) == Some(b"WEBP") {
            let mut d = image_webp::WebPDecoder::new(std::io::Cursor::new(bytes)).map_err(|e| format!("a broken WebP: {e}"))?;
            let (wide, high) = d.dimensions();
            let mut buf = vec![0; d.output_buffer_size().ok_or("a WebP too large")?];
            d.read_image(&mut buf).map_err(|e| format!("a broken WebP: {e}"))?;
            let rgba = if d.has_alpha() { buf } else { buf.as_chunks::<3>().0.iter().flat_map(|c| [c[0], c[1], c[2], 255]).collect() };
            return Ok(Picture { wide: wide as usize, high: high as usize, rgba });
        }
        if !bytes.starts_with(b"\x89PNG") {
            return Err("a picture that is no PNG, JPEG or WebP".into());
        }
        let mut d = png::Decoder::new(std::io::Cursor::new(bytes));
        d.set_transformations(png::Transformations::normalize_to_color8());
        let mut r = d.read_info().map_err(|e| format!("a broken PNG: {e}"))?;
        let mut buf = vec![0; r.output_buffer_size().ok_or("a PNG too large")?];
        let info = r.next_frame(&mut buf).map_err(|e| format!("a broken PNG: {e}"))?;
        let buf = &buf[..info.buffer_size()];
        let rgba = match info.color_type {
            png::ColorType::Rgba => buf.to_vec(),
            png::ColorType::Rgb => buf.as_chunks::<3>().0.iter().flat_map(|c| [c[0], c[1], c[2], 255]).collect(),
            png::ColorType::GrayscaleAlpha => buf.as_chunks::<2>().0.iter().flat_map(|c| [c[0], c[0], c[0], c[1]]).collect(),
            _ => buf.iter().flat_map(|g| [*g, *g, *g, 255]).collect(),
        };
        Ok(Picture { wide: info.width as usize, high: info.height as usize, rgba })
    }

    /// Darker where the red of another as large is, by so much of it.
    fn deeper(&self, by: &Picture, much: f32) -> Picture {
        let own: [f32; 256] = std::array::from_fn(|r| (1. - much + much * r as f32 / 255.).powf(1. / 2.2));
        let mut rgba = self.rgba.clone();
        if by.rgba.len() == rgba.len() { rgba.as_chunks_mut::<4>().0.iter_mut().zip(by.rgba.as_chunks::<4>().0).for_each(|(c, d)| (0..3).for_each(|k| c[k] = (c[k] as f32 * own[d[0] as usize]).round() as u8)) }
        Picture { wide: self.wide, high: self.high, rgba }
    }

    /// How wide and high it is, and its pixels.
    pub fn whole(&self) -> (usize, usize, &[u8]) {
        (self.wide, self.high, &self.rgba)
    }

    /// Between the four nearest points, repeated past the edges. `v` counts up, as in recipes.
    fn at(&self, [u, v]: [f32; 2], srgb: bool) -> [f32; 4] {
        let axis = |x: f32, n: usize| {
            let x = (x - x.floor()) * n as f32 - 0.5;
            let i = x.floor();
            ((i as i64).rem_euclid(n as i64) as usize, (i as i64 + 1).rem_euclid(n as i64) as usize, x - i)
        };
        let ((x0, x1, fx), (y0, y1, fy)) = (axis(u, self.wide), axis(1. - v, self.high));
        let px = |x: usize, y: usize| -> [f32; 4] {
            let i = (y * self.wide + x) * 4;
            let p = &self.rgba[i..i + 4];
            let c = |k: usize| if srgb { linear()[p[k] as usize] } else { p[k] as f32 / 255. };
            [c(0), c(1), c(2), p[3] as f32 / 255.]
        };
        let (a, b, c, d) = (px(x0, y0), px(x1, y0), px(x0, y1), px(x1, y1));
        std::array::from_fn(|k| (a[k] * (1. - fx) + b[k] * fx) * (1. - fy) + (c[k] * (1. - fx) + d[k] * fx) * fy)
    }

    fn mean(&self) -> V3 {
        let n = (self.wide * self.high).max(1);
        let step = (n / 4096).max(1);
        let mut s = [0f64; 3];
        let mut count = 0.;
        // Not each at the same place of its stretch: of a picture as wide as a power of two those are a few columns, and what is between them is missed.
        for i in (0..n / step).map(|k| k * step + k * 7919 % step) {
            (0..3).for_each(|k| s[k] += linear()[self.rgba[i * 4 + k] as usize] as f64);
            count += 1.;
        }
        s.map(|x| (x / count) as f32)
    }
}

/// A picture as a material lays it: moved, turned and made larger (KHR_texture_transform).
#[derive(Debug, Clone)]
pub struct Laid {
    of: Arc<Picture>,
    /// Two rows of a transform on the file's UVs, v down.
    by: [[f32; 3]; 2],
}

impl Laid {
    /// Its colour on average, in linear light.
    pub fn mean(&self) -> V3 { self.of.mean() }

    /// Its picture's width and height.
    pub fn size(&self) -> (usize, usize) {
        let (w, h, _) = self.of.whole();
        (w, h)
    }

    /// Its picture, and the two rows it is laid by.
    pub(super) fn picture(&self) -> &Arc<Picture> {
        &self.of
    }

    #[cfg(feature = "gpu")]
    pub(super) fn parts(&self) -> (&Arc<Picture>, &[[f32; 3]; 2]) {
        (&self.of, &self.by)
    }

    pub fn plain(of: Arc<Picture>, scale: f32) -> Laid {
        Laid { of, by: [[scale, 0., 0.], [0., scale, 0.]] }
    }

    fn at(&self, uv: [f32; 2], srgb: bool) -> [f32; 4] {
        let (u, v) = (uv[0], 1. - uv[1]);
        let m = &self.by;
        self.of.at([m[0][0] * u + m[0][1] * v + m[0][2], 1. - (m[1][0] * u + m[1][1] * v + m[1][2])], srgb)
    }
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Holes {
    None,
    /// Gone where the picture's alpha is under this.
    Cut(f32),
    /// There as much as alpha says.
    Blend,
}

#[derive(Clone)]
pub struct Material {
    pub name: String,
    pub color: V3,
    pub color_map: Option<Laid>,
    pub alpha: f32,
    pub holes: Holes,
    pub metal: f32,
    pub rough: f32,
    /// Roughness in green, metal in blue.
    pub orm_map: Option<Laid>,
    pub normal_map: Option<(Laid, f32)>,
    /// The fine tiles over its pictures ([`crate::tex::grain`]), and how many times these go over one of its UVs.
    pub grain: Option<(Arc<crate::tex::grain::Laid>, f32)>,
    /// Light it gives, as bright as white paper in full light at 1.
    pub emit: V3,
    pub emit_map: Option<Laid>,
    pub coat: f32,
    pub coat_rough: f32,
    pub glass: f32,
    pub ior: f32,
    /// How much of its shine it has, 1 being what its `ior` gives.
    pub shine: f32,
    /// A pane or a film: light goes straight through, and nothing is inside.
    pub thin: bool,
    /// What a metre inside takes of the light.
    pub absorb: V3,
    /// What a pane of it lets through, when its colour is told by depth and it has none.
    pub dye: V3,
    /// How far light wanders under the surface, in metres: skin, wax, milk.
    pub soft: f32,
    /// Only where this fine tile lies, the skin in a set that has clothes too; 0 for all of it.
    pub soft_on: u8,
    /// Thin cloth: how much of the light it stops goes on through it. Looked at from the side, more of it is in the way.
    pub over: f32,
    pub sheen: V3,
    /// Each leaf is of its colour or so much of another, by a number of its own in the vertex colour.
    pub other: Option<V3>,
    /// What worn edges and dirt show, painted by relay-art in the vertex colour.
    pub wear: Option<V3>,
    pub dirt: Option<V3>,
    /// The vertex colour stains the surface, as glTF has it; relay-art's own holds wear and dirt.
    pub tint: bool,
    /// Its look came from its name alone.
    pub guessed: bool,
    pub table: Option<Arc<GlassTable>>,
    /// Laid on by how it faces, in the world's metres.
    pub cover: Option<super::cover::Cover>,
    /// Water: its ripples, its foam, what it sends back from within.
    pub water: Option<super::water::Water>,
    /// Strips that stand for hair: light meets them as it does the hairs that are painted on them.
    pub strips: Option<Strips>,
    /// How much of it is there goes by the vertex colour's fourth channel too, as glTF has it: a coat's layers.
    pub layered: bool,
    /// What it is to a fire it stands in, by its name: where its fine tiles say otherwise they are right.
    pub burns: crate::fx::char::Stuff,
}

/// What a groom's strips say of the hair they stand for, beside their pictures.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Strips {
    /// How much hair there is behind a piece of strip, over what is painted on it.
    pub dense: f32,
    pub shine: f32,
    pub wet: f32,
    /// As [`super::hair::Tress`] has it.
    pub thin: f32,
    /// Which of the kinds of a picture's hair it is ([`super::hair::Comb::name`]); none where nothing tells how dense it lies, as
    /// on what is there many times: then it is lit as thin cloth is.
    pub kind: Option<u32>,
}

impl Default for Material {
    fn default() -> Material {
        Material {
            name: String::new(), color: [0.6; 3], color_map: None, alpha: 1., holes: Holes::None, metal: 0., rough: 0.5, orm_map: None, normal_map: None, grain: None,
            emit: [0.; 3], emit_map: None, coat: 0., coat_rough: 0.04, glass: 0., ior: 1.5, shine: 1., thin: false, absorb: [0.; 3], dye: [1.; 3], soft: 0., soft_on: 0, over: 0., sheen: [0.; 3],
            other: None, wear: None, dirt: None, tint: false, guessed: false, table: None, cover: None, water: None, strips: None, layered: false, burns: Default::default(),
        }
    }
}

/// A point of a surface with everything read there.
pub struct Read {
    pub surface: Surface,
    pub emit: V3,
    /// The normal map's way, in the surface's own space.
    pub bump: Option<V3>,
    /// How far light wanders under it there, in metres.
    pub soft: f32,
}

impl Material {
    /// Which way the hair goes that a strip shows at a place of its picture, laid as [`super::hair::runs`] says: how far across
    /// is the third channel's.
    pub fn runs(&self, uv: [f32; 2], across: V3, down: V3) -> V3 {
        let x = self.orm_map.as_ref().map_or(0., |m| m.at(uv, false)[2] * 2. - 1.).clamp(-1., 1.);
        let y = (1. - x * x).sqrt();
        std::array::from_fn(|k| across[k] * x + down[k] * y)
    }

    /// The pictures laid on it.
    pub(super) fn pictures(&self) -> impl Iterator<Item = &Arc<Picture>> {
        [self.color_map.as_ref(), self.orm_map.as_ref(), self.normal_map.as_ref().map(|n| &n.0), self.emit_map.as_ref()].into_iter().flatten().map(Laid::picture)
    }

    /// What it is at a place to a fire that burns there.
    pub fn stuff(&self, uv: [f32; 2]) -> crate::fx::char::Stuff {
        match self.grain.as_ref().map(|(g, by)| g.number_at([uv[0] * by, (1. - uv[1]) * by], crate::fx::char::tiles()[3])) {
            Some(n) if n > 0 => crate::fx::char::of_tile(n),
            _ => self.burns,
        }
    }

    /// How much of the surface is there.
    #[inline]
    pub fn there(&self, uv: [f32; 2]) -> f32 { self.there_by(uv, 1.) }

    /// The same, where the vertices say how much of the picture there is.
    #[inline]
    fn there_by(&self, uv: [f32; 2], vertex: f32) -> f32 {
        let a = vertex * self.alpha * self.color_map.as_ref().map_or(1., |m| m.at(uv, true)[3]);
        match self.holes {
            Holes::None => 1.,
            Holes::Cut(at) => if a < at { 0. } else { 1. },
            Holes::Blend => a,
        }
    }

    /// The same, seen with `cos` between the way and the surface's own: thin cloth hides more from the side.
    #[inline]
    pub fn there_from(&self, uv: [f32; 2], cos: impl FnOnce() -> f32) -> f32 {
        let a = self.there(uv);
        if self.over <= 0. || self.holes != Holes::Blend || a <= 0. || a >= 1. {
            return a;
        }
        1. - (1. - a).powf(1. / cos().abs().max(0.08))
    }

    /// The same where water falls: what the mesh's colour says and how much a look covers count too.
    #[inline]
    pub fn there_on(&self, uv: [f32; 2], marks: impl FnOnce() -> [f32; 4], foot: f32, cos: impl FnOnce() -> f32) -> f32 {
        match &self.water {
            Some(w) if w.falls => { let [x, y, z, _] = marks(); w.there(uv, [x, y, z], foot) }
            _ if self.layered => self.there_by(uv, marks()[3]),
            _ => self.there_from(uv, cos),
        }
    }

    /// `ior` is ahead over behind, for glass; `least` the roughness (squared) it is taken to have at least;
    /// `wide` how many metres of it are seen at once.
    pub fn read(&self, uv: [f32; 2], vertex: [f32; 3], ior: f32, least: f32, wide: f32) -> Read {
        let mut color = self.color;
        if let Some(m) = &self.color_map {
            let c = m.at(uv, true);
            (0..3).for_each(|k| color[k] *= c[k]);
        }
        if let Some(o) = self.other {
            (0..3).for_each(|k| color[k] *= 1. + (o[k] / self.color[k].max(1e-3) - 1.) * vertex[2]);
        }
        let (mut rough, mut metal) = (self.rough, self.metal);
        if let Some(m) = &self.orm_map {
            let c = m.at(uv, false);
            rough *= c[1];
            metal *= c[2];
        }
        if self.tint {
            (0..3).for_each(|k| color[k] *= vertex[k]);
        } else {
            if let Some(w) = self.wear {
                (0..3).for_each(|k| color[k] += (w[k] - color[k]) * vertex[0]);
            }
            if let Some(d) = self.dirt {
                let a = vertex[1];
                (0..3).for_each(|k| color[k] += (d[k] - color[k]) * a);
                rough += (0.9 - rough).max(0.) * a;
                metal *= 1. - a;
            }
        }
        let fine = self.grain.as_ref().and_then(|(g, by)| g.at([uv[0] * by, (1. - uv[1]) * by], wide));
        if let Some(f) = &fine {
            (0..3).for_each(|k| color[k] *= f.tone);
            rough = (rough + f.rough).max(0.03);
        }
        let mut emit = self.emit;
        if let Some(m) = &self.emit_map {
            let c = m.at(uv, true);
            (0..3).for_each(|k| emit[k] *= c[k]);
        }
        let mut bump = self.normal_map.as_ref().map(|(m, s)| {
            let c = m.at(uv, false);
            relay_mesh::math::unit([(c[0] * 2. - 1.) * s, (c[1] * 2. - 1.) * s, (c[2] * 2. - 1.).max(0.05)])
        });
        if let Some(f) = &fine {
            // Both slopes one after the other.
            let b = bump.unwrap_or([0., 0., 1.]);
            bump = Some(relay_mesh::math::unit([b[0] + f.lean[0], b[1] + f.lean[1], b[2] * (1. - f.lean[0] * f.lean[0] - f.lean[1] * f.lean[1]).max(0.05).sqrt()]));
        }
        let f0 = ((self.ior - 1.) / (self.ior + 1.)).powi(2);
        let glass = self.glass;
        // Clear glass stays clear however the light got there: what is behind it is not guessed.
        let least = if glass > 0. { 0. } else { least };
        Read {
            surface: Surface {
                color: each(color, |c| c.clamp(0., 1.)),
                metal: metal.clamp(0., 1.),
                alpha: (rough * rough).clamp(0., 1.).max(least),
                shine: (f0 * self.shine).min(1.),
                coat: self.coat,
                coat_alpha: (self.coat_rough * self.coat_rough).max(least),
                glass,
                ior,
                thin: self.thin,
                bare: false,
                over: self.over,
                sheen: self.sheen,
            },
            emit,
            bump,
            // All of it or none: light that goes next to no way under finds no way out, and a dark line would lie where two tiles meet.
            soft: if self.soft_on == 0 || fine.is_some_and(|f| f.share(self.soft_on) > 0.5) { self.soft } else { 0. },
        }
    }

    /// Clear and flat: what is seen through it is where it is, so a light may be aimed for and found through it alike.
    pub fn pane(&self) -> bool {
        self.thin && self.glass >= 1. && self.rough * self.rough < super::surface::MIRROR && self.coat <= 0. && self.orm_map.is_none() && self.normal_map.is_none()
    }

    /// Its light on average, for how often it is aimed for.
    pub fn mean_emit(&self) -> V3 {
        let m = self.emit_map.as_ref().map_or([1.; 3], |m| m.of.mean());
        std::array::from_fn(|k| self.emit[k] * m[k])
    }

    pub fn needs_uv(&self) -> bool {
        self.water.is_some() || self.cover.as_ref().is_some_and(|c| c.follows()) || self.color_map.is_some() || self.orm_map.is_some() || self.normal_map.is_some() || self.emit_map.is_some()
    }

    /// Light coloured `c` after `depth` metres inside.
    pub fn tint_over(&mut self, c: V3, depth: f32) {
        self.absorb = c.map(|c| -c.clamp(0.001, 1.).ln() / depth.max(1e-6));
        self.dye = c;
    }

    /// Glass with nothing it closes round is a pane, and a pane of green glass is green.
    pub fn as_pane(&mut self) {
        (self.thin, self.table) = (true, None);
        self.color = std::array::from_fn(|k| self.color[k] * self.dye[k]);
    }

    pub fn ready(mut self) -> Material {
        if self.glass > 0. && self.rough > 0.03 && !self.thin {
            self.table = Some(Arc::new(GlassTable::new(self.ior.max(1.001))));
        }
        self
    }
}

fn three(v: &Value, or: V3) -> V3 {
    v.as_array().filter(|a| a.len() >= 3).map_or(or, |a| std::array::from_fn(|k| a[k].as_f64().unwrap_or(0.) as f32))
}

fn n(v: &Value, or: f32) -> f32 {
    v.as_f64().map_or(or, |x| x as f32)
}

/// A file's materials as it has them; those that are a name and nothing more, by that name.
pub fn of_look(look: &Look, names: &[String], notes: &mut Vec<String>) -> Vec<Material> {
    let mut read: Vec<Option<Arc<Picture>>> = vec![None; look.images.len()];
    let mut out = Vec::new();
    for (i, name) in names.iter().enumerate() {
        let m = look.materials.get(i).unwrap_or(&Value::Null);
        if m.as_object().is_none_or(|o| o.keys().all(|k| matches!(k.as_str(), "name" | "extras" | "doubleSided"))) {
            // A figure's head is of the skin its body is of: drawn as another stuff, a line would run round its neck.
            let of = if name == "Head" && names.iter().any(|n| n == "Skin") { "Skin" } else { name };
            out.push(Material { name: name.clone(), ..by_name(of) });
            continue;
        }
        let mut pic = |t: &Value| -> Option<Laid> {
            let tex = look.textures.get(t["index"].as_u64()? as usize)?;
            let at = tex["source"].as_u64().or(tex["extensions"]["EXT_texture_webp"]["source"].as_u64())? as usize;
            if read.get(at)?.is_none() {
                match Picture::read(&look.images[at].2) {
                    Ok(p) => read[at] = Some(Arc::new(p)),
                    Err(e) => {
                        notes.push(format!("{name}: {e}; drawn without it"));
                        return None;
                    }
                }
            }
            let x = &t["extensions"]["KHR_texture_transform"];
            let two = |v: &Value, or: f32| [n(&v[0], or), n(&v[1], or)];
            let (off, scale, (s, c)) = (two(&x["offset"], 0.), two(&x["scale"], 1.), n(&x["rotation"], 0.).sin_cos());
            Some(Laid { of: read[at].clone()?, by: [[c * scale[0], s * scale[1], off[0]], [-s * scale[0], c * scale[1], off[1]]] })
        };
        let (p, x) = (&m["pbrMetallicRoughness"], &m["extensions"]);
        // What a recipe says a material is, is its colour: the vertices of a body hold wear and dirt.
        let mut o = Material { name: name.clone(), tint: !crate::tex::stuff::is_said(m) || crate::groom::pelt::is_pelt(m), ..Default::default() };
        o.color = three(&p["baseColorFactor"], [1.; 3]);
        o.alpha = n(&p["baseColorFactor"][3], 1.);
        o.color_map = pic(&p["baseColorTexture"]);
        o.metal = n(&p["metallicFactor"], 1.);
        o.rough = n(&p["roughnessFactor"], 1.);
        o.orm_map = pic(&p["metallicRoughnessTexture"]);
        o.normal_map = pic(&m["normalTexture"]).map(|l| (l, n(&m["normalTexture"]["scale"], 1.)));
        let g = &m["extras"]["relay_grain"];
        if g["library"].as_u64().is_some_and(|l| l <= crate::tex::grain::LIBRARY as u64) {
            let at = g["texture"].as_u64().and_then(|t| look.textures.get(t as usize)).and_then(|t| look.images.get(t["source"].as_u64()? as usize));
            o.grain = at.and_then(|i| crate::tex::grain::Laid::new(&i.2, n(&g["metres"], 0.), n(&g["strength"], 1.))).map(|g| (Arc::new(g), 1.));
        }
        o.emit = three(&m["emissiveFactor"], [0.; 3]).map(|e| e * n(&x["KHR_materials_emissive_strength"]["emissiveStrength"], 1.));
        o.emit_map = pic(&m["emissiveTexture"]);
        o.holes = match m["alphaMode"].as_str() {
            Some("MASK") => Holes::Cut(n(&m["alphaCutoff"], 0.5)),
            Some("BLEND") => Holes::Blend,
            _ => Holes::None,
        };
        o.coat = n(&x["KHR_materials_clearcoat"]["clearcoatFactor"], 0.);
        o.coat_rough = n(&x["KHR_materials_clearcoat"]["clearcoatRoughnessFactor"], 0.);
        o.glass = n(&x["KHR_materials_transmission"]["transmissionFactor"], 0.);
        o.ior = n(&x["KHR_materials_ior"]["ior"], 1.5).max(1.);
        o.shine = n(&x["KHR_materials_specular"]["specularFactor"], 1.);
        let v = &x["KHR_materials_volume"];
        o.thin = n(&v["thicknessFactor"], 0.) <= 0.;
        if let Some(d) = v["attenuationDistance"].as_f64() {
            o.tint_over(three(&v["attenuationColor"], [1.; 3]), d as f32);
        }
        o.over = n(&x["KHR_materials_diffuse_transmission"]["diffuseTransmissionFactor"], 0.).clamp(0., 1.);
        o.sheen = three(&x["KHR_materials_sheen"]["sheenColorFactor"], [0.; 3]).map(|c| c.clamp(0., 1.));
        o.soft = n(&m["extras"]["relay"]["soft"], 0.).max(0.);
        o.soft_on = m["extras"]["relay"]["soft_on"].as_u64().map_or(0, |t| t.min(63) as u8);
        // Skin has a down too fine to be drawn as hair: its outline is lighter against the dark. Only our pictures know it: written
        // into the file, a game's import would take the skin for cloth.
        if o.soft_on > 0 && o.sheen == [0.; 3] && (o.soft - 0.0025).abs() < 1e-5 { o.sheen = [0.13, 0.115, 0.10] }
        let h = &m["extras"]["relay"]["hair"];
        if h["coat"] == true {
            // Among the short hair of the skin's own picture, and lit as that is: darker where it lies deep, and light comes through it.
            if let (Some(c), Some(d)) = (&o.color_map, &o.orm_map) { o.color_map = Some(Laid { of: Arc::new(c.of.deeper(&d.of, 0.6)), by: c.by }) }
            o.over = 0.25;
        } else if h.is_object() {
            o.over = 0.25;
            o.strips = Some(Strips { dense: n(&h["dense"], 1.5).clamp(0., 50.), shine: n(&h["shine"], 1.), wet: n(&h["wet"], 0.), thin: n(&h["thin"], 0.), kind: None });
            // It has no edge to cut at: of finer hairs than a pixel so much is there as they cover.
            o.holes = Holes::Blend;
        }
        o.layered = crate::groom::pelt::is_pelt(m);
        if m["extras"]["relay"]["other"].is_array() { o.other = Some(three(&m["extras"]["relay"]["other"], [1.; 3])) }
        out.push(o);
    }
    out.iter_mut().for_each(|m| m.burns = crate::fx::char::of_name(&m.name));
    out
}

/// Words a material's name may hold, the first that fits deciding: colour, metal, roughness.
const WORDS: &[(&str, &str, f32, f32)] = &[
    ("rosegold", "#e8b09a", 1., 0.22), ("gold", "#ffc65a", 1., 0.22), ("brass", "#e6c26e", 1., 0.28), ("copper", "#f2a582", 1., 0.28), ("bronze", "#b98a5a", 1., 0.35),
    ("chrome", "#e2e4e6", 1., 0.05), ("mirror", "#f4f4f4", 1., 0.02), ("silver", "#f7f4ec", 1., 0.2), ("titan", "#a8a29a", 1., 0.35), ("alumin", "#e6e8e9", 1., 0.3),
    ("blacksteel", "#2a2c30", 1., 0.38), ("gunmetal", "#3a3d42", 1., 0.35), ("darksteel", "#3a3d42", 1., 0.38), ("steel", "#c4c6c8", 1., 0.3), ("iron", "#8f8e8c", 1., 0.45), ("metal", "#b4b6b8", 1., 0.35), ("rust", "#7a4026", 0.2, 0.85),
    ("rubber", "#1b1b1d", 0., 0.75), ("tire", "#1b1b1d", 0., 0.8), ("leather", "#5b3a26", 0., 0.5), ("fabric", "#8a8478", 0., 0.9), ("cloth", "#8a8478", 0., 0.9),
    ("shingle", "#6b5644", 0., 0.85), ("room", "#4a3a2c", 0., 0.9), ("soil", "#5a4431", 0., 0.95), ("carved", "#969084", 0., 0.8), ("inlay", "#3a3c40", 0., 0.5), ("thatch", "#a08a55", 0., 0.95), ("straw", "#b99a55", 0., 0.9), ("plank", "#7d5836", 0., 0.6), ("curtain", "#8a6644", 0., 0.9), ("linen", "#b9ab8c", 0., 0.9), ("cotton", "#cdc5b4", 0., 0.9), ("wool", "#6b6255", 0., 0.95), ("felt", "#5d594f", 0., 0.95), ("canvas", "#a3967a", 0., 0.9), ("thread", "#cbb98f", 0., 0.85),
    ("walnut", "#5a3b24", 0., 0.45), ("oak", "#a87c4e", 0., 0.5), ("wood", "#8d6238", 0., 0.5), ("bark", "#5a4632", 0., 0.9), ("leaf", "#4f7a35", 0., 0.55), ("leaves", "#4f7a35", 0., 0.55), ("grass", "#5a8a3a", 0., 0.8),
    ("marble", "#eae6e0", 0., 0.15), ("concrete", "#9a978f", 0., 0.85), ("brick", "#9a4f38", 0., 0.85), ("stone", "#8c877e", 0., 0.8), ("rock", "#77736c", 0., 0.85), ("sand", "#d6c08e", 0., 0.95), ("dirt", "#6b4f36", 0., 0.95), ("snow", "#f2f5fa", 0., 0.8),
    ("mortar", "#a59d90", 0., 0.95), ("slate", "#4a5058", 0., 0.6), ("shingle", "#6a4c35", 0., 0.8), ("clay", "#b0603c", 0., 0.75), ("terracotta", "#b0603c", 0., 0.75), ("beam", "#5d4128", 0., 0.7), ("mushroomcap", "#9c4a2c", 0., 0.45), ("mushroom", "#dccfb4", 0., 0.8), ("cork", "#b98d5f", 0., 0.9), ("rope", "#a98a5a", 0., 0.9), ("moss", "#5c6f33", 0., 0.95),
    ("ceramic", "#f0ede6", 0., 0.12), ("porcelain", "#f4f2ee", 0., 0.1), ("tile", "#e6e4de", 0., 0.2), ("plaster", "#e8e4dc", 0., 0.9), ("paper", "#efebe2", 0., 0.9), ("skin", "#d9a184", 0., 0.45), ("bone", "#e6dcc4", 0., 0.5),
    ("plastic", "#d8d8d8", 0., 0.35), ("paint", "#dcdcda", 0., 0.35), ("lacquer", "#1a1a1e", 0., 0.12),
];
const COLORS: &[(&str, &str)] = &[
    ("white", "#f0f0ee"), ("black", "#141416"), ("grey", "#808284"), ("gray", "#808284"), ("red", "#c8242c"), ("orange", "#f07a1e"), ("yellow", "#f5c518"), ("green", "#3f9a4a"), ("teal", "#1f9a94"),
    ("cyan", "#28c4dc"), ("blue", "#2a5fd0"), ("purple", "#7a45c8"), ("violet", "#7a45c8"), ("pink", "#f26aa8"), ("brown", "#6e4a2e"), ("cream", "#f1e6cc"), ("beige", "#d8c8a8"),
];

/// A colour by its word, in linear light: "brown".
pub fn named(word: &str) -> Option<[f64; 3]> {
    let low = word.to_lowercase();
    COLORS.iter().find(|c| c.0 == low).and_then(|c| crate::tex::mats::hex(c.1))
}

/// `#rgb` or `#rrggbb`, as linear light.
/// A colour of light as one writes it.
pub fn to_hex(c: V3) -> String {
    let b = c.map(|x| { let x = x.clamp(0., 1.); (if x <= 0.0031308 { x * 12.92 } else { 1.055 * x.powf(1. / 2.4) - 0.055 } * 255.).round() as u8 });
    format!("#{:02x}{:02x}{:02x}", b[0], b[1], b[2])
}

pub fn hex(s: &str) -> Option<V3> {
    let h = s.strip_prefix('#')?;
    let h: String = if h.len() == 3 { h.chars().flat_map(|c| [c, c]).collect() } else { h.to_string() };
    if h.len() != 6 {
        return None;
    }
    let v = u32::from_str_radix(&h, 16).ok()?;
    Some([16, 8, 0].map(|s| linear()[(v >> s & 255) as usize]))
}

pub fn by_name(name: &str) -> Material {
    let low = name.to_lowercase().replace(['_', '-', ' '], "");
    let mut m = Material { name: name.into(), guessed: true, ..Default::default() };
    let shade = COLORS.iter().find(|c| low.contains(c.0)).and_then(|c| hex(c.1));
    if ["glass", "crystal", "water", "lens"].iter().any(|w| low.contains(w)) {
        m.glass = 1.;
        m.rough = if low.contains("frost") { 0.3 } else { 0. };
        m.color = shade.unwrap_or([1.; 3]);
        m.ior = if low.contains("water") { 1.33 } else { 1.5 };
        return m;
    }
    if let Some(w) = WORDS.iter().find(|w| low.contains(w.0)) {
        (m.color, m.metal, m.rough) = (hex(w.1).unwrap_or(m.color), w.2, w.3);
        // Painted, cast, dyed: the colour in the name over the stuff's own.
        if let Some(c) = shade.filter(|_| !matches!(w.0, "blacksteel" | "rosegold")) {
            m.color = c;
        }
        m.soft = if w.0 == "skin" { 0.0026 } else { 0. };
        return m;
    }
    if let Some(c) = shade {
        m.color = c;
    }
    m
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_unpainted_head_is_of_its_bodys_skin() {
        let of = |names: &[&str]| of_look(&Look::default(), &names.iter().map(|n| n.to_string()).collect::<Vec<_>>(), &mut Vec::new());
        let both = of(&["Skin", "Head"]);
        assert!(both[0].soft > 0. && both[1].soft == both[0].soft && both[1].color == both[0].color && both[1].name == "Head");
        // One of a hammer is not.
        assert!(of(&["Steel", "Head"])[1].soft == 0.);
    }

    #[test]
    fn a_name_is_read_for_what_it_says() {
        assert_eq!(by_name("M_Gold_Trim").metal, 1.);
        let steel = by_name("BlackSteel");
        assert!(steel.metal == 1. && steel.color[0] < 0.05);
        assert!(by_name("GlassFrosted").rough > 0.1 && by_name("Window_Glass").glass == 1.);
        let red = by_name("RedPlastic");
        assert!(red.color[0] > red.color[1] * 5. && red.metal == 0.);
    }

    #[test]
    fn a_files_picture_is_read_where_its_uvs_say() {
        // Two by two: red, green over blue, white. UVs count up, a picture's rows down.
        let mut png = Vec::new();
        {
            let mut e = png::Encoder::new(&mut png, 2, 2);
            e.set_color(png::ColorType::Rgb);
            e.write_header().unwrap().write_image_data(&[255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255]).unwrap();
        }
        let p = Laid::plain(Arc::new(Picture::read(&png).unwrap()), 1.);
        let near = |uv, want: V3| (0..3).for_each(|k| assert!((p.at(uv, true)[k] - want[k]).abs() < 1e-3, "{uv:?} {:?}", p.at(uv, true)));
        near([0.25, 0.75], [1., 0., 0.]);
        near([0.75, 0.75], [0., 1., 0.]);
        near([0.25, 0.25], [0., 0., 1.]);
        near([1.25, -0.75], [0., 0., 1.]);
        near([0.5, 0.75], [0.5, 0.5, 0.]);
        assert!(Picture::read(b"GIF89a").is_err() && Picture::read(&png[..40]).is_err());
    }
}
