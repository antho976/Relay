//! A whole body that reaches: where an arm alone is too short, the shoulder, the back, the hips,
//! the knees and at last the heels help, the feet staying where they stand and the body's weight
//! over them.
//!
//! Fourteen numbers a frame say how the trunk helps: the hips moved and turned, the back bent, the
//! shoulder brought up and forward, the heels raised. The least of them that brings the shoulder
//! near enough is found by least squares, with legs, balance and joints that do not go past their
//! ends weighing far more than comfort. Legs and arms are then solved exactly on that trunk.

use super::act::{bend, curl, limb, turned_to};
use super::feet::Sole;
use super::math::{axis, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::moved::plain;
use super::{globals, motion, Clip, Figure};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use serde_json::json;

/// Hips moved (its left, back, up), hips turned, back turned (each about its left, its back and
/// up), heels up, and for each of two arms its shoulder forward and up.
const N: usize = 14;
type Help = [f32; N];

/// How much of each a body gives as readily as of the others: metres for a leg of 0.86 m, degrees.
const EASY: Help = [0.09, 0.08, 0.20, 34., 10., 24., 36., 13., 20., 9., 14., 14., 14., 14.];
/// The furthest each goes, both ways.
const ENDS: [[f32; 2]; N] = [[-0.3, 0.3], [-0.35, 0.35], [-0.62, 0.12], [-15., 62.], [-20., 20.], [-45., 45.], [-25., 62.], [-28., 28.], [-38., 38.], [0., 42.], [-15., 25.], [-6., 32.], [-15., 25.], [-6., 32.]];
/// How high over the floor a point of a sole still carries weight: a heel modelled a little high is a heel.
const TOUCH: f32 = 0.025;
/// The share of an arm's length at which the body begins to help.
const NEAR: f32 = 0.93;

/// A hand that already holds on to something.
pub struct Hold {
    /// From its end to its root.
    pub line: Vec<usize>,
    /// How much, each frame.
    pub by: Vec<f32>,
}

/// How much of the body is on each bone and where, seen from the bone.
pub struct Weight(Vec<(f32, V3)>);

impl Weight {
    /// Read off the skin, as if it were filled; shares of a person's body by name where there is none.
    pub fn of(f: &Figure, rest: &[Trs]) -> Weight {
        let n = f.joints.len();
        let mut on = vec![(0f64, [0f64; 3]); n];
        let kids: Vec<Vec<V3>> = (0..n).map(|j| (0..n).filter(|&k| f.joints[k].parent == Some(j)).map(|k| rest[k].t).collect()).collect();
        for t in 0..f.mesh.faces() {
            let v = f.mesh.face_verts(t);
            let p: Vec<V3> = v.iter().map(|v| f.mesh.positions[*v as usize]).collect();
            let mid = mul(add(add(p[0], p[1]), p[2]), 1. / 3.);
            for corner in v {
                for (j, w) in f.skin[*corner as usize].iter().take_while(|(_, w)| *w > 0.) {
                    let j = *j as usize;
                    // A wedge from the bone out to the skin.
                    let from = kids[j].iter().map(|k| { let (d, x) = super::check::to_segment(mid, rest[j].t, *k); (d, lerp(rest[j].t, *k, x)) }).min_by(|a, b| a.0.total_cmp(&b.0)).map_or(rest[j].t, |x| x.1);
                    let (a, b, c) = (sub(p[0], from), sub(p[1], from), sub(p[2], from));
                    let size = dot(a, cross(b, c)) as f64 * *w as f64 / 18.;
                    let at = add(from, mul(add(add(a, b), c), 0.25));
                    on[j].0 += size;
                    (0..3).for_each(|k| on[j].1[k] += at[k] as f64 * size);
                }
            }
        }
        let all: f64 = on.iter().map(|x| x.0.max(0.)).sum();
        if all < 1e-6 {
            return Weight((0..n).map(|j| {
                let share = match plain(&f.joints[j].name).trim_end_matches(['l', 'r']).trim_end_matches('_') {
                    "head" => 0.08, "pelvis" => 0.14, "upperarm" => 0.028, "lowerarm" => 0.016, "hand" => 0.006, "thigh" => 0.1, "calf" => 0.047, "foot" => 0.014,
                    s if s.starts_with("spine") => 0.36 / (0..n).filter(|&k| plain(&f.joints[k].name).starts_with("spine")).count() as f32,
                    _ => 0.,
                };
                let to = kids[j].iter().max_by(|a, b| len(sub(**a, rest[j].t)).total_cmp(&len(sub(**b, rest[j].t)))).map_or([0.; 3], |k| mul(sub(*k, rest[j].t), 0.45));
                (share, turn(inv(rest[j].r), to))
            }).collect());
        }
        Weight(on.iter().zip(rest).map(|((m, c), g)| if *m <= 1e-9 { (0., [0.; 3]) } else { ((*m / all) as f32, turn(inv(g.r), sub(c.map(|x| (x / m) as f32), g.t))) }).collect())
    }

    /// The middle of the body's weight in a pose.
    pub fn middle(&self, g: &[Trs]) -> V3 {
        let all: f32 = self.0.iter().map(|x| x.0).sum();
        mul(self.0.iter().zip(g).fold([0.; 3], |s, ((m, c), g)| add(s, mul(g.point(*c), *m))), 1. / all.max(1e-9))
    }
}

/// The outline round points on the floor, as it goes round to the left.
pub fn outline(mut p: Vec<[f32; 2]>) -> Vec<[f32; 2]> {
    p.sort_by(|a, b| a[0].total_cmp(&b[0]).then(a[1].total_cmp(&b[1])));
    p.dedup();
    if p.len() < 3 {
        return p;
    }
    let side = |a: [f32; 2], b: [f32; 2], c: [f32; 2]| (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
    let half = |p: &mut dyn Iterator<Item = [f32; 2]>| {
        let mut o: Vec<[f32; 2]> = Vec::new();
        for q in p {
            while o.len() > 1 && side(o[o.len() - 2], o[o.len() - 1], q) <= 1e-9 {
                o.pop();
            }
            o.push(q);
        }
        o.pop();
        o
    };
    let mut o = half(&mut p.iter().copied());
    o.extend(half(&mut p.iter().rev().copied()));
    o
}

/// How far a point is outside an outline, below zero inside it.
pub fn outside(line: &[[f32; 2]], p: [f32; 2]) -> f32 {
    let (mut near, mut inside) = (f32::MAX, line.len() > 2);
    for (i, a) in line.iter().enumerate() {
        let b = line[(i + 1) % line.len()];
        let (d, e) = ([b[0] - a[0], b[1] - a[1]], [p[0] - a[0], p[1] - a[1]]);
        let t = ((d[0] * e[0] + d[1] * e[1]) / (d[0] * d[0] + d[1] * d[1]).max(1e-12)).clamp(0., 1.);
        near = near.min((e[0] - d[0] * t).hypot(e[1] - d[1] * t));
        inside &= d[0] * e[1] - d[1] * e[0] >= 0.;
    }
    if line.is_empty() { 0. } else if inside { -near } else { near }
}

struct Leg {
    limb: [usize; 3],
    toe: Option<usize>,
    sole: Sole,
    skin: motion::Skin,
    upper: f32,
    lower: f32,
}

/// A limb that reaches.
struct Arm {
    /// From its end to its root.
    line: Vec<usize>,
    long: f32,
    /// 1 on the left, -1 on the right.
    side: f32,
    /// The shoulder's own bone, when it has one.
    clavicle: Option<usize>,
    /// The bone of the trunk its root rides on, counted as they move.
    on: usize,
    leg: bool,
}

/// The bones that help.
struct Trunk {
    pelvis: usize,
    /// From the hips up.
    spine: Vec<usize>,
    arms: Vec<Arm>,
    legs: Vec<Leg>,
    /// What each bone rides on: 0 the hips, then the back's bones, then the clavicle, then nothing:
    /// a leg or the limb that reaches.
    rides: Vec<Option<usize>>,
    long: f32,
}

/// One frame before the body helps: what the search looks at.
struct Before {
    g: Vec<Trs>,
    /// Which way it faces.
    face: Q,
    legs: Vec<Stand>,
    /// Each group's share of the weight and where its middle is.
    lumps: Vec<(f32, V3)>,
    /// How far out over its feet it already is.
    out: f32,
}

struct Stand {
    ankle: Trs,
    /// How much its heel may come up: all, for a foot flat on the floor.
    flat: f32,
    /// What of its sole is on the floor, and what of that stays there with the heel up.
    down: Vec<([f32; 2], [f32; 2])>,
    far: f32,
}

/// The turn of a frame, and the hips' and back's bones each as moved from where they were.
struct Moved {
    at: Vec<Trs>,
}

/// How far a turn turns about up, however far it leans besides.
pub fn yaw_of(q: Q) -> Q {
    norm([0., 0., q[2], q[3]])
}

/// A turn as degrees about its left, its back and up, `share` of it.
fn about(v: [f32; 3], share: f32) -> Q {
    let l = len(v);
    if l < 1e-6 { STILL } else { axis(v, (l * share).to_radians()) }
}

impl Trunk {
    fn new(f: &Figure, rest: &[Trs], lines: &[&[usize]]) -> Result<Trunk, String> {
        let pelvis = f.joints.iter().position(|j| plain(&j.name) == "pelvis").ok_or("body=True needs a pelvis")?;
        let mut spine: Vec<usize> = Vec::new();
        let mut arms = Vec::new();
        for line in lines {
            let root = line[line.len() - 1];
            let mut up = Vec::new();
            let mut j = root;
            while j != pelvis {
                j = f.joints[j].parent.ok_or_else(|| format!("body=True: {} does not hang on the pelvis", f.joints[line[0]].name))?;
                up.push(j);
            }
            up.pop();
            let clavicle = up.first().copied().filter(|j| super::check::twin(&f.joints[*j].name).is_some());
            let back: Vec<usize> = up.iter().copied().filter(|j| Some(*j) != clavicle).rev().collect();
            if back.len() > spine.len() {
                spine = back;
            }
            let long = line.windows(2).map(|p| len(sub(rest[p[0]].t, rest[p[1]].t))).sum();
            arms.push(Arm { line: line.to_vec(), long, side: if rest[root].t[0] >= rest[pelvis].t[0] { 1. } else { -1. }, clavicle, on: 0, leg: up.is_empty() });
        }
        if spine.is_empty() {
            spine = (0..f.joints.len()).filter(|&j| plain(&f.joints[j].name).starts_with("spine_")).collect();
        }
        let legs: Vec<Leg> = motion::feet(f).into_iter().filter(|j| !lines.iter().any(|l| l.contains(j))).filter_map(|j| {
            let (up, mid) = limb(f, j)?;
            let toe = (0..f.joints.len()).find(|&k| f.joints[k].parent == Some(j) && rest[k].t[2] < rest[j].t[2]);
            Some(Leg { limb: [up, mid, j], toe, sole: Sole::new(f, rest, j, toe), skin: motion::Skin::of(f, j, rest, 300), upper: len(sub(rest[mid].t, rest[up].t)), lower: len(sub(rest[j].t, rest[mid].t)) })
        }).collect();
        if legs.is_empty() {
            return Err("body=True needs feet to stand on".into());
        }
        let long = legs.iter().map(|l| l.upper + l.lower).fold(0f32, f32::max);
        let mut t = Trunk { pelvis, spine, arms, legs, rides: Vec::new(), long };
        let groups: Vec<usize> = t.groups();
        for a in &mut t.arms {
            let above = f.joints[a.line[a.line.len() - 1]].parent;
            a.on = groups.iter().position(|g| Some(*g) == above).unwrap_or(0);
        }
        t.rides = (0..f.joints.len()).map(|j| {
            let mut k = Some(j);
            while let Some(i) = k {
                if t.arms.iter().any(|a| a.line[a.line.len() - 1] == i) || t.legs.iter().any(|l| l.limb[0] == i) {
                    return None;
                }
                if let Some(at) = groups.iter().position(|g| *g == i) {
                    return Some(at);
                }
                k = f.joints[i].parent;
            }
            None
        }).collect();
        Ok(t)
    }

    /// The bones moved, each after the one it hangs on.
    fn groups(&self) -> Vec<usize> {
        [self.pelvis].iter().chain(&self.spine).copied().chain(self.arms.iter().filter_map(|a| a.clavicle)).collect()
    }

    /// Where the hips, the back's bones and the clavicle go: each a place and a turn from what it was.
    fn moved(&self, b: &Before, x: &Help) -> Moved {
        let k = self.long / 0.86;
        let v = |i: usize| turn(b.face, [x[i], x[i + 1], x[i + 2]]);
        let hips = about(v(3), 1.);
        let mut at = vec![Trs { t: add(b.g[self.pelvis].t, mul(v(0), k)), r: hips, s: [1.; 3] }];
        let mut last = self.pelvis;
        for (i, &j) in self.spine.iter().enumerate() {
            let up = at[at.len() - 1];
            at.push(Trs { t: up.point(sub(b.g[j].t, b.g[last].t)), r: norm(qmul(hips, about(v(6), (i + 1) as f32 / self.spine.len() as f32))), s: [1.; 3] });
            last = j;
        }
        let up = at[at.len() - 1];
        for (k, a) in self.arms.iter().enumerate() {
            let Some(c) = a.clavicle else { continue };
            // Forward and up, whichever side it is on.
            let q = about(turn(b.face, [0., -x[11 + k * 2] * a.side, -x[10 + k * 2] * a.side]), 1.);
            at.push(Trs { t: up.point(sub(b.g[c].t, b.g[last].t)), r: norm(qmul(up.r, q)), s: [1.; 3] });
        }
        Moved { at }
    }

    /// Where a point that rode on a bone of the trunk is now.
    fn carried(&self, b: &Before, m: &Moved, group: usize, p: V3) -> V3 {
        m.at[group].point(sub(p, b.g[self.group(group)].t))
    }

    fn group(&self, i: usize) -> usize {
        if i == 0 { self.pelvis } else { self.spine.get(i - 1).copied().or_else(|| self.arms.iter().filter_map(|a| a.clavicle).nth(i - 1 - self.spine.len())).unwrap_or(self.pelvis) }
    }

    /// The ankle of a leg with its heel `tip` degrees up, rolled over its toes.
    fn ankle(&self, l: &Leg, s: &Stand, tip: f32) -> (V3, Q) {
        let tip = l.sole.worn((tip * s.flat) as f64) as f32;
        if tip <= 0. {
            return (s.ankle.t, STILL);
        }
        let face = yaw_of(s.ankle.r);
        let ([back, up], [_, low]) = (l.sole.roll(tip as f64), l.sole.roll(0.));
        (add(s.ankle.t, turn(face, [0., back, up - low])), axis(turn(face, [1., 0., 0.]), tip.to_radians()))
    }

    fn before(&self, f: &Figure, rest: &[Trs], pose: &[Trs], w: &Weight, scale: f32) -> Before {
        let g = globals(&f.joints, pose);
        let face = yaw_of(qmul(g[self.pelvis].r, inv(rest[self.pelvis].r)));
        let legs: Vec<Stand> = self.legs.iter().map(|l| {
            let [up, _, end] = l.limb;
            let sole = l.skin.at(f, pose);
            let low = sole.iter().map(|p| p[2]).fold(f32::MAX, f32::min);
            let turned = qmul(g[end].r, inv(rest[end].r));
            let tilt = super::math::degrees(qmul(inv(yaw_of(turned)), turned));
            // The ankle's own turn from rest, so its heading is the foot's.
            let ankle = Trs { t: g[end].t, r: turned, s: [1.; 3] };
            let ball = l.toe.map_or(g[end].t, |t| g[t].t);
            let ahead = turn(yaw_of(turned), [0., -1., 0.]);
            let line = outline(sole.iter().filter(|p| p[2] < low + TOUCH * scale).map(|p| [p[0], p[1]]).collect());
            let down = if low < TOUCH * scale { line.into_iter().map(|p| {
                // Behind the ball it leaves the floor as the heel does.
                let back = ((ball[0] - p[0]) * ahead[0] + (ball[1] - p[1]) * ahead[1]).max(0.);
                (p, [p[0] + ahead[0] * back, p[1] + ahead[1] * back])
            }).collect() } else { Vec::new() };
            Stand { ankle, flat: if down.is_empty() || l.toe.is_none() { 0. } else { ((14. - tilt) / 8.).clamp(0., 1.) }, down, far: len(sub(g[up].t, g[end].t)) }
        }).collect();
        let mut lumps = vec![(0f32, [0f32; 3]); self.groups().len()];
        for ((m, c), (g, r)) in w.0.iter().zip(g.iter().zip(&self.rides)) {
            if let Some(k) = r {
                lumps[*k].0 += m;
                lumps[*k].1 = add(lumps[*k].1, mul(g.point(*c), *m));
            }
        }
        lumps.iter_mut().filter(|l| l.0 > 0.).for_each(|l| l.1 = mul(l.1, 1. / l.0));
        let line = outline(legs.iter().flat_map(|l| l.down.iter().map(|d| d.0)).collect());
        let mid = w.middle(&g);
        // On the leg that is left it is to stand, however it stood on two.
        let out = if self.arms.iter().any(|a| a.leg) { -0.01 * self.long / 0.86 } else { outside(&line, [mid[0], mid[1]]) };
        Before { out, g, face, legs, lumps }
    }

    /// What there is to say against a way of helping, each a number to be made small.
    fn against(&self, b: &Before, x: &Help, w: &Weight, to: &[Option<V3>], held: &[(usize, V3, f32)], out: &mut Vec<f32>) {
        out.clear();
        let over = |x: f32| x.max(0.);
        out.extend(x.iter().zip(EASY).map(|(x, e)| x / e));
        out.extend(x.iter().zip(ENDS).map(|(x, [a, z])| (over(a - x) + over(x - z)) / if z < 1. { 0.004 } else { 0.7 }));
        let m = self.moved(b, x);
        let shoulder = |a: &Arm| self.carried(b, &m, a.on, b.g[a.line[a.line.len() - 1]].t);
        for (a, to) in self.arms.iter().zip(to) {
            let Some(to) = to else { continue };
            let way = sub(*to, shoulder(a));
            // The place near enough for the arm; far past any help it pulls no harder.
            let e = over(len(way) / a.long - NEAR) / 0.012;
            out.push(if e > 10. { (10. * (2. * e - 10.)).sqrt() } else { e });
            // Nor behind the shoulder: the body turns to it.
            if !a.leg {
                let u = turn(inv(qmul(m.at[self.spine.len()].r, b.face)), unit(way));
                let (ahead, away) = (-u[1], u[0] * a.side);
                out.push(over(-0.1 - ahead - 0.35 * away) / 0.05);
                out.push(over(-0.72 - away) / 0.05);
            }
        }
        for (root, at, l) in held {
            let p = self.rides[*root].map_or(b.g[*root].t, |k| self.carried(b, &m, k, b.g[*root].t));
            let was = len(sub(b.g[*root].t, *at)) / l;
            out.push(over(len(sub(*at, p)) / l - was.max(0.97)) / 0.004);
        }
        // The legs: long enough, not folded past their ends, the shin no further over the foot than an ankle lets it.
        let mut mid = m.at.iter().enumerate().zip(&b.lumps).fold(([0f32; 3], 0f32), |(s, all), ((k, _), (w, c))| (add(s, mul(self.carried(b, &m, k, *c), *w)), all + w));
        let mut line = Vec::new();
        let ahead = turn(b.face, [0., -1., 0.]);
        for (l, s) in self.legs.iter().zip(&b.legs) {
            let [up, knee, end] = l.limb;
            let hip = self.carried(b, &m, 0, b.g[up].t);
            let (foot, _) = self.ankle(l, s, x[9]);
            let way = sub(hip, foot);
            let d = len(way);
            let full = l.upper + l.lower;
            out.push(over(d - (full * 0.985).max(s.far)) / 0.002);
            let least = (l.upper * l.upper + l.lower * l.lower - 2. * l.upper * l.lower * 0.72).sqrt();
            out.push(over(least.min(s.far) - d) / 0.004);
            let d = d.min(full * 0.999);
            let along = (l.lower * l.lower - l.upper * l.upper + d * d) / (2. * d.max(1e-3));
            let side = sub(ahead, mul(unit(way), dot(ahead, unit(way))));
            let bent = add(foot, add(mul(unit(way), along), mul(unit(side), (l.lower * l.lower - along * along).max(0.).sqrt())));
            if !s.down.is_empty() {
                let shin = sub(bent, foot);
                let tilt = dot(shin, ahead).atan2(shin[2]).to_degrees() - l.sole.worn((x[9] * s.flat) as f64) as f32;
                // An ankle that a heel turns down has the further to go.
                out.push(over(tilt - 32. - l.sole.pitch()) / 2.);
            }
            for (j, a, z) in [(up, hip, bent), (knee, bent, foot), (end, foot, foot)] {
                mid = (add(mid.0, mul(lerp(a, z, 0.45), w.0[j].0)), mid.1 + w.0[j].0);
            }
            let k = (x[9] * s.flat / 8.).clamp(0., 1.);
            line.extend(s.down.iter().map(|(p, q)| [p[0] + (q[0] - p[0]) * k, p[1] + (q[1] - p[1]) * k]));
        }
        for (a, to) in self.arms.iter().zip(to) {
            let root = shoulder(a);
            // Where it reaches to, no further than it is long; one that does not, as it hangs.
            let end = to.map_or_else(|| add(root, sub(b.g[a.line[0]].t, b.g[a.line[a.line.len() - 1]].t)), |t| { let d = sub(t, root); add(root, mul(d, (a.long / len(d).max(1e-3)).min(1.))) });
            for (i, j) in a.line.iter().enumerate() {
                let at = lerp(end, root, i as f32 / (a.line.len() - 1) as f32);
                mid = (add(mid.0, mul(at, w.0[*j].0)), mid.1 + w.0[*j].0);
            }
        }
        if !line.is_empty() {
            let mid = mul(mid.0, 1. / mid.1.max(1e-6));
            // A little inside, or no further out than the clip had it.
            out.push(over(outside(&outline(line), [mid[0], mid[1]]) - b.out.max(-0.03 * self.long / 0.86)) / 0.002);
        }
    }
}

/// The least of `f`'s squares from `x`, by steps that look where each number leads.
fn least(x: &mut Help, steps: usize, f: impl Fn(&Help, &mut Vec<f32>)) {
    let (mut r, mut q) = (Vec::new(), Vec::new());
    let sum = |r: &[f32]| r.iter().map(|x| *x as f64 * *x as f64).sum::<f64>();
    f(x, &mut r);
    let mut cost = sum(&r);
    let mut damp = 1e-2f64;
    for _ in 0..steps {
        let mut lead = vec![[0f64; N]; r.len()];
        for k in 0..N {
            let h = EASY[k] * 4e-3;
            let mut y = *x;
            y[k] += h;
            f(&y, &mut q);
            // Each counted in how readily it is given, so all are of a size.
            lead.iter_mut().zip(q.iter().zip(&r)).for_each(|(l, (a, b))| l[k] = (*a as f64 - *b as f64) / 4e-3);
        }
        let mut better = false;
        for _ in 0..6 {
            let mut a = [[0f64; N + 1]; N];
            for (l, r) in lead.iter().zip(&r) {
                for (i, row) in a.iter_mut().enumerate() {
                    for (k, v) in row[..N].iter_mut().enumerate() {
                        *v += l[i] * l[k];
                    }
                    row[N] -= l[i] * *r as f64;
                }
            }
            a.iter_mut().enumerate().for_each(|(i, row)| row[i] *= 1. + damp);
            let step = solve(a);
            let mut y = *x;
            y.iter_mut().zip(EASY.iter().zip(&step)).for_each(|(y, (e, s))| *y += (*s as f32 * e).clamp(-e * 1.5, e * 1.5));
            f(&y, &mut q);
            let c = sum(&q);
            if c < cost {
                better = cost - c > 1e-6 * cost.max(1e-6);
                (*x, cost, damp) = (y, c, damp * 0.2);
                std::mem::swap(&mut r, &mut q);
                break;
            }
            damp = (damp * 6.).max(1e-4);
        }
        if !better {
            return;
        }
    }
}

fn solve(mut a: [[f64; N + 1]; N]) -> [f64; N] {
    for i in 0..N {
        let p = (i..N).max_by(|x, y| a[*x][i].abs().total_cmp(&a[*y][i].abs())).unwrap_or(i);
        a.swap(i, p);
        let row = a[i];
        if row[i].abs() < 1e-12 {
            continue;
        }
        for (_, other) in a.iter_mut().enumerate().filter(|(k, _)| *k != i) {
            let by = other[i] / row[i];
            other.iter_mut().zip(row).for_each(|(o, r)| *o -= by * r);
        }
    }
    std::array::from_fn(|i| if a[i][i].abs() < 1e-12 { 0. } else { a[i][N] / a[i][i] })
}

/// An end of a limb and where it is to be, each frame, and how much.
pub struct Want {
    /// From its end to its root.
    pub line: Vec<usize>,
    pub to: Vec<(V3, f32)>,
}

/// What came of a body's help.
pub struct Helped {
    /// How far from its shoulder each arm's place is, each frame, once the body is all there.
    pub far: Vec<Vec<f32>>,
    /// The frames in which it helped a body that stood: one in the middle of a step is out of balance as it should be.
    pub stood: Vec<bool>,
}

/// Moves the body of every frame so that one arm or two can be where they are to be, feet and
/// other hands kept where the clip has them. The arms themselves are left for [`lead`]. Says what
/// it did.
pub fn help(f: &Figure, c: &mut Clip, arms: &[Want], held: &[Hold]) -> Result<Helped, String> {
    let rest = globals(&f.joints, &f.rest());
    let lines: Vec<&[usize]> = arms.iter().map(|a| &a.line[..]).collect();
    let t = Trunk::new(f, &rest, &lines)?;
    let w = Weight::of(f, &rest);
    let scale = (t.long / 0.86).max(0.3);
    let length = |line: &[usize]| line.windows(2).map(|p| len(sub(rest[p[0]].t, rest[p[1]].t))).sum::<f32>();
    let n = c.frames.len();
    // A leg is lifted once the weight is off it: the body goes before it and comes back after.
    let early = (c.fps * 0.22).round() as usize;
    let comes: Vec<Vec<f32>> = arms.iter().zip(&t.arms).map(|(want, a)| {
        let by = |i: usize| want.to[i].1;
        if !a.leg { return (0..n).map(by).collect() }
        let most: Vec<f32> = (0..n).map(|i| (i.saturating_sub(early)..=(i + early).min(n - 1)).map(by).fold(0., f32::max)).collect();
        (0..n).map(|i| { let r = i.saturating_sub(early / 2)..=(i + early / 2).min(n - 1); let k = r.clone().count() as f32; most[r].iter().sum::<f32>() / k }).collect()
    }).collect();
    // The help each arm wants alone, and both at once.
    let sets: &[&[usize]] = if arms.len() > 1 { &[&[0], &[1], &[0, 1]] } else { &[&[0]] };
    let mut x = vec![[0f32; N]; sets.len()];
    let mut fresh = vec![true; sets.len()];
    let mut all: Vec<Option<(Help, Before)>> = Vec::with_capacity(n);
    for (i, pose) in c.frames.iter().enumerate() {
        let by: Vec<f32> = comes.iter().map(|b| b[i]).collect();
        // One less a hair is one again: what is hardly there is not there.
        if by.iter().all(|b| *b <= 1e-5) {
            all.push(None);
            fresh.fill(true);
            continue;
        }
        let b = t.before(f, &rest, pose, &w, scale);
        let others: Vec<(usize, V3, f32)> = held.iter().filter(|h| h.by[i] > 0.5).map(|h| (h.line[h.line.len() - 1], b.g[h.line[0]].t, length(&h.line))).collect();
        let mut sum = [0f32; N];
        for (s, set) in sets.iter().enumerate() {
            let much: f32 = by.iter().enumerate().map(|(k, b)| if set.contains(&k) { *b } else { 1. - b }).product();
            if much <= 0. {
                fresh[s] = true;
                continue;
            }
            let to: Vec<Option<V3>> = arms.iter().enumerate().map(|(k, a)| set.contains(&k).then_some(a.to[i].0)).collect();
            if fresh[s] {
                x[s] = [0.; N];
            }
            least(&mut x[s], if fresh[s] { 120 } else { 16 }, |x, out| t.against(&b, x, &w, &to, &others, out));
            fresh[s] = false;
            sum.iter_mut().zip(x[s]).for_each(|(a, x)| *a += x * much);
        }
        // Kept as if whole, so that smoothing over time does not see it come and go.
        let whole = 1. - by.iter().map(|b| 1. - b).product::<f32>();
        all.push(Some((sum.map(|x| x / whole), b)));
    }
    let by: Vec<f32> = (0..n).map(|i| 1. - comes.iter().map(|b| 1. - b[i]).product::<f32>()).collect();
    let stood = all.iter().map(|a| a.as_ref().is_some_and(|(_, b)| b.out < 0. || t.arms.iter().any(|a| a.leg))).collect();
    // One smooth way of helping: quick changes of a place are the arm's to follow.
    let wide = (c.fps * 0.1).round().max(1.) as i64;
    let get = |i: i64| -> Help {
        let i = if c.looped { i.rem_euclid((n as i64 - 1).max(1)) } else { i.clamp(0, n as i64 - 1) };
        // Before it begins it is as it begins with; how much of it there is comes after.
        let near = |i: i64| all.iter().enumerate().filter_map(|(k, a)| Some(((k as i64 - i).abs(), a.as_ref()?.0))).min_by_key(|a| a.0).map_or([0.; N], |a| a.1);
        all[i as usize].as_ref().map_or_else(|| near(i), |a| a.0)
    };
    let smooth: Vec<Help> = (0..n as i64).map(|i| {
        let mut s = ([0f32; N], 0f32);
        for k in -wide..=wide {
            let v = (-(k as f32 / wide as f32 * 1.8).powi(2) / 2.).exp();
            s.0.iter_mut().zip(get(i + k)).for_each(|(s, x)| *s += x * v);
            s.1 += v;
        }
        s.0.map(|x| x / s.1)
    }).collect();
    let who = lines.iter().map(|l| f.joints[l[0]].name.as_str()).collect::<Vec<_>>().join(", ");
    let most = smooth.iter().zip(&by).map(|(x, a)| x.iter().zip(EASY).map(|(x, e)| (x * a / e).abs()).fold(0f32, f32::max)).fold(0f32, f32::max);
    if most < 0.02 {
        c.did.push(json!({"reach": who, "body": "not needed"}));
        return Ok(Helped { far: vec![vec![f32::MAX; n]; arms.len()], stood });
    }
    let far = t.arms.iter().zip(arms).map(|(a, want)| all.iter().zip(&smooth).zip(&want.to).map(|((b, x), (to, _))| {
        b.as_ref().map_or(f32::MAX, |(_, b)| len(sub(*to, t.carried(b, &t.moved(b, x), a.on, b.g[a.line[a.line.len() - 1]].t))))
    }).collect()).collect();
    // How far the hips must come down besides for the legs to be long enough, smoothly.
    let short: Vec<f32> = all.iter().zip(&smooth).zip(&by).map(|((a, x), by)| {
        let Some((_, b)) = a else { return 0. };
        let x = x.map(|x| x * by);
        let m = t.moved(b, &x);
        t.legs.iter().zip(&b.legs).map(|(l, s)| {
            let (hip, foot) = (t.carried(b, &m, 0, b.g[l.limb[0]].t), t.ankle(l, s, x[9]).0);
            let far = ((l.upper + l.lower) * 0.99).max(s.far);
            let flat = (hip[0] - foot[0]).hypot(hip[1] - foot[1]);
            hip[2] - foot[2] - (far * far - (flat * flat).min(far * far * 0.75)).sqrt()
        }).fold(0f32, f32::max)
    }).collect();
    let at = |v: &[f32], i: i64| v[i.clamp(0, n as i64 - 1) as usize];
    let peak: Vec<f32> = (0..n as i64).map(|i| (-wide..=wide).map(|k| at(&short, i + k)).fold(0., f32::max)).collect();
    let down: Vec<f32> = (0..n as i64).map(|i| (-wide..=wide).map(|k| at(&peak, i + k)).sum::<f32>() / (2 * wide + 1) as f32).collect();

    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
    let roots: Vec<usize> = lines.iter().filter_map(|l| l.last()).chain(held.iter().filter_map(|h| h.line.last())).copied().collect();
    let free: Vec<usize> = (0..names.len()).filter(|j| names[*j].starts_with("upperarm_") && names[*j].len() == 10 && !roots.contains(j)).collect();
    let head: Vec<usize> = (0..names.len()).filter(|j| names[*j] == "neck_01" || names[*j] == "head").collect();
    let kept: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    let mut much = ([0f32; N], 0f32, 0usize);
    for (i, (a, x)) in all.iter().zip(&smooth).enumerate() {
        let Some((_, b)) = a else { continue };
        let mut x = x.map(|x| x * by[i]);
        x[2] -= down[i] / (t.long / 0.86);
        let m = t.moved(b, &x);
        let p = &mut c.frames[i];
        let mut g = b.g.clone();
        // The trunk where it goes, the rest riding on it, then what does not ride put back.
        for (k, joint) in t.groups().into_iter().enumerate() {
            let now = Trs { t: m.at[k].t, r: norm(qmul(m.at[k].r, b.g[joint].r)), s: b.g[joint].s };
            let above = f.joints[joint].parent.map_or(now, |u| now.from(&g[u]));
            p[joint] = above;
            g = globals(&f.joints, p);
        }
        // An arm that does nothing hangs on, a little away from the body that leans, and the head stays nearer to level than the chest.
        let chest = m.at[t.spine.len()].r;
        let upright = yaw_of(chest);
        for (list, share) in [(&free, 0.5f32), (&head, 0.25)] {
            for &j in list {
                let mut back = qmul(slerp(chest, upright, share), inv(chest));
                if share > 0.3 {
                    let out = (super::math::degrees(chest) / 50.).min(1.) * 14. * rest[j].t[0].signum();
                    back = qmul(axis(turn(qmul(chest, b.face), [0., -1., 0.]), out.to_radians()), back);
                }
                let now = globals(&f.joints, p)[j].r;
                turned_to(f, p, j, qmul(back, now), 1.);
            }
        }
        let ahead = turn(b.face, [0., -30., 0.]);
        for (l, s) in t.legs.iter().zip(&b.legs) {
            let (foot, tip) = t.ankle(l, s, x[9]);
            // The knee keeps to its own side, over the toes the more it bends.
            let knee = lerp(b.g[l.limb[1]].t, b.g[l.limb[0]].t, 0.5);
            let bent = 1. - len(sub(foot, globals(&f.joints, p)[l.limb[0]].t)) / (l.upper + l.lower);
            let toward = turn(yaw_of(s.ankle.r), [0., -30., 0.]);
            let backward = super::act::knee_back(l.limb, &rest);
            let pole = (!backward && bent > 0.02).then(|| add(knee, lerp(ahead, toward, 0.7)));
            bend(f, p, l.limb, foot, pole, 1., 0.);
            turned_to(f, p, l.limb[2], qmul(tip, b.g[l.limb[2]].r), 1.);
            if let Some(toe) = l.toe {
                turned_to(f, p, toe, b.g[toe].r, 1.);
            }
        }
        for a in t.arms.iter().filter(|a| a.leg) {
            // Until it is lifted it stands where it stood.
            if let [end, mid, up] = a.line[..] {
                bend(f, p, [up, mid, end], kept[i][end].t, None, 1., 0.);
                turned_to(f, p, end, kept[i][end].r, 1.);
            }
        }
        for h in held.iter().filter(|h| h.by[i] > 0.) {
            let end = h.line[0];
            lead(f, &rest, p, &h.line, kept[i][end].t, None, h.by[i], 0., f32::MAX);
            turned_to(f, p, end, kept[i][end].r, h.by[i]);
        }
        let size = x.iter().zip(EASY).map(|(x, e)| (x / e).powi(2)).sum::<f32>();
        if size > much.1 {
            much = (x, size, i);
        }
    }
    let r = |x: f32| (x * 10.).round() / 10.;
    let x = much.0;
    c.did.push(json!({"reach": who, "body": {
        "most_at": r(much.2 as f32 / c.fps * 10.) / 10., "lean": r(x[3] + x[6]), "turn": r(x[5] + x[8]), "side_lean": r(x[4] + x[7]), "hips_down_cm": r(-x[2] * scale * 100.), "hips_back_cm": r(x[1] * scale * 100.), "hips_side_cm": r(x[0] * scale * 100.), "heels_up": r(x[9]),
    }}));
    Ok(Helped { far, stood })
}

/// Leads a limb, from its end to its root, to a place: `by` of the way from how it is held to how
/// it is held there, so that a hand swings to its place as arms do. Led straight there, a hanging
/// arm would snap to its full length at once. With no `pole` an elbow points out, back and down
/// from the chest. `far`: how far away the place will be once the body has come all the way; until
/// then the arm is bent as it will be there, instead of straight till the last moment.
#[allow(clippy::too_many_arguments)]
pub fn lead(f: &Figure, rest: &[Trs], pose: &mut [Trs], line: &[usize], to: V3, pole: Option<V3>, by: f32, soft: f32, far: f32) {
    let mut there = pose.to_vec();
    if let [end, mid, up] = *line {
        let root = globals(&f.joints, pose)[up].t;
        let x = ((by - 0.96) / 0.04).clamp(0., 1.);
        let d = len(sub(to, root));
        let to = if d > far { add(root, mul(sub(to, root), (far + (d - far) * x) / d)) } else { to };
        let above = f.joints[up].parent;
        let pole = pole.or_else(|| {
            let g = globals(&f.joints, pose);
            let chest = above.and_then(|c| f.joints[c].parent)?;
            let side = rest[up].t[0].signum();
            (!motion::feet(f).contains(&end)).then(|| add(g[up].t, turn(qmul(g[chest].r, inv(rest[chest].r)), [6. * side, 3.5, -7.])))
        });
        bend(f, &mut there, [up, mid, end], to, pole, 1., soft);
        // The hand goes on as it sits on its forearm.
        there[end].r = pose[end].r;
    } else {
        curl(f, &mut there, line, to, 1.);
    }
    for &j in line {
        pose[j].r = slerp(pose[j].r, there[j].r, by);
    }
}

/// The least the middle of the weight was inside the feet's outline, in centimetres, and when,
/// over the frames `when` says; none where no foot stands.
pub fn balance(f: &Figure, c: &Clip, when: impl Fn(usize) -> bool) -> Option<(f32, f32)> {
    let rest = globals(&f.joints, &f.rest());
    let w = Weight::of(f, &rest);
    let scale = motion::scale_of(&rest);
    let soles: Vec<motion::Skin> = motion::feet(f).into_iter().map(|j| motion::Skin::of(f, j, &rest, 300)).collect();
    (0..c.frames.len()).filter(|i| when(*i)).filter_map(|i| {
        let line = outline(soles.iter().flat_map(|s| s.at(f, &c.frames[i])).filter(|p| p[2] < TOUCH * scale).map(|p| [p[0], p[1]]).collect());
        let mid = w.middle(&globals(&f.joints, &c.frames[i]));
        (line.len() > 2).then(|| (-outside(&line, [mid[0], mid[1]]) * 100., i as f32 / c.fps))
    }).min_by(|a, b| a.0.total_cmp(&b.0))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn outlines() {
        let o = outline(vec![[0., 0.], [1., 0.], [0.5, 0.5], [1., 1.], [0., 1.], [0.5, 0.]]);
        assert_eq!(o.len(), 4);
        assert!((outside(&o, [0.5, 0.4]) + 0.4).abs() < 1e-6 && (outside(&o, [2., 0.5]) - 1.).abs() < 1e-6);
    }
}
