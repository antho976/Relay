//! What is reviewed, whatever it is: an asset, or a figure standing as a clip has it, as triangles
//! that each know the part they are of; and each part with a name a person would give it, read off
//! the recipe's own line (`f.add(plate_l, "Gold")` is `plate_l`).

use crate::cache::Lru;
use crate::engine::{Built, Made};
use crate::recipe::{AssetRecipe, FigureRecipe, Span};
use crate::render::material::{by_name, of_look, Material};
use crate::rig::{globals, math::Trs, Figure};
use relay_mesh::math::{add, cross, len, mul, sub, V3};
use relay_mesh::Mesh;
use std::collections::HashMap;
use std::sync::{Arc, Mutex, MutexGuard, OnceLock};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    /// The body's own: skin, eyes, hair.
    Own,
    /// Cut from the skin, or cloth that fell on it.
    Cloth,
    /// Put on it, or any part of an asset.
    Solid,
}

#[derive(Debug, Clone)]
pub struct Piece {
    pub name: String,
    pub mat: String,
    pub kind: Kind,
    pub span: Option<Span>,
    /// Its triangles.
    pub tris: Vec<u32>,
    /// The one bone that holds all of it.
    pub bone: Option<usize>,
}

pub struct Body {
    pub name: String,
    pub key: [u8; 32],
    /// At rest.
    pub mesh: Mesh,
    pub parts: Vec<Piece>,
    /// The part of each triangle.
    pub part: Vec<u32>,
    /// A place of the body each triangle is at: `chest`, `hand_l`; of an asset `top`, `middle`, `bottom`.
    pub region: Vec<u8>,
    pub regions: Vec<String>,
    pub figure: Option<Arc<Figure>>,
    pub mats: Vec<String>,
    made_of: OnceLock<Arc<Vec<Material>>>,
    file: File,
}

/// Where the materials are read from, when they are looked at.
enum File {
    Asset(Arc<Built>),
    Figure(Arc<Figure>),
}

/// The bodies made last, by what they are made of. Each holds on to the whole model it is of.
fn all() -> MutexGuard<'static, Lru<Body>> {
    static KEPT: OnceLock<Mutex<Lru<Body>>> = OnceLock::new();
    KEPT.get_or_init(|| Mutex::new(Lru::new(24))).lock().unwrap_or_else(|e| e.into_inner())
}

fn kept(key: [u8; 32], make: impl FnOnce() -> Body) -> Arc<Body> {
    if let Some(b) = all().get(&key) {
        return b;
    }
    let b = Arc::new(make());
    all().put(key, b.clone(), 1);
    b
}

/// A key that also knows the text the names were read from.
fn named(key: &[u8; 32], text: &str) -> [u8; 32] {
    let mut h = blake3::Hasher::new();
    h.update(key);
    h.update(text.as_bytes());
    *h.finalize().as_bytes()
}

impl Body {
    pub fn asset(b: &Arc<Built>, r: Option<&AssetRecipe>, text: &str) -> Arc<Body> {
        kept(named(&b.key, text), || {
            let mesh = b.finished.mesh.clone();
            let part = mesh.u32s("part").filter(|p| p.len() == mesh.faces()).map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; mesh.faces()]);
            let part = if r.is_none() && part.iter().all(|p| *p == 0) { mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or(part) } else { part };
            let slot = mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_default();
            let n = part.iter().max().map_or(0, |x| *x as usize + 1).max(r.map_or(0, |r| r.parts.len()));
            let mut parts: Vec<Piece> = (0..n).map(|i| {
                let of = r.and_then(|r| r.parts.get(i));
                Piece { name: String::new(), mat: of.map(|p| p.mat.clone()).unwrap_or_default(), kind: Kind::Solid, span: of.map(|p| p.span.clone()), tris: Vec::new(), bone: None }
            }).collect();
            part.iter().enumerate().for_each(|(t, p)| parts[*p as usize].tris.push(t as u32));
            for p in parts.iter_mut().filter(|p| p.mat.is_empty()) {
                p.mat = p.tris.first().and_then(|t| slot.get(*t as usize)).and_then(|s| b.finished.mats.get(*s as usize)).cloned().unwrap_or_default();
            }
            name_them(&mut parts, text, &mesh);
            let (region, regions) = thirds(&mesh);
            Body { name: b.finished.name.clone(), key: b.key, parts, part, region, regions, figure: None, mats: b.finished.mats.clone(), made_of: OnceLock::new(), file: File::Asset(b.clone()), mesh }
        })
    }

    pub fn figure(m: &Made, r: Option<&FigureRecipe>, text: &str) -> Arc<Body> {
        Body::of_figure(&m.figure, m.key, r, text)
    }

    pub fn of_figure(f: &Arc<Figure>, key: [u8; 32], r: Option<&FigureRecipe>, text: &str) -> Arc<Body> {
        kept(named(&key, text), || {
            let mesh = f.mesh.clone();
            let slot = mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; mesh.faces()]);
            let of = r.filter(|r| f.parts.len() >= r.parts.len() + r.clothes.len() + f.hairy.len() && r.base.is_none()).and_then(|r| mesh.u32s("part").filter(|p| p.len() == mesh.faces()).map(|p| (r, p.to_vec())));
            let (mut part, mut parts) = match of {
                Some((r, part)) => {
                    let n = f.parts.len().max(part.iter().max().map_or(0, |x| *x as usize + 1));
                    let first = f.parts.len() - f.hairy.len() - r.parts.len();
                    let worn = f.dress as usize;
                    let parts = (0..n).map(|i| {
                        let mat = f.parts.get(i).cloned().unwrap_or_default();
                        let (kind, span, mat) = if i >= first && i < first + r.parts.len() {
                            let p = &r.parts[i - first];
                            (if crate::cloth::uv_of(&p.part.shape) == crate::recipe::Uv::Kept { Kind::Cloth } else { Kind::Solid }, Some(p.part.span.clone()), p.part.mat.clone())
                        } else if (worn..worn + r.clothes.len()).contains(&i) {
                            let c = &r.clothes[i - worn];
                            (Kind::Cloth, Some(c.span.clone()), c.mat.clone())
                        } else if let Some(p) = i.checked_sub(worn + r.clothes.len()).and_then(|k| r.panels.get(k)) {
                            (Kind::Solid, Some(p.span.clone()), p.mat.clone())
                        } else {
                            (Kind::Own, None, mat)
                        };
                        Piece { name: String::new(), mat, kind, span, tris: Vec::new(), bone: None }
                    }).collect();
                    (part, parts)
                }
                // A file's: what is of one material is one part.
                None => (slot.clone(), (0..f.mats.len().max(slot.iter().max().map_or(1, |x| *x as usize + 1))).map(|i| Piece { name: String::new(), mat: f.mats.get(i).cloned().unwrap_or_default(), kind: Kind::Own, span: None, tris: Vec::new(), bone: None }).collect::<Vec<_>>()),
            };
            part.iter().enumerate().for_each(|(t, p)| parts[*p as usize].tris.push(t as u32));
            for p in &mut parts {
                if p.mat.is_empty() {
                    let named = mesh.u32s("named");
                    p.mat = p.tris.first().and_then(|t| named.and_then(|n| f.named.get(n[*t as usize] as usize)).or(f.mats.get(slot[*t as usize] as usize))).cloned().unwrap_or_default();
                }
            }
            // What a body is made of is one part by its stuff: hair is hair, not a hundred locks.
            for i in 1..parts.len() {
                if parts[i].kind != Kind::Own || parts[i].mat.is_empty() { continue }
                if let Some(k) = (0..i).find(|k| parts[*k].kind == Kind::Own && parts[*k].mat == parts[i].mat && !parts[*k].tris.is_empty()) {
                    let of = std::mem::take(&mut parts[i].tris);
                    of.iter().for_each(|t| part[*t as usize] = k as u32);
                    parts[k].tris.extend(of);
                }
            }
            for p in &mut parts {
                let held = |t: &u32| mesh.face_verts(*t as usize).iter().all(|v| f.skin[*v as usize][0].1 > 0.999);
                let bone = p.tris.first().map(|t| f.skin[mesh.face_verts(*t as usize)[0] as usize][0].0);
                p.bone = bone.filter(|b| p.tris.iter().all(|t| held(t) && mesh.face_verts(*t as usize).iter().all(|v| f.skin[*v as usize][0].0 == *b))).map(|b| b as usize);
            }
            name_them(&mut parts, text, &mesh);
            let (region, regions) = places(f);
            Body { name: f.name.clone(), key, parts, part, region, regions, figure: Some(f.clone()), mats: f.mats.clone(), made_of: OnceLock::new(), file: File::Figure(f.clone()), mesh }
        })
    }

    /// Its materials, pictures and all, read once.
    pub fn materials(&self) -> Arc<Vec<Material>> {
        crate::threads::once_wide(&self.made_of, || {
            let of = |f: &Figure| {
                let all = of_look(&f.look, &f.mats, &mut Vec::new());
                Arc::new(self.mats.iter().map(|n| all.iter().find(|m| m.name == *n).cloned().unwrap_or_else(|| by_name(n))).map(Material::ready).collect::<Vec<_>>())
            };
            let within = |m: &Arc<crate::tex::Maps>| {
                fn go(m: &crate::tex::Maps) -> Arc<crate::tex::Maps> {
                    Arc::new(crate::tex::Maps { out: crate::tex::Out::Glb, others: m.others.iter().map(|m| go(m)).collect(), ..m.clone() })
                }
                go(m)
            };
            match &self.file {
                File::Asset(b) => {
                    let whole = b.finished.maps.as_ref().filter(|m| !m.out.within()).map(|m| crate::tex::stuff::dressed(crate::gltf::write_glb(&crate::finish::Finished { maps: Some(within(m)), ..b.finished.clone() }), &b.stuffs));
                    match Figure::read(whole.as_ref().unwrap_or(&b.glb), &self.name) {
                        Ok(f) => of(&f),
                        Err(_) => Arc::new(self.mats.iter().map(|n| by_name(n)).collect()),
                    }
                }
                File::Figure(f) => match &f.maps {
                    Some(m) => match Figure::read(&crate::rig::glb::write(&Figure { maps: Some(within(m)), clips: Vec::new(), ..(**f).clone() }), &self.name) {
                        Ok(f) => of(&f),
                        Err(_) => of(f),
                    },
                    None => of(f),
                },
            }
        }).clone()
    }

    /// Whether its recipe painted it: then its colour layer is no colour.
    pub fn painted(&self) -> bool {
        match &self.file { File::Asset(b) => b.finished.maps.is_some() || !b.finished.worn.is_empty(), File::Figure(f) => f.painted().is_some() }
    }

    pub fn height(&self) -> f32 {
        self.mesh.bounds().map_or(0., |(a, b)| b[2] - a[2])
    }

    /// Its longest side.
    pub fn size(&self) -> f32 {
        self.mesh.bounds().map_or(0., |(a, b)| (0..3).map(|k| b[k] - a[k]).fold(0., f32::max))
    }

    /// The figure standing as a clip has it at a time; at rest with none.
    pub fn stand(&self, at: Option<(&str, f32)>) -> Result<Stand, String> {
        let Some((clip, time)) = at else { return Ok(Stand { mesh: self.mesh.clone(), bones: self.figure.as_ref().map(|f| globals(&f.joints, &f.rest())).unwrap_or_default() }) };
        let f = self.figure.as_ref().ok_or_else(|| format!("{} has no bones, so no clip", self.name))?;
        let c = f.clip(clip).ok_or_else(|| {
            let all: Vec<&str> = f.clips.iter().map(|c| c.name.as_str()).collect();
            match crate::nearest(clip, &all) {
                Some(n) => format!("{} has no clip {clip:?}; did you mean {n:?}?", self.name),
                None if all.is_empty() => format!("{} has no clips; leave `clip` out", self.name),
                None => format!("{} has no clip {clip:?}; it has {}", self.name, all.join(", ")),
            }
        })?;
        Ok(self.posed(f, &c.at(time), &amounts(c, time)))
    }

    pub fn posed(&self, f: &Figure, pose: &[Trs], amounts: &[f32]) -> Stand {
        Stand { mesh: f.posed_mesh(pose, amounts), bones: globals(&f.joints, pose) }
    }

    /// The parts a word means: a part's name, a material's, `body` (its own skin), `line 12`, a
    /// place of the body, or `all`.
    pub fn find(&self, what: &str) -> Result<Vec<usize>, String> {
        let used = |i: &usize| !self.parts[*i].tris.is_empty();
        let by = |f: &dyn Fn(&Piece) -> bool| (0..self.parts.len()).filter(used).filter(|i| f(&self.parts[*i])).collect::<Vec<_>>();
        let low = what.trim().to_lowercase();
        let line = low.strip_prefix("line").map(|n| n.trim_start_matches([' ', ':'])).and_then(|n| n.parse::<u32>().ok());
        let tries: [Vec<usize>; 6] = [
            by(&|p| p.name.to_lowercase() == low),
            if let Some(l) = line { by(&|p| p.span.as_ref().is_some_and(|s| s.line == l)) } else { Vec::new() },
            by(&|p| p.mat.to_lowercase() == low),
            if matches!(low.as_str(), "body" | "skin") { let own = by(&|p| p.kind == Kind::Own); let skin: Vec<usize> = own.iter().copied().filter(|i| !["eye", "hair", "teeth", "lash", "brow", "tongue"].iter().any(|w| self.parts[*i].mat.to_lowercase().contains(w))).collect(); if skin.is_empty() { own } else { skin } } else { Vec::new() },
            if low == "all" { by(&|_| true) } else { Vec::new() },
            // `plate` for `plate_l` and `plate_r`.
            by(&|p| p.name.to_lowercase().strip_prefix(&low).is_some_and(|r| r.starts_with(['_', '#']))),
        ];
        if let Some(t) = tries.into_iter().find(|t| !t.is_empty()) {
            return Ok(t);
        }
        let mut all: Vec<&str> = self.parts.iter().filter(|p| !p.tris.is_empty()).map(|p| p.name.as_str()).collect();
        all.dedup();
        let near = crate::nearest(what, &all).map(|n| format!("; did you mean {n:?}?"));
        let more = all.len().saturating_sub(24);
        all.truncate(24);
        Err(format!("{} has no part {what:?}{}; it has {}{}", self.name, near.unwrap_or_default(), all.join(", "), if more > 0 { format!(" and {more} more") } else { String::new() }))
    }
}

/// A body as it stands at one moment.
pub struct Stand {
    pub mesh: Mesh,
    pub bones: Vec<Trs>,
}

impl Stand {
    pub fn tri(&self, t: usize) -> [V3; 3] {
        std::array::from_fn(|k| self.mesh.positions[self.mesh.corner_verts[t * 3 + k] as usize])
    }

    pub fn tris(&self, of: &[u32]) -> Vec<[V3; 3]> {
        of.iter().map(|t| self.tri(*t as usize)).collect()
    }
}

/// The face shapes at a time of a clip.
pub fn amounts(c: &crate::rig::Clip, time: f32) -> Vec<f32> {
    if c.morphs.is_empty() {
        return Vec::new();
    }
    let f = (time * c.fps).clamp(0., c.morphs.len().saturating_sub(1) as f32);
    let i = f.floor() as usize;
    let j = (i + 1).min(c.morphs.len() - 1);
    c.morphs[i].iter().zip(&c.morphs[j]).map(|(a, b)| a + (b - a) * (f - i as f32)).collect()
}

// ------------------------------------------------------------------ names

/// What the recipe calls the thing its line puts there: the first word given to `add(`, or the
/// call itself (`box`, `lathe`).
fn word(text: &str, at: &Span) -> Option<String> {
    let from: usize = text.split_inclusive('\n').take(at.line.checked_sub(1)? as usize).map(str::len).sum();
    let line = text.get(from..)?;
    let skip: usize = line.chars().take(at.col.saturating_sub(1) as usize).map(char::len_utf8).sum();
    let rest = line.get(skip..)?;
    let open = rest.find('(')?;
    let call = rest[..open].rsplit('.').next()?.trim();
    let clean = |s: &str| s.chars().all(|c| c.is_ascii_alphanumeric() || c == '_') && s.chars().next().is_some_and(|c| c.is_ascii_alphabetic());
    if !matches!(call, "add" | "wear") {
        return Some(call.to_string()).filter(|c| clean(c) && c.len() > 1);
    }
    // Into the argument, past `shape =`.
    let mut arg = rest[open + 1..].trim_start();
    if let Some(a) = arg.strip_prefix("shape") {
        arg = a.trim_start().strip_prefix('=').map_or(arg, str::trim_start);
    }
    let end = arg.find(|c: char| !(c.is_ascii_alphanumeric() || c == '_' || c == '.')).unwrap_or(arg.len());
    let name = arg[..end].trim_end_matches('.');
    // `solid.box(..)` is a box; `plate.bend(..)` is still the plate.
    let mut words = name.split('.');
    let first = words.next()?;
    let pick = if matches!(first, "solid" | "cloth" | "sculpt") { words.next()? } else { first };
    Some(pick.to_string()).filter(|c| clean(c) && c.len() > 1)
}

/// A side a piece is wholly on: left is +X.
fn side(lo: V3, hi: V3) -> &'static str {
    let mid = (lo[0] + hi[0]) / 2.;
    if mid.abs() < 0.15 * (hi[0] - lo[0]).max(0.02) { "" } else if mid > 0. { "_l" } else { "_r" }
}

fn name_them(parts: &mut [Piece], text: &str, mesh: &Mesh) {
    let plain: Vec<String> = parts.iter().map(|p| {
        let mat = crate::tex::bare(&p.mat).to_string();
        let said = p.span.as_ref().and_then(|s| word(text, s));
        match said {
            // One word of the kit says little: with what it is made of.
            Some(w) if matches!(w.as_str(), "box" | "span" | "sheet" | "ring" | "band" | "rod" | "bar" | "pipe" | "disc" | "curve" | "path" | "lathe" | "tube" | "cyl" | "cylinder" | "ball" | "sphere" | "wear" | "shape" | "part" | "prism" | "extrude" | "union" | "mesh" | "join" | "hull" | "torus" | "wedge" | "cone" | "loft" | "sweep") && !mat.is_empty() => format!("{mat}_{w}"),
            Some(w) => w,
            None if mat.is_empty() => "part".into(),
            None => mat,
        }
    }).collect();
    let boxes: Vec<(V3, V3)> = parts.iter().map(|p| p.tris.iter().flat_map(|t| mesh.face_verts(*t as usize)).fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), v| {
        let q = mesh.positions[*v as usize];
        (std::array::from_fn(|k| a[k].min(q[k])), std::array::from_fn(|k| b[k].max(q[k])))
    })).collect();
    let mut count: HashMap<&str, usize> = HashMap::new();
    plain.iter().zip(parts.iter()).filter(|(_, p)| !p.tris.is_empty()).for_each(|(n, _)| *count.entry(n).or_default() += 1);
    // Of several of one name each says its side: `both=True` puts a `plate_l` on the right too.
    let sided: Vec<String> = plain.iter().enumerate().map(|(i, n)| if count.get(n.as_str()).is_some_and(|c| *c > 1) && !parts[i].tris.is_empty() {
        let side = side(boxes[i].0, boxes[i].1);
        if side.is_empty() { n.clone() } else { format!("{}{side}", n.strip_suffix("_l").or(n.strip_suffix("_r")).unwrap_or(n)) }
    } else { n.clone() }).collect();
    let mut seen: HashMap<String, usize> = HashMap::new();
    let mut again: HashMap<String, usize> = HashMap::new();
    sided.iter().zip(parts.iter()).filter(|(_, p)| !p.tris.is_empty()).for_each(|(n, _)| *seen.entry(n.clone()).or_default() += 1);
    for (p, n) in parts.iter_mut().zip(sided) {
        p.name = if seen.get(&n).copied().unwrap_or(0) > 1 && !p.tris.is_empty() {
            let k = again.entry(n.clone()).or_default();
            *k += 1;
            format!("{n}#{k}")
        } else {
            n
        };
    }
}

// ------------------------------------------------------------------ places

/// Where on a body a bone is, in one word.
pub fn place_of(bone: &str) -> Option<&'static str> {
    let n = crate::rig::moved::plain(bone);
    let l = n.ends_with("_l");
    Some(match n.trim_end_matches("_l").trim_end_matches("_r") {
        "head" => "head",
        x if x.starts_with("neck") => "neck",
        "spine_03" | "spine_04" | "spine_05" => "chest",
        "spine_01" | "spine_02" => "waist",
        "pelvis" => "hips",
        "clavicle" => if l { "shoulder_l" } else { "shoulder_r" },
        "upperarm" => if l { "upperarm_l" } else { "upperarm_r" },
        "lowerarm" => if l { "forearm_l" } else { "forearm_r" },
        "hand" => if l { "hand_l" } else { "hand_r" },
        "thigh" => if l { "thigh_l" } else { "thigh_r" },
        "calf" => if l { "shin_l" } else { "shin_r" },
        "foot" | "ball" => if l { "foot_l" } else { "foot_r" },
        x if ["thumb", "index", "middle", "ring", "pinky"].iter().any(|f| x.starts_with(f)) => if l { "hand_l" } else { "hand_r" },
        _ => return None,
    })
}

fn places(f: &Figure) -> (Vec<u8>, Vec<String>) {
    let mut names: Vec<String> = Vec::new();
    let mut slot = |n: &str| names.iter().position(|x| x == n).unwrap_or_else(|| { names.push(n.to_string()); names.len() - 1 }) as u8;
    let known = f.joints.iter().filter(|j| place_of(&j.name).is_some()).count() >= 6;
    let of: Vec<u8> = (0..f.joints.len()).map(|j| {
        if !known {
            // No body of a kind known: its own bones say, the first 200 of them.
            return slot(if j < 200 { &f.joints[j].name } else { "rest" });
        }
        let mut at = Some(j);
        while let Some(k) = at {
            if let Some(p) = place_of(&f.joints[k].name) {
                return slot(p);
            }
            at = f.joints[k].parent;
        }
        slot("root")
    }).collect();
    let region = (0..f.mesh.faces()).map(|t| {
        let v = f.mesh.face_verts(t);
        // The bone two of its corners hang on, or the first's.
        let b = [0, 1, 2].map(|k| of[f.skin[v[k] as usize][0].0 as usize]);
        if b[1] == b[2] { b[1] } else { b[0] }
    }).collect();
    (region, names)
}

/// An asset's thirds, along its longest side.
fn thirds(m: &Mesh) -> (Vec<u8>, Vec<String>) {
    let (lo, hi) = m.bounds().unwrap_or_default();
    let size: V3 = sub(hi, lo);
    let tall = size[2] * 1.3 >= size[0].max(size[1]);
    let (k, names) = if tall { (2, ["bottom", "middle", "top"]) } else if size[0] >= size[1] { (0, ["right", "middle", "left"]) } else { (1, ["front", "middle", "back"]) };
    let region = (0..m.faces()).map(|t| {
        let c = m.face_verts(t).iter().map(|v| m.positions[*v as usize][k]).sum::<f32>() / 3.;
        (((c - lo[k]) / size[k].max(1e-9) * 3.) as u8).min(2)
    }).collect();
    (region, names.map(str::to_string).to_vec())
}

/// Points spread evenly over triangles, the same each time, each with its triangle's way out.
pub fn sprinkle(tris: &[[V3; 3]], most: usize) -> Vec<(V3, V3, u32)> {
    let area: Vec<f32> = tris.iter().map(|t| len(cross(sub(t[1], t[0]), sub(t[2], t[0]))) / 2.).collect();
    let whole: f64 = area.iter().map(|a| *a as f64).sum();
    if whole <= 0. || !whole.is_finite() || most == 0 {
        return Vec::new();
    }
    let step = whole / most as f64;
    let (mut run, mut next, mut out) = (0f64, step / 2., Vec::with_capacity(most));
    for (i, t) in tris.iter().enumerate() {
        run += area[i] as f64;
        while next < run && out.len() < most {
            // A place in the triangle, by the count: spread, and never by chance.
            let n = out.len() as f32;
            let (mut a, mut b) = ((n * 0.754_877_7).fract(), (n * 0.569_840_3).fract());
            if a + b > 1. {
                (a, b) = (1. - a, 1. - b);
            }
            let p = add(t[0], add(mul(sub(t[1], t[0]), a), mul(sub(t[2], t[0]), b)));
            out.push((p, relay_mesh::math::unit(cross(sub(t[1], t[0]), sub(t[2], t[0]))), i as u32));
            next += step;
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_part_is_called_what_the_recipe_calls_it() {
        let text = "f = Figure('SK_X')\nf.add(plate_l, 'Gold')\n  f.add(solid.box((1, 1, 1)), 'Steel')\na.lathe([(0, 0)], 'Clay')\nf.add(\n    shape = halo(3),\n    mat = 'Gold')\nf.add(helm.bend(3), 'X')\n";
        let at = |line, col| word(text, &Span { file: String::new(), line, col });
        assert_eq!(at(2, 1).as_deref(), Some("plate_l"));
        assert_eq!(at(3, 3).as_deref(), Some("box"));
        assert_eq!(at(4, 1).as_deref(), Some("lathe"));
        assert_eq!(at(5, 1).as_deref(), Some("halo"));
        assert_eq!(at(8, 1).as_deref(), Some("helm"));
        assert_eq!(at(99, 1), None);
        assert_eq!(at(0, 0), None);
    }

    #[test]
    fn points_are_spread_by_area_and_the_same_each_time() {
        let t = [[[0., 0., 0.], [1., 0., 0.], [0., 1., 0.]], [[5., 0., 0.], [8., 0., 0.], [5., 3., 0.]]];
        let p = sprinkle(&t, 100);
        assert_eq!(p.len(), 100);
        assert_eq!(p.iter().filter(|p| p.2 == 0).count(), 10);
        assert!(sprinkle(&[[[0.; 3]; 3]], 10).is_empty() && sprinkle(&[[[f32::NAN; 3]; 3]], 10).is_empty());
    }
}
