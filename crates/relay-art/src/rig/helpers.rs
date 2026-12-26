//! Bones that keep a limb's shape as it bends, driven by the others: twist bones share out the
//! roll of a hand, an upper arm or a thigh along its length, and half bones turn half of what an
//! elbow, a knee, a wrist, a shoulder or a hip does, so the skin over it neither wrings nor caves
//! in. They are ordinary bones and their motion is written into each clip, so any engine that
//! plays the clip plays them. They come last, after everything else hung on the body.

use super::math::{degrees, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::{globals, hang_on, moved, Clip, Figure, Joint};
use crate::recipe::TwistRecipe;
use rayon::prelude::*;
use relay_mesh::math::{dot, len, mul, sub, unit, V3};

/// What a helper does with the turn of the bone it follows, in the frame of that one's parent.
#[derive(Debug, Clone, Copy, PartialEq, serde::Serialize, serde::Deserialize)]
enum How {
    /// On the limb itself: undoes this share of its roll, as skin by a shoulder stays with it.
    Hold(f32),
    /// On a forearm: takes this share of the hand's roll.
    Carry(f32),
    /// Half the turn, all of the roll the forearm carried left in.
    HalfCarried,
    /// Half the turn, the limb's own roll left out; and it goes along toward the side the limb goes to, by as much as
    /// that is this way, metres when it is folded over: as an arm goes up its armpit hollows and the top of the shoulder
    /// bunches, where the skin under it would else be drawn out as a flap.
    HalfHeld(V3),
    /// Half the turn.
    Half,
    /// Half the turn of a finger's joint, which swells more as it folds: its flesh has nowhere else to go, and fills a fist.
    Knuckle,
}

/// A bone moved by another, not by a clip's keys.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Driven {
    joint: usize,
    of: usize,
    /// The limb's line, in the frame of the bone `of` hangs on.
    line: V3,
    how: How,
}

/// The part of a turn that is round `line`.
fn roll(d: Q, line: V3) -> Q {
    let k = dot([d[0], d[1], d[2]], line);
    let q = [line[0] * k, line[1] * k, line[2] * k, d[3]];
    // Turned right over it has no roll to tell.
    if k * k + d[3] * d[3] < 1e-8 { STILL } else if q[3] < 0. { norm(q.map(|x| -x)) } else { norm(q) }
}

impl Driven {
    /// The bone it is, the one it follows, and how much of that one's turn moves the skin on it.
    pub fn follows(&self) -> (usize, usize, f32) {
        (self.joint, self.of, if matches!(self.how, How::Hold(_) | How::Carry(_)) { 0. } else { 0.5 })
    }

    pub(super) fn local(&self, f: &Figure, p: &[Trs]) -> Trs {
        let (own, of) = (f.joints[self.joint].rest, f.joints[self.of].rest);
        let d = norm(qmul(p[self.of].r, inv(of.r)));
        let half = |q: Q| slerp(STILL, q, 0.5);
        let t = roll(d, self.line);
        match self.how {
            How::Hold(s) => Trs { r: norm(qmul(qmul(inv(of.r), qmul(slerp(STILL, inv(t), s), of.r)), own.r)), ..own },
            How::Carry(s) => Trs { r: norm(qmul(slerp(STILL, t, s), own.r)), ..own },
            How::HalfCarried => Trs { t: p[self.of].t, r: norm(qmul(t, qmul(half(qmul(inv(t), d)), own.r))), s: own.s },
            How::HalfHeld(up) => {
                let q = qmul(d, inv(t));
                let (from, to) = (self.line, turn(q, self.line));
                let side = sub(to, from);
                let side = unit(side);
                let bow = mul(side, dot(side, up).max(0.) * (1. - (degrees(q) / 2.).to_radians().cos()));
                Trs { t: relay_mesh::math::add(p[self.of].t, bow), r: norm(qmul(half(q), own.r)), s: own.s }
            }
            // An elbow or a knee bends far enough that points between two of the three are still drawn
            // in, by the cosine of a quarter of the bend: it swells by most of that.
            How::Half | How::Knuckle => Trs { t: p[self.of].t, r: norm(qmul(half(d), own.r)), s: own.s.map(|x| x * (1. + if self.how == How::Half { 0.6 } else { 1.3 } * (1. - (degrees(d) / 4.).to_radians().cos()))) },
        }
    }
}

/// Puts the helpers where the other bones of each pose want them.
pub fn drive(f: &Figure, c: &mut Clip) {
    if f.driven.is_empty() {
        return;
    }
    for p in &mut c.frames {
        // A clip made before they were: at rest first.
        p.extend(f.joints.iter().skip(p.len()).map(|j| j.rest));
        for d in &f.driven {
            p[d.joint] = d.local(f, p);
        }
    }
}

/// Points of pieces that hang whole on one bone, as a buckle or a pauldron does: they stay stiff.
fn stiff(f: &Figure) -> Vec<bool> {
    let n = f.mesh.vertices();
    let mut top: Vec<u32> = (0..n as u32).collect();
    fn find(top: &mut [u32], mut v: u32) -> u32 {
        while top[v as usize] != v {
            top[v as usize] = top[top[v as usize] as usize];
            v = top[v as usize];
        }
        v
    }
    for t in f.mesh.tris() {
        let a = find(&mut top, t[0]);
        for v in [t[1], t[2]] {
            let b = find(&mut top, v);
            top[b as usize] = a;
        }
    }
    // The bone each piece hangs on, none when there are several.
    let mut one: Vec<Option<u16>> = vec![Some(u16::MAX); n];
    let of: Vec<usize> = (0..n as u32).map(|v| find(&mut top, v) as usize).collect();
    for (h, k) in f.skin.iter().zip(&of) {
        let own = (h[0].1 > 0.999).then_some(h[0].0);
        one[*k] = match one[*k] { Some(u16::MAX) => own, x if x == own => x, _ => None };
    }
    of.iter().map(|k| one[*k].is_some()).collect()
}

/// A limb whose roll is shared out: its bone, where it runs, and how far along it each of its
/// helpers, or itself, has a point whole.
struct Shared {
    bone: usize,
    at: V3,
    way: V3,
    long: f32,
    nodes: Vec<(f32, usize)>,
}

/// The helpers `r` asks for, their bones after the figure's own, and its skin moved onto them.
/// `lift`: how far a raised arm's half bone goes up with it, as a share of the upper arm: a modelled skin wants less.
/// With `fingers` each knuckle gets a half bone as well, for a hand that is seen near when it closes: bent over 90 degrees twice, its skin goes flat there else.
pub fn add(f: &mut Figure, r: &TwistRecipe, lift: f32) -> Result<(), String> {
    let names: Vec<String> = f.joints.iter().map(|j| moved::plain(&j.name)).collect();
    let own = f.joints.clone();
    let g = globals(&own, &f.rest());
    let n = r.count as usize;
    let mut shared: Vec<Shared> = Vec::new();
    // A joint and its half bone, from the tip inward: each takes from what the one before left.
    let mut halves: Vec<(usize, usize)> = Vec::new();
    let mut adopted: Vec<Driven> = Vec::new();
    for side in ["_l", "_r"] {
        for (digit, k) in ["index", "middle", "ring", "pinky"].iter().flat_map(|d| [3, 2, 1].map(|k| (d, k))).filter(|_| r.fingers) {
            let Some((j, on)) = names.iter().position(|x| *x == format!("{digit}_0{k}{side}")).and_then(|j| own[j].parent.map(|p| (j, p))) else { continue };
            let name = format!("{digit}_0{k}_half{side}");
            let how = Driven { joint: 0, of: j, line: [1., 0., 0.], how: How::Knuckle };
            if let Some(h) = own.iter().position(|j| j.name == name && j.parent == Some(on)) { adopted.push(Driven { joint: h, ..how }); continue }
            f.joints.push(Joint { name, parent: Some(on), rest: own[j].rest });
            f.driven.push(Driven { joint: f.joints.len() - 1, ..how });
            halves.push((j, f.joints.len() - 1));
        }
        for limb in [["upperarm", "lowerarm", "hand"], ["thigh", "calf", "foot"]] {
            let [Some(a), Some(b), Some(c)] = limb.map(|n| names.iter().position(|x| *x == format!("{n}{side}"))) else { continue };
            let Some(from) = own[a].parent.filter(|_| own[b].parent == Some(a) && own[c].parent == Some(b)) else { continue };
            let [up, mid, end] = limb;
            let arm = up == "upperarm";
            let (to, fore) = (sub(g[b].t, g[a].t), sub(g[c].t, g[b].t));
            let held = How::HalfHeld(if arm { turn(inv(g[from].r), [0., 0., lift * len(to)]) } else { [0.; 3] });
            let (line, line_b) = (unit(turn(inv(g[from].r), to)), unit(turn(inv(g[b].r), fore)));
            // A body that came with them, as one made here before or Unreal's own does: they are moved
            // as these are, by where along the limb each is, and its skin stays as it was.
            let had = |name: &str, on: usize| own.iter().position(|j| j.name == format!("{name}{side}") && j.parent == Some(on));
            let mut found: Vec<Driven> = Vec::new();
            for i in 1..=3 {
                let along = |k: usize, at: usize, way: V3| dot(sub(g[k].t, g[at].t), way) / dot(way, way).max(1e-9);
                if let Some(k) = had(&format!("{up}_twist_{i:02}"), a) {
                    found.push(Driven { joint: k, of: a, line, how: How::Hold(1. - ((along(k, a, to) - 0.05) / 0.85).clamp(0., 1.)) });
                }
                if let Some(k) = had(&format!("{mid}_twist_{i:02}"), b).filter(|_| arm) {
                    found.push(Driven { joint: k, of: c, line: line_b, how: How::Carry((along(k, b, fore) / 0.9).clamp(0., 1.)) });
                }
            }
            for (name, on, of, line, how) in [(end, b, c, line_b, How::HalfCarried), (mid, a, b, line_b, How::Half), (up, from, a, line, held)] {
                found.extend(had(&format!("{name}_half"), on).map(|k| Driven { joint: k, of, line, how }));
            }
            if !found.is_empty() {
                adopted.extend(found);
                continue;
            }
            let mut bone = |name: String, parent: usize, rest: Trs, of: usize, line: V3, how: How| -> usize {
                f.joints.push(Joint { name: name + side, parent: Some(parent), rest });
                f.driven.push(Driven { joint: f.joints.len() - 1, of, line, how });
                f.joints.len() - 1
            };
            // The upper one: not rolled where it starts, all of its own roll by the elbow or knee.
            let mut nodes = Vec::new();
            for i in 0..n {
                let t = i as f32 / n as f32;
                // A little along: two bones in one place are hard to tell apart in an editor.
                nodes.push((t, bone(format!("{up}_twist_{:02}", i + 1), a, Trs::at(turn(inv(g[a].r), mul(to, 0.05 + t * 0.85))), a, line, How::Hold(1. - t))));
            }
            nodes.push((1., a));
            shared.push(Shared { bone: a, at: g[a].t, way: unit(to), long: len(to), nodes });
            // The forearm: with the elbow where it starts, with the hand by the wrist. 01 is by the wrist, as Unreal's is.
            if arm {
                let mut nodes = vec![(0., b)];
                for i in (0..n).rev() {
                    let t = 1. - i as f32 / n as f32;
                    nodes.push((t, bone(format!("{mid}_twist_{:02}", i + 1), b, Trs::at(turn(inv(g[b].r), mul(fore, t * 0.9))), c, line_b, How::Carry(t))));
                }
                shared.push(Shared { bone: b, at: g[b].t, way: unit(fore), long: len(fore), nodes });
            }
            if r.bend {
                if arm {
                    halves.push((c, bone(format!("{end}_half"), b, own[c].rest, c, line_b, How::HalfCarried)));
                }
                halves.push((b, bone(format!("{mid}_half"), a, own[b].rest, b, line_b, How::Half)));
                halves.push((a, bone(format!("{up}_half"), from, own[a].rest, a, line, held)));
            }
        }
    }
    f.driven.extend(adopted);
    if f.driven.is_empty() {
        return Err("twist() needs whole arms or legs: bones named as Unreal's (upperarm_l, lowerarm_l, hand_l; thigh_l, calf_l, foot_l), Mixamo's or Blender's, each on the one before".into());
    }
    if let Some(j) = f.joints[own.len()..].iter().find(|j| own.iter().any(|o| o.name == j.name)) {
        return Err(format!("twist() makes a bone named {}, and there is another of that name already", j.name));
    }
    // ---- the skin
    let stiff = stiff(f);
    // Whether a bone is on the way from `j` to the root, the helpers of those that are too.
    let above = |j: usize, k: usize| -> bool {
        let k = if k >= own.len() && !halves.iter().any(|h| h.1 == k) { f.joints[k].parent.unwrap_or(k) } else { k };
        let mut at = own[j].parent;
        while let Some(i) = at {
            if i == k {
                return true;
            }
            at = own[i].parent;
        }
        false
    };
    let under = |j: usize, mut k: usize| -> bool {
        while k != j {
            match f.joints[k].parent { Some(p) => k = p, None => return false }
        }
        true
    };
    let table: Vec<(usize, Vec<(bool, bool)>)> = halves.iter().map(|(j, h)| (*h, (0..f.joints.len()).map(|k| (under(*j, k), above(*j, k))).collect())).collect();
    // The same joint of the other side, hung on the same bone: a hip's.
    let rival: Vec<Option<usize>> = halves.iter().map(|(j, _)| halves.iter().position(|(o, _)| o != j && !names[*j].contains("_0") && own[*o].parent == own[*j].parent)).collect();
    // Cloth keeps every share it is given, as what swings does; skin hangs on four.
    let mut cloth = vec![false; f.skin.len()];
    if let Some(w) = f.mesh.u32s("worn") { for t in (0..f.mesh.faces()).filter(|t| w[*t] > 0) { f.mesh.face_verts(t).iter().for_each(|v| cloth[*v as usize] = true) } }
    let skin = f.skin.par_iter().zip(f.mesh.positions.par_iter()).zip(&stiff).zip(&cloth).map(|(((h, p), stiff), cloth)| {
        if *stiff {
            return *h;
        }
        let mut w: Vec<(u16, f32)> = h.iter().copied().filter(|x| x.1 > 0.).collect();
        let most = if *cloth { super::HANGS } else { w.len().max(4) };
        for s in &shared {
            let Some(i) = w.iter().position(|x| x.0 as usize == s.bone) else { continue };
            let all = w.swap_remove(i).1;
            let t = (dot(sub(*p, s.at), s.way) / s.long.max(1e-5)).clamp(0., 1.);
            let k = s.nodes.iter().rposition(|n| n.0 <= t).unwrap_or(0).min(s.nodes.len() - 2);
            let (a, b) = (s.nodes[k], s.nodes[k + 1]);
            let x = (t - a.0) / (b.0 - a.0);
            w.extend([(a.1 as u16, all * (1. - x)), (b.1 as u16, all * x)]);
        }
        let sum = |w: &[(u16, f32)], side: &[(bool, bool)], inner: bool| w.iter().filter(|x| { let s = side[x.0 as usize]; if inner { s.0 } else { s.1 } }).map(|x| x.1).sum::<f32>();
        // What both legs' cloth or skin shares of the hips at the fork is parted between the two: given to the one first, the other's
        // would turn whole beside a half, and the fork tears.
        let fair: Vec<f32> = table.iter().zip(&rival).map(|((_, side), o)| o.map_or(f32::MAX, |o| { let (a, b) = (sum(&w, side, true), sum(&w, &table[o].1, true)); sum(&w, side, false) * a / (a + b).max(1e-9) })).collect();
        for ((half, side), fair) in table.iter().zip(fair) {
            let (inner, outer) = (sum(&w, side, true), sum(&w, side, false));
            let m = inner.min(outer).min(fair);
            if m < 0.004 {
                continue;
            }
            for x in &mut w {
                let s = side[x.0 as usize];
                x.1 *= if s.0 { 1. - m / inner } else if s.1 { 1. - m / outer } else { 1. };
            }
            w.push((*half as u16, 2. * m));
        }
        // At the fork skin is split into six: a thigh's two go to the one by the hip there, the more the more of the other leg there is. Cut
        // to four, points beside each other would lose other ones of them, and it tears.
        let has = |w: &[(u16, f32)], j: usize| w.iter().find(|x| x.0 as usize == j).map_or(0., |x| x.1);
        let fork = halves.iter().zip(&rival).filter_map(|((_, h), o)| o.map(|o| has(&w, *h).min(has(&w, halves[o].1)))).fold(0f32, f32::max);
        if fork > 0. && !cloth {
            let part = (fork / 0.04).min(1.);
            for s in shared.iter().filter(|s| halves.iter().zip(&rival).any(|((j, _), o)| *j == s.bone && o.is_some())) {
                let own: Vec<usize> = s.nodes.iter().filter_map(|n| w.iter().position(|x| x.0 as usize == n.1)).collect();
                if let [first, second] = own[..] { let x = w[second].1 * part; w[first].1 += x; w[second].1 -= x }
            }
        }
        hang_on(w, most)
    }).collect();
    f.skin = skin;
    let mut clips = std::mem::take(&mut f.clips);
    clips.iter_mut().for_each(|c| drive(f, c));
    f.clips = clips;
    Ok(())
}
