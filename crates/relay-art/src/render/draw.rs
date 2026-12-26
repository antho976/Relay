//! From what is asked for to a picture and what is to be said of it: things posed and put in
//! their places, the camera fitted to them, lamps set round them, and one picture or a sheet drawn.

use super::ask::{Ask, Back, Floor, ThingAsk, Times};
use super::crowd::Twin;
use super::eye::Eye;
use super::gpu;
use super::hair::{Comb, Sheaf, Tress};
use super::light::World;
use super::material::{to_srgb, Material};
use super::relief::Relief;
use super::mood::{self, Spot};
use super::scene::{Catch, Scene, Thing};
use super::shoot::{develop, Film, Print, Shot};
use super::trace::Rules;
use super::shaped::{self, Round};
use super::took::{Lap, Took};
use super::volume::Air;
use crate::fx::{FxAsk, Kind};
use crate::fluid::plume::{Stand, WIDTHS};
use crate::fluid::Cloud;
use crate::rig::{math::Trs, Figure};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, sub, unit, Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::sync::Arc;
use std::time::{Duration, Instant};

/// Something to draw, read and made of what it is made of.
#[derive(Clone)]
pub struct Given {
    pub figure: Arc<Figure>,
    /// The same with its hair by the strand, for a picture near enough to show one: `figure` has the strips of a game.
    pub combed: Option<Arc<Figure>>,
    pub mats: Vec<Material>,
    pub ask: ThingAsk,
    /// Where a recipe puts it, before the ask's own place.
    pub put: Xf,
    /// Of a clip's scene: it is there, but the picture is not of it and is not fitted to it.
    pub beside: bool,
    /// Where a clip has it carried.
    pub carried: Option<super::around::Carried>,
    /// Where it is many times, each before the ask's own place; empty: once.
    pub many: Arc<Vec<Twin>>,
}

/// One picture of a sheet: how the subject is turned and the time of its clips.
#[derive(Debug, Clone, Copy)]
pub(super) struct Cell {
    turn: f32,
    frame: u32,
    time: f32,
    /// Degrees a second it is being turned by, and how many seconds before or after its own time this is.
    rate: f32,
    off: f32,
}

impl Cell {
    pub(super) fn at(&self, off: f32) -> Cell {
        Cell { off, turn: self.turn + self.rate * off, ..*self }
    }

    pub(super) fn off(&self) -> f32 {
        self.off
    }

    /// The second it is of the film or the clip.
    pub(super) fn now(&self) -> f32 {
        self.time + self.off
    }
}

pub struct Drawn {
    pub print: Print,
    pub glow: Option<Print>,
    pub relief: Option<Relief>,
    /// What the pictures of a sheet are and where, for a game to cut them out by.
    pub sheet: Option<Value>,
    /// A film's pictures, when one was asked for; `print` is then its first.
    pub film: Vec<Print>,
    pub report: Value,
    pub took: Took,
}

impl Given {
    pub(super) fn clip<'a>(&'a self, ask: &'a Ask) -> Result<Option<&'a crate::rig::Clip>, String> {
        let sheet = ask.sheet.as_ref();
        let whole = sheet.and_then(|s| s.clip.as_deref()).or(ask.video.as_ref().and_then(|v| v.clip.as_deref()));
        match (&self.ask.clip, whole) {
            (Some(c), _) => self.figure.need(Some(c)).map(Some),
            // A sheet's clip moves all that have it; what has none stands still.
            (None, Some(c)) => Ok(self.figure.clip(c)),
            (None, None) if sheet.is_some_and(|s| s.frames > 1 || !matches!(s.times, Times::Even)) && !self.figure.clips.is_empty() => self.figure.need(None).map(Some),
            // A film of one that moves shows it moving, unless it is only turned round.
            (None, None) if ask.video.as_ref().is_some_and(|v| v.turn.is_none()) && !self.figure.clips.is_empty() => self.figure.need(None).map(Some),
            _ => Ok(None),
        }
        .map_err(|e| format!("{}: {e}", self.figure.name))
    }

    /// Its pose, and how much of each shape its face has.
    fn pose(&self, clip: Option<&crate::rig::Clip>, cell: &Cell) -> (Vec<Trs>, Vec<f32>) {
        // With no clip its hands are shut on what they hold all the same.
        let Some(c) = clip else { return (crate::rig::holds::standing(&self.figure), Vec::new()) };
        let (t, long) = (self.ask.time + cell.time, c.length());
        let t = if c.round_again() && long > 0. && t > long { t.rem_euclid(long) } else { t.clamp(0., long) };
        let (pose, t) = c.near(t, cell.off);
        // Face shapes change by frame as bones do.
        let at = t * c.fps;
        let i = (at as usize).min(c.morphs.len().saturating_sub(1));
        let amounts = match (c.morphs.get(i), c.morphs.get(i + 1)) {
            (Some(a), Some(b)) => a.iter().zip(b).map(|(a, b)| a + (b - a) * (at - i as f32).clamp(0., 1.)).collect(),
            (Some(a), None) => a.clone(),
            _ => Vec::new(),
        };
        (pose, amounts)
    }

    fn mesh(&self, clip: Option<&crate::rig::Clip>, cell: &Cell) -> Mesh {
        if clip.is_none() && self.figure.holds.is_empty() {
            return self.figure.mesh.clone();
        }
        let (pose, amounts) = self.pose(clip, cell);
        crate::rig::lining::posed(&self.figure, &pose, &amounts)
    }

    /// The guides of its hair in the world, in a pose; for each of its grooms.
    fn guides(&self, clip: Option<&crate::rig::Clip>, cell: &Cell) -> Vec<(&crate::groom::Groom, crate::groom::Posed)> {
        if self.figure.grooms.is_empty() {
            return Vec::new();
        }
        let (moves, amounts) = clip.map(|c| self.pose(Some(c), cell)).map_or((None, Vec::new()), |(p, a)| (Some(self.figure.moves(&p)), a));
        self.figure.grooms.iter().map(|g| (&**g, g.posed_with(moves.as_deref(), &amounts, g.points()))).collect()
    }

    /// Whether a picture is so near that it shows its hair by the strand: a pixel of it is no wider than a small lock.
    fn shows_hair(&self, clip: Option<&crate::rig::Clip>, cell: &Cell, eye: &Eye, across: u32) -> bool {
        let Some(f) = &self.combed else { return false };
        let xf = self.place(cell);
        let size = xf.determinant().abs().cbrt() as f32;
        let own = Given { figure: f.clone(), combed: None, ..self.clone() };
        own.guides(clip, cell).iter().any(|(g, posed)| { let shows = if g.varied { COAT_SHOWS } else { HAIR_SHOWS }; posed.points().iter().step_by(23).any(|p| eye.pixel(xf.point(*p), across) < shows * size * g.cm / 0.01) })
    }

    /// Whether it goes about by itself, as a whole.
    pub(super) fn goes(&self) -> bool {
        self.ask.speed != [0.; 3] || self.ask.spin != [0.; 3] || self.carried.is_some()
    }

    /// Where it stands before anything moves.
    pub(super) fn stands(&self) -> Xf {
        self.place(&Cell { turn: 0., frame: 0, time: 0., rate: 0., off: 0. })
    }

    fn place(&self, cell: &Cell) -> Xf {
        let (d, t) = (|v: V3| v.map(|x| x as f64), cell.time + cell.off);
        let mut at = Xf::at_rot(d(self.ask.at), d(self.ask.rot));
        if self.goes() {
            let spin = Trs { r: crate::rig::math::axis(self.ask.spin, len(self.ask.spin).to_radians() * t), ..Trs::HERE };
            at = Xf::translate(d(mul(self.ask.speed, t))).then_after(&at).then_after(&spin.xf());
        }
        Xf::rotate(2, cell.turn as f64).then_after(&at).then_after(&Xf::scale([self.ask.scale as f64; 3])).then_after(&self.put).then_after(&self.carried.as_ref().map_or(Xf::IDENTITY, |c| c.place(t)))
    }
}

/// All the hair of a picture, as fine as a pixel shows: where strands are far thinner than that, fewer and thicker ones
/// that cover as much, so that they do not glitter and cost less. And what strips there are for it, which are among the `things`.
fn hair(given: &[Given], clips: &[Option<&crate::rig::Clip>], things: &[Thing], cell: &Cell, eye: &Eye, across: u32, exact: bool) -> Option<Comb> {
    let mut made: Vec<(crate::groom::Strands, &crate::groom::Groom, Vec<u32>)> = Vec::new();
    for (g, clip) in given.iter().zip(clips).filter(|(g, _)| g.ask.seen) {
        let xf = g.place(cell);
        for (groom, posed) in g.guides(*clip, cell) {
            let points: Vec<V3> = posed.points().iter().step_by(7).map(|p| xf.point(*p)).collect();
            let mut pixels: Vec<f32> = points.iter().map(|p| eye.pixel(*p, across)).collect();
            if pixels.is_empty() { continue }
            pixels.sort_by(f32::total_cmp);
            let scale = xf.determinant().abs().cbrt() as f32;
            let own = groom.style.wide * 1e-6 * scale;
            let all = groom.roots.len();
            // As many as hold the look of a lock at least.
            let of = (FINEST * pixels[pixels.len() / 10] / own).min(all as f32 / 2500.).max(1.);
            let of = if exact { 1 } else { of.floor() as usize };
            let mut s = groom.strands(&posed, of);
            s.at.par_iter_mut().for_each(|p| *p = xf.point(*p));
            s.wide.iter_mut().for_each(|w| *w *= of as f32 * scale);
            let lock = s.which.iter().map(|i| groom.roots[*i as usize].lock[0]).collect();
            made.push((s, groom, lock));
        }
    }
    let tresses: Vec<Tress> = made.iter().map(|(s, g, lock)| Tress { strands: s, look: &g.look, tones: &g.tones, seed: g.seed, lock, thin: g.thin() }).collect();
    let sheaves: Vec<Sheaf> = things.iter().filter(|t| t.many.is_empty() && t.mats.iter().any(|m| m.strips.is_some())).map(|t| Sheaf { mesh: t.mesh, xf: t.xf, mats: t.mats }).collect();
    Comb::new(&tresses, &sheaves)
}

/// Metres of a pixel from which on the strips of a game show all there is to see of hair.
const HAIR_SHOWS: f32 = 0.0012;
/// The same for a coat all over a body, which is nearly all there is to see of a beast.
const COAT_SHOWS: f32 = 0.006;

/// How much of a pixel a strand is to be half as thick as, at least.
const FINEST: f32 = 0.2;

/// The things of a picture as they are at each of some moments of its time, evenly from when the lens opens to when
/// it shuts: of each thing its meshes, one alone where only its place changes, and its places.
struct Moments {
    meshes: Vec<Vec<Mesh>>,
    places: Vec<Vec<Xf>>,
    /// How far anything goes meanwhile, in pixels.
    blur: f32,
}

/// The most straight pieces the way of a thing is made of while the lens is open.
const PIECES: usize = 32;

impl Moments {
    /// `open`: how many seconds the lens is. There are as many moments as it takes for a way that bends to be off
    /// what is drawn by less than a third of a pixel, or as many as `room`, corners held in all, allows.
    fn of(given: &[Given], clips: &[Option<&crate::rig::Clip>], cell: &Cell, open: f32, eye: &Eye, across: u32, room: usize) -> Moments {
        let made: Vec<(Vec<Mesh>, Vec<Xf>, f32)> = given.par_iter().zip(clips).with_max_len(1).map(|(g, clip)| {
            let moves = open > 0. && (clip.is_some() || g.goes() || cell.rate != 0.);
            if !moves {
                return (vec![g.mesh(*clip, cell)], vec![g.place(cell)], 0.);
            }
            // The middle one is what a picture without a shutter has, to the bit.
            let when = |k: usize, n: usize| cell.at(if k * 2 == n { 0. } else { open * (k as f32 / n as f32 - 0.5) });
            let mesh = |k: usize, n: usize| g.mesh(*clip, &when(k, n));
            let mut n = 2;
            let mut meshes: Vec<Mesh> = if clip.is_some() { (0..=n).map(|k| mesh(k, n)).collect() } else { vec![g.mesh(None, cell)] };
            let mut places: Vec<Xf> = (0..=n).map(|k| g.place(&when(k, n))).collect();
            let at = |m: &[Mesh], p: &[Xf], k: usize, v: usize| p[k].point(m[k.min(m.len() - 1)].positions[v]);
            let verts = meshes[0].positions.len();
            let blur = (0..verts).into_par_iter().map(|v| { let p: Vec<V3> = (0..=n).map(|k| at(&meshes, &places, k, v)).collect(); (len(sub(p[1], p[0])) + len(sub(p[2], p[1]))) / eye.pixel(p[1], across) }).reduce(|| 0., f32::max);
            while n < PIECES && blur > 0.3 && meshes[0].corners() * (n * 2 + 1) <= room {
                let half: Vec<Mesh> = if clip.is_some() { (0..n).into_par_iter().with_max_len(1).map(|k| mesh(k * 2 + 1, n * 2)).collect() } else { Vec::new() };
                let put: Vec<Xf> = (0..n).map(|k| g.place(&when(k * 2 + 1, n * 2))).collect();
                let off = (0..verts).into_par_iter().map(|v| (0..n).map(|k| {
                    let (a, b) = (at(&meshes, &places, k, v), at(&meshes, &places, k + 1, v));
                    let p = put[k].point(half.get(k).unwrap_or(&meshes[0]).positions[v]);
                    len(sub(mul(add(a, b), 0.5), p)) / eye.pixel(p, across)
                }).fold(0f32, f32::max)).reduce(|| 0., f32::max);
                if off < 0.3 {
                    break;
                }
                if clip.is_some() {
                    let last = meshes.pop();
                    meshes = meshes.into_iter().zip(half).flat_map(|(a, b)| [a, b]).chain(last).collect();
                }
                places = (0..=n * 2).map(|k| if k % 2 == 0 { places[k / 2] } else { put[k / 2] }).collect();
                n *= 2;
            }
            (meshes, places, blur)
        }).collect();
        // All have as many as the one with the most: between its own, each goes straight.
        let most = made.iter().map(|m| m.1.len() - 1).max().unwrap_or(0);
        let mut out = Moments { meshes: Vec::new(), places: Vec::new(), blur: 0. };
        for (i, (g, clip)) in given.iter().zip(clips).enumerate() {
            let (meshes, places, blur) = &made[i];
            let n = places.len() - 1;
            let when = |k: usize| cell.at(if k * 2 == most { 0. } else { open * (k as f32 / most as f32 - 0.5) });
            out.blur = out.blur.max(*blur);
            // One that does not move has one moment: it is the same at all of them.
            let finer = n > 0 && n < most;
            out.places.push(if finer { (0..=most).map(|k| g.place(&when(k))).collect() } else { places.clone() });
            let meshes: Vec<Mesh> = if finer && meshes.len() > 1 { (0..=most).map(|k| g.mesh(*clip, &when(k))).collect() } else { meshes.clone() };
            // Strips of hair say which way that goes on them; of a thing there are many of they are lit as cloth is.
            out.meshes.push(if g.many.is_empty() { meshes.into_iter().map(|m| super::hair::combed(&m, &g.mats).unwrap_or(m)).collect() } else { meshes });
        }
        out
    }

    fn many(&self) -> usize {
        self.places.iter().map(Vec::len).max().unwrap_or(1)
    }
}

/// Points that reach as far as many copies of a thing do, whichever way one looks: the corners of their
/// boxes that lie farthest each of many ways.
fn spread(m: &Mesh, xf: &Xf, many: &[Twin]) -> Vec<V3> {
    let (lo, hi) = m.positions.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |a, p| (std::array::from_fn(|k| a.0[k].min(p[k])), std::array::from_fn(|k| a.1[k].max(p[k]))));
    const WAYS: usize = 96;
    let ways: Vec<V3> = (0..WAYS).map(|i| { let z = 1. - (i as f32 + 0.5) / WAYS as f32 * 2.; let (s, c) = (i as f32 * 2.399_963).sin_cos(); let r = (1. - z * z).sqrt(); [r * c, r * s, z] }).collect();
    let none = || vec![(f32::MIN, [0f32; 3]); WAYS];
    many.par_chunks(4096).map(|some| {
        let mut best = none();
        for t in some {
            let to = xf.then_after(&t.place());
            for c in 0..8 {
                let p = to.point(std::array::from_fn(|k| if c >> k & 1 == 0 { lo[k] } else { hi[k] }));
                for (b, w) in best.iter_mut().zip(&ways) { let d = dot(p, *w); if d > b.0 { *b = (d, p) } }
            }
        }
        best
    }).reduce(none, |a, b| a.into_iter().zip(b).map(|(a, b)| if b.0 > a.0 { b } else { a }).collect()).into_iter().map(|b| b.1).collect()
}

/// The top of something, given its triangles' corners, and how far it reaches. Seen from above: what is
/// too thin to stand anything on, as the chain a censer hangs by, is not its top.
pub(crate) fn top(points: &[V3]) -> Option<(V3, Option<f32>)> {
    const N: usize = 24;
    let (lo, hi) = points.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |a, p| (std::array::from_fn(|k| a.0[k].min(p[k])), std::array::from_fn(|k| a.1[k].max(p[k]))));
    if points.is_empty() || lo.iter().chain(&hi).any(|x| !x.is_finite()) {
        return None;
    }
    let size = sub(hi, lo);
    let step = [size[0], size[1]].map(|s| s.max(1e-9) / N as f32);
    let mut high = vec![f32::MIN; N * N];
    for t in points.as_chunks::<3>().0 {
        let [a, b, c] = t.map(|p| [(p[0] - lo[0]) / step[0] - 0.5, (p[1] - lo[1]) / step[1] - 0.5, p[2]]);
        let turn = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        if turn.abs() < 1e-9 {
            continue;
        }
        let range = |k: usize| (a[k].min(b[k]).min(c[k]).ceil().max(0.) as usize, (a[k].max(b[k]).max(c[k]).floor().max(-1.) + 1.).min(N as f32) as usize);
        for y in range(1).0..range(1).1 {
            for x in range(0).0..range(0).1 {
                let (px, py) = (x as f32, y as f32);
                let v = ((b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0])) / turn;
                let u = ((px - a[0]) * (c[1] - a[1]) - (py - a[1]) * (c[0] - a[0])) / turn;
                if u >= -1e-4 && v >= -1e-4 && u + v <= 1.0002 {
                    let h = &mut high[y * N + x];
                    *h = h.max(a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * v);
                }
            }
        }
    }
    // Where it is three places wide both ways, and how high it is all over that.
    let flat: Vec<(usize, usize, f32)> = (0..(N - 2) * (N - 2)).map(|i| (i % (N - 2), i / (N - 2))).map(|(x, y)| (x, y, (0..9).map(|k| high[(y + k / 3) * N + x + k % 3]).fold(f32::MAX, f32::min))).filter(|f| f.2 > f32::MIN).collect();
    let best = flat.iter().map(|f| f.2).fold(f32::MIN, f32::max);
    let at = if flat.is_empty() {
        let near: Vec<&V3> = points.iter().filter(|p| p[2] >= hi[2] - size[2] * 0.12).collect();
        let k = 1. / near.len().max(1) as f32;
        [near.iter().map(|p| p[0]).sum::<f32>() * k, near.iter().map(|p| p[1]).sum::<f32>() * k, hi[2]]
    } else {
        // The middle of what is highest.
        let near: Vec<_> = flat.iter().filter(|f| f.2 >= best - (best - lo[2]) * 0.12).collect();
        let k = 1. / near.len() as f32;
        [lo[0] + (near.iter().map(|f| f.0 as f32).sum::<f32>() * k + 1.5) * step[0], lo[1] + (near.iter().map(|f| f.1 as f32).sum::<f32>() * k + 1.5) * step[1], best]
    };
    Some((at, Some(len(size) / 2.)))
}

/// The corners of what bears a name: a thing, or what of it is of a material, as it is in the file or
/// as the recipe called it before it was painted.
pub(super) fn part_of(name: &str, g: &Given, clip: Option<&crate::rig::Clip>, cell: &Cell) -> Option<Vec<V3>> {
    let xf = g.place(cell);
    let whole = g.ask.of == name || g.figure.name == name;
    let own = |i: Option<usize>, layer: &'static str| i.map(|i| (layer, i as u32));
    let pick = own(g.mats.iter().position(|m| m.name == name), "mat").or_else(|| own(g.figure.named.iter().position(|n| n == name), "named")).or_else(|| own(g.figure.parts.iter().position(|n| n == name), "part"));
    if !whole && pick.is_none() {
        return None;
    }
    let m = g.mesh(clip, cell);
    let faces = pick.filter(|_| !whole).map(|(layer, i)| (m.u32s(layer), i));
    let points: Vec<V3> = m.corner_verts.iter().enumerate().filter(|(c, _)| faces.is_none_or(|(of, i)| of.map_or(0, |f| f[c / 3]) == i)).map(|(_, v)| xf.point(m.positions[*v as usize])).collect();
    (!points.is_empty()).then_some(points)
}

/// The two points of a named part that are farthest from each other, as a blade's hilt and tip: which thing, and
/// which of its points.
pub(super) fn ends_of(name: &str, given: &[Given]) -> Option<(usize, [u32; 2])> {
    given.iter().enumerate().find_map(|(i, g)| {
        let m = &g.figure.mesh;
        let own = |i: Option<usize>, layer: &'static str| i.map(|i| (layer, i as u32));
        let pick = own(g.mats.iter().position(|m| m.name == name), "mat").or_else(|| own(g.figure.named.iter().position(|n| n == name), "named")).or_else(|| own(g.figure.parts.iter().position(|n| n == name), "part"));
        let whole = g.ask.of == name || g.figure.name == name;
        if !whole && pick.is_none() {
            return None;
        }
        let faces = pick.filter(|_| !whole).map(|(layer, i)| (m.u32s(layer), i));
        let some: Vec<u32> = m.corner_verts.iter().enumerate().filter(|(c, _)| faces.is_none_or(|(of, i)| of.map_or(0, |f| f[c / 3]) == i)).map(|(_, v)| *v).collect();
        // Of what goes with one bone, the longest: not the eyelets on its boots.
        let bone = |v: u32| g.figure.skin.get(v as usize).map_or(0, |h| h[0].0);
        let mut by: std::collections::BTreeMap<u16, (V3, V3)> = Default::default();
        for v in &some {
            let p = m.positions[*v as usize];
            let (lo, hi) = by.entry(bone(*v)).or_insert((p, p));
            (0..3).for_each(|k| { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]) });
        }
        let most = by.iter().max_by(|a, b| len(sub(a.1.1, a.1.0)).total_cmp(&len(sub(b.1.1, b.1.0))).then(b.0.cmp(a.0))).map(|b| *b.0)?;
        let some: Vec<u32> = some.into_iter().filter(|v| bone(*v) == most).collect();
        let first = *some.first()?;
        let from = |v: u32| *some.iter().max_by(|a, b| { let far = |x: &u32| len(sub(m.positions[*x as usize], m.positions[v as usize])); far(a).total_cmp(&far(b)).then(b.cmp(a)) }).unwrap_or(&v);
        let a = from(from(from(first)));
        Some((i, [a, from(a)]))
    })
}

/// Where some points of a thing are.
pub(super) fn points_of(g: &Given, clip: Option<&crate::rig::Clip>, cell: &Cell, some: &[u32]) -> Vec<V3> {
    let xf = g.place(cell);
    match clip {
        Some(_) => g.figure.points(&g.pose(clip, cell).0, some).iter().map(|p| xf.point(*p)).collect(),
        None => some.iter().map(|v| xf.point(g.figure.mesh.positions[*v as usize])).collect(),
    }
}

/// One smoke as it is in each picture: gone up round the things that stand in its way, where any do.
#[allow(clippy::too_many_arguments)]
fn risen(s: &mood::SmokeAsk, i: usize, given: &[Given], clips: &[Option<&crate::rig::Clip>], cells: &[Cell], r: f32, open: f32, ask: &Ask, notes: &mut Vec<String>) -> Result<Vec<Arc<Cloud>>, String> {
    let mut out: Vec<Option<Arc<Cloud>>> = vec![None; cells.len()];
    let mut lost = false;
    // A film is one smoke from its first picture to its last; of a sheet each way round is one of its own.
    let mut left: Vec<usize> = (0..cells.len()).collect();
    while let Some(&first) = left.first() {
        let (some, rest) = left.iter().partition::<Vec<usize>, _>(|c| (ask.video.is_some() || cells[**c].turn == cells[first].turn) && s.lap(cells[**c].time) == s.lap(cells[first].time));
        left = rest;
        let mut plume = s.plume(if ask.draft { 0.5 } else { 1. });
        plume.shutter = open * if s.round.is_some() { 30. * crate::effect::usual(&s.kind).pace * s.pace } else { (s.step(10.) - s.step(0.)) as f32 / 10. };
        // The moments it is told where all is: each picture's, and where anything goes about, moments between them that
        // are farther apart, and those of nearly a second before: what went through it then is seen in it now.
        // As often as the smoke itself is worked out: a hand that skips a place leaves smoke standing there.
        const OFTEN: f32 = 30.;
        let lively = clips.iter().any(Option::is_some) || given.iter().any(Given::goes);
        let mut when: Vec<(usize, Cell, bool)> = Vec::new();
        for c in &some {
            let (c, step) = (&cells[*c], s.step(cells[*c].time));
            let (least, past) = when.last().map_or((s.step(c.time - 0.8).min(step), 0.8), |w| (w.0, (c.now() - w.1.now()).max(0.)));
            let n = (past * OFTEN).round().clamp(1., 60.);
            let more = if lively { (1..n as u32).map(|k| c.at(-past * k as f32 / n)).map(|c| (s.step(c.now()), c, false)).take_while(|w| w.0 > least).collect::<Vec<_>>() } else { Vec::new() };
            when.extend(more.into_iter().rev());
            when.push((step, *c, true));
        }
        when.dedup_by(|b, a| { let same = a.0 == b.0; if same { (a.1, a.2) = (b.1, a.2 || b.2) } same });
        let place = |c: &Cell| -> Result<(V3, f32), String> { let (at, own) = placed(&s.from, given, clips, c)?; Ok((at, s.high(own.map_or(r, |o| o.min(r))).max(1e-6))) };
        let spots = when.iter().map(|w| place(&w.1)).collect::<Result<Vec<_>, _>>()?;
        // Its box is as wide as what it comes from goes about in the time its smoke takes to go up, or nearly.
        let far = (0..2).map(|k| { let v = spots.iter().map(|p| p.0[k] / p.1); v.clone().fold(f32::MIN, f32::max) - v.fold(f32::MAX, f32::min) }).fold(0f32, f32::max);
        plume = plume.wider(((far * plume.tall() * 1.6 / 16.).ceil() as usize).min(4));
        let room = plume.room();
        // Whole things that come into its box, as it has them.
        let near = |c: &Cell| -> Result<Vec<[V3; 3]>, String> {
            let (at, size) = place(c)?;
            Ok(given.iter().zip(clips).flat_map(|(g, clip)| {
                let (m, xf) = (g.mesh(*clip, c), g.place(c));
                // Of a crowd the one that stands nearest, where it stands: its shape alone lies in the middle of the place, where nothing is.
                let twin = g.many.iter().map(|t| t.place()).min_by(|a, b| { let far = |t: &Xf| len(sub(xf.point(t.point([0.; 3])), at)); far(a).total_cmp(&far(b)) });
                let points: Vec<V3> = m.positions.iter().map(|p| mul(sub(xf.point(twin.as_ref().map_or(*p, |t| t.point(*p))), at), 1. / size)).collect();
                m.corner_verts.as_chunks::<3>().0.iter().map(|t| t.map(|v| points[v as usize])).collect::<Vec<_>>()
            }).collect())
        };
        // Of all of them those that come into it at any of these moments: the same ones each time.
        // What it goes off in is no wall round it, where that is smaller than itself: a drum that blows up would keep all
        // of its fire within.
        let bursts = s.round.is_some();
        let meets = |t: &[[V3; 3]]| -> Vec<bool> {
            let mut out = vec![false; given.len()];
            let mut from = 0;
            for (g, o) in given.iter().zip(&mut out) {
                let own = &t[from..from + g.figure.mesh.corner_verts.len() / 3];
                from += own.len();
                *o = (0..3).all(|k| own.iter().flatten().any(|p| p[k] > room[0][k]) && own.iter().flatten().any(|p| p[k] < room[1][k]));
                if *o && bursts {
                    let ends: [[f32; 2]; 3] = std::array::from_fn(|k| own.iter().flatten().fold([f32::MAX, f32::MIN], |a, p| [a[0].min(p[k]), a[1].max(p[k])]));
                    let wide = len(ends.map(|e| e[1] - e[0]));
                    *o = !(wide < 0.6 && ends.iter().all(|e| e[0] < 0.01 && e[1] > -0.01));
                }
            }
            out
        };
        let mut stands: Vec<Stand> = Vec::new();
        if s.solid || far > 0. {
            let round = when.par_iter().with_max_len(1).map(|(step, c, shown)| {
                let tris = if s.solid { near(c)? } else { Vec::new() };
                let mut key = blake3::Hasher::new();
                let some = if s.solid { meets(&tris) } else { Vec::new() };
                tris.iter().flatten().flatten().for_each(|x| { key.update(&x.to_le_bytes()); });
                let roofs = if *shown && some.iter().any(|m| *m) { plume.roofs(&tris) } else { [0.; WIDTHS] };
                Ok((*step, *c, *key.finalize().as_bytes(), roofs, some, *shown))
            }).collect::<Result<Vec<_>, String>>()?;
            let any = round.iter().fold(vec![false; given.len()], |a, r| a.iter().enumerate().map(|(i, x)| *x || r.4.get(i).copied().unwrap_or(false)).collect::<Vec<_>>());
            // One box for all of it, as wide as what is above lets it be the whole time.
            if any.iter().any(|m| *m) {
                plume = plume.under(&round.iter().filter(|r| r.5).fold([0.; WIDTHS], |a, r| std::array::from_fn(|i| a[i].max(r.3[i]))));
            }
            let all: Vec<bool> = given.iter().zip(&any).flat_map(|(g, m)| std::iter::repeat_n(*m, g.figure.mesh.corner_verts.len() / 3)).collect();
            let all = Arc::new(all);
            let near = Arc::new(near);
            let whole = |c: Cell| { let (near, all) = (near.clone(), all.clone()); Box::new(move || near(&c).unwrap_or_default().into_iter().zip(all.iter()).filter(|t| *t.1).map(|t| t.0).collect::<Vec<_>>()) as Box<dyn Fn() -> Vec<[V3; 3]> + Sync> };
            // Things are where they are in a picture from just after the one before it.
            let (mut next, mut went) = (0, false);
            for (i, (step, c, key, ..)) in round.iter().enumerate() {
                let steps = if i > 0 { (step - round[i - 1].0) as f32 } else { 1. };
                let drift: V3 = if i > 0 { mul(sub(spots[i].0, spots[i - 1].0), 1. / (steps * spots[i].1)) } else { [0.; 3] };
                let stood = i == 0 || round[i - 1].2 == *key;
                let moves = !stood || drift != [0.; 3];
                if (i == 0 && any.iter().any(|m| *m)) || moves || went {
                    let mut own = blake3::Hasher::new();
                    own.update(key);
                    any.iter().for_each(|m| { own.update(&[*m as u8]); });
                    stands.push(Stand { from: next, key: *own.finalize().as_bytes(), tris: whole(*c), was: (!stood && s.solid).then(|| (steps, whole(round[i - 1].1))), drift });
                }
                (next, went) = (step + 1, moves);
            }
        }
        let mut steps: Vec<usize> = some.iter().map(|c| s.step(cells[*c].time)).collect();
        steps.sort_unstable();
        steps.dedup();
        let made = plume.at(&steps, &stands);
        for c in some {
            let k = steps.binary_search(&s.step(cells[c].time)).expect("each picture's step is among them");
            lost |= made[k].lost;
            out[c] = Some(made[k].clone());
        }
    }
    if lost {
        notes.push(format!("smoke[{i}] starts inside something with no air above it, so it goes through all that is there: `from` or `off` a place in the open"));
    }
    // What reached the sides of its box thins out before them, or the box would be seen.
    let mut seen: HashMap<*const Cloud, Arc<Cloud>> = HashMap::new();
    Ok(out.into_iter().flatten().map(|c| seen.entry(Arc::as_ptr(&c)).or_insert_with(|| c.clone().softened(s.comes)).clone()).collect())
}

/// What the camera is told to fill the picture with, of all that is in it.
fn close(s: &Spot, near: Option<f32>, tall: f32, given: &[Given], clips: &[Option<&crate::rig::Clip>], cells: &[Cell], points: &[V3]) -> Result<Vec<V3>, String> {
    let mut out: Vec<V3> = Vec::new();
    for c in cells {
        let own = match s { Spot::Of(n, _) => given.iter().zip(clips).find_map(|(g, clip)| part_of(n, g, *clip, c)), Spot::At(_) => None };
        match (own, near) {
            (Some(own), None) => out.extend(own),
            // So far round the middle of it, whatever is there.
            (own, near) => {
                let r = near.unwrap_or(tall * 0.12);
                let p = match own {
                    Some(own) => { let (lo, hi) = own.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k])))); mul(add(lo, hi), 0.5) }
                    None => match s { Spot::Of(n, [0., 0., 0.]) => eyes(n, r, given, clips, c), _ => None }.map_or_else(|| placed(s, given, clips, c).map(|x| x.0), Ok)?,
                };
                let there: Vec<V3> = points.iter().filter(|q| len(sub(**q, p)) < r).copied().collect();
                if there.len() < 12 {
                    out.extend((0..6).map(|k| { let mut q = p; q[k / 2] += if k % 2 == 0 { r } else { -r }; q }));
                }
                out.extend(there);
            }
        }
    }
    Ok(out)
}

/// What a camera on a head looks at: the height of its eyes, for its bone is at the neck and one looks up its nose from there. Close by
/// it is the place between them, and as more is shown the middle of the skull behind.
fn eyes(name: &str, r: f32, given: &[Given], clips: &[Option<&crate::rig::Clip>], cell: &Cell) -> Option<V3> {
    let plain = crate::rig::moved::plain(name);
    if plain != "head" { return None }
    given.iter().zip(clips).find_map(|(g, clip)| {
        let j = g.figure.joint(name)?;
        let own = part_of("Eye", g, *clip, cell)?;
        let (lo, hi) = own.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))));
        let (between, bone) = (mul(add(lo, hi), 0.5), g.place(cell).point(crate::rig::globals(&g.figure.joints, &g.pose(*clip, cell).0)[j].t));
        let back = sub([bone[0], bone[1], between[2]], between);
        Some(add(between, mul(back, ((r - 0.06) / len(back).max(1e-6)).clamp(0., 1.))))
    })
}

/// Where a named part of the picture is: the top of a thing or of what is made of a material, or a bone.
fn find(name: &str, given: &[Given], clips: &[Option<&crate::rig::Clip>], cell: &Cell) -> Result<(V3, Option<f32>), String> {
    let mut all: Vec<&str> = Vec::new();
    for (g, clip) in given.iter().zip(clips) {
        if let Some(p) = part_of(name, g, *clip, cell).and_then(|p| top(&p)) {
            return Ok(p);
        }
        // A bone, or a place on it as a recipe says one: `head+0,.1,.12`, `spine_04:.5@0`. It goes with the bone.
        if let Some(j) = g.figure.joint(name.split(['+', ':', '@']).next().unwrap_or(name)) {
            let pose = g.pose(*clip, cell).0;
            let now = crate::rig::globals(&g.figure.joints, &pose)[j];
            let xf = g.place(cell);
            if g.figure.joints[j].name == name {
                return Ok((xf.point(now.t), None));
            }
            let rest = crate::rig::globals(&g.figure.joints, &g.figure.rest());
            let bones = crate::rig::mount::bones(&g.figure, &rest);
            let at = if name.contains('@') {
                crate::rig::mount::point(&bones, &relay_mesh::bvh::Bvh::of(&g.figure.mesh), name)?.0
            } else {
                let [x, y, z, ..] = crate::star_lines::look(&bones, name).map_err(|e| e.to_string())?;
                [x as f32, y as f32, z as f32]
            };
            return Ok((xf.point(now.point(Trs::at(at).from(&rest[j]).t)), None));
        }
        all.push(&g.figure.name);
        all.extend(g.mats.iter().map(|m| m.name.as_str()));
        all.extend(g.figure.named.iter().chain(&g.figure.parts).map(String::as_str).filter(|n| !n.is_empty() && !g.mats.iter().any(|m| m.name == *n)));
        all.extend(g.figure.joints.iter().map(|j| j.name.as_str()));
    }
    let mut said = std::collections::HashSet::new();
    all.retain(|n| said.insert(*n));
    Err(match crate::starlib::nearest(name, &all) {
        Some(n) => format!("nothing in the picture is named {name:?}; did you mean {n:?}?"),
        None => format!("nothing in the picture is named {name:?}; a thing, a material or a bone is, or say a place [x, y, z]: {}", all.iter().take(30).copied().collect::<Vec<_>>().join(", ")),
    })
}

/// A place, and how far what is there reaches when it is a thing.
pub(super) fn placed(s: &Spot, given: &[Given], clips: &[Option<&crate::rig::Clip>], cell: &Cell) -> Result<(V3, Option<f32>), String> {
    match s {
        Spot::At(p) => Ok((*p, None)),
        Spot::Of(n, off) => find(n, given, clips, cell).map(|(p, r)| (add(p, *off), r)),
    }
}

/// Where a halo goes when it is not said: behind a figure's head, or behind the top of anything else.
fn halo_place(h: &mood::HaloAsk, given: &[Given], clips: &[Option<&crate::rig::Clip>], cell: &Cell, tall: f32) -> Result<(V3, f32), String> {
    let r = h.r.unwrap_or(tall * 0.155);
    if let Some(s) = &h.at {
        return Ok((placed(s, given, clips, cell)?.0, r));
    }
    for g in given.iter().filter(|g| g.ask.seen) {
        for n in ["head", "Head", "mixamorig:Head", "DEF-spine.006", "neck_01"] {
            if g.figure.joint(n).is_some() {
                let p = find(n, std::slice::from_ref(g), &clips[..1], cell)?.0;
                return Ok((add(p, [0., tall * 0.055, tall * 0.045]), r));
            }
        }
    }
    let g = given.iter().find(|g| g.ask.seen).ok_or("nothing in the picture is seen")?;
    let p = find(&g.ask.of, given, clips, cell)?.0;
    Ok((add(p, [0., tall * 0.07, -tall * 0.09]), r))
}

pub(super) fn round(x: f32, by: f32) -> f64 {
    (x as f64 * by as f64).round() / by as f64
}

/// Draws it. `world` is what the ask's own surroundings are, read; `floor` what a solid floor is made of.
pub fn draw(given: &[Given], fx: &[FxAsk], ask: &Ask, world: Option<World>, floor: Option<Material>) -> Result<Drawn, String> {
    let start = Instant::now();
    let took = Took::default();
    let clips = given.iter().map(|g| g.clip(ask)).collect::<Result<Vec<_>, _>>()?;
    let lead = clips.iter().flatten().next().copied();
    let film = ask.video.as_ref().map(|v| -> Result<Vec<Cell>, String> {
        if let Some(c) = v.clip.as_deref().filter(|_| lead.is_none()) {
            return Err(format!("video has clip {c:?}, and nothing in the picture has one of that name"));
        }
        let long = lead.map(|c| c.length()).filter(|l| *l > 0.);
        // What moves is shown as long as it lasts, twice when it goes round; what does not is turned round.
        let seconds = v.seconds.unwrap_or_else(|| match lead { Some(c) if long.is_some() => c.length() * if c.round_again() && c.length() < 3. { 2. } else { 1. }, _ => shaped::round(fx).unwrap_or(4.) });
        let n = (seconds * v.fps).round().max(1.) as usize;
        if n > 1800 {
            return Err(format!("video is {n} pictures; 1800 are the most: fewer seconds, or a lower fps"));
        }
        let still = long.is_none() && ask.mood.smoke.is_empty() && fx.is_empty() && ask.camera.goes([0.; 3]).is_none() && !given.iter().any(Given::goes);
        let turn = v.turn.unwrap_or(if still { 360. } else { 0. });
        Ok((0..n).map(|i| Cell { turn: turn * i as f32 / n as f32, frame: i as u32, time: i as f32 / v.fps, rate: turn / n as f32 * v.fps, off: 0. }).collect())
    }).transpose()?;
    let film_long = film.as_ref().zip(ask.video.as_ref()).map_or(0., |(c, v)| c.len() as f32 / v.fps);
    // How long a picture is there for: between two of a film or a clip, else as in the cinema.
    let mut frames = 1;
    let mut frame = ask.video.as_ref().map_or(1. / 24., |v| 1. / v.fps);
    let cells: Vec<Cell> = match &ask.sheet {
        _ if film.is_some() => film.unwrap_or_default(),
        None => vec![Cell { turn: 0., frame: 0, time: 0., rate: 0., off: 0. }],
        Some(s) => {
            let named = s.clip.as_deref();
            if let Some(c) = named.filter(|_| lead.is_none()) {
                let has: Vec<&str> = given.iter().flat_map(|g| &g.figure.clips).map(|c| c.name.as_str()).collect();
                return Err(if has.is_empty() { format!("sheet has clip {c:?}, and nothing in the picture has clips") } else { format!("no clip named {c}; there are {}", has.join(", ")) });
            }
            if (s.frames > 1 && fx.is_empty() || !matches!(s.times, Times::Even)) && lead.is_none() {
                return Err("sheet has frames, and nothing in the picture has a clip or is an effect".into());
            }
            let some = match (&s.times, lead) {
                (Times::These(t), _) => t.clone(),
                (Times::Moments, Some(c)) => given.iter().zip(&clips).find(|(_, k)| k.is_some()).map(|(g, _)| crate::rig::watch::moments(&g.figure, c, s.frames as usize)).unwrap_or_default(),
                _ => Vec::new(),
            };
            // The last frame of one that goes round is its first: it is not drawn twice.
            let (long, parts) = lead.map_or((shaped::round(fx).unwrap_or(0.), s.frames as f32), |c| (c.length(), if c.round_again() { s.frames as f32 } else { (s.frames - 1).max(1) as f32 }));
            if s.frames > 1 && long > 0. && some.is_empty() {
                frame = long / parts;
            }
            frames = if some.is_empty() { s.frames } else { some.len() as u32 };
            if !some.is_empty() {
                if let Some(t) = some.iter().find(|t| **t > long + 1e-3) { return Err(format!("sheet has a picture at {t} s, and {} is {long:.2} s long", lead.map_or("the clip", |c| &c.name))) }
                s.turns.iter().flat_map(|t| some.iter().enumerate().map(move |(f, at)| Cell { turn: *t, frame: f as u32, time: *at, rate: 0., off: 0. })).collect()
            } else {
                s.turns.iter().flat_map(|t| (0..s.frames).map(move |f| Cell { turn: *t, frame: f, time: long * f as f32 / parts, rate: 0., off: 0. })).collect()
            }
        }
    };

    // Where it comes round, a clip that goes round is met by what goes with it, or jumps.
    let again = lead.filter(|c| c.round_again() && c.length() > 0. && cells.len() > 1 && ask.video.as_ref().is_none_or(|v| v.seconds.is_none())).map(|c| if film_long > 0. { film_long } else { c.length() });
    let jumps: Vec<String> = again.into_iter().flat_map(|long| fx.iter().filter_map(move |a| {
        let times = (long / a.round).round().max(1.);
        ((long / a.round - times).abs() > 0.02).then(|| format!("effect {} comes round every {} s and the clip every {} s, so it jumps where the clip starts again: loop={}", if a.name.is_empty() { crate::fx::ask::KINDS.iter().find(|k| k.1 == a.kind).map_or(String::new(), |k| k.0.to_string()) } else { format!("{:?}", a.name) }, round(a.round, 100.), round(long, 100.), round(long / times, 1000.)))
    })).collect();

    // Everything that is ever in the picture fits it, and all of a sheet is drawn at one scale.
    let points: Vec<V3> = cells.par_iter().flat_map_iter(|c| {
        given.iter().zip(&clips).filter(|(g, _)| g.ask.seen && !g.beside).flat_map(|(g, clip)| {
            let (m, xf) = (g.mesh(*clip, c), g.place(c));
            if !g.many.is_empty() { return spread(&m, &xf, &g.many) }
            // Only what faces are made of: a stray point is not seen.
            let mut used = vec![false; m.positions.len()];
            m.corner_verts.iter().for_each(|v| used[*v as usize] = true);
            let hair = g.guides(*clip, c).into_iter().flat_map(|(_, p)| p.points().iter().step_by(3).map(|p| xf.point(*p)).collect::<Vec<_>>());
            m.positions.iter().zip(used).filter(|(_, u)| *u).map(|(p, _)| xf.point(*p)).chain(hair).collect::<Vec<_>>()
        }).collect::<Vec<_>>()
    }).collect();
    // What there is but effects, for those that are not told where to be; and what they reach.
    let bounds = |of: &[V3]| of.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |a, p| (std::array::from_fn(|k| a.0[k].min(p[k])), std::array::from_fn(|k| a.1[k].max(p[k]))));
    let around = { let (lo, hi) = bounds(&points); Round { lo, hi, things: !points.is_empty() } };
    let (mut points, mut shapes) = (points, Vec::new());
    let fx = &shaped::rooted(fx, given, &clips, &cells[0])[..];
    for c in cells.iter().filter(|_| !fx.is_empty()) {
        let here = shaped::here(fx, given, &clips, c, &around, 0.)?;
        shapes.push(fx.iter().zip(&here).flat_map(|(a, h)| shaped::reach(a, &h[0], given.is_empty())).collect::<Vec<V3>>());
    }
    if points.is_empty() && !fx.is_empty() {
        points = std::mem::take(&mut shapes).concat();
    }
    if points.is_empty() {
        return Err("nothing in the picture is seen: every part of `of` is empty or has seen=False".into());
    }
    if points.iter().flatten().any(|x| !x.is_finite()) {
        return Err("a point of what is drawn is not a number".into());
    }
    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
    points.iter().for_each(|p| (0..3).for_each(|k| (lo[k], hi[k]) = (lo[k].min(p[k]), hi[k].max(p[k]))));
    let mid = mul(add(lo, hi), 0.5);
    let r = points.iter().map(|p| len(sub(*p, mid))).fold(0f32, f32::max).max(1e-5);
    let mut camera = ask.camera.clone();
    for (k, s) in ask.camera.named.iter().enumerate() {
        let at = s.as_ref().map(|s| placed(s, given, &clips, &cells[0])).transpose()?.map(|p| p.0);
        let to = if k == 0 { &mut camera.to } else { &mut camera.focus };
        *to = to.or(at);
    }
    // What a film goes round fits its picture from every side it is seen from.
    let goes = camera.goes(mid);
    let orbit = goes.filter(|g| g.spin != 0. && cells.len() > 1);
    let each = points.len() / cells.len();
    let seen = |i: usize| match &orbit {
        Some(g) => add(g.about, crate::rig::math::turn(crate::rig::math::axis([0., 0., 1.], -g.spin * cells[i / each].time), sub(points[i], g.about))),
        None => points[i],
    };
    let whole = ask.whole.map(|s| s.round() as u32);
    let eye = match &camera.on {
        None => camera.fit(whole, (0..points.len()).map(seen).chain(shapes.into_iter().flatten()), mid, r),
        Some(s) => {
            let some = close(s, camera.near, hi[2] - lo[2], given, &clips, &cells, &points)?;
            let (lo, hi) = some.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))));
            let mid = mul(add(lo, hi), 0.5);
            let r = some.iter().map(|p| len(sub(*p, mid))).fold(0f32, f32::max).max(1e-5);
            camera.fit(whole, some.iter().copied(), mid, r)
        }
    };
    // The floor is under all of it, unless one goes into the ground where the others stand on it: a tree by its roots, a post.
    let mut sunk = None;
    let ground = ask.floor_z.unwrap_or_else(|| {
        if matches!(ask.floor, Floor::None) || given.len() < 2 || lo[2] > -0.02 { return lo[2] }
        let low = |i: usize| { let (g, clip) = (&given[i], &clips[i]); let (m, xf) = (g.mesh(*clip, &cells[0]), g.place(&cells[0])); m.corner_verts.iter().map(|v| xf.point(m.positions[*v as usize])[2]).fold(f32::MAX, f32::min) };
        let lows: Vec<f32> = (0..given.len()).map(|i| if given[i].many.is_empty() && !given[i].beside { low(i) } else { f32::NAN }).collect();
        if !lows.iter().any(|z| z.abs() < 0.01) { return lo[2] }
        sunk = (0..given.len()).filter(|i| lows[*i] < -0.02).min_by(|a, b| lows[*a].total_cmp(&lows[*b])).map(|i| (given[i].figure.name.clone(), lows[i]));
        if sunk.is_some() { 0. } else { lo[2] }
    });
    let eye = if matches!(ask.floor, Floor::None) { eye } else { eye.over(ground, r * 0.02) };
    // Hair is drawn by the strand where that shows, and else as a game has it, which costs far less.
    let near: Vec<bool> = given.iter().zip(&clips).map(|(g, clip)| g.combed.is_some() && (ask.exact || cells.iter().any(|c| g.shows_hair(*clip, c, &goes.as_ref().map_or_else(|| eye.clone(), |g| eye.gone(g, c.time)), ask.size[0])))).collect();
    let combed: Vec<Given> = if near.contains(&true) { given.iter().zip(&near).map(|(g, near)| match &g.combed { Some(f) if *near => Given { figure: f.clone(), combed: None, ..g.clone() }, _ => g.clone() }).collect() } else { Vec::new() };
    let (given, clips) = if combed.is_empty() { (given, clips) } else { (&combed[..], combed.iter().map(|g| g.clip(ask)).collect::<Result<Vec<_>, _>>()?) };
    // With things in the air the lens is open enough for near ones to be soft, unless it is told how open.
    let eye = match fx.iter().filter(|a| a.kind.flies()).map(|a| crate::fx::flying::lens(a, &eye, whole[0])).reduce(f32::max) {
        Some(lens) if ask.camera.fstop.is_none() && !eye.flat => Eye { lens, ..eye },
        _ => eye,
    };
    // How far off along the view it begins and ends, for its depth.
    let span = points.iter().map(|p| dot(sub(eye.at, *p), eye.back)).fold([f32::MAX, f32::MIN], |a, z| [a[0].min(z), a[1].max(z)]);
    drop(points);
    let tall = hi[2] - lo[2];
    // A quick look has its air found coarsely.
    let fine = if ask.draft { 0.45 } else { 1. };
    let (mut notes, mut blur): (Vec<String>, f32) = (jumps, 0.);
    if let Some((name, z)) = sunk { notes.push(format!("the floor is at z 0, where the others stand; {name} goes {:.2} m under it. floor={{\"z\": {:.2}}} lies under all of it", -z, (z * 100.).floor() / 100.)) }
    // Of each smoke, what it is like in each picture; and of what blows up, whose cloud is one.
    let under = if around.things { [(around.lo[0] + around.hi[0]) / 2., (around.lo[1] + around.hi[1]) / 2., around.lo[2]] } else { [0.; 3] };
    let smokes: Vec<mood::SmokeAsk> = ask.mood.smoke.iter().cloned().chain(fx.iter().filter(|a| a.kind == Kind::Explosion && a.smoke > 0.).map(|a| crate::fx::blast::cloud(a, under))).collect();
    let mut smokes = smokes;
    // Smoke over a fire begins in its flame, however high up a recipe said: it goes as high as it did.
    let burns = cells.first().map(|c| shaped::fires(fx, given, &clips, c, &around)).transpose()?.unwrap_or_default();
    for s in smokes.iter_mut().take(ask.mood.smoke.len()).filter(|s| crate::fluid::plume::Plume::named(&s.kind).is_some_and(|p| !p.burns)) {
        let (p, own) = placed(&s.from, given, &clips, &cells[0])?;
        let Some((foot, tall, _)) = burns.iter().find(|(f, tall, wide)| (p[0] - f[0]).hypot(p[1] - f[1]) < wide * 1.3 + 0.1 && p[2] > f[2] - 0.3 * tall && p[2] < f[2] + 2.2 * tall) else { continue };
        let down = p[2] - (foot[2] + tall * 0.5);
        let size = (s.high(own.map_or(r, |o| o.min(r))) + down).max(tall * 1.5);
        s.from = match &s.from { Spot::At(q) => Spot::At([q[0], q[1], q[2] - down]), Spot::Of(n, q) => Spot::Of(n.clone(), [q[0], q[1], q[2] - down]) };
        (s.size, s.comes) = (Some(size), (tall * 0.75 / size).min(0.5));
    }
    let clouds = smokes.iter().enumerate().map(|(i, s)| risen(s, i, given, &clips, &cells, r, ask.shutter * frame, ask, &mut notes)).collect::<Result<Vec<_>, String>>()?;

    // Light needs no more of the sky than its large shapes.
    let (weather, about) = ask.sky.as_ref().map(|s| super::sky::Weather::kept(s, if ask.draft { 128 } else { 256 })).unzip();
    let (mut lights, set) = match (&weather, about) {
        (Some(w), Some(about)) => (vec![w.light()], about),
        _ => { let (lights, set) = ask.light.lights(mid, r, eye.back); (lights, Arc::new(set)) }
    };
    lights.extend(ask.lights.iter().map(|l| l.light(mid)));
    lights.extend(ask.mood.rays.iter().map(|x| x.light(mid, r, eye.back)));
    let world = world.map_or(set, Arc::new);
    let catch = matches!(ask.floor, Floor::Shadow(_)).then_some(Catch { z: ground - r * 1e-4, color: 0.3 });
    let paper = match (&ask.floor, floor) {
        // One that is gone round has no back to curve up at.
        (Floor::Solid { curve, .. }, Some(m)) => Some((paper(ground - r * 1e-4, mid, r, eye.back, *curve && orbit.is_none_or(|g| (g.spin * cells[cells.len() - 1].time).abs() < 1.)), backed(m))),
        _ => None,
    };
    // What a place is shown lighter by is found on the first of its pictures.
    let mut metered = (ask.meter <= 0.).then_some(super::meter::Look::default());
    let rules = |exposure: f32| Rules {
        depth: ask.depth, caustics: ask.caustics, clamp: 6. / exposure, world: ask.back == Back::World,
        behind: match ask.back { Back::Color(c) => c, _ => [0.4; 3] },
    };
    let shadow = if let Floor::Shadow(k) = ask.floor { k } else { 0. };
    // The time is for drawing. What was made before it is kept: were a smoke's rise counted, the first picture on a slow
    // machine would have fewer samples than the next of the same ask, which finds it made.
    let end = Instant::now() + Duration::from_secs_f32(ask.seconds.unwrap_or(120.));

    let tris: usize = given.iter().map(|g| g.figure.mesh.faces()).sum();
    let strands: usize = given.iter().flat_map(|g| &g.figure.grooms).map(|g| g.roots.len()).sum();
    // Small pictures are drawn many at once; as many as their triangles leave room for.
    let open = ask.shutter * frame;
    let once = (256_000_000 / (strands * 1500 + tris * if open > 0. { 1300 } else { 260 } + ask.size[0] as usize * ask.size[1] as usize * 140 + 1)).clamp(1, rayon::current_num_threads());
    let mut drawn: Vec<(Print, Option<Print>, Option<Relief>, Said)> = Vec::with_capacity(cells.len());
    // Of the pictures the processor drew, why.
    let mut by_hand: Vec<String> = Vec::new();
    let mut done = 0;
    took.add(Lap::SetUp, start.elapsed().as_secs_f64());
    while done < cells.len() {
        let some = &cells[done..if metered.is_none() { done + 1 } else { (done + once).min(cells.len()) }];
        let left = (cells.len() - done).div_ceil(once);
        let until = Instant::now() + end.saturating_duration_since(Instant::now()) / left as u32;
        let made: Vec<_> = some.par_iter().enumerate().with_max_len(1).map(|(ci, c)| {
            let mut lap = Instant::now();
            let eye = match &goes {
                Some(g) => Eye { goes: (open > 0.).then_some(super::eye::Goes { about: add(g.about, mul(g.shift, c.time)), spin: g.spin * open, pan: g.pan.map(|p| p * open), shift: mul(g.shift, open) }), ..eye.gone(g, c.time) },
                None => eye.clone(),
            };
            // What is drawn may be a part of what it sees.
            let (all, eye) = (&eye, &if ask.part == super::ask::ALL { eye.clone() } else { eye.part(ask.part) });
            let there = Moments::of(given, &clips, c, open, eye, ask.size[0], 12_000_000 / once);
            let many = if open > 0. && fx.iter().any(|a| a.kind.solid()) { there.many().max(3) } else { there.many() };
            let solids = shaped::solids(fx, given, &clips, c, &around, open, many, all, whole[0])?;
            let rings = (0..many).map(|k| ask.mood.halo.as_ref().map(|h| {
                let c = if k * 2 + 1 == many { *c } else { c.at(open * (k as f32 / (many - 1) as f32 - 0.5)) };
                halo_place(h, given, &clips, &c, tall).map(|(at, r)| { let (m, mat) = mood::halo(h, at, r); (m, [mat], at) })
            }).transpose()).collect::<Result<Vec<_>, String>>()?;
            let ring = &rings[many / 2];
            let moments: Vec<Vec<Thing>> = (0..many).map(|k| {
                let mut things: Vec<Thing> = given.iter().zip(there.meshes.iter().zip(&there.places)).map(|(g, (m, p))| Thing { mesh: &m[k.min(m.len() - 1)], mats: &g.mats, xf: p[k.min(p.len() - 1)], seen: g.ask.seen, subject: !g.beside, many: &g.many }).collect();
                if let Some((m, mats)) = &paper {
                    things.push(Thing { mesh: m, mats, xf: Xf::IDENTITY, seen: true, subject: false, many: &[] });
                }
                if let Some((m, mats, _)) = &rings[k] {
                    things.push(Thing { mesh: m, mats, xf: Xf::IDENTITY, seen: true, subject: false, many: &[] });
                }
                things.extend(solids.iter().map(|s| Thing { mesh: &s.meshes[k], mats: &s.mats, xf: Xf::IDENTITY, seen: true, subject: given.is_empty(), many: &[] }));
                things
            }).collect();
            let mut lights = lights.clone();
            let burn: Vec<(V3, f32)> = if ask.mood.motes.is_empty() { Vec::new() } else { shaped::fires(fx, given, &clips, c, &around)?.into_iter().map(|f| (f.0, f.1)).collect() };
            let motes: Vec<mood::MotesAsk> = ask.mood.motes.iter().map(|m| mood::MotesAsk { fires: burn.clone(), ..m.clone() }).collect();
            // How light it will be printed, as far as that is known before the light is measured.
            let bright = (ask.exposure + metered.unwrap_or_default().stops).exp2();
            let puffs = smokes.iter().enumerate().map(|(k, s)| {
                let (at, own) = placed(&s.from, given, &clips, c)?;
                let mut p = s.puff(clouds[k][done + ci].clone(), at, own.map_or(r, |o| o.min(r)));
                // An effect is as bright in any light.
                if k >= ask.mood.smoke.len() { (p.glow, p.color) = (p.glow / bright, crate::fx::blast::smoke(s.step(c.time))) }
                Ok(p)
            }).collect::<Result<Vec<_>, String>>()?;
            let unseen: Vec<String> = puffs.iter().enumerate().take(ask.mood.smoke.len()).filter(|(_, p)| [0., 0.5, 1.].iter().all(|k| eye.see(add(p.at, [0., 0., p.size * k])).iter().any(|x| !(0. ..=1.).contains(x)))).map(|(i, p)| format!("smoke[{i}] is outside the picture: it starts at [{:.2}, {:.2}, {:.2}] and goes up {:.2} m; `from` a place in view, or `off`", p.at[0], p.at[1], p.at[2], p.size)).collect();
            let mut air = Air::new(mood::thin(&ask.mood, mid, r, ground, eye), puffs, fine);
            air.lamps(&mut lights, 26);
            lights.extend(super::scene::cast(&moments[moments.len() / 2], 24usize.saturating_sub(lights.len())));
            let glows = shaped::glows(fx, given, &clips, c, &around, open, eye, ask.size[0], (all, whole[0]), bright, ask.tone == super::shoot::Tone::Agx, &mut lights)?;
            let least = 0.05 * eye.pixel(add(eye.at, mul(eye.back, -span[0].max(1e-6))), ask.size[0]);
            let moments: Vec<&[Thing]> = moments.iter().map(|m| &m[..]).collect();
            let shot = |more: super::meter::Look| { let exposure = (ask.exposure + more.stops).exp2(); Shot { size: ask.size, samples: ask.samples, noise: ask.noise, until: Some(until), seed: ask.seed, rules: rules(exposure), exposure, clean: ask.denoise } };
            // The whole view, small, to see how light it is.
            let glance = super::meter::small(whole);
            let quick = Shot { size: glance, samples: super::meter::SAMPLES, noise: 0., until: None, seed: 0, clean: false, ..shot(Default::default()) };
            let plain = ask.exposure.exp2();
            let combed = hair(given, &clips, moments[many / 2], c, eye, ask.size[0], ask.exact);
            let plate = weather.as_ref().map(|w| w.plate_kept(eye, if ask.draft { ask.size.map(|s| s.div_ceil(2)) } else { ask.size }));
            let fair = if ask.draft { 0.5 } else { 1. };
            let _now = crate::jobs::doing(|| "draws a picture".into());
            // The card draws it where it can; where not, the processor all of it.
            let from = metered;
            took.lap(Lap::SetUp, &mut lap);
            let by_card = if !ask.gpu { Err(String::new()) } else if strands > 0 && ask.exact {
                Err("each of its hairs is to be met".into())
            } else {
                let net = weather.as_ref().and_then(|w| w.ask.air.as_ref().map(|a| super::far::Net::new(w, a, eye, ask.size, lo[2], span, fair, &ask.spray)));
                let asks: Vec<mood::Hangs> = motes.iter().flat_map(|m| m.asks(ask.size.map(|s| s as usize), all, ask.part, r, c.time, open)).collect();
                let more = match (from, &weather) {
                    (Some(m), _) => Ok(m),
                    (None, w) => {
                        let plate = w.as_ref().map(|w| w.plate_kept(all, glance));
                        let net = w.as_ref().and_then(|w| w.ask.air.as_ref().map(|a| super::far::Net::new(w, a, all, glance, lo[2], span, 0.5, &ask.spray)));
                        gpu::film(&gpu::Job { moments: &moments, least, air: &air, hair: combed.as_ref(), sky: plate.as_ref().map(|p| (p, net.as_ref())), glows: glows.as_deref(), lights: &lights, world: &world, catch, eye: all, shot: &quick, pool: None, glow: false, motes: &[], relief: None, most: None, pieces: 1. })
                            .map(|d| super::meter::look(&d.film, plain, ask.meter))
                    }
                };
                more.and_then(|more| gpu::film(&gpu::Job { moments: &moments, least, air: &air, hair: combed.as_ref(), sky: plate.as_ref().map(|p| (p, net.as_ref())), glows: glows.as_deref(), lights: &lights, world: &world, catch, eye, shot: &shot(more), pool: (!ask.exact).then_some((mid, r)), glow: ask.glow, motes: &asks, relief: ask.relief.map(|_| span), most: None, pieces: 1. })
                    .map(|d| (asks.iter().zip(&d.motes).filter_map(|(a, m)| Some(((a.which, a.seed), (*m)?))).collect::<HashMap<_, _>>(), d, more)))
            };
            let (more, mut film, bytes, relief, by, mut told, moves, sees) = match by_card {
                Ok((motes, d, more)) => { took.lap(Lap::Card, &mut lap); (more, d.film, d.bytes, d.relief, None, d.notes, d.moves, Sees::Known(motes)) }
                Err(why) => {
                    let mut scene = Scene::over(&moments, least, lights, world.clone(), catch);
                    scene.glows = glows;
                    scene.comb(combed.map(|h| h.grown(ask.exact)));
                    if !air.is_empty() {
                        scene.air = Some(Box::new(air));
                        scene.light_air(eye, ask.size, &rules(plain), ask.seed);
                    }
                    if let Some(mut g) = scene.glows.take() {
                        g.lit(|p| scene.floating(p, Some((unit(sub(eye.at, p)), 0.4)), ask.seed, 24));
                        scene.glows = Some(g);
                    }
                    took.lap(Lap::SetUp, &mut lap);
                    let more = from.unwrap_or_else(|| {
                        scene.pixel = all.pixels(glance[0]);
                        if let Some(w) = &weather {
                            scene.plate = Some(w.plate_kept(all, glance));
                            scene.wide = w.ask.air.as_ref().map(|a| super::far::Far::new(&scene, w, a, all, glance, lo[2], span, 0.5, &ask.spray));
                        }
                        let m = super::meter::look(&develop(&scene, all, &quick, false), plain, ask.meter);
                        scene.wide = None;
                        m
                    });
                    took.lap(Lap::Meter, &mut lap);
                    let shot = shot(more);
                    scene.pixel = eye.pixels(ask.size[0]);
                    if let Some(w) = &weather {
                        scene.plate = plate;
                        scene.wide = w.ask.air.as_ref().map(|a| super::far::Far::new(&scene, w, a, eye, ask.size, lo[2], span, fair, &ask.spray));
                    }
                    if !ask.exact {
                        super::pool::fill(&mut scene, eye, &shot, mid, r);
                    }
                    took.lap(Lap::Light, &mut lap);
                    let film = develop(&scene, eye, &shot, ask.glow);
                    took.lap(Lap::Finish, &mut lap);
                    took.add(Lap::Finish, -film.took[0] - film.took[1]);
                    took.add(Lap::Rays, film.took[0]);
                    took.add(Lap::Clean, film.took[1]);
                    took.met(&film.spent, |m| given.get(scene.whose[m] as usize).map_or_else(|| "the floor".into(), |g| g.ask.figure.clone().unwrap_or_else(|| g.ask.of.clone())));
                    let relief = ask.relief.map(|_| Relief::of(&scene, eye, ask.size, ask.seed, span));
                    (more, film, scene.bytes(), relief, Some(why), std::mem::take(&mut scene.notes), scene.moves(), Sees::Scene(Box::new(scene)))
                }
            };
            if open > 0. && moves && strands > 0 {
                told.push("shutter: hair as strands is not blurred, it is drawn as it is half way through".into());
            }
            if open > 0. && !moves && eye.goes.is_none() && smokes.is_empty() && ask.mood.motes.is_empty() {
                told.push("shutter: nothing goes about in the picture, so nothing is blurred: say a clip and its time, a thing's `speed` or `spin`, or the camera's".into());
            }
            told.extend(unseen);
            if let Some(b) = &ask.mood.behind {
                let on = ring.as_ref().map_or_else(|| add(mid, mul(eye.up, r * 0.3)), |r| r.2);
                b.under(&mut film, all.see(on), ask.whole, ask.part);
            }
            for m in &motes {
                m.over(&mut film, &|m| sees.mote(m), all, ask.part, r, c.time, open);
            }
            if let Sees::Scene(mut s) = sees {
                s.done();
            }
            let exposure = (ask.exposure + more.stops).exp2();
            if ask.bloom > 0. {
                film.bloom(ask.bloom, exposure, ask.whole[0].max(ask.whole[1]));
            }
            if let Some(g) = ask.mood.grade.as_ref().filter(|g| g.local > 0.) {
                super::local::even(&mut film, if g.local == mood::Grade::OPEN.local { g.local + more.hold } else { g.local }, exposure, ask.whole[0].max(ask.whole[1]));
            }
            let mut print = film.print(ask.tone, exposure, if let Back::Color(c) = ask.back { Some(c) } else { None }, shadow);
            if ask.mood.grade.is_some() || ask.mood.vignette > 0. {
                mood::finish(&mut print, ask.mood.grade.as_ref(), ask.mood.vignette, ask.whole, ask.part);
            }
            let mut said = Said::of(&film, &print, exposure, bytes, given.is_empty());
            said.effect = !given.is_empty() && !fx.is_empty() && shaped::here(fx, given, &clips, c, &around, 0.)?.iter().zip(fx).any(|(h, a)| shaped::in_view(a, &h[0], eye));
            took.lap(Lap::Finish, &mut lap);
            Ok((print, ask.glow.then(|| film.glow()), relief, said, told, there.blur, by, more))
        }).collect::<Result<_, String>>()?;
        done += some.len();
        for (p, g, r, s, n, b, by, more) in made {
            metered.get_or_insert(more);
            notes.extend(n);
            blur = blur.max(b);
            by_hand.extend(by);
            drawn.push((p, g, r, s));
        }
    }
    notes.sort();
    notes.dedup();

    let all = Said::all(drawn.iter().map(|d| &d.3), ask.size);
    let mut report = all.told(ask);
    report["render_ms"] = json!(round(start.elapsed().as_secs_f32() * 1e3, 10.));
    report["tris"] = json!(tris);
    if let Some(m) = metered.filter(|_| ask.meter > 0.) {
        report["metered"] = json!(m.stops);
    }
    report["drawn_by"] = json!(drawn_by(&by_hand, cells.len()));
    if strands > 0 {
        report["strands"] = json!(strands);
        // A game does not get this everywhere, and nobody is to learn that from the game.
        report["hair"] = json!("drawn by the strand. Unreal draws it so too, near by, with its plugin Groom; any other game has the coarser strips of the .glb: cards=True in `of` shows those");
    }
    if !notes.is_empty() {
        report["notes"] = json!(notes);
    }
    if open > 0. {
        // How far what goes farthest does while the lens is open.
        report["blur_px"] = json!(round(blur, 10.));
    }
    if ask.relief.is_some() {
        report["depth_span"] = json!(span.map(|z| round(z, 1e4)));
    }
    if let Some(v) = &ask.video {
        report["frames"] = json!(cells.len());
        report["seconds"] = json!(round(cells.len() as f32 / v.fps, 100.));
        if let Some(c) = lead {
            report["clip"] = json!(c.name);
        }
        let film: Vec<Print> = drawn.into_iter().map(|d| d.0).collect();
        return Ok(Drawn { print: film[0].clone(), glow: None, relief: None, sheet: None, film, report, took });
    }
    let Some(s) = &ask.sheet else {
        let (print, glow, relief, _) = drawn.remove(0);
        return Ok(Drawn { print, glow, relief, sheet: None, film: Vec::new(), report, took });
    };
    // A row a way round, its frames along it; ways alone in rows about as many as they are long.
    let (n, [w, h], gap) = (cells.len(), ask.size.map(|s| s as usize), s.gap as usize);
    let cols = s.cols.unwrap_or(if frames > 1 { frames } else if n <= 16 && n * w <= 4096 { n as u32 } else { (n as f32).sqrt().ceil() as u32 }).min(n as u32) as usize;
    let whole = [cols * (w + gap) - gap, n.div_ceil(cols) * (h + gap) - gap];
    if whole.iter().any(|x| *x > 16384) || whole[0] * whole[1] > 80_000_000 {
        return Err(format!("the sheet would be {} by {} pixels; 16384 a side and 80 million in all is the most: a smaller size, fewer frames or other cols", whole[0], whole[1]));
    }
    let mut sheet = Print::empty(whole);
    let mut glows = ask.glow.then(|| Print::empty(whole));
    let mut reliefs = ask.relief.map(|_| Relief::empty(whole));
    let mut told = Vec::new();
    for (i, (c, (p, g, r, _))) in cells.iter().zip(&drawn).enumerate() {
        let (x, y) = (i % cols * (w + gap), i / cols * (h + gap));
        sheet.put(p, x, y);
        if let (Some(all), Some(g)) = (&mut glows, g) {
            all.put(g, x, y);
        }
        if let (Some(all), Some(r)) = (&mut reliefs, r) {
            all.put(r, x, y);
        }
        let mut v = json!({"x": x, "y": y, "turn": round(c.turn, 100.), "frame": c.frame});
        if lead.is_some() {
            v["time"] = json!(round(c.time, 1000.));
        }
        told.push(v);
    }
    let pivot = eye.see([0.; 3]);
    let mut v = json!({"size": whole, "cell": [w, h], "pivot": [round(pivot[0] * w as f32, 10.), round(pivot[1] * h as f32, 10.)], "turns": s.turns.len(), "frames": frames, "cells": told});
    if eye.flat {
        v["pixels_per_metre"] = json!(round(w as f32 / (2. * eye.half[0]), 100.));
    }
    if let Some(c) = lead {
        (v["clip"], v["loop"]) = (json!(c.name), json!(c.round_again()));
        let parts = if c.round_again() { s.frames } else { s.frames.saturating_sub(1) };
        if c.length() > 0. && parts > 0 && matches!(s.times, Times::Even) {
            v["fps"] = json!(round(parts as f32 / c.length(), 100.));
        }
    } else if let Some(long) = shaped::round(fx).filter(|_| s.frames > 1) {
        (v["loop"], v["fps"]) = (json!(true), json!(round(s.frames as f32 / long, 100.)));
    }
    Ok(Drawn { print: sheet, glow: glows, relief: reliefs, sheet: Some(v), film: Vec::new(), report, took })
}

/// What can tell in what light a mote hangs: the scene, or what the card said of each.
enum Sees {
    Scene(Box<Scene>),
    Known(HashMap<(u32, u32), mood::Mote>),
}

impl Sees {
    fn mote(&self, m: &mood::Hangs) -> Option<mood::Mote> {
        match self {
            Sees::Scene(s) => s.mote(m),
            Sees::Known(all) => all.get(&(m.which, m.seed)).copied(),
        }
    }
}

/// Who drew it, and where that was not the card though it was let to, why.
fn drawn_by(by_hand: &[String], all: usize) -> String {
    let Some(why) = by_hand.first() else { return gpu::CARD.into() };
    let part = if by_hand.len() < all { format!("{}, {} of {all} by the ", gpu::CARD, by_hand.len()) } else { String::new() };
    format!("{part}processor{}", if why.is_empty() { String::new() } else { format!(": {why}") })
}

/// What the floor is of, and what stands behind it. Boards and stones do not bend up a wall: where a floor with a
/// picture ends, a plain sheet of its own tone goes on.
fn backed(m: Material) -> Vec<Material> {
    let Some(c) = &m.color_map else { return vec![m.clone(), m] };
    let mean = c.mean();
    let wall = Material { name: format!("{}, behind it", m.name), color: std::array::from_fn(|k| m.color[k] * mean[k]), rough: 0.95, ..Default::default() };
    vec![m, wall]
}

/// A sheet of paper as a studio has it: flat under the subject, curving up behind it, too wide to see the end of.
fn paper(z: f32, mid: V3, r: f32, back: V3, curve: bool) -> Mesh {
    let flat = back[0].hypot(back[1]);
    let to = if flat < 1e-3 { [0., -1., 0.] } else { unit([back[0], back[1], 0.]) };
    let side = [-to[1], to[0], 0.];
    // Forward and up along the paper, from behind the camera to over the subject.
    let mut line: Vec<([f32; 2], [f32; 2])> = vec![([60., 0.], [0., 1.])];
    if curve {
        let (start, bend) = (-4.5, 4.);
        line.extend((0..=24).map(|i| {
            let (s, c) = (i as f32 / 24. * std::f32::consts::FRAC_PI_2).sin_cos();
            ([start - bend * s, bend * (1. - c)], [s, c])
        }));
        line.push(([start - bend, 40.], [1., 0.]));
    } else {
        line.push(([-400., 0.], [0., 1.]));
    }
    let at = |q: [f32; 2], x: f32| add([mid[0], mid[1], z], add(add(mul(to, q[0] * r), mul(side, x * r)), [0., 0., q[1] * r]));
    let wide = if curve { 60. } else { 400. };
    let points: Vec<V3> = line.iter().flat_map(|(q, _)| [at(*q, -wide), at(*q, wide)]).collect();
    let ways: Vec<V3> = line.iter().map(|(_, n)| unit(add(mul(to, n[0]), [0., 0., n[1]]))).collect();
    let tris: Vec<[u32; 3]> = (0..line.len() as u32 - 1).flat_map(|i| [[i * 2, i * 2 + 1, i * 2 + 2], [i * 2 + 1, i * 2 + 3, i * 2 + 2]]).collect();
    let mut m = Mesh::from_triangles(points, &tris);
    let n: Vec<V3> = tris.iter().flatten().map(|v| ways[*v as usize / 2]).collect();
    m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(n)));
    // One metre of paper is one of its picture.
    let uv: Vec<[f32; 2]> = tris.iter().flatten().map(|v| {
        let i = *v as usize;
        let along: f32 = line[..i / 2 + 1].windows(2).map(|w| (w[0].0[0] - w[1].0[0]).hypot(w[0].0[1] - w[1].0[1])).sum();
        [if i.is_multiple_of(2) { -wide * r } else { wide * r }, along * r]
    }).collect();
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    m.set_layer("mat", Domain::Face, Data::U32(Arc::new((0..tris.len()).map(|f| u32::from(curve && f >= 2)).collect())));
    m
}

// ------------------------------------------------------------------ what is said of a picture

/// What is measured of one picture, so that it need not be looked at to know if it came out.
#[derive(Debug, Clone, Default)]
struct Said {
    samples: f32,
    top: u32,
    noise: f32,
    worst: (f32, [u32; 2]),
    done: bool,
    late: bool,
    /// Pixels of the subject, of all.
    seen: f32,
    all: f32,
    /// Those with no detail left: white, black.
    blown: f32,
    dark: f32,
    bright: f32,
    /// Where it is, in pixels, the last ones in it.
    area: Option<[u32; 4]>,
    /// The sides it is cut by: left, top, right, bottom; and those its shadow is.
    cut: [bool; 4],
    shade: [bool; 4],
    bytes: usize,
    /// It is an effect, or several, and nothing else.
    alone: bool,
    /// There is one in it besides the subject: that may be what it is of.
    effect: bool,
}

/// Sets that are dark because they are to be.
const DARK: &[&str] = &["night", "hero", "forge", "moon", "crypt"];
const SIDES: [&str; 4] = ["left", "top", "right", "bottom"];

impl Said {
    /// `alone`: nothing is there but effects, and they are the subject.
    fn of(f: &Film, p: &Print, exposure: f32, bytes: usize, alone: bool) -> Said {
        let [w, h] = f.size;
        let mut s = Said { samples: f.mean, top: f.top, noise: f.noise, worst: f.worst, done: f.done, late: f.late, all: (w * h) as f32, bytes, alone, ..Default::default() };
        for i in 0..w * h {
            let strong = if alone { f.light[i][0].max(f.light[i][1]).max(f.light[i][2]) * exposure } else { 0. };
            let (x, y, k) = (i % w, i / w, if alone { ((strong - 0.05) * 4.).clamp(0., 1.) } else { f.subject[i] });
            let on = [x == 0, y == 0, x + 1 == w, y + 1 == h];
            let [lit, bare] = f.shade[i];
            if bare > 0. && lit < bare * 0.75 {
                (0..4).filter(|e| on[*e]).for_each(|e| s.shade[e] = true);
            }
            if k <= 0. {
                continue;
            }
            s.seen += k;
            if k > if alone { 0.9 } else { 0.5 } {
                let a = s.area.get_or_insert([x as u32, y as u32, x as u32, y as u32]);
                *a = [a[0].min(x as u32), a[1].min(y as u32), a[2].max(x as u32), a[3].max(y as u32)];
                (0..4).filter(|e| on[*e]).for_each(|e| s.cut[e] = true);
            }
            let q = p.px[i];
            let c = [q[0], q[1], q[2]].map(|c| to_srgb(c / q[3].max(1e-4)));
            // White from light and not white of itself: what is over what a screen shows.
            // Of an effect, what is so much brighter than a screen that its colour goes pale.
            s.blown += if strong > 3. || !alone && c[0].min(c[1]).min(c[2]) > 0.985 && f.light[i][1] * exposure > 1.3 { k } else { 0. };
            s.dark += if q[3] > 0.5 && c[0].max(c[1]).max(c[2]) < 0.035 { k } else { 0. };
            s.bright += (c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722).min(1.) * k;
        }
        s
    }

    /// Many pictures as one; the area is where any has something, in the picture's own pixels.
    fn all<'a>(list: impl Iterator<Item = &'a Said>, _size: [u32; 2]) -> Said {
        let list: Vec<&Said> = list.collect();
        let n = list.len().max(1) as f32;
        let mut s = Said { done: true, ..Default::default() };
        for x in list {
            s.samples += x.samples / n;
            s.top = s.top.max(x.top);
            s.noise += x.noise * x.noise / n;
            if x.worst.0 > s.worst.0 {
                s.worst = x.worst;
            }
            s.done &= x.done;
            s.late |= x.late;
            (s.seen, s.all, s.blown, s.dark, s.bright) = (s.seen + x.seen, s.all + x.all, s.blown + x.blown, s.dark + x.dark, s.bright + x.bright);
            s.area = match (s.area, x.area) {
                (Some(a), Some(b)) => Some([a[0].min(b[0]), a[1].min(b[1]), a[2].max(b[2]), a[3].max(b[3])]),
                (a, b) => a.or(b),
            };
            (0..4).for_each(|k| (s.cut[k], s.shade[k]) = (s.cut[k] || x.cut[k], s.shade[k] || x.shade[k]));
            s.bytes = s.bytes.max(x.bytes);
            s.alone |= x.alone;
            s.effect |= x.effect;
        }
        s.noise = s.noise.sqrt();
        s
    }

    fn told(&self, ask: &Ask) -> Value {
        let part = |x: f32| round(100. * x / self.seen.max(1e-6), 10.);
        let sides = |s: &[bool; 4]| SIDES.iter().zip(s).filter(|(_, on)| **on).map(|(s, _)| *s).collect::<Vec<_>>();
        let coverage = 100. * self.seen / self.all.max(1.);
        let mut find: Vec<String> = Vec::new();
        let cut = sides(&self.cut);
        if self.seen <= 0. {
            if !self.effect {
                find.push("the subject is not in the picture: leave out camera from and to, and it is fitted".into());
            }
        } else {
            // What is looked at closely is not all of the subject; and under a sky the ground goes on past the picture on
            // every side: that is a view, not a thing cut off.
            let view = ask.camera.on.is_some() || cut.len() > 2 || self.cut[0] && self.cut[2] || self.cut[1] && self.cut[3];
            if !cut.is_empty() && !view && !(self.alone && part(self.blown) > 25.) {
                find.push(format!("the subject is cut by the {} of the picture: a smaller camera fill, or leave out from, to and across", cut.join(" and ")));
            } else if coverage < 4. && !self.effect {
                find.push(format!("the subject is {coverage:.1}% of the picture: a longer lens, a larger fill, or a size nearer its shape"));
            }
            if self.alone {
                if part(self.blown) > 25. {
                    find.push(format!("too bright to read: {}% of the effect is brighter than a screen, so its colour goes pale and its shape is lost: a lower glow on it", part(self.blown)));
                }
            } else if part(self.blown) > 4. {
                find.push(format!("{}% of the subject is burnt out to white: exposure -0.5, or a lower light power", part(self.blown)));
            }
            let bright = self.bright / self.seen;
            if !self.alone && bright < 0.16 && part(self.dark) <= 50. && !DARK.contains(&ask.light.preset.as_str()) {
                find.push(format!("it is dark (brightness {bright:.2} of 1): exposure +0.7, unless it is made of dark things"));
            }
            if !self.alone && part(self.dark) > 50. && !DARK.contains(&ask.light.preset.as_str()) {
                find.push(format!("{}% of the subject is black: exposure +0.7, or a light nearer the camera", part(self.dark)));
            }
        }
        let shade = sides(&self.shade);
        if matches!(ask.floor, Floor::Shadow(_)) && !shade.is_empty() && ask.back == Back::Clear {
            find.push(format!("the shadow runs out of the picture at the {}: seen only where this is laid over something else, and then: a light from higher up, a smaller camera fill, or a floor of its own (floor={{\"shadow\": 0.8, \"mat\": \"#3b2a1c\"}})", shade.join(" and ")));
        }
        if !self.done && self.noise > ask.noise * 1.5 {
            find.push(format!("it is noisy still ({:.3} where {} was asked, worst at pixel {:?}): more {}", self.noise, ask.noise, self.worst.1, if self.late { "seconds" } else { "samples" }));
        }
        json!({
            "samples": {"mean": round(self.samples, 1.), "most": self.top}, "noise": round(self.noise, 1e4), "noise_worst": {"noise": round(self.worst.0, 1e4), "at": self.worst.1},
            "stopped_by": if self.late { "time" } else if self.done { "clean" } else { "samples" },
            "subject": {"covers": round(coverage, 10.), "box": self.area, "brightness": round(self.bright / self.seen.max(1e-6), 100.), "white": part(self.blown), "black": part(self.dark)},
            "findings": find, "scene_mb": round(self.bytes as f32 / 1e6, 10.),
        })
    }
}

