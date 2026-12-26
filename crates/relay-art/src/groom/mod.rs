//! Hair as strands: what a recipe says of it (`groom()`), the few guides that lead it, and the many
//! strands made from them.
//!
//! Only the guides are kept, some hundreds of lines of [`style::Style::points`] points, and a root for each
//! strand: which guides it goes by, which locks it is of. Where a strand goes is made when it is asked
//! for ([`Groom::strands`]), from the guides as they stand in a pose, so a clip moves a head of a
//! hundred thousand strands by moving a thousand guides. All luck is from a strand's own number.

pub mod abc;
pub mod cards;
pub mod coat;
pub mod comb;
pub mod head;
pub mod land;
mod lay;
pub mod pelt;
pub mod near;
pub mod make;
pub mod sheet;
pub mod style;
pub mod sway;
mod tress;
pub mod words;

use crate::rig::{Figure, Hang};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use serde::Serialize;
use style::Style;

/// Most strands in one call, and in all of a figure: about 40 bytes each kept and 12 a point drawn.
pub const MOST: u32 = 400_000;

/// What `groom()` was told.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct GroomRecipe {
    pub kind: String,
    pub mat: String,
    /// The usual of its kind with what was said over it; lengths in the head's own centimetres.
    pub style: Style,
    /// What was said in metres: how long it is, how far it stands off the head, how much higher it is tied, how low it is cut.
    pub metres: [Option<f64>; 4],
    pub look: Look,
    /// What it grows on, where that is not a head: a material.
    pub on: Option<String>,
    /// Which parts of the scalp: top, sides, back, front, nape, left, right. All when empty.
    pub places: Vec<String>,
    /// Lines drawn by hand, in the model's metres, each from its root.
    pub lines: Vec<Vec<V3>>,
    /// How far round a drawn line hair goes by it, metres.
    pub reach: f64,
    /// Which way fur lies, 0 for down.
    pub way: [f64; 3],
    pub wind: [f64; 3],
    /// As under water: no weight, slow turns.
    pub float: bool,
    /// How far what hangs of it swings in clips, and on how many bones.
    pub swing: Option<crate::recipe::Swing>,
    pub seed: u32,
    /// Triangles its game version is given, where that was said.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub tris: Option<u32>,
    /// A beast's own, that nobody asked for: what is asked for takes its place.
    #[serde(skip)]
    pub usual: bool,
    /// Asked for by `hair()`: another call of it takes its place.
    #[serde(skip)]
    pub hair: bool,
    #[serde(skip)]
    pub span: crate::recipe::Span,
}

/// A figure read back from its file, with the hair no file has: bones and face shapes may stand in another order there.
pub fn kept(mut f: Figure, was: &Figure, grooms: Vec<std::sync::Arc<Groom>>) -> Figure {
    let bone: Vec<Option<u16>> = was.joints.iter().map(|j| f.joints.iter().position(|o| o.name == j.name).map(|k| k as u16)).collect();
    let shape: Vec<Option<u32>> = was.morphs.iter().map(|m| f.morphs.iter().position(|o| o.name == m.name).map(|k| k as u32)).collect();
    let same = bone.iter().enumerate().all(|(i, k)| *k == Some(i as u16)) && shape.iter().enumerate().all(|(i, k)| *k == Some(i as u32));
    f.grooms = if same { grooms } else {
        grooms.into_iter().map(|g| {
            let mut g = (*g).clone();
            g.hang.iter_mut().flatten().filter(|w| w.1 > 0.).for_each(|w| w.0 = bone[w.0 as usize].unwrap_or(0));
            g.stir = g.stir.into_iter().filter_map(|(k, d)| Some((shape[k as usize]?, d))).collect();
            std::sync::Arc::new(g)
        }).collect()
    };
    f
}

impl GroomRecipe {
    /// Its kind as it usually is.
    pub fn usual(kind: &str) -> Option<GroomRecipe> {
        Some(GroomRecipe {
            kind: kind.into(), mat: if kind == "fur" { "Fur" } else { "Hair" }.into(), style: style::of(kind)?, metres: [None; 4], look: Look::default(), on: None, places: Vec::new(), lines: Vec::new(), reach: 0.025, way: [0.; 3], wind: [0.; 3],
            float: false, swing: Some(crate::recipe::Swing { amount: 1., bones: 0 }), seed: 1, tris: None, hair: false, usual: false, span: Default::default(),
        })
    }
}

/// All the hair of a figure: what was asked for, the brows, lashes and stubble its body has anyway, each in the colour
/// its paint has for hair where none was said.
pub fn all_of(r: &crate::recipe::FigureRecipe) -> Vec<GroomRecipe> {
    let mut all = r.grooms.clone();
    let has = |k: &str| r.grooms.iter().any(|g| g.kind == k);
    let more = |k: &str| GroomRecipe { span: r.span.clone(), ..GroomRecipe::usual(k).expect("a kind there is") };
    let headed = r.human.as_deref().is_none_or(|h| h.has("head"));
    if let Some(h) = r.human.as_deref().filter(|h| h.brows && headed) {
        if h.bare_brow && !has("brows") { all.push(more("brows")) }
        if h.bare_lid && !has("lashes") { all.push(more("lashes")) }
        // They are of the triangles its body was asked for.
        for g in all.iter_mut().filter(|g| g.kind == "brows" || g.kind == "lashes") { g.tris.get_or_insert(crate::rig::human::fringe(h.tris)); }
    }
    let (brows, stubble) = r.hairs.unwrap_or((None, 0.));
    if stubble > 0. && headed && !has("stubble") {
        let mut g = more("stubble");
        g.style.strands = (g.style.strands as f64 * (0.35 + 0.65 * stubble)) as u32;
        g.style.long *= 0.6 + 0.6 * stubble as f32;
        all.push(g);
    }
    let to = |c: [f64; 3]| c.map(|x| x as f32);
    let painted = |m: &str| r.texture.as_ref().and_then(|t| t.mats.iter().find(|x| x.0 == m)).and_then(|m| m.1.tone()).map(to);
    let own = all.iter().find(|g| g.look.said && g.style.is_scalp()).map(|g| g.look.color);
    // Brows go grey with the rest.
    let old = r.human.as_deref().map_or(0., |h| h.old().min(1.));
    for g in all.iter_mut().filter(|g| !g.look.said) {
        // Fur on a collar is of the collar's colour.
        let hair = painted(&g.mat).or_else(|| match &g.on { Some(on) => painted(on), None => painted("Hair").or(own) });
        let c = match g.kind.as_str() {
            "lashes" => None,
            // A little darker than fair hair.
            "brows" => brows.map(to).or(hair.map(|c| { let l = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; mul(c, 1. - 0.5 * ease(l / 0.3) * (1. - 0.8 * old)) })),
            _ => hair,
        };
        if let Some(c) = c { g.look.color = c }
    }
    all
}

/// What it looks like, apart from its shape: changing it grows nothing anew.
#[derive(Debug, Clone, PartialEq, Serialize, serde::Deserialize)]
pub struct Look {
    /// As it is seen in a white light, linear.
    pub color: V3,
    /// The call said it; else it is of the colour the paint has for hair, or on a beast the paint it grows on.
    pub said: bool,
    /// At the root and the tip, where another.
    pub root: Option<V3>,
    pub tip: Option<V3>,
    /// Locks of another colour, and how many of them.
    pub streak: Option<(V3, f32)>,
    /// The share of white hairs.
    pub gray: f32,
    /// Light it gives itself, toward the tips and along its streaks: a colour and how strong.
    pub glow: Option<(V3, f32)>,
    pub wet: f32,
    /// How sharp its shines are, 1 the usual.
    pub shine: f32,
    /// How much a strand differs from the next.
    pub vary: f32,
    /// How much each hair is banded in its own colour, a pale root and a dark tip, as a wild coat's is.
    #[serde(default)]
    pub banded: f32,
}

/// A coat is a finger deep and lies over skin: of the light that meets it more comes back from its first hairs than from a
/// head's, so each has to be darker than even a brow's for the whole to be seen in the colour it was painted.
const SKIN_DEEP: f32 = 2.4;

impl Groom {
    /// How much each of its hairs is by itself ([`crate::render::hair::Tress`]).
    pub fn thin(&self) -> f32 { if self.varied && self.kind == "fur" { SKIN_DEEP } else if matches!(self.kind.as_str(), "beard" | "moustache" | "goatee") { 0.9 } else if self.style.is_scalp() {
        // A crop of some centimetres is as thick as any head of hair; only what is shorn has the skin behind it.
        1. - ease((self.style.long - 0.6) / 7.)
    } else { 1. - ease((self.style.long - 2.) / 18.) } }
}

impl GroomRecipe {
    /// Its style on a head whose centimetre is so long.
    pub fn style(&self, cm: f32) -> Style {
        let (mut s, m) = (self.style, self.metres.map(|x| x.map(|x| x as f32 / cm)));
        if let Some(l) = m[0] {
            // Longer hair has more points to go by.
            s.points = ((s.points as f32 * (l / s.long).clamp(0.6, 2.4).sqrt()) as usize).clamp(4, 96);
            s.long = l;
            if m[3].is_none() && s.cut < 50. { s.cut = 99. }
        }
        if let Some(h) = m[1] { s.high = h }
        if let Some(k) = m[2] { s.knot = k }
        if let Some(c) = m[3] { s.cut = -c }
        if s.wave[1] > s.long && s.wave[0] > 0. { s.wave[1] = s.long.max(1.) }
        if s.cut < 50. {
            // Long enough to get there from the crown, and round.
            s.long = 22. - s.cut;
            // A bob is cut at one line. What is only told where it ends is hair like any other: its locks end at many heights.
            if style::of(&self.kind).is_none_or(|k| k.cut < 50.) { s.layers = s.layers.min(0.12) }
        }
        s
    }
}

impl Default for Look {
    fn default() -> Look {
        Look { color: [0.042, 0.0194, 0.0091], said: false, root: None, tip: None, streak: None, gray: 0., glow: None, wet: 0., shine: 1., vary: 0.25, banded: 0. }
    }
}

/// What a strand has of its colour that others have not.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Tint {
    streak: bool,
    /// How white it is, 0 to 1: of a few white hairs most are only on their way there.
    gray: f32,
    bright: f32,
    /// Its own colour, where that is not its groom's.
    pub own: Option<V3>,
}

impl Tint {
    pub fn streaked(&self) -> bool { self.streak }

    /// The same, of a streak or not.
    pub fn striped(self, streak: bool) -> Tint { Tint { streak, ..self } }

    pub fn of(self, own: Option<V3>) -> Tint { Tint { own, ..self } }
}

fn lum(c: V3) -> f32 { 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2] }

/// A hair with no colour of its own any more: a little yellow, and no wire.
pub const GRAY: V3 = [0.52, 0.50, 0.46];

impl Tint {
    /// Whether it is of a streak, how white it is, and how bright it is.
    pub fn parts(self) -> (bool, f32, f32) {
        (self.streak, self.gray, self.bright)
    }
}

impl Look {
    pub fn tint(&self, seed: u32, strand: u32, lock: u32) -> Tint {
        let v = self.vary * (0.75 * chance(seed, strand, 80) + 0.75 * chance(seed, lock, 81));
        Tint { streak: self.streak.is_some_and(|s| luck(seed, lock, 82) < s.1), gray: if luck(seed, strand, 83) < self.gray { (mix(0.25 + 0.6 * luck(seed, strand, 84), 1., self.gray * self.gray) * 255.).round() / 255. } else { 0. }, bright: v.exp(), own: None }
    }

    /// A strand's colour a share of the way from root to tip, and the light it gives itself.
    pub fn at(&self, own: Tint, u: f32) -> (V3, V3) {
        let blend = |a: V3, b: V3, t: f32| std::array::from_fn(|k| mix(a[k], b[k], t));
        let mut c = own.own.unwrap_or(self.color);
        if self.banded > 0. {
            // Pale where it leaves the skin, dark in its outer third: of its own colour, whichever that is.
            let k = mix(1., mix(1.28, 1., ease((u - 0.10) / 0.40)) * mix(1., 0.62, ease((u - 0.58) / 0.30)), self.banded);
            c = blend(c.map(|x| x * k), [1.1 * lum(c) * k, lum(c) * k, 0.88 * lum(c) * k], 0.35 * self.banded * (1. - ease(u / 0.4)));
        }
        if let Some(r) = self.root { c = blend(r, c, ease((u - 0.04) / 0.42)) }
        if let Some(t) = self.tip { c = blend(c, t, ease((u - 0.30) / 0.62)) }
        if let Some((s, _)) = self.streak.filter(|_| own.streak) { c = blend(c, s, 0.25 + 0.75 * ease(u / 0.3)) }
        if own.gray > 0. { c = blend(c, GRAY, own.gray) }
        // Water fills the gaps light would come back through.
        let k = own.bright * (1. - 0.55 * self.wet);
        let glow = self.glow.map_or([0.; 3], |(g, p)| mul(g, p * if own.streak || self.streak.is_none() { ease((u - 0.15) / 0.85) } else { 0.12 * ease((u - 0.5) / 0.5) }));
        (c.map(|x| (x * k).clamp(0.003, 0.95)), glow)
    }
}

/// Where a strand grows and what leads it.
#[derive(Debug, Clone, Copy, PartialEq, Default, serde::Serialize, serde::Deserialize)]
pub struct Root {
    pub at: V3,
    pub by: [u16; 3],
    pub w: [f32; 3],
    /// Its large lock and its small one.
    pub lock: [u32; 2],
    /// How long it is, a share of its guides, and how thick, of the usual.
    pub long: f32,
    pub wide: f32,
    /// It goes its own way, out of its lock.
    pub loose: bool,
}

/// One groom on a figure as it stands at rest.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Groom {
    pub kind: String,
    pub mat: String,
    pub style: Style,
    pub look: Look,
    pub seed: u32,
    /// The length of the head's centimetre, metres.
    pub cm: f32,
    /// Points a guide.
    pub n: usize,
    pub guides: Vec<V3>,
    /// At each point the way out of what lies under it, and how far out of that it is.
    pub ground: Vec<[f32; 4]>,
    /// How far it is up to what presses on it.
    pub roof: Vec<f32>,
    /// What each point of a guide hangs on.
    pub hang: Vec<Hang>,
    pub roots: Vec<Root>,
    pub locks: [Vec<Root>; 2],
    /// The share of each guide's length at which it is drawn together, and how far along its row it starts, metres; and
    /// how long it is.
    pub tie: Vec<[f32; 3]>,
    /// The group each guide is of: a side of the parting, a row, a tail.
    pub side: Vec<u32>,
    /// The skin a head's hair grows from.
    pub cap: Option<std::sync::Arc<cards::Cap>>,
    /// How each guide goes with each of the figure's face shapes, by the shape's place among them: lashes with a lid.
    pub stir: Vec<(u32, Vec<Stir>)>,
    pub tris: Option<u32>,
    /// The share of each guide's length from which on it hangs free of the head, 1 where none does; how it swings then,
    /// and what plays with it.
    pub free: Vec<f32>,
    pub swing: Option<crate::recipe::Swing>,
    pub wind: V3,
    pub float: bool,
    /// Its guides are not all as long: what is shorter waves and strays the less.
    pub varied: bool,
    /// Each strand's own colour, linear; none where all are of the look's.
    pub tones: Vec<V3>,
    /// The room in which it asked what else is there, least and greatest corner; none where it lies on what is worn.
    pub room: Option<[V3; 2]>,
}

/// Strands as lines of as many points each, one after another.
#[derive(Debug, Clone, Default)]
pub struct Strands {
    /// Points a strand.
    pub n: usize,
    pub at: Vec<V3>,
    /// Half as thick as each is at its root, metres; and its number in the groom.
    pub wide: Vec<f32>,
    pub which: Vec<u32>,
}

/// The guides in a pose: their points, what lies under them, and how each turned from rest at its root.
pub struct Posed {
    n: usize,
    at: Vec<V3>,
    ground: Vec<[f32; 4]>,
    roof: Vec<f32>,
    turn: Vec<[V3; 3]>,
    root: Vec<V3>,
}

impl Posed {
    /// Every guide's points, one guide after another.
    pub fn points(&self) -> &[V3] { &self.at }
}

pub fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

pub fn mix(a: f32, b: f32, t: f32) -> f32 { a + (b - a) * t }

/// A number from 0 to 1 that is always the same for the same three.
pub fn luck(seed: u32, i: u32, k: u32) -> f32 {
    let mut h = seed.wrapping_mul(0x9e37_79b1) ^ i.wrapping_mul(0x85eb_ca77) ^ k.wrapping_mul(0xc2b2_ae3d);
    h = (h ^ (h >> 15)).wrapping_mul(0x2c1b_3c6d);
    h = (h ^ (h >> 12)).wrapping_mul(0x297a_2d39);
    (h ^ (h >> 15)) as f32 / 4_294_967_296.
}

/// The same round 0, most often near it.
pub fn chance(seed: u32, i: u32, k: u32) -> f32 {
    luck(seed, i, k) + luck(seed, i, k + 101) + luck(seed, i, k + 211) - 1.5
}

/// Three smooth numbers from -1 to 1 over space, one turn of them about a unit long.
pub fn drift(p: V3, seed: u32) -> V3 {
    let base = p.map(|x| x.floor());
    let f: V3 = std::array::from_fn(|k| { let t = p[k] - base[k]; t * t * t * (t * (t * 6. - 15.) + 10.) });
    let mut out = [0f32; 3];
    for c in 0..8u32 {
        let o = [c & 1, c >> 1 & 1, c >> 2 & 1];
        let w: f32 = (0..3).map(|k| if o[k] == 1 { f[k] } else { 1. - f[k] }).product();
        let i: [i32; 3] = std::array::from_fn(|k| base[k] as i32 + o[k] as i32);
        let h = (i[0].wrapping_mul(73_856_093) ^ i[1].wrapping_mul(19_349_663) ^ i[2].wrapping_mul(83_492_791)) as u32;
        (0..3).for_each(|k| out[k] += w * (luck(seed, h, k as u32) * 2. - 1.));
    }
    out
}

/// What a face shape at its full does to a hair: how far its root goes, and how the hair turns about it (the axis, as
/// long as the angle).
#[derive(Clone, Copy, Debug, Default, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Stir {
    pub go: V3,
    pub turn: V3,
}

impl Stir {
    /// How far a point of a hair goes: in a straight line, as a game's shapes do.
    pub fn by(&self, root: V3, p: V3) -> V3 {
        let much = len(self.turn);
        if much < 1e-6 { return self.go }
        let out = sub(p, root);
        let (on, (s, c)) = (mul(self.turn, 1. / much), much.sin_cos());
        let turned = add(add(mul(out, c), mul(cross(on, out), s)), mul(on, dot(on, out) * (1. - c)));
        add(self.go, sub(turned, out))
    }
}

impl Groom {
    /// The guides at rest, or as the bones' moves carry them, with as many points as a strand is to have.
    pub fn posed(&self, moves: Option<&[relay_mesh::math::Xf]>, points: usize) -> Posed { self.posed_with(moves, &[], points) }

    /// The same with its face in so much of each of its shapes.
    pub fn posed_with(&self, moves: Option<&[relay_mesh::math::Xf]>, amounts: &[f32], points: usize) -> Posed {
        let (n, many) = (self.n, self.guides.len() / self.n.max(1));
        let one = |g: usize| {
            let own = g * n..(g + 1) * n;
            let (mut at, mut ground) = (self.guides[own.clone()].to_vec(), self.ground[own.clone()].to_vec());
            let mut turn = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];
            let root = at[0];
            for (m, d) in &self.stir {
                let much = amounts.get(*m as usize).copied().unwrap_or(0.);
                if much != 0. { at.iter_mut().zip(&self.guides[own.clone()]).for_each(|(p, was)| *p = add(*p, mul(d[g].by(root, *was), much))) }
            }
            if let Some(by) = moves {
                for (k, h) in self.hang[own.clone()].iter().enumerate() {
                    let m = crate::rig::blend(by, h);
                    at[k] = m.point(at[k]);
                    let way = |v: V3| -> V3 { std::array::from_fn(|r| (0..3).map(|c| m.0[r][c] * v[c] as f64).sum::<f64>() as f32) };
                    let up = unit(way([ground[k][0], ground[k][1], ground[k][2]]));
                    ground[k] = [up[0], up[1], up[2], ground[k][3]];
                    if k == 0 { turn = turn.map(way) }
                }
            }
            // Rounder than the guide's own few points.
            let (mut a, mut b, mut c) = (Vec::with_capacity(points), Vec::with_capacity(points), Vec::with_capacity(points));
            for i in 0..points {
                let x = i as f32 / (points - 1) as f32 * (n - 1) as f32;
                let k = (x as usize).min(n - 2);
                let t = x - k as f32;
                let g = |o: i32| at[(k as i32 + o).clamp(0, n as i32 - 1) as usize];
                let (p0, p1, p2, p3) = (g(-1), g(0), g(1), g(2));
                a.push(std::array::from_fn(|j| p1[j] + 0.5 * t * (p2[j] - p0[j] + t * (2. * p0[j] - 5. * p1[j] + 4. * p2[j] - p3[j] + t * (3. * (p1[j] - p2[j]) + p3[j] - p0[j])))));
                let (u, v) = (ground[k], ground[k + 1]);
                b.push(std::array::from_fn(|j| mix(u[j], v[j], t)));
                let r = &self.roof[own.clone()];
                // By the edge of a hat it is under it still.
                c.push(r[k].min(r[k + 1]));
            }
            (a, b, c, turn, at[0])
        };
        let all: Vec<_> = (0..many).into_par_iter().map(one).collect();
        let mut p = Posed { n: points, at: Vec::with_capacity(many * points), ground: Vec::with_capacity(many * points), roof: Vec::with_capacity(many * points), turn: Vec::with_capacity(many), root: Vec::with_capacity(many) };
        for (a, b, c, t, r) in all { p.at.extend(a); p.ground.extend(b); p.roof.extend(c); p.turn.push(t); p.root.push(r) }
        p
    }

    /// Points a strand wants for its waves and curls to be round.
    pub fn points(&self) -> usize {
        let s = &self.style;
        let turn = [s.wave, s.curl].iter().filter(|w| w[0] > 0.02).map(|w| w[1]).fold(f32::MAX, f32::min);
        ((s.long / turn * 9.).max(s.long / 0.9) as usize).clamp(self.n, 120)
    }

    /// Every `of`-th strand from the first on, in a pose. The same whichever of them are asked for.
    pub fn strands(&self, p: &Posed, of: usize) -> Strands {
        self.some(p, &(0..self.roots.len() as u32).step_by(of.max(1)).collect::<Vec<_>>())
    }

    /// Those strands, in a pose.
    pub fn some(&self, p: &Posed, picked: &[u32]) -> Strands {
        let locks = if self.locks[1].is_empty() { Lines { raw: Vec::new(), lie: Vec::new() } } else { self.lines(p) };
        let made: Vec<Vec<V3>> = picked.par_chunks(256).map(|c| {
            let mut out = Vec::with_capacity(c.len() * p.n);
            for i in c { self.strand(p, &locks, *i, &mut out) }
            out
        }).collect();
        let mut at = Vec::with_capacity(picked.len() * p.n);
        made.into_iter().for_each(|m| at.extend(m));
        let wide = picked.iter().map(|i| self.roots[*i as usize].wide * self.style.wide * 1e-6).collect();
        Strands { n: p.n, at, wide, which: picked.to_vec() }
    }

    /// A root's line by its guides alone, at a share of their length.
    fn led(&self, p: &Posed, r: &Root, off: &[V3; 3], u: f32) -> V3 {
        let x = u.clamp(0., 1.) * (p.n - 1) as f32;
        let i = (x as usize).min(p.n - 2);
        let t = x - i as f32;
        let mut o = [0f32; 3];
        for (k, w) in r.w.iter().enumerate() {
            if *w <= 0. { continue }
            let g = r.by[k] as usize * p.n + i;
            let (a, b) = (p.at[g], p.at[g + 1]);
            (0..3).for_each(|c| o[c] += w * (a[c] + (b[c] - a[c]) * t + off[k][c]));
        }
        o
    }

    /// How far a root stands from each of its guides' own, as those turned.
    fn off(&self, p: &Posed, r: &Root) -> [V3; 3] {
        std::array::from_fn(|k| {
            let g = r.by[k] as usize;
            let d = sub(r.at, self.guides[g * self.n]);
            let m = &p.turn[g];
            std::array::from_fn(|c| m[0][c] * d[0] + m[1][c] * d[1] + m[2][c] * d[2])
        })
    }

    /// What a strand has of its colour that others have not.
    pub fn tint(&self, i: u32) -> Tint { self.look.tint(self.seed, i, self.roots[i as usize].lock[1]).of(self.tones.get(i as usize).copied()) }

    /// How strands of a root's place go: those of short fur stray no further than they are long.
    fn own(&self, r: &Root) -> Style {
        let mut s = self.style;
        if self.varied {
            let k = (self.tie[r.by[0] as usize][2] / (s.long * self.cm)).min(1.);
            for x in [&mut s.wave[0], &mut s.curl[0], &mut s.loose, &mut s.frizz, &mut s.stray] { *x *= k }
        }
        s
    }

    /// How closely a lock of either size holds together, of what is usual: some are ropes, others fall open.
    fn held(&self, size: usize, i: u32) -> f32 { if self.style.is_scalp() { 0.62 + 0.68 * luck(self.seed, i, 18 + 3 * size as u32) } else { 1. } }

    /// How far round its curl a small lock is, of the middle of the band.
    pub(super) fn behind(&self, i: u32) -> f32 { std::f32::consts::TAU * self.style.band * (luck(self.seed, i, 16) - 0.5) }

    /// The middles of both sizes of lock: as their guides lead them, and as they then lie.
    fn lines(&self, p: &Posed) -> Lines {
        let s = &self.style;
        let share = |i: usize| i as f32 / (p.n - 1) as f32;
        let long = s.long * self.cm;
        let one = |r: &Root, i: usize| -> Lock {
            let s = &self.own(r);
            let off = self.off(p, r);
            let raw: Vec<V3> = (0..p.n).map(|k| self.led(p, r, &off, share(k))).collect();
            let i = i as u32;
            let g = r.by[0] as usize * p.n;
            let mut across = unit(cross(sub(raw[1], raw[0]), { let u = p.ground[g]; [u[0], u[1], u[2]] }));
            if len(across) < 0.5 { across = [1., 0., 0.] }
            let (mut out, mut coil) = (raw.clone(), Vec::with_capacity(p.n));
            coil.push([[0.; 3]; 3]);
            // Neighbours wave alike, more or less.
            let near = drift(mul(r.at, 1. / (2.6 * self.cm)), self.seed + 5);
            // Curls each go their own way round; waves drift from lock to lock, or what crosses at every turn is a mat.
            let phase = std::f32::consts::TAU * if s.curl[0] > 0. { near[0] * (1. - s.untidy * 0.6) + luck(self.seed, i, 11) * s.untidy } else { near[0] + luck(self.seed, i, 11) * s.untidy * 0.15 };
            // No two wave as far.
            let swell = 0.62 + 0.72 * luck(self.seed, i, 19);
            let (stand, side) = (chance(self.seed, i, 12) * 0.9 + 0.35, chance(self.seed, i, 13));
            let hand = if luck(self.seed, i, 14) < 0.5 { -1. } else { 1. };
            // Of curls some are corkscrews and some are wide: one of another is as much wider as it is longer.
            let own = if s.curl[0] > 0. { (1. + 0.75 * chance(self.seed, i, 15) * s.untidy).clamp(0.6, 1.7) } else { 1. + 0.35 * chance(self.seed, i, 15) * s.untidy.max(0.3) };
            let mut gone = 0.;
            for k in 1..p.n {
                let along = unit(sub(raw[(k + 1).min(p.n - 1)], raw[k - 1]));
                gone += len(sub(raw[k], raw[k - 1]));
                // Turned with the line, never about it.
                across = unit(sub(across, mul(along, dot(across, along))));
                let up = cross(across, along);
                let u = share(k);
                let begun = ease(gone / (3.2 * self.cm).min(long * 0.4));
                // Its own weight draws a long hair straight where it grows: it waves from beside the face on.
                let waved = if s.is_scalp() && s.long > 14. { ease((gone / self.cm - 1.) / (0.32 * s.long).min(14.)) } else { begun };
                let curled = if s.curls > 0. { ease((u - s.curls + 0.12) / 0.3) } else { begun };
                let mut d = [0f32; 3];
                let mut put = |x: f32, y: f32| d = add(d, add(mul(across, x * self.cm), mul(up, y * self.cm)));
                if s.wave[0] > 0. {
                    // One that waves closer goes less far, or it is folded and not waved.
                    let own = 1. + 0.65 * (own - 1.);
                    let a = std::f32::consts::TAU * gone / (s.wave[1] * self.cm * own) + phase;
                    let waved = waved * own.powi(2).min(1.2) * swell;
                    // A wave lies mostly in the hair's own sheet.
                    put(s.wave[0] * waved * a.sin(), s.wave[0] * 0.12 * waved * (a + 1.1).sin());
                }
                if s.curl[0] > 0. {
                    let a = hand * std::f32::consts::TAU * gone / (s.curl[1] * self.cm * own) + phase;
                    let wide = s.curl[0] * self.cm * curled * own * (1. + 0.15 * u) * (1. + 0.22 * (0.45 * a + 9. * phase).sin());
                    coil.push([mul(across, wide), mul(up, wide), [a, 0., 0.]]);
                }
                put(s.loose * side * ease(u * 1.6), s.loose * stand * ease(u * 2.2));
                out[k] = add(out[k], d);
            }
            Lock { raw, lie: out, coil }
        };
        let large: Vec<Lock> = self.locks[0].par_iter().enumerate().with_min_len(16).map(|(i, r)| one(r, i)).collect();
        let made: Vec<(Vec<V3>, Vec<V3>)> = self.locks[1].par_iter().enumerate().with_min_len(64).map(|(i, r)| {
            let off = self.off(p, r);
            let of = &large[r.lock[0] as usize];
            let raw: Vec<V3> = (0..p.n).map(|k| self.led(p, r, &off, share(k))).collect();
            // A curl is a band wound up: what is of it goes round behind one another, not all on one line.
            let (behind, wide, own) = (self.behind(i as u32), 1.08 - 0.34 * luck(self.seed, i as u32, 17), self.held(0, r.lock[0]));
            let lie = (0..p.n).map(|k| {
                let q = add(of.lie[k], mul(sub(raw[k], of.raw[k]), 1. - (s.gathered(0, share(k)) * own).min(0.985)));
                if s.curl[0] <= 0. { return q }
                // One that hangs in the face is only bent.
                let wide = if self.side[r.by[0] as usize] >= comb::WISP { 0.4 * wide } else { wide };
                let [x, y, a] = of.coil[k];
                let a = a[0] + behind;
                add(q, mul(add(mul(x, a.cos()), mul(y, a.sin())), wide))
            }).collect();
            (raw, lie)
        }).collect();
        let mut small: (Vec<V3>, Vec<V3>) = Default::default();
        for (a, b) in made { small.0.extend(a); small.1.extend(b) }
        Lines { raw: small.0, lie: small.1 }
    }

    /// One strand's points onto the end of `out`.
    fn strand(&self, p: &Posed, locks: &Lines, i: u32, out: &mut Vec<V3>) {
        let r = &self.roots[i as usize];
        let (s, cm) = (&self.own(r), self.cm);
        let off = self.off(p, r);
        let of = r.lock[1] as usize * p.n;
        let at = |v: &[V3], u: f32| {
            let x = u.clamp(0., 1.) * (p.n - 1) as f32;
            let k = (x as usize).min(p.n - 2);
            lerp(v[of + k], v[of + k + 1], x - k as f32)
        };
        let long = s.long * cm * r.long;
        // A hair's own small bends: two slow waves of its own each way, larger toward the tip.
        let f: [f32; 8] = std::array::from_fn(|k| luck(self.seed, i, 30 + k as u32));
        let much = s.frizz * cm;
        // One out of its lock goes wide, slowly.
        let wide = if r.loose { s.stray * cm * (0.3 + 0.7 * luck(self.seed, i, 44)) } else { 0. };
        let stands = if r.loose { (0.1 + 0.5 * luck(self.seed, i, 40)) * s.stray * cm } else { 0. };
        // One lock that hangs in the face is close, or its hairs are a net over the cheek.
        let alone = self.style.is_scalp() && self.side[r.by[0] as usize] >= comb::WISP && !matches!(s.comb, style::Comb::Rows);
        let held = if alone { if r.loose { 0.8 } else { 1.35 } } else if r.loose { 0.25 } else { self.held(1, r.lock[1]) };
        let roped = s.rope > 0.;
        let row: V3 = r.w.iter().enumerate().fold([0.; 3], |a, (k, w)| add(a, mul(self.tie[r.by[k] as usize], *w)));
        // Its own place across the rope it is in, and which of three it is of.
        let (turn0, deep, third) = (std::f32::consts::TAU * luck(self.seed, i, 41), luck(self.seed, i, 42).sqrt() * if r.loose { 1.25 } else { 1. }, (luck(self.seed, i, 43) * 3.).floor());
        let still = [[0f32; 3]; 3];
        let place = |u: f32| -> V3 {
            let raw = self.led(p, r, &off, u);
            let much = much * ease(u * 3.) * (0.4 + 0.6 * u);
            let mut q = if locks.lie.is_empty() { raw } else { add(at(&locks.lie, u), mul(sub(raw, at(&locks.raw, u)), 1. - (s.gathered(1, u) * held).min(0.985))) };
            let turn = |a: f32, b: f32| (std::f32::consts::TAU * (u * long / cm * (0.16 + 0.34 * a) + b)).sin();
            let x = u * (p.n - 1) as f32;
            let k = (x as usize).min(p.n - 2);
            let t = x - k as f32;
            let lies = |q: V3| {
                let (mut up, mut over, mut roof) = ([0f32; 3], 0., f32::MAX);
                for (j, w) in r.w.iter().enumerate() {
                    if *w <= 0. { continue }
                    let g = r.by[j] as usize * p.n + k;
                    let (a, b) = (p.ground[g], p.ground[g + 1]);
                    let v: [f32; 4] = std::array::from_fn(|c| mix(a[c], b[c], t));
                    (0..3).for_each(|c| up[c] += w * v[c]);
                    let high = dot(sub(q, lerp(p.at[g], p.at[g + 1], t)), [v[0], v[1], v[2]]);
                    over += w * (v[3] + high);
                    if *w > 0.12 { roof = roof.min(p.roof[g].min(p.roof[g + 1]) - high) }
                }
                (up, over, roof)
            };
            if roped {
                let gone = (u - row[0]) * row[2];
                let knot = matches!(s.comb, style::Comb::Knot(_));
                let into = if knot { ease((u - row[0]) * row[2] / (1.2 * cm) + 0.5) } else { ease(gone / ((1.6 * s.rope + 0.3) * cm)) };
                if into > 0. {
                    let mid = self.led(p, r, &still, u);
                    let e = 0.6 / (p.n - 1) as f32;
                    let along = unit(sub(self.led(p, r, &still, u + e), self.led(p, r, &still, u - e)));
                    let up = lies(mid).0;
                    let up = unit(sub(up, mul(along, dot(up, along))));
                    let across = cross(up, along);
                    let far = gone + row[1];
                    let left = (1. - u) * row[2];
                    let (x, y) = s.across(far / cm, left / cm, turn0, deep, third, drift([far / (1.1 * cm), r.by[0] as f32 * 3.7, 0.5], self.seed + 6));
                    let to = add(mid, add(mul(across, x * cm), mul(up, y * cm)));
                    q = lerp(q, to, into);
                }
            }
            let mut q = add(q, [much * (turn(f[0], f[1]) + 0.5 * turn(f[2] + 1., f[3])), much * (turn(f[4], f[5]) + 0.5 * turn(f[1] + 1., f[6])), much * (turn(f[6], f[7]) + 0.5 * turn(f[3] + 1., f[4]))]);
            if wide > 0. {
                let turn = |a: f32, b: f32| (std::f32::consts::TAU * (u * (long / cm / (16. + 14. * a)).max(0.25) + b)).sin() - (std::f32::consts::TAU * b).sin();
                let far = wide * ease(u * 1.6) * 0.7;
                q = add(q, [far * turn(f[0], f[4]), far * turn(f[1], f[5]), 0.6 * far * turn(f[2], f[6])]);
            }
            let (up, over, roof) = lies(q);
            if stands > 0. { q = add(q, mul(up, stands * ease(u * 2.))) }
            // Never into what is under it, nor through what lies on it.
            let least = 0.012 * cm * ease(u * 12.) * (0.5 + 1.5 * f[2]);
            if over < least { q = add(q, mul(up, (least - over).min(2. * cm))) }
            let room = 0.03 * cm;
            if roof < room && u > 0. { q = sub(q, mul(up, (room - roof).min(over.max(0.) * 0.9))) }
            q
        };
        let first = out.len();
        let end = r.long.min(1.);
        out.extend((0..p.n).map(|k| place(k as f32 / (p.n - 1) as f32 * end)));
        // Its root stays where it grows.
        out[first] = self.led(p, r, &off, 0.);
    }
}

/// A large lock's middle: by its guides alone, as it lies but for its curl, and that curl: across, up, and how far round.
struct Lock {
    raw: Vec<V3>,
    lie: Vec<V3>,
    coil: Vec<[V3; 3]>,
}

impl Groom {
    /// With each strand of the colour a paint has where it grows.
    pub fn painted(mut self, paint: Option<&crate::tex::Mat>, f: &Figure) -> Groom {
        self.tones = Vec::new();
        let Some(mat) = paint else { return self };
        let places: Vec<(V3, V3)> = self.roots.iter().map(|r| { let u = self.ground[r.by[0] as usize * self.n]; (r.at, [u[0], u[1], u[2]]) }).collect();
        self.tones = crate::tex::tone::at(mat, &f.mesh, 0, &places);
        let n = self.tones.len().max(1) as f32;
        self.look.color = std::array::from_fn(|k| self.tones.iter().map(|t| t[k]).sum::<f32>() / n);
        self
    }
}

/// The middles of the small locks, by their guides alone and as they lie.
struct Lines {
    raw: Vec<V3>,
    lie: Vec<V3>,
}

impl Figure {
    /// Its strands in a pose, each groom's own: about `share` of them.
    pub fn strands(&self, moves: Option<&[relay_mesh::math::Xf]>, of: usize) -> Vec<Strands> {
        self.grooms.iter().map(|g| g.strands(&g.posed(moves, g.points()), of)).collect()
    }
}

/// How far each shape of a figure's face carries places on its skin or close to it: by its morphs, then by place.
pub fn shifts(f: &Figure, at: &[V3]) -> Vec<Vec<V3>> {
    if f.morphs.is_empty() || at.is_empty() { return Vec::new() }
    let near = relay_mesh::bvh::Bvh::of(&f.mesh);
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let on: Vec<Option<([u32; 3], V3)>> = at.par_iter().map(|p| {
        let (_, q, t) = near.nearest(*p, f32::MAX)?;
        let t = tris[t as usize];
        let [a, b, c] = t.map(|v| f.mesh.positions[v as usize]);
        let n = cross(sub(b, a), sub(c, a));
        let all = dot(n, n).max(1e-24);
        let share = |x: V3, y: V3| dot(cross(sub(x, q), sub(y, q)), n) / all;
        let (u, v) = (share(b, c).clamp(0., 1.), share(c, a).clamp(0., 1.));
        Some((t, [u, v, (1. - u - v).max(0.)]))
    }).collect();
    f.morphs.iter().map(|m| {
        let mut far = vec![[0f32; 3]; f.mesh.positions.len()];
        for (v, d) in &m.moves { if let Some(x) = far.get_mut(*v as usize) { *x = *d } }
        on.iter().map(|o| o.map_or([0.; 3], |(t, w)| (0..3).fold([0.; 3], |a, k| add(a, mul(far[t[k] as usize], w[k]))))).collect()
    }).collect()
}
