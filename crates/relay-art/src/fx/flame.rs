//! A flame: of a candle, a lantern, a torch, a campfire, a brazier. It has no surface: a ray goes through it and
//! gathers what each place burns, so that it is brightest where most of it is looked through and fades to nothing at
//! its edge. A small one hangs still and is worked out: a clear blue foot, a dark place over the wick, the bright body,
//! and a tip that dims. A large one is tongues, bent and torn by air that rises through them, kept in boxes.
//!
//! What burns at some height left the wick a little earlier: its axis goes by where the wick was then, so a flame that
//! is carried trails behind and one in wind leans.

use super::bed::{bed, chars};
use super::glow::{erf, heat, Ball, Glow, Line, Own, Pass};
use super::noise::{luck, step, Noise};
use super::Now;
use rayon::prelude::*;
use relay_mesh::math::{add, len, mul, sub, V3};
use std::f32::consts::TAU;
use std::sync::Arc;

/// What a flame of one make is like, in its own height.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Like {
    pub name: &'static str,
    /// Metres high when it is not said.
    pub size: f32,
    /// Half as wide as this is what it stands on, and each tongue of it.
    pub base: f32,
    pub slim: f32,
    pub tongues: u32,
    /// How much the air tears it; one that is not torn at all is worked out as it is.
    pub churn: f32,
    pub blue: f32,
    /// How much its light goes up and down.
    pub flicker: f32,
    pub embers: f32,
    /// How much of its height is below the top of what it burns on: a wick stands in it, and it licks round a rag.
    pub sunk: f32,
    /// How much more it lights than it is drawn: one that stands before a wall would else be drawn on white.
    pub casts: f32,
    /// How bright it is drawn, all through its middle: more, and it is no yellow any more but pale.
    pub gives: f32,
}

pub const LIKES: &[Like] = &[
    Like { name: "candle", size: 0.035, base: 0., slim: 0.145, tongues: 1, churn: 0., blue: 0.4, flicker: 0.05, embers: 0., sunk: 0.17, casts: 40., gives: 2.1 },
    Like { name: "lantern", size: 0.045, base: 0., slim: 0.2, tongues: 1, churn: 0., blue: 0.4, flicker: 0.04, embers: 0., sunk: 0.15, casts: 40., gives: 2.1 },
    Like { name: "torch", size: 0.56, base: 0.13, slim: 0.125, tongues: 12, churn: 1., blue: 0.1, flicker: 0.16, embers: 0.35, sunk: 0.24, casts: 14., gives: 2.2 },
    Like { name: "campfire", size: 0.75, base: 0.3, slim: 0.088, tongues: 19, churn: 1., blue: 0.05, flicker: 0.14, embers: 1., sunk: 0.05, casts: 42., gives: 1.8 },
    Like { name: "brazier", size: 0.5, base: 0.42, slim: 0.13, tongues: 26, churn: 1., blue: 0.05, flicker: 0.12, embers: 0.7, sunk: 0.1, casts: 34., gives: 1.8 },
];

/// Its blue foot, whatever the flame's own colours are of: only fire has one.
const BLUE: V3 = [0.05, 0.2, 1.];
/// The colours of a fire that is torn: it is no white anywhere, but yellow, and red where it goes out.
pub const TORN: [V3; 3] = [[1., 0.62, 0.16], [1., 0.3, 0.03], [0.8, 0.06, 0.008]];

/// Seconds until what leaves the wick is at its tip.
pub fn climbs(size: f32) -> f32 {
    size / (1.2 * (9.8 * size).sqrt())
}

/// Something that burns: how deep in it a place is (1 in its middle, 0 at its edge, less outside), how far up, and
/// how much of a thread of fire there is.
pub type Deep = [f32; 3];

/// Its axis, by height: how far aside of the wick.
#[derive(Debug, Clone)]
pub struct Axis(pub [V3; 33]);

impl Axis {
    fn of(n: &Now, k: usize) -> Axis {
        let a = n.ask;
        let (h, here) = (a.size, &n.here[k]);
        let sway = Noise::new(a.seed ^ 0x51, n.phase(), n.times(if a.like.churn > 0. { 0.9 } else { 0.5 }));
        // A still one leans and straightens by itself, now and then; one that is torn does so all the time.
        let much = a.wild * if a.like.churn > 0. { 0.16 } else { 0.05 };
        Axis(std::array::from_fn(|i| {
            let v = i as f32 / 16.;
            let ago = climbs(h) * v.powf(0.7);
            let gone = if here.past.len() > 1 {
                let x = (ago / a.seconds * (here.past.len() - 1) as f32).min(here.past.len() as f32 - 1.001);
                let j = x as usize;
                let (p, q) = (here.past[j][0], here.past[j + 1][0]);
                sub(add(p, mul(sub(q, p), x - j as f32)), here.at[0])
            } else {
                [0.; 3]
            };
            let away = add(gone, mul(a.wind, ago));
            let w = mul(sway.push([v * 0.9 + 3.3, 0.5, 0.5]), much * v.powf(1.6));
            // What is blown along a flame no more than flattens it.
            [away[0] / h + w[0], away[1] / h + w[1], (away[2] / h).max(-0.6 * v)]
        }))
    }

    #[inline]
    fn at(&self, v: f32) -> V3 {
        let x = (v * 16.).clamp(0., 31.999);
        let i = x as usize;
        let (a, b) = (self.0[i], self.0[i + 1]);
        add(a, mul(sub(b, a), x - i as f32))
    }
}

/// How wide a still one is at a height, its widest a third up.
#[inline]
fn drop_(u: f32) -> f32 {
    let u = u.clamp(0., 1.);
    // x^.5 (1-x)^1, 1 where it is most.
    ((u + 0.012).min(1.)).sqrt() * (1. - u) * 2.598
}

/// And a tongue: gathered at its foot, broad above it, drawn out to its tip.
#[inline]
fn tongue(u: f32) -> f32 {
    (0.2 + 0.8 * step(-0.08, 0.3, u)) * (1. - u.clamp(0., 1.)).powf(0.85)
}

struct Tongue {
    at: [f32; 2],
    r: f32,
    h: f32,
    /// How high it begins: a foot that is one flat ring is no fire's.
    from: f32,
}

/// Boxes with how deep and how far up it is in each, in its own height, from its foot.
pub struct Boxes {
    pub lo: V3,
    pub wide: f32,
    pub n: [usize; 3],
    pub v: Vec<Deep>,
}

/// What a flame or its smoke is painted by, for the graphics card (`paint_flame` and `paint_smoke` in wgsl/glow.wgsl).
#[derive(Clone)]
pub struct Fire {
    pub smoke: bool,
    /// The box of it, its middle and how far round that it goes, in the flame's height from its foot.
    pub lo: V3,
    pub hi: V3,
    pub mid: V3,
    pub round: f32,
    /// How much a metre of it gives, or of smoke and of a torn one hides.
    pub much: f32,
    /// How wide it is; of a torn one, how bright just now.
    pub r: f32,
    pub blue: V3,
    pub much_blue: f32,
    pub axis: Axis,
    pub boxes: Option<Arc<Boxes>>,
}

/// What the card is told of one: all but the fire is an orb's.
fn told(ramp: [V3; 3], fire: Fire) -> Option<Own> {
    Some(Own { shield: false, ramp, px: 0., wild: 0., rise: 0., rims: 0, by: 1., skins: Vec::new(), noises: Vec::new(), fire: Some(fire), cells: None, licks: [0.; 2], bed: false })
}

impl Boxes {
    #[inline]
    fn at(&self, p: V3) -> Deep {
        let q: V3 = std::array::from_fn(|k| (p[k] - self.lo[k]) / self.wide - 0.5);
        if (0..3).any(|k| !(q[k] >= 0. && q[k] < self.n[k] as f32 - 1.)) {
            return [-1., 1., 0.];
        }
        let i = q.map(|x| x as usize);
        let f: V3 = std::array::from_fn(|k| q[k] - i[k] as f32);
        let a = i[0] + self.n[0] * (i[1] + self.n[1] * i[2]);
        let mix = |a: Deep, b: Deep, t: f32| -> Deep { std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t) };
        let row = |o: usize| mix(self.v[a + o], self.v[a + o + 1], f[0]);
        let face = |o: usize| mix(row(o), row(o + self.n[0]), f[1]);
        mix(face(0), face(self.n[0] * self.n[1]), f[2])
    }

    fn hi(&self) -> V3 {
        std::array::from_fn(|k| self.lo[k] + self.wide * self.n[k] as f32)
    }
}

/// Air that rises: two sizes of eddies in it, each a whole number of times round its noise in a loop.
struct Air {
    big: Noise,
    fine: Noise,
    up: [f32; 2],
}

/// How many eddies there are to its height.
const EDDIES: [f32; 2] = [3.4, 10.];
/// They are drawn out upward.
const DRAWN: f32 = 0.45;

impl Air {
    fn new(n: &Now, seed: u32) -> Air {
        let a = n.ask;
        let up = EDDIES.map(|f| {
            let cells = a.round * a.speed / climbs(a.size) * f * DRAWN;
            (cells / Noise::WRAP as f32).round().max(1.) * Noise::WRAP as f32 * n.phase()
        });
        Air { big: Noise::new(a.seed ^ seed, n.phase(), n.times(0.8)), fine: Noise::new(a.seed ^ seed ^ 0x3f3f, n.phase(), n.times(1.6)), up }
    }

    /// Where what is at a place would be if the air were still, a number of its own, and the threads that are drawn
    /// out in it.
    #[inline]
    fn still(&self, q: V3, much: f32) -> (V3, f32, f32) {
        let [f, g] = EDDIES;
        let a = self.big.push([q[0] * f, q[1] * f, q[2] * f * DRAWN - self.up[0]]);
        let p = [q[0] * g + a[0] * 0.8, q[1] * g + a[1] * 0.8, q[2] * g * DRAWN - self.up[1]];
        let b = self.fine.push(p);
        let w = [p[0] * 1.5 + b[0] * 0.5, p[1] * 1.5 + b[1] * 0.5, p[2] * 0.8];
        // Finer ones on them, as far as they show.
        let v = [w[0] * 2.3 + b[2] * 0.7 + 3.1, w[1] * 2.3 + b[0] * 0.7, w[2] * 1.7];
        let thread = (1. - (self.big.at(w) * 1.7 + self.big.at(v) * 0.55).powi(2)).max(0.);
        (std::array::from_fn(|k| q[k] + much * (a[k] * [0.3, 0.3, 0.16][k] + b[k] * [0.12, 0.12, 0.05][k])), b[1] + a[2], thread * thread)
    }
}

/// A torn one, in boxes no larger than show in the picture.
fn torn(n: &Now, axis: &Axis, tall: f32) -> Boxes {
    let a = n.ask;
    let like = &a.like;
    let phase = n.phase();
    let mut some: Vec<Tongue> = (0..((like.tongues as f32 * a.wide.max(0.4)).round() as u32).max(1)).map(|i| {
        let u = |k: u32| luck(a.seed ^ 0x666c, i, k);
        let many = like.tongues as f32 * a.wide.max(0.4);
        let far = ((i as f32 + 0.35) / many).sqrt();
        let (s, c) = (i as f32 * 2.399_963 + 0.5 * u(0)).sin_cos();
        // Each leaps up and sinks back in its own time, those in the middle highest.
        let beat = n.times(0.9 + 1.1 * u(1));
        let leap = (TAU * (phase * beat + u(2))).sin();
        let h = (1. - 0.45 * far * far) * (0.4 + 0.75 * u(3)) * (1. + 0.35 * leap * a.wild.min(1.5));
        Tongue { at: [c * far * like.base * a.wide, s * far * like.base * a.wide], r: like.slim * a.wide.sqrt() * (0.75 + 0.5 * u(4)), h, from: like.sunk * 0.3 + if like.sunk > 0.2 { 0.14 } else { 0.05 } * u(5) }
    }).collect();
    // All of them stand round one body of fire, which hides what burns in it.
    if !n.mid().bare {
        some.push(Tongue { at: [0.; 2], r: if like.sunk > 0.2 { (like.base + like.slim * 1.1) * a.wide } else { (like.base + like.slim) * 0.8 * a.wide }, h: 0.66, from: like.sunk * 0.6 });
    }
    let air = Air::new(n, 0x1177);
    let bare = n.mid().bare;
    let out = (like.base + like.slim) * a.wide + 0.2;
    let far = out;
    let mut lo = [-out, -out, -0.05f32];
    let mut hi = [out, out, tall];
    for (i, q) in axis.0.iter().enumerate().take(((tall * 16.) as usize).min(32) + 1) {
        (0..3).for_each(|k| { let on = if k < 2 { out * (1. - 0.45 * (i as f32 / 16.).min(1.)) } else { 0. }; lo[k] = lo[k].min(q[k] - on); hi[k] = hi[k].max(q[k] + on) });
    }
    let deep = |p: V3| -> Deep {
        // As high as it is along its axis, which may lie down in the wind.
        let mut up = p[2];
        for _ in 0..3 { up = p[2] - axis.at(up)[2] }
        let off = axis.at(up);
        let q = [p[0] - off[0], p[1] - off[1], up];
        // No air brings any of it so far aside.
        if q[0].hypot(q[1]) > far { return [-1., 1., 0.] }
        // The air has hardly got hold of it at its foot.
        let (q, own, thread) = air.still(q, like.churn * a.wild.sqrt() * (0.1 + 0.95 * (up - like.sunk * 1.2).clamp(0., 1.3).powf(0.8)));
        let mut deep = [-1f32, 1., thread];
        let near = 1. - 0.5 * q[2].clamp(0., 1.).powf(0.8);
        for s in &some {
            // With nothing under it, it is gathered to a round foot.
            let (from, drawn) = if bare { (0.12 * (s.at[0].hypot(s.at[1]) / like.base.max(1e-3)).powi(2), 0.2 + 0.8 * step(0., 0.36, q[2])) } else { (s.from, 0.4 + 0.6 * step(0., 0.2, q[2] - s.from)) };
            let u = (q[2] - from) / s.h;
            if !(-0.1..1.).contains(&u) { continue }
            let r = s.r * tongue(u) * drawn.sqrt();
            let near = if bare { near * drawn } else { near };
            let d = 1. - (q[0] - s.at[0] * near).hypot(q[1] - s.at[1] * near) / r.max(1e-4);
            // Where two meet they are one.
            let b = (0.5 + 0.5 * (d - deep[0]) / 0.07).clamp(0., 1.);
            deep = [deep[0] + (d - deep[0]) * b + 0.07 * b * (1. - b), deep[1] + (u - deep[1]) * b, thread];
        }
        // Eaten into from its sides, the more the higher: what is left between are licks that come away.
        let high = step(0.2, 0.95, deep[1]);
        deep[0] -= ((0.5 + own).max(0.) * (0.12 + 0.46 * high) + (0.8 - thread) * (0.15 + 0.51 * high)) * like.churn;
        deep
    };
    let fill = |lo: V3, hi: V3, wide: f32| -> Boxes {
        let n3: [usize; 3] = std::array::from_fn(|k| ((hi[k] - lo[k]) / wide).ceil() as usize + 1);
        let mut v = vec![[-1f32, 1., 0.]; n3[0] * n3[1] * n3[2]];
        v.par_chunks_mut(n3[0] * n3[1]).enumerate().for_each(|(k, layer)| layer.iter_mut().enumerate().for_each(|(i, out)| *out = deep([lo[0] + ((i % n3[0]) as f32 + 0.5) * wide, lo[1] + ((i / n3[0]) as f32 + 0.5) * wide, lo[2] + (k as f32 + 0.5) * wide])));
        // Its thinnest sheets are no thinner than a box, or they would show the boxes.
        for step in [1, n3[0], n3[0] * n3[1]] {
            let was: Vec<f32> = v.par_iter().map(|d| d[0]).collect();
            v.par_iter_mut().enumerate().for_each(|(i, d)| if i >= step && i + step < was.len() { d[0] = 0.5 * was[i] + 0.25 * (was[i - step] + was[i + step]) });
        }
        Boxes { lo, wide, n: n3, v }
    };
    let room = |lo: V3, hi: V3| (hi[0] - lo[0]) * (hi[1] - lo[1]) * (hi[2] - lo[2]);
    // Where any of it is, first: the boxes are for that and not for the air round it.
    let first = fill(lo, hi, (room(lo, hi) / 6e4).cbrt());
    let ends = first.v.iter().enumerate().filter(|(_, d)| d[0] > -0.35).fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), (i, _)| {
        let q = [i % first.n[0], i / first.n[0] % first.n[1], i / (first.n[0] * first.n[1])];
        (std::array::from_fn(|k| a[k].min(first.lo[k] + (q[k] as f32 - 1.) * first.wide)), std::array::from_fn(|k| b[k].max(first.lo[k] + (q[k] as f32 + 2.) * first.wide)))
    });
    if ends.0[0] < ends.1[0] {
        (lo, hi) = (std::array::from_fn(|k| lo[k].max(ends.0[k])), std::array::from_fn(|k| hi[k].min(ends.1[k])));
    }
    let px = n.pixel(add(n.mid().at[0], [0., 0., a.size * 0.5])) / a.size;
    // No finer than that shows; a film's cells are small.
    fill(lo, hi, (px * 1.6).clamp(1. / 240., 1. / 40.).max((room(lo, hi) / 5e6).cbrt()))
}

/// What a stretch of a torn one looks like, and how much of it there is to a metre: soot that glows and hides what is behind
/// it, so that one tongue is seen before another and all of them together are no brighter than one. `from`: how deep the
/// stretch begins; it ends at `d`. A sheet thinner than the stretch is found by how much of it lies between the two.
#[inline]
fn soot(ramp: &[V3; 3], from: f32, [d, u, thread]: Deep) -> ([f32; 3], f32) {
    if d.max(from) <= -0.05 {
        return ([0.; 3], 0.);
    }
    let mid = 0.5 * (d + from);
    let over = |at: f32, w: f32| { let (a, b) = ((from - at) / w, (d - at) / w); if (b - a).abs() < 0.05 { (-((mid - at) / w).powi(2)).exp() } else { 0.886_227 * (erf(b) - erf(a)) / (b - a) } };
    // It burns where the wood's gas meets the air: a skin of fire, folded, with threads of it close within.
    let (sheet, inner) = (over(0.1, 0.06), over(0.27, 0.11));
    let (full, heart) = (step(0., 0.3, mid), step(0.22, 0.55, mid));
    let close = thread * thread;
    let (low, foot) = (1. - step(0.2, 0.95, u), step(-0.04, 0.2, u));
    // Low down in its middle there is so much of it that nothing is seen through; its licks are thin.
    let much = (5. * sheet * (0.45 + 0.55 * close) + 9. * inner * close + full * (0.3 + 6. * close * close) + 80. * heart * low) * (0.3 + 0.7 * low) * foot;
    // Deep red where it is thin and goes out, orange in its body, white only in its heart near the fuel.
    let hot = 0.03 + (0.4 + 0.6 * foot) * (0.16 * full + 0.42 * close * full + 0.2 * heart) * (0.35 + 0.65 * low) + 0.42 * heart * low * foot * (0.35 + 0.65 * close);
    let (a, b) = (step(0.05, 0.4, hot), step(0.5, 1.12, hot));
    (std::array::from_fn(|k| { let c = 0.75 * ramp[2][k] + (2.1 * ramp[1][k] - 0.75 * ramp[2][k]) * a; c + (6. * ramp[0][k] - c) * b }), much)
}

/// What a place of it gives, how much, and how much it hides.
#[inline]
fn burns(ramp: &[V3; 3], blue: V3, much_blue: f32, [d, u, _]: Deep) -> ([f32; 3], f32) {
    if d <= -0.6 {
        return ([0.; 3], 0.);
    }
    let up = 1. - step(0.42, 1., u);
    let foot = 1. - step(0.02, 0.4, u);
    let mut out = [0f32; 3];
    let hides = {
        let s = (1. - d).max(0.);
        let in_ = (1. - s * s).max(0.);
        // Soot begins to glow higher in the middle than at the edge: over the wick it is dark.
        let lit = step(0.1, 0.46, u + 0.26 * s * s - 0.02);
        let k = in_ * in_.sqrt() * lit * (0.16 + 0.84 * up);
        let c = heat(ramp, 0.3 + 0.62 * in_.sqrt() * (0.12 + 0.88 * up));
        (0..3).for_each(|i| out[i] = c[i] * k * 1.25);
        0.55 * k + 0.12 * in_ * foot
    };
    // Round it the air is faintly lit.
    let veil = (-(d.min(0.) / 0.22).powi(2)).exp() * (1. - step(0.7, 1., u)) * step(-0.05, 0.12, u) * 0.05;
    let edge = (-((d - 0.1) / 0.13).powi(2)).exp() * foot * step(-0.04, 0.03, u) + 0.35 * step(0., 0.5, d) * (1. - step(0.03, 0.2, u));
    (0..3).for_each(|i| out[i] += ramp[2][i] * veil + blue[i] * edge * much_blue * 0.85);
    (out, hides)
}

/// How blue a place of a torn one is: only its rim, at its foot.
#[inline]
fn foot_([d, u, _]: Deep) -> f32 {
    (-((d - 0.1) / 0.13).powi(2)).exp() * (1. - step(0.02, 0.4, u)) * step(-0.04, 0.03, u) * 0.85
}

/// Its axis and, of a torn one, its boxes.
fn shape(n: &Now) -> (Axis, Option<Arc<Boxes>>) {
    let axis = Axis::of(n, n.here.len() / 2);
    let boxes = (n.ask.like.churn > 0.).then(|| Arc::new(torn(n, &axis, 1.35)));
    (axis, boxes)
}

/// What of it burns, its foot blue as `blue`, and where its foot is.
fn burning(n: &Now, (axis, boxes): &(Axis, Option<Arc<Boxes>>), blue: V3) -> (Ball, V3) {
    let a = n.ask;
    let (h, like) = (a.size, a.like);
    let is_torn = like.churn > 0.;
    let ramp = seen(n);
    let foot = sub(n.mid().at[0], [0., 0., h * if n.mid().bare { 0.05 } else { like.sunk }]);
    // All of it, in its own height from its foot.
    let r = like.slim * a.wide;
    let (lo, hi) = match boxes {
        Some(b) => (b.lo, b.hi()),
        None => (0..=16).fold(([-r * 1.6, -r * 1.6, -0.06f32], [r * 1.6, r * 1.6, 1.02f32]), |(lo, hi), i| { let q = axis.0[i]; (std::array::from_fn(|k| lo[k].min(q[k] - if k < 2 { r * 1.6 } else { 0. })), std::array::from_fn(|k| hi[k].max(q[k] + if k < 2 { r * 1.6 } else { 0. }))) }),
    };
    let mid = mul(add(lo, hi), 0.5);
    let round = len(sub(hi, mid));
    // It is never quite as bright as a moment ago, all together.
    let beat = |k: f32, s: f32| (TAU * (n.phase() * n.times(k) + s)).sin();
    let now = 1. + like.flicker * a.wild * (0.5 * beat(2.3, 0.1) + 0.35 * beat(5.1, 0.4) + 0.3 * beat(8.3, 0.7) * beat(0.7, 0.2));
    // As bright, the thicker it is: a metre of it gives as much less.
    let gain = now * like.gives / if is_torn { like.slim + like.base * 0.7 } else { like.slim } / a.wide;
    // What is torn hides as it shines, and is as bright however thick; only its foot is seen through.
    let (much, r, much_blue) = if is_torn { ((0.3 / like.base.max(0.05)).clamp(1., 2.5).sqrt() / a.wide.sqrt(), now, like.blue * gain) } else { (gain, r, like.blue) };
    let glows = lights(boxes.as_deref(), axis, |p| add(foot, mul(p, h)));
    let (own, held) = (axis.clone(), boxes.clone());
    let made_of = told(ramp, Fire { smoke: false, lo, hi, mid, round, much, r, blue, much_blue, axis: axis.clone(), boxes: boxes.clone() });
    let paint = move |p: &Pass| -> [f32; 4] {
        let o = add(mul(p.o, round), mid);
        let (mut t0, mut t1) = (0f32, p.far * round);
        for k in 0..3 {
            let per = 1. / if p.d[k].abs() < 1e-9 { 1e-9f32.copysign(p.d[k]) } else { p.d[k] };
            let (x, y) = ((lo[k] - o[k]) * per, (hi[k] - o[k]) * per);
            (t0, t1) = (t0.max(x.min(y)), t1.min(x.max(y)));
        }
        if t1 <= t0 {
            return [0.; 4];
        }
        let steps = if let Some(b) = &held { ((t1 - t0) / (b.wide * 0.6)).clamp(8., 220.) } else { ((t1 - t0) / (r * 0.05)).clamp(8., 90.) }.ceil();
        let go = (t1 - t0) / steps;
        let (mut out, mut lets) = ([0f32; 3], 1f32);
        let mut was = -1f32;
        for i in 0..steps as usize {
            let t = t0 + (i as f32 + 0.5) * go;
            let q = add(o, mul(p.d, t));
            let deep = match &held {
                Some(b) => b.at(q),
                None if q[2] < 0. => continue,
                None => {
                    let up = q[2] - own.at(q[2])[2];
                    let c = own.at(up);
                    if up > 1. { continue }
                    [1. - (q[0] - c[0]).hypot(q[1] - c[1]) / (r * drop_(up)).max(r * 0.02), up, 0.]
                }
            };
            // Soft against what it touches.
            let soft = step(0., 0.05, p.far * round - t);
            if held.is_some() {
                let (c, by) = soot(&ramp, was, deep);
                was = deep[0];
                let kept = (-by * much * go * soft).exp();
                let b = foot_(deep) * much_blue * go * soft * lets;
                (0..3).for_each(|j| out[j] += c[j] * r * lets * (1. - kept) + blue[j] * b);
                lets *= kept;
                if lets < 0.01 { break }
                continue
            }
            let (c, hides) = burns(&ramp, blue, much_blue, deep);
            let k = go * much * lets * soft;
            (0..3).for_each(|j| out[j] += c[j] * k);
            lets *= (-hides * go * much * 0.4).exp();
            if lets < 0.02 { break }
        }
        [out[0], out[1], out[2], 1. - lets]
    };
    (Ball { at: add(foot, mul(mid, h)), speed: n.speed(0), r: round * h, reach: 1., paint: Arc::new(paint), own: made_of, glows }, foot)
}

/// Its colours as they have to be to look right on what it is shown on.
fn seen(n: &Now) -> [V3; 3] {
    if n.film && n.ask.fiery && n.ask.like.churn > 0. { [[1., 0.4, 0.025], [1., 0.14, 0.], [0.8, 0.012, 0.]] } else { n.ask.ramp }
}

pub fn flame(n: &Now) -> Glow {
    let a = n.ask;
    let shape = shape(n);
    let (ball, foot) = burning(n, &shape, if a.fiery { BLUE } else { mul(a.ramp[2], 1.3) });
    // What it lights it lights as if it were many times as bright as it is shown, a screen has no more; a still one whiter,
    // and one of wood deeper in colour, for what is blue at its foot is seen and lights nothing. Logs in
    // it are not lit so, and are seen dark before it.
    let mut g = Glow { balls: vec![ball], white: if !a.fiery { 0.1 } else if a.like.churn > 0. { -0.1 } else { 0.3 }, soft: a.size * 0.28, ..Default::default() };
    // What is farther off is painted first.
    if let Some(b) = bed(n, foot, seen(n)) {
        g.balls.insert(0, b);
    }
    g.chars.extend(chars(n, foot, seen(n)));
    if a.smoke > 0. {
        g.balls.push(smoke(n, &shape.0, foot));
    }
    for k in 0..n.here.len() {
        let mut lines = Vec::new();
        embers(n, k, &mut lines);
        g.lines.push(lines);
    }
    g
}

/// Where most of its light comes from.
fn lights(boxes: Option<&Boxes>, axis: &Axis, place: impl Fn(V3) -> V3) -> Vec<V3> {
    match boxes {
        Some(b) => {
            let hot: Vec<usize> = (0..b.v.len()).filter(|i| b.v[*i][0] > 0.25 && b.v[*i][1] < 0.8).collect();
            let by = (hot.len() / 400).max(1);
            hot.iter().step_by(by).map(|i| place(std::array::from_fn(|k| b.lo[k] + ([i % b.n[0], i / b.n[0] % b.n[1], i / (b.n[0] * b.n[1])][k] as f32 + 0.5) * b.wide))).collect()
        }
        None => (0..24).map(|i| { let v = 0.25 + 0.5 * i as f32 / 23.; place(add(axis.at(v), [0., 0., v])) }).collect(),
    }
}

/// How high its smoke goes, in its height.
const HIGH: f32 = 4.;

/// Smoke off its tip: a thread that the air soon folds, or billows off a large one. It hides what is behind it.
fn smoke(n: &Now, axis: &Axis, foot: V3) -> Ball {
    let a = n.ask;
    let (h, like) = (a.size, a.like);
    let still = like.churn == 0.;
    let air = Air::new(n, 0x2299);
    let out = if still { 0.75 } else { 0.85 + like.base };
    // It goes on as its tip went.
    let lean = |z: f32| { let v = z.min(2.); let p = axis.at(v); let more = sub(axis.0[32], axis.0[24]); add(p, mul(more, (z - v) * 2.)) };
    let (mut lo, mut hi) = ([-out, -out, 0.6f32], [out, out, HIGH]);
    for i in 0..=8 {
        let q = lean(HIGH * i as f32 / 8.);
        (0..2).for_each(|k| { lo[k] = lo[k].min(q[k] - out * 0.7); hi[k] = hi[k].max(q[k] + out * 0.7) });
    }
    let wide = ((hi[0] - lo[0]) * (hi[1] - lo[1]) * (hi[2] - lo[2]) / 1.6e6).cbrt();
    let n3: [usize; 3] = std::array::from_fn(|k| ((hi[k] - lo[k]) / wide).ceil() as usize + 1);
    let mut v = vec![[0f32; 3]; n3[0] * n3[1] * n3[2]];
    v.par_chunks_mut(n3[0] * n3[1]).enumerate().for_each(|(k, layer)| {
        let z = lo[2] + (k as f32 + 0.5) * wide;
        let off = lean(z);
        // A thread is straight to begin with.
        let gone = step(if still { 1.5 } else { 0.7 }, HIGH * 0.9, z);
        let r = if still { 0.05 + 0.2 * gone } else { (like.slim + like.base * 0.5) * (0.5 + 1.4 * gone) };
        let on = step(0.65, if still { 1.3 } else { 2. }, z) * (1. - step(0.4, 1., (z - 1.) / (HIGH - 1.)));
        for (i, out) in layer.iter_mut().enumerate() {
            let p = [lo[0] + ((i % n3[0]) as f32 + 0.5) * wide - off[0], lo[1] + ((i / n3[0]) as f32 + 0.5) * wide - off[1], z];
            let (q, own, _) = air.still(p, a.wild.sqrt() * if still { 1.1 * gone } else { 0.7 + 0.5 * gone });
            let s = q[0].hypot(q[1]) / r;
            let thick = (-s * s).exp() * on * (0.35 + 0.65 * step(-0.5, 0.7, own));
            *out = [thick / (1. + if still { 3. } else { 1.2 } * gone), z, 0.];
        }
    });
    let (much, warm) = (a.smoke * if still { 9. } else { 5. / (like.slim + like.base) }, a.ramp[1]);
    veiled(foot, h, n.speed(0), [[0.11; 3], warm], much, Boxes { lo, wide, n: n3, v })
}

/// Smoke or dust that lies in boxes, in heights of `h` from its foot: how thick it is at a place, and how high over a fire,
/// which says how much of the light of a fire gets to it: `lit` is what it shows without and what with that. `much`: what a height of it hides.
pub(super) fn veiled(foot: V3, h: f32, speed: V3, lit: [V3; 2], much: f32, boxes: Boxes) -> Ball {
    let (lo, hi, wide) = (boxes.lo, boxes.hi(), boxes.wide);
    let b = Arc::new(boxes);
    let mid = mul(add(lo, hi), 0.5);
    let round = len(sub(hi, mid));
    let made_of = told([lit[0], lit[1], [0.; 3]], Fire { smoke: true, lo, hi, mid, round, much, r: 0., blue: [0.; 3], much_blue: 0., axis: Axis([[0.; 3]; 33]), boxes: Some(b.clone()) });
    let paint = move |p: &Pass| -> [f32; 4] {
        let o = add(mul(p.o, round), mid);
        let (mut t0, mut t1) = (0f32, p.far * round);
        for k in 0..3 {
            let per = 1. / if p.d[k].abs() < 1e-9 { 1e-9f32.copysign(p.d[k]) } else { p.d[k] };
            let (x, y) = ((lo[k] - o[k]) * per, (hi[k] - o[k]) * per);
            (t0, t1) = (t0.max(x.min(y)), t1.min(x.max(y)));
        }
        if t1 <= t0 {
            return [0.; 4];
        }
        let steps = ((t1 - t0) / wide).clamp(4., 90.).ceil();
        let go = (t1 - t0) / steps;
        let (mut out, mut lets) = ([0f32; 3], 1f32);
        for i in 0..steps as usize {
            let [thick, z, _] = b.at(add(o, mul(p.d, t0 + (i as f32 + 0.5) * go)));
            if thick <= 1e-3 { continue }
            let kept = (-thick * much * go).exp();
            // Lit from below by what it comes from.
            let near = 0.5 / (1. + (z - 0.7).max(0.).powi(2) * 3.);
            (0..3).for_each(|j| out[j] += (lit[0][j] + lit[1][j] * near) * lets * (1. - kept));
            lets *= kept;
        }
        [out[0], out[1], out[2], 1. - lets]
    };
    Ball { at: add(foot, mul(mid, h)), speed, r: round * h, reach: 1., paint: Arc::new(paint), own: made_of, glows: vec![] }
}

/// What it throws up: bits that glow, sway and go out.
fn embers(n: &Now, k: usize, out: &mut Vec<Line>) {
    let a = n.ask;
    let (h, like, off) = (a.size, a.like, n.off(k));
    let seed = a.seed ^ 0x656d;
    let air = Noise::new(seed, 0., 1.);
    let foot = n.here[k].at[0];
    for i in 0..(80. * like.embers * a.sparks).round() as u32 {
        let u = |k: u32| luck(seed, i, k);
        // So many times in a loop; each time another way.
        let lives = n.times(0.35 + 0.5 * u(0));
        let life = n.phase() * lives + u(1);
        let age = life.fract() + off / a.round * lives;
        let own = i * 64 + life.floor() as u32 % lives as u32;
        let w = |k: u32| luck(seed ^ 0x77, own, k);
        if !(0. ..1.).contains(&age) {
            out.push(Line { at: [foot; 2], r: [h * 1e-3; 2], c: [[0.; 3]; 2], dot: true, hides: 0. });
            continue;
        }
        let (s, c) = (TAU * w(0)).sin_cos();
        let from = (like.base + like.slim * 0.6) * a.wide * w(1).sqrt();
        let high = 1.1 + 2.2 * w(2) * w(2);
        let at = |age: f32| -> V3 {
            let z = 0.15 + high * (1. - (1. - age).powf(1.6));
            let g = air.push([s * 3. + w(3) * 9., c * 3. + z * 1.3, z * 0.9 + w(4) * 9.]);
            let in_ = from * (1. - 0.6 * step(0., 0.8, z));
            let ago = climbs(h) * z.min(1.5);
            [c * in_ + g[0] * 0.42 * z + a.wind[0] * ago / h, s * in_ + g[1] * 0.42 * z + a.wind[1] * ago / h, z]
        };
        let (p, q) = (at(age), at((age - 0.006 * (1. + 2. * u(5))).max(0.)));
        let gone = sub(q, p);
        let q = add(p, mul(gone, (0.035 / len(gone).max(1e-6)).min(1.)));
        let big = h.powf(0.35) * 0.0011 * (0.5 + 1.1 * w(6).powi(2));
        let k = step(0., 0.05, age) * (1. - age).powf(0.8) * (0.55 + 0.45 * (TAU * (age * 9. * w(7) + w(8))).sin());
        let c = mul(heat(&a.ramp, 0.45 + 0.5 * (1. - age) * w(9)), 3.4 * k);
        out.push(Line { at: [add(foot, mul(p, h)), add(foot, mul(q, h))], r: [big, big * 0.7], c: [c, mul(c, 0.3)], dot: len(sub(p, q)) < 0.004, hides: 0. });
    }
}

/// Pictures of it for a game, one after another till it is as it was: so many across and down, of so many pixels.
pub const FILM: (usize, usize) = (8, 256);

/// What one picture of the film shows, in its height: how wide, how high, and how much of that is below its place.
pub fn card(like: &Like, wide: f32) -> [f32; 3] {
    if like.churn > 0. { [2. * ((like.base + like.slim) * wide + 0.16), 1.38, like.sunk + 0.03] } else { [like.slim * wide * 3.4, 1.12, like.sunk + 0.03] }
}

/// The film: how much core, main and edge there is in each place, and how blue it is.
pub fn film(ask: &super::FxAsk, eye: &crate::render::eye::Eye, light: impl Fn(usize, f32) -> u8 + Sync) -> Vec<u8> {
    let (side, px) = FILM;
    let mut out = vec![0u8; (side * px).pow(2) * 4];
    let [w, h, low] = card(&ask.like, ask.wide);
    let eye = crate::render::eye::Eye { half: [w * ask.size / 2.; 2], ..*eye };
    let dim = super::FxAsk { ramp: [[0.; 3]; 3], ..ask.clone() };
    for i in 0..side * side {
        let time = ask.round * i as f32 / (side * side) as f32;
        let now = |ask| Now { ask, time, open: 0., here: vec![super::Here { at: vec![[0.; 3]], past: Vec::new(), bare: false }], body: Vec::new(), eye: &eye, across: px as u32 / 2, exposure: 1., film: false };
        let shape = shape(&now(ask));
        let (ball, foot) = burning(&now(ask), &shape, [0.; 3]);
        let (blue, _) = burning(&now(&dim), &shape, [1., 0., 0.]);
        let size = ask.size;
        let rows: Vec<Vec<u8>> = (0..px).into_par_iter().map(|y| (0..px).flat_map(|x| {
            let at = [((x as f32 + 0.5) / px as f32 - 0.5) * w, -9., (1. - (y as f32 + 0.5) / px as f32) * h - (low - ask.like.sunk)];
            let see = |b: &Ball| {
                let o = mul(sub(add(foot, mul(at, size)), b.at), 1. / b.r);
                let off = o[0].hypot(o[2]);
                if off >= 1. { [0.; 4] } else { (b.paint)(&Pass { o, d: [0., 1., 0.], near: -o[1], off, far: f32::MAX }) }
            };
            let (c, b) = (see(&ball), see(&blue));
            [light(0, c[0]), light(1, c[1]), light(2, c[2]), light(3, b[0])]
        }).collect()).collect();
        for (y, row) in rows.iter().enumerate() {
            let to = ((i / side * px + y) * side * px + i % side * px) * 4;
            out[to..to + px * 4].copy_from_slice(row);
        }
    }
    out
}
