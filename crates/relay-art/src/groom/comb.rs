//! The guides: from a root, step by step, the way a hair of its kind goes. It leaves the skin as it
//! grew, is combed along the head while it lies on it, and then falls, or goes with the wind; on its
//! way it rests on whatever is under it and stays below what presses on it.

use super::head::{Head, Seed};
use super::land::{Land, Under, FAR};
use super::style::{Comb, Knot, Style};
use super::{chance, drift, ease, luck, mix, GroomRecipe};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// One hair that others go by.
#[derive(Debug, Clone, Default)]
pub struct Guide {
    pub at: Vec<V3>,
    pub ground: Vec<[f32; 4]>,
    pub roof: Vec<f32>,
    /// Strands go only by guides of one group: a side of the parting, a row, a tail.
    pub group: u32,
    /// The share of its length at which it is gathered, and how far along its row it starts, metres.
    pub tie: f32,
    pub row: f32,
}

/// All that is asked while hair is combed.
pub struct Combing<'a> {
    pub r: &'a GroomRecipe,
    pub s: Style,
    pub head: &'a Head,
    pub land: &'a Land,
    /// The head's centimetre.
    pub cm: f32,
    /// What it is drawn together at, a place each.
    pub ties: Vec<Tie>,
    /// The way hair falls, a unit, and how hard the wind that moves it blows, 1 as strong as its weight.
    pub fall: V3,
    pub gust: f32,
}

/// Where hair is drawn together, and the line it goes on by.
pub struct Tie {
    pub at: V3,
    pub out: V3,
    pub line: Vec<V3>,
    /// A way across it at each of its points, turned with it.
    pub up: Vec<V3>,
}

/// A lock that hangs in the face goes by its own guide alone: so many groups on from its side's.
pub const WISP: u32 = 1000;
/// Rows of close braids lie this far round the head from each other, radians.
pub const ROW: f32 = 0.21;
/// The height of the line they go round.
const AXIS: f32 = -1.5;

fn flat(v: V3, n: V3) -> V3 { sub(v, mul(n, dot(v, n))) }

/// How far round the line from front to back a place is, by which its row is told.
pub fn round(l: V3) -> f32 { l[0].atan2(l[2] - AXIS) }

/// Where the parting is at a place along the head.
pub fn parted(s: &Style, l: V3) -> f32 {
    // It wanders a little, and ends at the crown.
    s.part * (1. - 0.25 * ease((l[1] + 6.) / 10.)) + 0.10 * (l[1] * 1.9).sin()
}

impl<'a> Combing<'a> {
    pub fn new(r: &'a GroomRecipe, s: Style, head: &'a Head, land: &'a Land) -> Combing<'a> {
        let cm = head.size;
        // Ten metres a second hold hair out level.
        let w = r.wind.map(|x| x as f32);
        let gust = len(w) / 7.;
        let fall = if r.float { if gust > 0. { unit(add(w, [0., 0., -0.08 * len(w)])) } else { [0., 0.45, -1.] } } else { unit(add([0., 0., -1.], mul(w, (gust / 7. / 1.4).min(3.)))) };
        let mut c = Combing { r, s, head, land, cm, ties: Vec::new(), fall: unit(fall), gust };
        if let Comb::Knot(k) = c.s.comb {
            let h = c.s.knot;
            let at: Vec<V3> = match k {
                Knot::Tails | Knot::Braids => vec![[7.4, 3.6, -2.0 + h], [-7.4, 3.6, -2.0 + h]],
                Knot::Braid => vec![[0., 9.6, -3.0 + h]],
                Knot::Bun => vec![[0., 9.6, 4.2 + h]],
                Knot::Tail => vec![[0., 9.8, 4.6 + h]],
            };
            c.ties = at.into_iter().map(|l| c.tie(l, k)).collect();
        }
        c
    }

    /// The place on the head nearest to one given, brought out by its hair, and the line that leaves it.
    fn tie(&self, l: V3, k: Knot) -> Tie {
        let (s, cm) = (&self.s, self.cm);
        let p = self.head.p(l);
        let (_, q, n) = self.land.skin(p, 20. * cm).unwrap_or((0., p, [0., 1., 0.]));
        let at = add(q, mul(n, (s.high + 0.75) * cm));
        let thick = self.thick();
        let start = if matches!(k, Knot::Braid | Knot::Braids) { unit(add(mul(n, 0.35), [0., 0., -1.])) } else { unit(add(n, [0., 0., 0.35])) };
        let mut line = vec![at];
        let (mut d, mut p, h) = (start, at, 0.4 * cm);
        let long = s.long * cm;
        let mut gone = 0.;
        while gone < long {
            let want = self.freely(p, gone, 0);
            d = unit(add(d, mul(sub(want, d), 1. - (-h / (2.6 * cm)).exp())));
            let mut q = add(p, mul(d, h));
            let u = self.land.under(q);
            let gap = thick * ease(gone / (3. * cm) + 0.3);
            if u.d < gap {
                q = add(q, mul(u.up, gap - u.d));
                d = unit(sub(d, mul(u.up, dot(d, u.up).min(0.))));
            }
            line.push(q);
            p = q;
            gone += h;
        }
        smooth(&mut line, 6);
        let mut across = unit(cross(sub(line[1], line[0]), [1., 0.02, 0.]));
        let up = (0..line.len()).map(|i| {
            let along = unit(sub(line[(i + 1).min(line.len() - 1)], line[i.max(1) - 1]));
            across = unit(flat(across, along));
            across
        }).collect();
        Tie { at, out: n, line, up }
    }

    /// How thick a tail of all its strands is, half across.
    fn thick(&self) -> f32 {
        let many = self.s.strands as f32 / self.ties.len().max(if matches!(self.s.comb, Comb::Knot(Knot::Tails | Knot::Braids)) { 2 } else { 1 }) as f32;
        1.75 * (many / 60_000.).sqrt().clamp(0.4, 1.5) * self.cm
    }

    /// The way hair goes that lies on nothing.
    fn freely(&self, p: V3, gone: f32, salt: u32) -> V3 {
        let cm = self.cm;
        let turns = if self.r.float { 0.75 } else { (self.gust * 0.55).min(0.6) };
        if turns < 0.02 { return self.fall }
        // The air's own turns: large ones that all go with, small ones within.
        let q = mul(p, 1. / (11. * cm));
        let a = drift(add(q, [0., 0., gone / (60. * cm)]), self.r.seed + 21 + salt);
        let b = drift(mul(q, 2.3), self.r.seed + 22 + salt);
        unit(add(self.fall, mul(add(a, mul(b, 0.45)), 1.5 * turns * ease(gone / (9. * cm)))))
    }

    /// The group a root is of, by where its hair goes.
    pub fn group(&self, l: V3) -> u32 {
        match self.s.comb {
            // Hairs of one side grow in among those of the other: a parting is no drawn line.
            Comb::Part if l[1] < 3.8 => 1 + (l[0] > parted(&self.s, l) + 0.16 * drift(mul(l, 4.), 77)[0] + 0.24 * drift(mul(l, 11.), 78)[0]) as u32,
            Comb::Knot(Knot::Tails | Knot::Braids) => 1 + (l[0] > parted(&self.s, l) + 0.1 * drift(mul(l, 4.), 77)[0]) as u32,
            Comb::Rows => (1000 + (round(l) / ROW).round() as i32) as u32,
            Comb::Brow | Comb::Lash | Comb::Down => 1 + (l[0] > 0.) as u32 * (self.head.face().is_some() && self.r.on.is_none() && !matches!(self.s.comb, Comb::Down)) as u32,
            _ => 0,
        }
    }

    /// The way hair is combed at a place on the head, along its skin.
    fn combed(&self, l: V3, n: V3, root: &Seed, group: u32, i: u32) -> V3 {
        let s = &self.s;
        let r = self.head.l(root.at);
        let front = ease((3.5 - l[1]) / 4.);
        let side = if group == 2 { 1. } else { -1. };
        let to = |v: V3| unit(flat(v, n));
        match s.comb {
            Comb::Part => {
                let top = ease((l[2] - 5.) / 5.);
                let gone = if l[1] < 3.8 { side * (0.25 + 0.95 * top) * front } else { l[0] * 0.08 };
                // What grows over the face is led back past it, more the nearer it grows to it.
                let face = ease((-3. - r[1]) / 4.) * ease((l[2] + 7.) / 6.);
                to([gone, s.back * (0.35 + 0.65 * face) + 0.25 * (1. - front), -0.25 - 0.9 * (1. - top)])
            }
            Comb::Crown => {
                let whorl = [1.1, 5.2, 11.3];
                let d = sub(l, whorl);
                // In front it goes forward and a little to a side; round the ears and behind, down.
                let ahead = ease((2.5 - l[1]) / 5.) * ease((l[2] - 5.) / 3.);
                let swirl = [-d[1] * 0.25, d[0] * 0.25, 0.];
                let up = s.stand * ease((-3.5 - l[1]) / 4.) * ahead;
                to(add(mul(add(unit(d), mul(swirl, 0.1)), 1.), [0.60 * ahead, -0.2 * ahead + 1.2 * up, -0.35 * (1. - ahead) + 0.7 * up]))
            }
            Comb::Back => {
                let low = ease((4. - l[2]) / 6.);
                to([l[0] * 0.02, 1., 0.15 - 0.55 * low - 1.2 * ease((l[1] - 4.) / 6.)])
            }
            Comb::Up => to([0., 0.6, 0.3]),
            Comb::Knot(_) => {
                let k = if self.ties.len() > 1 && group == 1 { 1 } else { 0 };
                let t = self.head.l(self.ties[k].at);
                // Round the head to it, not through: off the face and up over the ears first.
                let d = sub(t, l);
                let far = ease((len(d) - 5.) / 8.);
                to(add(unit(d), [0., 0.35 * far * front, 0.]))
            }
            Comb::Rows => {
                let own = (group as f32 - 1000.) * ROW;
                let (sin, cos) = own.sin_cos();
                let out = l[0].hypot(l[2] - AXIS).max(0.5);
                // Straight back along its row, drawn onto its middle.
                let off = (round(l) - own) * out;
                let across = [cos, 0., -sin];
                to(add([0., 1., -0.15], mul(across, (-1.6 * off).clamp(-1., 1.))))
            }
            Comb::Down => {
                let own = self.r.way.map(|x| x as f32);
                if own == [0.; 3] && self.r.on.is_none() {
                    if let Some(up) = self.head.over_lip(root.at) {
                        // A moustache parts under the nose, and goes out and down round the mouth.
                        let t = ease(l[0].abs() / 1.6);
                        // Under the nose itself it goes down: parted there at once it is two pads.
                        let aside = 0.18 + 0.92 * ease(l[0].abs() / 1.3) - 0.35 * t;
                        let own = mul(drift(mul(root.at, 1.4 / self.cm), self.r.seed + 13), 0.38);
                        return to(add([l[0].signum() * aside, 0., -0.80 - 0.10 * t - 0.2 * ease(up / 1.2)], own));
                    }
                }
                let w = if own != [0.; 3] { own } else if self.r.on.is_some() { [l[0] * 0.02, 0.25, -1.] } else { [l[0] * 0.03, -0.35, -1.] };
                let w = add(w, mul(drift(mul(root.at, 0.3 / self.cm), self.r.seed + 3), 0.35));
                // Under the jaw it is gathered forward to the chin, and hangs down the throat in no fringe.
                let w = lerp(w, [-0.04 * l[0], -0.9, -0.55], if own == [0.; 3] && self.r.on.is_none() { self.throat(r) } else { 0. });
                // A beard's hairs go every way a little, forward under the jaw.
                to(if self.r.kind == "beard" { add(w, add(mul(drift(mul(root.at, 1.1 / self.cm), self.r.seed + 13), 0.45), [0.22 * chance(self.r.seed, i, 26), -0.25, 0.])) } else { w })
            }
            Comb::Brow => {
                let out = l[0].signum();
                // Up only where it begins by the nose, soon along it, and down at its end; those over its middle bend down to it and those under it up.
                let t = ((l[0].abs() - 1.0) / 4.2).clamp(0., 1.);
                let mid = self.brow(l).unwrap_or(0.).clamp(-1., 1.);
                let first = 1. - ease(t / 0.30);
                // Those under it rise the more the nearer the nose; none stands over its upper edge there, which would lift the brow's inner end.
                to([out * (0.70 + 0.30 * ease(t / 0.3)), 0., 0.16 * first + 0.16 * (1. - t) - 0.27 * t - (0.34 + 0.14 * first) * mid + 0.34 * chance(self.r.seed, i, 5)])
            }
            Comb::Lash => to([0., -1., 0.]),
        }
    }

    /// How much what is drawn back has to go up here, 0 to 1, to go over an ear and not through it.
    fn under_ear(&self, l: V3) -> f32 {
        let Some((lo, hi)) = self.head.ears.filter(|_| matches!(self.s.comb, Comb::Knot(_) | Comb::Back) && !self.r.float) else { return 0. };
        if l[2] < lo[2] - 1. || l[0].abs() < lo[0] - 1.5 { return 0. }
        // Well over it: a hair goes beside its guides, and as much as they stand apart below one.
        ease((hi[2] + 1.4 - l[2]) / 0.7) * ease((l[1] - lo[1] + 1.8) / 0.8) * ease((hi[1] + 0.5 - l[1]) / 0.7)
    }

    /// How far above the middle of the brow a place is, in its half width.
    fn brow(&self, l: V3) -> Option<f32> {
        let (f, _) = self.head.face()?;
        let line: Vec<V3> = f.brow.iter().map(|p| f.cm_of(*p)).collect();
        let x = l[0].abs();
        let w = line.windows(2).find(|w| x < w[1][0]).unwrap_or(&line[line.len() - 2..]);
        let t = ((x - w[0][0]) / (w[1][0] - w[0][0]).max(1e-4)).clamp(0., 1.);
        Some((l[2] - mix(w[0][2], w[1][2], t)) / 0.45)
    }

    /// How far under the jaw a place of a beard is.
    fn throat(&self, l: V3) -> f32 { ease((-10.8 - l[2]) / 1.6) * ease((l[1] + 7.5) / 3.) }

    /// How long a hair is that grows here, metres.
    fn long(&self, l: V3, seed: &Seed) -> f32 {
        let s = &self.s;
        let mut long = s.long;
        if s.is_scalp() {
            long *= mix(s.fade, 1., ease((l[2] - 3.2) / 6.5));
            if s.comb == Comb::Up { long *= 0.55 + 0.45 * ease((l[2] - 4.) / 6.) }
            // The down along its edge.
            let above = self.head.above(seed.at);
            long *= if s.long > 12. { 0.35 + 0.65 * ease(above / 1.3 + 0.25) } else if s.fade < 0.7 {
                // What is cut short is cut shorter toward its edge: on the brow it ends in no shelf, and beside the ears and at the nape
                // it runs out in the skin.
                mix(0.24, 1., ease(above / 3.8)) * mix(0.62, 1., ease((l[2] + 3.) / 6.))
            } else { mix(0.32, 1., ease(above / 2.4)) };
        } else if self.r.kind == "beard" {
            // Fuller at the chin, short up the cheeks.
            long *= 0.4 + 0.6 * ease((-2.5 - l[2]) / 5.) * (0.7 + 0.3 * ease((4.5 - l[0].abs()) / 3.));
            // Shorter to its edge, or that is one of a thing that was put on.
            long *= (0.10 + 0.90 * ease(seed.much * 1.45 - 0.05)) * (1. - 0.72 * self.throat(l).max(0.75 * ease((-seed.up[2] - 0.25) / 0.45)));
            // Under the lip it is a short tuft.
            long = mix(long, long.min(1.5), ease((-l[2] - 6.6) / 0.6) * ease((10.4 + l[2]) / 0.8) * ease((2.2 - l[0].abs()) / 0.9));
            // Over the mouth no longer than leaves it to be seen.
            if let Some(up) = self.head.over_lip(seed.at) { long = long.min((0.90 + 1.45 * up.max(0.)) * mix(1., 2.2, ease((l[0].abs() - 1.2) / 1.6))) }
        } else if s.comb == Comb::Brow {
            long *= 0.48 + 0.42 * ease((l[0].abs() - 1.2) / 1.8) - 0.35 * ease((l[0].abs() - 4.2) / 1.5);
        }
        long * self.cm
    }

    pub fn guide(&self, seed: &Seed, i: u32) -> Guide {
        let (s, cm) = (&self.s, self.cm);
        let r = self.head.l(seed.at);
        let mut group = self.group(r);
        let mut long = self.long(r, seed);
        // One of the few at the front that hang in the face.
        let wisp = s.wisps > 0. && s.is_scalp() && !matches!(s.comb, Comb::Rows | Comb::Up) && r[1] < -3.5 && r[0].abs() > 3. && self.head.above(seed.at) < 2.4 && luck(self.r.seed, i, 20) < s.wisps;
        let fringe = s.fringe > 0. && r[0].abs() < 5.2 && self.head.above(seed.at) < 4.2 && r[1] < -4.;
        if let Comb::Lash = s.comb { return self.lash(seed, i, long) }
        let h = (long / (s.points as f32 * 2.)).clamp(0.02 * cm, 0.4 * cm);
        let layer = 0.75 + 0.5 * luck(self.r.seed, i, 7);
        let mut p = seed.at;
        let aside = r[0].signum() * (0.5 + 0.4 * luck(self.r.seed, i, 21));
        let hangs = |up: V3| unit(flat([aside, -0.55, -1.], up));
        let first = if wisp { hangs(seed.up) } else { self.combed(r, seed.up, seed, group, i) };
        // Cut short at the sides it lies there, or it is thatch.
        let low = if s.is_scalp() && s.fade < 0.8 && s.lift < 0.65 { mix(0.45, 1., ease((r[2] - 3.) / 5.5)) } else { 1. };
        // At the brow what is long goes back along the head at once: lifted, a lock comes down across the face.
        let low = if s.comb == Comb::Part && s.long > 12. { low * (1. - 0.6 * ease((-5.5 - r[1]) / 2.5)) } else { low };
        let lift = (s.lift * low + 0.12 * chance(self.r.seed, i, 8)).clamp(0.02, 1.);
        let mut d = unit(add(mul(first, 1. - lift), mul(seed.up, lift)));
        if s.comb == Comb::Up || lift > 0.9 { d = unit(add(seed.up, add(mul(first, 0.15), mul(drift(mul(seed.at, 0.5 / cm), self.r.seed + 9), 0.25)))) }
        let mut path = vec![p];
        let mut gone = 0.;
        let knot = matches!(s.comb, Comb::Knot(_));
        let which = if self.ties.len() > 1 && group == 1 { 1 } else { 0 };
        // Which way the hair of a groom that is part drawn up, part let hang, goes.
        let tied = knot && !wisp && self.head.place("top", seed.at) + s.tied > 0.5 + 0.5 * (1. - s.tied);
        let mut most = 0;
        // Off a parting it stands up at once, and falls from there.
        let rises = if s.comb == Comb::Part { 3.4 } else { 4.5 };
        // Of a parting at the side the lesser part lies lower, and the greater goes up beside it: both up is a notch in the head.
        let low = if s.comb == Comb::Part && (group == 2) == (s.part > 0.) { mix(1., 0.5, ease((s.part.abs() - 1.) / 2.2)) } else { 1. };
        if knot { long = 60. * cm }
        if wisp {
            group += WISP * (i + 1);
            long = s.long.min(34.) * cm * (0.45 + 0.4 * luck(self.r.seed, i, 22));
        }
        let mut at_tie = false;
        // Long hair falls down the back, but for what grows before the temples: that comes down in front of the shoulders.
        let falls = s.is_scalp() && self.r.on.is_none() && s.long > 18. && !tied && !matches!(s.comb, Comb::Rows | Comb::Up);
        let fore = wisp || r[1] < -1.3 + 1.6 * drift(mul(r, 0.3), self.r.seed + 8)[0];
        while gone < long && most < 900 {
            most += 1;
            let l = self.head.l(p);
            let u = self.land.under(p);
            let near = ease(1.35 - u.d / ((s.high + 1.2) * cm));
            let combed = if knot && !tied && !wisp {
                let v = [0.04 * l[0], 0.25, -1.];
                unit(flat(v, u.up))
            } else if wisp { hangs(u.up) } else if fringe {
                unit(flat([0.12 * r[0].signum(), -1., -0.25], u.up))
            } else { self.combed(l, u.up, seed, group, i) };
            let free = self.freely(p, gone, 0);
            // On the skull it goes as it is combed; below, and off it, as it falls.
            let on = if self.r.on.is_some() || !s.is_scalp() { near } else if knot && tied { 1. } else if s.comb == Comb::Rows { near * ease((l[2] + 9.) / 3.) } else { near * ease((l[2] + 4.5) / 5.) };
            let blown = if self.gust > 0. { (self.gust * 0.35).min(0.7) * ease(gone / (3. * cm)) } else { 0. };
            let mut want = unit(lerp(free, combed, on * (1. - blown)));
            if s.is_scalp() && self.r.on.is_none() && !fringe {
                // What comes down over the brow goes past the face, not across it.
                let face = if wisp { ease((6.9 - l[0].abs()) / 1.2) * ease((-2. - l[1]) / 2.) * ease((7. - l[2]) / 2.) } else { ease((-5. - l[1]) / 2.5) * ease((7. - l[0].abs()) / 2.) * ease((8.5 - l[2]) / 2.5) } * (1. - blown);
                if face > 0. {
                    let side = if s.comb == Comb::Part && group == 2 { 1. } else if s.comb == Comb::Part && group == 1 { -1. } else { r[0].signum() };
                    let much = 2.4 * face;
                    want = unit(add(want, [side * much, 0.2 * much, 0.]));
                }
            }
            if falls && !fore {
                let back = ease((-1.5 - l[2]) / 5.) * ease((7.5 - l[1]) / 4.) * (1. - blown);
                want = unit(add(want, [0., 1.1 * back, 0.]));
            } else if falls && l[2] < -13. {
                // In front it spreads over the chest, the foremost of it innermost.
                let aside = ((r[1] + 5.5) / 2.5).clamp(-1., 1.) + 1.1 * chance(self.r.seed, i, 24);
                want = unit(add(want, [0.42 * r[0].signum() * aside * ease((-13. - l[2]) / 4.) * (1. - blown), 0., 0.]));
            }
            if s.is_scalp() && self.r.on.is_none() && l[2] < -10. {
                // On a shoulder it does not stay: it slides off before it or behind it, by which side of it it came down on.
                let lies = ease(1.5 - u.d / (1.2 * cm)) * ease((u.up[2] - 0.12) / 0.4) * ease((-10. - l[2]) / 3.) * (1. - blown);
                if lies > 0. {
                    let to = if u.up[1].abs() > 0.25 { u.up[1].signum() } else if fore { -1. } else { 1. };
                    want = unit(add(want, mul(unit(flat([-0.2 * l[0].signum(), 1.3 * to, -0.3], u.up)), 1.6 * lies)));
                }
            }
            if s.under > 0. && s.cut < 50. {
                let left = l[2] - s.cut;
                let t = s.under * ease(1. - left / 4.5);
                let round = [-l[0], 1. - l[1], 0.];
                if len(round) > 1. { want = unit(add(want, mul(unit(round), t * 0.75))) }
            }
            let stiff = s.stiff * cm * (1. + 3. * s.stand * ease((-2. - r[1]) / 5.) * ease((r[2] - 6.) / 2.));
            d = unit(add(d, mul(sub(want, d), 1. - (-h / stiff).exp())));
            let over = if wisp || s.cut < 50. { 0. } else { self.under_ear(l) * (1. - blown) };
            if over > 0. { d = unit(lerp(d, [0.12 * l[0].signum(), -0.1, 1.], over)) }
            let mut q = add(p, mul(d, h));
            let v = self.land.under(q);
            let done = gone + h;
            let mut gap = s.high * cm * layer * low * (1. - (-done / (rises * cm)).exp()) * if fringe || wisp { 0.5 } else { 1. };
            // What is cut short at the sides lies close there.
            if s.is_scalp() && s.fade < 0.8 { gap *= mix(s.fade.max(0.35), 1., ease((r[2] - 2.5) / 6.)) }
            if s.comb == Comb::Part {
                // From a parting it rises little by little: at once it would stand along it as a crest.
                let off = (l[0] - parted(s, l)).hypot((l[1] - 3.8).max(0.));
                gap *= mix(1., mix(0.60, 1., ease(off / 4.5)), ease((l[2] - 6.) / 3.));
            }
            if s.comb == Comb::Up || lift > 0.9 { gap = 0.05 * cm }
            // Lower on the body it only lies on it.
            gap = gap.min(mix(0.35 * cm * layer, gap, ease((l[2] + 9.) / 5.)));
            gap = gap.min(((v.d + v.roof) * (0.25 + 0.3 * luck(self.r.seed, i, 6))).max(0.01 * cm));
            if v.d < gap {
                q = add(q, mul(v.up, (gap - v.d).min(1.2 * cm) * if v.d < 0. { 1. } else { 0.7 }));
                d = unit(sub(d, mul(v.up, dot(d, v.up).min(0.))));
            } else if v.roof < FAR * 0.9 * cm && v.d > gap {
                // Pressed by what is on it.
                q = sub(q, mul(v.up, v.d - gap));
                d = unit(sub(d, mul(v.up, dot(d, v.up).max(0.))));
            } else if s.cling > 0. && near > 0. && self.gust < 0.3 && l[2] > -8. {
                q = sub(q, mul(v.up, (v.d - gap) * (s.cling * 0.35).min(1.) * near));
            }
            if s.comb == Comb::Part && l[1] < 4. && l[2] > 4. {
                // It never goes back over the parting.
                let over = self.head.l(q);
                let x = parted(s, over);
                if (over[0] - x) * (if group == 2 { 1. } else { -1. }) < 0. { q = self.head.p([x, over[1], over[2]]) }
            }
            gone += len(sub(q, p));
            p = q;
            path.push(p);
            if s.cut < 50. && self.head.l(p)[2] < s.cut - 0.8 { break }
            if fringe && self.head.l(p)[2] < 9. - s.fringe { break }
            if knot && !tied && gone > if wisp { long } else { s.long * cm * 0.8 } { break }
            if knot && tied && len(sub(self.ties[which].at, p)) < 1.2 * cm { at_tie = true; break }
        }
        let mut row = 0.;
        if s.comb == Comb::Rows { row = (r[1] + 12.) * cm }
        if at_tie { return self.gathered(path, which, i, group) }
        smooth(&mut path, 3);
        let at = even(&path, s.points);
        // What falls before a shoulder and what falls behind it part there: no strand goes between them.
        let mut g = Guide { group: group + if falls && fore && !wisp { 20 } else { 0 }, tie: if knot { 2. } else { 0. }, row, ..Default::default() };
        self.stand(&mut g, at);
        g
    }

    /// What lies under and over each point, the guide put out of it where it was smoothed into it.
    pub fn stand(&self, g: &mut Guide, mut at: Vec<V3>) {
        let cm = self.cm;
        for (k, p) in at.iter_mut().enumerate() {
            let mut u = self.land.under(*p);
            let least = if k == 0 { -1. } else { 0.02 * cm };
            if u.d < least {
                *p = add(*p, mul(u.up, (least - u.d).min(1.5 * cm)));
                u = Under { d: least, ..u };
            }
            g.ground.push([u.up[0], u.up[1], u.up[2], u.d]);
            g.roof.push(u.roof.max(0.));
        }
        g.at = at;
    }

    /// From where it is drawn together on: in a tail, a braid or a coil.
    fn gathered(&self, mut path: Vec<V3>, which: usize, i: u32, group: u32) -> Guide {
        let (s, cm, t) = (&self.s, self.cm, &self.ties[which]);
        let Comb::Knot(k) = s.comb else { unreachable!("only a knot is tied") };
        smooth(&mut path, 4);
        let head: f32 = path.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
        let axis = unit(sub(t.line[1], t.line[0]));
        let (u, v) = (t.up[0], unit(cross(axis, t.up[0])));
        // It keeps in the tail the side it came from.
        let from = sub(path[path.len() - 1], t.at);
        let angle = dot(from, v).atan2(dot(from, u)) + 0.9 * chance(self.r.seed, i, 9);
        let deep = luck(self.r.seed, i, 10).sqrt();
        let thick = self.thick();
        let mut ups = Vec::new();
        let start = path.len();
        match k {
            Knot::Bun => {
                // Wound round and round where it is tied, over itself.
                let (big, small) = (1.55 * thick, 0.95 * thick);
                let long = s.long * cm;
                let turns = (long / (std::f32::consts::TAU * big)).clamp(1.2, 2.6);
                let mid = add(t.at, mul(t.out, small * 0.55));
                let (a, b) = (unit(flat([0., 0., 1.], t.out)), unit(cross(t.out, flat([0., 0., 1.], t.out))));
                for j in 0..=60 {
                    let x = j as f32 / 60.;
                    let w = angle + x * turns * std::f32::consts::TAU;
                    let ring = add(mul(a, w.cos()), mul(b, w.sin()));
                    let swing = angle * 2. + deep * 5. + x * 3.4;
                    let tube = small * (0.45 + 0.55 * deep) * ease(x * 7. + 0.15);
                    let q = add(mid, add(mul(ring, big * ease(x * 5. + 0.25) + tube * swing.cos() * 0.9), mul(t.out, tube * swing.sin())));
                    path.push(q);
                    ups.push(ring);
                }
            }
            _ => {
                let plait = matches!(k, Knot::Braid | Knot::Braids);
                let all = t.line.len();
                let share = 1. - s.layers * 0.5 * luck(self.r.seed, i, 12);
                for j in 1..((all as f32 * share) as usize).max(3) {
                    let x = j as f32 / (all - 1) as f32;
                    let along = unit(sub(t.line[(j + 1).min(all - 1)], t.line[j - 1]));
                    let side = unit(cross(along, t.up[j]));
                    let wide = if plait { 0. } else { thick * mix(0.42, 1., ease(x * 4.)) * mix(1., 0.45, ease((x - 0.35) / 0.65)) * deep };
                    path.push(add(t.line[j], add(mul(t.up[j], wide * angle.cos()), mul(side, wide * angle.sin()))));
                    ups.push(t.up[j]);
                }
            }
        }
        // The bend into the band is round.
        let near = path[start.saturating_sub(6)..(start + 6).min(path.len())].to_vec();
        let mut near = near;
        smooth(&mut near, 4);
        let from = start.saturating_sub(6);
        path[from..from + near.len()].copy_from_slice(&near);
        let whole: f32 = path.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
        let at = even(&path, s.points);
        let mut g = Guide { group: group + 10 * which as u32, tie: head / whole, row: 0., ..Default::default() };
        self.stand(&mut g, at);
        // Past the band what is told of each point is the line's own way across, for its strands to be woven by.
        let mut done = 0.;
        let far = FAR * cm;
        for k in 0..g.at.len() {
            let x = k as f32 / (g.at.len() - 1) as f32;
            if x > g.tie {
                let y = ((x - g.tie) / (1. - g.tie) * (ups.len() - 1) as f32).round() as usize;
                let u = ups[y.min(ups.len() - 1)];
                g.ground[k] = [u[0], u[1], u[2], far];
                g.roof[k] = far;
            }
            done = x;
        }
        debug_assert!(done > 0.);
        g
    }

    /// Out of the lid, down a little and up.
    fn lash(&self, seed: &Seed, i: u32, long: f32) -> Guide {
        let (s, cm) = (&self.s, self.cm);
        let n = s.points;
        let l = self.head.l(seed.at);
        // Its weight says which lid it is of: those of the lower one are short and go down.
        let low = seed.much < 0.75;
        let t = seed.on[0];
        let out = unit([l[0].signum() * (0.15 + 0.75 * t), -1., 0.]);
        let masc = self.head.brows;
        let long = long * (0.90 - 0.30 * masc) * if low { 0.40 } else { 0.55 + 0.45 * ease(t * 1.3) } * (0.85 + 0.3 * luck(self.r.seed, i, 3));
        let dip = if low { -0.55 } else { 0.05 };
        let curl = if low { -0.15 } else { 0.56 - 0.20 * masc };
        let at = (0..n).map(|k| {
            let u = k as f32 / (n - 1) as f32;
            add(seed.at, add(mul(out, long * u * (1. - 0.18 * u)), [0., 0., long * (dip * u + curl * u * u)]))
        }).collect();
        let _ = cm;
        Guide { at, ground: vec![[0., 0., 1., FAR * self.cm]; n], roof: vec![FAR * self.cm; n], group: 1 + (l[0] > 0.) as u32 + 2 * low as u32, tie: 0., row: 0. }
    }

    pub fn all(&self, seeds: &[Seed]) -> Vec<Guide> {
        seeds.par_iter().enumerate().map(|(i, s)| self.guide(s, i as u32)).collect()
    }
}

/// Rounder, its ends where they are.
pub fn smooth(p: &mut [V3], times: usize) {
    for _ in 0..times {
        let mut was = p[0];
        for i in 1..p.len().saturating_sub(1) {
            let now = p[i];
            p[i] = add(mul(now, 0.5), mul(add(was, p[i + 1]), 0.25));
            was = now;
        }
    }
}

/// As many points, evenly along it.
pub fn even(p: &[V3], n: usize) -> Vec<V3> {
    let mut sum = vec![0f32; p.len()];
    for i in 1..p.len() { sum[i] = sum[i - 1] + len(sub(p[i], p[i - 1])) }
    let all = sum[p.len() - 1];
    (0..n).map(|k| {
        let x = all * k as f32 / (n - 1) as f32;
        let i = sum.partition_point(|s| *s < x).clamp(1, p.len().max(2) - 1);
        if p.len() < 2 { return p[0] }
        lerp(p[i - 1], p[i], ((x - sum[i - 1]) / (sum[i] - sum[i - 1]).max(1e-9)).clamp(0., 1.))
    }).collect()
}
