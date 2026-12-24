//! What a hand has in it while that hand has to climb: across the back, its handle up over the shoulder of that hand,
//! as a sword is worn, and off the skin and all that is worn there. It goes there and comes from there over that shoulder.

use super::super::acting::doll::{Doll, Keys, SIGN};
use super::super::math::{axis, between, inv, norm, qmul, slerp, turn, Trs, Q};
use super::super::{globals, holds, motion::under};
use super::body::{forearm, key};
use crate::recipe::Ease;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// A thing on the back: its bone, the bone it is on there, and where it is from that.
pub struct Stowed {
    bone: usize,
    on: usize,
    at: Trs,
    /// Its long way, from that bone too.
    long: V3,
    /// How far behind the body it goes, at rest.
    rear: f32,
    /// The way from the hand to its tip as the body stands at rest.
    tip: V3,
    /// The head's bone, its middle from there and how much room it needs, what it wears too.
    head: Option<(usize, V3, f32)>,
}

/// A pose, and how much the hand has let go of the thing in it.
pub type Moment = (Vec<Trs>, f32);

/// The turn that takes one pair of ways that are square to each other to another.
fn framed((a, b): (V3, V3), (x, y): (V3, V3)) -> Q {
    let first = between(a, x);
    let b = turn(first, b);
    norm(qmul(axis(x, dot(cross(b, y), x).atan2(dot(b, y))), first))
}

impl Stowed {
    /// `bones`: those that things in the hand hang on; `on_it`: what is there already. None where it has no back or nothing to put there.
    pub fn of(d: &Doll, k: usize, bones: &[usize], on_it: Option<&Stowed>) -> Option<Stowed> {
        let (f, size) = (d.f, d.size);
        let hand = d.arms[k]?[2];
        // The bone nearest the hand holds all of it.
        let mut bone = *bones.iter().find(|b| under(f, **b, hand) && **b != hand)?;
        while let Some(p) = f.joints[bone].parent.filter(|p| *p != hand && under(f, *p, hand)) { bone = p }
        let on = *d.spine.last()?;
        let own: Vec<V3> = holds::hung(f, bone)?.triangulate().positions.iter().map(|p| turn(inv(d.rest[bone].r), sub(*p, d.rest[bone].t))).collect();
        // Its long way from the hand, and across that the way it is thinnest.
        let far = own.iter().copied().max_by(|a, b| len(*a).total_cmp(&len(*b)))?;
        let long = unit(far);
        let side = unit(cross(long, if long[0].abs() < 0.8 { [1., 0., 0.] } else { [0., 1., 0.] }));
        let wide = |v: V3| { let (a, b) = own.iter().map(|p| dot(*p, v)).fold((f32::MAX, f32::MIN), |(a, b), x| (a.min(x), b.max(x))); b - a };
        let thin = (0..18).map(|i| turn(axis(long, (i as f32 * 10.).to_radians()), side)).min_by(|a, b| wide(*a).total_cmp(&wide(*b)))?;
        // Its tip down past the other hip, flat on the back.
        let down = unit([-SIGN[k] * 0.42, 0., -0.91]);
        let r = framed((long, thin), (down, [0., 1., 0.]));
        // Of its two flat sides, or of any where it is round, the one that has the hand there with its fingers to the neck.
        let ways = if wide(thin) > 0.8 * wide(cross(long, thin)) { 12 } else { 2 };
        let from = inv(d.rest[bone].r);
        let r = (0..ways).map(|i| norm(qmul(axis(down, std::f32::consts::TAU * i as f32 / ways as f32), r)))
            .max_by(|a, b| { let to = |r: &Q| -SIGN[k] * turn(norm(qmul(*r, from)), d.hands[k].ahead)[0]; to(a).total_cmp(&to(b)) })?;
        let shoulder = d.rest[d.arms[k]?[0]].t;
        let grip = [SIGN[k] * 0.10 * size, 0., shoulder[2] + 0.13 * size];
        // What is held by its middle, a staff or a shield, has that on the middle of the back.
        let (lo, hi) = own.iter().map(|p| dot(*p, long)).fold((f32::MAX, f32::MIN), |(a, b), x| (a.min(x), b.max(x)));
        let grip = if -lo > 0.5 * hi { sub([0., 0., shoulder[2] - 0.12 * size], mul(down, (lo + hi) * 0.5)) } else { grip };
        // As far back as what is there of the body asks, all along it.
        let at: Vec<V3> = own.iter().map(|p| add(grip, turn(r, *p))).collect();
        let across = cross(down, [0., 1., 0.]);
        let span = |v: V3| at.iter().map(|p| dot(sub(*p, grip), v)).fold((f32::MAX, f32::MIN), |(a, b), x| (a.min(x), b.max(x)));
        let ((a0, a1), (w0, w1)) = (span(down), span(across));
        let front = at.iter().map(|p| p[1]).fold(f32::MAX, f32::min);
        let arms: Vec<usize> = d.arms.iter().flatten().map(|a| a[0]).collect();
        let back = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, p)| {
            let (j, v) = (h[0].0 as usize, sub(**p, grip));
            (a0 - 0.02 * size..=a1).contains(&dot(v, down)) && (w0 - 0.03 * size..=w1 + 0.03 * size).contains(&dot(v, across)) && !arms.iter().any(|a| under(f, j, *a))
        }).map(|(_, p)| p[1]).fold(f32::MIN, f32::max);
        if back == f32::MIN { return None }
        let back = on_it.map_or(back + 0.03 * size, |o| o.rear.max(back + 0.03 * size) + 0.005 * size);
        let place = Trs { t: add(grip, [0., back - front, 0.]), r, s: [1.; 3] };
        let rear = back - front + at.iter().map(|p| p[1]).fold(f32::MIN, f32::max);
        let head = f.joint("head").and_then(|j| {
            let of: Vec<V3> = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| h[0].0 as usize == j).map(|(_, p)| turn(inv(d.rest[j].r), sub(*p, d.rest[j].t))).collect();
            let (a, b) = of.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))));
            // Half as large as it is, and half as wide as a blade.
            let half = (0..3).map(|k| (b[k] - a[k]) * 0.5).fold(0., f32::max);
            (!of.is_empty()).then(|| (j, mul(add(a, b), 0.5), (half + 0.03 * size).min(0.2 * size)))
        });
        Some(Stowed { bone, on, at: place.from(&Trs { s: [1.; 3], ..d.rest[on] }), long: turn(inv(d.rest[on].r), down), rear, tip: turn(d.rest[bone].r, far), head })
    }

    /// A hand's turn that takes the thing's long way through the head, less so that it goes by it on the side `over`, always
    /// that one: by the nearest it would leap across. `v`: the head's middle from the hand.
    fn past(&self, q: Q, v: V3, room: f32, over: V3) -> Q {
        let (way, to) = (unit(turn(q, self.tip)), unit(v));
        let along = dot(way, to);
        if along <= 0. { return q }
        let side = unit(sub(over, mul(to, dot(over, to))));
        let (off, near) = (sub(way, mul(to, along)), (room / len(v)).min(0.95));
        let by = dot(off, side);
        let aside = len(sub(off, mul(side, by)));
        let least = (near * near - aside * aside).max(0.).sqrt();
        if aside >= near || by >= least { return q }
        let off = add(off, mul(side, least - by));
        let new = add(off, mul(to, (1. - dot(off, off)).max(0.).sqrt()));
        norm(qmul(between(way, unit(new)), q))
    }

    /// Put there in a pose.
    pub fn onto(&self, d: &Doll, p: &mut [Trs]) {
        let g = globals(&d.f.joints, p);
        self.set(d, p, Trs { s: [1.; 3], ..g[self.on] }.then(&self.at));
    }

    fn set(&self, d: &Doll, p: &mut [Trs], to: Trs) {
        let g = globals(&d.f.joints, p);
        if let Some(u) = d.f.joints[self.bone].parent { p[self.bone] = Trs { s: p[self.bone].s, ..to.from(&g[u]) } }
    }

    pub fn bone(&self) -> usize { self.bone }

    /// Back in the hand as it is at rest.
    pub fn held(&self, d: &Doll, k: usize, p: &[Trs]) -> Vec<Trs> {
        let mut o = p.to_vec();
        let rest = d.f.rest();
        for j in (0..o.len()).filter(|j| d.arms[k].is_some_and(|a| under(d.f, *j, a[2]) && under(d.f, self.bone, *j) && *j != a[2])) { o[j] = rest[j] }
        o
    }

    /// Put away in `n` frames by one who stands, from `held` with it in the hand to `then` without: the hand goes out and up with
    /// the point hanging behind, in over the shoulder until it lies on the back, lets go and comes back the way it went.
    pub fn goes(&self, d: &Doll, k: usize, held: &[Trs], then: &[Trs], n: usize) -> Vec<Moment> {
        let Some(arm) = d.arms[k] else { return Vec::new() };
        let (f, size, m) = (d.f, d.size, SIGN[k]);
        let ease = |x: f32| { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) };
        // Where the thing is from the hand, and the hand from it.
        let back = Trs::HERE.from(&Trs { s: [1.; 3], ..d.rest[self.bone].from(&d.rest[arm[2]]) });
        let mut held = held.to_vec();
        held[0] = then[0];
        let (from, to) = (globals(&f.joints, &held)[arm[2]], globals(&f.joints, then)[arm[2]]);
        const UP: f32 = 0.33;
        const ON: f32 = 0.50;
        const OFF: f32 = 0.56;
        const CLEAR: f32 = 0.74;
        (0..n).map(|i| {
            let u = i as f32 / n as f32;
            let mut o: Vec<Trs> = held.iter().zip(then).map(|(a, b)| a.mix(b, ease(u))).collect();
            o[0] = then[0];
            // The chest gives way to it.
            let lean = ease(u / UP) * (1. - ease((u - OFF) / (1. - OFF)));
            super::super::act::give(&d.rest, &mut o, self.on, norm(qmul(axis([0., 0., 1.], (-m * 9. * lean).to_radians()), axis([1., 0., 0.], (7. * lean).to_radians()))));
            let g = globals(&f.joints, &o);
            let chest = norm(qmul(g[self.on].r, inv(d.rest[self.on].r)));
            let shoulder = g[arm[0]].t;
            let on = Trs { s: [1.; 3], ..g[self.on] };
            let last = on.then(&self.at).then(&back);
            let over = add(shoulder, turn(chest, mul([m * 0.20, 0.05, 0.30], size)));
            let hangs = norm(qmul(between(turn(on.r, self.long), turn(chest, unit([m * 0.10, 0.62, -0.78]))), last.r));
            // Off it a little up and out before it comes down.
            let clear = add(shoulder, turn(chest, mul([m * 0.21, -0.05, 0.19], size)));
            // Up and down it goes before the shoulder and out from it, never close by it, where an arm has no side to bend to.
            let [rising, sinking] = [[0.29, -0.20, -0.02], [0.24, -0.18, -0.08]].map(|p| add(shoulder, turn(chest, mul([m * p[0], p[1], p[2]], size))));
            let mut way: Keys<3> = Vec::new();
            for (t, p) in [(0., from.t), (0.55 * UP, rising), (UP, over), (ON, last.t), (OFF, last.t), (CLEAR, clear), (CLEAR + 0.45 * (1. - CLEAR), sinking), (1., to.t)] { key(&mut way, f64::from(t), p) }
            way.iter_mut().filter(|k| k.0 == 0. || k.0 == 1.).for_each(|k| k.2 = Ease::Stop);
            let at = super::super::act::along(&way, f64::from(u), None);
            // Elbow behind as it hangs, under the hand as that goes by the shoulder, ahead as it is over it and up beside the ear as it is on the back.
            let mut bends: Keys<3> = Vec::new();
            let v = sub(at, shoulder);
            let far = len(v).min(d.long(k) * 0.998);
            let was = |g: &[Trs]| { let v = sub(g[arm[2]].t, g[arm[0]].t); let e = sub(g[arm[1]].t, g[arm[0]].t); sub(e, mul(unit(v), dot(e, unit(v)))) };
            let own = unit(add(was(&g), mul(turn(chest, [m * 0.3, 0.6, 0.]), 0.02 * size)));
            let [low, ahead, high] = [[0.35, 0.35, -0.87], [0.65, -0.72, 0.10], [0.60, -0.35, 0.72]].map(|p| turn(chest, unit([m * p[0], p[1], p[2]])));
            for (t, p) in [(0., own), (0.55 * UP, low), (UP, ahead), (ON, high), (OFF, high), (CLEAR, ahead), (CLEAR + 0.45 * (1. - CLEAR), low), (1., own)] { key(&mut bends, f64::from(t), p) }
            let out = unit(super::super::act::along(&bends, f64::from(u), None));
            let along = unit(v);
            let out = unit(sub(out, mul(along, dot(out, along))));
            let fore = forearm(d, k, along, far, out).1;
            let of = |r: Q| norm(qmul(r, inv(d.rest[arm[2]].r)));
            let hand = add(shoulder, mul(along, far));
            let head = self.head.map(|(j, c, room)| (sub(g[j].then(&Trs::at(c)).t, hand), room));
            d.reach_by(&mut o, k, hand, [out, fore], |to_it| {
                // Between the two the hand goes with its forearm: the short way round, however it hung.
                let own = d.wrist(k, to_it, fore, [8., 0., 14.]);
                let q = if u < UP { slerp(slerp(of(from.r), own, ease(u / UP / 0.6)), of(hangs), ease((u / UP - 0.25) / 0.75)) } else if u < OFF { slerp(of(hangs), of(last.r), ease((u - UP) / (ON - UP))) }
                else if u < CLEAR { slerp(of(last.r), own, ease((u - OFF) / (CLEAR - OFF))) } else { slerp(own, of(to.r), ease((u - CLEAR) / (1. - CLEAR))) };
                // Up there it hangs behind, as it has to; and from the back the hand comes with nothing in it.
                match head { Some((v, room)) if u < UP => slerp(q, self.past(q, v, room, turn(chest, [m * 0.5, 0., 1.])), ease((UP - u) / (0.3 * UP))), _ => q }
            });
            let gone = ease((u - ON) / (OFF - ON));
            // Where the hand does not quite get it there, it is slid the rest.
            let mut there = o.clone();
            self.onto(d, &mut there);
            let o = self.held(d, k, &o);
            (if gone <= 0. { o } else if gone >= 1. { there } else {
                let (a, b) = (globals(&f.joints, &o)[self.bone], globals(&f.joints, &there)[self.bone]);
                self.set(d, &mut there, a.mix(&b, gone));
                there
            }, gone)
        }).collect()
    }

    pub fn name<'a>(&self, d: &'a Doll) -> &'a str { &d.f.joints[self.bone].name }
}

