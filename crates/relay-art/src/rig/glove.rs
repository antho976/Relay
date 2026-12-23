//! Gloves made on the hands that wear them: `f.gloves(...)`. The hand is laid out straight with its
//! fingers apart; there each finger is measured and becomes one clean tube, the palm and the wrist
//! one smooth form, and all of it melted together one sheet of leather. That is cut, hemmed and sewn,
//! and laid back on the hand as it is at rest by the weights of the skin in it, so it bends as that does
//! and what the hand holds ([`super::grip`]) is held by the glove.

use super::fitted::trim::{band, stitches, strap, turn, Band, Track};
use super::fitted::{ease, least, Bits, Fitted, Limb, Mats, Of, Over, ROWS};
use super::hand::{slots, Digits, Hand};
use super::math::{between, invert, Trs};
use super::shoe::said;
use super::{blend, grow, hang_on, Figure, Hang};
use crate::recipe::GlovesRecipe;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, Xf, V3};
use relay_mesh::Mesh;
use std::collections::HashMap;
use std::f32::consts::TAU;
use std::sync::Arc;

/// What a kind is before a word of it is said again. Lengths are those of a palm of 8.6 cm.
#[derive(Clone, Copy)]
pub struct Kind {
    pub name: &'static str,
    pub also: &'static [&'static str],
    thick: f32,
    cuff: f32,
    flare: f32,
    fingers: f32,
    /// How it ends on the arm.
    end: End,
    /// One pouch for four fingers.
    mitt: bool,
    pads: bool,
    straps: u32,
}

#[derive(Clone, Copy, PartialEq)]
enum End {
    /// The glove itself, hemmed.
    Hem,
    /// A stiff cuff that opens like a funnel.
    Flared,
    /// A knitted one.
    Ribbed,
}

pub const KINDS: &[Kind] = &[
    Kind { name: "fitted", also: &["glove", "leather", "dress"], thick: 0.0012, cuff: 0.042, flare: 0.002, fingers: 1., end: End::Hem, mitt: false, pads: false, straps: 0 },
    Kind { name: "fingerless", also: &["half", "archer"], thick: 0.0013, cuff: 0.036, flare: 0.002, fingers: 0.42, end: End::Hem, mitt: false, pads: false, straps: 0 },
    Kind { name: "work", also: &["combat", "riding"], thick: 0.0020, cuff: 0.050, flare: 0.004, fingers: 1., end: End::Hem, mitt: false, pads: true, straps: 1 },
    Kind { name: "gauntlet", also: &["cuffed", "long"], thick: 0.0016, cuff: 0.125, flare: 0.032, fingers: 1., end: End::Flared, mitt: false, pads: false, straps: 0 },
    Kind { name: "mitten", also: &["mitt", "winter"], thick: 0.0042, cuff: 0.060, flare: 0.001, fingers: 1., end: End::Ribbed, mitt: true, pads: false, straps: 0 },
];

pub fn kind(name: &str) -> Option<&'static Kind> {
    KINDS.iter().find(|k| k.name == name || k.also.contains(&name))
}

/// A glove's measures for one hand, metres.
struct Design {
    thick: f32,
    cuff: f32,
    flare: f32,
    fingers: f32,
    end: End,
    mitt: bool,
    pads: bool,
    straps: u32,
    stitch: bool,
    /// How far apart its points are.
    cell: f32,
    /// How thick what is seen of its edges is.
    hem: f32,
}

/// Fingers straight on from the palm and apart, so that nothing of one is near another.
const APART: Digits = [[2., -8., 0., 0., 0.], [0., 11., 0., 0., 0.], [0., 1., 0., 0., 0.], [0., 8., 0., 0., 0.], [0., 21., 0., 0., 0.]];
const TOGETHER: Digits = [[0., 0., 0., 0., 0.]; 5];

/// A finger as a tube: places along its middle and how thick it is there.
struct Tube {
    at: Vec<(V3, f32)>,
    /// How far along each place is, from the knuckle.
    far: Vec<f32>,
    /// To the end of the finger.
    long: f32,
    /// Its back, and to the thumb's side of it.
    back: V3,
    side: V3,
}

impl Tube {
    /// How far a place is from its surface, how far along it, and what of its middle it is nearest to.
    fn near(&self, p: V3) -> (f32, f32, V3) {
        let mut best = (f32::MAX, 0., [0.; 3]);
        for i in 1..self.at.len() {
            let ((a, ra), (b, rb)) = (self.at[i - 1], self.at[i]);
            let (d, t) = super::check::to_segment(p, a, b);
            let d = d - (ra + (rb - ra) * t);
            if d < best.0 { best = (d, self.far[i - 1] + (self.far[i] - self.far[i - 1]) * t, lerp(a, b, t)) }
        }
        best
    }

    fn ahead(&self, i: usize) -> V3 {
        let n = self.at.len() - 1;
        unit(sub(self.at[(i + 1).min(n)].0, self.at[i.min(n - 1)].0))
    }

    fn place(&self, s: f32) -> (V3, f32, V3) {
        let i = self.far.partition_point(|x| *x < s).clamp(1, self.at.len() - 1);
        let t = ((s - self.far[i - 1]) / (self.far[i] - self.far[i - 1]).max(1e-9)).clamp(0., 1.);
        (lerp(self.at[i - 1].0, self.at[i].0, t), self.at[i - 1].1 + (self.at[i].1 - self.at[i - 1].1) * t, self.ahead(i - 1))
    }
}

/// What was felt round a finger at one place: how far along that is, how thick it is there, its middle, and how thick where it is thickest.
type Felt = (f32, f32, [f32; 2], f32);

/// A hand laid out: x to its thumb's side, y ahead along its fingers, z out of its back, from the wrist.
struct Laid {
    k: f32,
    /// What takes each bone's skin there from where it is at rest.
    by: Vec<Xf>,
    /// The skin there, with what holds it, and whose each of its triangles is: a finger's, by its number, or none's.
    skin: Figure,
    tree: Bvh,
    whose: Vec<Option<u8>>,
    /// Whether left and right are turned over there.
    flip: bool,
    tubes: [Option<Tube>; 5],
    /// The palm and the arm: how far the skin is from a line through them.
    limb: Limb,
    mid: Vec<[f32; 2]>,
    /// The knuckles' places, from the thumb's side.
    row: Vec<[f32; 2]>,
    /// How far up the arm there is skin.
    up: f32,
}

fn straight(p: &[(f32, f32)]) -> (f32, f32) {
    let n = p.len() as f32;
    let (x, y) = p.iter().fold((0., 0.), |a, b| (a.0 + b.0 / n, a.1 + b.1 / n));
    let (a, b) = p.iter().fold((0., 0.), |s, q| (s.0 + (q.0 - x) * (q.1 - y), s.1 + (q.0 - x).powi(2)));
    let m = if b > 1e-12 { a / b } else { 0. };
    (y - m * x, m)
}

impl Laid {
    fn new(f: &Figure, g: &[Trs], hand: &Hand, body: &Figure, mitt: bool, whole: bool) -> Result<Laid, String> {
        let k = hand.k;
        let wrist = hand.rest.t;
        let rows = [hand.thumb, hand.ahead, mul(hand.palm, -1.)];
        let moves = hand.moves(if mitt { &TOGETHER } else { &APART });
        let slot = slots(f, hand.joint, &hand.digits);
        // The arm in line with the hand.
        let elbow = f.joints[hand.joint].parent.map_or(sub(wrist, mul(hand.ahead, 0.25 * k)), |p| g[p].t);
        let arm = Trs { t: [0.; 3], r: between(unit(sub(wrist, elbow)), hand.ahead), s: [1.; 3] };
        let local = |t: &Trs| -> Xf {
            let m = t.then(&Trs::at(mul(wrist, -1.))).xf();
            Xf(std::array::from_fn(|r| std::array::from_fn(|c| (0..3).map(|i| rows[r][i] as f64 * m.0[i][c]).sum())))
        };
        let by: Vec<Xf> = slot.iter().map(|s| local(match s { Some(0) => &Trs::HERE, Some(s) => &moves[*s as usize], None => &arm })).collect();
        // ---- its skin, that of the arm below the elbow with it
        let own: Vec<bool> = (0..f.joints.len()).map(|j| slot[j].is_some() || f.joints[hand.joint].parent.is_some_and(|p| j == p || f.joints[j].parent == Some(p) && !super::motion::under(f, hand.joint, j))).collect();
        let mut to = vec![u32::MAX; body.mesh.vertices()];
        let mut skin = Figure::default();
        let mut at: Vec<V3> = Vec::new();
        let mut tris: Vec<[u32; 3]> = Vec::new();
        for t in body.mesh.tris() {
            if !t.iter().all(|v| body.skin[*v as usize].iter().map(|(j, w)| if own[*j as usize] { *w } else { 0. }).sum::<f32>() > 0.55) { continue }
            tris.push(t.map(|v| {
                if to[v as usize] == u32::MAX {
                    to[v as usize] = at.len() as u32;
                    at.push(blend(&by, &body.skin[v as usize]).point(body.mesh.positions[v as usize]));
                    skin.skin.push(body.skin[v as usize]);
                }
                to[v as usize]
            }));
        }
        if tris.len() < 40 { return Err(format!("no skin is on {}", f.joints[hand.joint].name)) }
        let up = -at.iter().fold(0f32, |a, p| a.min(p[1]));
        skin.mesh = Mesh::from_triangles(at, &tris);
        let tree = Bvh::of(&skin.mesh);
        let whose = tris.iter().map(|t| {
            let mut much = [0f32; 6];
            t.iter().for_each(|v| skin.skin[*v as usize].iter().filter(|h| h.1 > 0.).for_each(|(j, w)| much[match slot[*j as usize] { Some(s) if s > 0 => (s as usize - 1) / 3, _ => 5 }] += w));
            (0..6).max_by(|a, b| much[*a].total_cmp(&much[*b])).filter(|d| *d < 5).map(|d| d as u8)
        }).collect();
        // ---- the fingers
        let base = |i: usize| -> V3 { by[i].point(g[i].t) };
        let tubes: [Option<Tube>; 5] = std::array::from_fn(|d| {
            let finger = hand.digits[d].as_ref()?;
            let n = finger.joints.len();
            let mut b: Vec<V3> = finger.joints.iter().map(|j| base(*j)).collect();
            let last = finger.joints[n - 1];
            b.push(by[last].point(add(finger.at[n], wrist)));
            let along = unit(sub(b[n], b[usize::from(d == 0 && n > 1)]));
            let flex = { let x = by[finger.joints[0]]; sub(x.point(add(wrist, finger.flex)), x.point(wrist)) };
            let back = mul(unit(cross(flex, along)), -1.);
            // Out of its back whichever way its bones say it bends.
            let back = if d > 0 && back[2] < 0. { mul(back, -1.) } else { back };
            let side = { let s = unit(cross(along, back)); if d > 0 && s[0] < 0. { mul(s, -1.) } else { s } };
            let mut far = vec![0f32];
            b.windows(2).for_each(|w| far.push(far[far.len() - 1] + len(sub(w[1], w[0]))));
            let long = far[n];
            let guess = finger.thick.clamp(0.005 * k, 0.014 * k);
            // Felt at some places along it, but not where it grows out of the palm.
            let mut felt: Vec<Felt> = Vec::new();
            for i in usize::from(d == 0 && n > 1)..n {
                let u = unit(sub(b[i + 1], b[i]));
                let (x, z) = (unit(sub(side, mul(u, dot(side, u)))), unit(sub(back, mul(u, dot(back, u)))));
                for t in if i == 0 { [0.62, 0.74, 0.86] } else if i + 1 == n { [0.12, 0.30, 0.48] } else { [0.2, 0.5, 0.8] } {
                    let c = lerp(b[i], b[i + 1], t);
                    let hits: Vec<[f32; 2]> = (0..24).filter_map(|a| {
                        let (s, o) = (a as f32 / 24. * TAU).sin_cos();
                        let way = add(mul(x, s), mul(z, o));
                        tree.ray(c, way, guess * 2.1).map(|h| [s * h.t, o * h.t])
                    }).collect();
                    if hits.len() < 13 { continue }
                    let of = |i: usize| { let mut v: Vec<f32> = hits.iter().map(|h| h[i]).collect(); v.sort_unstable_by(f32::total_cmp); (v[0] + v[v.len() - 1]) / 2. };
                    let m = [of(0), of(1)];
                    let mut r: Vec<f32> = hits.iter().map(|h| (h[0] - m[0]).hypot(h[1] - m[1])).collect();
                    r.sort_unstable_by(f32::total_cmp);
                    felt.push((far[i] + (far[i + 1] - far[i]) * t, r[r.len() / 2], m, r[r.len() * 9 / 10]));
                }
            }
            // A straight taper through what was felt, and a little of its own shape on it.
            let fit = |v: &dyn Fn(&Felt) -> f32| if felt.len() < 2 { (v(felt.first().unwrap_or(&(0., guess, [0.; 2], guess))), 0.) } else { straight(&felt.iter().map(|x| (x.0, v(x))).collect::<Vec<_>>()) };
            let (r0, r1) = fit(&|x| x.1);
            let r1 = r1.clamp(-0.12, 0.);
            let mean = if felt.is_empty() { guess } else { felt.iter().map(|x| x.1).sum::<f32>() / felt.len() as f32 };
            let r0 = if felt.is_empty() { guess } else { r0.clamp(mean * 0.8, mean * 1.45) };
            let ([x0, x1], [z0, z1]) = (fit(&|x| x.2[0]).into(), fit(&|x| x.2[1]).into());
            let r = |s: f32| {
                let own = felt.iter().map(|q| { let w = (-((q.0 - s) / (0.011 * k)).powi(2)).exp(); (w, w * (if whole { q.1 } else { q.3 })) }).fold((1e-3, 1e-3 * (r0 + r1 * s)), |a, b| (a.0 + b.0, a.1 + b.1));
                let own = (own.1 / own.0).min((r0 + r1 * s) * 1.25);
                let m = r0 + r1 * s;
                if whole { m + (own - m) * 0.3 } else { m.max(own) }
            };
            let end = r(long) * 0.93;
            let to = (long - end).max(long * 0.5);
            let mut at = Vec::new();
            let mut way = Vec::new();
            let steps = 9;
            for i in 0..=steps {
                let s = to * i as f32 / steps as f32;
                let j = far.partition_point(|x| *x <= s).clamp(1, n);
                let c = lerp(b[j - 1], b[j], (s - far[j - 1]) / (far[j] - far[j - 1]).max(1e-9));
                let m = s.max(felt.first().map_or(0., |x| x.0));
                at.push((add(c, add(mul(side, (x0 + x1 * m).clamp(-0.4 * guess, 0.4 * guess)), mul(back, (z0 + z1 * m).clamp(-0.6 * guess, 0.6 * guess)))), if i == steps { end } else { r(s) }));
                way.push(s);
            }
            Some(Tube { at, far: way, long, back, side })
        });
        // ---- the palm and the arm
        let mut row: Vec<[f32; 2]> = tubes[1..].iter().flatten().map(|t| [t.at[0].0[0], t.at[0].0[1]]).collect();
        if row.is_empty() { return Err(format!("{} has no fingers: skeleton(fingers=True), or human()", f.joints[hand.joint].name)) }
        row.sort_by(|a, b| a[0].total_cmp(&b[0]));
        let ends = [row[0][0], row[row.len() - 1][0]];
        let z: f32 = tubes[1..].iter().flatten().map(|t| t.at[0].0[2]).sum::<f32>() / row.len() as f32;
        let most = row.iter().map(|x| x[1]).fold(0f32, f32::max);
        let from = -up.min(0.21 * k);
        let edge = tubes[1..].iter().flatten().map(|t| t.at[0].1).fold(0f32, f32::max);
        let wide = (ends[1] - ends[0]) / 2. + edge * 0.96;
        let middle = |y: f32| -> [f32; 2] { let t = ease(y / most); [(ends[0] + ends[1]) / 2. * t, z * t] };
        // The middle of what is round it, evened along.
        let ys: Vec<f32> = (0..ROWS).map(|i| from + (most - from) * i as f32 / (ROWS - 1) as f32).collect();
        let feel = |c: [f32; 2], y: f32, a: f32, most: f32| tree.ray([c[0], y, c[1]], [a.sin(), 0., a.cos()], most).map(|h| h.t);
        let mut mid: Vec<[f32; 2]> = ys.par_iter().map(|y| {
            let mut c = middle(*y);
            for _ in 0..2 {
                let across = |a: f32, w: f32| -> f32 { let (p, q) = (feel(c, *y, a, w), feel(c, *y, a + TAU / 2., w)); match (p, q) { (Some(p), Some(q)) => (p - q) / 2., _ => 0. } };
                // To the side only as far as the palm is wide: the thumb is none of it.
                c = [c[0] + if *y < 0.12 * most { across(TAU / 4., 0.07 * k) } else { 0. }, c[1] + across(0., 0.05 * k)];
            }
            c
        }).collect();
        for _ in 0..5 { let was = mid.clone(); for i in 1..ROWS - 1 { mid[i] = [0, 1].map(|c| (was[i - 1][c] + 2. * was[i][c] + was[i + 1][c]) / 4.) } }
        let center = |y: f32| { let t = ((y - from) / (most - from)).clamp(0., 1.) * (ROWS - 1) as f32; let i = (t.floor() as usize).min(ROWS - 2); let u = t - i as f32; [0, 1].map(|c| mid[i][c] + (mid[i + 1][c] - mid[i][c]) * u) };
        let felt = |y: f32, a: f32| {
            let c = center(y);
            // In the palm no further to a side than its knuckles are.
            let side = wide + 0.05 * k * (1. - ease(y / (0.35 * most)));
            feel(c, y, a, 0.09 * k).or(Some(0.09 * k)).map(|r| r.min(side / a.sin().abs().max(1e-3))).filter(|r| *r < 0.085 * k)
        };
        let mut limb = Limb::new(from, most, 0.022 * k, 5, felt);
        // Evened out it cuts into what stands out, as the bone at a wrist does: so much further out there.
        for _ in 0..2 {
            let own = limb.clone();
            let more = Limb::new(from, most, 0., 2, |y, a| Some(felt(y, a).map_or(0., |r| (r - own.at(y, a)).clamp(0., 0.004 * k))));
            limb.r.iter_mut().zip(&more.r).for_each(|(r, m)| *r += m * 1.3);
        }
        let flip = Xf(std::array::from_fn(|r| [rows[r][0] as f64, rows[r][1] as f64, rows[r][2] as f64, 0.])).determinant() < 0.;
        Ok(Laid { k, by, skin, tree, whose, flip, tubes, limb, mid, row, up })
    }

    fn middle(&self, y: f32) -> [f32; 2] {
        let (a, b) = (self.limb.from, self.limb.to);
        let t = ((y - a) / (b - a)).clamp(0., 1.) * (ROWS - 1) as f32;
        let i = (t.floor() as usize).min(ROWS - 2);
        [0, 1].map(|c| self.mid[i][c] + (self.mid[i + 1][c] - self.mid[i][c]) * (t - i as f32))
    }

    /// How far ahead the knuckles are at a place across the hand.
    fn knuckle(&self, x: f32) -> f32 {
        let r = &self.row;
        let i = r.partition_point(|q| q[0] < x);
        if i == 0 { return r[0][1] }
        if i == r.len() { return r[i - 1][1] }
        let (a, b) = (r[i - 1], r[i]);
        a[1] + (b[1] - a[1]) * (x - a[0]) / (b[0] - a[0]).max(1e-6)
    }

    /// Which finger a place is on. The skin at the root of a thumb is the palm's far along it.
    fn finger(&self, p: V3) -> Option<usize> {
        self.own(p).or_else(|| self.tubes[0].as_ref().map(|t| (t, t.near(p))).filter(|(t, n)| n.0 < 0.008 * self.k && n.1 > t.long * 0.55).map(|_| 0))
    }

    /// Whose the skin nearest to a place is.
    fn own(&self, p: V3) -> Option<usize> { self.tree.nearest(p, 0.05 * self.k).and_then(|(_, _, t)| self.whose[t as usize]).map(usize::from) }

    /// How far along a finger a glove goes that covers a share of it. A thumb's first bone is in the palm: its share is of the rest.
    fn stop(&self, i: usize, share: f32) -> f32 { self.tubes[i].as_ref().map_or(0., |t| t.long * if i == 0 { 0.5 + 0.5 * share } else { share }) }

    /// A place on the skin round the palm or the arm, `out` from it.
    fn round(&self, y: f32, a: f32, out: f32) -> V3 {
        let c = self.middle(y);
        let r = self.limb.at(y, a) + out;
        [c[0] + a.sin() * r, y, c[1] + a.cos() * r]
    }

    /// Back to where the hand is at rest.
    fn world(&self, p: V3, h: &Hang) -> V3 { invert(&blend(&self.by, h)).point(p) }
}

/// The form a glove has: how far a place is from its surface, below zero inside.
struct Form<'a> {
    l: &'a Laid,
    d: &'a Design,
    /// Between the fingers of a mitten, so that it has no valleys.
    more: Vec<Tube>,
}

impl Form<'_> {
    /// How far a place is from the palm and the arm, and the way out of them there.
    fn palm(&self, p: V3) -> (f32, V3) {
        let (l, k) = (self.l, self.l.k);
        let c = l.middle(p[1]);
        let (x, z) = (p[0] - c[0], p[2] - c[1]);
        // Full over the knuckles, then round and down to where the fingers part.
        let end = l.knuckle(p[0]) - 0.004 * k;
        let r = l.limb.at(p[1], x.atan2(z)) * (1. - (0.03 + 0.01 * (x / x.hypot(z).max(1e-6)).powi(2)) * ease((p[1] - end) / (0.034 * k) + 1.)) + self.d.thick + self.d.flare * ease((-p[1] - 0.25 * self.d.cuff) / (0.75 * self.d.cuff).max(1e-3)) * f32::from(u8::from(self.d.end == End::Hem));
        let far = x.hypot(z);
        let over = (p[1] - end).max(0.) / (0.019 * k);
        let way = unit([x / r, over, z / r]);
        if over > 0. { (((far / r).hypot(over) - 1.) * r.min(0.02 * k), way) } else { (far - r, way) }
    }

    fn at(&self, p: V3) -> f32 {
        let (l, k) = (self.l, self.l.k);
        let soft = if self.d.mitt { 0.016 } else { 0.0045 } * k;
        let (mut d, mut out) = (f32::MAX, [0.; 3]);
        for t in l.tubes[1..].iter().flatten().chain(&self.more) {
            let n = t.near(p);
            d = least(d, n.0 - self.d.thick, soft);
            // Out of the fingers here: of each by how near it is, so that it does not turn at once between two.
            out = add(out, mul(unit([p[0] - n.2[0], 0., p[2] - n.2[2]]), (-n.0 / (0.004 * k)).clamp(-30., 30.).exp()));
        }
        // Rounded where they meet at an angle, as between two fingers; where a finger lies on along the
        // palm's own side, that would only heap it up over the knuckle.
        let (palm, way) = self.palm(p);
        let turn = ease((0.95 - dot(way, unit(out))) / 0.8);
        d = least(d, palm, if self.d.mitt { 0.026 } else { 0.014 } * k * (0.3 + 0.7 * turn));
        if let Some(t) = &l.tubes[0] { d = least(d, t.near(p).0 - self.d.thick, 0.016 * k) }
        d
    }

    /// The way out at a place.
    fn out(&self, p: V3) -> (f32, V3) {
        let e = 0.0006 * self.l.k;
        let g: V3 = std::array::from_fn(|i| { let (mut a, mut b) = (p, p); a[i] += e; b[i] -= e; (self.at(a) - self.at(b)) / (2. * e) });
        (self.at(p), g)
    }

    /// The nearest place on it, and the way out there.
    fn onto(&self, mut p: V3) -> (V3, V3) {
        let mut n = [0., 0., 1.];
        for _ in 0..4 {
            let (d, g) = self.out(p);
            let l = dot(g, g);
            if l < 0.02 { break }
            p = sub(p, mul(g, (d / l).clamp(-0.02 * self.l.k, 0.02 * self.l.k)));
            n = unit(g);
        }
        (p, n)
    }
}

/// A sheet of triangles that can be cut along a line.
struct Sheet {
    at: Vec<V3>,
    tris: Vec<[u32; 3]>,
    of: Vec<Of>,
}

impl Sheet {
    /// The surface of a form, its points `cell` apart, open behind `low`.
    fn new(f: &Form, low: f32) -> Result<Sheet, String> {
        let l = f.l;
        let cell = f.d.cell;
        let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
        let mut take = |p: V3, r: f32| (0..3).for_each(|k| { lo[k] = lo[k].min(p[k] - r); hi[k] = hi[k].max(p[k] + r); });
        for (p, r) in l.tubes.iter().flatten().chain(&f.more).flat_map(|t| &t.at) { take(*p, r + f.d.thick + 0.003 * l.k) }
        for i in 0..=12 { for a in 0..24 { take(l.round(low + (l.limb.to - low) * i as f32 / 12., a as f32 / 24. * TAU, f.d.thick + f.d.flare), 0.004 * l.k) } }
        lo[1] = low;
        let lo = [lo[0] - cell, lo[1], lo[2] - cell];
        let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] - lo[k]) / cell).ceil() as usize + 3);
        if n.iter().product::<usize>() > 6_000_000 { return Err("its hand is too large for its fingers to be made".into()) }
        let at = |i: usize| -> V3 { [lo[0] + (i % n[0]) as f32 * cell, lo[1] + (i / n[0] % n[1]) as f32 * cell, lo[2] + (i / n[0] / n[1]) as f32 * cell] };
        let grid: Vec<f32> = (0..n.iter().product::<usize>()).into_par_iter().with_min_len(512).map(|i| f.at(at(i))).collect();
        let (pos, quads) = grow::net(&grid, n, lo, cell);
        let (mut pos, quads, _) = grow::whole(pos, quads);
        if quads.is_empty() { return Err("no skin is on its hand".into()) }
        let mut near: Vec<Vec<u32>> = vec![Vec::new(); pos.len()];
        for q in &quads { for k in 0..4 { let (a, b) = (q[k], q[(k + 1) % 4]); near[a as usize].push(b); near[b as usize].push(a); } }
        near.iter_mut().for_each(|n| { n.sort_unstable(); n.dedup() });
        for _ in 0..3 {
            pos = pos.par_iter().zip(&near).with_min_len(64).map(|(p, n)| {
                let m = lerp(*p, mul(n.iter().fold([0.; 3], |s, i| add(s, pos[*i as usize])), 1. / n.len().max(1) as f32), 0.6);
                f.onto(m).0
            }).collect();
        }
        // Each quad cut where that folds it least.
        let tris: Vec<[u32; 3]> = quads.iter().flat_map(|q| {
            let p = q.map(|v| pos[v as usize]);
            if len(sub(p[0], p[2])) <= len(sub(p[1], p[3])) { [[q[0], q[1], q[2]], [q[0], q[2], q[3]]] } else { [[q[0], q[1], q[3]], [q[1], q[2], q[3]]] }
        }).collect();
        let of = vec![Of::Upper; tris.len()];
        Ok(Sheet { at: pos, tris, of })
    }

    /// Cut along where `g` is 0; how much it is at each point, 0 for those on the line.
    fn cut(&mut self, g: &dyn Fn(V3) -> f32) -> Vec<f32> {
        let mut s: Vec<f32> = self.at.iter().map(|p| g(*p)).collect();
        // A point beside the line goes onto it, or there would be slivers.
        let mut to: Vec<Option<(f32, V3)>> = vec![None; s.len()];
        for t in &self.tris {
            for k in 0..3 {
                let (a, b) = (t[k] as usize, t[(k + 1) % 3] as usize);
                if s[a] * s[b] >= 0. { continue }
                let x = s[a] / (s[a] - s[b]);
                for (v, w, x) in [(a, b, x), (b, a, 1. - x)] { if x < 0.28 && to[v].is_none_or(|o| x < o.0) { to[v] = Some((x, lerp(self.at[v], self.at[w], x))) } }
            }
        }
        to.iter().enumerate().filter_map(|(i, t)| Some((i, (*t)?.1))).for_each(|(i, p)| { self.at[i] = p; s[i] = 0. });
        let mut made: HashMap<(u32, u32), u32> = HashMap::new();
        let (mut tris, mut of) = (Vec::with_capacity(self.tris.len()), Vec::with_capacity(self.tris.len()));
        for (t, o) in self.tris.iter().zip(&self.of) {
            let v = t.map(|v| s[v as usize]);
            if v.iter().all(|x| *x >= 0.) || v.iter().all(|x| *x <= 0.) { tris.push(*t); of.push(*o); continue }
            let mut both: [Vec<u32>; 2] = [Vec::new(), Vec::new()];
            for k in 0..3 {
                let (a, b) = (t[k], t[(k + 1) % 3]);
                let (x, y) = (v[k], v[(k + 1) % 3]);
                if x >= 0. { both[0].push(a) }
                if x <= 0. { both[1].push(a) }
                if x * y < 0. {
                    let m = *made.entry((a.min(b), a.max(b))).or_insert_with(|| { self.at.push(lerp(self.at[a as usize], self.at[b as usize], x / (x - y))); self.at.len() as u32 - 1 });
                    both.iter_mut().for_each(|p| p.push(m));
                }
            }
            for p in both { for k in 2..p.len() { tris.push([p[0], p[k - 1], p[k]]); of.push(*o) } }
        }
        s.resize(self.at.len(), 0.);
        (self.tris, self.of) = (tris, of);
        s
    }

    /// Which side of a line it was cut along each triangle is on.
    fn sides(&self, s: &[f32]) -> Vec<bool> {
        self.tris.iter().map(|t| t.iter().map(|v| s[*v as usize]).fold(0f32, |a, b| if b.abs() > a.abs() { b } else { a }) > 0.).collect()
    }

    /// Only what of it is where `g` is above 0; the edges that leaves, each a ring of points in order.
    fn keep(&mut self, g: &dyn Fn(V3) -> f32) -> Vec<Vec<u32>> {
        let s = self.cut(g);
        let on = self.sides(&s);
        let mut i = 0;
        self.tris.retain(|_| { i += 1; on[i - 1] });
        i = 0;
        self.of.retain(|_| { i += 1; on[i - 1] });
        let there: std::collections::HashSet<(u32, u32)> = self.tris.iter().flat_map(|t| [(t[0], t[1]), (t[1], t[2]), (t[2], t[0])]).collect();
        let mut next: std::collections::BTreeMap<u32, u32> = there.iter().filter(|(a, b)| !there.contains(&(*b, *a))).map(|(a, b)| (*a, *b)).collect();
        let mut rings = Vec::new();
        while let Some((&a, _)) = next.first_key_value() {
            let mut ring = vec![a];
            let mut at = a;
            while let Some(b) = next.remove(&at) { if b == a { break } ring.push(b); at = b }
            if ring.len() > 5 { rings.push(ring) }
        }
        rings
    }

    /// What of it is where `g` is above 0 is a piece of its own on the rest, `high` over it.
    fn piece(&mut self, g: &dyn Fn(V3) -> f32, high: f32, of: Of, up: &mut HashMap<u32, f32>) {
        let s = self.cut(g);
        let on = self.sides(&s);
        if !on.contains(&true) || !on.contains(&false) { return }
        let mut line: Vec<(u32, u32)> = Vec::new();
        let whose: HashMap<(u32, u32), bool> = self.tris.iter().zip(&on).flat_map(|(t, on)| (0..3).map(move |k| ((t[k], t[(k + 1) % 3]), *on))).collect();
        whose.iter().filter(|(e, on)| **on && whose.get(&(e.1, e.0)) == Some(&false)).for_each(|x| line.push(*x.0));
        line.sort_unstable();
        let shared: std::collections::HashSet<u32> = line.iter().flat_map(|e| [e.0, e.1]).collect();
        let mut twin: HashMap<u32, u32> = HashMap::new();
        for (t, _) in self.tris.iter_mut().zip(&on).filter(|x| *x.1) {
            for v in t.iter_mut() {
                let w = *twin.entry(*v).or_insert_with(|| {
                    let h = up.get(v).copied().unwrap_or(0.) + high;
                    let w = if shared.contains(v) { self.at.push(self.at[*v as usize]); self.at.len() as u32 - 1 } else { *v };
                    up.insert(w, h);
                    w
                });
                *v = w;
            }
        }
        self.of.iter_mut().zip(&on).filter(|x| *x.1).for_each(|(o, _)| *o = of);
        for (a, b) in line {
            let (c, d) = (twin[&a], twin[&b]);
            self.tris.extend([[a, b, c], [b, d, c]]);
            self.of.extend([of; 2]);
        }
    }

    /// The lines on it where `g` is 0, each a way of places.
    fn lines(&self, g: &dyn Fn(V3) -> f32) -> Vec<Vec<V3>> {
        let s: Vec<f32> = self.at.iter().map(|p| { let x = g(*p); if x == 0. { 1e-9 } else { x } }).collect();
        let mut next: std::collections::BTreeMap<(u32, u32), Vec<(u32, u32)>> = Default::default();
        for t in &self.tris {
            let cut: Vec<(u32, u32)> = (0..3).map(|k| (t[k], t[(k + 1) % 3])).filter(|(a, b)| s[*a as usize] * s[*b as usize] < 0.).map(|(a, b)| (a.min(b), a.max(b))).collect();
            if let [a, b] = cut[..] { next.entry(a).or_default().push(b); next.entry(b).or_default().push(a) }
        }
        let place = |e: &(u32, u32)| { let (a, b) = (e.0 as usize, e.1 as usize); lerp(self.at[a], self.at[b], s[a] / (s[a] - s[b])) };
        let mut out = Vec::new();
        // From an end where there is one, else round.
        while let Some(first) = next.iter().find(|x| x.1.len() == 1).or(next.iter().next()).map(|x| *x.0) {
            let mut way = vec![place(&first)];
            let mut at = first;
            while let Some(n) = next.remove(&at) {
                let Some(b) = n.into_iter().find(|b| next.contains_key(b)) else { break };
                way.push(place(&b));
                at = b;
            }
            if way.len() > 4 { out.push(way) }
        }
        // Evened out: it went from edge to edge.
        for w in &mut out { for _ in 0..3 { let was = w.clone(); for i in 1..w.len() - 1 { w[i] = lerp(was[i], lerp(was[i - 1], was[i + 1], 0.5), 0.5) } } }
        out
    }
}

/// A glove laid out, and how many of its points, the first, are the sheet all else is sewn on.
fn sewn(l: &Laid, d: &Design) -> Result<(Bits, usize), String> {
    let k = l.k;
    let more: Vec<Tube> = if !d.mitt { Vec::new() } else {
        let t: Vec<&Tube> = l.tubes[1..].iter().flatten().collect();
        t.windows(2).map(|w| {
            let at: Vec<(V3, f32)> = w[0].at.iter().zip(&w[1].at).map(|(a, b)| (lerp(a.0, b.0, 0.5), (a.1 + b.1) / 2.)).collect();
            Tube { far: w[0].far.iter().zip(&w[1].far).map(|(a, b)| (a + b) / 2.).collect(), long: (w[0].long + w[1].long) / 2., back: w[0].back, side: w[0].side, at }
        }).collect()
    };
    let form = Form { l, d, more };
    // Under a cuff of its own it ends a little up the arm.
    let end = match d.end { End::Hem => d.cuff, End::Flared => 0.030 * k, End::Ribbed => 0.004 * k };
    let mut s = Sheet::new(&form, -end - 2.5 * d.cell)?;
    // ---- where it ends: on the arm, and on the fingers it leaves bare
    let bare = d.fingers < 0.93 && !d.mitt;
    let stop_at = |i: usize| l.stop(i, d.fingers);
    // Which finger's skin is under a place, and how far along it that is.
    let finger = |p: V3| -> Option<(usize, f32)> { let i = l.finger(p)?; l.tubes[i].as_ref().map(|t| (i, t.near(p).1)) };
    let rings = s.keep(&|p| {
        let arm = p[1] + end;
        if !bare || arm < 0.02 * k { return arm }
        finger(p).filter(|x| x.1 > 0.012 * k).map_or(0.02 * k, |x| (stop_at(x.0) - x.1).min(0.02 * k))
    });
    let mut up: HashMap<u32, f32> = HashMap::new();
    let back = |p: V3| p[2] - l.middle(p[1])[1];
    let to_thumb = |p: V3| l.tubes[0].as_ref().map_or(1., |t| t.near(p).0);
    let half = |y: f32| { let (a, b) = (l.row[0][0], l.row[l.row.len() - 1][0]); let t = ease(y / l.limb.to); ((b - a) / 2. * t + 0.024 * k * (1. - t), (a + b) / 2. * t) };
    // ---- patches
    let hem = |p: V3| -(p[1] + d.cuff) + 0.0105 * k;
    let inside = |p: V3| {
        let (w, c) = half(p[1]);
        let e = least(p[1] - 0.010 * k, l.knuckle(p[0]) - 0.002 * k - p[1], 0.016 * k);
        let e = least(e, w - 0.003 * k - (p[0] - c).abs(), 0.020 * k);
        least(least(e, -0.004 * k - back(p), 0.003 * k), to_thumb(p) - 0.007 * k, 0.012 * k)
    };
    let guard = |p: V3| {
        let (w, c) = half(p[1]);
        let y = p[1] - l.knuckle(p[0]);
        let e = least(y + 0.017 * k, 0.009 * k - y, 0.010 * k);
        least(least(e, w + 0.001 * k - (p[0] - c).abs(), 0.010 * k), back(p) - 0.003 * k, 0.004 * k)
    };
    let mut seams: Vec<(Vec<Vec<V3>>, f32)> = Vec::new();
    let sew = 0.0021 * k;
    if d.end == End::Hem {
        s.piece(&hem, 0.0006 * k, Of::Trim, &mut up);
        if d.stitch { seams.push((s.lines(&|p| hem(p) - sew), 0.0006 * k)) }
    }
    if d.pads {
        s.piece(&inside, 0.0010 * k, Of::Trim, &mut up);
        s.piece(&guard, 0.0018 * k, Of::Trim, &mut up);
        if d.stitch { seams.push((s.lines(&|p| inside(p) - sew), 0.0010 * k)); seams.push((s.lines(&|p| guard(p) - sew), 0.0018 * k)) }
    }
    let mut o = Bits::default();
    let pushed: Vec<(V3, V3)> = s.at.par_iter().with_min_len(64).map(|p| form.onto(*p)).collect();
    for (i, (p, n)) in pushed.iter().enumerate() { let h = up.get(&(i as u32)).copied().unwrap_or(0.); o.point(add(*p, mul(*n, h)), *p, 0.); }
    s.tris.iter().zip(&s.of).for_each(|(t, of)| o.tri(*t, *of, false));
    // ---- its edges, folded in: thick to the eye, and no way to see out from under
    for r in &rings {
        let way = |v: u32| -> V3 { let (p, _) = pushed[v as usize]; if p[1] < 0. { [0., -1., 0.] } else { finger(p).and_then(|x| l.tubes[x.0].as_ref().map(|t| t.place(x.1).2)).unwrap_or([0., 1., 0.]) } };
        let t = d.hem;
        let long = if pushed[r[0] as usize].0[1] < 0. { 0.020 * k } else { 0.009 * k };
        let mut last: Vec<u32> = r.clone();
        for (j, (a, b)) in [(0.45f32, 0.25f32), (0.45, 0.75), (0., 1.), (0., 1.12)].into_iter().enumerate() {
            let next: Vec<u32> = r.iter().map(|v| {
                let h = up.get(v).copied().unwrap_or(0.);
                // Inside it goes along with the sheet, which may narrow there.
                let (p, n) = if j == 3 { form.onto(sub(pushed[*v as usize].0, mul(way(*v), long))) } else { pushed[*v as usize] };
                o.point(add(add(p, mul(n, h - (t + h) * b)), mul(way(*v), t * a)), p, 0.)
            }).collect();
            for i in 0..r.len() {
                let i2 = (i + 1) % r.len();
                o.tri([last[i2], last[i], next[i]], if j == 3 { Of::Lining } else { o.of[0] }, j == 3);
                o.tri([last[i2], next[i], next[i2]], if j == 3 { Of::Lining } else { o.of[0] }, j == 3);
            }
            last = next;
        }
        if d.stitch && pushed[r[0] as usize].0[1] > 0. {
            // A hem sewn a little in from it.
            let mut w: Vec<(V3, V3)> = r.iter().map(|v| form.onto(sub(pushed[*v as usize].0, mul(way(*v), 0.0032 * k)))).collect();
            w.push(w[0]);
            stitches(&mut o, &w, 0.0026 * k, 0.0014 * k, 0.00042 * k, 0.);
        }
    }
    // ---- seams along the fingers' backs, round their ends, and round the thumb
    if d.stitch && !d.mitt {
        for (i, t) in l.tubes.iter().enumerate() {
            let Some(t) = t else { continue };
            let from = if i == 0 { t.long * 0.42 } else { 0.021 * k };
            let to = if bare { stop_at(i) - 0.0045 * k } else { t.far[t.far.len() - 1] };
            let side = |s: f32, h: f32| -> (V3, V3) { let (c, r, _) = t.place(s); form.onto(add(c, mul(unit(add(mul(t.side, h * 0.93), mul(t.back, 0.37))), r + d.thick))) };
            let steps = 14;
            let one = |h: f32| -> Vec<(V3, V3)> { (0..=steps).map(|j| side(from + (to - from) * j as f32 / steps as f32, h)).collect() };
            let (a, mut b) = (one(1.), one(-1.));
            if bare { for w in [a, b] { stitches(&mut o, &w, 0.0027 * k, 0.0015 * k, 0.00042 * k, 0.) } continue }
            let mut w = a;
            let (c, r, ahead) = t.place(to);
            for j in 1..8 {
                let (sn, cs) = (j as f32 / 8. * TAU / 2.).sin_cos();
                w.push(form.onto(add(c, mul(unit(add(add(mul(t.side, cs * 0.93), mul(ahead, sn * 0.93)), mul(t.back, 0.37))), r + d.thick))));
            }
            b.reverse();
            w.extend(b);
            stitches(&mut o, &w, 0.0027 * k, 0.0015 * k, 0.00042 * k, 0.);
        }
        if !d.pads {
            // Three ridges down the back, from between the knuckles.
            for w in l.row.windows(2).rev().take(3) {
                let (a, b) = (lerp([w[0][0], w[0][1], 0.], [w[1][0], w[1][1], 0.], 0.5), 0.052 * k);
                let c = l.middle(a[1]);
                let from = [a[0], a[1] - 0.006 * k];
                let to = [from[0] + (c[0] - from[0]) * 0.42, from[1] - b];
                let on = |u: f32, x: f32| -> (V3, V3) { let q = [from[0] + (to[0] - from[0]) * u + x, from[1] + (to[1] - from[1]) * u]; form.onto([q[0], q[1], l.middle(q[1])[1] + 0.02 * k]) };
                let wide = |u: f32| 0.0024 * k * (1. - 0.75 * ease((u - 0.75) / 0.25));
                band(&mut o, k, &Band { on: &on, wide: &wide, high: 0.0009 * k, thick: 0.0012 * k, many: 12, ring: false }, Of::Upper, false);
                for h in [-1f32, 1.] {
                    let w: Vec<(V3, V3)> = (0..=16).map(|i| on(i as f32 / 16., h * 0.0028 * k)).collect();
                    stitches(&mut o, &w, 0.0026 * k, 0.0014 * k, 0.0004 * k, 0.);
                }
            }
        }
        if let Some(t) = &l.tubes[0] {
            // Where the thumb is set in: as near to it as to the palm.
            let g = |p: V3| {
                let n = t.near(p);
                if p[1] < 0.006 * k || n.0 > d.thick + 0.010 * k { -0.01 * k } else if n.1 > t.long * 0.62 { 0.01 * k } else { form.palm(p).0 + d.thick - n.0 - 0.0015 * k }
            };
            seams.push((s.lines(&g), 0.));
        }
    }
    for (all, h) in &seams {
        for w in all {
            let w: Vec<(V3, V3)> = w.iter().map(|p| { let (p, n) = form.onto(*p); (add(p, mul(n, *h)), n) }).collect();
            stitches(&mut o, &w, 0.0028 * k, 0.0015 * k, 0.00044 * k, 0.);
        }
    }
    // ---- a cuff of its own
    match d.end {
        End::Hem => {}
        End::Flared => flared(&mut o, l, d),
        End::Ribbed => ribbed(&mut o, l, d),
    }
    for i in 0..d.straps {
        // Round the wrist, buckled on its back.
        let y = -0.012 * k - i as f32 * 0.026 * k;
        let place = |a: f32, x: f32| -> (V3, V3) { let (p, n) = form.onto(l.round(y + x, a, d.thick)); (p, unit([n[0], n[1] * 0.4, n[2]])) };
        let mut e = vec![(0f32, 0f32)];
        for j in 1..=64 { let a = j as f32 / 64. * TAU; let far = e[j - 1].0 + len(sub(place(a, 0.).0, place(e[j - 1].1, 0.).0)); e.push((far, a)) }
        let long = e[64].0;
        let shut = e.iter().find(|x| x.1 >= TAU * 0.96).map_or(0.95, |x| x.0 / long);
        strap(&mut o, k * 0.82, &Track { on: Box::new(|u, x| place(turn(&e, u.rem_euclid(1.)), x)), long, ring: true, shut }, 0.0145 * k, 0.0034 * k, true, d.stitch);
    }
    Ok((o, pushed.len()))
}

/// A ring of points, each with the place it goes by; and what joins it to the one before: of what it is, and whether that is an inner side.
type Row = (Vec<(V3, V3)>, Of, bool);

/// Rings of as many points each, joined up into one tube.
fn rows(o: &mut Bits, all: &[Row]) {
    let ids: Vec<Vec<u32>> = all.iter().map(|r| r.0.iter().map(|(p, by)| o.point(*p, *by, 0.)).collect()).collect();
    for j in 1..ids.len() {
        let n = ids[j].len();
        for i in 0..n {
            let i2 = (i + 1) % n;
            let (of, inner) = (all[j].1, all[j].2);
            // Wound so that its outer side looks out when the rows go up the arm.
            o.tri([ids[j - 1][i], ids[j][i], ids[j][i2]], of, inner);
            o.tri([ids[j - 1][i], ids[j][i2], ids[j - 1][i2]], of, inner);
        }
    }
}

/// How far out a flared cuff is a share of the way up it.
fn opens(flare: f32, t: f32) -> f32 { let t = ((t - FLAT) / (1. - FLAT)).clamp(0., 1.); flare * (0.10 * ease(t / 0.12) + 0.90 * t.powf(1.35)) }

/// What share of it lies on the glove, to be sewn to it.
const FLAT: f32 = 0.075;

/// The stiff cuff of a gauntlet: over the glove at the wrist, open like a funnel, with a band along its edge.
fn flared(o: &mut Bits, l: &Laid, d: &Design) {
    let k = l.k;
    const N: usize = 36;
    let (from, to) = (0.004 * k, -d.cuff);
    let t = d.hem * 1.25;
    // Longer on the back of the arm than inside it.
    let y = |s: f32, a: f32| from + (to * (1. + 0.07 * a.cos()) - from) * s;
    let edge = 1. - 0.016 * k / (from - to);
    let ring = |s: f32, out: f32, dy: f32| -> Vec<(V3, V3)> { (0..N).map(|i| { let a = i as f32 / N as f32 * TAU; let y = y(s, a); let mut p = l.round(y, a, d.thick + opens(d.flare, s) + out); p[1] += dy; (p, l.round(y, a, 0.)) }).collect() };
    let mut all: Vec<Row> = Vec::new();
    // Its lower edge, turned in.
    all.push((ring(0., -0.3 * t, 0.), Of::Upper, false));
    all.push((ring(0., 0.35 * t, 0.0016 * k), Of::Upper, false));
    all.push((ring(0., t, 0.0006 * k), Of::Upper, false));
    let many = ((from - to) / (0.017 * k)).ceil().clamp(4., 14.) as usize;
    for i in 0..=many { all.push((ring(FLAT + (edge - FLAT) * i as f32 / many as f32, t, 0.), Of::Upper, false)) }
    // The band stands a little over it and goes round its edge.
    let h = t + 0.0011 * k;
    all.push((ring(edge, h, -0.0004 * k), Of::Trim, false));
    all.push((ring((edge + 1.) / 2., h, 0.), Of::Trim, false));
    all.push((ring(1., h - 0.0004 * k, 0.), Of::Trim, false));
    all.push((ring(1., t * 0.55, -0.0014 * k), Of::Trim, false));
    all.push((ring(1., 0., -0.0002 * k), Of::Trim, false));
    all.push((ring(edge, -0.0005 * k, 0.), Of::Trim, true));
    for i in (0..many).rev() { all.push((ring(edge * i as f32 / many as f32, 0., 0.), Of::Lining, true)) }
    rows(o, &all);
    if !d.stitch { return }
    let mut sew = |s: f32, out: f32, dy: f32| {
        // Out from the arm's middle, and a little back as it opens.
        let r = ring(s, out, dy);
        let w: Vec<(V3, V3)> = (0..=N).map(|i| r[i % N]).map(|(p, _)| { let c = l.middle(p[1]); (p, unit([p[0] - c[0], 0.25 * d.flare / d.cuff, p[2] - c[1]])) }).collect();
        stitches(o, &w, 0.0032 * k, 0.0016 * k, 0.0005 * k, 0.);
    };
    for y in [0.0030, 0.0054] { sew(y * k / (from - to), t, 0.) }
    sew(edge, h, -0.0026 * k);
}

/// A knitted cuff: ribs up the arm, a little tighter than the mitten.
fn ribbed(o: &mut Bits, l: &Laid, d: &Design) {
    let k = l.k;
    const RIBS: usize = 26;
    const N: usize = RIBS * 4;
    let t = 0.0021 * k;
    let (from, to) = (0.016 * k, -d.cuff);
    let ring = |s: f32, out: f32, rib: f32| -> Vec<(V3, V3)> { (0..N).map(|i| {
        let a = i as f32 / N as f32 * TAU;
        let y = from + (to - from) * s;
        let r = [0.0, 0.8, 1., 0.8][i % 4] * rib;
        (l.round(y, a, out + r + d.flare * s), l.round(y, a, 0.))
    }).collect() };
    let mut all: Vec<Row> = Vec::new();
    let many = ((from - to) / (0.012 * k)).ceil().clamp(4., 14.) as usize;
    // Fuller just below the mitten's edge, which draws it in.
    for i in 0..many { let s = i as f32 / many as f32; let y = from + (to - from) * s; all.push((ring(s, t * (0.4 + 0.6 * ease((0.004 * k - y) / (0.016 * k))) + 0.0014 * k * ease((-0.004 * k - y) / (0.012 * k)), 0.0019 * k), Of::Trim, false)) }
    all.push((ring(0.985, t + 0.0014 * k, 0.0019 * k), Of::Trim, false));
    all.push((ring(1., t * 0.6 + 0.0014 * k, 0.0010 * k), Of::Trim, false));
    all.push((ring(1., 0.0008 * k, 0.), Of::Trim, false));
    all.push((ring(0.6, 0.0006 * k, 0.), Of::Lining, true));
    rows(o, &all);
}

/// What each point of it hangs on, from the skin in it: evened along the sheet, so that it does not
/// change at once between two fingers; a mitten's fingers go together.
fn weights(o: &Bits, l: &Laid, d: &Design, sheet: usize, hand: &Hand) -> Vec<Hang> {
    let all: Vec<Option<u16>> = (0..l.by.len() as u16).map(Some).collect();
    let own = Mesh::from_triangles(o.at[..sheet].to_vec(), &o.tris.iter().filter(|t| t.iter().all(|v| (*v as usize) < sheet)).copied().collect::<Vec<_>>());
    let mut w = grow::copied(&o.by[..sheet], &l.skin, &all);
    let own_of = |b: u16| (1..5).find(|i| hand.digits[*i].as_ref().is_some_and(|f| f.joints.contains(&(b as usize))));
    if !d.mitt {
        // A point that is clearly on one finger does not go with the next one, though skin of a body may.
        w.par_iter_mut().zip(&o.by[..sheet]).for_each(|(w, p)| {
            let mut near = [(f32::MAX, 0usize); 2];
            for (i, t) in l.tubes.iter().enumerate().skip(1).filter_map(|(i, t)| t.as_ref().map(|t| (i, t))) {
                let n = t.near(*p).0;
                if n < near[0].0 { near = [(n, i), near[0]] } else if n < near[1].0 { near[1] = (n, i) }
            }
            let (mine, sure) = (near[0].1, ease((near[1].0 - near[0].0) / (0.004 * l.k)) * ease((p[1] - l.knuckle(p[0])) / (0.012 * l.k)));
            let Some(f) = hand.digits.get(mine).and_then(Option::as_ref).filter(|_| sure > 0.) else { return };
            let mut lost = 0f32;
            for x in w.iter_mut().filter(|x| own_of(x.0).is_some_and(|i| i != mine)) { lost += x.1 * sure; x.1 *= 1. - sure }
            if lost <= 0. { return }
            // To the same finger's joint that is nearest.
            let along = l.tubes[mine].as_ref().map_or(0., |t| t.near(*p).1);
            let mut at = 0.;
            let mut to = f.joints[0];
            for (j, s) in f.joints.iter().zip(f.at.windows(2)) { if along >= at { to = *j } at += len(sub(s[1], s[0])) }
            match w.iter_mut().find(|n| n.0 as usize == to) { Some(n) => n.1 += lost, None => w.push((to as u16, lost)) }
        });
    }
    if d.mitt {
        // By how far along the fingers it is, on each by how near that is.
        let fingers: Vec<(usize, &Tube)> = (1..5).filter_map(|i| l.tubes[i].as_ref().map(|t| (i, t))).collect();
        w.par_iter_mut().zip(&o.by[..sheet]).for_each(|(w, p)| {
            let mut near: Vec<(usize, f32, f32)> = fingers.iter().map(|(i, t)| { let n = t.near(*p); (*i, n.0.max(0.), n.1) }).collect();
            near.sort_by(|a, b| a.1.total_cmp(&b.1));
            let thumb = l.tubes[0].as_ref().map_or(f32::MAX, |t| t.near(*p).0);
            let much = ease((p[1] - l.knuckle(p[0]) + 0.012 * l.k) / (0.024 * l.k)) * ease((thumb - near[0].1) / (0.012 * l.k) + 0.5);
            if much <= 0. { return }
            let mut new: Vec<(u16, f32)> = Vec::new();
            let mut sum = 0f32;
            for (i, far, along) in near {
                let x = (-(far / (0.019 * l.k)).powi(2)).exp() + 1e-4;
                sum += x;
                let Some(f) = &hand.digits[i] else { continue };
                // Each joint takes over from the one before it across its own thickness.
                let mut left = x;
                for j in (0..f.joints.len()).rev() {
                    let at = f.at[..j + 1].windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
                    let t = if j == 0 { 1. } else { ease((along - at) / (0.016 * l.k) + 0.5) };
                    new.push((f.joints[j] as u16, left * t));
                    left *= 1. - t;
                }
            }
            new.iter_mut().for_each(|n| n.1 *= much / sum);
            w.iter_mut().for_each(|n| n.1 *= 1. - much);
            for (b, x) in new { match w.iter_mut().find(|n| n.0 == b) { Some(n) => n.1 += x, None => w.push((b, x)) } }
        });
    }
    // Most about the root of the thumb, which goes furthest from the palm it is part of.
    let steps: Vec<usize> = o.by[..sheet].iter().map(|p| {
        let web = l.tubes[0].as_ref().map_or(0., |t| { let n = t.near(*p); ease((0.024 * l.k - n.0) / (0.016 * l.k)) * ease((0.80 - n.1 / t.long) / 0.16) });
        (if d.mitt { 6. } else { 3. } + 16. * web * (0.0044 * l.k / d.cell).powi(2)) as usize
    }).collect();
    let w = grow::soften_by(&own, w, &steps);
    let base = Figure { mesh: own, skin: w.into_iter().map(|w| hang_on(w, 4)).collect(), ..Default::default() };
    let rest = grow::copied(&o.by[sheet..], &base, &all);
    // A cuff goes on up the arm past the sheet, and there with the skin.
    let low = o.by[..sheet].iter().fold(0f32, |a, p| a.min(p[1])) + 0.004 * l.k;
    let arm = grow::copied(&o.by[sheet..], &l.skin, &all);
    let rest = rest.into_iter().zip(arm).zip(&o.by[sheet..]).map(|((mut w, a), p)| {
        let t = ease((low - p[1]) / (0.03 * l.k));
        if t > 0. {
            w.iter_mut().for_each(|x| x.1 *= 1. - t);
            for (b, x) in a { match w.iter_mut().find(|n| n.0 == b) { Some(n) => n.1 += x * t, None => w.push((b, x * t)) } }
        }
        hang_on(w, 4)
    });
    base.skin.iter().copied().chain(rest).collect()
}

/// One glove on one hand, for what goes over it and into it.
struct Glove {
    laid: Arc<Laid>,
    /// Skin of this hand at rest, and how far inside the glove each point of it is.
    skin: Bvh,
    deep: Vec<[f32; 3]>,
    wrist: V3,
    /// From rest to where the hand is laid out, for what is on the arm.
    arm: Xf,
    back: Xf,
    thick: f32,
    cuff: f32,
    flare: f32,
    end: End,
}

impl Glove {
    /// How far a sleeve's place is from the arm's middle, that place itself, and how wide the glove is there; none past its end or on another limb.
    fn sleeve(&self, p: V3) -> Option<(V3, V3, f32, f32)> {
        let l = &self.laid;
        if len(sub(p, self.wrist)) > 0.4 * l.k { return None }
        let q = self.arm.point(p);
        if q[1] < -self.cuff - 0.05 * l.k { return None }
        let c = l.middle(q[1]);
        let v = [q[0] - c[0], 0., q[2] - c[1]];
        let r = len(v);
        if r > 0.12 * l.k || r < 1e-4 { return None }
        let s = ((0.004 * l.k - q[1]) / (self.cuff + 0.004 * l.k)).clamp(0., 1.);
        let own = l.limb.at(q[1], v[0].atan2(v[2])) + self.thick + if self.end == End::Flared { opens(self.flare, s) } else { self.flare * s };
        Some((q, mul(v, 1. / r), r, own))
    }
}

impl Over for Glove {
    fn hides(&self, p: V3) -> bool {
        // By the skin it is nearest to.
        self.skin.nearest(p, 0.03 * self.laid.k).is_some_and(|(_, q, t)| {
            let [a, b, c] = self.skin.triangles()[t as usize];
            let part = [cross(sub(b, q), sub(c, q)), cross(sub(c, q), sub(a, q)), cross(sub(a, q), sub(b, q))].map(len);
            let deep: f32 = part.iter().zip(&self.deep[t as usize]).map(|(w, d)| w * d).sum::<f32>() / part.iter().sum::<f32>().max(1e-12);
            deep > 0.009 * self.laid.k
        })
    }

    fn tucked(&self, p: V3) -> V3 {
        let Some((q, u, r, own)) = self.sleeve(p) else { return p };
        let k = self.laid.k;
        let up = ((-self.cuff - q[1]) / (0.05 * k)).clamp(0., 1.);
        let want = own - 0.0035 * k;
        if r <= want { return p }
        let to = want + (r - want) * ease(up) + 0.0010 * k * (1. - (-(r - want) / (0.01 * k)).exp());
        self.back.point(add(q, mul(u, to.min(r) - r)))
    }

    fn cleared(&self, p: V3) -> V3 {
        let Some((q, u, r, own)) = self.sleeve(p) else { return p };
        let k = self.laid.k;
        let want = own + 0.0030 * k;
        if r >= want || q[1] > 0.02 * k { return p }
        // It comes in from nothing past the glove's end.
        let to = r + (want - r) * ease((q[1] + self.cuff + 0.03 * k) / (0.03 * k));
        self.back.point(add(q, mul(u, to - r)))
    }

    fn under(&self, p: V3, over: &Bvh) -> bool {
        let Some((q, u, r, _)) = self.sleeve(p) else { return false };
        if q[1] > 0. { return false }
        let c = sub(q, mul(u, r));
        let out = |d: f32| { let a = add(c, [0., d, 0.]); (self.back.point(a), self.back.point(add(a, mul(u, 0.12 * self.laid.k)))) };
        [0., 0.012 * self.laid.k].iter().all(|d| { let (a, b) = out(*d); let l = len(sub(b, a)); over.ray(a, mul(sub(b, a), 1. / l), l).is_some_and(|h| h.t > r * 0.8) })
    }
}

/// A glove as it was sewn, laid out, and what each point of it hangs on.
type Sewn = (Bits, Vec<Hang>);

/// The gloves `r` says, on the hands of `body`, the skin alone. `slot`: the number of a material.
pub fn make(r: &GlovesRecipe, f: &Figure, g: &[Trs], body: &Figure, slot: &mut dyn FnMut(&str) -> u32) -> Result<Vec<Fitted>, String> {
    let w = kind(&r.kind).ok_or_else(|| format!("no kind of glove named {}", r.kind))?;
    let bones = Figure { joints: f.joints.clone(), mesh: body.mesh.clone(), skin: body.skin.clone(), ..Default::default() };
    let mut out: Vec<Fitted> = Vec::new();
    let mut first: Option<(Arc<Laid>, Arc<Sewn>)> = None;
    for side in ["l", "r"] {
        let hand = Hand::of(&bones, &format!("hand_{side}"), &[])?;
        if !hand.has_fingers() { return Err(format!("{} has no fingers to put in it: skeleton(fingers=True), or human()", f.joints[hand.joint].name)) }
        let k = hand.k;
        let of = |x: Option<f64>, d: f32| x.map_or(d * k, |x| x as f32);
        let fingers = r.fingers.map_or(w.fingers, |x| x as f32);
        let laid = Arc::new(Laid::new(f, g, &hand, body, w.mitt, fingers >= 0.93)?);
        let d = Design {
            thick: of(r.thick, w.thick), cuff: of(r.cuff, w.cuff).min((laid.up - 0.02 * k).max(0.02 * k)), flare: of(r.flare, w.flare), fingers, end: w.end, mitt: w.mitt,
            pads: r.pads.unwrap_or(w.pads), straps: r.straps.unwrap_or(w.straps), stitch: r.stitch, cell: 0.0044 * k / (r.fine as f32).clamp(0.3, 3.).sqrt(), hem: (0.0011 * k + of(r.thick, w.thick) * 0.4).min(0.0026 * k),
        };
        // The right hand of a body that is the same on both sides wears the left one turned over.
        let twin = first.as_ref().filter(|(a, _)| a.flip != laid.flip && a.same(&laid)).map(|x| x.1.clone());
        let made = match twin {
            Some(m) => {
                let other: Vec<u16> = f.joints.iter().map(|j| {
                    let n = &j.name;
                    let o = [("_l", "_r"), (".l", ".r"), (".L", ".R"), ("_L", "_R"), ("Left", "Right")].iter().find(|(a, _)| n.contains(a)).map(|(a, b)| { let i = n.rfind(a).unwrap_or(0); format!("{}{b}{}", &n[..i], &n[i + a.len()..]) });
                    o.and_then(|o| f.joint(&o)).or_else(|| f.joint(n)).unwrap_or(0) as u16
                }).collect();
                let hang = m.1.iter().map(|h| h.map(|(j, w)| (if w > 0. { other[j as usize] } else { 0 }, w))).collect();
                let o = &m.0;
                Arc::new((o.clone(), hang))
            }
            None => {
                let (o, sheet) = sewn(&laid, &d)?;
                let hang = weights(&o, &laid, &d, sheet, &hand);
                Arc::new((o, hang))
            }
        };
        if first.is_none() { first = Some((laid.clone(), made.clone())) }
        let (o, hang) = &*made;
        let at: Vec<V3> = o.at.par_iter().zip(hang).with_min_len(256).map(|(p, h)| laid.world(*p, h)).collect();
        let mats = Mats { own: &r.mat, trim: r.trim.as_deref(), lining: r.lining.as_deref(), heel: None, metal: said(&r.metal, "Steel"), thread: said(&r.thread, "CreamThread"), sole: Some("BlackCloth"), lace: None };
        let mesh = o.mesh(at, laid.flip, &mats, slot);
        // ---- how far in it each point of the skin is
        let end = d.cuff;
        let deep = |p: V3| -> f32 {
            let arm = p[1] + end;
            if d.fingers >= 0.93 { return arm }
            laid.own(p).and_then(|i| laid.tubes[i].as_ref().map(|t| arm.min((laid.stop(i, d.fingers) - t.near(p).1) * 2.))).unwrap_or(arm)
        };
        let rest: Vec<V3> = laid.skin.mesh.positions.iter().zip(&laid.skin.skin).map(|(p, h)| laid.world(*p, h)).collect();
        let tris: Vec<[u32; 3]> = laid.skin.mesh.tris().collect();
        let arm = laid.by[f.joints[hand.joint].parent.unwrap_or(hand.joint)];
        let on = Glove {
            skin: Bvh::new(tris.iter().map(|t| t.map(|v| rest[v as usize])).collect()), deep: tris.iter().map(|t| t.map(|v| deep(laid.skin.mesh.positions[v as usize]))).collect(),
            wrist: hand.rest.t, arm, back: invert(&arm), thick: d.thick, cuff: d.cuff, flare: d.flare, end: d.end, laid,
        };
        let hang = hang.iter().map(|h| h.iter().filter(|x| x.1 > 0.).copied().collect()).collect();
        let tucks = r.tuck.unwrap_or(w.end == End::Flared);
        out.push(Fitted { name: format!("{}_{side}", if w.name == "gauntlet" || w.name == "mitten" { w.name.to_string() } else { format!("{}_glove", w.name) }), mesh, hang, after: r.after, tucks, hide: r.hide, on: Box::new(on) });
    }
    Ok(out)
}

impl Laid {
    /// Whether another hand is it turned over: its fingers and its arm within a millimetre or so.
    fn same(&self, o: &Laid) -> bool {
        let near = 0.0016 * self.k;
        let tubes = self.tubes.iter().zip(&o.tubes).all(|x| match x { (Some(a), Some(b)) => a.at.iter().zip(&b.at).all(|(a, b)| len(sub(a.0, b.0)) < near && (a.1 - b.1).abs() < near), (None, None) => true, _ => false });
        tubes && self.limb.r.iter().zip(&o.limb.r).all(|(a, b)| (a - b).abs() < near * 2.) && self.mid.iter().zip(&o.mid).all(|(a, b)| (a[0] - b[0]).hypot(a[1] - b[1]) < near * 1.5)
    }
}
