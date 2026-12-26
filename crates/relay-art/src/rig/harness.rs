//! What carries armour as its wearer moves. A plate never bends, so a lame between two bones needs a bone of
//! its own, turned by its share about the joint it covers (points hung on both would draw it together as the
//! joint bends). A plate that hangs from straps, a tasset or the lames of a fauld, turns about its upper edge:
//! down by its own weight, up as far as the leg under it needs. The bones are ordinary ones and their motion is
//! written into every clip, as twist bones' is ([`super::helpers`]).

use super::math::{axis, inv, norm, qmul, slerp, turn, Trs, STILL};
use super::{globals, moved, slip, Clip, Figure, Joint};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// Where one lame turns and what it keeps clear with, in the space it was made in.
#[derive(Debug, Clone, PartialEq)]
pub struct Frame {
    /// Two places on its upper edge, and two at its sides where rivets hold it.
    pub top: [V3; 2],
    pub sides: [V3; 2],
    pub low: V3,
    /// Places over its inner side.
    pub inner: Vec<V3>,
    /// Down it at even steps: the line it stands round, its one side, its middle and its other side.
    pub rows: Vec<[V3; 4]>,
    /// More closely, its inner side and its outer one: see [`slip`].
    pub over: Vec<V3>,
    pub under: Vec<V3>,
    /// How far off what it lies on it was made.
    pub off: f32,
    /// What the skin or the shoe next to each place of its inner side hangs on, where a foot is under it.
    pub skin: Vec<Vec<(u16, f32)>>,
}

/// A lame that goes with two bones by a share: its bone, those two (the first carries the second), and how much of the second's turn. The
/// first of a plate says how all of its lames lie under one another.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Slide { pub joint: usize, pub of: [usize; 2], pub share: f32, pub laps: Vec<slip::Lap>, soft: Vec<Soft> }

/// A place on what is under a lame and bends: where it was, which way is out there, how much room it had, and what it hangs on.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
struct Soft { at: V3, out: V3, room: f32, on: Vec<(u16, f32)> }

/// How much a lame gives at most over what bulges under it, metres.
const GIVES: f32 = 0.012;

impl Slide {
    /// Puts it where its two bones have it.
    pub fn put(&self, g: &mut [Trs], rest: &[Trs]) {
        let [a, b] = self.of;
        let by = |j: usize| norm(qmul(g[j].r, inv(rest[j].r)));
        let (da, db) = (by(a), by(b));
        let r = slerp(STILL, norm(qmul(inv(da), db)), self.share);
        g[self.joint] = Trs { t: g[b].t, r: norm(qmul(qmul(da, r), rest[self.joint].r)), s: g[a].s };
    }

    /// Moved out as far as what is under it has come up: a shoe's cap over the toes is fuller as they bend.
    fn lift(&self, g: &mut [Trs], rest: &[Trs]) {
        if self.soft.is_empty() { return }
        let back = rest[self.joint].then(&Trs::HERE.from(&g[self.joint]));
        let now = |s: &Soft| s.on.iter().fold([0.; 3], |sum, (j, x)| { let j = *j as usize; add(sum, mul(g[j].then(&Trs::HERE.from(&rest[j])).point(s.at), *x)) });
        let up = self.soft.iter().map(|s| dot(sub(back.point(now(s)), s.at), s.out) - s.room).fold(f32::MIN, f32::max) + 0.0015;
        if up <= 0. { return }
        let way = unit(self.soft.iter().fold([0.; 3], |a, s| add(a, s.out)));
        let own = norm(qmul(g[self.joint].r, inv(rest[self.joint].r)));
        g[self.joint].t = add(g[self.joint].t, mul(turn(own, way), up.min(GIVES)));
    }
}

/// One lame of a plate that hangs, in the axes of its own bone. `lap`: where on it the one above it ends.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
struct Leaf { joint: usize, axis: V3, low: V3, inner: Vec<V3>, most: f32, lap: V3 }

impl Leaf {
    /// How far a bone (it, or the one it hangs from) has turned out from the hips about this one's hinge, radians.
    fn turned(&self, now: &Trs, was: &Trs, hips: &Trs, rest: &Trs, own: &Trs) -> f32 {
        let (a, low) = (turn(own.r, self.axis), turn(own.r, self.low));
        let q = qmul(inv(norm(qmul(hips.r, inv(rest.r)))), norm(qmul(now.r, inv(was.r))));
        angle(flat(low, a), flat(turn(norm(q), low), a), a)
    }
}

/// A plate that hangs: its lames from the first, each on the one before it.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Hung {
    base: usize,
    leaves: Vec<Leaf>,
    /// Whether it is a thing hung over the armour, not a part of it.
    over: bool,
    /// Of its lames each under the one before it, and where to look at the two from.
    laps: Vec<(slip::Lap, V3)>,
}

impl Hung {
    /// Whether a bone is one of its lames, which give a little on their straps.
    pub fn gives(&self, joint: usize) -> bool { self.leaves.iter().any(|l| l.joint == joint) }

    /// The side of the body it is on, 0 where it lies across the middle.
    fn side(&self, rest: &[Trs]) -> f32 {
        let (lo, hi) = self.leaves.iter().flat_map(|l| { let at = rest[l.joint]; l.inner.iter().map(move |p| at.point(*p)[0]) }).fold((f32::MAX, f32::MIN), |(l, h), x| (l.min(x), h.max(x)));
        if lo > -0.02 { 1. } else if hi < 0.02 { -1. } else { 0. }
    }

    /// The thighs it lies on, each with its shin.
    fn legs(&self, f: &Figure, rest: &[Trs]) -> Vec<[usize; 2]> {
        let side = self.side(rest);
        f.joints.iter().enumerate().filter(|(j, o)| matches!(moved::plain(&o.name).as_str(), "thigh_l" | "thigh_r") && rest[*j].t[0] * side >= -1e-3)
            .filter_map(|(j, _)| Some([j, f.joints.iter().position(|c| c.parent == Some(j) && moved::plain(&c.name).starts_with("calf"))?])).collect()
    }

    /// How far its lames may be turned out from the hips at most, all together, with the legs where they are: radians.
    fn lifted(&self, g: &[Trs], rest: &[Trs], hips: usize, legs: &[[usize; 2]]) -> f32 {
        let Some(l) = self.leaves.first().filter(|_| !self.over && !legs.is_empty()) else { return f32::MAX };
        let (a, back) = (turn(rest[l.joint].r, l.axis), inv(norm(qmul(g[hips].r, inv(rest[hips].r)))));
        let flex = legs.iter().map(|[t, c]| {
            let (was, now) = (flat(unit(sub(rest[*c].t, rest[*t].t)), a), flat(turn(back, unit(sub(g[*c].t, g[*t].t))), a));
            // One that points along the hinge has no turn about it.
            if len(was).min(len(now)) < 0.2 { 0. } else { angle(was, now, a) }
        }).fold(0., f32::max);
        flex + if legs.len() > 1 { OVER_BOTH } else { OVER_LEG }
    }

    /// Whether it is hung over all else, and swings.
    pub fn swings(&self) -> bool { self.over }

    /// Of a thing hung over all else its bone, the one it hangs from, along which it hangs, and places on its inner side.
    pub(super) fn over(&self) -> Option<(usize, usize, V3, &[V3])> { self.leaves.first().filter(|_| self.over).map(|l| (l.joint, self.base, l.axis, &l.inner[..])) }
}

/// How near it lies to what is under it, metres.
const GAP: f32 = 0.002;
/// How far a lame gives on its straps at most, in steps of 2.5 mm: further would draw them out.
const GIVE: u32 = 4;
/// How far a lame may turn out from the one above it before that rises too.
const STANDS: f32 = 0.35;
/// How much further than the leg under it a plate that hangs is turned at most, all its lames together, radians.
const OVER_LEG: f32 = 0.45;
/// How much of that it leaves alone where it would not be clear of the leg even so.
const IN_VAIN: f32 = 0.15;
/// The same of what lies across both thighs, a fauld: it stands off them already.
const OVER_BOTH: f32 = 0.20;
/// How far one that covers a single thigh swings on its two straps to the side that goes to, radians.
const ASIDE: f32 = 0.22;
/// Further than this from one frame to the next a lame leaps, degrees.
const LEAP: f32 = 12.;
/// Nearer than this it would show through.
const IN: f32 = 0.0009;
/// How far a lame is pushed round by the one under it, radians.
const PUSHED: f32 = 0.10;

/// Which joints were put in for lames: they go as their plate does, by no hand of the recipe's.
pub fn lames(f: &Figure) -> Vec<bool> {
    let mut out = vec![false; f.joints.len()];
    f.slides.iter().map(|s| s.joint).chain(f.hung.iter().flat_map(|h| h.leaves.iter().map(|l| l.joint))).filter(|j| *j < f.joints.len()).for_each(|j| out[j] = true);
    out
}

/// Puts in the bones of one plate and says what each of its lames hangs on now. `on`: the last bone of a plate that hangs which this one hangs from.
pub fn add_to(f: &mut Figure, name: &str, lames: &[Vec<(u16, f32)>], frames: &[Frame], hang: bool, on: Option<usize>) -> Vec<Vec<(u16, f32)>> {
    let g = globals(&f.joints, &f.rest());
    let first = f.joints.len();
    let many = lames.len();
    let main = |w: &[(u16, f32)]| w.iter().max_by(|a, b| a.1.total_cmp(&b.1).then(b.0.cmp(&a.0))).map_or(0, |x| x.0 as usize);
    let title = |l: usize| if many > 1 || hang { let base = name.strip_suffix("_l").map(|n| (n, "_l")).or(name.strip_suffix("_r").map(|n| (n, "_r"))).unwrap_or((name, "")); format!("{}_{:02}{}", base.0, l + 1, base.1) } else { format!("{name}_plate") };
    if hang {
        let base = on.unwrap_or_else(|| main(&lames[0]));
        let mut leaves = Vec::new();
        for (l, fr) in frames.iter().enumerate() {
            // One that goes far round turns on the rivets at its sides; one that covers a thigh on its straps.
            let wide = len(sub(fr.sides[0], fr.sides[1]));
            let round = { let mid = mul(add(fr.sides[0], fr.sides[1]), 0.5); len(sub(mul(add(fr.top[0], fr.top[1]), 0.5), mid)) };
            let by = if round > wide * 0.3 && wide > 0.2 { fr.sides } else { fr.top };
            let at = mul(add(by[0], by[1]), 0.5);
            let mut about = unit(sub(by[1], by[0]));
            // Its lower edge goes outward as it turns: away from the middle of the body.
            let out = { let c = mul(fr.inner.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / fr.inner.len() as f32); let m = g[main(&lames[0])].t; let d = sub(c, m); unit([d[0], d[1], 0.]) };
            if dot(cross(about, sub(fr.low, at)), out) < 0. { about = mul(about, -1.) }
            let here = Trs::at(at);
            let up = match l { 0 => base, _ => first + l - 1 };
            let above = if up < g.len() { g[up] } else { globals(&f.joints, &f.rest())[up] };
            f.joints.push(Joint { name: title(l), parent: Some(up), rest: here.from(&above) });
            let own = |p: V3| sub(p, at);
            let lap = if l == 0 { [0.; 3] } else { let down = unit(own(fr.low)); mul(down, dot(own(frames[l - 1].low), down).max(0.)) };
            leaves.push(Leaf { joint: first + l, axis: about, low: own(fr.low), inner: fr.inner.iter().map(|p| own(*p)).collect(), lap, most: if by == fr.sides { 24f32 } else if l == 0 { 100. } else { 55. }.to_radians() });
        }
        // Which lies under which, and a point behind both to look from.
        let laps = (1..many).filter(|l| !frames[l - 1].over.is_empty()).map(|l| {
            let rows = &frames[l].rows;
            (slip::Lap { up: first + l - 1, low: first + l, over: frames[l - 1].over.clone(), pts: frames[l].under.clone(), give: [1., 0.], from: None }, mul(rows.iter().fold([0.; 3], |s, r| add(s, r[0])), 1. / rows.len().max(1) as f32))
        }).collect();
        f.hung.push(Hung { base, leaves, over: false, laps });
        return (0..many).map(|l| vec![((first + l) as u16, 1.)]).collect();
    }
    if name == "visor" {
        // It turns on its pivots, by no clip but one that says so.
        let (up, by) = (main(&lames[0]), frames[0].sides);
        f.joints.push(Joint { name: name.into(), parent: Some(up), rest: Trs::at(mul(add(by[0], by[1]), 0.5)).from(&g[up]) });
        return vec![vec![(first as u16, 1.)]];
    }
    let over = |a: usize, mut b: usize| { while let Some(p) = f.joints[b].parent { if p == a { return true } b = p } false };
    let mut asked: Vec<Option<([usize; 2], f32)>> = lames.iter().map(|w| {
        let mut w = w.clone();
        w.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
        let [(a, x), (b, y), ..] = w[..] else { return None };
        let (a, b) = (a as usize, b as usize);
        let share = y / (x + y);
        if share < 0.02 { return None }
        if over(a, b) { Some(([a, b], share)) } else if over(b, a) { Some(([b, a], 1. - share)) } else { None }
    }).collect();
    // The last goes all the way with its bone, and gives under the one before it as the others do.
    if let [.., Some((of, _)), last] = &mut asked[..] { if last.is_none() && main(&lames[many - 1]) == of[1] { *last = Some((*of, 1.)) } }
    let foot = asked.last().copied().flatten().is_some_and(|(of, _)| !frames[many - 1].skin.is_empty() && moved::plain(&f.joints[of[1]].name).starts_with("ball_"));
    // Over a foot the first gives too: what the toes push up goes up all the row of them, for the shoe under it does not go down.
    if let (true, Some((of, _)), Some(a)) = (foot, asked.last().copied().flatten(), asked.first_mut()) { if a.is_none() { *a = Some((of, 0.)) } }
    // A foot bends in one place, not all along it: each lame turns by what the foot or the shoe under it does, and gives over what
    // comes up there.
    let mut soft: Vec<Vec<Soft>> = vec![Vec::new(); many];
    for ((ask, fr), soft) in asked.iter_mut().zip(frames).zip(&mut soft) {
        let Some((of, share)) = ask else { continue };
        if fr.skin.is_empty() || !moved::plain(&f.joints[of[1]].name).starts_with("ball_") { continue }
        let fore = |w: &[(u16, f32)]| {
            let (toes, foot) = w.iter().fold((0f32, 0f32), |(a, b), (j, x)| { let j = *j as usize; if j == of[1] || over(of[1], j) { (a + x, b) } else if j == of[0] { (a, b + x) } else { (a, b) } });
            toes / (toes + foot).max(1e-6)
        };
        *share = fr.skin.iter().map(|w| fore(w)).sum::<f32>() / fr.skin.len() as f32;
        // Out is away from the line it stands round.
        *soft = fr.inner.iter().zip(&fr.skin).map(|(q, w)| {
            let mid = fr.rows.iter().map(|r| r[0]).min_by(|a, b| len(sub(*a, *q)).total_cmp(&len(sub(*b, *q)))).unwrap_or(fr.low);
            let out = unit(sub(*q, mid));
            Soft { at: sub(*q, mul(out, fr.off)), out, room: fr.off, on: w.clone() }
        }).collect();
    }
    let mut out: Vec<Vec<(u16, f32)>> = Vec::new();
    let (slid, start): (Vec<bool>, usize) = (asked.iter().map(|a| a.is_some()).collect(), f.slides.len());
    for ((l, (w, ask)), soft) in lames.iter().zip(asked).enumerate().zip(soft) {
        out.push(match ask {
            None => vec![(main(w) as u16, 1.)],
            Some((of, share)) => {
                // About the joint the two share.
                f.joints.push(Joint { name: title(l), parent: Some(of[0]), rest: Trs::at(g[of[1]].t).from(&g[of[0]]) });
                f.slides.push(Slide { joint: f.joints.len() - 1, of, share, laps: Vec::new(), soft });
                vec![((f.joints.len() - 1) as u16, 1.)]
            }
        });
    }
    let held = slid.last() == Some(&false);
    let laps = (1..many).filter(|l| (slid[l - 1] || slid[*l]) && !frames[l - 1].over.is_empty()).map(|l| slip::Lap {
        up: out[l - 1][0].0 as usize, low: out[l][0].0 as usize, over: frames[l - 1].over.clone(), pts: frames[l].under.clone(),
        give: if !slid[l] || foot { [1., 0.] } else if !slid[l - 1] { [0., 1.] } else if held || l > 1 { [0.5, 0.5] } else { [0.25, 0.75] },
        from: None,
    }).collect();
    if let Some(s) = f.slides.get_mut(start) { s.laps = laps }
    out
}

/// A lame that lies over the edge of another plate, a couter's over the vambrace, stays over it as the two turn: it gives outward by what
/// the other lacks. `outer`: the outer side of that one, which is all of one piece and hangs on `low`.
pub fn over_edge(f: &mut Figure, joint: usize, frame: &Frame, low: usize, outer: &[[V3; 3]]) {
    // With those of its own plate, where it has some: what the one takes the other is to know of.
    let Some(own) = f.slides.iter().position(|s| s.joint == joint) else { return };
    let own = f.slides.iter().position(|s| s.laps.iter().any(|l| l.low == joint || l.up == joint)).unwrap_or(own);
    let s = &mut f.slides[own];
    let from = mul(frame.rows.iter().fold([0.; 3], |s, r| add(s, r[0])), 1. / frame.rows.len().max(1) as f32);
    let pts = slip::Under::beneath(&frame.over, from, outer.iter().map(|t| mul(add(add(t[0], t[1]), t[2]), 1. / 3.)));
    if pts.len() > 3 { s.laps.push(slip::Lap { up: joint, low, over: frame.over.clone(), pts, give: [1., 0.], from: Some(from) }) }
}

/// What hangs plumb from a belt: it turns about the line it hangs along, as far out as the leg needs.
pub fn plumb(joints: &mut [Joint], joint: usize, up: usize, at: V3, side: V3, pts: &[V3]) -> Hung {
    let rest: Vec<Trs> = joints.iter().map(|j| j.rest).collect();
    let above = globals(joints, &rest)[up];
    joints[joint].rest = Trs::at(at).from(&above);
    // What of it is nearest the body, all down it.
    let y = cross([0., 0., 1.], side);
    let own: Vec<V3> = pts.iter().map(|p| sub(*p, at)).collect();
    let (lo, hi) = own.iter().fold((0f32, -0.05f32), |(a, b), p| (a.min(p[2]), b.max(p[2])));
    const BINS: usize = 24;
    // In three widths: a pouch lies on its two corners as often as on its middle.
    const WIDE: usize = 3;
    let (from, to) = own.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(dot(*p, side)), b.max(dot(*p, side))));
    let mut inner: Vec<Option<V3>> = vec![None; BINS * WIDE];
    for p in own.iter().filter(|p| p[2] < -0.03) {
        let k = (((p[2] - lo) / (hi - lo).max(1e-6)) * BINS as f32) as usize;
        let x = ((dot(*p, side) - from) / (to - from).max(1e-6) * WIDE as f32) as usize;
        let to = &mut inner[k.min(BINS - 1) * WIDE + x.min(WIDE - 1)];
        if to.is_none_or(|q| dot(*p, y) > dot(q, y)) { *to = Some(*p) }
    }
    Hung { base: up, over: true, laps: Vec::new(), leaves: vec![Leaf { joint, axis: mul(side, -1.), low: [0., 0., lo.min(-0.1)], inner: inner.into_iter().flatten().collect(), most: 1.2, lap: [0.; 3] }] }
}

/// What a point is outside of, less than 0 when it is in it: the sides of a thigh and what is worn on it.
struct Wall {
    joint: usize,
    tree: Bvh,
    /// The bones it lies round, from end to end.
    round: Vec<[V3; 2]>,
}

impl Wall {
    /// How far a point is outside of it, less than 0 in it. A plate is an open shell, so its own faces do not say: in is what has some of
    /// it further out from the bone. Over the edge of a plate, however near the leg, nothing is.
    fn far(&self, q: V3) -> Option<f32> {
        let (d, ..) = self.tree.nearest(q, 0.12)?;
        let way = self.round.iter().map(|[a, b]| { let e = sub(*b, *a); sub(q, add(*a, mul(e, (dot(sub(q, *a), e) / dot(e, e).max(1e-12)).clamp(0., 1.)))) }).min_by(|a, b| len(*a).total_cmp(&len(*b)));
        let Some(way) = way.filter(|w| len(*w) > 1e-4) else { return Some(-d) };
        let out = unit(way);
        Some(if self.tree.ray(add(q, mul(out, 0.06)), mul(out, -1.), 0.06).is_some() { -d } else { d })
    }
}

/// The legs, a bone at a time: what goes with each as if it were stiff. A plate over the knee has a bone of its own, and rises as that bends.
fn walls(f: &Figure) -> Vec<Wall> {
    let own: Vec<bool> = { let mut o = vec![false; f.joints.len()]; f.hung.iter().flat_map(|h| &h.leaves).for_each(|l| o[l.joint] = true); o };
    // A helper goes for the bone it helps.
    let leg: Vec<Option<usize>> = (0..f.joints.len()).map(|j| {
        if own[j] { return None }
        let (mut at, mut slid) = (Some(j), None);
        while let Some(k) = at {
            if slid.is_none() && f.slides.iter().any(|s| s.joint == k) { slid = at }
            if ["thigh", "calf"].iter().any(|b| moved::plain(&f.joints[k].name).strip_prefix(b).is_some_and(|r| matches!(r, "_l" | "_r"))) { return slid.or(Some(k)) }
            if moved::plain(&f.joints[k].name).starts_with("foot") { return None }
            at = f.joints[k].parent;
        }
        None
    }).collect();
    let (plate, swing, worn) = (f.mesh.u32s("plate"), f.mesh.u32s("swing"), f.mesh.u32s("worn"));
    let mut by: std::collections::BTreeMap<usize, Vec<[V3; 3]>> = std::collections::BTreeMap::new();
    for (t, v) in f.mesh.tris().enumerate() {
        if plate.is_some_and(|p| p[t] == u32::MAX) || swing.is_some_and(|s| s[t] > 0) || worn.is_some_and(|w| w[t] % 2 == 1) { continue }
        // Skin of the seat and the groin that goes with the trunk as much as with the leg does not swing out as that does.
        let Some(j) = leg[f.skin[v[0] as usize][0].0 as usize] else { continue };
        if v.iter().any(|v| f.skin[*v as usize].iter().map(|(b, x)| if leg[*b as usize].is_some() { *x } else { 0. }).sum::<f32>() < 0.8) { continue }
        by.entry(j).or_default().push(v.map(|v| f.mesh.positions[v as usize]));
    }
    let rest = globals(&f.joints, &f.rest());
    let bone = |j: usize| -> [V3; 2] {
        let next = f.joints.iter().position(|c| c.parent == Some(j) && ["calf", "foot"].iter().any(|b| moved::plain(&c.name).starts_with(b)));
        [rest[j].t, rest[next.unwrap_or(j)].t]
    };
    by.into_iter().map(|(joint, tris)| {
        let round = f.slides.iter().find(|s| s.joint == joint).map_or(vec![bone(joint)], |s| s.of.map(bone).to_vec());
        Wall { joint, tree: Bvh::new(tris), round }
    }).collect()
}

/// The lames of one that hangs, for what hangs over it: a pouch lies on a tasset, and goes with it.
fn over(f: &Figure, h: &Hung) -> Vec<Wall> {
    let (Some(plate), rest) = (f.mesh.u32s("plate"), globals(&f.joints, &f.rest())) else { return Vec::new() };
    // Round the thigh on its side.
    let bones: Vec<[V3; 2]> = f.joints.iter().enumerate().filter(|(_, j)| moved::plain(&j.name).strip_prefix("thigh").is_some_and(|r| matches!(r, "_l" | "_r")))
        .filter_map(|(i, _)| Some([rest[i].t, rest[f.joints.iter().position(|c| c.parent == Some(i) && moved::plain(&c.name).starts_with("calf"))?].t])).collect();
    h.leaves.iter().filter_map(|l| {
        let tris: Vec<[V3; 3]> = f.mesh.tris().enumerate().filter(|(t, v)| plate[*t] != u32::MAX && f.skin[v[0] as usize][0].0 as usize == l.joint).map(|(_, v)| v.map(|v| f.mesh.positions[v as usize])).collect();
        let at = rest[l.joint].t;
        let round = bones.iter().copied().min_by(|a, b| len(sub(a[0], at)).total_cmp(&len(sub(b[0], at))))?;
        (!tris.is_empty()).then(|| Wall { joint: l.joint, tree: Bvh::new(tris), round: vec![round] })
    }).collect()
}

/// How far a point is outside of the nearest of those that count, `to` putting it where each was at rest.
fn near(walls: &[Wall], count: &[bool], p: V3, to: impl Fn(usize, V3) -> V3) -> f32 {
    walls.iter().enumerate().filter(|(i, _)| count[*i]).filter_map(|(i, w)| w.far(to(i, p))).fold(f32::MAX, f32::min)
}

/// A lame that finds another place to give to from one frame to the next goes there over some: it has weight.
fn calm(c: &mut Clip, lames: &[usize]) {
    let n = c.frames.len();
    if n < 5 { return }
    let at = |i: usize, d: i64| -> usize { let i = i as i64 + d; if c.looped { i.rem_euclid(n as i64 - 1) as usize } else { i.clamp(0, n as i64 - 1) as usize } };
    for j in lames {
        let was: Vec<Trs> = c.frames.iter().map(|p| p[*j]).collect();
        let leaps: Vec<bool> = (0..n).map(|i| super::math::degrees(qmul(inv(was[at(i, 0)].r), was[at(i, 1)].r)) > LEAP).collect();
        for i in (0..n).filter(|i| (-4..=3).any(|d| leaps[at(*i, d)])) {
            let (mut t, mut r) = ([0f32; 3], [0f32; 4]);
            for (d, w) in [(-3, 1.), (-2, 6.), (-1, 15.), (0, 20.), (1, 15.), (2, 6.), (3, 1.)] {
                let x = was[at(i, d)];
                let w = w / 64. * if (0..4).map(|k| x.r[k] * was[i].r[k]).sum::<f32>() < 0. { -1f32 } else { 1. };
                t = add(t, mul(x.t, w.abs()));
                (0..4).for_each(|k| r[k] += x.r[k] * w);
            }
            c.frames[i][*j] = Trs { t, r: norm(r), ..was[i] };
        }
    }
}

/// Puts the bones of the armour where the body has them in every frame.
pub fn drive(f: &Figure, c: &mut Clip) {
    if f.slides.is_empty() && f.hung.is_empty() { return }
    let rest = globals(&f.joints, &f.rest());
    let laps: Vec<Vec<slip::Under>> = f.slides.par_iter().map(|s| s.laps.iter().filter_map(|l| slip::Under::new(l, rest[s.of[1]].t)).collect()).collect();
    c.frames.par_iter_mut().for_each(|p| {
        // A clip made before they were: at rest first.
        p.extend(f.joints.iter().skip(p.len()).map(|j| j.rest));
        if f.slides.is_empty() { return }
        let mut g = globals(&f.joints, p);
        for s in &f.slides { s.put(&mut g, &rest) }
        for s in &f.slides { s.lift(&mut g, &rest) }
        laps.iter().filter(|l| !l.is_empty()).for_each(|l| slip::Under::settle(l, &mut g, &rest));
        for s in &f.slides { p[s.joint] = Trs { s: f.joints[s.joint].rest.s, ..g[s.joint].from(&g[s.of[0]]) } }
    });
    calm(c, &f.slides.iter().map(|s| s.joint).filter(|j| f.slides.iter().flat_map(|s| &s.laps).any(|l| l.low == *j || l.up == *j)).collect::<Vec<_>>());
    if f.hung.is_empty() || c.frames.is_empty() { return }
    let (mut walls, mut under) = (walls(f), Vec::new());
    let n = c.frames.len();
    for h in &f.hung {
        if h.over { walls.append(&mut under) }
        // Where each bone is, and the way from there back to rest, a frame.
        let all: Vec<Vec<Trs>> = c.frames.par_iter().map(|p| globals(&f.joints, p)).collect();
        let back: Vec<Vec<Trs>> = all.par_iter().map(|g| walls.iter().map(|w| rest[w.joint].then(&Trs::HERE.from(&g[w.joint]))).collect()).collect();
        // What hangs before one leg goes out of the way of that one. The other goes past beside it: no turn would help against that.
        let side = h.side(&rest);
        let mine: Vec<bool> = walls.iter().map(|w| rest[w.joint].t[0] * side >= -1e-3).collect();
        // How far the leg under it is turned against the hips. A plate lies on a thigh turned about as far as that is: one that goes further to
        // be rid of the last corner stands up like a wing.
        let hips = f.joints.iter().position(|j| moved::plain(&j.name) == "pelvis").unwrap_or(h.base);
        let legs = h.legs(f, &rest);
        // Told about its own hinge: a leg that goes back lifts nothing off the front, and what lies across both goes with the higher one.
        let lifted: Vec<f32> = all.iter().map(|g| h.lifted(g, &rest, hips, &legs)).collect();
        // One before a single thigh goes to the side with it: turned out alone it would have to stand off far to be clear of a leg set apart.
        let aside: Vec<super::math::Q> = (0..n).map(|i| {
            let ([[a, b]], false, Some(l)) = (&legs[..], h.over, h.leaves.first()) else { return STILL };
            let o = unit(cross(l.axis, l.low));
            let (was, now) = (sub(rest[*b].t, rest[*a].t), turn(inv(norm(qmul(all[i][hips].r, inv(rest[hips].r)))), sub(all[i][*b].t, all[i][*a].t)));
            axis(o, angle(flat(was, o), flat(now, o), o).clamp(-ASIDE, ASIDE))
        }).collect();
        // It has weight: it neither leaps up nor drops at once, and is never lower than it may be.
        let round = c.looped && n > 4;
        let at = |v: &[f32], i: i64| if round { v[i.rem_euclid(n as i64 - 1) as usize] } else { v[i.clamp(0, n as i64 - 1) as usize] };
        let r = ((c.fps * 0.07).round() as i64).max(1);
        let even = |v: Vec<f32>| -> Vec<f32> {
            let wide: Vec<f32> = (0..n as i64).map(|i| (-r..=r).map(|d| at(&v, i + d)).fold(f32::MIN, f32::max)).collect();
            let one: Vec<f32> = (0..n as i64).map(|i| (-r..=r).map(|d| at(&wide, i + d)).sum::<f32>() / (2 * r + 1) as f32).collect();
            (0..n as i64).map(|i| ((-1..=1).map(|d| at(&one, i + d)).sum::<f32>() / 3.).max(v[i as usize])).collect()
        };
        // Where the lowest lame has to go over the lip of a knee's plate those above it rise with it: it does not stand up alone.
        let mut raised = vec![vec![f32::MIN; n]; h.leaves.len()];
        let laps: Vec<slip::Under> = h.laps.iter().filter_map(|(l, at)| slip::Under::new(l, *at)).collect();
        let mut began: Vec<Vec<f32>> = Vec::new();
        for pass in 0..5 {
            let mut above: Vec<Trs> = all.iter().map(|g| g[h.base]).collect();
            let (mut turned, mut stood): (Vec<Vec<f32>>, Vec<Vec<Trs>>) = Default::default();
            for (k, leaf) in h.leaves.iter().enumerate() {
                let own = f.joints[leaf.joint].rest;
                let from = |i: usize| -> Trs { let g = above[i].then(&own); if k == 0 { Trs { r: norm(qmul(g.r, aside[i])), ..g } } else { g } };
                let clear = |i: usize, at: &Trs| -> f32 { leaf.inner.iter().map(|p| near(&walls, &mine, at.point(*p), |w, p| back[i][w].point(p))).fold(f32::MAX, f32::min) };
                // What it cannot help at rest is no reason to lift it.
                let still = leaf.inner.iter().map(|p| near(&walls, &mine, rest[leaf.joint].point(*p), |_, p| p)).fold(f32::MAX, f32::min);
                let gap = GAP.min(still - 0.0005);
                // Swung in it turns on its straps, at its upper edge; swung out on the edge of the one above that lies on it, so that what is
                // tucked in under that goes further in, not out through it.
                let set = |i: usize, angle: f32, off: f32| -> Trs {
                    let (g, by) = (from(i), axis(leaf.axis, angle));
                    let out = turn(g.r, unit(cross(leaf.axis, leaf.low)));
                    let on = if angle > 0. { turn(g.r, sub(leaf.lap, turn(by, leaf.lap))) } else { [0.; 3] };
                    Trs { t: add(add(g.t, on), mul(out, off)), r: norm(qmul(g.r, by)), ..g }
                };
                // One whose straps are on another that hangs falls back as far as that is lifted.
                let least = if k > 0 { -0.2f32 } else if f.hung.iter().any(|o| o.leaves.iter().any(|l| l.joint == h.base)) { -1.7 } else { -0.1 };
                let want: Vec<(f32, f32, f32)> = (0..n).into_par_iter().map(|i| {
                    // Down, as it hung when it was made, however the body leans.
                    let g = from(i);
                    let (ax, now) = (turn(g.r, leaf.axis), turn(g.r, leaf.low));
                    // It keeps the slope it had at rest from straight down.
                    let slope = { let r = rest[leaf.joint]; let l = turn(r.r, leaf.low); let a = turn(r.r, leaf.axis); let d = flat([0., 0., -1.], a); angle(d, flat(l, a), a) };
                    let down = flat([0., 0., -1.], ax);
                    let by = if len(down) < 0.2 { 0. } else { angle(flat(now, ax), down, ax) + slope };
                    let up = leaf.turned(&above[i], &rest[f.joints[leaf.joint].parent.unwrap_or(h.base)], &all[i][hips], &rest[hips], &rest[leaf.joint]);
                    // Where the one it hangs from is lifted further than its own leg, by the other one, it falls back onto that.
                    let most = leaf.most.min((lifted[i] - up).max(least));
                    let by = by.clamp(least, leaf.most * 0.5).max(raised[k][i].min(most));
                    // Lames that go round both thighs lie close under one another: further off one would go out through the one above.
                    let offs: &[f32] = if side == 0. && h.laps.iter().any(|l| l.0.low == leaf.joint) { &[0., 0.003, 0.006] } else { &[0., 0.003, 0.006, 0.010] };
                    if clear(i, &set(i, by, 0.)) >= gap { return (by, 0., by) }
                    // The least it can do: turn, or give a little on its straps where a corner would need it to swing far out.
                    let step = 3f32.to_radians();
                    let mut best: Option<(f32, f32, f32)> = None;
                    for off in offs.iter().copied() {
                        let dear = off * 22.;
                        let mut a = by;
                        while a < most && best.is_none_or(|b| a - by + dear < b.0) && clear(i, &set(i, a, off)) < gap { a += step }
                        if a >= most || best.is_some_and(|b| a - by + dear >= b.0) { continue }
                        if a > by {
                            let (mut lo, mut hi) = (a - step, a);
                            for _ in 0..5 { let m = (lo + hi) / 2.; if clear(i, &set(i, m, off)) < gap { lo = m } else { hi = m } }
                            a = hi;
                        }
                        if best.is_none_or(|b| a - by + dear < b.0) { best = Some((a - by + dear, a, off)) }
                    }
                    if let Some((_, a, off)) = best { return (a, off, by) }
                    // As far as it turns is not enough (its sides only slide along what they are near): the least turn that gives about as much
                    // as any. Closer than it likes is no matter; only when it would go in do its straps give.
                    let most = most.min((lifted[i] - IN_VAIN - up).max(by));
                    let all: Vec<(f32, f32)> = (0..=8).map(|q| by + (most - by).max(0.) * q as f32 / 8.).map(|a| (clear(i, &set(i, a, 0.)), a)).collect();
                    let top = all.iter().fold(f32::MIN, |m, x| m.max(x.0));
                    let best = all.iter().find(|x| x.0 >= top.min(IN) - 0.0006).map_or(by, |x| x.1);
                    let off = if clear(i, &set(i, best, 0.)) >= IN.min(gap) { 0. } else { (1..=GIVE).map(|q| q as f32 * 0.0025).find(|o| clear(i, &set(i, best, *o)) >= IN.min(gap)).unwrap_or(if clear(i, &set(i, best, GIVE as f32 * 0.0025)) > clear(i, &set(i, best, 0.)) + 0.002 { GIVE as f32 * 0.0025 } else { 0. }) };
                    (best, off, by)
                }).collect();
                let angles = even(want.iter().map(|w| w.0).collect());
                let offs = even(want.iter().map(|w| w.1).collect());
                above = (0..n).map(|i| set(i, angles[i], offs[i])).collect();
                let from: Vec<Trs> = if k == 0 { all.iter().map(|g| g[h.base]).collect() } else { c.frames.par_iter().map(|p| globals(&f.joints, p)[h.leaves[k - 1].joint]).collect() };
                turned.push(angles);
                stood.push(above.clone());
                c.frames.iter_mut().enumerate().for_each(|(i, p)| p[leaf.joint] = Trs { s: own.s, ..above[i].from(&from[i]) });
            }
            let mut more = false;
            if pass == 0 { began = turned.clone() }
            // Which lies through the one above pushes that one round on its straps, and hangs from it as before.
            for u in &laps {
                let Some(k) = h.leaves.iter().position(|l| l.joint == u.lap.low) else { continue };
                for i in 0..n {
                    let by = u.lacks(&stood[k][i], &stood[k - 1][i], [&rest[u.lap.low], &rest[u.lap.up]]);
                    let to = (turned[k - 1][i] + by / len(h.leaves[k - 1].low).max(0.03)).min(h.leaves[k - 1].most * 0.7).min(began[k - 1][i] + PUSHED);
                    if by > 1e-3 && to > turned[k - 1][i] { raised[k][i] -= to - turned[k - 1][i]; raised[k - 1][i] = raised[k - 1][i].max(to); more = true }
                }
            }
            // From the last up, each hanging from the one it raises: what that rises it need not turn itself, or the angles of all of them add up.
            for k in (1..h.leaves.len()).rev() {
                for i in 0..n {
                    let past = turned[k][i] - STANDS;
                    let to = (turned[k - 1][i] + past * 0.5).min(h.leaves[k - 1].most * 0.7);
                    if past > 0.02 && to > turned[k - 1][i] { raised[k][i] -= to - turned[k - 1][i]; raised[k - 1][i] = raised[k - 1][i].max(to); more = true }
                }
            }
            if !more || pass == 4 { break }
        }
        if !h.over { under.extend(over(f, h)) }
    }
}

/// The layer that says which faces of the armour are leather and may bend: paint makes one stuff of it and the steel.
pub const LEATHER: &str = "leather";

/// All of a piece of steel hangs on one bone: a buckle does not bend as its strap does, and where a point of one plate lies on a point of
/// another, two knees that meet, each has its own there. Hung on both it was a web from leg to leg.
pub fn stiffen(f: &mut Figure) {
    let (Some(plate), Some(part)) = (f.mesh.u32s("plate"), f.mesh.u32s("part")) else { return };
    let soft = f.mesh.u32s(LEATHER);
    let main = |v: u32| f.skin[v as usize].iter().copied().max_by(|a, b| a.1.total_cmp(&b.1).then(b.0.cmp(&a.0))).unwrap_or((0, 1.));
    let steel: Vec<(u32, [u32; 3])> = f.mesh.tris().enumerate().filter(|(t, _)| plate[*t] > 0 && soft.is_none_or(|s| s[*t] == 0)).map(|(t, v)| (t as u32, v)).collect();
    // The pieces: what of one part hangs together, by where its points are.
    let mut root: Vec<u32> = (0..steel.len() as u32).collect();
    fn top(r: &mut [u32], mut i: u32) -> u32 { while r[i as usize] != i { r[i as usize] = r[r[i as usize] as usize]; i = r[i as usize] } i }
    let mut spots: std::collections::HashMap<(u32, [u32; 3]), u32> = Default::default();
    for (i, (t, v)) in steel.iter().enumerate() { for v in v {
        let o = *spots.entry((part[*t as usize], f.mesh.positions[*v as usize].map(|x| (x + 0.).to_bits()))).or_insert(i as u32);
        let (a, b) = (top(&mut root, o), top(&mut root, i as u32));
        root[a.max(b) as usize] = a.min(b);
    } }
    // What each hangs on most, and whether any of it hangs on two.
    let mut on: std::collections::BTreeMap<u32, (std::collections::BTreeMap<u16, f32>, bool)> = Default::default();
    let of: Vec<u32> = (0..steel.len() as u32).map(|i| top(&mut root, i)).collect();
    for ((_, v), r) in steel.iter().zip(&of) {
        let e = on.entry(*r).or_default();
        for v in v { let m = main(*v); *e.0.entry(m.0).or_default() += m.1; e.1 |= m.1 < 0.999 }
    }
    let most = |b: &std::collections::BTreeMap<u16, f32>| b.iter().max_by(|a, b| a.1.total_cmp(b.1).then(b.0.cmp(a.0))).map_or(0, |b| *b.0);
    let goes: Vec<u16> = steel.iter().zip(&of).map(|((_, v), r)| {
        // Lames that touch are each their own; what is on two bones anywhere goes all with one.
        let (all, blended) = &on[r];
        if *blended { return most(all) }
        let mut b = std::collections::BTreeMap::new();
        v.iter().for_each(|v| *b.entry(main(*v).0).or_insert(0f32) += 1.);
        most(&b)
    }).collect();
    // A point that all else of the figure has too stays as it is; so does the first bone's of two.
    let mut held: Vec<Option<u16>> = vec![None; f.mesh.vertices()];
    let is: std::collections::HashSet<u32> = steel.iter().map(|s| s.0).collect();
    let mut shared = vec![false; held.len()];
    f.mesh.tris().enumerate().filter(|(t, _)| !is.contains(&(*t as u32))).for_each(|(_, v)| v.iter().for_each(|v| shared[*v as usize] = true));
    let (mut corners, mut points) = (f.mesh.corner_verts.to_vec(), f.mesh.positions.to_vec());
    let mut from: Vec<u32> = (0..points.len() as u32).collect();
    let (mut new, mut skin): (std::collections::HashMap<(u32, u16), u32>, Vec<super::Hang>) = (Default::default(), f.skin.clone());
    for ((t, v), own) in steel.iter().zip(&goes) { for (k, v) in v.iter().enumerate() {
        let (m, i) = (main(*v), *v as usize);
        if held[i] == Some(*own) || m.0 == *own && m.1 >= 0.999 && held[i].is_none() { held[i] = Some(*own); continue }
        if held[i].is_none() && !shared[i] { held[i] = Some(*own); skin[i] = super::hang(vec![(*own, 1.)]); continue }
        corners[*t as usize * 3 + k] = *new.entry((*v, *own)).or_insert_with(|| { points.push(f.mesh.positions[i]); from.push(*v); skin.push(super::hang(vec![(*own, 1.)])); points.len() as u32 - 1 });
    } }
    f.skin = skin;
    if new.is_empty() { return }
    f.mesh.layers.iter_mut().filter(|l| l.domain == relay_mesh::Domain::Point).for_each(|l| l.data = l.data.gather(&from));
    (f.mesh.corner_verts, f.mesh.positions) = (corners.into(), points.into());
}

/// Further past what its leg asks of it than this a hanging plate stands up like a wing, radians.
const WING: f32 = 0.14;
/// A plate whose own edges are drawn out by more than this is bent, metres.
const BENT: f32 = 0.0005;

/// What no smith's work does: a plate that hangs stands off further than the leg under it or its own weight asks for, or one bends.
/// Of each the worst place and moment.
pub fn strays(f: &Figure, c: &Clip, frames: &[Vec<Trs>], rest: &[Trs]) -> Vec<crate::check::Finding> {
    use crate::check::{Finding, Severity::Error};
    let (n, mut out) = (frames.len(), Vec::new());
    let when = |i: usize| format!("{:.2} s", i as f32 / c.fps);
    let Some(hips) = f.joints.iter().position(|j| moved::plain(&j.name) == "pelvis").filter(|_| n > 0) else { return out };
    // What it is lifted by a moment before or after lifts it now: it has weight.
    let r = (c.fps * 0.14).round() as i64 + 1;
    let at = |i: i64| if c.looped && n > 4 { i.rem_euclid(n as i64 - 1) as usize } else { i.clamp(0, n as i64 - 1) as usize };
    let mut wing: Option<(f32, usize, usize)> = None;
    for h in f.hung.iter().filter(|h| !h.over) {
        let legs = h.legs(f, rest);
        if legs.is_empty() { continue }
        let may: Vec<f32> = frames.iter().map(|g| {
            // Straight down in the world, however the hips lean.
            let lean = h.leaves.first().map_or(0., |l| { let a = turn(rest[l.joint].r, l.axis); let d = turn(inv(norm(qmul(g[hips].r, inv(rest[hips].r)))), [0., 0., -1.]); angle(flat([0., 0., -1.], a), flat(d, a), a) });
            h.lifted(g, rest, hips, &legs).max(lean)
        }).collect();
        for l in &h.leaves { for (i, g) in frames.iter().enumerate() {
            let most = (-r..=r).map(|d| may[at(i as i64 + d)]).fold(f32::MIN, f32::max);
            let past = l.turned(&g[l.joint], &rest[l.joint], &g[hips], &rest[hips], &rest[l.joint]) - most;
            if past > WING && wing.is_none_or(|w| past > w.0) { wing = Some((past, l.joint, i)) }
        } }
    }
    if let Some((past, j, i)) = wing {
        out.push(Finding { check: "plate", severity: Error, message: format!("{} stands up {:.0} degrees further than the leg under it lifts it, at {}", f.joints[j].name, past.to_degrees(), when(i)),
            fix: "more room under it: out= of that plate, or without= what it catches on".into(), of: vec![f.joints[j].name.clone()], at: None });
    }
    let (Some(plate), Some(part), soft) = (f.mesh.u32s("plate"), f.mesh.u32s("part"), f.mesh.u32s(LEATHER)) else { return out };
    if f.skin.len() != f.mesh.vertices() { return out }
    // What hangs all on one bone cannot bend.
    let one = |v: u32| f.skin[v as usize].iter().find(|w| w.1 > 0.999).map(|w| w.0);
    let loose: Vec<(usize, [u32; 3])> = f.mesh.tris().enumerate().filter(|(t, v)| plate[*t] > 0 && soft.is_none_or(|s| s[*t] == 0) && (one(v[0]).is_none() || one(v[0]) != one(v[1]) || one(v[0]) != one(v[2]))).collect();
    if loose.is_empty() { return out }
    let worst = frames.par_iter().enumerate().filter_map(|(i, g)| {
        let to: Vec<Trs> = g.iter().zip(rest).map(|(g, r)| g.then(&Trs::HERE.from(r))).collect();
        let put = |v: u32| { let p = f.mesh.positions[v as usize]; f.skin[v as usize].iter().filter(|w| w.1 > 0.).fold([0.; 3], |s, w| add(s, mul(to[w.0 as usize].point(p), w.1))) };
        loose.iter().flat_map(|(t, v)| (0..3).map(move |e| (*t, v[e], v[(e + 1) % 3]))).map(|(t, a, b)| ((len(sub(put(a), put(b))) - len(sub(f.mesh.positions[a as usize], f.mesh.positions[b as usize]))).abs(), t, i)).max_by(|a, b| a.0.total_cmp(&b.0))
    }).max_by(|a, b| a.0.total_cmp(&b.0));
    if let Some((by, t, i)) = worst.filter(|w| w.0 > BENT) {
        let (name, v) = (f.parts.get(part[t] as usize).cloned().unwrap_or_default(), f.mesh.positions[f.mesh.face_verts(t)[0] as usize]);
        out.push(Finding { check: "plate", severity: Error, message: format!("{name} bends by {:.1} mm at [{:.2}, {:.2}, {:.2}], at {}: a plate is stiff", by * 1000., v[0], v[1], v[2], when(i)),
            fix: "hang all of one plate on one bone, and give a long one lames=".into(), of: vec![name], at: None });
    }
    out
}

/// A direction without what of it goes along `a`.
fn flat(v: V3, a: V3) -> V3 { sub(v, mul(a, dot(v, a))) }

/// The turn from one direction to another about `a`.
fn angle(from: V3, to: V3, a: V3) -> f32 { dot(cross(from, to), a).atan2(dot(from, to)) }
