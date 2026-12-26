//! A coat as a game draws it where it is short, and what lies under it where it is long: the skin's own surface so many times over
//! itself, each layer farther out along the lie of the hair, with a picture of hairs that lets through more the farther out it is.
//! How long the hair is, which way it lies and what colour it has is read off the strands, so it is the coat the strands draw.
//!
//! Any viewer of a .glb shows it: the picture's fourth channel says how high the hair there reaches, a layer's vertex colour how
//! high that is, and what of the two multiplied is under the cut is not there. The colour itself is the vertices' too.

use super::cards::{Cards, Piece};
use super::{ease, luck, mix, Groom};
use crate::rig::Figure;
use crate::tex::{Green, Kind, Maps, Out, Said};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::collections::{BinaryHeap, HashMap};
use std::sync::Arc;

/// Layers on the model itself, and triangles in all of them.
const LAYERS: usize = 12;
const TRIS: usize = 96_000;
/// Of the triangles a coat is given these are its layers', the rest its strips'.
pub const LAYERED: f64 = 0.76;
/// What a coat takes that nobody gave a number.
pub const USUAL: u32 = 126_000;
/// Farther out than this, in the coat's centimetres, there are strips: layers so far apart are seen as layers.
const HIGH: f32 = 3.4;
/// Pixels the picture has a side, and how many times its hairs go into it.
const SIDE: usize = 1024;
const TIMES: f32 = 15.;
/// A sparser version with less than this of the triangles is painted skin alone.
const BARE: f64 = 0.12;

/// What a coat is at a corner of the skin.
#[derive(Clone, Copy)]
struct Here { much: f32, tone: V3, way: V3, long: f32, out: [V3; LAYERS + 1] }

/// Places in boxes of so wide.
struct Boxes<'a> { at: &'a [super::Root], wide: f32, of: HashMap<[i32; 3], Vec<u32>> }

impl<'a> Boxes<'a> {
    fn new(at: &'a [super::Root], wide: f32) -> Boxes<'a> {
        let mut of: HashMap<[i32; 3], Vec<u32>> = HashMap::new();
        for (i, r) in at.iter().enumerate() { of.entry(r.at.map(|x| (x / wide).floor() as i32)).or_default().push(i as u32) }
        Boxes { at, wide, of }
    }

    /// The nearest so many within a box's width, the nearest first.
    fn near(&self, p: V3, many: usize) -> Vec<(f32, u32)> {
        let b = p.map(|x| (x / self.wide).floor() as i32);
        let mut out: Vec<(f32, u32)> = (0..27).flat_map(|i| self.of.get(&[b[0] + i % 3 - 1, b[1] + i / 3 % 3 - 1, b[2] + i / 9 - 1])).flatten().map(|i| (len(sub(self.at[*i as usize].at, p)), *i)).filter(|x| x.0 < self.wide).collect();
        out.sort_unstable_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
        out.truncate(many);
        out
    }
}

/// Whether a material is a coat's layers: its vertices' colour is its own, not wear and dirt.
pub fn is_pelt(m: &serde_json::Value) -> bool { m["extras"]["relay"]["fur"].is_object() }

/// Whether a groom is a coat that lies on a skin, not hair that hangs.
pub fn is_for(g: &Groom) -> bool { g.varied && g.kind == "fur" && !g.roots.is_empty() }

static FEWER: super::lay::Kept<Option<Figure>> = super::lay::Kept::new();

/// The skin a coat grows on, as few triangles as a layer has, each corner once.
fn skin(f: &Figure, tris: usize) -> Option<Figure> {
    let names = if f.named.is_empty() { &f.mats } else { &f.named };
    let slots = f.mesh.u32s("named").or_else(|| f.mesh.u32s("mat"))?;
    let furry: Vec<bool> = names.iter().map(|n| matches!(n.as_str(), "Skin" | "Head")).collect();
    let all = !furry.contains(&true);
    let mut s = f.with_faces(|t| all && f.mats.len() == 1 || furry.get(slots[t] as usize) == Some(&true));
    // Where its own picture has seams is nothing to a layer.
    s.mesh.layers.clear();
    if s.mesh.faces() == 0 { return None }
    if s.mesh.faces() <= tris { return Some(s) }
    // All of it that has a say in which triangles go: a coat in another colour lies on the same ones.
    let mut h = blake3::Hasher::new();
    super::lay::feed(&mut h, [tris as u32, s.mesh.faces() as u32, s.mesh.vertices() as u32, f.mats.len() as u32].into_iter());
    super::lay::feed(&mut h, s.mesh.positions.iter().flat_map(super::lay::bits));
    super::lay::feed(&mut h, s.mesh.corner_verts.iter().copied());
    super::lay::feed(&mut h, s.skin.iter().flat_map(|w| w.iter().flat_map(|(j, x)| [*j as u32, x.to_bits()])));
    for m in &s.morphs { h.update(m.name.as_bytes()); super::lay::feed(&mut h, m.moves.iter().flat_map(|(v, d)| { let d = super::lay::bits(d); [*v, d[0], d[1], d[2]] })); }
    let few = FEWER.or(*h.finalize().as_bytes(), || {
        let whole = relay_mesh::bvh::Bvh::of(&s.mesh);
        let mut s = s.clone().fewer(tris).ok()?;
        above(&mut s, &whole);
        // What a layer needs and no more: it is kept.
        Some(Figure { mesh: s.mesh, skin: s.skin, morphs: s.morphs, ..Default::default() })
    });
    (*few).clone()
}

/// Fewer triangles cut through what is round: each corner goes out as far as the skin stands over the triangles at it, or that
/// would come through the coat as a bald patch.
fn above(s: &mut Figure, whole: &relay_mesh::bvh::Bvh) {
    const MOST: f32 = 0.012;
    let tris: Vec<[u32; 3]> = s.mesh.tris().collect();
    for _ in 0..2 {
        let at = &s.mesh.positions;
        let over: Vec<(V3, f32)> = tris.par_iter().map(|t| {
            let [a, b, c] = t.map(|v| at[v as usize]);
            let n = cross(sub(b, a), sub(c, a));
            let up = unit(n);
            let far = [[1., 1., 1.], [1., 1., 0.], [0., 1., 1.], [1., 0., 1.], [4., 1., 1.], [1., 4., 1.], [1., 1., 4.]].iter().filter_map(|w: &V3| {
                let p = mul(add(add(mul(a, w[0]), mul(b, w[1])), mul(c, w[2])), 1. / (w[0] + w[1] + w[2]));
                let q = whole.nearest(p, MOST)?.1;
                Some(dot(sub(q, p), up))
            }).fold(0f32, f32::max);
            (n, far)
        }).collect();
        let (mut up, mut by) = (vec![[0f32; 3]; at.len()], vec![0f32; at.len()]);
        for (t, (n, far)) in tris.iter().zip(&over) { for v in t { up[*v as usize] = add(up[*v as usize], *n); by[*v as usize] = by[*v as usize].max(*far) } }
        for (p, (n, by)) in Arc::make_mut(&mut s.mesh.positions).iter_mut().zip(up.iter().zip(&by)) { *p = add(*p, mul(unit(*n), *by)) }
    }
}

impl Groom {
    /// The coat at each of some places on its skin that face that way.
    fn here(&self, at: &[V3], up: &[V3]) -> Vec<Option<Here>> {
        let boxes = Boxes::new(&self.roots, 1.3 * self.cm);
        at.par_iter().zip(up).map(|(p, up)| {
            // Not through a thin ear or from one lip to the other: only hair that grows the way the skin there faces.
            let near: Vec<(f32, u32)> = boxes.near(*p, 40).into_iter().filter(|(_, i)| { let q = self.ground[self.roots[*i as usize].by[0] as usize * self.n]; dot([q[0], q[1], q[2]], *up) > 0.2 }).take(14).collect();
            let first = near.first()?;
            let much = 1. - ease((first.0 / self.cm - 0.16) / 0.40);
            let (mut out, mut tone, mut all) = ([[0f32; 3]; LAYERS + 1], [0f32; 3], 0f32);
            for (d, i) in &near {
                let r = &self.roots[*i as usize];
                let w = 1. / (d + 0.2 * self.cm);
                all += w;
                if let Some(t) = self.tones.get(*i as usize) { tone = add(tone, mul(*t, w)) }
                for (k, o) in out.iter_mut().enumerate() {
                    let x = k as f32 / LAYERS as f32 * (self.n - 1) as f32;
                    let j = (x as usize).min(self.n - 2);
                    for (g, gw) in r.by.iter().zip(r.w) {
                        let g = &self.guides[*g as usize * self.n..];
                        *o = add(*o, mul(sub(lerp(g[j], g[j + 1], x - j as f32), g[0]), w * gw));
                    }
                }
            }
            out.iter_mut().for_each(|o| *o = mul(*o, 1. / all));
            let long = len(out[LAYERS]);
            let high = out.iter().map(|o| dot(*o, *up)).fold(0f32, f32::max);
            // What lies along the skin does so in the picture as well: of the way to the tip a layer goes a part, and up it goes evenly.
            let by = (HIGH * self.cm / high.max(1e-6)).min(1.);
            // Strands lie over it: it is their wool, and as high as they are it would be all that is seen of them.
            let high = high * mix(0.60, 0.80, ease((long / self.cm - 1.2) / 3.));
            let least = 0.08 * self.cm;
            let way = sub(out[LAYERS], mul(*up, dot(out[LAYERS], *up)));
            for (k, o) in out.iter_mut().enumerate() {
                let t = k as f32 / LAYERS as f32;
                let flat = sub(*o, mul(*up, dot(*o, *up)));
                *o = add(mul(flat, 0.45 * by), mul(*up, least * 0.5 + (high * by).max(least) * t));
            }
            Some(Here { much, tone: if self.tones.is_empty() { self.look.color } else { mul(tone, 1. / all) }, way: unit(way), long, out })
        }).collect()
    }
}

/// The skin cut in pieces laid flat, on each of which the hair of the picture lies as the coat does: `at` whose corner each point
/// of them is, and where on the picture.
struct Flat { at: Vec<u32>, uv: Vec<[f32; 2]>, tris: Vec<[u32; 3]> }

static CUT: super::lay::Kept<Flat> = super::lay::Kept::new();

/// The same, kept: in another colour a coat is cut as it was.
fn cut(at: &[V3], tris: &[[u32; 3]], way: &[V3], size: &[f32], cm: f32, seed: u32) -> Arc<Flat> {
    use super::lay::{bits, feed};
    let mut h = blake3::Hasher::new();
    feed(&mut h, [at.len() as u32, tris.len() as u32, cm.to_bits(), seed].into_iter());
    feed(&mut h, at.iter().chain(way).flat_map(bits));
    feed(&mut h, size.iter().map(|x| x.to_bits()));
    feed(&mut h, tris.iter().flatten().copied());
    CUT.or(*h.finalize().as_bytes(), || flat(at, tris, way, size, cm, seed))
}

/// Laid flat piece by piece: down the picture along the hair, and as large as the hair there is long.
fn flat(at: &[V3], tris: &[[u32; 3]], way: &[V3], size: &[f32], cm: f32, seed: u32) -> Flat {
    let each: Vec<(V3, V3, V3, f32)> = tris.iter().map(|t| {
        let [a, b, c] = t.map(|v| at[v as usize]);
        let n = cross(sub(b, a), sub(c, a));
        let w = t.iter().fold([0.; 3], |s, v| add(s, way[*v as usize]));
        let n1 = unit(n);
        (mul(add(add(a, b), c), 1. / 3.), n1, unit(sub(w, mul(n1, dot(w, n1)))), len(n) / 2.)
    }).collect();
    let mut beside: HashMap<[u32; 2], Vec<u32>> = HashMap::new();
    for (i, t) in tris.iter().enumerate() { for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); beside.entry([a.min(b), a.max(b)]).or_default().push(i as u32) } }
    // Each piece grows from one place as far as the hair goes one way.
    let mut of = vec![u32::MAX; tris.len()];
    let mut pieces: Vec<Vec<u32>> = Vec::new();
    let mut order: Vec<u32> = (0..tris.len() as u32).collect();
    order.sort_by(|a, b| luck(seed, *a, 140).total_cmp(&luck(seed, *b, 140)).then(a.cmp(b)));
    #[derive(PartialEq)]
    struct Next(f32, u32);
    impl Eq for Next {}
    impl Ord for Next { fn cmp(&self, o: &Next) -> std::cmp::Ordering { o.0.total_cmp(&self.0).then(o.1.cmp(&self.1)) } }
    impl PartialOrd for Next { fn partial_cmp(&self, o: &Next) -> Option<std::cmp::Ordering> { Some(self.cmp(o)) } }
    for s in order {
        if of[s as usize] != u32::MAX { continue }
        let me = pieces.len() as u32;
        let mut piece = Vec::new();
        let mut next = BinaryHeap::from([Next(0., s)]);
        while let Some(Next(far, t)) = next.pop() {
            if of[t as usize] != u32::MAX { continue }
            of[t as usize] = me;
            piece.push(t);
            let own = &each[t as usize];
            for k in 0..3 {
                let (a, b) = (tris[t as usize][k], tris[t as usize][(k + 1) % 3]);
                for o in &beside[&[a.min(b), a.max(b)]] {
                    if of[*o as usize] != u32::MAX { continue }
                    let other = &each[*o as usize];
                    let turn = 1. - dot(own.2, other.2).clamp(-1., 1.);
                    let bend = 1. - dot(own.1, other.1).clamp(-1., 1.);
                    let far = far + len(sub(own.0, other.0)) + cm * (60. * turn + 8. * bend);
                    if far < 17. * cm { next.push(Next(far, *o)) }
                }
            }
        }
        pieces.push(piece);
    }
    let made: Vec<Flat> = pieces.par_iter().enumerate().map(|(p, piece)| {
        let mut to: HashMap<u32, u32> = HashMap::new();
        let mut own = Vec::new();
        let t: Vec<[u32; 3]> = piece.iter().map(|t| tris[*t as usize].map(|v| *to.entry(v).or_insert_with(|| { own.push(v); own.len() as u32 - 1 }))).collect();
        let n = own.len();
        // The shape whose slopes come nearest to those wanted: across the hair one way, along it the other.
        let mut rows: Vec<HashMap<u32, f32>> = vec![HashMap::new(); n];
        let mut want = vec![[0f32; 2]; n];
        for (t, f) in t.iter().zip(piece) {
            let (_, up, way, area) = each[*f as usize];
            if area < 1e-12 { continue }
            let q = t.map(|v| at[own[v as usize] as usize]);
            let size = t.iter().map(|v| size[own[*v as usize] as usize]).sum::<f32>() / 3.;
            let slope: [V3; 3] = std::array::from_fn(|k| mul(cross(up, sub(q[(k + 2) % 3], q[(k + 1) % 3])), 0.5 / area));
            let side = cross(way, up);
            for i in 0..3 {
                want[t[i] as usize][0] += area * dot(slope[i], side) / size;
                want[t[i] as usize][1] += area * dot(slope[i], way) / size;
                for j in 0..3 { *rows[t[i] as usize].entry(t[j]).or_insert(0.) += area * dot(slope[i], slope[j]) }
            }
        }
        let rows: Vec<Vec<(u32, f32)>> = rows.into_iter().map(|r| { let mut r: Vec<_> = r.into_iter().collect(); r.sort_unstable_by_key(|x| x.0); r }).collect();
        let [u, v] = [0, 1].map(|k| solved(&rows, &want.iter().map(|w| w[k]).collect::<Vec<_>>()));
        // Each from a place of its own in the picture.
        let from = [luck(seed, p as u32, 141), luck(seed, p as u32, 142)];
        Flat { uv: u.iter().zip(&v).map(|(u, v)| [u + from[0], v + from[1]]).collect(), at: own, tris: t }
    }).collect();
    let mut out = Flat { at: Vec::new(), uv: Vec::new(), tris: Vec::new() };
    for m in made {
        let n = out.at.len() as u32;
        out.at.extend(m.at);
        out.uv.extend(m.uv);
        out.tris.extend(m.tris.iter().map(|t| t.map(|v| v + n)));
    }
    out
}

/// What times a table of few numbers gives those wanted, but for a number added to all: by steps each across all before it.
fn solved(rows: &[Vec<(u32, f32)>], want: &[f32]) -> Vec<f32> {
    let n = rows.len();
    let own: Vec<f32> = rows.iter().enumerate().map(|(i, r)| r.iter().find(|x| x.0 as usize == i).map_or(1., |x| x.1).max(1e-9)).collect();
    let sum = |a: &[f32], b: &[f32]| a.iter().zip(b).map(|(a, b)| *a as f64 * *b as f64).sum::<f64>();
    let mut x = vec![0f32; n];
    let mut r = want.to_vec();
    let mut z: Vec<f32> = r.iter().zip(&own).map(|(r, d)| r / d).collect();
    let mut p = z.clone();
    let mut was = sum(&r, &z);
    let first = was;
    for _ in 0..(4 * n).min(600) {
        if was <= 1e-10 * first.max(1e-20) { break }
        let q: Vec<f32> = rows.iter().map(|r| r.iter().map(|(j, k)| p[*j as usize] * k).sum()).collect();
        let by = (was / sum(&p, &q).max(1e-30)) as f32;
        for i in 0..n { x[i] += by * p[i]; r[i] -= by * q[i]; z[i] = r[i] / own[i] }
        let now = sum(&r, &z);
        let on = (now / was) as f32;
        for i in 0..n { p[i] = z[i] + on * p[i] }
        was = now;
    }
    let mid = x.iter().sum::<f32>() / n.max(1) as f32;
    x.iter().map(|v| v - mid).collect()
}

/// The picture of the hair of every coat, the same on all four sides: how light each hair is, and how high it is there. Hairs run
/// down it from the root, a few to a point.
fn picture(seed: u32) -> (Vec<u8>, Vec<u8>) {
    let n = SIDE as i32;
    let long = SIDE as f32 / TIMES;
    let (mut high, mut light) = (vec![0f32; SIDE * SIDE], vec![0f32; SIDE * SIDE]);
    let mut along = vec![0f32; SIDE * SIDE];
    let cells = (TIMES * 1.6) as i32;
    let cell = SIDE as f32 / cells as f32;
    for i in 0..46_000u32 {
        let own = |k: u32| luck(seed, i, k);
        let (x, y) = (own(1) * SIDE as f32, own(2) * SIDE as f32);
        // The lock it is of: nearest of a few strewn about, over the picture's edges.
        let mut lock = (f32::MAX, [0f32; 2], 0u32);
        let c = [(x / cell) as i32, (y / cell) as i32];
        for d in 0..9 {
            let q = [c[0] + d % 3 - 1, c[1] + d / 3 - 1];
            let id = (q[0].rem_euclid(cells) + q[1].rem_euclid(cells) * cells) as u32;
            let at = [(q[0] as f32 + luck(seed, id, 11)) * cell, (q[1] as f32 + luck(seed, id, 12)) * cell];
            let far = (at[0] - x).hypot(0.55 * (at[1] - y));
            if far < lock.0 { lock = (far, at, id) }
        }
        let of = |k: u32| luck(seed, lock.2, k);
        let l = long * mix(0.75, 1.6, own(3)) * mix(0.8, 1.2, of(13));
        let aside = 0.62 * (lock.1[0] - x) + long * (0.16 * (own(4) - 0.5) + 0.34 * (of(14) - 0.5));
        let tall = mix(0.42, 1., own(5).powf(1.3)) * mix(0.55, 1., of(15));
        let shade = mix(0.62, 1.16, own(6)) * mix(0.60, 1.20, of(16));
        let half = mix(1.0, 1.75, own(7));
        for s in 0..=(l as i32) {
            let t = s as f32 / l;
            let (px, py) = (x + aside * t * t, (y + s as f32).floor() as i32);
            let wide = half * (1. - 0.85 * t.powi(3)) * mix(0.6, 1., ease(t * 4.));
            // It comes up out of the coat, and its tip is the highest of it.
            let h = tall * mix(0.10, 1., t.powf(0.8));
            for q in (px - wide).floor() as i32..=(px + wide).ceil() as i32 {
                let off = (q as f32 + 0.5 - px).abs() / wide.max(0.3);
                if off > 1.15 { continue }
                let h = h * (1. - 0.30 * off * off);
                let at = (py.rem_euclid(n) * n + q.rem_euclid(n)) as usize;
                if h > high[at] { (high[at], light[at], along[at]) = (h, shade * mix(0.62, 1.06, t) * (1. - 0.28 * off * off), t) }
            }
        }
    }
    let b = |x: f32| (x.clamp(0., 1.) * 255. + 0.5) as u8;
    let mean = light.iter().sum::<f32>() / light.len() as f32;
    let color = light.iter().zip(&high).flat_map(|(l, h)| { let c = b(crate::render::material::to_srgb(l / mean * MEAN)); [c, c, c, b(0.5 + 0.5 * h)] }).collect();
    // Light deep in it, how rough, and no metal.
    let orm = high.iter().zip(&light).flat_map(|(h, l)| [b(mix(0.45, 1., *h)), b(0.84 + 0.2 * (l / mean - 1.)), 0]).collect();
    (color, orm)
}

/// How light the picture is as a whole: what is lighter than that has room to be so.
const MEAN: f32 = 0.55;

fn pictures(mat: &str) -> Maps {
    static ONE: std::sync::OnceLock<Vec<(Kind, Arc<Vec<u8>>)>> = std::sync::OnceLock::new();
    let files = ONE.get_or_init(drawn).clone();
    Maps { size: SIDE as u32, material: mat.into(), green: Green::Unreal, out: Out::Glb, files, grain: None, said: Said { size: SIDE as u32, pieces: 1, ..Default::default() }, others: Vec::new() }
}

/// The same for every coat there is, so it is drawn once.
fn drawn() -> Vec<(Kind, Arc<Vec<u8>>)> {
    let (color, orm) = picture(5);
    let flat: Vec<u8> = [128, 128, 255].repeat(16);
    let png = |px: &[u8], side: usize, how| Arc::new(crate::tex::paint::png(px, side, how));
    vec![(Kind::Color, png(&color, SIDE, png::ColorType::Rgba)), (Kind::Normal, png(&flat, 4, png::ColorType::Rgb)), (Kind::Orm, png(&orm, SIDE, png::ColorType::Rgb))]
}

/// A colour as it is among hairs of it: light goes from one to the next, and has more of that colour each time. A pale one gains
/// by it; one that is strong already has its own.
pub fn among(c: V3) -> V3 {
    let (most, least) = (c.iter().copied().fold(1e-4, f32::max), c.iter().copied().fold(1., f32::min).max(0.));
    c.map(|x| x * (x / most).max(1e-3).powf(0.9 * (least / most).powi(2)))
}

/// The layers of a figure's coat, for the model and each of its sparser versions.
pub fn pelt(g: &Groom, f: &Figure, mat: &str, lods: &[f64]) -> Option<Cards> {
    if !is_for(g) { return None }
    let tris = g.tris.map_or(TRIS as f64, |t| t as f64 * LAYERED);
    let shares: Vec<f64> = std::iter::once(1.).chain(lods.iter().copied()).collect();
    let mut top = 1e-3f32;
    let names = if f.named.is_empty() { &f.mats } else { &f.named };
    let slots = f.mesh.u32s("named").or_else(|| f.mesh.u32s("mat"))?;
    let rims: Vec<[V3; 3]> = (0..f.mesh.faces()).filter(|t| names.get(slots[*t] as usize).is_some_and(|n| matches!(n.as_str(), "Eye" | "Nose"))).map(|t| { let v = f.mesh.face_verts(t); [0, 1, 2].map(|k| f.mesh.positions[v[k] as usize]) }).collect();
    let bare = (!rims.is_empty()).then(|| relay_mesh::bvh::Bvh::new(rims));
    let made: Vec<Piece> = shares.iter().map(|share| {
        if *share < BARE { return Piece::default() }
        // Half of what is left out is layers, half is triangles of each.
        let layers = ((LAYERS as f64 * (share * tris / TRIS as f64).sqrt()).round() as usize).clamp(3, LAYERS);
        let Some(s) = skin(f, (share * tris / layers as f64) as usize) else { return Piece::default() };
        let (at, tris): (&[V3], Vec<[u32; 3]>) = (&s.mesh.positions, s.mesh.tris().collect());
        let mut up = vec![[0f32; 3]; at.len()];
        for t in &tris {
            let [a, b, c] = t.map(|v| at[v as usize]);
            let n = cross(sub(b, a), sub(c, a));
            t.iter().for_each(|v| up[*v as usize] = add(up[*v as usize], n));
        }
        up.iter_mut().for_each(|n| *n = unit(*n));
        let mut here = g.here(at, &up);
        // Round an eye and a nose there is a rim no hair grows on, narrower than a layer's triangles.
        if let Some(b) = &bare { here.par_iter_mut().zip(at).for_each(|(h, p)| if let (Some(h), Some(n)) = (h, b.nearest(*p, 0.9 * g.cm)) { h.much *= ease((len(sub(n.1, *p)) / g.cm - 0.12) / 0.34) }) }
        let tris: Vec<[u32; 3]> = tris.into_iter().filter(|t| t.iter().any(|v| here[*v as usize].is_some_and(|h| h.much > 0.))).collect();
        let way: Vec<V3> = here.iter().map(|h| h.map_or([0., 1e-3, 0.], |h| h.way)).collect();
        // As long as half of a hair is seen of it, the rest under the next.
        let size: Vec<f32> = here.iter().map(|h| TIMES * h.map_or(0.6 * g.cm, |h| 0.45 * h.long).clamp(0.60 * g.cm, 1.5 * g.cm)).collect();
        let laid = cut(at, &tris, &way, &size, g.cm, g.seed);
        let mut p = Piece::default();
        for k in 0..layers {
            let t = (k as f32 + 0.35) / (layers as f32 - 0.35);
            let from = p.at.len() as u32;
            for (v, uv) in laid.at.iter().zip(&laid.uv) {
                let v = *v as usize;
                let h = here[v];
                let x = t * LAYERS as f32;
                let j = (x as usize).min(LAYERS - 1);
                let to = h.map_or([0.; 3], |h| lerp(h.out[j], h.out[j + 1], x - j as f32));
                p.at.push(add(at[v], to));
                p.up.push(up[v]);
                p.side.push(unit(cross(way[v], up[v])));
                p.uv.push(*uv);
                p.hang.push(s.skin[v]);
                // It ends where no hair grows: the layers get thinner one after the other from the outmost in.
                let much = h.map_or(0., |h| h.much);
                let cut = 1. - much * (1. - t);
                let deep = mix(0.48, 1.04, t.powf(0.8)) / MEAN;
                let c = mul(among(h.map_or(g.look.color, |h| h.tone)), deep);
                top = c.iter().fold(top, |a, b| a.max(*b));
                p.tone.push([c[0], c[1], c[2], if much <= 0. { 0. } else { 0.5 / (0.5 + 0.5 * cut) }]);
            }
            p.tris.extend(laid.tris.iter().map(|t| t.map(|v| v + from)));
        }
        let many = laid.at.len() as u32;
        let mut spots: HashMap<u32, Vec<u32>> = HashMap::new();
        laid.at.iter().enumerate().for_each(|(i, v)| spots.entry(*v).or_default().push(i as u32));
        for (m, own) in s.morphs.iter().enumerate() {
            let Some(m) = f.morphs.iter().position(|x| x.name == own.name).or(Some(m)) else { continue };
            for (v, d) in &own.moves { for i in spots.get(v).into_iter().flatten() { for k in 0..layers as u32 { p.stir.push((m as u32, i + k * many, *d)) } } }
        }
        p
    }).collect();
    if made[0].tris.is_empty() { return None }
    let mut lods = made;
    let top = top.min(1.);
    lods.iter_mut().flat_map(|p| &mut p.tone).for_each(|t| (0..3).for_each(|k| t[k] = (t[k] / top).min(1.)));
    let r = |x: f32| (x as f64 * 1e4).round() / 1e4;
    let said = serde_json::json!({"name": mat, "alphaMode": "MASK", "alphaCutoff": 0.5, "doubleSided": false, "pbrMetallicRoughness": {"baseColorFactor": [r(top), r(top), r(top), 1.], "metallicFactor": 1., "roughnessFactor": 1.},
        // Rough all over: a smooth skin's shine on it would be a film of milk.
        "extensions": {"KHR_materials_specular": {"specularFactor": 0.2}},
        "extras": {"relay": {"fur": {"layers": LAYERS}}}});
    Some(Cards { mat: mat.into(), lods, maps: Arc::new(pictures(mat)), said })
}
