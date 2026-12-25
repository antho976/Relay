//! Hands that have hold of what a body climbs: closed round a bar until every finger touches it, hooked over
//! an edge, or flat on a wall. Worked out once for each hand, from its own skin, and used wherever it is.

use super::super::acting::doll::SIGN;
use super::super::grip::{self, Ask, Kind, Thing};
use super::super::hand::{self, Digits};
use super::super::math::{inv, norm, qmul, turn, Trs, Q};
use super::body::{framed, UP};
use super::{build, Scene};
use relay_mesh::math::{add, cross, dot, mul, unit, V3};

/// How a hand lies on what it holds.
#[derive(Clone, Copy, PartialEq)]
pub enum Lay {
    /// From above, the palm down on it, the fingers over its far side.
    Over,
    /// From before it, the palm away from the body, the fingers over the top of it.
    Away,
    /// From beside one that hangs, the palm to the inside, the fingers round its far side, the thumb up.
    Up,
}

/// Where a hand is against the middle of what it holds.
#[derive(Clone, Copy)]
pub struct Held { at: V3, q: Q }

impl Held {
    /// The wrist with that middle at a place, and the hand's turn from rest.
    pub fn at(&self, p: V3) -> Trs { Trs { t: add(p, self.at), r: self.q, s: [1.; 3] } }
}

/// A hold worked out: where the hand is, and its fingers closed on it and just before.
#[derive(Clone, Copy)]
pub struct Taken { pub at: Held, pub shut: Digits, pub open: Digits }

impl Taken {
    /// As this hand's in a performance.
    pub fn by(&self, p: &mut super::body::Part, k: usize) { (p.shut[k], p.wide[k]) = (Some(self.shut), Some(self.open)) }
}

/// Which way a hand's fingers and the back of it go, for a bar that goes `along`.
fn ways(k: usize, along: V3, lay: Lay) -> (V3, V3) {
    match lay {
        // Fingers across it: to the inside when it is ahead, and down over it.
        Lay::Over => { let out: V3 = [SIGN[k], 0., 0.]; let up = unit(cross(cross(along, UP), along)); let f = unit(add(mul(out, 0.75), mul(up, -0.65))); (f, unit(add(mul(out, -0.65), mul(up, -0.75)))) }
        Lay::Up => (unit([-0.42 * SIGN[k], -0.78, 0.46]), unit([-0.86 * SIGN[k], 0.50, 0.06])),
        Lay::Away => (unit([0., -0.25, 0.97]), unit([0., -0.97, -0.25])),
    }
}

/// A hand round a bar that goes so and is so thick: where it is against it, and how its fingers close.
pub fn round(s: &Scene, k: usize, along: V3, r: f32, lay: Lay) -> Option<Taken> {
    let h = s.hands[k].as_ref()?;
    let (fingers, palm) = ways(k, along, lay);
    // How the hand is turned from rest for its fingers to go so and its palm to face so.
    let q = framed((h.ahead, h.palm), (fingers, palm));
    let t = Thing::new(&build::bar(mul(along, -0.25 * s.d.size), mul(along, 0.25 * s.d.size), r))?;
    // Where the bar is seen from the wrist: across the palm, under the knuckles.
    let mid = add(mul(turn(q, h.ahead), h.long * 0.92), mul(turn(q, h.palm), 0.012 * h.k + r));
    let own = inv(q);
    let now = Trs { t: turn(own, mid), r: own, s: [1.; 3] };
    let ask = Ask { kind: Some(Kind::Power), at: [0.; 3], axis: Some(along), roll: 0., flip: false, up: Some(mul(along, if dot(turn(q, h.thumb), along) < 0. { -1. } else { 1. })), now, seat: true, trigger: None, palm: None, thumb: None, other: None };
    let g = grip::grip(h, &t, &ask);
    let hand = grip::hand_at(h, &g.held, &Trs::HERE);
    Some(Taken { at: Held { at: hand.t, q: norm(qmul(hand.r, inv(h.rest.r))) }, shut: g.digits, open: g.open })
}

/// A hand hooked over an edge that goes along the body's left, each finger bent until its end is on top: against the edge itself.
pub fn hooked(s: &Scene, k: usize) -> Option<Taken> {
    let h = s.hands[k].as_ref()?;
    let mut d = hand::ready("flat")?;
    for f in d.iter_mut().skip(1) { (f[0], f[2], f[3]) = (14., 40., 12.) }
    let q = framed((h.ahead, h.palm), (unit([0., -0.18, 1.]), [0., -1., -0.18]));
    // The middle joint of the shortest finger is just over the edge, the others arch over it.
    let bent = h.moves(&d);
    let mids: Vec<V3> = h.digits.iter().enumerate().skip(1).filter_map(|(i, f)| f.as_ref().and_then(|f| f.skin.get(1)).map(|v| mul(v.iter().fold([0.; 3], |a, i| add(a, turn(q, h.point(*i, &bent)))), 1. / v.len().max(1) as f32)).map(|p| (i, p))).map(|x| x.1).collect();
    let low = mids.iter().map(|p| p[2]).fold(f32::MAX, f32::min);
    let thick = h.digits.iter().skip(1).flatten().map(|f| f.thick).fold(0f32, f32::max);
    // The palm against the face.
    let front = h.inside.iter().map(|i| turn(q, h.skin[*i].p)[1]).fold(f32::MAX, f32::min);
    let at = [0., -front + 0.001 * h.k, thick * 1.15 - low];
    for i in 1..5 {
        let Some(f) = &h.digits[i] else { continue };
        for step in 0..70 {
            d[i][2] = 40. + step as f32;
            d[i][3] = d[i][2] * 0.32;
            let m = h.moves(&d);
            let end = f.skin.iter().skip(1).flatten().map(|v| add(turn(q, h.point(*v, &m)), at)).filter(|p| p[1] < -0.004 * h.k).map(|p| p[2]).fold(f32::MAX, f32::min);
            if end < 0.001 * h.k { break }
        }
    }
    let mut open = d;
    for f in open.iter_mut().skip(1) { (f[0], f[2], f[3]) = (2., 14., 6.) }
    Some(Taken { at: Held { at, q }, shut: d, open })
}

/// A hand flat on a top, its fingers ahead and in by so much.
pub fn flat(s: &Scene, k: usize, inward: f32) -> Option<Taken> {
    let h = s.hands[k].as_ref()?;
    let q = framed((h.ahead, h.palm), (unit([-inward.to_radians().sin() * SIGN[k], -inward.to_radians().cos(), 0.]), [0., 0., -1.]));
    let low = h.inside.iter().map(|i| dot(h.skin[*i].p, h.palm)).fold(0.01 * h.k, f32::max);
    let at = add(mul(h.ahead, h.long * 0.5), mul(h.palm, low));
    Some(Taken { at: Held { at: mul(turn(q, at), -1.), q }, shut: hand::ready("flat")?, open: hand::ready("open")? })
}

/// Where the ankle is with a rung or an edge under the ball of a foot: over and behind that place, the foot tipped
/// heel up by `tip` degrees and its toes out by `out`; and how the foot is turned.
pub fn ball(s: &Scene, k: usize, p: V3, tip: f32, out: f32) -> Trs {
    let d = s.d;
    let j = d.legs[k][2];
    let toe = d.toes[k].map_or([0., -0.12 * d.size, 0.], |t| relay_mesh::math::sub(d.rest[t].t, d.rest[j].t));
    let low = d.soles[k].clear(0., 0.);
    let q = norm(qmul(super::body::deg(UP, out * SIGN[k]), super::body::deg(super::body::LEFT, tip)));
    Trs { t: relay_mesh::math::sub(p, turn(q, [toe[0], toe[1] * 0.86, -low])), r: q, s: [1.; 3] }
}

/// A foot against something upright whose face is at `y`: its ball there at a height, the toes up and the heel
/// down by `tip` degrees, the toes out by `out`.
pub fn wall(s: &Scene, k: usize, [x, y, z]: V3, tip: f32, out: f32) -> Trs {
    let q = norm(qmul(super::body::deg(UP, out * SIGN[k]), super::body::deg(super::body::LEFT, -tip)));
    // What of the sole is furthest ahead when it is held so is what touches.
    let at = s.d.soles[k].rim().iter().map(|(v, _)| turn(q, *v)).fold([0., f32::MAX, 0.], |a, b| if b[1] < a[1] { b } else { a });
    Trs { t: [x, y - at[1] + 0.002 * s.d.size, z - at[2]], r: q, s: [1.; 3] }
}
