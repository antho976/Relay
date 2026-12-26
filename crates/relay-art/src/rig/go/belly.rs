//! Flat on its belly along the floor, under a wire or through grass: an arm reaches ahead as the knee across from it is drawn
//! up along the floor, then both push and pull the body on, and the others go. The hips stay down and turn from side to side.

use super::*;

/// A foot that lies on its inner side, the knee out: how it is turned from rest.
fn edged(k: usize) -> Q { super::lay([0., -1., 0.], [0., 0., -1.], [SIGN[k], 0., 0.], [0., 1., 0.]) }

/// Of the lay of a leg that is drawn up so much: its thigh and its shin, each by the way it goes and where its front faces.
pub(super) fn drawn(b: &Body, o: &mut [Trs], k: usize, thigh: V3, shin: V3, much: f32) {
    let leg = b.legs[k];
    let (thigh, shin) = (unit(thigh), unit(shin));
    let across = |v: V3, to: V3| sub(v, mul(to, dot(v, to)));
    for (j, way, front, was) in [(leg[0], thigh, across(mul(shin, -1.), thigh), sub(b.rest[leg[1]].t, b.rest[leg[0]].t)), (leg[1], shin, across(thigh, shin), sub(b.rest[leg[2]].t, b.rest[leg[1]].t))] {
        if len(front) < 0.05 { continue }
        let q = super::lay(was, [0., -1., 0.], way, front);
        let now = globals(&b.f.joints, o)[j].r;
        turned_to(b.f, o, j, slerp(now, qmul(q, b.rest[j].r), much), 1.);
    }
}

/// The foot of it, from how it lies behind to on its inner edge.
pub(super) fn edge(b: &Body, o: &mut [Trs], k: usize, yaw: &Q, much: f32) {
    for j in [Some(b.legs[k][2]), b.toes[k]].into_iter().flatten() {
        let now = globals(&b.f.joints, o)[j].r;
        turned_to(b.f, o, j, slerp(now, qmul(qmul(*yaw, edged(k)), b.rest[j].r), much), 1.);
    }
}

impl Plan<'_> {
    pub(super) fn belly(&mut self, speed: f32, cycles: u32) {
        let s = self.b;
        let t0 = self.now;
        // As far a pull as its arms are good for, or as short a one as so slow a crawl asks for.
        let pull = (0.52 * s.arm).min(speed * 1.4 * s.slow as f32);
        let half = f64::from(pull / speed.max(0.01)).max(0.35 * s.slow);
        let n = 2 * cycles as usize;
        let whole = half * n as f64;
        let hip = self.hips.last().map_or([0., 0., s.front], |h| h.1);
        let gone = |i: f64| hip[1] - pull * i as f32;
        for part in ["seat", "back"] { self.lift(part, t0) }
        // Who pushes in a beat: one leg, and the arm across from it.
        let first = self.down;
        let leg = |i: usize| (first + i) % 2;
        let was = [0, 1].map(|k| (self.last(k), self.feet[k].last().map_or([0.; 5], |x| x.1)));
        let mut keys: Vec<(usize, f64, Foot, f32)> = Vec::new();
        self.belly.push((t0, [0.], ON));
        self.belly.push((t0 + 0.7 * half, [1.], ON));
        for i in 0..n {
            let t = t0 + i as f64 * half;
            let (k, side) = (leg(i), SIGN[leg(i)]);
            // Slow as the limbs change over, on as they push.
            self.hip(t + 0.12 * half, [hip[0] + 0.012 * s.whole * side, gone(i as f64 + 0.03), s.front + 0.004 * s.whole]);
            self.hip(t + 0.62 * half, [hip[0] - 0.012 * s.whole * side, gone(i as f64 + 0.70), s.front + 0.009 * s.whole]);
            // The hip of the knee that is drawn up comes off the floor and goes ahead, the chest over the arm that pulls.
            self.trunk.push((t + 0.05 * half, [87., -11. * side, 9. * side, -13., 0.], ON));
            self.trunk.push((t + 0.62 * half, [87., 2. * side, 1. * side, -15., 0.], ON));
            self.see(t + 0.3 * half, 22.);
            let (arm, other) = (1 - k, k);
            // What pushes holds where it was put; what does not goes ahead meanwhile.
            let place = |h: usize, i: f64| -> V3 { [hip[0] + SIGN[h] * s.wide * 1.18, gone(i) - s.trunk - 0.50 * s.arm, s.palm + 0.015 * s.whole] };
            if i == 0 {
                // From beside the chest to ahead of it is round the shoulder, not under it: there the arm would be folded to nothing and flip over.
                let (from, to) = (self.last(arm), place(arm, 0.));
                self.free("hand", arm, t0 + 0.02 * half);
                self.hand(arm, t0 + 0.02 * half, [from[0], from[1], from[2]]);
                self.hand(arm, t0 + 0.18 * half, [(from[0] + to[0]) / 2. + 0.17 * s.whole * SIGN[arm], from[1] * 0.5 + to[1] * 0.5, s.palm + 0.05 * s.whole]);
                self.hand(arm, t0 + 0.36 * half, to);
                self.put("hand", arm, t0 + 0.36 * half);
            }
            let last = i + 1 == n;
            let to = if last { [hip[0] + SIGN[other] * s.wide * 1.35, gone(n as f64) - s.trunk - 0.28 * s.arm, s.palm + 0.02 * s.whole] } else { place(other, i as f64 + 1.) };
            self.free("hand", other, t + 0.10 * half);
            let from = self.last(other);
            self.hand(other, t + 0.10 * half, [from[0], from[1], from[2]]);
            self.hand(other, t + 0.50 * half, [(from[0] + to[0]) / 2. + 0.05 * s.whole * SIGN[other], from[1] * 0.45 + to[1] * 0.55, s.palm + 0.055 * s.whole]);
            self.hand(other, t + 0.86 * half, to);
            self.put("hand", other, t + 0.86 * half);
            // A knee out along the floor, its foot on its inner edge under it.
            let drawn = |h: usize, i: f64| -> Foot { [hip[0] + SIGN[h] * (s.half + 0.72 * s.thigh), gone(i) + 0.62 * s.shin, 0.045 * s.whole, 150., 150.] };
            let laid = |h: usize, i: f64| -> Foot { [was[h].1[0], gone(i) + (was[h].1[1] - hip[1]), was[h].1[2], 150., 150.] };
            if i == 0 {
                keys.push((k, t0, was[k].1, 0.));
                let mut a = drawn(k, 0.); a[2] += 0.02 * s.whole;
                keys.push((k, t0 + 0.32 * half, a, 1.));
                keys.push((1 - k, t0, was[1 - k].1, 0.));
            } else { keys.push((k, t + 0.08 * half, drawn(k, i as f64), 1.)) }
            // It pushes until the body has gone by, and is drawn up again in the next beat, or laid behind.
            let end = { let d = drawn(k, i as f64); [d[0] - 0.10 * s.thigh * SIGN[k], d[1], d[2], d[3], d[4]] };
            keys.push((k, t + 0.92 * half, end, 0.62));
            if last {
                keys.push((k, t + 1.25 * half, laid(k, n as f64), 0.));
                keys.push((1 - k, t + 0.55 * half, laid(1 - k, i as f64 + 0.6), 0.));
                keys.push((1 - k, t + 1.25 * half, laid(1 - k, n as f64), 0.));
            } else if i == 0 {
                let mut a = laid(1 - k, 0.45); a[2] += 0.02 * s.whole;
                keys.push((1 - k, t + 0.40 * half, a, 0.2));
            }
        }
        let end = t0 + whole + 0.25 * half;
        keys.sort_by(|a, b| a.1.total_cmp(&b.1));
        for k in [0, 1] { self.free("foot", k, t0); self.free("knee", k, t0) }
        for (k, t, foot, out) in keys { self.foot(k, t, foot); self.out[k].push((t, [out], ON)) }
        let far = pull * n as f32;
        self.hip(end, [hip[0], hip[1] - far, s.front]);
        self.lean(end, 91., 0., -4.);
        self.see(end + 0.2 * half, 60.);
        for k in [0, 1] {
            self.put("foot", k, end);
            self.put("knee", k, end);
            self.spot[k][1] -= far;
            self.knee[k][1] -= far;
        }
        self.rest("seat", end);
        self.rest("back", end);
        self.now = end + 0.2 * half;
        self.stay_from(self.now);
    }
}
