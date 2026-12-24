//! Onto a ledge and off it. Up: a crouch and a jump if it is out of reach, the hands hook over the edge, the
//! feet come against the wall and take the swing; then the back and the arms pull while the feet walk up, the
//! chest goes over the edge as the hands turn from pulling to pushing, one foot comes up beside a hand and that
//! leg lifts the rest. A low one is only the second half of it. Down: the legs hang long, the hands let go, the
//! ball of the foot meets the floor and the knees take the fall.

use super::super::acting::doll::SIGN;
use super::super::math::Trs;
use super::body::{key, put, Hold, Part, Step, HANG};
use super::ladder::elbow;
use super::{build, hold, Borne, How, Made, Roam, Roamed, Scene};
use crate::recipe::Ease;
use crate::rig::acting::Event;
use relay_mesh::math::V3;
use serde_json::json;

pub const G: f64 = 9.81;

/// The ledge, and how a body hangs from it.
struct Edge<'a> {
    s: &'a Scene<'a>,
    /// Its face, how high its top is, and how high the hips are that hang from it.
    plane: f32,
    top: f32,
    hips: f32,
    hook: [Option<hold::Taken>; 2],
    flat: [Option<hold::Taken>; 2],
}

const APART: f32 = 0.23;

impl Edge<'_> {
    fn hand(&self, k: usize, x: f32, from: f64, to: f64) -> Hold {
        let size = self.s.d.size;
        let at = self.hook[k].map_or(Trs { t: [x, self.plane + 0.03 * size, self.top - 0.06 * size], r: super::super::math::STILL, s: [1.; 3] }, |h| h.at.at([x, self.plane, self.top]));
        Hold { bent: 1., over: [0., 0.10 * size, 0.07 * size], fingers: self.hook[k].map(|h| (h.shut, h.open)), ..Hold::new(from, to, at, elbow(k)) }
    }

    /// Flat on the top, to push.
    fn palm(&self, k: usize, from: f64, to: f64) -> Hold {
        let size = self.s.d.size;
        let p = [SIGN[k] * (APART + 0.02) * size, self.plane - 0.12 * size, self.top];
        let at = self.flat[k].map_or(Trs { t: p, r: super::super::math::STILL, s: [1.; 3] }, |h| h.at.at(p));
        Hold { bent: 1., over: [0., 0., 0.06 * size], fingers: self.flat[k].map(|h| (h.shut, h.open)), ..Hold::new(from, to, at, [0.30 * SIGN[k], 0.90, 0.38]) }
    }

    /// A foot against the face, so far under the hips.
    fn foot(&self, k: usize, x: f32, z: f32, from: f64, to: f64) -> Hold {
        let size = self.s.d.size;
        Hold { bent: 12., over: [0., 0.07 * size, 0.], ..Hold::new(from, to, hold::wall(self.s, k, [x, self.plane, z], 48., 14.), [0.75 * SIGN[k], -0.65, 0.12]) }
    }

    /// As long as its legs are, not as big as it is: a child's are short for it.
    fn hung(&self, k: usize) -> f32 { self.hips - if k == 0 { 0.797 } else { 0.718 } * self.s.d.leg }

    /// Once from arm to arm and back in so long, from `from` on.
    fn sways(&self, p: &mut Part, from: f64, long: f64) {
        let size = self.s.d.size;
        for (u, x, z) in [(0., 0., 0.), (0.25, 0.014, -0.006), (0.5, 0.002, 0.004), (0.75, -0.014, -0.005)] {
            let t = from + u * long;
            self.still(p, t, x * size, z * size);
            key(&mut p.pelvis, t, [6., x * 130., 1. + x * 200.]);
            key(&mut p.chest, t + 0.03 * long, [-3. + if z > 0. { 3. } else { 0. }, -x * 150., -1. - x * 160.]);
            key(&mut p.head, t + 0.06 * long, [-20. + z * 300., x * 420., 0.]);
            for k in 0..2 { key(&mut p.shoulder[k], t, [15. + x * SIGN[k] * 220., 0.]) }
        }
    }

    /// As it hangs, the trunk and all.
    fn still(&self, p: &mut Part, t: f64, x: f32, z: f32) {
        let size = self.s.d.size;
        key(&mut p.hips, t, [x, self.plane + 0.33 * size, self.hips + z]);
        key(&mut p.pelvis, t, [6., 0., 1.]);
        key(&mut p.chest, t, [-3., 0., -1.]);
        key(&mut p.head, t, [-20., 0., 0.]);
        (0..2).for_each(|k| key(&mut p.shoulder[k], t, [15., 0.]));
    }
}

/// Fallen freely for a while: keys along the way, from a height and with a speed up.
pub fn thrown(p: &mut Part, t0: f64, seconds: f64, from: V3, to: V3, up: f64) {
    for i in 0..=8 {
        let x = i as f64 / 8.;
        let t = x * seconds;
        let at = relay_mesh::math::lerp(from, to, x as f32);
        put(&mut p.hips, t0 + t, [at[0], at[1], from[2] + (up * t - 0.5 * G * t * t) as f32], if i < 8 { Ease::Linear } else { Ease::Smooth });
    }
}

pub fn quiet(p: &mut Part, t: f64) {
    (0..2).for_each(|k| { key(&mut p.arm[k], t, HANG); key(&mut p.shoulder[k], t, [0.; 2]); key(&mut p.wrist[k], t, [8., 0., 14.]) });
    key(&mut p.pelvis, t, [0.; 3]);
    key(&mut p.chest, t, [2., 0., 0.]);
    key(&mut p.head, t, [2., 0., 0.]);
}

pub fn ledge(s: &Scene, r: &Roam) -> Result<Made, String> {
    let d = s.d;
    let size = d.size;
    let w = d.slow;
    let (hangs, pulls, drops, shimmies) = (r.how == How::Hang, r.how == How::PullUp, r.how == How::Drop, r.how == How::Shimmy);
    let word = match r.how { How::Hang => "hang", How::PullUp => "pull_up", How::Drop => "drop", How::Shimmy => "shimmy", _ => "mantle" };
    if s.looped && !(hangs || shimmies) { return Err(format!("climb({word:?}) is done once: clip(…) without loop=True")) }
    if !s.looped && shimmies { return Err("climb(\"shimmy\") goes round and round: clip(…, loop=True), and travel=True for the root to go with it".into()) }
    let top = r.high.unwrap_or(2.35 * f64::from(size)) as f32;
    let stand = d.mid[2] * 0.985;
    let shoulder = (0..2).filter_map(|k| d.arms[k].map(|a| d.rest[a[0]].t[2])).fold(1.4 * size, f32::max) - d.mid[2];
    let long = d.long(0);
    let hook = [0, 1].map(|k| hold::hooked(s, k));
    let flat = [0, 1].map(|k| hold::flat(s, k, 48.));
    let wrist = hook[0].map_or(-0.05 * size, |h| h.at.at([0.; 3]).t[2]);
    // Its arms not quite straight, the shoulders drawn up to them.
    let hips = top + wrist - 0.955 * long - shoulder - 0.025 * size;
    let ends = [0, 1].map(|k| d.soles[k].under(9).iter().map(|p| p[1]).fold((f32::MAX, f32::MIN), |(a, b), y| (a.min(y), b.max(y))));
    let start = s.feet[0];
    let toes = [0, 1].map(|k| -(start[k].0[1] + ends[k].0)).into_iter().fold(0f32, f32::max);
    // How far off the floor its shoulders must come to have hold of it.
    let lift = top + wrist - (stand + shoulder + 0.05 * size + 0.97 * long);
    // Where its arms would be all but straight it hops, as one does, and does not lie on the wall to have it.
    let jump = if top < 1.32 * size || pulls || drops || lift < -0.13 * size { 0. } else { f64::from(lift.max(0.035 * size)) };
    // Down for the jump as much as it needs, the arms back, from a step off the wall; a reach needs none.
    let need = (jump / (0.5 * f64::from(size))).min(1.) as f32;
    let plane = -(toes + (0.13 + if jump > 0. { 0.10 + 0.10 * need } else if top > 1.32 * size { 0.05 } else { 0. }) * size);
    let e = Edge { s, plane, top, hips, hook, flat };
    let hung = hips - 0.843 * d.leg;
    let (most, least) = (top - lift + 0.52 * size, 0.55 * size);
    if (hangs || pulls || shimmies || drops) && hung < 0.03 * size { return Err(format!("climb({word:?}): from {top:.2} m it stands on the floor: `high` from {:.2} m, or climb(\"mantle\", high={top:.2})", top - hung + 0.03 * size)) }
    if (r.how == How::Mantle || hangs && !s.looped) && top > most { return Err(format!("climb({word:?}): {top:.2} m is higher than it can jump and take hold of, {most:.2} m: a ladder, or start under it hanging with climb(\"pull_up\")")) }
    if top < least { return Err(format!("climb({word:?}): {top:.2} m is a step, not a ledge: walk(over=…), or `high` from {least:.2} m")) }
    let low = top < 1.32 * size;

    let mut p = Part::new(0.);
    p.calm = 0.08 * w;
    let mut events: Vec<Event> = Vec::new();
    let mut say = |name: &str, t: f64, j: Option<usize>| events.push(Event { name: name.into(), t: t as f32, long: None, bone: j.map(|j| d.f.joints[j].name.clone()) });
    let hands = |k: usize| d.arms[k].map(|a| a[2]);
    let feet = |k: usize| Some(d.legs[k][2]);
    let mut borne = Vec::new();
    let mut stands = None;
    let end;
    if s.looped && hangs {
        // A breath and a half, the weight going from arm to arm.
        end = r.seconds.unwrap_or(4. * w);
        p.round = true;
        for k in 0..2 { p.holds[k].push(e.hand(k, SIGN[k] * APART * size, 0., end)); p.holds[2 + k].push(e.foot(k, SIGN[k] * 0.13 * size, e.hung(k), 0., end)) }
        e.sways(&mut p, 0., end);
        borne.push(([0., end as f32], Borne::Hands));
    } else if shimmies {
        // The hand on that side, its foot, the body over; then the other foot and the other hand.
        let lead = usize::from(r.way == "right");
        let m = SIGN[lead];
        let far = 0.36 * size;
        end = r.speed.map_or(1.25 * w, |v| f64::from(far) / v);
        if !(0.7 * w..=3.5 * w).contains(&end) { return Err(format!("climb(\"shimmy\") `speed` is {:.2} to {:.2} m/s for this body", f64::from(far) / (3.5 * w), f64::from(far) / (0.7 * w))) }
        (p.round, p.goes) = (true, [m * far, 0., 0.]);
        p.root = vec![(0., [0.; 3], Ease::Smooth)];
        let on = |a: f64, b: f64| [a * end, b * end];
        for (limb, [off, lands]) in [(lead, on(0.03, 0.30)), (2 + lead, on(0.14, 0.42)), (3 - lead, on(0.54, 0.82)), (1 - lead, on(0.52, 0.80))] {
            let k = limb % 2;
            // Held from where it lands to where it leaves in the next.
            let gone = |x: f32| x + m * far;
            let h = if limb < 2 { e.hand(k, gone(SIGN[k] * (APART - 0.02) * size), lands, off + end) } else { e.foot(k, gone(SIGN[k] * 0.13 * size), e.hung(k), lands, off + end) };
            p.holds[limb].push(h);
            say(if limb < 2 { "grab" } else { "footstep" }, lands, if limb < 2 { hands(k) } else { feet(k) });
        }
        // Away first from where it goes, then swung after it, lowest as it hangs by one hand.
        for (u, x, z, tip) in [(0.02, 0.02, 0.0, 0.), (0.18, 0.10, -0.022, 4.), (0.42, 0.44, -0.008, 5.), (0.68, 0.88, -0.026, -4.), (0.88, 0.99, -0.004, -2.)] {
            let t = u * end;
            e.still(&mut p, t, m * x * far, z * size);
            key(&mut p.pelvis, t, [6., 0., m * tip]);
            key(&mut p.chest, t + 0.04 * end, [-3., m * tip * 1.3, -m * tip * 0.9]);
            key(&mut p.head, t, [-12., m * 34., 0.]);
            for k in [0, 1] { key(&mut p.shoulder[k], t, [15. + if (u < 0.3) == (k == lead) && u < 0.8 { 5. } else { -3. }, 0.]) }
        }
        borne.push(([0., end as f32], Borne::Hands));
    } else if drops {
        // The feet come off, the legs hang long, the hands let go.
        let let_go = 0.46 * w;
        for k in 0..2 { p.holds[k].push(e.hand(k, SIGN[k] * APART * size, -1., let_go + 0.03 * w * k as f64)); p.holds[2 + k].push(Hold { loose: true, near: 0.24 * w, over: [0., 0.05 * size, 0.], ..e.foot(k, SIGN[k] * 0.13 * size, e.hung(k), -1., (0.12 + 0.05 * k as f64) * w) }) }
        e.still(&mut p, 0., 0., 0.);
        let back = plane + 0.36 * size;
        key(&mut p.hips, 0.16 * w, [0., plane + 0.34 * size, hips + 0.02 * size]);
        let from = [0., back, hips - 0.012 * size];
        // It meets the floor on the balls of its feet, the knees a little bent.
        let meet = stand * 0.975 + 0.045 * size;
        let fall = f64::from(from[2] - meet).max(0.);
        if fall > 3.2 * f64::from(size) { return Err(format!("climb(\"drop\"): a fall of {fall:.1} m is more than legs take: `high` up to {:.1} m", top + 3.2 * size - fall as f32)) }
        let air = (2. * fall / G).sqrt().max(0.10 * w);
        let land = let_go + air;
        let there = [0., back + 0.20 * size + 0.06 * fall as f32, meet];
        if fall > 0.05 * f64::from(size) { thrown(&mut p, let_go, air, from, there, 0.) } else { key(&mut p.hips, let_go, from); key(&mut p.hips, land, there) }
        let deep = (0.10 * size + 0.115 * fall as f32).min(0.46 * size);
        let give = (0.16 + 0.05 * fall.sqrt()) * w;
        let rise = land + give + (0.42 + 0.16 * fall) * w;
        end = rise + 0.35 * w;
        key(&mut p.hips, land + give, [0., there[1] + 0.3 * deep, stand - deep]);
        key(&mut p.hips, rise, [0., there[1] - 0.01 * size, stand * 1.003]);
        key(&mut p.hips, end, [0., there[1], stand]);
        let at = there[1] - d.mid[1];
        for k in 0..2 {
            let (x, yaw) = s.feet[1][k];
            let st = Step { yaw, ..Step::new(0., 1., [x[0] * 1.15, x[1] + at, 0.]) };
            let h = st.flat(d, k);
            // Ball first, the heel after it.
            let q = super::super::math::qmul(h.r, super::body::deg(super::body::LEFT, 26.));
            let [by, up] = d.soles[k].roll(26.);
            let ball = Trs { t: relay_mesh::math::add(h.t, super::super::math::turn(h.r, [0., by, up - d.soles[k].roll(0.)[1]])), r: super::super::math::norm(q), s: [1.; 3] };
            let near = (air * 0.8).min(0.26 * w);
            p.holds[2 + k].push(Hold { near, bent: 24., ..Hold::new(land, land, ball, [0.22 * SIGN[k], -1., 0.]) });
            p.holds[2 + k].push(Hold::new(land + 0.09 * w, end + 1., h, [0.30 * SIGN[k], -1., 0.]));
            say("footstep", land, feet(k));
            // Hung long, then drawn up a little to be ready.
            key(&mut p.leg[k], 0., [18., 8., 0., 40., 10.]);
            key(&mut p.leg[k], let_go - 0.05 * w, [4., 3., 0., 10., 32.]);
            key(&mut p.leg[k], let_go + 0.5 * air, [20., 6., 4., 30., 24.]);
            key(&mut p.leg[k], land, [14., 5., 4., 20., 20.]);
            // Up from the edge and out, then down past the knees, and to its side.
            let low = (deep / (0.46 * size)).min(1.);
            key(&mut p.arm[k], let_go, [150., 14., 0.95, 10.]);
            key(&mut p.arm[k], let_go + (0.10 * w).min(0.5 * air), [140., 30., 0.72, 16.]);
            key(&mut p.arm[k], land - 0.01 * w, [70., 46., 0.68, 26.]);
            key(&mut p.arm[k], land + give, [30. + 20. * low, 34. + 14. * low, 0.84, 26.]);
            key(&mut p.arm[k], rise, [-6., 14., 0.95, 10.]);
            key(&mut p.wrist[k], land, [-10., 0., 14.]);
            key(&mut p.shoulder[k], let_go, [15., 0.]);
            key(&mut p.shoulder[k], land + 0.4 * give, [-4., 3.]);
        }
        let low = (deep / (0.46 * size)).min(1.);
        key(&mut p.pelvis, let_go, [0., 0., 0.]);
        key(&mut p.chest, let_go, [-4., 0., 0.]);
        key(&mut p.head, 0.2 * w, [6., 24., 0.]);
        key(&mut p.head, let_go + 0.3 * air, [34., 0., 0.]);
        key(&mut p.pelvis, land, [8., 0., 0.]);
        key(&mut p.chest, land, [6., 0., 0.]);
        key(&mut p.pelvis, land + give * 1.05, [14. + 26. * low, 2., 0.]);
        key(&mut p.chest, land + give * 1.25, [14. + 20. * low, 2., 0.]);
        key(&mut p.head, land + give, [24., 0., 0.]);
        key(&mut p.pelvis, rise, [-1., 0., 0.]);
        key(&mut p.chest, rise + 0.05 * w, [-1., 0., 0.]);
        key(&mut p.head, rise, [-4., 0., 0.]);
        quiet(&mut p, end);
        borne.push(([0., let_go as f32], Borne::Hands));
        borne.push(([let_go as f32, land as f32], Borne::Air));
        for (t, y) in [(let_go, 0.), (land + give, at)] { key(&mut p.root, t, [0., y, 0.]) }
    } else {
        let can_hang = hung >= 0.03 * size;
        // ---- to the edge
        let mut t = 0.;
        let foot = |k: usize| Step { yaw: start[k].1, ..Step::new(0., 1., start[k].0) }.flat(d, k);
        let mid = d.mid[1];
        let mut on = [0f64; 2];
        let mut caught = 0.;
        if !pulls {
            quiet(&mut p, 0.);
            key(&mut p.hips, 0., [0., mid, stand]);
            key(&mut p.head, 0.22 * w, [if low { 22. } else { -24. }, 0., 0.]);
            if jump > 0.02 * f64::from(size) {
                let (crouch, off) = (0.42 * w, 0.66 * w);
                key(&mut p.hips, crouch, [0., mid + 0.05 * size, stand - (0.10 + 0.20 * need) * size]);
                key(&mut p.pelvis, crouch, [14. + 18. * need, 0., 0.]);
                key(&mut p.chest, crouch, [10. + 8. * need, 0., 0.]);
                key(&mut p.head, crouch, [-28., 0., 0.]);
                let up = (2. * G * (jump + 0.05 * f64::from(size))).sqrt();
                let air = up / G * 0.94;
                let tall = stand + 0.055 * size;
                thrown(&mut p, off, air, [0., mid - 0.03 * size, tall], [0., plane + 0.24 * size, 0.], up);
                (0..2).for_each(|k| {
                    key(&mut p.arm[k], crouch - 0.03 * w, [-38. - 20. * need, 12., 0.93, 8.]);
                    key(&mut p.arm[k], off - 0.12 * w, [30., 12., 0.62, 14.]);
                    key(&mut p.arm[k], off + 0.02 * w, [112., 10., 0.55, 16.]);
                    key(&mut p.arm[k], off + 0.7 * air, [168., 6., 0.94, 8.]);
                    key(&mut p.shoulder[k], off + 0.5 * air, [16., 0.]);
                    key(&mut p.leg[k], off, [-6., 3., 2., 6., 42.]);
                    key(&mut p.leg[k], off + 0.7 * air, [if k == 1 { 14. } else { 6. }, 14., 18., if k == 1 { 50. } else { 30. }, 24.]);
                });
                key(&mut p.pelvis, off, [-3., 0., 0.]);
                key(&mut p.chest, off, [-7., 0., 0.]);
                caught = off + air;
                on = [caught, caught + 0.02 * w];
                for k in 0..2 {
                    // Flat until the legs push, then up on the ball and off.
                    let h = foot(k);
                    let q = super::super::math::norm(super::super::math::qmul(h.r, super::body::deg(super::body::LEFT, 38.)));
                    let [by, up] = d.soles[k].roll(38.);
                    let ball = Trs { t: relay_mesh::math::add(h.t, super::super::math::turn(h.r, [0., by, up - d.soles[k].roll(0.)[1]])), r: q, s: [1.; 3] };
                    p.holds[2 + k].push(Hold { out: [0.18 * SIGN[k], -1., 0.], ..Hold::new(-1., off - 0.17 * w, h, [0.; 3]) });
                    p.holds[2 + k].push(Hold { loose: true, near: 0.16 * w, bent: 36., ..Hold::new(off, off, ball, [0.12 * SIGN[k], -1., 0.]) });
                }
                say("jump", off, None);
                borne.push(([off as f32, caught as f32], Borne::Air));
            } else {
                // It has it from where it stands.
                // One at its chest takes longer: the hands go up before it, then over.
                let chest = f64::from(((top / size - 0.95) / 0.3).clamp(0., 1.));
                on = if low { [(0.34 + 0.20 * chest) * w, (0.42 + 0.20 * chest) * w] } else { [0.52 * w, 0.62 * w] };
                caught = on[1];
                for k in 0..2 { p.holds[2 + k].push(Hold { out: [0.18 * SIGN[k], -1., 0.], over: [0., 0.06 * size, 0.], ..Hold::new(-1., caught + if can_hang && !low { 0.09 * (1 - k) as f64 - 0.02 } else { 0.14 + 0.32 * (1 - k) as f64 } * w, foot(k), [0.; 3]) }) }
                // Up past its own chest and then over.
                (0..2).for_each(|k| { key(&mut p.arm[k], 0.13 * w, [-8., 18., 0.60, 14.]); key(&mut p.arm[k], if low { 0.23 + 0.05 * chest } else { 0.30 } * w, if low { [((stand + shoulder - top - 0.14 * size) / (0.35 * long)).clamp(-0.4, 0.93).acos().to_degrees(), 18., 0.35, 20.] } else { [84., 14., 0.34, 18.] }); key(&mut p.wrist[k], 0.2 * w, [-34., 0., 14.]) });
                if low {
                    key(&mut p.hips, caught, [0., mid + 0.01 * size, stand - 0.07 * size]);
                    key(&mut p.pelvis, caught, [16., 0., 0.]);
                    key(&mut p.chest, caught, [16., 0., 0.]);
                } else { key(&mut p.hips, caught, [0., mid - 0.02 * size, stand + 0.01 * size]); key(&mut p.chest, caught, [-5., 0., 0.]); (0..2).for_each(|k| key(&mut p.shoulder[k], caught, [12., 0.])) }
            }
            (0..2).for_each(|k| say("grab", on[k], hands(k)));
            t = caught;
        } else { e.still(&mut p, 0., 0., 0.); for k in 0..2 { p.holds[2 + k].push(e.foot(k, SIGN[k] * 0.13 * size, e.hung(k), -1., (0.20 + 0.30 * (1 - k) as f64) * w)); on[k] = -1. } }
        // ---- hung there, a foot after the other against the wall
        if !pulls && !low && can_hang {
            let settle = if hangs { 0.62 } else { 0.34 } * w;
            for k in 0..2 { let at = caught + if k == 1 { 0.16 } else { 0.25 } * w; let to = if hangs { 99. } else { caught + settle + (0.12 + 0.30 * (1 - k) as f64) * w }; p.holds[2 + k].push(e.foot(k, SIGN[k] * 0.13 * size, e.hung(k), at, to)); say("footstep", at, feet(k)) }
            // The arms take the weight, it swings in under them, and the legs push it off.
            key(&mut p.hips, caught + 0.22 * w, [0., plane + 0.27 * size, hips - 0.020 * size]);
            key(&mut p.pelvis, caught + 0.10 * w, [-6., 0., 0.]);
            key(&mut p.chest, caught + 0.14 * w, [-6., 0., 0.]);
            if hangs { e.still(&mut p, caught + settle, 0., 0.) } else { key(&mut p.pelvis, caught + 0.3 * w, [6., 0., 1.]) }
            t = caught + settle - if hangs { 0. } else { 0.06 * w };
        }
        if hangs {
            let still = t + 0.25 * w;
            end = r.seconds.unwrap_or(still);
            if end < still - 1e-6 { return Err(format!("climb(\"hang\") is there and hangs still after {still:.2} s: `seconds` from that on, not {end:.2}")) }
            e.still(&mut p, still, 0., 0.);
            // For as long as it is told it breathes, its weight going from arm to arm as in a loop.
            if end > still + 1.2 * w {
                let n = ((end - still) / (4. * w)).round().max(1.);
                for k in 0..n as usize { e.sways(&mut p, still + k as f64 * (end - still) / n, (end - still) / n) }
            }
            e.still(&mut p, end, 0., 0.);
            for k in 0..2 { p.holds[k].push(e.hand(k, SIGN[k] * APART * size, on[k], 99.)); let h = p.holds[2 + k].last_mut(); if let Some(h) = h { h.to = 99. } }
            borne.push(([caught as f32, end as f32], Borne::Hands));
        } else {
            // ---- up: the back and the arms pull, the feet walk after
            let press = if low { t + 0.52 * w } else {
                let chest = t + 0.62 * w;
                if can_hang { key(&mut p.hips, t + 0.10 * w, [0., plane + 0.31 * size, hips - 0.025 * size]) }
                key(&mut p.hips, chest, [0.015 * size, plane + 0.33 * size, top - 0.44 * size]);
                key(&mut p.pelvis, chest, [2., 4., -4.]);
                key(&mut p.chest, chest, [6., -4., 4.]);
                key(&mut p.head, chest - 0.1 * w, [-24., 0., 0.]);
                key(&mut p.head, chest + 0.2 * w, [10., 0., 0.]);
                (0..2).for_each(|k| { key(&mut p.shoulder[k], chest, [2., 0.]); key(&mut p.shoulder[k], chest + 0.35 * w, [12., 6.]) });
                // The right one steps up once more and from there onto the top; the left pushes until the chest is over.
                for (k, from, to, z) in [(1, 0.40, 0.86, 0.797), (0, 0.72, 0.98, 0.752)] {
                    let (from, to) = (t + from * w, t + to * w);
                    // No nearer to the hips, as high as those are by then, than a short leg folds.
                    let by = hips.max(stand) + (top - 0.44 * size - hips.max(stand)) * if k == 1 { 0.6 } else { 1. };
                    let own = e.foot(k, SIGN[k] * 0.17 * size, (top - 0.44 * size - z * d.leg).min(by - 0.50 * d.leg).max(0.10 * size), from, to);
                    p.holds[2 + k].push(Hold { out: [1.1 * SIGN[k], -0.35, 0.15], loose: k == 0, near: 0.26 * w, past: if k == 1 { 0.10 * size } else { 0. }, over: [if k == 1 { -0.08 } else { 0.04 } * size, 0.16 * size, 0.], ..own });
                    say("footstep", from, feet(k));
                }
                // Over the edge, as pulling turns to pushing: one hand after the other.
                key(&mut p.hips, chest + 0.34 * w, [-0.01 * size, plane + 0.315 * size, top - 0.01 * size]);
                key(&mut p.pelvis, chest + 0.34 * w, [18., -3., 3.]);
                key(&mut p.chest, chest + 0.30 * w, [16., 4., -3.]);
                for k in 0..2 { p.holds[k].push(Hold { over: [0., 0.02 * size, if can_hang { 0.10 } else { 0.13 } * size], ..e.hand(k, SIGN[k] * APART * size, on[k], chest + (0.02 + 0.18 * k as f64) * w) }) }
                on = [chest + 0.22 * w, chest + 0.40 * w];
                chest + 0.72 * w
            };
            // Off the floor together, one hangs behind and the other goes straight up onto it.
            if low { for k in 0..2 { if let Some(h) = p.holds[2 + k].last_mut() { (h.loose, h.near, h.to) = (k == 0, 0.24 * w, t + if k == 0 { 0.17 } else { 0.12 } * w); if k == 1 { (h.past, h.over, h.out) = (0.10 * size, [-0.05 * size, 0.12 * size, 0.], [-0.8, -0.6, 0.4]) } } } }
            // ---- on straight arms, a foot up beside the hand
            let up = press + 0.34 * w;
            key(&mut p.hips, press - if low { 0.10 } else { 0. } * w, [-0.02 * size, plane + 0.21 * size, top + if low { 0.20 } else { 0.14 } * size]);
            key(&mut p.pelvis, press, [36., -4., 6.]);
            key(&mut p.chest, press, [24., 3., -3.]);
            key(&mut p.head, press, [20., 0., 0.]);
            // Higher in boots, or the leg folds up more than it can.
            let sole = (foot(1).t[2] - 0.075 * size).max(0.);
            key(&mut p.hips, up, [-0.035 * size, plane + 0.10 * size, top + 0.42 * size + 1.5 * sole]);
            key(&mut p.pelvis, up, [46., -6., 6.]);
            key(&mut p.chest, up, [28., 2., -4.]);
            (0..2).for_each(|k| { key(&mut p.shoulder[k], press, [-6., 4.]); key(&mut p.shoulder[k], up, [-2., 8.]) });
            // The one that does not come up yet hangs behind.
            key(&mut p.leg[0], press - 0.10 * w, [26., 6., 6., 30., 30.]);
            key(&mut p.leg[0], up, [40., 6., 6., 34., 34.]);
            let heel = [0, 1].map(|k| s.feet[1][k].0[1] + ends[k].1).into_iter().fold(f32::MIN, f32::max);
            let after = plane - 0.05 * size - heel;
            let there = |k: usize| { let (x, yaw) = s.feet[1][k]; Step { yaw, ..Step::new(0., 1., [x[0], x[1] + after, top]) }.flat(d, k) };
            let over = up + 0.62 * w;
            end = over + 0.62 * w;
            p.holds[3].push(Hold::new(up, up + 0.16 * w, there(1), [-0.7, -0.6, 0.8]));
            p.holds[3].push(Hold::new(up + 0.45 * w, end + 1., there(1), [-0.25, -1., 0.]));
            p.holds[2].push(Hold { near: 0.32 * w, over: [0.02 * size, 0.06 * size, 0.175 * size], ..Hold::new(over, end + 1., there(0), [0.25, -1., 0.]) });
            say("footstep", up, feet(1));
            say("footstep", over, feet(0));
            for k in 0..2 {
                let off = up + if k == 0 { 0.14 } else { 0.10 } * w;
                p.holds[k].push(Hold { near: 0.34 * w, off: Some([SIGN[k] * if k == 1 { 0.20 } else { 0.10 } * size, 0., 0.12 * size]), over: if low { [0., 0.18 * size, 0.27 * size] } else { [0., 0., 0.10 * size] }, ..e.palm(k, on[k], off) });
                if let (true, Some(h)) = (low, p.holds[k].last_mut()) { h.near = (0.34 - 0.10 * f64::from(((top / size - 0.95) / 0.3).clamp(0., 1.))) * w }
                // Out round the knee that is up there.
                key(&mut p.arm[k], off + 0.12 * w, [36., if k == 1 { 52. } else { 24. }, 0.80, 26.]);
                key(&mut p.arm[k], over, [if k == 0 { -4. } else { 14. }, 17., 0.93, 14.]);
            }
            // ---- that leg lifts it
            key(&mut p.hips, up + 0.28 * w, [-0.055 * size, d.mid[1] + after + 0.06 * size, top + 0.60 * size]);
            key(&mut p.hips, over - 0.02 * w, [-0.04 * size, d.mid[1] + after - 0.01 * size, top + stand * 0.975]);
            key(&mut p.hips, over + 0.3 * w, [0.01 * size, d.mid[1] + after - 0.01 * size, top + stand * 1.002]);
            key(&mut p.hips, end, [0., d.mid[1] + after, top + stand]);
            key(&mut p.pelvis, up + 0.34 * w, [34., 3., 4.]);
            key(&mut p.chest, up + 0.38 * w, [22., 0., 0.]);
            key(&mut p.head, up + 0.3 * w, [4., 0., 0.]);
            key(&mut p.pelvis, over, [5., 3., -2.]);
            key(&mut p.chest, over + 0.06 * w, [6., 0., 0.]);
            key(&mut p.leg[0], up + 0.34 * w, [30., 13., 6., 96., 24.]);
            (0..2).for_each(|k| key(&mut p.shoulder[k], over, [0.; 2]));
            quiet(&mut p, end - 0.06 * w);
            let from = if pulls { 0. } else if low { t + 0.12 * w } else { caught };
            borne.push(([from as f32, (up + 0.1 * w) as f32], Borne::Hands));
            for (t, at) in [(press - 0.2 * w, [0.; 3]), (up + 0.3 * w, [0., 0.7 * after, top]), (over, [0., after, top])] { key(&mut p.root, t, at) }
            stands = Some(top);
        }
    }
    p.seconds = end;
    let wide = (0.9 * size + if shimmies { 3. * 0.36 * size } else { 0. }) * r.wide.map_or(1., |w| w as f32 / (1.8 * size));
    let low = if top - 1.6 * size < 0. || !s.looped { 0. } else { top - 2.2 * size };
    let mut made = Made { did: json!({"climb": word, "high": top, "hands_at_s": on_hands(&p)}), events, ..Made::default() };
    made.things.push(("ledge".into(), build::block([-wide, plane - 1.5 * size, low], [wide, plane, top])));
    if s.looped { made.floor = Some(None) }
    made.edge = Some([0., plane, top]);
    made.roam = Roamed { under: Some(super::ground::Under::Scene), borne, stands, ..Roamed::default() };
    made.part = p;
    Ok(made)
}

/// When each hand first has hold.
fn on_hands(p: &Part) -> [f64; 2] { [0, 1].map(|k| (p.holds[k].first().map_or(0., |h| h.from.max(0.)) * 100.).round() / 100.) }
