//! A body worked like a doll: where its hips are, how its back is bent and turned, where each hand is
//! round its shoulder and what it points, where each foot stands. Moves are written in these, in the
//! body's own lengths, and [`Score`] makes poses of them: hands go on arcs because they are told round
//! the shoulder, feet roll over their soles, a wrist turns only as far as one does.

use super::super::act::{along, bend, give, turned_to};
use super::super::feet::Sole;
use super::super::hand::Digits;
use super::super::math::{axis, between, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::super::moved::plain;
use super::super::{globals, Figure};
use crate::recipe::Ease;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// Which way its left and its right are.
pub const SIGN: [f32; 2] = [1., -1.];
pub const SIDES: [&str; 2] = ["_l", "_r"];

pub type Keys<const N: usize> = Vec<(f64, [f32; N], Ease)>;

/// How a hand is at rest, in the model's axes: toward its fingers, its thumb, out of its palm.
#[derive(Clone, Copy)]
pub struct Hand {
    pub ahead: V3,
    pub thumb: V3,
    pub palm: V3,
    /// What it holds points this way and cuts that way: the thumb's and the knuckles' when it holds nothing.
    pub blade: V3,
    pub edge: V3,
    /// Where the middle of what it holds is, from the wrist.
    pub grip: V3,
    /// How far that goes on past the hand, ahead and behind; none when it holds nothing.
    pub long: Option<[f32; 2]>,
    /// It is held by an edge and as broad as a book: it does not hang beside a leg.
    pub broad: bool,
}

pub struct Doll<'a> {
    pub f: &'a Figure,
    pub rest: Vec<Trs>,
    pub pelvis: usize,
    pub spine: Vec<usize>,
    pub neck: Vec<usize>,
    pub legs: [[usize; 3]; 2],
    pub toes: [Option<usize>; 2],
    pub arms: [Option<[usize; 3]>; 2],
    pub clav: [Option<usize>; 2],
    /// Against a person's size, and how much slower that makes it.
    pub size: f32,
    pub slow: f64,
    pub leg: f32,
    pub thigh: f32,
    pub arm: f32,
    /// The hips' joints: half their width, their middle at rest.
    pub half: f32,
    pub mid: V3,
    pub soles: [Sole; 2],
    pub hands: [Hand; 2],
    /// The side of a weapon that both hands are on.
    pub two: Option<usize>,
    /// How far out from ahead an arm hangs to be clear of the hips.
    pub beside: [f32; 2],
    /// Half as wide as its waist is where hands go on hips, and how high that is.
    pub waist: [f32; 2],
}

impl<'a> Doll<'a> {
    pub fn new(f: &'a Figure) -> Result<Doll<'a>, String> {
        let rest = globals(&f.joints, &f.rest());
        let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
        let find = |n: &str| names.iter().position(|x| x == n);
        let need = |n: String| find(&n).ok_or_else(|| format!("act() needs a body on two legs with a {n}: skeleton(\"biped\"), human() or a base() whose bones it can tell"));
        let leg = |s: &str| -> Result<[usize; 3], String> { Ok([need(format!("thigh{s}"))?, need(format!("calf{s}"))?, need(format!("foot{s}"))?]) };
        let legs = [leg("_l")?, leg("_r")?];
        let arms = SIDES.map(|s| Some([find(&format!("upperarm{s}"))?, find(&format!("lowerarm{s}"))?, find(&format!("hand{s}"))?]));
        let far = |a: usize, b: usize| len(sub(rest[a].t, rest[b].t));
        let toes = legs.map(|l| (0..names.len()).find(|&k| f.joints[k].parent == Some(l[2]) && rest[k].t[2] < rest[l[2]].t[2]));
        let size = super::super::motion::size_of(f, &rest);
        let hands = [0, 1].map(|k| {
            let Some(a) = arms[k] else { return Hand { ahead: [0., 0., -1.], thumb: [0., -1., 0.], palm: [-SIGN[k], 0., 0.], blade: [0., -1., 0.], edge: [0., 0., -1.], grip: [0.; 3], long: None, broad: false } };
            let arm = unit(sub(rest[a[2]].t, rest[a[1]].t));
            let of = |n: &str| find(&format!("{n}_01{}", SIDES[k])).map(|j| sub(rest[j].t, rest[a[2]].t));
            let palm = super::super::parts::palm(f, &rest, a[2]).unwrap_or_else(|| unit(cross(cross(arm, [-SIGN[k], 0., 0.]), arm)));
            let mid = of("middle").unwrap_or(mul(arm, 0.086 * size));
            let ahead = unit(sub(mid, mul(palm, dot(mid, palm))));
            let thumb = mul(cross(palm, ahead), SIGN[k]);
            let mut h = Hand { ahead, thumb, palm, blade: thumb, edge: ahead, grip: add(mul(ahead, 0.075 * size), mul(palm, 0.02 * size)), long: None, broad: false };
            if let Some(on) = f.holds.iter().find(|o| o.hand.side == k).and_then(|o| o.on.as_ref()).filter(|o| !o.follows) {
                let s = &on.grip.shape;
                // The way of it nearest to out by the thumb.
                let w = if dot(s.ways[0], thumb) < 0. { mul(s.ways[0], -1.) } else { s.ways[0] };
                let ends = if dot(s.ways[0], thumb) < 0. { [s.ends[1], s.ends[0]] } else { s.ends };
                if dot(w, thumb) > 0.4 {
                    h.blade = w;
                    h.edge = unit(sub(ahead, mul(w, dot(ahead, w))));
                    h.long = Some([ends[1].max(0.), ends[0].max(0.)]);
                }
                h.grip = sub(s.at, rest[a[2]].t);
                h.broad = s.half[1] > 0.034 * size && matches!(on.grip.kind, super::super::grip::Kind::Pinch | super::super::grip::Kind::Flat);
            }
            h
        });
        let two = f.holds.iter().filter_map(|h| h.on.as_ref().filter(|o| o.follows).map(|o| (h.hand.side, o.joint))).find_map(|(side, j)| arms[1 - side].filter(|a| super::super::motion::under(f, j, a[2])).map(|_| 1 - side));
        // As wide as it is where its hands hang, against its shoulders.
        let beside = [0, 1].map(|k| {
            let Some(a) = arms[k] else { return 0. };
            let top = rest[a[0]].t;
            let long = far(a[0], a[1]) + far(a[1], a[2]);
            // Along the edges and not at the corners alone: what is made of few triangles is as wide as the same of many.
            let own = |v: u32| !super::super::motion::under(f, f.skin[v as usize][0].0 as usize, a[0]);
            let (low, high) = (top[2] - long * 1.17, top[2] - long * 0.73);
            let wide = f.mesh.tris().flat_map(|t| [[t[0], t[1]], [t[1], t[2]], [t[2], t[0]]]).filter(|e| own(e[0]) && own(e[1])).filter_map(|e| {
                let [p, q] = e.map(|v| f.mesh.positions[v as usize]);
                let (p, q) = if p[2] <= q[2] { (p, q) } else { (q, p) };
                if q[2] < low || p[2] > high { return None }
                let at = |z: f32| if q[2] - p[2] < 1e-7 { q[0] } else { p[0] + (q[0] - p[0]) * ((z - p[2]) / (q[2] - p[2])).clamp(0., 1.) };
                Some((at(low.max(p[2])) * SIGN[k]).max(at(high.min(q[2])) * SIGN[k]))
            }).fold(0f32, f32::max);
            let out = wide + 0.035 * size - top[0].abs();
            // Out by so much and a little ahead, as an arm at -80 hangs.
            (out / (long * 0.174)).clamp(-0.4, 3.).atan().to_degrees().max(12.)
        });
        let high = rest[legs[0][0]].t[2] + 0.115 * size;
        let trunk = |j: usize| names[j].starts_with("spine") || names[j] == "pelvis" || names[j].starts_with("thigh");
        let waist = [f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, p)| (p[2] - high).abs() < 0.02 * size && trunk(h[0].0 as usize)).map(|(_, p)| p[0].abs()).fold(0.05 * size, f32::max), high];
        Ok(Doll {
            beside, waist,
            pelvis: need("pelvis".into())?,
            spine: (0..names.len()).filter(|j| names[*j].strip_prefix("spine_").is_some_and(|n| n.len() == 2)).collect(),
            neck: ["neck_01", "neck_02", "head"].iter().filter_map(|n| find(n)).collect(),
            clav: SIDES.map(|s| find(&format!("clavicle{s}"))),
            size, slow: (size as f64).sqrt(),
            leg: far(legs[0][0], legs[0][1]) + far(legs[0][1], legs[0][2]),
            thigh: far(legs[0][0], legs[0][1]),
            arm: arms.iter().flatten().map(|a| far(a[0], a[1]) + far(a[1], a[2])).fold(0f32, f32::max).max(0.1 * size),
            half: rest[legs[0][0]].t[0].abs(),
            mid: lerp(rest[legs[0][0]].t, rest[legs[1][0]].t, 0.5),
            soles: [0, 1].map(|k| Sole::new(f, &rest, legs[k][2], toes[k])),
            legs, toes, arms, hands, two, rest, f,
        })
    }

    /// Where a foot stands of itself: beside the middle, under its hip.
    pub fn home(&self, k: usize) -> [f32; 2] { [self.half * 1.12 * SIGN[k], self.rest[self.legs[k][2]].t[1] - self.mid[1]] }

    pub fn armed(&self, k: usize) -> bool { self.hands[k].long.is_some_and(|l| l[0] > 0.25 * self.size) }
}

/// A turn that takes up to `blade` and ahead (-Y) as near to `edge` as it can.
pub fn aimed(blade: V3, edge: V3) -> Q {
    let b = unit(blade);
    let q = between([0., 0., 1.], b);
    let side = |v: V3| sub(v, mul(b, dot(v, b)));
    let (u, v) = (side(turn(q, [0., -1., 0.])), side(edge));
    if len(v) < 1e-3 { return q }
    let (u, v) = (unit(u), unit(v));
    norm(qmul(axis(b, dot(cross(u, v), b).atan2(dot(u, v))), q))
}

/// Everything of a body at one moment but its feet, in its own heading. Hips in lengths of its leg from
/// standing (left, back, up); degrees else.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Set {
    pub hips: [f32; 3],
    /// Leant forward, turned to its left, tipped to its left.
    pub pelvis: [f32; 3],
    /// The same of the chest, on top of the hips.
    pub chest: [f32; 3],
    /// Down, to its left, tilted to its left: from the way the body faces, whatever its back does.
    pub head: [f32; 3],
    /// Each shoulder up and forward.
    pub shoulder: [[f32; 2]; 2],
    /// Each hand from its shoulder: outward from ahead, up from level, how far out of the arm's length,
    /// and how far the elbow is swung out from hanging.
    pub arm: [[f32; 4]; 2],
    /// Each wrist bent to the palm, to the thumb, and the hand rolled palm down.
    pub wrist: [[f32; 3]; 2],
    /// What the hand holds points and cuts so, as a turn by [`aimed`], and how much of that there is.
    pub aim: [[f32; 5]; 2],
}

pub const EASY: Set = Set {
    hips: [0., 0., -0.012],
    pelvis: [0.; 3],
    chest: [2., 0., 0.],
    head: [2., 0., 0.],
    shoulder: [[0., 0.]; 2],
    arm: [[24., -80., 0.965, 6.], [24., -80., 0.965, 6.]],
    wrist: [[8., 0., 14.]; 2],
    aim: [[0., 0., 0., 1., 0.]; 2],
};

impl Set {
    pub fn aim(&mut self, k: usize, blade: V3, edge: V3) {
        // Told for the right hand: the left does the same mirrored.
        let m = |v: V3| [v[0] * -SIGN[k], v[1], v[2]];
        let q = aimed(m(blade), m(edge));
        self.aim[k] = [q[0], q[1], q[2], q[3], 1.];
    }

    pub fn mix(&self, o: &Set, x: f32) -> Set {
        fn m<const N: usize>(a: [f32; N], b: [f32; N], x: f32) -> [f32; N] { std::array::from_fn(|k| a[k] + (b[k] - a[k]) * x) }
        Set {
            hips: m(self.hips, o.hips, x), pelvis: m(self.pelvis, o.pelvis, x), chest: m(self.chest, o.chest, x), head: m(self.head, o.head, x),
            shoulder: [0, 1].map(|k| m(self.shoulder[k], o.shoulder[k], x)), arm: [0, 1].map(|k| m(self.arm[k], o.arm[k], x)), wrist: [0, 1].map(|k| m(self.wrist[k], o.wrist[k], x)),
            aim: [0, 1].map(|k| { let (a, b) = (self.aim[k], o.aim[k]); let q = if a[4] <= 0. { [b[0], b[1], b[2], b[3]] } else if b[4] <= 0. { [a[0], a[1], a[2], a[3]] } else { slerp([a[0], a[1], a[2], a[3]], [b[0], b[1], b[2], b[3]], x) }; [q[0], q[1], q[2], q[3], a[4] + (b[4] - a[4]) * x] }),
        }
    }

    /// Gathered the other way before it goes to `o`: the trunk, and the arms as they were.
    pub fn before(&self, o: &Set, x: f32) -> Set {
        let mut s = self.mix(o, -x);
        (s.arm, s.wrist, s.aim) = (self.arm, self.wrist, self.aim);
        s
    }

    /// The same done with the other side.
    pub fn mirrored(&self) -> Set {
        let mut o = *self;
        o.hips[0] *= -1.;
        for v in [&mut o.pelvis, &mut o.chest, &mut o.head] { v[1] *= -1.; v[2] *= -1. }
        o.shoulder.swap(0, 1);
        o.arm.swap(0, 1);
        o.wrist.swap(0, 1);
        o.aim.swap(0, 1);
        for a in &mut o.aim { a[1] *= -1.; a[2] *= -1. }
        o
    }
}

/// When each part of a body comes to a pose, in seconds from it: the hips first, the hands last.
#[derive(Clone, Copy, Debug)]
pub struct Lag {
    pub hips: f64,
    pub pelvis: f64,
    pub chest: f64,
    pub head: f64,
    pub shoulder: f64,
    pub arm: [f64; 2],
    pub wrist: [f64; 2],
}

pub const TOGETHER: Lag = Lag { hips: 0., pelvis: 0., chest: 0., head: 0., shoulder: 0., arm: [0.; 2], wrist: [0.; 2] };
/// Thrown: the hips first, then the chest, the hand last.
pub const WHIP: Lag = Lag { hips: -0.075, pelvis: -0.06, chest: -0.032, head: -0.02, shoulder: -0.02, arm: [0., 0.], wrist: [0.03, 0.012] };
/// As a body at its ease does it.
pub const EASILY: Lag = Lag { hips: -0.07, pelvis: -0.05, chest: 0., head: -0.03, shoulder: 0.03, arm: [0.05, 0.07], wrist: [0.12, 0.14] };

/// Which way it faces and where it stands.
#[derive(Clone, Copy, Debug)]
pub struct Base {
    pub at: V3,
    pub yaw: f32,
}

impl Base {
    pub fn q(&self) -> Q { axis([0., 0., 1.], self.yaw.to_radians()) }
    pub fn point(&self, p: V3) -> V3 { add(self.at, turn(self.q(), p)) }
    pub fn own(&self, p: V3) -> V3 { turn(inv(self.q()), sub(p, self.at)) }
}

/// Where a flat foot's ankle is over the ground, how high it is lifted, how far it is tipped, heel up above
/// zero, how much of that its toes go with, the way it points, and how far it hangs from its shin instead of
/// being turned so: a foot in the air. In the world.
pub type Foot = [f32; 7];

/// Everything over time.
#[derive(Clone, Default)]
pub struct Score {
    pub hips: Keys<3>,
    pub pelvis: Keys<3>,
    pub chest: Keys<3>,
    pub head: Keys<3>,
    pub yaw: Keys<1>,
    pub shoulder: [Keys<2>; 2],
    pub arm: [Keys<4>; 2],
    pub wrist: [Keys<3>; 2],
    pub foot: [Keys<7>; 2],
    /// A hand's own pose, and how much of it there is.
    pub fingers: [Keys<26>; 2],
    /// Whole turns forward about its left, as in a roll, on top of all: degrees, and how high its middle is then.
    pub tumble: Keys<1>,
}

fn put<const N: usize>(k: &mut Keys<N>, t: f64, v: [f32; N], e: Ease) {
    // In order, whatever comes late because of a lag: a key at another's time takes its place.
    let t = t.max(0.);
    while k.last().is_some_and(|l| l.0 > t - 1e-4) { k.pop(); }
    k.push((t, v, e));
}

impl Score {
    pub fn set(&mut self, t: f64, s: &Set, b: &Base, d: &Doll, lag: &Lag, e: Ease) {
        let l = d.leg;
        let s = &d.resolved(s);
        // How high they are is over what it stands on, wherever that is.
        let h = b.point([s.hips[0] * l, s.hips[1] * l, 0.]);
        put(&mut self.hips, t + lag.hips, [h[0], h[1], s.hips[2] * l], e);
        put(&mut self.pelvis, t + lag.pelvis, s.pelvis, e);
        put(&mut self.chest, t + lag.chest, s.chest, e);
        put(&mut self.head, t + lag.head, s.head, e);
        put(&mut self.yaw, t + lag.hips, [b.yaw], e);
        for k in 0..2 {
            put(&mut self.shoulder[k], t + lag.shoulder, s.shoulder[k], e);
            put(&mut self.arm[k], t + lag.arm[k], s.arm[k], e);
            put(&mut self.wrist[k], t + lag.wrist[k], s.wrist[k], e);
        }
    }

    pub fn finger(&mut self, k: usize, t: f64, d: &Digits, much: f32) {
        put(&mut self.fingers[k], t, std::array::from_fn(|i| if i == 25 { much } else { d[i / 5][i % 5] }), Ease::Smooth);
    }

    pub fn step(&mut self, k: usize, t: f64, v: Foot, e: Ease) { put(&mut self.foot[k], t, v, e) }

    pub fn foot_at(&self, k: usize, t: f64) -> Foot { along(&self.foot[k], t, None) }

    /// What it all is at a moment, in the body's own heading; its feet aside.
    pub fn at(&self, t: f64, d: &Doll) -> (Set, Base) {
        let g = |k: &Keys<3>| along(k, t, None);
        let hips = g(&self.hips);
        let s = Set { hips: [0., 0., hips[2] / d.leg], pelvis: g(&self.pelvis), chest: g(&self.chest), head: g(&self.head), shoulder: [0, 1].map(|k| along(&self.shoulder[k], t, None)), arm: [0, 1].map(|k| along(&self.arm[k], t, None)), wrist: [0, 1].map(|k| along(&self.wrist[k], t, None)) , ..EASY };
        (s, Base { at: [hips[0], hips[1], 0.], yaw: along(&self.yaw, t, None)[0] })
    }
}

fn x(a: V3, d: f32) -> Q { axis(a, d.to_radians()) }

/// The way of an arm told as outward and up.
pub fn way(k: usize, az: f32, el: f32) -> V3 {
    let ((sa, ca), (se, ce)) = (az.to_radians().sin_cos(), el.to_radians().sin_cos());
    [sa * ce * SIGN[k], -ca * ce, se]
}

/// The same from a way: outward, up.
pub fn told(k: usize, v: V3) -> [f32; 2] {
    let v = unit(v);
    [(v[0] * SIGN[k]).atan2(-v[1]).to_degrees(), v[2].clamp(-1., 1.).asin().to_degrees()]
}

impl Doll<'_> {
    /// The body from the hips up in a pose, and how far each hip's leg would be too short for its foot.
    pub fn pose(&self, s: &Set, b: &Base, feet: &[Foot; 2], tumble: f32) -> Vec<Trs> {
        let f = self.f;
        let s = &self.resolved(s);
        let mut o: Vec<Trs> = f.rest();
        let yaw = b.q();
        self.trunk(&mut o, s, b, tumble);
        self.stand(&mut o, &yaw, feet);
        // Rolling, it is tucked in: the chin on the chest whatever the world does.
        let tucked = (tumble.abs().min(360. - tumble.abs()).max(0.) / 60.).min(1.);
        let mut curled: Vec<Trs> = o.clone();
        if tucked > 0. { for &j in &self.neck { give(&self.rest, &mut curled, j, x([1., 0., 0.], s.head[0] / self.neck.len() as f32)) } }
        if tucked < 1. { self.look(&mut o, s, &yaw) }
        for &j in &self.neck { o[j] = o[j].mix(&curled[j], tucked) }
        for k in 0..2 { self.arm(&mut o, k, s, &if tumble != 0. { qmul(yaw, x([1., 0., 0.], tumble)) } else { yaw }) }
        o
    }

    /// All of a pose but its legs, over whatever carries it.
    pub fn over(&self, o: &mut [Trs], s: &Set, b: &Base) {
        self.trunk(o, s, b, 0.);
        self.look(o, s, &b.q());
        for k in 0..2 { self.arm(o, k, s, &b.q()) }
    }

    /// An arm told by its joints and not by where its hand is: the upper arm so far ahead of hanging and out from it,
    /// the elbow folded, the forearm turned in from straight ahead. `round`: how it is all turned.
    pub fn swung(&self, o: &mut [Trs], k: usize, [ahead, out, fold, in_]: [f32; 4], wrist: [f32; 3], round: &Q) {
        let Some(arm) = self.arms[k] else { return };
        let from = globals(&self.f.joints, o)[arm[0]].t;
        let q = qmul(*round, qmul(x([1., 0., 0.], -ahead), x([0., 1., 0.], -out * SIGN[k])));
        let upper = turn(q, [0., 0., -1.]);
        let fore = turn(qmul(q, qmul(x([0., 0., 1.], -in_ * SIGN[k]), x([1., 0., 0.], -fold.max(4.)))), [0., 0., -1.]);
        let (a, b) = (len(sub(self.rest[arm[1]].t, self.rest[arm[0]].t)), len(sub(self.rest[arm[2]].t, self.rest[arm[1]].t)));
        let hand = add(mul(upper, a), mul(fore, b));
        let line = unit(hand);
        let to = unit(sub(mul(upper, a), mul(line, a * dot(upper, line))));
        self.reach(o, k, add(from, hand), to, |ahead| self.wrist(k, ahead, to, wrist));
    }

    fn trunk(&self, o: &mut [Trs], s: &Set, b: &Base, tumble: f32) {
        let [lean, turned, tip] = s.pelvis;
        // Upright in high heels its weight is over the balls of its feet: the hips are further ahead and
        // tipped, and the loins hollow, so that the chest stays over them.
        let heels = self.f.heels() as f32 * (1. - lean.abs() / 30.).max(0.) * (1. - s.hips[2].abs() / 0.2).max(0.) * if tumble == 0. { 1. } else { 0. };
        let (lean, loins) = (lean + 2.5 * heels, s.chest[0] - 3.5 * heels);
        let q = qmul(b.q(), qmul(x([1., 0., 0.], tumble), qmul(x([0., 0., 1.], turned), qmul(x([0., 1., 0.], tip), x([1., 0., 0.], lean)))));
        let mid = add(b.point([s.hips[0] * self.leg, (s.hips[1] - 0.016 * heels) * self.leg, 0.]), [0., 0., self.mid[2] + s.hips[2] * self.leg]);
        self.borne(o, mid, q, [loins, s.chest[1], s.chest[2]], s.shoulder);
    }

    /// The trunk with the middle of its hips at a place and its pelvis turned so from rest, however that is.
    pub fn borne(&self, o: &mut [Trs], mid: V3, q: Q, chest: [f32; 3], shoulder: [[f32; 2]; 2]) {
        let f = self.f;
        // The hips are what is told: the pelvis's own joint is off them as at rest.
        let g = Trs { t: add(mid, turn(q, sub(self.rest[self.pelvis].t, self.mid))), r: norm(qmul(q, self.rest[self.pelvis].r)), s: [1.; 3] };
        let up = f.joints[self.pelvis].parent.map(|u| globals(&f.joints[..=u], &o[..=u])[u]);
        o[self.pelvis] = up.map_or(g, |u| g.from(&u));
        // The back shares it, the middle of it most; turns more in the chest, bends more in the loins.
        let n = self.spine.len();
        let share = |i: usize, low: f32| -> f32 { if n < 2 { return 1. } let u = i as f32 / (n - 1) as f32; let w = |u: f32| 0.7 + low * (1. - u) + (1. - low) * u + 0.8 * (u * (1. - u)); w(u) / (0..n).map(|i| w(i as f32 / (n - 1) as f32)).sum::<f32>() };
        for (i, &j) in self.spine.iter().enumerate() {
            let (bend_, turn_) = (share(i, 0.8), share(i, 0.15));
            give(&self.rest, o, j, qmul(x([0., 0., 1.], chest[1] * turn_), qmul(x([0., 1., 0.], chest[2] * bend_), x([1., 0., 0.], chest[0] * bend_))));
        }
        for k in 0..2 {
            if let Some(c) = self.clav[k] {
                give(&self.rest, o, c, qmul(x([0., 1., 0.], -shoulder[k][0] * SIGN[k]), x([0., 0., 1.], -shoulder[k][1] * SIGN[k])));
            }
        }
    }

    /// The head held to where it looks, the neck taking its share.
    fn look(&self, o: &mut [Trs], s: &Set, yaw: &Q) {
        self.gaze(o, norm(qmul(*yaw, qmul(x([0., 0., 1.], s.head[1]), qmul(x([0., 1., 0.], s.head[2]), x([1., 0., 0.], s.head[0]))))));
    }

    /// The head turned so from rest, as far as a neck goes.
    pub fn gaze(&self, o: &mut [Trs], want: Q) {
        let Some(&head) = self.neck.last() else { return };
        let g = globals(&self.f.joints, o);
        let up = self.f.joints[self.neck[0]].parent.map_or(STILL, |p| norm(qmul(g[p].r, inv(self.rest[p].r))));
        let mut d = norm(qmul(inv(up), want));
        // No neck goes further than this.
        let far = super::super::math::degrees(d);
        if far > 78. { d = slerp(STILL, d, 78. / far) }
        let n = self.neck.len();
        let mut done = 0f32;
        for (i, &j) in self.neck.iter().enumerate() {
            let to = if j == head { 1. } else { 0.42 * (i + 1) as f32 / (n - 1) as f32 };
            let r = norm(qmul(up, slerp(STILL, d, to)));
            done = done.max(to);
            turned_to(self.f, o, j, qmul(r, self.rest[j].r), 1.);
        }
    }

    pub fn arm(&self, o: &mut [Trs], k: usize, s: &Set, yaw: &Q) {
        let Some(arm) = self.arms[k] else { return };
        let [az, el, reach, elbow] = s.arm[k];
        let d = turn(*yaw, way(k, az, el));
        let g = globals(&self.f.joints, o);
        let from = g[arm[0]].t;
        let long = len(sub(self.rest[arm[1]].t, self.rest[arm[0]].t)) + len(sub(self.rest[arm[2]].t, self.rest[arm[1]].t));
        let to = add(from, mul(d, long * reach.clamp(0.2, 0.995)));
        let out = self.pole(k, d, elbow, yaw);
        self.reach(o, k, to, out, |ahead| self.wrist(k, ahead, out, s.wrist[k]));
    }

    /// The way an elbow goes for an arm that points so, before it is swung: carried round with the arm from
    /// where it is with the arm down ahead, so it never leaps but where no arm goes, up behind the back.
    pub fn pole(&self, k: usize, d: V3, elbow: f32, yaw: &Q) -> V3 {
        let own = turn(inv(*yaw), d);
        let d0 = unit([0.22 * SIGN[k], -0.58, -0.78]);
        let e0 = { let e: V3 = [0.24 * SIGN[k], 0.72, -0.60]; unit(sub(e, mul(d0, dot(e, d0)))) };
        let e = turn(between(d0, own), e0);
        // Raised, it opens out to the side.
        let up = { let u = ((own[2] + 0.1) / 0.9).clamp(0., 1.); u * u * (3. - 2. * u) };
        turn(*yaw, turn(axis(own, ((elbow + 34. * up) * SIGN[k]).to_radians()), e))
    }

    /// A hand brought to a place, its elbow out that way, and turned from how it is at rest as `q` says of
    /// the way the forearm then goes.
    pub fn reach(&self, o: &mut [Trs], k: usize, to: V3, out: V3, q: impl FnOnce(V3) -> Q) { self.reach_by(o, k, to, [out; 2], q) }

    /// The same with the way out of the elbow told as the upper arm has it and as the forearm does, which goes round
    /// with it: of an arm folded past a right angle the first is behind the forearm.
    pub fn reach_by(&self, o: &mut [Trs], k: usize, to: V3, [out, fore]: [V3; 2], q: impl FnOnce(V3) -> Q) {
        let Some(arm) = self.arms[k] else { return };
        let f = self.f;
        let from = globals(&f.joints, o)[arm[0]].t;
        // The upper arm first hangs from its own shoulder as the chest has it, so its roll goes with that.
        bend(f, o, arm, to, Some(add(from, mul(out, 10. * self.size))), 1., 0.);
        // The upper arm rolled so the elbow's own hinge is across the arm: the least turn may leave it twisted.
        self.hinge(o, k, [out, fore]);
        let g = globals(&f.joints, o);
        let ahead = unit(sub(g[arm[2]].t, g[arm[1]].t));
        let q = q(ahead);
        // Half of a forearm's roll is in the forearm.
        let easy = norm(qmul(g[arm[1]].r, inv(self.rest[arm[1]].r)));
        let r = norm(qmul(inv(easy), q));
        let line = unit(sub(self.rest[arm[2]].t, self.rest[arm[1]].t));
        let t = 2. * dot([r[0], r[1], r[2]], line).atan2(r[3]);
        let t = (t + std::f32::consts::PI).rem_euclid(std::f32::consts::TAU) - std::f32::consts::PI;
        turned_to(f, o, arm[1], norm(qmul(axis(ahead, t * 0.5), g[arm[1]].r)), 1.);
        turned_to(f, o, arm[2], norm(qmul(q, self.rest[arm[2]].r)), 1.);
    }

    /// The upper arm and forearm rolled about their own lines so that the elbow bends as an elbow does.
    fn hinge(&self, o: &mut [Trs], k: usize, outs: [V3; 2]) {
        let Some(arm) = self.arms[k] else { return };
        let f = self.f;
        let g = globals(&f.joints, o);
        let (a, b, c) = (g[arm[0]].t, g[arm[1]].t, g[arm[2]].t);
        let (ra, rb, rc) = (self.rest[arm[0]].t, self.rest[arm[1]].t, self.rest[arm[2]].t);
        // At rest the thumb is ahead of the arm and the elbow behind it.
        let thumb = self.hands[k].thumb;
        for ((j, from, to, r0, r1), out) in [(arm[0], a, b, ra, rb), (arm[1], b, c, rb, rc)].into_iter().zip(outs) {
            let (now, was) = (unit(sub(to, from)), unit(sub(r1, r0)));
            let q = between(was, now);
            let flat = |v: V3, n: V3| unit(sub(v, mul(n, dot(v, n))));
            let (u, v) = (turn(q, flat(thumb, was)), flat(mul(out, -1.), now));
            let roll = dot(cross(u, v), now).atan2(dot(u, v));
            turned_to(f, o, j, norm(qmul(qmul(axis(now, roll), q), self.rest[j].r)), 1.);
        }
    }

    /// How the hand is, as a turn of how it is at rest: on from the forearm, bent and rolled as told.
    pub fn wrist(&self, k: usize, ahead: V3, out: V3, [flex, dev, roll]: [f32; 3]) -> Q {
        self.bent(k, &self.easy(k, ahead, out), flex, dev, roll)
    }

    /// About the hand's own axes at rest; the same on both sides.
    fn bent(&self, k: usize, easy: &Q, flex: f32, dev: f32, roll: f32) -> Q {
        let (h, m) = (&self.hands[k], SIGN[k]);
        norm(qmul(*easy, qmul(x(h.ahead, -roll * m), qmul(x(h.palm, dev * m), x(h.thumb, -flex * m)))))
    }

    pub fn easy(&self, k: usize, ahead: V3, out: V3) -> Q {
        let h = &self.hands[k];
        let q = between(h.ahead, ahead);
        let flat = |v: V3| unit(sub(v, mul(ahead, dot(v, ahead))));
        let (u, v) = (flat(turn(q, h.thumb)), flat(mul(out, -1.)));
        norm(qmul(axis(ahead, dot(cross(u, v), ahead).atan2(dot(u, v))), q))
    }

    /// Which way a forearm goes and its elbow points, in the body's own heading.
    fn forearm(&self, k: usize, arm: [f32; 4]) -> Option<(V3, V3)> {
        let a = self.arms[k]?;
        let [az, el, reach, elbow] = arm;
        let d = way(k, az, el);
        let (la, lb) = (len(sub(self.rest[a[1]].t, self.rest[a[0]].t)), len(sub(self.rest[a[2]].t, self.rest[a[1]].t)));
        let far = (la + lb) * reach.clamp(0.2, 0.995);
        let along_ = (la * la - lb * lb + far * far) / (2. * far);
        let out = self.pole(k, d, elbow, &STILL);
        let joint = add(mul(d, along_), mul(out, (la * la - along_ * along_).max(0.).sqrt()));
        Some((unit(sub(mul(d, far), joint)), out))
    }

    /// How a wrist is best bent, and the elbow swung, for what the hand holds to point as told: no further
    /// than either goes, the way it points before the way it cuts. With how far off that stays, in degrees.
    /// `like`: how the wrist is rolled just before or after, not to go far from in a moment.
    pub fn fit(&self, k: usize, s: &Set, swing: bool, like: Option<f32>) -> Option<([f32; 3], f32, f32)> {
        if s.aim[k][4] <= 0. { return None }
        let h = &self.hands[k];
        let q = { let a = s.aim[k]; norm([a[0], a[1], a[2], a[3]]) };
        let (blade, edge) = (turn(q, [0., 0., 1.]), turn(q, [0., -1., 0.]));
        let told = s.arm[k][3];
        // Of the elbow, then bent, leant and rolled.
        const LO: [f32; 4] = [-25., -58., -44., -95.];
        const HI: [f32; 4] = [112., 62., 26., 100.];
        let cost = |v: [f32; 4]| -> f32 {
            let Some((ahead, out)) = self.forearm(k, [s.arm[k][0], s.arm[k][1], s.arm[k][2], v[0]]) else { return 0. };
            let q = self.bent(k, &self.easy(k, ahead, out), v[1], v[2], v[3]);
            let off = |a: V3, b: V3| dot(a, b).clamp(-1., 1.).acos().to_degrees();
            let (b, e) = (off(turn(q, h.blade), blade), off(turn(q, h.edge), edge));
            b + 0.34 * e + 0.05 * v[1].abs() + 0.05 * v[2].abs() + 0.03 * v[3].abs() + 0.10 * (v[0] - told).abs() + like.map_or(0., |r| 0.5 * ((v[3] - r).abs() - 70.).max(0.))
        };
        let mut best = ([told, 0., 0., 0.], f32::MAX);
        let elbows: &[f32] = if swing { &[0., 40., 80.] } else { &[f32::NAN] };
        for e in elbows { for roll in [-70., 0., 70.] { for flex in [-30f32, 30.] {
            let mut v = [if e.is_nan() { told } else { *e }, flex, 0., roll];
            let mut c = cost(v);
            let mut step = 32f32;
            while step > 0.7 {
                let mut went = false;
                for i in usize::from(!swing)..4 { for way in [step, -step] {
                    let mut w = v;
                    w[i] = (w[i] + way).clamp(LO[i], HI[i]);
                    let x = cost(w);
                    if x < c - 1e-3 { (v, c, went) = (w, x, true) }
                } }
                if !went { step *= 0.5 }
            }
            if c < best.1 { best = (v, c) }
        } } }
        let v = best.0;
        let (ahead, out) = self.forearm(k, [s.arm[k][0], s.arm[k][1], s.arm[k][2], v[0]])?;
        let got = turn(self.bent(k, &self.easy(k, ahead, out), v[1], v[2], v[3]), h.blade);
        Some(([v[1], v[2], v[3]], v[0], dot(got, blade).clamp(-1., 1.).acos().to_degrees()))
    }

    /// What it is to point said as how its wrists are: between two such poses a blade then goes as arm and
    /// wrist carry it, and never through what no wrist does.
    pub fn resolved(&self, s: &Set) -> Set {
        let mut o = *s;
        for k in 0..2 { self.point(k, &mut o, false, None) }
        o
    }

    /// The same for one arm, its elbow swung to where the wrist has it easiest.
    pub fn ease(&self, k: usize, s: &mut Set) { self.point(k, s, true, None) }

    /// The same, its wrist rolled not far from how it is in a pose just before or after.
    pub fn ease_like(&self, k: usize, s: &mut Set, like: &Set) { self.point(k, s, true, Some(like.wrist[k][2])) }

    fn point(&self, k: usize, s: &mut Set, swing: bool, like: Option<f32>) {
        if let Some((w, elbow, _)) = self.fit(k, s, swing, like) {
            let much = s.aim[k][4].clamp(0., 1.);
            s.wrist[k] = std::array::from_fn(|i| s.wrist[k][i] + (w[i] - s.wrist[k][i]) * much);
            s.arm[k][3] = elbow;
        }
        s.aim[k][4] = 0.;
    }

    /// The arm that holds a thing for two hands brought before the body, for the other to reach it: a clip
    /// that knows nothing of it swings it at its side.
    pub fn carry(&self, pose: &mut [Trs]) {
        let Some(k) = self.two else { return };
        let g = globals(&self.f.joints, pose);
        let top = self.spine.last().copied().unwrap_or(self.pelvis);
        let yaw = super::super::whole::yaw_of(norm(qmul(g[top].r, inv(self.rest[top].r))));
        let s = super::stance::of("relaxed", self, "").set;
        let s = if k == 0 { s.mirrored() } else { s };
        self.arm(pose, k, &s, &yaw);
    }

    /// The legs to where the feet are.
    fn stand(&self, o: &mut [Trs], yaw: &Q, feet: &[Foot; 2]) {
        let f = self.f;
        for (k, leg) in self.legs.iter().enumerate() {
            let (ankle, q, toe) = self.foot(k, &feet[k]);
            let g = globals(&f.joints, o);
            let hip = g[leg[0]].t;
            let d = unit(sub(ankle, hip));
            // The knee goes where the foot points, and a little where the hips do.
            let hips = norm(qmul(g[self.pelvis].r, inv(self.rest[self.pelvis].r)));
            let to = turn(axis([0., 0., 1.], feet[k][5].to_radians()), [1., 0., 0.]);
            let left = unit(add(mul(to, 0.65), mul(turn(hips, [1., 0., 0.]), 0.35)));
            let _ = yaw;
            let mut fore = cross(d, left);
            if len(fore) < 0.05 { fore = turn(hips, [0., -1., 0.]) }
            let pole = add(hip, mul(add(unit(fore), mul(left, 0.10 * SIGN[k])), 20. * self.size));
            let (a, b) = (self.thigh, self.leg - self.thigh);
            let far = len(sub(ankle, hip)).clamp((a - b).abs() + 1e-3, (a + b) * 0.9995);
            let x_ = (a * a - b * b + far * far) / (2. * far);
            let side = unit(sub(sub(pole, hip), mul(d, dot(sub(pole, hip), d))));
            let knee = add(hip, add(mul(d, x_), mul(side, (a * a - x_ * x_).max(0.).sqrt())));
            // Turned about its left first, as hip and knee turn: then the least turn has no roll to add.
            let base = axis([0., 0., 1.], left[1].atan2(left[0]));
            for (j, way) in [(leg[0], sub(knee, hip)), (leg[1], sub(ankle, knee))] {
                let w = turn(inv(base), way);
                turned_to(f, o, j, qmul(qmul(base, axis([1., 0., 0.], w[1].atan2(-w[2]))), self.rest[j].r), 1.);
            }
            bend(f, o, *leg, ankle, Some(pole), 1., 0.);
            let loose = feet[k][6].clamp(0., 1.);
            let shin = globals(&f.joints, o)[leg[1]].r;
            let hung = norm(qmul(qmul(shin, inv(self.rest[leg[1]].r)), x([1., 0., 0.], self.soles[k].worn(feet[k][3] as f64) as f32)));
            turned_to(f, o, leg[2], qmul(slerp(q, hung, loose), self.rest[leg[2]].r), 1.);
            if let Some(j) = self.toes[k] { turned_to(f, o, j, qmul(slerp(toe, hung, loose), self.rest[j].r), 1.) }
        }
    }

    /// Where a foot's ankle is, and how the foot and its toes are turned.
    pub fn foot(&self, k: usize, v: &Foot) -> (V3, Q, Q) {
        let [px, py, up, tip, with, yaw, _] = *v;
        let tip = self.soles[k].worn(tip as f64) as f32;
        let q = axis([0., 0., 1.], yaw.to_radians());
        let [back, high] = self.soles[k].roll(tip as f64);
        let high = high.max(self.soles[k].clear(tip as f64, with as f64));
        let at = add([px, py, 0.], turn(q, [0., back, 0.]));
        ([at[0], at[1], high + up], norm(qmul(q, x([1., 0., 0.], tip))), norm(qmul(q, x([1., 0., 0.], if tip > 0. { tip * with } else { tip }))))
    }

    /// How far down the hips must come for both feet that stand to be in reach.
    pub fn short(&self, s: &Set, b: &Base, feet: &[Foot; 2], rise: [f32; 2]) -> f32 {
        let mut o = self.f.rest();
        self.trunk(&mut o, s, b, 0.);
        let g = globals(&self.f.joints, &o);
        // A foot in the air is not stood on.
        (0..2).filter(|k| feet[*k][2] < 0.015 * self.size && feet[*k][6] < 0.5).map(|k| {
            let (mut a, ..) = self.foot(k, &feet[k]);
            a[2] += rise[k];
            let hip = g[self.legs[k][0]].t;
            let far = self.leg * 0.992;
            let flat = (hip[0] - a[0]).hypot(hip[1] - a[1]);
            if flat >= far { return hip[2] - a[2] }
            hip[2] - a[2] - (far * far - flat * flat).sqrt()
        }).fold(0f32, f32::max)
    }

    pub fn long(&self, k: usize) -> f32 {
        self.arms[k].map_or(self.arm, |a| len(sub(self.rest[a[1]].t, self.rest[a[0]].t)) + len(sub(self.rest[a[2]].t, self.rest[a[1]].t)))
    }

    /// A foot in the air with its ankle at a point.
    pub fn air(&self, k: usize, ankle: V3, tip: f32, yaw: f32, loose: f32) -> Foot {
        let worn = self.soles[k].worn(tip as f64);
        let back = turn(axis([0., 0., 1.], yaw.to_radians()), [0., self.soles[k].roll(worn)[0], 0.]);
        let high = self.soles[k].roll(worn)[1].max(self.soles[k].clear(worn, 1.));
        // One that hangs from its shin has no sole to be clear of the ground by.
        [ankle[0] - back[0], ankle[1] - back[1], if loose > 0.6 { ankle[2] - high } else { (ankle[2] - high).max(0.) }, tip, 1., yaw, loose]
    }

    /// Where a shoulder is in a pose.
    pub fn shoulder(&self, k: usize, s: &Set, b: &Base) -> V3 {
        let mut o = self.f.rest();
        self.trunk(&mut o, s, b, 0.);
        self.arms[k].map_or(b.at, |a| globals(&self.f.joints, &o)[a[0]].t)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_wrist_bends_as_told_and_finds_the_way_it_is_asked_to_point() {
        let e = crate::engine::Engine::default();
        let r = e.recipe("t.star", "f = Figure(\"A\")\nf.human(tris=8000)\nf.done()\n").unwrap();
        let f = (*e.figures(None, &r, &[]).unwrap()[0].figure).clone();
        let d = Doll::new(&f).unwrap();
        for k in 0..2 {
            for v in [[30., 0., 0.], [0., 15., 0.], [0., 0., 50.], [20., -20., -40.], [-35., 12., 70.]] {
                let mut s = EASY;
                s.arm[k] = [10., -10., 0.8, 10.];
                s.wrist[k] = v;
                let p = d.pose(&s, &Base { at: [0.; 3], yaw: 0. }, &[[0.1, 0., 0., 0., 0., 0., 0.], [-0.1, 0., 0., 0., 0., 0., 0.]], 0.);
                let g = globals(&f.joints, &p);
                let j = d.arms[k].unwrap()[2];
                let q = norm(qmul(g[j].r, inv(d.rest[j].r)));
                let mut asked = s;
                asked.aim[k] = { let q = norm(qmul(q, aimed(d.hands[k].blade, d.hands[k].edge))); [q[0], q[1], q[2], q[3], 1.] };
                let (_, _, off) = d.fit(k, &asked, false, None).unwrap();
                assert!(off < 3., "{k}: {v:?} missed by {off}");
                // To the palm above zero.
                let bent = turn(q, d.hands[k].ahead);
                let straight = { let mut s = s; s.wrist[k] = [0., 0., v[2]]; let g = globals(&f.joints, &d.pose(&s, &Base { at: [0.; 3], yaw: 0. }, &[[0.; 7]; 2], 0.)); let q = norm(qmul(g[j].r, inv(d.rest[j].r))); (turn(q, d.hands[k].ahead), turn(q, d.hands[k].palm), turn(q, d.hands[k].thumb)) };
                if v[0] != 0. { assert!((dot(sub(bent, straight.0), straight.1) > 0.) == (v[0] > 0.), "{k}: {v:?} bends to the palm") }
                if v[1] != 0. { assert!((dot(sub(bent, straight.0), straight.2) > 0.) == (v[1] > 0.), "{k}: {v:?} leans to the thumb") }
            }
        }
    }
}
