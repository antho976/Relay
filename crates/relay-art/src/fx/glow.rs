//! Light that hangs in the air by itself, in shapes: lines and sparks, balls with something going on in them and on
//! them, and glowing mist. What a ray finds of it is worked out, not sampled, so it brings a picture no noise and is
//! as fine as the picture is, near or far.
//!
//! A line is a soft stroke: what a bell-shaped brush leaves that was drawn along it, so pieces of a bent line that
//! meet end to end are one line, with no knots where they join. All of it lights what is round it: what it gives is
//! put into a few boxes ([`Cast`]) that paths aim for, as they do for fire ([`crate::render::flame`]).

use super::noise::{step, Noise, Skin};
use crate::render::eye::Eye;
use crate::render::flame::{Flame, PARTS};
use crate::render::light::{Light, Odds};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use std::f32::consts::PI;
use std::sync::Arc;

/// A stroke of light, or a spark, which is one that may have no length: `c` is how bright its middle is to look at.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Line {
    pub at: [V3; 2],
    pub r: [f32; 2],
    pub c: [V3; 2],
    pub dot: bool,
    /// How much of what is behind it its middle hides. One that hides something is no light but a thing in it: its
    /// `c` is how much of the light there it gives back ([`Glows::lit`]).
    pub hides: f32,
}

impl Line {
    fn mix(&self, b: &Line, t: f32) -> Line {
        let m = |a: V3, b: V3| std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t);
        Line { at: [m(self.at[0], b.at[0]), m(self.at[1], b.at[1])], r: [self.r[0] + (b.r[0] - self.r[0]) * t, self.r[1] + (b.r[1] - self.r[1]) * t], c: [m(self.c[0], b.c[0]), m(self.c[1], b.c[1])], dot: self.dot, hides: self.hides + (b.hides - self.hides) * t }
    }
}

/// How a ray goes by a ball, measured from its middle in its own radius.
#[derive(Debug, Clone, Copy)]
pub struct Pass {
    pub o: V3,
    pub d: V3,
    /// Where on the ray it is nearest the middle, and how near that is.
    pub near: f32,
    pub off: f32,
    /// How far the ray goes before something solid is in its way.
    pub far: f32,
}

impl Pass {
    pub fn at(&self, t: f32) -> V3 {
        add(self.o, mul(self.d, t))
    }

    /// Where it goes in and out of a ball `r` as large.
    pub fn through(&self, r: f32) -> Option<[f32; 2]> {
        let h = r * r - self.off * self.off;
        (h > 0.).then(|| { let h = h.sqrt(); [self.near - h, self.near + h] })
    }

    /// How much of something at `t` is before what is solid, `soft` the depth it fades over.
    pub fn shows(&self, t: f32, soft: f32) -> f32 {
        if t <= 0. { 0. } else { step(0., soft, self.far - t) }
    }
}

/// What a ball shows a ray: light, and how much of what is behind it it hides.
pub type Paint = Arc<dyn Fn(&Pass) -> [f32; 4] + Send + Sync>;

/// What a ball's paint is made of, for the graphics card, which has the same two paints (gpu/wgsl/glow.wgsl): a change to
/// one is a change to the other, and `tests/gpu.rs` holds them to each other.
#[derive(Clone)]
pub struct Own {
    /// A shield; else an orb.
    pub shield: bool,
    pub ramp: [V3; 3],
    /// How wide a pixel is on it, how wild it is, how far it has boiled up, how many rims it has.
    pub px: f32,
    pub wild: f32,
    pub rise: f32,
    pub rims: u32,
    /// What all its light is times.
    pub by: f32,
    pub skins: Vec<Arc<Skin>>,
    pub noises: Vec<Arc<Noise>>,
    /// A flame or its smoke: then only its colours and this count.
    pub fire: Option<super::flame::Fire>,
    /// A shield's cells.
    pub cells: Option<Arc<Told>>,
    /// How often an orb's tongues have gone up, and how high they get.
    pub licks: [f32; 2],
    /// The coals under a flame, and what it does to what is near.
    pub bed: bool,
}

/// The cells of a shield as the card looks for them.
pub struct Told {
    /// The nearest three of each place of a square folded round it (`Skin::place`), `side` places a side.
    pub side: usize,
    pub near: Vec<[u32; 3]>,
    /// Each one's middle, and how much it lights up by itself.
    pub cells: Vec<[f32; 4]>,
}

#[derive(Clone)]
pub struct Ball {
    pub at: V3,
    /// How far it goes in a second.
    pub speed: V3,
    pub r: f32,
    /// How far out of it there is anything to see, in its radius.
    pub reach: f32,
    pub paint: Paint,
    /// The same for the graphics card; none when it has no way to paint it, and the processor draws the picture.
    pub own: Option<Own>,
    /// Where in it its light comes from, when that is not all over it.
    pub glows: Vec<V3>,
}

/// Glowing mist: how hot each place of a box is, and what heat looks like.
#[derive(Clone)]
pub struct Mist {
    pub lo: V3,
    pub step: f32,
    pub n: [usize; 3],
    pub heat: Vec<f32>,
    pub ramp: [V3; 3],
    /// How bright a metre of it is at its hottest.
    pub glow: f32,
}

/// One effect as it is in one picture: its lines at each of an odd number of moments.
#[derive(Clone, Default)]
pub struct Glow {
    pub lines: Vec<Vec<Line>>,
    pub balls: Vec<Ball>,
    pub mists: Vec<Mist>,
    /// Places that light what is near and are seen by other means, as a cloud's fire is: where, and how much each gives.
    pub fires: Vec<(V3, V3)>,
    /// What it does to the surfaces in it and round it.
    pub chars: Vec<super::char::Char>,
    /// How much of what it gives falls on what is round it: 1 as it is.
    pub cast: f32,
    /// How much whiter that is than what is seen of it (under nought: deeper in colour), and how near (metres) it grows no brighter any more.
    pub white: f32,
    pub soft: f32,
    /// Seconds from its first moment to its last.
    pub open: f32,
}

#[inline]
fn lum(c: V3) -> f32 {
    c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722
}

/// The error function (Abramowitz and Stegun 7.1.27).
#[inline]
pub(super) fn erf(x: f32) -> f32 {
    let a = x.abs().min(4.);
    let d = 1. + a * (0.278_393 + a * (0.230_389 + a * (0.000_972 + a * 0.078_108)));
    let d = d * d;
    (1. - 1. / (d * d)).copysign(x)
}

const ROOT_PI: f32 = 1.772_453_9;
/// How far from its middle a line is looked for, in its radius.
const REACH: f32 = 2.7;

/// What a ray sees of a line, how far off that is, and how much of what is behind it it hides.
#[inline]
fn stroke(l: &Line, o: V3, d: V3, far: f32) -> Option<(V3, f32, f32)> {
    let (va, vb) = (sub(l.at[0], o), sub(l.at[1], o));
    let (za, zb) = (dot(va, d), dot(vb, d));
    let (pa, e) = (sub(va, mul(d, za)), sub(sub(vb, va), mul(d, zb - za)));
    let l2 = dot(e, e);
    let s = if l2 > 1e-18 { -dot(pa, e) / l2 } else { 0.5 };
    let sc = s.clamp(0., 1.);
    let z = za + (zb - za) * sc;
    let r = l.r[0] + (l.r[1] - l.r[0]) * sc;
    if z <= 0. || z > far + r {
        return None;
    }
    let q = add(pa, mul(e, s));
    let side = dot(q, q);
    if side > r * r * REACH * REACH {
        return None;
    }
    let long = l2.sqrt();
    let k = if l.dot && long < r * 0.05 {
        let m = add(pa, mul(e, 0.5));
        (-dot(m, m) / (r * r)).exp()
    } else {
        let x = s * long;
        let part = 0.5 * (erf(x / r) - erf((x - long) / r));
        // A spark drawn out is as much fainter as it is longer; a line seen from its end is brighter.
        let k = if l.dot { r * ROOT_PI / long } else { let real = (l2 + (zb - za) * (zb - za)).sqrt(); real / long.max(real * 0.4) };
        part * k * (-side / (r * r)).exp()
    };
    // Soft where it goes into something, and right before the eye.
    let k = k * step(-r, r, far - z) * step(0., 6. * r, z);
    (k > 1e-5).then(|| (std::array::from_fn(|i| (l.c[0][i] + (l.c[1][i] - l.c[0][i]) * sc) * k), z, (l.hides * k).min(1.)))
}

/// A box in a tree of boxes: two more, the first right after it, or `many` lines from `from` on.
#[derive(Clone, Copy)]
struct Node {
    lo: V3,
    hi: V3,
    from: u32,
    many: u32,
}

#[derive(Default)]
struct Tree {
    nodes: Vec<Node>,
    order: Vec<u32>,
}

impl Tree {
    fn new(boxes: &[(V3, V3)]) -> Tree {
        let mut t = Tree { nodes: Vec::with_capacity(boxes.len()), order: (0..boxes.len() as u32).collect() };
        if !boxes.is_empty() {
            let mut order = std::mem::take(&mut t.order);
            t.split(boxes, &mut order, 0);
            t.order = order;
        }
        t
    }

    fn split(&mut self, boxes: &[(V3, V3)], some: &mut [u32], from: u32) {
        let all = |s: &[u32]| s.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |a, i| { let b = &boxes[*i as usize]; (std::array::from_fn(|k| a.0[k].min(b.0[k])), std::array::from_fn(|k| a.1[k].max(b.1[k]))) });
        let (lo, hi) = all(some);
        let me = self.nodes.len();
        self.nodes.push(Node { lo, hi, from, many: some.len() as u32 });
        if some.len() <= 4 {
            return;
        }
        let k = (0..3).max_by(|a, b| (hi[*a] - lo[*a]).total_cmp(&(hi[*b] - lo[*b]))).unwrap_or(0);
        let mid = |i: &u32| { let b = &boxes[*i as usize]; b.0[k] + b.1[k] };
        let half = some.len() / 2;
        some.select_nth_unstable_by(half, |a, b| mid(a).total_cmp(&mid(b)).then(a.cmp(b)));
        let (a, b) = some.split_at_mut(half);
        self.split(boxes, a, from);
        let second = self.nodes.len() as u32;
        self.split(boxes, b, from + half as u32);
        (self.nodes[me].from, self.nodes[me].many) = (second, 0);
    }

    #[inline]
    fn along(&self, o: V3, d: V3, far: f32, mut each: impl FnMut(u32)) {
        if self.nodes.is_empty() {
            return;
        }
        let per = d.map(|x| 1. / if x.abs() < 1e-12 { 1e-12f32.copysign(x) } else { x });
        let mut todo = [0u32; 48];
        let mut n = 1;
        while n > 0 {
            n -= 1;
            let i = todo[n] as usize;
            let b = &self.nodes[i];
            let (mut t0, mut t1) = (0f32, far);
            for k in 0..3 {
                let (x, y) = ((b.lo[k] - o[k]) * per[k], (b.hi[k] - o[k]) * per[k]);
                (t0, t1) = (t0.max(x.min(y)), t1.min(x.max(y)));
            }
            if t0 > t1 {
                continue;
            }
            if b.many > 0 {
                self.order[b.from as usize..(b.from + b.many) as usize].iter().for_each(|i| each(*i));
            } else {
                todo[n] = b.from;
                todo[n + 1] = i as u32 + 1;
                n += 2;
            }
        }
    }
}

/// What an effect gives, in boxes, for paths to aim at and to find by themselves.
struct Cast {
    /// Which of the picture's lights it is.
    light: usize,
    flame: Arc<Flame>,
    lo: V3,
    wide: f32,
    n: [usize; 3],
    burns: Vec<V3>,
}

impl Cast {
    /// What a path from `o` counts of it, `odds` those of each light there and `pdf` the chance it had to go this way.
    fn share(&self, o: V3, d: V3, far: f32, odds: &Odds, pdf: f32) -> (V3, f32) {
        let (mut t0, mut t1) = (0f32, far);
        for k in 0..3 {
            let per = 1. / if d[k].abs() < 1e-9 { 1e-9f32.copysign(d[k]) } else { d[k] };
            let (x, y) = ((self.lo[k] - o[k]) * per, (self.lo[k] + self.n[k] as f32 * self.wide - o[k]) * per);
            (t0, t1) = (t0.max(x.min(y)), t1.min(x.max(y)));
        }
        let mut out = [0f32; 3];
        if t1 <= t0 {
            return (out, 0.);
        }
        let picks: [f32; PARTS] = self.flame.picks(o);
        // From place to place along the ray.
        let p = add(o, mul(d, t0 + self.wide * 1e-4));
        let mut i: [i32; 3] = std::array::from_fn(|k| (((p[k] - self.lo[k]) / self.wide) as i32).clamp(0, self.n[k] as i32 - 1));
        let by = d.map(|x| if x >= 0. { 1 } else { -1 });
        let on = d.map(|x| self.wide / x.abs().max(1e-9));
        let mut next: V3 = std::array::from_fn(|k| { let edge = self.lo[k] + (i[k] + (d[k] >= 0.) as i32) as f32 * self.wide; if d[k].abs() < 1e-9 { f32::MAX } else { (edge - o[k]) / d[k] } });
        let mut t = t0;
        while t < t1 {
            let k = if next[0] < next[1] && next[0] < next[2] { 0 } else if next[1] < next[2] { 1 } else { 2 };
            let to = next[k].min(t1);
            let at = i[0] as usize + self.n[0] * (i[1] as usize + self.n[1] * i[2] as usize);
            let b = self.burns[at];
            if to > t && b != [0.; 3] {
                let m = (t + to) / 2.;
                let (a, c) = (odds[self.light] * self.flame.chance(&picks, add(o, mul(d, m))) * m * m, pdf / self.flame.deep);
                out = add(out, mul(b, self.flame.counts(m) * (to - t) * c * c / (a * a + c * c).max(1e-30)));
            }
            t = to;
            i[k] += by[k];
            next[k] += on[k];
            if i[k] < 0 || i[k] >= self.n[k] as i32 {
                break;
            }
        }
        (out, (t0 + t1) / 2.)
    }
}

/// How far off a ray's own way is for lines: from the middle of the lens, whatever part of it the ray came through.
pub type Pin = (V3, V3);

/// All that glows in a picture's air.
pub struct Glows {
    /// Every line at each moment, one moment after another.
    lines: Vec<Line>,
    many: usize,
    moments: usize,
    tree: Tree,
    /// Balls, and how far each goes while the lens is open.
    balls: Vec<(Ball, V3)>,
    mists: Vec<Mist>,
    casts: Vec<Cast>,
    pub(crate) chars: Vec<super::char::Char>,
    /// All of it is in here.
    lo: V3,
    hi: V3,
}

/// Of a cast its light, its flame, and its places: from where, how wide, how many and what each gives.
#[cfg(feature = "gpu")]
pub(crate) type Thrown<'a> = (usize, &'a Flame, V3, f32, [usize; 3], &'a [V3]);

/// All of it as it lies, for the graphics card.
#[cfg(feature = "gpu")]
pub(crate) struct Parts<'a> {
    pub lines: &'a [Line],
    pub many: usize,
    pub moments: usize,
    /// Each box of the tree over the lines: its ends, the second below it or its first line, and how many it holds.
    pub nodes: Vec<(V3, V3, u32, u32)>,
    pub order: &'a [u32],
    pub balls: &'a [(Ball, V3)],
    pub mists: &'a [Mist],
    pub casts: Vec<Thrown<'a>>,
    pub chars: &'a [super::char::Char],
    pub ends: [V3; 2],
}

/// How much of the light a metre's way through the air there lets through, by how far it is.
pub type Dim<'a> = &'a dyn Fn(f32) -> f32;

impl Glows {
    /// `across`: how many pixels wide the picture is. What it gives is put among the lights while there are fewer than `most`.
    pub fn new(all: Vec<Glow>, eye: &Eye, across: u32, lights: &mut Vec<Light>, most: usize) -> Glows {
        let moments = all.iter().map(|g| g.lines.len()).max().unwrap_or(1).max(1);
        let mut casts = Vec::new();
        for g in &all {
            for c in g.casts() {
                if lights.len() < most {
                    lights.push(Light::fire(c.flame.clone()));
                    casts.push(Cast { light: lights.len() - 1, ..c });
                }
            }
        }
        let mut lines: Vec<Vec<Line>> = vec![Vec::new(); moments];
        for g in all.iter().filter(|g| !g.lines.is_empty()) {
            for (k, l) in lines.iter_mut().enumerate() {
                l.extend(&g.lines[k.min(g.lines.len() - 1)]);
            }
        }
        // A line is no thinner than a pixel shows, and as wide as the lens throws it out of focus: as much fainter.
        // While it goes on it is drawn at so many moments, and each stands for all until the next.
        const TIMES: f32 = 16.;
        let many = lines[0].len();
        let made: Vec<Vec<Line>> = (0..moments).into_par_iter().map(|k| (0..many).map(|i| {
            let mut l = lines[k][i];
            let (a, b) = (&lines[k.saturating_sub(1)][i], &lines[(k + 1).min(moments - 1)][i]);
            let gone = if moments > 1 { (moments - 1) as f32 / TIMES / (((k + 1).min(moments - 1) - k.saturating_sub(1)) as f32) } else { 0. };
            let by: [V3; 2] = std::array::from_fn(|e| mul(sub(b.at[e], a.at[e]), gone));
            let way = sub(l.at[1], l.at[0]);
            for (e, by) in by.iter().enumerate() {
                let p = l.at[e];
                let px = eye.pixel(p, across) * 0.55;
                let out = if eye.flat { 0. } else { let z = dot(sub(eye.at, p), eye.back).max(1e-6); eye.lens * (z - eye.focus).abs() / eye.focus };
                let r = l.r[e].max(1e-9);
                // What goes sideways makes a line wider; a spark is drawn out instead.
                let aside = if l.dot { 0. } else { let u = if dot(way, way) > 0. { unit(way) } else { [0.; 3] }; len(sub(*by, mul(u, dot(*by, u)))) };
                let wide = (r * r + out * out * 0.5 + aside * aside * 0.3).sqrt().max(px);
                let k = if l.dot { (r / wide) * (r / wide) } else { r / wide };
                l.r[e] = wide;
                l.c[e] = mul(l.c[e], k);
                l.hides *= k.sqrt();
            }
            if l.dot {
                l.at = [sub(l.at[0], mul(by[0], 0.5)), add(l.at[1], mul(by[1], 0.5))];
            }
            l
        }).collect()).collect();
        let boxes: Vec<(V3, V3)> = (0..many).into_par_iter().map(|i| made.iter().flat_map(|m| [(m[i].at[0], m[i].r[0]), (m[i].at[1], m[i].r[1])]).fold(([f32::MAX; 3], [f32::MIN; 3]), |a, (p, r)| (std::array::from_fn(|k| a.0[k].min(p[k] - r * REACH)), std::array::from_fn(|k| a.1[k].max(p[k] + r * REACH))))).collect();
        let tree = Tree::new(&boxes);
        let mut out = Glows { lines: made.concat(), many, moments, tree, balls: Vec::new(), mists: Vec::new(), casts, chars: all.iter().flat_map(|g| g.chars.iter().cloned()).collect(), lo: [f32::MAX; 3], hi: [f32::MIN; 3] };
        if let Some(n) = out.tree.nodes.first() {
            (out.lo, out.hi) = (n.lo, n.hi);
        }
        for g in all {
            for b in g.balls {
                let by = mul(b.speed, g.open);
                let r = b.r * b.reach + len(by) / 2.;
                (0..3).for_each(|k| (out.lo[k], out.hi[k]) = (out.lo[k].min(b.at[k] - r), out.hi[k].max(b.at[k] + r)));
                out.balls.push((b, by));
            }
            for m in g.mists {
                (0..3).for_each(|k| (out.lo[k], out.hi[k]) = (out.lo[k].min(m.lo[k]), out.hi[k].max(m.lo[k] + m.n[k] as f32 * m.step)));
                out.mists.push(m);
            }
        }
        out
    }

    #[cfg(feature = "gpu")]
    pub(crate) fn parts(&self) -> Parts<'_> {
        Parts {
            lines: &self.lines, many: self.many, moments: self.moments, nodes: self.tree.nodes.iter().map(|n| (n.lo, n.hi, n.from, n.many)).collect(), order: &self.tree.order, balls: &self.balls, mists: &self.mists,
            casts: self.casts.iter().map(|c| (c.light, &*c.flame, c.lo, c.wide, c.n, &c.burns[..])).collect(), chars: &self.chars, ends: [self.lo, self.hi],
        }
    }

    pub fn is_empty(&self) -> bool {
        self.many == 0 && self.balls.is_empty() && self.mists.is_empty()
    }

    /// Which of its lines are things and no light, and where each is half way through the picture.
    pub(crate) fn unlit(&self) -> Vec<(usize, V3)> {
        let mid = self.moments / 2 * self.many;
        (0..self.many).filter(|i| self.lines[mid + i].hides > 0.).map(|i| { let l = &self.lines[mid + i]; (i, mul(add(l.at[0], l.at[1]), 0.5)) }).collect()
    }

    /// Lights what is a thing and no light, each by what gets to it half way through the picture.
    pub fn lit(&mut self, light: impl Fn(V3) -> V3 + Sync) {
        let some: Vec<(usize, V3)> = self.unlit().into_par_iter().map(|(i, p)| (i, light(p))).collect();
        for (i, l) in some {
            for k in 0..self.moments {
                self.lines[k * self.many + i].c.iter_mut().for_each(|c| (0..3).for_each(|j| c[j] *= l[j]));
            }
        }
    }

    pub fn moves(&self) -> bool {
        self.moments > 1 || self.balls.iter().any(|b| b.1 != [0.; 3])
    }

    pub fn bytes(&self) -> usize {
        self.lines.len() * std::mem::size_of::<Line>() + self.tree.nodes.len() * std::mem::size_of::<Node>() + self.mists.iter().map(|m| m.heat.len() * 4).sum::<usize>() + self.casts.iter().map(|c| c.burns.len() * 12 + c.flame.bytes()).sum::<usize>()
    }

    /// Where a ray is among all of it.
    fn within(&self, o: V3, d: V3, far: f32) -> Option<[f32; 2]> {
        let (mut a, mut b) = (0f32, far);
        for k in 0..3 {
            let per = 1. / if d[k].abs() < 1e-12 { 1e-12f32.copysign(d[k]) } else { d[k] };
            let (x, y) = ((self.lo[k] - o[k]) * per, (self.hi[k] - o[k]) * per);
            (a, b) = (a.max(x.min(y)), b.min(x.max(y)));
        }
        (b > a).then_some([a, b])
    }

    /// The light a ray finds on its way, and how much of what is behind gets through. `when` is its moment, 0 to 1.
    pub fn along(&self, o: V3, d: V3, far: f32, when: f32, pin: Option<Pin>, dim: Option<Dim>) -> (V3, f32) {
        let (mut light, mut lets) = ([0f32; 3], 1f32);
        // How far off what is solid is on the line from the middle of the lens.
        let (po, pd) = pin.unwrap_or((o, d));
        let pfar = if pin.is_some() && far < f32::MAX { dot(sub(add(o, mul(d, far)), po), pd) } else { far };
        let inside = self.within(o, d, far);
        if inside.is_none() && pin.is_none() {
            return (light, lets);
        }
        // What the air lets through is asked for at a few places, once.
        let dims: Option<([f32; 2], [f32; 9])> = dim.map(|f| { let [a, b] = inside.unwrap_or([0., far.min(1e6)]); ([a, b], std::array::from_fn(|i| f(a + (b - a) * i as f32 / 8.))) });
        let seen = |t: f32| dims.as_ref().map_or(1., |([a, b], v)| { let x = ((t - a) / (b - a).max(1e-9) * 8.).clamp(0., 7.999); let i = x as usize; v[i] + (v[i + 1] - v[i]) * (x - i as f32) });
        // Balls first: what is behind a thick one is hidden by it, lines too, half way.
        let mut hides: [(f32, f32); 8] = [(f32::MAX, 1.); 8];
        for (i, (b, by)) in self.balls.iter().enumerate() {
            let q = mul(sub(o, add(b.at, mul(*by, when - 0.5))), 1. / b.r);
            let near = -dot(q, d);
            let off = (dot(q, q) - near * near).max(0.).sqrt();
            if off >= b.reach || near < -b.reach || (near - b.reach) * b.r > far {
                continue;
            }
            let c = (b.paint)(&Pass { o: q, d, near, off, far: far / b.r });
            let k = seen(near.max(0.) * b.r);
            (0..3).for_each(|j| light[j] = light[j] * (1. - c[3]) + c[j] * k);
            lets *= 1. - c[3];
            if let Some(h) = hides.get_mut(i) {
                *h = (near * b.r, 1. - c[3]);
            }
        }
        for m in &self.mists {
            let l = m.along(o, d, far, &seen);
            light = add(light, mul(l, lets));
        }
        let steps = (self.moments - 1) as f32;
        let k = ((when * steps) as usize).min(self.moments.saturating_sub(2));
        let t = when * steps - k as f32;
        self.tree.along(po, pd, pfar, |i| {
            let a = &self.lines[k * self.many + i as usize];
            let now;
            let l = if self.moments > 1 { now = a.mix(&self.lines[(k + 1) * self.many + i as usize], t); &now } else { a };
            if let Some((c, z, h)) = stroke(l, po, pd, pfar) {
                let k = seen(z) * hides.iter().take(self.balls.len()).filter(|h| z > h.0).map(|h| h.1).product::<f32>();
                light = add(mul(light, 1. - h), mul(c, k));
                lets *= 1. - h;
            }
        });
        (light, lets)
    }

    /// What a path that aimed for the lights where it came from counts of it.
    pub fn share(&self, o: V3, d: V3, far: f32, odds: &Odds, pdf: f32, dim: Option<Dim>) -> V3 {
        let mut out = [0f32; 3];
        for c in &self.casts {
            let (l, at) = c.share(o, d, far, odds, pdf);
            if l != [0.; 3] {
                out = add(out, mul(l, dim.map_or(1., |f| f(at))));
            }
        }
        out
    }
}

impl Mist {
    #[inline]
    fn at(&self, p: V3) -> f32 {
        let q: V3 = std::array::from_fn(|k| (p[k] - self.lo[k]) / self.step - 0.5);
        if (0..3).any(|k| !(q[k] >= 0. && q[k] < self.n[k] as f32 - 1.)) {
            return 0.;
        }
        let i = q.map(|x| x as usize);
        let f: V3 = std::array::from_fn(|k| q[k] - i[k] as f32);
        let a = i[0] + self.n[0] * (i[1] + self.n[1] * i[2]);
        let v = &self.heat;
        let row = |o: usize| v[a + o] + (v[a + o + 1] - v[a + o]) * f[0];
        let face = |o: usize| { let (s, t) = (row(o), row(o + self.n[0])); s + (t - s) * f[1] };
        let (s, t) = (face(0), face(self.n[0] * self.n[1]));
        s + (t - s) * f[2]
    }

    /// What a metre of it gives where it is `h` hot.
    #[inline]
    fn gives(&self, h: f32) -> V3 {
        mul(heat(&self.ramp, h), self.glow)
    }

    fn along(&self, o: V3, d: V3, far: f32, seen: &dyn Fn(f32) -> f32) -> V3 {
        let (mut a, mut b) = (0f32, far);
        for k in 0..3 {
            let per = 1. / if d[k].abs() < 1e-12 { 1e-12f32.copysign(d[k]) } else { d[k] };
            let (x, y) = ((self.lo[k] - o[k]) * per, (self.lo[k] + self.n[k] as f32 * self.step - o[k]) * per);
            (a, b) = (a.max(x.min(y)), b.min(x.max(y)));
        }
        let mut out = [0f32; 3];
        if b <= a {
            return out;
        }
        let n = ((b - a) / self.step).ceil().max(1.);
        let go = (b - a) / n;
        for i in 0..n as usize {
            let t = a + (i as f32 + 0.5) * go;
            let h = self.at(add(o, mul(d, t)));
            if h > 1e-3 {
                out = add(out, mul(self.gives(h), go * seen(t)));
            }
        }
        out
    }
}

/// What heat looks like: the outer colour, dark, then the middle one as full as a screen has it at 0.5, then the
/// core's, brighter than a screen from 0.8 on.
#[inline]
pub fn heat(ramp: &[V3; 3], h: f32) -> V3 {
    let [core, mid, edge] = ramp;
    let h = h.clamp(0., 2.5);
    let (a, b) = (step(0.05, 0.5, h), step(0.55, 1.05, h));
    let (low, full, hot) = (h * 0.9, 0.35 + h * 1.35, 3.2 * h * h);
    std::array::from_fn(|k| { let c = edge[k] * low + (mid[k] * full - edge[k] * low) * a * (h * 2.).min(1.); c + (core[k] * hot - c) * b })
}

impl Glow {
    /// Places in it, and what each gives every way.
    fn gives(&self) -> Vec<(V3, V3)> {
        let mut some: Vec<(V3, V3)> = Vec::new();
        // What hides is a thing and gives nothing.
        for l in self.lines.get(self.lines.len() / 2).into_iter().flatten().filter(|l| l.hides <= 0.) {
            let long = len(sub(l.at[1], l.at[0]));
            let r = (l.r[0] + l.r[1]) / 2.;
            let c = mul(add(l.c[0], l.c[1]), 0.5);
            if l.dot {
                some.push((mul(add(l.at[0], l.at[1]), 0.5), mul(c, PI * r * r)));
            } else {
                let n = (long / (4. * r)).ceil().clamp(1., 8.) as usize;
                some.extend((0..n).map(|i| { let t = (i as f32 + 0.5) / n as f32; (add(l.at[0], mul(sub(l.at[1], l.at[0]), t)), mul(c, r * ROOT_PI * long / n as f32)) }));
            }
        }
        // Smoke and dust show light and give none.
        for b in self.balls.iter().filter(|b| !b.own.as_ref().is_some_and(|o| o.fire.as_ref().is_some_and(|f| f.smoke))) {
            // As bright as it is to look at from three sides, most of it from about its middle.
            const N: usize = 14;
            let mut all = [0f32; 3];
            for (a, u, v) in [([0., 1., 0.], [1., 0., 0.], [0., 0., 1.]), ([1., 0., 0.], [0., 1., 0.], [0., 0., 1.]), ([0., 0., 1.], [1., 0., 0.], [0., 1., 0.])] {
                for i in 0..N * N {
                    let [x, y] = [i % N, i / N].map(|k| ((k as f32 + 0.5) / N as f32 * 2. - 1.) * b.reach.min(1.3));
                    let off = x.hypot(y);
                    if off >= b.reach { continue }
                    let o: V3 = add(add(mul(u, x), mul(v, y)), mul(a, -4.));
                    let c = (b.paint)(&Pass { o, d: a, near: 4., off, far: f32::MAX });
                    (0..3).for_each(|k| all[k] += c[k]);
                }
            }
            let k = (2. * b.reach.min(1.3) * b.r).powi(2) / (3 * N * N) as f32;
            const M: usize = 400;
            if !b.glows.is_empty() {
                some.extend(b.glows.iter().map(|p| (*p, mul(all, k / b.glows.len() as f32))));
                continue;
            }
            let give = mul(all, k / M as f32);
            some.extend((0..M).map(|i| {
                let z = 1. - 2. * (i as f32 + 0.5) / M as f32;
                let (s, c) = (i as f32 * 2.399_963_2).sin_cos();
                let (w, r) = ((1. - z * z).sqrt(), b.r * 0.9 * ((i * 7 % M) as f32 / M as f32).sqrt());
                (add(b.at, [r * w * c, r * w * s, r * z]), give)
            }));
        }
        for m in &self.mists {
            let room = m.step.powi(3);
            for (i, h) in m.heat.iter().enumerate().filter(|(_, h)| **h > 0.02) {
                let q = [i % m.n[0], i / m.n[0] % m.n[1], i / (m.n[0] * m.n[1])];
                some.push((std::array::from_fn(|k| m.lo[k] + (q[k] as f32 + 0.5) * m.step), mul(m.gives(*h), room)));
            }
        }
        some.extend(&self.fires);
        some.retain(|s| lum(s.1) > 0. && s.0.iter().chain(&s.1).all(|x| x.is_finite()));
        some.iter_mut().for_each(|(_, c)| { let l = lum(*c); *c = c.map(|x| (x + (l - x) * self.white).max(0.)) });
        some
    }

    /// All it lights what is near with, every way: over the metres to a place squared, it is the light there.
    pub fn lights(&self) -> V3 {
        self.gives().iter().fold([0.; 3], |a, s| add(a, mul(s.1, self.cast)))
    }

    /// What it gives, put in boxes: one lot of them, or a few along something long and thin.
    fn casts(&self) -> Vec<Cast> {
        if self.cast <= 0. {
            return Vec::new();
        }
        let some = self.gives();
        let all: f64 = some.iter().map(|s| lum(s.1) as f64).sum();
        if all <= 0. {
            return Vec::new();
        }
        // The box most of it is in: a few sparks far off do not make it coarse.
        let ends = |k: usize| -> [f32; 2] {
            let mut v: Vec<(f32, f64)> = some.iter().map(|s| (s.0[k], lum(s.1) as f64)).collect();
            v.sort_by(|a, b| a.0.total_cmp(&b.0));
            let at = |share: f64| { let mut sum = 0.; v.iter().find(|p| { sum += p.1; sum >= all * share }).map_or(0., |p| p.0) };
            [at(0.004), at(0.996)]
        };
        let ends = [ends(0), ends(1), ends(2)];
        let size = ends.map(|e| (e[1] - e[0]).max(1e-4));
        let long = size[0].max(size[1]).max(size[2]);
        let wide = long / 22.;
        let n = size.map(|s| (s / wide).ceil().clamp(1., 24.) as usize + 4);
        let lo: V3 = std::array::from_fn(|k| (ends[k][0] + ends[k][1]) / 2. - n[k] as f32 * wide / 2.);
        let mut burns = vec![[0f32; 3]; n[0] * n[1] * n[2]];
        let k = self.cast / (wide * wide * wide);
        for (p, c) in &some {
            // Over the boxes round it, smoothly: what stands right in it would show each.
            let q: V3 = std::array::from_fn(|a| ((p[a] - lo[a]) / wide).clamp(1., n[a] as f32 - 1.001));
            let w: [[f32; 3]; 3] = q.map(|x| { let f = x.fract(); [(1. - f) * (1. - f) / 2., 0.75 - (f - 0.5) * (f - 0.5), f * f / 2.] });
            for j in 0..27 {
                let d = [j % 3, j / 3 % 3, j / 9];
                let i: [usize; 3] = std::array::from_fn(|a| q[a] as usize + d[a] - 1);
                let b = &mut burns[i[0] + n[0] * (i[1] + n[1] * i[2])];
                *b = add(*b, mul(*c, k * w[0][d[0]] * w[1][d[1]] * w[2][d[2]]));
            }
        }
        for step in [1, n[0], n[0] * n[1]] {
            let was = burns.clone();
            for i in step..burns.len() - step {
                burns[i] = add(mul(was[i], 0.5), mul(add(was[i - step], was[i + step]), 0.25));
            }
        }
        // What the flame leaves out no path may count either.
        Flame::new(lo, wide, n, &burns).map(|mut f| {
            f.soft = self.soft * self.soft;
            let picks = [1f32; PARTS];
            for (i, b) in burns.iter_mut().enumerate() {
                let q = [i % n[0], i / n[0] % n[1], i / (n[0] * n[1])];
                if f.chance(&picks, std::array::from_fn(|a| lo[a] + (q[a] as f32 + 0.5) * wide)) <= 0. { *b = [0.; 3] }
            }
            Cast { light: 0, flame: Arc::new(f), lo, wide, n, burns }
        }).into_iter().collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_stands_in_a_flame_is_lit_smoothly_and_not_as_a_lamp_would() {
        let glows: Vec<V3> = (0..120).map(|i| { let u = i as f32 * 0.618; [0.1 * u.fract(), 0.1 * (u * 7.3).fract(), 0.4 * (u * 3.1).fract()] }).collect();
        let ball = Ball { at: [0.05, 0.05, 0.2], speed: [0.; 3], r: 0.25, reach: 1., paint: Arc::new(|_| [2., 1., 0.2, 0.]), own: None, glows };
        let c = Glow { balls: vec![ball], cast: 30., white: 0.3, soft: 0.1, ..Default::default() }.casts().remove(0);
        let at = |i: usize| lum(c.burns[i]);
        let most = (0..c.burns.len()).map(at).fold(0., f32::max);
        // No box of it is much brighter than those beside it.
        let on = [1, c.n[0], c.n[0] * c.n[1]];
        for i in (on[2]..c.burns.len() - on[2]).filter(|i| at(*i) > 0.5 * most) {
            let beside = on.iter().map(|o| at(i - o) + at(i + o)).sum::<f32>() / 6.;
            assert!(beside > 0.55 * at(i), "{} beside {beside}", at(i));
        }
        assert!(c.flame.counts(0.02) < 0.1 && c.flame.counts(1.) > 0.98);
        let [r, _, b] = c.flame.glow;
        assert!(b > 0.2 * r && b < 0.5 * r, "{:?}", c.flame.glow);
    }
}
