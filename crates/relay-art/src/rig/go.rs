//! Down on a knee or both, onto a seat or the floor, on hands and knees, flat, and up again:
//! `go()`. A move is written as where the hips, the back, the feet and the hands go and when,
//! sized by the body's own bones, the weight put over what carries it before anything leaves the
//! floor. What rests and when is then known, and [`super::touch`] puts the skin there to the
//! millimetre. A large body takes its time as a longer pendulum does.

use super::act::{along, bend, turned_to};
use super::feet::Sole;
use super::math::{axis, between, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::moved::plain;
use super::parts::{self, Kind, Part};
use super::settle::Joints;
use super::touch::{self, Stay, Touch};
use super::{globals, locals, Clip, Figure};
use crate::recipe::Ease;
mod belly;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use serde_json::json;

/// What a recipe asks: where to, and how.
#[derive(Debug, Clone, PartialEq, serde::Serialize)]
pub struct Go {
    pub to: To,
    /// How long it takes; as long as suits its size when left out.
    pub seconds: Option<f64>,
    /// How long it then stays there, breathing.
    pub hold: f64,
    /// The knee that goes down first and comes up last, and so the foot that stays behind: 0 left, 1 right.
    pub knee: usize,
    /// The hands help: on a thigh, a knee, the floor. Else they hang.
    pub hands: bool,
    /// How high a seat is; found under the body when left out.
    pub on: Option<f64>,
    /// Metres a second, for a crawl.
    pub speed: f64,
    pub cycles: u32,
    /// The clip whose first pose it begins from.
    pub start: String,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Serialize)]
pub enum To {
    Stand,
    /// On one knee.
    Knee,
    /// On both.
    Kneel,
    /// Back on its heels.
    Heels,
    Sit,
    /// On hands and knees.
    Fours,
    Crawl,
    /// Flat on its belly along the floor.
    Belly,
    /// On its front, and on its back.
    Lie,
    Back,
}

/// Where a body is between two moves.
#[derive(Debug, Clone, Copy, PartialEq)]
enum At {
    Stand,
    Knee,
    Kneel,
    Heels,
    Fours,
    Front,
    Sit,
    Floor,
    Back,
}

impl At {
    /// What it can go to at once.
    fn next(self) -> &'static [At] {
        match self {
            At::Stand => &[At::Knee, At::Sit, At::Floor],
            At::Knee => &[At::Kneel, At::Stand],
            At::Kneel => &[At::Heels, At::Knee, At::Fours],
            At::Heels => &[At::Kneel],
            At::Fours => &[At::Kneel, At::Front],
            At::Front => &[At::Fours],
            At::Sit => &[At::Stand],
            At::Floor => &[At::Back, At::Stand],
            At::Back => &[At::Floor],
        }
    }
}

/// What of a body its moves are sized by.
struct Size {
    /// Against a person's, and how much slower that makes it.
    whole: f32,
    slow: f64,
    thigh: f32,
    shin: f32,
    ankle: f32,
    /// How thick the knee, the seat and the front of the hips are from their joints to the skin.
    knee: f32,
    seat: f32,
    front: f32,
    /// From the hips up to the shoulders, a shoulder's half width, and an arm.
    trunk: f32,
    wide: f32,
    arm: f32,
    palm: f32,
    /// How thick a thigh is over its bone, by the hip and by the knee.
    lap: [f32; 2],
    /// The hips' joints: half their width, and how high they are as it stands.
    half: f32,
    high: f32,
    /// How much one leg weighs on its own side: its share of the body's weight, so far out as it hangs.
    pull: f32,
    soles: [Sole; 2],
    /// How high its heels are ([`Figure::heels`]).
    heels: f32,
    /// How far a foot that is up on bent toes is tipped.
    tucked: f32,
}

impl Size {
    /// Where the ankle of a foot is, back and up, that would be tipped so without its shoe.
    fn rolled(&self, k: usize, tip: f32) -> [f32; 2] { self.soles[k].roll(self.soles[k].worn(tip as f64)) }

    /// How high the ankle of a foot laid back on its instep is: in a high heel the toe of the shoe is under it.
    fn instep(&self, k: usize) -> f32 {
        let own = 0.055 * self.whole;
        if self.soles[k].pitch() == 0. { own } else { own.max(self.soles[k].clear(self.soles[k].worn(150.), 1.)) }
    }
}

struct Body<'a> {
    f: &'a Figure,
    rest: Vec<Trs>,
    size: Size,
    pelvis: usize,
    spine: Vec<usize>,
    neck: Vec<usize>,
    legs: [[usize; 3]; 2],
    toes: [Option<usize>; 2],
    arms: Vec<[usize; 3]>,
}

const SIDES: [&str; 2] = ["_l", "_r"];

impl<'a> Body<'a> {
    fn new(f: &'a Figure, parts: &[Part]) -> Result<Body<'a>, String> {
        let rest = globals(&f.joints, &f.rest());
        let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
        let find = |n: &str| names.iter().position(|x| x == n);
        let need = |n: &str| find(n).ok_or_else(|| format!("go() needs a body with a {n}"));
        let leg = |s: &str| -> Result<[usize; 3], String> { Ok([need(&format!("thigh{s}"))?, need(&format!("calf{s}"))?, need(&format!("foot{s}"))?]) };
        let legs = [leg("_l")?, leg("_r")?];
        let arms: Vec<[usize; 3]> = SIDES.iter().filter_map(|s| Some([find(&format!("upperarm{s}"))?, find(&format!("lowerarm{s}"))?, find(&format!("hand{s}"))?])).collect();
        let far = |a: usize, b: usize| len(sub(rest[a].t, rest[b].t));
        let whole = super::motion::size_of(f, &rest);
        let toes = legs.map(|l| (0..names.len()).find(|&k| f.joints[k].parent == Some(l[2]) && rest[k].t[2] < rest[l[2]].t[2]));
        let hip = lerp(rest[legs[0][0]].t, rest[legs[1][0]].t, 0.5);
        // How far the skin of a part goes from a joint one way, but for its last few points.
        let skin = |name: &str, from: V3, way: V3, near: f32, or: f32| -> f32 {
            let mut d: Vec<f32> = parts.iter().filter(|p| p.name.starts_with(name)).flat_map(|p| &p.all).map(|(p, _)| sub(*p, from)).filter(|d| (d[2]).abs() < near * whole).map(|d| dot(d, way)).collect();
            d.sort_unstable_by(f32::total_cmp);
            d.get(d.len().saturating_sub(1) * 97 / 100).copied().unwrap_or(or * whole).clamp(0.01 * whole, 0.3 * whole)
        };
        let shoulder = arms.iter().map(|a| rest[a[0]].t).fold([0.; 3], add);
        let shoulder = if arms.is_empty() { add(hip, [0., 0., 0.5 * whole]) } else { mul(shoulder, 1. / arms.len() as f32) };
        let palm = arms.first().and_then(|a| Some((a[2], super::parts::palm(f, &rest, a[2])?))).map_or(0.03 * whole, |(h, n)| {
            let mut d: Vec<f32> = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(s, _)| s[0].0 as usize == h).map(|(_, p)| dot(sub(*p, rest[h].t), n)).collect();
            d.sort_unstable_by(f32::total_cmp);
            d.get(d.len() * 9 / 10).copied().unwrap_or(0.03 * whole).clamp(0.01 * whole, 0.06 * whole)
        });
        let mut over: [Vec<f32>; 2] = Default::default();
        for (s, p) in f.skin.iter().zip(f.mesh.positions.iter()).filter(|(s, _)| names[s[0].0 as usize].starts_with("thigh") && names[s[0].0 as usize].ends_with("_l")) {
            let (a, b) = (rest[legs[0][0]].t, rest[legs[0][1]].t);
            let (_, t) = super::check::to_segment(*p, a, b);
            let d = sub(*p, lerp(a, b, t));
            if (0.25..0.95).contains(&t) && s[0].1 > 0.4 && d[1] < 0. { over[usize::from(t > 0.6)].push(-d[1]) }
        }
        let lap = over.map(|mut d| { d.sort_unstable_by(f32::total_cmp); d.get(d.len() * 9 / 10).copied().unwrap_or(0.07 * whole).min(0.2 * whole) });
        // Whether there are lames over the balls of its feet.
        let plated = f.slides.iter().any(|s| legs.iter().zip(&toes).any(|(l, t)| Some(s.of[1]) == *t && s.of[0] == l[2]));
        let size = Size {
            whole,
            slow: (whole as f64).sqrt(),
            thigh: far(legs[0][0], legs[0][1]),
            shin: far(legs[0][1], legs[0][2]),
            ankle: rest[legs[0][2]].t[2],
            knee: skin("knee", rest[legs[0][1]].t, [0., -1., 0.], 0.05, 0.05),
            seat: skin("seat", hip, [0., 1., 0.], 0.12, 0.11),
            front: skin("seat", hip, [0., -1., 0.], 0.12, 0.1),
            trunk: len(sub(shoulder, hip)),
            wide: arms.first().map_or(0.18 * whole, |a| rest[a[0]].t[0].abs()),
            arm: arms.first().map_or(0.5 * whole, |a| far(a[0], a[1]) + far(a[1], a[2])),
            palm, lap,
            half: rest[legs[0][0]].t[0].abs(),
            high: hip[2],
            pull: super::sense::weight_of(f, &rest, legs[0][0]) * rest[legs[0][0]].t[0].abs() / whole,
            heels: f.heels() as f32,
            tucked: if plated { PLATED } else { TUCKED },
            soles: [0, 1].map(|k| Sole::new(f, &rest, legs[k][2], toes[k])),
        };
        let spine = (0..names.len()).filter(|j| names[*j].strip_prefix("spine_").is_some_and(|n| n.len() == 2)).collect();
        let neck = ["neck_01", "head"].iter().filter_map(|n| find(n)).collect();
        Ok(Body { f, pelvis: need("pelvis")?, spine, neck, legs, toes, arms, size, rest })
    }
}

type Keys<const N: usize> = Vec<(f64, [f32; N], Ease)>;

/// How a foot is held: where its ankle is, how far it is tipped, heel up above zero, and its toes.
type Foot = [f32; 5];

/// Where everything goes, and what rests when. The body faces -Y from where it began.
struct Plan<'a> {
    b: &'a Size,
    now: f64,
    at: At,
    hips: Keys<3>,
    /// Hips leant forward, turned and tipped to its left, the back bent forward besides and wrung to its left; degrees.
    trunk: Keys<5>,
    /// How far down it looks, and to its left.
    look: Keys<2>,
    feet: [Keys<5>; 2],
    /// A place, how much the hand is there, how much on its own thigh and how far along that, and how
    /// much it is laid down flat there.
    hands: [Keys<7>; 2],
    /// How far out along the floor each knee is drawn, and how much it crawls on its belly: its elbows out and down.
    out: [Keys<1>; 2],
    belly: Keys<1>,
    /// What rests, from when, until when.
    rests: Vec<(String, f64, f64)>,
    open: Vec<(String, f64)>,
    /// Where each foot stands flat, and each knee's joint is as it kneels.
    spot: [[f32; 2]; 2],
    knee: [V3; 2],
    /// The knee that goes down first.
    down: usize,
    /// How much farther ahead a foot stands while it sits than it will to get up.
    fore: [f32; 2],
    /// How high the seat is, how far to either side of its hips it goes on, and how much farther back than its feet are
    /// they have to be to sit in the middle of it.
    seat: f32,
    wide: [f32; 2],
    shift: f32,
    help: bool,
}

const STOP: Ease = Ease::Stop;
const ON: Ease = Ease::Smooth;

impl Plan<'_> {
    fn hip(&mut self, t: f64, p: [f32; 3]) { self.hips.push((t, p, ON)) }
    fn lean(&mut self, t: f64, hips: f32, tip: f32, back: f32) { self.trunk.push((t, [hips, 0., tip, back, 0.], ON)) }
    /// The same with the back wrung to its left besides.
    fn wring(&mut self, t: f64, hips: f32, tip: f32, back: f32, wrung: f32) { self.trunk.push((t, [hips, 0., tip, back, wrung], ON)) }
    fn see(&mut self, t: f64, down: f32) { self.look.push((t, [down, 0.], ON)) }
    fn glance(&mut self, t: f64, down: f32, left: f32) { self.look.push((t, [down, left], ON)) }
    fn foot(&mut self, k: usize, t: f64, v: Foot) { self.feet[k].push((t, v, ON)) }
    /// A hand on a thigh, `along` of the way from hip to knee.
    fn thigh(&mut self, k: usize, t: f64, much: f32, along: f32) { let p = self.last(k); self.hands[k].push((t, [p[0], p[1], p[2], 0., much, along, p[6]], ON)) }
    fn hang(&mut self, k: usize, t: f64) { let p = self.last(k); self.hands[k].push((t, [p[0], p[1], p[2], 0., 0., p[5], p[6]], ON)) }
    fn hand(&mut self, k: usize, t: f64, p: V3) { self.hands[k].push((t, [p[0], p[1], p[2], 1., 0., self.last(k)[5], 1.], ON)) }
    /// A hand on its way, held as its arm brings it.
    fn wave(&mut self, k: usize, t: f64, p: V3) { self.hands[k].push((t, [p[0], p[1], p[2], 1., 0., self.last(k)[5], 0.], ON)) }
    fn last(&self, k: usize) -> [f32; 7] { self.hands[k].last().map_or([0.; 7], |h| h.1) }
    fn put(&mut self, part: &str, k: usize, t: f64) { self.rest(&format!("{part}{}", SIDES[k]), t) }
    fn free(&mut self, part: &str, k: usize, t: f64) { self.lift(&format!("{part}{}", SIDES[k]), t) }
    fn rest(&mut self, part: &str, t: f64) { if !self.open.iter().any(|o| o.0 == part) { self.open.push((part.into(), t)) } }
    fn lift(&mut self, part: &str, t: f64) {
        if let Some(i) = self.open.iter().position(|o| o.0 == part) { let (p, from) = self.open.remove(i); self.rests.push((p, from, t)) }
    }

    /// A hand on the floor taken up and put down at another place there.
    fn step(&mut self, k: usize, from: f64, to: f64, p: V3) {
        let was = self.last(k);
        self.free("hand", k, from);
        self.hand(k, from, [was[0], was[1], was[2]]);
        self.hand(k, (from + to) / 2., [(was[0] + p[0]) / 2., (was[1] + p[1]) / 2., was[2].max(p[2]) + 0.10 * self.b.whole]);
        self.hand(k, to, p);
        self.put("hand", k, to);
    }

    /// Everything stays as it is until `t`.
    fn stay(&mut self, t: f64) {
        fn on<const N: usize>(k: &mut Keys<N>, t: f64) { if let Some(l) = k.last_mut() { if t > l.0 + 1e-6 { l.2 = STOP; let l = *l; k.push((t, l.1, STOP)) } } }
        on(&mut self.hips, t);
        on(&mut self.trunk, t);
        on(&mut self.look, t);
        self.feet.iter_mut().for_each(|k| on(k, t));
        self.hands.iter_mut().for_each(|k| on(k, t));
        self.out.iter_mut().for_each(|k| on(k, t));
        on(&mut self.belly, t);
        self.now = t;
    }

    /// How far down its thighs a body on its knees has its hands: as far as its arms hang, bent a little.
    fn lap(&self) -> f32 { ((0.95 * self.b.arm - self.b.trunk) / self.b.thigh + 0.12).clamp(0.24, 0.7) }

    /// A foot flat where it stands.
    fn flat(&self, k: usize) -> Foot { [self.spot[k][0], self.spot[k][1], self.b.ankle, 0., 0.] }
    /// The same with its heel up over its toes.
    fn heel(&self, k: usize, tip: f32) -> Foot {
        let [back, up] = self.b.rolled(k, tip);
        [self.spot[k][0], self.spot[k][1] + back, up, tip, 0.]
    }
    /// The foot of a shin on the floor: on its toes, or laid back on its instep.
    fn behind(&self, k: usize, laid: bool) -> Foot {
        let s = self.b;
        let up = if laid { s.instep(k) } else { s.rolled(k, s.tucked)[1] };
        let rise = (up - s.knee).clamp(-s.shin * 0.5, s.shin * 0.7);
        let p = self.knee[k];
        [p[0], p[1] + (s.shin * s.shin - rise * rise).sqrt(), up, if laid { 150. } else { s.tucked }, if laid { 150. } else { 0. }]
    }

    /// Where the hips are with one knee down behind `front`'s foot, and where that knee is.
    fn half(&self) -> (V3, V3) {
        let s = self.b;
        let front = 1 - self.down;
        let y = self.spot[front][1] + s.thigh * 0.93;
        let lean = 6f32.to_radians();
        ([0., y, s.knee + s.thigh * lean.cos()], [s.half * SIGN[self.down], y + s.thigh * lean.sin() - 0.06 * s.thigh, s.knee])
    }

    /// The hips over both knees, `back` degrees behind upright.
    fn over(&self, back: f32) -> V3 {
        let (s, a) = (self.b, back.to_radians());
        [0., (self.knee[0][1] + self.knee[1][1]) / 2. + s.thigh * a.sin(), s.knee + s.thigh * a.cos()]
    }

    /// The hips over the feet, standing.
    fn stood(&self) -> V3 { [(self.spot[0][0] + self.spot[1][0]) / 2., (self.spot[0][1] + self.spot[1][1]) / 2., self.b.high] }

    fn go(&mut self, to: At, long: f64) {
        let s = self.b;
        let t0 = self.now;
        let at = |u: f64| t0 + u * long;
        let (d, f) = (self.down, 1 - self.down);
        let w = s.whole;
        let (stand, high) = (self.stood(), s.high);
        let spots = self.spot;
        let side = move |k: usize, much: f32| stand[0] + (spots[k][0] - stand[0]) * much;
        // Over one knee, with the other leg off the floor: the more that leg weighs on its own side, the further the rest goes over.
        let wide = (s.pull / PULL).clamp(1., 1.3);
        let (over_d, over_f) = (side(d, 1.25 * wide), side(f, 0.62));
        match (self.at, to) {
            (At::Stand, At::Knee) => {
                // The weight goes over the foot that stays, then the other steps back.
                let (h, k) = self.half();
                self.knee[d] = [self.spot[d][0], k[1], k[2]];
                self.hip(at(0.14), [over_f, stand[1] - 0.01 * w, high - 0.012 * w]);
                self.free("foot", d, at(0.12));
                let behind = self.behind(d, false);
                let from = self.flat(d);
                let [back, _] = s.rolled(d, s.tucked);
                self.spot[d][1] = behind[1] - back;
                let land = self.heel(d, 38.);
                self.foot(d, at(0.12), from);
                self.foot(d, at(0.30), [(from[0] + land[0]) / 2. + 0.015 * w * SIGN[d], from[1] + (land[1] - from[1]) * 0.5, land[2] + 0.05 * w, 34., 22.]);
                self.foot(d, at(0.48), land);
                self.put("foot", d, at(0.48));
                self.foot(d, at(0.94), behind);
                self.hip(at(0.32), [side(f, 0.5), stand[1] + (h[1] - stand[1]) * 0.30, high - 0.06 * high]);
                self.hip(at(0.56), [side(f, 0.25), stand[1] + (h[1] - stand[1]) * 0.72, h[2] + (high - h[2]) * 0.52]);
                self.hip(at(0.93), [side(d, 0.15), h[1], h[2] + 0.004 * w]);
                self.hip(at(1.), [side(d, 0.12), h[1], h[2]]);
                self.put("knee", d, at(0.93));
                self.lean(at(0.3), 9., 0., 5.);
                self.lean(at(0.62), 17., 0., 9.);
                self.lean(at(0.9), 11., 0., 7.);
                self.lean(at(1.), 6., 0., 5.);
                self.see(at(0.5), 24.);
                self.see(at(1.), 6.);
                self.hang(d, at(0.3));
                if self.help {
                    self.thigh(f, at(0.34), 0., 0.92);
                    self.thigh(f, at(0.62), 1., 0.92);
                }
            }
            (At::Knee, At::Kneel) => {
                // Over the knee that is down; the front foot goes back under the body and its knee comes down beside.
                self.knee[f] = [self.spot[f][0], self.knee[d][1], s.knee];
                let hip = self.over(4.);
                let from = self.flat(f);
                let back = self.over(13.)[1];
                self.hip(at(0.18), [over_d, back, self.on_knee(d, [over_d, back])]);
                self.free("foot", f, at(0.2));
                let end = self.behind(f, false);
                let up = self.heel(f, 30.);
                self.foot(f, at(0.1), from);
                self.foot(f, at(0.24), [up[0], up[1], up[2] + 0.01 * w, 34., 10.]);
                self.foot(f, at(0.48), [from[0] + 0.02 * w * SIGN[f], from[1] + (end[1] - from[1]) * 0.52, end[2] + 0.07 * w, 72., 40.]);
                self.foot(f, at(0.82), [end[0], end[1], end[2] + 0.004 * w, s.tucked, 0.]);
                self.spot[f][1] = end[1] - s.rolled(f, s.tucked)[0];
                self.hip(at(0.66), [over_d, back, self.on_knee(d, [over_d, back]) - 0.002 * w]);
                self.hip(at(0.9), [stand[0], hip[1], hip[2]]);
                self.put("knee", f, at(0.8));
                self.put("foot", f, at(0.86));
                self.lean(at(0.24), 5., 7. * SIGN[d], 6.);
                self.lean(at(0.6), 4., 7. * SIGN[d], 6.);
                self.lean(at(0.86), 5., 0., 5.);
                self.lean(at(1.), 2., 0., 4.);
                self.see(at(0.4), 14.);
                self.see(at(1.), 4.);
                for k in [0, 1] {
                    if self.help { self.thigh(k, at(0.42), self.last(k)[4], 0.6); self.thigh(k, at(0.95), 1., self.lap()) } else { self.hang(k, at(0.6)) }
                }
                self.hip(at(1.), hip);
            }
            (At::Kneel, At::Knee) => {
                // Weight off the knee that comes up, that foot set down in front.
                let ahead = self.knee[d][1] - (s.thigh * 6f32.to_radians().sin() - 0.06 * s.thigh) - s.thigh * 0.93;
                let from = self.behind(f, false);
                let back = self.over(17.)[1];
                self.hip(at(0.21), [over_d, back, self.on_knee(d, [over_d, back])]);
                self.free("knee", f, at(0.24));
                self.free("foot", f, at(0.24));
                self.foot(f, at(0.2), from);
                self.spot[f][1] = ahead;
                let to = self.flat(f);
                let (h, _) = self.half();
                self.foot(f, at(0.33), [from[0] + 0.01 * w * SIGN[f], from[1] - 0.08 * w, from[2] + 0.05 * w, 62., 40.]);
                // As high as clears the toes, and by hips this low never so high that its knee has nowhere to go.
                let high = (to[2] + 0.13 * w).min(self.on_knee(d, [over_d, back]) - 0.28 * s.thigh).max(to[2] + 0.03 * w);
                self.foot(f, at(0.47), [(from[0] + to[0]) / 2. + 0.02 * w * SIGN[f], from[1] + (to[1] - from[1]) * 0.36, high, 44., 32.]);
                self.foot(f, at(0.63), [to[0] + 0.03 * w * SIGN[f], from[1] + (to[1] - from[1]) * 0.70, high, 20., 16.]);
                self.foot(f, at(0.84), to);
                self.put("foot", f, at(0.84));
                let back = self.over(15.)[1];
                self.hip(at(0.66), [over_d, back, self.on_knee(d, [over_d, back])]);
                self.hip(at(1.), [side(d, 0.2), h[1], h[2]]);
                self.lean(at(0.22), -4., 7. * SIGN[d], 6.);
                self.lean(at(0.66), -4., 7. * SIGN[d], 8.);
                self.lean(at(1.), 11., 0., 8.);
                self.see(at(0.5), 16.);
                self.see(at(1.), 12.);
                if self.help { self.thigh(f, at(0.3), 1., self.lap() + 0.1); self.thigh(f, at(0.9), 1., 0.92); self.thigh(d, at(0.4), 0., 0.62) } else { self.hang(0, at(0.6)); self.hang(1, at(0.6)) }
            }
            (At::Knee, At::Stand) => {
                // Forward over the front foot until it carries, then up, and the other foot comes to it.
                let (h, _) = self.half();
                let spot = self.spot[f][1];
                let y = |x: f32| spot + (h[1] - spot) * x;
                self.lean(at(0.24), 27., 0., 13.);
                self.hip(at(0.24), [side(f, 0.45), y(0.84), h[2] + 0.012 * w]);
                self.free("knee", d, at(0.26));
                self.hip(at(0.46), [side(f, 0.5), y(0.58), h[2] + (high - h[2]) * 0.42]);
                self.lean(at(0.5), 27., 0., 13.);
                self.hip(at(0.66), [side(f, 0.6), y(0.26), h[2] + (high - h[2]) * 0.86]);
                self.lean(at(0.72), 13., 0., 8.);
                // The toes behind push, then swing past to stand beside the other.
                self.foot(d, at(0.22), self.behind(d, false));
                self.foot(d, at(0.46), self.heel(d, 60.));
                self.foot(d, at(0.52), self.heel(d, 64.));
                self.free("foot", d, at(0.52));
                let from = self.heel(d, 64.);
                self.spot[d] = [stand_x(s, d), spot];
                let to = self.flat(d);
                self.foot(d, at(0.63), [from[0], from[1] - 0.24 * (from[1] - to[1]), from[2] + 0.025 * w, 58., 46.]);
                self.foot(d, at(0.75), [to[0] + 0.012 * w * SIGN[d], from[1] + (to[1] - from[1]) * 0.70, to[2] + 0.06 * w, 20., 16.]);
                self.foot(d, at(0.88), to);
                self.put("foot", d, at(0.88));
                let end = self.stood();
                self.hip(at(0.86), [side(f, 0.35), end[1] + 0.012 * w, high - 0.006 * w]);
                self.hip(at(1.), end);
                self.lean(at(1.), 0., 0., 0.);
                self.see(at(0.4), 20.);
                self.see(at(1.), 0.);
                // Let go before the shoulders are an arm's length over the knee: held on to, the arm would be pulled straight.
                if self.help { self.thigh(f, at(0.36), 1., 0.9); self.thigh(f, at(0.62), 0., 0.8) }
                self.hang(d, at(0.4));
            }
            (At::Kneel, At::Heels) | (At::Heels, At::Kneel) => {
                // Down until the seat is on the heels.
                let low = ((0.09 * w + s.heels * 0.10 * w + s.seat - s.knee) / s.thigh).clamp(-0.2, 0.9).acos().to_degrees();
                // While both feet are off the floor two knees alone carry it: for as long the hips are over
                // them and the chest a little ahead, and they go back only over insteps that lie there.
                let (up, mid) = (self.over(2.), self.over(low * 0.55));
                if to == At::Heels {
                    self.hip(at(0.08), up);
                    self.feet_to(true, at(0.08), at(0.46));
                    self.hip(at(0.46), up);
                    self.hip(at(0.74), mid);
                    self.hip(at(1.), self.over(low));
                    self.lean(at(0.12), 11., 0., 7.);
                    self.lean(at(0.46), 11., 0., 7.);
                    self.lean(at(0.74), 18., 0., 9.);
                    self.lean(at(1.), -3., 0., 9.);
                } else {
                    self.hip(at(0.28), mid);
                    self.hip(at(0.52), up);
                    self.feet_to(false, at(0.54), at(0.92));
                    self.hip(at(0.92), up);
                    self.hip(at(1.), self.over(4.));
                    self.lean(at(0.24), 20., 0., 10.);
                    self.lean(at(0.54), 11., 0., 7.);
                    self.lean(at(0.88), 11., 0., 7.);
                    self.lean(at(1.), 2., 0., 4.);
                }
                for k in [0, 1] { if self.help { self.thigh(k, at(0.9), 1., 0.62) } }
            }
            (At::Kneel, At::Fours) => {
                let (hip, up) = self.table();
                self.hip(at(0.42), self.over(24.));
                self.hip(at(1.), hip);
                self.lean(at(0.42), 42., 0., 24.);
                self.feet_to(true, at(0.05), at(0.45));
                self.lean(at(1.), up * 0.86, 0., up * 0.14);
                self.see(at(0.5), 50.);
                self.see(at(1.), 42.);
                for k in [0, 1] {
                    let p = self.palm(k, hip);
                    self.hand(k, at(0.36), [p[0] * 1.1, p[1] + 0.12 * w, p[2] + 0.16 * w]);
                    self.hand(k, at(0.56 + 0.04 * k as f64), p);
                    self.put("hand", k, at(0.56 + 0.04 * k as f64));
                    self.hand(k, at(1.), p);
                }
            }
            (At::Fours, At::Kneel) => {
                for k in [0, 1] {
                    let p = self.last(k);
                    self.free("hand", k, at(0.3 + 0.05 * k as f64));
                    self.hand(k, at(0.3 + 0.05 * k as f64), [p[0], p[1], p[2]]);
                    if self.help { self.thigh(k, at(0.85), 1., self.lap()) } else { self.hang(k, at(0.85)) }
                }
                self.hip(at(0.42), self.over(24.));
                self.feet_to(false, at(0.5), at(0.9));
                self.hip(at(1.), self.over(4.));
                self.lean(at(0.36), 50., 0., 26.);
                self.lean(at(0.72), 18., 0., 14.);
                self.lean(at(1.), 2., 0., 4.);
                self.see(at(0.5), 26.);
                self.see(at(1.), 4.);
            }
            (At::Fours, At::Front) => {
                // Let down on bent arms, the hips forward and down. The shoulders go forward by a thigh's length
                // as they do: hands left where they bore it would lie by the hips, with wrists no hand has. One
                // after the other goes ahead first, to where the ribs come to lie.
                let y = (self.knee[0][1] + self.knee[1][1]) / 2.;
                let z = s.front;
                let h = [stand[0], y - (s.thigh * s.thigh - (z - s.knee).powi(2)).sqrt(), z];
                let (from, up) = self.table();
                self.step(f, at(0.10), at(0.23), self.ribs(f, h));
                self.step(d, at(0.25), at(0.38), self.ribs(d, h));
                self.hip(at(0.25), from);
                self.lean(at(0.25), up * 0.86, 0., up * 0.14);
                self.hip(at(0.57), [stand[0], from[1] + (h[1] - from[1]) * 0.55, from[2] * 0.62]);
                self.hip(at(0.83), h);
                self.lean(at(0.57), up * 0.9, 0., up * 0.05);
                self.lean(at(0.84), 91., 0., -4.);
                self.see(at(1.), 80.);
                self.rest("seat", at(0.84));
                self.rest("back", at(0.85));
            }
            (At::Front, At::Fours) => {
                let (hip, up) = self.table();
                // Having crawled, its elbows come in under it.
                if let Some(b) = self.belly.last().copied() { self.belly.push((at(0.08), b.1, ON)); self.belly.push((at(0.46), [0.], ON)) }
                self.lift("seat", at(0.10));
                self.lift("back", at(0.08));
                self.hip(at(0.08), self.hips.last().map_or(hip, |h| h.1));
                self.hip(at(0.46), [stand[0], hip[1] - s.thigh * 0.45, hip[2] * 0.62]);
                self.hip(at(0.80), hip);
                self.lean(at(0.21), 84., 0., -6.);
                self.lean(at(0.50), up * 0.84, 0., up * 0.06);
                self.lean(at(0.80), up * 0.86, 0., up * 0.14);
                self.see(at(0.42), 50.);
                self.see(at(1.), 42.);
                // And back under the shoulders, once the knees carry it again.
                self.step(d, at(0.66), at(0.80), self.palm(d, hip));
                self.step(f, at(0.82), at(0.96), self.palm(f, hip));
            }
            (At::Stand, At::Sit) => {
                // The feet go to where it will sit from, if they are not there; one is felt back for the seat, a look over
                // that shoulder and a hand after it. Then down, more and more of the trunk ahead over the feet that still
                // carry it; it lands, the chest and the head sink on after the hips have stopped, and it rocks back and settles.
                let near = self.shift.abs();
                if near > 0.02 * w {
                    let far = std::mem::take(&mut self.shift);
                    for (k, u) in if far > 0. { [(d, 0.), (f, 0.11)] } else { [(f, 0.), (d, 0.11)] } { self.tread(k, at(u), at(u + 0.13), far) }
                    self.hip(at(0.20), { let c = self.stood(); [c[0], c[1] - 0.02 * w, high - 0.012 * w] });
                }
                self.shift = 0.;
                self.stretch(d, at(0.10), at(0.25), -0.05 * w);
                let h = self.sat();
                let c = self.stood();
                let y = |x: f32| c[1] + (h[1] - c[1]) * x;
                self.wring(at(0.14), 7., 1.5 * SIGN[f], 4., 11. * SIGN[d]);
                self.glance(at(0.13), 24., 46. * SIGN[d]);
                self.hip(at(0.15), [side(f, 0.34), y(0.05), high - 0.014 * w]);
                self.hip(at(0.31), [side(f, 0.22), y(0.40), high - (high - h[2]) * 0.20]);
                self.wring(at(0.31), 25., 0., 11., 12. * SIGN[d]);
                self.glance(at(0.34), 34., 30. * SIGN[d]);
                self.hip(at(0.50), [side(d, 0.20), y(0.86), h[2] + (high - h[2]) * 0.33]);
                self.wring(at(0.53), 42., 4. * SIGN[d], 17., 9. * SIGN[d]);
                self.hip(at(0.635), [side(d, 0.30), h[1] - 0.004 * w, h[2] + 0.003 * w]);
                self.rest("seat", at(0.635));
                // The hips have stopped, and what is over them has not.
                self.wring(at(0.70), 33., 5. * SIGN[d], 27., 6. * SIGN[d]);
                self.glance(at(0.68), 40., 6. * SIGN[d]);
                self.wring(at(0.87), -5., -2.5 * SIGN[d], 17., -4. * SIGN[d]);
                self.hip(at(0.87), [side(f, 0.20), h[1], h[2]]);
                self.hip(at(1.), [side(d, 0.10), h[1], h[2]]);
                self.wring(at(1.), 2., 1.5 * SIGN[d], 17., -3. * SIGN[d]);
                self.glance(at(0.86), 4., -9. * SIGN[d]);
                self.glance(at(1.), 7., -5. * SIGN[d]);
                self.stretch(f, at(0.72), at(0.93), 0.072 * w);
                if self.help {
                    if let Some(p) = self.beside(d, h) {
                        // It feels for the seat, takes some of the weight down, and comes forward once that is there.
                        self.hang(d, at(0.20));
                        self.wave(d, at(0.40), [p[0] * 1.10, p[1] + 0.02 * w, p[2] + 0.13 * w]);
                        self.hand(d, at(0.55), p);
                        self.hand(d, at(0.76), p);
                        // Off it before it goes ahead: its fingers hang, and would trail along.
                        self.hand(d, at(0.795), [p[0] * 1.02, p[1] - 0.005 * w, p[2] + 0.05 * w]);
                        self.hand(d, at(0.835), [p[0] * 1.04, p[1] - 0.05 * w, p[2] + 0.12 * w]);
                        self.wave(d, at(0.875), [p[0] * 1.06, p[1] - 0.12 * w, p[2] + 0.16 * w]);
                        self.thigh(d, at(1.), 1., 0.66);
                    } else { for (t, much, along) in [(0.24, 0., 0.55), (0.46, 1., 0.80), (0.70, 1., 0.76), (1., 1., 0.66)] { self.thigh(d, at(t), much, along) } }
                    for (t, much, along) in [(0.26, 0., 0.55), (0.50, 1., 0.84), (0.72, 1., 0.90), (0.88, 1., 0.70), (1., 1., 0.76)] { self.thigh(f, at(t), much, along) }
                } else { self.hang(d, at(0.42)); self.hang(f, at(0.5)) }
            }
            (At::Sit, At::Stand) => {
                // It looks up to where it goes; the feet are drawn in one after the other as it rocks back a little; the trunk
                // is thrown ahead over them, and only when it is there do the hips leave the seat, one hand pushing them off it
                // and one on a knee. The back unrolls last, from below, a shoulder ahead of the other.
                let h = self.sat();
                let x = self.hips.last().map_or(h[0], |v| v.1[0]);
                self.glance(at(0.08), -4., 8. * SIGN[f]);
                for (k, u) in [(f, 0.03), (d, 0.14)] {
                    let from = self.flat(k);
                    self.free("foot", k, at(u));
                    self.spot[k][1] += 0.10 * w + std::mem::take(&mut self.fore[k]);
                    let to = self.flat(k);
                    self.foot(k, at(u), from);
                    self.foot(k, at(u + 0.065), [to[0], (from[1] + to[1]) / 2., to[2] + 0.05 * w, 3., 2.]);
                    self.foot(k, at(u + 0.13), to);
                    self.put("foot", k, at(u + 0.13));
                }
                let end = self.stood();
                let y = |x: f32| end[1] + (h[1] - end[1]) * x;
                self.wring(at(0.13), -5., 2. * SIGN[f], 14., 3. * SIGN[f]);
                self.hip(at(0.27), [x, h[1] - 0.012 * w, h[2]]);
                self.wring(at(0.39), 46., 3. * SIGN[d], 17., 8. * SIGN[f]);
                self.lift("seat", at(0.40));
                self.hip(at(0.42), [side(d, 0.24), y(0.90), h[2] + 0.014 * w]);
                self.wring(at(0.50), 47., 4. * SIGN[d], 20., 9. * SIGN[f]);
                self.hip(at(0.58), [side(d, 0.34), y(0.46), h[2] + (high - h[2]) * 0.40]);
                self.wring(at(0.67), 27., 3. * SIGN[d], 22., 5. * SIGN[f]);
                self.hip(at(0.77), [side(d, 0.30), y(0.03), high - (high - h[2]) * 0.09]);
                self.wring(at(0.83), 3., 1. * SIGN[d], 15., 1. * SIGN[f]);
                self.hip(at(0.90), [side(f, 0.10), y(-0.03), high - 0.004 * w]);
                self.wring(at(0.93), -3., 0., 1., 0.);
                self.hip(at(1.), end);
                self.lean(at(1.), 0., 0., 0.);
                self.glance(at(0.42), 24., 0.);
                self.see(at(0.70), 6.);
                self.see(at(1.), 0.);
                if self.help {
                    if let Some(p) = self.beside(f, h) {
                        self.wave(f, at(0.14), [p[0] * 1.08, p[1] - 0.08 * w, p[2] + 0.10 * w]);
                        self.hand(f, at(0.29), p);
                        self.hand(f, at(0.44), p);
                        self.hand(f, at(0.49), [p[0] * 1.02, p[1] - 0.005 * w, p[2] + 0.05 * w]);
                        self.wave(f, at(0.58), [p[0] * 1.08, p[1] - 0.10 * w, p[2] + 0.12 * w]);
                        self.hang(f, at(0.78));
                    } else { for (t, much, along) in [(0.30, 1., 0.62), (0.46, 1., 0.58), (0.72, 0., 0.40)] { self.thigh(f, at(t), much, along) } }
                    for (t, much, along) in [(0.30, 1., 0.90), (0.58, 1., 0.82), (0.70, 1., 0.66), (0.92, 0., 0.45)] { self.thigh(d, at(t), much, along) }
                } else { self.hang(0, at(0.5)); self.hang(1, at(0.5)) }
            }
            (At::Stand, At::Floor) => {
                let h = self.floored();
                let y = |x: f32| stand[1] + (h[1] - stand[1]) * x;
                self.hip(at(0.22), [side(d, 0.25), y(0.12), high * 0.80]);
                self.wring(at(0.22), 24., 2. * SIGN[d], 10., 4. * SIGN[d]);
                self.glance(at(0.12), 20., 22. * SIGN[d]);
                self.hip(at(0.46), [side(d, 0.2), y(0.17), high * 0.40]);
                // A hip folds so far and no further: the back does the rest.
                self.wring(at(0.46), 20., 5. * SIGN[d], 48., 9. * SIGN[d]);
                for k in [0, 1] {
                    self.foot(k, at(0.24), self.flat(k));
                    self.free("foot", k, at(0.24));
                    self.put("foot", k, at(0.3));
                    self.foot(k, at(0.46), self.heel(k, 16.));
                    self.foot(k, at(0.66), self.heel(k, 8.));
                    self.foot(k, at(0.78), self.flat(k));
                    let p = self.propped(k, h);
                    // One hand goes behind it first, the other after it has landed.
                    let late = if k == d { 0. } else { 0.13 };
                    self.hang(k, at(0.26 + late));
                    self.wave(k, at(0.53 + late), [p[0] * 1.05, p[1] - 0.06 * w, p[2] + 0.2 * w]);
                    self.hand(k, at(0.68 + late), p);
                    self.put("hand", k, at(0.68 + late));
                    self.hand(k, at(1.), p);
                }
                // The last of it is a drop: past its heels nothing holds it up.
                self.hip(at(0.57), [side(d, 0.15), y(0.22), high * 0.33]);
                self.wring(at(0.56), 6., 7. * SIGN[d], 52., 13. * SIGN[d]);
                self.wring(at(0.68), -8., 5. * SIGN[d], 40., 11. * SIGN[d]);
                self.hip(at(0.68), h);
                self.rest("seat", at(0.68));
                self.hip(at(1.), h);
                self.wring(at(0.86), -self.lean_back() * 0.75, 1. * SIGN[d], 14., 2. * SIGN[d]);
                self.stretch(f, at(0.77), at(0.96), 0.09 * w);
                self.lean(at(1.), -self.lean_back() - 6., 0., 10.);
                self.see(at(0.5), 34.);
                self.see(at(1.), 0.);
            }
            (At::Floor, At::Stand) => {
                // The feet drawn in under the knees, the trunk thrown forward over them, then up.
                let h = self.floored();
                for (k, u) in [(f, 0.02), (d, 0.11)] {
                    let from = self.flat(k);
                    self.free("foot", k, at(u));
                    self.spot[k][1] += (s.thigh + s.shin) * 0.20 + std::mem::take(&mut self.fore[k]);
                    let to = self.flat(k);
                    self.foot(k, at(u), from);
                    self.foot(k, at(u + 0.065), [to[0], (from[1] + to[1]) / 2., to[2] + 0.05 * w, 3., 2.]);
                    self.foot(k, at(u + 0.13), to);
                    self.put("foot", k, at(u + 0.13));
                }
                let end = self.stood();
                let y = |x: f32| end[1] + (h[1] - end[1]) * x;
                self.hip(at(0.28), h);
                self.lean(at(0.14), -self.lean_back(), 0., 14.);
                self.wring(at(0.36), -10., 5. * SIGN[d], 62., 8. * SIGN[d]);
                self.lift("seat", at(0.36));
                self.hip(at(0.47), [end[0], y(0.45), high * 0.33]);
                self.wring(at(0.5), 8., 3. * SIGN[d], 60., 4. * SIGN[d]);
                self.hip(at(0.62), [end[0], y(0.15), high * 0.46]);
                self.lean(at(0.66), 32., 0., 36.);
                self.hip(at(0.81), [end[0], y(0.08), high * 0.79]);
                self.lean(at(0.82), 20., 0., 10.);
                self.hip(at(1.), end);
                self.lean(at(1.), 0., 0., 0.);
                self.see(at(0.45), 34.);
                self.see(at(1.), 0.);
                for k in [0, 1] {
                    // From behind it to beside its hips, one hand after the other, where they can push: the one it leans on the longest.
                    let was = self.last(k);
                    let p = [h[0] + (s.wide * 1.2).max(0.20 * w) * SIGN[k], h[1] - 0.05 * w, was[2]];
                    let late = if k == d { 0.03 } else { 0. };
                    self.step(k, at(0.03 + late * 2.), at(0.13 + late * 2.), p);
                    self.hand(k, at(0.34 + late), p);
                    self.free("hand", k, at(0.34 + late));
                    // Up off the floor by its heel before it goes on: its fingers would drag.
                    let on = self.last(k)[5];
                    self.hands[k].push((at(0.375 + late), [p[0] + 0.012 * w * SIGN[k], p[1] - 0.02 * w, p[2] + 0.08 * w, 1., 0., on, 0.5], ON));
                    // Round the legs to the knees.
                    self.wave(k, at(0.43 + late), [(self.spot[k][0].abs() + 0.19 * w) * SIGN[k], p[1] * 0.45 + self.spot[k][1] * 0.55, s.shin * 0.66]);
                    self.wave(k, at(0.50 + late), [self.spot[k][0] + 0.13 * w * SIGN[k], self.spot[k][1] + 0.12 * w, s.shin * 0.95]);
                    if self.help { self.thigh(k, at(0.62), 1., 0.98); self.thigh(k, at(0.76 - late), 1., 0.9); self.thigh(k, at(0.92 + late), 0., 0.7) } else { self.hang(k, at(0.75)) }
                    self.foot(k, at(0.36), self.flat(k));
                    self.foot(k, at(0.52), self.heel(k, 14.));
                    self.foot(k, at(0.78), self.flat(k));
                }
            }
            (At::Floor, At::Back) | (At::Back, At::Floor) => {
                let h = self.floored();
                let down = to == At::Back;
                // Vertebra by vertebra: bent as it goes, straight once it lies.
                self.lean(at(if down { 0.45 } else { 0.55 }), -60., 0., 26.);
                self.lean(at(1.), if down { -90. } else { -self.lean_back() - 6. }, 0., if down { 2. } else { 10. });
                self.hip(at(1.), h);
                self.see(at(0.5), -20.);
                self.see(at(1.), if down { -84. } else { 0. });
                if down { self.rest("back", at(0.9)); self.rest("head", at(0.98)) } else { self.lift("head", at(0.05)); self.lift("back", at(0.16)) }
                for k in [0, 1] {
                    let p = self.propped(k, h);
                    // Beside it as it lies, under its shoulders as it props itself up.
                    let by = [p[0] * 1.25, h[1] + 0.02 * w, p[2]];
                    if down {
                        self.free("hand", k, at(0.42));
                        self.hand(k, at(0.42), p);
                        self.hand(k, at(0.66), [by[0] * 1.05, (p[1] + by[1]) / 2., by[2] + 0.10 * w]);
                        self.hand(k, at(0.95), by);
                        self.put("hand", k, at(0.95));
                    } else {
                        self.free("hand", k, at(0.12));
                        self.hand(k, at(0.12), by);
                        self.hand(k, at(0.32), [by[0], (p[1] + by[1]) / 2., by[2] + 0.05 * w]);
                        self.hand(k, at(0.55), p);
                        self.put("hand", k, at(0.55));
                        self.hand(k, at(1.), p);
                    }
                }
            }
            _ => {}
        }
        self.at = to;
        self.now = t0 + long;
        self.stay_from(t0 + long);
    }

    /// Both insteps laid back on the floor, or both feet up on their toes again, the shins turning about the knees.
    fn feet_to(&mut self, laid: bool, from: f64, to: f64) {
        for k in [0, 1] {
            let (was, end) = (self.feet[k].last().map_or([0.; 5], |x| x.1), self.behind(k, laid));
            self.free("foot", k, from);
            self.foot(k, from, was);
            let mut mid: Foot = std::array::from_fn(|i| (was[i] + end[i]) / 2.);
            mid[2] += 0.05 * self.b.whole;
            // The long toe of a high heel swings lower.
            let sole = &self.b.soles[k];
            if sole.pitch() > 0. { let t = sole.worn(mid[3] as f64); mid[2] = mid[2].max(sole.clear(t, sole.worn(mid[4] as f64) / t) + 0.05 * self.b.whole) }
            self.foot(k, (from + to) / 2., mid);
            self.foot(k, to, end);
            self.put("foot", k, to);
        }
    }

    /// Whatever has no key at `t` yet is held to where it last was, passing through and not stopping there.
    fn stay_from(&mut self, t: f64) {
        fn on<const N: usize>(k: &mut Keys<N>, t: f64) { if let Some(l) = k.last().copied() { if t > l.0 + 1e-6 { k.push((t, l.1, ON)) } } }
        on(&mut self.hips, t);
        on(&mut self.trunk, t);
        on(&mut self.look, t);
        self.feet.iter_mut().for_each(|k| on(k, t));
        self.hands.iter_mut().for_each(|k| on(k, t));
    }

    /// How high the hips are over a knee that is down when they are at `p`.
    fn on_knee(&self, k: usize, p: [f32; 2]) -> f32 {
        let s = self.b;
        // The joint of the thigh is beside the middle of the hips.
        let (x, y) = (p[0] + s.half * SIGN[k] - self.knee[k][0], p[1] - self.knee[k][1]);
        s.knee + (s.thigh * s.thigh - x * x - y * y).max(0.).sqrt()
    }

    /// On hands and knees: where the hips are and how far the trunk leans, the shoulders over the hands.
    fn table(&self) -> (V3, f32) {
        let s = self.b;
        let h = self.over(0.);
        let up = ((s.arm * 0.925 + s.palm - h[2]) / s.trunk).clamp(-0.7, 0.8).asin().to_degrees();
        (h, 90. - up)
    }

    fn palm(&self, k: usize, hip: V3) -> V3 {
        let (s, (_, up)) = (self.b, self.table());
        [hip[0] + s.wide * 1.02 * SIGN[k], hip[1] - s.trunk * up.to_radians().sin() - 0.01 * s.whole, s.palm + 0.02 * s.whole]
    }

    /// A hand by the ribs of a body on its front with its hips at `hip`: its forearm upright, the elbow behind the shoulder.
    fn ribs(&self, k: usize, hip: V3) -> V3 {
        let s = self.b;
        [hip[0] + s.wide * 1.3 * SIGN[k], hip[1] - s.trunk + 0.4 * s.arm, s.palm + 0.02 * s.whole]
    }

    /// The hips on a seat: the shins as upright as its height lets them be.
    fn sat(&self) -> V3 {
        let (s, c) = (self.b, self.level());
        let z = self.seat + s.seat;
        let rise = z - (s.shin + s.ankle);
        [c[0], c[1] + (s.thigh * s.thigh - rise * rise).max(0.05 * s.thigh * s.thigh).sqrt() * 0.99, z]
    }

    /// [`Plan::stood`] over feet as they will be to get up.
    fn level(&self) -> V3 { let c = self.stood(); [c[0], c[1] + (self.fore[0] + self.fore[1]) / 2., c[2]] }

    /// One foot put a little ahead of the other: nobody sits with two alike.
    fn stretch(&mut self, k: usize, from: f64, to: f64, far: f32) {
        let was = self.flat(k);
        self.foot(k, from, was);
        self.free("foot", k, from);
        self.spot[k][1] -= far;
        self.fore[k] += far;
        let end = self.flat(k);
        // Up first, then on: one that goes as it rises drags.
        for (t, on, up, tip) in [(0.27, 0.10, 0.030, 9.), (0.55, 0.62, 0.044, 0.), (0.83, 0.98, 0.014, -5.)] {
            self.foot(k, from + (to - from) * t, [end[0], was[1] + (end[1] - was[1]) * on, end[2] + up * self.b.whole, tip, 0.]);
        }
        self.foot(k, to, end);
        self.put("foot", k, to);
    }

    /// A foot taken up and put down so much farther back.
    fn tread(&mut self, k: usize, from: f64, to: f64, back: f32) {
        let was = self.flat(k);
        self.foot(k, from, was);
        self.free("foot", k, from);
        self.spot[k][1] += back;
        let end = self.flat(k);
        for (t, on, up, tip) in [(0.27, 0.12, 0.035, 10.), (0.58, 0.66, 0.045, 2.), (0.85, 0.98, 0.012, 4.)] {
            self.foot(k, from + (to - from) * t, [end[0], was[1] + (end[1] - was[1]) * on, end[2] + up * self.b.whole, tip, 0.]);
        }
        self.foot(k, to, end);
        self.put("foot", k, to);
    }

    /// Where a hand is laid on the seat beside the hips, when there is as much of it there.
    fn beside(&self, k: usize, hip: V3) -> Option<V3> {
        let s = self.b;
        if self.wide[k] < s.half + 0.17 * s.whole { return None }
        Some([hip[0] + (s.half + 0.15 * s.whole) * SIGN[k], hip[1] - 0.01 * s.whole, self.seat + s.palm + 0.004 * s.whole])
    }

    /// One who stays on a seat does not stay as it landed: its weight goes over to one side and back, and it looks about.
    fn idles(&mut self, from: f64, long: f64) {
        if self.at != At::Sit || long < 0.8 { return }
        // In a short while less of it: nobody lands on a seat and is a picture of himself for a second.
        let much = ((long - 0.4) / 1.6).clamp(0.35, 1.) as f32;
        let (h, t, l) = (self.hips.last().map_or([0.; 3], |x| x.1), self.trunk.last().map_or([0.; 5], |x| x.1), self.look.last().map_or([0.; 2], |x| x.1));
        let (d, w) = (self.down, self.b.whole);
        let n = (long / 3.4).round().max(1.) as usize;
        let one = long / n as f64;
        for i in 0..n {
            let (o, s) = (from + one * i as f64, if i % 2 == 0 { SIGN[1 - d] } else { SIGN[d] });
            self.look.push((o + one * 0.30, [l[0] - 5. * much, l[1] + 17. * s * much], ON));
            self.hip(o + one * 0.46, [h[0] + 0.014 * w * s * much, h[1], h[2]]);
            self.trunk.push((o + one * 0.50, [t[0] + 5. * much, 0., t[2] - 2.5 * s * much, t[3] + 4. * much, t[4] + 5. * s * much], ON));
            self.look.push((o + one * 0.62, [l[0] + 2. * much, l[1] + 14. * s * much], ON));
            self.hip(o + one, h);
            self.trunk.push((o + one, t, ON));
            self.look.push((o + one, l, ON));
        }
    }

    /// The hips on the floor, knees up, feet flat.
    fn floored(&self) -> V3 {
        let (s, c) = (self.b, self.level());
        [c[0], c[1] + (s.thigh + s.shin) * 0.66, s.seat]
    }

    /// How far back it leans on the floor for its arms to hold it: until they reach.
    fn lean_back(&self) -> f32 {
        let s = self.b;
        ((0.93 * s.arm + s.palm - s.seat) / s.trunk).clamp(0.5, 0.97).acos().to_degrees()
    }

    /// A hand on the floor behind the hips, to lean on.
    fn propped(&self, k: usize, hip: V3) -> V3 {
        let s = self.b;
        let near = if k == self.down { 0. } else { 0.045 * s.whole };
        [hip[0] + s.wide * 1.15 * SIGN[k], hip[1] + s.trunk * self.lean_back().to_radians().sin() + 0.04 * s.whole - near, s.palm + 0.02 * s.whole]
    }

    /// On hands and knees over the ground: a knee and the hand across from it at a time.
    fn crawl(&mut self, speed: f32, cycles: u32) -> f64 {
        let s = self.b;
        let t0 = self.now;
        let cycle = (1.25 * s.slow).min(0.9 * s.thigh as f64 / speed.max(0.01) as f64);
        let step = speed * cycle as f32;
        let whole = cycle * cycles as f64;
        let (hip, up) = self.table();
        let swing = 0.36;
        let n = (cycles * 8) as usize;
        for i in 0..=n {
            let t = i as f64 / n as f64;
            let beat = std::f64::consts::TAU * (t * cycles as f64);
            let go = speed * (t * whole) as f32;
            // It sways into the first step and out of the last.
            let much = ((t * whole).min((1. - t) * whole) / (cycle * 0.4)).min(1.) as f32;
            self.hip(t0 + t * whole, [hip[0] + 0.022 * s.whole * much * (beat - 0.6).sin() as f32, hip[1] - go, hip[2] - 0.012 * s.whole * much]);
            self.trunk.push((t0 + t * whole, [up * 0.86, 5. * much * (beat - 0.6).cos() as f32, 3. * much * (beat - 0.6).sin() as f32, up * 0.14, 0.], ON));
        }
        self.see(t0 + whole, 34.);
        // Where a limb's place is under the body as it lands: half a stand ahead of the middle.
        let ahead = step * (1. - swing) as f32 / 2.;
        let (knees, palms) = (self.knee, [0, 1].map(|k| self.palm(k, hip)));
        for k in [0, 1] {
            for (hand, late) in [(false, k as f64 * 0.5), (true, (1 - k) as f64 * 0.5 + 0.04)] {
                let base = if hand { palms[k] } else { knees[k] };
                let part = if hand { "hand" } else { "knee" };
                let mut at = base;
                for c in 0..=cycles as usize {
                    let (up, down) = (t0 + (c as f64 + late) * cycle, t0 + (c as f64 + late + swing) * cycle);
                    if up >= t0 + whole - 1e-6 { break }
                    let to = [base[0], base[1] - speed * (down - t0) as f32 - ahead, base[2]];
                    let last = down >= t0 + whole;
                    // The last step only comes to where the body then is.
                    let (down, to) = if last { (t0 + whole, [base[0], base[1] - speed * whole as f32, base[2]]) } else { (down, to) };
                    let mid = [(at[0] + to[0]) / 2., (at[1] + to[1]) / 2., base[2] + if hand { 0.055 } else { 0.03 } * s.whole];
                    self.free(part, k, up);
                    if hand {
                        self.hand(k, up, at);
                        self.hand(k, (up + down) / 2., mid);
                        self.hand(k, down, to);
                    } else {
                        self.free("foot", k, up);
                        for (t, p) in [(up, at), ((up + down) / 2., mid), (down, to)] {
                            self.knee[k] = p;
                            let mut foot = self.behind(k, true);
                            foot[2] += p[2] - base[2];
                            self.foot(k, t, foot);
                        }
                        self.put("foot", k, down);
                    }
                    self.put(part, k, down);
                    at = to;
                }
                if !hand { self.knee[k] = at }
            }
        }
        for k in [0, 1] { let p = self.spot[k]; self.spot[k] = [p[0], p[1] - speed * whole as f32] }
        self.now = t0 + whole;
        self.stay_from(self.now);
        whole
    }
}

/// How far a foot that is up on bent toes is tipped.
const TUCKED: f32 = 68.;
/// And of one in lames, which have only so far to slide over one another: as far as a person's toes bend by themselves.
const PLATED: f32 = 54.;
/// Which way its left and its right are.
const SIGN: [f32; 2] = [1., -1.];

fn stand_x(s: &Size, k: usize) -> f32 { s.half * SIGN[k] }

/// How long a person takes from one to the next.
fn seconds(from: At, to: At) -> f64 {
    match (from, to) {
        (At::Stand, At::Knee) => 1.25,
        (At::Knee, At::Kneel) => 1.05,
        (At::Kneel, At::Knee) => 1.2,
        (At::Knee, At::Stand) => 1.3,
        (At::Kneel, At::Heels) | (At::Heels, At::Kneel) => 1.2,
        (At::Kneel, At::Fours) => 1.1,
        (At::Fours, At::Kneel) => 1.,
        (At::Stand, At::Sit) => 2.2,
        (At::Sit, At::Stand) => 2.,
        (At::Stand, At::Floor) => 2.3,
        (At::Floor, At::Stand) => 2.8,
        (At::Fours, At::Front) => 2.7,
        (At::Front, At::Fours) => 2.5,
        _ => 1.5,
    }
}

/// What of `to` the plan goes through from where it is, the shortest way.
fn way(from: At, to: At) -> Vec<At> {
    let mut paths = std::collections::VecDeque::from([vec![from]]);
    let mut seen = vec![from];
    while let Some(p) = paths.pop_front() {
        let last = p[p.len() - 1];
        if last == to { return p[1..].to_vec() }
        for n in last.next() {
            if !seen.contains(n) {
                seen.push(*n);
                paths.push_back([p.clone(), vec![*n]].concat());
            }
        }
    }
    Vec::new()
}

/// Adds the moves to the end of a clip, or fills one that is still empty (`fresh`). `first`: the pose it begins from.
pub fn go(f: &Figure, c: &mut Clip, moves: &[Go], fresh: bool, first: Vec<Trs>) -> Result<(), String> {
    let mut parts = parts::of(f);
    let b = Body::new(f, &parts)?;
    let g0 = globals(&f.joints, &first);
    // Its own floor: from between its feet, the way its hips face.
    let feet = b.legs.map(|l| g0[l[2]].t);
    let from = lerp(feet[0], feet[1], 0.5);
    let yaw = super::whole::yaw_of(qmul(g0[b.pelvis].r, inv(b.rest[b.pelvis].r)));
    let floor = super::roam::stands_at(c);
    let origin = [from[0], from[1], floor];
    let own = |p: V3| turn(inv(yaw), sub(p, origin));
    let world = |p: V3| add(turn(yaw, p), origin);
    let spot = feet.map(|p| { let q = own(p); [q[0], q[1]] });
    let low = |j: usize| own(g0[j].t)[2];
    if b.legs.iter().any(|l| low(l[2]) > b.size.ankle + 0.06 * b.size.whole) || own(g0[b.legs[0][0]].t)[2] < b.size.high * 0.85 {
        return Err("go() begins from standing: put it first in the clip, or after a walk that stops; go() after go() goes on from where that one ends".into());
    }
    let hip0 = own(lerp(g0[b.legs[0][0]].t, g0[b.legs[1][0]].t, 0.5));
    let mut p = Plan { b: &b.size, now: 0., at: At::Stand, hips: vec![(0., hip0, STOP)], trunk: vec![(0., [0.; 5], STOP)], look: vec![(0., [0.; 2], STOP)], fore: [0.; 2], feet: [Vec::new(), Vec::new()], hands: [vec![(0., [0., 0., 0., 0., 0., 0.7, 0.], STOP)], vec![(0., [0., 0., 0., 0., 0., 0.7, 0.], STOP)]], out: [Vec::new(), Vec::new()], belly: Vec::new(), rests: Vec::new(), open: Vec::new(), spot, knee: [[0.; 3]; 2], down: 1, seat: 0., wide: [0.; 2], shift: 0., help: true };
    for k in [0, 1] {
        let v = p.flat(k);
        p.feet[k].push((0., v, STOP));
        p.put("foot", k, 0.);
    }
    let mut did = Vec::new();
    let mut breaths: Vec<(f64, f64)> = Vec::new();
    let mut crept: Vec<[f64; 2]> = Vec::new();
    // A loop of crawling is only that: laid a cycle longer at either end, and cut out of the middle.
    let mut round = None;
    if c.looped && fresh && moves.last().is_some_and(|m| matches!(m.to, To::Crawl | To::Belly)) {
        return Err("go(\"crawl\") and go(\"belly\") say themselves how long their loop is: give the clip no length, and `speed` and `cycles` here".into());
    }
    for (nth, m) in moves.iter().enumerate() {
        let begin = p.now;
        if p.at == At::Stand || p.at == At::Kneel { p.down = m.knee }
        p.help = m.hands;
        let to = match m.to {
            To::Stand => At::Stand,
            To::Knee => At::Knee,
            To::Kneel => At::Kneel,
            To::Heels => At::Heels,
            To::Fours | To::Crawl => At::Fours,
            To::Lie | To::Belly => At::Front,
            To::Back => At::Back,
            To::Sit => {
                if p.at == At::Stand {
                    // What is behind it to sit on: under where its hips would be, or as near to that as a step or two.
                    let hips = p.stood()[1] + b.size.thigh * 0.98;
                    let top = b.size.high * 1.05;
                    let tall = |x: f32, y: f32| (1..=c.stage.things.len()).filter_map(|k| c.stage.under(k, add(world([x, y, 0.]), [0., 0., top]))).fold(f32::MIN, f32::max);
                    let w = b.size.whole;
                    // Over how much of its depth it is about as high as where it is highest there.
                    let all: Vec<(f32, f32)> = (-24..=40).map(|i| hips + i as f32 * 0.02 * w).filter(|y| *y > p.stood()[1] + 0.05 * w).map(|y| (y, tall(0., y))).collect();
                    let sits = |z: f32| z - floor > 0.12 * w && z - floor <= (b.size.shin + b.size.ankle) * 1.35;
                    let mut found = tall(0., hips);
                    if m.on.is_none() {
                        let mut runs: Vec<(f32, f32, f32)> = Vec::new();
                        for (y, z) in all.iter().filter(|a| sits(a.1)) {
                            match runs.last_mut() { Some(r) if y - r.1 < 0.03 * w && (z - r.2).abs() < 0.07 * w => { r.1 = *y; r.2 = r.2.max(*z) } _ => runs.push((*y, *y, *z)) }
                        }
                        // The skin of the seat reaches behind the hips: they are over its front half, a hand from its edge.
                        let to = |r: &(f32, f32, f32)| hips.clamp((r.0 + 0.10 * w).min((r.0 + r.1) / 2.), (r.1 - 0.06 * w).max((r.0 + r.1) / 2.));
                        runs.retain(|r| r.1 - r.0 > 0.08 * w && (to(r) - hips).abs() <= 0.5 * w);
                        if let Some(r) = runs.iter().min_by(|a, b| (to(a) - hips).abs().total_cmp(&(to(b) - hips).abs())) {
                            found = r.2;
                            p.shift = to(r) - hips;
                            if p.shift.abs() < 0.02 * w { p.shift = 0. }
                        } else if !c.stage.things.is_empty() && found == f32::MIN {
                            // There is something, and not there: it would sit down on the floor before it.
                            let near = c.stage.things.iter().filter_map(|t| { let (lo, hi) = t.mesh.bounds()?; let q = own(mul(add(lo, hi), 0.5)); (sits(hi[2]) && q[1] > -0.1 * w && q[0].abs() < 1.5 * w && q[1] < 2.2 * w).then(|| (t.name.clone(), q)) }).min_by(|a, b| len(a.1).total_cmp(&len(b.1)));
                            if let Some((name, q)) = near {
                                let to = world([0., hips, 0.]);
                                return Err(format!("go(\"sit\"): {name:?} is not behind it: its middle is {:.2} m to its {} and {:.2} m back, and it sits down {:.2} m back. Have the middle of the seat at ({:.2}, {:.2}), or say on=0 for the floor", q[0].abs(), if q[0] > 0. { "left" } else { "right" }, q[1], hips, to[0], to[1]));
                            }
                        }
                    }
                    p.seat = match m.on { Some(z) => z as f32, None if found > f32::MIN => found, None => 0. } - floor;
                    // How much of it there is to either side, for a hand.
                    let y = hips + p.shift;
                    p.wide = SIGN.map(|s| (1..=30).map(|i| i as f32 * 0.02 * w).take_while(|x| (tall(x * s, y) - floor - p.seat).abs() < 0.02 * w).last().unwrap_or(0.));
                    if p.seat > (b.size.shin + b.size.ankle) * 1.35 {
                        return Err(format!("go(\"sit\"): the seat is {:.2} m high, more than legs of {:.2} m sit on", p.seat, b.size.thigh + b.size.shin));
                    }
                    if m.on.is_some_and(|z| z as f32 - floor > 0.05 * b.size.whole) && found == f32::MIN {
                        // Nothing stands there: what it sits on is only as high as said, for its skin to rest on.
                        let at = world([0., p.stood()[1] + b.size.thigh * 1.1, p.seat / 2.]);
                        c.stage.put("seat".into(), seat(at, yaw, [0.55 * b.size.whole, 0.45 * b.size.whole, p.seat]));
                    }
                }
                if p.at == At::Floor || p.at == At::Stand && p.seat < 0.05 * b.size.whole { At::Floor } else { At::Sit }
            }
        };
        let through = way(p.at, to);
        // The seconds shared out as the moves would take them.
        let mut at = p.at;
        let usual: f64 = through.iter().map(|to| { let t = seconds(at, *to); at = *to; t }).sum();
        for step in through {
            let own = seconds(p.at, step);
            p.go(step, m.seconds.map_or(own * b.size.slow, |s| s * own / usual));
        }
        let creeps = matches!(m.to, To::Crawl | To::Belly);
        let turns = creeps && c.looped && nth + 1 == moves.len();
        let (from, cycles) = (p.now, m.cycles + if turns { 2 } else { 0 });
        if m.to == To::Crawl { p.crawl(m.speed as f32, cycles); }
        if m.to == To::Belly { p.belly(m.speed as f32, cycles); crept.push([from, p.now]) }
        if turns { let one = (p.now - from) / cycles as f64; round = Some([from + one, one * m.cycles as f64]) }
        did.push(json!({"go": format!("{:?}", m.to).to_lowercase(), "from": round_to(begin), "to": round_to(p.now)}));
        if m.hold > 0. {
            breaths.push((p.now, p.now + m.hold));
            p.idles(p.now, m.hold);
            p.stay(p.now + m.hold);
        }
    }
    let fps = c.fps as f64;
    let whole = c.length() as f64;
    let have = c.frames.len();
    if fresh && whole + 1e-6 < p.now - 0.5 / fps {
        return Err(format!("go(): its moves take {:.2} s and the clip is {whole:.2} s long: give it no length, or tell the moves their seconds", p.now));
    }
    if fresh && whole > p.now { breaths.push((p.now, whole)); p.idles(p.now, whole - p.now); p.stay(whole) }
    let n = (p.now * fps).round() as usize + 1;
    for part in p.open.iter().map(|o| o.0.clone()).collect::<Vec<_>>() { p.lift(&part, p.now) }
    parts.retain(|p| !p.skin.is_empty());
    let j = Joints::new(f, &parts)?;
    let length = c.fps.recip() * (n - 1) as f32;
    // The floor of it is what it stands on, which may be the top of something.
    let stage = super::stage::Stage { floor: Some(floor), ..c.stage.clone() };
    let lead = (0.3 * b.size.slow * fps).round().max(1.) as usize;
    let ends = p.at == At::Stand;
    // All of it, its hips so far over from where they are planned.
    let make = |over: &[[f32; 2]]| -> Clip {
        let mut frames: Vec<Vec<Trs>> = (0..n).map(|i| {
            let t = i as f64 / fps;
            let breath = breaths.iter().find(|(a, z)| (*a..*z).contains(&t)).map_or(0., |(a, z)| {
                let edge = ((t - a) / 0.6).min((z - t) / 0.6).clamp(0., 1.);
                ((t - a) * std::f64::consts::TAU / (3.6 * b.size.slow)).sin() * edge
            });
            let put = |by: V3| pose(&b, &p, &first, t, breath as f32, &yaw, &world, by);
            let o = put([0.; 3]);
            if over[i] == [0.; 2] { return o }
            // A knee that rests stays where it is: the hips go round it.
            let g = globals(&f.joints, &o);
            let down: Vec<f32> = (0..2).filter(|k| p.rests.iter().any(|r| r.0 == ["knee_l", "knee_r"][*k] && (r.1..=r.2).contains(&t))).map(|k| {
                let v = sub(g[b.legs[k][0]].t, g[b.legs[k][1]].t);
                (dot(v, v) - (v[0] + over[i][0]).powi(2) - (v[1] + over[i][1]).powi(2)).max(0.).sqrt() - v[2]
            }).collect();
            put([over[i][0], over[i][1], if down.is_empty() { 0. } else { down.iter().sum::<f32>() / down.len() as f32 }])
        }).collect();
        // From how it stood, and as it stands at the end, to the bone.
        for i in 0..n {
            let ease = |x: f32| { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) };
            let a = 1. - ease(i as f32 / lead as f32);
            if a > 0. { frames[i] = frames[i].iter().zip(&first).map(|(x, y)| x.mix(y, a)).collect() }
            if ends && n - 1 - i < lead {
                let z = 1. - ease((n - 1 - i) as f32 / lead as f32);
                // The same stance where it now is.
                let goal = moved_to(&b, &first, &g0, &frames[n - 1], &yaw);
                frames[i] = frames[i].iter().zip(&goal).map(|(x, y)| x.mix(y, z)).collect();
            }
        }
        let mut own = Clip { fps: c.fps, stage: c.stage.clone(), frames, ..Clip::default() };
        super::helpers::drive(f, &mut own);
        let of = |t: f64| ((t * fps).round() as usize).min(n - 1);
        let runs: Vec<Stay> = p.rests.iter().filter_map(|(name, a, z)| {
            let part = parts.iter().position(|q| q.name == *name)?;
            let (from, to) = (of(*a), of(*z));
            // What it sits on is what is under it; all else is on the floor.
            let on = if parts[part].kind == Kind::Seat && p.seat > 0.05 * b.size.whole { nearest(&own, f, &j, &parts[part], (from + to) / 2) } else { 0 };
            (from + 1 < to).then_some(Stay { part, on, from, to })
        }).collect();
        touch::settle(f, &mut own, &j, &parts, &stage, &runs, &Touch { parts: &[], start: 0., end: length, fade: 0.2 * b.size.slow as f32, held: Vec::new() }, 3);
        own
    };
    let mut over = vec![[0f32; 2]; n];
    let mut own = make(&over);
    // One that is wide or carries much falls past what holds it where a slighter one would not: its hips go over it.
    for _ in 0..2 {
        if !weigh(&b, &own, &mut over, lead, ends) { break }
        own = make(&over);
    }
    let base = if fresh { 0 } else { have - 1 };
    if fresh { c.frames.clear() } else { c.frames.truncate(have - 1); }
    let laid = [0, 1].map(|k| (0..n).map(|i| along(&p.hands[k], i as f64 / fps, None)[4].clamp(0., 1.)).collect::<Vec<f32>>());
    // Hands on their way, that hang or are on a thigh keep off a wide body; those on the floor are where they rest.
    let rests = [0, 1].map(|k| (0..n).map(|i| along(&p.hands[k], i as f64 / fps, None)[3].clamp(0., 1.)).collect::<Vec<f32>>());
    super::acting::clear::hands(f, &mut own.frames, own.fps, false, [false; 2], |k, i| ((1. - rests[k][i]) * 2.5).min(1.));
    super::lap::on_thighs(f, &b.rest, &mut own.frames, &b.arms, &laid, false, c.fps);
    // One put down on the floor or a seat with its palm flat has its fingers flat there too.
    let down = [0, 1].map(|k| (0..n).map(|i| { let v = along(&p.hands[k], i as f64 / fps, None); v[3].clamp(0., 1.) * v[6].clamp(0., 1.) }).collect::<Vec<f32>>());
    // So they are a moment before it is there and after it has gone: curled as a hand hangs, their ends would come down through a seat's edge first.
    let soon = (0.3 * b.size.slow * fps).ceil() as usize;
    let down = [0, 1].map(|k| (0..n).map(|i| (i.saturating_sub(soon)..(i + soon + 1).min(n)).map(|j| down[k][j] * (2. * (1. - i.abs_diff(j) as f32 / soon as f32)).min(1.)).fold(0f32, f32::max).min(1. - laid[k][i]).max(down[k][i])).collect::<Vec<f32>>());
    super::lap::flat(f, &b.rest, &mut own.frames, &b.arms, down);
    // On its way from a seat to a lap a hand turns over: in its own time, and no elbow springs round on the way.
    let held = [0, 1].map(|k| (0..n).map(|i| laid[k][i].max(rests[k][i])).collect::<Vec<f32>>());
    super::lap::calm(&mut own.frames, &b.arms, &held, 13. * 30. / (c.fps * b.size.slow as f32));
    if let Some([from, long]) = round {
        let (frames, goes) = rounded(f, &own.frames, b.pelvis, from * fps, long * fps);
        (own.frames, c.roam.goes) = (frames, goes);
        // From here on it is as long as that.
        crept.iter_mut().for_each(|w| *w = [0., long]);
        did = vec![json!({"go": format!("{:?}", moves[moves.len() - 1].to).to_lowercase(), "from": 0., "to": round_to(long)})];
    }
    let n = own.frames.len();
    super::feet::helpers(f, &mut own);
    c.frames.append(&mut own.frames);
    c.lap.resize(base, [0.; 2]);
    c.lap.extend((0..n).map(|i| [0, 1].map(|k| if round.is_some() { 0. } else { laid[k].get(i).copied().unwrap_or(0.) })));
    if !c.morphs.is_empty() {
        let last = c.morphs.last().cloned().unwrap_or_default();
        c.morphs.resize(base + n, last);
    }
    // It drags itself along: what lies on the floor goes over it.
    let begin = base as f64 / fps;
    c.roam.borne.extend(crept.iter().map(|w| (w.map(|t| (t + begin) as f32), super::roam::Borne::Belly)));
    c.did.push(json!({"moves": did}));
    Ok(())
}

fn round_to(t: f64) -> f64 { (t * 100.).round() / 100. }

/// So many frames from one on as a loop on its spot, its hips over its root; and how far it goes in that.
fn rounded(f: &Figure, frames: &[Vec<Trs>], pelvis: usize, from: f64, long: f64) -> (Vec<Vec<Trs>>, V3) {
    let last = frames.len() - 1;
    let n = (long.round() as usize).max(2);
    let mut out: Vec<Vec<Trs>> = (0..=n).map(|i| {
        let t = (from + long * i as f64 / n as f64).min(last as f64);
        let k = (t as usize).min(last - 1);
        frames[k].iter().zip(&frames[k + 1]).map(|(a, b)| a.mix(b, (t - k as f64) as f32)).collect()
    }).collect();
    let hips: Vec<V3> = out.iter().map(|p| globals(&f.joints, p)[pelvis].t).collect();
    let d = sub(hips[n], hips[0]);
    let goes = [d[0], d[1], 0.];
    let on = |i: usize| mul(goes, i as f32 / n as f32);
    let mid = mul((0..n).fold([0.; 3], |s, i| add(s, sub(hips[i], on(i)))), 1. / n as f32);
    for (i, p) in out.iter_mut().enumerate() {
        let g = globals(&f.joints, p);
        let to = sub(sub(g[pelvis].t, on(i)), [mid[0] - g[0].t[0], mid[1] - g[0].t[1], 0.]);
        let at = Trs { t: to, ..g[pelvis] };
        p[pelvis] = f.joints[pelvis].parent.map_or(at, |u| at.from(&g[u]));
    }
    // What the floor made a little different goes over into how it begins.
    let first = out[0].clone();
    let soft = (n / 5).clamp(1, 8);
    for (i, p) in out.iter_mut().enumerate().skip(n + 1 - soft) {
        let x = (i + soft - n) as f32 / soft as f32;
        *p = p.iter().zip(&first).map(|(a, b)| a.mix(b, x * x * (3. - 2. * x))).collect();
    }
    (out, goes)
}

/// The thing a part is nearest to in a frame.
fn nearest(c: &Clip, f: &Figure, j: &Joints, part: &Part, i: usize) -> usize {
    let at = Part::at(&part.skin, &j.moves(&globals(&f.joints, &c.frames[i])));
    (1..=c.stage.things.len()).filter_map(|k| Some((at.iter().filter_map(|p| c.stage.from(k, *p, 0.5 * j.size)).map(|o| o.far).min_by(f32::total_cmp)?, k))).min_by(|a, b| a.0.total_cmp(&b.0)).map_or(0, |x| x.1)
}

/// A plain block to sit on.
fn seat(at: V3, yaw: Q, size: V3) -> relay_mesh::Mesh {
    let p: Vec<V3> = (0..8).map(|i| add(at, turn(yaw, std::array::from_fn(|k| (if i >> k & 1 == 1 { 0.5 } else { -0.5 }) * size[k])))).collect();
    relay_mesh::Mesh::from_triangles(p, &[[0, 2, 1], [1, 2, 3], [4, 5, 6], [5, 7, 6], [0, 1, 4], [1, 5, 4], [2, 6, 3], [3, 6, 7], [0, 4, 2], [2, 4, 6], [1, 3, 5], [3, 7, 5]])
}

/// The pose it began in, moved over the ground to where it now stands.
fn moved_to(b: &Body, first: &[Trs], g0: &[Trs], last: &[Trs], yaw: &Q) -> Vec<Trs> {
    let g = globals(&b.f.joints, last);
    let mid = |g: &[Trs]| lerp(g[b.legs[0][2]].t, g[b.legs[1][2]].t, 0.5);
    let (a, z) = (mid(g0), mid(&g));
    let turned = qmul(super::whole::yaw_of(qmul(g[b.pelvis].r, inv(b.rest[b.pelvis].r))), inv(*yaw));
    let mut out = g0.to_vec();
    for (k, o) in out.iter_mut().enumerate().skip(1) {
        let d = sub(g0[k].t, a);
        *o = Trs { t: add(turn(turned, d), [z[0], z[1], a[2]]), r: norm(qmul(turned, g0[k].r)), s: g0[k].s };
    }
    out[0] = g[0];
    let mut p = locals(&b.f.joints, &out);
    p[0] = first[0];
    p
}

/// Adds to how far its hips go over so that its middle is above what carries it; false where it is already.
fn weigh(b: &Body, own: &Clip, over: &mut [[f32; 2]], lead: usize, ends: bool) -> bool {
    let n = over.len();
    // Where it stood, and where it will, are its own.
    let near = |i: usize| super::fitted::ease((i as f32 / lead as f32).min(1.));
    carried(b.f, own, &b.rest, b.size.whole, b.size.slow, over, lead, &|i| near(i) * if ends { near(n - 1 - i) } else { 1. })
}

/// The same of anyone so tall and so slow; `may`: how much its hips may go, a frame.
#[allow(clippy::too_many_arguments)]
pub(super) fn carried(f: &Figure, own: &Clip, rest: &[Trs], w: f32, slow: f64, over: &mut [[f32; 2]], lead: usize, may: &dyn Fn(usize) -> f32) -> bool {
    let n = over.len();
    let off = super::sense::leans(f, own, rest);
    let mut need = vec![[0f32; 2]; n];
    // Past it for a moment it is on its way to the next thing that holds it, as anyone is.
    let (past, long) = (|i: usize| off[i].is_some_and(|o| o.0 > 0.045 * w), (0.2 * slow as f32 * own.fps).ceil() as usize);
    let mut i = 0;
    while i < n {
        let to = (i..n).find(|k| !past(*k)).unwrap_or(n);
        if to - i >= long { for k in i..to { if let Some((far, way)) = off[k] { let far = far - 0.025 * w; need[k] = [-way[0] * far, -way[1] * far] } } }
        i = to.max(i + 1);
    }
    let much = |v: &[f32; 2]| v[0].hypot(v[1]);
    if need.iter().all(|v| much(v) == 0.) { return false }
    let r = lead as i64 / 2 + 1;
    let at = |i: i64| i.clamp(0, n as i64 - 1) as usize;
    let most: Vec<[f32; 2]> = (0..n as i64).map(|i| (-r..=r).map(|k| need[at(i + k)]).fold([0.; 2], |a, b| if much(&b) > much(&a) { b } else { a })).collect();
    for (i, o) in over.iter_mut().enumerate() {
        let (mut sum, mut all) = ([0f32; 2], 0f32);
        for k in -r..=r { let (m, v) = ((r + 1 - k.abs()) as f32, most[at(i as i64 + k)]); all += m; for a in 0..2 { sum[a] += v[a] * m } }
        let much = may(i);
        for a in 0..2 { o[a] += sum[a] / all * much }
    }
    true
}

/// How much a person's leg weighs on its own side ([`Size::pull`]).
const PULL: f32 = 0.0217;

/// Up to this share of its length a leg goes just where its foot is asked for, off the floor.
const EASY: f32 = 0.95;

/// One moment of the plan as a pose.
#[allow(clippy::too_many_arguments)]
fn pose(b: &Body, p: &Plan, first: &[Trs], t: f64, breath: f32, yaw: &Q, world: &dyn Fn(V3) -> V3, over: V3) -> Vec<Trs> {
    let (f, s) = (b.f, &b.size);
    let x = |a: V3, d: f32| axis(a, d.to_radians());
    let mut o: Vec<Trs> = f.rest();
    o[0] = first[0];
    // A root that turned or went somewhere stays there; the pelvis is put in the world.
    let hips = along(&p.hips, t, None);
    let [lean, turned, tip, back, wrung] = along(&p.trunk, t, None);
    let [look, aside] = along(&p.look, t, None);
    let q = qmul(*yaw, qmul(x([0., 0., 1.], turned), qmul(x([0., 1., 0.], tip), x([1., 0., 0.], lean))));
    let mid = lerp(b.rest[b.legs[0][0]].t, b.rest[b.legs[1][0]].t, 0.5);
    let g = Trs { t: add(add(world(hips), over), turn(q, sub(b.rest[b.pelvis].t, mid))), r: norm(qmul(q, b.rest[b.pelvis].r)), s: [1.; 3] };
    let up = f.joints[b.pelvis].parent.map(|u| globals(&f.joints[..=u], &o[..=u])[u]);
    o[b.pelvis] = up.map_or(g, |u| g.from(&u));
    let n = b.spine.len().max(1) as f32;
    for &j in &b.spine {
        super::act::give(&b.rest, &mut o, j, qmul(x([0., 0., 1.], (wrung - turned * 1.4) / n), qmul(x([0., 1., 0.], -tip * 1.2 / n), x([1., 0., 0.], (back - breath * 1.6) / n))));
    }
    // It looks where it goes, not where its chest does.
    let all = lean + back;
    for &j in &b.neck {
        let much = b.neck.len() as f32;
        super::act::give(&b.rest, &mut o, j, qmul(x([0., 0., 1.], aside / much), x([1., 0., 0.], ((look - all).clamp(-62., 45.) + breath * 0.8) / much)));
    }
    // The arms hang from wherever the shoulders are, a little with the chest.
    for (k, arm) in b.arms.iter().enumerate() {
        let g = globals(&f.joints, &o);
        let along_rest = sub(b.rest[arm[1]].t, b.rest[arm[0]].t);
        let down = between(along_rest, [0.13 * SIGN[k], 0.02 - (all / 90.).clamp(-0.3, 0.6) * 0.12, -1.]);
        let flat = (all.abs() / 90.).min(1.);
        let hung = norm(qmul(qmul(*yaw, down), b.rest[arm[0]].r));
        let with = norm(qmul(qmul(g[f.joints[arm[0]].parent.unwrap_or(0)].r, inv(b.rest[f.joints[arm[0]].parent.unwrap_or(0)].r)), qmul(down, b.rest[arm[0]].r)));
        turned_to(f, &mut o, arm[0], slerp(with, hung, 0.65 + 0.25 * flat), 1.);
        super::act::give(&b.rest, &mut o, arm[1], qmul(inv(down), qmul(x([1., 0., 0.], -14.), down)));
    }
    // The legs: an ankle where its foot has it, the knee the way a knee goes.
    let left = turn(*yaw, [1., 0., 0.]);
    for (k, leg) in b.legs.iter().enumerate() {
        let v = along(&p.feet[k], t, None);
        let drawn = if p.out[k].is_empty() { 0. } else { along(&p.out[k], t, None)[0].clamp(0., 1.) };
        let g = globals(&f.joints, &o);
        let (hip, mut ankle) = (g[leg[0]].t, world([v[0], v[1], v[2]]));
        let d = unit(sub(ankle, hip));
        // A foot in the air is not reached for with a leg pulled straight: from bent to that a knee goes in one frame.
        let (all, name) = (s.thigh + s.shin, ["foot_l", "foot_r"][k]);
        let much = len(sub(ankle, hip)) / all;
        if much > EASY {
            let off = p.rests.iter().filter(|r| r.0 == name).map(|r| (r.1 - t).max(t - r.2).max(0.)).fold(f64::MAX, f64::min);
            let less = EASY + (0.999 - EASY) * (1. - (-(much - EASY) / (0.999 - EASY)).exp());
            ankle = add(hip, mul(d, all * (much + (less - much) * super::fitted::ease((off / (0.12 * s.slow)) as f32))));
        }
        let out = turn(*yaw, [0.10 * SIGN[k], 0., 0.]);
        let pole = add(cross(d, left), out);
        let pole = if drawn > 0. { lerp(pole, turn(*yaw, [SIGN[k], -0.35, -0.10]), drawn) } else { pole };
        let pole = add(hip, mul(pole, 20. * s.whole));
        // Turned about its left first, as a hip and a knee turn: straight from how they hang to how a deep
        // squat has them there is no one shortest way.
        let (a, b_) = (s.thigh, s.shin);
        let far = len(sub(ankle, hip)).clamp((a - b_).abs() + 1e-3, (a + b_) * 0.9995);
        let x_ = (a * a - b_ * b_ + far * far) / (2. * far);
        let side = unit(sub(sub(pole, hip), mul(d, dot(sub(pole, hip), d))));
        let knee = add(hip, add(mul(d, x_), mul(side, (a * a - x_ * x_).max(0.).sqrt())));
        for (j, way) in [(leg[0], sub(knee, hip)), (leg[1], sub(ankle, knee))] {
            let w = turn(inv(*yaw), way);
            turned_to(f, &mut o, j, qmul(qmul(*yaw, axis([1., 0., 0.], w[1].atan2(-w[2]))), b.rest[j].r), 1.);
        }
        if drawn > 0. { belly::drawn(b, &mut o, k, sub(knee, hip), sub(ankle, knee), drawn) }
        bend(f, &mut o, *leg, ankle, Some(pole), 1., 0.);
        // Its own way out at rest, tipped about its left.
        let worn = |t: f32| s.soles[k].worn(t as f64) as f32;
        turned_to(f, &mut o, leg[2], qmul(qmul(*yaw, x([1., 0., 0.], worn(v[3]))), b.rest[leg[2]].r), 1.);
        if let Some(toe) = b.toes[k] {
            turned_to(f, &mut o, toe, qmul(qmul(*yaw, x([1., 0., 0.], worn(v[4]))), b.rest[toe].r), 1.);
        }
        if drawn > 0. { belly::edge(b, &mut o, k, yaw, drawn) }
    }
    let flat = if p.belly.is_empty() { 0. } else { along(&p.belly, t, None)[0].clamp(0., 1.) };
    for (k, arm) in b.arms.iter().enumerate() {
        let v = along(&p.hands[k], t, None);
        let g = globals(&f.joints, &o);
        let chest = f.joints[arm[0]].parent.map_or(STILL, |c| qmul(g[c].r, inv(b.rest[c].r)));
        let elbow = add(g[arm[0]].t, turn(chest, mul(lerp(lerp([1.1 * SIGN[k], 1.6, -0.9], [2. * SIGN[k], 0.35, -0.3], ((-all - 25.) / 25.).clamp(0., 1.)), [1.6 * SIGN[k], -0.55, -0.55], flat), s.whole * 3.)));
        let palm = super::parts::palm(f, &b.rest, arm[2]);
        // Laid on a thigh: over it, the fingers down along it toward the knee.
        let [_, knee, _] = b.legs[k];
        let (a, z) = (g[b.legs[k][0]].t, g[knee].t);
        let on = unit(sub(z, a));
        let front = unit(cross(on, turn(*yaw, [1., 0., 0.])));
        let thick = s.lap[0] + (s.lap[1] - s.lap[0]) * ((v[5] - 0.4) / 0.4).clamp(0., 1.) + s.palm;
        let spot = add(add(add(lerp(a, z, v[5]), mul(front, thick)), mul(on, -0.07 * s.whole)), turn(*yaw, [0.3 * s.lap[0] * SIGN[k], 0., 0.]));
        for (much, to, out, ahead, flat) in [(v[4], spot, front, on, 1.), (v[3], world([v[0], v[1], v[2]]), [0., 0., 1.], turn(*yaw, [0.10 * -SIGN[k], -1., 0.]), v[6].clamp(0., 1.))] {
            if much <= 1e-3 { continue }
            let mut there = o.clone();
            there[arm[2]].r = f.joints[arm[2]].rest.r;
            // An arm that lies along the way its elbow is sent has none to bend to, and flips as it goes by that: there it goes up and back.
            let elbow = {
                let from = g[arm[0]].t;
                let (line, way) = (unit(sub(to, from)), unit(sub(elbow, from)));
                let near = super::fitted::ease(((dot(line, way).abs() - 0.8) / 0.2).clamp(0., 1.));
                if near > 0. {
                    let side = |v: V3| sub(v, mul(line, dot(v, line)));
                    add(from, mul(add(side(way), mul(side(turn(*yaw, unit([0.35 * SIGN[k], 0.5, 1.]))), 0.8 * near)), s.whole * 3.))
                } else { elbow }
            };
            bend(f, &mut there, *arm, to, Some(elbow), 1., 0.02);
            if let Some(palm) = palm {
                // From how palm and fingers lie at rest to how they are to lie.
                let fingers = (0..f.joints.len()).find(|j| f.joints[*j].parent == Some(arm[2]) && plain(&f.joints[*j].name).starts_with("middle")).map_or(sub(b.rest[arm[2]].t, b.rest[arm[1]].t), |m| sub(b.rest[m].t, b.rest[arm[2]].t));
                // On a thigh the hand goes on as its arm comes to it, and no wrist is bent back to point at the knee.
                let ahead = if out == front { let g = globals(&f.joints, &there); add(mul(ahead, 0.6), unit(sub(g[arm[2]].t, g[arm[1]].t))) } else { ahead };
                let q = lay(palm, fingers, mul(out, -1.), ahead);
                turned_to(f, &mut there, arm[2], qmul(q, b.rest[arm[2]].r), flat);
                let side = unit(sub(fingers, mul(palm, dot(fingers, palm))));
                super::elbow::hinged(f, &b.rest, &mut there, *arm, mul(cross(palm, side), SIGN[k]), elbow);
            }
            for &j in arm { o[j].r = slerp(o[j].r, there[j].r, much) }
        }
    }
    o
}

/// The turn that takes one way and another across it to two others.
fn lay(a: V3, b: V3, to_a: V3, to_b: V3) -> Q {
    let q = between(a, to_a);
    let side = |v: V3| sub(v, mul(unit(to_a), dot(v, unit(to_a))));
    let (u, v) = (unit(side(turn(q, b))), unit(side(to_b)));
    let r = axis(unit(to_a), dot(cross(u, v), unit(to_a)).atan2(dot(u, v)));
    norm(qmul(r, q))
}
