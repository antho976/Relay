//! The `render` call: a recipe's `render(..)` by its name, or a picture asked for on the spot, of
//! a recipe's assets and figures or of files. The same picture asked for again is not drawn again.

use super::ask::{Ask, Floor, MatAsk, Sources, ThingAsk, Tiled, WorldAsk};
use crate::fx::{FxAsk, Said};
use super::draw::{draw, Given};
use super::light::World;
use super::keep;
use super::material::{Material, Picture};
use super::shoot::Print;
use crate::rig::calls::is_figure_file;
use crate::finish::Finished;
use crate::rig::Figure;
use crate::tex::{Kind, Maps, Out};
use crate::service::{fail, inside, write_atomic, Service};
use crate::want::{enough, Left, Want};
use rayon::prelude::*;
use relay_mesh::math::Xf;
use serde_json::{json, Map, Value};
use std::cell::RefCell;
use std::collections::HashMap;
use std::path::Path;
use std::sync::Arc;

type Answer = Result<Value, Value>;

/// Said to the key of a picture, so one drawn by another version is drawn again.
const DRAWN_BY: &str = "render 8";
/// The longer side of what an agent is shown, in pixels: about 800 tokens.
const SHOWN: usize = 768;

/// A figure as it is drawn, its key, and as it was made.
type Seen = (Arc<Figure>, [u8; 32], Arc<Figure>);
/// A clip that is shown: the key of its figure where that is a recipe's, the figure, its name.
type Shown = (Option<[u8; 32]>, Arc<Figure>, String);

/// What was read for one picture, each once, and what it all was, for its key.
struct Reader<'a> {
    service: &'a Service,
    root: &'a Path,
    rel: &'a str,
    seen: RefCell<blake3::Hasher>,
    pictures: RefCell<HashMap<String, Arc<Picture>>>,
    /// The tiles of covers, each once.
    laid: RefCell<HashMap<String, Arc<super::cover::Tile>>>,
    /// A draft: what is not painted yet is painted small.
    small: std::cell::Cell<bool>,
    /// Its figures as they are drawn, each with its key and as it was made: that is what is looked over for faults.
    made: RefCell<Vec<Seen>>,
    /// All of a figure is shown, on a picture so many pixels long: it is painted no larger than can be seen there.
    shown: std::cell::Cell<Option<u32>>,
    /// What it is told of that.
    told: RefCell<Vec<String>>,
    /// All of each figure is made, whatever of it is seen.
    all: bool,
    /// The clips of its figures that were not made for it.
    left: &'a RefCell<Left>,
}

impl Reader<'_> {
    fn bytes(&self, rel: &str) -> Result<Vec<u8>, String> {
        let p = inside(self.root, rel).map_err(|e| e["error"]["message"].as_str().unwrap_or("not in the worktree").to_string())?;
        let b = std::fs::read(&p).map_err(|e| format!("{rel}: {e}"))?;
        self.seen.borrow_mut().update(blake3::hash(&b).as_bytes());
        Ok(b)
    }

    fn picture(&self, rel: &str) -> Result<Arc<Picture>, String> {
        if let Some(p) = self.pictures.borrow().get(rel) {
            return Ok(p.clone());
        }
        let p = Arc::new(Picture::read(&self.bytes(rel)?).map_err(|e| format!("{rel}: {e}"))?);
        self.pictures.borrow_mut().insert(rel.into(), p.clone());
        Ok(p)
    }

    /// A tile of the recipe, painted, by its name.
    fn tile(&self, recipe: Option<&crate::recipe::Recipe>, name: &str) -> Result<Tiled, String> {
        let r = recipe.ok_or_else(|| format!("tile {name:?} is of a recipe, and {} is none", self.rel))?;
        let t = r.tiles.iter().find(|t| t.name == name).ok_or_else(|| {
            let all: Vec<&str> = r.tiles.iter().map(|t| t.name.as_str()).collect();
            match crate::starlib::nearest(name, &all) {
                Some(n) => format!("{} has no tile {name:?}; did you mean {n:?}?", self.rel),
                None if all.is_empty() => format!("{} has no tiles; tex.tile({name:?}, tex.like(\"stone\"), metres=1) makes one", self.rel),
                None => format!("{} has no tile {name:?}; it has {}", self.rel, all.join(", ")),
            }
        })?;
        self.seen.borrow_mut().update(serde_json::to_string(t).expect("tile").as_bytes());
        let m = self.service.engine.tile(t).0;
        let mut out: [Option<Arc<Picture>>; 4] = Default::default();
        for (o, k) in out.iter_mut().zip([Kind::Color, Kind::Normal, Kind::Orm, Kind::Glow]) {
            let Some(b) = m.get(k) else { continue };
            let id = format!("tile {name} {k:?}");
            let had = self.pictures.borrow().get(&id).cloned();
            *o = Some(match had {
                Some(p) => p,
                None => {
                    let p = Arc::new(Picture::read(b)?);
                    self.pictures.borrow_mut().insert(id, p.clone());
                    p
                }
            });
        }
        let grain = m.grain.zip(m.get(Kind::Grain)).and_then(|([metres, strength], b)| crate::tex::grain::Laid::new(b, metres, strength)).map(Arc::new);
        Ok((out, t.metres as f32, grain))
    }

    /// A tile as a cover or water reads it: small ones of it for what is far off.
    fn wide_tile(&self, recipe: &crate::recipe::Recipe, rel: &str, name: &str, holes: bool) -> Result<Arc<super::cover::Tile>, String> {
        let id = format!("{rel} {name}");
        if let Some(t) = self.laid.borrow().get(&id) { return Ok(t.clone()) }
        let t = recipe.tiles.iter().find(|t| t.name == name).ok_or("a cover without its tile")?;
        self.seen.borrow_mut().update(serde_json::to_string(t).expect("tile").as_bytes());
        let small = crate::tex::Tile { size: t.size.min(256), ..t.clone() };
        let of = self.service.engine.laid(if self.small.get() { &small } else { t }, holes)?;
        self.laid.borrow_mut().insert(id, of.clone());
        Ok(of)
    }

    /// Lays a recipe's covers on the materials that have their names.
    fn cover(&self, recipe: &crate::recipe::Recipe, rel: &str, mats: &mut [Material]) -> Result<(), String> {
        // The covers' pictures unpacked beside each other; what follows finds them there.
        let asked: Vec<&crate::tex::Tile> = {
            let names: Vec<&String> = mats.iter().filter_map(|m| recipe.covers.iter().find(|c| c.name == m.name)).flat_map(|c| c.coats.iter().map(|k| &k.tile)).collect();
            let had = self.laid.borrow();
            recipe.tiles.iter().filter(|t| names.contains(&&t.name) && !had.contains_key(&format!("{rel} {}", t.name))).collect()
        };
        let (engine, small) = (&self.service.engine, self.small.get());
        asked.par_iter().try_for_each(|t| engine.laid(&crate::tex::Tile { size: if small { t.size.min(256) } else { t.size }, ..(*t).clone() }, false).map(|_| ()))?;
        let rain = recipe.place.as_ref().and_then(|p| p.rain).unwrap_or(0.) as f32;
        for m in mats {
            // What is no cover is wetted as it is: darker as it is rough, and smoother.
            if rain > 0. && m.glass <= 0. && m.emit == [0.; 3] && !recipe.covers.iter().any(|c| c.name == m.name) && !recipe.waters.iter().any(|w| w.name == m.name) {
                let k = (rain * 1.6).min(1.);
                let by = 1. - 0.42 * k * (1. - m.metal) * if m.orm_map.is_some() { 0.7 } else { m.rough };
                (m.color, m.rough) = (m.color.map(|x| x * by), m.rough * (1. - 0.52 * k));
            }
            if let Some(w) = recipe.waters.iter().find(|w| w.name == m.name) {
                self.seen.borrow_mut().update(serde_json::to_string(w).expect("water").as_bytes());
                let tile = |name: &str| self.wide_tile(recipe, rel, name, w.falls && name == w.white);
                m.water = Some(super::water::Water::new(w, tile(&w.ripples)?, tile(&w.white)?));
                m.guessed = false;
                if w.falls { (m.holes, m.over, m.color_map, m.normal_map, m.orm_map) = (super::material::Holes::Blend, 0.5, None, None, None) } else {
                    m.tint_over(w.color.map(|c| c as f32), w.clear as f32);
                }
                continue
            }
            let Some(c) = recipe.covers.iter().find(|c| c.name == m.name) else {
                // A tile called T_Bark is what Bark is of, here as in a game.
                if let Some(t) = recipe.tiles.iter().find(|t| t.name.strip_prefix("T_") == Some(&m.name)).filter(|_| m.color_map.is_none() && m.glass <= 0.) {
                    let ([color, normal, orm, _], metres, grain) = self.tile(Some(recipe), &t.name)?;
                    let lay = |p: Option<Arc<Picture>>| p.map(|p| super::material::Laid::plain(p, 1. / metres.max(1e-6)));
                    (m.color_map, m.normal_map, m.orm_map) = (lay(color), lay(normal).map(|l| (l, 1.)), lay(orm));
                    (m.color, m.rough, m.metal, m.guessed) = ([1.; 3], 1., 1., false);
                    m.grain = grain.map(|g| (g, 1. / metres.max(1e-6)));
                }
                continue
            };
            self.seen.borrow_mut().update(serde_json::to_string(c).expect("a cover").as_bytes());
            let tiles = c.coats.iter().map(|k| self.wide_tile(recipe, rel, &k.tile, false)).collect::<Result<Vec<_>, _>>()?;
            (m.cover, m.metal, m.guessed, m.color_map, m.normal_map, m.orm_map) = (Some(super::cover::Cover::new(c, tiles)), 0., false, None, None, None);
        }
        Ok(())
    }

    /// An asset or a figure by its name, or a file.
    /// The model asked for; and where it has hair as strands, the same with those.
    /// `want`: what of it is seen.
    fn figure(&self, t: &ThingAsk, want: &Want) -> Result<(Arc<Figure>, Option<Arc<Figure>>), Value> {
        if is_figure_file(&t.of) {
            self.bytes(&t.of).map_err(fail)?;
            return self.service.figure(self.root, &t.of, None).map(|f| (f, None));
        }
        let (rel, name) = if t.of.ends_with(".star") {
            (t.of.as_str(), t.figure.as_deref().ok_or_else(|| fail(format!("{}: say which asset or figure of it with `figure`", t.of)))?)
        } else if is_figure_file(self.rel) {
            return Err(fail(format!("{:?} is not a file; `of` names a .glb, an .fbx, or a .star with `figure`", t.of)));
        } else {
            (self.rel, t.of.as_str())
        };
        let only = [name.to_string()];
        let (recipe, out) = if self.small.get() { self.service.build_small(self.root, rel, &only)? } else { let b = self.service.build(self.root, rel, &only)?; (b.0, b.1) };
        if let Some(i) = recipe.figures.iter().position(|f| f.name == name) {
            let recipe = match self.shown.get() {
                Some(px) if recipe.figures[i].texture.is_some() => { let mut r = crate::recipe::Recipe::clone(&recipe); if let Some(t) = &mut r.figures[i].texture { t.shown = Some(px) } Arc::new(r) }
                _ => recipe,
            };
            let m = self.service.body(self.root, &recipe, name, if self.all { &Want::All } else { want }, self.left)?;
            self.seen.borrow_mut().update(&m.key);
            if m.draft { self.told.borrow_mut().push(format!("{name} is a draft: cloth that had to fall anew fell as a coarser sheet, so its folds are not the ones it will have, nothing is mended where it comes through in a pose, and its hair hangs still. Without draft it is made whole")) }
            if let (Some(t), Some(on)) = (recipe.figures[i].texture.as_ref().filter(|t| t.shown.is_some() && !self.small.get()), m.figure.painted().map(|p| p.said.size)) {
                if on < t.size { self.told.borrow_mut().push(format!("{name} is painted at {on} px here, all that a picture of this size can show of its {}: a nearer or larger one, and its file, have it whole", t.size)) }
            }
            // With the strips that stand for its hair in a game; and once more with the hair itself.
            let key = |how: &str| self.which(&m.key, &format!("{name}{how}"));
            let whole = if m.figure.maps.is_none() && m.figure.grooms.is_empty() { m.figure.clone() } else {
                keep::figure(key(""), || match &m.figure.maps {
                    Some(maps) => super::filed::filed(&m.figure, within(maps), name).map(Arc::new),
                    None => Ok(Arc::new(Figure { grooms: Vec::new(), ..(*m.figure).clone() })),
                }).map_err(fail)?
            };
            self.made.borrow_mut().push((whole.clone(), m.key, m.figure.clone()));
            if m.figure.grooms.is_empty() || t.cards == Some(true) && !m.draft { return Ok((whole, None)) }
            let combed = keep::figure(key(" by the strand"), || Ok::<_, String>(Arc::new(crate::groom::kept(whole.in_strands(), &m.figure, m.figure.grooms.clone())))).map_err(fail)?;
            return Ok((whole, Some(combed)));
        }
        let Some(o) = out.iter().find(|o| o.name == name) else {
            let all: Vec<&str> = recipe.assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.as_str()).chain(recipe.figures.iter().map(|f| f.name.as_str())).collect();
            return Err(fail(match crate::starlib::nearest(name, &all) {
                Some(n) => format!("{rel} makes no {name:?}; did you mean {n:?}?"),
                None => format!("{rel} makes no {name:?}; it makes {}", all.join(", ")),
            }));
        };
        self.seen.borrow_mut().update(&o.built.key);
        keep::figure(self.which(&o.built.key, name), || {
            let beside = o.built.finished.maps.as_ref().filter(|m| !m.out.within());
            let whole = beside.map(|m| crate::tex::stuff::dressed(crate::gltf::write_glb(&Finished { maps: Some(within(m)), ..o.built.finished.clone() }), &o.built.stuffs));
            let mut f = Figure::read(whole.as_ref().unwrap_or(&o.built.glb), name)?;
            if let Some(a) = recipe.assets.iter().find(|a| a.name == name && a.texture.is_some()) {
                named_again(&mut f, &o.built.finished.mesh, a);
            }
            Ok::<_, String>(Arc::new(f))
        }).map(|f| (f, None)).map_err(fail)
    }

    /// What was built, by which it is known once it is read.
    fn which(&self, built: &[u8; 32], name: &str) -> [u8; 32] {
        *blake3::Hasher::new().update(built).update(&[self.small.get() as u8]).update(name.as_bytes()).finalize().as_bytes()
    }
}

/// Gives a painted asset's faces the names of what the recipe made them of: its file has but the one material they
/// were painted on, and `at="Wick"` is still to be found.
fn named_again(f: &mut Figure, own: &relay_mesh::Mesh, asset: &crate::recipe::AssetRecipe) {
    let Some(part) = own.u32s("part") else { return };
    let mats = crate::build::slots(asset);
    let of: Vec<u32> = part.iter().map(|p| asset.parts.get(*p as usize).map_or(u32::MAX, |p| crate::build::slot_of(&mats, p)[0])).collect();
    named_as(f, own, &of, mats);
}

/// The same for anything: each face of `f` has the name that the face in its place has in `own`, `of` its number in `names`.
fn named_as(f: &mut Figure, own: &relay_mesh::Mesh, of: &[u32], names: Vec<String>) {
    if own.corner_verts.len() != own.faces() * 3 || names.is_empty() { return }
    let mid = |m: &relay_mesh::Mesh, t: &[u32; 3]| -> [i64; 3] { std::array::from_fn(|k| (t.iter().map(|v| m.positions[*v as usize][k] as f64).sum::<f64>() * 3e4).round() as i64) };
    let by: std::collections::HashMap<[i64; 3], u32> = own.corner_verts.as_chunks::<3>().0.iter().zip(of).map(|(t, p)| (mid(own, t), *p)).collect();
    let of: Vec<u32> = f.mesh.corner_verts.as_chunks::<3>().0.iter().map(|t| by.get(&mid(&f.mesh, t)).copied().unwrap_or(u32::MAX)).collect();
    f.mesh.set_layer("named", relay_mesh::Domain::Face, relay_mesh::Data::U32(Arc::new(of)));
    f.named = names;
}

/// An effect of a recipe by its name.
fn fx_of(recipe: Option<&crate::recipe::Recipe>, rel: &str, name: &str) -> Result<FxAsk, String> {
    let all: Vec<&str> = recipe.iter().flat_map(|r| &r.effects).map(|e| e.name.as_str()).collect();
    let Some(e) = recipe.iter().flat_map(|r| &r.effects).find(|e| e.name == name) else {
        return Err(match crate::starlib::nearest(name, &all) {
            Some(n) => format!("{rel} has no effect {name:?}; did you mean {n:?}?"),
            None if all.is_empty() => format!("{rel} has no effects; effect({name:?}, \"orb\", at=\"hand_r\") makes one"),
            None => format!("{rel} has no effect {name:?}; it has {}", all.join(", ")),
        });
    };
    FxAsk::read(&Value::Object(e.ask.clone()), name)
}

/// What a model was painted with, in its file whatever the recipe says of the game's.
pub(crate) fn within(m: &Maps) -> Arc<Maps> {
    Arc::new(Maps { out: Out::Glb, others: m.others.iter().map(|m| within(m)).collect(), ..m.clone() })
}

/// What an ask says of materials, laid over what they are: `"*"` first, then each by its name.
fn dress(mats: &mut [Material], says: &[(String, MatAsk)], from: &Sources, used: &mut [bool]) -> Result<(), String> {
    for whole in [true, false] {
        for (i, (name, ask)) in says.iter().enumerate().filter(|(_, (n, _))| (n == "*") == whole) {
            for m in mats.iter_mut().filter(|m| whole || m.name == *name) {
                *m = ask.onto(m, from)?;
                used[i] = true;
            }
        }
    }
    Ok(())
}

fn plain(s: &str) -> String {
    s.chars().map(|c| if c.is_alphanumeric() || matches!(c, '_' | '-' | '.') { c } else { '_' }).collect::<String>().trim_matches('.').to_string()
}

/// `a/b.png` with something before its ending.
fn beside(out: &str, what: &str) -> String {
    format!("{}{what}", out.strip_suffix(".png").unwrap_or(out))
}

/// A picture as an agent is shown it: no larger than needed, over grey where nothing is.
fn shown(p: &Print, most: usize) -> (Vec<u8>, [usize; 2]) {
    let k = (most as f32 / p.size[0].max(p.size[1]) as f32).min(1.);
    let mut s = if k < 1. { p.smaller(p.size.map(|x| ((x as f32 * k).round() as usize).max(1))) } else { p.clone() };
    s.px.iter_mut().for_each(|c| {
        let left = 1. - c[3].clamp(0., 1.);
        (0..3).for_each(|k| c[k] += 0.18 * left);
        c[3] = 1.;
    });
    (s.png_soon(false), s.size)
}

/// The same part of a picture from elsewhere as `part` is of this one, as large as `to`, and beside it what was drawn.
fn paired(with: &[u8], part: [f32; 4], print: &Print) -> Result<Print, String> {
    let [w, h] = print.size;
    // Read no finer than it is shown, so that it does not glitter.
    let p = crate::review::cut::Plate::read(with, ((w as f32 / (part[2] - part[0])).max(h as f32 / (part[3] - part[1])).ceil() as usize).clamp(16, 16384))?;
    let at = |x: i32, y: i32| -> [f32; 4] {
        let c = p.rgba[y.clamp(0, p.h as i32 - 1) as usize * p.w + x.clamp(0, p.w as i32 - 1) as usize];
        let a = c[3] as f32 / 255.;
        [0, 1, 2, 3].map(|k| if k == 3 { a } else { super::material::to_linear(c[k] as f32 / 255.) * a })
    };
    let gap = (w / 128).max(2);
    let mut px = vec![[0.; 4]; (w * 2 + gap) * h];
    px.par_chunks_mut(w * 2 + gap).enumerate().for_each(|(y, row)| {
        for (x, q) in row[..w].iter_mut().enumerate() {
            let u = (part[0] + (part[2] - part[0]) * (x as f32 + 0.5) / w as f32) * p.w as f32 - 0.5;
            let v = (part[1] + (part[3] - part[1]) * (y as f32 + 0.5) / h as f32) * p.h as f32 - 0.5;
            let (i, j, s, t) = (u.floor() as i32, v.floor() as i32, u - u.floor(), v - v.floor());
            let c = [at(i, j), at(i + 1, j), at(i, j + 1), at(i + 1, j + 1)];
            *q = std::array::from_fn(|k| (c[0][k] * (1. - s) + c[1][k] * s) * (1. - t) + (c[2][k] * (1. - s) + c[3][k] * s) * t);
        }
        row[w + gap..].copy_from_slice(&print.px[y * w..(y + 1) * w]);
    });
    Ok(Print { size: [w * 2 + gap, h], px })
}

/// What a picture is of, read and in its place, for as many pictures as are wanted of it.
struct Set<'a> {
    reader: &'a Reader<'a>,
    given: &'a [Given],
    fx: &'a [FxAsk],
    world: &'a dyn Fn() -> Result<Option<World>, Value>,
    floor: Option<Material>,
    fresh: bool,
    /// It only stands where a finished one will ([`Service::soon`]).
    soon: bool,
    asked: std::cell::Cell<std::time::Instant>,
    recipe: Option<&'a crate::recipe::Recipe>,
}

/// The clips a strip or a film of it shows, each with its figure as that was made.
fn shown_clips(reader: &Reader, given: &[Given], ask: &Ask) -> Vec<Shown> {
    if ask.sheet.is_none() && ask.video.is_none() { return Vec::new() }
    let made = reader.made.borrow();
    let mut out: Vec<Shown> = Vec::new();
    for g in given.iter().filter(|g| !g.beside && g.ask.seen) {
        let Some(c) = g.clip(ask).ok().flatten() else { continue };
        let is = |f: &Arc<Figure>| Arc::ptr_eq(f, &g.figure) || g.combed.as_ref().is_some_and(|c| Arc::ptr_eq(f, c));
        let (key, f) = made.iter().find(|m| is(&m.0)).map_or((None, g.figure.clone()), |m| (Some(m.1), m.2.clone()));
        if !out.iter().any(|o| Arc::ptr_eq(&o.1, &f) && o.2 == c.name) { out.push((key, f, c.name.clone())) }
    }
    out
}

/// What keeps a clip from being exported, as `build` says it: a picture of it that looks well says so too.
fn faults(key: Option<[u8; 32]>, f: &Figure, clip: &str) -> Vec<String> {
    let key = key.map(|k| *blake3::Hasher::new().update(b"faults of a clip").update(&k).update(clip.as_bytes()).finalize().as_bytes());
    if let Some(v) = key.and_then(|k| crate::tex::shelf::said(&k)) { return serde_json::from_value(v).unwrap_or_default() }
    let Some(c) = f.clip(clip) else { return Vec::new() };
    let _now = crate::now::doing("", format!("{} {clip}: its faults looked for", f.name));
    let mut all = crate::rig::motion::measure(&f.unhaired(), c).findings;
    crate::rig::broken::with(&mut all, crate::rig::broken::one(f, c));
    let out: Vec<String> = all.iter().filter(|x| matches!(x.severity, crate::check::Severity::Error)).map(|x| format!("{} {clip}: {}: {}: {} (build fails on it)", f.name, x.check, x.message, x.fix)).collect();
    if let Some(k) = key { crate::tex::shelf::keep_said(&k, &json!(out)) }
    out
}

/// What is broken in the bodies as they stand in it; of a strip or a film, in the whole of its clips.
fn broken(given: &[Given], ask: &Ask, clips: &[Shown]) -> Vec<String> {
    if ask.sheet.is_some() || ask.video.is_some() { return clips.iter().flat_map(|(k, f, c)| faults(*k, f, c)).collect() }
    given.iter().filter(|g| !g.beside && g.ask.seen).flat_map(|g| g.clip(ask).ok().map_or(Vec::new(), |c| keep::broken(&g.figure, c, g.ask.time))).collect()
}

/// Pictures side by side in rows, no larger in all than one is shown to an agent.
fn together(all: &[Vec<u8>]) -> Result<(Vec<u8>, [usize; 2]), String> {
    let cols = (1..=all.len()).find(|c| c * c >= all.len()).unwrap_or(1);
    let wide = (SHOWN * 4 / 3) / cols;
    let all: Vec<crate::review::cut::Plate> = all.iter().map(|b| crate::review::cut::Plate::read(b, wide)).collect::<Result<_, _>>()?;
    let rows: Vec<&[crate::review::cut::Plate]> = all.chunks(cols).collect();
    let high: Vec<usize> = rows.iter().map(|r| r.iter().map(|p| p.h).max().unwrap_or(0) + 4).collect();
    let (w, h) = (cols * (wide + 4), high.iter().sum::<usize>());
    let mut px = vec![90u8; w * h * 3];
    let mut top = 0;
    for (r, high) in rows.iter().zip(&high) {
        for (i, p) in r.iter().enumerate() {
            for y in 0..p.h { for x in 0..p.w.min(wide) { let at = ((top + y) * w + i * (wide + 4) + x) * 3; px[at..at + 3].copy_from_slice(&p.rgba[y * p.w + x][..3]) } }
        }
        top += high;
    }
    Ok((crate::video::png_rgb(&px, [w, h]), [w, h]))
}

impl Service {
    pub(crate) fn op_render(&self, root: &Path, req: &Value) -> Answer {
        let soon = self.soon(root, req);
        let mut v = enough(Want::Still, |want, left| self.render(root, req, *want == Want::All, left))?;
        if let Some((_, secs)) = soon { v["draft_after_s"] = json!(secs) }
        Ok(v)
    }

    /// Whoever saved another shape waits for all that hangs on it to be made anew: until then a draft lies where the picture
    /// will, marked as one, and those who wait are told of it. Only of plain pictures, and where a draft is not said of at all.
    /// What it is told by; and after how many seconds it was there.
    fn soon(&self, root: &Path, req: &Value) -> Option<(crate::now::Shown, f64)> {
        let from = std::time::Instant::now();
        let rel = req["path"].as_str().or(req["recipe"].as_str()).filter(|r| !is_figure_file(r))?;
        let recipe = self.engine.recipe(rel, &Self::read_recipe(root, rel).ok()?.1).ok()?;
        let own = recipe.renders.iter().find(|r| req["name"].as_str().map_or(recipe.renders.len() == 1, |n| r.name == n)).map(|r| &r.ask);
        let has = |k: &str| req.get(k).or_else(|| own.and_then(|o| o.get(k))).filter(|v| !v.is_null());
        if ["draft", "video", "sheet", "beside", "relief", "sizes", "glow", "samples", "seconds"].iter().any(|k| has(k).is_some()) { return None }
        // One thing, or some: of a whole place a draft is no matter of seconds.
        let named = |v: &Value| v.as_str().or(v["of"].as_str()).map(str::to_string);
        let of: Vec<String> = match has("of") {
            Some(Value::Array(a)) => a.iter().filter_map(named).collect(),
            Some(v) => named(v).into_iter().collect(),
            None if recipe.place.is_none() => recipe.figures.iter().map(|f| f.name.clone()).chain(recipe.assets.iter().map(|a| a.name.clone())).collect(),
            None => return None,
        };
        if !self.engine.reshaped(Some(root), &recipe, &of) { return None }
        let _now = crate::now::doing(rel, "a draft of it, to look at meanwhile".into());
        let _clock = crate::now::clock("draft");
        let mut quick = req.clone();
        (quick["draft"], quick["soon"]) = (json!(true), json!(true));
        // What is wrong with it the finished one says, with all of it to go by.
        let v = self.render(root, &quick, false, &RefCell::default()).ok()?;
        let all: Vec<&Value> = v["pictures"].as_array().map_or_else(|| vec![&v], |a| a.iter().collect());
        let at: Vec<&str> = all.iter().filter_map(|p| p["path"].as_str()).collect();
        let mut faults: Vec<&str> = all.iter().flat_map(|p| p["findings"].as_array().into_iter().flatten()).filter_map(Value::as_str).collect();
        faults.dedup();
        let faults = if faults.is_empty() { String::new() } else { format!(" Wrong in it already: {}.", faults.join("; ")) };
        let secs = from.elapsed().as_secs_f64();
        let said = format!("a DRAFT is at {}: its shape and colours, roughly. Rough in it: paint is coarse and skin blotched, cloth that fell anew has other folds and may hide what will show from under it (a shirt's cuffs), nothing is mended where one thing comes through another, hair hangs still.{faults} It says nothing is right: the finished one does, and takes its place by itself", at.join(", "));
        Some((crate::now::shown(rel, said), (secs * 10.).round() / 10.))
    }

    fn render(&self, root: &Path, req: &Value, all: bool, left: &RefCell<Left>) -> Answer {
        let asked = std::time::Instant::now();
        let rel = req["path"].as_str().or(req["recipe"].as_str()).ok_or_else(|| fail("render needs path: a recipe, a .glb or an .fbx"))?;
        let mut own: Map<String, Value> = req.as_object().cloned().unwrap_or_default();
        let fresh = own.get("fresh") == Some(&json!(true));
        let soon = own.get("soon") == Some(&json!(true));
        let named = own.get("name").and_then(Value::as_str).map(str::to_string);
        for k in ["op", "root", "path", "recipe", "id", "name", "fresh", "soon"] {
            own.remove(k);
        }
        let reader = Reader { service: self, root, rel, seen: RefCell::new(blake3::Hasher::new()), pictures: Default::default(), laid: Default::default(), small: Default::default(), made: Default::default(), shown: Default::default(), told: Default::default(), all, left };
        let recipe = if is_figure_file(rel) { None } else {
            let (_, text) = Self::read_recipe(root, rel)?;
            Some(self.engine.recipe(rel, &text).map_err(|e| json!({"ok": false, "error": e}))?)
        };

        // One the recipe describes: what is said here goes over what is said there.
        let there: Vec<&str> = recipe.iter().flat_map(|r| &r.renders).map(|r| r.name.as_str()).collect();
        let pick = match &named {
            Some(n) if there.contains(&n.as_str()) => Some(n.as_str()),
            Some(n) if !own.contains_key("of") && !there.is_empty() => {
                return Err(fail(match crate::starlib::nearest(n, &there) {
                    Some(m) => format!("{rel} has no render {n:?}; did you mean {m:?}?"),
                    None => format!("{rel} has no render {n:?}; it has {}", there.join(", ")),
                }));
            }
            None if !own.contains_key("of") && there.len() == 1 => Some(there[0]),
            None if !own.contains_key("of") && there.len() > 1 => return Err(fail(format!("name one with name: {}", there.join(", ")))),
            _ => None,
        };
        let mut said = Map::new();
        if let Some(r) = recipe.iter().flat_map(|r| &r.renders).find(|r| Some(r.name.as_str()) == pick) {
            said = r.ask.clone();
        }
        // A draft of a picture the recipe has a size for is a small one all the same.
        if own.get("draft") == Some(&json!(true)) && !own.contains_key("size") {
            let small = |n: f64, top: f64| (n * (512. / top).min(1.)).round().max(16.);
            match said.get("size").cloned() {
                Some(Value::Number(n)) => { said.insert("size".into(), json!(small(n.as_f64().unwrap_or(512.), n.as_f64().unwrap_or(512.)))); }
                Some(Value::Array(a)) => {
                    let a: Vec<f64> = a.iter().filter_map(Value::as_f64).collect();
                    let top = a.iter().copied().fold(1., f64::max);
                    said.insert("size".into(), json!(a.iter().map(|x| small(*x, top)).collect::<Vec<_>>()));
                }
                _ => {}
            }
        }
        said.extend(own);
        let mut own_sky = false;
        // The place's own sky, unless other light is said; one that is said has its sun by the place's eye too.
        if let Some(p) = recipe.as_ref().and_then(|r| r.place.as_ref()) {
            if !said.keys().any(|k| matches!(k.as_str(), "light" | "env" | "sky" | "mood")) {
                if let Some(s) = p.sky.as_ref().filter(|_| !said.contains_key("of")) { said.insert("sky".into(), s.clone()); own_sky = true }
            } else if let (Some(s), Some(e)) = (said.get_mut("sky"), &p.eye) {
                if let Value::String(k) = s { *s = json!({"kind": k}); }
                if let Some(o) = s.as_object_mut() { o.entry("ahead").or_insert(json!(e.ahead())); }
            }
        }
        // A camera that is not told where to stand is the place's own eye.
        let free = match said.get("camera") { None | Some(Value::Null) => true, Some(Value::Object(o)) => !o.keys().any(|k| super::stand::PLACED.contains(&k.as_str())), _ => false };
        let lens = said.get("camera").is_none_or(|c| c.get("lens").is_none());
        // A picture of a place from somewhere else stands on its ground.
        let vale = recipe.as_ref().and_then(|r| r.place.as_ref()).filter(|_| !free && !said.contains_key("of"));
        let land = match vale { Some(p) => self.engine.some(Some(root), recipe.as_deref().expect("a place is a recipe's"), &[&p.land]).map_err(|e| json!({"ok": false, "error": e}))?.remove(&p.land), None => None };
        if let Some(e) = vale.and_then(|p| p.eye.as_ref()) { super::stand::own_eye(&mut said, e) }
        if let (Some(l), Some(p)) = (&land, vale) { super::stand::on_ground(&mut said, &l.finished.mesh, p.eye.as_ref().map_or(1.7, |e| e.up.clamp(0.1, 3.))) }
        let mut ask = Ask::read(&Value::Object(said)).map_err(fail)?;
        reader.small.set(ask.draft);
        // From where all of one figure is seen, and by every camera: of a nearer one or a film the paint is seen as large as it is.
        let whole = |c: &super::eye::View| c.from.is_none() && c.on.is_none() && c.near.is_none() && c.across.is_none() && c.fill <= 1.;
        let one = ask.of.len() == 1 && ask.video.is_none() && ask.sheet.is_none() && ask.part == super::ask::ALL;
        if one && whole(&ask.camera) && ask.cameras.iter().all(|c| whole(&c.1)) { reader.shown.set(ask.size.iter().max().copied()) }
        let mut stood: Option<String> = None;
        let mut hidden: Vec<String> = Vec::new();

        // What is in it.
        let mut things: Vec<(ThingAsk, Xf)> = Vec::new();
        // And what of it is there in many copies.
        let mut crowds: Vec<(ThingAsk, Arc<Vec<super::crowd::Twin>>)> = Vec::new();
        let mut fx = ask.effects.iter().map(|e| match e { Said::Here(a) => Ok((**a).clone()), Said::Named(n) => fx_of(recipe.as_deref(), rel, n) }).collect::<Result<Vec<_>, _>>().map_err(fail)?;
        for t in &ask.of {
            if recipe.iter().flat_map(|r| &r.effects).any(|e| e.name == t.of) {
                fx.push(fx_of(recipe.as_deref(), rel, &t.of).map_err(fail)?);
                continue;
            }
            if !t.of.ends_with(".star") || t.figure.is_some() {
                things.push((t.clone(), Xf::IDENTITY));
                continue;
            }
            // Another recipe whole: all it puts somewhere, or the one thing it makes.
            let (_, text) = Self::read_recipe(root, &t.of)?;
            let other = self.engine.recipe(&t.of, &text).map_err(|e| json!({"ok": false, "error": e}))?;
            let level = self.level(root, &other)?;
            let one = |name: &str| ThingAsk { figure: Some(name.to_string()), ..t.clone() };
            if !level.placed.is_empty() {
                things.extend(level.placed.iter().map(|p| (one(&p.mesh), Xf::at_rot(p.at, p.rot))));
                crowds.extend(level.strewn.iter().map(|s| (one(&s.mesh), s.twins.clone())));
                ask.spray.clone_from(&level.spray);
                continue;
            }
            let all: Vec<&str> = other.assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.as_str()).chain(other.figures.iter().map(|f| f.name.as_str())).collect();
            let [n] = all[..] else { return Err(fail(format!("{} puts nothing anywhere: say which of it, {{\"of\": {:?}, \"figure\": {:?}}}; it makes {}", t.of, t.of, all.first().unwrap_or(&"SM_X"), all.join(", ")))) };
            things.push((one(n), Xf::IDENTITY));
        }
        // Fire is brighter than a screen, as a sky is: with the tone that keeps a product's colours it is pink.
        if ask.own_tone && fx.iter().any(|a| a.kind == crate::fx::Kind::Orb || a.fiery && matches!(a.kind, crate::fx::Kind::Flame | crate::fx::Kind::Explosion)) { ask.tone = super::shoot::Tone::Aces }
        if things.is_empty() && !(fx.len() > ask.effects.len()) {
            let one = |of: &str| ThingAsk::plain(of);
            let level = recipe.as_deref().map(|r| self.level(root, r)).transpose()?;
            match &recipe {
                None => things.push((one(rel), Xf::IDENTITY)),
                Some(_) if level.as_ref().is_some_and(|l| !l.placed.is_empty()) => {
                    let mut l = level.clone().expect("a level");
                    if let (Some(ground), Some(r)) = (&land, recipe.as_deref()) {
                        let whole = ask.whole.map(|s| s.round() as u32);
                        let (mut eyes, mut said) = (Vec::new(), Vec::new());
                        let mut views: Vec<(Option<&str>, &mut super::eye::View)> = if ask.cameras.is_empty() { vec![(None, &mut ask.camera)] } else { ask.cameras.iter_mut().map(|(n, v)| (Some(n.as_str()), v)).collect() };
                        for (name, view) in &mut views {
                            let named = match &view.on { Some(super::mood::Spot::Of(n, _)) => self.engine.some(Some(root), r, &[n]).map_err(|e| json!({"ok": false, "error": e}))?, _ => HashMap::new() };
                            let (eye, note) = super::stand::settle(view, &l, &ground.finished.mesh, whole, &|n| named.get(n).and_then(|b| b.finished.mesh.bounds()).map(|(a, b)| [a, b]));
                            eyes.extend(eye);
                            said.extend(note.map(|n| name.map_or(n.clone(), |k| format!("camera {k:?}: {n}"))));
                        }
                        stood = (!said.is_empty()).then(|| said.join("; "));
                        // Grass stands thick where these pictures are taken from.
                        if let Some(r) = Some(eyes).filter(|e| !e.is_empty()).and_then(|e| super::stand::seen_from(r, e)) { l = self.level(root, &r)? }
                    }
                    things.extend(l.placed.iter().map(|p| (one(&p.mesh), Xf::at_rot(p.at, p.rot))));
                    crowds.extend(l.strewn.iter().map(|s| (one(&s.mesh), s.twins.clone())));
                    ask.spray.clone_from(&l.spray);
                    if let (Some(sun), Some(sky)) = (l.sun.filter(|_| own_sky), ask.sky.as_mut()) {
                        hidden.push(format!("a hill hid the sun from all that is before the eye: it stands at sun=({}, {}) and not at ({}, {}); p.sky(hold=True) leaves it", sun[0], sun[1], sky.sun[0], sky.sun[1]));
                        sky.sun = sun;
                    }
                    if free { hidden.extend(l.said.iter().filter(|s| s.get("put").is_some()).filter_map(|s| s["note"].as_str()).map(str::to_string)) }
                    if let Some((from, to, mm)) = l.eye.filter(|_| free) {
                        (ask.camera.from, ask.camera.to) = (Some(from.map(|x| x as f32)), Some(to.map(|x| x as f32)));
                        if lens { ask.camera.lens = mm as f32 }
                    }
                }
                Some(r) => {
                    let all: Vec<&str> = r.assets.iter().filter(|a| a.done.is_some()).map(|a| a.name.as_str()).chain(r.figures.iter().map(|f| f.name.as_str())).collect();
                    match all[..] {
                        [n] => things.push((one(n), Xf::IDENTITY)),
                        // Effects said on the spot are something to see by themselves.
                        _ if !fx.is_empty() => {}
                        [] => return Err(fail("this recipe makes nothing to show yet: an Asset, a Figure or an effect(..)")),
                        _ => return Err(fail(format!("say what of with `of`: {}", all.join(", ")))),
                    }
                }
            }
        }
        if let Some(r) = &recipe { super::early::check(r, rel, &things.iter().map(|t| &t.0).collect::<Vec<_>>(), &ask).map_err(fail)? }
        let first = things.first().map(|t| &t.0).or(ask.of.first()).map_or_else(|| "effects".to_string(), |t| t.of.clone());
        type Dressed = (Arc<Figure>, Option<Arc<Figure>>, Vec<Material>);
        let mut read: HashMap<(String, Option<String>, Option<bool>), Dressed> = HashMap::new();
        // A sheet or a film whose clip is not said looks for the one there is.
        let clip = ask.sheet.as_ref().and_then(|s| s.clip.as_deref()).or(ask.video.as_ref().and_then(|v| v.clip.as_deref()));
        let moves = clip.is_none() && (ask.sheet.as_ref().is_some_and(|s| s.frames > 1) || ask.video.as_ref().is_some_and(|v| v.turn.is_none()));
        let wants: Vec<(String, Option<String>, Want)> = things.iter().map(|t| &t.0).chain(crowds.iter().map(|c| &c.0)).map(|t| {
            (t.of.clone(), t.figure.clone(), if t.clip.is_none() && moves { Want::All } else { Want::of(t.clip.as_deref().or(clip)) })
        }).collect();
        let mut notes: Vec<String> = stood.into_iter().chain(hidden).collect();
        let mut given: Vec<Given> = Vec::new();
        let (picture, tile) = (|p: &str| reader.picture(p), |t: &str| reader.tile(recipe.as_deref(), t));
        let from = Sources { picture: &picture, tile: &tile };
        let mut used = vec![false; ask.mats.len()];
        for (t, put, many) in things.into_iter().map(|(t, put)| (t, put, Arc::default())).chain(crowds.into_iter().map(|(t, many)| (t, Xf::IDENTITY, many))) {
            let key = (t.of.clone(), t.figure.clone(), t.cards);
            if !read.contains_key(&key) {
                let want = wants.iter().filter(|w| (&w.0, &w.1) == (&t.of, &t.figure)).fold(Want::Still, |a, w| a.and(w.2.clone()));
                let (f, combed) = reader.figure(&t, &want)?;
                let (mut m, said) = keep::look(&f);
                notes.extend(said);
                // What the build says of joints and hands that hold nothing, one who only looks at pictures hears too.
                let mut grips = Vec::new();
                crate::rig::holds::check(&f, &mut grips);
                notes.extend(grips.into_iter().filter(|g| matches!(g.severity, crate::check::Severity::Error)).map(|g| format!("{}. {}", g.message, g.fix)));
                let name = t.figure.as_ref().unwrap_or(&t.of);
                if let Some((r, a)) = recipe.as_deref().filter(|_| !t.of.contains('.')).and_then(|r| Some((r, r.assets.iter().find(|a| a.name == *name && !a.scenic && a.texture.is_some())?))) {
                    // The one that is in the picture: a draft's is painted small, and nothing here is worth painting it whole.
                    let small = || self.build_small(root, rel, std::slice::from_ref(name)).ok().and_then(|(_, o)| o.into_iter().find(|o| o.name == *name)).map(|o| o.built);
                    if let Some(b) = if reader.small.get() { small() } else { self.engine.some(Some(root), r, &[name]).ok().and_then(|m| m.get(name).cloned()) } {
                        notes.extend(crate::forge::loose::loose(&b.finished.mesh, &a.parts).into_iter().map(|l| format!("{name}: {}. {}", l.message, l.fix)));
                    }
                }
                if t.of.ends_with(".star") {
                    let (_, text) = Self::read_recipe(root, &t.of)?;
                    let other = self.engine.recipe(&t.of, &text).map_err(|e| json!({"ok": false, "error": e}))?;
                    reader.cover(&other, &t.of, &mut m).map_err(fail)?;
                } else if let Some(r) = recipe.as_deref().filter(|_| !is_figure_file(&t.of)) {
                    reader.cover(r, rel, &mut m).map_err(fail)?;
                }
                // By the strand alone where that is asked for, or it has no strips.
                read.insert(key.clone(), match combed { Some(c) if t.cards == Some(false) || f.hairy.is_empty() => (c, None, m), c => (f, c, m) });
            }
            let (figure, combed, mats) = &read[&key];
            let mut mats = mats.clone();
            dress(&mut mats, &ask.mats, &from, &mut used).map_err(fail)?;
            let mut own = vec![false; t.mats.len()];
            dress(&mut mats, &t.mats, &from, &mut own).map_err(fail)?;
            if let Some(i) = own.iter().position(|u| !u) {
                // Its clips would have none of that name either.
                left.take();
                return Err(fail(no_mat(&t.mats[i].0, mats.iter().map(|m| m.name.as_str()))));
            }
            let (mut t, mut put) = (t, put);
            // What was made to stand, stands; what somebody turned over is asked whether it would stay so.
            // A thing has a bone too, the one it hangs on.
            let thing = figure.skin.is_empty() || figure.joints.len() < 3;
            if t.rest {
                if !thing { return Err(fail(format!("{}: rest is for an asset; a figure lies down by a clip", t.of))) }
                put = super::rest::down(&figure.mesh, &put, t.rot).ok_or_else(|| fail(format!("{}: it has no side to lie on", t.of)))?;
                t.rot = [0.; 3];
            } else if thing && many.is_empty() && ask.floor != Floor::None && (t.rot[0] != 0. || t.rot[1] != 0.) {
                if let Some(w) = super::rest::wrong(&figure.mesh, &put, t.rot, t.scale, ask.floor_z.map(|z| t.at[2] - z)) { notes.push(format!("{} {w}: \"rest\": true lays it down", t.figure.as_deref().unwrap_or(&t.of))) }
            }
            given.push(Given { figure: figure.clone(), combed: combed.clone(), mats: mats.into_iter().map(Material::ready).collect(), ask: t, put, many, beside: false, carried: None });
        }
        // What its clips have round them.
        let mut round: Vec<Given> = Vec::new();
        for (i, g) in given.iter().enumerate().filter(|(_, g)| g.ask.scene) {
            if let Some(c) = g.clip(&ask).map_err(fail)? {
                let rest: Vec<&Given> = given.iter().enumerate().filter(|(k, _)| *k != i).map(|(_, g)| g).chain(&round).collect();
                let more = super::around::round(g, c, &rest);
                round.extend(more);
            }
        }
        for g in &mut round {
            dress(&mut g.mats, &ask.mats, &from, &mut used).map_err(fail)?;
            g.mats = std::mem::take(&mut g.mats).into_iter().map(Material::ready).collect();
        }
        given.extend(round);
        if let Some(i) = used.iter().position(|u| !u) {
            left.take();
            return Err(fail(no_mat(&ask.mats[i].0, given.iter().flat_map(|g| &g.mats).map(|m| m.name.as_str()))));
        }
        let mut guessed: Vec<(&Material, &str)> = given.iter().flat_map(|g| g.mats.iter().map(|m| (m, g.ask.figure.as_deref().unwrap_or(&g.ask.of)))).filter(|m| m.0.guessed).collect();
        guessed.sort_by(|a, b| a.0.name.cmp(&b.0.name));
        guessed.dedup_by(|a, b| a.0.name == b.0.name);
        if !guessed.is_empty() {
            let said = |m: &Material| if m.glass > 0. { "{\"glass\": 1}".to_string() } else { format!("{{\"color\": \"{}\", \"rough\": {}, \"metal\": {}}}", super::material::to_hex(m.color), super::draw::round(m.rough, 100.), super::draw::round(m.metal, 100.)) };
            let rest = if guessed.len() > 3 { format!(" and {} more", guessed.len() - 3) } else { String::new() };
            notes.push(format!("not painted, so drawn as their names sound: {}{rest}. As these are now: mats={{{}}}", guessed.iter().take(3).map(|(m, of)| format!("{} of {of}", m.name)).collect::<Vec<_>>().join(", "), guessed.iter().take(3).map(|(m, _)| format!("{:?}: {}", m.name, said(m))).collect::<Vec<_>>().join(", ")));
        }
        let world = || -> Result<Option<World>, Value> { Ok(match &ask.env {
            None => None,
            Some(WorldAsk::Even(c)) => Some(World::even(*c)),
            Some(WorldAsk::Sky(s)) => Some(s.world()),
            Some(WorldAsk::File { path, turn, power }) => Some(World::read(&reader.bytes(path).map_err(fail)?).map_err(|e| fail(format!("{path}: {e}")))?.turned(*turn, *power)),
        }) };
        let floor = match &ask.floor {
            Floor::Solid { mat, .. } => {
                // The name of a tile of the recipe is that tile: it was taken for a stuff nothing is known of, and gave a white floor.
                let mut mat = mat.clone();
                if let Some(t) = mat.like.clone().filter(|n| mat.tile.is_none() && (n.starts_with("T_") || recipe.as_ref().is_some_and(|r| r.tiles.iter().any(|t| t.name == *n)))) { (mat.like, mat.tile) = (None, Some(t)) }
                Some(mat.onto(&Material { name: "floor".into(), ..Default::default() }, &from).map_err(fail)?.ready())
            }
            _ => None,
        };

        notes.extend(reader.told.take());
        let name = plain(pick.map(str::to_string).or(named).unwrap_or_else(|| {
            let stem = Path::new(&first).file_stem().and_then(|s| s.to_str()).unwrap_or("render").to_string();
            if ask.sheet.is_some() { format!("{stem}.sheet") } else { stem }
        }).as_str());
        let set = Set { reader: &reader, given: &given, fx: &fx, world: &world, floor, fresh, soon, asked: std::cell::Cell::new(asked), recipe: recipe.as_deref() };
        if ask.cameras.is_empty() { return self.taken(root, &set, &ask, name, notes) }
        // One scene, from each of its cameras; and all of them side by side to look at.
        let (mut all, mut views) = (Vec::new(), Vec::new());
        let whole = ask.out.clone().unwrap_or_else(|| format!(".relay-art/renders/{name}.png"));
        for (n, view) in &ask.cameras {
            let one = Ask { camera: view.clone(), cameras: Vec::new(), out: Some(beside(&whole, &format!(".{n}.png"))), ..ask.clone() };
            let mut v = self.taken(root, &set, &one, format!("{name}.{n}"), Vec::new())?;
            if let Some(p) = v["preview"].as_str() { views.push(std::fs::read(inside(root, p)?).map_err(|e| fail(format!("{p}: {e}")))?) }
            if let Some(o) = v.as_object_mut() { ["preview", "tokens", "name"].iter().for_each(|k| { o.shift_remove(*k); }) }
            v["camera"] = json!(n);
            all.push(v);
        }
        let (sheet, size) = together(&views).map_err(fail)?;
        let see = format!(".relay-art/views/{name}.render.png");
        write_atomic(&inside(root, &see)?, &sheet).map_err(|e| fail(format!("{see}: {e}")))?;
        let mut v = json!({"name": name, "pictures": all, "preview": see, "tokens": (size[0] * size[1]).div_ceil(750)});
        if !notes.is_empty() { v["notes"] = json!(notes) }
        Ok(v)
    }

    /// One picture, sheet or film of what is set up, written and told of.
    fn taken(&self, root: &Path, set: &Set, ask: &Ask, name: String, notes: Vec<String>) -> Answer {
        let Set { reader, given, fx, floor, fresh, soon, .. } = set;
        // A look at a part does not take the whole picture's place.
        let name = if ask.part == super::ask::ALL { name } else { format!("{name}.crop") };
        let with = ask.beside.as_deref().map(|p| reader.bytes(p).map_err(fail)).transpose()?;
        let out = ask.out.clone().unwrap_or_else(|| format!(".relay-art/renders/{name}.{}", if ask.video.is_some() { "mp4" } else { "png" }));
        inside(root, &out)?;
        let kept = format!(".relay-art/renders/{name}.last.json");
        // One the processor drew is as good as the card's: only one that was asked of it alone is not taken for the other.
        let key = |by: &str| {
            let mut h = reader.seen.borrow().clone();
            if !fx.is_empty() {
                h.update(format!("{}|{fx:?}", crate::fx::MADE_BY).as_bytes());
            }
            let ask = Ask { gpu: true, ..ask.clone() };
            h.update(format!("{DRAWN_BY}|{by}|{out}|{ask:?}|{:?}", given.iter().map(|g| (&g.ask, g.put.0)).collect::<Vec<_>>()).as_bytes());
            given.iter().for_each(|g| h_twins(&mut h, &g.many));
            crate::cache::hex(h.finalize().as_bytes())
        };
        if !*fresh && !*soon {
            let card = if ask.gpu { self.same(root, &kept, &key(super::gpu::CARD)) } else { None };
            if let Some(v) = card.or_else(|| self.same(root, &kept, &key("processor"))) {
                return Ok(v);
            }
        }

        let _now = crate::now::doing(reader.rel, format!("picture {name}"));
        // From when it was asked for, or from when the one before it was drawn.
        let asked = set.asked.replace(std::time::Instant::now());
        let made = asked.elapsed().as_secs_f64();
        let world = (set.world)()?;
        // The processor has little to do while the card draws.
        let clips = shown_clips(reader, given, ask);
        let (d, broken) = rayon::join(|| draw(given, fx, ask, world, floor.clone()), || broken(given, ask, &clips));
        let mut d = d.map_err(fail)?;
        if *soon { d.print.mark() }
        let things = set.recipe.map(|r| self.engine.slow_since(asked, r)).unwrap_or_default();
        if let Some(t) = d.took.said(asked.elapsed().as_secs_f64(), made, things, ask.draft) { d.report["time"] = json!(t) }
        set.asked.set(std::time::Instant::now());
        let key = key(if d.report["drawn_by"].as_str().is_some_and(|b| b.starts_with(super::gpu::CARD)) { super::gpu::CARD } else { "processor" });
        if let Some(film) = &ask.video {
            if let Some(f) = d.report["findings"].as_array_mut() { f.extend(broken.into_iter().map(Value::from)) }
            return self.filmed(root, &d, film, ask, (&name, &out, &kept, &key), notes);
        }
        let look = || -> Result<(Vec<u8>, [usize; 2]), Value> { match &with {
            None => Ok(shown(&d.print, SHOWN)),
            Some(b) => Ok(shown(&paired(b, ask.part, &d.print).map_err(|e| fail(format!("{}: {e}", ask.beside.as_deref().unwrap_or_default())))?, SHOWN * 7 / 4)),
        } };
        let (png, look) = rayon::join(|| if ask.draft { d.print.png_soon(ask.deep) } else { d.print.png(ask.deep) }, look);
        let (small, size) = look?;
        let mut files: Vec<(String, Vec<u8>)> = vec![(out.clone(), png)];
        let mut v = json!({"name": name, "path": out, "width": d.print.size[0], "height": d.print.size[1]});
        if let Some(g) = &d.glow {
            files.push((beside(&out, ".glow.png"), g.png(ask.deep)));
            v["glow"] = json!(files[files.len() - 1].0);
        }
        let lit = |files: &mut Vec<(String, Vec<u8>)>, r: &super::relief::Relief, end: &str| -> Vec<String> {
            let to = [".normal.png", ".depth.png"].map(|w| beside(&out, &format!("{end}{w}")));
            files.extend(to.iter().cloned().zip(r.files(ask.deep, ask.relief == Some(crate::tex::Green::Unreal))));
            to.to_vec()
        };
        if let Some(r) = &d.relief {
            let f = lit(&mut files, r, "");
            (v["normal"], v["depth"]) = (json!(f[0]), json!(f[1]));
        }
        let mut more = Vec::new();
        for s in ask.sizes.iter().filter(|s| d.sheet.is_none() && **s < ask.size[0]) {
            let to = [*s as usize, (*s as f32 * ask.size[1] as f32 / ask.size[0] as f32).round().max(1.) as usize];
            files.push((beside(&out, &format!("_{s}.png")), d.print.smaller(to).png(ask.deep)));
            more.push(files[files.len() - 1].0.clone());
            if let Some(r) = &d.relief {
                more.extend(lit(&mut files, &r.smaller(to), &format!("_{s}")));
            }
        }
        if !more.is_empty() {
            v["sizes"] = json!(more);
        }
        if let Some(mut s) = d.sheet {
            s["image"] = json!(Path::new(&out).file_name().and_then(|n| n.to_str()));
            files.push((beside(&out, ".json"), serde_json::to_string(&s).unwrap_or_default().into_bytes()));
            let mut times: Vec<serde_json::Value> = Vec::new();
            for t in s["cells"].as_array().into_iter().flatten().filter_map(|c| c.get("time")) { if !times.contains(t) { times.push(t.clone()) } }
            s.as_object_mut().map(|o| o.remove("cells"));
            if times.len() > 1 { s["times"] = json!(times) }
            v["sheet"] = json!(files[files.len() - 1].0);
            v["cells"] = s;
        }
        let see = format!(".relay-art/views/{name}.render.png");
        files.push((see.clone(), small));
        (v["preview"], v["tokens"]) = (json!(see), json!((size[0] * size[1]).div_ceil(750)));
        for (k, x) in d.report.as_object().into_iter().flatten() {
            v[k] = x.clone();
        }
        if !notes.is_empty() {
            let mut all = v["notes"].as_array().cloned().unwrap_or_default();
            all.extend(notes.into_iter().map(Value::from));
            v["notes"] = json!(all);
        }
        if let Some(f) = v["findings"].as_array_mut() { f.extend(broken.into_iter().map(Value::from)) }
        for (p, b) in &files {
            write_atomic(&inside(root, p)?, b).map_err(|e| fail(format!("{p}: {e}")))?;
        }
        // Nobody is given it for what they asked.
        if *soon { return Ok(v) }
        let made: Vec<Value> = files.iter().map(|(p, b)| json!([p, blake3::hash(b).to_hex().as_str()])).collect();
        write_atomic(&inside(root, &kept)?, json!({"key": key, "files": made, "answer": v}).to_string().as_bytes()).map_err(|e| fail(format!("{kept}: {e}")))?;
        Ok(v)
    }

    /// Writes a film and eight of its pictures side by side to look at.
    fn filmed(&self, root: &Path, d: &super::draw::Drawn, film: &super::ask::VideoAsk, ask: &Ask, (name, out, kept, key): (&str, &str, &str, &str), notes: Vec<String>) -> Answer {
        // A film has nothing behind it but what is drawn there: where nothing is, the grey a picture is shown on.
        let frames: Vec<Vec<u8>> = d.film.par_iter().map(|p| crate::video::flat(&p.rgba8(), [118; 3])).collect();
        let f = crate::video::Film { frames: &frames, size: d.print.size, fps: film.fps };
        let to = inside(root, out)?;
        let room = to.parent().unwrap_or(root);
        std::fs::create_dir_all(room).map_err(|e| fail(format!("{}: {e}", room.display())))?;
        let e = crate::video::encode(&f, film.webm, room);
        let stem = out.rsplit_once('.').map_or(out, |s| s.0);
        let path = format!("{stem}{}", e.end);
        let (small, size) = crate::video::strip(&f, 8, SHOWN * 4 / 3);
        let see = format!(".relay-art/views/{name}.film.png");
        let mut v = json!({"name": name, "path": path, "width": d.print.size[0], "height": d.print.size[1], "fps": film.fps, "bytes": e.bytes.len(), "preview": see, "tokens": (size[0] * size[1]).div_ceil(750)});
        for (k, x) in d.report.as_object().into_iter().flatten() {
            v[k] = x.clone();
        }
        let mut all = d.report["notes"].as_array().cloned().unwrap_or_default();
        all.extend(notes.into_iter().chain(e.note).map(Value::from));
        if ask.back == super::ask::Back::Clear && ask.mood.behind.is_none() {
            all.push("a film has no clear pixels, so nothing is grey: background says a colour or a mood".into());
        }
        if !all.is_empty() {
            v["notes"] = json!(all);
        }
        let files = [(path, e.bytes), (see, crate::video::png_rgb(&small, size))];
        for (p, b) in &files {
            write_atomic(&inside(root, p)?, b).map_err(|e| fail(format!("{p}: {e}")))?;
        }
        let made: Vec<Value> = files.iter().map(|(p, b)| json!([p, blake3::hash(b).to_hex().as_str()])).collect();
        write_atomic(&inside(root, kept)?, json!({"key": key, "files": made, "answer": v}).to_string().as_bytes()).map_err(|e| fail(format!("{kept}: {e}")))?;
        Ok(v)
    }

    /// What was said of the same picture before, when all of its files are as they were written.
    fn same(&self, root: &Path, kept: &str, key: &str) -> Option<Value> {
        let k: Value = serde_json::from_slice(&std::fs::read(inside(root, kept).ok()?).ok()?).ok()?;
        if k["key"] != key {
            return None;
        }
        for f in k["files"].as_array()? {
            let b = std::fs::read(inside(root, f[0].as_str()?).ok()?).ok()?;
            if f[1].as_str()? != blake3::hash(&b).to_hex().as_str() {
                return None;
            }
        }
        let mut v = k["answer"].clone();
        v["cached"] = json!(true);
        Some(v)
    }
}

/// Every copy said to a key, as its numbers lie.
fn h_twins(h: &mut blake3::Hasher, many: &[super::crowd::Twin]) {
    for some in many.chunks(256) {
        let b: Vec<u8> = some.iter().flat_map(|t| t.xf.iter().flatten().flat_map(|x| x.to_le_bytes()).chain(t.tint).collect::<Vec<u8>>()).collect();
        h.update(&b);
    }
}

fn no_mat<'a>(name: &str, there: impl Iterator<Item = &'a str>) -> String {
    let mut all: Vec<&str> = there.collect();
    all.sort_unstable();
    all.dedup();
    match crate::starlib::nearest(name, &all) {
        Some(n) => format!("nothing in the picture is made of {name:?}; did you mean {n:?}?"),
        None => format!("nothing in the picture is made of {name:?}; there are {}", all.join(", ")),
    }
}
