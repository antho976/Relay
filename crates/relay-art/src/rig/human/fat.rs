//! Weight past what a build's sliders give: flesh laid on a body by place, how much of it and how
//! loose. Each place is a swelling under the skin and rolls that hang from it ([`super::roll`]),
//! laid from the lowest up, each found by going out from the bones to the skin there is so far.
//! Numbers are metres on a body of 1.8 m, `d` metres below the neck's root.

use super::body::{scale, Bones};
use super::build::HumanRecipe;
use super::field::{Field, Part, Piece, Press, Shape, What};
use super::head::Face;
use super::roll::{along, lumps, smooth, way, Cut, Roll};
use crate::rig::grow::{rows, Form};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use serde::Serialize;

/// Where flesh can be laid by name.
pub const PLACES: [&str; 18] = ["belly", "waist", "chest", "back", "chins", "jowls", "neck", "hump", "shoulders", "arms", "forearms", "seat", "hips", "thighs", "knees", "ankles", "cheeks", "brow"];

/// What `all` lays, and weight past 1.
const ALL: [(&str, f64); 16] = [("arms", 1.), ("forearms", 0.8), ("seat", 0.8), ("hips", 1.), ("thighs", 1.), ("knees", 0.8), ("ankles", 0.7), ("belly", 1.), ("waist", 1.), ("back", 1.), ("chest", 1.), ("shoulders", 0.8), ("neck", 1.), ("cheeks", 0.7), ("jowls", 0.9), ("chins", 1.)];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Fat {
    /// One of [`PLACES`], `all`, or empty when it hangs at a place of its own.
    pub at: String,
    /// 1 is as heavy as people get.
    pub much: f64,
    /// 0 firm, 1 hanging.
    pub sag: f64,
    /// How many rolls, where a place has some.
    pub folds: Option<u32>,
    /// For a place of its own: inside the body, the way out of it, how wide and how far down it hangs.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub lobe: Option<Lobe>,
    /// Where the recipe says it: for an error's words, and no part of what is made.
    #[serde(skip)]
    pub span: crate::recipe::Span,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Lobe {
    pub from: [f64; 6],
    pub wide: f64,
    pub drop: f64,
    pub both: bool,
}

/// One roll as it is laid: values are read smoothly from its one end to its other.
struct Lay<'a> {
    /// Degrees round the body from, to.
    round: [f32; 2],
    /// Metres below the neck's root that it hangs from, and how far its tip is under that.
    d: &'a [f32],
    drop: &'a [f32],
    /// How thick its tip is.
    r: &'a [f32],
    /// How much of the tip stands clear of the skin: 0 sunk in, 1 off it.
    clear: f32,
    both: bool,
}

/// A roll part way round a limb: how far along it, how far down it hangs, how thick, how clear of
/// the skin, which side it is on and how many degrees to either side of that, and how much its ends rise.
struct Cuff {
    t: f32,
    drop: f32,
    r: f32,
    clear: f32,
    to: V3,
    wide: f32,
    slant: f32,
}

/// A chin under the chin: the heights it hangs from and to in front, how thick, how much farther
/// out than the chin, how far round to each side and how much higher there.
struct Bib {
    from: f32,
    tip: f32,
    r: f32,
    out: f32,
    wide: f32,
    rise: f32,
}

struct Body<'a> {
    pieces: Vec<Piece>,
    field: Option<Field>,
    b: &'a Bones<'a>,
    face: &'a Face,
    s: f32,
    neck: V3,
    /// The trunk's middle, front to back.
    y: f32,
    /// The same of a bent back, height by height.
    bent: Option<super::sinew::Spine>,
    /// How low the trunk goes before it is two legs.
    fork: f32,
    seed: u32,
}

/// A place of a person's face on this one, whose jaw and brow may be pressed into an ogre's.
fn on(face: &Face, h: &HumanRecipe, p: V3) -> V3 {
    let [x, y, z] = super::brute::of(&h.kind).map_or(p, |b| b.press(p));
    face.p(x, y, z)
}

impl Body<'_> {
    fn put(&mut self, shape: Shape, what: What, part: Part, both: bool) {
        let p = Piece::new(shape, what, part);
        if both { self.pieces.push(p.across()) }
        self.pieces.push(p);
        self.field = None;
    }

    fn egg(&mut self, at: V3, r: V3, rot: [f64; 3], melt: f32, part: Part, both: bool) {
        self.put(Shape::Lump(Form::Egg { at, r, turn: rows(rot) }), What::Join(melt * self.s), part, both);
    }

    fn bar(&mut self, a: V3, b: V3, ra: f32, rb: f32, melt: f32, part: Part) {
        self.put(Shape::Lump(Form::Bar { a, b, ra, rb }), What::Join(melt * self.s), part, true);
    }

    /// Where the skin is, going out from a place inside; the first there is.
    fn out(&mut self, from: V3, dir: V3) -> V3 {
        self.out_of(from, dir, false)
    }

    /// `trunk`: the trunk's skin, not that of an arm it goes on into.
    fn out_of(&mut self, from: V3, dir: V3, trunk: bool) -> V3 {
        if self.field.is_none() {
            self.field = Some(Field::new(self.pieces.clone()));
        }
        let Some(f) = &self.field else { return from };
        let (mut p, mut far) = (from, 0.);
        while far < 1.2 * self.s {
            let d = f.at(p);
            if d >= 0. { break }
            if trunk && f.from_part(p, |x| x != Part::Arm) > (f.from_part(p, |x| x == Part::Arm) + 0.004 * self.s).max(0.) { break }
            let step = (-d * 0.8).max(0.0015 * self.s);
            far += step;
            p = add(from, mul(dir, far));
        }
        p
    }

    /// How much nearer an arm than it should be a ball at a place is.
    fn beside(&mut self, p: V3, r: f32) -> f32 {
        if self.field.is_none() { self.out(p, [0., 0., 1.]); }
        let q = [p[0].abs(), p[1], p[2]];
        // At the armpit they are one.
        let near = ((q[0] - self.b.at("upperarm_l")[0]) / (0.05 * self.s)).clamp(-1., 0.) + 1.;
        self.field.as_ref().map_or(0., |f| (r + 0.030 * self.s - f.from_part(q, |x| x == Part::Arm)).max(0.) * near)
    }

    fn mid(&self, z: f32) -> f32 { self.bent.as_ref().map_or(self.y, |b| b.at_height(z)[1]) }

    /// The trunk's skin at so many metres below the neck's root, so many degrees round.
    fn trunk(&mut self, d: f32, degrees: f32) -> V3 {
        let z = self.neck[2] - d.min(self.fork) * self.s;
        let p = self.out_of([0., self.mid(z), z], way(degrees), true);
        [p[0], p[1], self.neck[2] - d * self.s]
    }

    fn roll(&mut self, l: Lay, above: f32, under: f32, part: Part) {
        const N: usize = 22;
        let s = self.s;
        self.seed += 1;
        let seed = self.seed;
        let mut cuts: Vec<Cut> = (0..=N).map(|i| {
            let t = i as f32 / N as f32;
            let g = l.round[0] + (l.round[1] - l.round[0]) * t;
            // No two hand widths of it hang alike; both sides do.
            let odd = |k: u32, by: f32| 1. + by * lumps([g.to_radians().abs() * 2.2, k as f32 * 7., 0.5], seed);
            let end = |x: f32| (x / 0.16).min(1.);
            // An end that is not at the middle line runs out under the skin.
            let k = (if l.round[0].abs() < 12. { 1. } else { end(t) } * if l.round[1].abs() > 168. { 1. } else { end(1. - t) }).powf(0.7);
            let r = along(l.r, t).max(0.002) * s * odd(1, 0.13);
            let (d, drop) = (along(l.d, t), along(l.drop, t) * odd(2, 0.22));
            let dir = way(g);
            let ra = r * 0.45;
            let top = sub(self.trunk(d, g), mul(dir, ra * 1.3 + r * (1. - k)));
            let tip = add(self.trunk(d + drop, g), mul(dir, r * (l.clear * odd(3, 0.2) * 2. - 1.) - r * 1.1 * (1. - k)));
            // An arm beside it keeps its room: rolls may not grow into it.
            let room = self.beside(tip, r).max(self.beside(lerp(top, tip, 0.5), r * 0.8));
            Cut { a: sub(top, mul(dir, room * 0.7)), b: sub(tip, mul(dir, room)), ra, rb: r }
        }).collect();
        smooth(&mut cuts, false, 2);
        self.hang(Roll::new(cuts, false, above * s, under * s), part, l.both);
    }

    fn hang(&mut self, mut r: Roll, part: Part, both: bool) {
        // No crease is finer than the grid a body is made in.
        if part != Part::Head { r.under = r.under.max(0.008 * self.s); r.above = r.above.max(r.under) }
        self.put(Shape::Roll(Box::new(r)), What::Hang, part, both);
    }

    /// A roll part way round a limb, over a joint: it hangs down the limb, most on the side `to` and not at all across from it.
    fn cuff(&mut self, a: V3, b: V3, c: Cuff, part: Part) {
        const N: usize = 14;
        self.seed += 1;
        let (seed, s) = (self.seed, self.s);
        let long = unit(sub(b, a));
        let to = unit(sub(c.to, mul(long, dot(c.to, long))));
        let v = cross(long, to);
        let mut cuts: Vec<Cut> = (0..=N).map(|i| {
            let x = i as f32 / N as f32 * 2. - 1.;
            let (sn, cs) = (x * c.wide.to_radians()).sin_cos();
            let dir = add(mul(to, cs), mul(v, sn));
            let k = along(&[0.35, 0.75, 0.95, 1., 0.95, 0.75, 0.35], (x + 1.) / 2.) * (1. + 0.15 * lumps([x * 2., 3., 0.5], seed));
            let r = c.r * s * k;
            // Lowest on that side: the fold runs slantwise.
            let at = add(lerp(a, b, c.t), mul(long, -c.slant * s * (1. - cs)));
            let low = add(at, mul(long, c.drop * s * k));
            let sink = r * 1.1 * (1. - ((1. - x.abs()) / 0.3).min(1.));
            Cut { a: sub(self.out(at, dir), mul(dir, r * 0.6 + sink)), b: add(self.out(low, dir), mul(dir, r * (c.clear * 2. - 1.) - sink)), ra: r * 0.45, rb: r }
        }).collect();
        smooth(&mut cuts, false, 2);
        self.hang(Roll::new(cuts, false, 0.05 * s, 0.004 * s), part, true);
    }

    fn lay(&mut self, h: &HumanRecipe, f: &Fat) {
        let (g, sag) = (f.much as f32, f.sag as f32);
        let s = self.s;
        // A little fat swells; only more of it folds.
        let fold = ((g - 0.15) / 0.5).clamp(0., 1.);
        let j = |n: &str| self.b.at(n);
        let v = |x: f32, y: f32, z: f32| -> V3 { [x * s, y * s, z * s] };
        let hip = h.hips as f32;
        let neck = self.neck;
        let mids: Vec<f32> = (0..=70).map(|i| self.mid(neck[2] - i as f32 * 0.01 * s)).collect();
        let at = |x: f32, dy: f32, d: f32| -> V3 { [x * s, mids[((d * 100.) as usize).min(70)] + dy * s, neck[2] - d * s] };
        let long = 0.6 + 0.8 * sag;
        match f.at.as_str() {
            "belly" => {
                self.egg(at(0., -0.055 - 0.050 * g, 0.40 + 0.03 * sag), v(0.150 + 0.065 * g, 0.080 + 0.090 * g, 0.150 + 0.045 * g), [0.; 3], 0.10, Part::Flesh, false);
                self.egg(at(0.07, -0.035 - 0.055 * g, 0.44 + 0.03 * sag), v(0.090 + 0.055 * g, 0.070 + 0.085 * g, 0.110 + 0.040 * g), [0.; 3], 0.08, Part::Flesh, true);
                if fold <= 0. { return }
                // The apron: from one hip to the other, over the lap, a shelf under it.
                let low = 0.06 + 0.075 * long * fold;
                self.roll(Lay { round: [-122., 122.], d: &[0.40, 0.445, 0.475, 0.49, 0.475, 0.445, 0.40], drop: &[low * 0.55, low * 0.85, low, low * 1.05, low, low * 0.85, low * 0.55], r: &[0.028, 0.050 + 0.022 * g, 0.056 + 0.030 * g, 0.056 + 0.032 * g, 0.056 + 0.030 * g, 0.050 + 0.022 * g, 0.028], clear: 0.42 + 0.12 * sag, both: false }, 0.12, 0.005, Part::Flesh);
                // Those above it, each hanging over the one below.
                let navel = self.trunk(0.425, 0.);
                self.put(Shape::Lump(Form::Egg { at: navel, r: v(0.030, 0.05, 0.016), turn: rows([0.; 3]) }), What::Raise(-0.026 * s), Part::Flesh, false);
                let n = f.folds.unwrap_or(2).clamp(1, 5) - 1;
                for i in 0..n {
                    let k = (i as f32 + 0.6) / n as f32;
                    let d = 0.395 - 0.115 * k;
                    let r = (0.030 + 0.020 * g) * (1. - 0.25 * k);
                    let drop = (0.045 + 0.030 * sag) * fold;
                    self.roll(Lay { round: [-108., 108.], d: &[d - 0.055, d - 0.02, d + 0.008, d + 0.022, d + 0.008, d - 0.02, d - 0.055], drop: &[drop * 0.6, drop, drop * 1.1, drop, drop * 1.1, drop, drop * 0.6], r: &[r * 0.5, r * 0.95, r * 1.05, r, r * 1.05, r * 0.95, r * 0.5], clear: 0.32 + 0.1 * sag, both: false }, 0.09, 0.005, Part::Flesh);
                }
            }
            "waist" => {
                self.egg(at(0.105, 0.005, 0.40), v(0.070 + 0.050 * g, 0.080 + 0.045 * g, 0.120 + 0.03 * g), [0.; 3], 0.09, Part::Flesh, true);
                if fold <= 0. { return }
                let n = f.folds.unwrap_or(2).clamp(1, 4);
                for i in 0..n {
                    let k = i as f32 / n as f32;
                    let d = 0.43 - 0.17 * k;
                    let r = (0.030 + 0.020 * g) * (1. - 0.25 * k);
                    let drop = (0.045 + 0.035 * sag) * fold;
                    self.roll(Lay { round: [70., 180.], d: &[d - 0.030, d - 0.005, d - 0.005, d - 0.030, d - 0.062], drop: &[drop * 0.5, drop, drop * 1.1, drop * 0.9, drop * 0.5], r: &[r * 0.45, r, r * 1.1, r * 0.85, r * 0.55], clear: 0.34 + 0.1 * sag, both: true }, 0.08, 0.005, Part::Flesh);
                }
            }
            "back" => {
                self.egg(at(0.075, 0.045, 0.20), v(0.095 + 0.03 * g, 0.050 + 0.040 * g, 0.150), [0.; 3], 0.08, Part::Trunk, true);
                if fold <= 0. { return }
                let n = f.folds.unwrap_or(2).clamp(1, 4);
                for i in 0..n {
                    let k = i as f32 / n as f32;
                    let d = 0.225 - 0.10 * k;
                    let r = (0.028 + 0.016 * g) * (1. - 0.2 * k);
                    let drop = (0.040 + 0.030 * sag) * fold;
                    self.roll(Lay { round: [84., 180.], d: &[d + 0.03, d + 0.01, d - 0.02, d - 0.045], drop: &[drop * 0.8, drop, drop * 0.9, drop * 0.5], r: &[r * 0.6, r, r * 0.9, r * 0.5], clear: 0.30 + 0.1 * sag, both: true }, 0.08, 0.005, Part::Trunk);
                }
            }
            "chest" => {
                self.egg(at(0.075, -0.075, 0.155), v(0.080 + 0.025 * g, 0.045 + 0.035 * g, 0.080 + 0.015 * g), [0.; 3], 0.07, Part::Trunk, true);
                if fold <= 0. { return }
                let drop = (0.050 + 0.075 * sag) * fold;
                let r = 0.032 + 0.026 * g;
                self.roll(Lay { round: [7., 98.], d: &[0.185, 0.165, 0.150, 0.140, 0.130], drop: &[drop * 0.55, drop, drop * 1.15, drop * 0.95, drop * 0.5], r: &[r * 0.62, r, r * 1.12, r * 0.9, r * 0.5], clear: 0.36 + 0.14 * sag, both: true }, 0.10, 0.004, Part::Trunk);
            }
            "seat" => {
                let (t, p) = (j("thigh_l"), j("pelvis"));
                self.egg([t[0] * 0.95, p[1] + (0.055 + 0.02 * g) * s, t[2] - (0.03 + 0.02 * sag) * s], v(0.095 + 0.035 * g, 0.080 + 0.045 * g, 0.100 + 0.02 * g), [14., 0., 0.], 0.06, Part::Flesh, true);
                if fold > 0. {
                    self.roll(Lay { round: [98., 170.], d: &[0.52, 0.53, 0.54, 0.54], drop: &[0.05, 0.085, 0.095, 0.08], r: &[0.02, 0.045 + 0.012 * g, 0.050 + 0.014 * g, 0.03], clear: 0.3 + 0.1 * sag, both: true }, 0.10, 0.005, Part::Flesh);
                }
            }
            "hips" => {
                let t = j("thigh_l");
                self.egg([t[0] + (0.03 + 0.03 * g) * s * hip, t[1] + 0.005 * s, t[2] + 0.0 * s], v(0.075 + 0.045 * g, 0.090 + 0.035 * g, 0.130), [0., -6., 0.], 0.09, Part::Trunk, true);
            }
            "thighs" => {
                let (a, b) = (j("thigh_l"), j("calf_l"));
                // Outward of the bone: the two may not grow into each other.
                let shift = v(0.018 * g + 0.008, 0.004, 0.);
                self.bar(add(lerp(a, b, 0.06), shift), add(lerp(a, b, 0.70), mul(shift, 0.7)), (0.092 + 0.038 * g) * s, (0.064 + 0.030 * g) * s, 0.06, Part::Leg);
                self.egg(add(lerp(a, b, 0.30), v(0.002, 0.012, 0.)), v(0.085 + 0.020 * g, 0.092 + 0.034 * g, 0.150), [0.; 3], 0.07, Part::Leg, true);
                if fold > 0. {
                    // Over the knee's inside, and slantwise over its front.
                    self.cuff(a, b, Cuff { t: 0.70, drop: 0.060 + 0.030 * sag, r: 0.030 + 0.014 * g, clear: 0.24 + 0.1 * sag, to: [-0.8, 0.35, 0.], wide: 105., slant: 0.045 }, Part::Leg);
                    self.cuff(a, b, Cuff { t: 0.80, drop: 0.045 + 0.020 * sag, r: 0.022 + 0.010 * g, clear: 0.20 + 0.1 * sag, to: [0.7, -0.6, 0.], wide: 85., slant: 0.030 }, Part::Leg);
                    if f.folds.unwrap_or(2) > 1 { self.cuff(a, b, Cuff { t: 0.30, drop: 0.060, r: 0.030 + 0.012 * g, clear: 0.20 + 0.1 * sag, to: [-0.9, 0.2, 0.], wide: 80., slant: 0.03 }, Part::Leg) }
                }
            }
            "knees" => {
                let k = j("calf_l");
                self.egg(add(k, v(-0.016, -0.006, 0.012)), v(0.046 + 0.018 * g, 0.050 + 0.016 * g, 0.070), [0.; 3], 0.06, Part::Leg, true);
                self.egg(add(k, v(0.006, -0.026, -0.036)), v(0.042 + 0.008 * g, 0.030 + 0.012 * g, 0.036), [0.; 3], 0.035, Part::Leg, true);
            }
            "ankles" => {
                let (a, b) = (j("calf_l"), j("foot_l"));
                self.bar(add(lerp(a, b, 0.14), v(0.002, 0.006, 0.)), add(lerp(a, b, 0.42), v(0.002, 0.012, 0.)), (0.050 + 0.018 * g) * s, (0.052 + 0.022 * g) * s, 0.05, Part::Leg);
                self.bar(add(lerp(a, b, 0.42), v(0., 0.010, 0.)), lerp(a, b, 0.84), (0.050 + 0.020 * g) * s, (0.032 + 0.014 * g) * s, 0.05, Part::Leg);
                if fold > 0. {
                    self.cuff(a, b, Cuff { t: 0.80, drop: 0.045 + 0.02 * sag, r: 0.019 + 0.010 * g, clear: 0.16 + 0.1 * sag, to: [0.35, 0.8, 0.], wide: 110., slant: 0.030 }, Part::Leg);
                    self.cuff(a, b, Cuff { t: 0.86, drop: 0.035 + 0.02 * sag, r: 0.016 + 0.008 * g, clear: 0.22 + 0.1 * sag, to: [-0.5, -0.8, 0.], wide: 75., slant: 0.015 }, Part::Leg);
                }
            }
            "arms" => {
                let (a, b) = (j("upperarm_l"), j("lowerarm_l"));
                let d = unit(sub(b, a));
                // Under the arm: toward the floor, square to it, and a little back.
                let down = unit(add([0., 0.25, -1.], mul(d, -dot([0., 0.25, -1.], d))));
                self.bar(add(lerp(a, b, 0.10), mul(down, 0.004 * s)), add(lerp(a, b, 0.78), mul(down, 0.008 * s)), (0.054 + 0.026 * g) * s, (0.044 + 0.022 * g) * s, 0.06, Part::Arm);
                if fold > 0. {
                    let mut cuts: Vec<Cut> = (0..=12).map(|i| {
                        let t = i as f32 / 12.;
                        let p = lerp(a, b, 0.10 + 0.82 * t);
                        let k = along(&[0.25, 0.80, 1., 1.05, 0.65], t);
                        let r = (0.026 + 0.016 * g) * k * s;
                        Cut { a: p, b: add(self.out(p, down), mul(down, (0.014 + 0.036 * sag * fold) * k * s - r)), ra: 0.035 * s, rb: r }
                    }).collect();
                    smooth(&mut cuts, false, 2);
                    self.hang(Roll::new(cuts, false, 0.05 * s, 0.03 * s), Part::Arm, true);
                    self.cuff(a, b, Cuff { t: 0.80, drop: 0.045 + 0.02 * sag, r: 0.020 + 0.012 * g, clear: 0.22 + 0.1 * sag, to: down, wide: 110., slant: 0.035 }, Part::Arm);
                }
            }
            "forearms" => {
                let (a, b) = (j("lowerarm_l"), j("hand_l"));
                self.bar(lerp(a, b, 0.02), lerp(a, b, 0.55), (0.044 + 0.018 * g) * s, (0.036 + 0.016 * g) * s, 0.04, Part::Arm);
                self.bar(lerp(a, b, 0.40), lerp(a, b, 0.80), (0.036 + 0.014 * g) * s, (0.027 + 0.012 * g) * s, 0.04, Part::Arm);
                if fold > 0. {
                    self.cuff(a, b, Cuff { t: 0.82, drop: 0.032 + 0.012 * sag, r: 0.013 + 0.008 * g, clear: 0.2 + 0.1 * sag, to: [0.6, 0.5, -0.6], wide: 115., slant: 0.018 }, Part::Arm);
                }
            }
            "shoulders" => {
                let a = j("upperarm_l");
                self.egg(add(lerp(neck, a, 0.62), v(0., 0.022, 0.018)), v(0.080 + 0.02 * g, 0.060 + 0.02 * g, 0.034 + 0.024 * g), [0., 16., 0.], 0.06, Part::Trunk, true);
            }
            "hump" => {
                self.egg(add(neck, v(0., 0.055 + 0.012 * g, -0.035)), v(0.095 + 0.03 * g, 0.050 + 0.030 * g, 0.080 + 0.025 * g), [-20., 0., 0.], 0.07, Part::Trunk, false);
            }
            // A head from the cage has its cheeks full by itself, and the rest in its net.
            "cheeks" | "chins" | "jowls" | "brow" if super::cast::caged(h) => {}
            "neck" => {
                let c = self.face.cm;
                let up = sub(j("head"), neck);
                // A brute's jaw lies on its neck already: there it is laid behind, or its throat would stand out past the jaw as a collar.
                let brute = super::brute::of(&h.kind).is_some();
                let (back, g) = if brute { (0.040, 0.45 * g) } else { (0., g) };
                self.bar(add(neck, v(0.022, 0.018 + back, -0.01)), add(neck, add(mul(up, 0.75), v(0.024, 0.020 + back, 0.))), (0.056 + 0.022 * g) * s, (0.048 + 0.018 * g) * s, 0.05, if super::cast::caged(h) { Part::Trunk } else { Part::Head });
                if fold <= 0. || super::cast::caged(h) { return }
                // Rolls at the nape, up under the skull.
                let n = f.folds.unwrap_or(2).clamp(1, 4);
                for i in 0..n {
                    let z = self.face.at[2] - (7.5 + 9.5 * (n - 1 - i) as f32 / n as f32 + 2.5 * sag) * c;
                    self.nape(z, (1.9 + 1.2 * g) * c, (2.2 + 1.2 * sag) * c);
                }
            }
            "chins" => {
                let n = f.folds.unwrap_or(2).clamp(1, 4);
                let c = self.face.cm;
                let chin = self.face.chin;
                // What fills the throat, back from the chin itself: that stays to be seen.
                self.egg(add(chin, [0., 5.0 * c, -2.6 * c]), [(4.2 + 1.6 * g) * c, (3.4 + 0.6 * g) * c, (2.2 + 1.8 * g) * c], [0.; 3], 0.03, Part::Head, false);
                self.egg(add(chin, [0., 0.55 * c, 0.25 * c]), [(2.1 + 0.3 * g) * c, 1.75 * c, 1.45 * c], [0.; 3], 0.009, Part::Head, false);
                if fold <= 0. { return }
                // The lowest first, the widest: a bib from ear to ear.
                let step = (2.2 + (1.3 + 1.3 * sag) * g) * c;
                for i in (0..n).rev() {
                    let k = (i + 1) as f32;
                    self.bib(Bib { from: chin[2] - 0.9 * c - step * (k - 1.) * 0.95, tip: chin[2] - 1.0 * c - step * k, r: (1.30 + 0.45 * g + 0.30 * k) * c, out: (-2.9 + 1.7 * k * (0.5 + 0.5 * g)) * c, wide: 74. + 13. * k, rise: (4.2 + 1.3 * k) * c });
                }
            }
            "jowls" => {
                let c = self.face.cm;
                let face = self.face;
                let q = |x: f32, y: f32, z: f32| on(face, h, [x, y, z]);
                let low = 1.5 * sag * fold + 0.7 * g;
                self.egg(q(5.0 + 0.45 * g, -4.2, -5.8), [(1.4 + 0.7 * g) * c, (2.6 + 0.5 * g) * c, (2.8 + 0.4 * g) * c], [0.; 3], 0.022, Part::Head, true);
                let r = (1.05 + 0.60 * g) * c;
                let cut = |a: V3, b: V3, k: f32| Cut { a, b, ra: 0.9 * c, rb: r * k };
                // From beside the chin back under the ear: its tip hangs over the jaw's edge.
                let mut cuts = vec![
                    cut(q(3.3, -7.6, -6.2), q(3.35 + 0.2 * g, -7.7, -8.6 - 0.7 * low), 0.62),
                    cut(q(4.1, -6.6, -6.2), q(4.2 + 0.5 * g, -6.6, -9.0 - low), 0.92),
                    cut(q(5.0, -4.8, -5.8), q(5.1 + 0.7 * g, -4.6, -8.8 - low), 1.1),
                    cut(q(5.7, -2.8, -5.2), q(5.9 + 0.9 * g, -2.4, -8.2 - low), 1.15),
                    cut(q(5.9, -0.8, -4.6), q(6.1 + 0.9 * g, -0.2, -7.2 - low), 0.8),
                ];
                smooth(&mut cuts, false, 1);
                self.hang(Roll::new(cuts, false, 2.4 * c, 0.28 * c), Part::Head, true);
            }
            "cheeks" => {
                let c = self.face.cm;
                let at = on(self.face, h, [4.3 + 0.35 * g, -6.4 - 0.25 * g, -4.6]);
                self.egg(at, [(1.9 + 0.6 * g) * c, (1.9 + 0.5 * g) * c, (2.2 + 0.5 * g) * c], [0.; 3], 0.016, Part::Head, true);
            }
            "brow" => {
                let c = self.face.cm;
                let cuts = (0..=8).map(|i| {
                    let t = i as f32 / 8.;
                    let x = -5.6 + 11.2 * t;
                    let y = -9.4 + 0.085 * x * x;
                    let k = along(&[0.4, 1., 0.9, 1., 0.4], t);
                    Cut { a: on(self.face, h, [x, y + 0.5, 3.4]), b: on(self.face, h, [x, y + 0.25 - 0.35 * g * k, 2.35 - 0.35 * sag * k]), ra: 0.4 * c, rb: (0.45 + 0.42 * g) * k * c }
                }).collect();
                self.hang(Roll::new(cuts, false, 1.6 * c, 0.25 * c), Part::Head, false);
            }
            _ => {
                let Some(l) = &f.lobe else { return };
                let (from, dir) = ([0, 1, 2].map(|k| l.from[k] as f32), unit([3, 4, 5].map(|k| l.from[k] as f32)));
                self.lobe((from, dir), [l.wide as f32, l.drop as f32], g, sag, l.both);
            }
        }
    }

    /// A roll at the back of the neck, from ear to ear, its tip at a height.
    fn nape(&mut self, z: f32, r: f32, drop: f32) {
        let mid = [0., self.neck[1] + 0.02 * self.s, 0.];
        let mut cuts: Vec<Cut> = (0..=16).map(|i| {
            let t = i as f32 / 16.;
            let g = 96. + 168. * t;
            let k = along(&[0.35, 0.9, 1., 0.9, 0.35], t);
            let dir = way(g);
            let up = self.out([mid[0], mid[1], z + drop], dir);
            let low = self.out([mid[0], mid[1], z], dir);
            let sink = r * 0.9 * (1. - (t.min(1. - t) / 0.2).min(1.));
            Cut { a: sub(up, mul(dir, r * 0.5 + sink)), b: sub(low, mul(dir, r * k * 0.35 + sink)), ra: r * 0.35, rb: r * k }
        }).collect();
        smooth(&mut cuts, false, 4);
        self.hang(Roll::new(cuts, false, 0.04 * self.s, 0.004 * self.s), Part::Head, false);
    }

    /// A roll under the chin, from under one ear to the other, lying on the one before it.
    fn bib(&mut self, l: Bib) {
        self.seed += 1;
        let seed = self.seed;
        let y = self.face.chin[1] + 5.6 * self.face.cm;
        let front = { let p = self.face.chin; let q = self.out([0., y, p[2]], [0., -1., 0.]); y - q[1] };
        let mut cuts: Vec<Cut> = (0..=18).map(|i| {
            let x = i as f32 / 9. - 1.;
            let dir = way(x * l.wide);
            let k = along(&[0.40, 0.80, 0.98, 1., 0.98, 0.80, 0.40], (x + 1.) / 2.) * (1. + 0.1 * lumps([x.abs() * 3., 1., 0.5], seed));
            let (from, tip) = (l.from + l.rise * x * x, l.tip + l.rise * x * x);
            let r = l.r * k;
            let up = self.out([0., y, from], dir);
            let low = self.out([0., y, tip], dir);
            // It hangs from the jaw: no farther in than what is above it, unless the chest under it is farther out.
            let far = |p: V3| dot(sub(p, [0., y, p[2]]), dir);
            let reach = far(low).max(front * (1. - 0.12 * x * x) + l.out).max(far(up) - r);
            let sink = r * 1.1 * (1. - ((1. - x.abs()) / 0.25).min(1.));
            // Out from under what is over it, or the two are one smooth slope with no crease.
            let deep = (far(up) - r * 1.35).min(reach - r * 1.1);
            Cut { a: add([0., y, from], mul(dir, deep - sink)), b: add([0., y, tip], mul(dir, reach - r * 0.35 - sink)), ra: r * 0.45, rb: r }
        }).collect();
        smooth(&mut cuts, false, 3);
        let c = self.face.cm;
        self.hang(Roll::new(cuts, false, 0.45 * c, 0.30 * c), Part::Head, false);
    }

    /// One hanging lobe anywhere: as wide as it is told, hanging toward the floor.
    fn lobe(&mut self, (from, dir): (V3, V3), [wide, drop]: [f32; 2], much: f32, sag: f32, both: bool) {
        let side = cross(dir, [0., 0., 1.]);
        let side = if len(side) < 0.1 { [1., 0., 0.] } else { unit(side) };
        let at = self.out(from, dir);
        let r = wide * 0.28 * (0.5 + 0.5 * much);
        let cuts = (0..=10).map(|i| {
            let t = i as f32 / 10.;
            let k = along(&[0.4, 0.9, 1., 0.9, 0.4], t);
            let p = add(at, mul(side, (t - 0.5) * (wide - 2. * r * 0.4).max(0.)));
            // Back onto the skin beside it.
            let p = self.out(sub(p, mul(dir, len(sub(at, from)))), dir);
            Cut { a: sub(p, mul(dir, r * 0.5)), b: add(p, add([0., 0., -drop * k], mul(dir, r * k * (0.1 + 0.4 * sag)))), ra: r * 0.45, rb: r * k }
        }).collect();
        self.hang(Roll::new(cuts, false, r * 1.6, r * 0.12), Part::Trunk, both);
    }
}

/// All the flesh a body is told of, what goes with its weight first, each place once: said again, the later one is meant.
fn said(h: &HumanRecipe) -> Vec<Fat> {
    let mut all: Vec<Fat> = Vec::new();
    let over = (h.weight - 1.).max(0.);
    if over > 1e-6 {
        all.push(Fat { at: "all".into(), much: over, sag: 0.35 + 0.3 * h.old() as f64, folds: None, lobe: None, span: Default::default() });
    }
    all.extend(h.fat.iter().cloned());
    let mut said: Vec<Fat> = Vec::new();
    for f in all {
        let many: Vec<Fat> = if f.at == "all" { ALL.iter().map(|(n, k)| Fat { at: n.to_string(), much: f.much * k, ..f.clone() }).collect() } else { vec![f] };
        for f in many {
            if f.lobe.is_none() { said.retain(|x| x.at != f.at) }
            said.push(f);
        }
    }
    // A brute's limbs and back are of muscle, however heavy it is: there only what the recipe says is laid.
    if super::brute::of(&h.kind).is_some() {
        said.retain(|x| h.fat.iter().any(|f| f.at == x.at || f.at == "all") || !matches!(x.at.as_str(), "arms" | "forearms" | "shoulders" | "back" | "thighs" | "knees" | "ankles" | "hips" | "seat" | "hump" | "chest"));
    }
    said.sort_by_key(|f| ALL.iter().position(|a| a.0 == f.at).unwrap_or(ALL.len()));
    said
}

/// What of it a head from the cage has in its own net.
pub fn heavy(h: &HumanRecipe) -> super::chins::Heavy {
    let mut all = said(h);
    let mut of = |n: &str| all.iter().position(|f| f.at == n).map(|i| all.swap_remove(i));
    super::chins::Heavy { chins: of("chins"), neck: of("neck"), jowls: of("jowls"), brow: of("brow"), short: super::brute::of(&h.kind).is_some() }
}

/// The pieces of a body with its flesh laid on.
pub fn lay(h: &HumanRecipe, b: &Bones, face: &Face, pieces: Vec<Piece>) -> Vec<Piece> {
    let said = said(h);
    if said.is_empty() { return pieces }
    let (s, neck) = (scale(b), b.at("neck_01"));
    let bent = super::brute::of(&h.kind).map(|_| super::sinew::Spine::new(b));
    let mut body = Body { pieces, field: None, b, face, s, neck, bent, y: b.at("spine_03")[1], fork: (neck[2] - b.at("thigh_l")[2]) / s + 0.005, seed: 0 };
    for f in &said {
        body.lay(h, f);
    }
    // Fat is not even under the skin.
    let most = said.iter().map(|f| f.much).fold(0., f64::max).min(1.2) as f32;
    let (high, top) = (0.0030 * most * s, neck[2]);
    let hand = b.at("hand_l")[0] * 0.92;
    body.put(Shape::Lump(Form::Egg { at: [0., body.y, top * 0.5], r: [0.55 * s, 0.6 * s, top * 0.52], turn: rows([0.; 3]) }), What::Press(Press(std::sync::Arc::new(move |p| {
        let k = ((p[2] / s - 0.16) / 0.2).clamp(0., 1.) * ((top - p[2]) / (0.06 * s)).clamp(0., 1.) * ((hand - p[0].abs()) / (0.05 * s)).clamp(0., 1.);
        if k <= 0. { return 0. }
        let q = [p[0].abs() / s, p[1] / s, p[2] / s];
        high * k * (lumps(mul(q, 19.), 1) + 0.45 * lumps(mul(q, 46.), 2))
    }))), Part::Trunk, false);
    body.pieces
}
