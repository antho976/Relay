//! A picture's things, materials and lights put on the card, as `wgsl/base.wgsl` has them.

use super::air::{hang, Hanging};
use super::card::Card;
use super::cover;
use super::glow;
use super::goes::{goes, Goer, Going};
use super::hair::{combed, Combed};
use super::{shoot::Job, store::Store};
use crate::render::crowd::Twin;
use crate::render::light::{Gobo, Group, Light, Lit, Shape, World, MOST};
use crate::render::material::{Holes, Laid, Material};
use crate::render::scene::{closes, Thing};
use crate::tex::grain;
use bytemuck::{Pod, Zeroable};
use relay_mesh::math::{cross, len, sub, unit, Xf, V3};
use relay_mesh::{Data, Mesh};
use std::sync::Arc;

pub(super) const NONE: u32 = u32::MAX;

#[repr(C)]
#[derive(Clone, Copy, Default, Pod, Zeroable)]
pub(super) struct Setup {
    pub size: [u32; 2],
    pub seed: u32,
    pub depth: u32,
    pub at: V3,
    pub flat: u32,
    pub right: V3,
    pub lens: f32,
    pub up: V3,
    pub focus: f32,
    pub back: V3,
    pub clamp: f32,
    pub sees: [f32; 2],
    pub off: [f32; 2],
    pub behind: V3,
    pub exposure: f32,
    pub about: V3,
    pub spin: f32,
    pub shift: V3,
    pub pan_x: f32,
    pub pool_mid: V3,
    pub pool_reach: f32,
    pub flags: u32,
    pub lights: u32,
    pub groups: u32,
    pub pan_y: f32,
    pub catch_z: f32,
    pub catch_color: f32,
    pub world_mean: f32,
    pub world_turn: f32,
    pub world_even: V3,
    pub world_px: u32,
    pub world_wide: u32,
    pub world_high: u32,
    pub world_rows: u32,
    pub world_cols: u32,
    pub table: u32,
    pub pool_mask: u32,
    pub samples: u32,
    pub tiles: u32,
    pub noise: f32,
    pub goes_wide: f32,
    pub band_top: u32,
    pub band_rows: u32,
    pub goes_lo: V3,
    pub steps: u32,
    pub goes_hi: V3,
    pub movers: u32,
    pub pixel: [f32; 2],
    pub hair: u32,
    pub plate: u32,
    pub far: u32,
    pub glows: u32,
    pub pad: [u32; 2],
}

/// Bits of [`Setup::flags`].
pub(super) mod on {
    pub const CAUSTICS: u32 = 1;
    pub const SEE_WORLD: u32 = 2;
    pub const ASKS: u32 = 4;
    pub const EVEN: u32 = 8;
    pub const CATCH: u32 = 16;
    pub const POOL: u32 = 32;
    pub const MOVES: u32 = 64;
    pub const TRIS_GO: u32 = 512;
    pub const HAZE: u32 = 1024;
    pub const AIR_READY: u32 = 2048;
    pub const EYE_GOES: u32 = 4096;
    pub const NET: u32 = 8192;
    pub const GLOWS_GO: u32 = 16384;
    pub const LIT_SEEN: u32 = 128;
    pub const CLEANS: u32 = 256;
}

#[repr(C)]
#[derive(Clone, Copy, Pod, Zeroable)]
struct Inst {
    rows: [[f32; 4]; 3],
    id: [u32; 4],
    twin: [u32; 4],
}

#[repr(C)]
#[derive(Clone, Copy, Pod, Zeroable)]
struct Geo {
    pos: u32,
    vert: u32,
    normal: u32,
    uv: u32,
    color: u32,
    mat: u32,
    order: u32,
    first: u32,
    mats: u32,
    pad: [u32; 3],
}

#[repr(C)]
#[derive(Clone, Copy, Pod, Zeroable)]
struct Mat {
    color: V3,
    alpha: f32,
    emit: V3,
    metal: f32,
    absorb: V3,
    rough: f32,
    sheen: V3,
    soft: f32,
    wear: V3,
    coat: f32,
    dirt: V3,
    coat_rough: f32,
    glass: f32,
    ior: f32,
    shine: f32,
    over: f32,
    flags: u32,
    cut: f32,
    bumpy: f32,
    group: u32,
    pics: [u32; 4],
    table: u32,
    table_ior: f32,
    grain: u32,
    grain_by: f32,
    other: V3,
    cover: u32,
    water: u32,
    strips: u32,
    soft_on: u32,
    pad: [u32; 1],
}

#[repr(C)]
#[derive(Clone, Copy, Default, Pod, Zeroable)]
struct Lamp {
    at: V3,
    kind: u32,
    glow: V3,
    flags: u32,
    a: V3,
    r: f32,
    b: V3,
    inner: f32,
    n: V3,
    outer: f32,
    area: f32,
    gobo: u32,
    wide: f32,
    fire: u32,
}

/// What is on the card for one picture.
pub(super) struct Loaded {
    pub setup: Setup,
    pub tlas: wgpu::Tlas,
    pub insts: wgpu::Buffer,
    pub geos: wgpu::Buffer,
    pub mats: wgpu::Buffer,
    pub lamps: wgpu::Buffer,
    pub air: Hanging,
    pub going: Going,
    pub hair: Option<Combed>,
    /// What stands still, as the tree over all has it: more comes to it once what goes about has its trees.
    pub still: usize,
    /// Where the lines of its effects lie.
    pub lines: u32,
    pub notes: Vec<String>,
}

/// One tree to be grown over a mesh: its lists, and how many of its faces need no asking.
struct Plan {
    key: [u8; 32],
    points: u32,
    pos: u32,
    index: u32,
    faces: u32,
    first: u32,
}

/// Something that glows: which material, its light, its faces with the thing they are of, and
/// each place a corner of one that goes about comes by.
type Glow = (usize, V3, Vec<Lit>, Vec<[u32; 2]>, Vec<V3>);

fn key(parts: &[&[u8]]) -> [u8; 32] {
    let mut h = blake3::Hasher::new();
    parts.iter().for_each(|p| { h.update(p); });
    *h.finalize().as_bytes()
}

/// How a light lies on the card.
fn lamp(l: &Light) -> Lamp {
    use std::f32::consts::PI;
    let mut o = Lamp { at: l.at, glow: l.glow, flags: l.seen as u32 | (l.ghost as u32) << 1, ..Default::default() };
    match &l.shape {
        Shape::Rect { a, b, n } => (o.kind, o.a, o.b, o.n, o.area, o.r) = (0, *a, *b, *n, 4. * len(*a) * len(*b), len(*a).hypot(len(*b))),
        Shape::Disc { r, n } => (o.kind, o.r, o.n, o.area) = (1, *r, *n, PI * r * r),
        Shape::Ball { r } => (o.kind, o.r, o.area) = (2, *r, PI * r * r),
        Shape::Spot { r, n, inner, outer, gobo } => {
            let side = cross(*n, [0., 0., 1.]);
            let a = if len(side) < 1e-4 { [1., 0., 0.] } else { unit(side) };
            (o.kind, o.r, o.n, o.inner, o.outer, o.area) = (3, *r, *n, *inner, *outer, PI * r * r);
            (o.a, o.b) = (a, cross(a, *n));
            o.gobo = match gobo { Gobo::None => 0, Gobo::Window => 1, Gobo::Slats => 2, Gobo::Leaves => 3, Gobo::Rays => 4 };
        }
        Shape::Sun { edge } => (o.kind, o.wide) = (4, 1. - edge),
        // Which cloud burns there is said once those are on the card.
        Shape::Fire(_) => o.kind = 5,
    }
    o
}

/// How a picture lies on the card, laid as its material lays it.
fn pic(store: &mut Store, card: (&wgpu::Device, &wgpu::Queue), l: &Laid) -> Result<u32, String> {
    let (of, by) = l.parts();
    let (wide, high, rgba) = of.whole();
    if wide * high == 0 {
        return Err("a picture of no size".into());
    }
    let owner: std::sync::Weak<dyn std::any::Any + Send + Sync> = Arc::<crate::render::material::Picture>::downgrade(of);
    let (at, _) = store.known(card.0, card.1, owner, rgba)?;
    let mut words = vec![at, wide as u32, high as u32];
    words.extend(by.iter().flatten().map(|x| x.to_bits()));
    store.own(card.0, card.1, &words)
}

/// How the fine tiles lie on a set, as grain.wgsl has it; `used` gets a bit for each tile that is named.
fn fine(store: &mut Store, card: (&wgpu::Device, &wgpu::Queue), l: &Arc<grain::Laid>, used: &mut u64) -> Result<u32, String> {
    let (side, px) = l.parts();
    let owner: std::sync::Weak<dyn std::any::Any + Send + Sync> = Arc::<grain::Laid>::downgrade(l);
    let (at, k) = store.known(card.0, card.1, owner, px.as_flattened())?;
    *used |= *store.facts.entry(key(&[b"tiles", &k])).or_insert_with(|| px.iter().fold(0, |a, p| a | 1 << (p[0] & 63) | 1 << (p[1] & 63)));
    store.own(card.0, card.1, &[at, side as u32, l.metres.to_bits(), l.strength.to_bits()])
}

/// The colour a corner has, its place and so on, one after another: only what the mesh has.
fn layer(store: &mut Store, card: (&wgpu::Device, &wgpu::Queue), m: &Mesh, name: &str) -> Result<Option<(u32, [u8; 32])>, String> {
    let (d, q) = card;
    Ok(match (name, m.layer(name).map(|l| &l.data)) {
        ("normal", Some(Data::V3(v))) => Some(store.held(d, q, v)?),
        ("uv", Some(Data::V2(v))) => Some(store.held(d, q, v)?),
        ("color", Some(Data::Rgba8(v))) => Some(store.held(d, q, v)?),
        ("mat", Some(Data::U32(v))) => Some(store.held(d, q, v)?),
        _ => None,
    })
}

fn world(store: &mut Store, card: (&wgpu::Device, &wgpu::Queue), w: &Arc<World>, s: &mut Setup) -> Result<(), String> {
    let ([wide, high], px, rows, cols, mean, turn) = w.parts();
    (s.world_wide, s.world_high, s.world_mean, s.world_turn) = (wide as u32, high as u32, mean, turn);
    if let Some(e) = w.even {
        s.flags |= on::EVEN;
        s.world_even = e;
        return Ok(());
    }
    let mut put = |bytes: &[u8]| {
        let owner: std::sync::Weak<dyn std::any::Any + Send + Sync> = Arc::<World>::downgrade(w);
        store.known(card.0, card.1, owner, bytes).map(|x| x.0)
    };
    (s.world_px, s.world_rows, s.world_cols) = (put(bytemuck::cast_slice(px))?, put(bytemuck::cast_slice(rows))?, put(bytemuck::cast_slice(cols))?);
    Ok(())
}

/// Names all there is to a picture. This is here so that it no longer compiles when there is more to one than the shader
/// knows: teach it that (gpu/mod.rs says where), or have [`load`] refuse a picture that has it, and only then name it here.
fn named(job: &Job) {
    use crate::render::{eye::{Eye, Goes}, scene::Catch, shoot::Shot, trace::Rules, volume::{Haze, Layer, Puff}};
    for t in job.moments.iter().flat_map(|m| m.iter()) {
        let Thing { mesh: _, mats, xf: _, seen: _, subject: _, many } = t;
        many.iter().for_each(|Twin { xf: _, tint: _ }| {});
        for m in mats.iter() {
            let Material {
                name: _, color: _, color_map: _, alpha: _, holes: _, metal: _, rough: _, orm_map: _, normal_map: _, emit: _, emit_map: _, coat: _, coat_rough: _, glass: _, ior: _, shine: _,
                thin: _, absorb: _, dye: _, soft: _, soft_on: _, over: _, sheen: _, wear: _, dirt: _, tint: _, guessed: _, table: _,
                grain: _, other: _, cover: _, water: _, strips: _, layered: _, burns: _,
            } = m;
        }
    }
    for l in job.lights {
        let Light { shape: _, at: _, glow: _, seen: _, ghost: _ } = l;
    }
    if let Some(Catch { z: _, color: _ }) = job.catch {}
    let Eye { at: _, right: _, up: _, back: _, half: _, off: _, flat: _, lens: _, focus: _, goes } = job.eye;
    if let Some(Goes { about: _, spin: _, pan: _, shift: _ }) = goes {}
    let Shot { size: _, samples: _, noise: _, until: _, seed: _, rules, exposure: _, clean: _ } = job.shot;
    let Rules { depth: _, caustics: _, clamp: _, world: _, behind: _ } = rules;
    if let Some((h, _)) = job.air.haze() {
        let Haze { mid: _, reach: _, ahead: _, layers, turns: _ } = h;
        layers.iter().for_each(|Layer { thick: _, color: _, far: _, low: _, uneven: _, billows: _, seed: _ }| {});
    }
    job.air.clouds().for_each(|c| { let Puff { cloud: _, at: _, size: _, thick: _, color: _, ahead: _, fire: _, glow: _ } = c.puff; });
}

/// Puts the things of a picture on the card. What the shader does not know how to draw is an error in words.
pub(super) fn load(card: &mut Card, job: &Job) -> Result<Loaded, String> {
    named(job);
    let (device, queue) = (card.device.clone(), card.queue.clone());
    let gpu = (&device, &queue);
    let store = &mut card.store;
    let mut s = Setup { catch_z: job.catch.map_or(0., |c| c.z), catch_color: job.catch.map_or(0., |c| c.color), ..Default::default() };
    if job.catch.is_some() {
        s.flags |= on::CATCH;
    }
    let mut notes = Vec::new();
    let (mut insts, mut geos, mut mats): (Vec<Inst>, Vec<Geo>, Vec<Mat>) = Default::default();
    let mut plans: Vec<Plan> = Vec::new();
    let mut trees: Vec<([u8; 32], u32, u8)> = Vec::new();
    let mut glows: Vec<Glow> = Vec::new();
    let mut asks = false;
    let mut tri = 0u32;
    let mut going = Going::new(job.moments.len());
    let mut tiles = 0u64;
    // What is there many times comes after all that is there once, as in [`crate::render::scene`]: its own triangles are where
    // they are in the thing itself, and a few lamps on it are left to luck, and nothing of it goes about.
    let mid = job.moments[job.moments.len() / 2];
    let (mut twins, mut lamps) = (0u32, 0);
    for (i, t) in [true, false].iter().flat_map(|once| mid.iter().enumerate().filter(move |t| t.1.many.is_empty() == *once)) {
        let once = t.many.is_empty();
        let xf = if once { t.xf } else { Xf::IDENTITY };
        let m = t.mesh;
        let faces = m.corners() / 3;
        if faces == 0 {
            continue;
        }
        let all: Vec<&Thing> = job.moments.iter().map(|m| &m[i]).collect();
        let goer = if once && goes(&all, job.least) { going.add(store, gpu, &all, Goer { inst: insts.len() as u32, faces: faces as u32, seen: t.seen })? } else { 0 };
        let first = mats.len();
        let mut own: Vec<Material> = if t.mats.is_empty() { vec![Material::default()] } else { t.mats.to_vec() };
        let flip = xf.determinant() < 0.;
        let (pos, vert) = (store.held(gpu.0, gpu.1, &m.positions)?, store.held(gpu.0, gpu.1, &m.corner_verts)?);
        let (normal, uv, color, mat) = (layer(store, gpu, m, "normal")?, layer(store, gpu, m, "uv")?, layer(store, gpu, m, "color")?, layer(store, gpu, m, "mat")?);
        let (many, which) = (own.len(), m.u32s("mat"));
        let of = |f: usize| which.map_or(0, |x| x[f] as usize).min(many - 1);
        let corners = |f: usize| -> [V3; 3] { std::array::from_fn(|k| xf.point(m.positions[m.corner_verts[f * 3 + k] as usize])) };
        let size = |c: &[V3; 3]| len(cross(sub(c[1], c[0]), sub(c[2], c[0])));
        let mut thin = Vec::new();
        for (k, o) in own.iter().enumerate() {
            if o.glass > 0. && !o.thin && o.water.is_none() {
                // Whether it closes is found once for a shape in a place.
                let at = xf.0.iter().flatten().flat_map(|x| x.to_le_bytes()).collect::<Vec<u8>>();
                let k_ = key(&[b"closes", &pos.1, &vert.1, &mat.map_or([0; 32], |m| m.1), &(k as u32).to_le_bytes(), &(many as u32).to_le_bytes(), &at]);
                let yes = match store.facts.get(&k_) {
                    Some(y) => *y != 0,
                    None => {
                        let reach = m.corner_verts.iter().flat_map(|v| xf.point(m.positions[*v as usize])).fold(0f32, |a, x| a.max(x.abs()));
                        let yes = closes((0..faces).map(|f| (of(f) == k, corners(f))).filter(|c| size(&c.1) > 0.), reach);
                        store.facts.insert(k_, yes as u64);
                        yes
                    }
                };
                if !yes {
                    notes.push(format!("{} is glass on a surface that does not close, so it is drawn as a thin pane; close it, or say thin=True", o.name));
                    thin.push(k);
                    continue;
                }
            }
            if o.needs_uv() && uv.is_none() && (0..faces).any(|f| of(f) == k) {
                notes.push(format!("{} has a picture and its mesh no UVs: one point of it colours all", o.name));
            }
            let glow = o.mean_emit();
            if !once && glow.iter().any(|g| *g > 0.) {
                // The processor aims for each lamp of each of them ([`crate::render::lamps`]); here they would be met by luck, and leave specks.
                let lit = (0..faces).filter(|f| of(*f) == k).map(corners).map(|c| Lit { tri: 0, corners: c, area: size(&c) / 2. }).filter(|l| l.area > 0.).collect();
                lamps += crate::render::lamps::apart(lit, 256).len() * t.many.len();
                if lamps > 8 {
                    return Err(format!("it has {lamps} lamps and more on things that are there many times"));
                }
            }
            if once && glow.iter().any(|g| *g > 0.) {
                let (lit, at): (Vec<Lit>, Vec<[u32; 2]>) = (0..faces).filter(|f| of(*f) == k).map(|f| (f, corners(f))).filter(|(_, c)| size(c) > 0.).enumerate().map(|(i, (f, c))| (Lit { tri: i as u32, corners: c, area: size(&c) / 2. }, [insts.len() as u32, f as u32])).unzip();
                if !lit.is_empty() {
                    let far = if goer > 0 { all.iter().flat_map(|t| at.iter().flat_map(|a| (0..3).map(|k| t.xf.point(t.mesh.positions[t.mesh.corner_verts[a[1] as usize * 3 + k] as usize])))).collect() } else { Vec::new() };
                    glows.push((first + k, glow, lit, at, far));
                }
            }
        }
        for k in thin {
            own[k].as_pane();
        }
        if color.is_none() {
            // Nothing painted: no stain, no wear.
            own.iter_mut().for_each(|m| (m.tint, m.wear, m.dirt) = (false, None, None));
        }
        if let Some(h) = job.hair.filter(|_| once) { h.name(own.iter_mut()) }
        for o in &own {
            let mut laid = |l: Option<&Laid>| l.map_or(Ok(NONE), |l| pic(store, gpu, l));
            let pics = [laid(o.color_map.as_ref())?, laid(o.orm_map.as_ref())?, laid(o.normal_map.as_ref().map(|n| &n.0))?, laid(o.emit_map.as_ref())?];
            let (table, table_ior) = match &o.table {
                Some(g) => { let (ior, t) = g.parts(); (store.list(gpu.0, gpu.1, bytemuck::cast_slice(t))?.0, ior) }
                None => (NONE, 0.),
            };
            let (grain, grain_by) = match &o.grain { Some((g, by)) => (fine(store, gpu, g, &mut tiles)?, *by), None => (NONE, 0.) };
            let cover = o.cover.as_ref().map_or(Ok(NONE), |c| cover::cover(store, gpu, c))?;
            let water = o.water.as_ref().map_or(Ok(NONE), |w| cover::water(store, gpu, w))?;
            let bit = |on: bool, b: u32| if on { b } else { 0 };
            mats.push(Mat {
                color: o.color, alpha: o.alpha, emit: o.emit, metal: o.metal, absorb: o.absorb, rough: o.rough, sheen: o.sheen, soft: o.soft,
                wear: o.wear.unwrap_or_default(), coat: o.coat, dirt: o.dirt.unwrap_or_default(), coat_rough: o.coat_rough, glass: o.glass, ior: o.ior, shine: o.shine, over: o.over,
                flags: match o.holes { Holes::None => 0, Holes::Cut(_) => 1, Holes::Blend => 2 } | bit(o.thin, 4) | bit(o.tint, 8) | bit(o.wear.is_some(), 16) | bit(o.dirt.is_some(), 32) | bit(o.other.is_some(), 64) | bit(o.water.as_ref().is_some_and(|w| w.falls), 128) | bit(o.pane(), 256) | (o.burns as u32) << 9 | bit(o.layered, 2048),
                cut: if let Holes::Cut(at) = o.holes { at } else { 0. }, bumpy: o.normal_map.as_ref().map_or(0., |n| n.1), group: NONE, pics, table, table_ior, grain, grain_by, other: o.other.unwrap_or_default(), cover, water, strips: o.strips.and_then(|s| s.kind).unwrap_or(NONE), soft_on: o.soft_on as u32, pad: [0; 1],
            });
        }
        // Faces that rays have to ask about lie in a part of the tree of their own: the rest cost no questions.
        let asked: Vec<bool> = own.iter().map(|o| o.holes != Holes::None || o.glass > 0.).collect();
        asks |= !t.seen || asked.iter().any(|a| *a);
        let (mut order, mut solid, mut index) = (NONE, faces as u32, vert.0);
        let mask: Vec<u8> = asked.iter().map(|a| *a as u8).collect();
        let shape = if goer > 0 { [0; 32] } else if asked.iter().any(|a| *a) {
            let k = key(&[b"order", &vert.1, &mat.map_or([0; 32], |m| m.1), &mask]);
            let made = || -> Vec<u32> {
                let (a, b): (Vec<u32>, Vec<u32>) = (0..faces as u32).partition(|f| !asked[of(*f as usize)]);
                let mut all = vec![a.len() as u32];
                all.resize(super::store::STEP as usize, 0);
                all.extend(a.iter().chain(&b));
                all
            };
            let (at, some) = store.made(gpu.0, gpu.1, k, made)?;
            let first = match some { Some(l) => { store.facts.insert(k, l[0] as u64); l[0] } None => *store.facts.get(&k).unwrap_or(&NONE.into()) as u32 };
            if first == NONE {
                return Err("what it knew of a mesh was lost".into());
            }
            (order, solid) = (at + super::store::STEP, first);
            let k = key(&[b"index", &k]);
            index = store.made(gpu.0, gpu.1, k, || {
                let (a, b): (Vec<usize>, Vec<usize>) = (0..faces).partition(|f| !asked[of(*f)]);
                a.iter().chain(&b).flat_map(|f| m.corner_verts[f * 3..f * 3 + 3].iter().copied()).collect()
            })?.0;
            key(&[&pos.1, &k])
        } else {
            key(&[&pos.1, &vert.1])
        };
        if goer == 0 && !store.grown(&shape) && !plans.iter().any(|p| p.key == shape) {
            plans.push(Plan { key: shape, points: m.positions.len() as u32, pos: pos.0, index, faces: faces as u32, first: solid });
        }
        let (geo, from) = (geos.len() as u32, insts.len());
        let rows = |xf: &Xf| std::array::from_fn(|r| std::array::from_fn(|c| xf.0[r][c] as f32));
        let bits = flip as u32 | (t.seen as u32) << 1 | (t.subject as u32) << 2 | goer << 8;
        if once {
            insts.push(Inst { rows: rows(&xf), id: [geo, first as u32, tri, bits], twin: [NONE, 0, 0, 0] });
        }
        for c in t.many {
            let at = t.xf.then_after(&c.place());
            let d = at.determinant();
            // One squashed flat is not there.
            if d.abs() < 1e-18 || !d.is_finite() {
                continue;
            }
            // No recipe mirrors one yet. The processor shades it by its triangles, which then face inwards: not the same picture.
            if d < 0. {
                return Err("it has copies that are mirrored".into());
            }
            twins += 1;
            insts.push(Inst { rows: rows(&at), id: [geo, first as u32, tri, bits], twin: [u32::from_le_bytes(c.tint), twins.wrapping_mul(0x85eb_ca6b), 0, 0] });
        }
        let at = |l: Option<(u32, [u8; 32])>| l.map_or(NONE, |l| l.0);
        geos.push(Geo { pos: pos.0, vert: vert.0, normal: at(normal), uv: at(uv), color: at(color), mat: at(mat), order, first: solid, mats: many as u32, pad: [0; 3] });
        if goer == 0 {
            trees.extend((from..insts.len()).map(|i| (shape, i as u32, 1 | (t.seen as u8) << 1)));
        }
        tri = tri.checked_add(faces as u32).ok_or("it has more triangles than can be counted")?;
    }
    if insts.len() >> 24 > 0 {
        return Err(format!("it has {} things", insts.len()));
    }
    if mats.len() > 65_534 {
        return Err(format!("it has {} materials", mats.len()));
    }
    if asks {
        s.flags |= on::ASKS;
    }

    // What glows is aimed for by its material, the brightest first; past the room there is, a path finds the rest itself.
    let mut groups: Vec<(usize, Group, Vec<[u32; 2]>)> = glows.into_iter().map(|(k, g, l, at, far)| {
        let mut g = Group::new(g, l);
        if !far.is_empty() {
            g.reaches(|l| if l.tri == 0 { far.clone() } else { Vec::new() });
        }
        (k, g, at)
    }).collect();
    groups.sort_by(|a, b| b.1.power().total_cmp(&a.1.power()));
    groups.truncate(MOST.saturating_sub(job.lights.len() + 1));
    let mut words: Vec<u32> = Vec::new();
    for (i, (k, g, at)) in groups.iter().enumerate() {
        mats[*k].group = i as u32;
        let (sums, mid, reach) = g.parts();
        let tris = store.own(gpu.0, gpu.1, bytemuck::cast_slice(at))?;
        let sums = store.own(gpu.0, gpu.1, bytemuck::cast_slice(sums))?;
        words.extend(g.glow.iter().chain([&g.area]).chain(&mid).chain([&reach]).map(|x| x.to_bits()));
        words.extend([at.len() as u32, tris, sums, 0]);
    }
    s.groups = store.own(gpu.0, gpu.1, &words)?;
    let mut lamps: Vec<Lamp> = job.lights.iter().map(lamp).collect();
    s.lights = lamps.len() as u32 | (groups.len() as u32) << 16;
    if job.lights.iter().any(|l| l.seen) {
        s.flags |= on::LIT_SEEN;
    }
    world(store, gpu, job.world, &mut s)?;
    // Each fine tile that is named: where it lies, and its two sides.
    let mut words = vec![NONE; if tiles == 0 { 0 } else { 63 * 3 }];
    for n in (1..64u8).filter(|n| tiles >> n & 1 == 1) {
        if let Some(t) = grain::drawn(n) {
            let at = store.made(gpu.0, gpu.1, key(&[b"tile", &grain::LIBRARY.to_le_bytes(), &[n]]), || t.copies().iter().flatten().map(|p| u32::from_le_bytes(*p)).collect())?.0;
            words[(n as usize - 1) * 3..][..3].copy_from_slice(&[at, t.size[0].to_bits(), t.size[1].to_bits()]);
        }
    }
    s.tiles = store.own(gpu.0, gpu.1, &words)?;
    s.table = store.list(gpu.0, gpu.1, bytemuck::cast_slice(crate::render::surface::given()))?.0;

    // Trees over what is new, and one over all that stand in the picture.
    use wgpu::{AccelerationStructureFlags as F, AccelerationStructureGeometryFlags as G, AccelerationStructureUpdateMode as U};
    let sizes: Vec<Vec<wgpu::BlasTriangleGeometrySizeDescriptor>> = plans.iter().map(|p| {
        let part = |faces: u32, flags: G| wgpu::BlasTriangleGeometrySizeDescriptor { vertex_format: wgpu::VertexFormat::Float32x3, vertex_count: p.points, index_format: Some(wgpu::IndexFormat::Uint32), index_count: Some(faces * 3), flags };
        [(p.first, G::OPAQUE), (p.faces - p.first, G::NO_DUPLICATE_ANY_HIT_INVOCATION)].into_iter().filter(|x| x.0 > 0).map(|x| part(x.0, x.1)).collect()
    }).collect();
    for (p, s) in plans.iter().zip(&sizes) {
        store.plant(p.key, p.faces as u64, || device.create_blas(&wgpu::CreateBlasDescriptor { label: None, flags: F::PREFER_FAST_TRACE, update_mode: U::Build }, wgpu::BlasGeometrySizeDescriptors::Triangles { descriptors: s.clone() }))?;
    }
    let hair = job.hair.map(|h| combed(store, gpu, h, &mut s)).transpose()?;
    // Hair is the last of all.
    let last = trees.len() + going.all.len() * going.steps as usize;
    let mut tlas = device.create_tlas(&wgpu::CreateTlasDescriptor { label: None, flags: F::PREFER_FAST_TRACE, update_mode: U::Build, max_instances: (last + 1) as u32 });
    if let Some(h) = hair.as_ref().filter(|h| h.grown && !h.none()) {
        if let Some(slot) = tlas.get_mut_single(last) {
            *slot = Some(h.instance(store));
        }
    }
    for (i, (k, of, mask)) in trees.iter().enumerate() {
        let rows: [f32; 12] = std::array::from_fn(|n| insts[*of as usize].rows[n / 4][n % 4]);
        if let Some(slot) = tlas.get_mut_single(i) {
            *slot = Some(wgpu::TlasInstance::new(&store.trees[k].blas, rows, *of, *mask, 0, wgpu::AccelerationStructureInstanceFlags::empty()));
        }
    }
    let heap = store.heap.clone();
    let entries: Vec<wgpu::BlasBuildEntry> = plans.iter().zip(&sizes).map(|(p, sizes)| {
        let mut from = p.index;
        wgpu::BlasBuildEntry { blas: &store.trees[&p.key].blas, geometry: wgpu::BlasGeometries::TriangleGeometries(sizes.iter().map(|size| {
            let first_index = Some(from);
            from += size.index_count.unwrap_or(0);
            wgpu::BlasTriangleGeometry { size, vertex_buffer: &heap, first_vertex: p.pos / 3, vertex_stride: 12, index_buffer: Some(&heap), first_index, transform_buffer: None, transform_buffer_offset: None }
        }).collect()) }
    }).collect();
    let mut enc = device.create_command_encoder(&Default::default());
    enc.build_acceleration_structures(&entries, [&tlas]);
    drop(entries);
    super::card::send(&queue, enc)?;

    going.told(store, gpu, &mut s)?;
    if !going.all.is_empty() {
        s.flags |= on::TRIS_GO | on::MOVES;
    }
    let mut lines = 0;
    if let Some(g) = job.glows {
        let made = glow::shine(&mut card.store, (&card.device, &card.queue), g)?;
        (s.glows, lines) = (made.at, made.lines);
        for (light, flame) in made.fires {
            lamps[light].fire = flame;
        }
        if g.moves() {
            s.flags |= on::GLOWS_GO | on::MOVES;
        }
    }
    let air = hang(card, job, &mut s)?;
    for (light, flame) in air.fires() {
        lamps[light].fire = flame;
    }
    let insts = card.filled("insts", bytemuck::cast_slice(&insts));
    let geos = card.filled("geos", bytemuck::cast_slice(&geos));
    let mats = card.filled("mats", bytemuck::cast_slice(&mats));
    let lamps = card.filled("lamps", bytemuck::cast_slice(&lamps));
    card.well()?;
    Ok(Loaded { setup: s, tlas, insts, geos, mats, lamps, air, going, hair, still: trees.len(), lines, notes })
}
