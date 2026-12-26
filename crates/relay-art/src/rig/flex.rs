//! How clothes lie where the body under them bends far. A bone's share cannot say it: at a raised thigh the shirt's tail is
//! pushed up over the trousers, and the trousers' own cloth is drawn round the fork. So the garments are settled, all of them
//! together, with hips and knees set at a few angles, and what they went from where their bones have them is kept: a shape
//! (morph target) for each, given by the joints' angles alone, the same in every clip. What swings is over another place of the
//! body at each moment whatever its angles are: it is settled at some moments of each clip and goes from one to the next.
//! Every engine that plays morph targets plays both.

use super::math::{axis, degrees, inv, qmul, turn, Trs, Q};
use super::{blend, globals, locals, moved::plain, Clip, Figure, Morph};
use rayon::prelude::*;
use relay_mesh::bvh::{closest_on_tri, Bvh};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};
use std::collections::HashMap;

/// The angles, in degrees, a thigh is tried at: behind it, as it stands, and ahead.
const AHEAD: [f32; 6] = [-30., 0., 30., 60., 90., 120.];
/// And out to its side by so much, at each of these ahead.
const ASIDE: f32 = 35.;
const RAISED: [f32; 2] = [0., 75.];
/// A knee's.
const KNEE: [f32; 4] = [0., 60., 110., 140.];
/// Cloth gives by this much before it draws what is beside it along.
const GIVES: f32 = 1.6;
/// Two layers keep so far apart, or as they lay at rest.
const APART: [f32; 2] = [0.001, 0.004];
/// How often it is asked, and how often what lies on what is looked for again.
const TIMES: usize = 60;
const LOOK: usize = 5;
/// How much each point goes with those round it.
const EVEN: f32 = 0.3;
/// How often its length is seen to last of all.
const LAST: usize = 8;
/// What is no further than this at rest may lie on it as it bends.
const NEAR: f32 = 0.05;
/// And what has a garment over it by no more than this has come through it.
const DEEP: f32 = 0.06;
/// And where that one swings: it is moved by no more than this, or it would be drawn out from one moment to the next.
const SWUNG: f32 = 0.03;
/// What swings hangs free from this far over the hips; higher up it lies on what it lay on at rest.
const HANGS: f32 = 0.20;
/// What swings is settled at this many moments of a clip, and no nearer to each other than this, seconds.
const MOMENTS: usize = 20;
const APART_S: f32 = 0.1;
/// Under this it is not worth a move.
const LEAST: f32 = 3e-4;

/// An angle a joint is set at, or two hips together: how much of its shape a pose has goes by how near it is to that.
#[derive(Debug, Clone, Copy, PartialEq)]
enum Set {
    /// Both thighs, by [`AHEAD`].
    Hips([usize; 2]),
    /// One out to its side, by [`RAISED`].
    Aside(usize, usize),
    /// Both out at once.
    Astride(usize),
    Knee(usize, usize),
}

/// The legs of a person.
struct Legs { thigh: [usize; 2], calf: [usize; 2], hips: usize, rest: Vec<Trs> }

/// How far each thigh is ahead and out to its side and each knee bent, degrees.
struct Bent { ahead: [f32; 2], aside: [f32; 2], knee: [f32; 2] }

/// The share of each of these angles an angle between two of them has.
fn share(knots: &[f32], i: usize, x: f32) -> f32 {
    let x = x.clamp(knots[0], knots[knots.len() - 1]);
    let to = |j: usize| (1. - (x - knots[i]).abs() / (knots[j] - knots[i]).abs()).max(0.);
    if x < knots[i] { to(i - 1) } else if x > knots[i] { to(i + 1) } else { 1. }
}

impl Legs {
    fn of(f: &Figure) -> Option<Legs> {
        let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
        let (thigh, calf) = ([find("thigh_l")?, find("thigh_r")?], [find("calf_l")?, find("calf_r")?]);
        let hips = f.joints[thigh[0]].parent.filter(|p| f.joints[thigh[1]].parent == Some(*p))?;
        (0..2).all(|i| f.joints[calf[i]].parent == Some(thigh[i])).then(|| Legs { thigh, calf, hips, rest: globals(&f.joints, &f.rest()) })
    }

    fn down(&self, i: usize) -> V3 { unit(sub(self.rest[self.calf[i]].t, self.rest[self.thigh[i]].t)) }
    fn out(&self, i: usize) -> f32 { self.rest[self.thigh[i]].t[0].signum() }

    fn bent(&self, f: &Figure, pose: &[Trs]) -> Bent {
        // A joint's turn as it is about the body's own axes, whatever its frame.
        let by = |j: usize, p: usize| -> Q { let up = self.rest[p].r; qmul(qmul(up, qmul(pose[j].r, inv(f.joints[j].rest.r))), inv(up)) };
        let mut b = Bent { ahead: [0.; 2], aside: [0.; 2], knee: [0.; 2] };
        for i in 0..2 {
            let (was, now) = (self.down(i), turn(by(self.thigh[i], self.hips), self.down(i)));
            let ahead = |d: V3| (-d[1]).atan2(-d[2]).to_degrees();
            let aside = |d: V3| (d[0] * self.out(i)).clamp(-1., 1.).asin().to_degrees();
            let a = ahead(now) - ahead(was);
            b.ahead[i] = if a > 180. { a - 360. } else if a < -150. { a + 360. } else { a };
            b.aside[i] = aside(now) - aside(was);
            b.knee[i] = degrees(by(self.calf[i], self.thigh[i]));
        }
        b
    }

    /// The body as it stands, but for that.
    fn pose(&self, f: &Figure, s: Set) -> Vec<Trs> {
        let (x, y): (V3, V3) = ([1., 0., 0.], [0., 1., 0.]);
        // About the hip: out to its side first, then ahead.
        let leg = |i: usize, ahead: f32, aside: f32| (self.thigh[i], qmul(axis(x, -ahead.to_radians()), axis(y, -self.out(i) * aside.to_radians())));
        let turns = match s {
            Set::Hips(k) => vec![leg(0, AHEAD[k[0]], 0.), leg(1, AHEAD[k[1]], 0.)],
            Set::Aside(i, up) => vec![leg(i, RAISED[up], ASIDE)],
            Set::Astride(up) => (0..2).map(|i| leg(i, RAISED[up], ASIDE)).collect(),
            Set::Knee(i, k) => vec![(self.calf[i], axis(x, KNEE[k].to_radians()))],
        };
        let mut g: Vec<Trs> = Vec::with_capacity(self.rest.len());
        for (j, joint) in f.joints.iter().enumerate() {
            let mut own = joint.parent.map_or(joint.rest, |p| g[p].then(&joint.rest));
            if let Some((_, q)) = turns.iter().find(|t| t.0 == j) {
                let by = joint.parent.map_or(super::math::STILL, |p| qmul(g[p].r, inv(self.rest[p].r)));
                own.r = super::math::norm(qmul(by, qmul(*q, self.rest[j].r)));
            }
            g.push(own);
        }
        let mut c = Clip { frames: vec![locals(&f.joints, &g)], ..Default::default() };
        super::helpers::drive(f, &mut c);
        c.frames.remove(0)
    }
}

impl Set {
    /// All of them, the ones the others are added to first.
    fn all() -> Vec<Set> {
        let mut all: Vec<Set> = (0..AHEAD.len()).flat_map(|l| (0..AHEAD.len()).map(move |r| Set::Hips([l, r]))).filter(|s| *s != Set::Hips([1, 1])).collect();
        for i in 0..2 {
            all.extend((0..RAISED.len()).map(|up| Set::Aside(i, up)));
            all.extend((1..KNEE.len()).map(|k| Set::Knee(i, k)));
        }
        all.extend((0..RAISED.len()).map(Set::Astride));
        all
    }

    fn much(&self, b: &Bent) -> f32 {
        let out = |i: usize, up: usize| (b.aside[i] / ASIDE).clamp(0., 1.3) * share(&RAISED, up, b.ahead[i]);
        match *self {
            Set::Hips([l, r]) => share(&AHEAD, l, b.ahead[0]) * share(&AHEAD, r, b.ahead[1]),
            Set::Aside(i, up) => out(i, up),
            Set::Astride(up) => out(0, up).min(1.) * out(1, up).min(1.),
            Set::Knee(i, k) => share(&KNEE, k, b.knee[i]),
        }
    }

    /// How much of what is at a place at rest is let go: about the joint, and none of it further off.
    fn goes(&self, l: &Legs, p: V3, k: f32) -> f32 {
        let ease = |x: f32| { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) };
        match *self {
            Set::Knee(i, _) => if p[0] * l.out(i) <= 0. { 0. } else { ease((0.21 * k - len(sub(p, l.rest[l.calf[i]].t))) / (0.06 * k)) },
            _ => { let up = p[2] - l.rest[l.thigh[0]].t[2]; ease((up + 0.36 * k) / (0.08 * k)) * ease((0.20 * k - up) / (0.08 * k)) }
        }
    }
}

/// What a point under a garment has over it: which faces of that may lie on it, and how far off they keep.
type Over = (u32, Vec<u32>, f32);
/// What holds a garment off such a point as it bends: a face of it, where on that, and the way out.
type Held = ([u32; 3], [f32; 3], V3);

/// A garment, by the points of its outer side.
struct Layer {
    /// It swings: where it hangs free it is over other places of the body at each moment. The faces that may be under it, its own
    /// ends, and up to what height it does.
    swings: Option<(Vec<u32>, Vec<bool>, f32)>,
    points: Vec<u32>,
    tris: Vec<[u32; 3]>,
    /// Those round each, and its sides with how long they are at rest.
    round: Vec<Vec<u32>>,
    sides: Vec<(u32, u32, f32)>,
    /// The corner of each thin face across from its longest side: where along that it lies, and how far off.
    thin: Vec<([u32; 3], f32, f32)>,
    /// The faces under each point it may lie on, and how far off it keeps.
    on: Vec<(Vec<u32>, f32)>,
    under: Vec<Over>,
    /// What is tucked into it, which goes under it wherever it goes, by the points of all its sides.
    tucked: Vec<Over>,
    /// How much of each point has something over it that swings. That was moved over it as its bones have it: it goes in and not out.
    lid: Vec<f32>,
    /// Its lining and what is sewn on it, and the sides of those with how long they are.
    with: Vec<With>,
    seams: Vec<(u32, u32, f32)>,
    /// Of one that swings, the points of what is under it and may give way to it, those round each, the faces of them, and how far each may: not at all in a boot.
    gives: Gives,
}
type Gives = (Vec<u32>, Vec<Vec<u32>>, Vec<[u32; 3]>, Vec<f32>);
/// Where points go, and at which picture of a clip.
type Then = (usize, Vec<(u32, V3)>);

/// A point of a garment's other side: the face of the outer one it goes along with, where on it, and how far off it lies
/// along that one's own way out (nothing for a button, which goes whole).
struct With { point: u32, on: [u32; 3], part: [f32; 3], off: Option<f32> }

fn face(at: &[V3], t: &[u32; 3]) -> [V3; 3] { t.map(|v| at[v as usize]) }
fn part(q: V3, [a, b, c]: [V3; 3]) -> [f32; 3] {
    let p = [len(cross(sub(b, q), sub(c, q))), len(cross(sub(c, q), sub(a, q))), len(cross(sub(a, q), sub(b, q)))];
    let all = p.iter().sum::<f32>().max(1e-12);
    p.map(|x| x / all)
}
fn at_part(x: &[V3], t: &[u32; 3], p: &[f32; 3]) -> V3 { (0..3).fold([0.; 3], |s, i| add(s, mul(x[t[i] as usize], p[i]))) }
/// The way out at each point of a cloth.
fn outs(x: &[V3], tris: &[[u32; 3]]) -> Vec<V3> {
    let mut n = vec![[0f32; 3]; x.len()];
    for t in tris { let [a, b, c] = face(x, t); let d = cross(sub(b, a), sub(c, a)); for v in t { n[*v as usize] = add(n[*v as usize], d) } }
    n.into_iter().map(unit).collect()
}
fn away([a, b, c]: [V3; 3]) -> V3 { unit(cross(sub(b, a), sub(c, a))) }

/// The nearest of these faces to a point: how far, where on it, its way out and which.
fn nearest(p: V3, of: impl Iterator<Item = (u32, [V3; 3])>) -> Option<(V3, V3, u32)> {
    let mut best: Option<(f32, V3, [V3; 3], u32)> = None;
    for (n, t) in of {
        let q = closest_on_tri(p, &t);
        let d = len(sub(p, q));
        if best.as_ref().is_none_or(|b| d < b.0) { best = Some((d, q, t, n)) }
    }
    best.map(|(_, q, t, n)| (q, away(t), n))
}

/// How far off a garment's own cloth a pocket, a flap, a band or a lapel may lie all over and still be sewn on it.
const SEWN: f32 = 0.014;
/// A piece no larger than this from its middle, a button or a buckle, goes whole.
const WHOLE: f32 = 0.046;

/// Which faces of a garment's outer side are of a piece sewn on it: it touches nothing of the rest and has that close under it all over.
fn sewn(at: &[V3], own: &[[u32; 3]], k: f32) -> Vec<bool> {
    let mut up: HashMap<u32, u32> = HashMap::new();
    fn root(up: &mut HashMap<u32, u32>, mut v: u32) -> u32 { while let Some(n) = up.get(&v).copied().filter(|n| *n != v) { let far = up.get(&n).copied().unwrap_or(n); up.insert(v, far); v = n } v }
    // One place, one point: a sheet's pieces lie apart in its picture.
    let mut place: HashMap<[u32; 3], u32> = HashMap::new();
    let one = |v: u32, place: &mut HashMap<[u32; 3], u32>| *place.entry(at[v as usize].map(f32::to_bits)).or_insert(v);
    let tris: Vec<[u32; 3]> = own.iter().map(|t| t.map(|v| one(v, &mut place))).collect();
    for t in &tris { for i in 1..3 { let (a, b) = (root(&mut up, t[0]), root(&mut up, t[i])); if a != b { up.insert(a.max(b), a.min(b)); } } }
    let of: Vec<u32> = tris.iter().map(|t| root(&mut up, t[0])).collect();
    let mut large: HashMap<u32, usize> = HashMap::new();
    of.iter().for_each(|o| *large.entry(*o).or_default() += 1);
    if large.len() < 2 { return vec![false; own.len()] }
    let tree = Bvh::new(own.iter().map(|t| face(at, t)).collect());
    // Whether a larger piece has its cloth under this face.
    let on: Vec<bool> = own.par_iter().zip(&of).with_min_len(256).map(|(t, o)| {
        let t3 = face(at, t);
        let n = away(t3);
        let mut from = add(mul(add(add(t3[0], t3[1]), t3[2]), 1. / 3.), mul(n, -5e-5 * k));
        let mut left = SEWN * k;
        for _ in 0..6 {
            let Some(h) = tree.ray(from, mul(n, -1.), left) else { return false };
            let q = h.tri as usize;
            if of[q] != *o && large[&of[q]] > large[o] && dot(n, away(face(at, &own[q]))) > 0.3 { return true }
            (from, left) = (add(from, mul(n, -h.t - 5e-5 * k)), left - h.t - 5e-5 * k);
            if left <= 0. { return false }
        }
        false
    }).collect();
    let mut much: HashMap<u32, usize> = HashMap::new();
    of.iter().zip(&on).filter(|x| *x.1).for_each(|(o, _)| *much.entry(*o).or_default() += 1);
    of.iter().map(|o| much.get(o).is_some_and(|m| *m * 10 > large[o] * 8)).collect()
}

/// The garments that bend with the body, the innermost first: not what swings, which goes by bones of its own, nor a shoe.
fn layers(f: &Figure, k: f32) -> Vec<Layer> {
    let Some(worn) = f.mesh.u32s("worn") else { return Vec::new() };
    let (at, swing) = (&f.mesh.positions, f.mesh.u32s("swing"));
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
    let arm = crate::cloth::wear::arm_bones(f, &names);
    let of = |t: usize, b: &dyn Fn(usize) -> bool| tris[t].iter().any(|v| f.skin[*v as usize].iter().filter(|x| b(x.0 as usize)).map(|x| x.1).sum::<f32>() > 0.5);
    let on_arm = |v: u32| f.skin[v as usize].iter().filter(|x| arm[x.0 as usize]).map(|x| x.1).sum::<f32>() > 0.3;
    let swings = |t: usize| swing.is_some_and(|s| s[t] > 0);
    let normal = super::smooth_normals(&f.mesh);
    let outside = |t: &usize| worn[*t] > 1 && worn[*t] % 2 == 0;
    let free = f.joints.iter().zip(super::globals(&f.joints, &f.rest())).filter(|(j, _)| plain(&j.name).starts_with("thigh_")).map(|(_, g)| g.t[2]).fold(f32::MIN, f32::max) + HANGS * k;
    let swung: Vec<[V3; 3]> = (0..tris.len()).filter(|t| outside(t) && swings(*t)).map(|t| face(at, &tris[t])).collect();
    let swung = (!swung.is_empty()).then(|| Bvh::new(swung));
    // What lies bare under what swings: the crumpled tail of a shirt in the trousers is no wall to a coat.
    let still: Vec<u32> = (0..tris.len()).filter(|t| outside(t) && !swings(*t)).map(|t| t as u32).collect();
    let over_it = (!still.is_empty()).then(|| Bvh::new(still.iter().map(|t| face(at, &tris[*t as usize])).collect()));
    let bare = |t: u32| {
        let t3 = face(at, &tris[t as usize]);
        let n = away(t3);
        let p = add(mul(add(add(t3[0], t3[1]), t3[2]), 1. / 3.), mul(n, 5e-4 * k));
        !over_it.as_ref().and_then(|o| o.ray(p, n, 0.06 * k)).is_some_and(|h| { let o = still[h.tri as usize] as usize; worn[o] / 2 > worn[t as usize] / 2 && dot(n, away(face(at, &tris[o]))) > 0. })
    };
    // Nor what is carried over it, a scabbard on its strap.
    let of_part = f.mesh.u32s("part");
    let own_skin = |t: usize| worn[t] > 0 || of_part.is_none_or(|p| p[t] == 0);
    // The lowest end of each garment but of its sleeves: a shirt whose hem is in the trousers is tucked into them.
    let foot: Vec<Vec<u32>> = (0..=worn.iter().max().map_or(0, |w| w / 2)).map(|g| {
        let own: Vec<[u32; 3]> = (0..tris.len()).filter(|t| outside(t) && worn[*t] / 2 == g).map(|t| tris[t]).collect();
        let mut e: Vec<u32> = super::wear::hems(&own).into_iter().map(|e| e.0).filter(|v| !on_arm(*v)).collect();
        let low = e.iter().map(|v| at[*v as usize][2]).fold(f32::MAX, f32::min);
        e.retain(|v| at[*v as usize][2] < low + 0.08 * k);
        e
    }).collect();
    (1..=worn.iter().max().map_or(0, |w| w / 2)).filter_map(|g| {
        let own: Vec<usize> = (0..tris.len()).filter(|t| worn[*t] == g * 2).collect();
        if own.is_empty() || own.iter().any(|t| of(*t, &|b| names[b].starts_with("ball_"))) { return None }
        let loose = own.iter().any(|t| swings(*t));
        let own: Vec<[u32; 3]> = own.into_iter().map(|t| tris[t]).collect();
        // What is sewn on it goes with the cloth it is on, whatever that does: laid by itself it came off it and through it.
        let is = sewn(at, &own, k);
        let (patches, own): (Vec<_>, Vec<_>) = own.into_iter().zip(is).partition(|x| x.1);
        let (patches, own): (Vec<[u32; 3]>, Vec<[u32; 3]>) = (patches.into_iter().map(|x| x.0).collect(), own.into_iter().map(|x| x.0).collect());
        let mut points: Vec<u32> = own.iter().flatten().copied().collect();
        points.sort_unstable();
        points.dedup();
        let nth = |v: u32| points.binary_search(&v).map_or(u32::MAX, |i| i as u32);
        let own: Vec<[u32; 3]> = own.into_iter().map(|t| t.map(nth)).collect();
        let round = super::dress::round(&own, points.len());
        let here: Vec<V3> = points.iter().map(|v| at[*v as usize]).collect();
        let sides = round.iter().enumerate().flat_map(|(a, n)| n.iter().filter(move |b| **b > a as u32).map(move |b| (a as u32, *b))).map(|(a, b)| (a, b, len(sub(here[a as usize], here[b as usize])))).collect();
        let tree = Bvh::new(own.iter().map(|t| face(&here, t)).collect());
        // What of it is over a point: straight out from there.
        let ends: Vec<bool> = { let mut e = vec![false; here.len()]; super::wear::hems(&own).into_iter().for_each(|(a, b)| (e[a as usize], e[b as usize]) = (true, true)); e };
        let over = |v: u32| -> Option<Over> {
            let (p, n) = (at[v as usize], normal[v as usize]);
            let h = tree.ray(sub(p, mul(n, 0.001 * k)), n, 0.06 * k)?;
            let t = own[h.tri as usize];
            if dot(n, away(face(&here, &t))) <= 0. { return None }
            let q = add(p, mul(n, h.t));
            Some((v, (0..own.len() as u32).filter(|t| len(sub(here[own[*t as usize][0] as usize], q)) < NEAR * k).collect(), h.t.clamp(APART[0] * k, APART[1] * k)))
        };
        let within: Vec<bool> = foot.iter().enumerate().map(|(l, e)| !loose && l > 0 && l < g as usize && !e.is_empty() && e.iter().filter(|v| over(**v).is_some()).count() * 2 > e.len()).collect();
        let of_it = |t: &usize| within.get(worn[*t] as usize / 2).is_some_and(|w| *w) && !swings(*t);
        // What it lies on: all that is under it and stays by it. An arm that hangs beside a shirt's side does not.
        let low: Vec<u32> = (0..tris.len()).filter(|t| worn[*t] / 2 < g && worn[*t] % 2 == 0 && !swings(*t) && !of_it(t)).map(|t| t as u32).filter(|t| !loose || own_skin(*t as usize) && bare(*t)).collect();
        let armed: Vec<bool> = low.iter().map(|t| of(*t as usize, &|b| arm[b])).collect();
        let out = outs(&here, &own);
        let on = points.par_iter().zip(&here).zip(&out).with_min_len(64).map(|((v, p), out)| {
            let sleeve = on_arm(*v);
            let mut l: Vec<(f32, u32)> = low.iter().zip(&armed).filter(|x| sleeve || !x.1).filter_map(|(t, _)| {
                let t3 = face(at, &tris[*t as usize]);
                if len(sub(t3[0], *p)) > 2. * NEAR * k || dot(*out, away(t3)) < 0.2 { return None }
                let d = len(sub(closest_on_tri(*p, &t3), *p));
                (d < NEAR * k).then_some((d, *t))
            }).collect();
            l.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
            l.truncate(120);
            let gap = l.first().map_or(0., |x| x.0.clamp(APART[0] * k, APART[1] * k));
            (l.into_iter().map(|x| x.1).collect(), gap)
        }).collect();
        let mut below: Vec<u32> = low.iter().flat_map(|t| tris[*t as usize]).collect();
        below.sort_unstable();
        below.dedup();
        let under = below.into_par_iter().with_min_len(64).filter_map(|v| if loose && at[v as usize][2] < free { (!on_arm(v)).then(|| (v, Vec::new(), APART[1] * k)) } else { over(v) }).collect();
        let mut tucked: Vec<u32> = (0..tris.len()).filter(of_it).flat_map(|t| tris[t]).collect();
        tucked.sort_unstable();
        tucked.dedup();
        let tucked = tucked.into_par_iter().with_min_len(64).filter_map(|v| {
            // The way out of its lining is in.
            let (p, n) = (at[v as usize], own[tree.nearest(at[v as usize], 0.06 * k)?.2 as usize]);
            let n = away(face(&here, &n));
            tree.ray(sub(p, mul(n, 0.01 * k)), n, 0.07 * k)?;
            Some((v, (0..own.len() as u32).filter(|t| len(sub(here[own[*t as usize][0] as usize], p)) < 1.4 * NEAR * k).collect(), APART[0] * k))
        }).collect();
        let mut lid: Vec<f32> = here.par_iter().zip(&out).with_min_len(64).map(|(p, n)| f32::from(u8::from(!loose && swung.as_ref().is_some_and(|s| s.ray(sub(*p, mul(*n, 0.005 * k)), *n, 0.10 * k).is_some())))).collect();
        for _ in 0..4 { lid = round.iter().zip(&lid).map(|(n, l)| (l + n.iter().map(|i| lid[*i as usize]).sum::<f32>()) / (n.len() + 1) as f32).collect() }
        // Its other side goes along with the point across from it, and a button whole with the one it is on.
        let rest: Vec<[u32; 3]> = tris.iter().zip(worn).filter(|(_, w)| **w == g * 2 + 1).map(|x| *x.0).chain(patches.iter().copied()).collect();
        let on_top: std::collections::HashSet<u32> = patches.iter().flatten().copied().collect();
        let mut other: Vec<u32> = rest.iter().flatten().copied().filter(|v| nth(*v) == u32::MAX).collect();
        other.sort_unstable();
        other.dedup();
        // Across from a point is a face that looks the other way: beside a hem the nearest may be another's.
        let by = |p: V3, n: Option<V3>| {
            let mut best: Option<(f32, V3, u32)> = None;
            for (i, t) in own.iter().enumerate() {
                let t3 = face(&here, t);
                if len(sub(t3[0], p)) > 0.08 * k { continue }
                let q = closest_on_tri(p, &t3);
                let d = len(sub(p, q)) + if n.is_some_and(|n| dot(n, away(t3)) > -0.3) { 0.01 * k } else { 0. };
                if d < best.map_or(0.05 * k, |b| b.0) { best = Some((d, q, i as u32)) }
            }
            best.map(|(_, q, t)| { let t = own[t as usize]; (t, part(q, face(&here, &t))) })
        };
        let mut with: Vec<With> = other.par_iter().with_min_len(64).filter_map(|v| {
            let (p, n) = (at[*v as usize], normal[*v as usize]);
            let (on, part) = by(p, (!on_top.contains(v)).then_some(n))?;
            let (e, n) = (sub(p, at_part(&here, &on, &part)), unit(at_part(&out, &on, &part)));
            let off = dot(e, n);
            Some(With { point: *v, on, part, off: (len(sub(e, mul(n, off))) < 0.005 * k).then_some(off) })
        }).collect();
        let link = super::dress::round(&rest.iter().map(|t| t.map(|v| other.binary_search(&v).map_or(u32::MAX, |i| i as u32))).filter(|t| !t.contains(&u32::MAX)).collect::<Vec<_>>(), other.len());
        let mut seen = vec![false; other.len()];
        for v in 0..other.len() {
            if std::mem::replace(&mut seen[v], true) { continue }
            let (mut piece, mut i) = (vec![v as u32], 0);
            while i < piece.len() { for n in &link[piece[i] as usize] { if !std::mem::replace(&mut seen[*n as usize], true) { piece.push(*n) } } i += 1 }
            let p: Vec<V3> = piece.iter().map(|i| at[other[*i as usize] as usize]).collect();
            let mid = mul(p.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / p.len() as f32);
            if piece.len() < 3 || p.iter().any(|p| len(sub(*p, mid)) > WHOLE * k) { continue }
            if let Some((on, part)) = by(mid, None) { for i in &piece { if let Ok(w) = with.binary_search_by_key(&other[*i as usize], |w| w.point) { with[w] = With { on, part, off: None, ..with[w] } } } }
        }
        let thin = own.iter().filter_map(|t| {
            let q = face(&here, t);
            let side = |i: usize| len(sub(q[(i + 1) % 3], q[(i + 2) % 3]));
            let c = (0..3).max_by(|a, b| side(*a).total_cmp(&side(*b)))?;
            let (a, b) = ((c + 1) % 3, (c + 2) % 3);
            let e = sub(q[b], q[a]);
            let s = (dot(sub(q[c], q[a]), e) / dot(e, e).max(1e-12)).clamp(0., 1.);
            let off = len(sub(q[c], add(q[a], mul(e, s))));
            (off < 0.35 * len(e)).then_some(([t[c], t[a], t[b]], s, off))
        }).collect();
        let mut seams: Vec<(u32, u32, f32)> = rest.iter().flat_map(|t| [(t[0], t[1]), (t[1], t[2]), (t[2], t[0])]).map(|(a, b)| (a.min(b), a.max(b))).filter(|(a, b)| nth(*a) == u32::MAX || nth(*b) == u32::MAX)
            .map(|(a, b)| (a, b, len(sub(at[a as usize], at[b as usize])))).collect();
        seams.sort_unstable_by_key(|s| (s.0, s.1));
        seams.dedup_by_key(|s| (s.0, s.1));
        let gives = if !loose { Default::default() } else {
            let soft: Vec<[u32; 3]> = tris.iter().enumerate().filter(|(t, _)| worn[*t] / 2 < g && worn[*t] % 2 == 0 && !swings(*t) && own_skin(*t)).map(|x| *x.1).filter(|t| !t.iter().any(|v| on_arm(*v))).collect();
            let mut v: Vec<u32> = soft.iter().flatten().copied().collect();
            v.sort_unstable();
            v.dedup();
            let soft: Vec<[u32; 3]> = soft.iter().map(|t| t.map(|x| v.binary_search(&x).unwrap_or(0) as u32)).collect();
            let r = super::dress::round(&soft, v.len());
            let calf: Vec<bool> = names.iter().map(|n| ["calf", "foot", "ball"].iter().any(|b| n.starts_with(b))).collect();
            // Nor what it does not hang over: a leg that steps out of a coat's front has nothing to go in for.
            let hung = Bvh::new(own.iter().map(|t| face(&here, t)).collect());
            let mut far: Vec<f32> = v.par_iter().with_min_len(256).map(|v| { if hung.ray(sub(at[*v as usize], mul(normal[*v as usize], 0.015 * k)), normal[*v as usize], 0.12 * k).is_none() { return 0. }  let low = f.skin[*v as usize].iter().filter(|(b, _)| calf[*b as usize]).map(|x| x.1).sum::<f32>(); (1. - low * 1.6).clamp(0., 1.) }).collect();
            for _ in 0..3 { far = r.iter().zip(&far).map(|(n, l)| (l + n.iter().map(|i| far[*i as usize]).sum::<f32>()) / (n.len() + 1) as f32).collect() }
            (v, r, soft, far)
        };
        let swings = loose.then(|| (low.iter().zip(&armed).filter(|x| !x.1).map(|x| *x.0).collect(), ends, free));
        Some(Layer { swings, points, tris: own, round, sides, thin, on, under, tucked, lid, with, seams, gives })
    }).collect()
}

/// The garments that swing, or the others, settled where the body stands at `at`, each on those under it as they went.
/// `goes`: how much of a point may go.
fn settled(f: &Figure, layers: &[Layer], swing: bool, at: &mut [V3], goes: &(dyn Fn(u32) -> f32 + Sync), k: f32) {
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let mut lower: Vec<[V3; 3]> = Vec::new();
    let rest = &f.mesh.positions;
    for l in layers.iter().filter(|l| l.swings.is_some() == swing) {
        if let Some((low, ..)) = &l.swings { lower = low.iter().map(|t| face(at, &tris[*t as usize])).collect() }
        let up = if swing { outs(at, &tris) } else { Vec::new() };
        let low = Bvh::new(lower.clone());
        let was: Vec<V3> = l.points.iter().map(|v| at[*v as usize]).collect();
        let free: Vec<f32> = l.points.iter().map(|v| goes(*v)).collect();
        // A thin face is drawn out many times before any side of it is.
        let drawn = |x: &mut [V3]| { for ([c, a, b], s, off) in &l.thin {
            let (c, a, b) = (*c as usize, *a as usize, *b as usize);
            let e = sub(x[c], add(mul(x[a], 1. - s), mul(x[b], *s)));
            let (n, most) = (len(e), off * GIVES + 1.5e-3 * k);
            if n > most { let d = mul(e, (n - most) / n * 0.9 / (1. + (1. - s) * (1. - s) + s * s)); x[c] = sub(x[c], d); x[a] = add(x[a], mul(d, 1. - s)); x[b] = add(x[b], mul(d, *s)) }
        } for (a, b, long) in &l.sides {
            let (a, b) = (*a as usize, *b as usize);
            let e = sub(x[b], x[a]);
            let (n, most) = (len(e), long * GIVES + 5e-4 * k);
            if n > most { let d = mul(e, (n - most) / n * 0.45); x[a] = add(x[a], d); x[b] = sub(x[b], d) }
        } };
        let mut x = was.clone();
        let mut lies: Vec<Option<(V3, V3)>> = Vec::new();
        let mut holds: Vec<Option<Held>> = Vec::new();
        for i in 0..TIMES {
            if i % LOOK == 0 {
                lies = (0..x.len()).into_par_iter().with_min_len(64).map(|v| {
                    if free[v] <= 0. { return None }
                    let hangs = l.swings.as_ref().is_some_and(|s| rest[l.points[v] as usize][2] < s.2);
                    let n = if hangs { None } else { nearest(x[v], l.on[v].0.iter().map(|t| (*t, face(at, &tris[*t as usize])))).map(|n| (n.0, n.1)) };
                    if n.is_some_and(|(q, n)| dot(sub(x[v], q), n) <= 0.) { return n }
                    if swing && !hangs { return n }
                    // Not in what it lay on; but it may have come to another place of the clothes under it.
                    low.nearest(x[v], if swing { SWUNG } else { DEEP } * k).map(|(_, q, t)| (q, away(lower[t as usize]))).filter(|(q, n)| dot(sub(x[v], *q), *n) < 0.).or(n)
                }).collect();
                let own = l.swings.as_ref().map(|(_, ends, _)| (Bvh::new(l.tris.iter().map(|t| face(&x, t)).collect()), ends));
                holds = l.under.par_iter().with_min_len(64).map(|(v, near, _)| {
                    if goes(*v) <= 0. { return None }
                    if let Some((own, ends)) = own.as_ref().filter(|_| near.is_empty()) {
                        let (_, q, t) = own.nearest(at[*v as usize], SWUNG * k)?;
                        let t = l.tris[t as usize];
                        let n = away(face(&x, &t));
                        return (dot(n, up[*v as usize]) > 0.3 && !t.iter().any(|v| ends[*v as usize])).then(|| (t, part(q, face(&x, &t)), n));
                    }
                    let (q, n, t) = nearest(at[*v as usize], near.iter().map(|t| (*t, face(&x, &l.tris[*t as usize]))))?;
                    let t = l.tris[t as usize];
                    // Not one that came out past an end of it.
                    let e = sub(at[*v as usize], q);
                    (len(sub(e, mul(n, dot(e, n)))) < 0.004 * k).then(|| (t, part(q, face(&x, &t)), n))
                }).collect();
            }
            // How far it went is evened out along the cloth, but for the last few times.
            if i + 6 < TIMES {
                let d: Vec<V3> = x.iter().zip(&was).map(|(a, b)| sub(*a, *b)).collect();
                x = (0..x.len()).into_par_iter().with_min_len(512).map(|v| {
                    let n = &l.round[v];
                    let mean = mul(n.iter().fold([0.; 3], |s, i| add(s, d[*i as usize])), 1. / n.len().max(1) as f32);
                    add(was[v], add(mul(d[v], 1. - EVEN), mul(mean, EVEN)))
                }).collect();
            }
            for ((x, o), (_, gap)) in x.iter_mut().zip(&lies).zip(&l.on) {
                if let Some((q, n)) = o { let s = dot(sub(*x, *q), *n); if s < *gap { *x = add(*x, mul(*n, gap - s)) } }
            }
            for ((v, _, gap), h) in l.under.iter().zip(&holds) {
                let Some((t, part, n)) = h else { continue };
                let q = (0..3).fold([0.; 3], |s, i| add(s, mul(x[t[i] as usize], part[i])));
                let s = dot(sub(q, at[*v as usize]), *n);
                if s >= *gap { continue }
                let all: f32 = part.iter().map(|p| p * p).sum();
                for i in 0..3 { let o = &mut x[t[i] as usize]; *o = add(*o, mul(*n, (gap - s) * part[i] / all)) }
            }
            for _ in 0..if i + 1 == TIMES { LAST } else { 1 } { drawn(&mut x) }
        }
        let way = outs(&was, &l.tris);
        for ((x, w), (n, lid)) in x.iter_mut().zip(&was).zip(way.iter().zip(&l.lid)) { *x = sub(*x, mul(*n, dot(sub(*x, *w), *n).max(0.) * lid)) }
        if swing { x.iter_mut().zip(&was).for_each(|(x, w)| { let (d, most) = (sub(*x, *w), 1.5 * SWUNG * k); if len(d) > most { *x = add(*w, mul(d, most / len(d))) } }) }
        // What is further off stays where its bones have it.
        x.iter_mut().zip(&was).zip(&free).filter(|x| *x.1 < 1.).for_each(|((x, w), k)| *x = add(*w, mul(sub(*x, *w), *k)));
        for (v, x) in l.points.iter().zip(&x) { at[*v as usize] = *x }
        // The other side keeps as far off as it lay, along the cloth's own way out.
        let out = outs(&x, &l.tris);
        for w in &l.with {
            let (to, v) = (at_part(&x, &w.on, &w.part), w.point as usize);
            let along = add(at[v], sub(to, at_part(&was, &w.on, &w.part)));
            at[v] = w.off.map_or(along, |off| {
                let so = (0..3).map(|i| free[w.on[i] as usize] * w.part[i]).sum::<f32>();
                add(along, mul(sub(add(to, mul(unit(at_part(&out, &w.on, &w.part)), off)), along), so))
            });
        }
        for _ in 0..LAST { for (a, b, long) in &l.seams {
            let (a, b) = (*a as usize, *b as usize);
            let own = [a, b].map(|v| l.points.binary_search(&(v as u32)).is_err() as u8 as f32);
            let (e, most) = (sub(at[b], at[a]), long * GIVES + 5e-4 * k);
            let n = len(e);
            if n > most { let d = mul(e, (n - most) / n / (own[0] + own[1])); at[a] = add(at[a], mul(d, own[0])); at[b] = sub(at[b], mul(d, own[1])) }
        } }
        let deeper: Vec<Option<V3>> = l.tucked.par_iter().with_min_len(64).map(|(v, near, gap)| {
            if goes(*v) <= 0. { return None }
            let p = at[*v as usize];
            let (q, n, _) = nearest(p, near.iter().map(|t| (*t, face(&x, &l.tris[*t as usize]))))?;
            let s = dot(sub(p, q), n);
            (s > -gap).then(|| sub(p, mul(n, s + gap)))
        }).collect();
        for ((v, ..), p) in l.tucked.iter().zip(deeper) { if let Some(p) = p { at[*v as usize] = p } }
        lower.extend(l.tris.iter().map(|t| face(&x, t)));
    }
}

/// How far what is under what swings may be out of it and still give way to it, how far under it it goes, and how many times how
/// far it goes is evened out over what is round it.
const OUT: f32 = 0.035;
const UNDER: f32 = 0.004;
const EVENED: usize = 6;

/// What is under a garment that swings, legs and trousers in a coat, gives way to it where the two still cross: the cloth over it is
/// what one sees. Where each such point goes, by where all points stand.
fn give(layers: &[Layer], tris: &[[u32; 3]], at: &[V3], k: f32) -> Vec<(u32, V3)> {
    let mut out: HashMap<u32, V3> = HashMap::new();
    let up = if layers.iter().any(|l| l.swings.is_some()) { outs(at, tris) } else { return Vec::new() };
    // Its lining and what is sewn on it goes with the cloth it is on, and takes that in with it where it comes out itself.
    let rides: HashMap<u32, ([u32; 3], [f32; 3])> = layers.iter().filter(|l| l.swings.is_none()).flat_map(|l| l.with.iter().map(|w| (w.point, (w.on.map(|v| l.points[v as usize]), w.part)))).collect();
    let ride = |d: &dyn Fn(u32) -> Option<V3>, on: &[u32; 3], part: &[f32; 3]| on.iter().zip(part).fold([0.; 3], |s, (v, k)| d(*v).map_or(s, |d| add(s, mul(d, *k))));
    for l in layers {
        let Some((_, ends, _)) = &l.swings else { continue };
        let own: Vec<[V3; 3]> = l.tris.iter().map(|t| t.map(|v| at[l.points[v as usize] as usize])).collect();
        let tree = Bvh::new(own);
        let (points, round, soft, far) = &l.gives;
        let nth = |v: u32| points.binary_search(&v).ok();
        let mut patches: Vec<(u32, [usize; 3], [f32; 3])> = rides.iter().filter_map(|(v, (on, part))| { let [a, b, c] = on.map(nth); Some((*v, [a?, b?, c?], *part)) }).collect();
        patches.sort_unstable_by_key(|p| p.0);
        let mut d = vec![[0f32; 3]; points.len()];
        for turn in 0..3 {
            // How far a place of it is to go in, when it is not `under` the cloth over it by so much.
            let goes = |p: V3, up: V3, under: f32| -> Option<V3> {
                let (d, q, t) = tree.nearest(p, OUT * k)?;
                let n = away(tree.triangles()[t as usize]);
                let s = dot(sub(p, q), n);
                // Beside the end of it nothing is over it, and what looks another way is the other side of a leg.
                (s > -under && dot(n, up) >= 0.2 && len(sub(sub(p, q), mul(n, s))) <= 0.004 * k + 0.2 * d && !l.tris[t as usize].iter().any(|v| ends[*v as usize])).then(|| mul(n, -(s + under)))
            };
            let now: Vec<V3> = points.iter().zip(&d).map(|(v, d)| add(at[*v as usize], *d)).collect();
            let mut need: Vec<V3> = points.par_iter().zip(&now).with_min_len(128).map(|(v, p)| if rides.contains_key(v) { [0.; 3] } else { goes(*p, up[*v as usize], UNDER * k).unwrap_or([0.; 3]) }).collect();
            // A face between points that are under it may still stand out of a hollow.
            let mids: Vec<Option<V3>> = soft.par_iter().with_min_len(128).map(|t| { let [a, b, c] = t.map(|v| now[v as usize]); goes(mul(add(add(a, b), c), 1. / 3.), away([a, b, c]), UNDER * 0.5 * k) }).collect();
            for (t, m) in soft.iter().zip(mids) { if let Some(m) = m { for v in t { let e = &mut need[*v as usize]; if len(m) > len(*e) { *e = m } } } }
            let out: Vec<Option<V3>> = patches.par_iter().with_min_len(128).map(|(v, on, part)| {
                let p = add(at[*v as usize], on.iter().zip(part).fold([0.; 3], |s, (i, k)| add(s, mul(d[*i], *k))));
                goes(p, up[points[on[0]] as usize], UNDER * 0.5 * k)
            }).collect();
            for ((_, on, _), m) in patches.iter().zip(out) { if let Some(m) = m { for i in on { if len(m) > len(need[*i]) { need[*i] = m } } } }
            if need.iter().all(|d| len(*d) < 5e-4 * k) { break }
            // Those round it go some of the way with it, and none less than it has to.
            let mut by = need.clone();
            for _ in 0..if turn == 0 { EVENED } else { 3 } {
                by = (0..by.len()).into_par_iter().with_min_len(512).map(|i| {
                    let mean = mul(round[i].iter().fold(by[i], |s, n| add(s, by[*n as usize])), 1. / (round[i].len() + 1) as f32);
                    let (m, s) = (len(need[i]), dot(mean, unit(need[i])));
                    if m > 0. && s < m { add(mean, mul(unit(need[i]), m - s)) } else { mean }
                }).collect();
            }
            d.iter_mut().zip(by).zip(far).for_each(|((d, b), far)| { *d = add(*d, mul(b, *far)); let l = len(*d); if l > OUT * k { *d = mul(*d, OUT * k / l) } });
        }
        for (v, d) in points.iter().zip(d).filter(|x| len(x.1) > LEAST * k) { let e = out.entry(*v).or_insert([0.; 3]); if len(d) > len(*e) { *e = d } }
    }
    let on: Vec<(u32, V3)> = rides.iter().map(|(v, (on, part))| (*v, ride(&|v| out.get(&v).copied(), on, part))).collect();
    for (v, d) in on { if len(d) > LEAST * k { out.insert(v, d); } else { out.remove(&v); } }
    let mut out: Vec<(u32, V3)> = out.into_iter().collect();
    out.sort_unstable_by_key(|x| x.0);
    out
}

/// Whether what lies under a garment that does not swing is out of it anywhere, or it is in that, seen or not, by more than a thread.
fn out(layers: &[Layer], tris: &[[u32; 3]], at: &[V3], k: f32) -> bool {
    let past = |p: V3, by: f32, of: Option<(V3, V3, u32)>| of.is_some_and(|(q, n, _)| {
        let (e, s) = (sub(p, q), dot(sub(p, q), n) * by);
        s > 0.0015 * k && len(sub(e, mul(n, s * by))) < 0.004 * k
    });
    layers.iter().filter(|l| l.swings.is_none()).any(|l| {
        l.under.par_iter().with_min_len(64).any(|(v, near, _)| past(at[*v as usize], 1., nearest(at[*v as usize], near.iter().map(|t| (*t, l.tris[*t as usize].map(|i| at[l.points[i as usize] as usize]))))))
            || l.points.par_iter().zip(&l.on).with_min_len(64).any(|(v, (low, _))| past(at[*v as usize], -1., nearest(at[*v as usize], low.iter().map(|t| (*t, face(at, &tris[*t as usize]))))))
    })
}

/// How often what goes through itself is looked for, and how much less of a move is kept each time: none the last.
const CLEARS: usize = 5;
const LESS: f32 = 0.4;
/// And how much more of it the next point along the cloth may keep.
const RAMP: f32 = 0.2;
/// What is drawn out further than it gives, and so far round it, is laid as it was: that is what draws it together.
const ROUND: usize = 8;

/// A garment that swings in this clip, laid off the body at these moments, goes through itself nowhere that its bones had it clear of itself:
/// at such places it is moved less, at a moment and halfway to the next. `on`: what other shapes do to it at a frame.
#[allow(clippy::too_many_arguments)]
fn clear(f: &Figure, l: &Layer, c: usize, k: f32, moments: &[(usize, usize)], moves: &mut [Vec<(u32, V3)>], on: &(dyn Fn(usize) -> HashMap<u32, V3> + Sync)) {
    let own: Vec<usize> = (0..moments.len()).filter(|m| moments[*m].0 == c).collect();
    let part: Vec<Option<HashMap<u32, V3>>> = moves.iter().zip(moments).map(|(v, m)| (m.0 == c).then(|| v.iter().filter(|x| l.points.binary_search(&x.0).is_ok()).copied().collect())).collect();
    let mut spots: Vec<(usize, Vec<(usize, f32)>)> = own.iter().map(|m| (moments[*m].1, vec![(*m, 1.)])).collect();
    for w in own.windows(2) {
        let (a, b) = (moments[w[0]].1, moments[w[1]].1);
        if b > a + 1 { let i = (a + b) / 2; let t = (i - a) as f32 / (b - a) as f32; spots.push((i, vec![(w[0], 1. - t), (w[1], t)])) }
    }
    let mut keep: Vec<Vec<f32>> = vec![Vec::new(); moments.len()];
    for m in &own { keep[*m] = vec![1.; l.points.len()] }
    let put = |bones: &[Xf], on: &HashMap<u32, V3>, by: &[(usize, f32)], keep: &[Vec<f32>]| -> Vec<V3> {
        l.points.iter().enumerate().map(|(n, v)| {
            let mut p = on.get(v).map_or(f.mesh.positions[*v as usize], |d| add(f.mesh.positions[*v as usize], *d));
            for (m, k) in by { if let Some(d) = part[*m].as_ref().and_then(|p| p.get(v)) { p = add(p, mul(*d, k * keep[*m][n])) } }
            blend(bones, &f.skin[*v as usize]).point(p)
        }).collect()
    };
    let stood: Vec<_> = spots.par_iter().map(|(i, _)| {
        let (bones, on): (Vec<Xf>, _) = (f.moves(&f.clips[c].frames[*i]), on(*i));
        let at = put(&bones, &on, &[], &keep);
        let mut was = crate::cloth::untangle::crossed(&at, &l.tris);
        // Where its bones draw it out until it would tear, being laid is what mends it, and it stays.
        let mut torn = vec![false; at.len()];
        for (a, b, long) in &l.sides { if len(sub(at[*a as usize], at[*b as usize])) > long * GIVES + 5e-3 * k { (torn[*a as usize], torn[*b as usize]) = (true, true) } }
        for _ in 0..ROUND { torn = (0..torn.len()).map(|v| torn[v] || l.round[v].iter().any(|n| torn[*n as usize])).collect() }
        for (w, t) in was.iter_mut().zip(&l.tris) { *w |= t.iter().any(|v| torn[*v as usize]) }
        (was, bones, on)
    }).collect();
    let mut look = vec![true; spots.len()];
    for turn in 1..=CLEARS {
        let bad: Vec<Vec<u32>> = spots.par_iter().zip(&stood).zip(&look).map(|(((_, by), (was, bones, on)), look)| {
            if !look { return Vec::new() }
            crate::cloth::untangle::crossed(&put(bones, on, by, &keep), &l.tris).into_iter().zip(was).zip(&l.tris).filter(|((now, was), _)| *now && !**was).flat_map(|(_, t)| *t).collect()
        }).collect();
        if bad.iter().all(|b| b.is_empty()) { break }
        let mut less: HashMap<usize, Vec<u32>> = HashMap::new();
        for ((_, by), b) in spots.iter().zip(&bad) { if !b.is_empty() { for (m, _) in by { less.entry(*m).or_default().extend(b) } } }
        for (m, v) in &mut less {
            v.sort_unstable();
            v.dedup();
            let k = &mut keep[*m];
            for v in v { k[*v as usize] *= if turn == CLEARS { 0. } else { LESS } }
            for _ in 0..(1. / RAMP) as usize { *k = (0..k.len()).map(|v| l.round[v].iter().fold(k[v], |a, n| a.min(k[*n as usize] + RAMP))).collect() }
        }
        look = spots.iter().map(|(_, by)| by.iter().any(|(m, _)| less.contains_key(m))).collect();
    }
    let with: HashMap<u32, &With> = l.with.iter().map(|w| (w.point, w)).collect();
    for m in own {
        let kept = &keep[m];
        for (v, d) in &mut moves[m] {
            let much = l.points.binary_search(v).ok().map(|n| kept[n]).or_else(|| with.get(v).map(|w| (0..3).map(|i| kept[w.on[i] as usize] * w.part[i]).sum()));
            if let Some(much) = much { *d = mul(*d, much) }
        }
    }
}

/// The shapes the clothes of a figure have in its clips, by number, and how much of each every frame has.
pub fn flexed(f: &Figure) -> (Vec<Morph>, Vec<Vec<Vec<f32>>>) {
    let none = || (Vec::new(), f.clips.iter().map(|c| vec![Vec::new(); c.frames.len()]).collect());
    let Some(legs) = Legs::of(f) else { return none() };
    let k = super::poke::size(f);
    let sets = Set::all();
    let bent: Vec<Vec<Bent>> = f.clips.iter().map(|c| c.frames.iter().map(|p| legs.bent(f, p)).collect()).collect();
    // Only those its clips come near to; each has its own name whichever they are.
    let used: Vec<(usize, Set)> = sets.iter().copied().enumerate().filter(|(_, s)| bent.iter().flatten().any(|b| s.much(b) > 0.02)).collect();
    let layers = layers(f, k);
    if layers.is_empty() { return none() }
    // What the clothes go in a pose, from where its bones and these have them.
    let lain = |pose: &[Trs], on: &HashMap<u32, V3>, swing: bool, goes: &(dyn Fn(u32) -> f32 + Sync)| -> Vec<(u32, V3)> {
        let by: Vec<Xf> = f.moves(pose);
        let was: Vec<V3> = f.mesh.positions.iter().zip(&f.skin).enumerate().map(|(v, (p, h))| blend(&by, h).point(on.get(&(v as u32)).map_or(*p, |d| add(*p, *d)))).collect();
        let mut at = was.clone();
        settled(f, &layers, swing, &mut at, goes, k);
        at.iter().zip(&was).enumerate().filter(|(_, (a, b))| a != b).filter_map(|(v, (a, b))| {
            let back = super::math::invert(&blend(&by, &f.skin[v]));
            // Between bones that part far a place at rest is next to nothing, and a move there no measure of one here.
            let (d, far) = (sub(back.point(*a), back.point(*b)), 1.5 * len(sub(*a, *b)));
            let d = if len(d) > far { mul(d, far / len(d)) } else { d };
            (len(d) > LEAST * k).then_some((v as u32, d))
        }).collect()
    };
    let sum = |shapes: &[(Set, Morph)], b: &Bent| {
        let mut on: HashMap<u32, V3> = HashMap::new();
        for (o, m) in shapes { let a = o.much(b); if a > 1e-3 { for (v, d) in &m.moves { let e = on.entry(*v).or_insert([0.; 3]); *e = add(*e, mul(*d, a)) } } }
        on
    };
    // A cuff or a glove that hangs beside a hip does not bend with it.
    let arm = crate::cloth::wear::arm_bones(f, &f.joints.iter().map(|j| plain(&j.name)).collect::<Vec<_>>());
    // Nor what goes with a lame strapped over it: moved with the bend it would come up through that.
    let lame = super::harness::lames(f);
    let on_arm: Vec<f32> = f.skin.iter().map(|h| h.iter().map(|x| if arm[x.0 as usize] { x.1 } else if lame[x.0 as usize] { x.1 * 0.6 } else { 0. }).sum()).collect();
    let name = |n: usize| format!("{}{:02}", super::mend::NAME, n + 1);
    let mut shapes: Vec<(Set, Morph)> = Vec::new();
    // Those out to a side are what is left once the thighs' own are on, and those of both sides what is left of that.
    let turn = |s: &Set| match s { Set::Hips(_) => 0, Set::Astride(_) => 2, _ => 1 };
    let set = |shapes: &[(Set, Morph)], s: Set| { let pose = legs.pose(f, s); lain(&pose, &sum(shapes, &legs.bent(f, &pose)), false, &|v| s.goes(&legs, f.mesh.positions[v as usize], k) * (1. - on_arm[v as usize] / 0.3).max(0.)) };
    for now in 0..3 {
        let new: Vec<(Set, Morph)> = used.par_iter().filter(|(_, s)| turn(s) == now).map(|(n, s)| (*s, Morph { name: name(*n), moves: set(&shapes, *s) })).collect();
        shapes.extend(new);
    }
    shapes.retain(|s| !s.1.moves.is_empty());
    let mut amounts: Vec<Vec<Vec<f32>>> = bent.iter().map(|c| c.iter().map(|b| shapes.iter().map(|(s, _)| (s.much(b) * 1e3).round() / 1e3).collect()).collect()).collect();
    let mut all: Vec<Morph> = Vec::new();
    // A shape made for some moment of a clip, that goes to nothing by the ones before and after it.
    let mut add_at = |moments: &[(usize, usize)], n: usize, name: String, moves: Vec<(u32, V3)>| {
        let (c, i) = moments[n];
        let of = |m: Option<&(usize, usize)>| m.filter(|m| m.0 == c).map(|m| m.1);
        let (before, after) = (of(n.checked_sub(1).and_then(|n| moments.get(n))), of(moments.get(n + 1)));
        for (o, frames) in amounts.iter_mut().enumerate() { for (j, a) in frames.iter_mut().enumerate() {
            let to = if j < i { before } else { after };
            a.push(if o != c { 0. } else if j == i { 1. } else { to.map_or(0., |t| ((1. - (j as f32 - i as f32) / (t as f32 - i as f32)).max(0.) * 1e3).round() / 1e3) })
        } }
        all.push(Morph { name, moves });
    };
    // What the angles alone leave where one sees it, in a crease of two of them at once or as a back bends too, is settled as it lies then.
    let looks: Vec<(usize, usize)> = f.clips.iter().enumerate().flat_map(|(c, clip)| super::poke::stops(clip.frames.len()).into_iter().map(move |i| (c, i))).collect();
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let (eye, sides) = (super::look::Worn::new(f), super::look::sides());
    let mut left: HashMap<usize, HashMap<u32, V3>> = HashMap::new();
    if let Some(eye) = eye {
        let about: Vec<Set> = [Set::Hips([0, 0])].into_iter().chain((0..2).map(|i| Set::Knee(i, 1))).collect();
        let new: Vec<(usize, Vec<(u32, V3)>)> = looks.par_iter().enumerate().filter_map(|(n, (c, i))| {
            let (pose, mut on) = (&f.clips[*c].frames[*i], sum(&shapes, &bent[*c][*i]));
            let by: Vec<Xf> = f.moves(pose);
            let put = |on: &HashMap<u32, V3>| -> Vec<V3> { f.mesh.positions.iter().zip(&f.skin).enumerate().map(|(v, (p, h))| blend(&by, h).point(on.get(&(v as u32)).map_or(*p, |d| add(*p, *d)))).collect() };
            let was = Some(put(&on)).filter(|at| out(&layers, &tris, at, k)).map(|at| super::poke::bare(f, &eye, &sides, &at)).filter(|a| *a > 0.)?;
            let moves = lain(pose, &on, false, &|v| about.iter().map(|s| s.goes(&legs, f.mesh.positions[v as usize], k)).fold(0., f32::max) * (1. - on_arm[v as usize] / 0.3).max(0.));
            for (v, d) in &moves { let e = on.entry(*v).or_insert([0.; 3]); *e = add(*e, *d) }
            // Only one that betters it.
            (super::poke::bare(f, &eye, &sides, &put(&on)) < was * 0.7).then_some((n, moves))
        }).collect();
        for (n, moves) in new { left.insert(n, moves.iter().copied().collect()); add_at(&looks, n, name(sets.len() + n), moves) }
    }
    if layers.iter().any(|l| l.swings.is_some()) {
        // All that is on at a frame, but for what swings.
        let on = |c: usize, i: usize| {
            let mut on = sum(&shapes, &bent[c][i]);
            for (n, moves) in &left {
                let (o, at) = looks[*n];
                if o != c { continue }
                let next = |m: Option<&(usize, usize)>| m.filter(|m| m.0 == c).map(|m| m.1);
                let to = if i == at { None } else if i < at { next(n.checked_sub(1).and_then(|n| looks.get(n))) } else { next(looks.get(n + 1)) };
                let much = if i == at { 1. } else { to.map_or(0., |t| (1. - (i as f32 - at as f32) / (t as f32 - at as f32)).max(0.)) };
                if much > 0. { for (v, d) in moves { let e = on.entry(*v).or_insert([0.; 3]); *e = add(*e, mul(*d, much)) } }
            }
            on
        };
        // What swings has a place of its own at each moment of a clip: it is settled at some of them, and goes from one to the next.
        let moments: Vec<(usize, usize)> = f.clips.iter().enumerate().flat_map(|(c, clip)| {
            let last = clip.frames.len().saturating_sub(1);
            let n = ((last as f32 / clip.fps / APART_S) as usize).clamp(1, MOMENTS);
            let even: Vec<(usize, usize)> = (0..=n).map(|i| (c, i * last / n)).collect();
            if n < MOMENTS { return even }
            // More of a long clip than there are moments for: they lie closer where the cloth goes fast, as one sits down or gets up.
            let some: Vec<usize> = { let all: Vec<u32> = layers.iter().filter(|l| l.swings.is_some()).flat_map(|l| l.points.iter().copied()).collect(); all.iter().step_by((all.len() / 200).max(1)).map(|v| *v as usize).collect() };
            let at: Vec<Vec<V3>> = clip.frames.par_iter().map(|p| {
                let (by, hips) = (f.moves(p), super::math::invert(&globals(&f.joints, p)[legs.hips].xf()));
                some.iter().map(|v| hips.point(blend(&by, &f.skin[*v]).point(f.mesh.positions[*v]))).collect()
            }).collect();
            let fast: Vec<f32> = at.windows(2).map(|w| w[0].iter().zip(&w[1]).map(|(a, b)| len(sub(*a, *b))).sum()).collect();
            let all = fast.iter().sum::<f32>().max(1e-9);
            let (mut gone, mut sum) = (vec![0usize], 0f32);
            for (i, s) in fast.iter().enumerate() {
                sum += 0.7 * s / all + 0.3 / last as f32;
                if sum * n as f32 >= gone.len() as f32 && ((i + 1 - gone[gone.len() - 1]) as f32 / clip.fps >= APART_S - 1e-3) { gone.push(i + 1) }
            }
            if let Some(l) = gone.last_mut().filter(|l| **l > 0 && (last - **l) as f32 / clip.fps < APART_S) { *l = last } else { gone.push(last) }
            gone.dedup();
            gone.into_iter().map(|i| (c, i)).collect()
        }).collect();
        let mut new: Vec<Vec<(u32, V3)>> = moments.par_iter().map(|(c, i)| lain(&f.clips[*c].frames[*i], &on(*c, *i), true, &|_| 1.)).collect();
        for l in layers.iter().filter(|l| l.swings.is_some()) { for c in 0..f.clips.len() { clear(f, l, c, k, &moments, &mut new, &|i| on(c, i)) } }
        // What is still through it gives way, at each of them; and between two of them, where that is not enough, at one more.
        let gives = |c: usize, i: usize, by: &[(&Vec<(u32, V3)>, f32)]| -> Vec<(u32, V3)> {
            let mut on = on(c, i);
            for (m, k) in by { for (v, d) in *m { let e = on.entry(*v).or_insert([0.; 3]); *e = add(*e, mul(*d, *k)) } }
            let bones: Vec<Xf> = f.moves(&f.clips[c].frames[i]);
            let at: Vec<V3> = f.mesh.positions.iter().zip(&f.skin).enumerate().map(|(v, (p, h))| blend(&bones, h).point(on.get(&(v as u32)).map_or(*p, |d| add(*p, *d)))).collect();
            give(&layers, &tris, &at, k).into_iter().map(|(v, d)| { let b = super::math::invert(&blend(&bones, &f.skin[v as usize])); let (p, o) = (at[v as usize], add(at[v as usize], d)); (v, sub(b.point(o), b.point(p))) }).map(|(v, d)| (v, if len(d) > OUT * 1.5 * k { mul(d, OUT * 1.5 * k / len(d)) } else { d })).collect()
        };
        let sum_of = |a: &mut Vec<(u32, V3)>, more: Vec<(u32, V3)>| { let mut m: HashMap<u32, V3> = a.iter().copied().collect(); for (v, d) in more { let e = m.entry(v).or_insert([0.; 3]); *e = add(*e, d) } *a = m.into_iter().collect(); a.sort_unstable_by_key(|x| x.0) };
        let more: Vec<Vec<(u32, V3)>> = moments.par_iter().zip(&new).map(|((c, i), m)| gives(*c, *i, &[(m, 1.)])).collect();
        new.iter_mut().zip(more).for_each(|(m, g)| sum_of(m, g));
        let between: Vec<Option<Then>> = (1..moments.len()).into_par_iter().map(|n| {
            let ((c, a), (o, z)) = (moments[n - 1], moments[n]);
            if c != o || z < a + 2 { return None }
            let i = (a + z) / 2;
            let t = (i - a) as f32 / (z - a) as f32;
            let g = gives(c, i, &[(&new[n - 1], 1. - t), (&new[n], t)]);
            if g.iter().filter(|x| len(x.1) > (UNDER + 0.0015) * k).count() < 6 { return None }
            let mut m: Vec<(u32, V3)> = new[n - 1].iter().map(|(v, d)| (*v, mul(*d, 1. - t))).collect();
            sum_of(&mut m, new[n].iter().map(|(v, d)| (*v, mul(*d, t))).collect());
            sum_of(&mut m, g);
            Some((i, m))
        }).collect();
        let (moments, new) = {
            let (mut at, mut all) = (Vec::new(), Vec::new());
            for (n, (m, moves)) in moments.iter().zip(new).enumerate() {
                if let Some((i, g)) = n.checked_sub(1).and_then(|n| between[n].clone()) { at.push((m.0, i)); all.push(g) }
                at.push(*m);
                all.push(moves);
            }
            (at, all)
        };
        for (n, moves) in new.into_iter().enumerate() {
            if moves.iter().all(|m| len(m.1) < APART[0] * k) { continue }
            add_at(&moments, n, name(sets.len() + looks.len() + n), moves);
        }
    }
    (shapes.into_iter().map(|s| s.1).chain(all).collect(), amounts)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_angle_is_shared_by_the_two_it_is_between() {
        for x in [-80f32, -30., -12., 0., 20., 45., 100., 150.] {
            let all: Vec<f32> = (0..AHEAD.len()).map(|i| share(&AHEAD, i, x)).collect();
            assert!((all.iter().sum::<f32>() - 1.).abs() < 1e-5 && all.iter().filter(|a| **a > 0.).count() <= 2, "{x}: {all:?}");
        }
    }
}
